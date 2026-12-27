#include "ProcessorTestHelpers.h"
#include "tote_bag/dsp/Saturation.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

TEST_CASE ("The first sample after a saturator reset does not spike",
           "[saturation][!shouldfail]")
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
