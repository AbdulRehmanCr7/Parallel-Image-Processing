// filters.h — Image filters with sequential and OpenMP-parallel execution.
#ifndef FILTERS_H
#define FILTERS_H

#include "image.h"
#include <string>

enum class FilterType { Grayscale, Blur, Sharpen, Edge };

// Parse "grayscale" | "blur" | "sharpen" | "edge". Returns false if unknown.
bool parseFilter(const std::string& name, FilterType& out);
std::string filterName(FilterType f);

// Apply a filter.
//   in       : source image (RGB)
//   out      : destination image (resized automatically)
//   parallel : true  -> use OpenMP (threads worker threads)
//              false -> single-threaded sequential reference
//   threads  : number of OpenMP threads (ignored when parallel == false)
//   radius   : window radius for Blur (>=1). Ignored by other filters.
//
// Both paths run the SAME math, so outputs are identical — only the
// row scheduling across threads differs. This is data parallelism:
// the image rows are split among threads, each thread owns a slice.
void applyFilter(const Image& in, Image& out, FilterType filter,
                 bool parallel, int threads, int radius);

// Number of threads OpenMP will actually use at most on this machine.
int maxHardwareThreads();

// True if the binary was compiled with OpenMP support.
bool openmpEnabled();

#endif // FILTERS_H
