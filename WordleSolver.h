//
// Created by amuhak on 3/21/2026.
//

#ifndef WORDLESOLVER_WORDLESOLVER_H
#define WORDLESOLVER_WORDLESOLVER_H
#include <atomic>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>


enum Feedback { Absent = 0, Present = 1, Correct = 2 };

struct WordleSolverState {
    std::vector<std::string_view> possibleWords;
    std::string_view              guess;
};

class WordleSolver {
private:
    static std::pmr::unordered_map<std::string, std::vector<uint8_t>> feedbackCache;
    inline static std::once_flag                                      cacheInitFlag;

public:
    /**
     * Encodes the feedback for a Wordle guess into a compact 16-bit integer.
     * @param feedback A tuple of 5 Feedback values representing the feedback for each letter in the guess.
     * @return The encoded feedback as a 16-bit integer.
     */
    static uint8_t encodeFeedback(const std::tuple<Feedback, Feedback, Feedback, Feedback, Feedback> &feedback);

    /**
     * Generates the next guess based on the feedback received for the last guess. If feedback is provided, it filters
     * the list of possible words accordingly before generating the next guess.
     * @param stateIn The current state of the solver, which includes the list of possible words and the last guess made.
     * (OPTIONAL)
     * @param feedback The encoded feedback for the last guess. (OPTIONAL)
     * @return The next guess to make based on the feedback received for the last guess.
     */
    static WordleSolverState makeGuess(std::optional<WordleSolverState> stateIn  = std::nullopt,
                                std::optional<uint8_t>           feedback = std::nullopt);

private:
    /**
     * Filters the list of possible words based on the feedback received for a given guess.
     * @param feedback The encoded feedback for the guess. Generated from the encodeFeedback function.
     * @param state The current state of the solver, which includes the list of possible words and the last guess made.
     */
    static void filter(uint8_t feedback, WordleSolverState &state);

    /**
     * Checks if a candidate word matches the feedback for a given guess.
     * @param word The candidate word to check against the feedback.
     * @param guess The word that was guessed, which generated the feedback.
     * @param feedback The encoded feedback for the guess. Generated from the encodeFeedback function
     * @return True if the candidate word matches the feedback for the given guess, false otherwise.
     */
    static bool matchesFeedback(std::string_view word, std::string_view guess, uint16_t feedback);

    /**
     * Calculates the feedback for a given guess against the correct answer, encoding it as a number from 0 to 242 (3^5
     * - 1).
     * @param answer What we are testing as the correct answer.
     * @param guess The guess we want to calculate the feedback for.
     * @return A number from 0 to 242 (3^5 - 1) representing the feedback for the guess against the answer.
     */
    static uint8_t calculateBucket(std::string_view answer, std::string_view guess);
};


#endif // WORDLESOLVER_WORDLESOLVER_H
