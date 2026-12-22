// Lumel 2.0.0 extension for VS Code and VS Code-compatible editors.
// Adds syntax support, snippets, error checks, and a Build and Run command.

const vscode = require('vscode');
const cp = require('child_process');
const fs = require('fs');
const os = require('os');
const path = require('path');

let output;
let diagnostics;
let statusBar;
const terminalExes = new Map();
const checkSeq = new Map();

function activate(context) {
  output = vscode.window.createOutputChannel('Lumel');
  diagnostics = vscode.languages.createDiagnosticCollection('lumel');
  statusBar = vscode.window.createStatusBarItem(vscode.StatusBarAlignment.Left, 100);
  statusBar.text = '$(play) Run Lumel';
  statusBar.tooltip = 'Build and run this .lml file';
  statusBar.command = 'lumel.run';

  context.subscriptions.push(output, diagnostics, statusBar);
  context.subscriptions.push(
    vscode.commands.registerCommand('lumel.run', runFile),
    vscode.commands.registerCommand('lumel.check', checkFile),
    vscode.commands.registerCommand('lumel.chooseCompiler', chooseCompiler)
  );
  context.subscriptions.push(
    vscode.window.onDidChangeActiveTextEditor(updateStatusBar),
    vscode.workspace.onDidOpenTextDocument(updateStatusBar),
    vscode.workspace.onDidSaveTextDocument((doc) => {
      if (!isLumelDocument(doc)) return;
      const cfg = vscode.workspace.getConfiguration('lumel', doc.uri);
      if (cfg.get('checkOnSave', true)) checkDocument(doc, true);
    }),
    vscode.window.onDidCloseTerminal((terminal) => {
      const exe = terminalExes.get(terminal);
      if (exe) {
        terminalExes.delete(terminal);
        cleanupExe(exe);
      }
    })
  );
  updateStatusBar();
}

function deactivate() {
  for (const exe of terminalExes.values()) cleanupExe(exe);
  terminalExes.clear();
}

function isLumelDocument(doc) {
  if (!doc) return false;
  return doc.languageId === 'lumel' || (doc.fileName || '').toLowerCase().endsWith('.lml');
}

function updateStatusBar() {
  if (!statusBar) return;
  const editor = vscode.window.activeTextEditor;
  if (editor && isLumelDocument(editor.document)) statusBar.show();
  else statusBar.hide();
}

function isFile(p) {
  try {
    return fs.statSync(p).isFile();
  } catch (e) {
    return false;
  }
}

function expandWorkspace(text, uri) {
  if (!text.includes('${workspaceFolder}')) return text;
  let root = '';
  if (uri) {
    const folder = vscode.workspace.getWorkspaceFolder(uri);
    if (folder) root = folder.uri.fsPath;
  }
  if (!root && vscode.workspace.workspaceFolders && vscode.workspace.workspaceFolders.length > 0) {
    root = vscode.workspace.workspaceFolders[0].uri.fsPath;
  }
  return text.split('${workspaceFolder}').join(root);
}

function resolveCompiler(uri) {
  const cfg = vscode.workspace.getConfiguration('lumel', uri);
  const configured = (cfg.get('compilerPath') || '').trim();
  if (configured) return expandWorkspace(configured, uri);

  const exeName = process.platform === 'win32' ? 'lumel.exe' : 'lumel';
  const candidates = [];
  if (process.env.LUMEL_EXE) candidates.push(process.env.LUMEL_EXE);
  for (const folder of vscode.workspace.workspaceFolders || []) {
    const root = folder.uri.fsPath;
    candidates.push(path.join(root, 'build', 'v2', 'lumel2.exe'));
    candidates.push(path.join(root, 'build', 'v2', 'lumel2'));
    candidates.push(path.join(root, 'bin', 'lumel.exe'));
    candidates.push(path.join(root, 'bin', 'lumel'));
  }
  if (process.platform === 'win32' && process.env.LOCALAPPDATA) {
    candidates.push(path.join(process.env.LOCALAPPDATA, 'Programs', 'LUMEL', 'bin', 'lumel.exe'));
  }
  if (os.homedir()) {
    candidates.push(path.join(os.homedir(), '.lumel', 'bin', exeName));
    candidates.push(path.join(os.homedir(), '.local', 'bin', 'lumel'));
  }
  for (const candidate of candidates) {
    if (isFile(candidate)) return candidate;
  }
  return exeName;
}

function getActiveFile(saveFirst) {
  return (async () => {
    const editor = vscode.window.activeTextEditor;
    if (!editor) {
      vscode.window.showErrorMessage('Lumel: open a .lml file first.');
      return null;
    }
    const doc = editor.document;
    if (!isLumelDocument(doc)) {
      vscode.window.showErrorMessage('Lumel: the open file is not a .lml file.');
      return null;
    }
    if (doc.isUntitled) {
      vscode.window.showErrorMessage('Lumel: save the .lml file first.');
      return null;
    }
    if (saveFirst && doc.isDirty) {
      const saved = await doc.save();
      if (!saved) return null;
    }
    return doc;
  })();
}

