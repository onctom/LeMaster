#pragma once

#include "dsp/TubeCompressor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace lemaster::ui
{
//==============================================================================
/**
    Illuminated analog panel meter with two ballistically smoothed needles.

    One meter displays gain reduction (0 dB at the right, 10 dB at the left),
    the other displays output peak level (-30 dBFS at the left, +6 dBFS at the
    right, with a red overload arc). The black needle tracks the left channel,
    the red needle tracks the right channel.
*/
class AnalogMeter final : public juce::Component,
                          public juce::SettableTooltipClient,
                          private juce::Timer
{
public:
    enum class Kind
    {
        gainReduction,
        outputLevel
    };

    AnalogMeter (Kind kindToShow, const dsp::TubeCompressorEngine& engineToRead);
    ~AnalogMeter() override;

    /** Pushes new raw readings (dB of gain reduction or dBFS peak). */
    void updateDisplay (float leftReadingDb, float rightReadingDb,
                        float deltaSeconds = 1.0f / 30.0f) noexcept;

    /** Current smoothed needle readings, for diagnostics and tests. */
    float getDisplayedValue (int channel) const noexcept;

    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    void updateChannel (int channel, float target, float dt) noexcept;
    float angleForValue (float value) const noexcept;
    void paintFace (juce::Graphics& g, const juce::Path& windowClip,
                    juce::Rectangle<float> window) const;
    void paintScale (juce::Graphics& g) const;
    void paintCaption (juce::Graphics& g) const;
    void paintNeedle (juce::Graphics& g, float angleDegrees, juce::Colour body,
                      juce::Colour highlight) const;

    Kind kind;
    const dsp::TubeCompressorEngine& engine;

    float displayed[2] { 0.0f, 0.0f };

    static constexpr float halfSweepDegrees = 46.0f;
    static constexpr float arcRadius        = 90.0f;
    static constexpr float labelRadius      = 102.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalogMeter)
};
} // namespace lemaster::ui
