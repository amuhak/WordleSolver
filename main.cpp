#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <chrono>
#include <limits>
#include "WordleSolver.h"

// Mock Wordle Server / Camera
// Generates the Base-3 uint16_t feedback pattern for the given guess
uint16_t get_server_feedback(const std::string& guess, const std::string& answer) {
    uint8_t states[5] = {0};
    int answer_counts[26] = {0};

    for (char c : answer) {
        answer_counts[c - 'a']++;
    }

    // Pass 1: Greens
    for (int i = 0; i < 5; ++i) {
        if (guess[i] == answer[i]) {
            states[i] = 2;
            answer_counts[answer[i] - 'a']--;
        }
    }
    // Pass 2: Yellows
    for (int i = 0; i < 5; ++i) {
        if (states[i] == 0 && answer_counts[guess[i] - 'a'] > 0) {
            states[i] = 1;
            answer_counts[guess[i] - 'a']--;
        }
    }

    // Pack into Base-3
    uint16_t feedback = 0;
    int p3[5] = {1, 3, 9, 27, 81};
    for (int i = 0; i < 5; ++i) {
        feedback += states[i] * p3[i];
    }

    return feedback;
}

int main() {
    // 1. Load the dictionary securely
    std::ifstream file("wordleWordList.txt");
    if (!file.is_open()) {
        std::cerr << "FATAL: Could not open wordleWordList.txt" << std::endl;
        return 1;
    }

    std::vector<std::string> words;
    std::string word;
    while (std::getline(file, word)) {
        // Strip out Windows CRLF line endings if they leaked into WSL
        if (!word.empty() && word.back() == '\r') {
            word.pop_back();
        }
        if (word.length() == 5) {
            words.push_back(word);
        }
    }
    file.close();

    std::cout << "[SYSTEM] Loaded " << words.size() << " valid 5-letter words." << std::endl;

    // 2. Setup Benchmark
    std::string target_word = "steal"; // Change this to test different edge cases
    WordleSolver solver(words);
    uint16_t last_feedback = std::numeric_limits<uint16_t>::max(); // Initial flag

    std::cout << "\n[BENCHMARK] Target word: " << target_word << "\n";
    std::cout << "--------------------------------------------------\n";

    // 3. Game Loop
    for (int attempt = 1; attempt <= 6; ++attempt) {
        // Start high-res hardware timer
        auto start_time = std::chrono::high_resolution_clock::now();

        std::string guess = solver.makeGuess(last_feedback);

        // Stop timer
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);

        std::cout << "Turn " << attempt << " | Guess: " << guess
                  << " | Compute Time: " << duration.count() << " ms" << std::endl;

        if (guess == target_word) {
            std::cout << "--------------------------------------------------\n";
            std::cout << "[SUCCESS] Wordle solved in " << attempt << " guesses." << std::endl;
            break;
        }

        // Simulate the camera reading the screen
        last_feedback = get_server_feedback(guess, target_word);
    }

    return 0;
}