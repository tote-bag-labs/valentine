// 2026 Tote Bag Labs

#include "MeterDrawing.h"

#include "tote_bag/juce_gui/lookandfeel/LookAndFeel.h"
#include "tote_bag/juce_gui/lookandfeel/LookAndFeelConstants.h"

#include <cmath>

namespace tote_bag::meter_drawing
{

namespace
{
constexpr float kHousingTop = 30.0f;
constexpr float kHousingBottomMargin = 20.0f;
constexpr float kHousingCornerSize = 7.0f;
constexpr float kOutlineThickness = 2.0f;
constexpr float kMarkThickness = 2.0f;

constexpr float kNameFontHeight = 11.0f;
constexpr float kNameCenterBelowHousing = 12.0f;
constexpr float kNameAreaHeight = 16.0f;

constexpr float kScaleFontHeight = 10.0f;
constexpr float kScaleNumberWidth = 16.0f;

constexpr float kVisibleStepsPerPixel = 4.0f;
} // namespace

LookAndFeel& getToteBagLookAndFeel (juce::Component& meter)
{
    auto* lookAndFeel = dynamic_cast<LookAndFeel*> (&meter.getLookAndFeel());
    jassert (lookAndFeel != nullptr);
    return *lookAndFeel;
}

juce::Rectangle<float> getHousing (const juce::Component& meter,
                                   float designX,
                                   float designWidth,
                                   float scaleFactor)
{
    const auto top = kHousingTop * scaleFactor;
    const auto bottom =
        static_cast<float> (meter.getHeight()) - kHousingBottomMargin * scaleFactor;

    return {designX * scaleFactor, top, designWidth * scaleFactor, bottom - top};
}

juce::Rectangle<int> getHousingRepaintArea (juce::Rectangle<float> housing,
                                            float scaleFactor)
{
    const auto housingWithOutline = housing.expanded (kOutlineThickness * scaleFactor);
    return housingWithOutline.getSmallestIntegerContainer();
}

float snapToVisibleStep (float position)
{
    return std::round (position * kVisibleStepsPerPixel) / kVisibleStepsPerPixel;
}

void drawHousing (juce::Graphics& g,
                  juce::Rectangle<float> housing,
                  float scaleFactor,
                  const std::function<void()>& drawContents)
{
    const auto cornerSize = kHousingCornerSize * scaleFactor;

    {
        const juce::Graphics::ScopedSaveState savedState (g);

        juce::Path outline;
        outline.addRoundedRectangle (housing, cornerSize);
        g.reduceClipRegion (outline);

        g.setColour (colours::valentinePinkDark);
        g.fillRect (housing);
        drawContents();
    }

    g.setColour (colours::plainBlack);
    g.drawRoundedRectangle (housing, cornerSize, kOutlineThickness * scaleFactor);
}

void drawLine (juce::Graphics& g,
               juce::Rectangle<float> area,
               float centerY,
               float thickness)
{
    g.fillRect (area.getX(), centerY - thickness / 2.0f, area.getWidth(), thickness);
}

void drawMark (juce::Graphics& g,
               juce::Rectangle<float> bar,
               float centerY,
               float scaleFactor)
{
    drawLine (g, bar, centerY, kMarkThickness * scaleFactor);
}

void drawName (juce::Graphics& g,
               juce::Component& meter,
               juce::Rectangle<float> housing,
               float scaleFactor,
               const juce::String& name)
{
    const auto centerY = housing.getBottom() + kNameCenterBelowHousing * scaleFactor;
    const auto height = kNameAreaHeight * scaleFactor;
    const juce::Rectangle<float> area (housing.getX(),
                                       centerY - height / 2.0f,
                                       housing.getWidth(),
                                       height);
    const auto font = getToteBagLookAndFeel (meter).getMeterNameFont();

    g.setColour (colours::plainBlack);
    g.setFont (font.withPointHeight (kNameFontHeight * scaleFactor));
    g.drawText (name, area, juce::Justification::centred, false);
}

void drawScaleNumber (juce::Graphics& g,
                      juce::Component& meter,
                      float decibels,
                      juce::Point<float> position,
                      float scaleFactor,
                      juce::Justification side)
{
    const auto width = kScaleNumberWidth * scaleFactor;
    const auto height = kScaleFontHeight * scaleFactor;
    const auto x =
        side.testFlags (juce::Justification::right) ? position.x - width : position.x;
    const juce::Rectangle<float> area (x, position.y - height / 2.0f, width, height);
    const auto number = juce::roundToInt (std::abs (decibels));
    const auto font = getToteBagLookAndFeel (meter).getMeterScaleFont();

    g.setColour (colours::plainBlack);
    g.setFont (font.withPointHeight (height));
    g.drawText (juce::String (number), area, side, false);
}

} // namespace tote_bag::meter_drawing
