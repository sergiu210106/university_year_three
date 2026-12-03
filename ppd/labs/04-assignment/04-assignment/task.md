# Laboratory 4 | Parallel Grade Aggregation

## Objectives

- Apply the producer-consumer pattern.
- Practice conditional synchronization with semaphores.
- Use mutual exclusion and understand the granularity of critical sections.

The assignment allows Java or C++. This solution uses C++20.

## Input and output

Read ten files, `project1.txt` through `project10.txt`. Each record is a pair `(ID, GradeP)`, where `ID` identifies a student and `GradeP` is their grade for that project. Each project file may contain at most one record per student. A student may appear in multiple project files, and may be absent from some files because projects are optional. Files may list students in different orders because records follow submission order.

Each student's total is the sum of their recorded project grades, up to 100. Divide the total by 10 to obtain the final grade. Write the results to `Results.txt` in ascending student ID order.

## Shared linked list

Start with an empty linked list `L`. Each node stores `(ID, Grade)`, where `Grade` is the running total. Keep the list sorted by ID and store at most one node per student.

For each record `(ID, GradeP)`:

- If the ID exists, add `GradeP` to its running total.
- Otherwise, insert a new node with that ID and grade at the correct sorted position.

## Method A (Sequential)

Read each file in order, one record at a time, and update `L`. After processing every file, write the final grades to `Results.txt`.

## Method B1 (Parallel)

Use `p` threads in total. Executors are prohibited.

- `p_r` reader threads, including the main thread, read the files and enqueue records in an unbounded queue.
- `p_w = p - p_r` worker threads dequeue records and update `L`.
- The main thread writes `Results.txt` after all records have been processed.

Use semaphores for producer-consumer synchronization. Condition variables and queue implementations with built-in synchronization are prohibited. A temporarily empty queue can occur while readers are still producing records.

Protect the entire linked list with a single lock per update. The search and the subsequent update or insertion belong to the same critical section.

## Test data and timing

Generate random grades for a pool of 100 students. Each project file must contain 70 to 100 grades.

| Method | Total threads `p` | Readers `p_r` |
| --- | --- | --- |
| A | 1 | 1 |
| B1 | 4, 8, 16 | 2 |
| B1 | 4, 8, 16 | 3 |

Time each run from the start of input processing through completion of the output write. For each parallel configuration, report the speedup `T_sequential / T_parallel`.

## Implementation

Use integer project grades from 0 to 10 and one pair per line. Both methods share a sorted `std::forward_list` and write final grades with one decimal place.

Method B1 assigns project files round-robin to the readers. It uses explicit `std::thread` instances, a mutex-protected queue with a `std::counting_semaphore`, and a separate mutex for the list. After all readers finish, the main thread closes the queue and wakes workers so they can finish draining the queue and exit.

Run ten trials per configuration on the same reproducible dataset and compare every output with the sequential reference. Report median times and calculate speedup from those medians. See [README.md](README.md) for commands and measurements.