function spawnCompiler(compiler, args, cwd) {
  return new Promise((resolve) => {
    let child;
    try {
      child = cp.spawn(compiler, args, { cwd: cwd, windowsHide: true, shell: false });
    } catch (err) {
      resolve({ code: -1, stdout: '', stderr: '', spawnError: err });
      return;
    }
    let stdout = '';
    let stderr = '';
    let spawnError = null;
    let done = false;
    const finish = (code) => {
      if (done) return;
      done = true;
      resolve({ code: typeof code === 'number' ? code : -1, stdout: stdout, stderr: stderr, spawnError: spawnError });
    };
    child.stdout.on('data', (d) => { stdout += d.toString('utf8'); });
    child.stderr.on('data', (d) => { stderr += d.toString('utf8'); });
    child.on('error', (err) => { spawnError = err; finish(-1); });
    child.on('close', (code) => finish(code === null ? -1 : code));
  });
}

function parseErrors(text) {
  const errors = [];
  for (const raw of (text || '').split(/\r?\n/)) {
    const line = raw.trim();
    if (!line) continue;
    let num = 0;
    let message = line;
    let m = /^(.*?):(\d+):(\d+):\s*(?:error:\s*)?(.*)$/.exec(line);
    if (m) {
      num = parseInt(m[2], 10);
      message = m[4] || line;
    } else {
      m = /\bnear line\s+(\d+)\b/i.exec(line);
      if (m) {
        num = parseInt(m[1], 10);
      } else {
        m = /^Line\s+(\d+):\s*(.*)$/i.exec(line);
        if (m) {
          num = parseInt(m[1], 10);
          message = m[2] || line;
        } else {
          m = /\bline\s+(\d+)\b/i.exec(line);
          if (m) num = parseInt(m[1], 10);
        }
      }
    }
    message = message.replace(/^lumel:\s*/i, '').trim();
    if (num >= 1) errors.push({ line: num, message: message || 'There is a mistake here.' });
  }
  return errors;
}

function publishErrors(doc, errors) {
  if (!doc || !diagnostics) return;
  diagnostics.delete(doc.uri);
  if (!errors || errors.length === 0) return;
  const list = [];
  for (const err of errors) {
    const index = Math.min(Math.max(0, err.line - 1), Math.max(0, doc.lineCount - 1));
    const lineLen = index < doc.lineCount ? doc.lineAt(index).text.length : 0;
    const range = new vscode.Range(index, 0, index, Math.max(1, lineLen));
    const diag = new vscode.Diagnostic(range, err.message, vscode.DiagnosticSeverity.Error);
    diag.source = 'lumel';
    list.push(diag);
  }
  diagnostics.set(doc.uri, list);
}

function messageFromOutput(text) {
  const lines = (text || '').split(/\r?\n/).map((l) => l.trim()).filter((l) => l.length > 0);
  for (const line of lines) {
    if (/^(lumel:|line\s+\d+:|.*near line\s+\d+)/i.test(line)) return line;
  }
  return lines.length ? lines[0] : '';
}

async function handleSpawnError(err, compiler, quiet) {
  if (!err) return;
  const missing = err.code === 'ENOENT' || err.code === 'EACCES';
  if (quiet && missing) return;
  if (missing) {
    const pick = 'Choose Lumel compiler';
    const action = await vscode.window.showErrorMessage(
      'Lumel: I could not find the compiler at "' + compiler + '". Set "lumel.compilerPath" in Settings, or choose the Lumel compiler.',
      pick
    );
    if (action === pick) vscode.commands.executeCommand('lumel.chooseCompiler');
    return;
  }
  if (!quiet) vscode.window.showErrorMessage('Lumel: the compiler could not start. ' + err.message);
}

async function checkDocument(doc, quiet) {
  const compiler = resolveCompiler(doc.uri);
  const filePath = doc.uri.fsPath;
  const key = doc.uri.toString ? doc.uri.toString() : filePath;
  const seq = (checkSeq.get(key) || 0) + 1;
  checkSeq.set(key, seq);
  const result = await spawnCompiler(compiler, ['check', filePath], path.dirname(filePath));
  if (checkSeq.get(key) !== seq) return false;
  if (result.spawnError) {
    publishErrors(doc, []);
    await handleSpawnError(result.spawnError, compiler, quiet);
    return false;
  }
  const combined = ((result.stderr || '') + '\n' + (result.stdout || '')).trim();
  if (result.code === 0) {
    publishErrors(doc, []);
    if (!quiet) {
      output.appendLine('Lumel check: no mistakes found in ' + path.basename(filePath) + '.');
      vscode.window.showInformationMessage('Lumel: No mistakes found.');
    }
    return true;
  }
  const errors = parseErrors(combined);
  publishErrors(doc, errors);
  if (combined) output.appendLine(combined);
  if (!quiet) output.show(true);
  if (!quiet) {
    vscode.window.showErrorMessage(
      messageFromOutput(combined) || 'Lumel found a mistake in this file. See the Lumel output panel.'
    );
  }
  return false;
}

