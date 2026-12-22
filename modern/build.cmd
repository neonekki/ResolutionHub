@echo off
rem Builds build\ResolutionHub.exe (Release, x64). Run from any shell.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
rem Configure again when there is no build yet or the project folder was moved.
set "SRC=%CD:\=/%"
findstr /l /i /x /c:"CMAKE_HOME_DIRECTORY:INTERNAL=%SRC%" build\CMakeCache.txt >nul 2>nul || cmake --fresh -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build %*
