#include "PresetTestHelpers.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinRel;

constexpr auto savedMix = 25.0f;
constexpr auto changedMix = 75.0f;
constexpr auto* corruptContent = "not a preset";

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

TEST_CASE_METHOD (PresetFixture,
                  "A preset can be saved after its editor closes",
                  "[presets]")
{
    const auto presetFile = presetDirectory.getFile ("Vox.tbp");
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor.reset();

    presetManager.savePreset (presetFile);

    REQUIRE (presetFile.existsAsFile());
}

#if !JUCE_WINDOWS
TEST_CASE_METHOD (PresetFixture,
                  "A failed save keeps the old preset and the current name",
                  "[presets]")
{
    constexpr auto maximumFileSize = 16;
    const auto presetFile = presetDirectory.getFile ("Vox.tbp");
    presetManager.savePreset (presetFile);
    presetManager.savePreset (presetDirectory.getFile ("Lead.tbp"));
    juce::MemoryBlock savedPreset;
    REQUIRE (presetFile.loadFileAsData (savedPreset));

    {
        const ScopedFileSizeLimit fileSizeLimit (maximumFileSize);
        presetManager.savePreset (presetFile);
    }

    juce::MemoryBlock presetAfterFailedSave;
    REQUIRE (presetFile.loadFileAsData (presetAfterFailedSave));

    CHECK (presetAfterFailedSave.matches (savedPreset.getData(), savedPreset.getSize()));
    CHECK (getCurrentPresetName() == "Lead");
}

TEST_CASE_METHOD (PresetFixture,
                  "A preset with the longest possible file name is saved",
                  "[presets]")
{
    constexpr auto longestFileNameLength = 255;
    const juce::String extension (".tbp");
    const auto presetName =
        juce::String::repeatedString ("m", longestFileNameLength - extension.length());
    const auto presetFile = presetDirectory.getFile (presetName + extension);

    presetManager.savePreset (presetFile);

    REQUIRE (presetFile.existsAsFile());
}

TEST_CASE_METHOD (PresetFixture,
                  "A process killed during a save adds no preset to the list",
                  "[presets]")
{
    REQUIRE (saveInKilledProcess (presetManager, presetDirectory.getFile ("Vox.tbp")));

    presetManager.setPresetDirectory (presetDirectory.directory);

    REQUIRE (presetManager.getNumberOfPresets() == 0);
}
#endif

TEST_CASE_METHOD (PresetFixture,
                  "Saving adds the preset extension to the chosen name",
                  "[presets]")
{
    presetManager.savePreset (presetDirectory.getFile ("Vox 1.5"));

    CHECK (presetDirectory.getFile ("Vox 1.5.tbp").existsAsFile());
    CHECK (getCurrentPresetName() == "Vox 1.5");
}

TEST_CASE_METHOD (PresetFixture,
                  "Adding the extension does not replace an existing preset",
                  "[presets]")
{
    const auto existingPreset = presetDirectory.getFile ("Vox.tbp");
    setParameter (processor, VParameter::dryWet, savedMix);
    presetManager.savePreset (existingPreset);
    setParameter (processor, VParameter::dryWet, changedMix);

    presetManager.savePreset (presetDirectory.getFile ("Vox"));

    CHECK (getCurrentPresetName() == "Vox(2)");
    presetManager.loadPreset (existingPreset);
    CHECK_THAT (getParameter (VParameter::dryWet), WithinRel (savedMix));
}

TEST_CASE_METHOD (PresetFixture, "A loaded preset is named after its file", "[presets]")
{
    const auto originalPreset = presetDirectory.getFile ("Vox.tbp");
    const auto copiedPreset = presetDirectory.getFile ("Lead.tbp");
    presetManager.savePreset (originalPreset);
    REQUIRE (originalPreset.copyFileTo (copiedPreset));

    presetManager.loadPreset (copiedPreset);

    REQUIRE (getCurrentPresetName() == "Lead");
}

