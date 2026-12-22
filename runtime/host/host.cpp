// Lumel window host. Shows a native window with the system web view and
// runs a Lumel engine program. Pages go straight from the engine to the
// window. No local server and no browser are used.
//
// Protocol (one line per message):
//   engine -> host: PAGE <base64 html>, TITLE <text>, AUDIO <mime> <path>,
//                   SAVE <name> <base64 bytes>, EXIT
//   host -> engine: EVT <base64 text>
//
// Build:
//   Windows: cl /nologo /std:c++17 /EHsc /O2 /I. host.cpp
//   Linux:   c++ -std=c++17 -O2 host.cpp $(pkg-config --cflags --libs gtk+-3.0 webkit2gtk-4.1) -pthread -o host
//   macOS:   c++ -std=c++17 -O2 host.cpp -framework WebKit -framework Cocoa -o host

#include "webview.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#else
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#include <Carbon/Carbon.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach-o/dyld.h>
#endif
#endif

namespace fs = std::filesystem;

static const char *kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static std::string b64encode(const unsigned char *data, size_t len) {
  std::string out;
  out.reserve(((len + 2) / 3) * 4);
  size_t i = 0;
  while (i + 2 < len) {
    unsigned int n = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
    out.push_back(kB64[(n >> 18) & 63]);
    out.push_back(kB64[(n >> 12) & 63]);
    out.push_back(kB64[(n >> 6) & 63]);
    out.push_back(kB64[n & 63]);
    i += 3;
  }
  if (i < len) {
    unsigned int n = data[i] << 16;
    if (i + 1 < len) n |= data[i + 1] << 8;
    out.push_back(kB64[(n >> 18) & 63]);
    out.push_back(kB64[(n >> 12) & 63]);
    out.push_back(i + 1 < len ? kB64[(n >> 6) & 63] : '=');
    out.push_back('=');
  }
  return out;
}

static std::string b64encode(const std::string &s) {
  return b64encode(reinterpret_cast<const unsigned char *>(s.data()), s.size());
}

