// 2026 Tote Bag Labs

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <optional>

namespace tote_bag
{

struct LevelReading
{
    float peak;
    float meanSquare;
};

/** Carries levels from the audio thread to one meter.
 *
 *  The audio thread adds to the levels, and the meter takes and clears them. Nothing that
 *  happens between two repaints is lost, and neither thread waits for the other.
 */
class LevelMeterSource
{
public:
    static constexpr int kMaximumChannels = 2;

    void setNumChannels (int newNumChannels)
    {
        jassert (newNumChannels <= kMaximumChannels);
        numChannels = newNumChannels;
    }

    int getNumChannels() const
    {
        return numChannels;
    }

    void measure (const juce::AudioBuffer<float>& buffer)
    {
        const auto numSamples = buffer.getNumSamples();
        const auto numMeasuredChannels =
            std::min (buffer.getNumChannels(), kMaximumChannels);

        for (int channel = 0; channel < numMeasuredChannels; ++channel)
        {
            const auto peak = buffer.getMagnitude (channel, 0, numSamples);
            const auto rootMeanSquare = buffer.getRMSLevel (channel, 0, numSamples);

            addLevels (channel, {peak, rootMeanSquare * rootMeanSquare}, numSamples);

            if (peak > kFullScale)
            {
                isClipLatched = true;
            }
        }
    }

    void measureSilence (int numSamples)
    {
        for (int channel = 0; channel < kMaximumChannels; ++channel)
        {
            addLevels (channel, {0.0f, 0.0f}, numSamples);
        }
    }

    /** Returns the levels since the last call, or nothing if no audio was measured. */
    std::optional<LevelReading> takeReading (int channel)
    {
        auto& levels = channelLevels[static_cast<size_t> (channel)];
        const auto power = levels.power.exchange ({});

        if (power.numSamples == 0)
        {
            return std::nullopt;
        }

        const auto peak = levels.peak.exchange (0.0f);
        return LevelReading {peak,
                             power.sumOfSquares / static_cast<float> (power.numSamples)};
    }

    /** Returns whether any sample went over full scale since clearClipped(). */
    bool isClipped() const
    {
        return isClipLatched;
    }

    void clearClipped()
    {
        isClipLatched = false;
    }

private:
    static constexpr float kFullScale = 1.0f;

    struct Power
    {
        float sumOfSquares;
        std::uint32_t numSamples;
    };
    static_assert (std::atomic<Power>::is_always_lock_free);
    static_assert (std::atomic<float>::is_always_lock_free);

    struct ChannelLevels
    {
        std::atomic<float> peak {0.0f};
        std::atomic<Power> power {Power {}};
    };

    void addLevels (int channel, LevelReading reading, int numSamples)
    {
        auto& levels = channelLevels[static_cast<size_t> (channel)];
        raisePeak (levels.peak, reading.peak);
        addPower (levels.power,
                  {reading.meanSquare * static_cast<float> (numSamples),
                   static_cast<std::uint32_t> (numSamples)});
    }

    static void raisePeak (std::atomic<float>& highestPeak, float newPeak)
    {
        auto peak = highestPeak.load();
        while (newPeak > peak && !highestPeak.compare_exchange_weak (peak, newPeak))
        {
        }
    }

    static void addPower (std::atomic<Power>& totalPower, Power newPower)
    {
        auto power = totalPower.load();
        while (!totalPower.compare_exchange_weak (
            power,
            {power.sumOfSquares + newPower.sumOfSquares,
             power.numSamples + newPower.numSamples}))
        {
        }
    }

    std::array<ChannelLevels, kMaximumChannels> channelLevels;
    std::atomic<int> numChannels {kMaximumChannels};
    std::atomic<bool> isClipLatched {false};
};

/** Carries the gain of the compressor from the audio thread to one meter, in the same way
 *  as LevelMeterSource.
 */
class GainReductionMeterSource
{
public:
    static constexpr float kNoReduction = 1.0f;

    void measure (float smallestGain)
    {
        auto reduction = deepestReduction.load();
        while (!deepestReduction.compare_exchange_weak (
            reduction,
            {std::min (reduction.smallestGain, smallestGain),
             reduction.numMeasurements + 1}))
        {
        }
    }

    /** Returns the smallest gain since the last call, or nothing if none was measured. */
    std::optional<float> takeSmallestGain()
    {
        const auto reduction = deepestReduction.exchange ({});

        if (reduction.numMeasurements == 0)
        {
            return std::nullopt;
        }

        return reduction.smallestGain;
    }

private:
    struct Reduction
    {
        float smallestGain {kNoReduction};
        std::uint32_t numMeasurements {0};
    };
    static_assert (std::atomic<Reduction>::is_always_lock_free);

    std::atomic<Reduction> deepestReduction {Reduction {}};
};

} // namespace tote_bag
