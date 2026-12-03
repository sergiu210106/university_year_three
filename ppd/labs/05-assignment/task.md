# Laboratory 5

The problem from [Laboratory 4](../04-assignment/04-assignment/task.md) with the following modifications.

## Functional requirements

- A grade equal to `-1` is possible, and it means that the evaluation of the project led to the conclusion that an improper AI utilization has been applied. In this case, when this situation is encountered, the node with the corresponding ID should not appear in the result list (should be deleted if it was previously added) and this ID should be added into a special list of students that didn't respect the rules.

## Implementation requirements

1. When you add a pair into the list use **fine-grain synchronization** instead of coarse-grain synchronization. This means that:

   - Node-level synchronization instead of list-level synchronization for list operations (insert, delete, get, set).
   - To achieve this, you need to implement a linked list where nodes contain not only the data and the reference to the next node, but also a lock (mutex).
   - The implementation is simplified if you use a linked list with sentinel nodes (a start node and an end node without information).

   > Pay attention to the situation where two workers might be working on the list concurrently for two pairs with the same ID!

2. The queue into which the read pairs are added has a maximum capacity (`MAX`).

3. Condition variables must be used to implement the "producer-consumer" pattern!

## Testing

| Setting | Value |
| --- | --- |
| Students | 300 (one file contains between 250 and 300 entries) |
| `MAX` | 20 or 50 |
| `pr` | 2, 4, 6 |
| `pw` | 2, 4, 12 |
