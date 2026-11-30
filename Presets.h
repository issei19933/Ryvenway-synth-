// Ryvenway Synth — presets usine et presets utilisateur
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class RyvenwaySynthProcessor;

class PresetManager
{
public:
    explicit PresetManager (RyvenwaySynthProcessor& p) : proc (p) {}

    juce::StringArray getFactoryNames() const;
    juce::StringArray getUserNames() const;
    juce::File getUserFolder() const;

    void loadFactory (int index);                 // thread message uniquement
    bool loadUser (const juce::String& name);
    bool saveUser (const juce::String& name);
    juce::String getCurrentName() const { return currentName; }
    void setCurrentName (const juce::String& n) { currentName = n; }

private:
    RyvenwaySynthProcessor& proc;
    juce::String currentName { "Init" };
};
