#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace lemaster::ui
{
//==============================================================================
/**
    Metal bat-handle toggle switch mounted on a chrome hex nut.

    The lever points up when the attached boolean parameter is false and down
    when it is true, mirroring the two outer bypass toggles of the hardware.
*/
class ToggleSwitch final : public juce::Button
{
public:
    ToggleSwitch (juce::AudioProcessorValueTreeState& state,
                  const juce::String& parameterID,
                  juce::String displayName,
                  juce::String trueStateText,
                  juce::String falseStateText);

    juce::String getTooltip() override;
    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override;

private:
    juce::String displayName;
    juce::String trueStateText;
    juce::String falseStateText;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToggleSwitch)
};
} // namespace lemaster::ui
