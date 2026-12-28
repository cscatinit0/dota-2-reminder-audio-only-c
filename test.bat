@echo off
rem Runs the tests in src\tests.c
cd /d "%~dp0"
set "CLANG=%ProgramFiles%\LLVM\bin\clang.exe"
if not exist "%CLANG%" set "CLANG=clang"
set "TESTS=%TEMP%\Dota2Reminder_tests.exe"
"%CLANG%" -std=c23 -g -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function src\tests.c -o "%TESTS%" || (echo Build failed. & pause & exit /b 1)
"%TESTS%"
del "%TEMP%\Dota2Reminder_tests.*"
pause
