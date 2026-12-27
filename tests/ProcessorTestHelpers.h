#pragma once

#include <PluginProcessor.h>

inline constexpr auto testSampleRate = 48000.0;

inline void prepareProcessor (ValentineAudioProcessor& processor,
                              double sampleRate,
                              int samplesPerBlock)
{
    processor.setRateAndBufferSizeDetails (sampleRate, samplesPerBlock);
    processor.prepareToPlay (sampleRate, samplesPerBlock);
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
