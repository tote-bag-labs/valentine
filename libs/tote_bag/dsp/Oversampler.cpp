// 2026 Tote Bag Labs

#include "Oversampler.h"

#include <array>
#include <cstring>

namespace tote_bag
{

namespace
{
/** What juce::dsp::Oversampling asks of its filters at maximum quality. */
struct FilterDesign
{
    float transitionWidth;
    float stopbandDecibels;
};
constexpr FilterDesign kUpDesign {0.10f, -90.0f};
constexpr FilterDesign kDownDesign {0.12f, -75.0f};

/** Only the first stage has audible frequencies near its cutoff. */
constexpr auto kTransitionWidthScaleOfFirstStage = 0.5f;
constexpr auto kStopbandDecibelsPerStage = 10.0f;

/** Half of the samples that a stage filters are zeros it adds. */
constexpr auto kUpGain = 2.0f;
constexpr auto kDownGain = 1.0f;

float getTransitionWidth (const FilterDesign& design, int stageIndex)
{
    return stageIndex == 0 ? design.transitionWidth * kTransitionWidthScaleOfFirstStage
                           : design.transitionWidth;
}

float getStopbandDecibels (const FilterDesign& design, int stageIndex)
{
    return design.stopbandDecibels
           + kStopbandDecibelsPerStage * static_cast<float> (stageIndex);
}

using Vector = juce::dsp::SIMDRegister<float>;
constexpr auto kSamplesPerVector = static_cast<int> (Vector::size());

// Adding to a sum takes the CPU several cycles. With several sums, it can start on the next
// one in the meantime.
constexpr auto kVectorsPerBatch = 4;
constexpr auto kSamplesPerBatch = kVectorsPerBatch * kSamplesPerVector;

/** Reads from any address, unlike the functions of SIMDRegister. */
Vector loadVector (const float* samples)
{
    Vector vector;
    std::memcpy (&vector.value, samples, sizeof (vector.value));

    return vector;
}

void filterBatch (const std::vector<float>& coefficients,
                  int lastDelay,
                  const float* input,
                  float* output)
{
    std::array<Vector, kVectorsPerBatch> sums {};

    const auto numCoefficients = static_cast<int> (coefficients.size());
    for (int delay = 0; delay < numCoefficients; ++delay)
    {
        const Vector coefficient (coefficients[static_cast<size_t> (delay)]);
        const auto* newerSamples = input - delay;
        const auto* olderSamples = input - lastDelay + delay;

        for (int index = 0; index < kVectorsPerBatch; ++index)
        {
            const auto offset = index * kSamplesPerVector;
            const auto samples =
                loadVector (newerSamples + offset) + loadVector (olderSamples + offset);

            // On ARM, the compiler fuses the product and the sum in the filter of
            // juce::dsp::Oversampling, which rounds once less. multiplyAdd() does the same.
            // Where the channels nearly cancel, the compressor magnifies other rounding.
            auto& sum = sums[static_cast<size_t> (index)];
            sum = Vector::multiplyAdd (sum, coefficient, samples);
        }
    }

    for (int index = 0; index < kVectorsPerBatch; ++index)
    {
        const auto& sum = sums[static_cast<size_t> (index)];
        std::memcpy (output + index * kSamplesPerVector, &sum.value, sizeof (sum.value));
    }
}

float filterOneSample (const std::vector<float>& coefficients,
                       int lastDelay,
                       const float* input)
{
    Vector sum {};

    const auto numCoefficients = static_cast<int> (coefficients.size());
    for (int delay = 0; delay < numCoefficients; ++delay)
    {
        const Vector coefficient (coefficients[static_cast<size_t> (delay)]);
        const Vector samples (input[-delay] + input[delay - lastDelay]);

        // With plain floats, the compiler could round differently from filterBatch(). The
        // sound would then depend on the block size.
        sum = Vector::multiplyAdd (sum, coefficient, samples);
    }

    return sum.get (0);
}

void interleave (const float* evenSamples,
                 const float* oddSamples,
                 float gainOfOddSamples,
                 float* output,
                 int numPairs)
{
    for (int index = 0; index < numPairs; ++index)
    {
        output[2 * index] = evenSamples[index];
        output[2 * index + 1] = gainOfOddSamples * oddSamples[index];
    }
}

void deinterleave (const float* input,
                   float* evenSamples,
                   float* oddSamples,
                   int numPairs)
{
    for (int index = 0; index < numPairs; ++index)
    {
        evenSamples[index] = input[2 * index];
        oddSamples[index] = input[2 * index + 1];
    }
}
} // namespace

//==============================================================================

Oversampler::HalfBandFilter::HalfBandFilter (float transitionWidth,
                                             float stopbandDecibels,
                                             float gain)
{
    const auto design =
        juce::dsp::FilterDesign<float>::designFIRLowpassHalfBandEquirippleMethod (
            transitionWidth,
            stopbandDecibels);
    const auto* coefficients = design->getRawCoefficients();

    order = static_cast<int> (design->getFilterOrder());
    const auto centerIndex = order / 2;
    jassert (centerIndex % 2 == 1);

    centerCoefficient = gain * coefficients[centerIndex];
    for (int index = 0; index < centerIndex; index += 2)
    {
        outerCoefficients.push_back (gain * coefficients[index]);
    }
}

int Oversampler::HalfBandFilter::getOrder() const
{
    return order;
}

int Oversampler::HalfBandFilter::getCenterDelay() const
{
    return order / 4;
}

float Oversampler::HalfBandFilter::getCenterCoefficient() const
{
    return centerCoefficient;
}

void Oversampler::HalfBandFilter::applyOuterCoefficients (const float* input,
                                                          float* output,
                                                          int numSamples) const
{
    const auto lastDelay = order / 2;
    auto start = 0;

    for (; start + kSamplesPerBatch <= numSamples; start += kSamplesPerBatch)
    {
        filterBatch (outerCoefficients, lastDelay, input + start, output + start);
    }
    for (; start < numSamples; ++start)
    {
        output[start] = filterOneSample (outerCoefficients, lastDelay, input + start);
    }
}

//==============================================================================

Oversampler::Stage::Stage (int stageIndex)
    : upFilter (getTransitionWidth (kUpDesign, stageIndex),
                getStopbandDecibels (kUpDesign, stageIndex),
                kUpGain)
    , downFilter (getTransitionWidth (kDownDesign, stageIndex),
                  getStopbandDecibels (kDownDesign, stageIndex),
                  kDownGain)
{
}

void Oversampler::Stage::prepare (int numChannels, int maximumBlockLength)
{
    histories.resize (static_cast<size_t> (numChannels));
    for (auto& history : histories)
    {
        history.input.prepare (upFilter.getOrder() / 2, maximumBlockLength);
        history.evenSamples.prepare (downFilter.getOrder() / 2, maximumBlockLength);
        history.oddSamples.prepare (downFilter.getCenterDelay() + 1, maximumBlockLength);
    }

    filteredSamples.resize (static_cast<size_t> (maximumBlockLength));
    upsampled.setSize (numChannels, 2 * maximumBlockLength);
}

void Oversampler::Stage::reset()
{
    for (auto& history : histories)
    {
        history.input.reset();
        history.evenSamples.reset();
        history.oddSamples.reset();
    }
}

juce::dsp::AudioBlock<float>
    Oversampler::Stage::processSamplesUp (juce::dsp::AudioBlock<float> input)
{
    const auto numSamples = static_cast<int> (input.getNumSamples());

    for (size_t channel = 0; channel < input.getNumChannels(); ++channel)
    {
        const auto* samples =
            histories[channel].input.addBlock (input.getChannelPointer (channel),
                                               numSamples);
        upFilter.applyOuterCoefficients (samples, filteredSamples.data(), numSamples);

        interleave (filteredSamples.data(),
                    samples - upFilter.getCenterDelay(),
                    upFilter.getCenterCoefficient(),
                    upsampled.getWritePointer (static_cast<int> (channel)),
                    numSamples);
    }

    return getUpsampled (input.getNumChannels(), 2 * input.getNumSamples());
}

void Oversampler::Stage::processSamplesDown (juce::dsp::AudioBlock<float> output)
{
    const auto numSamples = static_cast<int> (output.getNumSamples());
    const auto centerCoefficient = downFilter.getCenterCoefficient();

    for (size_t channel = 0; channel < output.getNumChannels(); ++channel)
    {
        const auto* input = upsampled.getReadPointer (static_cast<int> (channel));
        auto* evenSamples = histories[channel].evenSamples.startBlock (numSamples);
        auto* oddSamples = histories[channel].oddSamples.startBlock (numSamples);
        deinterleave (input, evenSamples, oddSamples, numSamples);

        auto* samples = output.getChannelPointer (channel);
        downFilter.applyOuterCoefficients (evenSamples, samples, numSamples);

        // Each odd sample is newer than its even neighbor and has to wait one sample more.
        const auto* delayed = oddSamples - downFilter.getCenterDelay() - 1;
        for (int index = 0; index < numSamples; ++index)
        {
            samples[index] += centerCoefficient * delayed[index];
        }
    }
}

juce::dsp::AudioBlock<float> Oversampler::Stage::getUpsampled (size_t numChannels,
                                                               size_t numSamples)
{
    const juce::dsp::AudioBlock<float> wholeBuffer (upsampled);
    const auto usedChannels = wholeBuffer.getSubsetChannelBlock (0, numChannels);

    return usedChannels.getSubBlock (0, numSamples);
}

float Oversampler::Stage::getLatencyInSamples() const
{
    return static_cast<float> (upFilter.getOrder() + downFilter.getOrder()) / 2.0f;
}

//==============================================================================

Oversampler::Oversampler (int numStages)
{
    for (int stageIndex = 0; stageIndex < numStages; ++stageIndex)
    {
        stages.emplace_back (stageIndex);
    }
}

void Oversampler::prepare (int numChannels, int maximumBlockLength)
{
    for (auto& stage : stages)
    {
        stage.prepare (numChannels, maximumBlockLength);
        maximumBlockLength *= 2;
    }
}

void Oversampler::reset()
{
    for (auto& stage : stages)
    {
        stage.reset();
    }
}

juce::dsp::AudioBlock<float>
    Oversampler::processSamplesUp (juce::dsp::AudioBlock<float> input)
{
    auto block = input;
    for (auto& stage : stages)
    {
        block = stage.processSamplesUp (block);
    }

    return block;
}

void Oversampler::processSamplesDown (juce::dsp::AudioBlock<float> output)
{
    for (auto stageIndex = stages.size() - 1; stageIndex > 0; --stageIndex)
    {
        const auto numSamples = output.getNumSamples() << stageIndex;
        auto& stageBelow = stages[stageIndex - 1];
        const auto blockBelow =
            stageBelow.getUpsampled (output.getNumChannels(), numSamples);
        stages[stageIndex].processSamplesDown (blockBelow);
    }

    stages.front().processSamplesDown (output);
}

int Oversampler::getOversamplingFactor() const
{
    return 1 << stages.size();
}

float Oversampler::getLatencyInSamples() const
{
    auto latency = 0.0f;
    auto rateFactor = 1.0f;

    for (const auto& stage : stages)
    {
        rateFactor *= 2.0f;
        latency += stage.getLatencyInSamples() / rateFactor;
    }

    return latency;
}

} // namespace tote_bag
