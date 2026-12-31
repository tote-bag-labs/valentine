/*
  ==============================================================================

    This file was auto-generated!

    It contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "ValentineParameters.h"

#include "tote_bag/juce_gui/lookandfeel/LookAndFeelConstants.h"

//==============================================================================
ValentineAudioProcessorEditor::ValentineAudioProcessorEditor (ValentineAudioProcessor& p)
    : AudioProcessorEditor (&p)
    , audioProcessor (p)
    , mainPanel (audioProcessor)
{
    addAndMakeVisible (mainPanel);
    mainPanel.setSize (startingWidth, juce::roundToInt (startingWidth / ratio));

    const auto savedWidth = audioProcessor.getSavedGUIwidth();
    const auto w = savedWidth != 0 ? savedWidth : startingWidth;

    setResizable (true, true);
    setResizeLimits (minimumWidth,
                     juce::roundToInt (minimumWidth / ratio),
                     maximumWidth,
                     juce::roundToInt (maximumWidth / ratio));
    getConstrainer()->setFixedAspectRatio (ratio);

    setSize (w, juce::roundToInt (w / ratio));
}

ValentineAudioProcessorEditor::~ValentineAudioProcessorEditor()
{
    audioProcessor.saveGUIwidth (getWidth());
}

//==============================================================================

void ValentineAudioProcessorEditor::paint (juce::Graphics& g)
{
    // The height of the window is rounded, so the scaled panel can end just above it.
    g.fillAll (tote_bag::colours::valentinePink);
}

void ValentineAudioProcessorEditor::resized()
{
    // A new layout for each size would round every position to a whole number, which
    // makes lines jump while the window is resized.
    const auto scaleFactor = static_cast<float> (getWidth()) / startingWidth;
    mainPanel.setTransform (juce::AffineTransform::scale (scaleFactor));
}
