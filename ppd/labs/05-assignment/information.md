# Lab 5 | What is going on in this project

Start here to understand the code. Rules are in [requirements.md](requirements.md); commands and timings are in [README.md](README.md).

## 1. The idea

Ten files hold student grades. We add up each student's grades and write the final grades, sorted by ID.

A grade of `-1` means the student cheated. They are removed from the results for good and put on a special list, called **cheaters** in the code.

```text
project files -> readers -> queue (at most MAX) -> workers -> results list  -> Results.txt
                                                           -> cheaters list -> Cheaters.txt
```

## 2. What changed from Lab 4

| | Lab 4 | Lab 5 |
| --- | --- | --- |
| List | `std::forward_list` | Written by hand |
| List lock | One for the whole list | One per node |
| Queue | No limit | At most `MAX` records |
| Waiting | Semaphore | Two condition variables |
| `-1` grade | Not allowed | Student goes on the special list |

## 3. The files

| File | Job |
| --- | --- |
| `cpp/list.hpp` | The list, and handling one record |
| `cpp/queue.hpp` | Passing records from readers to workers |
| `cpp/common.hpp` | Reading files, writing files, printing the time |
| `cpp/seq.cpp` | The program with one thread |
| `cpp/par.cpp` | The program with many threads |
| `scripts/build.sh` | Compiles both programs |
| `scripts/run_tests.py` | Checks the answers and measures time |

## 4. What each function does

### `cpp/list.hpp`

| Name | Job | Locks |
| --- | --- | --- |
| `Record` | One line from a file: ID and grade | - |
| `NoMutex` | A lock that does nothing. `seq` uses it, so it pays nothing for locking | - |
| `Node` | ID, total, next node, its own lock | - |
| `LinkedList()` | Creates the start and end nodes | None |
| `~LinkedList()` | Frees all nodes | None, threads have stopped |
| `lock_position(id)` | Finds the first node with this ID or a greater one (`curr`) and the node before it (`prev`) | Returns with both locked |
| `unlock(prev, curr)` | Unlocks the two nodes | Unlocks both |
| `insert_between(...)` | Puts a new node between the two | Both must be locked, and stay locked |
| `remove(prev, curr)` | Deletes `curr` | Both must be locked. Unlocks both |
| `contains(id)` | Is this ID in the list? Used on cheaters | Locks and unlocks by itself |
| `insert(id)` | Adds the ID if it is missing. Used on cheaters | Locks and unlocks by itself |
| `first()`, `last()` | First real node, and the end node. Used for writing | None, threads have stopped |
| `process(...)` | Handles one record. **The most important function** | Holds two result nodes throughout |

The start node has the smallest possible ID and the end node the largest. So every search has a node on both sides, even in an empty list.

### `cpp/queue.hpp`

A circular array: after the last place, it continues from the first. One mutex protects it.

| Function | Job | When it waits |
| --- | --- | --- |
| `RecordQueue(max)` | Creates the array | Never |
| `~RecordQueue()` | Frees the array | Never |
| `push(record)` | A reader adds a record and wakes a worker | Queue is full (`not_full`) |
| `pop(record)` | A worker takes a record and wakes a reader. Returns `false` when the queue is closed and empty | Queue is empty and not closed (`not_empty`) |
| `close()` | Says that no more records will come, and wakes all workers | Never |

### `cpp/common.hpp`

| Function | Job |
| --- | --- |
| `read_project(directory, number, handle)` | Reads one file and calls `handle` for each record. Stops the program if the file is missing |
| `write_output(results, cheaters)` | Writes both files. `total / 10` is the whole part and `total % 10` is the decimal |
| `print_elapsed(start)` | Prints the time since `start`, in milliseconds |

### `cpp/seq.cpp`

`main`: for each file, and for each record in it, calls `process`. Then writes the output.

### `cpp/par.cpp`

| Function | Job |
| --- | --- |
| `main` | Starts the threads, reads as reader 0, waits for everyone, writes the output |
| `read(reader)` | Reads this reader's files and pushes the records. With 2 readers, reader 0 takes files 1, 3, 5, 7, 9 |
| `work()` | Pops records and calls `process` until `pop` returns `false` |

Order in `main`:

1. Start the timer, then the workers, then the other readers.
2. Read as reader 0.
3. Wait for the other readers.
4. Close the queue.
5. Wait for the workers, which empty the queue first.
6. Write the files and print the time.

Workers must start before step 2. Otherwise the queue fills up and nobody empties it.

### `scripts/run_tests.py`

| Function | Job |
| --- | --- |
| `run` | Runs one program, returns its time and output |
| `write_projects` | Writes the ten input files |
| `check_small_example` | Checks a small hand-worked answer, with `-1` in every position |
| `check_same_ids` | Many workers on the same five students, with `MAX` 1 and 20 |
| `generate` | Creates the data for 300 students |
| `benchmark` | Runs 19 setups ten times, compares outputs, writes `times.csv` |
| `main` | Builds, then runs everything above |

## 5. How `process` works

1. Find the student's place in the results and lock two nodes.
2. If the grade is `-1`: add the ID to cheaters, and delete the student's node if there is one.
3. Otherwise, if the ID is not in cheaters: add to the total, or insert a new node.
4. Unlock.

Example for student 7:

| Record | Results | Cheaters |
| --- | --- | --- |
| `(7, 5)` | `(7, 5)` | empty |
| `(7, 9)` | `(7, 14)` | empty |
| `(7, -1)` | empty | 7 |
| `(7, 8)` | empty, record ignored | 7 |

## 6. How the locks move

Looking for student 7 in `start -> 3 -> 7 -> end`:

1. Lock `start`, lock `3`.
2. `3` is too small. Unlock `start`, lock `7`.
3. `7` is found. We hold `3` (`prev`) and `7` (`curr`).

This is called **hand-over-hand locking**: we never let go of one node before holding the next.

## 7. Questions the professor may ask

**What if two workers have the same ID?**
Both need the lock on the same previous node. One waits until the other finishes.

**Why check cheaters while holding the locks?**
If we checked earlier, another worker could handle the `-1` in between. Then we would put the student back.

**Why lock two nodes?**
Inserting or deleting changes `prev->next`, so `prev` must be ours. We also read or delete `curr`.

**Can it deadlock?**
No. Everyone locks from left to right, and locks results before cheaters. The queue lock is released before any list lock is taken.

**Is it safe to delete a node?**
Yes. To wait for a node, a worker must hold the one before it, and we hold that one.

**Why `while` around `wait`?**
A thread can wake up with no reason, or another thread can take the record first. So it checks again.

**Why can't a worker stop when the queue is empty?**
Readers may still add records. It stops only when the queue is empty **and** closed.

**Why are there no locks when writing?**
All workers have been joined, so only the main thread is left.

**Why does `seq` use the same list?**
It avoids writing the list twice. `NoMutex` keeps it fast, so the comparison is fair.

**Why is parallel slower?**
Each record needs little work, but a worker locks about 150 nodes to handle it. Workers also cannot overtake each other in the list.
