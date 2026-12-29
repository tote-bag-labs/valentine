// 2026 Tote Bag Labs

#pragma once

#include <bit>
#include <cassert>
#include <cmath>
#include <limits>

namespace tote_bag
{
namespace dsp_utils
{

template <typename T>
inline void checkUnderflow (T& x)
{
    if (std::abs (x) < std::numeric_limits<T>::epsilon())
        x = 0.0f;
}

template <typename T>
class SimpleOnePole
{
public:
    void reset() { prevValue = 0.0; }

    void prepare (T newCoeff) { coeff = newCoeff; }

    T processSample (T inputSample)
    {
        // whoops! looks like you forgot to set the coefficient
        assert (coeff != -1);

        auto output = coeff * (prevValue - inputSample) + inputSample;
        prevValue = output;
        return output;
    }

private:
    T prevValue = 0, coeff = -1;
};

template <typename FloatType>
FloatType max (FloatType x, FloatType y)
{
    x -= y;
    x += std::abs (x);
    x *= static_cast<FloatType> (0.5);
    x += y;
    return (x);
}

template <typename FloatType>
FloatType min (FloatType x, FloatType y)
{
    x = y - x;
    x += std::abs (x);
    x *= static_cast<FloatType> (0.5);
    x = y - x;
    return (x);
}

/** a fast clipping algorithm source: https://www.musicdsp.org/en/latest/Other/81-clipping-without-branching.html
    it's noted in the description that it is not so accurate for small numbers
*/
template <typename FloatType>
FloatType fastClip (FloatType x, FloatType minimumValue, FloatType maximumValue)
{
    const FloatType x1 = std::abs (x - minimumValue);
    const FloatType x2 = std::abs (x - maximumValue);
    x = x1 + (minimumValue + maximumValue);
    x -= x2;
    x *= static_cast<FloatType> (0.5);
    return (x);
}

/** Returns the the next power of 2 greater than `x`. Returns `x` if it is a power of 2
 */
inline int nextPow2 (int x)
{
    return static_cast<int> (std::bit_ceil (static_cast<unsigned int> (x)));
}

} // namespace dsp_utils
} // namespace tote_bag
