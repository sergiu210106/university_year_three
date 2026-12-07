// io.h - read date.txt and write output.txt (used by seq.cpp and conv.cu).
//
// date.txt:   rows cols          output.txt:  rows cols
//             rows x cols pixels              rows x cols filtered pixels
//             3
//             3 x 3 kernel
#pragma once

#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

inline void die(const char *message) {
    fprintf(stderr, "error: %s\n", message);
    exit(1);
}

// Loads the whole file into memory; next() parses the next integer.
struct InputFile {
    std::string text;
    const char *pos;

    explicit InputFile(const char *path) {
        FILE *file = fopen(path, "rb");
        if (!file) die("cannot open the input file");
        fseek(file, 0, SEEK_END);
        text.resize(ftell(file));
        fseek(file, 0, SEEK_SET);
        if (fread(text.data(), 1, text.size(), file) != text.size()) die("cannot read the input file");
        fclose(file);
        pos = text.c_str();
    }

    int next() {
        char *end;
        long value = strtol(pos, &end, 10);
        if (end == pos) die("the input file is incomplete or has a non-number");
        pos = end;
        return static_cast<int>(value);
    }

    void read_size(int &rows, int &cols) {
        rows = next();
        cols = next();
        if (rows < 1 || cols < 1) die("rows and columns must be positive");
    }

    void read_kernel(int kernel[9]) {
        if (next() != 3) die("the kernel size must be 3");
        for (int k = 0; k < 9; ++k) kernel[k] = next();
    }
};

// Writes "rows cols", then one line of space-separated values per image row.
inline void write_output(const char *path, const int *image, int rows, int cols) {
    FILE *file = fopen(path, "wb");
    if (!file) die("cannot create the output file");
    fprintf(file, "%d %d\n", rows, cols);
    std::vector<char> line(static_cast<size_t>(cols) * 12 + 1);  // 12 chars fit any int and a space
    for (int i = 0; i < rows; ++i) {
        char *end = line.data();
        for (int j = 0; j < cols; ++j) {
            if (j > 0) *end++ = ' ';
            end = std::to_chars(end, line.data() + line.size(), image[static_cast<size_t>(i) * cols + j]).ptr;
        }
        *end++ = '\n';
        fwrite(line.data(), 1, end - line.data(), file);
    }
    if (fclose(file) != 0) die("cannot write the output file");
}
