# Lab 4 study guide

## Presentation outline

1. Show how two shuffled project files become one sorted list of final grades.
2. Trace four threads from file assignment through queue closure and output.
3. Demo both programs, compare their results, and explain the measured speedup.

For a source reference, jump to the [code walkthrough by component](#5-code-walkthrough-by-component).

## 1. Read and aggregate grades

The program reads ten project files. Each file may contain one record per student, and the same student can appear across projects. A student’s absence from a project file contributes zero. All ten project files must exist, and an empty file is valid. The final grade is the sum of the observed grades divided by ten.

In [`seq.cpp`](cpp/seq.cpp), the main thread starts the timer and calls `read_project` for each file in numeric order. In [`grades.hpp`](cpp/grades.hpp), `read_project` parses each nonblank line as `(ID, GradeP)`, checks that the grade is an integer between 0 and 10, and passes the record to its caller's callback. The sequential callback calls `add_record` immediately.

Suppose the first two files contain these records in submission order and the other eight files are empty. Student 12 appears in both files, while student 30 is missing project 2.

| File | Record read | Sorted list of running totals |
| --- | --- | --- |
| `project1.txt` | `(30, 10)` | `(30, 10)` |
| `project1.txt` | `(12, 3)` | `(12, 3) → (30, 10)` |
| `project2.txt` | `(12, 6)` | `(12, 9) → (30, 10)` |
| `project2.txt` | `(2, 5)` | `(2, 5) → (12, 9) → (30, 10)` |

`add_record` walks the `std::forward_list` until it reaches the first ID greater than or equal to the incoming one. It adds to the total if the ID matches. Otherwise it inserts after the previous position, which can be `before_begin()` for an insertion at the front.

After the final project, `write_results` visits the list in order. It prints integer division by ten as the whole part and the remainder as the tenths digit. Student 12 has a total of 9, so `9 / 10` gives the whole part 0 and `9 % 10` gives the digit 9.

```text
(2, 0.5)
(12, 0.9)
(30, 1.0)
```

## 2. Run the same aggregation in parallel

In [`par.cpp`](cpp/par.cpp), the main thread validates the thread counts, starts the timer, and calls `aggregate`. With `p = 4` and `p_r = 2`, `aggregate` starts two workers and one other reader, then the main thread runs reader 0. Each reader starts at its zero-based file index and advances by two.

| Thread | Work |
| --- | --- |
| Main thread, reader 0 | Projects 1, 3, 5, 7, 9 |
| Reader 1 | Projects 2, 4, 6, 8, 10 |
| Two workers | Dequeue records from the same queue and update the same list |

1. **Produce.** Each reader calls `read_project`. Its callback pushes the parsed record under the queue mutex, unlocks the mutex, then releases one semaphore permit.
2. **Consume.** A worker acquires a permit before taking the queue mutex. It removes a record, leaves `pop` and releases the queue mutex, then takes the list mutex to call `add_record`. For example, one worker can dequeue `(12, 6)` and another can dequeue `(12, 3)`. Either can acquire the list mutex first, and both contributions end up in the same node.
3. **Wait for more work.** If the queue temporarily runs dry while readers are still working, workers that call `pop` wait when no permits are available. The semaphore starts at zero and a later push releases a permit. An empty queue during production does not signal completion.
4. **Close and drain.** After finishing its own files and joining the other reader, the main thread marks the queue closed under the queue mutex and releases two extra permits, one per worker. A worker that acquires a permit still takes a record if the queue contains one. Because each queued record already had a permit issued for it and closure adds one permit per worker, each worker can eventually see an empty, closed queue and exit.
5. **Join and write.** An empty queue can coexist with a worker holding a dequeued record that it still needs to add. Joining both workers ensures all list updates have finished before the main thread writes. If a thread reported an error, `aggregate` rethrows it after the joins and the program skips writing. On success, the timer stops after the results file closes.

## 3. Explain why the result is correct

- The **semaphore** lets workers wait for records or for shutdown. The **queue mutex** protects the queue and its closed flag as threads read and modify them.
- The **list mutex** covers the search and subsequent update or insertion together. If two workers searched outside that critical section, both could conclude that the same ID was absent, or one could traverse the list during an insertion. Locking the entire operation preserves sorted order and one node per ID.
- Round-robin assignment gives each file to one reader. The queue hands each record to one worker, and the worker adds it once. Each student's sum uses integer addition, so processing the records in a different order yields the same total and sorted output.

## 4. Demo and interpret the benchmark

Run this from the labs workspace to create the example, run both programs, and compare their output. An empty `diff` means the files match.

```bash
(
    set -e
    bash 04-assignment/scripts/build.sh
    demo_dir=$(mktemp -d)
    printf '%s\n' '(30, 10)' '(12, 3)' > "$demo_dir/project1.txt"
    printf '%s\n' '(12, 6)' '(2, 5)' > "$demo_dir/project2.txt"
    for project in 3 4 5 6 7 8 9 10; do
        touch "$demo_dir/project$project.txt"
    done
    04-assignment/build/seq "$demo_dir" "$demo_dir/seq.txt"
    04-assignment/build/par 4 2 "$demo_dir" "$demo_dir/par.txt"
    diff -u "$demo_dir/seq.txt" "$demo_dir/par.txt"
    cat "$demo_dir/par.txt"
)
```

Use `python3 04-assignment/scripts/run_tests.py` for the full benchmark. It runs ten trials per configuration on the same generated dataset. The shared clock measures input processing through output close, including thread startup and joins in the parallel program.

The saved run's sequential median was **0.629479 ms**. With four threads and three readers, the parallel median was **0.595876 ms**, so the speedup was `0.629479 / 0.595876 ≈ 1.056×`. That configuration was fastest in this run on a workload of 100 students across ten files. The fastest configuration varied across runs. [Benchmark summary](README.md#verification-and-performance) · [Raw timings](times.csv)

## 5. Code walkthrough by component

### Program entry points and arguments

- **`seq.cpp`.** `main` takes an optional input directory and output path. It starts the timer, loops through the ten files, and gives the parser a lambda that adds each record to the same list. The lambda’s `[&]` capture lets it modify that list by reference. After reading finishes, `main` writes the results and prints the elapsed time. [Sequential entry point](cpp/seq.cpp#L3-L25)
- **`par.cpp`.** `main` requires total threads `p` and reader threads `p_r`, checks `1 <= p_r < p`, and passes `p_r` and `p - p_r` to `aggregate`. `std::string_view` borrows each argument’s characters without copying. `std::from_chars` parses an integer and reports an error code and where it stopped. The code checks both so it rejects overflow and inputs such as `4x`. Both entry points report exceptions on `std::cerr` and return exit status 1. [Parallel entry point](cpp/par.cpp#L130-L154) · [Thread-count parser](cpp/par.cpp#L51-L59)

### Input parser and records

`Record` holds one project grade. `Total` holds the sum for one student. `read_project` takes a file index and a callback whose type is a template parameter. The sequential callback updates the list immediately. The reader callback in the parallel program calls `queue.push`. [Shared records and parser](cpp/grades.hpp#L18-L63)

- **`std::filesystem::path`** represents a path. Its `/` operator joins the directory to a name such as `project1.txt`. The loop uses zero-based indices, so `std::to_string(index + 1)` supplies the one-based filename suffix.
- **`std::ifstream` and `std::getline`** open the file and read one line at a time into a reusable `std::string`. The parser checks whether the loop ended at normal EOF or because of a read failure.
- **`std::istringstream`** reads the fields from the current line using `>>`. **`std::ws`** consumes whitespace so the parser can skip blank lines and allow trailing spaces. The parser checks the three delimiters, grade range, and that the record ends there. **`std::runtime_error`** carries a file or format diagnostic. The input contract supplies per-file uniqueness.

### Sorted list and grade accumulation

**`std::forward_list<Total>`** is a singly linked list. Each node links to its successor. Finding the correct position takes a forward scan, while inserting after a known iterator takes constant time. This is why `add_record` keeps both the current iterator and its predecessor. [List type](cpp/grades.hpp#L25-L30) · [List update](cpp/grades.hpp#L65-L77)

```cpp
auto previous = list.before_begin();
auto current = list.begin();
while (current != list.end() && current->id < record.id) {
    previous = current++;
}
```

- **Scan.** `begin()` points to the first node and `end()` marks the boundary past the last one. `current++` advances the iterator and yields its old position, which becomes `previous`. Short-circuit evaluation keeps the code from dereferencing `end()`.
- **Update or insert.** An equal ID gets its existing grade incremented. Otherwise, `insert_after(previous, ...)` inserts before the first greater ID, or appends after the last node. `before_begin()` is the position before the first node and makes the same insertion work at the front, including on an empty list.
- **Parallel access.** A worker holds the list mutex for the whole call to `add_record`. Its search and write therefore happen as one critical section. Two workers processing the same ID use the same node. [Worker loop](cpp/par.cpp#L92-L102)

### Reader and worker lifecycle

- **Spawn.** `aggregate` stores handles in two **`std::vector<std::thread>`** containers. `reserve` allocates slots for the expected handles without creating threads. Each `emplace_back` constructs a thread in the vector and starts its callable. There are `p - p_r` new worker threads and `p_r - 1` new reader threads. The main thread directly calls `read(0)`. [Setup and thread creation](cpp/par.cpp#L61-L77) · [Startup](cpp/par.cpp#L104-L114)
- **Assign work.** Reader `r` starts at zero-based index `r` and advances by `p_r`. With two readers, the main thread reads projects 1, 3, 5, 7, 9, and reader 1 reads 2, 4, 6, 8, 10. Workers repeatedly pop a record and then take the list lock to add it. [Reader and worker operations](cpp/par.cpp#L79-L102)
- **Finish.** **`std::thread::join()`** waits for a thread to finish and makes its completed writes visible to the joining thread. The main thread joins the other readers, closes the queue, then joins the workers. A worker can still be updating the list after it removes the last queued record. The final joins ensure every update is visible before output. [Join and close order](cpp/par.cpp#L116-L125)
- **Report failures.** **`std::exception_ptr`** holds a captured exception. In a catch block, `std::current_exception()` captures it. The error mutex serializes storage of the first reported error, and `std::rethrow_exception` passes it to the main thread’s handler after the joins. If startup fails partway through, shutdown uses the number of workers actually started. [Failure capture](cpp/par.cpp#L65-L77) · [Shutdown](cpp/par.cpp#L104-L125)

### Queue, semaphore, and locks

**`std::queue<Record>`** is a first-in, first-out container adapter. `push` adds to the back, `front` accesses the oldest queued record, and `pop` removes it. **`std::mutex`** allows one thread at a time to access the queue and its closed flag. **`std::lock_guard`** acquires the mutex upon construction and releases it when its scope ends, including on a return or exception. The list and error paths use separate mutexes. [Queue implementation](cpp/par.cpp#L14-L49)

| Queue operation | What the code does |
| --- | --- |
| `push` | Lock the queue, insert the record, unlock, then call `release()` on the **`std::counting_semaphore`** to add one permit. |
| `pop` | Call `acquire()` first. It uses one permit or waits if none is available. Then lock the queue, remove a record if present, or return false if the queue is closed and empty. |
| `close` | Set the closed flag under the queue lock, then release one extra permit per launched worker. Workers still take a record if one is available. Each eventually finds the closed, empty queue and exits. |

Before closure, every acquired permit accounts for a record that has been pushed, including when the worker is still waiting to lock the queue. After closure, permits also account for worker exits. A temporarily empty queue therefore makes workers wait for more input. A worker releases the queue mutex before taking the list mutex, and a worker waiting on the semaphore holds neither. [Push, pop, and close](cpp/par.cpp#L16-L42)

### Output and clock

- **`std::ofstream`** creates or overwrites the output file when opened successfully. A range-based loop visits the list in sorted order by const reference. The writer prints the integer quotient and remainder of total divided by ten, so 9 prints as `0.9`. Explicit `close()` flushes buffered output and lets the code check for a write or close failure. [Result writer](cpp/grades.hpp#L79-L92)
- **`std::chrono::high_resolution_clock`** supplies the starting and ending time points. The clock is steady on the measured toolchain. `std::chrono::duration<double, std::milli>` expresses the difference in milliseconds. **`std::fixed`** and **`std::setprecision(6)`** give six digits after the decimal point on `std::cout`. The end timestamp is taken after output closes and before the timing itself is printed. [Clock alias](cpp/grades.hpp#L17) · [Elapsed time](cpp/grades.hpp#L94-L97)

### Build and verification scripts

- **Build.** The Bash script resolves the assignment directory, uses `CXX` or defaults to `c++`, and builds both executables. `-std=c++20` enables the language version needed for the semaphore, `-pthread` enables thread support, and `-O2` enables optimization. [Build script](scripts/build.sh)
- **Verify.** The Python runner launches each program in a temporary fixture directory and checks exact output bytes, empty input, malformed and missing files, and invalid thread counts. Its error tests confirm that an existing result survives input errors. [Runner and correctness checks](scripts/run_tests.py#L20-L78)
- **Benchmark.** The generator samples distinct IDs for each of the ten files from a pool of 100 students using a fixed seed. The benchmark compares each of its 70 timed outputs with a sequential reference, replaces `times.csv` after the comparisons pass, and prints median-based speedups. [Generator and benchmark](scripts/run_tests.py#L81-L126)

## Practice answers

- **Why don't the workers deadlock?** A worker waits on the semaphore before acquiring the queue mutex, so a reader can always acquire that mutex to enqueue a record. Workers release the queue mutex before acquiring the list mutex, and the main thread holds neither while joining. Closing the queue wakes any workers still waiting for permits.
- **What is the lock granularity?** One lock protects the whole list for one record's search and update. This makes the sorted insertion straightforward and serializes list updates. A finer-grained list lock could allow some concurrent updates, at the cost of coordinating adjacent nodes during traversal and insertion.
- **Why can more threads be slower?** The files are small, and every worker still needs the same list lock. Thread creation, scheduling, and synchronization can outweigh the time saved by reading multiple files concurrently.

## 6. App flow and presentation

### Explain the flow in about five minutes

1. **Show the input and name the goal.** “Each line is a student ID and a grade for one project. I read all ten files, keep one running total per student, divide each total by ten, and write the final grades in ID order.” Open the first two files so the professor can see the actual rows and their input order.
2. **Show the sequential baseline.** Point to the loop in `seq.cpp` and the shared `add_record` in `grades.hpp`. “The parser hands each valid record straight to the linked list. If the student already has a node, I add the grade. Otherwise, I insert a node in the sorted position.” The main thread writes the list once all ten files have been read. [Sequential loop](cpp/seq.cpp#L13-L20) · [List update](cpp/grades.hpp#L65-L77)
3. **Trace one record through the parallel version.** Use `par 4 2` so the roles fit on a board. The main thread reads odd-numbered files, one other reader reads even-numbered files, and two workers consume records. Say “Reader 0 parses `(33, 10)` from project 1, pushes it onto the queue, and releases a permit. A worker acquires a permit, takes a record under the queue mutex, and then holds the list mutex through the entire search and update.” Point to the reader and worker callbacks. [Reader and worker code](cpp/par.cpp#L79-L102)
4. **Walk through shutdown.** “If the queue runs dry while readers are active, workers wait on the semaphore. Once the main thread has finished reading and joined the other reader, it closes the queue and releases one extra permit per worker. The workers drain any remaining records and exit. The main thread joins them before writing because an empty queue can still mean a worker is holding a record it hasn’t added yet.” [Queue operations](cpp/par.cpp#L14-L49) · [Shutdown order](cpp/par.cpp#L116-L125)
5. **Run both programs and close with the results.** Show student 33 in the inputs and in the output. Its project grades add to 64, so its final result is `(33, 6.4)`. An empty `diff` shows that the two programs produced identical files. Explain that the live timings are individual measurements. In the saved ten-trial medians, four threads with three readers gave **1.056×** speedup. The live `4 2` configuration measured **0.830×** in that benchmark. Thread startup and contention on the shared list can outweigh concurrent reads on this dataset. [Saved benchmark](README.md#verification-and-performance)

### Commands for the live demo

Run from the labs workspace. Build and open the source files before presenting, then run the input and output commands live.

```bash
bash 04-assignment/scripts/build.sh

head -n 5 04-assignment/demo-inputs/project1.txt
head -n 5 04-assignment/demo-inputs/project2.txt
rg -n '^\(33, ' 04-assignment/demo-inputs

04-assignment/build/seq 04-assignment/demo-inputs 04-assignment/build/demo-seq.txt
04-assignment/build/par 4 2 04-assignment/demo-inputs 04-assignment/build/demo-par.txt

diff -u 04-assignment/build/demo-seq.txt 04-assignment/build/demo-par.txt
head -n 5 04-assignment/build/demo-par.txt
rg '^\(33, ' 04-assignment/build/demo-par.txt
```
