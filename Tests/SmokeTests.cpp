#include "Parameters.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Version.h"
#include "dsp/TubeCompressor.h"
#include "ui/Theme.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <vector>

namespace
{
using namespace lemaster;

int currentTestFailures = 0;

void reportFailure (const char* expression, const char* file, int line, const juce::String& detail = {})
{
    ++currentTestFailures;
    std::cerr << "    FAIL " << file << ":" << line << "  " << expression;

    if (detail.isNotEmpty())
        std::cerr << "  [" << detail << "]";

    std::cerr << "\n";
}

#define CHECK(expression) \
    do { if (! (expression)) reportFailure (#expression, __FILE__, __LINE__); } while (false)

#define CHECK_NEAR(actual, expected, tolerance) \
    do { \
        const auto actualValue_ = static_cast<double> (actual); \
        const auto expectedValue_ = static_cast<double> (expected); \
        if (! (std::abs (actualValue_ - expectedValue_) <= static_cast<double> (tolerance))) \
            reportFailure (#actual " ~= " #expected, __FILE__, __LINE__, \
                           juce::String (actualValue_, 6) + " vs " + juce::String (expectedValue_, 6)); \
    } while (false)

constexpr double kPi = juce::MathConstants<double>::pi;
constexpr double kSampleRate = 48000.0;

//==============================================================================
juce::RangedAudioParameter* parameterFor (juce::AudioProcessorValueTreeState& state, const char* id)
{
    return state.getParameter (id);
}

void setPlainValue (juce::RangedAudioParameter* parameter, float plainValue)
{
    if (parameter != nullptr)
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (plainValue));
}

float plainValue (juce::RangedAudioParameter* parameter)
{
    if (parameter == nullptr)
        return std::numeric_limits<float>::quiet_NaN();

    return parameter->convertFrom0to1 (parameter->getValue());
}

float toDb (float linear)
{
    return 20.0f * std::log10 (juce::jmax (linear, 1.0e-9f));
}

//==============================================================================
dsp::ChannelParams makeChannel (float thresholdDb, float ratio, float attackMs, float releaseMs,
                                float makeupDb = 0.0f, float mix = 1.0f, float outputDb = 0.0f,
                                bool bypass = false)
{
    dsp::ChannelParams c;
    c.thresholdDb = thresholdDb;
    c.ratio = ratio;
    c.attackMs = attackMs;
    c.releaseMs = releaseMs;
    c.makeupDb = makeupDb;
    c.mix = mix;
    c.outputDb = outputDb;
    c.bypass = bypass;
    return c;
}

dsp::EngineParams makeStereo (const dsp::ChannelParams& channel, bool link = true)
{
    dsp::EngineParams p;
    p.channels[0] = channel;
    p.channels[1] = channel;
    p.stereoLink = link;
    return p;
}

struct ToneResult
{
    float rmsLeft = 0.0f;
    float rmsRight = 0.0f;
    float peakLeft = 0.0f;
    float peakRight = 0.0f;
    float lastBlockPeakLeft = 0.0f;
    float lastBlockPeakRight = 0.0f;
    float grLeft = 0.0f;
    float grRight = 0.0f;
    float outputMeterLeft = -120.0f;
    float outputMeterRight = -120.0f;
};

ToneResult runTone (dsp::TubeCompressorEngine& engine, const dsp::EngineParams& params,
                    float leftAmplitude, float rightAmplitude, double seconds,
                    double leftFrequency = 1000.0, double rightFrequency = -1.0,
                    double measureStartSeconds = 0.0, int blockSize = 512)
{
    if (rightFrequency < 0.0)
        rightFrequency = leftFrequency;

    engine.reset();
    engine.setParameters (params);

    const auto totalSamples = static_cast<int> (std::lround (seconds * kSampleRate));
    const auto measureStart = static_cast<int> (std::lround (measureStartSeconds * kSampleRate));

    juce::AudioBuffer<float> buffer (2, blockSize);
    double sumLeft = 0.0;
    double sumRight = 0.0;
    int measuredSamples = 0;

    ToneResult result;

    for (int offset = 0; offset < totalSamples; offset += blockSize)
    {
        const auto count = juce::jmin (blockSize, totalSamples - offset);

        for (int i = 0; i < count; ++i)
        {
            const auto t = static_cast<double> (offset + i) / kSampleRate;
            buffer.setSample (0, i, leftAmplitude * static_cast<float> (std::sin (2.0 * kPi * leftFrequency * t)));
            buffer.setSample (1, i, rightAmplitude * static_cast<float> (std::sin (2.0 * kPi * rightFrequency * t)));
        }

        engine.process (buffer);

        float blockPeakL = 0.0f;
        float blockPeakR = 0.0f;

        for (int i = 0; i < count; ++i)
        {
            const auto globalIndex = offset + i;
            const auto yL = buffer.getSample (0, i);
            const auto yR = buffer.getSample (1, i);

            result.peakLeft = juce::jmax (result.peakLeft, std::abs (yL));
            result.peakRight = juce::jmax (result.peakRight, std::abs (yR));
            blockPeakL = juce::jmax (blockPeakL, std::abs (yL));
            blockPeakR = juce::jmax (blockPeakR, std::abs (yR));

            if (globalIndex >= measureStart)
            {
                sumLeft += static_cast<double> (yL) * static_cast<double> (yL);
                sumRight += static_cast<double> (yR) * static_cast<double> (yR);
                ++measuredSamples;
            }
        }

        result.lastBlockPeakLeft = blockPeakL;
        result.lastBlockPeakRight = blockPeakR;
    }

    if (measuredSamples > 0)
    {
        result.rmsLeft = static_cast<float> (std::sqrt (sumLeft / static_cast<double> (measuredSamples)));
        result.rmsRight = static_cast<float> (std::sqrt (sumRight / static_cast<double> (measuredSamples)));
    }

    result.grLeft = engine.getGainReductionDb (0);
    result.grRight = engine.getGainReductionDb (1);
    result.outputMeterLeft = engine.getOutputLevelDb (0);
    result.outputMeterRight = engine.getOutputLevelDb (1);
    return result;
}

//==============================================================================
void testMetadataAndLayout()
{
    lemaster::LeMasterAudioProcessor processor;

    CHECK (juce::String (processor.getName()) == "LeMaster");
    CHECK (juce::String (lemaster::companyName) == "oncTom");
    CHECK (juce::String (lemaster::productName) == "LeMaster");
    CHECK (juce::String (lemaster::versionString).isNotEmpty());
    CHECK (juce::String (lemaster::description).containsIgnoreCase ("compressor"));

    CHECK (processor.hasEditor());
    CHECK (! processor.acceptsMidi());
    CHECK (! processor.producesMidi());
    CHECK (! processor.isMidiEffect());
    CHECK (processor.getTailLengthSeconds() > 0.0);
    CHECK (processor.getNumPrograms() >= 1);
    CHECK (processor.getProgramName (0) == "Default");

    // Stereo-only bus layout.
    {
        juce::AudioProcessor::BusesLayout stereoLayout;
        stereoLayout.inputBuses.add (juce::AudioChannelSet::stereo());
        stereoLayout.outputBuses.add (juce::AudioChannelSet::stereo());
        CHECK (processor.isBusesLayoutSupported (stereoLayout));
        CHECK (processor.getBus (true, 0) != nullptr);
        CHECK (processor.getBus (false, 0) != nullptr);
        CHECK (processor.getBus (true, 0)->getCurrentLayout() == juce::AudioChannelSet::stereo());

        juce::AudioProcessor::BusesLayout monoLayout;
        monoLayout.inputBuses.add (juce::AudioChannelSet::mono());
        monoLayout.outputBuses.add (juce::AudioChannelSet::mono());
        CHECK (! processor.isBusesLayoutSupported (monoLayout));

        juce::AudioProcessor::BusesLayout mismatchLayout;
        mismatchLayout.inputBuses.add (juce::AudioChannelSet::stereo());
        mismatchLayout.outputBuses.add (juce::AudioChannelSet::mono());
        CHECK (! processor.isBusesLayoutSupported (mismatchLayout));
    }

    // UI layout coverage: every knob, every channel, exactly once.
    {
        using namespace lemaster::ui::layout;
        CHECK (knobPlacements.size() == 14);
        CHECK (designWidth == 1493 && designHeight == 640);
        CHECK (preferredWidth < designWidth && preferredHeight < designHeight);
        CHECK_NEAR (aspectRatio, 1493.0 / 640.0, 1.0e-12);

        std::array<std::array<int, lemaster::numControls>, lemaster::numChannels> seen {};
        for (const auto& placement : knobPlacements)
        {
            CHECK (placement.channel >= 0 && placement.channel < lemaster::numChannels);
            const auto controlIndex = static_cast<int> (placement.control);
            CHECK (controlIndex >= 0 && controlIndex < lemaster::numControls);
            if (placement.channel >= 0 && placement.channel < lemaster::numChannels
                && controlIndex >= 0 && controlIndex < lemaster::numControls)
            {
                CHECK (seen[static_cast<size_t> (placement.channel)][static_cast<size_t> (controlIndex)] == 0);
                ++seen[static_cast<size_t> (placement.channel)][static_cast<size_t> (controlIndex)];
            }
        }

        for (const auto& row : seen)
            for (const auto count : row)
                CHECK (count == 1);
    }
}

//==============================================================================
void testParameters()
{
    lemaster::LeMasterAudioProcessor processor;
    auto& state = processor.getValueTreeState();

    CHECK (processor.getParameters().size() == lemaster::ParamID::numParameters);
    CHECK (lemaster::ParamID::numParameters == 17);

    std::vector<juce::String> ids;

    for (int channel = 0; channel < lemaster::numChannels; ++channel)
    {
        for (int controlIndex = 0; controlIndex < lemaster::numControls; ++controlIndex)
        {
            const auto control = static_cast<lemaster::Control> (controlIndex);
            const auto* id = lemaster::parameterIdFor (channel, control);
            auto* parameter = state.getParameter (id);

            CHECK (parameter != nullptr);
            if (parameter == nullptr)
                continue;

            ids.push_back (id);
            CHECK (parameter->getName (64) == lemaster::controlDisplayName (channel, control));
            CHECK (parameter->getParameterID() == id);
            CHECK (parameter->getVersionHint() == 1);
            CHECK_NEAR (plainValue (parameter), lemaster::Params::defaultFor (control), 1.0e-3);

            const auto range = lemaster::Params::makeParameterRange (control);
            const auto& parameterRange = parameter->getNormalisableRange();
            CHECK_NEAR (parameterRange.start, range.start, 1.0e-6);
            CHECK_NEAR (parameterRange.end, range.end, 1.0e-6);
            CHECK_NEAR (parameterRange.interval, range.interval, 1.0e-6);

            // Normalised mapping stays monotonic, including skewed ranges.
            float previous = -std::numeric_limits<float>::infinity();
            for (int step = 0; step <= 20; ++step)
            {
                const auto normalised = static_cast<float> (step) / 20.0f;
                const auto plain = parameter->convertFrom0to1 (normalised);
                if (! (plain >= previous - 1.0e-5f))
                    std::cerr << "    non-monotonic " << id << " step " << step << " previous " << previous
                              << " plain " << plain << " skew " << parameterRange.skew
                              << " symmetric " << parameterRange.symmetricSkew << "\n";
                CHECK (plain >= previous - 1.0e-5f);
                previous = plain;
            }

            float lastPlain = -1.0e9f;
            for (int step = 0; step <= 100; ++step)
            {
                const auto plain = range.start + (range.end - range.start) * static_cast<float> (step) / 100.0f;
                const auto roundTrip = parameter->convertFrom0to1 (parameter->convertTo0to1 (plain));
                CHECK (roundTrip >= lastPlain - 1.0e-4f);
                lastPlain = roundTrip;
            }
        }
    }

    // Unique identifiers.
    std::sort (ids.begin(), ids.end());
    CHECK (std::adjacent_find (ids.begin(), ids.end()) == ids.end());
    CHECK (ids.size() == 14);

    // Exact ranges.
    {
        auto* threshold = parameterFor (state, lemaster::ParamID::thresholdL);
        auto* ratio = parameterFor (state, lemaster::ParamID::ratioL);
        auto* attack = parameterFor (state, lemaster::ParamID::attackL);
        auto* release = parameterFor (state, lemaster::ParamID::releaseL);
        auto* makeup = parameterFor (state, lemaster::ParamID::makeupL);
        auto* mix = parameterFor (state, lemaster::ParamID::mixL);
        auto* output = parameterFor (state, lemaster::ParamID::outputL);

        CHECK (threshold != nullptr && ratio != nullptr && attack != nullptr && release != nullptr
               && makeup != nullptr && mix != nullptr && output != nullptr);

        if (threshold != nullptr)
        {
            CHECK_NEAR (threshold->getNormalisableRange().start, -28.0f, 1.0e-6);
            CHECK_NEAR (threshold->getNormalisableRange().end, 4.0f, 1.0e-6);
        }
        if (ratio != nullptr)
        {
            CHECK_NEAR (ratio->getNormalisableRange().start, 1.5f, 1.0e-6);
            CHECK_NEAR (ratio->getNormalisableRange().end, 10.0f, 1.0e-6);
        }
        if (attack != nullptr)
        {
            CHECK_NEAR (attack->getNormalisableRange().start, 0.1f, 1.0e-6);
            CHECK_NEAR (attack->getNormalisableRange().end, 500.0f, 1.0e-6);
        }
        if (release != nullptr)
        {
            CHECK_NEAR (release->getNormalisableRange().start, 5.0f, 1.0e-6);
            CHECK_NEAR (release->getNormalisableRange().end, 500.0f, 1.0e-6);
        }
        if (makeup != nullptr)
        {
            CHECK_NEAR (makeup->getNormalisableRange().start, -18.0f, 1.0e-6);
            CHECK_NEAR (makeup->getNormalisableRange().end, 18.0f, 1.0e-6);
        }
        if (mix != nullptr)
        {
            CHECK_NEAR (mix->getNormalisableRange().start, 0.0f, 1.0e-6);
            CHECK_NEAR (mix->getNormalisableRange().end, 100.0f, 1.0e-6);
        }
        if (output != nullptr)
        {
            CHECK_NEAR (output->getNormalisableRange().start, -24.0f, 1.0e-6);
            CHECK_NEAR (output->getNormalisableRange().end, 6.0f, 1.0e-6);
        }
    }

    // Defaults.
    CHECK_NEAR (plainValue (parameterFor (state, lemaster::ParamID::thresholdL)), -12.0f, 1.0e-4);
    CHECK_NEAR (plainValue (parameterFor (state, lemaster::ParamID::ratioR)), 3.0f, 1.0e-4);
    CHECK_NEAR (plainValue (parameterFor (state, lemaster::ParamID::attackL)), 10.0f, 1.0e-4);
    CHECK_NEAR (plainValue (parameterFor (state, lemaster::ParamID::releaseR)), 100.0f, 1.0e-4);
    CHECK_NEAR (plainValue (parameterFor (state, lemaster::ParamID::makeupL)), 0.0f, 1.0e-4);
    CHECK_NEAR (plainValue (parameterFor (state, lemaster::ParamID::mixR)), 100.0f, 1.0e-4);
    CHECK_NEAR (plainValue (parameterFor (state, lemaster::ParamID::outputL)), 0.0f, 1.0e-4);
    CHECK (state.getRawParameterValue (lemaster::ParamID::bypassL)->load() < 0.5f);
    CHECK (state.getRawParameterValue (lemaster::ParamID::bypassR)->load() < 0.5f);
    CHECK (state.getRawParameterValue (lemaster::ParamID::stereoLink)->load() >= 0.5f);

    // Value formatting.
    auto textOf = [&state] (const char* id, float plain)
    {
        auto* parameter = state.getParameter (id);
        return parameter != nullptr ? parameter->getText (parameter->convertTo0to1 (plain), 16) : juce::String();
    };

    CHECK (textOf (lemaster::ParamID::thresholdL, -12.0f) == "-12.0 dB");
    CHECK (textOf (lemaster::ParamID::thresholdR, 4.0f) == "+4.0 dB");
    CHECK (textOf (lemaster::ParamID::ratioL, 3.0f) == "3.0:1");
    CHECK (textOf (lemaster::ParamID::ratioR, 1.5f) == "1.5:1");
    CHECK (textOf (lemaster::ParamID::attackL, 0.1f) == "0.10 ms");
    CHECK (textOf (lemaster::ParamID::attackL, 10.0f) == "10.0 ms");
    CHECK (textOf (lemaster::ParamID::attackL, 500.0f) == "500 ms");
    CHECK (textOf (lemaster::ParamID::releaseR, 5.0f) == "5.00 ms");
    CHECK (textOf (lemaster::ParamID::releaseR, 100.0f) == "100 ms");
    CHECK (textOf (lemaster::ParamID::makeupL, 0.0f) == "0.0 dB");
    CHECK (textOf (lemaster::ParamID::makeupL, 3.0f) == "+3.0 dB");
    CHECK (textOf (lemaster::ParamID::makeupR, -18.0f) == "-18.0 dB");
    CHECK (textOf (lemaster::ParamID::mixL, 100.0f) == "100 %");
    CHECK (textOf (lemaster::ParamID::mixR, 0.0f) == "0 %");
    CHECK (textOf (lemaster::ParamID::outputR, -6.0f) == "-6.0 dB");
    CHECK (lemaster::Params::formatBypass (true) == "Bypassed");
    CHECK (lemaster::Params::formatBypass (false) == "Active");
    CHECK (lemaster::Params::formatStereoLink (true) == "Linked");
    CHECK (lemaster::Params::formatStereoLink (false) == "Unlinked");

    // Bool parameter names and ranges.
    for (const auto* id : { lemaster::ParamID::bypassL, lemaster::ParamID::bypassR, lemaster::ParamID::stereoLink })
    {
        auto* parameter = state.getParameter (id);
        CHECK (parameter != nullptr);
        if (parameter != nullptr)
        {
            CHECK_NEAR (parameter->getNormalisableRange().start, 0.0f, 1.0e-6);
            CHECK_NEAR (parameter->getNormalisableRange().end, 1.0f, 1.0e-6);
        }
    }

    auto* link = state.getParameter (lemaster::ParamID::stereoLink);
    CHECK (link != nullptr && link->getName (64) == "Stereo Link");
    CHECK (state.getParameter (lemaster::ParamID::bypassL)->getName (64) == "Bypass L");
    CHECK (state.getParameter (lemaster::ParamID::bypassR)->getName (64) == "Bypass R");
}

//==============================================================================
void testStaticCurve()
{
    using Engine = lemaster::dsp::TubeCompressorEngine;

    // Well below the knee: no reduction.
    CHECK_NEAR (Engine::staticCurveGainReductionDb (-30.0f, -12.0f, 4.0f), 0.0f, 1.0e-6);
    CHECK_NEAR (Engine::staticCurveGainReductionDb (-18.0f, -12.0f, 4.0f), 0.0f, 1.0e-6);

    // Inside a 6 dB knee (threshold -12, so knee runs from -15 to -9).
    const auto slope = 1.0f - 1.0f / 4.0f;
    CHECK_NEAR (Engine::staticCurveGainReductionDb (-15.0f, -12.0f, 4.0f, 6.0f), 0.0f, 1.0e-6);
    CHECK_NEAR (Engine::staticCurveGainReductionDb (-12.0f, -12.0f, 4.0f, 6.0f), slope * 9.0f / 12.0f, 1.0e-5);
    CHECK_NEAR (Engine::staticCurveGainReductionDb (-9.0f, -12.0f, 4.0f, 6.0f), slope * 3.0f, 1.0e-5);

    // Above the knee: slope = 1 - 1/ratio.
    CHECK_NEAR (Engine::staticCurveGainReductionDb (0.0f, -12.0f, 4.0f, 6.0f), slope * 12.0f, 1.0e-5);
    CHECK_NEAR (Engine::staticCurveGainReductionDb (0.0f, -12.0f, 10.0f, 6.0f), 0.9f * 12.0f, 1.0e-4);

    // Hard knee.
    CHECK_NEAR (Engine::staticCurveGainReductionDb (-12.0f, -12.0f, 4.0f, 0.0f), 0.0f, 1.0e-6);
    CHECK_NEAR (Engine::staticCurveGainReductionDb (-11.0f, -12.0f, 4.0f, 0.0f), slope, 1.0e-5);

    // Ratio of 1:1 never compresses; non-finite input is ignored.
    CHECK_NEAR (Engine::staticCurveGainReductionDb (6.0f, -20.0f, 1.0f, 6.0f), 0.0f, 1.0e-6);
    CHECK_NEAR (Engine::staticCurveGainReductionDb (std::numeric_limits<float>::quiet_NaN(), -12.0f, 4.0f),
                0.0f, 1.0e-6);

    // The curve is continuous and monotonic across the knee.
    float previous = 0.0f;
    for (int step = 0; step <= 400; ++step)
    {
        const auto level = -24.0f + static_cast<float> (step) * 0.06f;
        const auto gr = Engine::staticCurveGainReductionDb (level, -12.0f, 4.0f, 6.0f);
        CHECK (gr >= previous - 1.0e-5f);
        previous = gr;
    }

    // Exactly at the upper knee edge the two branches meet.
    CHECK_NEAR (Engine::staticCurveGainReductionDb (-9.0f, -12.0f, 4.0f, 6.0f), slope * 3.0f, 1.0e-5);
    CHECK_NEAR (Engine::staticCurveGainReductionDb (-9.001f, -12.0f, 4.0f, 6.0f), slope * 2.999f, 1.0e-4);
    CHECK_NEAR (Engine::staticCurveGainReductionDb (-9.0f, -12.0f, 4.0f, 0.0f), slope * 3.0f, 1.0e-5);
}

//==============================================================================
void testEngineCompressionAndMakeup()
{
    lemaster::dsp::TubeCompressorEngine engine;
    engine.prepare (kSampleRate, 512);
    CHECK (engine.isPrepared());
    CHECK (engine.getLatencySamples() > 0);
    CHECK (engine.getOversamplingFactor() == 4);

    auto params = makeStereo (makeChannel (-18.0f, 4.0f, 0.2f, 60.0f));

    const auto inputAmplitude = 0.5f;
    const auto inputRms = inputAmplitude / juce::MathConstants<float>::sqrt2;

    const auto dryRun = runTone (engine, params, inputAmplitude, inputAmplitude, 0.6, 1000.0, -1.0, 0.3);

    // Expected reduction for a -6 dBFS peak against a -18 dB threshold at 4:1.
    CHECK (dryRun.grLeft > 6.5f);
    CHECK (dryRun.grLeft < 9.4f);
    CHECK_NEAR (dryRun.grLeft, dryRun.grRight, 0.02f);

    // Output is clearly compressed.
    CHECK (dryRun.rmsLeft < inputRms * 0.55f);
    CHECK (dryRun.rmsLeft > inputRms * 0.25f);
    CHECK_NEAR (dryRun.rmsLeft, dryRun.rmsRight, 1.0e-4f);

    // Meter readings match the peak of the most recent block.
    CHECK_NEAR (dryRun.outputMeterLeft, toDb (dryRun.lastBlockPeakLeft), 0.05f);
    CHECK_NEAR (dryRun.outputMeterRight, toDb (dryRun.lastBlockPeakRight), 0.05f);

    // Makeup gain is applied after gain reduction: +9 dB should almost restore the level.
    auto makeupParams = params;
    makeupParams.channels[0].makeupDb = 9.0f;
    makeupParams.channels[1].makeupDb = 9.0f;

    const auto makeupRun = runTone (engine, makeupParams, inputAmplitude, inputAmplitude, 0.6, 1000.0, -1.0, 0.3);

    // Detector is pre-makeup, so the gain reduction itself is unchanged.
    CHECK_NEAR (makeupRun.grLeft, dryRun.grLeft, 0.15f);

    const auto makeupBoostDb = toDb (makeupRun.rmsLeft) - toDb (dryRun.rmsLeft);
    CHECK (makeupBoostDb > 7.2f);
    CHECK (makeupBoostDb < 9.4f);
    CHECK (makeupRun.rmsLeft > inputRms * 0.82f);
    CHECK (makeupRun.rmsLeft < inputRms * 1.15f);

    // Linked stereo with identical inputs keeps both channels identical.
    CHECK_NEAR (makeupRun.rmsLeft, makeupRun.rmsRight, 1.0e-4f);

    // A quiet signal below the threshold passes at (nearly) unity gain.
    const auto quietRun = runTone (engine, makeStereo (makeChannel (-6.0f, 4.0f, 10.0f, 100.0f), false),
                                   0.03f, 0.03f, 0.6, 1000.0, 1000.0, 0.3);
    CHECK_NEAR (quietRun.grLeft, 0.0f, 0.01f);
    CHECK_NEAR (toDb (quietRun.rmsLeft), toDb (0.03f / juce::MathConstants<float>::sqrt2), 0.25f);

    engine.reset();
    CHECK_NEAR (engine.getGainReductionDb (0), 0.0f, 1.0e-6);
    CHECK (engine.getOutputLevelDb (0) <= -119.0f);
}

//==============================================================================
void testAttackReleaseTiming()
{
    lemaster::dsp::TubeCompressorEngine engine;
    engine.prepare (kSampleRate, 256);

    const auto blockSize = 64;

    auto measureGrAfterTone = [&engine, blockSize] (const dsp::EngineParams& params,
                                                    int numSamples, double frequency = 1000.0,
                                                    float amplitude = 0.5f)
    {
        engine.reset();
        engine.setParameters (params);

        juce::AudioBuffer<float> buffer (2, blockSize);
        int produced = 0;

        while (produced < numSamples)
        {
            const auto count = juce::jmin (blockSize, numSamples - produced);

            for (int i = 0; i < count; ++i)
            {
                const auto t = static_cast<double> (produced + i) / kSampleRate;
                const auto value = amplitude * static_cast<float> (std::sin (2.0 * kPi * frequency * t));
                buffer.setSample (0, i, value);
                buffer.setSample (1, i, value);
            }

            engine.process (buffer);
            produced += count;
        }

        return engine.getGainReductionDb (0);
    };

    const auto fastAttack = makeStereo (makeChannel (-24.0f, 10.0f, 0.1f, 100.0f), false);
    const auto slowAttack = makeStereo (makeChannel (-24.0f, 10.0f, 100.0f, 100.0f), false);

    const auto fastGrAfter30Ms  = measureGrAfterTone (fastAttack, static_cast<int> (kSampleRate * 0.03));
    const auto slowGrAfter30Ms  = measureGrAfterTone (slowAttack, static_cast<int> (kSampleRate * 0.03));

    CHECK (fastGrAfter30Ms > 8.0f);
    CHECK (slowGrAfter30Ms < 6.0f);
    CHECK (fastGrAfter30Ms > slowGrAfter30Ms + 5.0f);

    // Release: after a hot burst, a fast release recovers far quicker than a slow one.
    auto measureAfterRelease = [&engine, blockSize] (float releaseMs, int silenceSamples)
    {
        const auto params = makeStereo (makeChannel (-24.0f, 10.0f, 0.1f, releaseMs), false);
        engine.reset();
        engine.setParameters (params);

        juce::AudioBuffer<float> buffer (2, blockSize);
        const auto hotSamples = static_cast<int> (kSampleRate * 0.3);
        int produced = 0;

        while (produced < hotSamples)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const auto t = static_cast<double> (produced + i) / kSampleRate;
                const auto value = 0.5f * static_cast<float> (std::sin (2.0 * kPi * 1000.0 * t));
                buffer.setSample (0, i, value);
                buffer.setSample (1, i, value);
            }

            engine.process (buffer);
            produced += blockSize;
        }

        const auto grBeforeSilence = engine.getGainReductionDb (0);

        buffer.clear();
        int silent = 0;

        while (silent < silenceSamples)
        {
            buffer.clear();
            engine.process (buffer);
            silent += blockSize;
        }

        return std::pair<float, float> { grBeforeSilence, engine.getGainReductionDb (0) };
    };

