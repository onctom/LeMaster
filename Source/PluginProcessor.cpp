#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace lemaster
{
LeMasterAudioProcessor::LeMasterAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LeMasterState", createParameterLayout())
{
    cacheRawParameterPointers();
}

LeMasterAudioProcessor::~LeMasterAudioProcessor() = default;

void LeMasterAudioProcessor::cacheRawParameterPointers()
{
    for (int channel = 0; channel < numChannels; ++channel)
    {
        for (int control = 0; control < numControls; ++control)
        {
            auto* value = apvts.getRawParameterValue (parameterIdFor (channel, static_cast<Control> (control)));
            jassert (value != nullptr);
            raw.continuous[static_cast<size_t> (channel)][static_cast<size_t> (control)] = value;
        }

        auto* bypassValue = apvts.getRawParameterValue (bypassIdFor (channel));
        jassert (bypassValue != nullptr);
        raw.bypass[static_cast<size_t> (channel)] = bypassValue;
    }

    raw.stereoLink = apvts.getRawParameterValue (ParamID::stereoLink);
    jassert (raw.stereoLink != nullptr);
}

dsp::EngineParams LeMasterAudioProcessor::readEngineParams() const noexcept
{
    dsp::EngineParams params;
    params.stereoLink = raw.stereoLink != nullptr && raw.stereoLink->load (std::memory_order_relaxed) >= 0.5f;

    for (int channel = 0; channel < numChannels; ++channel)
    {
        const auto ch = static_cast<size_t> (channel);
        auto& target = params.channels[ch];

        const auto value = [this, ch] (Control control)
        {
            return raw.continuous[ch][static_cast<size_t> (control)]->load (std::memory_order_relaxed);
        };

        target.thresholdDb = value (Control::threshold);
        target.ratio       = value (Control::ratio);
        target.attackMs    = value (Control::attack);
        target.releaseMs   = value (Control::release);
        target.makeupDb    = value (Control::makeup);
        target.mix         = value (Control::mix) / 100.0f;
        target.outputDb    = value (Control::output);
        target.bypass      = raw.bypass[ch]->load (std::memory_order_relaxed) >= 0.5f;
    }

    return params;
}

//==============================================================================
void LeMasterAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.getLatencySamples());
    engine.setParameters (readEngineParams());
}

void LeMasterAudioProcessor::releaseResources()
{
}

bool LeMasterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();

    return input == juce::AudioChannelSet::stereo()
        && output == juce::AudioChannelSet::stereo();
}

void LeMasterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const auto totalInputChannels = getTotalNumInputChannels();
    const auto totalOutputChannels = getTotalNumOutputChannels();

    for (int channel = totalInputChannels; channel < totalOutputChannels; ++channel)
        buffer.clear (channel, 0, buffer.getNumSamples());

    if (buffer.getNumChannels() < dsp::TubeCompressorEngine::numChannels)
        return;

    engine.setParameters (readEngineParams());
    engine.process (buffer);
}

//==============================================================================
juce::AudioProcessorEditor* LeMasterAudioProcessor::createEditor()
{
    return new LeMasterAudioProcessorEditor (*this);
}

bool LeMasterAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String LeMasterAudioProcessor::getName() const
{
    return productName;
}

bool LeMasterAudioProcessor::acceptsMidi() const
{
    return false;
}

bool LeMasterAudioProcessor::producesMidi() const
{
    return false;
}

bool LeMasterAudioProcessor::isMidiEffect() const
{
    return false;
}

double LeMasterAudioProcessor::getTailLengthSeconds() const
{
    return 0.05;
}

int LeMasterAudioProcessor::getNumPrograms()
{
    return 1;
}

int LeMasterAudioProcessor::getCurrentProgram()
{
    return 0;
}

void LeMasterAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String LeMasterAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return "Default";
}

void LeMasterAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

//==============================================================================
void LeMasterAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (const auto state = apvts.copyState(); state.isValid())
    {
        if (const auto xml = state.createXml())
            copyXmlToBinary (*xml, destData);
    }
}

void LeMasterAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    if (const auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
    }
}
} // namespace lemaster

//==============================================================================
/** Entry point used by the JUCE plug-in wrappers and the Standalone application. */
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new lemaster::LeMasterAudioProcessor();
}