static int b64value(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

static std::string b64decode(const std::string &s) {
  std::string out;
  out.reserve((s.size() / 4) * 3);
  int val = 0, bits = -8;
  for (unsigned char c : s) {
    if (c == '=' || c == '\r' || c == '\n') continue;
    int d = b64value(static_cast<char>(c));
    if (d < 0) continue;
    val = (val << 6) + d;
    bits += 6;
    if (bits >= 0) {
      out.push_back(static_cast<char>((val >> bits) & 0xFF));
      bits -= 8;
    }
  }
  return out;
}

static bool read_file_bytes(const std::string &path, std::string &out) {
  std::ifstream f(fs::u8path(path), std::ios::binary);
  if (!f) return false;
  f.seekg(0, std::ios::end);
  std::streamoff n = f.tellg();
  if (n < 0) return false;
  f.seekg(0, std::ios::beg);
  out.resize(static_cast<size_t>(n));
  if (n > 0) f.read(&out[0], n);
  return static_cast<bool>(f) || n == 0;
}

static std::string json_escape(const std::string &s) {
  std::string o;
  o.reserve(s.size() + 8);
  for (unsigned char c : s) {
    switch (c) {
      case '\\': o += "\\\\"; break;
      case '\'': o += "\\'"; break;
      case '\n': o += "\\n"; break;
      case '\r': o += "\\r"; break;
      case '\t': o += "\\t"; break;
      default:
        if (c < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x", c);
          o += buf;
        } else {
          o.push_back(static_cast<char>(c));
        }
    }
  }
  return o;
}

struct Engine {
  std::atomic<bool> alive{false};
  std::mutex write_mu;
  webview::webview *view = nullptr;

#ifdef _WIN32
  HANDLE in_write = nullptr;
  HANDLE out_read = nullptr;
  HANDLE proc = nullptr;
  std::thread reader;
#else
  int in_write = -1;
  int out_read = -1;
  pid_t pid = -1;
  std::thread reader;
#endif

  bool send(const std::string &line) {
    std::lock_guard<std::mutex> lock(write_mu);
    std::string data = line + "\n";
#ifdef _WIN32
    if (!in_write) return false;
    DWORD written = 0;
    const char *p = data.data();
    size_t left = data.size();
    while (left > 0) {
      if (!WriteFile(in_write, p, static_cast<DWORD>(left), &written, nullptr) || written == 0) return false;
      p += written;
      left -= written;
    }
    return true;
#else
    if (in_write < 0) return false;
    const char *p = data.data();
    size_t left = data.size();
    while (left > 0) {
      ssize_t n = write(in_write, p, left);
      if (n <= 0) return false;
      p += n;
      left -= static_cast<size_t>(n);
    }
    return true;
#endif
  }

  void send_event(const std::string &msg) { send("EVT " + b64encode(msg)); }

#ifdef _WIN32
  static std::wstring widen(const std::string &s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
  }
  static std::string narrow(const std::wstring &w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    return s;
  }

  bool start(const std::string &engine_path, const std::string &args_tail, const std::string &err_path) {
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE in_read = nullptr, out_write = nullptr, err_write = nullptr;
    if (!CreatePipe(&in_read, &in_write, &sa, 0)) return false;
    if (!CreatePipe(&out_read, &out_write, &sa, 0)) return false;
    SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
    std::wstring werr = widen(err_path);
    err_write = CreateFileW(werr.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (err_write == INVALID_HANDLE_VALUE) err_write = nullptr;

    std::wstring wengine = widen(engine_path);
    std::wstring cmd = L"\"" + wengine + L"\"";
    if (!args_tail.empty()) cmd += L" " + widen(args_tail);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = in_read;
    si.hStdOutput = out_write;
    si.hStdError = err_write ? err_write : out_write;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmdbuf(cmd.begin(), cmd.end());
    cmdbuf.push_back(L'\0');
    BOOL ok = CreateProcessW(wengine.c_str(), cmdbuf.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(in_read);
    CloseHandle(out_write);
    if (err_write) CloseHandle(err_write);
    if (!ok) {
      CloseHandle(in_write);
      CloseHandle(out_read);
      in_write = nullptr;
      out_read = nullptr;
      return false;
    }
    proc = pi.hProcess;
    CloseHandle(pi.hThread);
    alive = true;
    return true;
  }
#else
  static std::string quote_arg(const std::string &s) {
    std::string o = "'";
    for (char c : s) {
      if (c == '\'') o += "'\\''";
      else o.push_back(c);
    }
    o += "'";
    return o;
  }

  bool start(const std::string &engine_path, const std::string &args_tail, std::vector<std::string> args) {
    int in_pipe[2], out_pipe[2];
    if (pipe(in_pipe) != 0) return false;
    if (pipe(out_pipe) != 0) return false;
    pid_t p = fork();
    if (p < 0) return false;
    if (p == 0) {
      dup2(in_pipe[0], STDIN_FILENO);
      dup2(out_pipe[1], STDOUT_FILENO);
      close(in_pipe[0]); close(in_pipe[1]);
      close(out_pipe[0]); close(out_pipe[1]);
      std::vector<char *> argv;
      argv.push_back(const_cast<char *>(engine_path.c_str()));
      for (auto &a : args) argv.push_back(const_cast<char *>(a.c_str()));
      argv.push_back(nullptr);
      execv(engine_path.c_str(), argv.data());
      _exit(127);
    }
    close(in_pipe[0]);
    close(out_pipe[1]);
    in_write = in_pipe[1];
    out_read = out_pipe[0];
    pid = p;
    alive = true;
    return true;
  }
#endif

  // Pending buffer shared by the reader thread only.
  std::string pending;

  bool next_line(std::string &line) {
    for (;;) {
      size_t pos = pending.find('\n');
      if (pos != std::string::npos) {
        line = pending.substr(0, pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        pending.erase(0, pos + 1);
        return true;
      }
      char buf[16384];
#ifdef _WIN32
      DWORD got = 0;
      if (!ReadFile(out_read, buf, sizeof(buf), &got, nullptr) || got == 0) return false;
      pending.append(buf, got);
#else
      ssize_t got = read(out_read, buf, sizeof(buf));
      if (got <= 0) return false;
      pending.append(buf, static_cast<size_t>(got));
#endif
    }
  }

  void stop() {
    alive = false;
#ifdef _WIN32
    if (in_write) { CloseHandle(in_write); in_write = nullptr; }
    if (proc) {
      WaitForSingleObject(proc, 1500);
      TerminateProcess(proc, 0);
      CloseHandle(proc);
      proc = nullptr;
    }
    if (out_read) { CloseHandle(out_read); out_read = nullptr; }
    if (reader.joinable()) reader.join();
#else
    if (in_write >= 0) { close(in_write); in_write = -1; }
    if (pid > 0) {
      int status = 0;
      for (int i = 0; i < 15; i++) {
        if (waitpid(pid, &status, WNOHANG) == pid) { pid = -1; break; }
        usleep(100000);
      }
      if (pid > 0) { kill(pid, SIGTERM); waitpid(pid, &status, 0); pid = -1; }
    }
    if (out_read >= 0) { close(out_read); out_read = -1; }
    if (reader.joinable()) reader.join();
#endif
  }
};

static std::string sanitize_name(const std::string &name) {
  std::string out;
  for (unsigned char c : name) {
    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || c < 0x20) {
      out.push_back('_');
    } else {
      out.push_back(static_cast<char>(c));
    }
  }
  while (!out.empty() && (out.front() == '.' || out.front() == ' ')) out.erase(out.begin());
  if (out.empty()) out = "lumel-file.txt";
  return out;
}

static fs::path downloads_dir() {
#ifdef _WIN32
  PWSTR p = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &p)) && p) {
    fs::path d(p);
    CoTaskMemFree(p);
    return d / L"Lumel Learn";
  }
  wchar_t *up = nullptr;
  size_t len = 0;
  _wdupenv_s(&up, &len, L"USERPROFILE");
  fs::path d = up ? fs::path(up) / L"Downloads" : fs::current_path();
  if (up) free(up);
  return d / L"Lumel Learn";
#else
  const char *home = std::getenv("HOME");
  fs::path d = home ? fs::path(home) / "Downloads" : fs::current_path();
  return d / "Lumel Learn";
#endif
}

