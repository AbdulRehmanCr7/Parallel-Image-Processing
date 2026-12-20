@echo off
REM One-click demo: generates an image, applies all 4 filters, and benchmarks scaling.
cd /d "%~dp0"
set "APP=%~dp0imgproc.exe"
if not exist "%APP%" (
    echo imgproc.exe not found in this folder:
    echo    %cd%
    echo Build it first:  build_gcc.bat   ^(or build_msvc.bat^)
    echo.
    pause
    exit /b 1
)
if not exist images mkdir images

echo === 1. Generate a 2000x2000 test image ===
"%APP%" generate images\sample.bmp 2000 2000

echo.
echo === 2. Apply each filter ^(sequential vs parallel^) ===
"%APP%" filter -i images\sample.bmp -o out_grayscale.bmp -f grayscale --html report_grayscale.html
"%APP%" filter -i images\sample.bmp -o out_blur.bmp      -f blur -r 5   --html report_blur.html
"%APP%" filter -i images\sample.bmp -o out_sharpen.bmp   -f sharpen     --html report_sharpen.html
"%APP%" filter -i images\sample.bmp -o out_edge.bmp      -f edge        --html report_edge.html

echo.
echo === 3. Thread-scaling benchmark ^(blur^) ===
"%APP%" bench -i images\sample.bmp -f blur -r 7 --csv results.csv

echo.
echo Done. Open report_blur.html for before/after, results.csv for the table.
echo.
pause
