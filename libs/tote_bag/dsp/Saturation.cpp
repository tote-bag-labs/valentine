/*
  ==============================================================================

    Saturation.cpp
    Created: 16 Aug 2019 1:24:47pm
    Author:  José Díaz Rohena

  ==============================================================================
*/

#include "Saturation.h"
#include "tote_bag/dsp/AudioHelpers.h"
#include "tote_bag/utils/fast_math.hpp"

#include <array>

namespace
{
// Averaging a curve between two inputs divides by their difference. A difference below
// this is too small for that.
constexpr auto kSmallestUsableDiff = 1.0e-6;

bool isUnusable (double diff)
{
    return std::abs (diff) < kSmallestUsableDiff;
}

double getRootOfSquarePlusOne (double input)
{
    return std::sqrt (input * input + 1.0);
}

/** The inverse hyperbolic sine, for inputs that are not negative. */
struct AsinhShape
{
    static double getValue (double input)
    {
        return tote_bag::fast_math::log (input + getRootOfSquarePlusOne (input));
    }

    /** Is zero at zero. */
    static double getAntiderivative (double input)
    {
        return input * getValue (input) - getRootOfSquarePlusOne (input) + 1.0;
    }
};

struct TanhShape
{
    static double getValue (double input)
    {
        return std::tanh (input);
    }

    static double getAntiderivative (double input)
    {
        return std::log (tote_bag::audio_helpers::clampedCosh (input));
    }
};

/** An odd function with other gains for positive than for negative inputs. It takes inputs
    without any gain, because a gain that changes with the sign must not be applied before
    averaging. */
template <typename Shape>
class AsymmetricCurve
{
public:
    struct Half
    {
        double inputGain;
        double outputGain;
        double antiderivativeGain {outputGain / inputGain};
    };

    AsymmetricCurve (Half positiveHalf, Half negativeHalf)
        : positive (positiveHalf)
        , negative (negativeHalf)
    {
    }

    double getValue (double input) const
    {
        const auto half = getHalf (input);
        const auto scaledInput = std::abs (input) * half.inputGain;

        return std::copysign (Shape::getValue (scaledInput) * half.outputGain, input);
    }

    double getAntiderivative (double input) const
    {
        const auto half = getHalf (input);
        const auto scaledInput = std::abs (input) * half.inputGain;

        return Shape::getAntiderivative (scaledInput) * half.antiderivativeGain;
    }

private:
    Half getHalf (double input) const
    {
        return input >= 0.0 ? positive : negative;
    }

    Half positive;
    Half negative;
};

template <typename Curve>
float getAverage (const Curve& curve, double previousInput, double input)
{
    const auto diff = input - previousInput;
    if (isUnusable (diff))
    {
        return static_cast<float> (curve.getValue ((input + previousInput) / 2.0));
    }

    const auto antiderivativeDiff =
        curve.getAntiderivative (input) - curve.getAntiderivative (previousInput);
    return static_cast<float> (antiderivativeDiff / diff);
}

constexpr size_t kMaximumChunkLength = 256;

/** One value for each input of a chunk, behind one for the input before the chunk. */
using ChunkValues = std::array<double, kMaximumChunkLength + 1>;

bool hasUnusableDiff (const ChunkValues& inputs, size_t numOutputs)
{
    // Counting instead of stopping at the first lets the compiler check several at once.
    auto numUnusableDiffs = 0;
    for (size_t index = 0; index < numOutputs; ++index)
    {
        numUnusableDiffs += isUnusable (inputs[index + 1] - inputs[index]) ? 1 : 0;
    }

    return numUnusableDiffs > 0;
}

/** Averages a curve between neighboring inputs by dividing the differences of its
    antiderivative. */
void averageByDifferences (const ChunkValues& antiderivatives,
                           const ChunkValues& inputs,
                           float* outputs,
                           size_t numOutputs)
{
    for (size_t index = 0; index < numOutputs; ++index)
    {
        const auto diff = inputs[index + 1] - inputs[index];
        const auto antiderivativeDiff =
            antiderivatives[index + 1] - antiderivatives[index];

        outputs[index] = static_cast<float> (antiderivativeDiff / diff);
    }
}

/** Where neighboring inputs hardly differ, uses the curve between them as the average. */
template <typename Curve>
void replaceUnusableAverages (const Curve& curve,
                              const ChunkValues& inputs,
                              float* outputs,
                              size_t numOutputs)
{
    for (size_t index = 0; index < numOutputs; ++index)
    {
        const auto diff = inputs[index + 1] - inputs[index];
        const auto middle = (inputs[index + 1] + inputs[index]) / 2.0;
        const auto value = static_cast<float> (curve.getValue (middle));

        outputs[index] = isUnusable (diff) ? value : outputs[index];
    }
}

/** Does the same as getAverage() for each sample and the one before it. */
template <typename Curve>
void averageChunk (const Curve& curve,
                   float* samples,
                   size_t numSamples,
                   float& previousInput)
{
    ChunkValues inputs;
    inputs[0] = previousInput;
    std::copy_n (samples, numSamples, inputs.begin() + 1);
    previousInput = samples[numSamples - 1];

    ChunkValues antiderivatives;
    for (size_t index = 0; index <= numSamples; ++index)
    {
        antiderivatives[index] = curve.getAntiderivative (inputs[index]);
    }

    averageByDifferences (antiderivatives, inputs, samples, numSamples);
    if (hasUnusableDiff (inputs, numSamples))
    {
        replaceUnusableAverages (curve, inputs, samples, numSamples);
    }
}
} // namespace

