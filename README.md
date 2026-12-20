# Parallel Image Processing Tool (OpenMP)

A desktop command-line tool that applies image filters — **blur, sharpen, grayscale,
and edge detection** — by splitting the image across CPU threads using **OpenMP**.
It reports **sequential vs parallel** processing time, computes **speedup** and
**efficiency**, and includes a **thread-scaling benchmark**, so large images are
processed faster and the parallel gain is easy to demonstrate.

**PDC concepts shown:** data parallelism, domain decomposition, speedup, efficiency,
and thread scaling (strong scaling).

---

## 1. What it does

- Divides the image into **horizontal bands of rows**; each thread processes its own
  band (data parallelism / 1-D domain decomposition).
- Runs the **same filter twice** — once single-threaded, once with N threads — and
  prints the timing and speedup.
- Works with **any image size** and **any thread count**.
- Produces **before/after** BMP images plus an optional **HTML report** so results
  are easy to show in a demo or viva.

---

## 2. Requirements

You only need a C++ compiler with OpenMP. Pick ONE:

- **MinGW g++** (easiest) — install MSYS2, or run
  `winget install BrechtSanders.WinLibs.POSIX.UCRT`, then check `g++ --version`.
- **MSVC** — Visual Studio / "Build Tools for Visual Studio" with the C++ workload.

No external image libraries are needed. The tool uses **24-bit BMP** files, which
Windows and all browsers open natively. To use your own photo, open it in Paint and
"Save As → BMP (24-bit)".

---

## 3. Build

**With g++ (MinGW):**
```
build_gcc.bat
```

**With MSVC** (run from the *x64 Native Tools Command Prompt for VS*):
```
build_msvc.bat
```

**With make** (Linux / macOS / MinGW):
```
make
```

All of these produce `imgproc.exe` (or `imgproc`).

---

## 4. Run

### One-click demo
```
run_demo.bat
```
Generates a test image, applies all four filters, writes before/after HTML reports,
and runs the scaling benchmark.

### Manual usage
```
imgproc generate <out.bmp> <w> <h> [gradient|checker]
imgproc filter   -i <in.bmp> -o <out.bmp> -f <filter> [-t N] [-r R] [-m seq|par|both] [--html report.html]
imgproc bench    -i <in.bmp> -f <filter> [-r R] [--max-threads N] [--reps K] [--csv out.csv]
```

Filters: `grayscale | blur | sharpen | edge`

**Examples**
```
imgproc generate images\sample.bmp 2000 2000
imgproc filter -i images\sample.bmp -o out.bmp -f blur -r 5 -t 8 --html report.html
imgproc bench  -i images\sample.bmp -f blur -r 7 --max-threads 8 --csv results.csv
```

### Options
| Option | Meaning |
|---|---|
| `-i` | input BMP |
| `-o` | output BMP |
| `-f` | filter: grayscale / blur / sharpen / edge |
| `-t` | number of threads (default = all cores) |
| `-r` | blur radius (bigger = heavier work, better speedup) |
| `-m` | `seq`, `par`, or `both` (default) |
| `--reps` | repeat timing and take the median (more stable numbers) |
| `--html` | write a before/after HTML page |
| `--max-threads` | highest thread count tested by `bench` |
| `--csv` | save the benchmark table as CSV (for a chart in your report) |

---

## 5. Sample output

```
=== Thread-scaling benchmark ===
Image : 2000x2000 (4000000 px)
Filter: blur radius=7, reps=3 (median)
OpenMP: enabled

Threads  Time (ms)     Speedup     Efficiency
---------------------------------------------
seq      812.40        1.00x       100.0 %
2        421.10        1.92x       96.4 %
4        225.30        3.60x       90.1 %
8        141.70        5.73x       71.6 %
```
(Exact numbers depend on your CPU.)

---

## 6. Project files

```
ParallelImageProcessing/
├── src/
│   ├── image.h / image.cpp     BMP load & save
│   ├── filters.h / filters.cpp Filters (sequential + OpenMP parallel)
│   └── main.cpp                CLI: generate / filter / bench + HTML report
├── build_gcc.bat               Build with g++
├── build_msvc.bat              Build with MSVC
├── Makefile                    Build with make
├── run_demo.bat                One-click demo
├── README.md                   This file
└── REPORT.md                   Project report (methodology + results)
```

## 7. Where the parallelism is

In `src/filters.cpp`, each filter's outer loop over rows is parallelised:

```cpp
#pragma omp parallel for schedule(static) num_threads(threads) if(parallel)
for (int y = 0; y < height; ++y) { ... }
```

Each thread owns a contiguous set of rows and writes to a **separate output buffer**,
so there are **no data races** — the sequential and parallel results are identical.
