// 2026 Tote Bag Labs

#include "ProcessorTestHelpers.h"
#include "SoundComparison.h"
#include "tote_bag/dsp/Saturation.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>

namespace
{
constexpr auto asymmetry = 0.6f;

/** Rises from silence to 12 dB over full scale, with a stretch of a constant level. */
juce::AudioBuffer<float> makeRisingSignal()
{
    constexpr auto highestLevel = 4.0f;
    auto signal = makeSineSignal (1000.0, highestLevel, 0.1);
    const auto numSamples = signal.getNumSamples();

    signal.applyGainRamp (0, numSamples, 0.0f, 1.0f);
    for (int channel = 0; channel < signal.getNumChannels(); ++channel)
    {
        auto* constantStretch = signal.getWritePointer (channel, numSamples / 2);
        juce::FloatVectorOperations::fill (constantStretch, 0.5f, numSamples / 8);
    }

    return signal;
}

void saturateInBlocks (Saturation& saturator,
                       juce::AudioBuffer<float>& signal,
                       int samplesPerBlock)
{
    forEachBlock (signal, samplesPerBlock, [&] (auto& buffer) {
        juce::dsp::AudioBlock<float> block (buffer);
        saturator.processBlock (block);
    });
}

float getAsymmetricGain (double input, float saturation, float curveAsymmetry)
{
    if (input >= 0.0)
    {
        return saturation * (1.0f + 4.0f * curveAsymmetry);
    }

    return saturation;
}

/** The mean of the asymmetric, level-compensated asinh between two inputs. */
double getMeanOfCurve (double previousInput, double input, float saturation)
{
    // The curve divides by the difference of its inputs, unless it is as small as this.
    constexpr auto smallestUsableDifference = 1.0e-6;

    const auto getAntiderivative = [saturation] (double value) {
        const double gain = getAsymmetricGain (value, saturation, asymmetry);
        const auto scaled = value * gain;
        const auto integral =
            scaled * std::asinh (scaled) - std::sqrt (scaled * scaled + 1.0) + 1.0;
        return integral / (gain * std::asinh (gain));
    };

    if (std::abs (input - previousInput) < smallestUsableDifference)
    {
        const auto middle = (input + previousInput) / 2.0;
        const double gain = getAsymmetricGain (middle, saturation, asymmetry);
        return std::asinh (middle * gain) / std::asinh (gain);
    }

    return (getAntiderivative (input) - getAntiderivative (previousInput))
           / (input - previousInput);
}

} // namespace

TEST_CASE ("The saturator follows its curve whether or not Saturate moves",
           "[saturation]")
{
    constexpr auto rampSeconds = 0.005f;
    constexpr auto lowSaturation = 0.5f;
    constexpr auto highSaturation = 10.0f;

    const auto isRising = GENERATE (true, false);
    const auto samplesPerBlock = GENERATE (1, 100, 1000);
    CAPTURE (isRising, samplesPerBlock);

    const auto initialSaturation = isRising ? lowSaturation : highSaturation;
    const auto finalSaturation = isRising ? highSaturation : lowSaturation;

    Saturation saturator (Saturation::Type::inverseHyperbolicSineInterp, asymmetry);
    saturator.setParams (initialSaturation);
    saturator.reset (testSampleRate);

    juce::SmoothedValue<float> saturation (initialSaturation);
    saturation.reset (testSampleRate, rampSeconds);

    auto previousSample = 0.0f;
    for (const auto target : {initialSaturation, finalSaturation, initialSaturation})
    {
        saturator.setParams (target);
        saturation.setTargetValue (target);

        auto output = makeRisingSignal();
        auto expected = output;
        for (int index = 0; index < expected.getNumSamples(); ++index)
        {
            const auto sample = expected.getSample (0, index);
            const auto mean =
                getMeanOfCurve (previousSample, sample, saturation.getNextValue());
            expected.setSample (0, index, static_cast<float> (mean));
            previousSample = sample;
        }
        expected.copyFrom (1, 0, expected, 0, 0, expected.getNumSamples());

        saturateInBlocks (saturator, output, samplesPerBlock);

        REQUIRE (largestDifference (output, expected) < largestInaudibleDifference);
    }
}
