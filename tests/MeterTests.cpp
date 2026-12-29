#include "AllocationCounter.h"
#include "MeterTestHelpers.h"

#include "tote_bag/dsp/MeterSource.h"
#include "tote_bag/juce_gui/components/meters/GainReductionBallistics.h"
#include "tote_bag/juce_gui/components/meters/LevelBallistics.h"
#include "tote_bag/juce_gui/components/meters/MeterScale.h"
#include "tote_bag/juce_gui/lookandfeel/LookAndFeelConstants.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <atomic>
#include <limits>
#include <thread>

using Catch::Matchers::WithinAbs;
using tote_bag::GainReductionBallistics;
using tote_bag::GainReductionMeterSource;
using tote_bag::LevelBallistics;
using tote_bag::LevelMeterSource;

static LevelBallistics::Levels advanceBallistics (LevelBallistics& ballistics,
                                                  LevelMeterSource& source,
                                                  double seconds)
{
    LevelBallistics::Levels levels {};

    for (auto elapsed = 0.0; elapsed < seconds; elapsed += testRefreshSeconds)
    {
        levels = ballistics.advance (source.takeReading (0),
                                     static_cast<float> (testRefreshSeconds));
    }

    return levels;
}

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

TEST_CASE ("Levels rise to the signal and fall at their own speeds", "[meters]")
{
    LevelMeterSource source;
    LevelBallistics ballistics;

    source.measure (makeConstantSignal (1.0f, 0.5));
    // After 33 ms, an average over 125 ms has reached a quarter of the power.
    const auto rising = advanceBallistics (ballistics, source, 1.5 * testRefreshSeconds);
    REQUIRE_THAT (rising.average, WithinAbs (-6.3, 0.5));

    const auto loud = advanceBallistics (ballistics, source, 0.25);
    REQUIRE_THAT (loud.average, WithinAbs (0.0, 1.0));
    REQUIRE_THAT (loud.peak, WithinAbs (0.0, 0.1));
    REQUIRE_THAT (loud.mark, WithinAbs (0.0, 0.1));

    source.measureSilence (testSamplesPerBlock);
    const auto afterHalfASecond = advanceBallistics (ballistics, source, 0.5);
    REQUIRE_THAT (afterHalfASecond.peak, WithinAbs (-17.0, 1.0));
    REQUIRE_THAT (afterHalfASecond.average, WithinAbs (-18.0, 1.0));
    REQUIRE_THAT (afterHalfASecond.mark, WithinAbs (0.0, 0.1));

    source.measureSilence (testSamplesPerBlock);
    const auto afterOneAndAHalfSeconds = advanceBallistics (ballistics, source, 1.0);
    REQUIRE_THAT (afterOneAndAHalfSeconds.mark, WithinAbs (-20.0, 1.5));
}

TEST_CASE ("A level beyond the scale does not hold the bars up", "[meters]")
{
    const auto level = GENERATE (100.0f,
                                 std::numeric_limits<float>::infinity(),
                                 std::numeric_limits<float>::quiet_NaN());
    CAPTURE (level);

    LevelMeterSource source;
    LevelBallistics ballistics;
    source.measure (makeConstantSignal (level, 0.01));
    advanceBallistics (ballistics, source, 0.25);

    source.measureSilence (testSamplesPerBlock);
    const auto afterOneSecond = advanceBallistics (ballistics, source, 1.0);
    REQUIRE (afterOneSecond.average < -20.0f);
    REQUIRE (afterOneSecond.peak < -20.0f);
}

TEST_CASE ("Bars move the same way at any block size", "[meters]")
{
    constexpr auto seconds = 2.0;
    constexpr auto largestDifferenceInDecibels = 0.5f;
    const auto samplesPerBlock = GENERATE (16, 512, 2048, 8192, 16384);
    CAPTURE (samplesPerBlock);

    auto signal = makeSineSignal (1000.0, 0.5f, seconds);

    const auto play = [&] (int blockLength) {
        LevelMeterSource source;
        LevelBallistics ballistics;
        std::vector<LevelBallistics::Levels> frames;
        auto position = 0;

        for (auto time = 0.0; time < seconds; time += testRefreshSeconds)
        {
            while (position + blockLength <= signal.getNumSamples()
                   && position + blockLength <= time * testSampleRate)
            {
                juce::AudioBuffer<float> block (signal.getArrayOfWritePointers(),
                                                signal.getNumChannels(),
                                                position,
                                                blockLength);
                source.measure (block);
                position += blockLength;
            }

            frames.push_back (
                ballistics.advance (source.takeReading (0),
                                    static_cast<float> (testRefreshSeconds)));
        }

        return frames;
    };

    const auto expected = play (testSamplesPerBlock);
    const auto actual = play (samplesPerBlock);

    for (auto index = expected.size() / 2; index < expected.size(); ++index)
    {
        CAPTURE (index);
        REQUIRE_THAT (actual[index].peak,
                      WithinAbs (expected[index].peak, largestDifferenceInDecibels));
        REQUIRE_THAT (actual[index].average,
                      WithinAbs (expected[index].average, largestDifferenceInDecibels));
    }
}

