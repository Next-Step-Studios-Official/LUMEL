@echo off
rem Build the native Lumel Learn window host on Windows with MSVC.
rem Usage: build.bat [output.exe]
setlocal
cd /d "%~dp0"
set OUT=%~1
if "%OUT%"=="" set OUT=host.exe
set OBJ=%~dp0host.obj
if not "%~1"=="" set OBJ=%~dpn1.obj
if defined LUMEL_VCVARS call "%LUMEL_VCVARS%" >nul 2>nul
cl /nologo /std:c++17 /EHsc /O2 /DUNICODE /D_UNICODE /I. host.cpp /Fo:"%OBJ%" /Fe:"%OUT%"
if errorlevel 1 exit /b 1
del "%OBJ%" >nul 2>nul
echo built %OUT%
