#include "PluginProcessor.h"
#include "PluginEditor.h"

RyvenwaySynthProcessor::RyvenwaySynthProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RyvenwaySynth", createParameterLayout())
{
    refs.init (apvts);
    formatManager.registerBasicFormats();
    defaultSample = rsynth::SampleData::defaultPiano();
    for (int i = 0; i < rsynth::kNumOscs; ++i) engine.setSample (i, defaultSample);
}

bool RyvenwaySynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void RyvenwaySynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    refs.fill (params);
    engine.setParams (params);
    engine.prepare (sampleRate, samplesPerBlock);
    scratchSize = juce::jmax (samplesPerBlock, 512);
    scratchL.allocate ((size_t) scratchSize, true);
    scratchR.allocate ((size_t) scratchSize, true);
    keyboardState.reset();
}

void RyvenwaySynthProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                    engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())              engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())           engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isSustainPedalOn())       engine.setSustain (true);
    else if (m.isSustainPedalOff())      engine.setSustain (false);
    else if (m.isController() && m.getControllerNumber() == 1) engine.setModWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isChannelPressure())      engine.setAftertouch ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())           engine.setAftertouch ((float) m.getAfterTouchValue() / 127.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
}

void RyvenwaySynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    refs.fill (params);
    engine.setParams (params);
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) engine.setBpm ((float) *bpm);

    if (numSamples > scratchSize)
    {
        scratchSize = numSamples;
        scratchL.allocate ((size_t) scratchSize, true);
        scratchR.allocate ((size_t) scratchSize, true);
    }

    int pos = 0;
    auto renderTo = [&] (int end)
    {
        if (end > pos) { engine.render (scratchL.get() + pos, scratchR.get() + pos, end - pos); pos = end; }
    };
    for (const auto meta : midi)
    {
        renderTo (juce::jlimit (0, numSamples, meta.samplePosition));
        handleMidi (meta.getMessage());
    }
    renderTo (numSamples);

    if (buffer.getNumChannels() >= 2)
    {
        buffer.copyFrom (0, 0, scratchL.get(), numSamples);
        buffer.copyFrom (1, 0, scratchR.get(), numSamples);
        for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, numSamples);
    }
    else if (buffer.getNumChannels() == 1)
    {
        buffer.copyFrom (0, 0, scratchL.get(), numSamples, 0.5f);
        buffer.addFrom (0, 0, scratchR.get(), numSamples, 0.5f);
    }
    activeVoices.store (engine.activeVoiceCount(), std::memory_order_relaxed);
}

// ------------------------------------------------------------------ état
std::unique_ptr<juce::XmlElement> RyvenwaySynthProcessor::createStateXml()
{
    auto state = apvts.copyState();
    auto xml = state.createXml();
    if (xml != nullptr)
    {
        for (int i = 0; i < rsynth::kNumOscs; ++i) xml->setAttribute ("sample" + juce::String (i + 1), samplePaths[i]);
        xml->setAttribute ("presetName", presets.getCurrentName());
    }
    return xml;
}

void RyvenwaySynthProcessor::applyStateXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName (apvts.state.getType())) return;
    apvts.replaceState (juce::ValueTree::fromXml (xml));
    if (xml.hasAttribute ("presetName")) presets.setCurrentName (xml.getStringAttribute ("presetName"));
    for (int i = 0; i < rsynth::kNumOscs; ++i)
    {
        const juce::String path = xml.getStringAttribute ("sample" + juce::String (i + 1));
        if (path.isNotEmpty() && juce::File (path).existsAsFile()) loadSampleFile (i, juce::File (path));
        else { samplePaths[i].clear(); engine.setSample (i, defaultSample); }
    }
}

void RyvenwaySynthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = createStateXml()) copyXmlToBinary (*xml, destData);
}

void RyvenwaySynthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes)) applyStateXml (*xml);
}

// ------------------------------------------------------------------ échantillons
bool RyvenwaySynthProcessor::loadSampleFile (int osc, const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0) return false;
    const int maxLen = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 60.0));
    juce::AudioBuffer<float> buf ((int) reader->numChannels, maxLen);
    reader->read (&buf, 0, maxLen, 0, true, true);

    auto s = std::make_shared<rsynth::SampleData>();
    s->name = file.getFileName().toStdString();
    s->sampleRate = reader->sampleRate;
    s->rootNote = 60.0f;
    const auto unity = reader->metadataValues.getValue ("MidiUnityNote", "");
    if (unity.isNotEmpty()) s->rootNote = (float) juce::jlimit (0, 127, unity.getIntValue());
    s->data.assign ((size_t) maxLen, 0.0f);
    const float gain = 1.0f / (float) juce::jmax (1, buf.getNumChannels());
    for (int c = 0; c < buf.getNumChannels(); ++c)
    {
        const float* src = buf.getReadPointer (c);
        for (int i = 0; i < maxLen; ++i) s->data[(size_t) i] += src[i] * gain;
    }
    float peak = 0.0f;
    for (auto v : s->data) peak = juce::jmax (peak, std::abs (v));
    if (peak > 1.0e-6f) for (auto& v : s->data) v *= 0.9f / peak;

    engine.setSample (osc, s);
    samplePaths[osc] = file.getFullPathName();
    return true;
}

void RyvenwaySynthProcessor::resetSamplesToDefault()
{
    for (int i = 0; i < rsynth::kNumOscs; ++i) { samplePaths[i].clear(); engine.setSample (i, defaultSample); }
}

juce::String RyvenwaySynthProcessor::getSampleName (int osc) const
{
    auto s = engine.getSample (osc);
    return s ? juce::String (s->name) : juce::String ("(aucun)");
}

juce::AudioProcessorEditor* RyvenwaySynthProcessor::createEditor() { return new RyvenwaySynthEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RyvenwaySynthProcessor(); }
