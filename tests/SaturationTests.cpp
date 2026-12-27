#include "ProcessorTestHelpers.h"
#include "tote_bag/dsp/Saturation.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

/** Returns the largest component below 20 kHz that is not a harmonic of the signal,
    relative to its fundamental. The signal must hold a whole number of periods, and its
    length must be a power of two. */
static float largestAliasInDecibels (const juce::AudioBuffer<float>& signal,
                                     int numPeriods,
                                     double sampleRate)
{
    constexpr auto highestAudibleFrequency = 20000.0;

    const auto numSamples = signal.getNumSamples();
    std::vector<float> spectrum (static_cast<size_t> (2 * numSamples));
    std::copy_n (signal.getReadPointer (0), numSamples, spectrum.begin());

    const auto transformOrder = juce::roundToInt (std::log2 (numSamples));
    const juce::dsp::FFT transform (transformOrder);
    transform.performFrequencyOnlyForwardTransform (spectrum.data());

    const auto highestAudibleBin =
        static_cast<int> (highestAudibleFrequency * numSamples / sampleRate);
    auto largestAlias = 0.0f;

    for (int bin = 1; bin <= highestAudibleBin; ++bin)
    {
        const auto isHarmonic = bin % numPeriods == 0;
        if (!isHarmonic)
        {
            largestAlias = std::max (largestAlias, spectrum[static_cast<size_t> (bin)]);
        }
    }

    const auto fundamental = spectrum[static_cast<size_t> (numPeriods)];

    return juce::Decibels::gainToDecibels (largestAlias / fundamental);
}

TEST_CASE ("Saturating a high note adds no audible aliasing", "[saturation]")
{
    constexpr auto oversampledRate = 4.0 * testSampleRate;
    constexpr auto inputLevel = 0.5f;
    constexpr auto asymmetry = 0.6f;
    constexpr auto analysisLength = 65536;
    constexpr auto numPeriods = 1707;
    constexpr auto frequency = numPeriods * oversampledRate / analysisLength;
    constexpr auto largestAcceptedAlias = -80.0f;

    Saturation saturator (Saturation::Type::inverseHyperbolicSineInterp, asymmetry);
    saturator.reset (oversampledRate);

    auto signal = makeSineSignal (frequency,
                                  inputLevel,
                                  2 * analysisLength / oversampledRate,
                                  oversampledRate);
    juce::dsp::AudioBlock<float> block (signal);
    saturator.processBlock (block);

    const juce::AudioBuffer<float> settledSignal (signal.getArrayOfWritePointers(),
                                                  signal.getNumChannels(),
                                                  analysisLength,
                                                  analysisLength);

    REQUIRE (largestAliasInDecibels (settledSignal, numPeriods, oversampledRate)
             < largestAcceptedAlias);
}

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

TEST_CASE ("A small change of saturation makes a small change of level",
           "[saturation][!shouldfail]")
{
    constexpr auto inputLevel = 0.5f;
    constexpr auto saturationStep = 0.01f;
    constexpr auto largestLevelStepInDecibels = 0.1f;
    constexpr auto smallestSaturation = 0.5f;
    constexpr auto numSteps = 950;

    const auto getSettledLevel = [] (float saturation) {
        Saturation saturator (Saturation::Type::inverseHyperbolicSineInterp);
        saturator.setParams (saturation);
        saturator.reset (testSampleRate);

        auto signal = makeConstantSignal (inputLevel, 0.001);
        juce::dsp::AudioBlock<float> block (signal);
        saturator.processBlock (block);

        return getLastSample (signal);
    };

    auto largestLevelStep = 0.0f;
    auto previousLevel = getSettledLevel (smallestSaturation);

    for (int step = 1; step <= numSteps; ++step)
    {
        const auto level = getSettledLevel (smallestSaturation + step * saturationStep);
        const auto levelStep = juce::Decibels::gainToDecibels (level / previousLevel);
        largestLevelStep = std::max (largestLevelStep, std::abs (levelStep));
        previousLevel = level;
    }

    REQUIRE (largestLevelStep < largestLevelStepInDecibels);
}

TEST_CASE ("Both channels follow the same saturation ramp", "[saturation]")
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
