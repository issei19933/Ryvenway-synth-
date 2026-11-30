#include "Presets.h"
#include "PluginProcessor.h"

namespace
{
using Values = std::vector<std::pair<const char*, float>>;
struct FactoryPreset { const char* name; Values values; };

// Rappels d'indices — modes : VA 0, WT 1, Additive 2, FM 3, AM 4, Ring 5, Granulaire 6, Spectrale 7, Sample 8
// Tables : Sinus 0, Analogique 1, Verre 2, Voix 3, Harmonique 4, Numerique 5, PWM 6, Fil Orange 7, Cristal 8, Sombre 9
// Filtres : LP12 0, LP24 1, Ladder 2, HP12 3, HP24 4, BP 5, Notch 6, Peak 7, Peigne 8
// Sources : Env2 1, Env3 2, LFO1 3, LFO2 4, Vel 5, Note 6, Molette 7, AT 8, Macro1-4 9-12, Alea 13, PB 14
// Destinations : osc n (0-2) = 1 + n*8 + [Niv 0, Haut 1, Pan 2, A 3, B 4, C 5, D 6, Desacc 7]
//                Bruit 25, Sub 26, F1 cut 27, F1 reso 28, F1 drive 29, F2 cut 30, F2 reso 31, F2 drive 32, LFO1 33, LFO2 34, Volume 35, Hauteur 36
const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list = {
        { "Init", {} },
        { "Fil Orange Lead", { { "o1_mode", 0 }, { "o1_uni", 5 }, { "o1_det", 0.22f }, { "o1_width", 0.7f }, { "o1_k3", 0.25f },
            { "o2_on", 1 }, { "o2_mode", 0 }, { "o2_k1", 0.5f }, { "o2_level", 0.45f }, { "o2_fine", 7 },
            { "f1_type", 1 }, { "f1_cutoff", 1800 }, { "f1_reso", 0.3f }, { "f1_env", 0.35f },
            { "e2_a", 0.002f }, { "e2_d", 0.45f }, { "e2_s", 0.2f }, { "e2_r", 0.3f },
            { "poly", 1 }, { "legato", 1 }, { "glide", 0.08f },
            { "l2_rate", 5.5f }, { "m1_src", 4 }, { "m1_dst", 36 }, { "m1_amt", 0.008f },
            { "m2_src", 9 }, { "m2_dst", 27 }, { "m2_amt", 0.4f },
            { "dly_on", 1 }, { "dly_div", 5 }, { "dly_mix", 0.2f }, { "rev_on", 1 }, { "rev_mix", 0.18f } } },
        { "Ryvenway Pad", { { "o1_mode", 1 }, { "o1_table", 2 }, { "o1_k1", 0.3f }, { "o1_uni", 6 }, { "o1_det", 0.18f }, { "o1_width", 1.0f },
            { "o2_on", 1 }, { "o2_mode", 1 }, { "o2_table", 3 }, { "o2_k1", 0.5f }, { "o2_oct", -1 }, { "o2_uni", 4 }, { "o2_level", 0.5f },
            { "e1_a", 1.4f }, { "e1_d", 2.0f }, { "e1_s", 0.85f }, { "e1_r", 3.0f },
            { "f1_type", 0 }, { "f1_cutoff", 3500 }, { "f1_reso", 0.1f },
            { "l1_rate", 0.12f }, { "m1_src", 3 }, { "m1_dst", 4 }, { "m1_amt", 0.25f }, { "m2_src", 3 }, { "m2_dst", 12 }, { "m2_amt", -0.2f },
            { "m3_src", 9 }, { "m3_dst", 4 }, { "m3_amt", 0.5f },
            { "cho_on", 1 }, { "rev_on", 1 }, { "rev_size", 0.9f }, { "rev_mix", 0.4f } } },
        { "Snowfall Granulaire", { { "o1_mode", 6 }, { "o1_k1", 0.06f }, { "o1_k2", 0.5f }, { "o1_k3", 0.55f }, { "o1_k4", 0.2f },
            { "o1_uni", 3 }, { "o1_det", 0.08f }, { "o1_width", 1.0f }, { "o1_level", 0.9f },
            { "o2_on", 1 }, { "o2_mode", 1 }, { "o2_table", 8 }, { "o2_k1", 0.2f }, { "o2_oct", 1 }, { "o2_level", 0.22f },
            { "e1_a", 0.3f }, { "e1_d", 3.0f }, { "e1_s", 0.6f }, { "e1_r", 3.5f }, { "f1_type", 0 }, { "f1_cutoff", 7000 },
            { "l1_shape", 6 }, { "l1_rate", 0.07f }, { "m1_src", 3 }, { "m1_dst", 4 }, { "m1_amt", 0.1f },
            { "m2_src", 9 }, { "m2_dst", 4 }, { "m2_amt", 0.6f },
            { "rev_on", 1 }, { "rev_size", 0.92f }, { "rev_mix", 0.45f }, { "dly_on", 1 }, { "dly_div", 4 }, { "dly_mix", 0.2f }, { "dly_fb", 0.45f } } },
        { "Cloche FM", { { "o1_mode", 3 }, { "o1_table", 0 }, { "o1_k2", 0.3f }, { "o1_k3", 7.0f / 19.0f }, { "o1_k4", 0.05f },
            { "e1_a", 0.002f }, { "e1_d", 3.0f }, { "e1_s", 0.0f }, { "e1_r", 2.0f },
            { "e2_a", 0.001f }, { "e2_d", 1.2f }, { "e2_s", 0.0f }, { "e2_r", 1.0f },
            { "m1_src", 1 }, { "m1_dst", 5 }, { "m1_amt", 0.45f }, { "m2_src", 5 }, { "m2_dst", 5 }, { "m2_amt", 0.2f },
            { "f1_on", 0 }, { "rev_on", 1 }, { "rev_mix", 0.3f }, { "cho_on", 1 }, { "cho_mix", 0.2f } } },
        { "Basse FM Sombre", { { "poly", 1 }, { "legato", 1 }, { "glide", 0.03f },
            { "o1_mode", 3 }, { "o1_table", 0 }, { "o1_k2", 0.25f }, { "o1_k3", 2.0f / 19.0f }, { "o1_k4", 0.2f },
            { "sub_on", 1 }, { "sub_level", 0.6f },
            { "f1_type", 1 }, { "f1_cutoff", 900 }, { "f1_reso", 0.2f }, { "f1_env", 0.25f }, { "f1_key", 0.5f },
            { "e1_a", 0.002f }, { "e1_d", 0.5f }, { "e1_s", 0.8f }, { "e1_r", 0.15f }, { "e2_a", 0.001f }, { "e2_d", 0.35f }, { "e2_s", 0.0f },
            { "m1_src", 1 }, { "m1_dst", 5 }, { "m1_amt", 0.35f }, { "dist_on", 1 }, { "dist_drive", 0.2f }, { "dist_mix", 0.5f } } },
        { "Orgue Additif", { { "o1_mode", 2 }, { "o1_k1", 0.7f }, { "o1_k2", 0.55f }, { "o1_k3", 0.2f },
            { "e1_a", 0.01f }, { "e1_d", 0.1f }, { "e1_s", 1.0f }, { "e1_r", 0.12f }, { "f1_on", 0 },
            { "l1_rate", 6.0f }, { "m1_src", 3 }, { "m1_dst", 2 }, { "m1_amt", 0.004f },
            { "cho_on", 1 }, { "cho_rate", 0.6f }, { "cho_depth", 0.6f }, { "cho_mix", 0.5f }, { "rev_on", 1 }, { "rev_mix", 0.2f } } },
        { "Choeur Spectral", { { "o1_mode", 7 }, { "o1_table", 3 }, { "o1_k1", 0.3f }, { "o1_k3", 0.15f }, { "o1_k4", 0.35f },
            { "o1_uni", 6 }, { "o1_det", 0.15f }, { "o1_width", 1.0f },
            { "e1_a", 0.8f }, { "e1_d", 1.0f }, { "e1_s", 0.9f }, { "e1_r", 2.5f },
            { "l1_shape", 1 }, { "l1_rate", 0.15f }, { "m1_src", 3 }, { "m1_dst", 4 }, { "m1_amt", 0.35f },
            { "f1_type", 0 }, { "f1_cutoff", 5000 }, { "cho_on", 1 }, { "rev_on", 1 }, { "rev_size", 0.85f }, { "rev_mix", 0.4f } } },
        { "Métal Ring", { { "o1_mode", 5 }, { "o1_table", 1 }, { "o1_k1", 0.2f }, { "o1_k2", 0.85f }, { "o1_k3", 0.63f },
            { "e1_a", 0.001f }, { "e1_d", 0.9f }, { "e1_s", 0.0f }, { "e1_r", 0.8f }, { "e2_a", 0.001f }, { "e2_d", 0.6f }, { "e2_s", 0.0f },
            { "m1_src", 1 }, { "m1_dst", 6 }, { "m1_amt", 0.15f }, { "f1_type", 0 }, { "f1_cutoff", 9000 },
            { "dly_on", 1 }, { "dly_div", 5 }, { "dly_mix", 0.25f }, { "rev_on", 1 }, { "rev_mix", 0.25f } } },
        { "Trémolo AM", { { "o1_mode", 4 }, { "o1_table", 1 }, { "o1_k1", 0.45f }, { "o1_k2", 0.7f }, { "o1_k3", 1.0f / 19.0f }, { "o1_k4", 0.3f }, { "o1_uni", 3 },
            { "e1_a", 0.02f }, { "e1_d", 0.8f }, { "e1_s", 0.7f }, { "e1_r", 0.6f }, { "f1_cutoff", 3500 },
            { "l1_rate", 5.0f }, { "m1_src", 3 }, { "m1_dst", 35 }, { "m1_amt", 0.25f }, { "cho_on", 1 }, { "rev_on", 1 } } },
        { "Piano Feutré", { { "o1_mode", 8 }, { "o1_k1", 0.0f }, { "e1_a", 0.001f }, { "e1_d", 1.0f }, { "e1_s", 1.0f }, { "e1_r", 0.5f },
            { "f1_type", 0 }, { "f1_cutoff", 5000 }, { "f1_key", 0.6f }, { "m1_src", 5 }, { "m1_dst", 27 }, { "m1_amt", 0.3f },
            { "velsens", 0.8f }, { "rev_on", 1 }, { "rev_size", 0.75f }, { "rev_mix", 0.3f } } },
        { "Apocalypse Cuivres", { { "o1_mode", 0 }, { "o1_uni", 4 }, { "o1_det", 0.15f },
            { "o2_on", 1 }, { "o2_mode", 0 }, { "o2_fine", -9 }, { "o2_uni", 4 }, { "o2_det", 0.2f }, { "o2_oct", -1 }, { "o2_level", 0.6f },
            { "f1_type", 2 }, { "f1_cutoff", 450 }, { "f1_reso", 0.25f }, { "f1_drive", 0.35f }, { "f1_env", 0.45f },
            { "e2_a", 0.09f }, { "e2_d", 0.7f }, { "e2_s", 0.4f }, { "e2_r", 0.5f }, { "e1_a", 0.05f }, { "e1_d", 0.5f }, { "e1_s", 0.85f }, { "e1_r", 0.5f },
            { "m1_src", 5 }, { "m1_dst", 27 }, { "m1_amt", 0.2f },
            { "dist_on", 1 }, { "dist_drive", 0.15f }, { "dist_mix", 0.4f }, { "rev_on", 1 }, { "rev_size", 0.8f }, { "rev_mix", 0.3f } } },
        { "Souffle de Vent", { { "o1_on", 0 }, { "nz_on", 1 }, { "nz_level", 1.0f },
            { "f1_type", 5 }, { "f1_cutoff", 900 }, { "f1_reso", 0.45f }, { "f1_key", 0.0f },
            { "l1_shape", 6 }, { "l1_rate", 0.25f }, { "m1_src", 3 }, { "m1_dst", 27 }, { "m1_amt", 0.25f },
            { "l2_rate", 0.1f }, { "m2_src", 4 }, { "m2_dst", 28 }, { "m2_amt", 0.15f },
            { "e1_a", 0.6f }, { "e1_s", 1.0f }, { "e1_r", 3.0f }, { "master", 3.0f }, { "rev_on", 1 }, { "rev_mix", 0.45f }, { "rev_size", 0.9f } } },
        { "Pluck Numérique", { { "o1_mode", 1 }, { "o1_table", 5 }, { "o1_k1", 0.1f }, { "o1_uni", 2 }, { "o1_det", 0.1f },
            { "e1_a", 0.001f }, { "e1_d", 0.35f }, { "e1_s", 0.0f }, { "e1_r", 0.3f },
            { "m1_src", 1 }, { "m1_dst", 4 }, { "m1_amt", 0.5f },
            { "f1_type", 1 }, { "f1_cutoff", 1500 }, { "f1_env", 0.4f }, { "f1_reso", 0.3f },
            { "dly_on", 1 }, { "dly_div", 9 }, { "dly_fb", 0.45f }, { "dly_mix", 0.3f }, { "rev_on", 1 }, { "rev_mix", 0.2f } } },
        { "Sub Drop", { { "poly", 1 }, { "o1_mode", 1 }, { "o1_table", 0 }, { "o1_oct", -1 },
            { "e1_a", 0.001f }, { "e1_d", 1.5f }, { "e1_s", 0.0f }, { "e1_r", 0.4f }, { "e3_a", 0.001f }, { "e3_d", 0.25f }, { "e3_s", 0.0f },
            { "m1_src", 2 }, { "m1_dst", 36 }, { "m1_amt", 0.5f }, { "f1_on", 0 },
            { "dist_on", 1 }, { "dist_drive", 0.25f }, { "dist_mix", 0.6f } } },
        { "Peigne Cristallin", { { "o1_level", 0.3f }, { "nz_on", 1 }, { "nz_level", 0.4f },
            { "f1_type", 8 }, { "f1_cutoff", 261.6f }, { "f1_reso", 0.9f }, { "f1_key", 1.0f },
            { "e1_a", 0.001f }, { "e1_d", 1.5f }, { "e1_s", 0.0f }, { "e1_r", 1.0f }, { "rev_on", 1 }, { "rev_mix", 0.3f } } },
        { "Hybride Ryvenway", { { "o1_mode", 1 }, { "o1_table", 7 }, { "o1_k1", 0.25f }, { "o1_uni", 4 },
            { "o2_on", 1 }, { "o2_mode", 6 }, { "o2_level", 0.5f }, { "o2_k1", 0.3f }, { "o2_k2", 0.3f }, { "o2_k3", 0.6f }, { "o2_k4", 0.4f }, { "o2_route", 1 },
            { "o3_on", 1 }, { "o3_mode", 3 }, { "o3_table", 0 }, { "o3_oct", 1 }, { "o3_level", 0.25f }, { "o3_k2", 0.2f }, { "o3_k3", 4.0f / 19.0f },
            { "f1_type", 1 }, { "f1_cutoff", 2500 }, { "f1_env", 0.2f }, { "f2_on", 1 }, { "f2_type", 5 }, { "f2_cutoff", 2000 }, { "f2_reso", 0.3f },
            { "e1_a", 0.4f }, { "e1_r", 2.0f },
            { "m1_src", 9 }, { "m1_dst", 4 }, { "m1_amt", 0.6f }, { "m2_src", 10 }, { "m2_dst", 27 }, { "m2_amt", 0.5f },
            { "m3_src", 11 }, { "m3_dst", 12 }, { "m3_amt", 0.7f }, { "m4_src", 12 }, { "m4_dst", 21 }, { "m4_amt", 0.6f },
            { "l1_rate", 0.2f }, { "m5_src", 3 }, { "m5_dst", 4 }, { "m5_amt", 0.15f },
            { "rev_on", 1 }, { "dly_on", 1 } } },
    };
    return list;
}
} // namespace

