#include "PluginEditor.h"

namespace
{
inline juce::String U8 (const char* s) { return juce::String::fromUTF8 (s); }

// répartit des composants à largeur égale sur une ligne
void row (juce::Rectangle<int> r, std::initializer_list<juce::Component*> items, int gap = 4)
{
    const int n = (int) items.size();
    if (n == 0) return;
    const int w = (r.getWidth() - gap * (n - 1)) / n;
    int i = 0;
    for (auto* c : items) { if (c) c->setBounds (r.getX() + i * (w + gap), r.getY(), w, r.getHeight()); ++i; }
}

void drawGrid (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (juce::Colour (0xff0a0b0e)); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (theme::edge.withAlpha (0.5f));
    for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * i / 4.0f), r.getX() + 2, r.getRight() - 2);
    for (int i = 1; i < 8; ++i) g.drawVerticalLine ((int) (r.getX() + r.getWidth() * i / 8.0f), r.getY() + 2, r.getBottom() - 2);
}

void strokeGlow (juce::Graphics& g, const juce::Path& p, float w = 2.0f)
{
    g.setColour (theme::orange.withAlpha (0.18f)); g.strokePath (p, juce::PathStrokeType (w * 3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (theme::orange); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace

// ================================================================== widgets
Knob::Knob (APVTS& s, const juce::String& id, const juce::String& name, bool bipolar) : nameText (name)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setMouseDragSensitivity (220);
    addAndMakeVisible (slider);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (theme::font (11.5f));
    label.setColour (juce::Label::textColourId, theme::dim);
    label.setInterceptsMouseClicks (false, false);
    label.setMinimumHorizontalScale (0.6f);
    label.setText (name, juce::dontSendNotification);
    addAndMakeVisible (label);
    att = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
    if (auto* p = s.getParameter (id)) slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    slider.addMouseListener (this, false);
    slider.onValueChange = [this] { if (showingValue) showValue(); };
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromBottom (15));
    slider.setBounds (r);
}

Choice::Choice (APVTS& s, const juce::String& id, const juce::String& title, bool attach)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id))) box.addItemList (p->choices, 1);
    addAndMakeVisible (box);
    if (title.isNotEmpty())
    {
        label.setText (title, juce::dontSendNotification);
        label.setFont (theme::font (11.0f));
        label.setColour (juce::Label::textColourId, theme::dim);
        addAndMakeVisible (label);
    }
    if (attach) att = std::make_unique<APVTS::ComboBoxAttachment> (s, id, box);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    if (label.isVisible() && label.getText().isNotEmpty()) label.setBounds (r.removeFromTop (14));
    box.setBounds (r);
}

void Panel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (theme::panel); g.fillRoundedRectangle (r, 7.0f);
    g.setColour (theme::edge); g.drawRoundedRectangle (r, 7.0f, 1.0f);
    g.setColour (theme::orange); g.fillRect (12.0f, 27.0f, 22.0f, 2.0f);
    g.setColour (theme::text); g.setFont (theme::font (12.5f, true));
    g.drawText (title, 12, 6, getWidth() - 24, 18, juce::Justification::centredLeft);
}

// ================================================================== vues
void WaveView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawGrid (g, r);
    auto inner = r.reduced (6.0f, 8.0f);
    const int n = (int) data.size();
    if (sampleMode)
    {
        g.setColour (theme::orange.withAlpha (0.55f));
        for (int i = 0; i < n; ++i)
        {
            const float x = inner.getX() + inner.getWidth() * (float) i / (float) n;
            const float h = juce::jlimit (0.0f, 1.0f, data[(size_t) i]) * inner.getHeight() * 0.5f;
            g.fillRect (x, inner.getCentreY() - h, juce::jmax (1.0f, inner.getWidth() / (float) n - 0.5f), h * 2.0f + 1.0f);
        }
        auto drawMarker = [&] (float m, juce::Colour c)
        {
            if (m < 0.0f) return;
            const float x = inner.getX() + inner.getWidth() * juce::jlimit (0.0f, 1.0f, m);
            g.setColour (c); g.fillRect (x - 1.0f, r.getY() + 3.0f, 2.0f, r.getHeight() - 6.0f);
        };
        drawMarker (marker, theme::orangeHi);
        drawMarker (marker2, theme::text.withAlpha (0.6f));
        return;
    }
    float peak = 0.0f;
    for (auto v : data) peak = juce::jmax (peak, std::abs (v));
    const float scale = peak > 1.0f ? 1.0f / peak : 1.0f;
    juce::Path p;
    for (int i = 0; i < n; ++i)
    {
        const float x = inner.getX() + inner.getWidth() * (float) i / (float) (n - 1);
        const float y = inner.getCentreY() - data[(size_t) i] * scale * inner.getHeight() * 0.5f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    juce::Path fill (p);
    fill.lineTo (inner.getRight(), inner.getCentreY()); fill.lineTo (inner.getX(), inner.getCentreY()); fill.closeSubPath();
    g.setColour (theme::orange.withAlpha (0.08f)); g.fillPath (fill);
    strokeGlow (g, p);
}

