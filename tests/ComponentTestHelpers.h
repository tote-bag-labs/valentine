#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdlib>
#include <memory>

class RepaintCounter : public juce::CachedComponentImage
{
public:
    explicit RepaintCounter (std::shared_ptr<int> numRepaintsToUpdate)
        : numRepaints (std::move (numRepaintsToUpdate))
    {
    }

    void paint (juce::Graphics&) override
    {
    }

    bool invalidateAll() override
    {
        ++*numRepaints;
        return true;
    }

    bool invalidate (const juce::Rectangle<int>&) override
    {
        ++*numRepaints;
        return true;
    }

    void releaseResources() override
    {
    }

private:
    std::shared_ptr<int> numRepaints;
};

inline std::shared_ptr<int> countRepaints (juce::Component& component)
{
    auto numRepaints = std::make_shared<int>();
    component.setCachedComponentImage (new RepaintCounter (numRepaints));

    // Attaching the counter repaints the component.
    *numRepaints = 0;
    return numRepaints;
}

inline bool isSimilar (juce::Colour first, juce::Colour second)
{
    constexpr auto largestDifference = 8;

    return std::abs (first.getRed() - second.getRed()) <= largestDifference
           && std::abs (first.getGreen() - second.getGreen()) <= largestDifference
           && std::abs (first.getBlue() - second.getBlue()) <= largestDifference;
}

inline int countPixels (juce::Component& component, juce::Colour colour)
{
    const auto image = component.createComponentSnapshot (component.getLocalBounds());
    auto numPixels = 0;

    for (int y = 0; y < image.getHeight(); ++y)
    {
        for (int x = 0; x < image.getWidth(); ++x)
        {
            if (isSimilar (image.getPixelAt (x, y), colour))
            {
                ++numPixels;
            }
        }
    }

    return numPixels;
}

inline void click (juce::Component& component)
{
    const auto position = component.getLocalBounds().getCentre().toFloat();
    const auto time = juce::Time::getCurrentTime();

    component.mouseDown (
        juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(),
                          position,
                          juce::ModifierKeys::leftButtonModifier,
                          juce::MouseInputSource::defaultPressure,
                          juce::MouseInputSource::defaultOrientation,
                          juce::MouseInputSource::defaultRotation,
                          juce::MouseInputSource::defaultTiltX,
                          juce::MouseInputSource::defaultTiltY,
                          &component,
                          &component,
                          time,
                          position,
                          time,
                          1,
                          false));
}

/** Returns the first component of a type inside the parent, or null. With a name, only a
 *  component of that name counts.
 */
template <typename ComponentType>
ComponentType* findDescendant (juce::Component& parent, const juce::String& name = {})
{
    for (auto* child : parent.getChildren())
    {
        if (auto* component = dynamic_cast<ComponentType*> (child);
            component != nullptr && (name.isEmpty() || component->getName() == name))
        {
            return component;
        }
        if (auto* component = findDescendant<ComponentType> (*child, name))
        {
            return component;
        }
    }

    return nullptr;
}
