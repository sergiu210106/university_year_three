#pragma once

#include "list.hpp"

#include <condition_variable>
#include <mutex>

// Circular array with a maximum capacity.
class RecordQueue {
public:
    explicit RecordQueue(int max) : max_(max), records_(new Record[max]) {}
    ~RecordQueue() { delete[] records_; }

    RecordQueue(const RecordQueue&) = delete;
    RecordQueue& operator=(const RecordQueue&) = delete;

    void push(Record record) {
        std::unique_lock lock(mutex_);
        while (count_ == max_) {
            not_full_.wait(lock);
        }
        records_[(front_ + count_) % max_] = record;
        ++count_;
        not_empty_.notify_one();
    }

    // Returns false when the queue is closed and empty.
    bool pop(Record& record) {
        std::unique_lock lock(mutex_);
        while (count_ == 0 && !closed_) {
            not_empty_.wait(lock);
        }
        if (count_ == 0) {
            return false;
        }
        record = records_[front_];
        front_ = (front_ + 1) % max_;
        --count_;
        not_full_.notify_one();
        return true;
    }

    // Called once, after all readers have finished.
    void close() {
        std::unique_lock lock(mutex_);
        closed_ = true;
        not_empty_.notify_all();
    }

private:
    int max_;
    Record* records_;
    int front_ = 0;
    int count_ = 0;
    bool closed_ = false;
    std::mutex mutex_;
    std::condition_variable not_full_;
    std::condition_variable not_empty_;
};
