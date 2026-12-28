@echo off
rem Makes Dota2Reminder.exe in this folder. Close the app first.
cd /d "%~dp0"
set "CLANG=%ProgramFiles%\LLVM\bin\"
if not exist "%CLANG%clang.exe" set "CLANG="
"%CLANG%clang.exe" --version || (echo Install LLVM 19 or newer from https://github.com/llvm/llvm-project/releases first & pause & exit /b 1)
rem Icon, and the name that Windows shows
set "RES=%TEMP%\Dota2Reminder_build"
(
    echo 1 ICON "icon.ico"
    echo 1 VERSIONINFO FILEVERSION 1,1,0,0 PRODUCTVERSION 1,1,0,0 FILETYPE 1
    echo { BLOCK "StringFileInfo" { BLOCK "040904b0" {
    echo VALUE "FileDescription", "Dota 2 audio reminder"
    echo VALUE "ProductName", "Dota2Reminder"
    echo VALUE "FileVersion", "1.1.0"
    echo VALUE "ProductVersion", "1.1.0"
    echo } } BLOCK "VarFileInfo" { VALUE "Translation", 0x409, 1200 } }
) > "%RES%.rc"
"%CLANG%llvm-rc.exe" /I . /FO "%RES%.res" "%RES%.rc" || (echo Can not read icon.ico. & pause & exit /b 1)
"%CLANG%clang.exe" -std=c23 -O2 -Wall -Wextra -Wno-missing-field-initializers src\main.c "%RES%.res" -o Dota2Reminder.new.exe -Wl,/SUBSYSTEM:WINDOWS -Wl,/MANIFEST:EMBED || (echo Build failed. & pause & exit /b 1)
del "%RES%.rc" "%RES%.res"
move /y Dota2Reminder.new.exe Dota2Reminder.exe >nul || (echo Can not replace Dota2Reminder.exe. If the app is open, close it and try again. & pause & exit /b 1)
rem Explorer remembers old icons, this refreshes them
ie4uinit.exe -show
echo Done: Dota2Reminder.exe
pause
