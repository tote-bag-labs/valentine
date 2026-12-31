// 2026 Tote Bag Labs

#pragma once

#include "tote_bag/utils/dsp_utils.hpp"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace tote_bag
{

/** Turns the timestamps of the screen refreshes into the time between them. */
class RefreshClock
{
public:
    float advance (double timestampSeconds)
    {
        const auto elapsedSeconds =
            timestampSeconds - lastTimestampSeconds.value_or (timestampSeconds);
        lastTimestampSeconds = timestampSeconds;
        return static_cast<float> (elapsedSeconds);
    }

private:
    std::optional<double> lastTimestampSeconds;
};

/** Rises at once and falls at a steady speed. */
class FallingLevel
{
public:
    FallingLevel (float lowestLevel, float newFallPerSecond)
        : level (lowestLevel)
        , fallPerSecond (newFallPerSecond)
    {
    }

    float advance (float newLevel, float elapsedSeconds)
    {
        level = std::max (newLevel, level - fallPerSecond * elapsedSeconds);
        return level;
    }

private:
    float level;
    float fallPerSecond;
};

/** Holds the highest level for a moment, then falls at a steady speed. */
class PeakMark
{
public:
    explicit PeakMark (float lowestLevel)
        : level (lowestLevel)
    {
    }

    float advance (float newLevel, float elapsedSeconds)
    {
        secondsSincePeak += elapsedSeconds;

        if (newLevel >= level)
        {
            level = newLevel;
            secondsSincePeak = 0.0f;
        }
        else if (secondsSincePeak > kHoldSeconds)
        {
            level = std::max (newLevel, level - kFallPerSecond * elapsedSeconds);
        }

        return level;
    }

private:
    static constexpr float kHoldSeconds = 1.0f;
    static constexpr float kFallPerSecond = 40.0f;

    float level;
    float secondsSincePeak {0.0f};
};

/** The RMS level. It averages the power, not the decibels, with the fast time weighting of
 *  sound level meters (IEC 61672).
 */
class AverageLevel
{
public:
    explicit AverageLevel (float newLowestLevel)
        : lowestLevel (newLowestLevel)
    {
    }

    float advance (float newLevel, float elapsedSeconds)
    {
        const auto newGain = juce::Decibels::decibelsToGain (newLevel, lowestLevel);
        smoother.prepare (std::exp (-elapsedSeconds / kTimeConstantSeconds));
        const auto power = smoother.processSample (newGain * newGain);
        return juce::Decibels::gainToDecibels (std::sqrt (power), lowestLevel);
    }

private:
    static constexpr float kTimeConstantSeconds = 0.125f;

    dsp_utils::SimpleOnePole<float> smoother;
    float lowestLevel;
};

/** Repeats the last reading until the next one. Large blocks arrive less often than the
 *  screen refreshes, and the bars would start to fall in between. A longer wait than any
 *  usual block means that the audio has stopped.
 */
template <typename Reading>
class LatestReading
{
public:
    explicit LatestReading (Reading readingWithoutAudio)
        : silence (readingWithoutAudio)
        , latest (readingWithoutAudio)
    {
    }

    Reading advance (std::optional<Reading> newReading, float elapsedSeconds)
    {
        if (newReading.has_value())
        {
            latest = *newReading;
            secondsSinceReading = 0.0f;
            return latest;
        }

        secondsSinceReading += elapsedSeconds;
        return secondsSinceReading > kLongestWaitSeconds ? silence : latest;
    }

private:
    static constexpr float kLongestWaitSeconds = 0.4f;

    Reading silence;
    Reading latest;
    float secondsSinceReading {0.0f};
};

} // namespace tote_bag
