#include "ProcessorTestHelpers.h"
#include "tote_bag/dsp/EnvelopeDetector.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE ("The envelope starts below a quiet signal after a reset",
           "[envelope][!shouldfail]")
{
    constexpr auto attackMilliseconds = 1.3;
    constexpr auto releaseMilliseconds = 350.0;
    constexpr auto inputDecibels = -20.0;

    EnvelopeDetector envelopeDetector (false);
    envelopeDetector.setTimeConstant (attackMilliseconds, true);
    envelopeDetector.setTimeConstant (releaseMilliseconds, false);
    envelopeDetector.setSampleRate (testSampleRate);
    envelopeDetector.reset();

    REQUIRE (envelopeDetector.processSampleDecoupledBranched (inputDecibels)
             <= inputDecibels);
}
