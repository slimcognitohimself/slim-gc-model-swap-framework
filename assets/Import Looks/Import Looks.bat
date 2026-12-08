@echo off
rem Model Swap Framework: Import Looks. Runs import_looks.py with OpenRAC's own Python.
setlocal EnableDelayedExpansion
cd /d "%USERPROFILE%"
rem Finding OpenRAC's folder (its own Python). 1. The mod writes the one running the game here at every start.
set "OR="
if exist "%~dp0openrac-path.txt" set /p OR=<"%~dp0openrac-path.txt"
if defined OR if exist "!OR!\python\python.exe" goto run
set "OR="
rem 2. The folders above this tool: OpenRAC's data folder can sit inside its own folder.
set "UP=%~dp0."
for /l %%N in (1,1,10) do if not defined OR (
  for %%P in ("!UP!\..") do set "UP=%%~fP"
  if exist "!UP!\python\python.exe" set "OR=!UP!"
  if not defined OR if exist "!UP!\openrac\python\python.exe" set "OR=!UP!\openrac"
)
rem 3. Windows' list of installed programs (the launcher's installer adds itself there).
if not defined OR for %%K in (HKCU HKLM) do if not defined OR (
  for /f "tokens=2,*" %%A in ('reg query "%%K\Software\Microsoft\Windows\CurrentVersion\Uninstall" /s /f "OpenRAC" /d 2^>nul ^| findstr /i "InstallLocation"') do (
    if exist "%%~B\openrac\python\python.exe" set "OR=%%~B\openrac"
  )
)
rem 4. The usual places to install it.
if not defined OR for %%D in ("%ProgramFiles%\OpenRAC Launcher" "%ProgramFiles(x86)%\OpenRAC Launcher" "%LocalAppData%\Programs\OpenRAC Launcher" "%LocalAppData%\OpenRAC Launcher" "%USERPROFILE%\OpenRAC Launcher" "%USERPROFILE%\Desktop\OpenRAC Launcher" "%USERPROFILE%\Downloads\OpenRAC Launcher" "C:\OpenRAC Launcher" "C:\Games\OpenRAC Launcher" "D:\OpenRAC Launcher" "E:\OpenRAC Launcher" "E:\Games\OpenRAC Launcher") do (
  if not defined OR if exist "%%~D\openrac\python\python.exe" set "OR=%%~D\openrac"
)
if defined OR goto remember
echo OpenRAC's own folder was not found.
echo.
echo The easy way: close this window, start Ratchet and Clank: Going Commando once from the
echo OpenRAC Launcher with Model Swap Framework turned on. The mod writes down where OpenRAC is,
echo and Import Looks opens by itself if you have no looks yet; if it doesn't, close the game
echo and run Import Looks again.
echo.
echo Or show it where OpenRAC is now. OpenRAC's folder is called "openrac" and sits inside the
echo folder the OpenRAC Launcher is installed in. It looks like this:
echo.
echo     OpenRAC Launcher          (the folder the launcher is installed in)
echo         openrac-launcher.exe
echo         openrac               (this one)
echo             python            (python.exe is in here)
echo             extractor
echo             port
echo.
echo To find it: right-click the OpenRAC Launcher shortcut on your desktop and choose
echo "Open file location". A folder opens with openrac-launcher.exe in it: drag the "openrac"
echo folder you see there onto this window. (In the Start menu: right-click OpenRAC Launcher,
echo choose More, then "Open file location"; in the folder that opens, right-click the
echo OpenRAC Launcher shortcut and choose "Open file location" again.)
echo.
:ask
set "OR="
set /p "OR=Drag the openrac folder (or the OpenRAC Launcher folder) onto this window, then press Enter: "
if not defined OR goto ask
set "OR=!OR:"=!"
if exist "!OR!\openrac\python\python.exe" set "OR=!OR!\openrac"
if exist "!OR!\python\python.exe" goto remember
echo.
echo That isn't OpenRAC's folder: it has no python folder with python.exe in it. Try again.
echo.
goto ask
:remember
> "%~dp0openrac-path.txt" echo !OR!
:run
"!OR!\python\python.exe" -B "%~dp0import_looks.py" --openrac "!OR!" %*
if errorlevel 1 pause
