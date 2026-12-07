# Lab 6 | Explanation guide

How to present the project, and short answers to likely questions. Run the notebook *before* presenting: the benchmark takes about 15 minutes.

## Presenting it (about 6 minutes)

| Step | Show | What to say |
|---|---|---|
| 1 | Notebook, "The idea" | "Lab 2 on a GPU: the image must hold its own result. Thousands of threads writing at once would overwrite neighbours that others still need." |
| 2 | The diagram | "Rows are split into bands, one block each. Kernel 1 copies the 3 rows each band needs. The end of that launch is a barrier for the whole GPU. Kernel 2 goes down each band row by row, with the block's threads sharing a row." |
| 3 | `conv.cu`, `main` | Steps 1–4 in the comments: one `cudaMallocManaged` buffer, bands of at least 32 rows and at most 160, timed launches, output from the same buffer. |
| 4 | `conv.cu`, `snapshot` | `prev`, `cur` and `after` are the original rows above, first and below. |
| 5 | `conv.cu`, `convolve` | The `next` line (two cases), the 9-term sum, the two `__syncthreads()`. |
| 6 | Notebook §2–3 | 111 by hand and 111 from the GPU; `PASS` from `test.py`; 0 sanitizer errors. |
| 7 | Notebook §5 | Fastest configuration per size, kernels against transfers, speedups. |

## Why is in-place hard on a GPU?

Pixel `(i,j)` needs the *original* values of its 8 neighbours. If every thread writes its result straight back, a neighbour may already have been overwritten when you read it. Blocks run in any order, and inside one kernel there is no barrier across all blocks.

## Where does each value come from?

For row `i` of a band:

| Needed | Read from | Why it is still original |
|---|---|---|
| Row `i-1` | `prev` | copied before row `i-1` was overwritten (by `snapshot` for the first row of the band) |
| Row `i` | `cur` | copied before row `i` is overwritten |
| Row `i+1`, inside the band | the image | only this block writes it, at the next step |
| Row `i+1`, below the band | `after` | the next block may already have overwritten it |

At the image's top and bottom edges, the snapshot copies the edge row itself (`max(first-1, 0)` and `min(last, rows-1)`). That is exactly the edge clamping, so no extra case is needed. The left and right edges use `l = max(j-1, 0)` and `r = min(j+1, cols-1)`.

## Why two `__syncthreads()` per row?

- **First:** the old `prev` buffer is about to be reused for the next row. Every thread must have finished reading it.
- **Second:** thread `j` reads `cur[j-1]` and `cur[j+1]`, which other threads copied. All copies must be done.

Both are inside `if (i + 1 < last)`, which has the same value for every thread of a block, so no thread skips a barrier the others wait at.

## Why at least 32 rows and at most 160 bands?

Each band keeps 3 rows of scratch. With many short bands the scratch would grow into a copy of the image: 320 bands of a 1000×1000 image would copy 96% of it. That would break "no temporary matrix". Two limits prevent that:

- **At most 160 bands:** the scratch is at most 480 rows, whatever `blocks` asks for. That is O(M), like Lab 2's O(p·M) with a fixed `p`. Without the cap, `blocks = N/32` would make the scratch grow with the image. The cap costs nothing: 160 is the largest configuration benchmarked, and the fastest one used only 40 bands.
- **At least 32 rows per band:** on an image of 32 rows or more, the scratch is at most 3/32 ≈ 9.4% of it. A smaller image is a single band of 3 rows: 30% of a 10×10 image, against 20% for the 2 rows `seq` keeps.

The price is that 1000×1000 uses at most 31 blocks, on a GPU with 40 multiprocessors.

## How does this follow the hint "many threads, aggregate when large"?

- One thread per pixel would be 10⁸ threads for 10000², and staying in place would then need copies around every tile: O(N·M) extra memory.
- Instead, up to 1024 threads compute each row together, and the bands run in parallel. The T4 holds at most 1024 threads per SM, so with 1024 threads per block only 40 bands run at once and the rest follow in waves. That is why 40, 80 and 160 bands × 1024 all take about 9 ms.
- Each thread aggregates one column of every row in its band.

## What is measured?

- `time_ms`: CPU loop time for `seq`; for `conv`, CUDA events around the two kernels, with the image already on the GPU.
- `with_transfers_ms`: for `conv`, moving the image to the GPU, the kernels, and moving it back.
- Reading, writing and CUDA start-up are not timed.

Every output is compared with the sequential one.

## Likely questions

- **Is the GPU copy of the image a second matrix?** With `cudaMallocManaged` there is a single allocation. The driver moves its pages between CPU and GPU; we never hold two matrices.
- **Why not `cudaMalloc` plus `cudaMemcpy`?** That would be a host matrix plus a device matrix. Managed memory meets the rule literally. `cudaMemPrefetchAsync` moved the image at about 10.7 GB/s, close to what the T4's PCIe 3.0 ×16 link allows. I did not compare it with `cudaMemcpy`.
- **Why are the scratch rows in global memory, not shared memory?** A 10000-int row is 40 KB, and three of them do not fit in a block's 48 KB of shared memory. The GPU caches serve the repeated reads of `j-1`, `j` and `j+1`.
- **What if there are more threads than columns?** The extra threads skip the column loops and only join the barriers.
- **Why is 10×10 not faster on the GPU?** Launching two kernels costs microseconds; the CPU filters 100 pixels in less time than that.
- **Why can the transfers cost more than the computation?** The kernels move at least 800 MB in 8.9 ms, ≥ 90 GB/s. Moving 400 MB each way over PCIe measured about 10.7 GB/s, so the transfers took about 75 ms, against 9 ms of computation.