void EnvView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawGrid (g, r);
    auto in = r.reduced (6.0f, 8.0f);
    auto tw = [] (float t) { return std::sqrt (juce::jlimit (0.0f, 16.0f, t) / 16.0f); };
    const float wa = tw (env.a), wd = tw (env.d), wr = tw (env.r), ws = 0.25f;
    const float total = wa + wd + ws + wr + 1.0e-3f;
    const float W = in.getWidth();
    float x = in.getX();
    juce::Path p; p.startNewSubPath (x, in.getBottom());
    x += W * wa / total;            p.lineTo (x, in.getY());
    const float sy = in.getBottom() - env.s * in.getHeight();
    const float x2 = x + W * wd / total;
    p.quadraticTo (x + (x2 - x) * 0.2f, sy, x2, sy); x = x2;
    x += W * ws / total;            p.lineTo (x, sy);
    const float x3 = x + W * wr / total;
    p.quadraticTo (x + (x3 - x) * 0.2f, in.getBottom(), x3, in.getBottom());
    juce::Path fill (p); fill.closeSubPath();
    g.setColour (theme::orange.withAlpha (0.1f)); g.fillPath (fill);
    strokeGlow (g, p);
}

void LfoView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawGrid (g, r);
    auto in = r.reduced (6.0f, 8.0f);
    juce::Path p;
    const int n = 200;
    for (int i = 0; i <= n; ++i)
    {
        const float ph = std::fmod ((float) i / (float) n * 2.0f, 1.0f);
        const float v = rsynth::Lfo::preview (shape, ph);
        const float x = in.getX() + in.getWidth() * (float) i / (float) n;
        const float y = in.getCentreY() - v * in.getHeight() * 0.45f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    strokeGlow (g, p);
}

void FilterView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawGrid (g, r);
    auto in = r.reduced (6.0f, 8.0f);
    const float fc = juce::jlimit (20.0f, 20000.0f, fp.cutoff), res = fp.reso;
    juce::Path p;
    const int n = 160;
    for (int i = 0; i <= n; ++i)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) i / (float) n);
        const float w = f / fc;
        auto den = [w] (float k) { return std::sqrt ((1.0f - w * w) * (1.0f - w * w) + (w * k) * (w * k)); };
        const float k = juce::jmax (0.025f, 2.0f - 1.975f * res);
        float mag = 1.0f;
        switch (fp.type)
        {
            case rsynth::fLP12:  mag = 1.0f / den (k); break;
            case rsynth::fLP24:
            case rsynth::fLadder:mag = (1.0f / den (1.414f - 0.4f * res)) * (1.0f / den (juce::jmax (0.03f, 2.0f - 1.97f * res))); break;
            case rsynth::fHP12:  mag = w * w / den (k); break;
            case rsynth::fHP24:  mag = (w * w / den (1.414f - 0.4f * res)) * (w * w / den (juce::jmax (0.03f, 2.0f - 1.97f * res))); break;
            case rsynth::fBP:    mag = w * k / den (k); break;
            case rsynth::fNotch: mag = std::abs (1.0f - w * w) / den (k); break;
            case rsynth::fPeak:  mag = (1.0f + w * w) / den (k); break;
            case rsynth::fComb:
            {
                const float fb = res * 0.97f;
                mag = (1.0f - fb * 0.5f) / std::sqrt (juce::jmax (1.0e-4f, 1.0f + fb * fb - 2.0f * fb * std::cos (juce::MathConstants<float>::twoPi * w)));
                break;
            }
            default: break;
        }
        const float dbv = juce::jlimit (-36.0f, 18.0f, 20.0f * std::log10 (juce::jmax (1.0e-5f, mag)));
        const float x = in.getX() + in.getWidth() * (float) i / (float) n;
        const float y = in.getY() + in.getHeight() * (18.0f - dbv) / 54.0f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    if (! fp.on) { g.setColour (theme::dim); g.strokePath (p, juce::PathStrokeType (1.5f)); return; }
    strokeGlow (g, p);
}

void ScopeView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawGrid (g, r);
    auto in = r.reduced (4.0f, 6.0f);
    juce::Path p;
    const int n = (int) data.size();
    for (int i = 0; i < n; ++i)
    {
        const float x = in.getX() + in.getWidth() * (float) i / (float) (n - 1);
        const float y = in.getCentreY() - juce::jlimit (-1.0f, 1.0f, data[(size_t) i]) * in.getHeight() * 0.5f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    strokeGlow (g, p, 1.5f);
    g.setColour (theme::dim); g.setFont (theme::font (10.0f, true));
    g.drawText ("OSCILLOSCOPE", r.reduced (8, 4), juce::Justification::topLeft);
}

