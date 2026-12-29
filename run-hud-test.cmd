@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%~dp0isolated-obs\bin\64bit;%PATH%"
set QT_QPA_PLATFORM=windows
set QT_QPA_PLATFORM_PLUGIN_PATH=%~dp0isolated-obs\bin\64bit\platforms
cd /d "%~dp0"
cmake.exe --build build-tests --config Release --target suite-hud-test
if errorlevel 1 exit /b 1
copy /y "build-release\Release\obs-health-suite.dll" "build-tests\Release\obs-health-suite.dll" >nul
ctest.exe --test-dir build-tests -C Release --output-on-failure -R "^suite-hud-test$"