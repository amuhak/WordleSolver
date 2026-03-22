#include "Benchmark.h"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <limits>

#include "WordleSolver.h"

Benchmark::Benchmark(const std::vector<std::string> &words) : words(words) {
}

Benchmark::Benchmark(std::ifstream &wordFile)
{
    if (!wordFile.is_open()) {
        throw std::runtime_error("Could not open word file.");
    }

    std::string word;
    while (std::getline(wordFile, word)) {
        if (!word.empty()) {
            words.push_back(word);
        }
    }
}

uint16_t Benchmark::getServerFeedback(const std::string &guess, const std::string &answer) {
    std::array<uint8_t, 5> states{};
    std::array<int, 26>    answer_counts{};

    for (char c: answer) {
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
    int      p3[5]    = {1, 3, 9, 27, 81};
    for (int i = 0; i < 5; ++i) {
        feedback += states[i] * p3[i];
    }

    return feedback;
}

void Benchmark::runSingleTargetBenchmark(const std::string &target_word) {
    WordleSolver solver(words);
    uint16_t     last_feedback = std::numeric_limits<uint16_t>::max();
    bool         solved        = false;

    const auto game_start = std::chrono::high_resolution_clock::now();
    for (int attempt = 1; attempt <= 6; ++attempt) {
        const auto        guess_start = std::chrono::high_resolution_clock::now();
        const std::string guess       = solver.makeGuess(last_feedback);
        const auto        guess_end   = std::chrono::high_resolution_clock::now();

        stats.total_guess_us += std::chrono::duration_cast<std::chrono::microseconds>(guess_end - guess_start).count();
        stats.total_guesses++;

        if (guess == target_word) {
            solved = true;
            stats.solved_games++;
            stats.solved_guess_sum += static_cast<size_t>(attempt);
            stats.solved_on_attempt[attempt]++;
            break;
        }

        last_feedback = getServerFeedback(guess, target_word);
    }
    const auto game_end = std::chrono::high_resolution_clock::now();

    stats.total_games++;
    if (!solved) {
        stats.failed_games++;
    }
    stats.total_game_us += std::chrono::duration_cast<std::chrono::microseconds>(game_end - game_start).count();
}

const BenchmarkStats &Benchmark::run() {
    stats                      = BenchmarkStats{};
    const auto benchmark_start = std::chrono::high_resolution_clock::now();
    for (const auto &target_word: words) {
        runSingleTargetBenchmark(target_word);
    }
    const auto benchmark_end = std::chrono::high_resolution_clock::now();

    auto safe_divide = [](double numerator, double denominator, double scale = 1.0) {
        return denominator == 0 ? 0.0 : (numerator / denominator) * scale;
    };

    const double solve_rate         = safe_divide(stats.solved_games, stats.total_games, 100.0);
    const double avg_guesses_solved = safe_divide(stats.solved_guess_sum, stats.solved_games);
    const double avg_guesses_all    = safe_divide(stats.total_guesses, stats.total_games);
    const double avg_guess_ms       = safe_divide(stats.total_guess_us, stats.total_guesses, 1.0 / 1000.0);
    const double avg_game_ms        = safe_divide(stats.total_game_us, stats.total_games, 1.0 / 1000.0);

    const auto total_wall_seconds =
            std::chrono::duration_cast<std::chrono::duration<double>>(benchmark_end - benchmark_start).count();

    std::printf("\n[BENCHMARK] Full word-list results\n");
    std::printf("--------------------------------------------------\n");
    std::printf("Total targets tested:           %zu\n", stats.total_games);
    std::printf("Solved: %zu | Failed: %zu | Solve rate: %.2f%%\n", stats.solved_games, stats.failed_games, solve_rate);
    std::printf("Average guesses (solved only):  %.2f\n", avg_guesses_solved);
    std::printf("Average guesses (all games):    %.2f\n", avg_guesses_all);
    std::printf("Average compute time per guess: %.2f ms\n", avg_guess_ms);
    std::printf("Average total time per game:    %.2f ms\n", avg_game_ms);
    std::printf("Total benchmark wall time:      %.2f s\n", total_wall_seconds);
    std::printf("Solved on attempt [1..6]: ");
    for (int attempt = 1; attempt <= 6; ++attempt) {
        std::printf("%zu", stats.solved_on_attempt[attempt]);
        if (attempt < 6) {
            std::printf(", ");
        }
    }
    std::printf("\n");
    return stats;
}