// ================================================================== OSC PANEL
OscPanel::OscPanel (RyvenwaySynthProcessor& p, int i)
    : Panel ("OSCILLATEUR " + juce::String (i + 1)), proc (p), index (i),
      onBtn (p.apvts, pid::osc (i, "on"), "Actif"),
      mode (p.apvts, pid::osc (i, "mode"), {}, false),
      table (p.apvts, pid::osc (i, "table")),
      route (p.apvts, pid::osc (i, "route")),
      level (p.apvts, pid::osc (i, "level"), "Niveau"),
      pan (p.apvts, pid::osc (i, "pan"), "Pan", true),
      oct (p.apvts, pid::osc (i, "oct"), "Octave", true),
      semi (p.apvts, pid::osc (i, "semi"), "Demi-ton", true),
      fine (p.apvts, pid::osc (i, "fine"), "Fin", true),
      uni (p.apvts, pid::osc (i, "uni"), "Unisson"),
      det (p.apvts, pid::osc (i, "det"), U8 ("Désaccord")),
      width (p.apvts, pid::osc (i, "width"), "Largeur")
{
    for (int j = 0; j < 4; ++j)
    {
        k[j] = std::make_unique<Knob> (p.apvts, pid::osc (i, ("k" + std::to_string (j + 1)).c_str()), "Macro");
        addAndMakeVisible (*k[j]);
    }
    for (auto* c : std::initializer_list<juce::Component*> { &onBtn, &mode, &table, &route, &wave, &level, &pan, &oct, &semi, &fine, &uni, &det, &width, &loadBtn, &sampleLabel, &hintLabel })
        addAndMakeVisible (c);

    // le mode est piloté à la main : un changement par l'utilisateur applique des réglages de départ adaptés
    mode.box.onChange = [this]
    {
        const int m = mode.box.getSelectedItemIndex();
        if (m < 0) return;
        auto* mp = proc.apvts.getParameter (pid::osc (index, "mode"));
        if (mp == nullptr || juce::roundToInt (mp->convertFrom0to1 (mp->getValue())) == m) return;
        mp->beginChangeGesture(); mp->setValueNotifyingHost (mp->convertTo0to1 ((float) m)); mp->endChangeGesture();
        for (int j = 0; j < 4; ++j)
            if (auto* kp = proc.apvts.getParameter (pid::osc (index, ("k" + std::to_string (j + 1)).c_str())))
            { kp->beginChangeGesture(); kp->setValueNotifyingHost (rsynth::oscKnobDefault (m, j)); kp->endChangeGesture(); }
        if (m == rsynth::mFM)
            if (auto* tp = proc.apvts.getParameter (pid::osc (index, "table"))) tp->setValueNotifyingHost (tp->convertTo0to1 ((float) rsynth::tblSinus));
    };
    mode.box.setTooltip (U8 ("Type de synthèse de l'oscillateur"));
    table.box.setTooltip (U8 ("Table d'ondes (Wavetable, porteuse FM/AM/Ring, source Spectrale)"));
    route.box.setTooltip (U8 ("Destination du signal : filtre 1, filtre 2, les deux, ou direct"));

    sampleLabel.setFont (theme::font (11.0f));
    sampleLabel.setColour (juce::Label::textColourId, theme::dim);
    sampleLabel.setMinimumHorizontalScale (0.5f);
    hintLabel.setFont (theme::font (11.0f));
    hintLabel.setColour (juce::Label::textColourId, theme::dim);

    loadBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Choisir un sample", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f.existsAsFile() && ! proc.loadSampleFile (index, f))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Ryvenway Synth", U8 ("Impossible de lire ce fichier audio."));
            });
    };
}

void OscPanel::resized()
{
    onBtn.setBounds (headerRight (74));
    auto r = content();
    auto r1 = r.removeFromTop (26);
    mode.setBounds (r1.removeFromLeft (r1.getWidth() / 2 - 2));
    r1.removeFromLeft (4); table.setBounds (r1);
    r.removeFromTop (6);
    wave.setBounds (r.removeFromTop (80));
    r.removeFromTop (6);
    auto r3 = r.removeFromTop (24);
    loadBtn.setBounds (r3.removeFromLeft (150));
    r3.removeFromLeft (6);
    sampleLabel.setBounds (r3);
    hintLabel.setBounds (r3.withX (loadBtn.getX()).withWidth (r3.getRight() - loadBtn.getX()));
    r.removeFromTop (6);
    row (r.removeFromTop (72), { k[0].get(), k[1].get(), k[2].get(), k[3].get() });
    r.removeFromTop (4);
    row (r.removeFromTop (60), { &level, &pan, &oct, &semi, &fine });
    auto r6 = r.removeFromTop (60);
    auto rr = r6.removeFromRight (120);
    route.setBounds (rr.withSizeKeepingCentre (rr.getWidth(), 26));
    row (r6, { &uni, &det, &width });
}

void OscPanel::refresh (const rsynth::SynthParams& sp)
{
    const auto& op = sp.osc[index];
    if (mode.box.getSelectedItemIndex() != op.mode) mode.box.setSelectedItemIndex (op.mode, juce::dontSendNotification);
    if (op.mode != lastMode)
    {
        lastMode = op.mode;
        for (int j = 0; j < 4; ++j) k[j]->setLabel (U8 (rsynth::oscKnobName (op.mode, j)));
        const bool usesSample = rsynth::modeUsesSample (op.mode);
        loadBtn.setVisible (usesSample); sampleLabel.setVisible (usesSample); hintLabel.setVisible (! usesSample);
        table.setEnabled (rsynth::modeUsesTable (op.mode));
        table.setAlpha (rsynth::modeUsesTable (op.mode) ? 1.0f : 0.35f);
        static const char* hints[] = {
            "Oscillateurs analogiques virtuels (polyBLEP)", "Lecture de table d'ondes + warp, sync, crush",
            "Synthèse additive : 1 à 256 harmoniques", "Modulation de fréquence (phase) avec feedback",
            "Modulation d'amplitude", "Modulation en anneau (ratio libre, inharmonique)",
            "Granulaire sur le sample chargé", "Spectrale : décalage, peigne et flou du spectre", "Lecteur de sample" };
        hintLabel.setText (U8 (hints[op.mode]), juce::dontSendNotification);
    }
    if (rsynth::modeUsesSample (op.mode)) sampleLabel.setText (proc.getSampleName (index), juce::dontSendNotification);

    wave.sampleMode = proc.engine.renderOscPreview (sp, index, wave.data.data(), (int) wave.data.size());
    wave.marker = wave.sampleMode ? op.k[0] : -1.0f;
    wave.marker2 = (op.mode == rsynth::mSample && op.k[1] > 0.01f) ? op.k[0] + op.k[1] * (1.0f - op.k[0]) : -1.0f;
    setAlpha (op.on ? 1.0f : 0.55f);
    wave.repaint();
}

