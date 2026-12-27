#include "ui/MainPanel.h"
#include "ui/Theme.h"
#include "LeMasterAssets.h"
#include "Version.h"

#include <cmath>

namespace lemaster::ui
{
namespace
{
constexpr const char* bypassTrueText  = "Bypassed - click to activate";
constexpr const char* bypassFalseText = "Active - click to bypass";
constexpr const char* linkTrueText    = "Linked - click to unlink";
constexpr const char* linkFalseText   = "Unlinked - click to link";
} // namespace

//==============================================================================
MainPanel::MainPanel (LeMasterAudioProcessor& processorToUse)
    : processorRef (processorToUse),
      bypassToggleLeft (processorToUse.getValueTreeState(), ParamID::bypassL,
                        "Bypass L (toggle switch)", bypassTrueText, bypassFalseText),
      bypassToggleRight (processorToUse.getValueTreeState(), ParamID::bypassR,
                         "Bypass R (toggle switch)", bypassTrueText, bypassFalseText),
      bypassLampLeft (processorToUse.getValueTreeState(), ParamID::bypassL,
                      "Bypass L (lamp button)", false, bypassTrueText, bypassFalseText),
      bypassLampRight (processorToUse.getValueTreeState(), ParamID::bypassR,
                       "Bypass R (lamp button)", false, bypassTrueText, bypassFalseText),
      stereoLinkLamp (processorToUse.getValueTreeState(), ParamID::stereoLink,
                      "Stereo Link (lamp button)", true, linkTrueText, linkFalseText),
      bypassLedLeft (palette::ledAmber),
      bypassLedRight (palette::ledRed),
      stereoLinkLed (juce::Colour (0xffffc766)),
      gainReductionMeter (AnalogMeter::Kind::gainReduction, processorToUse.getEngine()),
      outputLevelMeter (AnalogMeter::Kind::outputLevel, processorToUse.getEngine())
{
    setOpaque (true);

    panelImage = juce::ImageFileFormat::loadFrom (LeMasterAssets::LeMasterPanel_jpg,
                                                  static_cast<size_t> (LeMasterAssets::LeMasterPanel_jpgSize));
    logoImage = juce::ImageFileFormat::loadFrom (LeMasterAssets::onctom_lockup_png,
                                                 static_cast<size_t> (LeMasterAssets::onctom_lockup_pngSize));
    jassert (panelImage.isValid());
    jassert (logoImage.isValid());

    auto& state = processorRef.getValueTreeState();
    bypassLeftParameter  = state.getRawParameterValue (ParamID::bypassL);
    bypassRightParameter = state.getRawParameterValue (ParamID::bypassR);
    stereoLinkParameter  = state.getRawParameterValue (ParamID::stereoLink);
    jassert (bypassLeftParameter != nullptr && bypassRightParameter != nullptr
             && stereoLinkParameter != nullptr);

    auto placeCentred = [this] (juce::Component& component, juce::Point<float> centre,
                                float width, float height)
    {
        addAndMakeVisible (component);
        component.setBounds (juce::roundToInt (centre.x - width * 0.5f),
                             juce::roundToInt (centre.y - height * 0.5f),
                             juce::roundToInt (width), juce::roundToInt (height));
    };

    // Meters sit beneath everything else in the central window.
    addAndMakeVisible (gainReductionMeter);
    gainReductionMeter.setBounds (layout::gainReductionMeterBounds.toNearestInt());
    addAndMakeVisible (outputLevelMeter);
    outputLevelMeter.setBounds (layout::outputLevelMeterBounds.toNearestInt());

    // Switches and pilot lamps.
    placeCentred (bypassToggleLeft, layout::bypassToggleLeftCentre,
                  layout::toggleWidth, layout::toggleHeight);
    placeCentred (bypassToggleRight, layout::bypassToggleRightCentre,
                  layout::toggleWidth, layout::toggleHeight);

    placeCentred (bypassLampLeft, layout::bypassLampLeftCentre, layout::lampSize, layout::lampSize);
    placeCentred (stereoLinkLamp, layout::stereoLinkLampCentre, layout::lampSize, layout::lampSize);
    placeCentred (bypassLampRight, layout::bypassLampRightCentre, layout::lampSize, layout::lampSize);

    placeCentred (bypassLedLeft, layout::bypassLedLeftCentre, layout::ledSize, layout::ledSize);
    placeCentred (bypassLedRight, layout::bypassLedRightCentre, layout::ledSize, layout::ledSize);
    placeCentred (stereoLinkLed, layout::stereoLinkLedCentre, layout::ledSize, layout::ledSize);

    // Fourteen rotary controls.
    for (size_t i = 0; i < layout::knobPlacements.size(); ++i)
    {
        const auto& placement = layout::knobPlacements[i];
        knobs[i] = std::make_unique<KnobComponent> (state, placement.channel, placement.control);
        addAndMakeVisible (*knobs[i]);
        knobs[i]->setBounds (juce::roundToInt (placement.centre.x - layout::knobComponentWidth * 0.5f),
                             juce::roundToInt (placement.centre.y - 48.0f),
                             juce::roundToInt (layout::knobComponentWidth),
                             juce::roundToInt (layout::knobComponentHeight));
    }

    refreshIndicators();
    startTimerHz (20);
}

MainPanel::~MainPanel()
{
    stopTimer();
}

void MainPanel::timerCallback()
{
    refreshIndicators();
}

void MainPanel::refreshIndicators()
{
    const auto bypassedLeft  = bypassLeftParameter  != nullptr
                                   && bypassLeftParameter->load (std::memory_order_relaxed) >= 0.5f;
    const auto bypassedRight = bypassRightParameter != nullptr
                                   && bypassRightParameter->load (std::memory_order_relaxed) >= 0.5f;
    const auto linked        = stereoLinkParameter  == nullptr
                                   || stereoLinkParameter->load (std::memory_order_relaxed) >= 0.5f;

    bypassLedLeft.setLit (bypassedLeft);
    bypassLedRight.setLit (bypassedRight);
    stereoLinkLed.setLit (linked);
}

//==============================================================================
void MainPanel::paint (juce::Graphics& g)
{
    if (panelImage.isValid())
        g.drawImage (panelImage, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);

    paintBranding (g);
}

void MainPanel::paintBranding (juce::Graphics& g) const
{
    paintWordmark (g);
    paintLockup (g);
}

void MainPanel::paintWordmark (juce::Graphics& g) const
{
    // ------------------------------------------------------------------
    // "LeMaster" - gilded serif wordmark
    // ------------------------------------------------------------------
    {
        auto path = makeTrackedTextPath (wordmarkFont (82.0f), "LeMaster", 1.2f);
        const auto source = path.getBounds();

        if (! source.isEmpty())
        {
            constexpr float targetWidth = 318.0f;
            constexpr float top = 12.0f;
            const auto scale = targetWidth / source.getWidth();
            const auto height = source.getHeight() * scale;

            path.applyTransform (juce::AffineTransform::translation (-source.getX(), -source.getY())
                                     .scaled (scale, scale)
                                     .translated (layout::brandCentreX - targetWidth * 0.5f, top));

            const auto area = juce::Rectangle<float> (layout::brandCentreX - targetWidth * 0.5f,
                                                      top, targetWidth, height);

            // Engraved drop shadow.
            g.setColour (juce::Colour (0x9e000000));
            g.fillPath (path, juce::AffineTransform::translation (2.2f, 3.2f));
            g.setColour (juce::Colour (0x66000000));
            g.fillPath (path, juce::AffineTransform::translation (0.9f, 1.3f));

            // Warm gold gradient.
            juce::ColourGradient gold (juce::Colour (0xfffff5dc), area.getX(), area.getY(),
                                       juce::Colour (0xff8b5a2b), area.getX(), area.getBottom(), false);
            gold.addColour (0.20, juce::Colour (0xfff3d8a5));
            gold.addColour (0.46, juce::Colour (0xffdcb170));
            gold.addColour (0.72, juce::Colour (0xffb47e43));
            g.setGradientFill (gold);
            g.fillPath (path);

            // Diagonal metallic sheen.
            {
                juce::Graphics::ScopedSaveState saved (g);
                g.reduceClipRegion (path);

                juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.22f),
                                            area.getX(), area.getY(),
                                            juce::Colours::white.withAlpha (0.0f),
                                            area.getX() + targetWidth * 0.58f, area.getBottom(), false);
                g.setGradientFill (sheen);
                g.fillRect (area);
            }

            g.setColour (juce::Colour (0x99080808));
            g.strokePath (path, juce::PathStrokeType (0.65f));
        }
    }

    // ------------------------------------------------------------------
    // "ANALOG STEREO COMPRESSOR" - spaced ivory subtitle with gold rules
    // ------------------------------------------------------------------
    {
        auto path = makeTrackedTextPath (semiBoldFont (19.0f), "ANALOG STEREO COMPRESSOR", 3.05f);
        const auto source = path.getBounds();

        if (source.isEmpty())
            return;

        path.applyTransform (juce::AffineTransform::translation (layout::brandCentreX - source.getCentreX(),
                                                               96.0f - source.getY()));
        const auto placed = path.getBounds();

        g.setColour (juce::Colour (0x99000000));
        g.fillPath (path, juce::AffineTransform::translation (0.8f, 1.4f));

        g.setColour (palette::ivory.withAlpha (0.95f));
        g.fillPath (path);

        const auto centreY = placed.getCentreY();
        const auto innerLeft  = placed.getX() - 15.0f;
        const auto innerRight = placed.getRight() + 15.0f;
        const auto outerLeft  = innerLeft - 58.0f;
        const auto outerRight = innerRight + 58.0f;
        const auto ruleColour = palette::brass.withAlpha (0.86f);

        drawFadingRule (g, { outerLeft, centreY }, { innerLeft, centreY }, ruleColour, true, false);
        drawFadingRule (g, { innerRight, centreY }, { outerRight, centreY }, ruleColour, false, true);
        drawDiamond (g, { outerLeft - 5.0f, centreY }, 3.0f, palette::brassBright.withAlpha (0.92f));
        drawDiamond (g, { outerRight + 5.0f, centreY }, 3.0f, palette::brassBright.withAlpha (0.92f));
    }
}

