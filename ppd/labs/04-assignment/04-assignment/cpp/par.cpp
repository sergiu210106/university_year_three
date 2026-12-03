#include "grades.hpp"

#include <charconv>
#include <exception>
#include <mutex>
#include <queue>
#include <semaphore>
#include <string_view>
#include <thread>
#include <vector>

namespace {

class RecordQueue {
public:
    void push(grades::Record record) {
        {
            std::lock_guard lock(mutex_);
            records_.push(record);
        }
        available_.release();
    }

    bool pop(grades::Record& record) {
        available_.acquire();
        std::lock_guard lock(mutex_);
        if (records_.empty() && closed_) {
            return false;
        }
        record = records_.front();
        records_.pop();
        return true;
    }

    void close(std::ptrdiff_t workers) {
        {
            std::lock_guard lock(mutex_);
            closed_ = true;
        }
        // After the producers join, each extra permit lets one worker exit.
        available_.release(workers);
    }

private:
    std::queue<grades::Record> records_;
    std::mutex mutex_;
    std::counting_semaphore<> available_{0};
    bool closed_ = false;
};

int parse_count(std::string_view text) {
    int count = 0;
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, count);
    if (result.ec != std::errc{} || result.ptr != end || count < 1) {
        throw std::invalid_argument("thread counts must be positive integers");
    }
    return count;
}

void aggregate(const std::filesystem::path& directory, int reader_count,
               int worker_count, grades::GradeList& list) {
    RecordQueue queue;
    std::mutex list_mutex;
    std::mutex error_mutex;
    std::exception_ptr failure;
    std::vector<std::thread> readers;
    std::vector<std::thread> workers;
    readers.reserve(reader_count - 1);
    workers.reserve(worker_count);

    auto record_failure = [&] {
        std::lock_guard lock(error_mutex);
        if (!failure) {
            failure = std::current_exception();
        }
    };

    auto read = [&](std::size_t reader) {
        try {
            for (std::size_t index = reader; index < grades::project_count;
                 index += reader_count) {
                grades::read_project(directory, index, [&](grades::Record record) {
                    queue.push(record);
                });
            }
        } catch (...) {
            record_failure();
        }
    };

    auto work = [&] {
        try {
            grades::Record record{};
            while (queue.pop(record)) {
                std::lock_guard lock(list_mutex);
                grades::add_record(list, record);
            }
        } catch (...) {
            record_failure();
        }
    };

    try {
        for (int i = 0; i < worker_count; ++i) {
            workers.emplace_back(work);
        }
        for (int i = 1; i < reader_count; ++i) {
            readers.emplace_back(read, i);
        }
        read(0);
    } catch (...) {
        
        record_failure();
    }

    for (auto& reader : readers) {
        reader.join();
    }
    queue.close(static_cast<std::ptrdiff_t>(workers.size()));
    for (auto& worker : workers) {
        worker.join();
    }
    if (failure) {
        std::rethrow_exception(failure);
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3 || argc > 5) {
        std::cerr << "usage: par p p_r [input_dir [output_file]]\n";
        return 1;
    }

    try {
        const int threads = parse_count(argv[1]);
        const int readers = parse_count(argv[2]);
        if (readers >= threads) {
            throw std::invalid_argument("expected 1 <= p_r < p");
        }

        const auto start = grades::Clock::now();
        const std::filesystem::path directory = argc > 3 ? argv[3] : ".";
        const std::filesystem::path output = argc > 4 ? argv[4] : "Results.txt";
        grades::GradeList list;
        aggregate(directory, readers, threads - readers, list);
        grades::write_results(output, list);
        grades::print_elapsed(start);
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
