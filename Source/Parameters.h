#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

namespace lemaster
{
//==============================================================================
/** Parameter identifiers shared by the processor, editor, DSP and tests. */
namespace ParamID
{
inline constexpr const char* thresholdL = "thresholdL";
inline constexpr const char* ratioL     = "ratioL";
inline constexpr const char* attackL    = "attackL";
inline constexpr const char* releaseL   = "releaseL";
inline constexpr const char* makeupL    = "makeupL";
inline constexpr const char* mixL       = "mixL";
inline constexpr const char* outputL    = "outputL";

inline constexpr const char* thresholdR = "thresholdR";
inline constexpr const char* ratioR     = "ratioR";
inline constexpr const char* attackR    = "attackR";
inline constexpr const char* releaseR   = "releaseR";
inline constexpr const char* makeupR    = "makeupR";
inline constexpr const char* mixR       = "mixR";
inline constexpr const char* outputR    = "outputR";

inline constexpr const char* bypassL    = "bypassL";
inline constexpr const char* bypassR    = "bypassR";
inline constexpr const char* stereoLink = "stereoLink";

inline constexpr int numContinuousPerChannel = 7;
inline constexpr int numParameters            = 17;
} // namespace ParamID

//==============================================================================
/** Index of the continuous controls, in front-panel order. */
enum class Control : int
{
    threshold = 0,
    ratio,
    attack,
    release,
    makeup,
    mix,
    output,
    numControls
};

inline constexpr int numControls = static_cast<int> (Control::numControls);
inline constexpr int numChannels = 2;

/** Returns the parameter ID for a channel (0 = left/1, 1 = right/2) and control. */
const char* parameterIdFor (int channel, Control control) noexcept;
const char* bypassIdFor (int channel) noexcept;

/** Front-panel caption (upper case, used by the value readout). */
const char* controlCaption (Control control) noexcept;

/** Control display name, e.g. "Threshold L". */
juce::String controlDisplayName (int channel, Control control);

//==============================================================================
/** Parameter ranges, defaults and text formatting. */
namespace Params
{
inline constexpr float thresholdMinDb   = -28.0f;
inline constexpr float thresholdMaxDb   =   4.0f;
inline constexpr float ratioMin         =   1.5f;
inline constexpr float ratioMax         =  10.0f;
inline constexpr float attackMinMs      =   0.1f;
inline constexpr float attackMaxMs      = 500.0f;
inline constexpr float releaseMinMs     =   5.0f;
inline constexpr float releaseMaxMs     = 500.0f;
inline constexpr float makeupMinDb      = -18.0f;
inline constexpr float makeupMaxDb      =  18.0f;
inline constexpr float mixMinPercent    =   0.0f;
inline constexpr float mixMaxPercent    = 100.0f;
inline constexpr float outputMinDb      = -24.0f;
inline constexpr float outputMaxDb      =   6.0f;

inline constexpr float thresholdDefaultDb = -12.0f;
inline constexpr float ratioDefault       =   3.0f;
inline constexpr float attackDefaultMs    =  10.0f;
inline constexpr float releaseDefaultMs   = 100.0f;
inline constexpr float makeupDefaultDb    =   0.0f;
inline constexpr float mixDefaultPercent  = 100.0f;
inline constexpr float outputDefaultDb    =   0.0f;

inline constexpr bool bypassDefault    = false;
inline constexpr bool stereoLinkDefault = true;

juce::NormalisableRange<float> makeParameterRange (Control control);

juce::String formatControlValue (Control control, float value);
juce::String formatBypass (bool bypassed);
juce::String formatStereoLink (bool linked);

float defaultFor (Control control) noexcept;
float clampValue (Control control, float value) noexcept;
} // namespace Params

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

} // namespace lemaster
