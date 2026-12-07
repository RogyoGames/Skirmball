@echo off
setlocal
set "game_revision_root=%~dp0..\..\.."
set "capture_output=%game_revision_root%\local\validation\capture-tool"
if not exist "%capture_output%" mkdir "%capture_output%"
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "capture_vs=%%I"
if not defined capture_vs exit /b 1
call "%capture_vs%\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
pushd "%capture_output%"
cl /nologo /std:c++20 /EHsc /O2 /LD "%~dp0WindowCapture.cpp" /link /out:GameWindow.dll windowsapp.lib d3d11.lib
set "capture_exit=%errorlevel%"
popd
exit /b %capture_exit%
