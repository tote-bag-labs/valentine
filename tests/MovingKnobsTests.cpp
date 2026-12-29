// 2026 Tote Bag Labs

#include "ProcessorTestHelpers.h"
#include "SoundComparison.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

namespace
{
constexpr auto maximumSamplesPerBlock = 4096;
constexpr auto numMoves = 10;

void moveKnob (ValentineAudioProcessor& processor, VParameter knob, juce::Random& random)
{
    auto& parameter = findParameter (processor, knob);
    parameter.setValueNotifyingHost (random.nextFloat());
}
} // namespace

TEST_CASE ("Moving knobs sounds the same at any block size", "[processor]")
{
    // Long enough for every knob to settle again
    constexpr auto secondsBetweenMoves = 0.2;

    const auto samplesPerBlock = GENERATE (1, 100, maximumSamplesPerBlock);
    CAPTURE (samplesPerBlock);

    ValentineAudioProcessor processor;
    ValentineAudioProcessor otherProcessor;
    prepareProcessor (processor, testSampleRate, maximumSamplesPerBlock);
    prepareProcessor (otherProcessor, testSampleRate, maximumSamplesPerBlock);

    juce::Random random (1);
    juce::Random otherRandom (1);

    // The Saturate button is missing here. When it turns the saturator on again, the first
    // sample depends on where the block ended in which the saturator went off.
    for (int move = 0; move < numMoves; ++move)
    {
        for (const auto knob : {VParameter::saturation,
                                VParameter::ratio,
                                VParameter::attack,
                                VParameter::release,
                                VParameter::dryWet})
        {
            moveKnob (processor, knob, random);
            moveKnob (otherProcessor, knob, otherRandom);
        }

        auto output = makeSineSignal (1000.0, 0.5f, secondsBetweenMoves);
        auto otherOutput = output;
        processInBlocks (processor, output, samplesPerBlock);
        processInBlocks (otherProcessor, otherOutput, testSamplesPerBlock);

        REQUIRE (largestDifference (output, otherOutput) < largestInaudibleDifference);
    }
}
