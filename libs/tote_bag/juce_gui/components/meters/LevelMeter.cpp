// 2026 Tote Bag Labs

#include "LevelMeter.h"

#include "MeterDrawing.h"
#include "tote_bag/juce_gui/lookandfeel/LookAndFeel.h"
#include "tote_bag/juce_gui/lookandfeel/LookAndFeelConstants.h"

namespace tote_bag
{

namespace
{
constexpr float kClipIndicatorWidth = 46.0f;
constexpr float kClipIndicatorHeight = 20.0f;
constexpr float kClipIndicatorTop = 1.0f;
constexpr float kClipIndicatorOutlineThickness = 1.5f;
constexpr float kClipFontHeight = 10.0f;

constexpr float kOutlineMargin = 1.0f;
constexpr float kHousingWidth = 36.0f;
constexpr float kHousingInset =
    kOutlineMargin + (kClipIndicatorWidth - kHousingWidth) / 2.0f;
constexpr float kScaleDistance = 6.0f;

constexpr float kChannelDividerThickness = 1.5f;
constexpr float kFullScaleLineThickness = 1.0f;
constexpr float kPeakOpacity = 0.5f;

constexpr float kFullScaleDecibels = 0.0f;
constexpr std::array
    kScaleNumbers {0.0f, -3.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f, -48.0f};
} // namespace

LevelMeter::LevelMeter (LevelMeterSource& meterSource,
                        const juce::String& meterName,
                        ScaleSide sideOfScale)
    : juce::Component (meterName)
    , source (meterSource)
    , scaleSide (sideOfScale)
{
    // The levels since the last window was closed are out of date.
    for (int channel = 0; channel < LevelMeterSource::kMaximumChannels; ++channel)
    {
        source.takeReading (channel);
    }
}

void LevelMeter::update (double timestampSeconds)
{
    const auto elapsedSeconds = clock.advance (timestampSeconds);
    updateBars (elapsedSeconds);
    updateClipIndicator();
}

void LevelMeter::updateBars (float elapsedSeconds)
{
    const auto newBars = advanceBars (elapsedSeconds);
    if (newBars != bars)
    {
        bars = newBars;
        repaint (housingRepaintArea);
    }
}

void LevelMeter::updateClipIndicator()
{
    const auto isClipped = source.isClipped();
    if (isClipped != isClipShown)
    {
        isClipShown = isClipped;
        repaint (clipIndicatorRepaintArea);
    }
}

LevelMeter::Bars LevelMeter::advanceBars (float elapsedSeconds)
{
    Bars newBars;
    newBars.numChannels = source.getNumChannels();

    for (int channel = 0; channel < LevelMeterSource::kMaximumChannels; ++channel)
    {
        const auto channelIndex = static_cast<size_t> (channel);
        const auto levels =
            channelBallistics[channelIndex].advance (source.takeReading (channel),
                                                     elapsedSeconds);
        newBars.channels[channelIndex] = getBarHeights (levels);
    }

    return newBars;
}

void LevelMeter::mouseDown (const juce::MouseEvent&)
{
    source.clearClipped();
}

void LevelMeter::resized()
{
    scaleFactor = static_cast<float> (getWidth()) / kDesignWidth;

    const auto housingX = scaleSide == ScaleSide::right
                              ? kHousingInset
                              : kDesignWidth - kHousingInset - kHousingWidth;

    housing = meter_drawing::getHousing (*this, housingX, kHousingWidth, scaleFactor);
    housingRepaintArea = meter_drawing::getHousingRepaintArea (housing, scaleFactor);
    layOutClipIndicator();
}

void LevelMeter::layOutClipIndicator()
{
    clipIndicator =
        juce::Rectangle<float> (kClipIndicatorWidth, kClipIndicatorHeight) * scaleFactor;
    clipIndicator.setCentre (housing.getCentreX(), clipIndicator.getCentreY());
    clipIndicator.translate (0.0f, kClipIndicatorTop * scaleFactor);
    const auto clipIndicatorWithOutline =
        clipIndicator.expanded (kOutlineMargin * scaleFactor);
    clipIndicatorRepaintArea = clipIndicatorWithOutline.getSmallestIntegerContainer();
}

void LevelMeter::paint (juce::Graphics& g)
{
    if (g.clipRegionIntersects (housingRepaintArea))
    {
        meter_drawing::drawHousing (g, housing, scaleFactor, [this, &g] {
            drawBars (g);
        });
    }

    if (g.clipRegionIntersects (clipIndicatorRepaintArea))
    {
        drawClipIndicator (g);
    }

    if (!housingRepaintArea.contains (g.getClipBounds()))
    {
        drawScale (g);
        meter_drawing::drawName (g, *this, housing, scaleFactor, getName());
    }
}

void LevelMeter::drawBars (juce::Graphics& g) const
{
    drawChannels (g);

    g.setColour (colours::plainBlack);
    if (bars.numChannels > 1)
    {
        drawChannelDivider (g);
    }
    drawFullScaleLine (g);
}

void LevelMeter::drawChannels (juce::Graphics& g) const
{
    const auto channelWidth = housing.getWidth() / static_cast<float> (bars.numChannels);

    for (int channel = 0; channel < bars.numChannels; ++channel)
    {
        const auto channelX =
            housing.getX() + channelWidth * static_cast<float> (channel);
        const juce::Rectangle<float> area (channelX,
                                           housing.getY(),
                                           channelWidth,
                                           housing.getHeight());
        drawChannel (g, bars.channels[static_cast<size_t> (channel)], area);
    }
}

void LevelMeter::drawChannelDivider (juce::Graphics& g) const
{
    const auto thickness = kChannelDividerThickness * scaleFactor;
    g.fillRect (housing.withSizeKeepingCentre (thickness, housing.getHeight()));
}

void LevelMeter::drawFullScaleLine (juce::Graphics& g) const
{
    const auto y = housing.getBottom() - getBarHeight (kFullScaleDecibels);
    meter_drawing::drawLine (g, housing, y, kFullScaleLineThickness * scaleFactor);
}

void LevelMeter::drawChannel (juce::Graphics& g,
                              const BarHeights& heights,
                              juce::Rectangle<float> area) const
{
    drawLevels (g, heights, area);

    if (heights.mark > 0.0f)
    {
        drawMark (g, heights.mark, area);
    }
}

void LevelMeter::drawLevels (juce::Graphics& g,
                             const BarHeights& heights,
                             juce::Rectangle<float> area) const
{
    const auto cream = juce::Colours::floralwhite;
    const auto fullScaleHeight = getBarHeight (kFullScaleDecibels);

    const auto fill = [&] (float lowest, float highest, juce::Colour colour) {
        g.setColour (colour);
        g.fillRect (juce::Rectangle<float> (area.getX(),
                                            area.getBottom() - highest,
                                            area.getWidth(),
                                            highest - lowest));
    };
    fill (0.0f, std::min (heights.peak, fullScaleHeight), cream.withAlpha (kPeakOpacity));
    fill (0.0f, std::min (heights.average, fullScaleHeight), cream);

    if (heights.peak > fullScaleHeight)
    {
        fill (fullScaleHeight, heights.peak, colours::racecarRed);
    }
}

void LevelMeter::drawMark (juce::Graphics& g,
                           float height,
                           juce::Rectangle<float> area) const
{
    const auto isOver = height > getBarHeight (kFullScaleDecibels);
    g.setColour (isOver ? colours::racecarRed : colours::plainBlack);
    meter_drawing::drawMark (g, area, area.getBottom() - height, scaleFactor);
}

void LevelMeter::drawClipIndicator (juce::Graphics& g)
{
    const auto cornerSize = clipIndicator.getHeight() / 2.0f;

    g.setColour (isClipShown ? colours::racecarRed : colours::plainWhite);
    g.fillRoundedRectangle (clipIndicator, cornerSize);

    g.setColour (colours::plainBlack);
    g.drawRoundedRectangle (clipIndicator,
                            cornerSize,
                            kClipIndicatorOutlineThickness * scaleFactor);

    const auto font = meter_drawing::getToteBagLookAndFeel (*this).getMeterNameFont();

    g.setColour (isClipShown ? colours::plainWhite : colours::clipOffGrey);
    g.setFont (font.withPointHeight (kClipFontHeight * scaleFactor));
    g.drawText ("CLIP", clipIndicator, juce::Justification::centred, false);
}

void LevelMeter::drawScale (juce::Graphics& g)
{
    const auto distance = kScaleDistance * scaleFactor;
    const auto isScaleOnRight = scaleSide == ScaleSide::right;
    const auto x =
        isScaleOnRight ? housing.getRight() + distance : housing.getX() - distance;

    for (const auto decibels : kScaleNumbers)
    {
        const auto y = housing.getBottom() - getBarHeight (decibels);

        meter_drawing::drawScaleNumber (g,
                                        *this,
                                        decibels,
                                        {x, y},
                                        scaleFactor,
                                        isScaleOnRight
                                            ? juce::Justification::centredLeft
                                            : juce::Justification::centredRight);
    }
}

LevelMeter::BarHeights
    LevelMeter::getBarHeights (const LevelBallistics::Levels& levels) const
{
    return {getBarHeight (levels.average),
            getBarHeight (levels.peak),
            getBarHeight (levels.mark)};
}

float LevelMeter::getBarHeight (float decibels) const
{
    const auto proportion = kLevelScale.getProportion (decibels);
    return meter_drawing::snapToVisibleStep (housing.getHeight() * proportion);
}

} // namespace tote_bag
