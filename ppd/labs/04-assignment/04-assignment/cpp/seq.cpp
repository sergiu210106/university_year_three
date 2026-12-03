#include "grades.hpp"

int main(int argc, char** argv) {
    if (argc > 3) {
        std::cerr << "usage: seq [input_dir [output_file]]\n";
        return 1;
    }

    try {
        const auto start = grades::Clock::now();
        const std::filesystem::path directory = argc > 1 ? argv[1] : ".";
        const std::filesystem::path output = argc > 2 ? argv[2] : "Results.txt";
        grades::GradeList list;
        for (std::size_t index = 0; index < grades::project_count; ++index) {
            grades::read_project(directory, index, [&](grades::Record record) {
                grades::add_record(list, record);
            });
        }
        grades::write_results(output, list);
        grades::print_elapsed(start);
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
