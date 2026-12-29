@echo off
setlocal
cd /d "%~dp0"
if not exist "..\dist" mkdir "..\dist"
rc.exe /nologo /fo installer.res installer.rc
if errorlevel 1 exit /b 1
cl.exe /nologo /O2 /MT /utf-8 /W4 /WX /D_CRT_SECURE_NO_WARNINGS /Tc launcher.c installer.res /link /SUBSYSTEM:WINDOWS /MACHINE:X64 /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA /MANIFEST:NO /OUT:"..\dist\OBSHealthSuite_Setup_v1.0.9_x64.exe" user32.lib
if errorlevel 1 exit /b 1
endlocal



