// Ryvenway Synth — chaîne d'effets globale : Distorsion > Chorus > Delay > Reverb
#pragma once
#include "DspCommon.h"

namespace rsynth
{
enum DistType { dSoft = 0, dHard, dFold, dCrush, kNumDistTypes };
inline const char* distTypeName (int i)
{
    static const char* n[] = { "Douce (tanh)", "Dure (clip)", "Repli (fold)", "Bitcrush" };
    return (i >= 0 && i < kNumDistTypes) ? n[i] : "?";
}

struct FxParams
{
    bool distOn = false; int distType = 0; float distDrive = 0.3f, distTone = 0.8f, distMix = 1.0f;
    bool chorusOn = false; float chorusRate = 0.4f, chorusDepth = 0.5f, chorusMix = 0.4f;
    bool delayOn = false; bool delaySync = true; int delayDiv = 5; float delayMs = 350.0f, delayFeedback = 0.35f, delayDamp = 0.4f, delayMix = 0.25f; bool delayPingPong = true;
    bool reverbOn = false; float reverbSize = 0.7f, reverbDamp = 0.45f, reverbWidth = 1.0f, reverbMix = 0.25f;
};

class Distortion
{
public:
    void reset() { lpL = lpR = 0; holdL = holdR = 0; holdCount = 0; }
    void process (float* L, float* R, int n, const FxParams& p, float sr)
    {
        const float g = 1.0f + p.distDrive * p.distDrive * 30.0f;
        const float fc = 400.0f * std::pow (50.0f, p.distTone);
        const float a = 1.0f - std::exp (-kTwoPi * std::min (fc, 0.45f * sr) / sr);
        const float bits = 16.0f - p.distDrive * 13.0f, q = std::pow (2.0f, bits - 1.0f);
        const int holdN = 1 + (int) (p.distDrive * p.distDrive * 24.0f);
        for (int i = 0; i < n; ++i)
        {
            float xl = L[i], xr = R[i], yl, yr;
            switch (p.distType)
            {
                case dHard: yl = clampf (xl * g, -1.0f, 1.0f); yr = clampf (xr * g, -1.0f, 1.0f); break;
                case dFold: yl = std::sin (xl * g * 0.5f * kPi); yr = std::sin (xr * g * 0.5f * kPi); break;
                case dCrush:
                    if (++holdCount >= holdN) { holdCount = 0; holdL = std::round (xl * q) / q; holdR = std::round (xr * q) / q; }
                    yl = holdL; yr = holdR; break;
                case dSoft: default: yl = std::tanh (xl * g); yr = std::tanh (xr * g); break;
            }
            lpL += a * (yl - lpL); lpR += a * (yr - lpR);
            L[i] = lerpf (xl, lpL, p.distMix); R[i] = lerpf (xr, lpR, p.distMix);
        }
    }
private:
    float lpL = 0, lpR = 0, holdL = 0, holdR = 0; int holdCount = 0;
};

class Chorus
{
public:
    void prepare (float sr) { sampleRate = sr; bufL.assign ((size_t) (sr * 0.06f) + 4, 0.0f); bufR = bufL; pos = 0; phase = 0; }
    void reset() { std::fill (bufL.begin(), bufL.end(), 0.0f); std::fill (bufR.begin(), bufR.end(), 0.0f); }
    void process (float* L, float* R, int n, const FxParams& p)
    {
        const int size = (int) bufL.size();
        const float base = 0.012f * sampleRate, depth = (0.0015f + p.chorusDepth * 0.008f) * sampleRate;
        const float inc = (0.05f + p.chorusRate * p.chorusRate * 5.0f) / sampleRate;
        for (int i = 0; i < n; ++i)
        {
            bufL[(size_t) pos] = L[i]; bufR[(size_t) pos] = R[i];
            phase += inc; if (phase >= 1.0f) phase -= 1.0f;
            const float dL = base + depth * (0.5f + 0.5f * std::sin (kTwoPi * phase));
            const float dR = base + depth * (0.5f + 0.5f * std::sin (kTwoPi * (phase + 0.25f)));
            const float wl = read (bufL, size, (float) pos - dL), wr = read (bufR, size, (float) pos - dR);
            L[i] = L[i] * (1.0f - 0.5f * p.chorusMix) + wl * p.chorusMix;
            R[i] = R[i] * (1.0f - 0.5f * p.chorusMix) + wr * p.chorusMix;
            pos = (pos + 1) % size;
        }
    }
private:
    static float read (const std::vector<float>& b, int size, float rp)
    {
        while (rp < 0.0f) rp += (float) size;
        const int i0 = (int) rp % size; const int i1 = (i0 + 1) % size; const float fr = rp - std::floor (rp);
        return b[(size_t) i0] + fr * (b[(size_t) i1] - b[(size_t) i0]);
    }
    float sampleRate = 48000, phase = 0; int pos = 0;
    std::vector<float> bufL, bufR;
};

class Delay
{
public:
    void prepare (float sr) { sampleRate = sr; bufL.assign ((size_t) (sr * 3.0f) + 4, 0.0f); bufR = bufL; pos = 0; smooth.v = sr * 0.35f; smooth.setTime (0.08f, sr); }
    void reset() { std::fill (bufL.begin(), bufL.end(), 0.0f); std::fill (bufR.begin(), bufR.end(), 0.0f); lpL = lpR = 0; }
    void process (float* L, float* R, int n, const FxParams& p, float bpm)
    {
        const int size = (int) bufL.size();
        const float seconds = p.delaySync ? (60.0f / std::max (20.0f, bpm)) * syncBeats (p.delayDiv) : p.delayMs * 0.001f;
        const float target = clampf (seconds * sampleRate, 16.0f, (float) size - 8.0f);
        const float damp = std::exp (-kTwoPi * (18000.0f * std::pow (0.05f, p.delayDamp)) / sampleRate);
        const float fb = clampf (p.delayFeedback, 0.0f, 0.95f);
        for (int i = 0; i < n; ++i)
        {
            const float d = smooth.next (target);
            const float outL = read (bufL, size, (float) pos - d), outR = read (bufR, size, (float) pos - d);
            lpL = outL + (lpL - outL) * damp; lpR = outR + (lpR - outR) * damp;
            if (p.delayPingPong)
            {
                const float mono = 0.5f * (L[i] + R[i]);
                bufL[(size_t) pos] = mono + lpR * fb;
                bufR[(size_t) pos] = lpL * fb;
            }
            else
            {
                bufL[(size_t) pos] = L[i] + lpL * fb;
                bufR[(size_t) pos] = R[i] + lpR * fb;
            }
            L[i] += outL * p.delayMix; R[i] += outR * p.delayMix;
            pos = (pos + 1) % size;
        }
    }
private:
    static float syncBeats (int i)
    {
        static const float b[] = { 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f, 2.0f / 3.0f, 1.0f / 3.0f, 1.5f, 0.75f };
        return (i >= 0 && i < 12) ? b[i] : 1.0f;
    }
    static float read (const std::vector<float>& b, int size, float rp)
    {
        while (rp < 0.0f) rp += (float) size;
        const int i0 = (int) rp % size; const int i1 = (i0 + 1) % size; const float fr = rp - std::floor (rp);
        return b[(size_t) i0] + fr * (b[(size_t) i1] - b[(size_t) i0]);
    }
    float sampleRate = 48000, lpL = 0, lpR = 0; int pos = 0;
    Smoother smooth;
    std::vector<float> bufL, bufR;
};

// Réverbe de type Freeverb (8 peignes + 4 passe-tout par canal)
class Reverb
{
public:
    void prepare (float sr)
    {
        const float scale = sr / 44100.0f;
        const int combT[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        const int apT[4] = { 556, 441, 341, 225 };
        for (int c = 0; c < 2; ++c)
        {
            const int spread = c == 0 ? 0 : 23;
            for (int i = 0; i < 8; ++i) combs[c][i].init ((int) ((combT[i] + spread) * scale));
            for (int i = 0; i < 4; ++i) aps[c][i].init ((int) ((apT[i] + spread) * scale));
        }
    }
    void reset() { for (auto& ch : combs) for (auto& cb : ch) cb.clear(); for (auto& ch : aps) for (auto& a : ch) a.clear(); }
    void process (float* L, float* R, int n, const FxParams& p)
    {
        const float room = p.reverbSize * 0.28f + 0.7f, damp = p.reverbDamp * 0.4f;
        const float wet = p.reverbMix * 3.0f, w1 = wet * (p.reverbWidth * 0.5f + 0.5f), w2 = wet * ((1.0f - p.reverbWidth) * 0.5f);
        const float dry = 1.0f - p.reverbMix * 0.5f;
        for (int i = 0; i < n; ++i)
        {
            const float in = (L[i] + R[i]) * 0.015f;
            float oL = 0, oR = 0;
            for (int k = 0; k < 8; ++k) { oL += combs[0][k].process (in, room, damp); oR += combs[1][k].process (in, room, damp); }
            for (int k = 0; k < 4; ++k) { oL = aps[0][k].process (oL); oR = aps[1][k].process (oR); }
            L[i] = L[i] * dry + oL * w1 + oR * w2;
            R[i] = R[i] * dry + oR * w1 + oL * w2;
        }
    }
private:
    struct Comb
    {
        std::vector<float> b; int p = 0; float store = 0;
        void init (int n) { b.assign ((size_t) std::max (8, n), 0.0f); p = 0; store = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); store = 0; }
        inline float process (float x, float fb, float damp)
        {
            const float out = b[(size_t) p];
            store = out * (1.0f - damp) + store * damp;
            b[(size_t) p] = x + store * fb;
            if (++p >= (int) b.size()) p = 0;
            return out;
        }
    };
    struct AllPass
    {
        std::vector<float> b; int p = 0;
        void init (int n) { b.assign ((size_t) std::max (8, n), 0.0f); p = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); }
        inline float process (float x)
        {
            const float bo = b[(size_t) p];
            const float out = -x + bo;
            b[(size_t) p] = x + bo * 0.5f;
            if (++p >= (int) b.size()) p = 0;
            return out;
        }
    };
    Comb combs[2][8];
    AllPass aps[2][4];
};

class FxChain
{
public:
    void prepare (float sr) { sampleRate = sr; chorus.prepare (sr); delay.prepare (sr); reverb.prepare (sr); reset(); }
    void reset() { dist.reset(); chorus.reset(); delay.reset(); reverb.reset(); }
    void process (float* L, float* R, int n, const FxParams& p, float bpm)
    {
        if (p.distOn)   dist.process (L, R, n, p, sampleRate);
        if (p.chorusOn) chorus.process (L, R, n, p);
        if (p.delayOn)  delay.process (L, R, n, p, bpm);
        if (p.reverbOn) reverb.process (L, R, n, p);
    }
private:
    float sampleRate = 48000;
    Distortion dist; Chorus chorus; Delay delay; Reverb reverb;
};
} // namespace rsynth
