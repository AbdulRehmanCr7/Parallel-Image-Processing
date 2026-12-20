// main.cpp — Parallel Image Processing Tool (OpenMP)
//
// Commands:
//   generate <out.bmp> <w> <h> [pattern]   Create a synthetic test image.
//   filter   -i in.bmp -o out.bmp -f <filter> [-t N] [-r R] [-m seq|par|both]
//   bench    -i in.bmp -f <filter> [-r R] [--max-threads N] [--reps K]
//
// Filters: grayscale | blur | sharpen | edge
#include "image.h"
#include "filters.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using Clock = std::chrono::high_resolution_clock;

static double nowMs(const Clock::time_point& a, const Clock::time_point& b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}

// ---------------------------------------------------------------- arg helpers
struct Args {
    std::string get(const std::string& k, const std::string& def = "") const {
        auto it = m.find(k);
        return it == m.end() ? def : it->second;
    }
    bool has(const std::string& k) const { return m.count(k) > 0; }
    std::map<std::string, std::string> m;
    std::vector<std::string> positional;
};

static Args parseArgs(int argc, char** argv, int start) {
    Args a;
    auto key = [](const std::string& s) -> std::string {
        if (s == "-i") return "input";
        if (s == "-o") return "output";
        if (s == "-f") return "filter";
        if (s == "-t") return "threads";
        if (s == "-r") return "radius";
        if (s == "-m") return "mode";
        if (s.rfind("--", 0) == 0) return s.substr(2);
        return "";
    };
    for (int i = start; i < argc; ++i) {
        std::string s = argv[i];
        std::string k = key(s);
        if (!k.empty()) {
            if (i + 1 < argc && std::string(argv[i + 1]).rfind("-", 0) != 0) {
                a.m[k] = argv[++i];
            } else {
                a.m[k] = "true"; // flag
            }
        } else {
            a.positional.push_back(s);
        }
    }
    return a;
}

// ---------------------------------------------------------------- test image
static Image makeTestImage(int w, int h, const std::string& pattern) {
    Image img(w, h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t o = ((size_t)y * w + x) * 3;
            int r, g, b;
            if (pattern == "checker") {
                int cell = 32;
                bool on = ((x / cell) + (y / cell)) % 2;
                r = g = b = on ? 230 : 25;
            } else { // "gradient" (default): colourful plasma + shapes
                r = (int)(255.0 * x / w);
                g = (int)(255.0 * y / h);
                b = (int)(127.5 + 127.5 * std::sin(x * 0.05) * std::cos(y * 0.05));
                // overlay grid lines -> gives edges for edge-detection demo
                if (x % 64 == 0 || y % 64 == 0) { r = g = b = 255; }
                // overlay a circle
                double dx = x - w / 2.0, dy = y - h / 2.0;
                double rad = std::sqrt(dx * dx + dy * dy);
                if (std::fabs(rad - std::min(w, h) / 4.0) < 3.0) { r = 0; g = 0; b = 0; }
            }
            img.data[o + 0] = (unsigned char)r;
            img.data[o + 1] = (unsigned char)g;
            img.data[o + 2] = (unsigned char)b;
        }
    }
    return img;
}

// ---------------------------------------------------------------- timing core
// Run one filter pass and return elapsed milliseconds (median of reps).
static double timeFilter(const Image& in, Image& out, FilterType f,
                         bool parallel, int threads, int radius, int reps) {
    std::vector<double> times;
    for (int i = 0; i < reps; ++i) {
        auto t0 = Clock::now();
        applyFilter(in, out, f, parallel, threads, radius);
        auto t1 = Clock::now();
        times.push_back(nowMs(t0, t1));
    }
    std::sort(times.begin(), times.end());
    return times[times.size() / 2]; // median
}

// ---------------------------------------------------------------- HTML report
static void writeHtmlReport(const std::string& path, const std::string& inPath,
                            const std::string& outPath, FilterType f,
                            double seqMs, double parMs, int threads) {
    std::ofstream h(path);
    if (!h) return;
    double speedup = parMs > 0 ? seqMs / parMs : 0.0;
    h << "<!DOCTYPE html><html><head><meta charset='utf-8'><title>Image Result</title>"
         "<style>body{font-family:Segoe UI,Arial,sans-serif;background:#111;color:#eee;"
         "text-align:center;padding:20px}img{max-width:46%;border:2px solid #444;margin:6px}"
         ".card{display:inline-block;margin:10px}h1{color:#6cf}"
         "table{margin:20px auto;border-collapse:collapse}td,th{border:1px solid #555;"
         "padding:8px 16px}</style></head><body>";
    h << "<h1>Parallel Image Processing &mdash; " << filterName(f) << "</h1>";
    h << "<div class='card'><h3>Before</h3><img src='" << inPath << "'></div>";
    h << "<div class='card'><h3>After</h3><img src='" << outPath << "'></div>";
    h << "<table><tr><th>Mode</th><th>Time (ms)</th></tr>";
    h << "<tr><td>Sequential (1 thread)</td><td>" << std::fixed << std::setprecision(2) << seqMs << "</td></tr>";
    h << "<tr><td>Parallel (" << threads << " threads)</td><td>" << parMs << "</td></tr>";
    h << "<tr><td><b>Speedup</b></td><td><b>" << std::setprecision(2) << speedup << "x</b></td></tr>";
    h << "</table></body></html>";
}

