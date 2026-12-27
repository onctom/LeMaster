#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace lemaster::dsp
{
//==============================================================================
/** Complete set of front-panel controls for one channel. */
struct ChannelParams
{
    float thresholdDb = -12.0f;
    float ratio       =   3.0f;
    float attackMs    =  10.0f;
    float releaseMs   = 100.0f;
    float makeupDb    =   0.0f;
    float mix         =   1.0f; // 0..1
    float outputDb    =   0.0f;
    bool  bypass      = false;
};

struct EngineParams
{
    std::array<ChannelParams, 2> channels {};
    bool stereoLink = true;
};

//==============================================================================
/**
    Feed-forward stereo compressor with a soft knee, program-friendly peak
    detector, parallel mix, and a 4x oversampled asymmetric tube output stage.

    Signal flow per channel:
        input -> detector + soft-knee gain computer -> gain smoothing
              -> gain reduction + makeup -> dry/wet mix
              -> 4x oversampled tube saturation -> DC blocker
              -> output trim -> click-free bypass crossfade.

    In stereo-link mode the larger of the two channels' gain-reduction requests
    is applied to both active channels while each channel keeps its own timing
    controls. In unlinked mode the channels are fully independent.
*/
class TubeCompressorEngine
{
public:
    static constexpr int numChannels = 2;
    static constexpr double softKneeDb = 6.0;
    static constexpr int defaultOversamplingLog2 = 2; // 4x

    TubeCompressorEngine();

    /** Allocates and resets all processing stages. Not real-time safe. */
    void prepare (double newSampleRate, int maximumBlockSize,
                  int oversamplingLog2 = defaultOversamplingLog2);

    /** Clears filter and detector state. Parameter values are retained. */
    void reset() noexcept;

    /** Updates parameter targets. Call once per audio block before process(). */
    void setParameters (const EngineParams& newParams) noexcept;

    /** Processes a stereo buffer in place. Additional channels are untouched. */
    void process (juce::AudioBuffer<float>& buffer) noexcept;

    /** Constant latency added by the oversampling stage, in samples. */
    int getLatencySamples() const noexcept { return latencySamples; }

    /** Peak gain reduction applied during the last processed block, in dB (>= 0). */
    float getGainReductionDb (int channel) const noexcept;

    /** Peak output level during the last processed block, in dBFS. */
    float getOutputLevelDb (int channel) const noexcept;

    double getSampleRate() const noexcept { return sampleRate; }
    int getOversamplingFactor() const noexcept { return oversamplingFactor; }
    bool isPrepared() const noexcept { return prepared; }

    //==========================================================================
    /** Static soft-knee curve shared by the engine and the tests.

        @param levelDb      detected input level in dBFS
        @param thresholdDb  threshold in dBFS
        @param ratio        compression ratio (>= 1)
        @param kneeDb       total knee width in dB (0 = hard knee)

        @returns gain reduction in dB (always >= 0)
    */
    static float staticCurveGainReductionDb (float levelDb, float thresholdDb,
                                             float ratio, float kneeDb = softKneeDb) noexcept;

    //==========================================================================
    /** Per-channel oversampled tube stage: asymmetric soft saturation + DC blocker. */
    class TubeStage
    {
    public:
        void prepare (double oversampledSampleRate) noexcept;
        void reset() noexcept;

        float processSample (float x) noexcept
        {
            const auto shaped = (std::tanh (drive * x + bias) - biasTanh) * inverseNorm;
            const auto blended = x + blend * (shaped - x);

            // First-order DC blocker removes the bias offset created by asymmetry.
            const auto y = blended - lastInput + dcPole * lastOutput;
            lastInput = blended;
            lastOutput = y;
            return y;
        }

    private:
        static constexpr float drive = 1.10f;
        static constexpr float bias  = 0.13f;
        static constexpr float blend = 0.60f;

        float biasTanh    = 0.0f;
        float inverseNorm = 1.0f;
        float dcPole      = 0.999f;
        float lastInput   = 0.0f;
        float lastOutput  = 0.0f;
    };

private:
    void processChunk (float* left, float* right, int numSamples,
                       float& peakLeft, float& peakRight,
                       float& maxGrLeft, float& maxGrRight) noexcept;
    void updateTimingCoefficients() noexcept;
    void snapSmoothersToTargets() noexcept;

    double sampleRate = 48000.0;
    int maxBlockSize = 0;
    int latencySamples = 0;
    int oversamplingFactor = 4;
    bool prepared = false;
    bool needsSnap = true;

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, numChannels> oversamplers;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, numChannels> dryOversamplers;
    std::array<TubeStage, numChannels> tubeStages;

    juce::AudioBuffer<float> stageBuffer;
    juce::AudioBuffer<float> dryStageBuffer;
    std::array<std::vector<float>, numChannels> outGainScratch;
    std::array<std::vector<float>, numChannels> activeScratch;

    EngineParams currentParams;
    bool bypassed[numChannels] { false, false };
    bool stereoLink = true;
    float thresholdDb[numChannels] { -12.0f, -12.0f };
    float ratio[numChannels] { 3.0f, 3.0f };
    float attackCoeff[numChannels] { 0.01f, 0.01f };
    float releaseCoeff[numChannels] { 0.001f, 0.001f };
    float thresholdGain[numChannels] { 1.0f, 1.0f };
    float envReleaseCoeff = 0.99f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> makeupGain[numChannels];
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixAmount[numChannels];
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGain[numChannels];
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> activeAmount[numChannels];

    // Audio-rate detector state.
    float envelope[numChannels] { 0.0f, 0.0f };
    float smoothedGrDb[numChannels] { 0.0f, 0.0f };

    std::array<std::atomic<float>, numChannels> meterGrDb {};
    std::array<std::atomic<float>, numChannels> meterOutputDb {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TubeCompressorEngine)
};
} // namespace lemaster::dsp
