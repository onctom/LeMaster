#include "PluginEditor.h"

namespace lemaster
{
LeMasterAudioProcessorEditor::LeMasterAudioProcessorEditor (LeMasterAudioProcessor& processorToControl)
    : AudioProcessorEditor (&processorToControl),
      processorRef (processorToControl),
      mainPanel (processorToControl),
      tooltipWindow (this, 650)
{
    setOpaque (true);
    setWantsKeyboardFocus (false);

    addAndMakeVisible (mainPanel);

    setResizable (true, true);
    setResizeLimits (ui::layout::minimumWidth, ui::layout::minimumHeight,
                     ui::layout::maximumWidth, ui::layout::maximumHeight);

    if (auto* boundsConstrainer = getConstrainer())
        boundsConstrainer->setFixedAspectRatio (ui::layout::aspectRatio);

    setSize (ui::layout::preferredWidth, ui::layout::preferredHeight);
}

LeMasterAudioProcessorEditor::~LeMasterAudioProcessorEditor() = default;

void LeMasterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff050607));
}

void LeMasterAudioProcessorEditor::resized()
{
    const auto width  = static_cast<float> (getWidth());
    const auto height = static_cast<float> (getHeight());
    const auto scale  = juce::jmin (width / static_cast<float> (ui::layout::designWidth),
                                    height / static_cast<float> (ui::layout::designHeight));

    const auto offsetX = (width  - static_cast<float> (ui::layout::designWidth)  * scale) * 0.5f;
    const auto offsetY = (height - static_cast<float> (ui::layout::designHeight) * scale) * 0.5f;

    mainPanel.setBounds (0, 0, ui::layout::designWidth, ui::layout::designHeight);
    mainPanel.setTransform (juce::AffineTransform::scale (scale).translated (offsetX, offsetY));
}
} // namespace lemaster