// ---------------------------------------------------------------- commands
static int cmdGenerate(const Args& a) {
    if (a.positional.size() < 3) {
        std::cerr << "Usage: imgproc generate <out.bmp> <width> <height> [gradient|checker]\n";
        return 1;
    }
    std::string out = a.positional[0];
    int w = std::atoi(a.positional[1].c_str());
    int h = std::atoi(a.positional[2].c_str());
    std::string pat = a.positional.size() > 3 ? a.positional[3] : "gradient";
    if (w <= 0 || h <= 0) { std::cerr << "Invalid size.\n"; return 1; }

    Image img = makeTestImage(w, h, pat);
    std::string err;
    if (!saveBMP(out, img, err)) { std::cerr << "Error: " << err << "\n"; return 1; }
    std::cout << "Generated " << w << "x" << h << " " << pat
              << " test image -> " << out << "\n";
    return 0;
}

static int cmdFilter(const Args& a) {
    std::string in = a.get("input"), out = a.get("output");
    std::string fname = a.get("filter", "blur");
    std::string mode = a.get("mode", "both");
    int threads = a.has("threads") ? std::atoi(a.get("threads").c_str())
                                   : maxHardwareThreads();
    int radius = a.has("radius") ? std::atoi(a.get("radius").c_str()) : 3;
    int reps = a.has("reps") ? std::atoi(a.get("reps").c_str()) : 1;

    if (in.empty() || out.empty()) {
        std::cerr << "Usage: imgproc filter -i in.bmp -o out.bmp -f <filter> "
                     "[-t N] [-r R] [-m seq|par|both] [--html report.html]\n";
        return 1;
    }
    FilterType f;
    if (!parseFilter(fname, f)) {
        std::cerr << "Unknown filter '" << fname
                  << "'. Use: grayscale | blur | sharpen | edge\n";
        return 1;
    }

    Image img, result;
    std::string err;
    if (!loadBMP(in, img, err)) { std::cerr << "Error: " << err << "\n"; return 1; }

    std::cout << "Image : " << img.width << " x " << img.height
              << "  (" << img.pixelCount() << " pixels)\n";
    std::cout << "Filter: " << filterName(f);
    if (f == FilterType::Blur) std::cout << " (radius " << radius << ")";
    std::cout << "\nOpenMP: " << (openmpEnabled() ? "enabled" : "DISABLED")
              << ",  max threads = " << maxHardwareThreads() << "\n\n";

    double seqMs = 0, parMs = 0;
    if (mode == "seq" || mode == "both") {
        seqMs = timeFilter(img, result, f, /*parallel=*/false, 1, radius, reps);
        std::cout << "Sequential (1 thread)      : "
                  << std::fixed << std::setprecision(2) << seqMs << " ms\n";
    }
    if (mode == "par" || mode == "both") {
        parMs = timeFilter(img, result, f, /*parallel=*/true, threads, radius, reps);
        std::cout << "Parallel   (" << std::setw(2) << threads << " threads)     : "
                  << std::fixed << std::setprecision(2) << parMs << " ms\n";
    }
    if (mode == "both" && parMs > 0) {
        double sp = seqMs / parMs;
        std::cout << "Speedup                    : " << std::setprecision(2) << sp << "x\n";
        std::cout << "Efficiency                 : "
                  << std::setprecision(1) << (100.0 * sp / threads) << " %\n";
    }

    if (!saveBMP(out, result, err)) { std::cerr << "Error: " << err << "\n"; return 1; }
    std::cout << "\nSaved output -> " << out << "\n";

    if (a.has("html")) {
        writeHtmlReport(a.get("html"), in, out, f, seqMs, parMs, threads);
        std::cout << "Wrote HTML report -> " << a.get("html") << "\n";
    }
    return 0;
}

