#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace lemaster::ui
{
//==============================================================================
/**
    Large illuminated push-button.

    The lamp glows warm ivory while the controlled function is engaged and
    falls dark when it is switched off. Clicks toggle the attached boolean
    parameter directly.
*/
class LampButton final : public juce::Button
{
public:
    LampButton (juce::AudioProcessorValueTreeState& state,
                const juce::String& parameterID,
                juce::String displayName,
                bool litWhenToggleStateIsOn,
                juce::String trueStateText,
                juce::String falseStateText);

    juce::String getTooltip() override;
    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override;

private:
    juce::String displayName;
    juce::String trueStateText;
    juce::String falseStateText;
    bool litWhenOn = true;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LampButton)
};
} // namespace lemaster::ui