    const auto fastRelease = measureAfterRelease (10.0f, static_cast<int> (kSampleRate * 0.08));
    const auto slowRelease = measureAfterRelease (500.0f, static_cast<int> (kSampleRate * 0.08));

    CHECK (fastRelease.first > 10.0f);
    CHECK (slowRelease.first > 10.0f);
    CHECK (fastRelease.second < 2.0f);
    CHECK (slowRelease.second > 8.0f);
    CHECK (slowRelease.second > fastRelease.second + 5.0f);
}

//==============================================================================
void testBypassBehaviour()
{
    lemaster::dsp::TubeCompressorEngine engine;
    engine.prepare (kSampleRate, 512);
    const auto latency = engine.getLatencySamples();
    CHECK (latency > 0);
    CHECK (latency < 512);

    auto runBypassCase = [&engine] (bool bypassL, bool bypassR, float ampL, float ampR, double freqL, double freqR)
    {
        struct Result
        {
            float grL = 0.0f;
            float grR = 0.0f;
            float cleanErrorL = 0.0f;
            float cleanErrorR = 0.0f;
            float rmsL = 0.0f;
            float rmsR = 0.0f;
            float inputRmsL = 0.0f;
            float inputRmsR = 0.0f;
        };

        dsp::EngineParams params = makeStereo (makeChannel (-24.0f, 10.0f, 0.1f, 80.0f, 6.0f, 1.0f, 0.0f), true);
        params.channels[0].bypass = bypassL;
        params.channels[1].bypass = bypassR;

        engine.reset();
        engine.setParameters (params);

        const auto totalSamples = static_cast<int> (kSampleRate * 0.5);
        const auto blockSize = 512;

        std::vector<float> inL (static_cast<size_t> (totalSamples));
        std::vector<float> inR (static_cast<size_t> (totalSamples));
        std::vector<float> outL (static_cast<size_t> (totalSamples));
        std::vector<float> outR (static_cast<size_t> (totalSamples));

        juce::AudioBuffer<float> buffer (2, blockSize);

        for (int offset = 0; offset < totalSamples; offset += blockSize)
        {
            const auto count = juce::jmin (blockSize, totalSamples - offset);

            for (int i = 0; i < count; ++i)
            {
                const auto t = static_cast<double> (offset + i) / kSampleRate;
                const auto l = ampL * static_cast<float> (std::sin (2.0 * kPi * freqL * t));
                const auto r = ampR * static_cast<float> (std::sin (2.0 * kPi * freqR * t));
                inL[static_cast<size_t> (offset + i)] = l;
                inR[static_cast<size_t> (offset + i)] = r;
                buffer.setSample (0, i, l);
                buffer.setSample (1, i, r);
            }

            engine.process (buffer);

            for (int i = 0; i < count; ++i)
            {
                outL[static_cast<size_t> (offset + i)] = buffer.getSample (0, i);
                outR[static_cast<size_t> (offset + i)] = buffer.getSample (1, i);
            }
        }

        Result result;
        result.grL = engine.getGainReductionDb (0);
        result.grR = engine.getGainReductionDb (1);

        const auto start = static_cast<int> (kSampleRate * 0.2);
        const auto lat = engine.getLatencySamples();

        double signalEnergyL = 0.0;
        double signalEnergyR = 0.0;
        double errorEnergyL = 0.0;
        double errorEnergyR = 0.0;
        double sumL = 0.0;
        double sumR = 0.0;
        double sumInL = 0.0;
        double sumInR = 0.0;
        int countSamples = 0;

        for (int i = start; i < totalSamples; ++i)
        {
            const auto shifted = i - lat;
            const auto refL = shifted >= 0 ? inL[static_cast<size_t> (shifted)] : 0.0f;
            const auto refR = shifted >= 0 ? inR[static_cast<size_t> (shifted)] : 0.0f;
            const auto dl = outL[static_cast<size_t> (i)] - refL;
            const auto dr = outR[static_cast<size_t> (i)] - refR;
            signalEnergyL += static_cast<double> (refL) * refL;
            signalEnergyR += static_cast<double> (refR) * refR;
            errorEnergyL += static_cast<double> (dl) * dl;
            errorEnergyR += static_cast<double> (dr) * dr;
            sumL += static_cast<double> (outL[static_cast<size_t> (i)]) * outL[static_cast<size_t> (i)];
            sumR += static_cast<double> (outR[static_cast<size_t> (i)]) * outR[static_cast<size_t> (i)];
            sumInL += static_cast<double> (refL) * refL;
            sumInR += static_cast<double> (refR) * refR;
            ++countSamples;
        }

        result.cleanErrorL = signalEnergyL > 0.0 ? static_cast<float> (std::sqrt (errorEnergyL / signalEnergyL)) : 0.0f;
        result.cleanErrorR = signalEnergyR > 0.0 ? static_cast<float> (std::sqrt (errorEnergyR / signalEnergyR)) : 0.0f;
        result.rmsL = countSamples > 0 ? static_cast<float> (std::sqrt (sumL / countSamples)) : 0.0f;
        result.rmsR = countSamples > 0 ? static_cast<float> (std::sqrt (sumR / countSamples)) : 0.0f;
        result.inputRmsL = countSamples > 0 ? static_cast<float> (std::sqrt (sumInL / countSamples)) : 0.0f;
        result.inputRmsR = countSamples > 0 ? static_cast<float> (std::sqrt (sumInR / countSamples)) : 0.0f;
        return result;
    };

    // Left bypassed, right active. With stereo link enabled the active right channel
    // still compresses on its own; the bypassed left channel stays clean.
    {
        const auto r = runBypassCase (true, false, 0.4f, 0.4f, 997.0, 421.0);
        CHECK_NEAR (r.grL, 0.0f, 1.0e-6f);
        CHECK (r.grR > 8.0f);
        CHECK (r.cleanErrorL < 0.03f);
        CHECK_NEAR (r.rmsL / r.inputRmsL, 1.0f, 0.03f);
        CHECK (r.rmsR < r.inputRmsR * 0.55f);
    }

    // Right bypassed, left active.
    {
        const auto r = runBypassCase (false, true, 0.4f, 0.4f, 421.0, 997.0);
        CHECK_NEAR (r.grR, 0.0f, 1.0e-6f);
        CHECK (r.grL > 8.0f);
        CHECK (r.cleanErrorR < 0.03f);
        CHECK_NEAR (r.rmsR / r.inputRmsR, 1.0f, 0.03f);
        CHECK (r.rmsL < r.inputRmsL * 0.55f);
    }

    // Both bypassed: delayed unity-gain copy of the input.
    {
        const auto r = runBypassCase (true, true, 0.35f, 0.25f, 300.0, 2500.0);
        CHECK_NEAR (r.grL, 0.0f, 1.0e-6f);
        CHECK_NEAR (r.grR, 0.0f, 1.0e-6f);
        CHECK (r.cleanErrorL < 0.03f);
        CHECK (r.cleanErrorR < 0.03f);
        CHECK_NEAR (r.rmsL / r.inputRmsL, 1.0f, 0.03f);
        CHECK_NEAR (r.rmsR / r.inputRmsR, 1.0f, 0.03f);
    }

    // No channel may be left in a stuck state after releaseResources / reset.
    engine.reset();
    CHECK_NEAR (engine.getGainReductionDb (1), 0.0f, 1.0e-6);
}

