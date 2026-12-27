#include "ProcessorTestHelpers.h"
#include "tote_bag/dsp/Saturation.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

TEST_CASE ("The first sample after a saturator reset does not spike", "[saturation]")
{
    constexpr auto inputLevel = 0.1f;

    Saturation saturator (Saturation::Type::inverseHyperbolicSineInterp);
    saturator.reset (testSampleRate);

    juce::AudioBuffer<float> buffer (1, 1);
    buffer.setSample (0, 0, inputLevel);
    juce::dsp::AudioBlock<float> block (buffer);

    saturator.processBlock (block);

    REQUIRE (std::abs (buffer.getSample (0, 0)) <= inputLevel);
}

TEST_CASE ("Both channels follow the same saturation ramp", "[saturation][!shouldfail]")
{
    constexpr auto inputLevel = 0.5f;
    constexpr auto initialSaturation = 1.0f;
    constexpr auto newSaturation = 10.0f;

    Saturation saturator (Saturation::Type::inverseHyperbolicSineInterp);
    saturator.setParams (initialSaturation);
    saturator.reset (testSampleRate);
    saturator.setParams (newSaturation);

    juce::AudioBuffer<float> buffer (2, testSamplesPerBlock);
    juce::dsp::AudioBlock<float> block (buffer);
    block.fill (inputLevel);

    saturator.processBlock (block);

    juce::AudioBuffer<float> leftChannel (buffer.getArrayOfWritePointers(),
                                          1,
                                          testSamplesPerBlock);
    juce::AudioBuffer<float> rightChannel (buffer.getArrayOfWritePointers() + 1,
                                           1,
                                           testSamplesPerBlock);

    REQUIRE (leftChannel == rightChannel);
}
