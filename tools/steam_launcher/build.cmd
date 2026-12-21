@echo off
rem Builds AsepriteSteamLauncher.exe next to this script (needs MSVC).
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /O1 /MT /W3 launcher.c /Fe:AsepriteSteamLauncher.exe /link /SUBSYSTEM:WINDOWS user32.lib kernel32.lib comdlg32.lib >nul || exit /b 1
del /q launcher.obj 2>nul
exit /b 0
