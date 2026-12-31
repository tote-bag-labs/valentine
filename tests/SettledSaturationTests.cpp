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

/** The level by which a tanh divides, so that a gain leaves loud signals as loud as they
    were. */
double getLoudestTanh (double gain)
{
    constexpr auto highestGainWithoutClipping = 1.02;
    if (gain <= highestGainWithoutClipping)
    {
        return gain;
    }

    return std::tanh (gain);
}

struct AveragedShape
{
    Saturation::Type type;
    double (*getValue) (double input);
    double (*getAntiderivative) (double input);
    double (*getLoudestOutput) (double gain);
};

const AveragedShape averagedAsinh {Saturation::Type::inverseHyperbolicSineInterp,
                                   [] (double input) { return std::asinh (input); },
                                   [] (double input) {
                                       return input * std::asinh (input)
                                              - std::sqrt (input * input + 1.0) + 1.0;
                                   },
                                   [] (double gain) { return std::asinh (gain); }};

const AveragedShape averagedTanh {
    Saturation::Type::interpolatedHyperbolicTangent,
    [] (double input) { return std::tanh (input); },
    [] (double input) { return std::log (std::cosh (input)); },
    getLoudestTanh};

/** The mean of the asymmetric, level-compensated curve between two inputs. */
double getMeanOfCurve (const AveragedShape& shape,
                       double previousInput,
                       double input,
                       float saturation)
{
    // The curve divides by the difference of its inputs, unless it is as small as this.
    constexpr auto smallestUsableDifference = 1.0e-6;

    const auto getAntiderivative = [&shape, saturation] (double value) {
        const double gain = getAsymmetricGain (value, saturation, asymmetry);
        return shape.getAntiderivative (value * gain)
               / (gain * shape.getLoudestOutput (gain));
    };

    if (std::abs (input - previousInput) < smallestUsableDifference)
    {
        const auto middle = (input + previousInput) / 2.0;
        const double gain = getAsymmetricGain (middle, saturation, asymmetry);
        return shape.getValue (middle * gain) / shape.getLoudestOutput (gain);
    }

    return (getAntiderivative (input) - getAntiderivative (previousInput))
           / (input - previousInput);
}
} // namespace

TEST_CASE ("The saturator follows its curve whether or not Saturate moves",
           "[saturation][!shouldfail]")
{
    constexpr auto rampSeconds = 0.005f;
    constexpr auto lowSaturation = 0.5f;
    constexpr auto highSaturation = 10.0f;

    const auto shape = GENERATE (averagedAsinh, averagedTanh);
    const auto isRising = GENERATE (true, false);
    const auto samplesPerBlock = GENERATE (1, 100, 1000);
    CAPTURE (shape.type, isRising, samplesPerBlock);

    const auto initialSaturation = isRising ? lowSaturation : highSaturation;
    const auto finalSaturation = isRising ? highSaturation : lowSaturation;

    Saturation saturator (shape.type, asymmetry);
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
                getMeanOfCurve (shape, previousSample, sample, saturation.getNextValue());
            expected.setSample (0, index, static_cast<float> (mean));
            previousSample = sample;
        }
        expected.copyFrom (1, 0, expected, 0, 0, expected.getNumSamples());

        saturateInBlocks (saturator, output, samplesPerBlock);

        REQUIRE (largestDifference (output, expected) < largestInaudibleDifference);
    }
}

TEST_CASE ("A settled clipper outputs its curve", "[saturation]")
{
    const auto saturation = GENERATE (0.5f, 10.0f);
    const auto clipperAsymmetry = GENERATE (0.0f, asymmetry);
    const auto samplesPerBlock = GENERATE (1, 100, 1000);
    CAPTURE (saturation, clipperAsymmetry, samplesPerBlock);

    Saturation clipper (Saturation::Type::hyperbolicTangent, clipperAsymmetry);
    clipper.setParams (saturation);
    clipper.reset (testSampleRate);

    const auto getExpectedOutput = [&] (float sample) {
        const auto gain = getAsymmetricGain (sample, saturation, clipperAsymmetry);
        return static_cast<float> (std::tanh (sample * gain) / getLoudestTanh (gain));
    };

    const auto input = makeRisingSignal();
    auto expected = input;
    for (int channel = 0; channel < input.getNumChannels(); ++channel)
    {
        for (int index = 0; index < input.getNumSamples(); ++index)
        {
            const auto sample = input.getSample (channel, index);
            expected.setSample (channel, index, getExpectedOutput (sample));
        }
    }

    auto output = input;
    saturateInBlocks (clipper, output, samplesPerBlock);

    REQUIRE (largestDifference (output, expected) < largestInaudibleDifference);
}
