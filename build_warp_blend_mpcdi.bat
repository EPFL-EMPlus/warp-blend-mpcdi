@echo off
REM Build warp-blend-mpcdi.exe

echo Building warp-blend-mpcdi...

REM Check for Visual Studio
set VSWHERE="%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist %VSWHERE% (
    echo ERROR: Visual Studio not found!
    exit /b 1
)

REM Find Visual Studio installation
for /f "usebackq tokens=*" %%i in (`%VSWHERE% -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    set VSINSTALL=%%i
)

if not defined VSINSTALL (
    echo ERROR: Visual Studio with C++ tools not found!
    exit /b 1
)

REM Set up Visual Studio environment
call "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" > nul

REM Create dist directory if it doesn't exist
if not exist dist mkdir dist

REM Source files
set SOURCES=src\apps\warp_blend_mpcdi.cpp src\core\controller\WarpBlendController.cpp src\core\formats\MPCDIParser.cpp src\core\nvapi\NVAPIWrapper.cpp
REM Output executable
set OUTPUT=dist\warp_blend_mpcdi.exe
set INCLUDES=/I. /Isrc\core /Isrc\core\nvapi /Isrc\core\formats /Isrc\core\mesh /Isrc\core\controller /Iexternal /Iexternal\tinyexr

REM Compiler flags
set CFLAGS=/std:c++17 /EHsc /W3 /nologo /MD /O2

REM Linker flags
set NVAPI_LIB=external\nvapi\amd64\nvapi64.lib
set LDFLAGS=/link "%NVAPI_LIB%" advapi32.lib

cl %CFLAGS% %INCLUDES% %SOURCES% /Fe:%OUTPUT% %LDFLAGS%

if %ERRORLEVEL% NEQ 0 (
    echo Build failed!
    exit /b 1
)

REM Clean up intermediate files
del *.obj 2>nul

echo Build successful: %OUTPUT%
