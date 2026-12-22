#!/usr/bin/env python3
"""Build and run the same workloads in Lumel, Rust, C++, and Goose.

Usage:
    python benchmarks/run_benchmarks.py [--runs 5] [--tasks loop,strings]
        [--goose path/to/goose.exe] [--out path/to/results.md]

Environment:
    GOOSE_EXE    path to the Goose compiler (or --goose)
    LUMEL2_EXE   path to the 2.0 core compiler (default build/v2/lumel2.exe)
    LUMEL_VCVARS path to vcvars64.bat for MSVC C++ builds

All four programs for a task must print the same first-line checksum.
Time is whole-process wall time; peak working set is sampled from the OS
(GetProcessMemoryInfo on Windows, /proc/<pid>/status VmHWM on Linux).
"""
import argparse
import ctypes
import json
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BENCH = os.path.join(ROOT, "benchmarks")
BUILD = os.path.join(ROOT, "build", "benchmarks")
LUMEL2 = os.environ.get("LUMEL2_EXE", os.path.join(ROOT, "build", "v2", "lumel2.exe"))

TASKS = [
    ("loop", ["lml", "rs", "cpp", "goose"]),
    ("strings", ["lml", "rs", "cpp", "goose"]),
    ("records", ["lml", "rs", "cpp", "goose"]),
    ("churn", ["lml", "rs", "cpp", "goose"]),
    ("cycles", ["lml", "rs", "cpp"]),
]
LANGS = {
    "lml": "Lumel 2.0",
    "rs": "Rust (rustc -O)",
    "cpp": "C++ (MSVC /O2)",
    "goose": "Goose v2026.6",
    "rattle": "Rattle (optional, unproved)",
}
def load_expected():
    """Read task checksums from benchmarks/expected-checksums.txt."""
    out = {}
    path = os.path.join(BENCH, "expected-checksums.txt")
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split()
            if len(parts) >= 2:
                out[parts[0]] = parts[1]
    return out


EXPECTED = load_expected()

IS_WIN = os.name == "nt"


def run_cmd(cmd, cwd=None, stdin_data=None, timeout=300):
    return subprocess.run(cmd, cwd=cwd, input=stdin_data, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, timeout=timeout)


def find_vcvars():
    env = os.environ.get("LUMEL_VCVARS")
    if env and os.path.exists(env):
        return env
    candidates = [
        r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat",
        r"C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat",
        r"C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat",
        r"C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat",
        r"C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat",
        r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat",
    ]
    for c in candidates:
        if os.path.exists(c):
            return c
    return None


def find_tool(name, env_var=None):
    if env_var and os.environ.get(env_var):
        p = os.environ[env_var]
        if os.path.exists(p):
            return p
    p = shutil.which(name)
    return p