// ================================================================== OSC PAGE
OscPage::OscPage (RyvenwaySynthProcessor& p)
    : noiseOn (p.apvts, "nz_on", "Actif"), noiseStereo (p.apvts, "nz_stereo", U8 ("Stéréo")),
      noiseLevel (p.apvts, "nz_level", "Niveau"), noiseColor (p.apvts, "nz_color", "Couleur", true), noiseRoute (p.apvts, "nz_route", "Routage"),
      subOn (p.apvts, "sub_on", "Actif"), subWave (p.apvts, "sub_wave", "Forme"), subOct (p.apvts, "sub_oct", "Octave"), subRoute (p.apvts, "sub_route", "Routage"),
      subLevel (p.apvts, "sub_level", "Niveau"),
      poly (p.apvts, "poly", "Polyphonie"), glide (p.apvts, "glide", "Portamento"), bend (p.apvts, "bend", "Pitch bend"),
      velsens (p.apvts, "velsens", U8 ("Vélocité")), legato (p.apvts, "legato", "Legato")
{
    for (int i = 0; i < rsynth::kNumOscs; ++i) { oscs[i] = std::make_unique<OscPanel> (p, i); addAndMakeVisible (*oscs[i]); }
    for (auto* c : std::initializer_list<juce::Component*> { &noisePanel, &subPanel, &voicePanel }) addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &noiseOn, &noiseStereo, &noiseLevel, &noiseColor, &noiseRoute }) noisePanel.addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &subOn, &subWave, &subOct, &subRoute, &subLevel }) subPanel.addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &poly, &glide, &bend, &velsens, &legato }) voicePanel.addAndMakeVisible (c);
}

void OscPage::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (390);
    const int w = (top.getWidth() - 16) / 3;
    for (int i = 0; i < rsynth::kNumOscs; ++i) oscs[i]->setBounds (top.getX() + i * (w + 8), top.getY(), w, top.getHeight());
    r.removeFromTop (8);
    noisePanel.setBounds (r.removeFromLeft (360)); r.removeFromLeft (8);
    subPanel.setBounds (r.removeFromLeft (380)); r.removeFromLeft (8);
    voicePanel.setBounds (r);

    {
        noiseOn.setBounds (noisePanel.headerRight (74));
        auto c = noisePanel.content();
        auto right = c.removeFromRight (140);
        row (c, { &noiseLevel, &noiseColor });
        noiseRoute.setBounds (right.removeFromTop (44).reduced (0, 2));
        noiseStereo.setBounds (right.removeFromTop (30).reduced (0, 3));
    }
    {
        subOn.setBounds (subPanel.headerRight (74));
        auto c = subPanel.content();
        auto left = c.removeFromLeft (90);
        subLevel.setBounds (left);
        c.removeFromLeft (8);
        auto top2 = c.removeFromTop (44);
        row (top2, { &subWave, &subOct }, 6);
        subRoute.setBounds (c.removeFromTop (44).withWidth (top2.getWidth() / 2 - 3));
    }
    {
        auto c = voicePanel.content();
        auto right = c.removeFromRight (110);
        legato.setBounds (right.withSizeKeepingCentre (100, 28));
        row (c, { &poly, &glide, &bend, &velsens });
    }
}

