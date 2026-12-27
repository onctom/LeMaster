#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace lemaster::ui
{
//==============================================================================
/** Small jewel indicator lamp used beside the front-panel switches. */
class IndicatorLed final : public juce::Component
{
public:
    explicit IndicatorLed (juce::Colour colourWhenLit);

    void setLit (bool shouldBeLit);
    bool isLit() const noexcept { return lit; }

    void paint (juce::Graphics& g) override;

private:
    juce::Colour onColour;
    bool lit = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IndicatorLed)
};
} // namespace lemaster::ui
