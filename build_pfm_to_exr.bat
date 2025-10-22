@echo off
REM Build pfm_to_exr.exe

echo Building pfm_to_exr...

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

REM Compile miniz first
echo Compiling miniz...
cl.exe /nologo /c /O2 /W0 ^
    /Iexternal ^
    external\miniz.c ^
    /Fo:dist\miniz.obj

if %ERRORLEVEL% NEQ 0 (
    echo Failed to compile miniz!
    exit /b 1
)

REM Compile pfm_to_exr
echo Compiling pfm_to_exr...
cl.exe /nologo /std:c++17 /EHsc /W3 /O2 ^
    /I. ^
    /Isrc\core ^
    /Iexternal ^
    /Iexternal\stb ^
    /Iexternal\tinyexr ^
    src\apps\pfm_to_exr.cpp ^
    dist\miniz.obj ^
    /Fe:dist\pfm_to_exr.exe ^
    /Fo:dist\

if %ERRORLEVEL% EQU 0 (
    echo Build successful: dist\pfm_to_exr.exe
) else (
    echo Build failed!
    exit /b 1
)
