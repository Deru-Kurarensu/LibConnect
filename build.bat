@echo off
rem Builds LibConnect on Windows with MinGW-w64 (g++ and gcc must be in PATH).
cd /d "%~dp0"
set FLAGS=-std=c++17 -O2 -Wall -Wextra -Iinclude
set SOURCES=src/main.cpp src/Database.cpp src/Library.cpp src/Benchmark.cpp

if exist third_party\sqlite3.c goto bundled

rem No SQLite source in third_party: use an installed SQLite library.
g++ %FLAGS% %SOURCES% -o libconnect.exe -lsqlite3
goto done

:bundled
if not exist third_party\sqlite3.o gcc -O2 -c third_party/sqlite3.c -o third_party/sqlite3.o
if errorlevel 1 goto done
g++ %FLAGS% -Ithird_party %SOURCES% third_party/sqlite3.o -o libconnect.exe -static

:done
if errorlevel 1 (
    echo BUILD FAILED. See "Setup on Windows" in README.md
    exit /b 1
)
echo Built libconnect.exe
