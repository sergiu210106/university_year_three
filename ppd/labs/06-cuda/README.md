# Lab 6 project | In-place 3×3 convolution in CUDA

See the [task](task.md). For the oral explanation and a suggested presentation order, see [information.md](information.md).

## Files

| File | What it is |
|---|---|
| [conv.cu](conv.cu) | **The solution**: the `snapshot` and `convolve` kernels plus `main` |
| [seq.cpp](seq.cpp) | Lab 2's sequential in-place version: the correct answer and the time to beat |
| [io.h](io.h) | Reads `date.txt` and writes `output.txt` (shared by both programs) |
| [generate_input.cpp](generate_input.cpp) | Random input: Lab 2's generator, pixels `0..255`, weights `-5..5` |
| [test.py](test.py) | Compares `seq` and `conv` with a plain Python convolution on small images |
| [benchmark.py](benchmark.py) | 10 runs of every configuration; every output must equal the sequential one |
| [conv_cuda.ipynb](conv_cuda.ipynb) | Colab notebook: mounts Drive, builds, demo, test, benchmark, results |

## Run it on Colab

1. Upload this `06-cuda` folder to Google Drive as **`My Drive/06-cuda`**.
2. In Drive, open `conv_cuda.ipynb` with Google Colab.
3. Choose *Runtime → Change runtime type → T4 GPU*.
4. Choose *Runtime → Run all*. Allow the Drive access prompt.

The notebook:
- copies the sources to Colab's local disk, so the large test files stay out of Drive;
- builds with `nvcc -O2 -arch=sm_75` and `g++ -O2`;
- runs the demo, the test and the benchmark (about 15 minutes);
- writes `times.csv`, `averages.csv` and `env.txt` back into the Drive folder.

After changing a source file, upload it to Drive again before re-running.

## How it works

**One matrix.** The image is a single `cudaMallocManaged` buffer, which the CPU and the GPU both use. The file is read into it, the GPU overwrites it, and the output is written from it. There is no host copy plus device copy, and no result matrix.

**Bands.** The `N` rows are split into `max(1, min(blocks, N/32, 160))` bands, one per CUDA block. This is the same balanced split as Lab 2's threads. Every band has at least 32 rows (or there is a single band, if the image has fewer), and there are never more than 160 bands. The threads of a block share the columns of each row (`j = tid, tid + T, …`). So each row is computed by up to 1024 threads at once, and the bands run in parallel, as many at a time as the GPU can hold (see Analysis). Each thread handles one column in every row of its band: the "aggregation" the requirements recommend for large images.

**Two kernels.**

1. `snapshot`: each block copies three *original* rows into its 3 scratch rows: the row above its band (`prev`), its first row (`cur`) and the row below (`after`). It only reads the image.
2. The end of a kernel launch is a barrier for the whole GPU, so all the copies exist before anything is overwritten.
3. `convolve`: each block goes down its band. For row `i`:
   - read `prev`, `cur` and *next*. *Next* is image row `i+1`, still original because only this block writes it, later. For the band's last row, *next* is the saved `after`.
   - write row `i` into the image.
   - then `__syncthreads()`, `prev ← cur`, `cur ← next`, `__syncthreads()`.

This is Lab 2's *Variant 1b* (copy, barrier, update) moved onto the GPU. The edges need no special case: at the image's last row, `after` is that same row, which is exactly the edge clamping.

## Why it is correct

- **One writer per pixel:** bands do not overlap, and inside a band each column of a row belongs to one thread.
- **Every value read is original:**
  - `prev` and `cur` are copies made before those rows were overwritten.
  - Image row `i+1` inside the band has not been written yet.
  - The row below the band may already have been overwritten by the next block, so it comes from `after`.
- **Barriers:** the first `__syncthreads()` keeps `prev` until every thread has read it. The second makes the whole new `cur` visible, because neighbours read `cur[j±1]`. Both are inside `if (i + 1 < last)`, which is the same for every thread of the block.
- **Tests:**
  - `test.py`: 192 checks covering the worked example, 1×1, one row, one column, and random images split into 1–8 uneven bands, with more and fewer threads than columns.
  - `compute-sanitizer` memcheck.
  - The benchmark compares every output byte for byte with the sequential one.

## Complexity

`N × M` image, `q` bands, `T` threads per block.

| | Sequential (CPU) | CUDA |
|---|---|---|
| Work | O(NM) | O(NM), plus copying 3 rows per band |
| Time | O(NM) | O(⌈N/q⌉ · ⌈M/T⌉), plus two launches and 2 barriers per row |
| Image | NM ints (one `vector<int>`) | NM ints (one managed buffer) |
| Extra vectors | 2 rows: 2M ints | 3 rows per band: 3qM ints, q ≤ 160, so at most 480M ints |
| Extra / image | 2/N | 3q/N ≤ 3/32 ≈ 9.4% (for N ≥ 32) |

