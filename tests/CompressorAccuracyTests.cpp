// 2026 Tote Bag Labs

#include "CompressorTestHelpers.h"
#include "SoundComparison.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>

namespace
{
constexpr CompressorCurve hardCurve {1000.0f, 0.0f, -10.0f};
constexpr auto curveRampSeconds = 0.05;

/** One sample at a time, as the formulas of a compressor are written in textbooks. */
class PlainCompressor
{
public:
    explicit PlainCompressor (const CompressorCurve& curve)
    {
        prepareEnvelopeDetector (envelopeDetector);

        for (auto* value : {&inverseRatio, &knee, &threshold})
        {
            value->reset (testSampleRate, curveRampSeconds);
        }
        inverseRatio.setCurrentAndTargetValue (1.0f / curve.ratio);
        knee.setCurrentAndTargetValue (curve.knee);
        threshold.setCurrentAndTargetValue (curve.threshold);
    }

    void moveTo (const CompressorCurve& curve)
    {
        inverseRatio.setTargetValue (1.0f / curve.ratio);
        knee.setTargetValue (curve.knee);
        threshold.setTargetValue (curve.threshold);
    }

    float getGain (float sample)
    {
        const auto decibels = juce::Decibels::gainToDecibels (std::abs (sample));
        const auto level = envelopeDetector.processSampleDecoupledBranched (decibels);

        const auto overshoot = level - threshold.getNextValue();
        const double kneeWidth = std::max (0.0f, knee.getNextValue());
        const auto slope = inverseRatio.getNextValue() - 1.0;

        auto gain = 0.0;
        if (2.0 * overshoot > kneeWidth)
        {
            gain = slope * overshoot;
        }
        else if (2.0 * overshoot > -kneeWidth)
        {
            gain =
                slope * std::pow (overshoot + kneeWidth / 2.0, 2.0) / (2.0 * kneeWidth);
        }

        return static_cast<float> (juce::Decibels::decibelsToGain (gain));
    }

private:
    using RampedValue = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

    EnvelopeDetector envelopeDetector {false};
    RampedValue inverseRatio;
    RampedValue knee;
    RampedValue threshold;
};
} // namespace

TEST_CASE ("The compressor follows its curve while it moves and after", "[compressor]")
{
    const auto initialCurve = GENERATE (softCurve, hardCurve);
    const auto finalCurve = GENERATE (softCurve, hardCurve);
    const auto samplesPerBlock = GENERATE (1, 100, 1000);
    CAPTURE (initialCurve.ratio, finalCurve.ratio, samplesPerBlock);

    Compressor compressor (false);
    prepareCompressor (compressor, initialCurve, samplesPerBlock);
    PlainCompressor plainCompressor (initialCurve);

    // Swells from silence to full scale and back, twice
    auto output = makeSineSignal (100.0, 1.0f, 0.4);
    const auto swell = makeSineSignal (2.5, 1.0f, 0.4);
    for (int channel = 0; channel < output.getNumChannels(); ++channel)
    {
        juce::FloatVectorOperations::multiply (output.getWritePointer (channel),
                                               swell.getReadPointer (channel),
                                               output.getNumSamples());
    }

    auto expected = output;
    for (int index = 0; index < expected.getNumSamples(); ++index)
    {
        if (index == samplesPerBlock)
        {
            plainCompressor.moveTo (finalCurve);
        }

        const auto gain = plainCompressor.getGain (expected.getSample (0, index));
        for (int channel = 0; channel < expected.getNumChannels(); ++channel)
        {
            expected.applyGain (channel, index, 1, gain);
        }
    }

    forEachBlock (output, samplesPerBlock, [&] (auto& buffer) {
        juce::dsp::AudioBlock<float> block (buffer);
        compressor.process (block);
        setCurve (compressor, finalCurve);
    });

    REQUIRE (largestDifference (output, expected) < largestInaudibleDifference);
}
