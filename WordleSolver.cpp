//
// Created by amuhak on 3/21/2026.
//

#include "WordleSolver.h"
#include "WordListLoader.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

static_assert(WORD_COUNT <= std::numeric_limits<uint16_t>::max(), "NUM_WORDS exceeds uint16_t capacity");

uint8_t WordleSolver::encodeFeedback(const std::tuple<Feedback, Feedback, Feedback, Feedback, Feedback> &feedback) {
    constexpr std::array<uint16_t, 5> p3 = {1, 3, 9, 27, 81};
    return (static_cast<uint16_t>(std::get<0>(feedback)) * p3[0]) +
           (static_cast<uint16_t>(std::get<1>(feedback)) * p3[1]) +
           (static_cast<uint16_t>(std::get<2>(feedback)) * p3[2]) +
           (static_cast<uint16_t>(std::get<3>(feedback)) * p3[3]) +
           (static_cast<uint16_t>(std::get<4>(feedback)) * p3[4]);
}
WordleSolverState WordleSolver::makeGuess(std::optional<WordleSolverState> stateIn,
                                          const std::optional<uint8_t>     feedback) {
    WordleSolverState state;
    if (stateIn.has_value()) {
        state = std::move(stateIn.value());
    } else {
        state.possibleWords.resize(wordList.size());
        std::iota(state.possibleWords.begin(), state.possibleWords.end(), static_cast<uint16_t>(0));
    }

    if (state.possibleWords.empty()) {
        throw std::runtime_error("No possible words left to guess.");
    }

    auto &lastGuessIndex = state.guessIndex;

    if (feedback.has_value()) {
        filter(feedback.value(), state);
    }

    // End Game
    if (state.possibleWords.size() <= 2) {
        lastGuessIndex = state.possibleWords[0];
        return state;
    }

    std::array<float, WORD_COUNT> entropy{};

    // --- THE OPTIMIZED ENTROPY ENGINE ---
#pragma omp parallel for schedule(dynamic)
    for (size_t g = 0; g < WORD_COUNT; ++g) {
        // Tiny 486-byte allocation. Sits entirely in the ultra-fast L1 cache.
        uint16_t bucketCounts[243] = {0};

        // Hardware Prefetcher Heaven: Moving forward through a contiguous row
        const uint8_t* guessRow = &feedbackMatrix[g * WORD_COUNT];

        const size_t numWords = state.possibleWords.size();
        const uint16_t* words = state.possibleWords.data();
        size_t w = 0;

        // 4-Way Loop Unroll: Break the dependency chain so the CPU issues 4 parallel memory fetches
        for (; w + 3 < numWords; w += 4) {
            uint16_t a0 = words[w];
            uint16_t a1 = words[w + 1];
            uint16_t a2 = words[w + 2];
            uint16_t a3 = words[w + 3];

            uint8_t f0 = guessRow[a0];
            uint8_t f1 = guessRow[a1];
            uint8_t f2 = guessRow[a2];
            uint8_t f3 = guessRow[a3];

            bucketCounts[f0]++;
            bucketCounts[f1]++;
            bucketCounts[f2]++;
            bucketCounts[f3]++;
        }

        // Clean up any remaining words (if numWords isn't perfectly divisible by 4)
        for (; w < numWords; ++w) {
            bucketCounts[guessRow[words[w]]]++;
        }

        float thisEntropy = 0;
        for (size_t b = 0; b < 243; ++b) {
            if (bucketCounts[b] > 0) {
                const float p = static_cast<float>(bucketCounts[b]) / static_cast<float>(numWords);
                thisEntropy -= p * std::log2(p);
            }
        }
        entropy[g] = thisEntropy;
    }
    // ------------------------------------

    size_t bestIndex      = 0;
    float  maxEntropy     = -1.0f;
    bool   bestIsPossible = false;

    for (size_t i = 0; i < WORD_COUNT; ++i) {
        const auto candidateIdx = static_cast<uint16_t>(i);
        if (entropy[i] > maxEntropy) {
            bestIndex  = i;
            maxEntropy = entropy[i];

            // Check if this new best word is an actual candidate
            bestIsPossible = std::ranges::find(state.possibleWords, candidateIdx) != state.possibleWords.end();

        } else if (entropy[i] == maxEntropy && !bestIsPossible) {
            // If it's a tie, heavily prefer a word that could actually be the answer
            if (std::ranges::find(state.possibleWords, candidateIdx) != state.possibleWords.end()) {
                bestIndex      = i;
                bestIsPossible = true;
            }
        }
    }

    lastGuessIndex = static_cast<uint16_t>(bestIndex);
    return state;
}

void WordleSolver::filter(const uint8_t feedback, WordleSolverState &state) {
    std::erase_if(state.possibleWords,
                  [&](const uint16_t wordIndex) { return !matchesFeedback(wordIndex, state.guessIndex, feedback); });
}

inline bool WordleSolver::matchesFeedback(const uint16_t wordIndex, const uint16_t guessIndex, const uint8_t feedback) {
    return feedbackMatrix[guessIndex * WORD_COUNT + wordIndex] == feedback;
}

constexpr uint8_t WordleSolver::calculateBucket(std::string_view answer, std::string_view guess) {
    uint8_t                 bucket = 0;
    std::array<uint8_t, 26> answerCount{};
    std::array<uint8_t, 5>  feedback{};
    for (const auto &ch: answer) {
        answerCount[ch - 'a']++;
    }

    // Find green
    for (uint8_t i = 0; i < 5; ++i) {
        if (guess[i] == answer[i]) {
            feedback[i] = Correct;
            answerCount[guess[i] - 'a']--; // Prevent this letter from being counted as yellow later
        }
    }

    // Find yellow and gray
    for (uint8_t i = 0; i < 5; ++i) {
        if (feedback[i] == Correct) {
            continue; // Skip already marked green letters
        }
        if (answerCount[guess[i] - 'a'] > 0) {
            feedback[i] = Present;
            answerCount[guess[i] - 'a']--; // Prevent this letter from being counted as yellow again (wordle has a
                                           // weird quirk where if you guess a letter multiple times, it only counts
                                           // as yellow for the first number of times it appears in the answer)
        }
        // Gray is the default value (0), so we don't need to explicitly set it
    }

    constexpr std::array<uint8_t, 5> powersOfThree = {1, 3, 9, 27, 81};

    for (uint8_t i = 0; i < 5; ++i) {
        bucket += feedback[i] * powersOfThree[i];
    }

    return bucket;
}