Two limits keep the scratch from turning into a hidden second matrix:

- **At most 160 bands:** the scratch is at most 480 rows, whatever the `blocks` argument asks for. So it is O(M), like Lab 2's O(pM) with a fixed `p`. Without this cap, `blocks` could grow with `N` and the scratch would grow with the image.
- **At least 32 rows per band:** on small images, the scratch stays a small fraction of the image. Without it, 320 bands of a 1000×1000 image would copy 96% of the image.

For 10000×10000 the image is 400 MB, and the scratch is 2.4 MB (20 bands) to 19.2 MB (160 bands).

## Measurement

- `seq` prints its computation time, measured with `steady_clock` around the loop.
- `conv` prints two times, measured with CUDA events:
  - `time_ms`: the two kernels only, with the image already on the GPU. This is the "computation only" time the lab asks for.
  - `with_transfers_ms`: moving the image to the GPU, the kernels, and moving it back.
- Reading, writing and CUDA start-up are not timed.
- For each size, `benchmark.py`:
  - generates one input (seed `31N + 17M + 3`, as in Lab 2) and makes the sequential reference;
  - runs `seq` and every configuration 10 times: blocks `{20, 40, 80, 160}` × threads `{128, 256, 512, 1024}`. The band rule turns 10×10 into 1 band and caps 1000×1000 at 31 bands; duplicate configurations run once;
  - stops at the first output that differs from the reference.
- `speedup = mean seq time / mean CUDA time`.

| File | Columns |
|---|---|
| `times.csv` | `program,size,blocks,threads,run,time_ms,with_transfers_ms` |
| `averages.csv` | `program,size,blocks,threads,time_ms,with_transfers_ms,speedup,speedup_with_transfers` |

`blocks` is the number of bands actually used.

## Results

**Machine** (`env.txt`): Google Colab, NVIDIA Tesla T4 (40 SMs, driver 580.82.07), CUDA 13.0, Intel Xeon @ 2.00 GHz.

There were 310 runs: 31 configurations × 10. **Every output was identical to the sequential one.** All times are the mean of 10 runs (`averages.csv`), in ms.

### Summary: CPU against the fastest CUDA configuration

| Image | `seq` | Fastest CUDA (bands × threads) | Kernels | Speedup | With transfers | Speedup with transfers |
|---|---:|---|---:|---:|---:|---:|
| 10 × 10 | 0.0011 | 1 × 1024 | 0.0258 | 0.04× | 0.5598 | 0.002× |
| 1000 × 1000 | 4.1459 | 31 × 1024 | 0.0616 | 67.3× | 1.8815 | 2.2× |
| 10000 × 10000 | 407.1653 | 40 × 1024 | 8.8689 | 45.9× | 87.2389 | 4.7× |

### 10000 × 10000

Kernels only:

| Bands \ threads | 128 | 256 | 512 | 1024 |
|---|---:|---:|---:|---:|
| 20 | 44.67 | 25.04 | 15.23 | 10.17 |
| 40 | 28.58 | 17.03 | 10.84 | **8.87** |
| 80 | 17.82 | 11.73 | 10.37 | 8.89 |
| 160 | 12.00 | 10.72 | 10.46 | 9.00 |

With transfers:

| Bands \ threads | 128 | 256 | 512 | 1024 |
|---|---:|---:|---:|---:|
| 20 | 121.46 | 99.01 | 88.69 | 86.12 |
| 40 | 103.89 | 92.78 | 83.16 | 87.24 |
| 80 | 95.14 | 87.30 | 84.13 | 81.98 |
| 160 | 84.70 | 86.08 | 85.47 | **81.95** |

### 1000 × 1000

The band rule allows at most 1000 / 32 = 31 bands, so 40, 80 and 160 blocks all become 31.

| Bands \ threads | 128 | 256 | 512 | 1024 |
|---|---:|---:|---:|---:|
| 20 (kernels) | 0.2104 | 0.1438 | 0.0948 | 0.1020 |
| 31 (kernels) | 0.1434 | 0.0924 | 0.0677 | **0.0616** |
| 20 (with transfers) | 1.9090 | 1.6404 | 1.8020 | **1.5895** |
| 31 (with transfers) | 2.0666 | 1.7373 | 1.6988 | 1.8815 |

### 10 × 10

There is a single band of 10 rows.

| Threads | 128 | 256 | 512 | 1024 |
|---|---:|---:|---:|---:|
| Kernels | 0.0379 | 0.0317 | 0.0515 | **0.0258** |
| With transfers | 0.4922 | 0.5796 | **0.4330** | 0.5598 |

### Spread between runs

