#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Version.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <cmath>
#include <iostream>

//==============================================================================
/** Renders the complete LeMaster editor to a PNG without opening a window.

    Usage:
        LeMasterPreview [output.png] [scale] [--silence] [--bypass-left]
                        [--bypass-right] [--unlinked]

    By default a -9 dBFS, 1 kHz tone is run through the plug-in for two seconds
    so that both meters show realistic needle positions. Results:
        LeMasterPreview Docs/screenshot.png
        LeMasterPreview Docs/screenshot-bypass.png 1.5 --bypass-left --unlinked
*/
int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    auto outputPath = juce::String ("lemaster-preview.png");
    auto scale = 1.0f;
    auto runDemoTone = true;
    auto bypassLeft = false;
    auto bypassRight = false;
    auto unlinked = false;
    auto hoverName = juce::String();
    auto positionalCount = 0;

    for (int i = 1; i < argc; ++i)
    {
        const juce::String argument (argv[i]);

        if (argument == "--silence")
            runDemoTone = false;
        else if (argument == "--bypass-left")
            bypassLeft = true;
        else if (argument == "--bypass-right")
            bypassRight = true;
        else if (argument == "--unlinked")
            unlinked = true;
        else if (argument == "--hover" && i + 1 < argc)
            hoverName = juce::String (argv[++i]);
        else if (argument.startsWith ("--hover="))
            hoverName = argument.fromFirstOccurrenceOf ("=", false, false);
        else if (positionalCount == 0)
        {
            outputPath = argument;
            ++positionalCount;
        }
        else if (positionalCount == 1)
        {
            scale = argument.getFloatValue();
            ++positionalCount;
        }
    }

    const auto workingDirectory = juce::File::getCurrentWorkingDirectory();
    const auto output = workingDirectory.getChildFile (outputPath);
    scale = juce::jlimit (0.5f, 2.0f, scale);

    lemaster::LeMasterAudioProcessor processor;
    processor.prepareToPlay (48000.0, 512);

    auto& state = processor.getValueTreeState();

    auto setParameter = [&state] (const char* id, float plainValue)
    {
        if (auto* parameter = state.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (plainValue));
    };

    // A musical starting point that exercises the meters in the documentation shot.
    setParameter (lemaster::ParamID::thresholdL, -16.0f);
    setParameter (lemaster::ParamID::thresholdR, -16.0f);
    setParameter (lemaster::ParamID::ratioL, 4.0f);
    setParameter (lemaster::ParamID::ratioR, 4.0f);
    setParameter (lemaster::ParamID::attackL, 15.0f);
    setParameter (lemaster::ParamID::attackR, 15.0f);
    setParameter (lemaster::ParamID::releaseL, 150.0f);
    setParameter (lemaster::ParamID::releaseR, 150.0f);
    setParameter (lemaster::ParamID::makeupL, 3.0f);
    setParameter (lemaster::ParamID::makeupR, 3.0f);
    setParameter (lemaster::ParamID::bypassL, bypassLeft ? 1.0f : 0.0f);
    setParameter (lemaster::ParamID::bypassR, bypassRight ? 1.0f : 0.0f);
    setParameter (lemaster::ParamID::stereoLink, unlinked ? 0.0f : 1.0f);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    if (editor == nullptr)
    {
        std::cerr << "Could not create the editor\n";
        return 1;
    }

    // Render the artwork at its native design resolution.
    editor->setSize (lemaster::ui::layout::designWidth, lemaster::ui::layout::designHeight);

    // Optionally force the readout pill of one knob (for documentation shots).
    if (hoverName.isNotEmpty())
    {
        if (auto* fullEditor = dynamic_cast<lemaster::LeMasterAudioProcessorEditor*> (editor.get()))
        {
            auto& panel = fullEditor->getMainPanel();

            for (int i = 0; i < panel.getNumChildComponents(); ++i)
                if (auto* knob = dynamic_cast<lemaster::ui::KnobComponent*> (panel.getChildComponent (i)))
                    knob->setReadoutForced (knob->getName().equalsIgnoreCase (hoverName)
                                            || knob->getTitle().equalsIgnoreCase (hoverName));
        }
    }

    auto* messageManager = juce::MessageManager::getInstanceWithoutCreating();

    if (runDemoTone)
    {
        constexpr double sampleRate = 48000.0;
        constexpr double frequency = 1000.0;
        constexpr float amplitude = 0.355f; // -9 dBFS
        constexpr int blockSize = 512;
        constexpr int numBlocks = 70;       // about 0.75 s of audio, 2.3 s of wall time

        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer midi;
        double phase = 0.0;

        for (int block = 0; block < numBlocks; ++block)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const auto sample = amplitude * static_cast<float> (std::sin (phase));
                phase += 2.0 * juce::MathConstants<double>::pi * frequency / sampleRate;

                if (phase >= 2.0 * juce::MathConstants<double>::pi)
                    phase -= 2.0 * juce::MathConstants<double>::pi;

                buffer.setSample (0, i, sample);
                buffer.setSample (1, i, sample);
            }

            processor.processBlock (buffer, midi);

            if (messageManager != nullptr)
                messageManager->runDispatchLoopUntil (33);
        }
    }
    else if (messageManager != nullptr)
    {
        messageManager->runDispatchLoopUntil (220);
    }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);

    output.getParentDirectory().createDirectory();
    output.deleteFile();

    juce::FileOutputStream stream (output);

    if (! stream.openedOk())
    {
        std::cerr << "Could not open " << output.getFullPathName() << " for writing\n";
        return 1;
    }

    juce::PNGImageFormat png;

    if (! png.writeImageToStream (image, stream))
    {
        std::cerr << "Could not encode the PNG\n";
        return 1;
    }

    std::cout << "Wrote " << output.getFullPathName()
              << " (" << image.getWidth() << " x " << image.getHeight() << ")\n";

    return 0;
}
