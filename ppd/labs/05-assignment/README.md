# Lab 5 | Parallel grade totals with a lock per node

See the [task](task.md) and the [full requirements](requirements.md). For an explanation of the code, see [information.md](information.md).

## Build and run

From this folder:

```bash
bash scripts/build.sh
build/seq /path/to/project-files
build/par 2 4 20 /path/to/project-files
python3 scripts/run_tests.py
```

The numbers after `par` are readers, workers and `MAX`. Both programs write `Results.txt` and `Cheaters.txt` in the current folder and print the time in milliseconds.

## How it works

1. Readers read the project files and put the records in the queue.
2. Workers take records out and update two lists: results and cheaters.
3. The main thread is also a reader. When all readers finish, it closes the queue.
4. Workers empty the queue and stop. Then the main thread writes the two files.

| File | What it holds |
| --- | --- |
| `cpp/list.hpp` | The hand-written list, and `process`, which handles one record |
| `cpp/queue.hpp` | The queue with at most `MAX` records |
| `cpp/common.hpp` | Reading and writing files, timing |
| `cpp/seq.cpp`, `cpp/par.cpp` | The two programs |

## Why it is safe

- **Locks:** a worker walks the list locking the next node before it unlocks the previous one. To change the list, it holds both.
- **Same ID twice:** both workers need the same previous node, so one waits for the other.
- **`-1`:** the worker checks or updates the cheaters list while it holds the result locks. A removed student cannot come back.
- **No deadlock:** locks always go left to right, and results before cheaters.
- **Deleting:** to reach a node, a worker must hold the one before it. So nobody can be waiting for a node that is being deleted.
- **Queue:** readers wait on `not_full` and workers wait on `not_empty`.

`seq` uses the same list with a lock that does nothing, so its time includes no locking.

## Results

Median of ten runs per setup. All 190 runs matched the sequential output. Speedup = sequential time / parallel time.

| Program | p_r | p_w | MAX | Median ms | Speedup |
| --- | ---: | ---: | ---: | ---: | ---: |
| seq | - | - | - | 1.048 | 1.000 |
| par | 2 | 2 | 20 | 24.946 | 0.042 |
| par | 2 | 2 | 50 | 19.592 | 0.053 |
| par | 2 | 4 | 20 | 29.136 | 0.036 |
| par | 2 | 4 | 50 | 32.233 | 0.033 |
| par | 2 | 12 | 20 | 95.069 | 0.011 |
| par | 2 | 12 | 50 | 92.509 | 0.011 |
| par | 4 | 2 | 20 | 26.750 | 0.039 |
| par | 4 | 2 | 50 | 25.351 | 0.041 |
| par | 4 | 4 | 20 | 25.497 | 0.041 |
| par | 4 | 4 | 50 | 26.682 | 0.039 |
| par | 4 | 12 | 20 | 88.100 | 0.012 |
| par | 4 | 12 | 50 | 82.647 | 0.013 |
| par | 6 | 2 | 20 | 30.639 | 0.034 |
| par | 6 | 2 | 50 | 31.197 | 0.034 |
| par | 6 | 4 | 20 | 26.730 | 0.039 |
| par | 6 | 4 | 50 | 27.535 | 0.038 |
| par | 6 | 12 | 20 | 75.473 | 0.014 |
| par | 6 | 12 | 50 | 80.147 | 0.013 |

Measured on an AMD Ryzen 7 4800H (16 logical CPUs), WSL2, GCC 13.3. All timings are in [times.csv](times.csv).

Every parallel setup is slower than the sequential program. The likely reasons:

- Each record needs very little work.
- A worker locks and unlocks about 150 nodes per record on average, and every walk begins at the same start node.
- Workers walk in a line and cannot overtake each other. Twelve workers are the slowest.
- Starting threads and waiting on the small queue also cost time.
