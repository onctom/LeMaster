#include "ui/LampButton.h"
#include "ui/Theme.h"

namespace lemaster::ui
{
LampButton::LampButton (juce::AudioProcessorValueTreeState& state,
                        const juce::String& parameterID,
                        juce::String displayNameToUse,
                        bool litWhenToggleStateIsOn,
                        juce::String trueStateTextToUse,
                        juce::String falseStateTextToUse)
    : juce::Button (displayNameToUse),
      displayName (std::move (displayNameToUse)),
      trueStateText (std::move (trueStateTextToUse)),
      falseStateText (std::move (falseStateTextToUse)),
      litWhenOn (litWhenToggleStateIsOn)
{
    setClickingTogglesState (true);
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setName (displayName);
    setTitle (displayName);
    setDescription (displayName + " illuminated push-button");

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, parameterID, *this);
}

juce::String LampButton::getTooltip()
{
    return displayName + ": " + (getToggleState() ? trueStateText : falseStateText);
}

void LampButton::paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto s = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 64.0f;

    if (s <= 0.0f)
        return;

    const auto centre = bounds.getCentre();
    const auto lit = litWhenOn ? getToggleState() : ! getToggleState();
    const auto hovered = shouldDrawButtonAsHighlighted || isMouseOver (true) || hasKeyboardFocus (false);

    // Contact shadow.
    drawRadialGlow (g, centre.translated (0.0f, 2.5f * s), 32.0f * s, juce::Colour (0x99000000));

    // Warm halo when the lamp is lit.
    if (lit)
        drawRadialGlow (g, centre, (hovered ? 31.0f : 29.0f) * s,
                        juce::Colour (0x55ffb455));

    // Chrome bezel.
    {
        constexpr float bezelRadius = 22.0f;
        juce::ColourGradient bezel (juce::Colour (0xffbcc1c6),
                                    centre.x - 8.0f * s, centre.y - 10.0f * s,
                                    juce::Colour (0xff08090a),
                                    centre.x + 10.0f * s, centre.y + 12.0f * s, true);
        bezel.addColour (0.32, juce::Colour (0xff5d6267));
        bezel.addColour (0.66, juce::Colour (0xff23262a));
        bezel.addColour (0.86, juce::Colour (0xff101113));
        g.setGradientFill (bezel);
        g.fillEllipse (centre.x - bezelRadius * s, centre.y - bezelRadius * s,
                       bezelRadius * 2.0f * s, bezelRadius * 2.0f * s);

        g.setColour (juce::Colours::black.withAlpha (0.70f));
        g.drawEllipse (centre.x - bezelRadius * s, centre.y - bezelRadius * s,
                       bezelRadius * 2.0f * s, bezelRadius * 2.0f * s, 1.0f * s);
    }

    // Machined rim highlights.
    {
        const auto rimRadius = 20.9f * s;
        g.setColour (juce::Colours::white.withAlpha (0.36f));
        g.strokePath (makeArcPath (centre, rimRadius, -132.0f, -28.0f),
                      juce::PathStrokeType (1.4f * s, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::black.withAlpha (0.52f));
        g.strokePath (makeArcPath (centre, rimRadius + 0.2f * s, 42.0f, 142.0f),
                      juce::PathStrokeType (1.8f * s, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
    }

    // Dark recessed lamp well.
    {
        const auto wellRadius = 18.0f * s;
        juce::ColourGradient well (juce::Colour (0xff1c1e20),
                                   centre.x, centre.y - wellRadius * 0.2f,
                                   juce::Colour (0xff040506),
                                   centre.x + wellRadius, centre.y, true);
        g.setGradientFill (well);
        g.fillEllipse (centre.x - wellRadius, centre.y - wellRadius,
                       wellRadius * 2.0f, wellRadius * 2.0f);

        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawEllipse (centre.x - wellRadius, centre.y - wellRadius,
                       wellRadius * 2.0f, wellRadius * 2.0f, 1.2f * s);

        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (centre.x - 16.6f * s, centre.y - 16.6f * s,
                       33.2f * s, 33.2f * s, 0.8f * s);
    }

    // Glass lens / diffuser.
    {
        constexpr float lensRadius = 13.2f;

        if (lit)
        {
            juce::ColourGradient lens (juce::Colour (0xffffffff),
                                       centre.x - 4.0f * s, centre.y - 5.0f * s,
                                       juce::Colour (0xffb86820),
                                       centre.x + 11.0f * s, centre.y + 12.0f * s, true);
            lens.addColour (0.22, juce::Colour (0xfffff8e7));
            lens.addColour (0.50, juce::Colour (0xffffe2a4));
            lens.addColour (0.78, juce::Colour (0xfff0ae56));
            g.setGradientFill (lens);
            g.fillEllipse (centre.x - lensRadius * s, centre.y - lensRadius * s,
                           lensRadius * 2.0f * s, lensRadius * 2.0f * s);

            g.setColour (juce::Colour (0xfffff1cc).withAlpha (0.82f));
            g.drawEllipse (centre.x - 12.6f * s, centre.y - 12.6f * s,
                           25.2f * s, 25.2f * s, 1.1f * s);

            // Specular bloom inside the glass.
            g.setColour (juce::Colours::white.withAlpha (0.56f));
            g.fillEllipse (centre.x - 6.4f * s, centre.y - 7.6f * s, 7.4f * s, 4.2f * s);
            g.setColour (juce::Colours::white.withAlpha (0.26f));
            g.fillEllipse (centre.x + 2.4f * s, centre.y + 4.4f * s, 5.0f * s, 2.6f * s);
        }
        else
        {
            juce::ColourGradient lens (juce::Colour (0xff82735a),
                                       centre.x - 4.0f * s, centre.y - 5.0f * s,
                                       juce::Colour (0xff0d0c0b),
                                       centre.x + 10.0f * s, centre.y + 11.0f * s, true);
            lens.addColour (0.30, juce::Colour (0xff4c4234));
            lens.addColour (0.66, juce::Colour (0xff25211c));
            lens.addColour (0.90, juce::Colour (0xff141210));
            g.setGradientFill (lens);
            g.fillEllipse (centre.x - lensRadius * s, centre.y - lensRadius * s,
                           lensRadius * 2.0f * s, lensRadius * 2.0f * s);

            g.setColour (juce::Colour (0xff9c865f).withAlpha (0.35f));
            g.drawEllipse (centre.x - 12.6f * s, centre.y - 12.6f * s,
                           25.2f * s, 25.2f * s, 1.0f * s);

            // Dim glass reflection.
            g.setColour (juce::Colours::white.withAlpha (0.20f));
            g.strokePath (makeArcPath (centre, 9.4f * s, -132.0f, -62.0f),
                          juce::PathStrokeType (1.6f * s, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
        }

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawEllipse (centre.x - lensRadius * s, centre.y - lensRadius * s,
                       lensRadius * 2.0f * s, lensRadius * 2.0f * s, 0.9f * s);
    }

    if (shouldDrawButtonAsDown)
    {
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        g.fillEllipse (centre.x - 13.0f * s, centre.y - 13.0f * s, 26.0f * s, 26.0f * s);
    }

    if (hovered)
    {
        g.setColour (palette::brassBright.withAlpha (0.48f));
        g.drawEllipse (centre.x - 23.4f * s, centre.y - 23.4f * s,
                       46.8f * s, 46.8f * s, 1.2f * s);
    }
}
} // namespace lemaster::ui
