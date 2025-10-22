@echo off
REM Build test_simple_warp.exe

echo Building test_simple_warp...

REM Find Visual Studio
set VSWHERE="%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`%VSWHERE% -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    set VSINSTALLDIR=%%i
)

REM Setup Visual Studio environment
if exist "%VSINSTALLDIR%\VC\Auxiliary\Build\vcvars64.bat" (
    call "%VSINSTALLDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
) else (
    echo ERROR: Could not find Visual Studio
    exit /b 1
)

REM Create dist directory if it doesn't exist
if not exist dist mkdir dist

REM Compile
cl.exe /nologo /std:c++17 /EHsc /W3 /O2 ^
    /I. ^
    src\apps\test_simple_warp.cpp ^
    /Fe:dist\test_simple_warp.exe ^
    /Fo:dist\ ^
    /link external\nvapi\amd64\nvapi64.lib

if %ERRORLEVEL% EQU 0 (
    echo Build successful: dist\test_simple_warp.exe
) else (
    echo Build failed!
    exit /b 1
)
