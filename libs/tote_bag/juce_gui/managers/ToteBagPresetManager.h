/*
  ==============================================================================

    VPresetManager.h
    Created: 3 Jan 2020 1:11:35pm
    Author:  Jose Diaz

  ==============================================================================
*/

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace
{
constexpr std::string_view presetFileExtension = ".tbp";
constexpr std::string_view presetFileExtensionWildcard = "*.tbp";
#if JUCE_WINDOWS
constexpr std::string_view directorySeparator = "\\";
#else
constexpr std::string_view directorySeparator = "/";
#endif
}

namespace juce
{
class AudioProcessor;
}

class ToteBagPresetManager
{
public:
    using PresetSavedCallback = std::function<void()>;

    ToteBagPresetManager (juce::AudioProcessor* inProcessor,
                          const juce::String& inBypassParameterId);

    void setPresetDirectory (const juce::File& newPresetDirectory);

    void updatePresetList();

    /** Returns the number of presets loaded to the local presets array */
    const int getNumberOfPresets();

    /** Opens a dialog and saves preset to the selected location */
    void savePresetToFile();

    /** Opens a dialog and loads preset from the selected location */
    void loadPresetFromFile();

    /** Adds the preset extension if @p chosenFile lacks it. The added extension never
        makes the save replace an existing preset. */
    void savePreset (juce::File chosenFile);

    /** Returns false and changes nothing if the file is not a preset of this plugin */
    bool loadPreset (juce::File presetToLoad);

    bool loadPreset (int presetIndex);

    /** Loads the closest following preset that can be loaded, wrapping at the end */
    void loadNextPreset();

    /** Loads the closest preceding preset that can be loaded, wrapping at the start */
    void loadPreviousPreset();

    /** Returns the present name for a given index of the preset directory */
    const juce::String getPresetName (int inPresetIndex);
    /** Returns the name of the currently loaded preset */
    const juce::String getCurrentPresetName();

    /** Allows caller to set the name of the currently loaded preset. used to facilitate state restore */
    void setLastChosenPresetName (juce::String newPresetName);

    void setPresetSavedCallback (PresetSavedCallback callback);

private:
    /** Moves away from @p startIndex by @p indexStep at a time, wrapping at the ends, until a
        preset loads or each was tried once */
    void loadClosestPreset (int startIndex, int indexStep);

    /** Resets the processor to its default state, creating an "Untitled" preset */
    void createDefaultPreset();

    juce::File presetDirectory;
    juce::CriticalSection currentPresetNameLock;
    juce::String currentPresetName {"Untitled"};
    juce::StringArray presetList;

    juce::AudioProcessor* processor;
    const juce::String bypassParameterId;

    PresetSavedCallback onPresetSaved;

    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToteBagPresetManager)
};
