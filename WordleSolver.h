//
// Created by amuhak on 3/21/2026.
//

#ifndef WORDLESOLVER_WORDLESOLVER_H
#define WORDLESOLVER_WORDLESOLVER_H
#include <cstdint>
#include <fstream>
#include <mutex>
#include <string_view>
#include <tuple>
#include <vector>
#include "WordListLoader.h"


enum Feedback { Absent = 0, Present = 1, Correct = 2 };

struct WordleSolverState {
    std::vector<uint16_t> possibleWords;
    uint16_t              guessIndex;
};

class WordleSolver {
private:
    inline static std::once_flag cacheInitFlag;

public:
    /**
     * Encodes the feedback for a Wordle guess into a compact 8-bit integer.
     * @param feedback A tuple of 5 Feedback values representing the feedback for each letter in the guess.
     * @return The encoded feedback as an 8-bit integer.
     */
    static uint8_t encodeFeedback(const std::tuple<Feedback, Feedback, Feedback, Feedback, Feedback> &feedback);

    /**
     * Generates the next guess based on the feedback received for the last guess. If feedback is provided, it filters
     * the list of possible words accordingly before generating the next guess.
     * @param stateIn The current state of the solver, which includes the list of possible words and the last guess
     * made. (OPTIONAL)
     * @param feedback The encoded feedback for the last guess. (OPTIONAL)
     * @return The next guess to make based on the feedback received for the last guess.
     */
    static WordleSolverState makeGuess(std::optional<WordleSolverState> stateIn  = std::nullopt,
                                       std::optional<uint8_t>           feedback = std::nullopt);

    /**
     * Calculates the feedback for a given guess against the correct answer, encoding it as a number from 0 to 242 (3^5
     * - 1).
     * @param answer What we are testing as the correct answer.
     * @param guess The guess we want to calculate the feedback for.
     * @return A number from 0 to 242 (3^5 - 1) representing the feedback for the guess against the answer.
     */
    static uint8_t calculateBucket(std::string_view answer, std::string_view guess);

private:
    /**
     * Filters the list of possible words based on the feedback received for a given guess.
     * @param feedback The encoded feedback for the guess. Generated from the encodeFeedback function.
     * @param state The current state of the solver, which includes candidate word indices and the last guess index.
     */
    static void filter(uint8_t feedback, WordleSolverState &state);

    /**
     * Checks if a candidate word index matches the feedback for a given guess index.
     * @param wordIndex The candidate word index to check against the feedback.
     * @param guessIndex The guess word index that generated the feedback.
     * @param feedback The encoded feedback for the guess. Generated from the encodeFeedback function
     * @return True if the candidate word matches the feedback for the given guess, false otherwise.
     */
    static bool matchesFeedback(uint16_t wordIndex, uint16_t guessIndex, uint8_t feedback);
};

#endif // WORDLESOLVER_WORDLESOLVER_H
