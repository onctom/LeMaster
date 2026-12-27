#include "ui/KnobComponent.h"
#include "ui/Theme.h"

#include <cmath>

namespace lemaster::ui
{
namespace
{
constexpr float minimumAngle = -135.0f;
constexpr float maximumAngle =  135.0f;

/** Draws a glowing, rounded stroke along a two-point line. */
void drawRoundedNeedle (juce::Graphics& g, juce::Point<float> from, juce::Point<float> to,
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
KnobComponent::KnobComponent (juce::AudioProcessorValueTreeState& state, int channelToUse,
                              Control controlToUse)
    : channel (channelToUse),
      control (controlToUse),
      displayName (controlDisplayName (channelToUse, controlToUse))
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (220);
    setVelocityBasedMode (false);
    setScrollWheelEnabled (true);
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setName (displayName);
    setTitle (displayName);
    setDescription (displayName + " rotary control: drag up or down, use the mouse wheel, "
                                 "or press arrow keys. Double-click to reset.");

    parameter = state.getParameter (parameterIdFor (channel, control));
    jassert (parameter != nullptr);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, parameterIdFor (channel, control), *this);

    // SliderAttachment resets to a normalised default; use the real value instead.
    setDoubleClickReturnValue (true, Params::defaultFor (control));
}

float KnobComponent::knobProportion() noexcept
{
    return juce::jlimit (0.0f, 1.0f, static_cast<float> (valueToProportionOfLength (getValue())));
}

void KnobComponent::setReadoutForced (bool shouldShowReadout)
{
    if (readoutForced == shouldShowReadout)
        return;

    readoutForced = shouldShowReadout;
    repaint();
}

juce::String KnobComponent::getTooltip()
{
    const auto valueText = parameter != nullptr ? parameter->getCurrentValueAsText()
                                                : getTextFromValue (getValue());

    return displayName + ": " + valueText;
}

void KnobComponent::mouseEnter (const juce::MouseEvent& event)
{
    juce::Slider::mouseEnter (event);
    hovered = true;
    repaint();
}

void KnobComponent::mouseExit (const juce::MouseEvent& event)
{
    juce::Slider::mouseExit (event);
    hovered = false;
    repaint();
}

void KnobComponent::focusGained (FocusChangeType cause)
{
    juce::Slider::focusGained (cause);
    repaint();
}

void KnobComponent::focusLost (FocusChangeType cause)
{
    juce::Slider::focusLost (cause);
    repaint();
}

//==============================================================================
void KnobComponent::paint (juce::Graphics& g)
{
    const auto centre = juce::Point<float> (52.0f, 48.0f);
    const auto proportion = knobProportion();
    const auto angle = minimumAngle + (maximumAngle - minimumAngle) * proportion;
    const auto active = hovered || readoutForced || isMouseOverOrDragging() || hasKeyboardFocus (false);

    // The four timing knobs of the original hardware are slightly smaller than
    // the gain knobs. Matching those diameters hides the photographed knobs
    // completely and keeps the artwork's tick rings evenly spaced.
    const auto knobScale = (control == Control::attack || control == Control::release) ? 0.985f : 1.085f;

    // The complete knob artwork is authored around a 36.6 px reference radius.
    {
    juce::Graphics::ScopedSaveState knobState (g);
    g.addTransform (juce::AffineTransform::scale (knobScale, knobScale).translated (centre.x * (1.0f - knobScale),
                                                                                    centre.y * (1.0f - knobScale)));

    // ------------------------------------------------------------------
    // Soft contact shadow under the skirt
    // ------------------------------------------------------------------
    drawRadialGlow (g, centre.translated (0.6f, 4.0f), 45.0f, juce::Colour (0xb0000000));

    // ------------------------------------------------------------------
    // Fluted outer skirt
    // ------------------------------------------------------------------
    const auto skirtCentre = centre.translated (0.0f, 0.6f);
    constexpr float skirtRadius = 36.6f;

    {
        juce::ColourGradient skirt (juce::Colour (0xff70747a),
                                    skirtCentre.x - 12.0f, skirtCentre.y - 15.0f,
                                    juce::Colour (0xff050607),
                                    skirtCentre.x + 17.0f, skirtCentre.y + 21.0f, true);
        skirt.addColour (0.30, juce::Colour (0xff36393d));
        skirt.addColour (0.62, juce::Colour (0xff1d1f22));
        skirt.addColour (0.85, juce::Colour (0xff0c0d0f));
        g.setGradientFill (skirt);
        g.fillEllipse (skirtCentre.x - skirtRadius, skirtCentre.y - skirtRadius,
                       skirtRadius * 2.0f, skirtRadius * 2.0f);
    }

    {
        constexpr int numKnurls = 56;

        for (int i = 0; i < numKnurls; ++i)
        {
            const auto degrees = 360.0f * static_cast<float> (i) / static_cast<float> (numKnurls);
            const auto radians = juce::degreesToRadians (degrees);
            const auto light = 0.5f - 0.34f * std::sin (radians) - 0.16f * std::cos (radians);
            const auto from = pointOnCircle (skirtCentre, 32.2f, degrees);
            const auto to   = pointOnCircle (skirtCentre, 36.1f, degrees);

            g.setColour ((i % 2 == 0)
                             ? juce::Colours::white.withAlpha (0.05f + 0.11f * juce::jlimit (0.0f, 1.0f, light))
                             : juce::Colours::black.withAlpha (0.40f));
            g.drawLine (from.x, from.y, to.x, to.y, 1.1f);
        }

        g.setColour (juce::Colours::white.withAlpha (0.26f));
        g.strokePath (makeArcPath (skirtCentre, skirtRadius - 1.1f, -128.0f, -18.0f),
                      juce::PathStrokeType (1.2f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.strokePath (makeArcPath (skirtCentre, skirtRadius - 1.2f, 28.0f, 150.0f),
                      juce::PathStrokeType (1.7f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
    }

    // ------------------------------------------------------------------
    // Illuminated value arc (270 degree sweep)
    // ------------------------------------------------------------------
    {
        constexpr float arcRadius = 30.8f;
        const auto clampedAngle = juce::jlimit (minimumAngle, maximumAngle, angle);

        g.setColour (juce::Colours::black.withAlpha (0.62f));
        g.strokePath (makeArcPath (centre, arcRadius, minimumAngle, maximumAngle),
                      juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));

        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.strokePath (makeArcPath (centre, arcRadius + 1.3f, minimumAngle, maximumAngle),
                      juce::PathStrokeType (0.8f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));

        if (clampedAngle > minimumAngle + 0.5f)
        {
            const auto valueArc = makeArcPath (centre, arcRadius, minimumAngle, clampedAngle);

            g.setColour (palette::amber.withAlpha (0.20f));
            g.strokePath (valueArc, juce::PathStrokeType (5.4f, juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));

            juce::ColourGradient arcColour (palette::brass, centre.x - arcRadius, centre.y - arcRadius,
                                            palette::brassBright, centre.x + arcRadius, centre.y + arcRadius, false);
            g.setGradientFill (arcColour);
            g.strokePath (valueArc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved,
                                                          juce::PathStrokeType::rounded));

            const auto tip = pointOnCircle (centre, arcRadius, clampedAngle);
            drawRadialGlow (g, tip, 7.0f, palette::amber.withAlpha (0.55f));
            g.setColour (palette::ivoryBright);
            g.fillEllipse (tip.x - 2.0f, tip.y - 2.0f, 4.0f, 4.0f);
        }
    }

    // ------------------------------------------------------------------
    // Machined bevel and brushed cap
    // ------------------------------------------------------------------
    {
        constexpr float bevelRadius = 29.3f;
        juce::ColourGradient bevel (juce::Colour (0xffa8adb3),
                                    centre.x - 16.0f, centre.y - 20.0f,
                                    juce::Colour (0xff131416),
                                    centre.x + 18.0f, centre.y + 22.0f, false);
        bevel.addColour (0.42, juce::Colour (0xff4a4e54));
        bevel.addColour (0.72, juce::Colour (0xff26292d));
        g.setGradientFill (bevel);
        g.fillEllipse (centre.x - bevelRadius, centre.y - bevelRadius,
                       bevelRadius * 2.0f, bevelRadius * 2.0f);

        g.setColour (juce::Colours::black.withAlpha (0.60f));
        g.drawEllipse (centre.x - bevelRadius, centre.y - bevelRadius,
                       bevelRadius * 2.0f, bevelRadius * 2.0f, 1.0f);
    }

    constexpr float capRadius = 27.2f;
    {
        juce::ColourGradient cap (juce::Colour (0xff7a7f86),
                                  centre.x - 10.0f, centre.y - 12.0f,
                                  juce::Colour (0xff08090a),
                                  centre.x + 15.0f, centre.y + 17.0f, true);
        cap.addColour (0.28, juce::Colour (0xff3e4247));
        cap.addColour (0.58, juce::Colour (0xff232629));
        cap.addColour (0.82, juce::Colour (0xff111214));
        g.setGradientFill (cap);
        g.fillEllipse (centre.x - capRadius, centre.y - capRadius,
                       capRadius * 2.0f, capRadius * 2.0f);

        // Brushed-metal sheen across the upper-left shoulder.
        juce::Graphics::ScopedSaveState saved (g);
        juce::Path capClip;
        capClip.addEllipse (centre.x - capRadius + 0.8f, centre.y - capRadius + 0.8f,
                            (capRadius - 0.8f) * 2.0f, (capRadius - 0.8f) * 2.0f);
        g.reduceClipRegion (capClip);

        {
            juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.20f),
                                        centre.x - 24.0f, centre.y - 26.0f,
                                        juce::Colours::white.withAlpha (0.0f),
                                        centre.x + 12.0f, centre.y + 10.0f, false);
            g.setGradientFill (sheen);
            g.fillRect (centre.x - capRadius - 2.0f, centre.y - capRadius - 2.0f,
                        capRadius * 2.0f + 4.0f, capRadius * 2.0f + 4.0f);
        }

        {
            juce::ColourGradient shade (juce::Colours::black.withAlpha (0.0f),
                                        centre.x - 6.0f, centre.y - 8.0f,
                                        juce::Colours::black.withAlpha (0.42f),
                                        centre.x + 22.0f, centre.y + 25.0f, false);
            g.setGradientFill (shade);
            g.fillRect (centre.x - capRadius - 2.0f, centre.y - capRadius - 2.0f,
                        capRadius * 2.0f + 4.0f, capRadius * 2.0f + 4.0f);
        }

        // Fine lathe-turned grooves.
        for (const auto radius : { 22.4f, 21.2f })
        {
            g.setColour (juce::Colours::black.withAlpha (radius > 22.0f ? 0.28f : 0.20f));
            g.drawEllipse (centre.x - radius, centre.y - radius,
                           radius * 2.0f, radius * 2.0f, 0.9f);
        }

        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawEllipse (centre.x - 20.3f, centre.y - 20.3f, 40.6f, 40.6f, 0.8f);
    }

    g.setColour (juce::Colours::black.withAlpha (0.72f));
    g.drawEllipse (centre.x - capRadius, centre.y - capRadius,
                   capRadius * 2.0f, capRadius * 2.0f, 1.3f);

    // ------------------------------------------------------------------
    // Ivory pointer and brass tip
    // ------------------------------------------------------------------
    {
        const auto inner = pointOnCircle (centre, 8.2f, angle);
        const auto outer = pointOnCircle (centre, 25.2f, angle);
        const auto tip   = pointOnCircle (centre, 25.4f, angle);

        drawRoundedNeedle (g, inner.translated (1.1f, 1.5f), outer.translated (1.1f, 1.5f),
                           3.4f, juce::Colours::black.withAlpha (0.55f));
        drawRoundedNeedle (g, inner, outer, 6.2f, palette::amber.withAlpha (0.22f));
        drawRoundedNeedle (g, inner, outer, 2.6f, palette::ivoryBright);

        drawRadialGlow (g, tip, 5.0f, palette::amber.withAlpha (0.35f));
        g.setColour (palette::ivoryBright);
        g.fillEllipse (tip.x - 2.0f, tip.y - 2.0f, 4.0f, 4.0f);
    }

    }

    // ------------------------------------------------------------------
    // Hover / focus ring and readout pill
    // ------------------------------------------------------------------
    if (active)
    {
        const auto ringRadius = 38.2f * knobScale;
        g.setColour (palette::brassBright.withAlpha (0.42f));
        g.drawEllipse (centre.x - ringRadius, centre.y - ringRadius,
                       ringRadius * 2.0f, ringRadius * 2.0f, 1.1f);

        const auto text = Params::formatControlValue (control, static_cast<float> (getValue()));
        const auto font = semiBoldFont (14.5f);
        const auto textWidth = juce::GlyphArrangement::getStringWidth (font, text);
        const auto pillWidth  = juce::jmax (54.0f, textWidth + 22.0f);
        const auto pillHeight = 20.0f;
        const auto pill = juce::Rectangle<float> (centre.x - pillWidth * 0.5f,
                                                  centre.y + 47.0f - pillHeight * 0.5f,
                                                  pillWidth, pillHeight);

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (pill.translated (0.0f, 1.5f), pillHeight * 0.5f);

        g.setColour (juce::Colour (0xf20b0c0d));
        g.fillRoundedRectangle (pill, pillHeight * 0.5f);

        g.setColour (palette::brass.withAlpha (0.68f));
        g.drawRoundedRectangle (pill.reduced (0.5f), pillHeight * 0.5f, 1.0f);

        g.setColour (palette::ivoryBright);
        g.setFont (font);
        g.drawText (text, pill, juce::Justification::centred, false);
    }
}
} // namespace lemaster::ui
