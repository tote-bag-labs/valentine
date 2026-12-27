#include "ProcessorTestHelpers.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE ("Playback starts at the set Mix", "[processor][!shouldfail]")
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
