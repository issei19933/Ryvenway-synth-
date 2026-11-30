// Ryvenway Synth — interface graphique
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "LookAndFeel.h"

using APVTS = juce::AudioProcessorValueTreeState;

// ============================================================== widgets de base
class Knob : public juce::Component
{
public:
    Knob (APVTS& s, const juce::String& id, const juce::String& name, bool bipolar = false);
    ~Knob() override { slider.removeMouseListener (this); }
    void setLabel (const juce::String& t) { nameText = t; if (! showingValue) label.setText (t, juce::dontSendNotification); }
    void resized() override;
    juce::Slider slider;
private:
    void mouseEnter (const juce::MouseEvent&) override { showValue(); }
    void mouseExit (const juce::MouseEvent&) override  { if (! slider.isMouseButtonDown()) showName(); }
    void mouseUp (const juce::MouseEvent&) override    { if (! slider.isMouseOver()) showName(); }
    void showValue() { showingValue = true; label.setColour (juce::Label::textColourId, theme::orangeHi); label.setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification); }
    void showName()  { showingValue = false; label.setColour (juce::Label::textColourId, theme::dim); label.setText (nameText, juce::dontSendNotification); }
    juce::Label label;
    juce::String nameText;
    bool showingValue = false;
    std::unique_ptr<APVTS::SliderAttachment> att;
};

class Choice : public juce::Component
{
public:
    Choice (APVTS& s, const juce::String& id, const juce::String& title = {}, bool attach = true);
    void resized() override;
    juce::ComboBox box;
private:
    juce::Label label;
    std::unique_ptr<APVTS::ComboBoxAttachment> att;
};

class Toggle : public juce::ToggleButton
{
public:
    Toggle (APVTS& s, const juce::String& id, const juce::String& buttonText) : juce::ToggleButton (buttonText)
    { att = std::make_unique<APVTS::ButtonAttachment> (s, id, *this); }
private:
    std::unique_ptr<APVTS::ButtonAttachment> att;
};

class Panel : public juce::Component
{
public:
    explicit Panel (juce::String t) : title (std::move (t)) {}
    void paint (juce::Graphics& g) override;
    juce::Rectangle<int> content() const { return getLocalBounds().reduced (10, 8).withTrimmedTop (24); }
    juce::Rectangle<int> headerRight (int w) const { return { getWidth() - w - 8, 6, w, 20 }; }
    juce::String title;
};

// ============================================================== vues
class WaveView : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
    std::vector<float> data = std::vector<float> (256, 0.0f);
    bool sampleMode = false; float marker = -1.0f, marker2 = -1.0f;
};

class EnvView : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
    rsynth::EnvParams env;
};

class LfoView : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
    int shape = 0;
};

class FilterView : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
    rsynth::FilterParams fp;
};

class ScopeView : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
    std::vector<float> data = std::vector<float> (512, 0.0f);
};

// ============================================================== pages
class Page : public juce::Component
{
public:
    virtual void refresh (const rsynth::SynthParams&) {}
};

class OscPanel : public Panel
{
public:
    OscPanel (RyvenwaySynthProcessor& p, int index);
    void refresh (const rsynth::SynthParams& sp);
    void resized() override;
private:
    RyvenwaySynthProcessor& proc;
    int index; int lastMode = -1;
    Toggle onBtn;
    Choice mode, table, route;
    WaveView wave;
    std::unique_ptr<Knob> k[4];
    Knob level, pan, oct, semi, fine, uni, det, width;
    juce::TextButton loadBtn { "Charger un sample..." };
    juce::Label sampleLabel, hintLabel;
    std::unique_ptr<juce::FileChooser> chooser;
};

