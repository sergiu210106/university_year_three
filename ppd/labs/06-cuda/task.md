# Lab 6 project: Lab 2 in CUDA

Source: [project_requirements.md](material/project_requirements.md), [Lab 1](material/lab_1.md), [Lab 2](material/lab_2.md).

## Topic

The problem from Laboratory 2: apply a `k × k` convolution matrix (`k = 3`) to an `N × M` image **in place**.

- **Postcondition:** the initial matrix contains the filtered image.
- **No** other result matrix and **no** temporary matrix may be allocated. Only temporary vectors are allowed, with space complexity `O(n)`.
- Borders (from Lab 1): the image is virtually bordered with copies of its edge elements, e.g. `f[-1][j] = f[0][j]` and `f[-1][-1] = f[0][0]`.
- Input is read from `date.txt`, created beforehand with random numbers. The result goes to `output.txt`.

## CUDA observation

Only the Lab 1 problem itself is required, not Lab 1's data-distribution variants (rows, columns, blocks, delta). For CUDA, use a distribution suited to the CUDA programming style: you may create as many threads as there are elements to compute. When that number gets very large, some aggregation is possible and recommended. In general, an efficient CUDA implementation needs a large number of threads.

## Testing (from Lab 2)

| Image (`N × M`) | Kernel | Variants |
|---|---|---|
| 10 × 10 | 3 × 3 | sequential + CUDA |
| 1000 × 1000 | 3 × 3 | sequential + CUDA |
| 10000 × 10000 | 3 × 3 | sequential + CUDA |

- Repeat every test **10 times** and report the arithmetic mean.
- Use the same input file for every run. Verify every output against the sequential output.
- Measure only the computation, not reading or writing.

## Analysis

Compare performance in each case, and evaluate the space complexity.
