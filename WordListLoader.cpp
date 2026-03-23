//
// Created by amuhak on 3/22/2026.
//

#include "WordListLoader.h"

std::array<uint8_t, WORD_COUNT * WORD_COUNT> initializeFeedbackCache() {
    auto                                         start = std::chrono::high_resolution_clock::now();
    std::array<uint8_t, WORD_COUNT * WORD_COUNT> feedbackMatrixTemp{};
#pragma omp parallel for
    for (size_t guessIdx = 0; guessIdx < WORD_COUNT; ++guessIdx) {
        const size_t rowOffset = guessIdx * WORD_COUNT;
        for (size_t answerIdx = 0; answerIdx < WORD_COUNT; ++answerIdx) {
            feedbackMatrixTemp[rowOffset + answerIdx] =
                    calculateBucketForCache(wordList[answerIdx], wordList[guessIdx]);
        }
    }
    auto end      = std::chrono::high_resolution_clock::now();
    auto timeInMS = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    std::cout << "Feedback cache initialized in " << timeInMS.count() << " ms" << std::endl;
    return feedbackMatrixTemp;
}
