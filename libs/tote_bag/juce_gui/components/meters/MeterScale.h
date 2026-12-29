// 2026 Tote Bag Labs

#pragma once

#include "tote_bag/utils/tbl_math.hpp"

#include <algorithm>
#include <array>

namespace tote_bag
{

/** Maps decibels to a proportion of a meter's height, with more room where it matters. */
template <size_t NumPoints>
struct MeterScale
{
    float getProportion (float decibels) const
    {
        const auto decibelsOnScale =
            std::clamp (decibels, decibelPoints.front(), decibelPoints.back());

        return math::piecewiseRemap (decibelPoints, proportions, decibelsOnScale);
    }

    std::array<float, NumPoints> decibelPoints;
    std::array<float, NumPoints> proportions;
};

/** From the bottom of the bar up. */
inline constexpr MeterScale<10> kLevelScale {
    {-60.0f, -48.0f, -36.0f, -24.0f, -18.0f, -12.0f, -6.0f, -3.0f, 0.0f, 6.0f},
    {0.0f, 0.07f, 0.18f, 0.36f, 0.48f, 0.62f, 0.77f, 0.85f, 0.925f, 1.0f}};

/** From the top of the bar down. */
inline constexpr MeterScale<6> kGainReductionScale {
    {0.0f, 3.0f, 6.0f, 12.0f, 20.0f, 30.0f},
    {0.0f, 0.18f, 0.34f, 0.58f, 0.8f, 1.0f}};

} // namespace tote_bag
