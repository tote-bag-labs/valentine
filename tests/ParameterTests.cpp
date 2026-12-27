#include "ProcessorTestHelpers.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>

namespace
{
struct ShippedParameter
{
    const char* id;
    float minimum;
    float maximum;
    float interval;
    float defaultValue;
    /** The value halfway along the control, which sets the skew of the range */
    float centre;
};

// As released in version 1.0.1
constexpr std::array<ShippedParameter, 12> shippedParameters {{
    {"Crush", 1.0f, 10.0f, 0.00001f, 1.0f, 5.0f},
    {"CrushEnable", 0.0f, 1.0f, 1.0f, 0.0f, 0.5f},
    {"Compress", -21.0f, 48.0f, 0.00001f, 0.0f, 23.0f},
    {"Saturate", 1.0f, 10.0f, 0.00001f, 1.0f, 5.0f},
    {"SaturateEnable", 0.0f, 1.0f, 1.0f, 1.0f, 0.5f},
    {"Ratio", 1.0f, 21.0f, 0.00001f, 4.0f, 6.0f},
    {"AttackTime", 0.02f, 55.0f, 0.00001f, 1.3f, 5.0f},
    {"ReleaseTime", 2.0f, 1100.0f, 0.00001f, 350.0f, 300.0f},
    {"Makeup", -24.0f, 21.0f, 0.00001f, 0.0f, -18.0f},
    {"Mix", 0.0f, 100.0f, 0.00001f, 100.0f, 50.0f},
    {"Bypass", 0.0f, 1.0f, 1.0f, 0.0f, 0.5f},
    {"OutputClipEnable", 0.0f, 1.0f, 1.0f, 1.0f, 0.5f},
}};

constexpr auto shippedVersionHint = 1;
constexpr auto conversionRoundingError = 0.001f;
} // namespace

// Hosts store automation as positions between 0 and 1, so a changed range or skew
// moves the values in existing sessions.
TEST_CASE ("Parameters are the ones released in 1.0.1", "[parameters]")
{
    using Catch::Matchers::WithinAbs;
    using Catch::Matchers::WithinRel;

    ValentineAudioProcessor processor;
    const auto& parameters = processor.getParameters();

    REQUIRE (parameters.size() == static_cast<int> (shippedParameters.size()));

    for (size_t index = 0; index < shippedParameters.size(); ++index)
    {
        const auto& shipped = shippedParameters[index];
        const auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (
            parameters[static_cast<int> (index)]);
        CAPTURE (shipped.id);

        REQUIRE (parameter != nullptr);
        REQUIRE (parameter->getParameterID() == juce::String (shipped.id));
        CHECK (parameter->getVersionHint() == shippedVersionHint);

        const auto& range = parameter->getNormalisableRange();
        CHECK_THAT (range.start, WithinRel (shipped.minimum));
        CHECK_THAT (range.end, WithinRel (shipped.maximum));
        CHECK_THAT (range.interval, WithinRel (shipped.interval));
        CHECK_FALSE (range.symmetricSkew);
        CHECK_THAT (range.convertFrom0to1 (0.5f),
                    WithinAbs (shipped.centre, conversionRoundingError));

        const auto defaultValue = range.convertFrom0to1 (parameter->getDefaultValue());
        CHECK_THAT (defaultValue,
                    WithinAbs (shipped.defaultValue, conversionRoundingError));
    }
}
