#include "ProcessorTestHelpers.h"
#include "SoundComparison.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <complex>
#include <limits>
#include <utility>

constexpr auto largestInaudibleStep = 0.01f;

static void playLoudSignal (ValentineAudioProcessor& processor)
{
    constexpr auto loudLevel = 0.9f;

    auto signal = makeConstantSignal (loudLevel, 0.1);
    processInBlocks (processor, signal);
}

TEST_CASE ("Moving Mix does not click", "[processor]")
{
    constexpr auto inputLevel = 0.25f;
    constexpr auto outputGainDecibels = 12.0f;

    ValentineAudioProcessor processor;
    setParameter (processor, VParameter::makeupGain, outputGainDecibels);
    prepareProcessor (processor);

    const auto signal = makeConstantSignal (inputLevel, 2.0);
    const auto largestMixStep =
        largestStepAfterChange (processor, VParameter::dryWet, 0.0f, signal);

    REQUIRE (largestMixStep < largestInaudibleStep);
}

TEST_CASE ("A block larger than prepared sounds the same as small blocks", "[processor]")
{
    constexpr auto inputLevel = 0.5f;
    constexpr auto oversizedSamplesPerBlock = 10 * testSamplesPerBlock + 1;
    const auto preparedSamplesPerBlock = GENERATE (0, testSamplesPerBlock);
    const auto smallSamplesPerBlock = std::max (1, preparedSamplesPerBlock);
    CAPTURE (preparedSamplesPerBlock);

    const auto render = [] (int announcedSamplesPerBlock, int samplesPerBlock) {
        ValentineAudioProcessor processor;
        prepareProcessor (processor, testSampleRate, announcedSamplesPerBlock);

        auto signal = makeConstantSignal (inputLevel, 0.1);
        processInBlocks (processor, signal, samplesPerBlock);

        return signal;
    };

    REQUIRE (render (preparedSamplesPerBlock, oversizedSamplesPerBlock)
             == render (smallSamplesPerBlock, smallSamplesPerBlock));
}

TEST_CASE ("Crush sounds the same at any block size", "[processor]")
{
    constexpr auto sampleRate = 96000.0;
    constexpr auto inputLevel = 0.25f;
    constexpr auto oddSamplesPerBlock = testSamplesPerBlock - 1;

    const auto render = [] (int samplesPerBlock) {
        ValentineAudioProcessor processor;
        setParameter (processor, VParameter::crushEnable, 1.0f);
        prepareProcessor (processor, sampleRate, testSamplesPerBlock);

        auto signal = makeSineSignal (1000.0, inputLevel, 0.1, sampleRate);
        processInBlocks (processor, signal, samplesPerBlock);

        return signal;
    };

    REQUIRE (render (oddSamplesPerBlock) == render (testSamplesPerBlock));
}

TEST_CASE ("Moving Ratio does not click", "[processor]")
{
    constexpr auto inputLevel = 0.5f;

    using RatioChange = std::pair<float, float>;
    const auto [ratioBefore, ratioAfter] =
        GENERATE (RatioChange {4.0f, kRatioMin},
                  RatioChange {kRatioParameterMax, kRatioMin},
                  RatioChange {kRatioMin, kRatioParameterMax});
    CAPTURE (ratioBefore, ratioAfter);

    ValentineAudioProcessor processor;
    setParameter (processor, VParameter::ratio, ratioBefore);
    prepareProcessor (processor);

    const auto signal = makeConstantSignal (inputLevel, 2.0);
    const auto largestRatioStep =
        largestStepAfterChange (processor, VParameter::ratio, ratioAfter, signal);

    REQUIRE (largestRatioStep < largestInaudibleStep);
}

TEST_CASE ("Ratio at infinity holds the output level", "[processor]")
{
    constexpr auto inputLevel = 1.0f;
    constexpr auto louderInputLevel = 4.0f;
    constexpr auto largestLevelChangeInDecibels = 0.1f;

    const auto getSettledLevel = [] (float level) {
        ValentineAudioProcessor processor;
        setParameter (processor, VParameter::ratio, kRatioParameterMax);
        setParameter (processor, VParameter::saturateEnable, 0.0f);
        setParameter (processor, VParameter::outputClipEnable, 0.0f);
        prepareProcessor (processor);

        auto signal = makeConstantSignal (level, 1.0);
        processInBlocks (processor, signal);

        return getLastSample (signal);
    };

    const auto levelChange =
        getSettledLevel (louderInputLevel) / getSettledLevel (inputLevel);

    REQUIRE (juce::Decibels::gainToDecibels (levelChange) < largestLevelChangeInDecibels);
}

