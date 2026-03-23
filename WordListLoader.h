//
// Created by amuhak on 3/22/2026.
//

#ifndef WORDLESOLVER_WORDLISTLOADER_H
#define WORDLESOLVER_WORDLISTLOADER_H
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string_view>

class WordleSolver;

// C++ 26 feature, embed the word list directly into the binary at compile time
constexpr const char file_data[] = {
#embed "wordleWordList.txt"
        , '\0'};

/**
 * Constexpr function to count the number of words in the embedded data.
 * @param data The raw data from the embedded file, which is a single string containing all words separated by newlines.
 * @return The number of words in the embedded data
 */
consteval std::size_t count_words(std::string_view data) {
    std::size_t count   = 0;
    bool        in_word = false;
    for (char c: data) {
        if (c == '\n' || c == '\r' || c == '\0') {
            if (in_word) {
                count++;
                in_word = false;
            }
        } else {
            in_word = true;
        }
    }
    return count;
}

/**
 * Constexpr function to parse the embedded data into an array of string views, each representing a single word.
 * @tparam N The number of words to parse, which should be equal to the result of count_words(file_data)
 * @param data The raw data from the embedded file, which is a single string containing all words separated by newlines.
 * @return A std::array of std::string_view, where each element is a view into the original data representing a single
 * word. The array is filled with the words parsed from the data.
 */
template<std::size_t N>
consteval std::array<std::string_view, N> parse_words(std::string_view data) {
    std::array<std::string_view, N> words{};
    std::size_t                     word_idx = 0;
    std::size_t                     start    = 0;
    bool                            in_word  = false;

    for (std::size_t i = 0; i < data.size(); ++i) {
        if (data[i] == '\n' || data[i] == '\r' || data[i] == '\0') {
            if (in_word) {
                words[word_idx++] = data.substr(start, i - start);
                in_word           = false;
            }
        } else if (!in_word) {
            start   = i;
            in_word = true;
        }
    }
    return words;
}

// Count the number of words in the embedded data at compile time
constexpr std::size_t WORD_COUNT = count_words(file_data);
// Parse the embedded data into an array of string views at compile time
constexpr auto    wordList = parse_words<WORD_COUNT>(file_data);

constexpr uint8_t calculateBucketForCache(const std::string_view answer, const std::string_view guess) {
    uint8_t                 bucket = 0;
    std::array<uint8_t, 26> answerCount{};
    std::array<uint8_t, 5>  feedback{};

    for (const char ch: answer) {
        answerCount[ch - 'a']++;
    }

    for (uint8_t i = 0; i < 5; ++i) {
        if (guess[i] == answer[i]) {
            feedback[i] = 2;
            answerCount[guess[i] - 'a']--;
        }
    }

    for (uint8_t i = 0; i < 5; ++i) {
        if (feedback[i] == 2) {
            continue;
        }
        if (answerCount[guess[i] - 'a'] > 0) {
            feedback[i] = 1;
            answerCount[guess[i] - 'a']--;
        }
    }

    constexpr std::array<uint8_t, 5> powersOfThree = {1, 3, 9, 27, 81};
    for (uint8_t i = 0; i < 5; ++i) {
        bucket += feedback[i] * powersOfThree[i];
    }

    return bucket;
}

std::array<uint8_t, WORD_COUNT * WORD_COUNT> initializeFeedbackCache();

inline std::array<uint8_t, WORD_COUNT * WORD_COUNT> feedbackMatrix = initializeFeedbackCache();

#endif // WORDLESOLVER_WORDLISTLOADER_H