// ================================================================== FILTRES & ENV
FilterEnvPage::FilterEnvPage (RyvenwaySynthProcessor& p) : serial (p.apvts, "filt_serial", U8 ("Série F1 → F2"))
{
    for (int f = 0; f < 2; ++f)
    {
        filters[f].reset (new FilterBlock { Panel ("FILTRE " + juce::String (f + 1)),
            Toggle (p.apvts, pid::filter (f, "on"), "Actif"), Choice (p.apvts, pid::filter (f, "type")), FilterView(),
            Knob (p.apvts, pid::filter (f, "cutoff"), "Coupure"), Knob (p.apvts, pid::filter (f, "reso"), U8 ("Résonance")),
            Knob (p.apvts, pid::filter (f, "drive"), "Drive"), Knob (p.apvts, pid::filter (f, "key"), "Suivi clavier"),
            Knob (p.apvts, pid::filter (f, "env"), "Env 2", true) });
        auto& b = *filters[f];
        addAndMakeVisible (b.panel);
        for (auto* c : std::initializer_list<juce::Component*> { &b.on, &b.type, &b.view, &b.cutoff, &b.reso, &b.drive, &b.key, &b.env }) b.panel.addAndMakeVisible (c);
    }
    filters[1]->panel.addAndMakeVisible (serial);
    serial.setTooltip (U8 ("En série, la sortie du filtre 1 passe dans le filtre 2"));

    const char* envNames[] = { "ENVELOPPE 1 · AMPLI", "ENVELOPPE 2 · FILTRE / MOD", "ENVELOPPE 3 · MOD" };
    for (int e = 0; e < rsynth::kNumEnvs; ++e)
    {
        envs[e].reset (new EnvBlock { Panel (U8 (envNames[e])), EnvView(),
            Knob (p.apvts, pid::env (e, "a"), "Attaque"), Knob (p.apvts, pid::env (e, "d"), U8 ("Déclin")),
            Knob (p.apvts, pid::env (e, "s"), "Maintien"), Knob (p.apvts, pid::env (e, "r"), U8 ("Relâche")) });
        auto& b = *envs[e];
        addAndMakeVisible (b.panel);
        for (auto* c : std::initializer_list<juce::Component*> { &b.view, &b.a, &b.d, &b.s, &b.r }) b.panel.addAndMakeVisible (c);
    }
    for (int l = 0; l < rsynth::kNumLfos; ++l)
    {
        lfos[l].reset (new LfoBlock { Panel ("LFO " + juce::String (l + 1)), LfoView(),
            Choice (p.apvts, pid::lfo (l, "shape")), Choice (p.apvts, pid::lfo (l, "div")),
            Knob (p.apvts, pid::lfo (l, "rate"), "Vitesse"),
            Toggle (p.apvts, pid::lfo (l, "sync"), "Sync"), Toggle (p.apvts, pid::lfo (l, "retrig"), "Retrig") });
        auto& b = *lfos[l];
        addAndMakeVisible (b.panel);
        for (auto* c : std::initializer_list<juce::Component*> { &b.view, &b.shape, &b.div, &b.rate, &b.sync, &b.retrig }) b.panel.addAndMakeVisible (c);
    }
}

void FilterEnvPage::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (250);
    const int fw = (top.getWidth() - 8) / 2;
    for (int f = 0; f < 2; ++f)
    {
        auto& b = *filters[f];
        b.panel.setBounds (top.getX() + f * (fw + 8), top.getY(), fw, top.getHeight());
        b.on.setBounds (b.panel.headerRight (74));
        auto c = b.panel.content();
        auto left = c.removeFromLeft (c.getWidth() / 2);
        b.type.setBounds (left.removeFromTop (26).removeFromLeft (180));
        if (f == 1) serial.setBounds (b.panel.headerRight (74).translated (-160, 0).withWidth (150));
        left.removeFromTop (6);
        b.view.setBounds (left.reduced (0, 2));
        c.removeFromLeft (10);
        auto k1 = c.removeFromTop (c.getHeight() / 2);
        row (k1, { &b.cutoff, &b.reso, &b.drive });
        row (c.withTrimmedLeft (c.getWidth() / 6).withTrimmedRight (c.getWidth() / 6), { &b.key, &b.env });
    }
    r.removeFromTop (8);
    const int n = rsynth::kNumEnvs + rsynth::kNumLfos;
    const int w = (r.getWidth() - 8 * (n - 1)) / n;
    for (int e = 0; e < rsynth::kNumEnvs; ++e)
    {
        auto& b = *envs[e];
        b.panel.setBounds (r.getX() + e * (w + 8), r.getY(), w, r.getHeight());
        auto c = b.panel.content();
        b.view.setBounds (c.removeFromTop (c.getHeight() - 80));
        c.removeFromTop (6);
        row (c, { &b.a, &b.d, &b.s, &b.r }, 2);
    }
    for (int l = 0; l < rsynth::kNumLfos; ++l)
    {
        auto& b = *lfos[l];
        b.panel.setBounds (r.getX() + (rsynth::kNumEnvs + l) * (w + 8), r.getY(), w, r.getHeight());
        auto c = b.panel.content();
        b.view.setBounds (c.removeFromTop (c.getHeight() - 110));
        c.removeFromTop (6);
        b.shape.setBounds (c.removeFromTop (24));
        c.removeFromTop (6);
        b.rate.setBounds (c.removeFromLeft (76));
        c.removeFromLeft (6);
        b.sync.setBounds (c.removeFromTop (24)); c.removeFromTop (3);
        b.div.setBounds (c.removeFromTop (24)); c.removeFromTop (3);
        b.retrig.setBounds (c.removeFromTop (24));
    }
}

void FilterEnvPage::refresh (const rsynth::SynthParams& sp)
{
    for (int f = 0; f < 2; ++f) { filters[f]->view.fp = sp.filter[f]; filters[f]->view.repaint(); }
    for (int e = 0; e < rsynth::kNumEnvs; ++e) { envs[e]->view.env = sp.env[e]; envs[e]->view.repaint(); }
    for (int l = 0; l < rsynth::kNumLfos; ++l)
    {
        auto& b = *lfos[l];
        if (b.view.shape != sp.lfo[l].shape) { b.view.shape = sp.lfo[l].shape; b.view.repaint(); }
        b.rate.setEnabled (! sp.lfo[l].sync); b.rate.setAlpha (sp.lfo[l].sync ? 0.4f : 1.0f);
        b.div.setEnabled (sp.lfo[l].sync);    b.div.setAlpha (sp.lfo[l].sync ? 1.0f : 0.4f);
    }
}

