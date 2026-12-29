// 2026 Tote Bag Labs

#include "ProcessorTestHelpers.h"
#include "SoundComparison.h"
#include "tote_bag/dsp/FractionalDelay.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

namespace
{
constexpr auto maximumBlockLength = 1000;
} // namespace

TEST_CASE ("The fractional delay sounds like the one of JUCE", "[delay]")
{
    using JuceDelay =
        juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd>;

    constexpr auto maximumDelay = 8;
    constexpr auto rampSeconds = 0.05;

    const auto initialDelay = GENERATE (0.0f, 0.25f, 1.5f, 2.0f, 7.75f);
    const auto finalDelay = GENERATE (1.5f, 2.0f);
    const auto blockLength = GENERATE (1, 100, maximumBlockLength);
    CAPTURE (initialDelay, finalDelay, blockLength);

    const auto makeMovingDelay = [&] {
        tote_bag::FractionalDelay::SmoothedDelay delay;
        delay.reset (testSampleRate, rampSeconds);
        delay.setCurrentAndTargetValue (initialDelay);
        return delay;
    };

    JuceDelay expectedDelay (maximumDelay);
    expectedDelay.prepare ({testSampleRate, maximumBlockLength, 1});
    auto expectedDelayTime = makeMovingDelay();
    auto expected = makeSineSignal (5000.0, 1.0f, 0.1);
    for (int index = 0; index < expected.getNumSamples(); ++index)
    {
        if (index == blockLength)
        {
            expectedDelayTime.setTargetValue (finalDelay);
        }

        expectedDelay.pushSample (0, expected.getSample (0, index));
        const auto sample = expectedDelay.popSample (0, expectedDelayTime.getNextValue());
        expected.setSample (0, index, sample);
    }

    tote_bag::FractionalDelay fractionalDelay;
    fractionalDelay.prepare (maximumDelay, maximumBlockLength);
    auto delayTime = makeMovingDelay();
    auto output = makeSineSignal (5000.0, 1.0f, 0.1);
    forEachBlock (output, blockLength, [&] (auto& block) {
        fractionalDelay.process (block.getWritePointer (0),
                                 block.getNumSamples(),
                                 delayTime);
        delayTime.setTargetValue (finalDelay);
    });

    REQUIRE (largestDifference (output, expected) < largestInaudibleDifference);
}
