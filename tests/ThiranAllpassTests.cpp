// 2026 Tote Bag Labs

#include "tote_bag/utils/ThiranAllpass.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

TEST_CASE ("FirstOrderThiranAllpass has the impulse response of its delay", "[Thiran Allpass]")
{
    FirstOrderThiranAllpass<float> allpass;
    allpass.prepare (0.5f);
    allpass.reset();

    std::array<float, 3> buffer {1.0f, 0.0f, 0.0f};
    allpass.process (buffer.data(), buffer.size());

    REQUIRE_THAT (buffer[0], WithinRel (1.0f / 3.0f));
    REQUIRE_THAT (buffer[1], WithinRel (8.0f / 9.0f));
    REQUIRE_THAT (buffer[2], WithinRel (-8.0f / 27.0f));
}

TEST_CASE ("FirstOrderThiranAllpass forgets earlier input after a reset", "[Thiran Allpass]")
{
    FirstOrderThiranAllpass<float> allpass;
    allpass.prepare (0.5f);

    std::array<float, 1> impulse {1.0f};
    allpass.process (impulse.data(), impulse.size());

    allpass.reset();

    std::array<float, 1> silence {0.0f};
    allpass.process (silence.data(), silence.size());
    REQUIRE_THAT (silence[0], WithinAbs (0.0, 0.0));
}
