@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%~dp0isolated-obs\bin\64bit;%PATH%"
set QT_QPA_PLATFORM=windows
set QT_QPA_PLATFORM_PLUGIN_PATH=%~dp0isolated-obs\bin\64bit\platforms
set CMAKE_BUILD_PARALLEL_LEVEL=2
cd /d "%~dp0"
cmake.exe -S plugin-source -B build-tests -G "Visual Studio 17 2022" -A x64 -DDOCTOR_SDK:PATH="%~dp0sdk" -DDOCTOR_IMPORT_DIR:PATH="%~dp0build-release\imports" -DDOCTOR_BUILD_PLUGIN:BOOL=OFF -DDOCTOR_BUILD_TESTS:BOOL=ON
if errorlevel 1 exit /b 1
cmake.exe --build build-tests --config Release --target doctor-core-test doctor-math-test doctor-live-test doctor-observation-test doctor-network-test doctor-mic-math-test doctor-frame-observation-test doctor-system-gpu-test doctor-ui-test
if errorlevel 1 exit /b 1
ctest.exe --test-dir build-tests -C Release --output-on-failure -R "^doctor-(core|math|live|observation|network|mic-math|frame-observation|system-gpu|ui)-test$"
if errorlevel 1 exit /b 1
cd suite-tests
cl.exe /nologo /EHsc /std:c++20 /utf-8 /W4 /I ..\hud\src ..\hud\src\test_animation.cpp /Fe:HudAnimationTest.exe
if errorlevel 1 exit /b 1
HudAnimationTest.exe