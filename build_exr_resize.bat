@echo off
REM Build exr-resize.exe

echo Building exr-resize...

REM Create dist directory if it doesn't exist
if not exist dist mkdir dist

cl /EHsc /std:c++17 /Iexternal\tinyexr src\apps\exr_resize.cpp /W3 /Fe:dist\exr_resize.exe

if %ERRORLEVEL% EQU 0 (
    del *.obj 2>nul
    echo Build successful: dist\exr_resize.exe
) else (
    echo Build failed!
    exit /b 1
)
