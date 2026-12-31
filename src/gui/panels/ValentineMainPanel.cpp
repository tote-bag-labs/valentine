/*
  ==============================================================================

    VMainPanel.cpp
    Created: 3 Apr 2022 8:53:03pm
    Author:  Jose Diaz

  ==============================================================================
*/

#include "ValentineMainPanel.h"
#include "PluginProcessor.h"
#include "ValentineParameters.h"

#include "tote_bag/juce_gui/lookandfeel/LookAndFeelConstants.h"

#if JUCE_ENABLE_LIVE_CONSTANT_EDITOR
    #include <juce_gui_extra/juce_gui_extra.h>
#endif // JUCE_ENABLE_LIVE_CONSTANT_EDITOR

namespace detail
{
/** Positions in a window that is 1000 wide. The rest scales with the width. */
inline constexpr float kDesignWidth = 1000.0f;
inline constexpr float kInputMeterX = 14.0f;
inline constexpr float kGainReductionMeterX = 863.0f;
inline constexpr float kOutputMeterX = 919.0f;
inline constexpr float kCenterPanelX = 89.0f;
inline constexpr float kCenterPanelWidth = 770.0f;
} // namespace detail

VMainPanel::VMainPanel (ValentineAudioProcessor& processor)
    : presetPanel (
        processor.getPresetManager(),
        FFCompParameterLabel()[getParameterIndex (VParameter::bypass)],
        tote_bag::valentine::parameterID (VParameter::bypass),
        [this]() { infoPanel.setVisible (true); },
        processor.treeState)
    , infoPanel ([this]() { infoPanel.setVisible (false); })
    , inputMeter (processor.getInputMeterSource(),
                  "IN",
                  tote_bag::LevelMeter::ScaleSide::right)
    , gainReductionMeter (processor.getGainReductionMeterSource(), "GR")
    , outputMeter (processor.getOutputMeterSource(),
                   "OUT",
                   tote_bag::LevelMeter::ScaleSide::left)
    , centerPanel (processor)
{
    addAndMakeVisible (presetPanel);
    addAndMakeVisible (centerPanel);
    addAndMakeVisible (inputMeter);
    addAndMakeVisible (gainReductionMeter);
    addAndMakeVisible (outputMeter);
    addChildComponent (infoPanel, -1);

    setLookAndFeel (&lookAndFeel);
}

VMainPanel::~VMainPanel()
{
    setLookAndFeel (nullptr);
}

void VMainPanel::paint (juce::Graphics& g)
{
    g.fillAll (tote_bag::colours::valentinePink);
}

void VMainPanel::resized()
{
    auto panelBounds = getLocalBounds();

    infoPanel.setBounds (panelBounds);

    const auto presetBounds =
        panelBounds.removeFromTop (juce::roundToInt (panelBounds.getHeight() * .11f));
    presetPanel.setBounds (presetBounds);

    const auto resizerMargin = juce::roundToInt (panelBounds.getHeight() * .03f);
    panelBounds.removeFromBottom (resizerMargin);
    panelBounds.removeFromTop (juce::roundToInt (resizerMargin * .5));

    const auto scaleFactor = static_cast<float> (getWidth()) / detail::kDesignWidth;
    const auto getColumn = [&] (float designX, float designWidth) {
        const auto x = juce::roundToInt (designX * scaleFactor);
        const auto width = juce::roundToInt (designWidth * scaleFactor);
        return juce::Rectangle<int> (x,
                                     panelBounds.getY(),
                                     width,
                                     panelBounds.getHeight());
    };

    inputMeter.setBounds (
        getColumn (detail::kInputMeterX, tote_bag::LevelMeter::kDesignWidth));
    centerPanel.setBounds (getColumn (detail::kCenterPanelX, detail::kCenterPanelWidth));
    gainReductionMeter.setBounds (getColumn (detail::kGainReductionMeterX,
                                             tote_bag::GainReductionMeter::kDesignWidth));
    outputMeter.setBounds (
        getColumn (detail::kOutputMeterX, tote_bag::LevelMeter::kDesignWidth));
}
