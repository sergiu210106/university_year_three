#pragma once

#include "list.hpp"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

using Clock = std::chrono::high_resolution_clock;

constexpr int PROJECT_COUNT = 10;

// Reads one project file and calls handle(record) for every "(ID, Grade)".
template <class Handler>
void read_project(const std::string& directory, int number, Handler handle) {
    const std::string path = directory + "/project" + std::to_string(number) + ".txt";
    std::ifstream in(path);
    if (!in) {
        std::cerr << "cannot open " << path << '\n';
        std::_Exit(1);
    }

    Record record;
    char open, comma, close;
    while (in >> open >> record.id >> comma >> record.grade >> close) {
        handle(record);
    }
}

// Called only after all threads have stopped, so no locks are needed.
template <class Mutex>
void write_output(const LinkedList<Mutex>& results, const LinkedList<Mutex>& cheaters) {
    std::ofstream results_file("Results.txt");
    for (auto* node = results.first(); node != results.last(); node = node->next) {
        results_file << '(' << node->id << ", " << node->total / 10 << '.'
                     << node->total % 10 << ")\n";
    }

    std::ofstream cheaters_file("Cheaters.txt");
    for (auto* node = cheaters.first(); node != cheaters.last(); node = node->next) {
        cheaters_file << node->id << '\n';
    }
}

inline void print_elapsed(Clock::time_point start) {
    std::chrono::duration<double, std::milli> elapsed = Clock::now() - start;
    std::cout << std::fixed << elapsed.count() << '\n';
}