// ================================================================== MODULATION
ModPage::ModPage (RyvenwaySynthProcessor& p)
{
    addAndMakeVisible (matrixPanel); addAndMakeVisible (macroPanel); addAndMakeVisible (guidePanel);
    for (int m = 0; m < rsynth::kNumModSlots; ++m)
    {
        auto& r = rows[m];
        r.num.setText (juce::String (m + 1), juce::dontSendNotification);
        r.num.setFont (theme::font (14.0f, true));
        r.num.setColour (juce::Label::textColourId, theme::orange);
        r.num.setJustificationType (juce::Justification::centred);
        r.src = std::make_unique<Choice> (p.apvts, pid::mod (m, "src"));
        r.dst = std::make_unique<Choice> (p.apvts, pid::mod (m, "dst"));
        r.amt = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        r.amt->setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
        r.amt->getProperties().set ("bipolar", true);
        r.att = std::make_unique<APVTS::SliderAttachment> (p.apvts, pid::mod (m, "amt"), *r.amt);
        r.amt->setDoubleClickReturnValue (true, 0.0);
        for (auto* c : std::initializer_list<juce::Component*> { &r.num, r.src.get(), r.dst.get(), r.amt.get() }) matrixPanel.addAndMakeVisible (c);
    }
    for (int m = 0; m < rsynth::kNumMacros; ++m)
    {
        macros[m] = std::make_unique<Knob> (p.apvts, pid::macro (m), "Macro " + juce::String (m + 1));
        macroPanel.addAndMakeVisible (*macros[m]);
    }
    guide.setFont (theme::font (12.0f));
    guide.setColour (juce::Label::textColourId, theme::dim);
    guide.setJustificationType (juce::Justification::topLeft);
    guide.setText (U8 (
        "Chaque oscillateur a 4 macros (A-D) dont le rôle dépend du mode :\n\n"
        "VA : forme, largeur d'impulsion, dérive analogique, saturation\n"
        "Wavetable : position, warp (bend), sync, réduction\n"
        "Additive : harmoniques, brillance, pair/impair, phase\n"
        "FM : position porteuse, index, ratio, feedback\n"
        "AM : position, profondeur, ratio, forme modulante\n"
        "Ring : position, mix, ratio libre, forme modulante\n"
        "Granulaire : position, taille, densité, dispersion\n"
        "Spectrale : morph, décalage, peigne, flou\n"
        "Sample : début, boucle, inversé, lo-fi\n\n"
        "Toutes les macros sont modulables (en Additive et Spectrale, seule la macro A l'est en temps réel ; B-D recalculent la table).\n"
        "Env 2 est aussi reliée au filtre (bouton « Env 2 »)."), juce::dontSendNotification);
    guidePanel.addAndMakeVisible (guide);
}

void ModPage::paint (juce::Graphics&) {}

void ModPage::resized()
{
    auto r = getLocalBounds();
    matrixPanel.setBounds (r.removeFromLeft (720));
    r.removeFromLeft (8);
    macroPanel.setBounds (r.removeFromTop (150));
    r.removeFromTop (8);
    guidePanel.setBounds (r);

    auto c = matrixPanel.content();
    c.removeFromTop (4);
    const int rh = juce::jmin (52, c.getHeight() / rsynth::kNumModSlots);
    for (int m = 0; m < rsynth::kNumModSlots; ++m)
    {
        auto rr = c.removeFromTop (rh).reduced (0, 9);
        rows[m].num.setBounds (rr.removeFromLeft (28));
        rows[m].src->setBounds (rr.removeFromLeft (170)); rr.removeFromLeft (8);
        rows[m].dst->setBounds (rr.removeFromLeft (220)); rr.removeFromLeft (10);
        rows[m].amt->setBounds (rr);
    }
    auto mc = macroPanel.content();
    row (mc, { macros[0].get(), macros[1].get(), macros[2].get(), macros[3].get() }, 8);
    guide.setBounds (guidePanel.content());
}

// ================================================================== EFFETS
FxPage::FxPage (RyvenwaySynthProcessor& p)
    : distOn (p.apvts, "dist_on", "Actif"), choOn (p.apvts, "cho_on", "Actif"), dlyOn (p.apvts, "dly_on", "Actif"), revOn (p.apvts, "rev_on", "Actif"),
      dlySync (p.apvts, "dly_sync", "Sync tempo"), dlyPP (p.apvts, "dly_pp", "Ping-pong"),
      distType (p.apvts, "dist_type", "Type"), dlyDiv (p.apvts, "dly_div", "Division"),
      distDrive (p.apvts, "dist_drive", "Drive"), distTone (p.apvts, "dist_tone", "Ton"), distMix (p.apvts, "dist_mix", "Mix"),
      choRate (p.apvts, "cho_rate", "Vitesse"), choDepth (p.apvts, "cho_depth", "Profondeur"), choMix (p.apvts, "cho_mix", "Mix"),
      dlyMs (p.apvts, "dly_ms", "Temps"), dlyFb (p.apvts, "dly_fb", "Feedback"), dlyDamp (p.apvts, "dly_damp", "Amorti"), dlyMix (p.apvts, "dly_mix", "Mix"),
      revSize (p.apvts, "rev_size", "Taille"), revDamp (p.apvts, "rev_damp", "Amorti"), revWidth (p.apvts, "rev_width", "Largeur"), revMix (p.apvts, "rev_mix", "Mix")
{
    for (auto* c : std::initializer_list<juce::Component*> { &distPanel, &choPanel, &dlyPanel, &revPanel }) addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &distOn, &distType, &distDrive, &distTone, &distMix }) distPanel.addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &choOn, &choRate, &choDepth, &choMix }) choPanel.addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &dlyOn, &dlySync, &dlyPP, &dlyDiv, &dlyMs, &dlyFb, &dlyDamp, &dlyMix }) dlyPanel.addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &revOn, &revSize, &revDamp, &revWidth, &revMix }) revPanel.addAndMakeVisible (c);
}

