@echo off
REM Build all executables

echo ========================================
echo Building All Tools
echo ========================================
echo.

REM Create dist directory if it doesn't exist
if not exist dist mkdir dist

# Build each tool
call build_warp_blend_mpcdi.bat
if %ERRORLEVEL% NEQ 0 exit /b 1

call build_exr_resize.bat
if %ERRORLEVEL% NEQ 0 exit /b 1

call build_test_simple_warp.bat
if %ERRORLEVEL% NEQ 0 exit /b 1

call build_pfm_to_exr.bat
if %ERRORLEVEL% NEQ 0 exit /b 1

echo.
echo ========================================
echo All Builds Complete
echo ========================================
echo.
echo Executables in dist/:
dir /b dist\*.exe
