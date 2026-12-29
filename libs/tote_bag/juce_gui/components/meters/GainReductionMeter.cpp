// 2026 Tote Bag Labs

#include "GainReductionMeter.h"

#include "MeterDrawing.h"
#include "MeterScale.h"
#include "tote_bag/juce_gui/lookandfeel/LookAndFeelConstants.h"

#include <algorithm>

namespace tote_bag
{

namespace
{
constexpr float kHousingX = 20.0f;
constexpr float kHousingWidth = 16.0f;
constexpr float kScaleDistance = 5.0f;

/** Keeps the first and last numbers of the scale beside the bar. */
constexpr float kScaleNumberMargin = 5.0f;
} // namespace

GainReductionMeter::GainReductionMeter (GainReductionMeterSource& meterSource,
                                        const juce::String& meterName)
    : juce::Component (meterName)
    , source (meterSource)
{
    // The reduction since the last window was closed is out of date.
    source.takeSmallestGain();
}

void GainReductionMeter::update (double timestampSeconds)
{
    const auto elapsedSeconds = clock.advance (timestampSeconds);
    const auto reductions =
        ballistics.advance (source.takeSmallestGain(), elapsedSeconds);
    const auto newBar = getBarDepths (reductions);
    if (newBar != bar)
    {
        bar = newBar;
        repaint (housingRepaintArea);
    }
}

void GainReductionMeter::resized()
{
    scaleFactor = static_cast<float> (getWidth()) / kDesignWidth;
    housing = meter_drawing::getHousing (*this, kHousingX, kHousingWidth, scaleFactor);
    housingRepaintArea = meter_drawing::getHousingRepaintArea (housing, scaleFactor);
}

void GainReductionMeter::paint (juce::Graphics& g)
{
    if (g.clipRegionIntersects (housingRepaintArea))
    {
        meter_drawing::drawHousing (g, housing, scaleFactor, [this, &g] { drawBar (g); });
    }

    if (!housingRepaintArea.contains (g.getClipBounds()))
    {
        drawScale (g);
        meter_drawing::drawName (g, *this, housing, scaleFactor, getName());
    }
}

void GainReductionMeter::drawBar (juce::Graphics& g) const
{
    g.setColour (colours::sliderGrey);
    g.fillRect (housing.withHeight (bar.reduction));

    if (bar.mark > 0.0f)
    {
        g.setColour (colours::plainBlack);
        meter_drawing::drawMark (g, housing, housing.getY() + bar.mark, scaleFactor);
    }
}

void GainReductionMeter::drawScale (juce::Graphics& g)
{
    const auto margin = kScaleNumberMargin * scaleFactor;
    const auto x = housing.getX() - kScaleDistance * scaleFactor;

    for (const auto decibels : kGainReductionScale.decibelPoints)
    {
        const auto y = std::clamp (housing.getY() + getDepth (decibels),
                                   housing.getY() + margin,
                                   housing.getBottom() - margin);

        meter_drawing::drawScaleNumber (g,
                                        *this,
                                        decibels,
                                        {x, y},
                                        scaleFactor,
                                        juce::Justification::centredRight);
    }
}

GainReductionMeter::BarDepths GainReductionMeter::getBarDepths (
    GainReductionBallistics::Reductions reductions) const
{
    return {getDepth (reductions.current), getDepth (reductions.mark)};
}

float GainReductionMeter::getDepth (float decibels) const
{
    const auto proportion = kGainReductionScale.getProportion (decibels);
    return meter_drawing::snapToVisibleStep (housing.getHeight() * proportion);
}

} // namespace tote_bag
