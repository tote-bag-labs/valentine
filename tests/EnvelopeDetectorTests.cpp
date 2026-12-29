#include "CompressorTestHelpers.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE ("The envelope starts below a quiet signal after a reset", "[envelope]")
{
    constexpr auto inputDecibels = -20.0;

    EnvelopeDetector envelopeDetector (false);
    prepareEnvelopeDetector (envelopeDetector);

    REQUIRE (envelopeDetector.processSampleDecoupledBranched (inputDecibels)
             <= inputDecibels);
}
