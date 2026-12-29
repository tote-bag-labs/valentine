// 2026 Tote Bag Labs

#include "tote_bag/utils/HistoryBuffer.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <numeric>
#include <vector>

namespace
{
constexpr auto historyLength = 5;
constexpr auto maximumBlockLength = 8;

const float*
    addNumbers (tote_bag::HistoryBuffer& buffer, int firstNumber, int blockLength)
{
    std::vector<float> numbers (static_cast<size_t> (blockLength));
    std::iota (numbers.begin(), numbers.end(), static_cast<float> (firstNumber));

    return buffer.addBlock (numbers.data(), blockLength);
}
} // namespace

TEST_CASE ("The samples added before lie before the block", "[history buffer]")
{
    const auto blockLength = GENERATE (1, historyLength, maximumBlockLength);
    CAPTURE (blockLength);

    tote_bag::HistoryBuffer buffer;
    buffer.prepare (historyLength, maximumBlockLength);

    constexpr auto numBlocks = 10;
    for (int blockIndex = 0; blockIndex < numBlocks; ++blockIndex)
    {
        const auto firstNumber = 1 + blockIndex * blockLength;
        const auto* block = addNumbers (buffer, firstNumber, blockLength);

        for (int index = -historyLength; index < blockLength; ++index)
        {
            const auto expectedNumber = std::max (0, firstNumber + index);
            REQUIRE (static_cast<int> (block[index]) == expectedNumber);
        }
    }
}

TEST_CASE ("A history buffer is silent after a reset", "[history buffer]")
{
    tote_bag::HistoryBuffer buffer;
    buffer.prepare (historyLength, maximumBlockLength);

    // The second block moves samples of the first one into the history.
    addNumbers (buffer, 1, maximumBlockLength);
    addNumbers (buffer, 1, maximumBlockLength);

    buffer.reset();
    const auto* block = addNumbers (buffer, 1, maximumBlockLength);

    for (int delay = 1; delay <= historyLength; ++delay)
    {
        REQUIRE (static_cast<int> (block[-delay]) == 0);
    }
}