def compile_source(task, ext, workdir, tools):
    """Compile benchmarks/<task>/<task>.<ext> into workdir/<task>_<ext>.exe."""
    src_ext = "rs" if ext == "rattle" else ext
    src = os.path.join(BENCH, task, task + "." + src_ext)
    if not os.path.exists(src):
        return None
    os.makedirs(workdir, exist_ok=True)
    # Copy the source next to the output so relative imports, Rattle's dialect
    # (.rs) and Goose's "exe beside the source" rule work the same way for
    # every language.
    local_src = os.path.join(workdir, task + ("_rattle" if ext == "rattle" else "") + "." + src_ext)
    shutil.copyfile(src, local_src)
    t0 = time.perf_counter()
    if ext == "lml":
        exe = os.path.join(workdir, task + "_lml.exe" if IS_WIN else task + "_lml")
        r = run_cmd([tools["lumel"], "build", local_src, "-o", exe])
    elif ext == "rs":
        exe = os.path.join(workdir, task + "_rs.exe" if IS_WIN else task + "_rs")
        r = run_cmd([tools["rustc"], "-O", local_src, "-o", exe])
    elif ext == "cpp":
        exe = os.path.join(workdir, task + "_cpp.exe" if IS_WIN else task + "_cpp")
        if IS_WIN:
            vc = tools.get("vcvars")
            if not vc:
                return {"error": "vcvars64.bat not found (set LUMEL_VCVARS)"}
            bat = os.path.join(workdir, "build_cpp.bat")
            with open(bat, "w", newline="") as f:
                f.write("@echo off\r\n")
                f.write('call "%s" >nul 2>nul\r\n' % vc)
                f.write('cl /nologo /O2 /EHsc /std:c++17 "%s" /Fe:"%s" /Fo:"%s"\r\n' % (local_src, exe, os.path.join(workdir, task + "_cpp.obj")))
                f.write("exit /b %errorlevel%\r\n")
            r = run_cmd(["cmd.exe", "/c", bat])
        else:
            r = run_cmd([os.environ.get("CXX", "g++"), "-O2", "-std=c++17", local_src, "-o", exe])
    elif ext == "goose":
        exe = os.path.join(workdir, task + ".exe" if IS_WIN else task)
        if not tools.get("goose"):
            return None
        r = run_cmd([tools["goose"], "build", local_src], cwd=workdir)
        if r.returncode == 0 and not os.path.exists(exe):
            # Goose may name the executable after the source stem.
            cand = os.path.join(workdir, task + ".exe" if IS_WIN else task)
            if os.path.exists(cand):
                exe = cand
    elif ext == "rattle":
        # Rattle supports a Rust dialect (.rs files). Building it needs an
        # x86-64 Linux machine and a bootstrapped Rattle compiler; no prebuilt
        # binary exists. Supply a wrapper command with RATTLE_BUILD_CMD, for
        # example: RATTLE_BUILD_CMD='rattle build --unproved --output {out} {src}'
        tpl = tools.get("rattle_cmd")
        if not tpl:
            return None
        exe = os.path.join(workdir, task + "_rattle" + (".exe" if IS_WIN else ""))
        cmd = tpl.replace("{src}", local_src).replace("{out}", exe).replace("{name}", task + "_rattle")
        r = subprocess.run(cmd, cwd=workdir, shell=True, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, timeout=1800)
    else:
        return None
    dt_ms = (time.perf_counter() - t0) * 1000.0
    if r.returncode != 0 or not os.path.exists(exe):
        return {"error": (r.stdout + r.stderr).decode("utf-8", "replace")[-800:], "compile_ms": dt_ms}
    return {"exe": exe, "compile_ms": dt_ms}


class PROCESS_MEMORY_COUNTERS(ctypes.Structure):
    _fields_ = [
        ("cb", ctypes.c_ulong),
        ("PageFaultCount", ctypes.c_ulong),
        ("PeakWorkingSetSize", ctypes.c_size_t),
        ("WorkingSetSize", ctypes.c_size_t),
        ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
        ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
        ("PagefileUsage", ctypes.c_size_t),
        ("PeakPagefileUsage", ctypes.c_size_t),
    ]


