#pragma once

#include "ProcessorTestHelpers.h"

#if !JUCE_WINDOWS
    #include <csignal>
    #include <cstdlib>
    #include <sys/resource.h>
    #include <sys/wait.h>
    #include <unistd.h>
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

    void restoreSession (const juce::MemoryBlock& session)
    {
        processor.setStateInformation (session.getData(),
                                       static_cast<int> (session.getSize()));
    }

    static juce::ComboBox* findPresetDisplay (juce::Component& parent)
    {
        for (auto* child : parent.getChildren())
        {
            if (auto* comboBox = dynamic_cast<juce::ComboBox*> (child))
            {
                return comboBox;
            }
            if (auto* comboBox = findPresetDisplay (*child))
            {
                return comboBox;
            }
        }

        return nullptr;
    }

    std::string getCurrentPresetName()
    {
        return presetManager.getCurrentPresetName().toStdString();
    }

    void savePresets (std::initializer_list<const char*> fileNames)
    {
        for (const auto* fileName : fileNames)
        {
            presetManager.savePreset (presetDirectory.getFile (fileName));
        }
    }

    void saveThreePresets()
    {
        savePresets ({"Bass.tbp", "Lead.tbp", "Vox.tbp"});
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

/** Saves in a child process, which the system kills when it writes the first byte.
    Returns whether the process was killed. */
inline bool saveInKilledProcess (ToteBagPresetManager& presetManager,
                                 const juce::File& presetFile)
{
    const auto childProcess = fork();

    if (childProcess == 0)
    {
        constexpr rlimit noFileContent {0, 0};
        std::signal (SIGXFSZ, SIG_DFL);
        setrlimit (RLIMIT_FSIZE, &noFileContent);
        presetManager.savePreset (presetFile);
        _exit (EXIT_SUCCESS);
    }

    auto status = 0;
    waitpid (childProcess, &status, 0);

    return WIFSIGNALED (status);
}
#endif
