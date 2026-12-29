// 2026 Tote Bag Labs

#include "tote_bag/utils/LagrangeInterpolator.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>

using Catch::Matchers::WithinRel;

TEST_CASE ("doLagrangeInterpolation follows a parabola through three points", "[Lagrange Interpolator]")
{
    std::array<double, 3> x {0.0, 1.0, 3.0};
    std::array<double, 3> y {1.0, 2.0, 10.0};
    const auto order = static_cast<int> (x.size());

    REQUIRE_THAT (doLagrangeInterpolation (x.data(), y.data(), order, 2.0), WithinRel (5.0));
    REQUIRE_THAT (doLagrangeInterpolation (x.data(), y.data(), order, 3.0), WithinRel (10.0));
}
