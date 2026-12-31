/*
  ==============================================================================

    SimpleZOH.cpp
    Created: 2 Sep 2019 10:40:50am
    Author:  dev

  ==============================================================================
*/

#include "DigiDegraders.h"
#include "tote_bag/dsp/AudioHelpers.h"

#include <cassert>

void SimpleZOH::setParams (float inDownsampleCoeff)
{
    // A sample cannot be held for less than its own length
    downsampleCoeff = std::max (1.0f, inDownsampleCoeff);
}

void SimpleZOH::reset()
{
    heldSamples.fill ({});
    holdPosition = 0;
}

void SimpleZOH::processBlock (juce::AudioBuffer<float>& inAudio, int samplesPerBlock, int numChannels)
{
    auto intDownSampleCoeff = static_cast<int> (downsampleCoeff);
    auto frac = downsampleCoeff - intDownSampleCoeff;
    const auto samplesUntilBothHoldsStart = intDownSampleCoeff * (intDownSampleCoeff + 1);

    for (int sample = 0; sample < samplesPerBlock; ++sample)
    {
        const auto isLowerHoldStart = holdPosition % intDownSampleCoeff == 0;
        const auto isUpperHoldStart = holdPosition % (intDownSampleCoeff + 1) == 0;

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto channelData = inAudio.getWritePointer (channel);
            auto& held = heldSamples[static_cast<size_t> (channel)];

            auto y1 = isLowerHoldStart ? channelData[sample] : held.lower;
            auto y2 = isUpperHoldStart ? channelData[sample] : held.upper;
            channelData[sample] = tote_bag::audio_helpers::linearInterp (y1, y2, frac);

            if (isLowerHoldStart)
                held.lower = channelData[sample];

            if (isUpperHoldStart)
                held.upper = channelData[sample];
        }

        holdPosition = (holdPosition + 1) % samplesUntilBothHoldsStart;
    }
}

//=====================================================================================

void Bitcrusher::setParams (float inBitDepth)
{
    // An bit depth of 0 will cause a divide by zero error
    assert(inBitDepth > 0);

    bitDepth.set (inBitDepth);
}

void Bitcrusher::processBlock (juce::AudioBuffer<float>& inAudio, int samplesPerBlock, int numChannels)
{
    const auto bits = bitDepth.get();

    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto channelData = inAudio.getWritePointer (channel);

        for (int sample = 0; sample < samplesPerBlock; ++sample)
        {
            const float inputSample = channelData[sample];
            channelData[sample] = asymmetricBitcrush(inputSample, bits);
        }
    }
}

inline float Bitcrusher::asymmetricBitcrush (float inputSample, float bits)
{
    const auto q = 1.0f / powf (2.0f, bits);

    return q * floorf ((inputSample / q));
}