- The CUDA kernel times for 10000² vary by less than 0.5% between runs.
- For 10×10 the GPU times vary by as much as their mean, so their order is noise.
- `seq` had one slow outlier run for each large size: 689 ms against 365–384 ms for 10000², and 7.1 ms against 3.5–4.7 ms for 1000². These outliers raise the means.
- Using medians instead, `seq` takes 375.5 ms and 3.69 ms. The best speedups then become 42.3× for 10000² and 59.9× for 1000².

## Analysis

**CPU against GPU.**
- On the two large images the kernels are much faster than the CPU: 67× for 1000² and 46× for 10000².
- On 10×10 the GPU is 23–47× *slower*. The CPU filters 100 pixels in about 1 µs. The GPU needs tens of µs just to launch two kernels and to run 10 rows × 2 barriers with one warp doing the work.
- 1000² probably gets a higher speedup than 10000² because its 4 MB image is about the size of the T4's 4 MB L2 cache. The 400 MB image has to go to DRAM.

**Kernels against transfers.**
- Moving the image to the GPU and back costs far more than computing it:
  - 10000²: about 73–78 ms of the 82–87 ms total, so about 90% of the time. That is 800 MB in about 75 ms, ≈ 10.7 GB/s, the speed of the T4's PCIe 3.0 ×16 link.
  - 1000²: about 1.5–1.9 ms for 8 MB, ≈ 5 GB/s. The fixed cost of each prefetch is already a large part of it.
  - 10×10: about 0.4–0.5 ms, which is pure overhead.
- With transfers, the GPU is still 4.7× faster than the CPU for 10000², and 2.2× for 1000². This is worth it only if the image is already on the GPU, or stays there for more work.
- The fastest kernels for 10000² process at least 800 MB, reading every pixel once and writing it once, in 8.87 ms. That is ≥ 90 GB/s, about 28% of the T4's 320 GB/s peak. The rest of the time goes to the row copy into `cur` and the two barriers per row.

**Number of blocks and threads (10000²).**
- The time depends mostly on the *total* number of threads, bands × threads:

  | Total threads | Time (ms) |
  |---:|---:|
  | 2 560 | 44.7 |
  | 5 120 | 25.0–28.6 |
  | 10 240 | 15.2–17.8 |
  | 20 480 | 10.2–12.0 |
  | 40 960 or more | 8.9–10.7 |

- The kernel is limited by memory, so more threads in flight hide more of the memory latency.
- What matters is how many threads are in flight, not how many SMs are busy. 20 × 1024 keeps only 20 of the 40 SMs busy, yet at 10.17 ms it beats 160 × 128 (12.00 ms), which uses all 40.
- Above 40 960 = 40 SMs × 1024 threads, nothing more is gained. That is the most threads the T4 can hold at once.
- With 1024 threads per block, an SM holds only one block. So only 40 bands run at the same time, and 80 or 160 bands run in 2 or 4 waves. That is why 40, 80 and 160 bands × 1024 all take about 9 ms.
- More bands help only when the blocks are small: with 128 threads, going from 20 to 160 bands makes the kernels 3.7× faster.

**Number of blocks and threads (1000²).**
- The 32-row minimum caps the image at 31 bands, so at most 31 of the 40 SMs are busy.
- More threads per block make up for this: from 128 to 1024 threads, 31 bands get 2.3× faster.
- With 1024 threads, 24 threads of each block have no column (1000 < 1024) and only join the barriers.

**Lab 2 for context.** The machines differ, so this is only a rough comparison.
- Lab 2's C++ on an Apple M4 Pro took 174.6 ms sequentially and 23.4 ms with 16 threads for 10000². The Colab Xeon's sequential run is about 2× slower (375–407 ms), which makes the GPU speedups here larger.
- The T4 kernels (8.9 ms) are still 2.6× faster than Lab 2's best parallel CPU time. With transfers (82 ms) they are slower.

**Space.** The image is one buffer in every case; the only extra memory is the scratch rows.

| Image | Image size | CUDA scratch (3 rows per band) | Scratch / image | `seq` extra (2 rows) |
|---|---:|---:|---:|---:|
| 10 × 10 | 400 B | 1 band: 120 B | 30% | 80 B (20%) |
| 1000 × 1000 | 4 MB | 20–31 bands: 240–372 KB | 6.0–9.3% | 8 KB (0.2%) |
| 10000 × 10000 | 400 MB | 20–160 bands: 2.4–19.2 MB | 0.6–4.8% | 80 KB (0.02%) |

- Bands are capped at 160, so the scratch is at most 480 rows: O(M), never a second matrix. Lab 2's CPU version also needs O(pM).
- The 30% for 10×10 is only because the image has fewer than 32 rows. It is still 3 rows of 10 ints, one more row than `seq` keeps.
- The fastest 10000² configuration, 40 × 1024, uses 4.8 MB of scratch, 1.2% of the image. Using 160 bands, with 4× the scratch, makes it no faster.