TEST_CASE ("A reduction recovers at 60 dB per second and its mark later", "[meters]")
{
    GainReductionBallistics ballistics;
    const auto gain = juce::Decibels::decibelsToGain (-12.0f);
    const auto deepest = ballistics.advance (gain, 0.0f);
    REQUIRE_THAT (deepest.current, WithinAbs (12.0, 0.01));
    REQUIRE_THAT (deepest.mark, WithinAbs (12.0, 0.01));

    const auto recovering =
        ballistics.advance (GainReductionMeterSource::kNoReduction, 0.1f);
    REQUIRE_THAT (recovering.current, WithinAbs (6.0, 0.01));
    REQUIRE_THAT (recovering.mark, WithinAbs (12.0, 0.01));
}

TEST_CASE ("The level scale gives loud levels more room", "[meters]")
{
    // One point inside the first and one inside the last section show where it ends.
    const auto [decibels, proportion] = GENERATE (table<float, double> ({
        {-60.0f, 0.0},
        {-54.0f, 0.035},
        {-48.0f, 0.07},
        {-36.0f, 0.18},
        {-24.0f, 0.36},
        {-18.0f, 0.48},
        {-12.0f, 0.62},
        {-6.0f, 0.77},
        {-3.0f, 0.85},
        {0.0f, 0.925},
        {3.0f, 0.9625},
        {6.0f, 1.0},
    }));

    REQUIRE_THAT (tote_bag::kLevelScale.getProportion (decibels),
                  WithinAbs (proportion, 1.0e-4));
}

TEST_CASE ("The gain reduction scale gives small reductions more room", "[meters]")
{
    // One point inside the first and one inside the last section show where it ends.
    const auto [decibels, proportion] = GENERATE (table<float, double> ({
        {0.0f, 0.0},
        {1.5f, 0.09},
        {3.0f, 0.18},
        {6.0f, 0.34},
        {12.0f, 0.58},
        {20.0f, 0.8},
        {25.0f, 0.9},
        {30.0f, 1.0},
    }));

    REQUIRE_THAT (tote_bag::kGainReductionScale.getProportion (decibels),
                  WithinAbs (proportion, 1.0e-4));
}

TEST_CASE_METHOD (LevelMeterFixture,
                  "The level bar shows the average, the peak and its mark at any size",
                  "[meters]")
{
    const auto scaleFactor = GENERATE (1, 2);
    CAPTURE (scaleFactor);
    setScaleFactor (scaleFactor);

    // The peak of this sine is at -6 dB and its average at -9 dB.
    const auto track = tote_bag::colours::valentinePinkDark;
    const auto peakFill =
        track.overlaidWith (juce::Colours::floralwhite.withAlpha (0.5f));
    source.measure (makeSineSignal (1000.0, 0.5f, 0.1));
    refresh (meter, 0.35);

    REQUIRE (isSimilar (getBarColour (-12.0f), juce::Colours::floralwhite));
    REQUIRE (isSimilar (getBarColour (-7.5f), peakFill));
    REQUIRE (isSimilar (getBarColour (-6.0f), tote_bag::colours::plainBlack));
    REQUIRE (isSimilar (getBarColour (-4.5f), track));
}

TEST_CASE_METHOD (LevelMeterFixture,
                  "The part of the level bar above full scale is red",
                  "[meters]")
{
    // This is 3.5 dB above full scale.
    source.measure (makeConstantSignal (1.5f, 0.1));
    refresh (meter, 0.3);

    REQUIRE (isSimilar (getBarColour (-1.0f), juce::Colours::floralwhite));
    REQUIRE (isSimilar (getBarColour (2.0f), tote_bag::colours::racecarRed));
    REQUIRE (isSimilar (getBarColour (5.0f), tote_bag::colours::valentinePinkDark));
}

