/*
  ==============================================================================

    EnvelopeDetector.cpp
    Created: 16 Jul 2019 10:00:47am
    Author:  José Díaz Rohena

  ==============================================================================
*/

#include "EnvelopeDetector.h"
#include "AudioHelpers.h"

#include <juce_dsp/juce_dsp.h>

#include <math.h>

EnvelopeDetector::EnvelopeDetector (bool autoReleaseFlag)
    : autoMode (autoReleaseFlag)
{
    reset();
}

void EnvelopeDetector::reset()
{
    const auto silenceInDecibels = juce::Decibels::gainToDecibels (0.0);

    prevEnv.set (silenceInDecibels);
    currentGain.set (0.0);
}

void EnvelopeDetector::setSampleRate (double inSampleRate)
{
    sampleRate.set (inSampleRate);

    setTimeConstant (msAttack.get(), true);
    setTimeConstant (msRelease.get(), false);
}

void EnvelopeDetector::setTimeConstant (double inTime, bool attack)
{
    jassert (inTime > 0.0);

    auto sr = sampleRate.get();

    auto timeCoeff = setCoefficient (inTime,
                                     kEnvelopeTimeConstant,
                                     sr);
    if (attack)
    {
        tauAttack.set (timeCoeff);
        msAttack.set (inTime);
    }
    else
    {
        tauRelease.set (timeCoeff);
        msRelease.set (inTime);

        if (autoMode)
            tauSlowRelease.set (setCoefficient (inTime * slowReleaseMultiplier, kEnvelopeTimeConstant, sr));
    }
}

inline double EnvelopeDetector::setCoefficient (double timeInMilliseconds,
                                                double timeScalar,
                                                double sampleRate)
{
    return exp (timeScalar / (0.001 * timeInMilliseconds * sampleRate));
}

void EnvelopeDetector::updateCurrentGain (double inGain) { currentGain.set (inGain); }

inline double EnvelopeDetector::getReleaseCoefficient()
{
    if (!autoMode)
        return tauRelease.get();

    return currentGain.get() < slowReleaseThreshold ? tauSlowRelease.get() : tauRelease.get();
}

double EnvelopeDetector::processSampleDecoupledBranched (double inputSample)
{
    juce::ScopedNoDenormals noDenormals;

    auto prevOutput = prevEnv.get();
    auto coeff = inputSample > prevOutput ? tauAttack.get() : tauRelease.get();
    auto smoothedSample = coeff * (prevOutput - inputSample) + inputSample;
    prevEnv.set (smoothedSample);

    return smoothedSample;
}

void EnvelopeDetector::processBlockDecoupledBranched (float* samples, size_t numSamples)
{
    const auto attack = tauAttack.get();
    const auto release = tauRelease.get();
    auto envelope = prevEnv.get();

    for (size_t index = 0; index < numSamples; ++index)
    {
        const double input = samples[index];

        // Every sample has to wait for the envelope before it. Computing both cases ahead
        // of the choice keeps that wait short.
        const auto risingEnvelope = attack * envelope + (1.0 - attack) * input;
        const auto fallingEnvelope = release * envelope + (1.0 - release) * input;
        envelope = input > envelope ? risingEnvelope : fallingEnvelope;

        samples[index] = static_cast<float> (envelope);
    }

    prevEnv.set (envelope);
}
