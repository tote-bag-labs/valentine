#pragma once

#include "ComponentTestHelpers.h"
#include "ProcessorTestHelpers.h"

#include "tote_bag/dsp/MeterSource.h"
#include "tote_bag/juce_gui/components/meters/GainReductionMeter.h"
#include "tote_bag/juce_gui/components/meters/LevelMeter.h"
#include "tote_bag/juce_gui/components/meters/MeterScale.h"
#include "tote_bag/juce_gui/lookandfeel/LookAndFeel.h"

#include <array>
#include <memory>

inline constexpr auto testRefreshSeconds = 1.0 / 60.0;
inline constexpr auto numPixelsOfRedIndicator = 300;

/** Refreshes meters without a screen. */
struct RefreshFixture
{
    template <typename Meter>
    void refresh (Meter& meter, double seconds = testRefreshSeconds)
    {
        const auto end = timestampSeconds + seconds;

        while (timestampSeconds < end)
        {
            timestampSeconds += testRefreshSeconds;
            meter.update (timestampSeconds);
        }
    }

    double timestampSeconds {0.0};
};

/** One meter outside the plugin. */
template <typename Source, typename Meter>
struct MeterFixture : RefreshFixture
{
    template <typename... Arguments>
    explicit MeterFixture (Arguments... arguments)
        : meter (source, arguments...)
    {
        meter.setLookAndFeel (&lookAndFeel);
        meter.setVisible (true);
        setScaleFactor (1);
    }

    ~MeterFixture()
    {
        meter.setLookAndFeel (nullptr);
    }

    void setScaleFactor (int newScaleFactor)
    {
        constexpr auto designHeight = 480;

        scaleFactor = newScaleFactor;
        meter.setSize (juce::roundToInt (Meter::kDesignWidth) * scaleFactor,
                       designHeight * scaleFactor);
    }

    juce::Colour getColour (float designX, float proportionFromTop)
    {
        constexpr auto barTop = 30.0f;
        constexpr auto barHeight = 430.0f;
        const auto designY = barTop + barHeight * proportionFromTop;
        const auto scale = static_cast<float> (scaleFactor);
        const auto image = meter.createComponentSnapshot (meter.getLocalBounds());

        return image.getPixelAt (static_cast<int> (designX * scale),
                                 static_cast<int> (designY * scale));
    }

    tote_bag::LookAndFeel lookAndFeel;
    Source source;
    Meter meter;
    int scaleFactor {1};
};

struct LevelMeterFixture : MeterFixture<tote_bag::LevelMeterSource, tote_bag::LevelMeter>
{
    LevelMeterFixture()
        : MeterFixture ("IN", tote_bag::LevelMeter::ScaleSide::right)
    {
    }

    juce::Colour getBarColour (float decibels, int channel = 0)
    {
        constexpr std::array barCenters {15.0f, 33.0f};
        return getColour (barCenters[static_cast<size_t> (channel)],
                          1.0f - tote_bag::kLevelScale.getProportion (decibels));
    }
};

struct GainReductionMeterFixture
    : MeterFixture<tote_bag::GainReductionMeterSource, tote_bag::GainReductionMeter>
{
    GainReductionMeterFixture()
        : MeterFixture ("GR")
    {
    }

    juce::Colour getBarColour (float decibels)
    {
        constexpr auto barCenterX = 28.0f;
        return getColour (barCenterX,
                          tote_bag::kGainReductionScale.getProportion (decibels));
    }
};
