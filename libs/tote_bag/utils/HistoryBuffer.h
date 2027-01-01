// 2026 Tote Bag Labs

#pragma once

#include <algorithm>
#include <cassert>
#include <vector>

namespace tote_bag
{

/** Keeps the last samples of a signal in memory right before the current block.
 *
 *  A loop over the block can then read delayed samples at negative indices. Unlike in a
 *  circular buffer, no index wraps around, so the compiler can process many samples at once.
 */
class HistoryBuffer
{
public:
    void prepare (int newHistoryLength, int maximumBlockLength)
    {
        historyLength = newHistoryLength;
        samples.resize (static_cast<size_t> (historyLength + maximumBlockLength));
        reset();
    }

    void reset()
    {
        std::fill (samples.begin(), samples.end(), 0.0f);
        blockLength = 0;
    }

    /** Returns where to write the next block. The samples written before lie before it. */
    float* startBlock (int newBlockLength)
    {
        assert (static_cast<size_t> (historyLength + newBlockLength) <= samples.size());

        if (blockLength > 0)
        {
            const auto history = samples.begin() + blockLength;
            std::copy (history, history + historyLength, samples.begin());
        }
        blockLength = newBlockLength;

        return samples.data() + historyLength;
    }

    /** Copies the next block and returns it, with the samples written before it. */
    const float* addBlock (const float* newSamples, int newBlockLength)
    {
        auto* block = startBlock (newBlockLength);
        std::copy_n (newSamples, newBlockLength, block);

        return block;
    }

private:
    std::vector<float> samples;
    int historyLength {0};
    int blockLength {0};
};

} // namespace tote_bag
