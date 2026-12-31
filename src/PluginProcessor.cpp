/*
  ==============================================================================

    This file was auto-generated!

    It contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

#include "tote_bag/utils/tbl_math.hpp"

//==============================================================================

namespace detail
{
inline constexpr float kNeg6dbGain = 0.5011872336f;
inline constexpr int kOversampleFactor = 2;
inline constexpr float kDownSampleRate = 27500.0f;
inline constexpr double kDryWetRampLength = .10;
inline constexpr double kBypassRampLength = .01;

/** 120 dB above full scale, which no real signal reaches. With every gain at its maximum,
 *  the squares of the values that follow from it still fit into a float.
 */
inline constexpr float kMaximumInputLevel = 1.0e6f;

/** A sample that is not finite, or that overflows later, would stay in the state of the
 *  filters and the envelope.
 */
inline void limitInputSamples (juce::AudioBuffer<float>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer (channel);

        for (int sampleIndex = 0; sampleIndex < buffer.getNumSamples(); ++sampleIndex)
        {
            const auto sample = samples[sampleIndex];
            samples[sampleIndex] =
                std::isfinite (sample)
                    ? std::clamp (sample, -kMaximumInputLevel, kMaximumInputLevel)
                    : 0.0f;
        }
    }
}

/** Returns a juce::String for a given value, with
 *  the level of precision adjusted based on the value
 *  size.
 */
inline juce::String getPrecisionAdjustedValueString (float value)
{
    const auto absValue = std::abs (value);

    if (absValue < 10.0f)
    {
        return juce::String (absValue < .001 ? 0.0f : value, 2);
    }
    if (absValue < 100.0f)
    {
        return juce::String (value, 1);
    }
    return juce::String (juce::roundToInt (value));
}

inline std::function<juce::String (float, int)>
    makeStringFromValueFunction (VParameter param)
{
    if ((param == VParameter::attack) || (param == VParameter::release)
        || (param == VParameter::inputGain) || (param == VParameter::makeupGain))
    {
        return [] (float value, int) { return getPrecisionAdjustedValueString (value); };
    }
    if (param == VParameter::ratio)
    {
        return [] (float value, int) {
            const auto absValue = std::abs (value);

            if (absValue >= FFCompParameterMax[static_cast<size_t> (VParameter::ratio)])
            {
                return juce::String (juce::CharPointer_UTF8 ("∞"));
            }
            return getPrecisionAdjustedValueString (value);
        };
    }
    else
    {
        return [] (float value, int) { return juce::String (juce::roundToInt (value)); };
    }
}
} // namespace detail

ValentineAudioProcessor::ValentineAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor (BusesProperties()
    #if !JucePlugin_IsMidiEffect
        #if !JucePlugin_IsSynth
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        #endif
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
    #endif
                          )
    , treeState (*this, nullptr, "PARAMETER", createParameterLayout())
    , presetManager (this, tote_bag::valentine::parameterID (VParameter::bypass))
#endif
{
    initializeDSP();

    for (size_t parameterIndex = 0; parameterIndex < parameterValues.size();
         ++parameterIndex)
    {
        const auto& parameterID = tote_bag::valentine::parameterID (parameterIndex);
        parameterValues[parameterIndex] = treeState.getRawParameterValue (parameterID);
    }
}

//==============================================================================

juce::AudioProcessorValueTreeState::ParameterLayout
    ValentineAudioProcessor::createParameterLayout()
{
    using namespace tote_bag;

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    for (size_t i = 0; i < numParams; ++i)
    {
        const auto paramType = static_cast<VParameter> (i);

        if (paramType == VParameter::bypass || paramType == VParameter::outputClipEnable
            || paramType == VParameter::crushEnable
            || paramType == VParameter::saturateEnable)
        {
            const bool defaultValue = FFCompParameterDefaults[i] > 0.5f;

            params.push_back (std::make_unique<juce::AudioParameterBool> (
                juce::ParameterID {valentine::parameterID (i), ValentineParameterVersion},
                FFCompParameterLabel()[i],
                defaultValue));
        }
        else
        {
            auto rangeToUse =
                juce::NormalisableRange<float> (FFCompParameterMin[i],
                                                FFCompParameterMax[i],
                                                FFCompParameterIncrement[i]);
            rangeToUse.setSkewForCentre (FFCompParamCenter[i]);

            auto stringFromValue = detail::makeStringFromValueFunction (paramType);

            params.push_back (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID {valentine::parameterID (i), ValentineParameterVersion},
                FFCompParameterLabel()[i],
                rangeToUse,
                FFCompParameterDefaults[i],
                VParameterUnit()[i],
                juce::AudioProcessorParameter::genericParameter,
                std::move (stringFromValue),
                nullptr));
        }
    }

    return {params.begin(), params.end()};
}