if IS_WIN:
    _psapi = ctypes.WinDLL("psapi")
    _psapi.GetProcessMemoryInfo.argtypes = [ctypes.c_void_p, ctypes.POINTER(PROCESS_MEMORY_COUNTERS), ctypes.c_ulong]
    _psapi.GetProcessMemoryInfo.restype = ctypes.c_int

    def peak_ws_kb(handle):
        pmc = PROCESS_MEMORY_COUNTERS()
        pmc.cb = ctypes.sizeof(pmc)
        if not _psapi.GetProcessMemoryInfo(ctypes.c_void_p(int(handle)), ctypes.byref(pmc), pmc.cb):
            return 0
        return int(pmc.PeakWorkingSetSize // 1024)


def run_peak(exe, cwd):
    """Run exe, return (rc, stdout, stderr, wall_ms, peak_ws_kb)."""
    t0 = time.perf_counter()
    if IS_WIN:
        proc = subprocess.Popen([exe], cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        peak = 0
        while proc.poll() is None:
            try:
                peak = max(peak, peak_ws_kb(proc._handle))
            except Exception:
                pass
            time.sleep(0.001)
        out, err = proc.communicate()
        wall = (time.perf_counter() - t0) * 1000.0
        return proc.returncode, out, err, wall, peak
    # POSIX fallback: /proc/<pid>/status VmHWM
    proc = subprocess.Popen([exe], cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    peak = 0
    while proc.poll() is None:
        try:
            with open("/proc/%d/status" % proc.pid) as f:
                for line in f:
                    if line.startswith("VmHWM:"):
                        peak = max(peak, int(line.split()[1]))
                        break
        except Exception:
            pass
        time.sleep(0.001)
    out, err = proc.communicate()
    wall = (time.perf_counter() - t0) * 1000.0
    return proc.returncode, out, err, wall, peak


def cpu_name():
    if IS_WIN:
        try:
            out = subprocess.run(["wmic", "cpu", "get", "name"], capture_output=True, text=True).stdout
            lines = [l.strip() for l in out.splitlines() if l.strip() and l.strip() != "Name"]
            if lines:
                return lines[0]
        except Exception:
            pass
    return platform.processor() or "unknown CPU"


def tool_versions(tools):
    v = {}
    for key, cmd in (("lumel", [tools["lumel"], "version"]), ("rustc", [tools["rustc"], "--version"]), ("goose", [tools["goose"], "version"])):
        try:
            r = run_cmd(cmd)
            v[key] = (r.stdout + r.stderr).decode("utf-8", "replace").strip().splitlines()[0]
        except Exception:
            v[key] = "not found"
    if IS_WIN and tools.get("vcvars"):
        v["cpp"] = "MSVC cl /O2 /EHsc /std:c++17"
    else:
        v["cpp"] = os.environ.get("CXX", "g++") + " -O2 -std=c++17"
    return v


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--runs", type=int, default=5)
    ap.add_argument("--warmup", type=int, default=1)
    ap.add_argument("--tasks", default="")
    ap.add_argument("--goose", default="")
    ap.add_argument("--out", default=os.path.join(BUILD, "results.md"))
    ap.add_argument("--json", default=os.path.join(BUILD, "results.json"))
    args = ap.parse_args()

    tools = {
        "lumel": os.environ.get("LUMEL2_EXE", LUMEL2),
        "rustc": find_tool("rustc"),
        "goose": args.goose or find_tool("goose", "GOOSE_EXE"),
        "vcvars": find_vcvars() if IS_WIN else None,
        "rattle_cmd": os.environ.get("RATTLE_BUILD_CMD", ""),
    }
    if not os.path.exists(tools["lumel"]):
        print("missing Lumel compiler: %s (run tools/build_v2.bat first)" % tools["lumel"])
        return 1
    if not tools["rustc"]:
        print("missing rustc on PATH")
        return 1
    if not tools["goose"]:
        print("warning: Goose compiler not found (set GOOSE_EXE); Goose rows will be skipped")
    if IS_WIN and not tools["vcvars"]:
        print("warning: vcvars64.bat not found (set LUMEL_VCVARS); C++ rows will be skipped")
    wanted = [t.strip() for t in args.tasks.split(",") if t.strip()]
    results = {}
    for task, exts in TASKS:
        if wanted and task not in wanted:
            continue
        if tools.get("rattle_cmd"):
            exts = list(exts) + ["rattle"]
        workdir = os.path.join(BUILD, task)
        row = {}
        for ext in exts:
            c = compile_source(task, ext, workdir, tools)
            if c is None:
                row[ext] = {"skipped": True}
                continue
            if "error" in c:
                row[ext] = {"error": c["error"], "compile_ms": c.get("compile_ms", 0)}
                print("BUILDFAIL %s/%s: %s" % (task, ext, c["error"].splitlines()[-1] if c["error"] else "?"))
                continue
            exe = c["exe"]
            for _ in range(args.warmup):
                run_peak(exe, workdir)
            times = []
            peaks = []
            checksum = None
            err_text = ""
            for _ in range(args.runs):
                rc, out, err, wall, peak = run_peak(exe, workdir)
                if rc != 0:
                    err_text = (out + err).decode("utf-8", "replace")[-400:]
                    break
                text = out.decode("utf-8", "replace").replace("\r\n", "\n").strip()
                first = text.splitlines()[0] if text else ""
                if checksum is None:
                    checksum = first
                elif first != checksum:
                    err_text = "checksum changed between runs: %r vs %r" % (checksum, first)
                    break
                times.append(wall)
                peaks.append(peak)
            if err_text or not times:
                row[ext] = {"error": err_text or "no successful run", "compile_ms": c["compile_ms"]}
                print("RUNFAIL %s/%s: %s" % (task, ext, err_text))
                continue
            want = EXPECTED.get(task)
            ok = (checksum == want) if want else True
            if not ok:
                print("CHECKSUM %s/%s: got %r want %r" % (task, ext, checksum, want))
            row[ext] = {
                "checksum": checksum,
                "correct": ok,
                "best_ms": round(min(times), 2),
                "median_ms": round(sorted(times)[len(times) // 2], 2),
                "peak_mb": round(max(peaks) / 1024.0, 2) if peaks else 0.0,
                "binary_kb": round(os.path.getsize(exe) / 1024.0, 1),
                "compile_ms": round(c["compile_ms"], 1),
                "source_bytes": os.path.getsize(os.path.join(BENCH, task, task + "." + ext)),
            }
            print("%-8s %-5s best=%8.2f ms  peak=%7.2f MB  bin=%6.1f KB  compile=%7.1f ms  out=%s" % (
                task, ext, row[ext]["best_ms"], row[ext]["peak_mb"], row[ext]["binary_kb"], row[ext]["compile_ms"], checksum))
        results[task] = row

    versions = tool_versions(tools)
    lines = []
    lines.append("# Lumel benchmark results")
    lines.append("")
    lines.append("- Date: %s" % time.strftime("%Y-%m-%d %H:%M:%S"))
    lines.append("- Machine: %s, %s, %d logical CPUs" % (platform.system(), cpu_name(), os.cpu_count() or 0))
    lines.append("- Python: %s" % platform.python_version())
    for k, v in versions.items():
        lines.append("- %s: %s" % (k, v))
    lines.append("- Runs: best of %d after %d warm-up; peak working set is the OS peak for the process" % (args.runs, args.warmup))
    lines.append("")
    for task, row in results.items():
        lines.append("## %s" % task)
        lines.append("")
        lines.append("| Language | Time best (ms) | Time median (ms) | Peak memory (MB) | Binary (KB) | Build (ms) | Source (bytes) | Checksum |")
        lines.append("| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |")
        for ext in ("lml", "rs", "cpp", "goose", "rattle"):
            if ext not in row:
                continue
            r = row[ext]
            if r.get("skipped"):
                lines.append("| %s | skipped | | | | | | |" % LANGS[ext])
            elif "error" in r:
                lines.append("| %s | build/run failed | | | | | | |" % LANGS[ext])
            else:
                lines.append("| %s | %.2f | %.2f | %.2f | %.1f | %.1f | %d | %s |" % (
                    LANGS[ext], r["best_ms"], r["median_ms"], r["peak_mb"], r["binary_kb"],
                    r["compile_ms"], r["source_bytes"], r["checksum"]))
        lines.append("")
    text = "\n".join(lines) + "\n"
    os.makedirs(BUILD, exist_ok=True)
    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    with open(args.json, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"versions": versions, "results": results}, f, indent=2)
    print("wrote %s" % args.out)
    # Fail the run if any measured program had a wrong checksum or an error.
    bad = 0
    for task, row in results.items():
        for ext, r in row.items():
            if not r.get("skipped") and ("error" in r or not r.get("correct", False)):
                bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
