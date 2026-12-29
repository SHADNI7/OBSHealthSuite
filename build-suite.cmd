@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
set CMAKE_BUILD_PARALLEL_LEVEL=2
cd /d "%~dp0"
powershell.exe -NoProfile -File "%~dp0plugin-source\build.ps1" -Sdk "%~dp0sdk" -Bin "%~dp0isolated-obs\bin\64bit" -BuildDir "%~dp0build-release" -UseExistingSdk -SkipTests
if errorlevel 1 exit /b 1