// 2026 Tote Bag Labs

#include "tote_bag/utils/dsp_utils.hpp"

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <limits>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

TEMPLATE_TEST_CASE ("checkUnderflow zeroes only values below epsilon",
                    "[DSP Utils]",
                    float,
                    double)
{
    constexpr auto epsilon = std::numeric_limits<TestType>::epsilon();
    const auto sign = GENERATE (TestType (1), TestType (-1));

    auto tooSmall = sign * epsilon / 2;
    tote_bag::dsp_utils::checkUnderflow (tooSmall);
    REQUIRE_THAT (tooSmall, WithinAbs (0.0, 0.0));

    auto largeEnough = sign * epsilon;
    tote_bag::dsp_utils::checkUnderflow (largeEnough);
    REQUIRE_THAT (largeEnough, WithinRel (sign * epsilon));
}

TEST_CASE ("SimpleOnePole approaches a constant input by its coefficient", "[DSP Utils]")
{
    tote_bag::dsp_utils::SimpleOnePole<float> onePole;
    onePole.prepare (0.25f);
    onePole.reset();

    REQUIRE_THAT (onePole.processSample (1.0f), WithinRel (0.75f));
    REQUIRE_THAT (onePole.processSample (1.0f), WithinRel (0.9375f));
}

TEST_CASE ("SimpleOnePole starts from silence without a reset", "[DSP Utils]")
{
    tote_bag::dsp_utils::SimpleOnePole<float> onePole;
    onePole.prepare (0.25f);

    REQUIRE_THAT (onePole.processSample (0.0f), WithinAbs (0.0, 0.0));
}

TEST_CASE ("SimpleOnePole forgets earlier input after a reset", "[DSP Utils]")
{
    tote_bag::dsp_utils::SimpleOnePole<float> onePole;
    onePole.prepare (0.25f);
    onePole.reset();
    onePole.processSample (1.0f);

    onePole.reset();

    REQUIRE_THAT (onePole.processSample (0.0f), WithinAbs (0.0, 0.0));
}

TEST_CASE ("min and max order two values", "[DSP Utils]")
{
    const auto [smaller, larger] = GENERATE (table<float, float> (
        {{1.0f, 2.0f}, {-2.0f, -1.0f}, {-1.0f, 2.0f}, {1.5f, 1.5f}}));

    REQUIRE_THAT (tote_bag::dsp_utils::min (smaller, larger), WithinRel (smaller));
    REQUIRE_THAT (tote_bag::dsp_utils::min (larger, smaller), WithinRel (smaller));
    REQUIRE_THAT (tote_bag::dsp_utils::max (smaller, larger), WithinRel (larger));
    REQUIRE_THAT (tote_bag::dsp_utils::max (larger, smaller), WithinRel (larger));
}

TEST_CASE ("fastClip limits a value to the range", "[DSP Utils]")
{
    static constexpr auto minimum = -0.5f;
    static constexpr auto maximum = 1.0f;
    const auto [input, expected] = GENERATE (
        table<float, float> ({{-2.0f, minimum}, {0.25f, 0.25f}, {3.0f, maximum}}));

    REQUIRE_THAT (tote_bag::dsp_utils::fastClip (input, minimum, maximum),
                  WithinRel (expected));
}

TEST_CASE ("Next power of two", "[DSP Utils]")
{
    // Finds the next power of two for given input
    const int nextPower = tote_bag::dsp_utils::nextPow2 (200);
    REQUIRE (nextPower == 256);
}

TEST_CASE ("nextPow2 returns every power of two unchanged", "[DSP Utils]")
{
    const auto exponent = GENERATE (range (0, 31));
    const auto powerOfTwo = 1 << exponent;

    REQUIRE (tote_bag::dsp_utils::nextPow2 (powerOfTwo) == powerOfTwo);
}