//==============================================================================
void testStereoLinkBehaviour()
{
    lemaster::dsp::TubeCompressorEngine engine;
    engine.prepare (kSampleRate, 512);

    auto makeAsymmetric = [](bool link, bool bypassL, bool bypassR)
    {
        dsp::EngineParams p;
        // Left channel is hot and compresses hard; right channel is quiet and
        // has such a high threshold that its own detector never compresses.
        p.channels[0] = makeChannel (-24.0f, 8.0f, 0.2f, 100.0f, 0.0f, 1.0f, 0.0f, bypassL);
        p.channels[1] = makeChannel (4.0f, 2.0f, 10.0f, 100.0f, 0.0f, 1.0f, 0.0f, bypassR);
        p.stereoLink = link;
        return p;
    };

    constexpr float hotAmplitude = 0.5f;    // -6 dBFS on the left
    constexpr float quietAmplitude = 0.05f; // -26 dBFS on the right

    // Linked: the hot left channel drags the quiet right channel down too.
    {
        const auto r = runTone (engine, makeAsymmetric (true, false, false),
                                hotAmplitude, quietAmplitude, 0.7, 1000.0, 1000.0, 0.4);
        CHECK (r.grLeft > 10.0f);
        CHECK_NEAR (r.grLeft, r.grRight, 0.5f);

        const auto inputRmsL = hotAmplitude / juce::MathConstants<float>::sqrt2;
        const auto inputRmsR = quietAmplitude / juce::MathConstants<float>::sqrt2;
        CHECK (r.rmsLeft < inputRmsL * 0.4f);
        CHECK (r.rmsRight < inputRmsR * 0.25f);

        const auto rightAttenuationDb = toDb (inputRmsR) - toDb (r.rmsRight);
        CHECK (rightAttenuationDb > 11.0f);
        CHECK_NEAR (rightAttenuationDb, r.grRight, 1.2f);
    }

    // Unlinked: the quiet right channel is untouched while the left compresses.
    {
        const auto r = runTone (engine, makeAsymmetric (false, false, false),
                                hotAmplitude, quietAmplitude, 0.7, 1000.0, 1000.0, 0.4);
        CHECK (r.grLeft > 10.0f);
        CHECK_NEAR (r.grRight, 0.0f, 0.01f);

        const auto inputRmsR = quietAmplitude / juce::MathConstants<float>::sqrt2;
        CHECK (r.rmsRight > inputRmsR * 0.85f);
        CHECK (r.rmsRight < inputRmsR * 1.05f);

        const auto inputRmsL = hotAmplitude / juce::MathConstants<float>::sqrt2;
        CHECK (r.rmsLeft < inputRmsL * 0.4f);
    }

    // Linked with the left channel bypassed: the link must ignore the bypassed
    // channel, so the quiet active right channel is not compressed by the left input.
    {
        const auto r = runTone (engine, makeAsymmetric (true, true, false),
                                hotAmplitude, quietAmplitude, 0.7, 1000.0, 1000.0, 0.4);
        CHECK_NEAR (r.grLeft, 0.0f, 0.01f);
        CHECK_NEAR (r.grRight, 0.0f, 0.01f);

        const auto inputRmsL = hotAmplitude / juce::MathConstants<float>::sqrt2;
        const auto inputRmsR = quietAmplitude / juce::MathConstants<float>::sqrt2;
        CHECK_NEAR (r.rmsLeft / inputRmsL, 1.0f, 0.03f);
        CHECK (r.rmsRight > inputRmsR * 0.85f);
    }

    // Linked with the right channel bypassed: the active left channel keeps its
    // own gain reduction and the bypassed right channel stays clean.
    {
        const auto r = runTone (engine, makeAsymmetric (true, false, true),
                                hotAmplitude, hotAmplitude, 0.7, 1000.0, 700.0, 0.4);
        CHECK (r.grLeft > 10.0f);
        CHECK_NEAR (r.grRight, 0.0f, 0.01f);

        const auto inputRms = hotAmplitude / juce::MathConstants<float>::sqrt2;
        CHECK (r.rmsLeft < inputRms * 0.4f);
        CHECK_NEAR (r.rmsRight / inputRms, 1.0f, 0.03f);
    }
}

