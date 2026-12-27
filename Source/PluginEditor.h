#pragma once

#include "PluginProcessor.h"
#include "ui/MainPanel.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace lemaster
{
//==============================================================================
/**
    Resizable editor that hosts the 1493 x 640 front panel.

    The panel is laid out once in artwork coordinates and uniformly scaled to
    whatever size the host or user requests, so artwork, vector controls and
    hit targets always stay perfectly aligned.
*/
class LeMasterAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit LeMasterAudioProcessorEditor (LeMasterAudioProcessor& processorToControl);
    ~LeMasterAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    ui::MainPanel& getMainPanel() noexcept { return mainPanel; }
    const ui::MainPanel& getMainPanel() const noexcept { return mainPanel; }

private:
    LeMasterAudioProcessor& processorRef;
    ui::MainPanel mainPanel;
    juce::TooltipWindow tooltipWindow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LeMasterAudioProcessorEditor)
};
} // namespace lemaster
