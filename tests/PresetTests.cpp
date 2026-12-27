#include "PresetTestHelpers.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinRel;

constexpr auto savedMix = 25.0f;
constexpr auto changedMix = 75.0f;

TEST_CASE_METHOD (PresetFixture,
                  "Loading a saved preset restores its parameters",
                  "[presets]")
{
    const auto presetFile = presetDirectory.getFile ("Vox.tbp");

    setParameter (processor, VParameter::dryWet, savedMix);
    presetManager.savePreset (presetFile);
    setParameter (processor, VParameter::dryWet, changedMix);

    presetManager.loadPreset (presetFile);

    REQUIRE_THAT (getParameter (VParameter::dryWet), WithinRel (savedMix));
    REQUIRE (getCurrentPresetName() == "Vox");
}
