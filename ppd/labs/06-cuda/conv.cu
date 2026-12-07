// conv.cu - Lab 2 (in-place 3x3 convolution) on the GPU.
// Usage: conv <input> <output> <blocks> <threads_per_block>
// Prints: <kernels_ms> <with_transfers_ms>
//
// The rows are split into bands, one CUDA block per band:
//   1. snapshot: every block copies the ORIGINAL rows it will need into 3 scratch rows.
//   2. The end of a kernel launch is a barrier for the whole GPU: all copies are done.
//   3. convolve: every block walks its band row by row and overwrites it in place;
//      the threads of a block share the columns of each row.
#include "io.h"

#include <algorithm>

void check(cudaError_t result) {
    if (result != cudaSuccess) die(cudaGetErrorString(result));
}

__constant__ int K[9];  // the 3x3 kernel, row by row

// The most bands (= blocks) ever used, whatever is asked for: 4 per SM of a T4. This bounds the
// scratch by a constant number of rows. On the T4, more than 40 bands of 1024 threads gained nothing.
constexpr int MAX_BANDS = 160;

// Band b covers rows [band_start(b), band_start(b+1)): the same balanced split as Lab 2's threads.
__device__ int band_start(int b, int bands, int rows) {
    return static_cast<int>(static_cast<long long>(b) * rows / bands);
}

// Kernel 1: block b saves the rows its band needs, before anyone overwrites them:
//   prev = row above the band, cur = first row of the band, after = row below the band.
__global__ void snapshot(const int *image, int *scratch, int rows, int cols, int bands) {
    int first = band_start(blockIdx.x, bands, rows);
    int last = band_start(blockIdx.x + 1, bands, rows);  // one past the band
    int above = max(first - 1, 0), below = min(last, rows - 1);  // clamped at the image edges
    int *prev = scratch + static_cast<size_t>(blockIdx.x) * 3 * cols;
    int *cur = prev + cols, *after = cur + cols;
    for (int j = threadIdx.x; j < cols; j += blockDim.x) {
        prev[j] = image[static_cast<size_t>(above) * cols + j];
        cur[j] = image[static_cast<size_t>(first) * cols + j];
        after[j] = image[static_cast<size_t>(below) * cols + j];
    }
}

// Kernel 2: block b computes its rows top to bottom, writing them straight into the image.
// Before row i: prev = original row i-1, cur = original row i.
__global__ void convolve(int *image, int *scratch, int rows, int cols, int bands) {
    int first = band_start(blockIdx.x, bands, rows);
    int last = band_start(blockIdx.x + 1, bands, rows);
    int *prev = scratch + static_cast<size_t>(blockIdx.x) * 3 * cols;
    int *cur = prev + cols, *after = cur + cols;

    for (int i = first; i < last; ++i) {
        // Original row i+1: our own image row (we overwrite it only later), or, for the band's
        // last row, the saved row below the band (the next block may have overwritten it already).
        const int *next = i + 1 < last ? image + static_cast<size_t>(i + 1) * cols : after;
        int *out = image + static_cast<size_t>(i) * cols;
        for (int j = threadIdx.x; j < cols; j += blockDim.x) {
            int l = max(j - 1, 0), r = min(j + 1, cols - 1);  // left/right edge clamping
            out[j] = K[0] * prev[l] + K[1] * prev[j] + K[2] * prev[r]
                   + K[3] * cur[l]  + K[4] * cur[j]  + K[5] * cur[r]
                   + K[6] * next[l] + K[7] * next[j] + K[8] * next[r];
        }
        if (i + 1 < last) {
            __syncthreads();                                  // everyone is done reading prev
            int *old = prev;
            prev = cur;                                       // prev = original row i
            cur = old;
            for (int j = threadIdx.x; j < cols; j += blockDim.x) cur[j] = next[j];  // original row i+1
            __syncthreads();                                  // the whole new cur is ready
        }
    }
}

// Moves the unified-memory image to the GPU or back to the CPU (the call changed in CUDA 13).
void prefetch(int *image, size_t bytes, bool to_gpu) {
#if CUDART_VERSION >= 13000
    cudaMemLocation where{};
    where.type = to_gpu ? cudaMemLocationTypeDevice : cudaMemLocationTypeHost;
    where.id = 0;
    check(cudaMemPrefetchAsync(image, bytes, where, 0));
#else
    check(cudaMemPrefetchAsync(image, bytes, to_gpu ? 0 : cudaCpuDeviceId));
#endif
}

int main(int argc, char **argv) {
    if (argc != 5) die("usage: conv <input> <output> <blocks> <threads_per_block>");
    int blocks = atoi(argv[3]), threads = atoi(argv[4]);
    if (blocks < 1 || threads < 32 || threads > 1024 || threads % 32 != 0)
        die("blocks must be >= 1; threads per block a multiple of 32, at most 1024");

    // 1. Read date.txt into ONE unified-memory buffer: the CPU and the GPU both use it,
    //    so it is the only image matrix (no host copy + device copy, no result matrix).
    InputFile input(argv[1]);
    int rows, cols, kernel[9];
    input.read_size(rows, cols);
    size_t bytes = static_cast<size_t>(rows) * cols * sizeof(int);
    int *image;
    check(cudaMallocManaged(&image, bytes));
    for (size_t k = 0; k < static_cast<size_t>(rows) * cols; ++k) image[k] = input.next();
    input.read_kernel(kernel);
    check(cudaMemcpyToSymbol(K, kernel, sizeof kernel));

    // 2. At most MAX_BANDS bands, so the scratch (3 rows per band) is at most 480 rows: O(cols),
    //    whatever <blocks> asks for. Bands also have at least 32 rows, so on an image of 32 rows
    //    or more the scratch is at most 3/32 of it.
    int bands = std::max(1, std::min({blocks, rows / 32, MAX_BANDS}));
    int *scratch;
    check(cudaMalloc(&scratch, static_cast<size_t>(bands) * 3 * cols * sizeof(int)));

    // 3. Run, timed with CUDA events: the kernels alone, and the kernels plus both transfers.
    cudaEvent_t start, kernels_start, kernels_end, end;
    for (cudaEvent_t *event : {&start, &kernels_start, &kernels_end, &end}) check(cudaEventCreate(event));
    check(cudaEventRecord(start));
    prefetch(image, bytes, true);
    check(cudaEventRecord(kernels_start));
    snapshot<<<bands, threads>>>(image, scratch, rows, cols, bands);
    convolve<<<bands, threads>>>(image, scratch, rows, cols, bands);
    check(cudaGetLastError());
    check(cudaEventRecord(kernels_end));
    prefetch(image, bytes, false);
    check(cudaEventRecord(end));
    check(cudaDeviceSynchronize());  // waits for all of it; reports errors from inside the kernels

    float kernels_ms, with_transfers_ms;
    check(cudaEventElapsedTime(&kernels_ms, kernels_start, kernels_end));
    check(cudaEventElapsedTime(&with_transfers_ms, start, end));

    // 4. Write output.txt from the same buffer.
    write_output(argv[2], image, rows, cols);
    printf("%.6f %.6f\n", kernels_ms, with_transfers_ms);
    check(cudaFree(scratch));
    check(cudaFree(image));
}
