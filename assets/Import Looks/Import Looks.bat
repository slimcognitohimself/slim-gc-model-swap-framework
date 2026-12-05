@echo off
rem Model Swap Framework: Import Looks. Runs import_looks.py with OpenRAC's own Python.
setlocal EnableDelayedExpansion
cd /d "%~dp0"
set "OR="
if exist "openrac-path.txt" set /p OR=<"openrac-path.txt"
if defined OR if not exist "!OR!\python\python.exe" set "OR="
if not defined OR for %%K in (HKCU HKLM) do if not defined OR (
  for /f "tokens=2,*" %%A in ('reg query "%%K\Software\Microsoft\Windows\CurrentVersion\Uninstall" /s /f "OpenRAC" /d 2^>nul ^| findstr /i "InstallLocation"') do (
    if exist "%%~B\openrac\python\python.exe" set "OR=%%~B\openrac"
  )
)
if not defined OR for %%D in ("%ProgramFiles%\OpenRAC Launcher" "%LocalAppData%\Programs\OpenRAC Launcher" "%USERPROFILE%\OpenRAC Launcher" "C:\Games\OpenRAC Launcher" "D:\Games\OpenRAC Launcher" "E:\Games\OpenRAC Launcher") do (
  if not defined OR if exist "%%~D\openrac\python\python.exe" set "OR=%%~D\openrac"
)
:ask
if not defined OR (
  echo OpenRAC was not found. Drag the OpenRAC Launcher folder onto this window, then press Enter:
  set /p "OR="
  set "OR=!OR:"=!"
  if exist "!OR!\openrac\python\python.exe" set "OR=!OR!\openrac"
  if not exist "!OR!\python\python.exe" (
    echo That folder has no openrac\python\python.exe.
    set "OR="
    goto ask
  )
)
> "openrac-path.txt" echo !OR!
"!OR!\python\python.exe" -B "%~dp0import_looks.py" --openrac "!OR!" %*
if errorlevel 1 pause