Saturation::Saturation (Type sType, float asymm)
    : saturationType (sType)
    , asymmetry (asymm)
{
    // Stereo. TODO: don't use AudioBuffer. Refactor this so
    // we have state when we need it.
    xState.setSize (2, 1);
}

void Saturation::setParams (float inSaturation)
{
    smoothedSat.setTargetValue (inSaturation);
}

void Saturation::setEnabled (bool shouldBeEnabled)
{
    isEnabled = shouldBeEnabled;
    saturatedAmount.setTargetValue (isEnabled ? 1.0f : 0.0f);
}

void Saturation::reset (double sampleRate)
{
    smoothedSat.reset (sampleRate, gainRampSec);
    saturatedAmount.reset (sampleRate, gainRampSec);
    clearBuffers();
}

void Saturation::clearBuffers()
{
    xState.clear();
}

inline float Saturation::calcGain (float inputSample, float sat)
{
    return ((inputSample >= 0.0f && asymmetry > 0.0f)
            || (inputSample < 0.0f && asymmetry < 0.0f))
               ? sat * (1.0f + 4.0f * std::abs (asymmetry))
               : sat;
}

//===============================================================================
template <typename Shape, typename SaturationType>
auto Saturation::getCurve (float sat)
{
    using Curve = AsymmetricCurve<Shape>;

    const auto getHalf = [this, sat] (float inputSample) {
        const double gain = calcGain (inputSample, sat);
        return typename Curve::Half {gain, compensationGain<SaturationType> (gain)};
    };

    return Curve (getHalf (1.0f), getHalf (-1.0f));
}

template <typename Curve>
float Saturation::averageFromPreviousInput (const Curve& curve, float x, size_t channel)
{
    const auto previousInput = xState.getSample (static_cast<int> (channel), 0);
    xState.setSample (static_cast<int> (channel), 0, x);

    return getAverage (curve, previousInput, x);
}

inline float Saturation::inverseHyperbolicSineInterp (float x, size_t channel, float sat)
{
    const auto curve = getCurve<AsinhShape, inverseHyperbolicSineTag> (sat);

    return averageFromPreviousInput (curve, x, channel);
}

inline float Saturation::sineArcTangent (float x, float gain)
{
    float xScaled = x * gain;
    return (xScaled / sqrt (1.f + xScaled * xScaled)) / gain;
}

inline float
    Saturation::interpolatedHyperbolicTangent (float x, size_t channel, float sat)
{
    const auto curve = getCurve<TanhShape, hyperbolicTangentTag> (sat);

    return averageFromPreviousInput (curve, x, channel);
}

//===============================================================================

