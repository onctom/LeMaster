#pragma once

#include "Parameters.h"
#include "Version.h"
#include "dsp/TubeCompressor.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

namespace lemaster
{
//==============================================================================
class LeMasterAudioProcessor final : public juce::AudioProcessor
{
public:
    LeMasterAudioProcessor();
    ~LeMasterAudioProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>& buffer,
                       juce::MidiBuffer& midiMessages) override;

    using juce::AudioProcessor::processBlock;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==========================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return apvts; }
    const juce::AudioProcessorValueTreeState& getValueTreeState() const noexcept { return apvts; }

    dsp::TubeCompressorEngine& getEngine() noexcept { return engine; }
    const dsp::TubeCompressorEngine& getEngine() const noexcept { return engine; }

private:
    struct RawPointers
    {
        std::array<std::array<std::atomic<float>*, numControls>, numChannels> continuous {};
        std::array<std::atomic<float>*, numChannels> bypass {};
        std::atomic<float>* stereoLink = nullptr;
    };

    void cacheRawParameterPointers();
    dsp::EngineParams readEngineParams() const noexcept;

    juce::AudioProcessorValueTreeState apvts;
    dsp::TubeCompressorEngine engine;
    RawPointers raw;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LeMasterAudioProcessor)
};
} // namespace lemaster
