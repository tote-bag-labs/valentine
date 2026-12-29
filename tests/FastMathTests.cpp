// 2026 Tote Bag Labs

#include "tote_bag/utils/fast_math.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <cmath>

using namespace tote_bag;

namespace
{
constexpr auto numSteps = 100000;

template <typename FloatType, typename Function, typename Reference>
double largestError (FloatType lowest,
                     FloatType highest,
                     Function function,
                     Reference reference)
{
    auto largest = 0.0;

    for (int step = 0; step <= numSteps; ++step)
    {
        const auto proportion = static_cast<FloatType> (step) / numSteps;
        const auto input = lowest + (highest - lowest) * proportion;
        const auto error =
            static_cast<double> (function (input)) - reference (double {input});
        largest = std::max (largest, std::abs (error));
    }

    return largest;
}
} // namespace

TEST_CASE ("fast_math::log matches the standard library", "[fast math]")
{
    const auto exponent = GENERATE (range (-20, 21));
    const auto lowest = std::ldexp (1.0, exponent);
    CAPTURE (lowest);

    const auto reference = [] (double input) { return std::log (input); };

    REQUIRE (largestError (lowest, 2.0 * lowest, fast_math::log, reference) < 1.0e-13);
}

TEST_CASE ("fast_math::log2 matches the standard library", "[fast math]")
{
    const auto exponent = GENERATE (range (-66, 31));
    const auto lowest = std::ldexp (1.0f, exponent);
    CAPTURE (lowest);

    const auto reference = [] (double input) { return std::log2 (input); };

    REQUIRE (largestError (lowest, 2.0f * lowest, fast_math::log2, reference) < 5.0e-6);
}

TEST_CASE ("fast_math::exp2 matches the standard library", "[fast math]")
{
    const auto exponent = GENERATE (range (-120, 121));
    const auto lowest = static_cast<float> (exponent);
    CAPTURE (lowest);

    const auto reference = [] (double input) { return std::exp2 (input); };
    const auto largestAcceptedError = 5.0e-7 * std::exp2 (exponent + 1.0);

    REQUIRE (largestError (lowest, lowest + 1.0f, fast_math::exp2, reference)
             < largestAcceptedError);
}

TEST_CASE ("fast_math::tanh matches the standard library", "[fast math]")
{
    const auto highest = GENERATE (0.001f, 0.3f, 20.0f, 1.0e9f);
    CAPTURE (highest);

    const auto reference = [] (double input) { return std::tanh (input); };
    const auto largestAcceptedError = 3.0e-7 * std::min (highest, 1.0f);

    REQUIRE (largestError (-highest, highest, fast_math::tanh, reference)
             < largestAcceptedError);
}
