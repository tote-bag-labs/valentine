/*
  ==============================================================================

    SFCComp.cpp
    Created: 29 Jun 2019 9:12:06pm
    Author:  dev

  ==============================================================================
*/
#include "Compressor.h"

Compressor::Compressor (bool autoRelease)
    : levelDetector (autoRelease)
{
}

void Compressor::setSampleRate (double inSampleRate)
{
    levelDetector.setSampleRate (inSampleRate);

    inverseRatio.reset (inSampleRate, kGainCurveRampSeconds);
    knee.reset (inSampleRate, kGainCurveRampSeconds);
    threshold.reset (inSampleRate, kGainCurveRampSeconds);
}

void Compressor::setMeterSource (tote_bag::GainReductionMeterSource& source)
{
    meterSource = &source;
}

void Compressor::setAttack (float inAttack)
{
    levelDetector.setTimeConstant (inAttack, true);
}

void Compressor::setRelease (float inRelease)
{
    levelDetector.setTimeConstant (inRelease, false);
}

void Compressor::setRatio (float inRatio)
{
    inverseRatio.setTargetValue (1.0f / inRatio);
}

void Compressor::setKnee (float inKnee)
{
    knee.setTargetValue (inKnee);
}

void Compressor::setThreshold (float inThreshold)
{
    threshold.setTargetValue (inThreshold);
}

void Compressor::setMaximumSamplesPerBlock (int maximumSamplesPerBlock)
{
    analysisSignal.setSize (1, maximumSamplesPerBlock, false, false, true);
}

void Compressor::reset()
{
    levelDetector.reset();
}

void Compressor::setOversampleMultiplier (const int o)
{
    overSampleMultiplier = o - 1;
}

inline void Compressor::makeMonoSidechain (const juce::dsp::AudioBlock<float>& inAudio,
                                           juce::AudioBuffer<float>& scSignal)
{
    scSignal.clear();
    auto* scWritePointer = scSignal.getWritePointer (0);

    auto numChannels = inAudio.getNumChannels();
    auto numSamples = static_cast<int> (inAudio.getNumSamples());

    for (size_t channel = 0; channel < numChannels; ++channel)
    {
        juce::FloatVectorOperations::addWithMultiply (scWritePointer,
                                                      inAudio.getChannelPointer (channel),
                                                      1.0f / numChannels,
                                                      numSamples);
    }
}

inline float Compressor::calculateGain (float inputSample)
{
    auto T = threshold.getNextValue();
    jassert (T < -1.0f);

    jassert (knee.getTargetValue() >= 0.0f);
    // Rounding errors can take the ramp below a target of 0.
    auto W = std::max (0.0f, knee.getNextValue());

    auto overshoot = inputSample - T;
    auto doubleOvershoot = 2.0f * overshoot;
    auto slope = inverseRatio.getNextValue();
    auto cvOutput = 0.0f;

    if (W > 0.0f)
    {
        if (doubleOvershoot < -W)
        {
            cvOutput = inputSample;
        }

        else if (std::abs (doubleOvershoot) <= W)
        {
            cvOutput = inputSample
                       + ((slope - 1.0f) * powf (overshoot + W / 2.0f, 2)) / (2.0f * W);
        }
        else
        {
            cvOutput = T + overshoot * slope;
        }
    }
    else
    {
        cvOutput = inputSample > T ? T + overshoot * slope : inputSample;
    }

    return -(inputSample - cvOutput);
}

inline float Compressor::getMakeupGain()
{
    return -threshold.getTargetValue() * (inverseRatio.getTargetValue() - 1.0f) / 2.0f;
}

void Compressor::process (juce::dsp::AudioBlock<float>& inAudio)
{
    makeMonoSidechain (inAudio, analysisSignal);
    auto numSamples = inAudio.getNumSamples();
    auto numChannels = inAudio.getNumChannels();

    auto smallestGain = tote_bag::GainReductionMeterSource::kNoReduction;

    auto sidechain = analysisSignal.getWritePointer (0);
    for (size_t sample = 0; sample < numSamples; sample++)
    {
        auto controlVoltage =
            juce::Decibels::gainToDecibels (std::abs (sidechain[sample]));
        // TODO: level detector methods should be float or templated
        controlVoltage = static_cast<float> (
            levelDetector.processSampleDecoupledBranched (controlVoltage));

        controlVoltage = calculateGain (controlVoltage);
        controlVoltage = juce::Decibels::decibelsToGain (controlVoltage);

        smallestGain = std::min (smallestGain, controlVoltage);
        sidechain[sample] = controlVoltage;
    }

    if (meterSource != nullptr)
    {
        meterSource->measure (smallestGain);
    }

    for (size_t channel = 0; channel < numChannels; channel++)
    {
        juce::FloatVectorOperations::multiply (inAudio.getChannelPointer (channel),
                                               inAudio.getChannelPointer (channel),
                                               analysisSignal.getReadPointer (0),
                                               static_cast<int> (numSamples));
    }
}
