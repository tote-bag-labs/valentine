#pragma once

#include "ProcessorTestHelpers.h"

/** Avoids juce::File::tempDirectory, which is in the user's Library folder on macOS. */
class TemporaryPresetDirectory
{
public:
    TemporaryPresetDirectory()
        : directory (juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                         .getSiblingFile ("PresetTests-" + juce::Uuid().toString()))
    {
        directory.createDirectory();
    }

    ~TemporaryPresetDirectory()
    {
        directory.deleteRecursively();
    }

    juce::File getFile (const juce::String& fileName) const
    {
        return directory.getChildFile (fileName);
    }

    const juce::File directory;

    JUCE_DECLARE_NON_COPYABLE (TemporaryPresetDirectory)
};

struct PresetFixture
{
    PresetFixture()
    {
        presetManager.setPresetDirectory (presetDirectory.directory);
    }

    float getParameter (VParameter parameter)
    {
        return processor.treeState
            .getRawParameterValue (tote_bag::valentine::parameterID (parameter))
            ->load();
    }

    std::string getCurrentPresetName()
    {
        return presetManager.getCurrentPresetName().toStdString();
    }

    TemporaryPresetDirectory presetDirectory;
    ValentineAudioProcessor processor;
    ToteBagPresetManager& presetManager = processor.getPresetManager();
};
