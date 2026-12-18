@echo off
setlocal
set "ROOT=%~dp0"
set "TMP=%ROOT%build_tmp"
call "%ROOT%build_seed.bat"
if errorlevel 1 exit /b 1
"%TMP%\seed.exe" "%ROOT%tools\embed.lml" -o "%TMP%\embed.exe"
if errorlevel 1 exit /b 1
"%TMP%\embed.exe" "%ROOT%runtime\runtime_core.h" "%ROOT%stdlib" "%ROOT%TERMS_OF_SERVICE.md" "%ROOT%data\unicode_db.txt" "%ROOT%compiler\embedded.lml"
if errorlevel 1 exit /b 1
copy /b "%ROOT%compiler\embedded.lml" + "%ROOT%compiler\lumel.lml" "%TMP%\lumel_full.lml" >nul
if errorlevel 1 exit /b 1
"%TMP%\seed.exe" "%TMP%\lumel_full.lml" -o "%TMP%\stage1.exe"
if errorlevel 1 exit /b 1
set "LUMEL_RESOURCE=%TMP%\lumel.res"
"%TMP%\stage1.exe" build "%TMP%\lumel_full.lml" -o "%TMP%\stage2.exe"
if errorlevel 1 exit /b 1
set "LUMEL_RESOURCE="
if not exist "%ROOT%bin" mkdir "%ROOT%\bin"
del /q "%ROOT%bin\*" >nul 2>nul
copy /Y "%TMP%\stage2.exe" "%ROOT%bin\lumel.exe" >nul
if errorlevel 1 exit /b 1
rmdir /s /q "%TMP%"
echo rebuilt bin\lumel.exe