TEST_CASE_METHOD (PresetFixture,
                  "Loading a file that is not a preset changes nothing",
                  "[presets]")
{
    constexpr auto currentMix = 25.0f;
    const auto foreignFile = presetDirectory.getFile ("Foreign.tbp");
    presetManager.savePreset (presetDirectory.getFile ("Vox.tbp"));
    setParameter (processor, VParameter::dryWet, currentMix);

    SECTION ("a corrupt file")
    {
        REQUIRE (foreignFile.replaceWithText (corruptContent));
    }

    SECTION ("a preset of another plugin")
    {
        juce::MemoryBlock foreignState;
        juce::AudioProcessor::copyXmlToBinary (juce::XmlElement ("OtherPlugin"),
                                               foreignState);
        REQUIRE (
            foreignFile.replaceWithData (foreignState.getData(), foreignState.getSize()));
    }

    presetManager.loadPreset (foreignFile);

    CHECK (getCurrentPresetName() == "Vox");
    CHECK_THAT (getParameter (VParameter::dryWet), WithinRel (currentMix));
}

TEST_CASE_METHOD (PresetFixture,
                  "Next and Previous step past a preset that cannot be loaded",
                  "[presets]")
{
    saveThreePresets();
    const auto firstPreset = presetManager.getPresetName (0).toStdString();
    const auto unloadablePreset = presetManager.getPresetName (1);
    const auto lastPreset = presetManager.getPresetName (2).toStdString();
    const auto unloadableFile = presetDirectory.getFile (unloadablePreset + ".tbp");

    SECTION ("a corrupt file")
    {
        REQUIRE (unloadableFile.replaceWithText (corruptContent));
    }

    SECTION ("a deleted file")
    {
        REQUIRE (unloadableFile.deleteFile());
    }

    presetManager.loadPreset (0);
    presetManager.loadNextPreset();
    CHECK (getCurrentPresetName() == lastPreset);

    presetManager.loadPreviousPreset();
    CHECK (getCurrentPresetName() == firstPreset);
}

TEST_CASE_METHOD (PresetFixture,
                  "Next and Previous change nothing when no preset can be loaded",
                  "[presets]")
{
    const auto presetFile = presetDirectory.getFile ("Vox.tbp");
    presetManager.savePreset (presetFile);
    presetManager.savePreset (presetDirectory.getFile ("Lead.tbp"));
    REQUIRE (presetFile.replaceWithText (corruptContent));
    REQUIRE (presetDirectory.getFile ("Lead.tbp").deleteFile());

    presetManager.loadNextPreset();
    presetManager.loadPreviousPreset();

    REQUIRE (getCurrentPresetName() == "Lead");
}

TEST_CASE_METHOD (PresetFixture,
                  "The display keeps the current preset when a selection fails",
                  "[presets]")
{
    const auto corruptFile = presetDirectory.getFile ("Corrupt.tbp");
    presetManager.savePreset (corruptFile);
    presetManager.savePreset (presetDirectory.getFile ("Vox.tbp"));
    REQUIRE (corruptFile.replaceWithText (corruptContent));
    const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* presetDisplay = findDescendant<juce::ComboBox> (*editor);
    REQUIRE (presetDisplay != nullptr);

    presetDisplay->setText ("Corrupt", juce::sendNotificationSync);

    REQUIRE (presetDisplay->getText().toStdString() == "Vox");
}

