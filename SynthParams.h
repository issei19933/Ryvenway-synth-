// Ryvenway Synth — description des paramètres du moteur
#pragma once
#include "Effects.h"
#include "Modulators.h"
#include <string>

namespace rsynth
{
constexpr int kNumOscs = 3;
constexpr int kNumEnvs = 3;
constexpr int kNumLfos = 2;
constexpr int kNumModSlots = 8;
constexpr int kNumMacros = 4;
constexpr int kMaxVoices = 16;
constexpr int kMaxUnison = 8;

// ------------------------------------------------------------ modes de synthèse
enum OscMode { mAnalog = 0, mWavetable, mAdditive, mFM, mAM, mRing, mGranular, mSpectral, mSample, kNumOscModes };

inline const char* oscModeName (int i)
{
    static const char* n[] = { "Soustractive (VA)", "Wavetable", "Additive", "FM", "AM", "Ring", "Granulaire", "Spectrale", "Sample" };
    return (i >= 0 && i < kNumOscModes) ? n[i] : "?";
}

// libellés des 4 macros d'oscillateur selon le mode
inline const char* oscKnobName (int mode, int k)
{
    static const char* n[kNumOscModes][4] = {
        { "Forme",       "Larg. impuls.", "Dérive",     "Saturation" },
        { "Position",    "Warp",         "Sync",        "Réduction"  },
        { "Harmoniques", "Brillance",    "Pair/Impair", "Phase"      },
        { "Position",    "Index FM",     "Ratio",       "Feedback"   },
        { "Position",    "Profondeur",   "Ratio",       "Forme mod." },
        { "Position",    "Mix ring",     "Ratio",       "Forme mod." },
        { "Position",    "Taille grain", "Densité",     "Dispersion" },
        { "Morph",       "Décalage",     "Peigne",      "Flou"       },
        { "Début",       "Boucle",       "Inversé",     "Lo-Fi"      } };
    return (mode >= 0 && mode < kNumOscModes && k >= 0 && k < 4) ? n[mode][k] : "?";
}

// valeurs par défaut conseillées des macros A-D quand on change de mode
inline float oscKnobDefault (int mode, int k)
{
    static const float d[kNumOscModes][4] = {
        { 0.0f, 0.0f, 0.2f, 0.0f },   // VA : dent de scie, légère dérive
        { 0.0f, 0.0f, 0.0f, 0.0f },   // Wavetable
        { 0.6f, 0.5f, 0.5f, 0.0f },   // Additive
        { 0.0f, 0.35f, 2.0f / 19.0f, 0.0f }, // FM ratio 1:1
        { 0.0f, 0.6f, 4.0f / 19.0f, 0.0f },  // AM ratio 2
        { 0.0f, 0.8f, 0.45f, 0.0f },  // Ring
        { 0.1f, 0.4f, 0.5f, 0.25f },  // Granulaire
        { 0.3f, 0.0f, 0.0f, 0.2f },   // Spectrale
        { 0.0f, 0.0f, 0.0f, 0.0f } }; // Sample
    return (mode >= 0 && mode < kNumOscModes && k >= 0 && k < 4) ? d[mode][k] : 0.0f;
}

inline bool modeUsesTable  (int m) { return m == mWavetable || m == mFM || m == mAM || m == mRing || m == mSpectral; }
inline bool modeUsesSample (int m) { return m == mGranular || m == mSample; }

constexpr int kNumFmRatios = 20;
inline float fmRatio (float k01)
{
    static const float r[kNumFmRatios] = { 0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 11.0f, 12.0f, 13.0f, 14.0f, 16.0f };
    return r[std::max (0, std::min (kNumFmRatios - 1, (int) std::lround (k01 * (kNumFmRatios - 1))))];
}

enum Route { rFilter1 = 0, rFilter2, rBoth, rDirect, kNumRoutes };
inline const char* routeName (int i) { static const char* n[] = { "Filtre 1", "Filtre 2", "F1 + F2", "Direct" }; return (i >= 0 && i < kNumRoutes) ? n[i] : "?"; }

// ------------------------------------------------------------ matrice de modulation
enum ModSource { srcNone = 0, srcEnv2, srcEnv3, srcLfo1, srcLfo2, srcVelocity, srcNote, srcModWheel, srcAftertouch,
                 srcMacro1, srcMacro2, srcMacro3, srcMacro4, srcRandom, srcPitchBend, kNumModSources };
inline const char* modSourceName (int i)
{
    static const char* n[] = { "Aucune", "Env 2", "Env 3", "LFO 1", "LFO 2", "Vélocité", "Note", "Molette", "Aftertouch",
                               "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Aléatoire", "Pitch bend" };
    return (i >= 0 && i < kNumModSources) ? n[i] : "?";
}

// destinations : 0 = aucune, puis 8 par oscillateur, puis globales
constexpr int kOscDestCount = 8; // Niveau, Hauteur, Pan, K1, K2, K3, K4, Desaccord
enum ModDestGlobal { dstNoiseLevel = 1 + kNumOscs * kOscDestCount, dstSubLevel, dstF1Cutoff, dstF1Reso, dstF1Drive,
                     dstF2Cutoff, dstF2Reso, dstF2Drive, dstLfo1Rate, dstLfo2Rate, dstAmp, dstPitch, kNumModDests };
inline int oscDest (int osc, int which) { return 1 + osc * kOscDestCount + which; }

inline std::string modDestName (int i)
{
    if (i <= 0) return "Aucune";
    if (i < dstNoiseLevel)
    {
        const int osc = (i - 1) / kOscDestCount, w = (i - 1) % kOscDestCount;
        static const char* w8[] = { "Niveau", "Hauteur", "Pan", "Macro A", "Macro B", "Macro C", "Macro D", "Désaccord" };
        return "Osc " + std::to_string (osc + 1) + " " + w8[w];
    }
    static const char* g[] = { "Bruit niveau", "Sub niveau", "F1 Coupure", "F1 Résonance", "F1 Drive", "F2 Coupure", "F2 Résonance", "F2 Drive",
                               "LFO 1 Vitesse", "LFO 2 Vitesse", "Volume", "Hauteur globale" };
    const int gi = i - dstNoiseLevel;
    return (gi >= 0 && gi < 12) ? g[gi] : "?";
}

// ------------------------------------------------------------ structures
struct OscParams
{
    bool on = false; int mode = mAnalog; int table = tblAnalogiqueIndex();
    float k[4] { 0.0f, 0.5f, 0.0f, 0.0f };
    float level = 0.75f, pan = 0.0f; int octave = 0, semi = 0; float fine = 0.0f;
    int unison = 1; float detune = 0.25f, width = 0.6f; int route = rFilter1;
    static int tblAnalogiqueIndex() { return 1; }
};
struct NoiseParams  { bool on = false; float level = 0.3f, color = 0.5f; bool stereo = true; int route = rFilter1; };
struct SubParams    { bool on = false; int wave = 0; int octave = 1; float level = 0.5f; int route = rDirect; };
struct FilterParams { bool on = true; int type = fLP24; float cutoff = 8000.0f, reso = 0.15f, drive = 0.0f, keytrack = 0.3f, envAmt = 0.0f; };
struct EnvParams    { float a = 0.005f, d = 0.3f, s = 0.8f, r = 0.35f; };
struct LfoParams    { int shape = lSine; float rate = 2.0f; bool sync = false; int div = 4; bool retrig = true; };
struct ModSlot      { int src = srcNone, dst = 0; float amt = 0.0f; };

struct SynthParams
{
    OscParams osc[kNumOscs];
    NoiseParams noise; SubParams sub;
    FilterParams filter[2]; bool filterSerial = false;
    EnvParams env[kNumEnvs];
    LfoParams lfo[kNumLfos];
    ModSlot mod[kNumModSlots];
    float macro[kNumMacros] { 0, 0, 0, 0 };
    int polyphony = 16; bool legato = false; float glide = 0.0f; int bendRange = 2; float velSens = 0.6f;
    float masterDb = -6.0f;
    FxParams fx;
};
} // namespace rsynth
