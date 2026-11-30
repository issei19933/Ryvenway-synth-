// Ryvenway Synth — moteur de synthèse polyphonique (C++ pur, indépendant de JUCE)
#pragma once
#include "SynthParams.h"
#include "Wavetables.h"
#include "SampleData.h"
#include <mutex>

namespace rsynth
{
constexpr int kControlBlock = 32;
constexpr int kMaxGrains = 32;
constexpr int kScopeSize = 2048;

struct Grain { bool active = false; double pos = 0, inc = 0; int age = 0, len = 1; float gl = 0.7f, gr = 0.7f; };

struct OscVoiceState
{
    float phase[kMaxUnison] {}, modPhase[kMaxUnison] {}, fbPrev[kMaxUnison] {}, drift[kMaxUnison] {};
    double spos[kMaxUnison] {};
    float holdVal[kMaxUnison] {}; int holdCnt[kMaxUnison] {};
    bool sampleDone[kMaxUnison] {};
    Grain grains[kMaxGrains];
    float grainCountdown = 0.0f;
    double loopStart = 0, loopLen = 0;
};

class SynthEngine;

class Voice
{
public:
    void prepare (float sr);
    void start (int note, float vel, float fromNote, bool stolen, const SynthParams& p, SynthEngine& e);
    void legatoTo (int note, float vel);
    void release();
    void kill();
    bool isActive() const { return ampEnv.isActive(); }
    bool isReleasing() const { return ampEnv.getStage() == Envelope::Release; }
    void render (float* L, float* R, int n, const SynthParams& p, SynthEngine& e);

    int note = -1; float velocity = 0.0f; uint64_t age = 0;
    bool held = false, sustained = false;

private:
    void renderOsc (int i, const OscParams& op, float noteBase, const float* mod, float** buses, int n, SynthEngine& e);
    void initOscState (int i, const OscParams& op, SynthEngine& e);

    float sampleRate = 48000.0f;
    float curNote = 60.0f, targetNote = 60.0f, randomVal = 0.0f;
    Envelope ampEnv, env2, env3;
    Lfo lfos[kNumLfos]; float lfoVal[kNumLfos] {};
    OscVoiceState osc[kNumOscs];
    FilterChannel filt[2][2];
    float noiseLp[2] {}, subPhase = 0.0f;
    Rng rng;
    float filterEnvCache = 0.0f;
};

class SynthEngine
{
public:
    SynthEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void setParams (const SynthParams& p) { params = p; }
    const SynthParams& getParams() const { return params; }

    // MIDI
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void allNotesOff();
    void setPitchBend (float v)  { pitchBend = clampf (v, -1.0f, 1.0f); }
    void setModWheel (float v)   { modWheel = clampf (v, 0.0f, 1.0f); }
    void setAftertouch (float v) { aftertouch = clampf (v, 0.0f, 1.0f); }
    void setSustain (bool down);
    void setBpm (float b)        { bpm = b > 1.0f ? b : 120.0f; }

    // rendu : écrit (remplace) n échantillons
    void render (float* L, float* R, int n);

    // échantillons (thread GUI)
    void setSample (int osc, std::shared_ptr<SampleData> s);
    std::shared_ptr<SampleData> getSample (int osc) const;

    // visualisation (thread GUI) — retourne true si c'est une vue d'échantillon (enveloppe)
    bool renderOscPreview (const SynthParams& p, int osc, float* out, int n) const;
    void copyScope (float* out, int n) const;
    int activeVoiceCount() const;

    // accès voix
    float getSampleRate() const { return sampleRate; }
    const WavetableSet& dynamicTable (int osc) const { return dyn[(size_t) osc].front(); }
    const SampleData* sampleFor (int osc) const { return activeSample[(size_t) osc].get(); }
    float pitchBend = 0.0f, modWheel = 0.0f, aftertouch = 0.0f, bpm = 120.0f;
    float freeLfoPhase[kNumLfos] {};
    uint32_t nextSeed() { return seedRng.nextU(); }

private:
    Voice* findVoiceFor (int note);
    void updateDynamicTables (bool synchronous);

    SynthParams params;
    float sampleRate = 48000.0f;
    std::array<Voice, kMaxVoices> voices;
    std::array<DynamicTable, kNumOscs> dyn;
    std::array<std::shared_ptr<SampleData>, kNumOscs> activeSample, pendingSample, retiredSample;
    std::array<bool, kNumOscs> hasPending {};
    mutable std::mutex sampleMutex;
    FxChain fx;
    std::vector<int> monoStack;
    bool sustainDown = false;
    uint64_t ageCounter = 0;
    float lastNote = -1.0f;
    Rng seedRng { 0xBADA55u };
    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopePos { 0 };
};
} // namespace rsynth
