# Lab 4 | Parallel Grade Aggregation

The C++20 solution implements the sequential method and the semaphore-based parallel method from [the assignment](task.md).

See the [study guide](study_guide.md) for a presentation outline, code walkthrough, and runnable demo.

## Build and run

From the labs workspace:

```bash
bash 04-assignment/scripts/build.sh
04-assignment/build/seq /path/to/project-files /path/to/Results.txt
04-assignment/build/par 4 2 /path/to/project-files /path/to/Results.txt
python3 04-assignment/scripts/run_tests.py
```

The build uses `c++` by default. Set `CXX` to select another C++20 compiler. The test runner uses Python 3.8 or newer and rebuilds both programs.

Both programs accept an optional input directory and output path. By default they read `project1.txt` through `project10.txt` and write `Results.txt` in the current directory. Each input line contains an integer pair such as `(12, 9)`. Blank lines are allowed. Project grades range from 0 through 10. Each project file may contain at most one record per student. A student may appear in multiple project files. Both programs assume this input rule holds. Each observed student appears once in the output, in ascending ID order, with their total divided by 10. For example, a student with only that one grade appears as `(12, 0.9)`.

The parallel program takes the total thread count `p` and reader count `p_r`, including the main thread. A separate mutex protects the linked list across each search and update. Only after all readers have finished does the main thread close the queue and release one extra semaphore permit per worker. Workers finish any queued records before exiting. The main thread joins the workers before writing results.

## Verification and performance

The suite checks both methods against hand-calculated results, empty projects, malformed records, and missing files. It also checks that input failures preserve an existing output, that invalid thread counts fail, and that all 70 timed outputs match the sequential reference.

The benchmark reuses one dataset generated with seed 4100, with all 100 students represented and 70 to 100 distinct IDs per project. Each configuration runs ten times. Both programs use `std::chrono::high_resolution_clock`. The timer includes input, aggregation, thread startup and joins for the parallel method, and output through stream close. Input generation, process launch, and output comparisons are outside the timer. Speedup is the sequential median divided by the parallel median.

| Method | Threads | Readers | Median ms | Speedup |
| --- | ---: | ---: | ---: | ---: |
| Sequential | 1 | 1 | 0.629479 | Baseline |
| Parallel | 4 | 2 | 0.758750 | 0.830× |
| Parallel | 4 | 3 | 0.595876 | 1.056× |
| Parallel | 8 | 2 | 1.246583 | 0.505× |
| Parallel | 8 | 3 | 1.121917 | 0.561× |
| Parallel | 16 | 2 | 3.198895 | 0.197× |
| Parallel | 16 | 3 | 2.639229 | 0.239× |

Measured on macOS 27.2.1 (arm64) with Apple Clang 21.0.0. Four threads with three readers had the lowest median in this run. The fastest configuration varied across runs on this small workload. Rerunning the suite replaces [times.csv](times.csv) and prints a fresh summary.
