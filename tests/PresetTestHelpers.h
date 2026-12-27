#pragma once

#include "ProcessorTestHelpers.h"

#if !JUCE_WINDOWS
    #include <csignal>
    #include <sys/resource.h>
#endif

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

#if !JUCE_WINDOWS
/** Makes writes fail partway through a file, as they do on a full disk. */
class ScopedFileSizeLimit
{
public:
    explicit ScopedFileSizeLimit (rlim_t maximumBytes)
        : previousSignalHandler (std::signal (SIGXFSZ, SIG_IGN))
    {
        getrlimit (RLIMIT_FSIZE, &previousLimit);
        auto limit = previousLimit;
        limit.rlim_cur = maximumBytes;
        setrlimit (RLIMIT_FSIZE, &limit);
    }

    ~ScopedFileSizeLimit()
    {
        setrlimit (RLIMIT_FSIZE, &previousLimit);
        std::signal (SIGXFSZ, previousSignalHandler);
    }

private:
    void (*previousSignalHandler) (int);
    rlimit previousLimit;

    JUCE_DECLARE_NON_COPYABLE (ScopedFileSizeLimit)
};
#endif
