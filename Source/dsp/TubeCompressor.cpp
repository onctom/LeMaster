#include "dsp/TubeCompressor.h"

#include <algorithm>
#include <cmath>

namespace lemaster::dsp
{
namespace
{
constexpr float minimumMeterDb = -120.0f;
constexpr float minimumDetectedGain = 1.0e-6f;

inline float smoothingCoefficient (float timeMs, double sampleRateToUse) noexcept
{
    const auto timeSeconds = juce::jmax (0.00001, static_cast<double> (timeMs) * 0.001);
    return static_cast<float> (1.0 - std::exp (-1.0 / (timeSeconds * sampleRateToUse)));
}

inline float clampMeterDb (float db) noexcept
{
    return std::isfinite (db) ? juce::jmax (minimumMeterDb, db) : minimumMeterDb;
}
} // namespace

//==============================================================================
void TubeCompressorEngine::TubeStage::prepare (double oversampledSampleRate) noexcept
{
    biasTanh = std::tanh (bias);
    const auto sechSquared = 1.0f - biasTanh * biasTanh;
    inverseNorm = 1.0f / (drive * sechSquared);

    // 10 Hz first-order high-pass keeps the low end intact while removing DC.
    dcPole = static_cast<float> (std::exp (-2.0 * juce::MathConstants<double>::pi * 10.0
                                           / juce::jmax (8000.0, oversampledSampleRate)));
    reset();
}

void TubeCompressorEngine::TubeStage::reset() noexcept
{
    lastInput = 0.0f;
    lastOutput = 0.0f;
}

//==============================================================================
TubeCompressorEngine::TubeCompressorEngine()
{
    for (auto& meter : meterGrDb)
        meter.store (0.0f, std::memory_order_relaxed);

    for (auto& meter : meterOutputDb)
        meter.store (minimumMeterDb, std::memory_order_relaxed);

    currentParams.channels[0].thresholdDb = -12.0f;
    currentParams.channels[1].thresholdDb = -12.0f;
}

void TubeCompressorEngine::prepare (double newSampleRate, int maximumBlockSize, int oversamplingLog2)
{
    jassert (newSampleRate > 0.0);
    jassert (maximumBlockSize > 0);

    sampleRate = juce::jmax (8000.0, newSampleRate);
    maxBlockSize = juce::jmax (1, maximumBlockSize);
    oversamplingFactor = 1 << juce::jlimit (0, 3, oversamplingLog2);

    oversamplers[0] = std::make_unique<juce::dsp::Oversampling<float>> (
        1, static_cast<size_t> (juce::jlimit (0, 3, oversamplingLog2)),
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversamplers[1] = std::make_unique<juce::dsp::Oversampling<float>> (
        1, static_cast<size_t> (juce::jlimit (0, 3, oversamplingLog2)),
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);

    for (int channel = 0; channel < numChannels; ++channel)
    {
        // A second, identical oversampler carries the untouched input so that the
        // bypass crossfade is always aligned in time and in phase with the wet path.
        dryOversamplers[static_cast<size_t> (channel)] = std::make_unique<juce::dsp::Oversampling<float>> (
            1, static_cast<size_t> (juce::jlimit (0, 3, oversamplingLog2)),
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    }

    for (auto& oversampler : oversamplers)
        oversampler->initProcessing (static_cast<size_t> (maxBlockSize));

    for (auto& oversampler : dryOversamplers)
        oversampler->initProcessing (static_cast<size_t> (maxBlockSize));

    latencySamples = juce::roundToInt (oversamplers[0]->getLatencyInSamples());

    for (auto& tube : tubeStages)
        tube.prepare (sampleRate * static_cast<double> (oversamplingFactor));

    stageBuffer.setSize (numChannels, maxBlockSize, false, false, true);
    dryStageBuffer.setSize (numChannels, maxBlockSize, false, false, true);

    for (int channel = 0; channel < numChannels; ++channel)
    {
        outGainScratch[static_cast<size_t> (channel)].assign (static_cast<size_t> (maxBlockSize), 1.0f);
        activeScratch[static_cast<size_t> (channel)].assign (static_cast<size_t> (maxBlockSize), 1.0f);
    }

    envReleaseCoeff = static_cast<float> (
        std::exp (-1.0 / (0.0015 * sampleRate))); // 1.5 ms peak hold

    for (int channel = 0; channel < numChannels; ++channel)
    {
        const auto rampSamples = juce::jmax (1, static_cast<int> (sampleRate * 0.015));
        makeupGain[channel].reset (rampSamples);
        mixAmount[channel].reset (rampSamples);
        outputGain[channel].reset (rampSamples);
        activeAmount[channel].reset (rampSamples);
    }

    prepared = true;
    needsSnap = true;
    reset();
}

void TubeCompressorEngine::reset() noexcept
{
    if (oversamplers[0] != nullptr)
        oversamplers[0]->reset();

    if (oversamplers[1] != nullptr)
        oversamplers[1]->reset();

    for (auto& oversampler : dryOversamplers)
        if (oversampler != nullptr)
            oversampler->reset();

    for (auto& tube : tubeStages)
        tube.reset();

    for (int channel = 0; channel < numChannels; ++channel)
    {
        envelope[channel] = 0.0f;
        smoothedGrDb[channel] = 0.0f;
        meterGrDb[static_cast<size_t> (channel)].store (0.0f, std::memory_order_relaxed);
        meterOutputDb[static_cast<size_t> (channel)].store (minimumMeterDb, std::memory_order_relaxed);
    }

    if (prepared)
        snapSmoothersToTargets();
}

void TubeCompressorEngine::updateTimingCoefficients() noexcept
{
    for (int channel = 0; channel < numChannels; ++channel)
    {
        attackCoeff[channel] = smoothingCoefficient (currentParams.channels[static_cast<size_t> (channel)].attackMs, sampleRate);
        releaseCoeff[channel] = smoothingCoefficient (currentParams.channels[static_cast<size_t> (channel)].releaseMs, sampleRate);
    }
}

void TubeCompressorEngine::snapSmoothersToTargets() noexcept
{
    for (int channel = 0; channel < numChannels; ++channel)
    {
        makeupGain[channel].setCurrentAndTargetValue (makeupGain[channel].getTargetValue());
        mixAmount[channel].setCurrentAndTargetValue (mixAmount[channel].getTargetValue());
        outputGain[channel].setCurrentAndTargetValue (outputGain[channel].getTargetValue());
        activeAmount[channel].setCurrentAndTargetValue (activeAmount[channel].getTargetValue());
    }
}

void TubeCompressorEngine::setParameters (const EngineParams& newParams) noexcept
{
    currentParams = newParams;

    for (int channel = 0; channel < numChannels; ++channel)
    {
        const auto& source = newParams.channels[static_cast<size_t> (channel)];

        bypassed[channel]  = source.bypass;
        stereoLink         = newParams.stereoLink;
        thresholdDb[channel] = source.thresholdDb;
        ratio[channel]       = juce::jmax (1.0f, source.ratio);

        makeupGain[channel].setTargetValue (juce::Decibels::decibelsToGain (source.makeupDb, minimumMeterDb));
        mixAmount[channel].setTargetValue (juce::jlimit (0.0f, 1.0f, source.mix));
        outputGain[channel].setTargetValue (juce::Decibels::decibelsToGain (source.outputDb, minimumMeterDb));
        activeAmount[channel].setTargetValue (source.bypass ? 0.0f : 1.0f);
    }

    updateTimingCoefficients();

    if (needsSnap && prepared)
    {
        snapSmoothersToTargets();
        needsSnap = false;
    }
}

float TubeCompressorEngine::staticCurveGainReductionDb (float levelDb, float thresholdDb,
                                                        float ratio, float kneeDb) noexcept
{
    const auto safeRatio = juce::jmax (1.0f, ratio);
    const auto slope = 1.0f - 1.0f / safeRatio;
    const auto over = levelDb - thresholdDb;
    const auto width = juce::jmax (0.0f, kneeDb);

    if (slope <= 0.0f || ! std::isfinite (over))
        return 0.0f;

    if (width <= 0.0001f)
        return over > 0.0f ? slope * over : 0.0f;

    if (over <= -0.5f * width)
        return 0.0f;

    if (over < 0.5f * width)
    {
        const auto x = over + 0.5f * width;
        return slope * x * x / (2.0f * width);
    }

    return slope * over;
}

float TubeCompressorEngine::getGainReductionDb (int channel) const noexcept
{
    if (! juce::isPositiveAndBelow (channel, numChannels))
        return 0.0f;

    return meterGrDb[static_cast<size_t> (channel)].load (std::memory_order_relaxed);
}

float TubeCompressorEngine::getOutputLevelDb (int channel) const noexcept
{
    if (! juce::isPositiveAndBelow (channel, numChannels))
        return minimumMeterDb;

    return meterOutputDb[static_cast<size_t> (channel)].load (std::memory_order_relaxed);
}

//==============================================================================
void TubeCompressorEngine::processChunk (float* left, float* right, int numSamples,
                                         float& peakLeft, float& peakRight,
                                         float& maxGrLeft, float& maxGrRight) noexcept
{
    auto* stageLeft  = stageBuffer.getWritePointer (0);
    auto* stageRight = stageBuffer.getWritePointer (1);
    auto* dryLeft    = dryStageBuffer.getWritePointer (0);
    auto* dryRight   = dryStageBuffer.getWritePointer (1);

    const auto linked = stereoLink;
    const auto leftOff  = bypassed[0];
    const auto rightOff = bypassed[1];

    for (int i = 0; i < numSamples; ++i)
    {
        const float input[numChannels] { left[i], right[i] };
        float effectiveGr[numChannels] { 0.0f, 0.0f };

        // 1. Detect, compute the soft-knee request and smooth each channel's GR.
        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto magnitude = std::abs (input[channel]);

            if (magnitude > envelope[channel])
                envelope[channel] = magnitude;
            else
                envelope[channel] *= envReleaseCoeff;

            const auto levelDb = juce::Decibels::gainToDecibels (juce::jmax (envelope[channel], minimumDetectedGain),
                                                                 minimumMeterDb);
            const auto targetGrDb = bypassed[channel]
                ? 0.0f
                : staticCurveGainReductionDb (levelDb, thresholdDb[channel], ratio[channel], static_cast<float> (softKneeDb));

            auto& currentGr = smoothedGrDb[channel];
            const auto coeff = targetGrDb > currentGr ? attackCoeff[channel] : releaseCoeff[channel];
            currentGr += coeff * (targetGrDb - currentGr);

            if (currentGr < 0.0001f)
                currentGr = 0.0f;
        }

        // 2. Stereo link: the strongest reduction request wins.
        if (linked && ! leftOff && ! rightOff)
        {
            const auto shared = juce::jmax (smoothedGrDb[0], smoothedGrDb[1]);
            effectiveGr[0] = shared;
            effectiveGr[1] = shared;
        }
        else
        {
            effectiveGr[0] = leftOff  ? 0.0f : smoothedGrDb[0];
            effectiveGr[1] = rightOff ? 0.0f : smoothedGrDb[1];
        }

        // 3. Gain reduction, makeup and parallel mix at the base sample rate.
        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto makeup = makeupGain[channel].getNextValue();
            const auto mix    = mixAmount[channel].getNextValue();
            const auto wet    = input[channel] * makeup * juce::Decibels::decibelsToGain (-effectiveGr[channel], minimumMeterDb);
            const auto blended = input[channel] + mix * (wet - input[channel]);
            const auto outGain = outputGain[channel].getNextValue();
            const auto active  = activeAmount[channel].getNextValue();

            if (channel == 0)
            {
                stageLeft[i] = blended;
                dryLeft[i] = input[0];
                maxGrLeft = juce::jmax (maxGrLeft, effectiveGr[0]);
            }
            else
            {
                stageRight[i] = blended;
                dryRight[i] = input[1];
                maxGrRight = juce::jmax (maxGrRight, effectiveGr[1]);
            }

            outGainScratch[static_cast<size_t> (channel)][static_cast<size_t> (i)] = outGain;
            activeScratch[static_cast<size_t> (channel)][static_cast<size_t> (i)] = active;
        }
    }

    // 4. Oversampled tube coloration, output trim and bypass crossfade, per channel.
    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto inputBlock = juce::dsp::AudioBlock<float> (stageBuffer)
                              .getSingleChannelBlock (static_cast<size_t> (channel))
                              .getSubBlock (0, static_cast<size_t> (numSamples));

        auto inputDryBlock = juce::dsp::AudioBlock<float> (dryStageBuffer)
                                 .getSingleChannelBlock (static_cast<size_t> (channel))
                                 .getSubBlock (0, static_cast<size_t> (numSamples));

        auto upBlock = oversamplers[static_cast<size_t> (channel)]->processSamplesUp (inputBlock);
        auto upDryBlock = dryOversamplers[static_cast<size_t> (channel)]->processSamplesUp (inputDryBlock);
        const auto numOversampled = upBlock.getNumSamples();
        auto* up = upBlock.getChannelPointer (0);
        auto* dry = upDryBlock.getChannelPointer (0);

        auto& tube = tubeStages[static_cast<size_t> (channel)];
        const auto* gains  = outGainScratch[static_cast<size_t> (channel)].data();
        const auto* actives = activeScratch[static_cast<size_t> (channel)].data();
        const auto factor = static_cast<size_t> (oversamplingFactor);

        for (size_t sample = 0; sample < numOversampled; ++sample)
        {
            const auto baseIndex = sample / factor;
            const auto clean = dry[sample];
            const auto coloured = tube.processSample (up[sample]) * gains[baseIndex];
            up[sample] = clean + actives[baseIndex] * (coloured - clean);
        }

        float* output = channel == 0 ? left : right;
        float* outputChannels[] { output };
        juce::dsp::AudioBlock<float> outputBlock (outputChannels, 1, static_cast<size_t> (numSamples));
        oversamplers[static_cast<size_t> (channel)]->processSamplesDown (outputBlock);

        auto peak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
            peak = juce::jmax (peak, std::abs (output[i]));

        if (channel == 0)
            peakLeft = juce::jmax (peakLeft, peak);
        else
            peakRight = juce::jmax (peakRight, peak);
    }
}

