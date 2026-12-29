// 2026 Tote Bag Labs

#pragma once

#include "LevelBallistics.h"
#include "tote_bag/dsp/MeterSource.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

namespace tote_bag
{

/** Shows the average level, the peak and clipping of up to two channels. */
class LevelMeter : public juce::Component
{
public:
    enum class ScaleSide
    {
        left,
        right
    };

    /** The width in a plugin window that is 1000 wide. */
    static constexpr float kDesignWidth = 66.0f;

    LevelMeter (LevelMeterSource& meterSource,
                const juce::String& meterName,
                ScaleSide sideOfScale);

    /** Moves the bars, and repaints them if that is visible. */
    void update (double timestampSeconds);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& event) override;

private:
    /** Heights above the bottom of the housing, in pixels. */
    struct BarHeights
    {
        float average {0.0f};
        float peak {0.0f};
        float mark {0.0f};

        bool operator== (const BarHeights& other) const
        {
            return juce::exactlyEqual (average, other.average)
                   && juce::exactlyEqual (peak, other.peak)
                   && juce::exactlyEqual (mark, other.mark);
        }
    };

    struct Bars
    {
        int numChannels {LevelMeterSource::kMaximumChannels};
        std::array<BarHeights, LevelMeterSource::kMaximumChannels> channels;

        bool operator== (const Bars&) const = default;
    };

    float getBarHeight (float decibels) const;
    BarHeights getBarHeights (const LevelBallistics::Levels& levels) const;
    void layOutClipIndicator();

    void updateBars (float elapsedSeconds);
    void updateClipIndicator();
    Bars advanceBars (float elapsedSeconds);

    void drawBars (juce::Graphics& g) const;
    void drawChannels (juce::Graphics& g) const;
    void drawChannel (juce::Graphics& g,
                      const BarHeights& heights,
                      juce::Rectangle<float> area) const;
    void drawLevels (juce::Graphics& g,
                     const BarHeights& heights,
                     juce::Rectangle<float> area) const;
    void drawMark (juce::Graphics& g, float height, juce::Rectangle<float> area) const;
    void drawChannelDivider (juce::Graphics& g) const;
    void drawFullScaleLine (juce::Graphics& g) const;
    void drawClipIndicator (juce::Graphics& g);
    void drawScale (juce::Graphics& g);

    LevelMeterSource& source;
    const ScaleSide scaleSide;

    std::array<LevelBallistics, LevelMeterSource::kMaximumChannels> channelBallistics;
    RefreshClock clock;

    Bars bars;
    bool isClipShown {false};

    float scaleFactor {1.0f};
    juce::Rectangle<float> housing;
    juce::Rectangle<int> housingRepaintArea;
    juce::Rectangle<float> clipIndicator;
    juce::Rectangle<int> clipIndicatorRepaintArea;

    juce::VBlankAttachment vBlankAttachment {this, [this] (double timestampSeconds) {
                                                 update (timestampSeconds);
                                             }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LevelMeter)
};

} // namespace tote_bag
