/*
  ==============================================================================

    AudioHelpers.h
    Created: 2 Sep 2019 10:57:34am
    Author:  dev

  ==============================================================================
*/

#pragma once

#include "tote_bag/utils/type_helpers.hpp"

#include <algorithm>
#include <cmath>

namespace tote_bag
{
namespace audio_helpers
{

inline float linearInterp (float x1, float x2, float frac)
{
    return (1.0f - frac) * x1 + frac * x2;
}

template <typename FloatType>
constexpr std::pair<FloatType, FloatType> coshRange()
{
    // Copilot spat these ranges out (!) when I started typing them.
    // I had loosely figured out the ranges to be
    // +- 710.0 and +- 88.0 for double and float respectively.
    if constexpr (std::is_same<FloatType, double>::value)
    {
        return { -710.0, 710.0 };
    }
    else if constexpr (std::is_same<FloatType, float>::value)
    {
        return { -88.0f, 88.0f };
    }
    else
    {
        static_assert (type_helpers::dependent_false<FloatType>::value, "ClampedCosh only supports float types");
    }
}

/** Returns cosh(x), clamping input beforehand to prevent overflow.
    The bounds used are found by brute force: e.g. running std::cosh with values
    increasing until overflow occurs. I am assuming here that this is well
    above the values we would expect to see in "reasonable" use, but
    it has yet to be verified. A more sophisticated approach may be needed
    if aliasing becomes an issue.
 */
template <typename FloatType>
inline FloatType clampedCosh (FloatType x)
{
    const auto [min, max] = coshRange<FloatType>();

    return std::cosh (std::clamp (x, min, max));
}

} // namespace audio_helpers
} // namespace tote_bag
