// 2026 Tote Bag Labs

#pragma once

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>

namespace tote_bag
{

/** Replacements for functions of the standard library that a loop calls for every sample.
 *
 *  They have no branches and call nothing, so the compiler can compute several values at
 *  once. Their error is far below what is audible.
 */
namespace fast_math
{

template <typename FloatType>
inline constexpr auto numMantissaBits = std::numeric_limits<FloatType>::digits - 1;

/** The bits of a number hold its exponent plus this. */
template <typename FloatType>
inline constexpr auto exponentBias = std::numeric_limits<FloatType>::max_exponent - 1;

template <typename FloatType, size_t NumCoefficients>
inline FloatType
    evaluatePolynomial (const std::array<FloatType, NumCoefficients>& coefficients,
                        FloatType input)
{
    auto sum = coefficients[NumCoefficients - 1];
    for (auto index = NumCoefficients - 1; index > 0; --index)
    {
        sum = sum * input + coefficients[index - 1];
    }

    return sum;
}

/** A positive number in two parts: mantissa * 2^(biasedExponent - exponentBias) */
template <typename FloatType, typename BitsType>
struct SplitNumber
{
    FloatType mantissa;
    BitsType biasedExponent;
};

/** Splits a number so that the mantissa lies between sqrt (0.5) and sqrt (2). */
template <typename BitsType, typename FloatType>
inline SplitNumber<FloatType, BitsType> splitNumber (FloatType input)
{
    constexpr auto mantissaMask = (BitsType {1} << numMantissaBits<FloatType>) -1;
    constexpr auto sqrtHalf = std::numbers::sqrt2_v<FloatType> / 2;
    constexpr auto bitsOfSqrtHalf = std::bit_cast<BitsType> (sqrtHalf);
    constexpr auto bitsOfOne = std::bit_cast<BitsType> (FloatType (1));

    const auto shiftedBits =
        std::bit_cast<BitsType> (input) + (bitsOfOne - bitsOfSqrtHalf);
    const auto mantissaBits = (shiftedBits & mantissaMask) + bitsOfSqrtHalf;

    return {std::bit_cast<FloatType> (mantissaBits),
            shiftedBits >> numMantissaBits<FloatType>};
}

template <typename FloatType, size_t NumCoefficients>
inline FloatType
    logOfMantissa (const std::array<FloatType, NumCoefficients>& coefficients,
                   FloatType mantissa)
{
    // log (x) = 2 * atanh ((x - 1) / (x + 1)), whose series converges fast around 1
    const auto ratio = (mantissa - FloatType (1)) / (mantissa + FloatType (1));
    return FloatType (2) * ratio * evaluatePolynomial (coefficients, ratio * ratio);
}

/** The natural logarithm of a positive number that is not denormal. */
inline double log (double input)
{
    constexpr std::array coefficients {1.0,
                                       1.0 / 3.0,
                                       1.0 / 5.0,
                                       1.0 / 7.0,
                                       1.0 / 9.0,
                                       1.0 / 11.0,
                                       1.0 / 13.0,
                                       1.0 / 15.0};

    const auto number = splitNumber<std::uint64_t> (input);

    // SSE and AVX2 cannot convert 64-bit integers, but these bits fit into the mantissa.
    constexpr auto twoTo52 = 4503599627370496.0;
    const auto exponentBits =
        number.biasedExponent | std::bit_cast<std::uint64_t> (twoTo52);
    const auto exponent =
        std::bit_cast<double> (exponentBits) - (twoTo52 + exponentBias<double>);

    return exponent * std::numbers::ln2 + logOfMantissa (coefficients, number.mantissa);
}

/** The logarithm to base 2 of a positive number that is not denormal. */
inline float log2 (float input)
{
    constexpr std::array coefficients {1.0f, 1.0f / 3.0f, 1.0f / 5.0f, 1.0f / 7.0f};

    const auto number = splitNumber<std::uint32_t> (input);
    const auto exponent =
        static_cast<std::int32_t> (number.biasedExponent) - exponentBias<float>;

    return static_cast<float> (exponent)
           + std::numbers::log2e_v<float> * logOfMantissa (coefficients, number.mantissa);
}

/** A power of 2 in two parts: 2^exponent = whole * (1 + fractionMinusOne) */
struct PowerOfTwo
{
    float whole;
    float fractionMinusOne;
};

/** Splits 2 to the power of an exponent between -126 and 127. */
inline PowerOfTwo splitPowerOfTwo (float exponent)
{
    constexpr std::array coefficients {1.0f,
                                       1.0f / 2.0f,
                                       1.0f / 6.0f,
                                       1.0f / 24.0f,
                                       1.0f / 120.0f,
                                       1.0f / 720.0f,
                                       1.0f / 5040.0f};

    // A float this large has no digits after the point, so adding it rounds. Its lowest
    // bits then hold the whole number.
    constexpr auto roundingOffset = 12582912.0f;
    const auto offsetExponent = exponent + roundingOffset;
    const auto wholeExponent = offsetExponent - roundingOffset;
    const auto fraction = (exponent - wholeExponent) * std::numbers::ln2_v<float>;
    const auto whole = std::bit_cast<float> (
        (std::bit_cast<std::uint32_t> (offsetExponent) + exponentBias<float>)
        << numMantissaBits<float>);

    return {whole, fraction * evaluatePolynomial (coefficients, fraction)};
}

/** 2 to the power of an exponent between -126 and 127. */
inline float exp2 (float exponent)
{
    const auto power = splitPowerOfTwo (exponent);
    return power.whole + power.whole * power.fractionMinusOne;
}

inline float tanh (float input)
{
    // Beyond this, the result rounds to 1.
    constexpr auto largestUsefulInput = 10.0f;

    const auto magnitude = std::abs (input);
    const auto limited = magnitude < largestUsefulInput ? magnitude : largestUsefulInput;

    // tanh (x) = (exp (2x) - 1) / (exp (2x) + 1). Close to zero, subtracting 1 from the
    // finished power would leave few digits.
    const auto power = splitPowerOfTwo (2.0f * std::numbers::log2e_v<float> * limited);
    const auto powerMinusOne =
        power.whole * power.fractionMinusOne + (power.whole - 1.0f);

    return std::copysign (powerMinusOne / (powerMinusOne + 2.0f), input);
}

} // namespace fast_math
} // namespace tote_bag
