// seq.cpp - CPU reference (Lab 2): in-place 3x3 convolution with two row vectors.
// Usage: seq <input> <output>        Prints: <time_ms>
#include "io.h"

#include <algorithm>
#include <chrono>

int main(int argc, char **argv) {
    if (argc != 3) die("usage: seq <input> <output>");

    InputFile input(argv[1]);
    int rows, cols, kernel[9];
    input.read_size(rows, cols);
    std::vector<int> image(static_cast<size_t>(rows) * cols);  // the only matrix
    for (int &pixel : image) pixel = input.next();
    input.read_kernel(kernel);

    auto start = std::chrono::steady_clock::now();
    // Before row i: prev = original row i-1, cur = original row i (row -1 is row 0: edge clamping).
    std::vector<int> prev(image.begin(), image.begin() + cols);
    std::vector<int> cur = prev;
    for (int i = 0; i < rows; ++i) {
        // Row i+1 is still original in the image; below the last row, the edge row repeats.
        const int *next = i + 1 < rows ? &image[static_cast<size_t>(i + 1) * cols] : cur.data();
        int *out = &image[static_cast<size_t>(i) * cols];
        for (int j = 0; j < cols; ++j) {
            int l = std::max(j - 1, 0), r = std::min(j + 1, cols - 1);  // left/right edge clamping
            out[j] = kernel[0] * prev[l] + kernel[1] * prev[j] + kernel[2] * prev[r]
                   + kernel[3] * cur[l]  + kernel[4] * cur[j]  + kernel[5] * cur[r]
                   + kernel[6] * next[l] + kernel[7] * next[j] + kernel[8] * next[r];
        }
        if (i + 1 < rows) {
            prev.swap(cur);                             // prev = original row i
            std::copy(next, next + cols, cur.begin());  // cur  = original row i+1
        }
    }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();

    write_output(argv[2], image.data(), rows, cols);
    printf("%.6f\n", ms);
}