void MainPanel::paintLockup (juce::Graphics& g) const
{
    if (! logoImage.isValid())
        return;

    constexpr float targetWidth = 280.0f;
    constexpr float bottom = 628.0f;
    const auto aspect = static_cast<float> (logoImage.getHeight())
                        / static_cast<float> (logoImage.getWidth());
    const auto height = targetWidth * aspect;
    const auto area = juce::Rectangle<float> (layout::brandCentreX - targetWidth * 0.5f,
                                              bottom - height, targetWidth, height);

    // Subtle darkening behind the lock-up so the blue emblem reads cleanly.
    drawRadialGlow (g, { layout::brandCentreX, area.getCentreY() }, 148.0f,
                    juce::Colour (0x38000000));

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (logoImage, area);
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);

    // Brass hairline rules flanking the lock-up.
    const auto centreY = area.getCentreY();
    const auto ruleColour = palette::brass.withAlpha (0.60f);

    drawFadingRule (g, { area.getX() - 86.0f, centreY }, { area.getX() - 20.0f, centreY },
                    ruleColour, true, false);
    drawFadingRule (g, { area.getRight() + 20.0f, centreY }, { area.getRight() + 86.0f, centreY },
                    ruleColour, false, true);

    drawDiamond (g, { area.getX() - 90.0f, centreY }, 2.6f, palette::brassBright.withAlpha (0.78f));
    drawDiamond (g, { area.getRight() + 90.0f, centreY }, 2.6f, palette::brassBright.withAlpha (0.78f));
}
} // namespace lemaster::ui
