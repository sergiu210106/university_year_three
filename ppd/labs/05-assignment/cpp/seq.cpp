#include "common.hpp"

int main(int argc, char** argv) {
    const std::string directory = argc > 1 ? argv[1] : ".";

    const auto start = Clock::now();
    LinkedList<NoMutex> results, cheaters;
    for (int number = 1; number <= PROJECT_COUNT; ++number) {
        read_project(directory, number, [&](Record record) {
            process(results, cheaters, record);
        });
    }
    write_output(results, cheaters);
    print_elapsed(start);
}
