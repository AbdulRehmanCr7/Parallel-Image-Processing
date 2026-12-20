# Project Report — Parallel Image Processing

**Course:** Parallel and Distributed Computing (PDC)
**Project title:** Parallel Image Processing Tool using OpenMP

---

## 1. Introduction

Image filtering (blur, sharpen, grayscale, edge detection) is computationally heavy
because the same arithmetic is repeated for every pixel. For a 2000×2000 image that is
4 million pixels, and a convolution filter touches a neighbourhood around each one.
Fortunately, **each output pixel is independent of the others**, which makes the
problem ideal for **data parallelism**: we can compute different pixels on different
CPU cores at the same time.

This project implements a desktop tool that applies four filters both **sequentially**
and **in parallel** (using OpenMP), measures both, and reports the **speedup** and
**efficiency** gained from using multiple threads.

---

## 2. Objectives

1. Implement blur, sharpen, grayscale and edge-detection filters.
2. Parallelise them with OpenMP by dividing the image across threads.
3. Measure sequential vs parallel execution time.
4. Study how performance scales with the number of threads (strong scaling).
5. Demonstrate results visually (before/after) and numerically (speedup table).

---

## 3. PDC concepts used

| Concept | How it appears in this project |
|---|---|
| **Data parallelism** | The same operation is applied to many pixels independently. |
| **Domain decomposition** | The image is split into horizontal bands of rows; each thread owns one band. |
| **Shared-memory parallelism** | OpenMP threads share the input image in RAM and write to a shared output buffer (different locations → no races). |
| **Speedup** | `S = T_sequential / T_parallel`. |
| **Efficiency** | `E = S / p` (p = number of threads). |
| **Strong scaling** | Fixed problem size, increasing thread count. |
| **Amdahl's Law** | Explains why speedup saturates below the ideal line. |

---

## 4. Design and methodology

### 4.1 Image representation
Images are stored as a flat RGB byte array (`width × height × 3`). I/O uses the
**24-bit BMP** format so the tool needs no external image library and the output opens
natively on Windows and in any browser.

### 4.2 Decomposition strategy
Every filter's **outer loop runs over rows**. OpenMP splits this loop across threads:

```cpp
#pragma omp parallel for schedule(static) num_threads(threads) if(parallel)
for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x)
        output[y][x] = f(input, x, y);
```

- `schedule(static)` gives each thread an equal, contiguous band of rows — good cache
  locality and balanced load because every row costs the same.
- The filter **reads** the input image and **writes** a *separate* output buffer, so no
  two threads ever write to the same memory → **no data race, no locks needed**.
- Because the math is identical in both modes, the parallel output is **bit-identical**
  to the sequential output (correctness is preserved).

### 4.3 Filters
| Filter | Operation | Cost per pixel |
|---|---|---|
| Grayscale | luminance `0.299R + 0.587G + 0.114B` | O(1) |
| Blur | box average over a `(2r+1)²` window | O(r²) |
| Sharpen | 3×3 convolution kernel | O(9) |
| Edge | Sobel `Gx`, `Gy`, magnitude | O(9) |

Blur has a tunable radius `-r`, which increases the work per pixel. Heavier filters
show **better speedup** because computation dominates over memory/overhead.

### 4.4 Timing
Timing uses `std::chrono::high_resolution_clock` around the filter call only (I/O is
excluded). Each measurement can be repeated with `--reps` and the **median** is taken
to reduce noise.

---

## 5. Experiments

Run the built-in benchmark, which sweeps the thread count on a fixed image:

```
imgproc generate images\sample.bmp 2000 2000
imgproc bench -i images\sample.bmp -f blur -r 7 --max-threads 8 --csv results.csv
```

### 5.1 Example results (fill in with YOUR machine's numbers)

| Threads | Time (ms) | Speedup | Efficiency |
|--------:|----------:|--------:|-----------:|
| 1 (seq) | 812.4 | 1.00× | 100.0% |
| 2 | 421.1 | 1.92× | 96.4% |
| 4 | 225.3 | 3.60× | 90.1% |
| 8 | 141.7 | 5.73× | 71.6% |

> The `results.csv` file produced by the benchmark can be opened in Excel/Sheets to
> draw the **Speedup vs Threads** and **Efficiency vs Threads** charts for the report.

---

## 6. Analysis

- **Near-linear speedup at low thread counts.** With 2 and 4 threads, efficiency stays
  above ~90% because the work splits cleanly and overhead is small.
- **Diminishing returns at high thread counts.** At 8 threads efficiency drops — caused
  by thread-creation overhead, memory-bandwidth limits (all threads read the same
  image from RAM), and the small serial portion (I/O, setup).
- **Amdahl's Law.** If a fraction `s` of the program is serial, maximum speedup is
  `1 / (s + (1-s)/p)`. This is why the measured curve falls below the ideal `y = p`
  line as `p` grows.
- **Filter weight matters.** A larger blur radius (more compute per pixel) gives
  higher speedup than grayscale, because grayscale is memory-bound rather than
  compute-bound.

---

## 7. How to reproduce

```
build_gcc.bat          :: or build_msvc.bat / make
run_demo.bat           :: generates image, applies filters, benchmarks
```
Open `report_blur.html` for the before/after demo, and `results.csv` for the table.

---

## 8. Conclusion

The project demonstrates that image filtering is a strong candidate for shared-memory
parallelism. By decomposing the image across threads with OpenMP, we achieved a
multi-fold speedup over the sequential version while producing identical output. The
tool also illustrates the practical limits of parallelism (Amdahl's Law, memory
bandwidth) through its thread-scaling benchmark.

**Possible extensions:** `schedule(dynamic)` comparison, Gaussian/separable blur,
tiling for better cache use, SIMD vectorisation, or a distributed (MPI) version that
splits the image across multiple machines.
