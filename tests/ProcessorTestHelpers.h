#pragma once

#include <PluginProcessor.h>

#include <algorithm>
#include <cmath>

inline constexpr auto testSampleRate = 48000.0;
inline constexpr auto testSamplesPerBlock = 64;

inline void prepareProcessor (ValentineAudioProcessor& processor,
                              double sampleRate = testSampleRate,
                              int samplesPerBlock = testSamplesPerBlock)
{
    processor.setRateAndBufferSizeDetails (sampleRate, samplesPerBlock);
    processor.prepareToPlay (sampleRate, samplesPerBlock);
}

inline juce::RangedAudioParameter& findParameter (ValentineAudioProcessor& processor,
                                                  VParameter parameterToFind)
{
    const auto parameterID = tote_bag::valentine::parameterID (parameterToFind);
    return *processor.treeState.getParameter (parameterID);
}

inline void setParameter (ValentineAudioProcessor& processor,
                          VParameter parameterToSet,
                          float value)
{
    auto& parameter = findParameter (processor, parameterToSet);
    const auto normalizedValue = parameter.convertTo0to1 (value);
    parameter.setValueNotifyingHost (normalizedValue);
}

inline juce::AudioBuffer<float> makeConstantSignal (float level, double seconds)
{
    const auto numSamples = juce::roundToInt (seconds * testSampleRate);
    juce::AudioBuffer<float> signal (2, numSamples);

    for (int channel = 0; channel < signal.getNumChannels(); ++channel)
    {
        juce::FloatVectorOperations::fill (signal.getWritePointer (channel),
                                           level,
                                           numSamples);
    }

    return signal;
}

inline juce::AudioBuffer<float> makeSineSignal (double frequency,
                                                float level,
                                                double seconds,
                                                double sampleRate = testSampleRate)
{
    const auto numSamples = juce::roundToInt (seconds * sampleRate);
    const auto phaseIncrement =
        juce::MathConstants<double>::twoPi * frequency / sampleRate;
    juce::AudioBuffer<float> signal (2, numSamples);

    for (int channel = 0; channel < signal.getNumChannels(); ++channel)
    {
        for (int sampleIndex = 0; sampleIndex < numSamples; ++sampleIndex)
        {
            const auto sample = level * std::sin (phaseIncrement * sampleIndex);
            signal.setSample (channel, sampleIndex, static_cast<float> (sample));
        }
    }

    return signal;
}

template <typename Function>
void forEachBlock (juce::AudioBuffer<float>& signal,
                   int samplesPerBlock,
                   Function&& processBlock)
{
    for (int blockStart = 0; blockStart < signal.getNumSamples();
         blockStart += samplesPerBlock)
    {
        const auto blockLength =
            std::min (samplesPerBlock, signal.getNumSamples() - blockStart);
        juce::AudioBuffer<float> block (signal.getArrayOfWritePointers(),
                                        signal.getNumChannels(),
                                        blockStart,
                                        blockLength);
        processBlock (block);
    }
}

inline void processInBlocks (ValentineAudioProcessor& processor,
                             juce::AudioBuffer<float>& signal,
                             int samplesPerBlock = testSamplesPerBlock)
{
    juce::MidiBuffer midiMessages;

    forEachBlock (signal, samplesPerBlock, [&] (auto& block) {
        processor.processBlock (block, midiMessages);
    });
}

/** Returns the last sample of the first channel. */
inline float getLastSample (const juce::AudioBuffer<float>& signal)
{
    return signal.getSample (0, signal.getNumSamples() - 1);
}

/** Returns the largest difference between neighboring samples of the first channel. */
inline float largestStep (const juce::AudioBuffer<float>& signal)
{
    auto largest = 0.0f;

    for (int sampleIndex = 1; sampleIndex < signal.getNumSamples(); ++sampleIndex)
    {
        const auto step =
            signal.getSample (0, sampleIndex) - signal.getSample (0, sampleIndex - 1);
        largest = std::max (largest, std::abs (step));
    }

    return largest;
}

/** Processes the signal, changes the parameter, processes the signal again and returns
    the largest step from the change on. The signal should be long enough for the
    processor to settle, and should repeat without a step. */
inline float largestStepAfterChange (ValentineAudioProcessor& processor,
                                     VParameter parameterToSet,
                                     float value,
                                     const juce::AudioBuffer<float>& signal)
{
    auto outputBeforeChange = signal;
    processInBlocks (processor, outputBeforeChange);

    setParameter (processor, parameterToSet, value);
    auto outputAfterChange = signal;
    processInBlocks (processor, outputAfterChange);

    const auto lastSampleBeforeChange = getLastSample (outputBeforeChange);
    const auto stepAtChange =
        std::abs (outputAfterChange.getSample (0, 0) - lastSampleBeforeChange);

    return std::max (stepAtChange, largestStep (outputAfterChange));
}
