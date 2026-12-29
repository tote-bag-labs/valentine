// 2026 Tote Bag Labs

#include "ProcessorTestHelpers.h"
#include "SoundComparison.h"
#include "tote_bag/dsp/Oversampler.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>

namespace
{
using JuceOversampler = juce::dsp::Oversampling<float>;

constexpr auto numChannels = 2;
constexpr auto numSamples = 4000;
constexpr auto maximumBlockLength = 1000;

juce::AudioBuffer<float> makeNoise()
{
    juce::Random random (1);
    juce::AudioBuffer<float> noise (numChannels, numSamples);

    for (int channel = 0; channel < numChannels; ++channel)
    {
        for (int index = 0; index < numSamples; ++index)
        {
            noise.setSample (channel, index, 2.0f * random.nextFloat() - 1.0f);
        }
    }

    return noise;
}

struct PreparedOversamplers
{
    explicit PreparedOversamplers (int numStages)
        : juceOversampler (numChannels,
                           static_cast<size_t> (numStages),
                           JuceOversampler::filterHalfBandFIREquiripple)
        , oversampler (numStages)
    {
        juceOversampler.initProcessing (maximumBlockLength);
        oversampler.prepare (numChannels, maximumBlockLength);
    }

    JuceOversampler juceOversampler;
    tote_bag::Oversampler oversampler;
};

template <typename OversamplerType>
juce::AudioBuffer<float> upsample (OversamplerType& oversampler, int blockLength)
{
    const auto factor = static_cast<int> (oversampler.getOversamplingFactor());
    juce::AudioBuffer<float> output (numChannels, factor * numSamples);
    const juce::dsp::AudioBlock<float> outputBlock (output);
    size_t outputStart = 0;

    auto signal = makeNoise();
    forEachBlock (signal, blockLength, [&] (auto& buffer) {
        const juce::dsp::AudioBlock<float> block (buffer);
        const auto upsampled = oversampler.processSamplesUp (block);

        const auto upsampledLength = upsampled.getNumSamples();
        outputBlock.getSubBlock (outputStart, upsampledLength).copyFrom (upsampled);
        outputStart += upsampledLength;
    });

    return output;
}

/** Raises the rate, clips the signal as a processor at the higher rate might, and lowers
    the rate again. */
template <typename OversamplerType>
juce::AudioBuffer<float> clipOversampled (OversamplerType& oversampler, int blockLength)
{
    const auto clip = [] (float sample) { return std::clamp (sample, -0.5f, 0.5f); };

    auto signal = makeNoise();
    forEachBlock (signal, blockLength, [&] (auto& buffer) {
        juce::dsp::AudioBlock<float> block (buffer);
        auto upsampled = oversampler.processSamplesUp (block);
        juce::dsp::AudioBlock<float>::process (upsampled, upsampled, clip);
        oversampler.processSamplesDown (block);
    });

    return signal;
}
} // namespace

TEST_CASE ("The oversampler sounds like the one of JUCE", "[oversampler]")
{
    const auto numStages = GENERATE (1, 2, 4);
    const auto blockLength = GENERATE (1, 100, maximumBlockLength);
    CAPTURE (numStages, blockLength);

    PreparedOversamplers prepared (numStages);
    const auto expected = clipOversampled (prepared.juceOversampler, blockLength);
    const auto output = clipOversampled (prepared.oversampler, blockLength);

    REQUIRE_THAT (
        prepared.oversampler.getLatencyInSamples(),
        Catch::Matchers::WithinRel (prepared.juceOversampler.getLatencyInSamples()));

    REQUIRE (largestDifference (output, expected) < largestInaudibleDifference);
}

// The compressor measures the sum of both channels. Where they nearly cancel, it magnifies
// other rounding to more than largestInaudibleDifference.
TEST_CASE ("The oversampler raises the rate exactly like the one of JUCE",
           "[oversampler]")
{
    const auto numStages = GENERATE (1, 2, 4);
    const auto blockLength = GENERATE (1, 100, maximumBlockLength);
    CAPTURE (numStages, blockLength);

    PreparedOversamplers prepared (numStages);

    REQUIRE (upsample (prepared.oversampler, blockLength)
             == upsample (prepared.juceOversampler, blockLength));
}
