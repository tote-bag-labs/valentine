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
inline constexpr auto numPixelsOfVisibleBar = 500;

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

/** The plugin with an open editor, whose meters refresh when a test says so. */
struct EditorFixture : RefreshFixture
{
    EditorFixture()
    {
        prepareProcessor (processor);
        openEditor();
    }

    void openEditor()
    {
        editor.reset();
        editor.reset (processor.createEditor());
    }

    template <typename Meter>
    Meter& findMeter (const juce::String& name)
    {
        auto* meter = findDescendant<Meter> (*editor, name);
        jassert (meter != nullptr);
        return *meter;
    }

    void play (float level, double seconds)
    {
        auto signal = makeConstantSignal (level, seconds);
        processInBlocks (processor, signal, processor.getBlockSize());
    }

    void refreshAll (double seconds)
    {
        const auto start = timestampSeconds;
        for (const auto* name : {"IN", "OUT"})
        {
            timestampSeconds = start;
            refresh (findMeter<tote_bag::LevelMeter> (name), seconds);
        }
        timestampSeconds = start;
        refresh (findMeter<tote_bag::GainReductionMeter> ("GR"), seconds);
    }

    void playAndRefresh (float level, double seconds)
    {
        const auto secondsPerBlock = processor.getBlockSize() / testSampleRate;
        const auto secondsPerStep = std::max (testRefreshSeconds, secondsPerBlock);

        for (auto elapsed = 0.0; elapsed < seconds; elapsed += secondsPerStep)
        {
            play (level, secondsPerStep);
            refreshAll (secondsPerStep);
        }
    }

    ValentineAudioProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
};
