#include "Parameters.h"

#include <cmath>
#include <memory>
#include <vector>

namespace lemaster
{
namespace
{
constexpr std::array<const char*, numControls> controlIds {
    ParamID::thresholdL, ParamID::ratioL, ParamID::attackL, ParamID::releaseL,
    ParamID::makeupL, ParamID::mixL, ParamID::outputL
};

constexpr std::array<const char*, numControls> controlNames {
    "Threshold", "Ratio", "Attack", "Release", "Makeup", "Mix", "Output"
};

constexpr std::array<const char*, numControls> controlCaptions {
    "THRESHOLD", "RATIO", "ATTACK", "RELEASE", "MAKEUP", "MIX", "OUTPUT"
};

juce::String formatSignedDb (float value)
{
    const auto rounded = juce::roundToInt (value * 10.0f) / 10.0f;

    if (std::abs (rounded) < 0.05f)
        return "0.0 dB";

    return (rounded > 0.0f ? "+" : "") + juce::String (rounded, 1) + " dB";
}

juce::String formatMilliseconds (float milliseconds)
{
    if (milliseconds < 10.0f)
        return juce::String (milliseconds, 2) + " ms";

    if (milliseconds < 100.0f)
        return juce::String (milliseconds, 1) + " ms";

    return juce::String (juce::roundToInt (milliseconds)) + " ms";
}

juce::String formatPercent (float percent)
{
    const auto rounded = juce::roundToInt (percent * 10.0f) / 10.0f;

    if (std::abs (rounded - std::round (rounded)) < 0.05f)
        return juce::String (juce::roundToInt (rounded)) + " %";

    return juce::String (rounded, 1) + " %";
}
} // namespace

//==============================================================================
const char* parameterIdFor (int channel, Control control) noexcept
{
    const auto controlIndex = juce::jlimit (0, numControls - 1, static_cast<int> (control));
    const auto safeChannel  = juce::jlimit (0, numChannels - 1, channel);

    static constexpr std::array<std::array<const char*, numControls>, numChannels> ids {{
        { ParamID::thresholdL, ParamID::ratioL, ParamID::attackL, ParamID::releaseL,
          ParamID::makeupL, ParamID::mixL, ParamID::outputL },
        { ParamID::thresholdR, ParamID::ratioR, ParamID::attackR, ParamID::releaseR,
          ParamID::makeupR, ParamID::mixR, ParamID::outputR }
    }};

    return ids[static_cast<size_t> (safeChannel)][static_cast<size_t> (controlIndex)];
}

const char* bypassIdFor (int channel) noexcept
{
    return channel == 0 ? ParamID::bypassL : ParamID::bypassR;
}

const char* controlCaption (Control control) noexcept
{
    const auto index = juce::jlimit (0, numControls - 1, static_cast<int> (control));
    return controlCaptions[static_cast<size_t> (index)];
}

juce::String controlDisplayName (int channel, Control control)
{
    const auto index = juce::jlimit (0, numControls - 1, static_cast<int> (control));
    return juce::String (controlNames[static_cast<size_t> (index)]) + (channel == 0 ? " L" : " R");
}

//==============================================================================
namespace Params
{
juce::NormalisableRange<float> makeParameterRange (Control control)
{
    switch (control)
    {
        case Control::threshold:
            return { thresholdMinDb, thresholdMaxDb, 0.1f };

        case Control::ratio:
        {
            juce::NormalisableRange<float> range { ratioMin, ratioMax, 0.05f };
            range.setSkewForCentre (ratioDefault);
            return range;
        }

        case Control::attack:
        {
            juce::NormalisableRange<float> range { attackMinMs, attackMaxMs, 0.01f };
            range.setSkewForCentre (attackDefaultMs);
            return range;
        }

        case Control::release:
        {
            juce::NormalisableRange<float> range { releaseMinMs, releaseMaxMs, 0.1f };
            range.setSkewForCentre (releaseDefaultMs);
            return range;
        }

        case Control::makeup:
            return { makeupMinDb, makeupMaxDb, 0.1f };

        case Control::mix:
            return { mixMinPercent, mixMaxPercent, 0.1f };

        case Control::output:
            return { outputMinDb, outputMaxDb, 0.1f };

        case Control::numControls:
            break;
    }

    jassertfalse;
    return { 0.0f, 1.0f, 0.01f };
}

juce::String formatControlValue (Control control, float value)
{
    switch (control)
    {
        case Control::threshold:
            return formatSignedDb (value);

        case Control::ratio:
            return juce::String (value, 1) + ":1";

        case Control::attack:
        case Control::release:
            return formatMilliseconds (value);

        case Control::makeup:
        case Control::output:
            return formatSignedDb (value);

        case Control::mix:
            return formatPercent (value);

        case Control::numControls:
            break;
    }

    jassertfalse;
    return {};
}

juce::String formatBypass (bool bypassed)
{
    return bypassed ? "Bypassed" : "Active";
}

juce::String formatStereoLink (bool linked)
{
    return linked ? "Linked" : "Unlinked";
}

float defaultFor (Control control) noexcept
{
    switch (control)
    {
        case Control::threshold: return thresholdDefaultDb;
        case Control::ratio:     return ratioDefault;
        case Control::attack:    return attackDefaultMs;
        case Control::release:   return releaseDefaultMs;
        case Control::makeup:    return makeupDefaultDb;
        case Control::mix:       return mixDefaultPercent;
        case Control::output:    return outputDefaultDb;
        case Control::numControls: break;
    }

    return 0.0f;
}

float clampValue (Control control, float value) noexcept
{
    const auto range = makeParameterRange (control);
    return juce::jlimit (range.start, range.end, value);
}
} // namespace Params

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> parameters;
    parameters.reserve (static_cast<size_t> (ParamID::numParameters));

    for (int channel = 0; channel < numChannels; ++channel)
    {
        for (int controlIndex = 0; controlIndex < numControls; ++controlIndex)
        {
            const auto control = static_cast<Control> (controlIndex);
            const auto range   = Params::makeParameterRange (control);
            const auto id      = parameterIdFor (channel, control);
            const auto name    = controlDisplayName (channel, control);

            auto attributes = juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([control] (float value, int)
                {
                    return Params::formatControlValue (control, value);
                });

            parameters.push_back (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { id, 1 }, name, range, Params::defaultFor (control), attributes));
        }
    }

    parameters.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamID::bypassL, 1 },
        "Bypass L",
        Params::bypassDefault,
        juce::AudioParameterBoolAttributes()
            .withStringFromValueFunction ([] (bool value, int) { return Params::formatBypass (value); })));

    parameters.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamID::bypassR, 1 },
        "Bypass R",
        Params::bypassDefault,
        juce::AudioParameterBoolAttributes()
            .withStringFromValueFunction ([] (bool value, int) { return Params::formatBypass (value); })));

    parameters.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { ParamID::stereoLink, 1 },
        "Stereo Link",
        Params::stereoLinkDefault,
        juce::AudioParameterBoolAttributes()
            .withStringFromValueFunction ([] (bool value, int) { return Params::formatStereoLink (value); })));

    return { parameters.begin(), parameters.end() };
}
} // namespace lemaster