//==============================================================================

const juce::String ValentineAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool ValentineAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool ValentineAudioProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool ValentineAudioProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double ValentineAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int ValentineAudioProcessor::getNumPrograms()
{
    return 1; // NB: some hosts don't cope very well if you tell them there are 0 programs,
        // so this should be at least 1, even if you're not really implementing programs.
}

int ValentineAudioProcessor::getCurrentProgram()
{
    return 0;
}

void ValentineAudioProcessor::setCurrentProgram (int)
{
}

const juce::String ValentineAudioProcessor::getProgramName (int)
{
    return {};
}

void ValentineAudioProcessor::changeProgramName (int, const juce::String&)
{
}

//==============================================================================
void ValentineAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto oversampleMultiplier =
        static_cast<int> (pow (2, detail::kOversampleFactor));

    // Chunks of 0 samples would never reach the end of a block.
    const auto maximumChunkLength = std::max (1, samplesPerBlock);

    processBuffer.setSize (2, maximumChunkLength);
    processBuffer.clear();

    updateParameters();
    currentGain = compressValue;
    currentMakeup = makeupValue;

    ffCompressor->setSampleRate (sampleRate * oversampleMultiplier);
    ffCompressor->setMaximumSamplesPerBlock (maximumChunkLength * oversampleMultiplier);
    ffCompressor->setOversampleMultiplier (oversampleMultiplier);

    oversampler->initProcessing (static_cast<size_t> (maximumChunkLength));

    saturator->reset (sampleRate * oversampleMultiplier);
    boundedSaturator->reset (sampleRate * oversampleMultiplier);
    simpleZOH->setParams (static_cast<float> (sampleRate / detail::kDownSampleRate));

    updateLatencyCompensation (true);

    dryWet.reset (sampleRate, detail::kDryWetRampLength);

    setBypassed (isParameterOn (VParameter::bypass));
    activeAmount.reset (sampleRate, detail::kBypassRampLength);

    inputMeterSource.setNumChannels (getTotalNumInputChannels());
    ffCompressor->setMeterSource (gainReductionMeterSource);
    outputMeterSource.setNumChannels (getTotalNumOutputChannels());

    reset();
}

void ValentineAudioProcessor::reset()
{
    resetProcessedSignal();
    cleanDelayLine.reset();
}

void ValentineAudioProcessor::resetProcessedSignal()
{
    simpleZOH->reset();
    oversampler->reset();
    ffCompressor->reset();
    saturator->clearBuffers();
    boundedSaturator->clearBuffers();
    processedDelayLine.reset();
}

void ValentineAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool ValentineAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    #if JucePlugin_IsMidiEffect
    ignoreUnused (layouts);
    return true;
    #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

            // This checks if the input layout matches the output layout
        #if !JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
        #endif

    return true;
    #endif
}
#endif

void ValentineAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                            juce::MidiBuffer&)
{
    processWithBypass (buffer, isParameterOn (VParameter::bypass));
}

void ValentineAudioProcessor::processWithBypass (juce::AudioBuffer<float>& buffer,
                                                 bool shouldBeBypassed)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();
    if (numSamples == 0)
    {
        return;
    }

    detail::limitInputSamples (buffer);

    updateParameters();
    updateLatencyCompensation (false);
    setBypassed (shouldBeBypassed);

    if (!isBypassed)
    {
        inputMeterSource.measure (buffer);
    }
    else
    {
        measureSilence (numSamples);
    }

    // A block may be larger than announced to prepareToPlay(). In VST3, such a block
    // overflows JUCE's ClientBufferMapperData before it gets here.
    const auto maximumChunkLength = processBuffer.getNumSamples();
    jassert (maximumChunkLength > 0);

    for (int chunkStart = 0; chunkStart < numSamples; chunkStart += maximumChunkLength)
    {
        const auto chunkLength = std::min (maximumChunkLength, numSamples - chunkStart);
        juce::AudioBuffer<float> chunk (buffer.getArrayOfWritePointers(),
                                        buffer.getNumChannels(),
                                        chunkStart,
                                        chunkLength);
        processChunk (chunk);
    }

    if (!isBypassed)
    {
        outputMeterSource.measure (buffer);
    }
}

