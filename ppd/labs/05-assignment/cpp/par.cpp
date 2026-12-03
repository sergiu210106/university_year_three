#include "common.hpp"
#include "queue.hpp"

#include <thread>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "usage: par p_r p_w MAX [input_dir]\n";
        return 1;
    }
    const int reader_count = std::atoi(argv[1]);
    const int worker_count = std::atoi(argv[2]);
    const int max = std::atoi(argv[3]);
    const std::string directory = argc > 4 ? argv[4] : ".";

    const auto start = Clock::now();
    RecordQueue queue(max);
    LinkedList<std::mutex> results, cheaters;

    auto read = [&](int reader) {
        for (int number = reader + 1; number <= PROJECT_COUNT; number += reader_count) {
            read_project(directory, number, [&](Record record) { queue.push(record); });
        }
    };

    auto work = [&] {
        Record record;
        while (queue.pop(record)) {
            process(results, cheaters, record);
        }
    };

    std::vector<std::thread> readers, workers;
    for (int i = 0; i < worker_count; ++i) {
        workers.emplace_back(work);
    }
    for (int i = 1; i < reader_count; ++i) {
        readers.emplace_back(read, i);
    }
    read(0); // the main thread is reader 0

    for (auto& reader : readers) {
        reader.join();
    }
    queue.close();
    for (auto& worker : workers) {
        worker.join();
    }

    write_output(results, cheaters);
    print_elapsed(start);
}
