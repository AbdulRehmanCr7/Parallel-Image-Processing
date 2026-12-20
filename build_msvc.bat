@echo off
REM Build with Microsoft Visual C++ (MSVC).
REM Run this from a "x64 Native Tools Command Prompt for VS" so cl.exe is on PATH.
echo Building imgproc.exe with MSVC (OpenMP enabled)...
cl /O2 /openmp /std:c++17 /EHsc /Fe:imgproc.exe src\main.cpp src\image.cpp src\filters.cpp
if %errorlevel% neq 0 (
    echo.
    echo BUILD FAILED. Open the "x64 Native Tools Command Prompt for VS" and run again.
    exit /b 1
)
del *.obj 2>nul
echo.
echo Build OK -> imgproc.exe
