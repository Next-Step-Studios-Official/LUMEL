@echo off
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /DUNICODE /D_UNICODE /I. host.cpp /Fe:host_test.exe
if errorlevel 1 exit /b 1
echo BUILT