TEST_CASE ("Switching Saturate or Bypass does not click", "[processor]")
{
    constexpr auto inputLevel = 0.5f;
    const auto parameter = GENERATE (VParameter::saturateEnable, VParameter::bypass);
    const auto valueAfterSwitch = GENERATE (0.0f, 1.0f);
    CAPTURE (tote_bag::valentine::parameterID (parameter), valueAfterSwitch);

    ValentineAudioProcessor processor;
    setParameter (processor, VParameter::saturation, 10.0f);
    setParameter (processor, parameter, 1.0f - valueAfterSwitch);
    prepareProcessor (processor);

    const auto signal = makeConstantSignal (inputLevel, 2.0);
    const auto largestSwitchStep =
        largestStepAfterChange (processor, parameter, valueAfterSwitch, signal);

    REQUIRE (largestSwitchStep < largestInaudibleStep);
}

TEST_CASE ("Bypassing in the host does not click", "[processor]")
{
    constexpr auto inputLevel = 0.5f;

    ValentineAudioProcessor processor;
    prepareProcessor (processor);
    auto signal = makeConstantSignal (inputLevel, 2.0);
    processInBlocks (processor, signal);
    const auto lastSampleBeforeBypass = getLastSample (signal);

    auto block = makeConstantSignal (inputLevel, 0.001);
    juce::MidiBuffer midiMessages;
    processor.processBlockBypassed (block, midiMessages);

    REQUIRE (std::abs (block.getSample (0, 0) - lastSampleBeforeBypass)
             < largestInaudibleStep);
}

TEST_CASE ("Leaving bypass plays no old audio", "[processor]")
{
    ValentineAudioProcessor processor;
    prepareProcessor (processor);
    playLoudSignal (processor);

    const auto silence = makeConstantSignal (0.0f, 0.1);
    setParameter (processor, VParameter::bypass, 1.0f);
    playLoudSignal (processor);
    auto bypassedSilence = silence;
    processInBlocks (processor, bypassedSilence);

    setParameter (processor, VParameter::bypass, 0.0f);
    auto output = silence;
    processInBlocks (processor, output);

    REQUIRE (output == silence);
}

TEST_CASE ("Playback starts at the set Mix", "[processor]")
{
    constexpr auto inputLevel = 0.25f;
    constexpr auto outputGainDecibels = -24.0f;

    ValentineAudioProcessor processor;
    setParameter (processor, VParameter::makeupGain, outputGainDecibels);
    setParameter (processor, VParameter::dryWet, 100.0f);
    prepareProcessor (processor);

    auto signal = makeConstantSignal (inputLevel, 0.01);
    processInBlocks (processor, signal);

    const auto lastSample = getLastSample (signal);

    REQUIRE (lastSample < inputLevel / 2.0f);
}

TEST_CASE ("Playback starts at the set gains", "[processor]")
{
    constexpr auto inputLevel = 0.25f;
    constexpr auto gainDecibels = -21.0f;
    // The gain ramp lasts one block, which has to outlast the latency to be heard.
    constexpr auto longSamplesPerBlock = 512;
    const auto parameter = GENERATE (VParameter::inputGain, VParameter::makeupGain);

    ValentineAudioProcessor processor;
    setParameter (processor, parameter, gainDecibels);
    prepareProcessor (processor, testSampleRate, longSamplesPerBlock);

    auto signal = makeConstantSignal (inputLevel, 0.01);
    processInBlocks (processor, signal, longSamplesPerBlock);

    REQUIRE (signal.getMagnitude (0, signal.getNumSamples()) < inputLevel / 2.0f);
}

TEST_CASE ("A mono instance compresses as much as a stereo instance", "[processor]")
{
    constexpr auto inputLevel = 0.5f;

    const auto render = [] (const juce::AudioChannelSet& channels) {
        ValentineAudioProcessor processor;
        REQUIRE (processor.setBusesLayout ({{channels}, {channels}}));
        prepareProcessor (processor);

        auto signal = makeConstantSignal (inputLevel, 0.1);
        signal.setSize (channels.size(), signal.getNumSamples(), true);
        processInBlocks (processor, signal);

        return signal;
    };
    const auto monoSignal = render (juce::AudioChannelSet::mono());
    auto stereoSignal = render (juce::AudioChannelSet::stereo());

    const juce::AudioBuffer<float> leftChannel (stereoSignal.getArrayOfWritePointers(),
                                                1,
                                                stereoSignal.getNumSamples());

    REQUIRE (monoSignal == leftChannel);
}

