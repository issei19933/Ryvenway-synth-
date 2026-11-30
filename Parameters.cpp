#include "Parameters.h"
#include "dsp/Wavetables.h"

using namespace rsynth;
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using API = juce::AudioParameterInt;

namespace
{
juce::StringArray names (int count, const char* (*fn) (int))
{
    juce::StringArray a; for (int i = 0; i < count; ++i) a.add (juce::String::fromUTF8 (fn (i))); return a;
}

juce::String pct (float v, int)  { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
juce::String bip (float v, int)  { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
juce::String hz (float v, int)   { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (v, v < 10.0f ? 2 : 0) + " Hz"; }
juce::String secs (float v, int) { return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s"; }
juce::String db (float v, int)   { return juce::String (v, 1) + " dB"; }

juce::NormalisableRange<float> timeRange (float lo, float hi) { juce::NormalisableRange<float> r (lo, hi); r.setSkewForCentre (0.5f); return r; }

template <typename T, typename... Args>
void add (juce::AudioProcessorValueTreeState::ParameterLayout& l, const juce::String& id, Args&&... args)
{
    l.add (std::make_unique<T> (juce::ParameterID { id, 1 }, std::forward<Args> (args)...));
}

juce::AudioParameterFloatAttributes fmt (juce::String (*f) (float, int)) { return juce::AudioParameterFloatAttributes().withStringFromValueFunction (f); }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    const auto modes = names (kNumOscModes, oscModeName);
    const auto tables = names (kNumFactoryTables, factoryTableName);
    const auto routes = names (kNumRoutes, routeName);

    // ------------------------------------------------ oscillateurs
    for (int i = 0; i < kNumOscs; ++i)
    {
        const juce::String n = "Osc " + juce::String (i + 1) + " ";
        add<APB> (l, pid::osc (i, "on"), n + "Actif", i == 0);
        add<APC> (l, pid::osc (i, "mode"), n + "Mode", modes, i == 1 ? (int) mWavetable : (int) mAnalog);
        add<APC> (l, pid::osc (i, "table"), n + "Table", tables, (int) tblAnalogique);
        const float kd[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        for (int k = 0; k < 4; ++k)
            add<APF> (l, pid::osc (i, ("k" + std::to_string (k + 1)).c_str()), n + "Macro " + juce::String::charToString ((juce::juce_wchar) ('A' + k)),
                      juce::NormalisableRange<float> (0.0f, 1.0f), kd[k], fmt (pct));
        add<APF> (l, pid::osc (i, "level"), n + "Niveau", juce::NormalisableRange<float> (0.0f, 1.0f), 0.75f, fmt (pct));
        add<APF> (l, pid::osc (i, "pan"), n + "Pan", juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f, fmt (bip));
        add<API> (l, pid::osc (i, "oct"), n + "Octave", -3, 3, 0);
        add<API> (l, pid::osc (i, "semi"), n + "Demi-ton", -12, 12, 0);
        add<APF> (l, pid::osc (i, "fine"), n + "Fin", juce::NormalisableRange<float> (-100.0f, 100.0f), 0.0f,
                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ct"; }));
        add<API> (l, pid::osc (i, "uni"), n + "Unisson", 1, kMaxUnison, 1);
        add<APF> (l, pid::osc (i, "det"), n + juce::String::fromUTF8 ("Désaccord"), juce::NormalisableRange<float> (0.0f, 1.0f), 0.25f, fmt (pct));
        add<APF> (l, pid::osc (i, "width"), n + "Largeur", juce::NormalisableRange<float> (0.0f, 1.0f), 0.6f, fmt (pct));
        add<APC> (l, pid::osc (i, "route"), n + "Routage", routes, (int) rFilter1);
    }

    // ------------------------------------------------ bruit & sub
    add<APB> (l, "nz_on", "Bruit Actif", false);
    add<APF> (l, "nz_level", "Bruit Niveau", juce::NormalisableRange<float> (0.0f, 1.0f), 0.3f, fmt (pct));
    add<APF> (l, "nz_color", "Bruit Couleur", juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f,
              juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 0.45f ? juce::String ("Sombre ") + juce::String (juce::roundToInt ((0.5f - v) * 200)) + "%" : (v > 0.55f ? juce::String ("Clair ") + juce::String (juce::roundToInt ((v - 0.5f) * 200)) + "%" : juce::String ("Blanc")); }));
    add<APB> (l, "nz_stereo", juce::String::fromUTF8 ("Bruit Stéréo"), true);
    add<APC> (l, "nz_route", "Bruit Routage", routes, (int) rFilter1);
    add<APB> (l, "sub_on", "Sub Actif", false);
    add<APC> (l, "sub_wave", "Sub Forme", juce::StringArray { "Sinus", "Triangle", juce::String::fromUTF8 ("Carré") }, 0);
    add<APC> (l, "sub_oct", "Sub Octave", juce::StringArray { "-1 octave", "-2 octaves" }, 0);
    add<APF> (l, "sub_level", "Sub Niveau", juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f, fmt (pct));
    add<APC> (l, "sub_route", "Sub Routage", routes, (int) rDirect);

    // ------------------------------------------------ filtres
    const auto ftypes = names (kNumFilterTypes, filterTypeName);
    for (int f = 0; f < 2; ++f)
    {
        const juce::String n = "Filtre " + juce::String (f + 1) + " ";
        juce::NormalisableRange<float> cut (20.0f, 20000.0f); cut.setSkewForCentre (800.0f);
        add<APB> (l, pid::filter (f, "on"), n + "Actif", f == 0);
        add<APC> (l, pid::filter (f, "type"), n + "Type", ftypes, f == 0 ? (int) fLP24 : (int) fHP12);
        add<APF> (l, pid::filter (f, "cutoff"), n + "Coupure", cut, f == 0 ? 6000.0f : 120.0f, fmt (hz));
        add<APF> (l, pid::filter (f, "reso"), n + juce::String::fromUTF8 ("Résonance"), juce::NormalisableRange<float> (0.0f, 1.0f), 0.15f, fmt (pct));
        add<APF> (l, pid::filter (f, "drive"), n + "Drive", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f, fmt (pct));
        add<APF> (l, pid::filter (f, "key"), n + "Suivi clavier", juce::NormalisableRange<float> (0.0f, 1.0f), 0.3f, fmt (pct));
        add<APF> (l, pid::filter (f, "env"), n + juce::String::fromUTF8 ("Env 2 Quantité"), juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f, fmt (bip));
    }
    add<APB> (l, "filt_serial", juce::String::fromUTF8 ("Filtres en série"), false);

    // ------------------------------------------------ enveloppes
    const float envDef[3][4] = { { 0.005f, 0.4f, 0.8f, 0.35f }, { 0.005f, 0.5f, 0.0f, 0.4f }, { 0.3f, 1.0f, 0.5f, 1.0f } };
    for (int e = 0; e < kNumEnvs; ++e)
    {
        const juce::String n = "Env " + juce::String (e + 1) + " ";
        add<APF> (l, pid::env (e, "a"), n + "Attaque", timeRange (0.001f, 12.0f), envDef[e][0], fmt (secs));
        add<APF> (l, pid::env (e, "d"), n + juce::String::fromUTF8 ("Déclin"), timeRange (0.001f, 12.0f), envDef[e][1], fmt (secs));
        add<APF> (l, pid::env (e, "s"), n + "Maintien", juce::NormalisableRange<float> (0.0f, 1.0f), envDef[e][2], fmt (pct));
        add<APF> (l, pid::env (e, "r"), n + juce::String::fromUTF8 ("Relâchement"), timeRange (0.001f, 16.0f), envDef[e][3], fmt (secs));
    }

    // ------------------------------------------------ LFO
    for (int i = 0; i < kNumLfos; ++i)
    {
        const juce::String n = "LFO " + juce::String (i + 1) + " ";
        juce::NormalisableRange<float> rr (0.01f, 30.0f); rr.setSkewForCentre (2.0f);
        add<APC> (l, pid::lfo (i, "shape"), n + "Forme", names (kNumLfoShapes, lfoShapeName), 0);
        add<APF> (l, pid::lfo (i, "rate"), n + "Vitesse", rr, i == 0 ? 1.0f : 4.0f, fmt (hz));
        add<APB> (l, pid::lfo (i, "sync"), n + "Sync tempo", false);
        add<APC> (l, pid::lfo (i, "div"), n + "Division", names (kNumSyncDivs, syncDivName), 4);
        add<APB> (l, pid::lfo (i, "retrig"), n + juce::String::fromUTF8 ("Redéclenchement"), true);
    }

    // ------------------------------------------------ matrice
    juce::StringArray srcs = names (kNumModSources, modSourceName), dsts;
    for (int d = 0; d < kNumModDests; ++d) dsts.add (juce::String::fromUTF8 (modDestName (d).c_str()));
    for (int m = 0; m < kNumModSlots; ++m)
    {
        const juce::String n = "Mod " + juce::String (m + 1) + " ";
        add<APC> (l, pid::mod (m, "src"), n + "Source", srcs, 0);
        add<APC> (l, pid::mod (m, "dst"), n + "Destination", dsts, 0);
        add<APF> (l, pid::mod (m, "amt"), n + juce::String::fromUTF8 ("Quantité"), juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f, fmt (bip));
    }
    for (int m = 0; m < kNumMacros; ++m)
        add<APF> (l, pid::macro (m), "Macro " + juce::String (m + 1), juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f, fmt (pct));

    // ------------------------------------------------ voix & master
    add<API> (l, "poly", "Polyphonie", 1, kMaxVoices, kMaxVoices);
    add<APB> (l, "legato", "Legato", false);
    add<APF> (l, "glide", "Portamento", timeRange (0.0f, 2.0f), 0.0f, fmt (secs));
    add<API> (l, "bend", "Plage pitch bend", 0, 24, 2);
    add<APF> (l, "velsens", juce::String::fromUTF8 ("Sensibilité vélocité"), juce::NormalisableRange<float> (0.0f, 1.0f), 0.6f, fmt (pct));
    add<APF> (l, "master", "Volume master", juce::NormalisableRange<float> (-36.0f, 6.0f), -6.0f, fmt (db));

    // ------------------------------------------------ effets
    add<APB> (l, "dist_on", "Distorsion Active", false);
    add<APC> (l, "dist_type", "Distorsion Type", names (kNumDistTypes, distTypeName), 0);
    add<APF> (l, "dist_drive", "Distorsion Drive", juce::NormalisableRange<float> (0.0f, 1.0f), 0.3f, fmt (pct));
    add<APF> (l, "dist_tone", "Distorsion Ton", juce::NormalisableRange<float> (0.0f, 1.0f), 0.8f, fmt (pct));
    add<APF> (l, "dist_mix", "Distorsion Mix", juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f, fmt (pct));
    add<APB> (l, "cho_on", "Chorus Actif", false);
    add<APF> (l, "cho_rate", "Chorus Vitesse", juce::NormalisableRange<float> (0.0f, 1.0f), 0.3f, fmt (pct));
    add<APF> (l, "cho_depth", "Chorus Profondeur", juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f, fmt (pct));
    add<APF> (l, "cho_mix", "Chorus Mix", juce::NormalisableRange<float> (0.0f, 1.0f), 0.4f, fmt (pct));
    add<APB> (l, "dly_on", "Delay Actif", false);
    add<APB> (l, "dly_sync", "Delay Sync", true);
    add<APC> (l, "dly_div", "Delay Division", names (kNumSyncDivs, syncDivName), 5);
    juce::NormalisableRange<float> dms (10.0f, 2000.0f); dms.setSkewForCentre (300.0f);
    add<APF> (l, "dly_ms", "Delay Temps", dms, 350.0f, juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; }));
    add<APF> (l, "dly_fb", "Delay Feedback", juce::NormalisableRange<float> (0.0f, 0.95f), 0.35f, fmt (pct));
    add<APF> (l, "dly_damp", "Delay Amorti", juce::NormalisableRange<float> (0.0f, 1.0f), 0.4f, fmt (pct));
    add<APF> (l, "dly_mix", "Delay Mix", juce::NormalisableRange<float> (0.0f, 1.0f), 0.25f, fmt (pct));
    add<APB> (l, "dly_pp", "Delay Ping-pong", true);
    add<APB> (l, "rev_on", "Reverb Active", false);
    add<APF> (l, "rev_size", "Reverb Taille", juce::NormalisableRange<float> (0.0f, 1.0f), 0.7f, fmt (pct));
    add<APF> (l, "rev_damp", "Reverb Amorti", juce::NormalisableRange<float> (0.0f, 1.0f), 0.45f, fmt (pct));
    add<APF> (l, "rev_width", "Reverb Largeur", juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f, fmt (pct));
    add<APF> (l, "rev_mix", "Reverb Mix", juce::NormalisableRange<float> (0.0f, 1.0f), 0.25f, fmt (pct));
    return l;
}

// ====================================================================== ParamRefs
void ParamRefs::init (juce::AudioProcessorValueTreeState& s)
{
    auto g = [&] (const juce::String& id) { auto* p = s.getRawParameterValue (id); jassert (p != nullptr); return p; };
    for (int i = 0; i < kNumOscs; ++i)
    {
        auto& o = osc[i];
        o.on = g (pid::osc (i, "on")); o.mode = g (pid::osc (i, "mode")); o.table = g (pid::osc (i, "table"));
        for (int k = 0; k < 4; ++k) o.k[k] = g (pid::osc (i, ("k" + std::to_string (k + 1)).c_str()));
        o.level = g (pid::osc (i, "level")); o.pan = g (pid::osc (i, "pan")); o.oct = g (pid::osc (i, "oct"));
        o.semi = g (pid::osc (i, "semi")); o.fine = g (pid::osc (i, "fine")); o.uni = g (pid::osc (i, "uni"));
        o.det = g (pid::osc (i, "det")); o.width = g (pid::osc (i, "width")); o.route = g (pid::osc (i, "route"));
    }
    nzOn = g ("nz_on"); nzLevel = g ("nz_level"); nzColor = g ("nz_color"); nzStereo = g ("nz_stereo"); nzRoute = g ("nz_route");
    subOn = g ("sub_on"); subWave = g ("sub_wave"); subOct = g ("sub_oct"); subLevel = g ("sub_level"); subRoute = g ("sub_route");
    for (int f = 0; f < 2; ++f)
    {
        flt[f] = { g (pid::filter (f, "on")), g (pid::filter (f, "type")), g (pid::filter (f, "cutoff")), g (pid::filter (f, "reso")),
                   g (pid::filter (f, "drive")), g (pid::filter (f, "key")), g (pid::filter (f, "env")) };
    }
    serial = g ("filt_serial");
    for (int e = 0; e < kNumEnvs; ++e) env[e] = { g (pid::env (e, "a")), g (pid::env (e, "d")), g (pid::env (e, "s")), g (pid::env (e, "r")) };
    for (int i = 0; i < kNumLfos; ++i) lfo[i] = { g (pid::lfo (i, "shape")), g (pid::lfo (i, "rate")), g (pid::lfo (i, "sync")), g (pid::lfo (i, "div")), g (pid::lfo (i, "retrig")) };
    for (int m = 0; m < kNumModSlots; ++m) mod[m] = { g (pid::mod (m, "src")), g (pid::mod (m, "dst")), g (pid::mod (m, "amt")) };
    for (int m = 0; m < kNumMacros; ++m) macro[m] = g (pid::macro (m));
    poly = g ("poly"); legato = g ("legato"); glide = g ("glide"); bend = g ("bend"); velsens = g ("velsens"); master = g ("master");
    distOn = g ("dist_on"); distType = g ("dist_type"); distDrive = g ("dist_drive"); distTone = g ("dist_tone"); distMix = g ("dist_mix");
    choOn = g ("cho_on"); choRate = g ("cho_rate"); choDepth = g ("cho_depth"); choMix = g ("cho_mix");
    dlyOn = g ("dly_on"); dlySync = g ("dly_sync"); dlyDiv = g ("dly_div"); dlyMs = g ("dly_ms"); dlyFb = g ("dly_fb"); dlyDamp = g ("dly_damp"); dlyMix = g ("dly_mix"); dlyPP = g ("dly_pp");
    revOn = g ("rev_on"); revSize = g ("rev_size"); revDamp = g ("rev_damp"); revWidth = g ("rev_width"); revMix = g ("rev_mix");
}

void ParamRefs::fill (SynthParams& p) const
{
    auto f = [] (A a) { return a->load (std::memory_order_relaxed); };
    auto b = [&] (A a) { return f (a) > 0.5f; };
    auto i = [&] (A a) { return (int) std::lround (f (a)); };
    for (int n = 0; n < kNumOscs; ++n)
    {
        const auto& o = osc[n]; auto& d = p.osc[n];
        d.on = b (o.on); d.mode = i (o.mode); d.table = i (o.table);
        for (int k = 0; k < 4; ++k) d.k[k] = f (o.k[k]);
        d.level = f (o.level); d.pan = f (o.pan); d.octave = i (o.oct); d.semi = i (o.semi); d.fine = f (o.fine);
        d.unison = i (o.uni); d.detune = f (o.det); d.width = f (o.width); d.route = i (o.route);
    }
    p.noise = { b (nzOn), f (nzLevel), f (nzColor), b (nzStereo), i (nzRoute) };
    p.sub = { b (subOn), i (subWave), i (subOct) + 1, f (subLevel), i (subRoute) };
    for (int n = 0; n < 2; ++n)
        p.filter[n] = { b (flt[n].on), i (flt[n].type), f (flt[n].cutoff), f (flt[n].reso), f (flt[n].drive), f (flt[n].key), f (flt[n].env) };
    p.filterSerial = b (serial);
    for (int e = 0; e < kNumEnvs; ++e) p.env[e] = { f (env[e].a), f (env[e].d), f (env[e].s), f (env[e].r) };
    for (int n = 0; n < kNumLfos; ++n) p.lfo[n] = { i (lfo[n].shape), f (lfo[n].rate), b (lfo[n].sync), i (lfo[n].div), b (lfo[n].retrig) };
    for (int m = 0; m < kNumModSlots; ++m) p.mod[m] = { i (mod[m].src), i (mod[m].dst), f (mod[m].amt) };
    for (int m = 0; m < kNumMacros; ++m) p.macro[m] = f (macro[m]);
    p.polyphony = i (poly); p.legato = b (legato); p.glide = f (glide); p.bendRange = i (bend); p.velSens = f (velsens); p.masterDb = f (master);
    auto& x = p.fx;
    x.distOn = b (distOn); x.distType = i (distType); x.distDrive = f (distDrive); x.distTone = f (distTone); x.distMix = f (distMix);
    x.chorusOn = b (choOn); x.chorusRate = f (choRate); x.chorusDepth = f (choDepth); x.chorusMix = f (choMix);
    x.delayOn = b (dlyOn); x.delaySync = b (dlySync); x.delayDiv = i (dlyDiv); x.delayMs = f (dlyMs); x.delayFeedback = f (dlyFb);
    x.delayDamp = f (dlyDamp); x.delayMix = f (dlyMix); x.delayPingPong = b (dlyPP);
    x.reverbOn = b (revOn); x.reverbSize = f (revSize); x.reverbDamp = f (revDamp); x.reverbWidth = f (revWidth); x.reverbMix = f (revMix);
}
