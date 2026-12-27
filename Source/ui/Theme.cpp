#include "ui/Theme.h"

#include "LeMasterAssets.h"

#include <cmath>

namespace lemaster::ui
{
namespace
{
juce::Typeface::Ptr makeTypeface (const void* data, int size)
{
    if (data == nullptr || size <= 0)
        return {};

    return juce::Typeface::createSystemTypefaceFor (data, static_cast<size_t> (size));
}

const juce::Typeface::Ptr& mediumTypeface()
{
    static const auto typeface = makeTypeface (LeMasterAssets::BarlowCondensedMedium_ttf,
                                               LeMasterAssets::BarlowCondensedMedium_ttfSize);
    return typeface;
}

const juce::Typeface::Ptr& semiBoldTypeface()
{
    static const auto typeface = makeTypeface (LeMasterAssets::BarlowCondensedSemiBold_ttf,
                                               LeMasterAssets::BarlowCondensedSemiBold_ttfSize);
    return typeface;
}

const juce::Typeface::Ptr& wordmarkTypeface()
{
    static const auto typeface = makeTypeface (LeMasterAssets::CormorantGaramondBold_ttf,
                                               LeMasterAssets::CormorantGaramondBold_ttfSize);
    return typeface;
}

juce::Font fontFromTypeface (const juce::Typeface::Ptr& typeface, float height)
{
    if (typeface == nullptr)
        return juce::Font (juce::FontOptions (height));

    return juce::Font (juce::FontOptions (typeface).withHeight (height));
}
} // namespace

//==============================================================================
juce::Font mediumFont (float height)
{
    return fontFromTypeface (mediumTypeface(), height);
}

juce::Font semiBoldFont (float height)
{
    return fontFromTypeface (semiBoldTypeface(), height);
}

juce::Font wordmarkFont (float height)
{
    return fontFromTypeface (wordmarkTypeface(), height);
}

//==============================================================================
juce::Point<float> pointOnCircle (juce::Point<float> centre, float radius, float degreesFromTop) noexcept
{
    const auto radians = juce::degreesToRadians (degreesFromTop);
    return { centre.x + radius * std::sin (radians),
             centre.y - radius * std::cos (radians) };
}

juce::Path makeArcPath (juce::Point<float> centre, float radius,
                        float fromDegreesFromTop, float toDegreesFromTop)
{
    juce::Path path;

    if (toDegreesFromTop <= fromDegreesFromTop)
        return path;

    path.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                        juce::degreesToRadians (fromDegreesFromTop - 90.0f),
                        juce::degreesToRadians (toDegreesFromTop - 90.0f),
                        true);
    return path;
}

juce::Path makeArchPath (juce::Rectangle<float> r, float topRadius, float bottomRadius)
{
    juce::Path path;

    const auto x = r.getX();
    const auto y = r.getY();
    const auto w = r.getWidth();
    const auto h = r.getHeight();

    const auto tr = juce::jlimit (0.0f, juce::jmin (topRadius, juce::jmin (w, h) * 0.5f), topRadius);
    const auto br = juce::jlimit (0.0f, juce::jmin (bottomRadius, juce::jmin (w, h) * 0.5f), bottomRadius);
    constexpr auto kappa = 0.5522848f;

    path.startNewSubPath (x, y + tr);
    path.cubicTo (x, y + tr * (1.0f - kappa),
                  x + tr * (1.0f - kappa), y,
                  x + tr, y);
    path.lineTo (x + w - tr, y);
    path.cubicTo (x + w - tr * (1.0f - kappa), y,
                  x + w, y + tr * (1.0f - kappa),
                  x + w, y + tr);
    path.lineTo (x + w, y + h - br);
    path.cubicTo (x + w, y + h - br * (1.0f - kappa),
                  x + w - br * (1.0f - kappa), y + h,
                  x + w - br, y + h);
    path.lineTo (x + br, y + h);
    path.cubicTo (x + br * (1.0f - kappa), y + h,
                  x, y + h - br * (1.0f - kappa),
                  x, y + h - br);
    path.closeSubPath();
    return path;
}

juce::Path makeTrackedTextPath (const juce::Font& font, const juce::String& text, float tracking)
{
    juce::GlyphArrangement glyphs;
    auto drawX = 0.0f;

    for (int i = 0; i < text.length(); ++i)
    {
        const auto character = text.substring (i, i + 1);
        glyphs.addLineOfText (font, character, drawX, 0.0f);
        drawX += juce::GlyphArrangement::getStringWidth (font, character) + tracking;
    }

    juce::Path path;
    glyphs.createPath (path);
    return path;
}

//==============================================================================
void drawRadialGlow (juce::Graphics& g, juce::Point<float> centre, float radius, juce::Colour colour)
{
    if (radius <= 0.0f || colour.getAlpha() == 0)
        return;

    juce::ColourGradient gradient (colour, centre.x, centre.y,
                                   colour.withAlpha (0.0f), centre.x + radius, centre.y, true);
    gradient.addColour (0.45, colour.withMultipliedAlpha (0.42f));
    g.setGradientFill (gradient);
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
}

void drawFadingRule (juce::Graphics& g, juce::Point<float> start, juce::Point<float> end,
                     juce::Colour colour, bool fadeAtStart, bool fadeAtEnd)
{
    juce::ColourGradient gradient (colour.withAlpha (fadeAtStart ? 0.0f : colour.getFloatAlpha()),
                                   start.x, start.y,
                                   colour.withAlpha (fadeAtEnd ? 0.0f : colour.getFloatAlpha()),
                                   end.x, end.y, false);

    if (fadeAtStart)
        gradient.addColour (0.38, colour);

    if (fadeAtEnd)
        gradient.addColour (0.62, colour);

    g.setGradientFill (gradient);
    g.drawLine (juce::Line<float> (start, end), 1.1f);
}

void drawDiamond (juce::Graphics& g, juce::Point<float> centre, float radius, juce::Colour colour)
{
    juce::Path diamond;
    diamond.startNewSubPath (centre.x, centre.y - radius);
    diamond.lineTo (centre.x + radius, centre.y);
    diamond.lineTo (centre.x, centre.y + radius);
    diamond.lineTo (centre.x - radius, centre.y);
    diamond.closeSubPath();

    g.setColour (colour);
    g.fillPath (diamond);
}
} // namespace lemaster::ui
