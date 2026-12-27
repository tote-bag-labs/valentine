/*
  ==============================================================================

    Saturation.cpp
    Created: 16 Aug 2019 1:24:47pm
    Author:  José Díaz Rohena

  ==============================================================================
*/

#include "Saturation.h"
#include "tote_bag/dsp/AudioHelpers.h"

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
    antiderivState.fill (0.0);
}

inline float Saturation::calcGain (float inputSample, float sat)
{
    return ((inputSample >= 0.0f && asymmetry > 0.0f)
            || (inputSample < 0.0f && asymmetry < 0.0f))
               ? sat * (1.0f + 4.0f * std::abs (asymmetry))
               : sat;
}

//===============================================================================
inline double Saturation::invHypeSineAntiDeriv (double x, float sat)
{
    const double gain = calcGain (static_cast<float> (x), sat);
    const auto scaledInput = x * gain;
    const auto antiDeriv = scaledInput * std::asinh (scaledInput)
                           - std::sqrt (scaledInput * scaledInput + 1.0) + 1.0;

    return antiDeriv * compensationGain<inverseHyperbolicSineTag> (gain) / gain;
}

inline float Saturation::inverseHyperbolicSineInterp (float x, size_t channel, float sat)
{
    constexpr auto smallestUsableDiff = 1.0e-6;

    const double currentInput = x;
    const double previousInput = xState.getSample (static_cast<int> (channel), 0);
    const auto diff = currentInput - previousInput;
    xState.setSample (static_cast<int> (channel), 0, x);

    if (std::abs (diff) < smallestUsableDiff)
    {
        const auto input = (currentInput + previousInput) / 2.0;
        const double gain = calcGain (static_cast<float> (input), sat);
        return static_cast<float> (std::asinh (input * gain)
                                   * compensationGain<inverseHyperbolicSineTag> (gain));
    }

    const auto antiDerivDiff = invHypeSineAntiDeriv (currentInput, sat)
                               - invHypeSineAntiDeriv (previousInput, sat);
    return static_cast<float> (antiDerivDiff / diff);
}

inline float Saturation::sineArcTangent (float x, float gain)
{
    float xScaled = x * gain;
    return (xScaled / sqrt (1.f + xScaled * xScaled)) / gain;
}

float Saturation::hyperTanFirstAntiDeriv (float x)
{
    using namespace tote_bag::audio_helpers;

    // Casting to double is necessary to avoid overflow in the exponential function
    const auto x1 = clampedCosh (static_cast<double> (x));
    const auto x2 = std::log (x1);

    return static_cast<float> (x2);
}

inline float Saturation::interpolatedHyperbolicTangent (float x, size_t channel)

{
    auto stateSample = xState.getSample (static_cast<int> (channel), 0);
    auto diff = x - stateSample;
    auto output = 0.0f;
    auto antiDeriv = hyperTanFirstAntiDeriv (x);

    if (std::abs (diff) < 1.0e-6f)
    {
        auto input = (x + stateSample) / 2.f;
        output = std::tanh (input);
    }
    else
    {
        output = (antiDeriv - antiderivState[channel]) / diff;
    }

    xState.setSample (static_cast<int> (channel), 0, x);
    antiderivState[channel] = antiDeriv;

    return output;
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
            return interpolatedHyperbolicTangent (inputSample * gain, channel)
                   * compensationGain<hyperbolicTangentTag> (gain);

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
