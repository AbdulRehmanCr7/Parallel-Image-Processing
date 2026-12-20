// filters.cpp — Sequential + OpenMP implementations of the image filters.
//
// Parallelisation strategy (data parallelism):
//   Every filter writes to a SEPARATE output buffer, so no two threads ever
//   write the same pixel and reads from the input never conflict with writes.
//   The outer loop over image rows is split across threads with
//   `#pragma omp parallel for`. Each thread processes a contiguous band of
//   rows -> this is a classic 1-D domain decomposition of the image.
#include "filters.h"

#include <algorithm>
#include <cmath>

#ifdef _OPENMP
#include <omp.h>
#endif

bool parseFilter(const std::string& name, FilterType& out) {
    std::string n;
    for (char c : name) n += (char)std::tolower((unsigned char)c);
    if (n == "grayscale" || n == "gray" || n == "greyscale") { out = FilterType::Grayscale; return true; }
    if (n == "blur")    { out = FilterType::Blur;    return true; }
    if (n == "sharpen") { out = FilterType::Sharpen; return true; }
    if (n == "edge" || n == "sobel") { out = FilterType::Edge; return true; }
    return false;
}

std::string filterName(FilterType f) {
    switch (f) {
        case FilterType::Grayscale: return "grayscale";
        case FilterType::Blur:      return "blur";
        case FilterType::Sharpen:   return "sharpen";
        case FilterType::Edge:      return "edge";
    }
    return "unknown";
}

int maxHardwareThreads() {
#ifdef _OPENMP
    return omp_get_max_threads();
#else
    return 1;
#endif
}

bool openmpEnabled() {
#ifdef _OPENMP
    return true;
#else
    return false;
#endif
}

namespace {

inline unsigned char clamp8(int v) {
    return (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v));
}
inline unsigned char clamp8f(float v) {
    int i = (int)(v + 0.5f);
    return clamp8(i);
}
inline int clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// ---- Grayscale: embarrassingly parallel, one pixel at a time ----------------
void grayscale(const Image& in, Image& out, bool parallel, int threads) {
    const int w = in.width, h = in.height;
#ifdef _OPENMP
    #pragma omp parallel for schedule(static) num_threads(threads) if(parallel)
#endif
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t o = ((size_t)y * w + x) * 3;
            float r = in.data[o + 0], g = in.data[o + 1], b = in.data[o + 2];
            unsigned char lum = clamp8f(0.299f * r + 0.587f * g + 0.114f * b);
            out.data[o + 0] = out.data[o + 1] = out.data[o + 2] = lum;
        }
    }
    (void)parallel; (void)threads;
}

// ---- Box blur with configurable radius (heavier, scales well) ---------------
void boxBlur(const Image& in, Image& out, int radius, bool parallel, int threads) {
    const int w = in.width, h = in.height;
    const int win = (2 * radius + 1) * (2 * radius + 1);
#ifdef _OPENMP
    #pragma omp parallel for schedule(static) num_threads(threads) if(parallel)
#endif
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int sr = 0, sg = 0, sb = 0;
            for (int dy = -radius; dy <= radius; ++dy) {
                int yy = clampi(y + dy, 0, h - 1);
                for (int dx = -radius; dx <= radius; ++dx) {
                    int xx = clampi(x + dx, 0, w - 1);
                    size_t o = ((size_t)yy * w + xx) * 3;
                    sr += in.data[o + 0];
                    sg += in.data[o + 1];
                    sb += in.data[o + 2];
                }
            }
            size_t o = ((size_t)y * w + x) * 3;
            out.data[o + 0] = clamp8(sr / win);
            out.data[o + 1] = clamp8(sg / win);
            out.data[o + 2] = clamp8(sb / win);
        }
    }
    (void)parallel; (void)threads;
}

// ---- Generic 3x3 convolution (used by sharpen) ------------------------------
void convolve3x3(const Image& in, Image& out, const float k[9],
                 bool parallel, int threads) {
    const int w = in.width, h = in.height;
#ifdef _OPENMP
    #pragma omp parallel for schedule(static) num_threads(threads) if(parallel)
#endif
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float acc[3] = {0.f, 0.f, 0.f};
            int ki = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                int yy = clampi(y + dy, 0, h - 1);
                for (int dx = -1; dx <= 1; ++dx, ++ki) {
                    int xx = clampi(x + dx, 0, w - 1);
                    size_t o = ((size_t)yy * w + xx) * 3;
                    acc[0] += k[ki] * in.data[o + 0];
                    acc[1] += k[ki] * in.data[o + 1];
                    acc[2] += k[ki] * in.data[o + 2];
                }
            }
            size_t o = ((size_t)y * w + x) * 3;
            out.data[o + 0] = clamp8f(acc[0]);
            out.data[o + 1] = clamp8f(acc[1]);
            out.data[o + 2] = clamp8f(acc[2]);
        }
    }
    (void)parallel; (void)threads;
}

// ---- Sobel edge detection (on luminance), output grayscale magnitude -------
void sobelEdge(const Image& in, Image& out, bool parallel, int threads) {
    const int w = in.width, h = in.height;
    const int gx[9] = {-1, 0, 1, -2, 0, 2, -1, 0, 1};
    const int gy[9] = {-1, -2, -1, 0, 0, 0, 1, 2, 1};
#ifdef _OPENMP
    #pragma omp parallel for schedule(static) num_threads(threads) if(parallel)
#endif
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float sumX = 0.f, sumY = 0.f;
            int ki = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                int yy = clampi(y + dy, 0, h - 1);
                for (int dx = -1; dx <= 1; ++dx, ++ki) {
                    int xx = clampi(x + dx, 0, w - 1);
                    size_t o = ((size_t)yy * w + xx) * 3;
                    float lum = 0.299f * in.data[o + 0] +
                                0.587f * in.data[o + 1] +
                                0.114f * in.data[o + 2];
                    sumX += gx[ki] * lum;
                    sumY += gy[ki] * lum;
                }
            }
            unsigned char mag = clamp8f(std::sqrt(sumX * sumX + sumY * sumY));
            size_t o = ((size_t)y * w + x) * 3;
            out.data[o + 0] = out.data[o + 1] = out.data[o + 2] = mag;
        }
    }
    (void)parallel; (void)threads;
}

} // namespace

void applyFilter(const Image& in, Image& out, FilterType filter,
                 bool parallel, int threads, int radius) {
    out.width = in.width;
    out.height = in.height;
    out.channels = 3;
    out.data.assign((size_t)in.width * in.height * 3, 0);
    if (threads < 1) threads = 1;
    if (radius < 1) radius = 1;

    switch (filter) {
        case FilterType::Grayscale:
            grayscale(in, out, parallel, threads);
            break;
        case FilterType::Blur:
            boxBlur(in, out, radius, parallel, threads);
            break;
        case FilterType::Sharpen: {
            const float k[9] = {0, -1, 0, -1, 5, -1, 0, -1, 0};
            convolve3x3(in, out, k, parallel, threads);
            break;
        }
        case FilterType::Edge:
            sobelEdge(in, out, parallel, threads);
            break;
    }
}
