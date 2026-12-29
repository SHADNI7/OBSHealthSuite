@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
set "PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%~dp0isolated-obs\bin\64bit;%PATH%"
set QT_QPA_PLATFORM=windows
set QT_QPA_PLATFORM_PLUGIN_PATH=%~dp0isolated-obs\bin\64bit\platforms
set "HUD_EDITOR_SCREENSHOTS=%~dp0previews"
set CMAKE_BUILD_PARALLEL_LEVEL=1
cd /d "%~dp0"
cmake.exe -S plugin-source -B build-tests -G "Visual Studio 17 2022" -A x64 -DDOCTOR_SDK:PATH="%~dp0sdk" -DDOCTOR_IMPORT_DIR:PATH="%~dp0build-release\imports" -DDOCTOR_BUILD_PLUGIN:BOOL=OFF -DDOCTOR_BUILD_TESTS:BOOL=ON
if errorlevel 1 exit /b 1
cmake.exe --build build-tests --config Release --target suite-hud-test doctor-disk-idle-test doctor-compact-density-ui-test doctor-graph-trace-ui-test
if errorlevel 1 exit /b 1
copy /y "build-release\Release\obs-health-suite.dll" "build-tests\Release\obs-health-suite.dll" >nul
ctest.exe --test-dir build-tests -C Release --output-on-failure -V -R "^(suite-hud-test|doctor-(disk-idle|compact-density-ui|graph-trace-ui)-test)$"
exit /b %errorlevel%