//
// Created by amuhak on 3/21/2026.
//

#include "WordleSolver.h"

uint16_t WordleSolver::encodeFeedback(const std::tuple<Feedback, Feedback, Feedback, Feedback, Feedback> &feedback) {
    constexpr std::array<uint16_t, 5> p3 = {1, 3, 9, 27, 81};
    return (static_cast<uint16_t>(std::get<0>(feedback)) * p3[0]) +
           (static_cast<uint16_t>(std::get<1>(feedback)) * p3[1]) +
           (static_cast<uint16_t>(std::get<2>(feedback)) * p3[2]) +
           (static_cast<uint16_t>(std::get<3>(feedback)) * p3[3]) +
           (static_cast<uint16_t>(std::get<4>(feedback)) * p3[4]);
}
std::string WordleSolver::makeGuess(const uint16_t feedback) {
    if (feedback != std::numeric_limits<uint16_t>::max() && !lastGuess.empty()) {
        filter(lastGuess, feedback);
    }
    if (possibleWords.empty()) {
        throw std::runtime_error("No possible words left to guess.");
    }

    // End Game
    if (possibleWords.size() <= 2) {
        lastGuess = possibleWords[0];
        return lastGuess;
    }

    std::vector<float> entropy(wordList.size(), 0);
//#pragma omp parallel for
    for (size_t i = 0; i < wordList.size(); ++i) {
        std::array<uint16_t, 243> bucketCounts{}; // 3^5 possible feedback combinations
        for (const auto &answer: possibleWords) {
            bucketCounts[calculateBucket(answer, wordList[i])]++;
        }
        float thisEntropy = 0;
        for (const auto &count: bucketCounts) {
            if (count > 0) {
                const float p = static_cast<float>(count) / static_cast<float>(possibleWords.size());
                thisEntropy -= p * std::log2(p);
            }
        }
        entropy[i] = thisEntropy;
    }

    size_t bestIndex      = 0;
    float  maxEntropy     = -1.0f;
    bool   bestIsPossible = false;

    for (size_t i = 0; i < wordList.size(); ++i) {
        if (entropy[i] > maxEntropy) {
            bestIndex  = i;
            maxEntropy = entropy[i];
            // Check if this new best word is an actual candidate
            bestIsPossible = std::ranges::find(possibleWords, wordList[i]) != possibleWords.end();

        } else if (entropy[i] == maxEntropy && !bestIsPossible) {
            // If it's a tie, heavily prefer a word that could actually be the answer
            if (std::ranges::find(possibleWords, wordList[i]) != possibleWords.end()) {
                bestIndex      = i;
                bestIsPossible = true;
            }
        }
    }


    lastGuess = wordList[bestIndex];
    return lastGuess;
}
void WordleSolver::filter(const std::string &guess, uint16_t feedback) {
    for (auto it = possibleWords.begin(); it != possibleWords.end();) {
        if (!matchesFeedback(*it, guess, feedback)) {
            it = possibleWords.erase(it);
        } else {
            // Only move forward if we didn't delete anything
            ++it;
        }
    }
}
bool WordleSolver::matchesFeedback(const std::string &word, const std::string &guess, const uint16_t feedback) {
    uint16_t calculatedFeedback = calculateBucket(word, guess);
    return calculatedFeedback == feedback;
}
uint8_t WordleSolver::calculateBucket(const std::string &answer, const std::string &guess) {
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