static std::string fs_path_utf8(const fs::path &p) {
#ifdef _WIN32
  auto u = p.u8string();
  return std::string(u.begin(), u.end());
#else
  return p.string();
#endif
}

static const char *kLoadingHtml =
    "<!doctype html><html><head><meta charset='utf-8'><title>Lumel Learn</title>"
    "<style>html,body{height:100%;margin:0;font-family:Segoe UI,system-ui,sans-serif;background:#f6f3ec;color:#24322e;}"
    ".wrap{height:100%;display:flex;align-items:center;justify-content:center;text-align:center}"
    ".card{max-width:460px;padding:32px}h1{font-size:26px;margin:0 0 10px}p{color:#5f6f69;margin:0}</style></head>"
    "<body><div class='wrap'><div class='card'><h1>Lumel Learn</h1>"
    "<p>Opening your calm learning space...</p></div></div></body></html>";

static void show_missing_webview_message() {
#ifdef _WIN32
  const wchar_t *msg =
      L"Lumel Learn needs the Microsoft Edge WebView2 Runtime to show its window.\n\n"
      L"Steps:\n"
      L"1. Open the WebView2 download page.\n"
      L"2. Install the Evergreen Bootstrapper or Evergreen Standalone Installer.\n"
      L"3. Start Lumel Learn again.\n\n"
      L"Open the download page now?";
  int r = MessageBoxW(nullptr, msg, L"Lumel Learn - WebView2 is needed", MB_YESNO | MB_ICONINFORMATION);
  if (r == IDYES) {
    ShellExecuteW(nullptr, L"open", L"https://developer.microsoft.com/microsoft-edge/webview2/", nullptr, nullptr, SW_SHOWNORMAL);
  }
#elif defined(__APPLE__)
  std::system("osascript -e 'display alert \"Lumel Learn\" message \"This Mac is missing a system web view. Update macOS, then start Lumel Learn again.\"' >/dev/null 2>&1");
  std::cerr << "Lumel Learn needs the system WebKit web view.\n";
#else
  const char *msg =
      "Lumel Learn needs the system WebKitGTK web view.\n"
      "On Debian or Ubuntu, install it with:\n"
      "  sudo apt install libwebkit2gtk-4.1-0\n"
      "On Fedora, install it with:\n"
      "  sudo dnf install webkit2gtk4.1\n"
      "Then start Lumel Learn again.\n"
      "More help: https://developer.microsoft.com/microsoft-edge/webview2/ (Windows)\n";
  std::cerr << msg;
  int rc = std::system("command -v zenity >/dev/null 2>&1 && zenity --error --title='Lumel Learn' --text='Lumel Learn needs the system WebKitGTK web view. Install libwebkit2gtk-4.1-0 (Debian/Ubuntu) or webkit2gtk4.1 (Fedora), then start Lumel Learn again.' >/dev/null 2>&1");
  (void)rc;
#endif
}

