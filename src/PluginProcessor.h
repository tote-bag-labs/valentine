/*
  ==============================================================================

    This file was auto-generated!

    It contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#pragma once

#include "ValentineParameters.h"

#include "tote_bag/dsp/Compressor.h"
#include "tote_bag/dsp/DigiDegraders.h"
#include "tote_bag/dsp/FractionalDelay.h"
#include "tote_bag/dsp/MeterSource.h"
#include "tote_bag/dsp/Oversampler.h"
#include "tote_bag/dsp/Saturation.h"
#include "tote_bag/juce_gui/managers/ToteBagPresetManager.h"

#include <juce_audio_processors/juce_audio_processors.h>

//==============================================================================
/**
*/

class ValentineAudioProcessor : public juce::AudioProcessor
{
public:
    //==============================================================================
    ValentineAudioProcessor();

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;

#ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
#endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    void initializeDSP();

    /** Prepares an input buffer for processing by clearing output channels that have
        no input. Also delays the input buffer by the latency reported by the oversampler.
     */
    void prepareInputBuffer (juce::AudioBuffer<float>& buffer,
                             const int numInputChannels,
                             const int numOutputChannels);

    /** Returns the saved GUI width. Used by Editor to decide what dimesions
        to use during construction.
     */
    const int getSavedGUIwidth()
    {
        return savedWidth.get();
    }

    tote_bag::LevelMeterSource& getInputMeterSource()
    {
        return inputMeterSource;
    }
    tote_bag::LevelMeterSource& getOutputMeterSource()
    {
        return outputMeterSource;
    }
    tote_bag::GainReductionMeterSource& getGainReductionMeterSource()
    {
        return gainReductionMeterSource;
    }

    /** Called in Editor destructor to save the gui width
     */
    void saveGUIwidth (const int w)
    {
        savedWidth.set (w);
    }

    juce::AudioProcessorValueTreeState treeState;

    ToteBagPresetManager& getPresetManager()
    {
        return presetManager;
    }

private:
    float getParameterValue (VParameter parameter) const;
    bool isParameterOn (VParameter parameter) const;

    /** Hands the current parameter values to the DSP, whose state is not thread-safe.
     *  Call it only from prepareToPlay() and at the start of a block.
     */
    void updateParameters();

    void resetProcessedSignal();

    /** Fades between the processed and the dry signal when bypass changes. */
    void processWithBypass (juce::AudioBuffer<float>& buffer, bool shouldBeBypassed);

    /** Processes at most as many samples as processBuffer holds. */
    void processChunk (juce::AudioBuffer<float>& buffer);

    /** Lets the bars of all meters fall to empty. */
    void measureSilence (int numSamples);

    void setBypassed (bool shouldBeBypassed);
    bool isFullyBypassed() const;

    ToteBagPresetManager presetManager;

    std::array<std::atomic<float>*, numParams> parameterValues {};

    /** Finds and sets the correct processing delay for compensate for latency
     *  caused by processing.
     *
     *  On @p init this will find the maximum reported latency for the system,
     *  report it to the host, and set clean buffer delays to that amount.
     *
     *  In all cases, it will use that maximum reported latency to find the correct
     *  amount of delay to apply to the processed buffer in order to ensure that the
     *  delay at output never changes, and is always integral, which can help hosts
     *  do latency compensation.
     */
    void updateLatencyCompensation (bool init);

    /** This is the maximum system latency, rounded up.
     *  Maximum system latency = oversampling latency + ADAA saturator latency.
     *
     *  Used as both the latency reported to host as well as the target for
     *  processing delay, which is calculated whenever the graph changes.
     *
     *  During processing, this should never change, as any changes to actual
     *  latency will reduce processing latency and therefore can be adjusted by
     *  increasing the processing delay. It may, however, increase if sample
     *  rate changes. So we need to update it when that happens.
     */
    int cleanBufferDelay = 0;

    /** As the name suggests, this is the latency introduced by oversampling.
     *  this should only change if host sample rate changes, so we cache it here
     *  as the clean buffer delay is only updated at that time. Otherwise, we risk
     *  getting the compensation wrong if somehow the oversampler latency changes
     *  without prepareToPlay() being called.
     */
    float overSamplingLatency = 0.0f;

    using LatencyCompensation =
        juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd>;
    std::array<tote_bag::FractionalDelay, 2> processedDelays;
    LatencyCompensation cleanDelayLine;

    using SmoothedFloat = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;
    SmoothedFloat dryWet;
    SmoothedFloat activeAmount {1.0f};
    bool isBypassed {false};

    /** After bypass, the processed signal is silent for as long as the latency. The fade
     *  out of bypass starts when it is back.
     */
    int samplesUntilProcessedSignal {0};

    std::array<SmoothedFloat, 2> processedDelayTime;

    tote_bag::LevelMeterSource inputMeterSource;
    tote_bag::LevelMeterSource outputMeterSource;
    tote_bag::GainReductionMeterSource gainReductionMeterSource;

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // used to maintain state for ApplyGainRamp
    // compress and makeup are addressed in dB, interface-wise, but handled linearly here
    float currentGain {juce::Decibels::decibelsToGain (
            FFCompParameterDefaults[getParameterIndex (VParameter::inputGain)])},
        currentMakeup {juce::Decibels::decibelsToGain (
            FFCompParameterDefaults[getParameterIndex (VParameter::makeupGain)])};

    // compress and makeup are addressed in dB, interface-wise, but handled linearly here
    float compressValue {1.0f}, makeupValue {1.0f};

    juce::Atomic<int> savedWidth {0};

    bool isCrushOn {false};
    bool isClipOn {false};
    bool isSaturateOn {false};

    // This is used for, yes you guessed it, processing
    juce::AudioBuffer<float> processBuffer;

    // DSP objects
    std::unique_ptr<tote_bag::Oversampler> oversampler;
    std::unique_ptr<Compressor> ffCompressor;
    std::unique_ptr<Saturation> saturator;
    std::unique_ptr<Saturation> boundedSaturator;
    std::unique_ptr<SimpleZOH> simpleZOH;
    std::unique_ptr<Bitcrusher> bitCrush;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ValentineAudioProcessor)
};
