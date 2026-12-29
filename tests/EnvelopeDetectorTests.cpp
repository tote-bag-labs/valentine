#include "CompressorTestHelpers.h"
#include "SoundComparison.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE ("The envelope starts below a quiet signal after a reset", "[envelope]")
{
    constexpr auto inputDecibels = -20.0;

    EnvelopeDetector envelopeDetector (false);
    prepareEnvelopeDetector (envelopeDetector);

    REQUIRE (envelopeDetector.processSampleDecoupledBranched (inputDecibels)
             <= inputDecibels);
}

TEST_CASE ("The envelope of a block matches the envelopes of its samples", "[envelope]")
{
    constexpr auto largestAcceptedDifference = 1.0e-4f;

    EnvelopeDetector blockDetector (false);
    EnvelopeDetector sampleDetector (false);
    prepareEnvelopeDetector (blockDetector);
    prepareEnvelopeDetector (sampleDetector);

    // Levels in decibels that rise and fall between -100 and 0
    auto output = makeSineSignal (20.0, 50.0f, 0.2);
    for (int index = 0; index < output.getNumSamples(); ++index)
    {
        output.setSample (0, index, output.getSample (0, index) - 50.0f);
    }

    auto expected = output;
    for (int index = 0; index < expected.getNumSamples(); ++index)
    {
        const auto level = expected.getSample (0, index);
        const auto envelope = sampleDetector.processSampleDecoupledBranched (level);
        expected.setSample (0, index, static_cast<float> (envelope));
    }

    forEachBlock (output, testSamplesPerBlock, [&] (auto& block) {
        blockDetector.processBlockDecoupledBranched (
            block.getWritePointer (0),
            static_cast<size_t> (block.getNumSamples()));
    });

    REQUIRE (largestDifference (output, expected) < largestAcceptedDifference);
}
