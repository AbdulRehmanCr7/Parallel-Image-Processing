# Makefile for the Parallel Image Processing tool (Linux / macOS / MinGW).
CXX      ?= g++
CXXFLAGS ?= -O3 -std=c++17 -fopenmp -Wall
SRC       = src/main.cpp src/image.cpp src/filters.cpp
TARGET    = imgproc

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

# Build a sample image, run a filter, and a scaling benchmark.
demo: $(TARGET)
	./$(TARGET) generate images/sample.bmp 2000 2000
	./$(TARGET) filter -i images/sample.bmp -o out_blur.bmp -f blur -r 5 --html report.html
	./$(TARGET) bench  -i images/sample.bmp -f blur -r 7

clean:
	rm -f $(TARGET) *.o out_*.bmp report.html results.csv

.PHONY: all demo clean