//==============================================================================
void testMixAndOutputTrim()
{
    lemaster::dsp::TubeCompressorEngine engine;
    engine.prepare (kSampleRate, 512);

    const auto lowAmplitude = 0.05f; // -26 dBFS, comfortably below the threshold
    const auto lowRms = lowAmplitude / juce::MathConstants<float>::sqrt2;

    auto trimParams = [&] (float outputDb)
    {
        return makeStereo (makeChannel (4.0f, 1.5f, 10.0f, 100.0f, 0.0f, 1.0f, outputDb), false);
    };

    const auto baseline = runTone (engine, trimParams (0.0f), lowAmplitude, lowAmplitude, 0.5, 1000.0, -1.0, 0.25);
    const auto baselineDb = toDb (baseline.rmsLeft);
    CHECK_NEAR (baselineDb, toDb (lowRms), 0.30f);
    CHECK_NEAR (baseline.grLeft, 0.0f, 0.01f);

    const auto cut = runTone (engine, trimParams (-6.0f), lowAmplitude, lowAmplitude, 0.5, 1000.0, -1.0, 0.25);
    const auto boost = runTone (engine, trimParams (6.0f), lowAmplitude, lowAmplitude, 0.5, 1000.0, -1.0, 0.25);

    CHECK_NEAR (toDb (cut.rmsLeft) - baselineDb, -6.0f, 0.30f);
    CHECK_NEAR (toDb (boost.rmsLeft) - baselineDb, 6.0f, 0.30f);
    CHECK_NEAR (toDb (cut.rmsRight) - baselineDb, -6.0f, 0.30f);

    // Parallel mix: 0 % leaves the signal dry even though the detector is working
    // hard, 100 % applies the full compressed and made-up signal.
    auto heavyParams = [&] (float mixPercent)
    {
        return makeStereo (makeChannel (-30.0f, 10.0f, 0.1f, 100.0f, 18.0f, mixPercent / 100.0f, 0.0f), false);
    };

    const auto dryMix = runTone (engine, heavyParams (0.0f), 0.2f, 0.2f, 0.6, 1000.0, -1.0, 0.3);
    const auto halfMix = runTone (engine, heavyParams (50.0f), 0.2f, 0.2f, 0.6, 1000.0, -1.0, 0.3);
    const auto wetMix = runTone (engine, heavyParams (100.0f), 0.2f, 0.2f, 0.6, 1000.0, -1.0, 0.3);

    const auto inputRms = 0.2f / juce::MathConstants<float>::sqrt2;
    CHECK (dryMix.grLeft > 10.0f);
    CHECK (wetMix.grLeft > 10.0f);

    const auto dryDb = toDb (dryMix.rmsLeft);
    const auto halfDb = toDb (halfMix.rmsLeft);
    const auto wetDb = toDb (wetMix.rmsLeft);

    CHECK_NEAR (dryDb, toDb (inputRms), 0.40f);
    CHECK (halfDb > dryDb + 0.8f);
    CHECK (wetDb > halfDb + 0.8f);
    CHECK (wetDb > dryDb + 2.0f);
}

