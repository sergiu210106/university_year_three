#ifndef LAB4_GRADES_HPP
#define LAB4_GRADES_HPP

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <forward_list>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace grades {

using Clock = std::chrono::high_resolution_clock;
constexpr std::size_t project_count = 10;

struct Record {
    int id;
    int grade;
};

struct Total {
    int id;
    long long grade;
};

using GradeList = std::forward_list<Total>;

template <class ProcessRecord>
void read_project(const std::filesystem::path& directory, std::size_t index,
                  ProcessRecord process) {
    const auto path = directory / ("project" + std::to_string(index + 1) + ".txt");
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("cannot open " + path.string());
    }

    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        std::istringstream fields(line);
        if ((fields >> std::ws).eof()) {
            continue;
        }

        Record record{};
        char open, comma, close;
        if (!(fields >> open >> record.id >> comma >> record.grade >> close) ||
            open != '(' || comma != ',' || close != ')' ||
            record.grade < 0 || record.grade > 10 || !(fields >> std::ws).eof()) {
            throw std::runtime_error(path.string() + ":" + std::to_string(line_number) +
                                     ": expected (ID, GradeP) with GradeP in 0–10");
        }
        process(record);
    }
    if (input.bad() || !input.eof()) {
        throw std::runtime_error("cannot read " + path.string());
    }
}

inline void add_record(GradeList& list, Record record) {
    auto previous = list.before_begin();
    auto current = list.begin();
    while (current != list.end() && current->id < record.id) {
        previous = current++;
    }

    if (current != list.end() && current->id == record.id) {
        current->grade += record.grade;
    } else {
        list.insert_after(previous, Total{record.id, record.grade});
    }
}

inline void write_results(const std::filesystem::path& path, const GradeList& list) {
    std::ofstream output(path);
    if (!output) {
        throw std::runtime_error("cannot open " + path.string() + " for writing");
    }
    for (const Total& total : list) {
        output << '(' << total.id << ", " << total.grade / 10 << '.'
               << total.grade % 10 << ")\n";
    }
    output.close();
    if (!output) {
        throw std::runtime_error("cannot write " + path.string());
    }
}

inline void print_elapsed(Clock::time_point start) {
    const auto elapsed = std::chrono::duration<double, std::milli>(Clock::now() - start);
    std::cout << std::fixed << std::setprecision(6) << elapsed.count() << '\n';
}

} // namespace grades

#endif