async function checkFile() {
  const doc = await getActiveFile(true);
  if (!doc) return;
  await checkDocument(doc, false);
}

async function runFile() {
  const doc = await getActiveFile(true);
  if (!doc) return;
  const compiler = resolveCompiler(doc.uri);
  const filePath = doc.uri.fsPath;
  const dir = path.dirname(filePath);
  const tempExe = path.join(
    os.tmpdir(),
    'lumel-run-' + process.pid + '-' + Date.now() + '-' + Math.floor(Math.random() * 100000) + (process.platform === 'win32' ? '.exe' : '')
  );

  diagnostics.delete(doc.uri);
  output.show(true);
  output.appendLine('');
  output.appendLine('> lumel build ' + filePath);

  const build = await spawnCompiler(compiler, ['build', filePath, '-o', tempExe, '--wait'], dir);
  if (build.spawnError) {
    cleanupExe(tempExe);
    await handleSpawnError(build.spawnError, compiler, false);
    return;
  }
  const combined = ((build.stderr || '') + '\n' + (build.stdout || '')).trim();
  if (build.code !== 0) {
    if (combined) output.appendLine(combined);
    publishErrors(doc, parseErrors(combined));
    vscode.window.showErrorMessage(
      messageFromOutput(combined) || 'Lumel could not build this file. See the Lumel output panel.'
    );
    cleanupExe(tempExe);
    const script = createPauseScript('Lumel build failed:\n' + (combined || 'See the Lumel output panel.'));
    if (script) {
      const failTerminal = vscode.window.createTerminal({
        name: 'Lumel: ' + path.basename(filePath),
        shellPath: process.platform === 'win32' ? 'cmd.exe' : '/bin/sh',
        shellArgs: process.platform === 'win32' ? ['/d', '/c', script] : [script],
        cwd: dir
      });
      terminalExes.set(failTerminal, script);
      failTerminal.show(false);
    }
    return;
  }
  publishErrors(doc, []);
  output.appendLine('Build ok. Running in the terminal.');

  const terminal = vscode.window.createTerminal({
    name: 'Lumel: ' + path.basename(filePath),
    shellPath: tempExe,
    cwd: dir,
    isTransient: true,
    iconPath: new vscode.ThemeIcon('play')
  });
  terminalExes.set(terminal, tempExe);
  terminal.show(false);
}

async function chooseCompiler() {
  const options = {
    canSelectFiles: true,
    canSelectMany: false,
    title: 'Choose Lumel compiler',
    openLabel: 'Use this Lumel compiler'
  };
  if (process.platform === 'win32') options.filters = { Programs: ['exe'] };
  const picked = await vscode.window.showOpenDialog(options);
  if (!picked || picked.length === 0) return;
  const target = picked[0].fsPath;
  const cfg = vscode.workspace.getConfiguration('lumel');
  await cfg.update('compilerPath', target, vscode.ConfigurationTarget.Global);
  const test = await spawnCompiler(target, ['version'], path.dirname(target));
  if (test.spawnError || test.code !== 0) {
    vscode.window.showWarningMessage('Lumel: I saved the path, but this program did not answer "version". Check that it is the Lumel 2.0.0 compiler.');
    return;
  }
  const version = (test.stdout || '').trim();
  vscode.window.showInformationMessage('Lumel: Using ' + target + (version ? ' (' + version + ')' : ''));
}

function createPauseScript(lines) {
  try {
    const id = 'lumel-pause-' + process.pid + '-' + Date.now() + '-' + Math.floor(Math.random() * 100000);
    if (process.platform === 'win32') {
      const p = path.join(os.tmpdir(), id + '.cmd');
      const body = ['@echo off', 'echo ' + String(lines).replace(/\r?\n/g, '\r\necho '), 'echo.', 'echo Press Enter to close.', 'pause >nul', ''].join('\r\n');
      fs.writeFileSync(p, body, 'utf8');
      return p;
    }
    const p = path.join(os.tmpdir(), id + '.sh');
    const safe = String(lines).replace(/\\/g, '\\\\').replace(/"/g, '\\"').replace(/\r?\n/g, '\\n');
    const body = 'printf "' + safe + '\\n\\n"\nprintf "Press Enter to close.\\n"\nread _\n';
    fs.writeFileSync(p, body, 'utf8');
    try { fs.chmodSync(p, 0o755); } catch (e) {}
    return p;
  } catch (e) {
    return null;
  }
}

function cleanupExe(p) {
  try {
    fs.unlinkSync(p);
  } catch (e) {
    // The file may not exist, or Windows may still hold it for a moment.
  }
}

module.exports = { activate, deactivate };