TEST_CASE_METHOD (LevelMeterFixture, "Each channel has a bar of its own", "[meters]")
{
    // The left channel is at -1 dB and the right one at -20 dB.
    auto signal = makeConstantSignal (0.9f, 0.1);
    signal.applyGain (1, 0, signal.getNumSamples(), 0.1f / 0.9f);
    source.measure (signal);
    refresh (meter, 0.35);

    constexpr auto left = 0;
    constexpr auto right = 1;
    REQUIRE (isSimilar (getBarColour (-12.0f, left), juce::Colours::floralwhite));
    REQUIRE (isSimilar (getBarColour (-24.0f, right), juce::Colours::floralwhite));
    REQUIRE (
        isSimilar (getBarColour (-12.0f, right), tote_bag::colours::valentinePinkDark));
}

TEST_CASE_METHOD (GainReductionMeterFixture,
                  "The gain reduction bar shows the reduction and its mark at any size",
                  "[meters]")
{
    const auto scaleFactor = GENERATE (1, 2);
    CAPTURE (scaleFactor);
    setScaleFactor (scaleFactor);

    source.measure (juce::Decibels::decibelsToGain (-12.0f));
    refresh (meter);
    REQUIRE (isSimilar (getBarColour (10.0f), tote_bag::colours::sliderGrey));
    REQUIRE (isSimilar (getBarColour (14.0f), tote_bag::colours::valentinePinkDark));

    source.measure (1.0f);
    // At 60 dB per second, half of the reduction is left.
    refresh (meter, 0.1);
    REQUIRE (isSimilar (getBarColour (4.0f), tote_bag::colours::sliderGrey));
    REQUIRE (isSimilar (getBarColour (8.0f), tote_bag::colours::valentinePinkDark));
    REQUIRE (isSimilar (getBarColour (12.0f), tote_bag::colours::plainBlack));
}

TEST_CASE_METHOD (LevelMeterFixture,
                  "CLIP stays red until the meter is clicked",
                  "[meters]")
{
    source.measure (makeConstantSignal (1.01f, 0.01));
    refresh (meter, 10.0);
    REQUIRE (countPixels (meter, tote_bag::colours::racecarRed)
             > numPixelsOfRedIndicator);

    click (meter);
    refresh (meter);
    REQUIRE (countPixels (meter, tote_bag::colours::racecarRed) == 0);
}

TEST_CASE_METHOD (LevelMeterFixture,
                  "CLIP repaints when it turns red and when it is cleared",
                  "[meters]")
{
    constexpr auto barsAndClip = 2;
    const auto numRepaints = countRepaints (meter);
    source.measure (makeConstantSignal (1.5f, 0.1));
    refresh (meter);
    REQUIRE (*numRepaints == barsAndClip);

    // The bars come to rest, so only CLIP is left to change.
    refresh (meter, 10.0);
    *numRepaints = 0;
    click (meter);
    refresh (meter);
    REQUIRE (*numRepaints == 1);
}

TEST_CASE_METHOD (LevelMeterFixture,
                  "The level meter repaints only while something changes",
                  "[meters]")
{
    const auto numRepaints = countRepaints (meter);
    refresh (meter, 1.0);
    REQUIRE (*numRepaints == 0);

    source.measure (makeConstantSignal (0.5f, 0.1));
    refresh (meter);
    REQUIRE (*numRepaints == 1);

    refresh (meter, 5.0);
    *numRepaints = 0;
    refresh (meter, 1.0);
    REQUIRE (*numRepaints == 0);
}

TEST_CASE_METHOD (GainReductionMeterFixture,
                  "The gain reduction meter repaints only while something changes",
                  "[meters]")
{
    const auto numRepaints = countRepaints (meter);
    refresh (meter, 1.0);
    REQUIRE (*numRepaints == 0);

    source.measure (0.5f);
    refresh (meter);
    REQUIRE (*numRepaints == 1);

    refresh (meter, 5.0);
    *numRepaints = 0;
    refresh (meter, 1.0);
    REQUIRE (*numRepaints == 0);
}
