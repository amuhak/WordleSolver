#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "Benchmark.h"

int main() {
    std::ifstream file("wordleWordList.txt");
    if (!file.is_open()) {
        throw std::runtime_error("Could not open word list file.");
    }
    Benchmark benchmark(file);
    benchmark.run();

    return 0;
}