void ValentineAudioProcessor::measureSilence (int numSamples)
{
    inputMeterSource.measureSilence (numSamples);
    outputMeterSource.measureSilence (numSamples);
    gainReductionMeterSource.measure (tote_bag::GainReductionMeterSource::kNoReduction);
}

void ValentineAudioProcessor::processChunk (juce::AudioBuffer<float>& buffer)
{
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();
    auto bufferSize = buffer.getNumSamples();
    auto currentSamplesPerBlock = bufferSize;

    // We need to prepare the process buffer first. The input buffer is delayed to account for
    // oversampling latency. Copying into the process buffer after this, then, would undo the
    // purpose of the delay: maintaining phase coherence between processed and unprocessed
    // signals.
    juce::AudioBuffer<float> processedChunk (processBuffer.getArrayOfWritePointers(),
                                             totalNumOutputChannels,
                                             currentSamplesPerBlock);
    for (auto channel = 0; channel < totalNumInputChannels; ++channel)
        processedChunk.copyFrom (channel,
                                 0,
                                 buffer.getReadPointer (channel),
                                 buffer.getNumSamples());

    prepareInputBuffer (buffer, totalNumInputChannels, totalNumOutputChannels);

    if (isFullyBypassed())
    {
        return;
    }

    // "Downsample" and Bitcrush processing
    if (isCrushOn)
    {
        simpleZOH->processBlock (processedChunk,
                                 currentSamplesPerBlock,
                                 totalNumOutputChannels);

        bitCrush->processBlock (processedChunk,
                                currentSamplesPerBlock,
                                totalNumOutputChannels);
    }
    else
    {
        simpleZOH->reset();
    }

    auto g = compressValue;
    for (int i = 0; i < totalNumOutputChannels; ++i)
        processedChunk.applyGainRamp (i, 0, bufferSize, currentGain, g);
    currentGain = g;

    // Upsample then do non-linear processing
    juce::dsp::AudioBlock<float> processBlock (processedChunk);
    juce::dsp::AudioBlock<float> highSampleRateBlock =
        oversampler->processSamplesUp (processBlock)
            .getSubsetChannelBlock (0, processBlock.getNumChannels());

    ffCompressor->process (highSampleRateBlock);

    saturator->processBlock (highSampleRateBlock);

    if (isClipOn)
    {
        boundedSaturator->processBlock (highSampleRateBlock);
    }

    // Delay processed signal to produce an integral delay amount. At the oversampled rate,
    // the audible range is low enough for the interpolation to leave its level alone.
    const auto blockLength = static_cast<int> (highSampleRateBlock.getNumSamples());
    for (int channel = 0; channel < totalNumOutputChannels; ++channel)
    {
        for (int sample = 0; sample < blockLength; ++sample)
        {
            const auto x = highSampleRateBlock.getSample (channel, sample);
            processedDelayLine.pushSample (channel, x);

            const auto delay =
                processedDelayTime[static_cast<size_t> (channel)].getNextValue();
            const auto y = processedDelayLine.popSample (channel, delay);
            highSampleRateBlock.setSample (channel, sample, y);
        }
    }

    oversampler->processSamplesDown (processBlock);

    // Apply Makeup
    auto m = makeupValue;
    for (int i = 0; i < totalNumOutputChannels; ++i)
    {
        processedChunk.applyGainRamp (i, 0, bufferSize, currentMakeup, m);
    }
    currentMakeup = m;

    // Get and apply mix
    for (int j = 0; j < currentSamplesPerBlock; ++j)
    {
        const auto isProcessedSignalSilent = samplesUntilProcessedSignal > 0;
        if (isProcessedSignalSilent)
        {
            --samplesUntilProcessedSignal;
        }

        const auto currentActiveAmount =
            isProcessedSignalSilent ? 0.0f : activeAmount.getNextValue();
        const auto currentMix = dryWet.getNextValue() * currentActiveAmount;

        for (int i = 0; i < totalNumOutputChannels; ++i)
        {
            auto processed = processedChunk.getSample (i, j);
            auto unprocessed = buffer.getSample (i, j);

            buffer.setSample (i,
                              j,
                              currentMix * processed + (1.0f - currentMix) * unprocessed);
        }
    }
}

void ValentineAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer,
                                                    juce::MidiBuffer&)
{
    processWithBypass (buffer, true);
}

void ValentineAudioProcessor::setBypassed (bool shouldBeBypassed)
{
    if (isFullyBypassed() && !shouldBeBypassed)
    {
        resetProcessedSignal();
        samplesUntilProcessedSignal = cleanBufferDelay;
    }

    isBypassed = shouldBeBypassed;
    activeAmount.setTargetValue (isBypassed ? 0.0f : 1.0f);
}

bool ValentineAudioProcessor::isFullyBypassed() const
{
    return isBypassed && !activeAmount.isSmoothing();
}

void ValentineAudioProcessor::prepareInputBuffer (juce::AudioBuffer<float>& buffer,
                                                  const int numInputChannels,
                                                  const int numOutputChannels)
{
    for (auto i = numInputChannels; i < numOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    const auto numSamples = buffer.getNumSamples();
    for (int channel = 0; channel < numOutputChannels; ++channel)
    {
        for (int sample = 0; sample < numSamples; ++sample)
        {
            const auto x = buffer.getSample (channel, sample);
            cleanDelayLine.pushSample (channel, x);

            const auto y = cleanDelayLine.popSample (channel, cleanBufferDelay);
            buffer.setSample (channel, sample, y);
        }
    }
}

//==============================================================================
bool ValentineAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* ValentineAudioProcessor::createEditor()
{
    return new ValentineAudioProcessorEditor (*this);
}

//==============================================================================

float ValentineAudioProcessor::getParameterValue (VParameter parameter) const
{
    return parameterValues[getParameterIndex (parameter)]->load();
}

bool ValentineAudioProcessor::isParameterOn (VParameter parameter) const
{
    return getParameterValue (parameter) > 0.5f;
}

void ValentineAudioProcessor::updateParameters()
{
    const auto bitCrushIndex = getParameterIndex (VParameter::bitCrush);
    bitCrush->setParams (juce::jmap (getParameterValue (VParameter::bitCrush),
                                     FFCompParameterMin[bitCrushIndex],
                                     FFCompParameterMax[bitCrushIndex],
                                     kMaxBits,
                                     kMinBits));

    const auto saturateIndex = getParameterIndex (VParameter::saturation);
    saturator->setParams (juce::jmap (getParameterValue (VParameter::saturation),
                                      FFCompParameterMin[saturateIndex],
                                      FFCompParameterMax[saturateIndex],
                                      kMinSaturationGain,
                                      kMaxSaturationGain));

    ffCompressor->setAttack (getParameterValue (VParameter::attack));
    ffCompressor->setRelease (getParameterValue (VParameter::release));

    const auto ratioParameterValue = getParameterValue (VParameter::ratio);
    const auto ratioValue =
        ratioParameterValue >= kRatioParameterMax ? kRatioMax : ratioParameterValue;
    ffCompressor->setRatio (ratioValue);

    const auto kneeValue = tote_bag::math::piecewiseRemap (kRatioControlPoints,
                                                           kKneeControlPoints,
                                                           ratioValue);
    ffCompressor->setKnee (kneeValue);

    const auto thresholdValue = tote_bag::math::piecewiseRemap (kRatioControlPoints,
                                                                kThresholdControlPoints,
                                                                ratioValue);
    ffCompressor->setThreshold (thresholdValue);

    compressValue =
        juce::Decibels::decibelsToGain (getParameterValue (VParameter::inputGain));
    makeupValue =
        juce::Decibels::decibelsToGain (getParameterValue (VParameter::makeupGain));
    dryWet.setTargetValue (getParameterValue (VParameter::dryWet) * .01f);

    isCrushOn = isParameterOn (VParameter::crushEnable);
    isClipOn = isParameterOn (VParameter::outputClipEnable);
    isSaturateOn = isParameterOn (VParameter::saturateEnable);
    saturator->setEnabled (isSaturateOn);
}

//==============================================================================
void ValentineAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.

    auto state = treeState.copyState();

    auto currentPresetName = presetManager.getCurrentPresetName();

    if (currentPresetName.isNotEmpty())
        state.setProperty (juce::Identifier ("PresetName"), currentPresetName, nullptr);

    std::unique_ptr<juce::XmlElement> xml (state.createXml());

    copyXmlToBinary (*xml, destData);
}

