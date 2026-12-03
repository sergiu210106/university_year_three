# Lab 5 | Requirements

This is the full list of requirements: [Lab 5](task.md) plus the rules kept from [Lab 4](../04-assignment/04-assignment/task.md).

Each rule has a label showing where it comes from:

- **[Lab 5]**: the Lab 5 task.
- **[Lab 4]**: the Lab 4 task, still valid.
- **[Professor]**: said in person after Lab 4.
- **[Our choice]**: not stated anywhere. We chose it and can change it.

## 1. Programs

- **[Lab 4]** The task allows Java or C++. **[Our choice]** We use C++20.
- **[Lab 4]** Write a sequential program (`seq`) and a parallel program (`par`).
- **[Our choice]** Commands:

```text
seq [input_dir]
par p_r p_w MAX [input_dir]
```

- **[Our choice]** We assume the arguments and the input files are valid. The only checks are for too few `par` arguments and for a missing input file.

## 2. Input and output

- **[Lab 4]** Read `project1.txt` to `project10.txt`, with records of the form `(ID, GradeP)`. **[Our choice]** One record per line, as in our Lab 4.
- **[Lab 4]** A student appears at most once per file, and can be missing from some files. The order of IDs in a file can be anything.
- **[Our choice]** Normal grades are whole numbers from 0 to 10, as in our Lab 4. **[Lab 5]** A grade can also be `-1`.
- **[Lab 4]** A student's total is the sum of their grades. Final grade = total / 10.
- **[Lab 4]** Write the final grades to `Results.txt`, sorted by ID. **[Our choice]** Use one decimal place.
- **[Our choice]** Write the special list to `Cheaters.txt`, one ID per line, sorted.

## 3. The `-1` rule

When a student gets `-1`:

1. **[Lab 5]** Delete their node from the result list, if there is one.
2. **[Lab 5]** Add their ID to the special list. **[Our choice]** Each ID appears there once.
3. **[Our choice]** Ignore all their other grades, whether they come before or after the `-1`.

Rule 3 makes the answer independent of the order in which threads handle records.

## 4. Custom linked list

- **[Professor]** **Write the list by hand.** Do not use `std::list`, `std::forward_list` or any other ready-made container for it.
- **[Our choice]** Both `seq` and `par`, and both the result list and the special list, follow this rule.
- **[Lab 4]** Start empty. Keep the list sorted by ID, with at most one node per student.
- **[Lab 5]** Each node holds its data, a link to the next node and its own mutex.
- **[Lab 5]** The task suggests a start node and an end node that hold no student data. **[Our choice]** We use them, so inserting at the ends needs no special code.
- **[Our choice]** Free every node, with no memory leaks. In `seq`, the node locks do nothing.

## 5. Locking the list

- **[Lab 5]** Insert, delete, get and set lock nodes. **No lock may cover the whole list.**
- **[Our choice]** Use hand-over-hand locking: keep the previous node locked while locking the next one, always from left to right.
- **[Our choice]** Keep both the previous and the current node locked while inserting, updating or deleting.

Going only left to right prevents deadlock. Holding the previous node means nobody else can reach a node that is being deleted.

## 6. Two workers with the same ID

**[Lab 5]** Two workers may handle the same ID at the same time, and this must be safe:

| Worker 1 | Worker 2 | Correct result |
| --- | --- | --- |
| `(7, 5)` | `(7, 9)` | One node for 7, with total 14 |
| `(7, 9)` | `(7, -1)` | No node for 7; 7 is on the special list |
| `(7, -1)` | `(7, -1)` | 7 is on the special list once |

**[Our choice]** Each worker does this:

1. Find the ID's place and hold the locks on the previous and current nodes.
2. For `-1`: add the ID to the special list, then delete the node if it exists.
3. For any other grade: check the special list. If the ID is there, skip the record. Otherwise add to the total or insert a node.
4. Only then release the locks.

Checking the special list **before** taking the locks is a bug: another worker could handle the `-1` in between, and the student would return to the results.

**[Our choice]** The special list has its own node locks. Take them only after the result-list locks, never the other way around.

## 7. Queue

- **[Lab 5]** The queue holds at most `MAX` records.
- **[Lab 5]** Use condition variables for the producer-consumer pattern. **[Our choice]** No semaphores, because these replace them.
- **[Lab 4]** Do not use a queue with built-in synchronization.
- **[Our choice]** Write it by hand as a circular array with one mutex and two condition variables:
  - `not_full`: readers wait here when the queue is full.
  - `not_empty`: workers wait here when the queue is empty.
- **[Our choice]** Check the condition again after every wake-up (`while`, or `wait` with a condition).
- **[Lab 4]** An empty queue does not mean the work is done, because readers may still be adding records.
- **[Our choice]** The main thread waits for the other readers, then closes the queue and wakes all workers. Workers empty the queue, then stop.

## 8. Threads

- **[Lab 4]** Create threads directly. Executors are not allowed.
- **[Lab 4]** There are `p_r` readers, **including the main thread**. **[Lab 5]** There are `p_w` workers. In total, `p = p_r + p_w`.
- **[Our choice]** Share the files between readers in turn (round-robin).
- **[Lab 4]** The main thread writes the output after all records are handled, so it first waits for all threads.

The main thread must act as a reader **after** the workers start. Otherwise the queue can fill up with nobody to empty it.

## 9. Tests

**Data**

- **[Lab 5]** 300 students, with 250 to 300 records per file.
- **[Our choice]** Use a fixed random seed. About 1% of grades are `-1`, with at least one.

**Timed runs**

| Program | `p_r` | `p_w` | `MAX` |
| --- | --- | --- | --- |
| `seq` | - | - | - |
| `par` | 2, 4, 6 | 2, 4, 12 | 20, 50 |

- **[Our choice]** Test every combination: 3 × 3 × 2 = 18 parallel setups. The task gives only the values.
- **[Our choice]** Run each setup ten times on the same data and report the median.
- **[Lab 4]** Time from the start of reading to the end of writing, for both output files.
- **[Lab 4]** Report speedup = `T_sequential / T_parallel`.

**Correctness [Our choice]**

- Compare both output files with the sequential ones on every run.
- Check the sequential program against a small answer worked out by hand.
- Test `-1` as a student's first, middle, last and only grade, and more than one `-1` for the same student.
- Test many workers on the same few IDs, and `MAX = 1`.
- Run with ThreadSanitizer (finds unsafe shared access) and AddressSanitizer (finds memory errors).

## 10. Files to hand in

**[Our choice]** Same layout as Lab 4:

- `cpp/`: `seq.cpp`, `par.cpp` and shared headers.
- `scripts/`: `build.sh` and `run_tests.py`.
- `README.md`: commands, how it works and a results table.
- `times.csv`: every timing.

## 11. Ask the professor

| Question | What we assume |
| --- | --- |
| Where should the special list be written? | `Cheaters.txt` |
| How many `-1` grades should the test data have? | About 1%, at least one |
| Must the queue also be written by hand? | Yes, to be safe |
| Must the special list use node locks too? | Yes, to be safe |
| Is the order `-1` first, normal grade later also excluded? | Yes |
