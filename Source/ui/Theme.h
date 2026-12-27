#pragma once

#include "Parameters.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

namespace lemaster::ui
{
//==============================================================================
/** Fixed 1493 x 640 design canvas. The editor scales this canvas as one piece. */
namespace layout
{
inline constexpr int designWidth  = 1493;
inline constexpr int designHeight = 640;

/** The editor opens at 70 % of the artwork and can be resized up to 150 %. */
inline constexpr int preferredWidth  = 1120;
inline constexpr int preferredHeight = 480;
inline constexpr int minimumWidth    = 896;
inline constexpr int minimumHeight   = 384;
inline constexpr int maximumWidth    = 2240;
inline constexpr int maximumHeight   = 960;

inline constexpr double aspectRatio = static_cast<double> (designWidth)
                                      / static_cast<double> (designHeight);

/** Horizontal centre of the free area above and below the meters. */
inline constexpr float brandCentreX = 682.0f;

//------------------------------------------------------------------------------
/** Front-panel controls, in artwork coordinates. */
struct KnobPlacement
{
    int channel;
    Control control;
    juce::Point<float> centre;
};

inline const std::array<KnobPlacement, 14> knobPlacements {{
    { 0, Control::threshold, {  167.0f, 160.0f } },
    { 0, Control::ratio,     {  310.0f, 160.0f } },
    { 0, Control::attack,    {  166.0f, 333.5f } },
    { 0, Control::release,   {  310.0f, 333.5f } },
    { 0, Control::makeup,    {  167.5f, 501.0f } },
    { 0, Control::mix,       {  308.5f, 501.0f } },
    { 0, Control::output,    {  451.0f, 501.0f } },
    { 1, Control::threshold, { 1043.0f, 158.5f } },
    { 1, Control::ratio,     { 1186.0f, 159.5f } },
    { 1, Control::attack,    { 1043.0f, 332.5f } },
    { 1, Control::release,   { 1186.5f, 331.5f } },
    { 1, Control::makeup,    { 1042.5f, 501.0f } },
    { 1, Control::mix,       { 1186.0f, 502.0f } },
    { 1, Control::output,    { 1326.0f, 501.0f } }
}};

//------------------------------------------------------------------------------
/** Meter housings (component bounds) cover the original glass windows exactly. */
inline const juce::Rectangle<float> gainReductionMeterBounds { 543.0f, 148.0f, 182.0f, 146.0f };
inline const juce::Rectangle<float> outputLevelMeterBounds   { 766.0f, 148.0f, 182.0f, 146.0f };

//------------------------------------------------------------------------------
/** Switches and indicator lamps. */
inline const juce::Point<float> bypassToggleLeftCentre  { 561.5f, 507.5f };
inline const juce::Point<float> bypassToggleRightCentre { 928.5f, 507.5f };

inline const juce::Point<float> bypassLampLeftCentre    { 634.0f, 507.0f };
inline const juce::Point<float> stereoLinkLampCentre    { 746.0f, 507.0f };
inline const juce::Point<float> bypassLampRightCentre   { 855.5f, 507.0f };

inline const juce::Point<float> bypassLedLeftCentre     { 562.0f, 466.0f };
inline const juce::Point<float> bypassLedRightCentre    { 929.5f, 467.5f };
inline const juce::Point<float> stereoLinkLedCentre     { 787.0f, 507.5f };

inline constexpr float knobComponentWidth  = 104.0f;
inline constexpr float knobComponentHeight = 112.0f;

inline constexpr float toggleWidth  = 50.0f;
inline constexpr float toggleHeight = 68.0f;

inline constexpr float lampSize = 64.0f;
inline constexpr float ledSize  = 30.0f;
} // namespace layout

//==============================================================================
/** Brushed black panel, warm ivory printing, brass highlights and amber lamps. */
namespace palette
{
inline const juce::Colour ivory          { 0xffffe9c4 };
inline const juce::Colour ivoryBright    { 0xfffff7e6 };
inline const juce::Colour ivoryDim       { 0xffc9b48f };
inline const juce::Colour brass          { 0xffd9a95f };
inline const juce::Colour brassBright    { 0xfff4d394 };
inline const juce::Colour brassDeep      { 0xff8e632c };
inline const juce::Colour amber          { 0xffffb347 };
inline const juce::Colour amberDeep      { 0xffc97a1e };
inline const juce::Colour crimson        { 0xffb23a24 };
inline const juce::Colour meterInk       { 0xff2b1909 };
inline const juce::Colour meterRed       { 0xffbf3a1f };
inline const juce::Colour ledAmber       { 0xffffa733 };
inline const juce::Colour ledRed         { 0xffff4a33 };
} // namespace palette

//==============================================================================
juce::Font mediumFont (float height);
juce::Font semiBoldFont (float height);
juce::Font wordmarkFont (float height);

/** Point on a circle; degrees are measured clockwise from 12 o'clock. */
juce::Point<float> pointOnCircle (juce::Point<float> centre, float radius, float degreesFromTop) noexcept;

/** Arc swept clockwise from fromDegreesFromTop to toDegreesFromTop. */
juce::Path makeArcPath (juce::Point<float> centre, float radius,
                        float fromDegreesFromTop, float toDegreesFromTop);

/** Rounded top with small bottom corners, used for the meter glass. */
juce::Path makeArchPath (juce::Rectangle<float> bounds, float topRadius, float bottomRadius);

/** Builds the outline of manually tracked text with its baseline at y = 0. */
juce::Path makeTrackedTextPath (const juce::Font& font, const juce::String& text, float tracking);

/** Draws a soft radial glow. */
void drawRadialGlow (juce::Graphics& g, juce::Point<float> centre, float radius, juce::Colour colour);

/** Draws a faint gold hairline that fades towards its outer end. */
void drawFadingRule (juce::Graphics& g, juce::Point<float> start, juce::Point<float> end,
                     juce::Colour colour, bool fadeAtStart, bool fadeAtEnd);

/** Draws a small four-pointed diamond. */
void drawDiamond (juce::Graphics& g, juce::Point<float> centre, float radius, juce::Colour colour);
} // namespace lemaster::ui
