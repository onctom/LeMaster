#pragma once

#include "Parameters.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace lemaster::ui
{
//==============================================================================
/**
    Machined aluminium rotary control for one front-panel parameter.

    The knob is a real juce::Slider, so mouse drag, mouse wheel, double-click
    reset, keyboard arrows and host automation all behave natively. The artwork
    (fluted skirt, illuminated value arc, turned cap and pointer) is painted in
    vectors and a small readout pill appears while the control is in use.
*/
class KnobComponent final : public juce::Slider
{
public:
    KnobComponent (juce::AudioProcessorValueTreeState& state, int channel, Control controlToUse);

    juce::String getTooltip() override;
    void paint (juce::Graphics& g) override;

    /** Forces the readout pill on or off (used by the documentation renderer). */
    void setReadoutForced (bool shouldShowReadout);

    void mouseEnter (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;
    void focusGained (FocusChangeType cause) override;
    void focusLost (FocusChangeType cause) override;

private:
    float knobProportion() noexcept;

    int channel;
    Control control;
    juce::String displayName;
    juce::RangedAudioParameter* parameter = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    bool hovered = false;
    bool readoutForced = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobComponent)
};
} // namespace lemaster::ui
