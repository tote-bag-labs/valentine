/*
  ==============================================================================

    SFCComp.h
    Created: 29 Jun 2019 9:12:06pm
    Author:  dev

  ==============================================================================
*/
#pragma once

#include "EnvelopeDetector.h"
#include "MeterSource.h"

#include <juce_dsp/juce_dsp.h>

class Compressor
{
public:
    Compressor (bool autoRelease);

    void setMaximumSamplesPerBlock (int maximumSamplesPerBlock);

    void reset();

    void setSampleRate (double inSampleRate);

    void makeMonoSidechain (const juce::dsp::AudioBlock<float>& inAudio,
                            juce::AudioBuffer<float>& scSignal);

    float calculateGain (float analysisSample);

    void process (juce::dsp::AudioBlock<float>& inAudio);

    float getMakeupGain();

    void setAttack (float inAttack);
    void setRelease (float inRelease);
    void setRatio (float inRatio);
    void setKnee (float inKnee);
    void setThreshold (float inThreshold);

    void setMeterSource (tote_bag::GainReductionMeterSource& source);
    void setOversampleMultiplier (const int o);

private:
    /** Turns levels into gains, both in decibels. */
    void calculateGains (float* levels, size_t numSamples);
    void calculateMovingGains (float* levels, size_t numSamples);
    void calculateSettledGains (float* levels, size_t numSamples);

    tote_bag::GainReductionMeterSource* meterSource {nullptr};

    static constexpr double kGainCurveRampSeconds = 0.05;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inverseRatio {-1.0f},
        knee {-1.0f}, threshold {-1.0f};

    juce::Atomic<float> msAttack {-1.0f}, msRelease {-1.0f};

    EnvelopeDetector levelDetector;
    juce::AudioBuffer<float> analysisSignal;

    int overSampleMultiplier {1};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Compressor)
};
