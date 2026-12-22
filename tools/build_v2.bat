@echo off
setlocal EnableExtensions
cd /d "%~dp0.."
set "ARCH=%~1"
if "%ARCH%"=="" set "ARCH=x64"
if /i not "%ARCH%"=="x64" if /i not "%ARCH%"=="x86" if /i not "%ARCH%"=="arm64" (
  echo Use: tools\build_v2.bat [x64^|x86^|arm64]
  exit /b 2
)
if not exist build\v2 mkdir build\v2
if not exist build\v2\obj-%ARCH% mkdir build\v2\obj-%ARCH%
python tools\embed_v2.py
if errorlevel 1 exit /b 1

set "OUT=build\v2\lumel2.exe"
if /i "%ARCH%"=="x86" set "OUT=build\v2\lumel2-x86.exe"
if /i "%ARCH%"=="arm64" set "OUT=build\v2\lumel2-arm64.exe"

set "VCVARS=%LUMEL_VCVARS%"
if defined VCVARS goto have_vcvars

set "VSROOT="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT for %%D in (
  "%ProgramFiles%\Microsoft Visual Studio\18\Community"
  "%ProgramFiles%\Microsoft Visual Studio\18\Professional"
  "%ProgramFiles%\Microsoft Visual Studio\18\Enterprise"
  "%ProgramFiles%\Microsoft Visual Studio\18\BuildTools"
  "%ProgramFiles%\Microsoft Visual Studio\2022\Community"
  "%ProgramFiles%\Microsoft Visual Studio\2022\Professional"
  "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise"
  "%ProgramFiles%\Microsoft Visual Studio\2022\BuildTools"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools"
) do if not defined VSROOT if exist "%%~D\VC\Auxiliary\Build\vcvarsall.bat" set "VSROOT=%%~D"
if not defined VSROOT (
  echo Could not find Visual Studio. Set LUMEL_VCVARS to the full path of a vcvars script.
  exit /b 1
)
set "VSBLD=%VSROOT%\VC\Auxiliary\Build"

set "HOSTARCH=%PROCESSOR_ARCHITECTURE%"
if /i "%HOSTARCH%"=="AMD64" set "HOSTARCH=x64"
if /i "%HOSTARCH%"=="x86" if defined PROCESSOR_ARCHITEW6432 set "HOSTARCH=%PROCESSOR_ARCHITEW6432%"
if /i "%HOSTARCH%"=="AMD64" set "HOSTARCH=x64"
if /i "%HOSTARCH%"=="ARM64" set "HOSTARCH=arm64"

if /i "%HOSTARCH%"=="x64" (
  if /i "%ARCH%"=="x86" (set "VCVARS_FILE=vcvarsamd64_x86.bat") else if /i "%ARCH%"=="arm64" (set "VCVARS_FILE=vcvarsamd64_arm64.bat") else (set "VCVARS_FILE=vcvars64.bat")
) else if /i "%HOSTARCH%"=="arm64" (
  if /i "%ARCH%"=="x86" (set "VCVARS_FILE=vcvarsarm64_x86.bat") else if /i "%ARCH%"=="x64" (set "VCVARS_FILE=vcvarsarm64_amd64.bat") else (set "VCVARS_FILE=vcvarsarm64.bat")
) else (
  if /i "%ARCH%"=="x64" (set "VCVARS_FILE=vcvarsx86_amd64.bat") else if /i "%ARCH%"=="arm64" (set "VCVARS_FILE=vcvarsx86_arm64.bat") else (set "VCVARS_FILE=vcvars32.bat")
)
set "VCVARS=%VSBLD%\%VCVARS_FILE%"
if not exist "%VCVARS%" (
  echo Could not find %VCVARS%. Install the MSVC tools for %ARCH%, or set LUMEL_VCVARS.
  exit /b 1
)

:have_vcvars
call "%VCVARS%" >nul 2>nul
if errorlevel 1 exit /b 1
cl /nologo /TC /std:c11 /O2 /W3 /D_CRT_SECURE_NO_WARNINGS /I build\v2 /Fe:%OUT% /Fo:build\v2\obj-%ARCH%\ compiler\v2\util.c compiler\v2\inflate.c compiler\v2\lexer.c compiler\v2\parse_util.c compiler\v2\parse_expr.c compiler\v2\parse_stmt.c compiler\v2\codegen.c compiler\v2\gen_expr.c compiler\v2\cli.c compiler\v2\pkg.c compiler\v2\main.c
exit /b %errorlevel%
