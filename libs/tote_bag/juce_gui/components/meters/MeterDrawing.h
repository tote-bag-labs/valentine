// 2026 Tote Bag Labs

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace tote_bag
{
class LookAndFeel;
}

/** What the level and the gain reduction meters have in common. Sizes are for a plugin
 *  window that is 1000 wide, and are multiplied by a scale factor for other widths.
 */
namespace tote_bag::meter_drawing
{

LookAndFeel& getToteBagLookAndFeel (juce::Component& meter);

/** Returns the area of the bars. The clip indicator goes above and the name below it. */
juce::Rectangle<float> getHousing (const juce::Component& meter,
                                   float designX,
                                   float designWidth,
                                   float scaleFactor);

/** Returns the area to repaint when a bar moves, which includes the outline. */
juce::Rectangle<int> getHousingRepaintArea (juce::Rectangle<float> housing,
                                            float scaleFactor);

/** Rounds to a fraction of a pixel, so that a change too small to see is no change. */
float snapToVisibleStep (float position);

/** Draws the background and the outline, with the contents clipped to the round corners. */
void drawHousing (juce::Graphics& g,
                  juce::Rectangle<float> housing,
                  float scaleFactor,
                  const std::function<void()>& drawContents);

void drawLine (juce::Graphics& g,
               juce::Rectangle<float> area,
               float centerY,
               float thickness);

/** Draws the mark that stays at the furthest recent position of a bar. */
void drawMark (juce::Graphics& g,
               juce::Rectangle<float> bar,
               float centerY,
               float scaleFactor);

void drawName (juce::Graphics& g,
               juce::Component& meter,
               juce::Rectangle<float> housing,
               float scaleFactor,
               const juce::String& name);

/** Draws a number of the scale, beside x and centered on y. */
void drawScaleNumber (juce::Graphics& g,
                      juce::Component& meter,
                      float decibels,
                      juce::Point<float> position,
                      float scaleFactor,
                      juce::Justification side);

} // namespace tote_bag::meter_drawing
