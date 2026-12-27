@echo off
setlocal
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
set "VCVARS="
if defined VSINSTALLDIR if exist "%VSINSTALLDIR%VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%VSINSTALLDIR%VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS (
    if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" (
        for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%V\VC\Auxiliary\Build\vcvars64.bat"
    )
)
if not defined VCVARS (
    for %%P in (
        "%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
    ) do if not defined VCVARS if exist "%%~P" set "VCVARS=%%~P"
)
if not defined VCVARS (
    echo Visual Studio C++ build tools not found.
    exit /b 1
)
call "%VCVARS%" >nul
if errorlevel 1 exit /b 1
if not exist "%ROOT%\build" mkdir "%ROOT%\build"

rem Incremental MSVC build lives in scripts\build-incremental.ps1
rem (per-TU objects in build\obj\apo, link only when inputs changed).
set "MODE=full"
if /I "%~1"=="setup" set "MODE=setup"
if /I "%~1"=="skip-tests" set "MODE=skip-tests"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build-incremental.ps1" -Mode %MODE%
if errorlevel 1 exit /b 1
exit /b 0
