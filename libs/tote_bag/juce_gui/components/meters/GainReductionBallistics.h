// 2026 Tote Bag Labs

#pragma once

#include "MeterBallistics.h"
#include "MeterScale.h"
#include "tote_bag/dsp/MeterSource.h"

#include <algorithm>
#include <optional>

namespace tote_bag
{

/** Turns the gains of the compressor into the reductions to show, in decibels. */
class GainReductionBallistics
{
public:
    struct Reductions
    {
        float current;
        float mark;
    };

    Reductions advance (std::optional<float> newGain, float elapsedSeconds)
    {
        const auto gain = latestGain.advance (newGain, elapsedSeconds);
        const auto newReduction = toReduction (gain);

        return {current.advance (newReduction, elapsedSeconds),
                mark.advance (newReduction, elapsedSeconds)};
    }

private:
    static constexpr float kRecoveryPerSecond = 60.0f;

    /** Stops at the end of the scale, so that a bar never waits beyond it. */
    static float toReduction (float gain)
    {
        const auto reduction = -juce::Decibels::gainToDecibels (gain);
        return std::min (reduction, kGainReductionScale.decibelPoints.back());
    }

    LatestReading<float> latestGain {GainReductionMeterSource::kNoReduction};
    FallingLevel current {0.0f, kRecoveryPerSecond};
    PeakMark mark {0.0f};
};

} // namespace tote_bag
