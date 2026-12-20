// image.cpp — 24/32-bit uncompressed BMP reader and 24-bit writer.
#include "image.h"
#include <cstdint>
#include <cstring>
#include <fstream>

namespace {

#pragma pack(push, 1)
struct BMPFileHeader {
    uint16_t bfType;      // "BM" = 0x4D42
    uint32_t bfSize;      // file size in bytes
    uint16_t bfReserved1; // 0
    uint16_t bfReserved2; // 0
    uint32_t bfOffBits;   // offset to pixel data
};

struct BMPInfoHeader {
    uint32_t biSize;          // size of this header (40)
    int32_t  biWidth;         // image width
    int32_t  biHeight;        // image height (positive = bottom-up)
    uint16_t biPlanes;        // 1
    uint16_t biBitCount;      // bits per pixel (24 or 32 supported)
    uint32_t biCompression;   // 0 = BI_RGB (uncompressed)
    uint32_t biSizeImage;     // raw pixel array size (may be 0 for BI_RGB)
    int32_t  biXPelsPerMeter; // 2835 (72 DPI)
    int32_t  biYPelsPerMeter;
    uint32_t biClrUsed;       // 0
    uint32_t biClrImportant;  // 0
};
#pragma pack(pop)

} // namespace

bool loadBMP(const std::string& path, Image& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = "Cannot open input file: " + path; return false; }

    BMPFileHeader fh{};
    BMPInfoHeader ih{};
    f.read(reinterpret_cast<char*>(&fh), sizeof(fh));
    f.read(reinterpret_cast<char*>(&ih), sizeof(ih));
    if (!f) { err = "Failed to read BMP headers."; return false; }

    if (fh.bfType != 0x4D42) { err = "Not a BMP file (bad magic)."; return false; }
    if (ih.biCompression != 0) {
        err = "Only uncompressed BMP (BI_RGB) is supported.";
        return false;
    }
    if (ih.biBitCount != 24 && ih.biBitCount != 32) {
        err = "Only 24-bit or 32-bit BMP is supported (got " +
              std::to_string(ih.biBitCount) + "-bit). Re-save as 24-bit BMP.";
        return false;
    }

    const int w = ih.biWidth;
    const bool topDown = ih.biHeight < 0;
    const int h = topDown ? -ih.biHeight : ih.biHeight;
    if (w <= 0 || h <= 0) { err = "Invalid BMP dimensions."; return false; }

    const int srcChannels = ih.biBitCount / 8;           // 3 or 4
    const int rowRaw = w * srcChannels;
    const int rowPadded = (rowRaw + 3) & ~3;             // rows padded to 4 bytes

    out.width = w;
    out.height = h;
    out.channels = 3;
    out.data.assign((size_t)w * h * 3, 0);

    f.seekg(fh.bfOffBits, std::ios::beg);
    std::vector<unsigned char> row(rowPadded);

    for (int r = 0; r < h; ++r) {
        f.read(reinterpret_cast<char*>(row.data()), rowPadded);
        if (!f) { err = "Unexpected end of pixel data."; return false; }
        // BMP rows are bottom-up unless height is negative.
        const int y = topDown ? r : (h - 1 - r);
        for (int x = 0; x < w; ++x) {
            const unsigned char* px = &row[(size_t)x * srcChannels];
            // BMP stores BGR(A); we store RGB.
            unsigned char b = px[0], g = px[1], rr = px[2];
            size_t o = ((size_t)y * w + x) * 3;
            out.data[o + 0] = rr;
            out.data[o + 1] = g;
            out.data[o + 2] = b;
        }
    }
    return true;
}

bool saveBMP(const std::string& path, const Image& img, std::string& err) {
    if (img.empty()) { err = "Cannot save an empty image."; return false; }

    const int w = img.width, h = img.height;
    const int rowRaw = w * 3;
    const int rowPadded = (rowRaw + 3) & ~3;
    const uint32_t pixelBytes = (uint32_t)rowPadded * h;

    BMPFileHeader fh{};
    BMPInfoHeader ih{};
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + pixelBytes;

    ih.biSize = sizeof(ih);
    ih.biWidth = w;
    ih.biHeight = h;              // bottom-up
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    ih.biCompression = 0;
    ih.biSizeImage = pixelBytes;
    ih.biXPelsPerMeter = 2835;
    ih.biYPelsPerMeter = 2835;

    std::ofstream f(path, std::ios::binary);
    if (!f) { err = "Cannot open output file: " + path; return false; }

    f.write(reinterpret_cast<const char*>(&fh), sizeof(fh));
    f.write(reinterpret_cast<const char*>(&ih), sizeof(ih));

    std::vector<unsigned char> row(rowPadded, 0);
    for (int r = 0; r < h; ++r) {
        const int y = h - 1 - r; // write bottom-up
        for (int x = 0; x < w; ++x) {
            size_t o = ((size_t)y * w + x) * 3;
            unsigned char* px = &row[(size_t)x * 3];
            // store as BGR
            px[0] = img.data[o + 2];
            px[1] = img.data[o + 1];
            px[2] = img.data[o + 0];
        }
        f.write(reinterpret_cast<const char*>(row.data()), rowPadded);
    }
    if (!f) { err = "Failed while writing pixel data."; return false; }
    return true;
}
