#include "ComponentTestHelpers.h"

#include "PluginProcessor.h"
#include "gui/panels/ValentineMainPanel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

/** Adds the bounds of every component inside the parent, as seen from the window. */
static void collectBounds (juce::Component& window,
                           juce::Component& parent,
                           std::vector<juce::Rectangle<float>>& bounds)
{
    for (auto* child : parent.getChildren())
    {
        const auto childBounds = child->getLocalBounds().toFloat();
        bounds.push_back (window.getLocalArea (child, childBounds));
        collectBounds (window, *child, bounds);
    }
}

static void setWidth (juce::Component& window, int width)
{
    window.setSize (width, juce::roundToInt (static_cast<float> (width) * 9.0f / 16.0f));
}

static std::vector<juce::Rectangle<float>>
    getBoundsAtWidth (juce::Component& window, juce::Component& panel, int width)
{
    setWidth (window, width);

    std::vector<juce::Rectangle<float>> bounds;
    collectBounds (window, panel, bounds);
    return bounds;
}

static float getLargestDifference (juce::Rectangle<float> first,
                                   juce::Rectangle<float> second)
{
    return std::max ({std::abs (first.getX() - second.getX()),
                      std::abs (first.getY() - second.getY()),
                      std::abs (first.getRight() - second.getRight()),
                      std::abs (first.getBottom() - second.getBottom())});
}

TEST_CASE ("Everything in the window keeps its place when the window is resized",
           "[editor]")
{
    const auto width = GENERATE (700, 701, 1333, 2000);
    CAPTURE (width);

    ValentineAudioProcessor processor;
    const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto* panel = findDescendant<VMainPanel> (*editor);
    REQUIRE (panel != nullptr);

    constexpr auto referenceWidth = 1000;
    const auto referenceBounds = getBoundsAtWidth (*editor, *panel, referenceWidth);
    const auto resizedBounds = getBoundsAtWidth (*editor, *panel, width);
    REQUIRE_FALSE (referenceBounds.empty());
    REQUIRE (resizedBounds.size() == referenceBounds.size());

    const auto scaleFactor = static_cast<float> (width) / referenceWidth;
    auto largestDifference = 0.0f;
    for (size_t index = 0; index < referenceBounds.size(); ++index)
    {
        const auto difference =
            getLargestDifference (resizedBounds[index],
                                  referenceBounds[index] * scaleFactor);
        largestDifference = std::max (largestDifference, difference);
    }

    constexpr auto largestAllowedDifference = 0.01f;
    REQUIRE (largestDifference < largestAllowedDifference);
}

TEST_CASE ("The picture reaches the bottom of the window at any size", "[editor]")
{
    const auto width = GENERATE (700, 1333, 2000);
    CAPTURE (width);

    ValentineAudioProcessor processor;
    const std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    setWidth (*editor, width);

    const auto picture = editor->createComponentSnapshot (editor->getLocalBounds());
    const auto lastRow = picture.getHeight() - 1;
    auto numTransparentPixels = 0;
    for (int column = 0; column < picture.getWidth(); ++column)
    {
        numTransparentPixels += picture.getPixelAt (column, lastRow).isOpaque() ? 0 : 1;
    }

    REQUIRE (numTransparentPixels == 0);
}
