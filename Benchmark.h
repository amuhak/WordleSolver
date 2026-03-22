#ifndef WORDLESOLVER_BENCHMARK_H
#define WORDLESOLVER_BENCHMARK_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

struct BenchmarkStats {
    size_t                total_games      = 0;
    size_t                solved_games     = 0;
    size_t                failed_games     = 0;
    size_t                total_guesses    = 0;
    size_t                solved_guess_sum = 0;
    long long             total_guess_us   = 0;
    long long             total_game_us    = 0;
    std::array<size_t, 7> solved_on_attempt{};
};

class Benchmark {
public:
    Benchmark() = default;

    /**
     * Runs one benchmark game for every word in the embedded dictionary and prints aggregate metrics.
     * @return Reference to the aggregated benchmark statistics from the most recent run.
     */
    const BenchmarkStats &run();

private:
    /**
     * Computes Wordle-style base-3 encoded feedback for a guess against the answer.
     * @param guess Guessed word.
     * @param answer Correct target word.
     * @return Encoded feedback value in the range [0, 242].
     */
    static uint8_t getServerFeedback(std::string_view guess, std::string_view answer);

    /**
     * Executes a single up-to-6-guess game for one target word and updates aggregate stats.
     * @param target_word The answer used for this game.
     */
    void runSingleTargetBenchmark(std::string_view target_word);

    BenchmarkStats stats;
};

#endif // WORDLESOLVER_BENCHMARK_H
