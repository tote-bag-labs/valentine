#include "ProcessorTestHelpers.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

constexpr auto largestInaudibleStep = 0.01f;

TEST_CASE ("Moving Mix does not click", "[processor]")
{
    constexpr auto inputLevel = 0.25f;
    constexpr auto outputGainDecibels = 12.0f;

    ValentineAudioProcessor processor;
    setParameter (processor, VParameter::makeupGain, outputGainDecibels);
    prepareProcessor (processor);

    const auto signal = makeConstantSignal (inputLevel, 2.0);
    const auto largestMixStep =
        largestStepAfterChange (processor, VParameter::dryWet, 0.0f, signal);

    REQUIRE (largestMixStep < largestInaudibleStep);
}

TEST_CASE ("A block larger than prepared sounds the same as small blocks", "[processor]")
{
    constexpr auto inputLevel = 0.5f;
    constexpr auto oversizedSamplesPerBlock = 10 * testSamplesPerBlock + 1;
    const auto preparedSamplesPerBlock = GENERATE (0, testSamplesPerBlock);
    const auto smallSamplesPerBlock = std::max (1, preparedSamplesPerBlock);
    CAPTURE (preparedSamplesPerBlock);

    const auto render = [] (int announcedSamplesPerBlock, int samplesPerBlock) {
        ValentineAudioProcessor processor;
        prepareProcessor (processor, testSampleRate, announcedSamplesPerBlock);

        auto signal = makeConstantSignal (inputLevel, 0.1);
        processInBlocks (processor, signal, samplesPerBlock);

        return signal;
    };

    REQUIRE (render (preparedSamplesPerBlock, oversizedSamplesPerBlock)
             == render (smallSamplesPerBlock, smallSamplesPerBlock));
}

TEST_CASE ("Playback starts at the set Mix", "[processor]")
{
    constexpr auto inputLevel = 0.25f;
    constexpr auto outputGainDecibels = -24.0f;

    ValentineAudioProcessor processor;
    setParameter (processor, VParameter::makeupGain, outputGainDecibels);
    setParameter (processor, VParameter::dryWet, 100.0f);
    prepareProcessor (processor);

    auto signal = makeConstantSignal (inputLevel, 0.01);
    processInBlocks (processor, signal);

    const auto lastSample = getLastSample (signal);

    REQUIRE (lastSample < inputLevel / 2.0f);
}