void FxPage::resized()
{
    auto r = getLocalBounds();
    const int w = (r.getWidth() - 8) / 2, h = (r.getHeight() - 8) / 2;
    distPanel.setBounds (r.getX(), r.getY(), w, h);
    choPanel.setBounds (r.getX() + w + 8, r.getY(), w, h);
    dlyPanel.setBounds (r.getX(), r.getY() + h + 8, w, h);
    revPanel.setBounds (r.getX() + w + 8, r.getY() + h + 8, w, h);
    auto knobRow = [] (juce::Rectangle<int> c) { return c.withSizeKeepingCentre (c.getWidth(), juce::jmin (c.getHeight(), 110)); };

    distOn.setBounds (distPanel.headerRight (74));
    { auto c = distPanel.content(); distType.setBounds (c.removeFromTop (44).removeFromLeft (200)); row (knobRow (c).withTrimmedRight (c.getWidth() / 4), { &distDrive, &distTone, &distMix }, 10); }
    choOn.setBounds (choPanel.headerRight (74));
    { auto c = choPanel.content(); c.removeFromTop (44); row (knobRow (c).withTrimmedRight (c.getWidth() / 4), { &choRate, &choDepth, &choMix }, 10); }
    dlyOn.setBounds (dlyPanel.headerRight (74));
    {
        auto c = dlyPanel.content();
        auto t = c.removeFromTop (44);
        dlyDiv.setBounds (t.removeFromLeft (140)); t.removeFromLeft (10);
        dlySync.setBounds (t.removeFromLeft (130).withTrimmedTop (16)); t.removeFromLeft (8);
        dlyPP.setBounds (t.removeFromLeft (130).withTrimmedTop (16));
        row (knobRow (c), { &dlyMs, &dlyFb, &dlyDamp, &dlyMix }, 10);
    }
    revOn.setBounds (revPanel.headerRight (74));
    { auto c = revPanel.content(); c.removeFromTop (44); row (knobRow (c), { &revSize, &revDamp, &revWidth, &revMix }, 10); }
}

// ================================================================== ÉDITEUR
RyvenwaySynthEditor::RyvenwaySynthEditor (RyvenwaySynthProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (presetBox);
    presetBox.setTextWhenNothingSelected ("Preset");
    presetBox.onChange = [this] { presetChosen(); };
    addAndMakeVisible (prevBtn); addAndMakeVisible (nextBtn); addAndMakeVisible (saveBtn);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    saveBtn.onClick = [this] { savePresetDialog(); };
    saveBtn.setTooltip (U8 ("Sauvegarder le son actuel dans Documents/Ryvenway"));

    for (int m = 0; m < rsynth::kNumMacros; ++m)
    {
        macroKnobs[m] = std::make_unique<Knob> (p.apvts, pid::macro (m), "M" + juce::String (m + 1));
        macroKnobs[m]->slider.setTooltip (U8 ("Macro assignable dans la matrice de modulation"));
        addAndMakeVisible (*macroKnobs[m]);
    }
    masterKnob = std::make_unique<Knob> (p.apvts, "master", "Master");
    addAndMakeVisible (*masterKnob);

    voicesLabel.setFont (theme::font (11.5f));
    voicesLabel.setColour (juce::Label::textColourId, theme::dim);
    voicesLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (voicesLabel);

    const char* tabNames[] = { "OSCILLATEURS", "FILTRES & ENVELOPPES", "MODULATION", "EFFETS" };
    for (int t = 0; t < 4; ++t)
    {
        tabs[t].setButtonText (tabNames[t]);
        tabs[t].setClickingTogglesState (false);
        tabs[t].onClick = [this, t] { showTab (t); };
        addAndMakeVisible (tabs[t]);
    }
    pages[0] = std::make_unique<OscPage> (p);
    pages[1] = std::make_unique<FilterEnvPage> (p);
    pages[2] = std::make_unique<ModPage> (p);
    pages[3] = std::make_unique<FxPage> (p);
    for (auto& pg : pages) addChildComponent (*pg);

    addAndMakeVisible (scope);
    addAndMakeVisible (keyboard);
    keyboard.setAvailableRange (24, 108);

    refreshPresetList();
    showTab (0);
    setSize (1200, 790);
    startTimerHz (30);
}

RyvenwaySynthEditor::~RyvenwaySynthEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void RyvenwaySynthEditor::showTab (int t)
{
    currentTab = t;
    for (int i = 0; i < 4; ++i)
    {
        pages[i]->setVisible (i == t);
        tabs[i].setToggleState (i == t, juce::dontSendNotification);
    }
    timerCallback();
}

void RyvenwaySynthEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg);
    // en-tête
    auto header = juce::Rectangle<float> (0, 0, (float) getWidth(), 66.0f);
    juce::ColourGradient grad (juce::Colour (0xff1a1c22), 0, 0, theme::bg, 0, header.getBottom(), false);
    g.setGradientFill (grad); g.fillRect (header);
    g.setColour (theme::edge); g.drawHorizontalLine (66, 0.0f, (float) getWidth());

    g.setColour (theme::text);
    g.setFont (theme::font (26.0f, true));
    g.drawText ("RYVENWAY", 20, 10, 200, 32, juce::Justification::centredLeft);
    g.setColour (theme::orange);
    g.setFont (theme::font (13.0f, true));
    g.drawText ("SYNTH", 172, 18, 80, 20, juce::Justification::centredLeft);
    // le fil orange
    juce::Path thread;
    thread.startNewSubPath (20.0f, 50.0f);
    thread.cubicTo (70.0f, 44.0f, 120.0f, 58.0f, 170.0f, 50.0f);
    thread.cubicTo (190.0f, 47.0f, 205.0f, 49.0f, 226.0f, 52.0f);
    g.setColour (theme::orange.withAlpha (0.25f)); g.strokePath (thread, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (theme::orange); g.strokePath (thread, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (theme::dim);
    g.setFont (theme::font (10.5f));
    g.drawText ("PRESET", 300, 6, 100, 14, juce::Justification::centredLeft);
}

void RyvenwaySynthEditor::resized()
{
    prevBtn.setBounds (300, 22, 30, 28);
    presetBox.setBounds (334, 22, 280, 28);
    nextBtn.setBounds (618, 22, 30, 28);
    saveBtn.setBounds (656, 22, 80, 28);

    int x = getWidth() - 20 - 62;
    masterKnob->setBounds (x, 4, 62, 60);
    x -= 16;
    for (int m = rsynth::kNumMacros - 1; m >= 0; --m) { x -= 56; macroKnobs[m]->setBounds (x, 4, 56, 60); }

    for (int t = 0; t < 4; ++t) tabs[t].setBounds (12 + t * 186, 74, 180, 28);
    voicesLabel.setBounds (getWidth() - 220, 74, 208, 28);

    auto content = juce::Rectangle<int> (12, 110, getWidth() - 24, 542);
    for (auto& pg : pages) pg->setBounds (content);

    auto bottom = juce::Rectangle<int> (12, content.getBottom() + 10, getWidth() - 24, getHeight() - content.getBottom() - 22);
    scope.setBounds (bottom.removeFromLeft (300));
    bottom.removeFromLeft (8);
    keyboard.setBounds (bottom);
    keyboard.setKeyWidth ((float) bottom.getWidth() / 50.0f);
    keyboard.setLowestVisibleKey (24);
}

void RyvenwaySynthEditor::timerCallback()
{
    const auto sp = proc.snapshotParams();
    if (presetBox.getText() != proc.presets.getCurrentName()) refreshPresetList();
    if (pages[currentTab]) pages[currentTab]->refresh (sp);
    proc.engine.copyScope (scope.data.data(), (int) scope.data.size());
    scope.repaint();
    voicesLabel.setText ("Voix actives : " + juce::String (proc.activeVoices.load()) + " / " + juce::String (sp.polyphony), juce::dontSendNotification);
}

// ------------------------------------------------------------------ presets
void RyvenwaySynthEditor::refreshPresetList()
{
    updatingPresetBox = true;
    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("Usine");
    const auto factory = proc.presets.getFactoryNames();
    for (int i = 0; i < factory.size(); ++i) presetBox.addItem (factory[i], i + 1);
    userNames = proc.presets.getUserNames();
    if (! userNames.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("Mes presets");
        for (int i = 0; i < userNames.size(); ++i) presetBox.addItem (userNames[i], 1000 + i);
    }
    const auto cur = proc.presets.getCurrentName();
    const int fi = factory.indexOf (cur), ui = userNames.indexOf (cur);
    if (ui >= 0) presetBox.setSelectedId (1000 + ui, juce::dontSendNotification);
    else if (fi >= 0) presetBox.setSelectedId (fi + 1, juce::dontSendNotification);
    else presetBox.setText (cur, juce::dontSendNotification);
    updatingPresetBox = false;
}

void RyvenwaySynthEditor::presetChosen()
{
    if (updatingPresetBox) return;
    const int id = presetBox.getSelectedId();
    if (id <= 0) return;
    if (id < 1000) proc.presets.loadFactory (id - 1);
    else proc.presets.loadUser (userNames[id - 1000]);
}

void RyvenwaySynthEditor::stepPreset (int delta)
{
    const int count = presetBox.getNumItems();
    if (count == 0) return;
    int idx = presetBox.getSelectedItemIndex();
    idx = (idx < 0 ? 0 : (idx + delta + count) % count);
    presetBox.setSelectedItemIndex (idx, juce::sendNotificationSync);
}

void RyvenwaySynthEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Sauver le preset", "Nom du preset :", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.getCurrentName());
    w->addButton ("Sauver", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<RyvenwaySynthEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto name = w->getTextEditorContents ("name");
        if (safe->proc.presets.saveUser (name)) safe->refreshPresetList();
        else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Ryvenway Synth", "Impossible de sauvegarder ce preset.");
    }), true);
}