static void removeNonFiniteValues (juce::ValueTree& state)
{
    const juce::Identifier valueID ("value");

    for (auto parameter : state)
    {
        if (!std::isfinite (static_cast<float> (parameter[valueID])))
        {
            parameter.removeProperty (valueID, nullptr);
        }
    }
}

void ValentineAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));

    if (xmlState.get() != nullptr)
    {
        if (xmlState->hasTagName (treeState.state.getType()))
        {
            auto newTree = juce::ValueTree::fromXml (*xmlState);

            auto presetID = juce::Identifier ("PresetName");
            if (newTree.hasProperty (presetID))
            {
                presetManager.setLastChosenPresetName (
                    newTree.getPropertyAsValue ("PresetName", nullptr).toString());
                newTree.removeProperty (presetID, nullptr);
            }

            removeNonFiniteValues (newTree);

            treeState.replaceState (newTree);
        }
    }
}

//==============================================================================

void ValentineAudioProcessor::initializeDSP()
{
    ffCompressor = std::make_unique<Compressor> (false);

    saturator =
        std::make_unique<Saturation> (Saturation::Type::inverseHyperbolicSineInterp, .6f);

    boundedSaturator = std::make_unique<Saturation> (Saturation::Type::hyperbolicTangent);
    boundedSaturator->setParams (detail::kNeg6dbGain);

    oversampler =
        std::make_unique<Oversampling> (2,
                                        detail::kOversampleFactor,
                                        Oversampling::filterHalfBandFIREquiripple);
    simpleZOH = std::make_unique<SimpleZOH>();
    bitCrush = std::make_unique<Bitcrusher>();
}

//==============================================================================

// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ValentineAudioProcessor();
}

//==============================================================================

void ValentineAudioProcessor::updateLatencyCompensation (bool init)
{
    const auto oversamplingFactor =
        static_cast<float> (oversampler->getOversamplingFactor());

    // First order ADAA delays by half a sample at the oversampled rate
    const auto maximumSaturatorLatency = 0.5f / oversamplingFactor;

    overSamplingLatency = oversampler->getLatencyInSamples();

    const auto maximumDelay = overSamplingLatency + maximumSaturatorLatency;
    cleanBufferDelay = static_cast<int> (std::ceil (maximumDelay));

    const auto numOutputChannels = getTotalNumOutputChannels();
    if (init)
    {
        // We report the maximum possible latency and adjust the delays
        // to maintain it
        setLatencySamples (cleanBufferDelay);

        juce::dsp::ProcessSpec delaySpec {getSampleRate(),
                                          static_cast<juce::uint32> (getBlockSize()),
                                          static_cast<juce::uint32> (numOutputChannels)};

        // The ramp of processedDelayTime can overshoot by a rounding error
        const auto maximumProcessBufferDelay =
            (cleanBufferDelay - overSamplingLatency) * oversamplingFactor;
        processedDelayLine.setMaximumDelayInSamples (
            static_cast<int> (maximumProcessBufferDelay) + 1);
        processedDelayLine.prepare (delaySpec);

        cleanDelayLine.setMaximumDelayInSamples (cleanBufferDelay);
        cleanDelayLine.prepare (delaySpec);
    }

    const auto currentSaturatorLatency = isSaturateOn ? maximumSaturatorLatency : 0.0f;
    const auto currentDelay = overSamplingLatency + currentSaturatorLatency;
    const auto processBufferDelay =
        (cleanBufferDelay - currentDelay) * oversamplingFactor;

    for (size_t channel = 0; channel < static_cast<size_t> (numOutputChannels); ++channel)
    {
        if (init)
        {
            processedDelayTime[channel].reset (getSampleRate() * oversamplingFactor,
                                               1.0f);
            processedDelayTime[channel].setCurrentAndTargetValue (processBufferDelay);
        }
        else
        {
            processedDelayTime[channel].setTargetValue (processBufferDelay);
        }
    }
}
