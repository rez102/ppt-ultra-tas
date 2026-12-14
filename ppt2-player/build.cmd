@echo off
rem Build with MinGW-w64 g++ (tested with GCC 15.1, x86_64-win32-seh).
g++ -std=c++20 -O2 -Wall -shared -static -o ppt2_tas_player.dll src\tas_player.cpp || exit /b 1
g++ -O2 -static -municode -o inject.exe src\inject.cpp || exit /b 1
echo Built ppt2_tas_player.dll, inject.exe
