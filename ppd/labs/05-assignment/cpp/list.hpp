#pragma once

#include <climits>
#include <utility>

struct Record {
    int id;
    int grade;
};

// Used by the sequential program, which needs no locks.
struct NoMutex {
    void lock() {}
    void unlock() {}
};

template <class Mutex>
struct Node {
    int id;
    int total;
    Node* next;
    Mutex mutex{};
};

// Linked list sorted by ID, with one lock per node.
// The start and end nodes hold no student data.
template <class Mutex>
class LinkedList {
public:
    using NodeT = Node<Mutex>;

    LinkedList() {
        end_ = new NodeT{INT_MAX, 0, nullptr};
        start_ = new NodeT{INT_MIN, 0, end_};
    }

    ~LinkedList() {
        while (start_ != nullptr) {
            NodeT* next = start_->next;
            delete start_;
            start_ = next;
        }
    }

    LinkedList(const LinkedList&) = delete;
    LinkedList& operator=(const LinkedList&) = delete;

    // Finds the first node with this ID or a greater one (curr), and the node
    // before it (prev). Returns both locked.
    std::pair<NodeT*, NodeT*> lock_position(int id) {
        NodeT* prev = start_;
        prev->mutex.lock();
        NodeT* curr = prev->next;
        curr->mutex.lock();
        while (curr->id < id) {
            prev->mutex.unlock();
            prev = curr;
            curr = curr->next;
            curr->mutex.lock();
        }
        return {prev, curr};
    }

    void unlock(NodeT* prev, NodeT* curr) {
        curr->mutex.unlock();
        prev->mutex.unlock();
    }

    // Both nodes must be locked.
    void insert_between(NodeT* prev, NodeT* curr, int id, int total) {
        prev->next = new NodeT{id, total, curr};
    }

    // Both nodes must be locked. Deletes curr and unlocks prev.
    // Nobody can be waiting for curr, because they would need prev first.
    void remove(NodeT* prev, NodeT* curr) {
        prev->next = curr->next;
        curr->mutex.unlock();
        delete curr;
        prev->mutex.unlock();
    }

    bool contains(int id) {
        auto [prev, curr] = lock_position(id);
        bool found = curr->id == id;
        unlock(prev, curr);
        return found;
    }

    // Does nothing if the ID is already in the list.
    void insert(int id) {
        auto [prev, curr] = lock_position(id);
        if (curr->id != id) {
            insert_between(prev, curr, id, 0);
        }
        unlock(prev, curr);
    }

    const NodeT* first() const { return start_->next; }
    const NodeT* last() const { return end_; }

private:
    NodeT* start_;
    NodeT* end_;
};

// Handles one record. The two result nodes stay locked the whole time, so two
// workers with the same ID go one after the other.
template <class Mutex>
void process(LinkedList<Mutex>& results, LinkedList<Mutex>& cheaters, Record record) {
    auto [prev, curr] = results.lock_position(record.id);
    bool found = curr->id == record.id;

    if (record.grade == -1) {
        cheaters.insert(record.id);
        if (found) {
            results.remove(prev, curr);
            return; // remove() already unlocked
        }
    } else if (!cheaters.contains(record.id)) {
        if (found) {
            curr->total += record.grade;
        } else {
            results.insert_between(prev, curr, record.id, record.grade);
        }
    }

    results.unlock(prev, curr);
}
