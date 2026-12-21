@echo off
rem Makes Steam's "Play" button start this modded Aseprite, with Steam still
rem counting play time under the real Aseprite entry.
rem
rem   install-steam-launcher.cmd ["<Steam>\steamapps\common\Aseprite"]
rem   install-steam-launcher.cmd /undo ["<same folder>"]
setlocal
set "HERE=%~dp0"
set "UNDO=0"
if /i "%~1"=="/undo" ( set "UNDO=1" & shift )
set "DEST=%~1"
if "%DEST%"=="" set "DEST=C:\Program Files (x86)\Steam\steamapps\common\Aseprite"

if not exist "%DEST%\Aseprite.exe" (
    echo Aseprite.exe not found in:
    echo   %DEST%
    echo Pass the Steam game folder as the argument.
    exit /b 1
)

if "%UNDO%"=="1" (
    if not exist "%DEST%\Aseprite.exe.orig" ( echo Nothing to undo. & exit /b 1 )
    copy /y "%DEST%\Aseprite.exe.orig" "%DEST%\Aseprite.exe" >nul || exit /b 1
    del /q "%DEST%\Aseprite.exe.orig" "%DEST%\aseprite-mods.txt" 2>nul
    echo Restored the official Aseprite.exe.
    exit /b 0
)

if not exist "%HERE%AsepriteSteamLauncher.exe" ( echo AsepriteSteamLauncher.exe missing. & exit /b 1 )
if not exist "%HERE%aseprite.exe" ( echo Run this from the unzipped mods folder. & exit /b 1 )

rem Keep the official exe once; never overwrite an existing backup.
if not exist "%DEST%\Aseprite.exe.orig" (
    copy /y "%DEST%\Aseprite.exe" "%DEST%\Aseprite.exe.orig" >nul || exit /b 1
)
copy /y "%HERE%AsepriteSteamLauncher.exe" "%DEST%\Aseprite.exe" >nul || (
    echo Could not write Aseprite.exe. Close Aseprite and Steam's Aseprite first.
    exit /b 1
)
> "%DEST%\aseprite-mods.txt" echo %HERE%aseprite.exe
echo Done. Steam now starts:
echo   %HERE%aseprite.exe
echo If Steam "verifies files" or updates Aseprite, run this script again.
exit /b 0
