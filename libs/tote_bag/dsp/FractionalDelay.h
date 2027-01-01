// 2026 Tote Bag Labs

#pragma once

#include "tote_bag/utils/HistoryBuffer.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <array>

namespace tote_bag
{

/** Delays one channel by a number of samples that need not be whole and can move.
 *
 *  It interpolates like juce::dsp::DelayLine with DelayLineInterpolationTypes::Lagrange3rd,
 *  and processes many samples at once while the delay is settled.
 */
class FractionalDelay
{
public:
    using SmoothedDelay = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

    void prepare (int maximumDelay, int maximumBlockLength)
    {
        history.prepare (maximumDelay + kNumTaps, maximumBlockLength);
    }

    void reset()
    {
        history.reset();
    }

    void process (float* samples, int numSamples, SmoothedDelay& delay)
    {
        const auto* input = history.addBlock (samples, numSamples);

        if (delay.isSmoothing())
        {
            processMoving (input, samples, numSamples, delay);
        }
        else
        {
            const auto taps = getTaps (delay.getTargetValue());
            processSettled (input, samples, numSamples, taps);
        }
    }

private:
    static constexpr int kNumTaps = 4;

    struct Taps
    {
        int firstDelay;
        std::array<float, kNumTaps> weights;
    };

    /** Returns the weights of a cubic through four neighboring samples. */
    static Taps getTaps (float delay)
    {
        // The interpolation is best between the two samples in the middle.
        const auto firstDelay = std::max (0, static_cast<int> (delay) - 1);

        const auto position = delay - static_cast<float> (firstDelay);
        const auto fromSecond = position - 1.0f;
        const auto fromThird = position - 2.0f;
        const auto fromFourth = position - 3.0f;

        return {firstDelay,
                {-fromSecond * fromThird * fromFourth / 6.0f,
                 position * fromThird * fromFourth / 2.0f,
                 -position * fromSecond * fromFourth / 2.0f,
                 position * fromSecond * fromThird / 6.0f}};
    }

    static void processMoving (const float* input,
                               float* output,
                               int numSamples,
                               SmoothedDelay& delay)
    {
        for (int index = 0; index < numSamples; ++index)
        {
            const auto taps = getTaps (delay.getNextValue());
            output[index] = interpolate (input + index, taps);
        }
    }

    static void processSettled (const float* input,
                                float* output,
                                int numSamples,
                                const Taps& taps)
    {
        for (int index = 0; index < numSamples; ++index)
        {
            output[index] = interpolate (input + index, taps);
        }
    }

    static float interpolate (const float* newestSample, const Taps& taps)
    {
        const auto* firstTap = newestSample - taps.firstDelay;

        return taps.weights[0] * firstTap[0] + taps.weights[1] * firstTap[-1]
               + taps.weights[2] * firstTap[-2] + taps.weights[3] * firstTap[-3];
    }

    HistoryBuffer history;
};

} // namespace tote_bag
