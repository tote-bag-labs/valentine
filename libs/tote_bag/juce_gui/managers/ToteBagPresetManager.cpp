/*
  ==============================================================================

    VPresetManager.cpp
    Created: 3 Jan 2020 1:11:35pm
    Author:  Jose Diaz

  ==============================================================================
*/

#include "ToteBagPresetManager.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace
{
bool writeContent (const juce::File& file, const juce::MemoryBlock& content)
{
    {
        juce::FileOutputStream stream (file);
        stream.write (content.getData(), content.getSize());
        stream.flush();

        if (stream.failedToOpen() || stream.getStatus().failed())
        {
            return false;
        }
    }

    // The stream does not report a write that stopped partway.
    const auto writtenSize = static_cast<size_t> (file.getSize());
    return writtenSize == content.getSize();
}

bool replaceFileContent (const juce::File& file, const juce::MemoryBlock& content)
{
    // A name made from the preset's could be too long for the file system. With the preset
    // extension, a file left behind by a killed process would be listed as a preset.
    const auto temporaryName = juce::Uuid().toString() + ".tmp";
    const juce::TemporaryFile temporaryFile (file, file.getSiblingFile (temporaryName));

    return writeContent (temporaryFile.getFile(), content)
           && temporaryFile.overwriteTargetFileWithTemporary();
}

std::unique_ptr<juce::XmlElement> parseState (const juce::MemoryBlock& state)
{
    return juce::AudioProcessor::getXmlFromBinary (state.getData(),
                                                   static_cast<int> (state.getSize()));
}

std::unique_ptr<juce::XmlElement> readPreset (const juce::File& file)
{
    juce::FileInputStream stream (file);

    if (!stream.openedOk())
    {
        return nullptr;
    }

    juce::MemoryBlock content;
    stream.readIntoMemoryBlock (content);
    return parseState (content);
}

std::unique_ptr<juce::XmlElement> getProcessorState (juce::AudioProcessor& processor)
{
    juce::MemoryBlock state;
    processor.getStateInformation (state);
    return parseState (state);
}

void setProcessorState (juce::AudioProcessor& processor, const juce::XmlElement& newState)
{
    juce::MemoryBlock state;
    juce::AudioProcessor::copyXmlToBinary (newState, state);
    processor.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
}

void keepCurrentParameter (const juce::String& parameterId,
                           const juce::XmlElement& currentState,
                           juce::XmlElement& preset)
{
    const juce::StringRef idAttribute = "id";
    const auto* currentParameter =
        currentState.getChildByAttribute (idAttribute, parameterId);
    jassert (currentParameter != nullptr);

    preset.removeChildElement (preset.getChildByAttribute (idAttribute, parameterId),
                               true);
    preset.addChildElement (new juce::XmlElement (*currentParameter));
}

juce::File withPresetExtension (const juce::File& file)
{
    const juce::String extension (static_cast<std::string> (presetFileExtension));

    return file.hasFileExtension (extension)
               ? file
               : file.getSiblingFile (file.getFileName() + extension);
}

juce::File getFileToSaveTo (const juce::File& chosenFile)
{
    const auto presetFile = withPresetExtension (chosenFile);

    // The dialog asked about replacing the chosen name, not the name with the extension.
    return presetFile == chosenFile ? presetFile : presetFile.getNonexistentSibling();
}
}

ToteBagPresetManager::ToteBagPresetManager (juce::AudioProcessor* inProcessor,
                                            const juce::String& inBypassParameterId)
    : processor (inProcessor)
    , bypassParameterId (inBypassParameterId)
{
    presetDirectory = juce::File (
        (juce::File::getSpecialLocation (juce::File::userDocumentsDirectory))
            .getFullPathName()
        + static_cast<std::string> (directorySeparator) + "Tote Bag"
        + static_cast<std::string> (directorySeparator) + processor->getName());

    updatePresetList();
}

void ToteBagPresetManager::setPresetDirectory (const juce::File& newPresetDirectory)
{
    presetDirectory = newPresetDirectory;
    updatePresetList();
}

void ToteBagPresetManager::savePresetToFile()
{
    presetDirectory.createDirectory();

    const juce::String currentPresetPath =
        presetDirectory.getFullPathName() + static_cast<std::string> (directorySeparator)
        + getCurrentPresetName() + static_cast<std::string> (presetFileExtension);

    fileChooser = std::make_unique<juce::FileChooser> (
        "Save a file: ",
        juce::File (currentPresetPath),
        static_cast<std::string> (presetFileExtensionWildcard));

    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                  | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& chooser) {
                                  if (chooser.getResult() != juce::File())
                                  {
                                      savePreset (chooser.getResult());
                                  }
                              });
}

