#include "ProcessorTestHelpers.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

TEST_CASE ("Processing audio gives finite, audible output", "[processor]")
{
    constexpr auto inputLevel = 0.25f;

    auto buffer = makeConstantSignal (inputLevel, 0.01);
    const auto numSamples = buffer.getNumSamples();

    ValentineAudioProcessor processor;
    prepareProcessor (processor, testSampleRate, numSamples);

    juce::MidiBuffer midiMessages;
    processor.processBlock (buffer, midiMessages);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        for (int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
        {
            REQUIRE (std::isfinite (buffer.getSample (channel, sampleIndex)));
        }
    }

    REQUIRE (buffer.getMagnitude (0, numSamples) > 0.0f);
}
