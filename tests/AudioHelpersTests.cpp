//
//  AudioHelpersTests.cpp
//  Valentine
//
//  Created by Jose Diaz on 19.03.23.
//

#include "tote_bag/dsp/AudioHelpers.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cmath>

TEST_CASE ("Clamped cosh won't blow up", "[Audio Helpers]")
{
    // cosh will overflow floats at ~71.0f
    const auto floatResult = tote_bag::audio_helpers::clampedCosh (750.0f);

    REQUIRE (std::fpclassify (floatResult) == FP_NORMAL);

    // cosh will overflow doubles at ~710.0
    const auto doubleResult = tote_bag::audio_helpers::clampedCosh (750.0);

    REQUIRE (std::fpclassify (doubleResult) == FP_NORMAL);
}