void TubeCompressorEngine::process (juce::AudioBuffer<float>& buffer) noexcept
{
    if (! prepared || buffer.getNumSamples() <= 0 || buffer.getNumChannels() < numChannels)
        return;

    juce::ScopedNoDenormals noDenormals;

    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    float peakLeft = 0.0f;
    float peakRight = 0.0f;
    float maxGrLeft = 0.0f;
    float maxGrRight = 0.0f;

    const auto totalSamples = buffer.getNumSamples();

    for (int offset = 0; offset < totalSamples; offset += maxBlockSize)
    {
        const auto count = juce::jmin (maxBlockSize, totalSamples - offset);
        processChunk (left + offset, right + offset, count,
                      peakLeft, peakRight, maxGrLeft, maxGrRight);
    }

    meterGrDb[0].store (juce::jmax (0.0f, maxGrLeft), std::memory_order_relaxed);
    meterGrDb[1].store (juce::jmax (0.0f, maxGrRight), std::memory_order_relaxed);
    meterOutputDb[0].store (clampMeterDb (juce::Decibels::gainToDecibels (peakLeft, minimumMeterDb)), std::memory_order_relaxed);
    meterOutputDb[1].store (clampMeterDb (juce::Decibels::gainToDecibels (peakRight, minimumMeterDb)), std::memory_order_relaxed);
}
} // namespace lemaster::dsp