//==============================================================================
void testProcessorFlowAndState()
{
    lemaster::LeMasterAudioProcessor processor;
    processor.prepareToPlay (kSampleRate, 512);

    auto& state = processor.getValueTreeState();

    CHECK (processor.getLatencySamples() == processor.getEngine().getLatencySamples());
    CHECK (processor.getLatencySamples() > 0);

    for (int channel = 0; channel < lemaster::numChannels; ++channel)
    {
        setPlainValue (parameterFor (state, lemaster::parameterIdFor (channel, lemaster::Control::threshold)), -18.0f);
        setPlainValue (parameterFor (state, lemaster::parameterIdFor (channel, lemaster::Control::ratio)), 4.0f);
        setPlainValue (parameterFor (state, lemaster::parameterIdFor (channel, lemaster::Control::attack)), 0.5f);
        setPlainValue (parameterFor (state, lemaster::parameterIdFor (channel, lemaster::Control::release)), 80.0f);
        setPlainValue (parameterFor (state, lemaster::parameterIdFor (channel, lemaster::Control::makeup)), 0.0f);
        setPlainValue (parameterFor (state, lemaster::parameterIdFor (channel, lemaster::Control::mix)), 100.0f);
        setPlainValue (parameterFor (state, lemaster::parameterIdFor (channel, lemaster::Control::output)), 0.0f);
    }

    setPlainValue (parameterFor (state, lemaster::ParamID::bypassL), 0.0f);
    setPlainValue (parameterFor (state, lemaster::ParamID::bypassR), 0.0f);
    setPlainValue (parameterFor (state, lemaster::ParamID::stereoLink), 1.0f);

    auto processTone = [&processor] (float amplitude, double seconds, double measureStart, int blockSize = 512)
    {
        const auto total = static_cast<int> (std::lround (seconds * kSampleRate));
        const auto measureFrom = static_cast<int> (std::lround (measureStart * kSampleRate));
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer midi;
        double sumL = 0.0, sumR = 0.0, sumIn = 0.0;
        int counted = 0;

        for (int offset = 0; offset < total; offset += blockSize)
        {
            const auto count = juce::jmin (blockSize, total - offset);

            for (int i = 0; i < count; ++i)
            {
                const auto t = static_cast<double> (offset + i) / kSampleRate;
                const auto value = amplitude * static_cast<float> (std::sin (2.0 * kPi * 1000.0 * t));
                buffer.setSample (0, i, value);
                buffer.setSample (1, i, value);
            }

            processor.processBlock (buffer, midi);

            for (int i = 0; i < count; ++i)
            {
                const auto globalIndex = offset + i;
                if (globalIndex >= measureFrom)
                {
                    const auto yL = buffer.getSample (0, i);
                    const auto yR = buffer.getSample (1, i);
                    sumL += static_cast<double> (yL) * yL;
                    sumR += static_cast<double> (yR) * yR;
                    ++counted;
                }

                // Input reference (unprocessed) for the same segment.
                if (globalIndex >= measureFrom)
                {
                    const auto t = static_cast<double> (globalIndex) / kSampleRate;
                    const auto x = amplitude * static_cast<float> (std::sin (2.0 * kPi * 1000.0 * t));
                    sumIn += static_cast<double> (x) * x;
                }
            }
        }

        return std::array<double, 3> {
            counted > 0 ? std::sqrt (sumL / counted) : 0.0,
            counted > 0 ? std::sqrt (sumR / counted) : 0.0,
            counted > 0 ? std::sqrt (sumIn / counted) : 0.0
        };
    };

    const auto activeRun = processTone (0.4f, 0.8, 0.4);
    CHECK (processor.getEngine().getGainReductionDb (0) > 5.0f);
    CHECK (processor.getEngine().getGainReductionDb (1) > 5.0f);
    CHECK (activeRun[0] < activeRun[2] * 0.6);
    CHECK (activeRun[1] < activeRun[2] * 0.6);

    // Engage both channel bypasses from the host side.
    setPlainValue (parameterFor (state, lemaster::ParamID::bypassL), 1.0f);
    setPlainValue (parameterFor (state, lemaster::ParamID::bypassR), 1.0f);

    const auto bypassedRun = processTone (0.4f, 0.6, 0.3);
    CHECK_NEAR (processor.getEngine().getGainReductionDb (0), 0.0f, 1.0e-6f);
    CHECK_NEAR (processor.getEngine().getGainReductionDb (1), 0.0f, 1.0e-6f);
    CHECK_NEAR (bypassedRun[0] / bypassedRun[2], 1.0, 0.03);
    CHECK_NEAR (bypassedRun[1] / bypassedRun[2], 1.0, 0.03);

    // Prepare / release cycles remain valid.
    processor.releaseResources();
    processor.prepareToPlay (44100.0, 256);
    CHECK (processor.getLatencySamples() == processor.getEngine().getLatencySamples());
    CHECK (processor.getEngine().getLatencySamples() > 0);

    // ------------------------------------------------------------------
    // State round-trip
    // ------------------------------------------------------------------
    setPlainValue (parameterFor (state, lemaster::ParamID::thresholdL), -21.3f);
    setPlainValue (parameterFor (state, lemaster::ParamID::thresholdR), -6.4f);
    setPlainValue (parameterFor (state, lemaster::ParamID::ratioL), 7.5f);
    setPlainValue (parameterFor (state, lemaster::ParamID::ratioR), 2.2f);
    setPlainValue (parameterFor (state, lemaster::ParamID::attackL), 45.0f);
    setPlainValue (parameterFor (state, lemaster::ParamID::attackR), 1.7f);
    setPlainValue (parameterFor (state, lemaster::ParamID::releaseL), 250.0f);
    setPlainValue (parameterFor (state, lemaster::ParamID::releaseR), 33.0f);
    setPlainValue (parameterFor (state, lemaster::ParamID::makeupL), 6.5f);
    setPlainValue (parameterFor (state, lemaster::ParamID::makeupR), -3.0f);
    setPlainValue (parameterFor (state, lemaster::ParamID::mixL), 33.3f);
    setPlainValue (parameterFor (state, lemaster::ParamID::mixR), 87.5f);
    setPlainValue (parameterFor (state, lemaster::ParamID::outputL), -9.5f);
    setPlainValue (parameterFor (state, lemaster::ParamID::outputR), 2.5f);
    setPlainValue (parameterFor (state, lemaster::ParamID::bypassL), 1.0f);
    setPlainValue (parameterFor (state, lemaster::ParamID::bypassR), 0.0f);
    setPlainValue (parameterFor (state, lemaster::ParamID::stereoLink), 0.0f);

    juce::MemoryBlock savedState;
    processor.getStateInformation (savedState);
    CHECK (savedState.getSize() > 0);

    lemaster::LeMasterAudioProcessor restored;
    restored.setStateInformation (savedState.getData(), static_cast<int> (savedState.getSize()));
    auto& restoredState = restored.getValueTreeState();

    for (int channel = 0; channel < lemaster::numChannels; ++channel)
    {
        for (int controlIndex = 0; controlIndex < lemaster::numControls; ++controlIndex)
        {
            const auto control = static_cast<lemaster::Control> (controlIndex);
            const auto* id = lemaster::parameterIdFor (channel, control);
            const auto original = plainValue (parameterFor (state, id));
            const auto restoredValue = plainValue (parameterFor (restoredState, id));
            const auto tolerance = juce::jmax (0.15f, std::abs (original) * 0.01f);
            CHECK_NEAR (restoredValue, original, tolerance);
        }
    }

    CHECK (restoredState.getRawParameterValue (lemaster::ParamID::bypassL)->load() >= 0.5f);
    CHECK (restoredState.getRawParameterValue (lemaster::ParamID::bypassR)->load() < 0.5f);
    CHECK (restoredState.getRawParameterValue (lemaster::ParamID::stereoLink)->load() < 0.5f);

    // Invalid state payloads are ignored safely.
    restored.setStateInformation (nullptr, 0);
    restored.setStateInformation (savedState.getData(), 12);
    CHECK (restoredState.getRawParameterValue (lemaster::ParamID::bypassL)->load() >= 0.5f);

    // Silence in, silence out.
    restored.prepareToPlay (kSampleRate, 512);
    juce::AudioBuffer<float> silence (2, 512);
    silence.clear();
    juce::MidiBuffer midi;
    restored.processBlock (silence, midi);

    float worst = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < silence.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (silence.getSample (ch, i)));

    CHECK (worst < 1.0e-6f);
}

