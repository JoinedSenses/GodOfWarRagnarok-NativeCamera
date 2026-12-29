@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0"

echo Building NativeCamera for Windows x64...
echo This will fetch MinHook v1.3.4 from its official GitHub repository.
echo.

set "CMAKE_EXE="
for /f "delims=" %%i in ('where cmake.exe 2^>nul') do if not defined CMAKE_EXE set "CMAKE_EXE=%%i"
if defined CMAKE_EXE goto configure

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto missing_toolchain
set "VS_PATH="
rem Run vswhere directly, not through the nested CMD used by FOR /F.
rem This avoids stripping the quotation marks around Program Files (x86).
set "VS_OUT=%TEMP%\NativeCamera-vswhere-%RANDOM%-%RANDOM%.txt"
"%VSWHERE%" -latest -products * -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "%VS_OUT%"
if not errorlevel 1 if exist "%VS_OUT%" for /f "usebackq delims=" %%i in ("%VS_OUT%") do set "VS_PATH=%%i"
if exist "%VS_OUT%" del "%VS_OUT%"
if not defined VS_PATH goto missing_toolchain
echo Found Visual Studio: "%VS_PATH%"
set "CMAKE_EXE=%VS_PATH%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%CMAKE_EXE%" goto missing_toolchain

:configure
echo Using CMake: "%CMAKE_EXE%"
"%CMAKE_EXE%" -S . -B build -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF
if errorlevel 1 goto failed
"%CMAKE_EXE%" --build build --config Release 
if errorlevel 1 goto failed
"%CMAKE_EXE%" --install build --config Release --prefix "%CD%\build\package"
if errorlevel 1 goto failed
if not exist "build\package\NativeCamera.asi" goto failed

echo.
echo Build succeeded: "%CD%\build\package"
echo Follow the installation section in README.md. No game files have been changed.
set "RESULT=0"
goto finish

:missing_toolchain
echo ERROR: CMake or the Visual Studio 2022 C++ toolchain could not be located.
echo Install VS 2022 with Desktop development with C++, Windows SDK, and CMake tools.
echo Alternatively put a standalone CMake 3.21+ installation on PATH.
set "RESULT=1"
goto finish

:failed
echo.
echo ERROR: Build failed. Copy the output above for troubleshooting.
set "RESULT=1"

:finish
popd
pause
exit /b %RESULT%
