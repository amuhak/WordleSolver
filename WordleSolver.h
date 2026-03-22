//
// Created by amuhak on 3/21/2026.
//

#ifndef WORDLESOLVER_WORDLESOLVER_H
#define WORDLESOLVER_WORDLESOLVER_H
#include <cmath>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>


enum Feedback { Absent = 0, Present = 1, Correct = 2 };

class WordleSolver {
private:
    std::vector<std::string> wordList;
    std::vector<std::string> possibleWords;
    std::string              lastGuess;

public:
    WordleSolver(const std::vector<std::string> &words) : wordList(words), possibleWords(words) {
    }

    WordleSolver(std::ifstream &wordFile) {
        if (!wordFile.is_open()) {
            throw std::runtime_error("Could not open word file.");
        }
        std::string word;
        while (std::getline(wordFile, word)) {
            if (!word.empty()) {
                wordList.push_back(word);
                possibleWords.push_back(word);
            }
        }
    }

    /**
     * Encodes the feedback for a Wordle guess into a compact 16-bit integer.
     * @param feedback A tuple of 5 Feedback values representing the feedback for each letter in the guess.
     * @return The encoded feedback as a 16-bit integer.
     */
    static uint16_t encodeFeedback(const std::tuple<Feedback, Feedback, Feedback, Feedback, Feedback> &feedback);

    /**
     * Generates the next guess based on the feedback received for the last guess. If feedback is provided, it filters
     * the list of possible words accordingly before generating the next guess.
     * @param feedback The encoded feedback for the last guess. (OPTIONAL)
     * @return The next guess to make based on the feedback received for the last guess.
     */
    std::string makeGuess(uint16_t feedback = std::numeric_limits<uint16_t>::max());

private:
    /**
     * Filters the list of possible words based on the feedback received for a given guess.
     * @param guess The guessed word for which the feedback was received.
     * @param feedback The encoded feedback for the guess. Generated from the encodeFeedback function.
     */
    void filter(const std::string &guess, uint16_t feedback);

    /**
     * Checks if a candidate word matches the feedback for a given guess.
     * @param word The candidate word to check against the feedback.
     * @param guess The word that was guessed, which generated the feedback.
     * @param feedback The encoded feedback for the guess. Generated from the encodeFeedback function
     * @return True if the candidate word matches the feedback for the given guess, false otherwise.
     */
    static bool matchesFeedback(const std::string &word, const std::string &guess, const uint16_t feedback);

    /**
     * Calculates the feedback for a given guess against the correct answer, encoding it as a number from 0 to 242 (3^5
     * - 1).
     * @param answer What we are testing as the correct answer.
     * @param guess The guess we want to calculate the feedback for.
     * @return A number from 0 to 242 (3^5 - 1) representing the feedback for the guess against the answer.
     */
    static uint8_t calculateBucket(const std::string &answer, const std::string &guess);
};


#endif // WORDLESOLVER_WORDLESOLVER_H