//==============================================================================
void testExtremeSignalStability()
{
    lemaster::dsp::TubeCompressorEngine engine;
    engine.prepare (kSampleRate, 1024);

    dsp::EngineParams params = makeStereo (makeChannel (-28.0f, 10.0f, 0.1f, 500.0f, 18.0f, 1.0f, 6.0f), false);
    engine.reset();
    engine.setParameters (params);

    juce::AudioBuffer<float> buffer (2, 1024);
    juce::Random random (0x1e4a357);

    float worst = 0.0f;
    bool finite = true;

    for (int block = 0; block < 40; ++block)
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            // +6 dBFS noise bursts: far beyond nominal levels.
            buffer.setSample (0, i, 2.0f * (random.nextFloat() * 2.0f - 1.0f));
            buffer.setSample (1, i, 2.0f * (random.nextFloat() * 2.0f - 1.0f));
        }

        engine.process (buffer);

        for (int ch = 0; ch < 2; ++ch)
        {
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const auto y = buffer.getSample (ch, i);
                finite = finite && std::isfinite (y);
                worst = juce::jmax (worst, std::abs (y));
            }
        }
    }

    CHECK (finite);
    CHECK (worst < 20.0f);
    CHECK (engine.getGainReductionDb (0) > 10.0f);
    CHECK (engine.getGainReductionDb (0) <= 100.0f);
}

