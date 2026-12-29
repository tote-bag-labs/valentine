// 2026 Tote Bag Labs

#include "tote_bag/utils/CircularBuffer.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

TEST_CASE ("CircularBuffer reads delayed samples after it wraps", "[Circular Buffer]")
{
    constexpr auto longestDelay = 3;

    CircularBuffer<float> circularBuffer;
    circularBuffer.setSize (longestDelay);

    for (const auto sample : {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f})
        circularBuffer.writeBuffer (sample);

    SECTION ("A delay of 0 is the last written sample")
    {
        REQUIRE_THAT (circularBuffer.readBuffer (0, true), WithinRel (6.0f));
        REQUIRE_THAT (circularBuffer.readBuffer (longestDelay, true), WithinRel (3.0f));
    }

    SECTION ("A delay of 0 is the sample about to be written")
    {
        REQUIRE_THAT (circularBuffer.readBuffer (1, false), WithinRel (6.0f));
        REQUIRE_THAT (circularBuffer.readBuffer (longestDelay, false), WithinRel (4.0f));
    }
}

TEST_CASE ("CircularBuffer is silent after a reset", "[Circular Buffer]")
{
    CircularBuffer<float> circularBuffer;
    circularBuffer.setSize (1);
    circularBuffer.writeBuffer (1.0f);

    circularBuffer.reset();

    REQUIRE_THAT (circularBuffer.readBuffer (0, true), WithinAbs (0.0, 0.0));
}
