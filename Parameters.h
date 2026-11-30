// Ryvenway Synth — déclaration des paramètres (APVTS) et lien avec le moteur
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/SynthParams.h"

namespace pid
{
inline juce::String osc (int i, const char* s)    { return "o" + juce::String (i + 1) + "_" + s; }
inline juce::String filter (int i, const char* s) { return "f" + juce::String (i + 1) + "_" + s; }
inline juce::String env (int i, const char* s)    { return "e" + juce::String (i + 1) + "_" + s; }
inline juce::String lfo (int i, const char* s)    { return "l" + juce::String (i + 1) + "_" + s; }
inline juce::String mod (int i, const char* s)    { return "m" + juce::String (i + 1) + "_" + s; }
inline juce::String macro (int i)                 { return "macro" + juce::String (i + 1); }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Lecture rapide des valeurs (pointeurs atomiques) vers la structure du moteur
class ParamRefs
{
public:
    void init (juce::AudioProcessorValueTreeState& apvts);
    void fill (rsynth::SynthParams& p) const;

private:
    using A = std::atomic<float>*;
    struct Osc { A on, mode, table, k[4], level, pan, oct, semi, fine, uni, det, width, route; } osc[rsynth::kNumOscs] {};
    A nzOn {}, nzLevel {}, nzColor {}, nzStereo {}, nzRoute {};
    A subOn {}, subWave {}, subOct {}, subLevel {}, subRoute {};
    struct Flt { A on, type, cutoff, reso, drive, key, env; } flt[2] {};
    A serial {};
    struct Env { A a, d, s, r; } env[rsynth::kNumEnvs] {};
    struct Lfo { A shape, rate, sync, div, retrig; } lfo[rsynth::kNumLfos] {};
    struct Mod { A src, dst, amt; } mod[rsynth::kNumModSlots] {};
    A macro[rsynth::kNumMacros] {};
    A poly {}, legato {}, glide {}, bend {}, velsens {}, master {};
    A distOn {}, distType {}, distDrive {}, distTone {}, distMix {};
    A choOn {}, choRate {}, choDepth {}, choMix {};
    A dlyOn {}, dlySync {}, dlyDiv {}, dlyMs {}, dlyFb {}, dlyDamp {}, dlyMix {}, dlyPP {};
    A revOn {}, revSize {}, revDamp {}, revWidth {}, revMix {};
};
