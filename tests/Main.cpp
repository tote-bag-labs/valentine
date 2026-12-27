#include <juce_gui_basics/juce_gui_basics.h>

#include <catch2/catch_session.hpp>

int main (int argumentCount, char* argumentValues[])
{
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;

    return Catch::Session().run (argumentCount, argumentValues);
}
