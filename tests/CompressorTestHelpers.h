// 2026 Tote Bag Labs

#pragma once

#include "ProcessorTestHelpers.h"
#include "tote_bag/dsp/Compressor.h"

struct CompressorCurve
{
    float ratio;
    float knee;
    float threshold;
};

inline constexpr CompressorCurve softCurve {4.0f, 6.0f, -18.0f};

inline constexpr auto testAttackMilliseconds = 1.3f;
inline constexpr auto testReleaseMilliseconds = 350.0f;

inline void prepareEnvelopeDetector (EnvelopeDetector& envelopeDetector)
{
    envelopeDetector.setTimeConstant (testAttackMilliseconds, true);
    envelopeDetector.setTimeConstant (testReleaseMilliseconds, false);
    envelopeDetector.setSampleRate (testSampleRate);
    envelopeDetector.reset();
}

inline void setCurve (Compressor& compressor, const CompressorCurve& curve)
{
    compressor.setRatio (curve.ratio);
    compressor.setKnee (curve.knee);
    compressor.setThreshold (curve.threshold);
}

inline void prepareCompressor (Compressor& compressor,
                               const CompressorCurve& curve,
                               int samplesPerBlock = testSamplesPerBlock)
{
    compressor.setAttack (testAttackMilliseconds);
    compressor.setRelease (testReleaseMilliseconds);
    setCurve (compressor, curve);
    compressor.setSampleRate (testSampleRate);
    compressor.setMaximumSamplesPerBlock (samplesPerBlock);
    compressor.reset();
}
