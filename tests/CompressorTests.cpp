#include "ProcessorTestHelpers.h"
#include "tote_bag/dsp/Compressor.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

TEST_CASE ("The compressor works without a meter", "[compressor]")
{
    constexpr auto inputLevel = 0.5f;

    Compressor compressor (false);
    compressor.setAttack (1.3f);
    compressor.setRelease (350.0f);
    compressor.setRatio (4.0f);
    compressor.setKnee (6.0f);
    compressor.setThreshold (-18.0f);
    compressor.setSampleRate (testSampleRate);
    compressor.setMaximumSamplesPerBlock (testSamplesPerBlock);
    compressor.reset();

    juce::AudioBuffer<float> buffer (2, testSamplesPerBlock);
    juce::dsp::AudioBlock<float> block (buffer);

    // The attack takes longer than one block.
    constexpr auto numBlocks = 10;
    for (int blockIndex = 0; blockIndex < numBlocks; ++blockIndex)
    {
        block.fill (inputLevel);
        compressor.process (block);
    }

    const auto output = buffer.getSample (0, testSamplesPerBlock - 1);
    REQUIRE (std::isfinite (output));
    REQUIRE (output < 0.5f * inputLevel);
}
