/*
  ==============================================================================

    SFCComp.cpp
    Created: 29 Jun 2019 9:12:06pm
    Author:  dev

  ==============================================================================
*/
#include "Compressor.h"
#include "tote_bag/utils/fast_math.hpp"

namespace
{
constexpr auto kSilenceInDecibels = -100.0f;
constexpr auto kDecibelsPerOctave = 6.02059991f;
constexpr auto kOctavesPerDecibel = 1.0f / kDecibelsPerOctave;

/** Does the same as juce::Decibels::gainToDecibels() for the absolute values of many
    samples at once. */
void convertSamplesToDecibels (float* samples, size_t numSamples)
{
    constexpr auto smallestLevel = 1.0e-10f;

    for (size_t index = 0; index < numSamples; ++index)
    {
        const auto level = std::max (smallestLevel, std::abs (samples[index]));
        const auto decibels = kDecibelsPerOctave * tote_bag::fast_math::log2 (level);
        samples[index] = std::max (kSilenceInDecibels, decibels);
    }
}

/** Does the same as juce::Decibels::decibelsToGain() for many values at once. */
void convertDecibelsToGains (float* values, size_t numValues)
{
    for (size_t index = 0; index < numValues; ++index)
    {
        const auto decibels = values[index];
        const auto gain = tote_bag::fast_math::exp2 (decibels * kOctavesPerDecibel);
        values[index] = decibels > kSilenceInDecibels ? gain : 0.0f;
    }
}

/** Levels and gain are in decibels. */
float getGainOfCurve (float level, float threshold, float knee, float inverseRatio)
{
    const auto overshoot = level - threshold;
    const auto overshootOfKnee = overshoot + knee / 2.0f;

    const auto gainPerDecibel = inverseRatio - 1.0f;
    const auto gainInKnee =
        gainPerDecibel * overshootOfKnee * overshootOfKnee / (2.0f * knee);
    const auto gainAboveKnee = gainPerDecibel * overshoot;

    const auto gainFromKneeOn = 2.0f * overshoot < knee ? gainInKnee : gainAboveKnee;
    return 2.0f * overshoot <= -knee ? 0.0f : gainFromKneeOn;
}
} // namespace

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

    return getGainOfCurve (inputSample, T, W, inverseRatio.getNextValue());
}

void Compressor::calculateGains (float* levels, size_t numSamples)
{
    const auto isCurveMoving =
        threshold.isSmoothing() || knee.isSmoothing() || inverseRatio.isSmoothing();
    if (isCurveMoving)
    {
        calculateMovingGains (levels, numSamples);
    }
    else
    {
        calculateSettledGains (levels, numSamples);
    }
}

void Compressor::calculateMovingGains (float* levels, size_t numSamples)
{
    for (size_t index = 0; index < numSamples; ++index)
    {
        levels[index] = calculateGain (levels[index]);
    }
}

void Compressor::calculateSettledGains (float* levels, size_t numSamples)
{
    const auto settledThreshold = threshold.getTargetValue();
    const auto settledKnee = knee.getTargetValue();
    const auto settledInverseRatio = inverseRatio.getTargetValue();
    jassert (settledThreshold < -1.0f);
    jassert (settledKnee >= 0.0f);

    for (size_t index = 0; index < numSamples; ++index)
    {
        levels[index] = getGainOfCurve (levels[index],
                                        settledThreshold,
                                        settledKnee,
                                        settledInverseRatio);
    }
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

    auto* sidechain = analysisSignal.getWritePointer (0);
    convertSamplesToDecibels (sidechain, numSamples);
    levelDetector.processBlockDecoupledBranched (sidechain, numSamples);
    calculateGains (sidechain, numSamples);
    convertDecibelsToGains (sidechain, numSamples);

    if (meterSource != nullptr)
    {
        const auto smallestGain =
            juce::FloatVectorOperations::findMinimum (sidechain,
                                                      static_cast<int> (numSamples));
        meterSource->measure (
            std::min (tote_bag::GainReductionMeterSource::kNoReduction, smallestGain));
    }

    for (size_t channel = 0; channel < numChannels; channel++)
    {
        juce::FloatVectorOperations::multiply (inAudio.getChannelPointer (channel),
                                               inAudio.getChannelPointer (channel),
                                               analysisSignal.getReadPointer (0),
                                               static_cast<int> (numSamples));
    }
}
