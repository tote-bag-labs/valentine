// 2026 Tote Bag Labs

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>
#include <limits>

/** -120 dBFS */
inline constexpr auto largestInaudibleDifference = 1.0e-6f;

/** Returns infinity if a difference is not a number, so that no limit accepts it. */
inline float largestDifference (const juce::AudioBuffer<float>& signal,
                                const juce::AudioBuffer<float>& otherSignal)
{
    auto largest = 0.0f;
    for (int channel = 0; channel < signal.getNumChannels(); ++channel)
    {
        for (int index = 0; index < signal.getNumSamples(); ++index)
        {
            const auto difference = signal.getSample (channel, index)
                                    - otherSignal.getSample (channel, index);
            if (std::isnan (difference))
            {
                return std::numeric_limits<float>::infinity();
            }

            largest = std::max (largest, std::abs (difference));
        }
    }

    return largest;
}