//==============================================================================
float regionMeanLuma (const juce::Image& image, juce::Rectangle<int> region, int step = 2)
{
    juce::Image::BitmapData data (image, juce::Image::BitmapData::readOnly);
    double sum = 0.0;
    int count = 0;

    for (int y = region.getY(); y < region.getBottom(); y += step)
    {
        for (int x = region.getX(); x < region.getRight(); x += step)
        {
            if (! juce::isPositiveAndBelow (x, image.getWidth()) || ! juce::isPositiveAndBelow (y, image.getHeight()))
                continue;

            sum += data.getPixelColour (x, y).getBrightness();
            ++count;
        }
    }

    return count > 0 ? static_cast<float> (sum / count) : 0.0f;
}

int regionCount (const juce::Image& image, juce::Rectangle<int> region,
                 const std::function<bool (juce::Colour)>& predicate, int step = 1)
{
    juce::Image::BitmapData data (image, juce::Image::BitmapData::readOnly);
    int count = 0;

    for (int y = region.getY(); y < region.getBottom(); y += step)
    {
        for (int x = region.getX(); x < region.getRight(); x += step)
        {
            if (! juce::isPositiveAndBelow (x, image.getWidth()) || ! juce::isPositiveAndBelow (y, image.getHeight()))
                continue;

            if (predicate (data.getPixelColour (x, y)))
                ++count;
        }
    }

    return count;
}