TEST_CASE ("Moving Saturate ramps over five milliseconds", "[processor]")
{
    constexpr auto inputLevel = 0.05f;
    constexpr auto smallestUnfinishedDifference = 0.003f;
    constexpr auto largestFinishedDifference = 0.001f;

    ValentineAudioProcessor processor;
    prepareProcessor (processor);
    auto settlingSignal = makeConstantSignal (inputLevel, 1.0);
    processInBlocks (processor, settlingSignal);

    setParameter (processor, VParameter::saturation, 10.0f);
    auto signal = makeConstantSignal (inputLevel, 0.1);
    processInBlocks (processor, signal);

    const auto getLevelAfter = [&] (double seconds) {
        const auto samplesIntoRamp = juce::roundToInt (seconds * testSampleRate);
        return signal.getSample (0, processor.getLatencySamples() + samplesIntoRamp);
    };
    const auto unfinishedLevel = getLevelAfter (0.004);
    const auto finishedLevel = getLevelAfter (0.005);
    const auto finalLevel = getLastSample (signal);

    REQUIRE (std::abs (finalLevel - unfinishedLevel) > smallestUnfinishedDifference);
    REQUIRE (std::abs (finalLevel - finishedLevel) < largestFinishedDifference);
}

TEST_CASE ("The output recovers from a bad input sample", "[processor]")
{
    using FloatLimits = std::numeric_limits<float>;

    constexpr auto inputLevel = 0.25f;
    constexpr auto largestLevelError = 0.01f;
    const auto badSample = GENERATE (FloatLimits::quiet_NaN(),
                                     FloatLimits::infinity(),
                                     1.0e30f,
                                     1.0e38f,
                                     FloatLimits::max());
    const auto crushEnable = GENERATE (0.0f, 1.0f);
    CAPTURE (badSample, crushEnable);

    const auto getFinalLevel = [crushEnable] (float firstSample) {
        ValentineAudioProcessor processor;
        setParameter (processor, VParameter::crushEnable, crushEnable);
        setParameter (processor, VParameter::inputGain, 48.0f);
        setParameter (processor, VParameter::saturation, 10.0f);
        setParameter (processor, VParameter::makeupGain, 21.0f);
        prepareProcessor (processor);

        auto signal = makeConstantSignal (inputLevel, 5.0);
        signal.setSample (0, 0, firstSample);
        processInBlocks (processor, signal);

        return getLastSample (signal);
    };

    const auto undisturbedLevel = getFinalLevel (inputLevel);

    REQUIRE_THAT (getFinalLevel (badSample),
                  Catch::Matchers::WithinRel (undisturbedLevel, largestLevelError));
}

TEST_CASE ("A reset silences the audio that was playing", "[processor]")
{
    const auto mix = GENERATE (0.0f, 100.0f);
    CAPTURE (mix);

    ValentineAudioProcessor processor;
    setParameter (processor, VParameter::dryWet, mix);
    prepareProcessor (processor);
    playLoudSignal (processor);
    processor.reset();

    const auto silence = makeConstantSignal (0.0f, 0.1);
    auto output = silence;
    processInBlocks (processor, output);

    REQUIRE (output == silence);
}

constexpr auto analysisLength = static_cast<int> (0.5 * testSampleRate);

/** Returns the delay of the output in samples, from the phase of the given frequency in the
    last half second of both signals. The delay must be shorter than half a period. */
static double measureDelay (const juce::AudioBuffer<float>& input,
                            const juce::AudioBuffer<float>& output,
                            double frequency)
{
    const auto phaseIncrement =
        juce::MathConstants<double>::twoPi * frequency / testSampleRate;
    const auto numSamples = input.getNumSamples();
    const auto analysisStart = numSamples - analysisLength;

    std::complex<double> inputComponent;
    std::complex<double> outputComponent;

    for (int sampleIndex = analysisStart; sampleIndex < numSamples; ++sampleIndex)
    {
        const auto rotation = std::polar (1.0, -phaseIncrement * sampleIndex);
        inputComponent +=
            rotation * static_cast<double> (input.getSample (0, sampleIndex));
        outputComponent +=
            rotation * static_cast<double> (output.getSample (0, sampleIndex));
    }

    return std::arg (inputComponent / outputComponent) / phaseIncrement;
}

TEST_CASE ("The plugin reports a latency of 60 samples", "[processor]")
{
    ValentineAudioProcessor processor;
    prepareProcessor (processor);

    REQUIRE (processor.getLatencySamples() == 60);
}