#ifdef __APPLE__
static Engine *g_mac_engine = nullptr;

static OSStatus lumel_open_docs_handler(const AppleEvent *event, AppleEvent *, SRefCon) {
  if (!g_mac_engine) return noErr;
  AEDescList docs;
  if (AEGetParamDesc(event, keyDirectObject, typeAEList, &docs) != noErr) return noErr;
  long count = 0;
  if (AECountItems(&docs, &count) == noErr) {
    for (long i = 1; i <= count; i++) {
      AEKeyword key = 0;
      DescType type = typeNull;
      Size got = 0;
      FSRef ref;
      OSStatus st = AEGetNthPtr(&docs, i, typeFSRef, &key, &type, &ref, sizeof(ref), &got);
      if (st == noErr) {
        UInt8 path[4096];
        if (FSRefMakePath(&ref, path, sizeof(path)) == noErr) {
          g_mac_engine->send_event(std::string("OPEN|") + reinterpret_cast<const char *>(path));
        }
        continue;
      }
      // Some apps or older systems send a file URL instead of an FSRef.
      UInt8 urlbuf[4096];
      Size url_len = 0;
      if (AEGetNthPtr(&docs, i, typeFileURL, &key, &type, urlbuf, sizeof(urlbuf) - 1, &url_len) == noErr && url_len > 0 && url_len < sizeof(urlbuf)) {
        urlbuf[url_len] = 0;
        CFURLRef url = CFURLCreateWithBytes(kCFAllocatorDefault, urlbuf, static_cast<CFIndex>(url_len), kCFStringEncodingUTF8, nullptr);
        if (url) {
          UInt8 path[4096];
          if (CFURLGetFileSystemRepresentation(url, true, path, sizeof(path))) {
            g_mac_engine->send_event(std::string("OPEN|") + reinterpret_cast<const char *>(path));
          }
          CFRelease(url);
        }
      }
    }
  }
  AEDisposeDesc(&docs);
  return noErr;
}
#endif

int main(int argc, char **argv) {
  std::string engine_arg;
  std::string data_dir_arg;
  std::vector<std::string> engine_args;
  bool self_engine = false;
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    if (a == "--engine-self") {
      self_engine = true;
    } else if (a == "--engine" && i + 1 < argc) {
      engine_arg = argv[++i];
    } else {
      engine_args.push_back(a);
      if (a == "--data-dir" && i + 1 < argc) engine_args.push_back(argv[++i]);
    }
  }

  fs::path exe_dir;
  std::string exe_name_utf8;
  std::string exe_full_utf8;
#ifdef _WIN32
  wchar_t exe_buf[MAX_PATH * 4];
  DWORD n = GetModuleFileNameW(nullptr, exe_buf, static_cast<DWORD>(sizeof(exe_buf) / sizeof(exe_buf[0])));
  fs::path exe_full = n > 0 ? fs::path(std::wstring(exe_buf, n)) : fs::current_path();
  exe_dir = exe_full.parent_path();
  exe_name_utf8 = fs_path_utf8(exe_full.filename());
  exe_full_utf8 = fs_path_utf8(exe_full);
  if (!self_engine && engine_arg.empty()) {
    std::error_code ec;
    fs::path rt = exe_dir / L"runtime" / L"LumelLearnEngine.exe";
    if (fs::exists(rt, ec)) {
      engine_arg = fs_path_utf8(rt);
    } else {
      engine_arg = fs_path_utf8(exe_dir / L"LumelLearnEngine.exe");
    }
  }
#else
#ifdef __APPLE__
  // macOS has no /proc. Ask dyld for the real executable path instead of
  // trusting argv[0], which Finder can set to a relative path.
  char mac_buf[4096];
  uint32_t mac_size = sizeof(mac_buf);
  if (_NSGetExecutablePath(mac_buf, &mac_size) == 0) {
    std::error_code ec;
    fs::path resolved = fs::weakly_canonical(fs::path(mac_buf), ec);
    if (ec || resolved.empty()) resolved = fs::path(mac_buf);
    exe_dir = resolved.parent_path();
    exe_name_utf8 = resolved.filename().string();
    exe_full_utf8 = fs_path_utf8(resolved);
  } else {
    fs::path p = fs::absolute(argv[0]);
    exe_dir = p.parent_path();
    exe_name_utf8 = p.filename().string();
    exe_full_utf8 = fs_path_utf8(p);
  }
