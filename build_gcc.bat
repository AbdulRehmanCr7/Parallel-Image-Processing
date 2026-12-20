@echo off
REM Build with MinGW / g++ (recommended for most students).
REM Requires g++ on PATH (install MSYS2/MinGW-w64, or 'winget install BrechtSanders.WinLibs.POSIX.UCRT').
echo Building imgproc.exe with g++ (OpenMP enabled)...
g++ -O3 -fopenmp -std=c++17 src\main.cpp src\image.cpp src\filters.cpp -o imgproc.exe
if %errorlevel% neq 0 (
    echo.
    echo BUILD FAILED. Is g++ installed and on your PATH? Try: g++ --version
    exit /b 1
)
echo.
echo Build OK -> imgproc.exe