class OscPage : public Page
{
public:
    explicit OscPage (RyvenwaySynthProcessor& p);
    void refresh (const rsynth::SynthParams& sp) override { for (auto& o : oscs) o->refresh (sp); }
    void resized() override;
private:
    std::unique_ptr<OscPanel> oscs[rsynth::kNumOscs];
    Panel noisePanel { "BRUIT" }, subPanel { "SUB" }, voicePanel { "VOIX" };
    Toggle noiseOn, noiseStereo; Knob noiseLevel, noiseColor; Choice noiseRoute;
    Toggle subOn; Choice subWave, subOct, subRoute; Knob subLevel;
    Knob poly, glide, bend, velsens; Toggle legato;
};

class FilterEnvPage : public Page
{
public:
    explicit FilterEnvPage (RyvenwaySynthProcessor& p);
    void refresh (const rsynth::SynthParams& sp) override;
    void resized() override;
private:
    struct FilterBlock { Panel panel; Toggle on; Choice type; FilterView view; Knob cutoff, reso, drive, key, env; };
    struct EnvBlock    { Panel panel; EnvView view; Knob a, d, s, r; };
    struct LfoBlock    { Panel panel; LfoView view; Choice shape, div; Knob rate; Toggle sync, retrig; };
    std::unique_ptr<FilterBlock> filters[2];
    std::unique_ptr<EnvBlock> envs[rsynth::kNumEnvs];
    std::unique_ptr<LfoBlock> lfos[rsynth::kNumLfos];
    Toggle serial;
};

class ModPage : public Page
{
public:
    explicit ModPage (RyvenwaySynthProcessor& p);
    void resized() override;
    void paint (juce::Graphics& g) override;
private:
    struct Row { juce::Label num; std::unique_ptr<Choice> src, dst; std::unique_ptr<juce::Slider> amt; std::unique_ptr<APVTS::SliderAttachment> att; };
    Panel matrixPanel { "MATRICE DE MODULATION" }, macroPanel { "MACROS" }, guidePanel { "GUIDE DES MODES" };
    Row rows[rsynth::kNumModSlots];
    std::unique_ptr<Knob> macros[rsynth::kNumMacros];
    juce::Label guide;
};

class FxPage : public Page
{
public:
    explicit FxPage (RyvenwaySynthProcessor& p);
    void resized() override;
    void refresh (const rsynth::SynthParams& sp) override
    {
        dlyMs.setAlpha (sp.fx.delaySync ? 0.35f : 1.0f);  dlyMs.setEnabled (! sp.fx.delaySync);
        dlyDiv.setAlpha (sp.fx.delaySync ? 1.0f : 0.35f); dlyDiv.setEnabled (sp.fx.delaySync);
    }
private:
    Panel distPanel { "DISTORSION" }, choPanel { "CHORUS" }, dlyPanel { "DELAY" }, revPanel { "REVERB" };
    Toggle distOn, choOn, dlyOn, revOn, dlySync, dlyPP;
    Choice distType, dlyDiv;
    Knob distDrive, distTone, distMix, choRate, choDepth, choMix, dlyMs, dlyFb, dlyDamp, dlyMix, revSize, revDamp, revWidth, revMix;
};

// ============================================================== éditeur
class RyvenwaySynthEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RyvenwaySynthEditor (RyvenwaySynthProcessor&);
    ~RyvenwaySynthEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void selectTab (int t) { showTab (t); }

private:
    void timerCallback() override;
    void showTab (int t);
    void refreshPresetList();
    void presetChosen();
    void stepPreset (int delta);
    void savePresetDialog();

    RyvenwaySynthProcessor& proc;
    RyvenLookAndFeel lnf;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Sauver" };
    std::unique_ptr<Knob> macroKnobs[rsynth::kNumMacros], masterKnob;
    juce::Label voicesLabel;
    ScopeView scope;
    juce::TextButton tabs[4];
    std::unique_ptr<Page> pages[4];
    int currentTab = 0;
    juce::MidiKeyboardComponent keyboard;
    juce::StringArray userNames;
    bool updatingPresetBox = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RyvenwaySynthEditor)
};