static int cmdBench(const Args& a) {
    std::string in = a.get("input");
    std::string fname = a.get("filter", "blur");
    int radius = a.has("radius") ? std::atoi(a.get("radius").c_str()) : 5;
    int reps = a.has("reps") ? std::atoi(a.get("reps").c_str()) : 3;
    int maxT = a.has("max-threads") ? std::atoi(a.get("max-threads").c_str())
                                    : maxHardwareThreads();
    if (in.empty()) {
        std::cerr << "Usage: imgproc bench -i in.bmp -f <filter> [-r R] "
                     "[--max-threads N] [--reps K] [--csv out.csv]\n";
        return 1;
    }
    FilterType f;
    if (!parseFilter(fname, f)) { std::cerr << "Unknown filter.\n"; return 1; }

    Image img, result;
    std::string err;
    if (!loadBMP(in, img, err)) { std::cerr << "Error: " << err << "\n"; return 1; }

    std::cout << "=== Thread-scaling benchmark ===\n";
    std::cout << "Image : " << img.width << "x" << img.height
              << " (" << img.pixelCount() << " px)\n";
    std::cout << "Filter: " << filterName(f);
    if (f == FilterType::Blur) std::cout << " radius=" << radius;
    std::cout << ",  reps=" << reps << " (median)\n";
    std::cout << "OpenMP: " << (openmpEnabled() ? "enabled" : "DISABLED") << "\n\n";

    // Sequential baseline.
    double base = timeFilter(img, result, f, false, 1, radius, reps);

    std::ofstream csv;
    bool wantCsv = a.has("csv");
    if (wantCsv) { csv.open(a.get("csv")); csv << "threads,time_ms,speedup,efficiency\n"; }

    std::cout << std::left << std::setw(9) << "Threads"
              << std::setw(14) << "Time (ms)"
              << std::setw(12) << "Speedup"
              << "Efficiency\n";
    std::cout << "---------------------------------------------\n";
    std::cout << std::left << std::setw(9) << "seq"
              << std::setw(14) << std::fixed << std::setprecision(2) << base
              << std::setw(12) << "1.00x" << "100.0 %\n";
    if (wantCsv) csv << "1," << base << ",1.00,100.0\n";

    for (int t = 2; t <= maxT; t *= 2) {
        double ms = timeFilter(img, result, f, true, t, radius, reps);
        double sp = base / ms;
        double eff = 100.0 * sp / t;
        std::cout << std::left << std::setw(9) << t
                  << std::setw(14) << std::fixed << std::setprecision(2) << ms
                  << std::setw(12) << (std::to_string((int)(sp * 100) / 100.0).substr(0,4) + "x")
                  << std::setprecision(1) << eff << " %\n";
        if (wantCsv) csv << t << "," << ms << "," << sp << "," << eff << "\n";
    }
    // Also test the exact hardware max if not a power of two.
    if ((maxT & (maxT - 1)) != 0) {
        double ms = timeFilter(img, result, f, true, maxT, radius, reps);
        double sp = base / ms, eff = 100.0 * sp / maxT;
        std::cout << std::left << std::setw(9) << maxT
                  << std::setw(14) << std::fixed << std::setprecision(2) << ms
                  << std::setw(12) << (std::to_string((int)(sp * 100) / 100.0).substr(0,4) + "x")
                  << std::setprecision(1) << eff << " %\n";
        if (wantCsv) csv << maxT << "," << ms << "," << sp << "," << eff << "\n";
    }
    if (wantCsv) std::cout << "\nWrote CSV -> " << a.get("csv") << "\n";
    return 0;
}

static void printHelp() {
    std::cout <<
    "Parallel Image Processing Tool (OpenMP)\n"
    "=======================================\n\n"
    "USAGE:\n"
    "  imgproc generate <out.bmp> <w> <h> [gradient|checker]\n"
    "  imgproc filter   -i <in.bmp> -o <out.bmp> -f <filter> [-t N] [-r R]\n"
    "                   [-m seq|par|both] [--html report.html] [--reps K]\n"
    "  imgproc bench    -i <in.bmp> -f <filter> [-r R] [--max-threads N]\n"
    "                   [--reps K] [--csv out.csv]\n\n"
    "FILTERS: grayscale | blur | sharpen | edge\n\n"
    "EXAMPLES:\n"
    "  imgproc generate images/sample.bmp 2000 2000\n"
    "  imgproc filter -i images/sample.bmp -o out.bmp -f blur -r 5 -t 8\n"
    "  imgproc bench  -i images/sample.bmp -f blur -r 7 --max-threads 8\n";
}

int main(int argc, char** argv) {
    if (argc < 2) { printHelp(); return 0; }
    std::string cmd = argv[1];
    if (cmd == "-h" || cmd == "--help" || cmd == "help") { printHelp(); return 0; }

    Args a = parseArgs(argc, argv, 2);
    if (cmd == "generate") return cmdGenerate(a);
    if (cmd == "filter")   return cmdFilter(a);
    if (cmd == "bench")    return cmdBench(a);

    std::cerr << "Unknown command '" << cmd << "'.\n\n";
    printHelp();
    return 1;
}