#else
  char exe_buf[4096];
  ssize_t n = readlink("/proc/self/exe", exe_buf, sizeof(exe_buf) - 1);
  if (n > 0) {
    exe_buf[n] = 0;
    exe_dir = fs::path(exe_buf).parent_path();
    exe_name_utf8 = fs::path(exe_buf).filename().string();
    exe_full_utf8 = fs::path(exe_buf).string();
  } else {
    fs::path p = fs::absolute(argv[0]);
    exe_dir = p.parent_path();
    exe_name_utf8 = p.filename().string();
    exe_full_utf8 = p.string();
  }
#endif
  if (!self_engine && engine_arg.empty()) {
    std::error_code ec;
    fs::path rt = exe_dir / "runtime" / "LumelLearnEngine";
    if (fs::exists(rt, ec)) {
      engine_arg = rt.string();
    } else {
      engine_arg = (exe_dir / "LumelLearnEngine").string();
    }
  }
#endif
  if (self_engine) {
    engine_arg = exe_full_utf8;
    engine_args.push_back("--lumel-gui-engine");
  }
  if (!self_engine) {
    std::string low = exe_name_utf8;
    for (auto &ch : low) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    bool has_setup = false;
    for (auto &a : engine_args) {
      if (a == "--setup") has_setup = true;
    }
    if (!has_setup && low.find("setup") != std::string::npos) {
      engine_args.push_back("--setup");
    }
  }

  if (!fs::exists(fs::u8path(engine_arg))) {
    show_missing_webview_message();
    std::cerr << "Lumel engine was not found: " << engine_arg << "\n";
    return 1;
  }

  Engine engine;
  std::string err_log;
#ifdef _WIN32
  wchar_t tmp[MAX_PATH * 2];
  DWORD tn = GetTempPathW(static_cast<DWORD>(sizeof(tmp) / sizeof(tmp[0])), tmp);
  err_log = fs_path_utf8(fs::path(std::wstring(tmp, tn)) / L"lumel-learn-engine.log");
#else
  const char *tmpd = std::getenv("TMPDIR");
  if (!tmpd) tmpd = "/tmp";
  err_log = (fs::path(tmpd) / "lumel-learn-engine.log").string();
#endif
  std::string args_tail;
  for (auto &a : engine_args) {
    if (!args_tail.empty()) args_tail += " ";
    args_tail += "\"" + a + "\"";
  }
  bool started = false;
#ifdef _WIN32
  started = engine.start(engine_arg, args_tail, err_log);
#else
  started = engine.start(engine_arg, args_tail, engine_args);
#endif
  if (!started) {
    std::cerr << "Could not start the Lumel engine.\n";
    show_missing_webview_message();
    return 1;
  }

#ifdef __APPLE__
  g_mac_engine = &engine;
  AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments,
                        NewAEEventHandlerUPP(reinterpret_cast<AEEventHandlerProcPtr>(lumel_open_docs_handler)), 0, false);
