#pragma once

#include "PluginProcessor.h"
#include "ui/Theme.h"
#include "ui/AnalogMeter.h"
#include "ui/IndicatorLed.h"
#include "ui/KnobComponent.h"
#include "ui/LampButton.h"
#include "ui/ToggleSwitch.h"

#include <array>
#include <atomic>
#include <memory>

namespace lemaster::ui
{
//==============================================================================
/**
    The complete front panel in 1493 x 640 design coordinates.

    The photographed panel is drawn as the background; every interactive
    element (14 knobs, two bypass toggles, three illuminated push-buttons, two
    ballistically animated meters and three pilot lamps) is a live vector
    component placed over the matching hardware feature. The LeMaster wordmark
    and the oncTom lock-up are painted in their own dedicated areas.
*/
class MainPanel final : public juce::Component,
                        private juce::Timer
{
public:
    explicit MainPanel (LeMasterAudioProcessor& processorToUse);
    ~MainPanel() override;

    void paint (juce::Graphics& g) override;

    // Diagnostics used by the tests and the preview renderer.
    int getNumKnobs() const noexcept { return static_cast<int> (knobs.size()); }
    AnalogMeter& getGainReductionMeter() noexcept { return gainReductionMeter; }
    AnalogMeter& getOutputLevelMeter() noexcept { return outputLevelMeter; }
    IndicatorLed& getBypassLed (int channel) noexcept { return channel == 0 ? bypassLedLeft : bypassLedRight; }
    IndicatorLed& getStereoLinkLed() noexcept { return stereoLinkLed; }

private:
    void timerCallback() override;
    void refreshIndicators();

    void paintBranding (juce::Graphics& g) const;
    void paintWordmark (juce::Graphics& g) const;
    void paintLockup (juce::Graphics& g) const;

    LeMasterAudioProcessor& processorRef;
    juce::Image panelImage;
    juce::Image logoImage;

    std::array<std::unique_ptr<KnobComponent>, 14> knobs;

    ToggleSwitch bypassToggleLeft;
    ToggleSwitch bypassToggleRight;

    LampButton bypassLampLeft;
    LampButton bypassLampRight;
    LampButton stereoLinkLamp;

    IndicatorLed bypassLedLeft;
    IndicatorLed bypassLedRight;
    IndicatorLed stereoLinkLed;

    AnalogMeter gainReductionMeter;
    AnalogMeter outputLevelMeter;

    std::atomic<float>* bypassLeftParameter = nullptr;
    std::atomic<float>* bypassRightParameter = nullptr;
    std::atomic<float>* stereoLinkParameter = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};
} // namespace lemaster::ui
