@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "config=release"
if /i "%~1"=="debug" set "config=debug"

set "cmake=cmake.exe"
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%vswhere%" (
    for /f "usebackq delims=" %%i in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.CMake.Project -find Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`) do set "cmake=%%i"
)

"%cmake%" --preset vs2026-x64 || exit /b 1
"%cmake%" --build --preset %config%
exit /b %errorlevel%