#endif

  int exit_code = 0;
  try {
    webview::webview w(false, nullptr);
    engine.view = &w;
    w.set_title(self_engine ? "Lumel" : "Lumel Learn");
    if (self_engine) w.set_size(1024, 720, WEBVIEW_HINT_NONE);
    else w.set_size(1280, 860, WEBVIEW_HINT_NONE);
    w.init(
        "(function(){"
        "window.__lumelPlayer=null;"
        "window.__lumelAudio=function(src){try{"
        "var p=window.__lumelPlayer||(window.__lumelPlayer=new Audio());"
        "p.pause();p.src=src;p.currentTime=0;"
        "p.onended=function(){if(window.__lumelOnAudio)window.__lumelOnAudio();};"
        "var pr=p.play();if(pr&&pr.catch){pr.catch(function(e){window.__lumelToast&&window.__lumelToast('Audio could not play. '+e.message);});}"
        "}catch(e){window.__lumelToast&&window.__lumelToast('Audio error: '+e.message);}};"
        "window.__lumelStopAudio=function(){try{if(window.__lumelPlayer){window.__lumelPlayer.pause();window.__lumelPlayer.currentTime=0;}}catch(e){}};"
        "window.__lumelToast=function(msg){try{"
        "var d=document.getElementById('__lumel_toast');"
        "if(!d){d=document.createElement('div');d.id='__lumel_toast';d.style.cssText='position:fixed;left:50%;bottom:22px;transform:translateX(-50%);z-index:99999;background:#263a34;color:#fff;padding:10px 16px;border-radius:12px;font:14px system-ui,sans-serif;box-shadow:0 6px 22px rgba(0,0,0,.2);max-width:80vw';document.body.appendChild(d);}"
        "d.textContent=msg;d.style.display='block';clearTimeout(window.__lumelToastT);window.__lumelToastT=setTimeout(function(){d.style.display='none';},3200);"
        "}catch(e){}};"
        "})();");
    w.bind("lumelEvent", [&](std::string, std::string req, void *) {
      // webview sends the JS arguments as a JSON array string, for example
      // ["NAV|/studio"].  Unwrap the first string so the engine gets the
      // plain message it expects.
      std::string msg = req;
      if (!msg.empty() && msg[0] == '[') {
        std::string first = webview::json_parse(msg, "", 0);
        if (!first.empty()) msg = first;
      }
      engine.send_event(msg);
    }, nullptr);
    w.set_html(kLoadingHtml);

    engine.reader = std::thread([&]() {
      std::string line;
      while (engine.next_line(line)) {
        if (line.rfind("PAGE ", 0) == 0) {
          std::string html = b64decode(line.substr(5));
          w.dispatch([&w, html = std::move(html)]() { w.set_html(html); });
        } else if (line.rfind("TITLE ", 0) == 0) {
          std::string title = line.substr(6);
          w.dispatch([&w, title]() { w.set_title(title); });
        } else if (line.rfind("AUDIO ", 0) == 0) {
          size_t sp = line.find(' ', 6);
          std::string mime = sp == std::string::npos ? "audio/wav" : line.substr(6, sp - 6);
          std::string path = sp == std::string::npos ? line.substr(6) : line.substr(sp + 1);
          std::string bytes;
          if (read_file_bytes(path, bytes)) {
            std::string js = "window.__lumelAudio && window.__lumelAudio('data:" + mime + ";base64," + b64encode(bytes) + "')";
            w.dispatch([&w, js = std::move(js)]() { w.eval(js); });
          } else {
            std::string js = "window.__lumelToast && window.__lumelToast('The audio file could not be found.')";
            w.dispatch([&w, js]() { w.eval(js); });
          }
        } else if (line.rfind("STOPAUDIO", 0) == 0) {
          w.dispatch([&w]() { w.eval("window.__lumelStopAudio && window.__lumelStopAudio()"); });
        } else if (line.rfind("TOAST ", 0) == 0) {
          std::string msg = json_escape(line.substr(6));
          std::string js = "window.__lumelToast && window.__lumelToast('" + msg + "')";
          w.dispatch([&w, js = std::move(js)]() { w.eval(js); });
        } else if (line.rfind("SAVE ", 0) == 0) {
          // SAVE <name> <base64>
          std::string rest = line.substr(5);
          size_t sp = rest.find(' ');
          std::string name = sanitize_name(sp == std::string::npos ? rest : rest.substr(0, sp));
          std::string b64 = sp == std::string::npos ? "" : rest.substr(sp + 1);
          std::string bytes = b64decode(b64);
          fs::path dir = downloads_dir();
          std::error_code ec;
          fs::create_directories(dir, ec);
          fs::path full = dir / fs::u8path(name);
          std::ofstream f(full, std::ios::binary | std::ios::trunc);
          if (f) {
            f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            f.close();
            engine.send_event("SAVED|" + name + "|" + fs_path_utf8(full));
          } else {
            engine.send_event("SAVEFAIL|" + name);
          }
        } else if (line.rfind("EXIT", 0) == 0) {
          break;
        }
      }
      w.dispatch([&w]() { w.terminate(); });
    });

    w.run();
#ifdef __APPLE__
    g_mac_engine = nullptr;
#endif
    engine.stop();
  } catch (const std::exception &e) {
    std::cerr << "Lumel window error: " << e.what() << "\n";
    engine.stop();
    show_missing_webview_message();
    exit_code = 1;
  }
  return exit_code;
}