juce::StringArray PresetManager::getFactoryNames() const
{
    juce::StringArray a; for (auto& p : factoryPresets()) a.add (juce::String::fromUTF8 (p.name)); return a;
}

juce::File PresetManager::getUserFolder() const
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Ryvenway").getChildFile ("Ryvenway Synth Presets");
    if (! f.exists()) f.createDirectory();
    return f;
}

juce::StringArray PresetManager::getUserNames() const
{
    juce::StringArray a;
    for (auto& f : getUserFolder().findChildFiles (juce::File::findFiles, false, "*.rvpreset"))
        a.add (f.getFileNameWithoutExtension());
    a.sort (true);
    return a;
}

void PresetManager::loadFactory (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (auto* p : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& [id, v] : list[(size_t) index].values)
        if (auto* rp = proc.apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (v));
    proc.resetSamplesToDefault();
    currentName = juce::String::fromUTF8 (list[(size_t) index].name);
}

bool PresetManager::saveUser (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto xml = proc.createStateXml();
    if (xml == nullptr) return false;
    xml->setAttribute ("presetName", name);
    if (! xml->writeTo (getUserFolder().getChildFile (name + ".rvpreset"))) return false;
    currentName = name;
    return true;
}

bool PresetManager::loadUser (const juce::String& name)
{
    auto f = getUserFolder().getChildFile (name + ".rvpreset");
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return false;
    proc.applyStateXml (*xml);
    currentName = name;
    return true;
}
