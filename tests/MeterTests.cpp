#include "AllocationCounter.h"
#include "ProcessorTestHelpers.h"

#include "tote_bag/dsp/MeterSource.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <atomic>
#include <thread>

using Catch::Matchers::WithinAbs;
using tote_bag::GainReductionMeterSource;
using tote_bag::LevelMeterSource;

TEST_CASE ("A level source keeps the highest peak and the power since the last reading",
           "[meters]")
{
    LevelMeterSource source;
    source.measure (makeConstantSignal (0.8f, 0.01));
    source.measure (makeConstantSignal (0.2f, 0.01));

    const auto reading = source.takeReading (0);

    REQUIRE (reading.has_value());
    REQUIRE_THAT (reading->peak, WithinAbs (0.8, 1.0e-6));
    REQUIRE_THAT (reading->meanSquare, WithinAbs ((0.64 + 0.04) / 2.0, 1.0e-4));
    REQUIRE_FALSE (source.takeReading (0).has_value());
}

TEST_CASE ("The gain reduction source keeps the smallest gain since the last reading",
           "[meters]")
{
    GainReductionMeterSource source;
    source.measure (0.25f);
    source.measure (0.9f);

    REQUIRE_THAT (source.takeSmallestGain().value(), WithinAbs (0.25, 1.0e-6));
    REQUIRE_FALSE (source.takeSmallestGain().has_value());
}

TEST_CASE ("One sample beyond full scale clips on any channel", "[meters]")
{
    const auto channel = GENERATE (0, 1);
    const auto over = GENERATE (1.01f, -1.01f);
    CAPTURE (channel, over);

    LevelMeterSource source;
    auto signal = makeConstantSignal (1.0f, 0.01);
    source.measure (signal);
    REQUIRE_FALSE (source.isClipped());

    // The average stays far below full scale, so only the one sample can count.
    signal = makeConstantSignal (0.1f, 0.01);
    signal.setSample (channel, signal.getNumSamples() / 2, over);
    source.measure (signal);
    REQUIRE (source.isClipped());
}

TEST_CASE ("Clipping lasts until it is cleared", "[meters]")
{
    LevelMeterSource source;
    source.measure (makeConstantSignal (1.5f, 0.01));

    const auto quietSignal = makeConstantSignal (0.1f, 0.01);
    source.measure (quietSignal);
    source.measureSilence (quietSignal.getNumSamples());
    REQUIRE (source.isClipped());

    source.clearClipped();
    REQUIRE_FALSE (source.isClipped());
}

#if JUCE_MAC
TEST_CASE ("Measuring and reading levels allocates no memory", "[meters]")
{
    const auto signal = makeConstantSignal (0.5f, 0.01);
    LevelMeterSource levelSource;
    GainReductionMeterSource gainReductionSource;
    const ScopedAllocationCounter counter;

    levelSource.measure (signal);
    levelSource.measureSilence (signal.getNumSamples());
    levelSource.takeReading (0);
    gainReductionSource.measure (0.5f);
    gainReductionSource.takeSmallestGain();

    // REQUIRE allocates memory of its own.
    const auto numAllocations = counter.getNumAllocations();
    REQUIRE (numAllocations == 0);
}
#endif

TEST_CASE ("No level is lost when it is read during measuring", "[meters]")
{
    constexpr auto numRounds = 2000000;
    constexpr auto loudLevel = 0.9f;
    constexpr auto deepGain = 0.1f;
    constexpr auto secondsPerSample = 1.0 / testSampleRate;

    const auto loud = makeConstantSignal (loudLevel, secondsPerSample);
    const auto quiet = makeConstantSignal (0.1f, secondsPerSample);

    LevelMeterSource levelSource;
    GainReductionMeterSource gainReductionSource;
    std::atomic<int> numRoundsStarted {0};
    std::atomic<int> numRoundsMeasured {0};

    std::thread audioThread ([&] {
        for (int round = 1; round <= numRounds; ++round)
        {
            while (numRoundsStarted < round)
            {
                std::this_thread::yield();
            }

            // The quiet measurement gives the reader something to take, so that it is
            // often in the middle of that when the loud one arrives.
            levelSource.measure (quiet);
            levelSource.measure (loud);
            gainReductionSource.measure (1.0f);
            gainReductionSource.measure (deepGain);
            numRoundsMeasured = round;
        }
    });

    auto numLostPeaks = 0;
    auto numLostReductions = 0;

    for (int round = 1; round <= numRounds; ++round)
    {
        auto highestPeak = 0.0f;
        auto smallestGain = 1.0f;
        const auto read = [&] {
            if (const auto reading = levelSource.takeReading (0))
            {
                highestPeak = std::max (highestPeak, reading->peak);
            }
            const auto gain = gainReductionSource.takeSmallestGain();
            smallestGain = std::min (smallestGain, gain.value_or (1.0f));
        };

        numRoundsStarted = round;
        while (numRoundsMeasured < round)
        {
            read();
        }
        read();

        numLostPeaks += highestPeak < loudLevel ? 1 : 0;
        numLostReductions += smallestGain > deepGain ? 1 : 0;
    }
    audioThread.join();

    REQUIRE (numLostPeaks == 0);
    REQUIRE (numLostReductions == 0);
}
