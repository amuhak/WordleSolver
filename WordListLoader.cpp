//
// Created by amuhak on 3/22/2026.
//

#include "WordListLoader.h"
#include "WordleSolver.h"

#include <chrono>
#include <iostream>

void initializeFeedbackCache() {
    auto startTime = std::chrono::high_resolution_clock::now();
#pragma omp parallel for
    for (size_t guessIdx = 0; guessIdx < WORD_COUNT; ++guessIdx) {
        const size_t rowOffset = guessIdx * WORD_COUNT;
        for (size_t answerIdx = 0; answerIdx < WORD_COUNT; ++answerIdx) {
            feedbackMatrix[rowOffset + answerIdx] = WordleSolver::calculateBucket(wordList[answerIdx], wordList[guessIdx]);
        }
    }
    auto       endTime  = std::chrono::high_resolution_clock::now();
    const auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();
    std::cout << "Feedback cache initialized in " << duration << " millis." << std::endl;
}