TEST_CASE ("The wet and the dry signal arrive after the reported latency", "[processor]")
{
    constexpr auto frequency = 100.0;
    constexpr auto levelBelowThreshold = 0.05f;
    constexpr auto largestDelayError = 0.01;
    const auto isSaturateOn = GENERATE (false, true);
    const auto isClipOn = GENERATE (false, true);
    const auto mix = GENERATE (0.0f, 100.0f);
    CAPTURE (isSaturateOn, isClipOn, mix);

    ValentineAudioProcessor processor;
    setParameter (processor, VParameter::dryWet, mix);
    prepareProcessor (processor);
    const auto reportedLatency = processor.getLatencySamples();

    setParameter (processor, VParameter::saturateEnable, isSaturateOn ? 1.0f : 0.0f);
    setParameter (processor, VParameter::outputClipEnable, isClipOn ? 1.0f : 0.0f);
    const auto input = makeSineSignal (frequency, levelBelowThreshold, 2.0);
    auto output = input;
    processInBlocks (processor, output);

    REQUIRE (processor.getLatencySamples() == reportedLatency);
    REQUIRE (std::abs (measureDelay (input, output, frequency) - reportedLatency)
             < largestDelayError);
}

/** Returns the level of a sine below the compressor's threshold after the processor, relative
    to its level before, in the last half second. Saturate is off. */
static float measureLevelChangeInDecibels (float mix, double frequency)
{
    constexpr auto levelBelowThreshold = 0.01f;

    ValentineAudioProcessor processor;
    setParameter (processor, VParameter::dryWet, mix);
    setParameter (processor, VParameter::saturateEnable, 0.0f);
    prepareProcessor (processor);

    const auto input = makeSineSignal (frequency, levelBelowThreshold, 1.0);
    auto output = input;
    processInBlocks (processor, output);

    const auto analysisStart = input.getNumSamples() - analysisLength;
    const auto inputLevel = input.getRMSLevel (0, analysisStart, analysisLength);
    const auto outputLevel = output.getRMSLevel (0, analysisStart, analysisLength);

    return juce::Decibels::gainToDecibels (outputLevel / inputLevel);
}

TEST_CASE ("A quiet sine keeps its level up to 18 kHz", "[processor]")
{
    constexpr auto largestLevelChangeInDecibels = 0.1f;
    const auto mix = GENERATE (50.0f, 100.0f);
    const auto frequency = GENERATE (1000.0, 10000.0, 15000.0, 18000.0);
    CAPTURE (mix, frequency);

    REQUIRE (std::abs (measureLevelChangeInDecibels (mix, frequency))
             < largestLevelChangeInDecibels);
}

TEST_CASE ("Every parameter changes the sound during playback", "[processor]")
{
    constexpr auto loudLevel = 0.5f;
    constexpr auto quietLevel = 0.1f;
    constexpr auto crushOn = 1.0f;

    using ParameterChange = std::pair<VParameter, float>;
    const auto [parameter, value] =
        GENERATE (ParameterChange {VParameter::bitCrush, 10.0f},
                  ParameterChange {VParameter::crushEnable, 0.0f},
                  ParameterChange {VParameter::inputGain, 12.0f},
                  ParameterChange {VParameter::saturation, 10.0f},
                  ParameterChange {VParameter::saturateEnable, 0.0f},
                  ParameterChange {VParameter::ratio, 20.0f},
                  ParameterChange {VParameter::attack, 50.0f},
                  ParameterChange {VParameter::release, 10.0f},
                  ParameterChange {VParameter::makeupGain, 12.0f},
                  ParameterChange {VParameter::dryWet, 0.0f},
                  ParameterChange {VParameter::bypass, 1.0f},
                  ParameterChange {VParameter::outputClipEnable, 0.0f});
    CAPTURE (tote_bag::valentine::parameterID (parameter));

    const auto render = [] (VParameter changedParameter, float newValue) {
        ValentineAudioProcessor processor;
        setParameter (processor, VParameter::crushEnable, crushOn);
        prepareProcessor (processor);
        setParameter (processor, changedParameter, newValue);

        auto loudSignal = makeConstantSignal (loudLevel, 0.1);
        processInBlocks (processor, loudSignal);
        auto quietSignal = makeConstantSignal (quietLevel, 0.1);
        processInBlocks (processor, quietSignal);

        return quietSignal;
    };
    const auto unchangedSignal = render (VParameter::crushEnable, crushOn);

    REQUIRE (render (parameter, value) != unchangedSignal);
}

TEST_CASE ("Both channels sound the same if their inputs are the same", "[processor]")
{
    constexpr auto halfMix = 50.0f;

    ValentineAudioProcessor processor;
    setParameter (processor, VParameter::crushEnable, 1.0f);
    setParameter (processor, VParameter::dryWet, halfMix);
    prepareProcessor (processor);

    auto output = makeSineSignal (1000.0, 0.5f, 0.5);
    processInBlocks (processor, output);

    auto* const* channels = output.getArrayOfWritePointers();
    const juce::AudioBuffer<float> left (channels, 1, output.getNumSamples());
    const juce::AudioBuffer<float> right (channels + 1, 1, output.getNumSamples());
    REQUIRE (largestDifference (left, right) < largestInaudibleDifference);
}
