// 2026 Tote Bag Labs

#pragma once

#include "tote_bag/utils/HistoryBuffer.h"

#include <juce_dsp/juce_dsp.h>

#include <vector>

namespace tote_bag
{

/** Raises the sample rate of a signal and lowers it again, with linear phase filters.
 *
 *  It has the filters of juce::dsp::Oversampling with filterHalfBandFIREquiripple, and
 *  applies them to many samples at once.
 */
class Oversampler
{
public:
    /** Each stage doubles the sample rate. */
    explicit Oversampler (int numStages);

    void prepare (int numChannels, int maximumBlockLength);
    void reset();

    /** Returns the signal at the higher rate, which stays valid until the next call. */
    juce::dsp::AudioBlock<float> processSamplesUp (juce::dsp::AudioBlock<float> input);

    /** Lowers the rate of the block that processSamplesUp() returned. */
    void processSamplesDown (juce::dsp::AudioBlock<float> output);

    int getOversamplingFactor() const;

    /** Returns the delay of both directions together, at the lower rate. */
    float getLatencyInSamples() const;

private:
    /** A symmetric lowpass filter. Every second coefficient is zero, except for the one in
     *  the center.
     */
    class HalfBandFilter
    {
    public:
        HalfBandFilter (float transitionWidth, float stopbandDecibels, float gain);

        int getOrder() const;

        /** How many samples of each phase lie before the center. */
        int getCenterDelay() const;

        float getCenterCoefficient() const;

        /** Applies all coefficients but the center to samples with their history before
         *  them.
         */
        void applyOuterCoefficients (const float* input,
                                     float* output,
                                     int numSamples) const;

    private:
        int order;
        std::vector<float> outerCoefficients;
        float centerCoefficient;
    };

    /** Doubles the sample rate, and halves it again. */
    class Stage
    {
    public:
        explicit Stage (int stageIndex);

        void prepare (int numChannels, int maximumBlockLength);
        void reset();

        juce::dsp::AudioBlock<float>
            processSamplesUp (juce::dsp::AudioBlock<float> input);
        void processSamplesDown (juce::dsp::AudioBlock<float> output);

        /** Returns the start of the signal at the higher rate. */
        juce::dsp::AudioBlock<float> getUpsampled (size_t numChannels, size_t numSamples);

        /** Returns the delay at the higher rate. */
        float getLatencyInSamples() const;

    private:
        struct ChannelHistory
        {
            HistoryBuffer input;
            HistoryBuffer evenSamples;
            HistoryBuffer oddSamples;
        };

        HalfBandFilter upFilter;
        HalfBandFilter downFilter;
        std::vector<ChannelHistory> histories;
        std::vector<float> filteredSamples;
        juce::AudioBuffer<float> upsampled;
    };

    std::vector<Stage> stages;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Oversampler)
};

} // namespace tote_bag
