// 2026 Tote Bag Labs

#pragma once

#include "MeterBallistics.h"
#include "MeterScale.h"
#include "tote_bag/dsp/MeterSource.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace tote_bag
{

/** Turns the readings of one channel into the levels to show, in decibels. */
class LevelBallistics
{
public:
    struct Levels
    {
        float average;
        float peak;
        float mark;
    };

    Levels advance (std::optional<LevelReading> newReading, float elapsedSeconds)
    {
        const auto reading = latestReading.advance (newReading, elapsedSeconds);
        const auto readingPeak = toDecibels (reading.peak);
        const auto readingAverage = toDecibels (std::sqrt (reading.meanSquare));

        return {average.advance (readingAverage, elapsedSeconds),
                peak.advance (readingPeak, elapsedSeconds),
                mark.advance (readingPeak, elapsedSeconds)};
    }

private:
    static constexpr float kSilenceDecibels = -100.0f;
    static constexpr float kPeakFallPerSecond = 34.0f;

    /** Stops at the top of the scale, so that a bar never waits above it before it falls. */
    static float toDecibels (float gain)
    {
        const auto decibels = juce::Decibels::gainToDecibels (gain, kSilenceDecibels);
        return std::min (decibels, kLevelScale.decibelPoints.back());
    }

    LatestReading<LevelReading> latestReading {LevelReading {0.0f, 0.0f}};
    AverageLevel average {kSilenceDecibels};
    FallingLevel peak {kSilenceDecibels, kPeakFallPerSecond};
    PeakMark mark {kSilenceDecibels};
};

} // namespace tote_bag
