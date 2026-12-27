#include "ui/IndicatorLed.h"
#include "ui/Theme.h"

namespace lemaster::ui
{
IndicatorLed::IndicatorLed (juce::Colour colourWhenLit)
    : onColour (colourWhenLit)
{
    setInterceptsMouseClicks (false, false);
}

void IndicatorLed::setLit (bool shouldBeLit)
{
    if (lit == shouldBeLit)
        return;

    lit = shouldBeLit;
    repaint();
}

void IndicatorLed::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    if (bounds.isEmpty())
        return;

    const auto centre = bounds.getCentre();
    const auto s = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 30.0f;

    if (lit)
    {
        drawRadialGlow (g, centre, 15.0f * s, onColour.withAlpha (0.46f));
        drawRadialGlow (g, centre, 10.5f * s, onColour.withAlpha (0.42f));
    }

    // Raised dark bezel.
    {
        constexpr float bezelRadius = 8.8f;
        juce::ColourGradient bezel (juce::Colour (0xff595d62),
                                    centre.x - 3.0f * s, centre.y - 4.0f * s,
                                    juce::Colour (0xff08090a),
                                    centre.x + 4.0f * s, centre.y + 5.0f * s, true);
        bezel.addColour (0.5, juce::Colour (0xff24272a));
        g.setGradientFill (bezel);
        g.fillEllipse (centre.x - bezelRadius * s, centre.y - bezelRadius * s,
                       bezelRadius * 2.0f * s, bezelRadius * 2.0f * s);

        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawEllipse (centre.x - bezelRadius * s, centre.y - bezelRadius * s,
                       bezelRadius * 2.0f * s, bezelRadius * 2.0f * s, 0.8f * s);

        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.strokePath (makeArcPath (centre, 7.6f * s, -138.0f, -34.0f),
                      juce::PathStrokeType (0.9f * s, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
    }

    // Glass jewel.
    {
        constexpr float lensRadius = 6.5f;

        if (lit)
        {
            juce::ColourGradient lens (juce::Colours::white.interpolatedWith (onColour, 0.10f),
                                       centre.x - 2.0f * s, centre.y - 2.6f * s,
                                       onColour.darker (0.75f),
                                       centre.x + 4.2f * s, centre.y + 4.8f * s, true);
            lens.addColour (0.32, juce::Colours::white.interpolatedWith (onColour, 0.52f));
            lens.addColour (0.66, onColour);
            lens.addColour (0.88, onColour.darker (0.32f));
            g.setGradientFill (lens);
            g.fillEllipse (centre.x - lensRadius * s, centre.y - lensRadius * s,
                           lensRadius * 2.0f * s, lensRadius * 2.0f * s);

            g.setColour (juce::Colours::white.withAlpha (0.82f));
            g.fillEllipse (centre.x - 3.1f * s, centre.y - 3.5f * s, 2.9f * s, 2.1f * s);
        }
        else
        {
            juce::ColourGradient lens (juce::Colour (0xff6a604f),
                                       centre.x - 2.0f * s, centre.y - 2.6f * s,
                                       juce::Colour (0xff12100d),
                                       centre.x + 4.0f * s, centre.y + 4.6f * s, true);
            lens.addColour (0.38, onColour.withMultipliedSaturation (0.7f).withMultipliedBrightness (0.25f));
            lens.addColour (0.72, juce::Colour (0xff241f19));
            g.setGradientFill (lens);
            g.fillEllipse (centre.x - lensRadius * s, centre.y - lensRadius * s,
                           lensRadius * 2.0f * s, lensRadius * 2.0f * s);

            g.setColour (juce::Colours::white.withAlpha (0.26f));
            g.strokePath (makeArcPath (centre, 4.6f * s, -136.0f, -60.0f),
                          juce::PathStrokeType (1.0f * s, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
        }

        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawEllipse (centre.x - lensRadius * s, centre.y - lensRadius * s,
                       lensRadius * 2.0f * s, lensRadius * 2.0f * s, 0.8f * s);
    }
}
} // namespace lemaster::ui
