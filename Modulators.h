// Ryvenway Synth — filtres, enveloppes, LFO
#pragma once
#include "DspCommon.h"

namespace rsynth
{
// ============================================================ FILTRE
enum FilterType { fLP12 = 0, fLP24, fLadder, fHP12, fHP24, fBP, fNotch, fPeak, fComb, kNumFilterTypes };

inline const char* filterTypeName (int i)
{
    static const char* n[] = { "Passe-bas 12", "Passe-bas 24", "Ladder", "Passe-haut 12", "Passe-haut 24", "Passe-bande", "Coupe-bande", "Peak", "Peigne" };
    return (i >= 0 && i < kNumFilterTypes) ? n[i] : "?";
}

// SVF à retard nul (topologie Cytomic / TPT)
struct Svf
{
    float ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 2;
    void reset() { ic1 = ic2 = 0; }
    void set (float g, float kIn) { k = kIn; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    inline void tick (float v0, float& lp, float& bp, float& hp)
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
};

// Un canal de filtre multimode
class FilterChannel
{
public:
    void prepare (float sr)
    {
        sampleRate = sr;
        combBuf.assign ((size_t) (sr / 15.0f) + 8, 0.0f);
        reset();
    }
    void reset()
    {
        s1.reset(); s2.reset();
        for (auto& z : ladder) z = 0.0f;
        ladderOut = 0.0f;
        std::fill (combBuf.begin(), combBuf.end(), 0.0f);
        combPos = 0;
    }
    void set (int typeIn, float cutoffHz, float reso01, float drive01)
    {
        type = typeIn;
        const float fc = clampf (cutoffHz, 15.0f, 0.46f * sampleRate);
        const float g = std::tan (kPi * fc / sampleRate);
        const float r = clampf (reso01, 0.0f, 1.0f);
        drive = drive01;
        driveGain = 1.0f + drive01 * drive01 * 12.0f;
        if (type == fLP24 || type == fHP24)
        {
            s1.set (g, 1.414f - 0.4f * r);
            s2.set (g, std::max (0.03f, 2.0f - 1.97f * r));
        }
        else
            s1.set (g, std::max (0.025f, 2.0f - 1.975f * r));
        ladderG = g / (1.0f + g);
        ladderK = r * 4.1f;
        combDelay = clampf (sampleRate / fc, 2.0f, (float) combBuf.size() - 3.0f);
        combFb = r * 0.97f;
    }
    inline float process (float x)
    {
        if (drive > 0.001f) x = std::tanh (x * driveGain) / std::sqrt (driveGain) * 1.4f;
        float lp, bp, hp, lp2, bp2, hp2;
        switch (type)
        {
            case fLP12:  s1.tick (x, lp, bp, hp); return lp;
            case fLP24:  s1.tick (x, lp, bp, hp); s2.tick (lp, lp2, bp2, hp2); return lp2;
            case fHP12:  s1.tick (x, lp, bp, hp); return hp;
            case fHP24:  s1.tick (x, lp, bp, hp); s2.tick (hp, lp2, bp2, hp2); return hp2;
            case fBP:    s1.tick (x, lp, bp, hp); return bp * s1.k;
            case fNotch: s1.tick (x, lp, bp, hp); return lp + hp;
            case fPeak:  s1.tick (x, lp, bp, hp); return lp - hp;
            case fLadder:
            {
                float u = std::tanh (x - ladderK * ladderOut);
                for (int i = 0; i < 4; ++i)
                {
                    const float v = (u - ladder[i]) * ladderG;
                    const float y = v + ladder[i];
                    ladder[i] = y + v;
                    u = y;
                }
                ladderOut = u;
                return u * (1.0f + ladderK * 0.35f);
            }
            case fComb:
            {
                float rp = (float) combPos - combDelay;
                const int n = (int) combBuf.size();
                while (rp < 0.0f) rp += (float) n;
                const int i0 = (int) rp; const float fr = rp - (float) i0;
                const float d = combBuf[(size_t) i0] + fr * (combBuf[(size_t) ((i0 + 1) % n)] - combBuf[(size_t) i0]);
                const float y = x + d * combFb;
                combBuf[(size_t) combPos] = std::tanh (y);
                combPos = (combPos + 1) % n;
                return y * (1.0f - combFb * 0.5f);
            }
            default: return x;
        }
    }
private:
    float sampleRate = 48000.0f;
    int type = fLP12;
    Svf s1, s2;
    float ladder[4] {}, ladderOut = 0, ladderG = 0, ladderK = 0;
    float drive = 0, driveGain = 1;
    std::vector<float> combBuf; int combPos = 0; float combDelay = 100, combFb = 0;
};

// ============================================================ ENVELOPPE ADSR
class Envelope
{
public:
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    void prepare (float sr) { sampleRate = sr; }
    void setParams (float a, float d, float s, float r)
    {
        attackInc = 1.0f / std::max (1.0f, a * sampleRate);
        decayCoef = std::exp (-4.6f / std::max (1.0f, d * sampleRate));
        sustain = clampf (s, 0.0f, 1.0f);
        releaseCoef = std::exp (-4.6f / std::max (1.0f, r * sampleRate));
    }
    void noteOn (bool hardReset) { if (hardReset) level = 0.0f; stage = Attack; }
    void noteOff() { if (stage != Idle) stage = Release; }
    void kill() { stage = Idle; level = 0.0f; }
    bool isActive() const { return stage != Idle; }
    Stage getStage() const { return stage; }
    float getLevel() const { return level; }
    inline float next()
    {
        switch (stage)
        {
            case Attack:  level += attackInc * (1.05f - level * 0.05f); if (level >= 1.0f) { level = 1.0f; stage = Decay; } break;
            case Decay:   level = sustain + (level - sustain) * decayCoef; if (std::abs (level - sustain) < 1.0e-4f) { level = sustain; stage = Sustain; } break;
            case Sustain: level = sustain; break;
            case Release: level *= releaseCoef; if (level < 1.0e-4f) { level = 0.0f; stage = Idle; } break;
            case Idle: default: level = 0.0f; break;
        }
        return level;
    }
private:
    float sampleRate = 48000.0f, level = 0.0f, attackInc = 0.01f, decayCoef = 0.99f, sustain = 1.0f, releaseCoef = 0.99f;
    Stage stage = Idle;
};

// ============================================================ LFO
enum LfoShape { lSine = 0, lTriangle, lSawUp, lSawDown, lSquare, lSampleHold, lSmoothRandom, kNumLfoShapes };
inline const char* lfoShapeName (int i)
{
    static const char* n[] = { "Sinus", "Triangle", "Rampe +", "Rampe -", "Carré", "S&H", "Aléatoire doux" };
    return (i >= 0 && i < kNumLfoShapes) ? n[i] : "?";
}

constexpr int kNumSyncDivs = 12;
inline const char* syncDivName (int i)
{
    static const char* n[] = { "4/1", "2/1", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/4.", "1/8." };
    return (i >= 0 && i < kNumSyncDivs) ? n[i] : "?";
}
inline float syncDivBeats (int i)
{
    static const float b[] = { 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f, 2.0f / 3.0f, 1.0f / 3.0f, 1.5f, 0.75f };
    return (i >= 0 && i < kNumSyncDivs) ? b[i] : 1.0f;
}

class Lfo
{
public:
    void reset (float startPhase, uint32_t seed) { phase = startPhase; rng = Rng (seed); held = rng.nextBi(); prevHeld = held; target = rng.nextBi(); }
    float getPhase() const { return phase; }
    // avance de dt secondes à la fréquence hz, retourne valeur bipolaire
    inline float advance (int shape, float hz, float dt)
    {
        phase += hz * dt;
        if (phase >= 1.0f)
        {
            phase -= std::floor (phase);
            prevHeld = target; target = rng.nextBi(); held = rng.nextBi();
        }
        return valueAt (shape, phase);
    }
    inline float valueAt (int shape, float p) const
    {
        switch (shape)
        {
            case lSine:      return std::sin (kTwoPi * p);
            case lTriangle:  return 1.0f - 4.0f * std::abs (p - 0.5f) ;
            case lSawUp:     return 2.0f * p - 1.0f;
            case lSawDown:   return 1.0f - 2.0f * p;
            case lSquare:    return p < 0.5f ? 1.0f : -1.0f;
            case lSampleHold:return held;
            case lSmoothRandom: { const float t = p * p * (3.0f - 2.0f * p); return lerpf (prevHeld, target, t); }
            default: return 0.0f;
        }
    }
    static float preview (int shape, float p)
    {
        Lfo l; l.held = 0.6f; l.prevHeld = -0.5f; l.target = 0.7f;
        if (shape == lSampleHold) { const float steps[] = { 0.6f, -0.3f, 0.9f, -0.8f }; return steps[(int) (p * 3.999f)]; }
        return l.valueAt (shape, p);
    }
private:
    float phase = 0.0f, held = 0.0f, prevHeld = 0.0f, target = 0.0f;
    Rng rng;
};
} // namespace rsynth
