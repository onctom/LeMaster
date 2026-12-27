#include "ui/AnalogMeter.h"
#include "ui/Theme.h"

#include <cmath>

namespace lemaster::ui
{
namespace
{
constexpr float maximumGainReductionDb = 10.0f;
constexpr float minimumOutputDb        = -30.0f;
constexpr float maximumOutputDb        = 6.0f;
constexpr float riseTimeConstant       = 0.045f;
constexpr float fallTimeConstant       = 0.33f;

const juce::Point<float> needlePivot { 92.0f, 144.0f };
const juce::Rectangle<float> glassWindow { 8.0f, 8.0f, 168.0f, 127.0f };

juce::String outputScaleLabel (int value)
{
    if (value == 0)
        return "0";

    return (value > 0 ? "+" : "") + juce::String (value);
}

bool hasOutputLabel (int value)
{
    switch (value)
    {
        case -30: case -24: case -18: case -12:
        case -6:  case -3:  case 0:   case 3: case 6:
            return true;
        default:
            return false;
    }
}

bool isRedOutputLabel (int value)
{
    return value >= 3;
}
} // namespace

//==============================================================================
AnalogMeter::AnalogMeter (Kind kindToShow, const dsp::TubeCompressorEngine& engineToRead)
    : kind (kindToShow),
      engine (engineToRead)
{
    if (kind == Kind::gainReduction)
    {
        displayed[0] = 0.0f;
        displayed[1] = 0.0f;
        setTooltip ("Gain Reduction meter (dB): black needle = left channel, red needle = right channel");
    }
    else
    {
        displayed[0] = minimumOutputDb;
        displayed[1] = minimumOutputDb;
        setTooltip ("Output Level meter (dBFS peak): black needle = left channel, red needle = right channel");
    }

    startTimerHz (30);
}

AnalogMeter::~AnalogMeter()
{
    stopTimer();
}

float AnalogMeter::getDisplayedValue (int channel) const noexcept
{
    return juce::isPositiveAndBelow (channel, 2) ? displayed[channel] : 0.0f;
}

void AnalogMeter::timerCallback()
{
    const auto left  = engine.getGainReductionDb (0);
    const auto right = engine.getGainReductionDb (1);

    if (kind == Kind::gainReduction)
        updateDisplay (left, right);
    else
        updateDisplay (engine.getOutputLevelDb (0), engine.getOutputLevelDb (1));

    repaint();
}

void AnalogMeter::updateDisplay (float leftReadingDb, float rightReadingDb, float deltaSeconds) noexcept
{
    const auto dt = juce::jlimit (0.001f, 0.25f, deltaSeconds);
    updateChannel (0, leftReadingDb, dt);
    updateChannel (1, rightReadingDb, dt);
}

void AnalogMeter::updateChannel (int channel, float target, float dt) noexcept
{
    if (kind == Kind::gainReduction)
        target = juce::jlimit (0.0f, maximumGainReductionDb, target);
    else
        target = juce::jlimit (minimumOutputDb, maximumOutputDb, target);

    auto& value = displayed[channel];
    const auto tau = target > value ? riseTimeConstant : fallTimeConstant;
    const auto coeff = 1.0f - std::exp (-dt / tau);
    value += (target - value) * coeff;

    if (std::abs (target - value) < 0.002f)
        value = target;
}

float AnalogMeter::angleForValue (float value) const noexcept
{
    if (kind == Kind::gainReduction)
    {
        const auto normalised = juce::jlimit (0.0f, maximumGainReductionDb, value) / maximumGainReductionDb;
        return halfSweepDegrees - 2.0f * halfSweepDegrees * normalised;
    }

    const auto normalised = juce::jlimit (0.0f, 1.0f,
                                          (value - minimumOutputDb) / (maximumOutputDb - minimumOutputDb));
    return -halfSweepDegrees + 2.0f * halfSweepDegrees * normalised;
}

//==============================================================================
void AnalogMeter::paint (juce::Graphics& g)
{
    const auto windowClip = makeArchPath (glassWindow, 33.0f, 9.0f);

    juce::Graphics::ScopedSaveState clipState (g);
    g.reduceClipRegion (windowClip);

    paintFace (g, windowClip, glassWindow);
}

void AnalogMeter::paintFace (juce::Graphics& g, const juce::Path& windowClip,
                             juce::Rectangle<float> window) const
{
    // Warm back-lit ivory card.
    {
        juce::ColourGradient base (juce::Colour (0xfff9e5b7), window.getX(), window.getY(),
                                   juce::Colour (0xffd99c4c), window.getX(), window.getBottom(), false);
        base.addColour (0.34, juce::Colour (0xfff8dfa8));
        base.addColour (0.66, juce::Colour (0xfff0c782));
        g.setGradientFill (base);
        g.fillRect (window);
    }

    // Warm bulb hot-spot behind the lower half of the scale.
    {
        const juce::Point<float> bulbCentre { 92.0f, 112.0f };
        juce::ColourGradient bulb (juce::Colour (0xd8fff9e6), bulbCentre.x, bulbCentre.y,
                                   juce::Colour (0x00fff9e6), bulbCentre.x, bulbCentre.y + 86.0f, true);
        bulb.addColour (0.45, juce::Colour (0x52fff9e6));
        g.setGradientFill (bulb);
        g.fillRect (window);
    }

    // Edge vignette.
    {
        const juce::Point<float> vignetteCentre { 92.0f, 80.0f };
        juce::ColourGradient vignette (juce::Colour (0x00442408), vignetteCentre.x, vignetteCentre.y,
                                       juce::Colour (0x8a3d1d05), vignetteCentre.x, vignetteCentre.y + 116.0f, true);
        vignette.addColour (0.58, juce::Colour (0x00442408));
        vignette.addColour (0.84, juce::Colour (0x553d1d05));
        g.setGradientFill (vignette);
        g.fillRect (window);
    }

    paintScale (g);
    paintCaption (g);

    // Needles: left is charcoal, right is crimson.
    paintNeedle (g, angleForValue (displayed[0]), juce::Colour (0xff1a120b), juce::Colour (0x66f5dfb4));
    paintNeedle (g, angleForValue (displayed[1]), juce::Colour (0xffaa2a1d), juce::Colour (0x88ffb8a2));

    // Inner shadow at the glass edge.
    g.setColour (juce::Colour (0x992a1606));
    g.strokePath (windowClip, juce::PathStrokeType (3.2f));

    // Glass gloss across the upper third.
    {
        const auto glossHeight = window.getHeight() * 0.46f;
        juce::ColourGradient gloss (juce::Colours::white.withAlpha (0.17f),
                                    window.getX(), window.getY(),
                                    juce::Colours::white.withAlpha (0.0f),
                                    window.getX(), window.getY() + glossHeight, false);
        g.setGradientFill (gloss);
        g.fillRect (window.withHeight (glossHeight));
    }
}

void AnalogMeter::paintScale (juce::Graphics& g) const
{
    g.setColour (palette::meterInk.withAlpha (0.90f));
    g.strokePath (makeArcPath (needlePivot, arcRadius, -halfSweepDegrees, halfSweepDegrees),
                  juce::PathStrokeType (1.5f, juce::PathStrokeType::curved,
                                        juce::PathStrokeType::butt));

    if (kind == Kind::gainReduction)
    {
        // Heavy compression region (10 dB down to 6.5 dB of reduction).
        g.setColour (palette::meterRed);
        g.strokePath (makeArcPath (needlePivot, arcRadius, angleForValue (maximumGainReductionDb),
                                   angleForValue (6.5f)),
                      juce::PathStrokeType (3.3f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::butt));

        for (int halfDb = 0; halfDb <= 20; ++halfDb)
        {
            const auto value = static_cast<float> (halfDb) * 0.5f;
            const auto angle = angleForValue (value);
            const auto major = (halfDb % 2) == 0;
            const auto inner = pointOnCircle (needlePivot, arcRadius - (major ? 8.6f : 4.8f), angle);
            const auto outer = pointOnCircle (needlePivot, arcRadius - 0.5f, angle);

            g.setColour (palette::meterInk.withAlpha (major ? 0.88f : 0.62f));
            g.drawLine (inner.x, inner.y, outer.x, outer.y, major ? 1.25f : 0.9f);

            if (! major)
                continue;

            const auto label = juce::String (halfDb / 2);
            const auto position = pointOnCircle (needlePivot, labelRadius, angle);
            g.setColour (value >= 7.0f ? palette::meterRed.darker (0.10f) : palette::meterInk);
            g.setFont (semiBoldFont (11.5f));
            g.drawText (label, juce::Rectangle<float> (position.x - 14.0f, position.y - 7.0f, 28.0f, 14.0f),
                        juce::Justification::centred, false);
        }
    }
    else
    {
        // Overload region from 0 dBFS to +6 dBFS.
        g.setColour (palette::meterRed);
        g.strokePath (makeArcPath (needlePivot, arcRadius, angleForValue (0.0f),
                                   angleForValue (maximumOutputDb)),
                      juce::PathStrokeType (3.3f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::butt));

        for (int db = static_cast<int> (minimumOutputDb); db <= static_cast<int> (maximumOutputDb); ++db)
        {
            const auto angle = angleForValue (static_cast<float> (db));
            const auto major = (db % 3) == 0;
            const auto inner = pointOnCircle (needlePivot, arcRadius - (major ? 8.6f : 4.8f), angle);
            const auto outer = pointOnCircle (needlePivot, arcRadius - 0.5f, angle);

            g.setColour (palette::meterInk.withAlpha (major ? 0.88f : 0.62f));
            g.drawLine (inner.x, inner.y, outer.x, outer.y, major ? 1.25f : 0.9f);

            if (! hasOutputLabel (db))
                continue;

            const auto label = outputScaleLabel (db);
            const auto position = pointOnCircle (needlePivot, labelRadius, angle);
            g.setColour (isRedOutputLabel (db) ? palette::meterRed.darker (0.10f) : palette::meterInk);
            g.setFont (semiBoldFont (11.5f));
            g.drawText (label, juce::Rectangle<float> (position.x - 16.0f, position.y - 7.0f, 32.0f, 14.0f),
                        juce::Justification::centred, false);
        }
    }
}

void AnalogMeter::paintCaption (juce::Graphics& g) const
{
    const auto title = kind == Kind::gainReduction ? juce::String ("GAIN REDUCTION")
                                                   : juce::String ("OUTPUT LEVEL");
    auto titlePath = makeTrackedTextPath (semiBoldFont (11.5f), title, 1.45f);
    const auto titleBounds = titlePath.getBounds();

    if (! titleBounds.isEmpty())
    {
        titlePath.applyTransform (juce::AffineTransform::translation (needlePivot.x - titleBounds.getCentreX(),
                                                                      111.0f - titleBounds.getCentreY()));
        g.setColour (palette::meterInk.withAlpha (0.90f));
        g.fillPath (titlePath);
    }

    // Ornamental rule above the caption.
    constexpr float ruleY = 98.6f;
    drawFadingRule (g, { needlePivot.x - 48.0f, ruleY }, { needlePivot.x - 7.0f, ruleY },
                    palette::meterInk.withAlpha (0.52f), true, false);
    drawFadingRule (g, { needlePivot.x + 7.0f, ruleY }, { needlePivot.x + 48.0f, ruleY },
                    palette::meterInk.withAlpha (0.52f), false, true);
    drawDiamond (g, { needlePivot.x, ruleY }, 2.5f, palette::meterRed);

    // Channel legend: black dash L, crimson dash R.
    constexpr float legendY = 124.2f;
    g.setColour (juce::Colour (0xff1a120b));
    g.drawLine (needlePivot.x - 29.0f, legendY, needlePivot.x - 19.0f, legendY, 1.7f);
    g.setColour (palette::meterRed);
    g.drawLine (needlePivot.x + 7.0f, legendY, needlePivot.x + 17.0f, legendY, 1.7f);

    g.setFont (semiBoldFont (9.5f));
    g.setColour (palette::meterInk.withAlpha (0.86f));
    g.drawText ("L", juce::Rectangle<float> (needlePivot.x - 17.0f, legendY - 6.0f, 10.0f, 12.0f),
                juce::Justification::centred, false);
    g.setColour (palette::meterRed.darker (0.08f));
    g.drawText ("R", juce::Rectangle<float> (needlePivot.x + 19.0f, legendY - 6.0f, 10.0f, 12.0f),
                juce::Justification::centred, false);
}

void AnalogMeter::paintNeedle (juce::Graphics& g, float angleDegrees, juce::Colour body,
                               juce::Colour highlight) const
{
    const auto radians = juce::degreesToRadians (angleDegrees);
    const juce::Point<float> direction { std::sin (radians), -std::cos (radians) };
    const juce::Point<float> perpendicular { std::cos (radians), std::sin (radians) };
    const auto tip = pointOnCircle (needlePivot, arcRadius - 1.6f, angleDegrees);

    // Soft shadow cast onto the meter card.
    {
        const auto shadowOffset = juce::Point<float> (2.2f, 1.7f);
        const auto base = needlePivot + shadowOffset;

        juce::Path shadow;
        shadow.startNewSubPath (base - perpendicular * 2.3f);
        shadow.lineTo (tip + shadowOffset - perpendicular * 0.5f);
        shadow.lineTo (tip + shadowOffset + perpendicular * 0.5f);
        shadow.lineTo (base + perpendicular * 2.3f);
        shadow.closeSubPath();

        g.setColour (juce::Colours::black.withAlpha (0.16f));
        g.fillPath (shadow);
    }

    juce::Path needle;
    needle.startNewSubPath (needlePivot - perpendicular * 2.25f);
    needle.lineTo (tip - perpendicular * 0.42f);
    needle.lineTo (tip + perpendicular * 0.42f);
    needle.lineTo (needlePivot + perpendicular * 2.25f);
    needle.closeSubPath();

    g.setColour (body);
    g.fillPath (needle);
    g.fillEllipse (tip.x - 0.7f, tip.y - 0.7f, 1.4f, 1.4f);

    // Narrow highlight along one edge for a lacquered-metal finish.
    const auto side = perpendicular * -0.62f;
    const auto highlightStart = needlePivot + direction * 14.0f + side;
    const auto highlightEnd = pointOnCircle (needlePivot, arcRadius - 7.0f, angleDegrees) + side;

    g.setColour (highlight);
    g.drawLine (highlightStart.x, highlightStart.y, highlightEnd.x, highlightEnd.y, 0.65f);
}
} // namespace lemaster::ui