void ToteBagPresetManager::loadPresetFromFile()
{
    const juce::String currentPresetDirectory = presetDirectory.getFullPathName();

    if (currentPresetDirectory.isNotEmpty())
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Load a file: ",
            juce::File (currentPresetDirectory),
            static_cast<std::string> (presetFileExtensionWildcard));

        fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                      | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& chooser) {
                                      if (chooser.getResult() != juce::File())
                                      {
                                          loadPreset (chooser.getResult());
                                      }
                                  });
    }
}

bool ToteBagPresetManager::loadPreset (juce::File presetToLoad)
{
    const auto preset = readPreset (presetToLoad);
    const auto currentState = getProcessorState (*processor);

    if (preset == nullptr || !preset->hasTagName (currentState->getTagName()))
    {
        return false;
    }

    keepCurrentParameter (bypassParameterId, *currentState, *preset);

    setProcessorState (*processor, *preset);

    // The state contains the name the preset was first saved under.
    setLastChosenPresetName (presetToLoad.getFileNameWithoutExtension());
    return true;
}

bool ToteBagPresetManager::loadPreset (int index)
{
    auto presetToLoad = juce::File (
        presetDirectory.getFullPathName() + static_cast<std::string> (directorySeparator)
        + getPresetName (index) + static_cast<std::string> (presetFileExtension));
    return loadPreset (presetToLoad);
}

void ToteBagPresetManager::loadNextPreset()
{
    updatePresetList();

    const auto currentPresetIndex = presetList.indexOf (getCurrentPresetName());
    loadClosestPreset (currentPresetIndex, 1);
}

void ToteBagPresetManager::loadPreviousPreset()
{
    updatePresetList();

    const auto currentPresetIndex = presetList.indexOf (getCurrentPresetName());
    const auto startIndex = juce::jmax (0, currentPresetIndex);
    loadClosestPreset (startIndex, -1);
}

void ToteBagPresetManager::loadClosestPreset (int startIndex, int indexStep)
{
    const auto numberOfPresets = presetList.size();

    for (int stepCount = 1; stepCount <= numberOfPresets; ++stepCount)
    {
        const auto index = startIndex + stepCount * indexStep + numberOfPresets;

        if (loadPreset (index % numberOfPresets))
        {
            return;
        }
    }
}

const juce::String ToteBagPresetManager::getPresetName (int inPresetIndex)
{
    return presetList[inPresetIndex];
}

const juce::String ToteBagPresetManager::getCurrentPresetName()
{
    const juce::ScopedLock lock (currentPresetNameLock);
    return currentPresetName;
}

const int ToteBagPresetManager::getNumberOfPresets()
{
    return presetList.size();
}

void ToteBagPresetManager::setLastChosenPresetName (juce::String newPresetName)
{
    const juce::ScopedLock lock (currentPresetNameLock);
    currentPresetName = newPresetName;
}

void ToteBagPresetManager::createDefaultPreset()
{
    auto& parameters = processor->getParameters();

    for (int i = 0; i < parameters.size(); i++)
    {
        auto parameter =
            (juce::AudioProcessorParameterWithID*) parameters.getUnchecked (i);

        const float defaultValue = parameter->getDefaultValue();

        parameter->setValueNotifyingHost (defaultValue);
    }

    setLastChosenPresetName ("Untitled");
}

void ToteBagPresetManager::savePreset (juce::File chosenFile)
{
    const auto presetFile = getFileToSaveTo (chosenFile);
    const auto previousPresetName = getCurrentPresetName();

    // the saved state includes the preset name
    setLastChosenPresetName (presetFile.getFileNameWithoutExtension());

    // allocate memory on the stack, and fill it with our preset data
    juce::MemoryBlock destinationData;
    processor->getStateInformation (destinationData);

    if (!replaceFileContent (presetFile, destinationData))
    {
        setLastChosenPresetName (previousPresetName);
        return;
    }

    updatePresetList();

    if (onPresetSaved)
    {
        onPresetSaved();
    }
}

void ToteBagPresetManager::updatePresetList()
{
    presetList.clear();

    auto directoryIterator = juce::RangedDirectoryIterator (
        juce::File (presetDirectory),
        false,
        static_cast<std::string> (presetFileExtensionWildcard),
        juce::File::TypesOfFileToFind::findFiles);

    for (auto entry : directoryIterator)
        presetList.add (entry.getFile().getFileNameWithoutExtension());

    presetList.sortNatural();
}

void ToteBagPresetManager::setPresetSavedCallback (PresetSavedCallback callback)
{
    onPresetSaved = callback;
}
