// image.h — Simple 24-bit BMP image container and I/O.
// Part of the Parallel Image Processing project.
#ifndef IMAGE_H
#define IMAGE_H

#include <string>
#include <vector>

// An image is stored top-down, one byte per channel, in RGB order.
// data.size() == (size_t)width * height * channels
struct Image {
    int width = 0;
    int height = 0;
    int channels = 3; // we always work in RGB (3 channels)
    std::vector<unsigned char> data;

    Image() = default;
    Image(int w, int h) : width(w), height(h), channels(3),
                          data((size_t)w * h * 3, 0) {}

    bool empty() const { return data.empty() || width <= 0 || height <= 0; }
    size_t pixelCount() const { return (size_t)width * height; }

    // Index helper for pixel (x, y), channel c (0=R,1=G,2=B).
    inline size_t idx(int x, int y, int c) const {
        return ((size_t)y * width + x) * channels + c;
    }
};

// Load a 24-bit (or 32-bit) uncompressed BMP file into an RGB Image.
// Returns true on success. On failure, 'err' holds a message.
bool loadBMP(const std::string& path, Image& out, std::string& err);

// Save an RGB Image as a 24-bit uncompressed BMP file.
// Returns true on success. On failure, 'err' holds a message.
bool saveBMP(const std::string& path, const Image& img, std::string& err);

#endif // IMAGE_H
