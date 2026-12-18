@echo off
setlocal
set "ROOT=%~dp0"
set "TMP=%ROOT%build_tmp"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if defined LUMEL_VCVARS set "VCVARS=%LUMEL_VCVARS%"
call "%VCVARS%" >nul
if errorlevel 1 exit /b 1
if not exist "%TMP%" mkdir "%TMP%"
copy /Y "%ROOT%runtime\runtime_core.h" "%TMP%\runtime_core.h" >nul
if errorlevel 1 exit /b 1
cl /nologo /TC /std:c11 /O2 /Fo:"%TMP%\\" /Fe:"%TMP%\seed.exe" "%ROOT%seed.c"
if errorlevel 1 exit /b 1
del "%TMP%\seed.obj" >nul 2>nul
echo built build_tmp\seed.exe
if exist "%ROOT%windows\lumel.rc" (
  cd /d "%ROOT%"
  rc /nologo /fo "%TMP%\lumel.res" "%ROOT%windows\lumel.rc"
  if errorlevel 1 exit /b 1
  echo built build_tmp\lumel.res
)