void testEditorAndRendering()
{
    lemaster::LeMasterAudioProcessor processor;
    processor.prepareToPlay (kSampleRate, 512);

    {
        std::unique_ptr<juce::AudioProcessorEditor> baseEditor (processor.createEditor());
        CHECK (baseEditor != nullptr);

        if (baseEditor == nullptr)
            return;

        auto* editor = dynamic_cast<lemaster::LeMasterAudioProcessorEditor*> (baseEditor.get());
        CHECK (editor != nullptr);

        if (editor == nullptr)
            return;

        // Default size, aspect ratio and constrainer.
        CHECK (editor->getWidth() == lemaster::ui::layout::preferredWidth);
        CHECK (editor->getHeight() == lemaster::ui::layout::preferredHeight);
        CHECK_NEAR (static_cast<double> (editor->getWidth()) / editor->getHeight(),
                    lemaster::ui::layout::aspectRatio, 1.0e-3);
        CHECK (editor->isResizable());

        auto* constrainer = editor->getConstrainer();
        CHECK (constrainer != nullptr);

        if (constrainer != nullptr)
        {
            CHECK_NEAR (constrainer->getFixedAspectRatio(), 1493.0 / 640.0, 1.0e-9);
            CHECK (constrainer->getMinimumWidth() == lemaster::ui::layout::minimumWidth);
            CHECK (constrainer->getMinimumHeight() == lemaster::ui::layout::minimumHeight);
            CHECK (constrainer->getMaximumWidth() == lemaster::ui::layout::maximumWidth);
            CHECK (constrainer->getMaximumHeight() == lemaster::ui::layout::maximumHeight);
        }

        auto& panel = editor->getMainPanel();
        CHECK (panel.getNumKnobs() == 14);
        CHECK (panel.getWidth() == lemaster::ui::layout::designWidth);
        CHECK (panel.getHeight() == lemaster::ui::layout::designHeight);
        CHECK_NEAR (panel.getTransform().mat00, 0.75, 1.0e-3);
        CHECK_NEAR (panel.getTransform().mat11, 0.75, 1.0e-3);

        // Every knob component is fully inside the design canvas.
        int knobChildCount = 0;
        for (int i = 0; i < panel.getNumChildComponents(); ++i)
        {
            if (auto* knob = dynamic_cast<lemaster::ui::KnobComponent*> (panel.getChildComponent (i)))
            {
                ++knobChildCount;
                CHECK (panel.getLocalBounds().contains (knob->getBounds()));
                CHECK (knob->getWidth() == static_cast<int> (lemaster::ui::layout::knobComponentWidth));
                CHECK (knob->getHeight() == static_cast<int> (lemaster::ui::layout::knobComponentHeight));
            }
        }
        CHECK (knobChildCount == 14);

        // A snapshot at the default editor size is fully painted.
        {
            const auto smallShot = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            CHECK (smallShot.isValid());
            CHECK (smallShot.getWidth() == lemaster::ui::layout::preferredWidth);
            CHECK (smallShot.getHeight() == lemaster::ui::layout::preferredHeight);
            CHECK (regionMeanLuma (smallShot, smallShot.getBounds(), 8) > 0.08f);
        }

        // Native design resolution for pixel inspection.
        editor->setSize (lemaster::ui::layout::designWidth, lemaster::ui::layout::designHeight);
        CHECK (editor->getWidth() == 1493 && editor->getHeight() == 640);
        CHECK_NEAR (panel.getTransform().mat00, 1.0, 1.0e-4);

        const auto shot = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        CHECK (shot.isValid());
        CHECK (shot.getWidth() == 1493 && shot.getHeight() == 640);

        if (shot.isValid())
        {
            // The photographic panel fills the window.
            CHECK (regionMeanLuma (shot, { 40, 40, 60, 40 }) > 0.08f);
            CHECK (regionMeanLuma (shot, { 1200, 40, 60, 40 }) > 0.08f);

            // LeMaster wordmark: bright gilded glyphs in the dedicated top band.
            const auto wordmarkRegion = juce::Rectangle<int> (static_cast<int> (lemaster::ui::layout::brandCentreX) - 170, 8, 340, 66);
            const auto wordmarkBright = regionCount (shot, wordmarkRegion, [] (juce::Colour c)
            {
                return c.getBrightness() > 0.55f && c.getRed() > c.getBlue();
            });
            CHECK (wordmarkBright > 900);

            // Subtitle: ivory capitals with gold flanking rules.
            const auto subtitleRegion = juce::Rectangle<int> (static_cast<int> (lemaster::ui::layout::brandCentreX) - 190, 90, 380, 24);
            const auto subtitleBright = regionCount (shot, subtitleRegion, [] (juce::Colour c)
            {
                return c.getBrightness() > 0.5f;
            });
            CHECK (subtitleBright > 180);

            // oncTom lock-up: blue emblem/lettering and white AUDIO caption at the bottom.
            const auto lockupRegion = juce::Rectangle<int> (540, 556, 284, 74);
            const auto bluePixels = regionCount (shot, lockupRegion, [] (juce::Colour c)
            {
                return c.getBlue() > c.getRed() + 40 && c.getBlue() > 110;
            });
            const auto cyanPixels = regionCount (shot, lockupRegion, [] (juce::Colour c)
            {
                return c.getBlue() > 190 && c.getGreen() > 150 && c.getRed() < 140;
            });
            CHECK (bluePixels > 1500);
            CHECK (cyanPixels > 800);

            // Both meters show warm, illuminated cards once the face is drawn.
            const auto leftMeter = regionMeanLuma (shot, { 575, 180, 115, 70 }, 1);
            const auto rightMeter = regionMeanLuma (shot, { 800, 180, 115, 70 }, 1);
            CHECK (leftMeter > 0.40f);
            CHECK (rightMeter > 0.40f);

            const auto warmPixels = regionCount (shot, { 575, 180, 115, 70 }, [] (juce::Colour c)
            {
                return c.getRed() > c.getBlue() + 30 && c.getRed() > 140;
            }, 2);
            CHECK (warmPixels > 800);

            // A knob centre is now dark machined metal with a bright pointer.
            const auto knobBright = regionCount (shot, { 130, 125, 74, 70 }, [] (juce::Colour c)
            {
                return c.getBrightness() > 0.72f;
            });
            CHECK (knobBright > 20);
        }

        // Meter ballistics respond to new readings and are clamped to the scale.
        {
            auto& grMeter = panel.getGainReductionMeter();
            auto& outMeter = panel.getOutputLevelMeter();

            for (int i = 0; i < 30; ++i)
                grMeter.updateDisplay (4.0f, 2.5f, 1.0f / 30.0f);

            CHECK (grMeter.getDisplayedValue (0) > 3.8f);
            CHECK (grMeter.getDisplayedValue (0) < 4.05f);
            CHECK (grMeter.getDisplayedValue (1) > 2.35f);
            CHECK (grMeter.getDisplayedValue (1) < 2.6f);

            // Slow release over 1.5 seconds.
            for (int i = 0; i < 45; ++i)
                grMeter.updateDisplay (0.0f, 0.0f, 1.0f / 30.0f);

            CHECK (grMeter.getDisplayedValue (0) < 0.25f);
            CHECK (grMeter.getDisplayedValue (0) > 0.0f);

            for (int i = 0; i < 30; ++i)
                outMeter.updateDisplay (-6.0f, -12.0f, 1.0f / 30.0f);

            CHECK_NEAR (outMeter.getDisplayedValue (0), -6.0f, 0.25f);
            CHECK_NEAR (outMeter.getDisplayedValue (1), -12.0f, 0.25f);

            // Out-of-range readings clamp to the printed scale ends.
            for (int i = 0; i < 80; ++i)
            {
                grMeter.updateDisplay (999.0f, -999.0f, 0.05f);
                outMeter.updateDisplay (-999.0f, 999.0f, 0.05f);
            }

            CHECK_NEAR (grMeter.getDisplayedValue (0), 10.0f, 0.05f);
            CHECK_NEAR (grMeter.getDisplayedValue (1), 0.0f, 0.05f);
            CHECK_NEAR (outMeter.getDisplayedValue (0), -30.0f, 0.05f);
            CHECK_NEAR (outMeter.getDisplayedValue (1), 6.0f, 0.05f);

            const auto deflected = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            CHECK (deflected.isValid());
            CHECK (regionMeanLuma (deflected, { 575, 180, 115, 70 }, 2) > 0.35f);
        }

        // Indicator lamps track the bypass and link parameters on the timer.
        {
            auto& state = processor.getValueTreeState();

            setPlainValue (parameterFor (state, lemaster::ParamID::bypassL), 1.0f);
            setPlainValue (parameterFor (state, lemaster::ParamID::stereoLink), 0.0f);

            if (auto* mm = juce::MessageManager::getInstanceWithoutCreating())
                mm->runDispatchLoopUntil (180);

            CHECK (panel.getBypassLed (0).isLit());
            CHECK (! panel.getBypassLed (1).isLit());
            CHECK (! panel.getStereoLinkLed().isLit());

            setPlainValue (parameterFor (state, lemaster::ParamID::bypassL), 0.0f);
            setPlainValue (parameterFor (state, lemaster::ParamID::stereoLink), 1.0f);

            if (auto* mm = juce::MessageManager::getInstanceWithoutCreating())
                mm->runDispatchLoopUntil (180);

            CHECK (! panel.getBypassLed (0).isLit());
            CHECK (panel.getStereoLinkLed().isLit());
        }

        // Extreme resize corners still render a complete image.
        editor->setSize (lemaster::ui::layout::maximumWidth, lemaster::ui::layout::maximumHeight);
        CHECK (editor->getWidth() == 2240 && editor->getHeight() == 960);
        CHECK_NEAR (panel.getTransform().mat00, 1.5, 1.0e-3);
        {
            const auto largeShot = editor->createComponentSnapshot (editor->getLocalBounds(), true, 0.5f);
            CHECK (largeShot.isValid());
            CHECK (largeShot.getWidth() == 1120 && largeShot.getHeight() == 480);
            CHECK (regionMeanLuma (largeShot, largeShot.getBounds(), 8) > 0.08f);
        }

        editor->setSize (lemaster::ui::layout::minimumWidth, lemaster::ui::layout::minimumHeight);
        CHECK (editor->getWidth() == 896 && editor->getHeight() == 384);
        CHECK_NEAR (panel.getTransform().mat00, 0.6, 1.0e-3);
        {
            const auto tinyShot = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            CHECK (tinyShot.isValid());
            CHECK (tinyShot.getWidth() == 896 && tinyShot.getHeight() == 384);
            CHECK (regionMeanLuma (tinyShot, tinyShot.getBounds(), 8) > 0.08f);
        }

        baseEditor.reset();
    }

    // The processor must survive the editor being destroyed.
    processor.prepareToPlay (kSampleRate, 512);
    juce::AudioBuffer<float> buffer (2, 256);
    buffer.clear();
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    CHECK (std::isfinite (buffer.getSample (0, 0)));
}

//==============================================================================
using TestFunction = void (*)();

struct TestCase
{
    const char* name;
    TestFunction function;
};

} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    const TestCase tests[] = {
        { "Metadata, bus layout and UI placement", testMetadataAndLayout },
        { "Parameters, ranges, defaults and formatting", testParameters },
        { "Soft-knee static curve", testStaticCurve },
        { "Engine compression, metering and makeup gain", testEngineCompressionAndMakeup },
        { "Attack and release timing", testAttackReleaseTiming },
        { "Per-channel true bypass", testBypassBehaviour },
        { "Stereo link and bypass interaction", testStereoLinkBehaviour },
        { "Parallel mix and output trim", testMixAndOutputTrim },
        { "Processor audio flow and state round-trip", testProcessorFlowAndState },
        { "Extreme-signal stability", testExtremeSignalStability },
        { "Editor layout, rendering, meters and indicators", testEditorAndRendering }
    };

    int failedTests = 0;
    int executedTests = 0;

    for (const auto& test : tests)
    {
        currentTestFailures = 0;
        std::cout << "[ RUN      ] " << test.name << std::endl;

        try
        {
            test.function();
        }
        catch (const std::exception& e)
        {
            reportFailure ("unexpected exception", __FILE__, __LINE__, e.what());
        }
        catch (...)
        {
            reportFailure ("unexpected unknown exception", __FILE__, __LINE__);
        }

        ++executedTests;

        if (currentTestFailures == 0)
        {
            std::cout << "[       OK ] " << test.name << std::endl;
        }
        else
        {
            ++failedTests;
            std::cout << "[  FAILED  ] " << test.name << " (" << currentTestFailures << " checks)" << std::endl;
        }
    }

    std::cout << "\n" << (executedTests - failedTests) << " / " << executedTests << " test groups passed." << std::endl;

    if (failedTests != 0)
    {
        std::cout << failedTests << " test group(s) FAILED." << std::endl;
        return 1;
    }

    std::cout << "All LeMaster tests passed." << std::endl;
    return 0;
}
