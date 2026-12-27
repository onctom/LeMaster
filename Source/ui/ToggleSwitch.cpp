#include "ui/ToggleSwitch.h"
#include "ui/Theme.h"

#include <cmath>

namespace lemaster::ui
{
namespace
{
juce::Path makeHexagon (juce::Point<float> centre, float radius)
{
    juce::Path path;

    for (int i = 0; i < 6; ++i)
    {
        const auto angle = juce::MathConstants<float>::twoPi * static_cast<float> (i) / 6.0f;
        const auto point = juce::Point<float> (centre.x + radius * std::cos (angle),
                                               centre.y + radius * std::sin (angle));

        if (i == 0)
            path.startNewSubPath (point);
        else
            path.lineTo (point);
    }

    path.closeSubPath();
    return path;
}

void strokeLever (juce::Graphics& g, juce::Point<float> from, juce::Point<float> to,
                  float thickness, juce::Colour colour)
{
    juce::Path line;
    line.startNewSubPath (from);
    line.lineTo (to);
    g.setColour (colour);
    g.strokePath (line, juce::PathStrokeType (thickness,
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
}
} // namespace

//==============================================================================
ToggleSwitch::ToggleSwitch (juce::AudioProcessorValueTreeState& state,
                            const juce::String& parameterID,
                            juce::String displayNameToUse,
                            juce::String trueStateTextToUse,
                            juce::String falseStateTextToUse)
    : juce::Button (displayNameToUse),
      displayName (std::move (displayNameToUse)),
      trueStateText (std::move (trueStateTextToUse)),
      falseStateText (std::move (falseStateTextToUse))
{
    setClickingTogglesState (true);
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setName (displayName);
    setTitle (displayName);
    setDescription (displayName + " toggle switch");

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, parameterID, *this);
}

juce::String ToggleSwitch::getTooltip()
{
    return displayName + ": " + (getToggleState() ? trueStateText : falseStateText);
}

void ToggleSwitch::paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted,
                                bool shouldDrawButtonAsDown)
{
    const auto bounds = getLocalBounds().toFloat();

    if (bounds.isEmpty())
        return;

    const auto centre = bounds.getCentre();
    const auto s = juce::jmin (bounds.getWidth() / 50.0f, bounds.getHeight() / 68.0f);
    const auto hovered = shouldDrawButtonAsHighlighted || isMouseOver (true) || hasKeyboardFocus (false);
    const auto leverDown = getToggleState();

    // Contact shadow on the panel.
    drawRadialGlow (g, centre.translated (0.4f, 3.6f * s), 27.5f * s, juce::Colour (0xa6000000));

    // Chrome hex nut.
    {
        const auto hex = makeHexagon (centre, 19.0f * s);
        juce::ColourGradient fill (juce::Colour (0xffdfe3e6),
                                   centre.x - 9.0f * s, centre.y - 12.0f * s,
                                   juce::Colour (0xff303338),
                                   centre.x + 10.0f * s, centre.y + 13.0f * s, false);
        fill.addColour (0.38, juce::Colour (0xff9da2a7));
        fill.addColour (0.70, juce::Colour (0xff5d6268));
        g.setGradientFill (fill);
        g.fillPath (hex);

        g.setColour (juce::Colours::black.withAlpha (0.80f));
        g.strokePath (hex, juce::PathStrokeType (1.2f * s));

        const auto innerHex = makeHexagon (centre, 16.8f * s);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.strokePath (innerHex, juce::PathStrokeType (0.8f * s));
    }

    // Collar around the lever pivot.
    {
        const auto ringRadius = 13.8f * s;
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.strokePath (makeArcPath (centre, ringRadius, 30.0f, 150.0f),
                      juce::PathStrokeType (1.5f * s, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (0.38f));
        g.strokePath (makeArcPath (centre, ringRadius, -140.0f, -30.0f),
                      juce::PathStrokeType (1.2f * s, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));

        juce::ColourGradient well (juce::Colour (0xff33373b),
                                   centre.x - 2.0f * s, centre.y - 3.0f * s,
                                   juce::Colour (0xff050607),
                                   centre.x + 5.0f * s, centre.y + 6.0f * s, true);
        g.setGradientFill (well);
        g.fillEllipse (centre.x - 12.1f * s, centre.y - 12.1f * s, 24.2f * s, 24.2f * s);

        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawEllipse (centre.x - 12.1f * s, centre.y - 12.1f * s, 24.2f * s, 24.2f * s, 1.0f * s);
    }

    // Bat lever.
    const auto tip = centre.translated (0.0f, (leverDown ? 13.2f : -13.2f) * s);
    {
        strokeLever (g, centre.translated (2.2f * s, 2.6f * s), tip.translated (2.6f * s, 3.0f * s),
                     6.4f * s, juce::Colours::black.withAlpha (0.50f));

        const auto start = centre.translated (0.0f, (leverDown ? 2.0f : -2.0f) * s);
        strokeLever (g, start, tip, 6.3f * s, juce::Colour (0xff131416));
        strokeLever (g, start, tip, 4.4f * s, juce::Colour (0xffb9bec2));

        const auto highlightStart = start.translated (-1.0f * s, 0.0f);
        const auto highlightTip = tip.translated (-1.0f * s, 0.0f);
        strokeLever (g, highlightStart, highlightTip, 1.2f * s, juce::Colours::white.withAlpha (0.62f));

        // Pivot cap.
        juce::ColourGradient collar (juce::Colour (0xffc9cdd0),
                                     centre.x - 2.0f * s, centre.y - 2.4f * s,
                                     juce::Colour (0xff2c2f33),
                                     centre.x + 2.4f * s, centre.y + 2.6f * s, true);
        g.setGradientFill (collar);
        g.fillEllipse (centre.x - 5.8f * s, centre.y - 5.8f * s, 11.6f * s, 11.6f * s);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (centre.x - 5.8f * s, centre.y - 5.8f * s, 11.6f * s, 11.6f * s, 0.9f * s);
    }

    // Chrome ball tip.
    {
        constexpr float ballRadius = 5.5f;
        juce::ColourGradient ball (juce::Colour (0xffffffff),
                                   tip.x - 1.8f * s, tip.y - 2.0f * s,
                                   juce::Colour (0xff2a2d31),
                                   tip.x + 2.8f * s, tip.y + 3.0f * s, true);
        ball.addColour (0.32, juce::Colour (0xffd6dadd));
        ball.addColour (0.68, juce::Colour (0xff868b91));
        g.setGradientFill (ball);
        g.fillEllipse (tip.x - ballRadius * s, tip.y - ballRadius * s,
                       ballRadius * 2.0f * s, ballRadius * 2.0f * s);

        g.setColour (juce::Colours::black.withAlpha (0.78f));
        g.drawEllipse (tip.x - ballRadius * s, tip.y - ballRadius * s,
                       ballRadius * 2.0f * s, ballRadius * 2.0f * s, 0.9f * s);

        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillEllipse (tip.x - 2.3f * s, tip.y - 2.6f * s, 2.6f * s, 2.0f * s);
    }

    if (shouldDrawButtonAsDown)
    {
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.fillPath (makeHexagon (centre, 17.4f * s));
    }

    if (hovered)
    {
        g.setColour (palette::brassBright.withAlpha (0.48f));
        g.drawEllipse (centre.x - 21.0f * s, centre.y - 21.0f * s, 42.0f * s, 42.0f * s, 1.2f * s);
    }
}
} // namespace lemaster::ui