inline float Saturation::processSample (float inputSample, size_t channel, float sat)
{
    auto gain = calcGain (inputSample, sat);

    // mod matrix?
    // function pointer?
    // branching can prevent optimization
    // store a pointer to a processing class

    switch (saturationType)
    {
        case Type::inverseHyperbolicSine:
            return std::asinh (inputSample * gain)
                   * compensationGain<inverseHyperbolicSineTag> (gain);

        case Type::sineArcTangent:
            return sineArcTangent (inputSample, gain);

        case Type::hyperbolicTangent:
            return std::tanh (inputSample * gain)
                   * compensationGain<hyperbolicTangentTag> (gain);

        case Type::inverseHyperbolicSineInterp:
            return inverseHyperbolicSineInterp (inputSample, channel, sat);

        case Type::interpolatedHyperbolicTangent:
            return interpolatedHyperbolicTangent (inputSample, channel, sat);

        default:
            //somehow the distortion type was not set. It must be set!
            jassert (false);
    }
}

void Saturation::processBlock (juce::dsp::AudioBlock<float>& inAudio)
{
    if (!isEnabled && !saturatedAmount.isSmoothing())
    {
        return;
    }

    const auto isSettled = !smoothedSat.isSmoothing() && !saturatedAmount.isSmoothing();
    if (isSettled && saturationType == Type::inverseHyperbolicSineInterp)
    {
        processSettledInverseHyperbolicSineInterp (inAudio);
        return;
    }
    if (isSettled && saturationType == Type::hyperbolicTangent)
    {
        processSettledHyperbolicTangent (inAudio);
        return;
    }

    processSampleBySample (inAudio);
}

void Saturation::processSampleBySample (juce::dsp::AudioBlock<float>& inAudio)
{
    auto numChannels = inAudio.getNumChannels();
    auto samplesPerBlock = inAudio.getNumSamples();

    for (size_t i = 0; i < samplesPerBlock; ++i)
    {
        const auto saturation = smoothedSat.getNextValue();
        const auto currentAmount = saturatedAmount.getNextValue();

        for (size_t j = 0; j < numChannels; ++j)
        {
            auto input = inAudio.getChannelPointer (j);
            auto x = input[i];

            auto y = processSample (x, j, saturation);

            input[i] = currentAmount * y + (1.0f - currentAmount) * x;
        }
    }
}

void Saturation::processSettledInverseHyperbolicSineInterp (
    juce::dsp::AudioBlock<float>& inAudio)
{
    const auto curve =
        getCurve<AsinhShape, inverseHyperbolicSineTag> (smoothedSat.getTargetValue());

    const auto numSamples = inAudio.getNumSamples();
    for (size_t channel = 0; channel < inAudio.getNumChannels(); ++channel)
    {
        auto* previousInput = xState.getWritePointer (static_cast<int> (channel));
        auto* samples = inAudio.getChannelPointer (channel);

        for (size_t start = 0; start < numSamples; start += kMaximumChunkLength)
        {
            const auto chunkLength = std::min (kMaximumChunkLength, numSamples - start);
            averageChunk (curve, samples + start, chunkLength, *previousInput);
        }
    }
}

void Saturation::processSettledHyperbolicTangent (juce::dsp::AudioBlock<float>& inAudio)
{
    const auto saturation = smoothedSat.getTargetValue();
    const auto positiveInputGain = calcGain (1.0f, saturation);
    const auto negativeInputGain = calcGain (-1.0f, saturation);
    const auto positiveOutputGain =
        compensationGain<hyperbolicTangentTag> (positiveInputGain);
    const auto negativeOutputGain =
        compensationGain<hyperbolicTangentTag> (negativeInputGain);

    for (size_t channel = 0; channel < inAudio.getNumChannels(); ++channel)
    {
        auto* samples = inAudio.getChannelPointer (channel);

        for (size_t index = 0; index < inAudio.getNumSamples(); ++index)
        {
            const auto isPositive = samples[index] >= 0.0f;
            const auto inputGain = isPositive ? positiveInputGain : negativeInputGain;
            const auto outputGain = isPositive ? positiveOutputGain : negativeOutputGain;

            samples[index] =
                tote_bag::fast_math::tanh (samples[index] * inputGain) * outputGain;
        }
    }
}
