// 2026 Tote Bag Labs

#pragma once

#include "GainReductionBallistics.h"
#include "MeterBallistics.h"
#include "tote_bag/dsp/MeterSource.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace tote_bag
{

class GainReductionMeter : public juce::Component
{
public:
    /** The width in a plugin window that is 1000 wide. */
    static constexpr float kDesignWidth = 38.0f;

    GainReductionMeter (GainReductionMeterSource& meterSource,
                        const juce::String& meterName);

    /** Shows what was measured since the last call. */
    void update (double timestampSeconds);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    /** Depths below the top of the housing, in pixels. */
    struct BarDepths
    {
        float reduction {0.0f};
        float mark {0.0f};

        bool operator== (const BarDepths& other) const
        {
            return juce::exactlyEqual (reduction, other.reduction)
                   && juce::exactlyEqual (mark, other.mark);
        }
    };

    float getDepth (float decibels) const;
    BarDepths getBarDepths (GainReductionBallistics::Reductions reductions) const;

    void drawBar (juce::Graphics& g) const;
    void drawScale (juce::Graphics& g);

    GainReductionMeterSource& source;

    GainReductionBallistics ballistics;
    RefreshClock clock;

    BarDepths bar;

    float scaleFactor {1.0f};
    juce::Rectangle<float> housing;
    juce::Rectangle<int> housingRepaintArea;

    juce::VBlankAttachment vBlankAttachment {this, [this] (double timestampSeconds) {
                                                 update (timestampSeconds);
                                             }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GainReductionMeter)
};

} // namespace tote_bag
