// Ryvenway Synth — processeur audio
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Parameters.h"
#include "Presets.h"
#include "dsp/SynthEngine.h"

class RyvenwaySynthProcessor : public juce::AudioProcessor
{
public:
    RyvenwaySynthProcessor();
    ~RyvenwaySynthProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Ryvenway Synth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presets.getCurrentName(); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // état / presets
    std::unique_ptr<juce::XmlElement> createStateXml();
    void applyStateXml (const juce::XmlElement& xml);

    // échantillons
    bool loadSampleFile (int osc, const juce::File& file);
    void resetSamplesToDefault();
    juce::String getSampleName (int osc) const;

    rsynth::SynthParams snapshotParams() const { rsynth::SynthParams p; refs.fill (p); return p; }

    juce::AudioProcessorValueTreeState apvts;
    rsynth::SynthEngine engine;
    PresetManager presets { *this };
    juce::MidiKeyboardState keyboardState;
    std::atomic<int> activeVoices { 0 };

private:
    void handleMidi (const juce::MidiMessage& m);

    ParamRefs refs;
    rsynth::SynthParams params;
    juce::AudioFormatManager formatManager;
    std::shared_ptr<rsynth::SampleData> defaultSample;
    juce::String samplePaths[rsynth::kNumOscs];
    juce::HeapBlock<float> scratchL, scratchR;
    int scratchSize = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RyvenwaySynthProcessor)
};