TEST_CASE_METHOD (PresetFixture,
                  "Next and Previous count from the current preset",
                  "[presets]")
{
    saveThreePresets();

    SECTION ("without a preset, Next loads the first and Previous the last")
    {
        ValentineAudioProcessor newProcessor;
        auto& newPresetManager = newProcessor.getPresetManager();
        newPresetManager.setPresetDirectory (presetDirectory.directory);

        SECTION ("Next")
        {
            newPresetManager.loadNextPreset();
            REQUIRE (newPresetManager.getCurrentPresetName().toStdString()
                     == newPresetManager.getPresetName (0).toStdString());
        }

        SECTION ("Previous")
        {
            newPresetManager.loadPreviousPreset();
            REQUIRE (newPresetManager.getCurrentPresetName().toStdString()
                     == newPresetManager.getPresetName (2).toStdString());
        }
    }

    SECTION ("a saved preset becomes the current one")
    {
        presetManager.loadPreset (0);
        presetManager.savePreset (
            presetDirectory.getFile (presetManager.getPresetName (1) + ".tbp"));

        presetManager.loadNextPreset();

        REQUIRE (getCurrentPresetName() == presetManager.getPresetName (2).toStdString());
    }
}

TEST_CASE_METHOD (PresetFixture, "The preset list is in natural order", "[presets]")
{
    const std::vector<std::string> sortedNames {"Bass", "Lead", "vox 2", "Vox 10"};
    savePresets ({"Vox 10.tbp", "Lead.tbp", "vox 2.tbp", "Bass.tbp"});

    std::vector<std::string> presetNames;
    for (int index = 0; index < presetManager.getNumberOfPresets(); ++index)
    {
        presetNames.push_back (presetManager.getPresetName (index).toStdString());
    }

    REQUIRE (presetNames == sortedNames);
}

TEST_CASE_METHOD (PresetFixture,
                  "Next finds a preset added from outside the plugin",
                  "[presets]")
{
    const auto savedPreset = presetDirectory.getFile ("Bass.tbp");
    presetManager.savePreset (savedPreset);
    REQUIRE (savedPreset.copyFileTo (presetDirectory.getFile ("Lead.tbp")));

    presetManager.loadNextPreset();

    REQUIRE (getCurrentPresetName() == "Lead");
}

TEST_CASE_METHOD (PresetFixture, "Loading a preset leaves Bypass alone", "[presets]")
{
    const auto currentBypass = GENERATE (0.0f, 1.0f);
    const auto presetFile = presetDirectory.getFile ("Vox.tbp");
    setParameter (processor, VParameter::bypass, 1.0f - currentBypass);
    presetManager.savePreset (presetFile);
    setParameter (processor, VParameter::bypass, currentBypass);

    presetManager.loadPreset (presetFile);

    REQUIRE_THAT (getParameter (VParameter::bypass), WithinRel (currentBypass));
}

TEST_CASE_METHOD (PresetFixture, "Restoring a session restores Bypass", "[presets]")
{
    constexpr auto bypassOn = 1.0f;
    juce::MemoryBlock session;
    setParameter (processor, VParameter::bypass, bypassOn);
    processor.getStateInformation (session);
    setParameter (processor, VParameter::bypass, 0.0f);

    restoreSession (session);

    REQUIRE_THAT (getParameter (VParameter::bypass), WithinRel (bypassOn));
}

TEST_CASE_METHOD (PresetFixture,
                  "Restoring a non-finite value gives the parameter's default",
                  "[presets]")
{
    constexpr auto currentRatio = 10.0f;
    const auto defaultRatio =
        FFCompParameterDefaults[getParameterIndex (VParameter::ratio)];
    const auto* nonFiniteValue = GENERATE ("nan", "inf", "-inf");
    CAPTURE (nonFiniteValue);
    setParameter (processor, VParameter::ratio, currentRatio);

    juce::MemoryBlock session;
    processor.getStateInformation (session);
    const auto state =
        juce::AudioProcessor::getXmlFromBinary (session.getData(),
                                                static_cast<int> (session.getSize()));
    auto* savedParameter =
        state->getChildByAttribute ("id",
                                    tote_bag::valentine::parameterID (VParameter::ratio));
    REQUIRE (savedParameter != nullptr);
    savedParameter->setAttribute ("value", nonFiniteValue);
    juce::AudioProcessor::copyXmlToBinary (*state, session);

    restoreSession (session);

    REQUIRE_THAT (getParameter (VParameter::ratio), WithinRel (defaultRatio));
}
