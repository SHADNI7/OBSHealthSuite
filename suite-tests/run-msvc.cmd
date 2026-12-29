@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
cl.exe /nologo /EHsc /std:c++20 /utf-8 /W4 /WX /I mock /I ..\shared test_suite.cpp ..\shared\telemetry.cpp ..\shared\module.cpp /Fe:SuiteUnitTest.exe
if errorlevel 1 exit /b 1
SuiteUnitTest.exe