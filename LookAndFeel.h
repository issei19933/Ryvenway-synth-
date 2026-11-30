// Ryvenway Synth — thème visuel : noir anthracite + fil orange
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
const juce::Colour bg        { 0xff0d0e11 };
const juce::Colour panel     { 0xff16181d };
const juce::Colour panelHi   { 0xff1d2027 };
const juce::Colour edge      { 0xff2a2e36 };
const juce::Colour text      { 0xffe9e6e1 };
const juce::Colour dim       { 0xff8b9099 };
const juce::Colour orange    { 0xffff7a1a };
const juce::Colour orangeHi  { 0xffffb066 };
const juce::Colour orangeLo  { 0xff7a3a0c };
const juce::Colour track     { 0xff2b2f37 };

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}
}

class RyvenLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RyvenLookAndFeel()
    {
        using namespace theme;
        setColour (juce::ResizableWindow::backgroundColourId, bg);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ComboBox::backgroundColourId, panelHi);
        setColour (juce::ComboBox::outlineColourId, edge);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, orange);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, orangeLo);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, panelHi);
        setColour (juce::TextButton::buttonOnColourId, orange);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxBackgroundColourId, panelHi);
        setColour (juce::Slider::textBoxOutlineColourId, edge);
        setColour (juce::BubbleComponent::backgroundColourId, panelHi);
        setColour (juce::BubbleComponent::outlineColourId, orange);
        setColour (juce::TooltipWindow::backgroundColourId, panelHi);
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::AlertWindow::backgroundColourId, panel);
        setColour (juce::AlertWindow::textColourId, text);
        setColour (juce::TextEditor::backgroundColourId, panelHi);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::outlineColourId, edge);
        setColour (juce::TextEditor::focusedOutlineColourId, orange);
        setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9d6d0));
        setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1a1b1f));
        setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, orange.withAlpha (0.85f));
        setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, orange.withAlpha (0.3f));
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff6b6b6b));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        using namespace theme;
        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float ang = a0 + pos * (a1 - a0);
        const float lw = juce::jmax (2.5f, r * 0.14f);
        const bool bip = (bool) s.getProperties().getWithDefault ("bipolar", false);
        const bool enabled = s.isEnabled();

        juce::Path bgArc; bgArc.addCentredArc (c.x, c.y, r - lw * 0.5f, r - lw * 0.5f, 0, a0, a1, true);
        g.setColour (track); g.strokePath (bgArc, juce::PathStrokeType (lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float from = bip ? (a0 + a1) * 0.5f : a0;
        juce::Path valArc; valArc.addCentredArc (c.x, c.y, r - lw * 0.5f, r - lw * 0.5f, 0, from, ang, true);
        g.setColour (enabled ? orange : dim);
        g.strokePath (valArc, juce::PathStrokeType (lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float kr = r - lw * 1.8f;
        juce::ColourGradient grad (juce::Colour (0xff30343d), c.x, c.y - kr, juce::Colour (0xff15171b), c.x, c.y + kr, false);
        g.setGradientFill (grad); g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
        g.setColour (edge); g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);

        juce::Path ptr; ptr.addRoundedRectangle (-1.5f, -kr + 2.0f, 3.0f, kr * 0.55f, 1.5f);
        g.setColour (enabled ? orangeHi : dim);
        g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        using namespace theme;
        const auto r = juce::Rectangle<float> ((float) x, (float) y + (float) h * 0.5f - 3.0f, (float) w, 6.0f);
        g.setColour (track); g.fillRoundedRectangle (r, 3.0f);
        const bool bip = (bool) s.getProperties().getWithDefault ("bipolar", false);
        const float cx = bip ? r.getCentreX() : r.getX();
        const float lo = juce::jmin (cx, pos), hi = juce::jmax (cx, pos);
        g.setColour (orange); g.fillRoundedRectangle (lo, r.getY(), juce::jmax (2.0f, hi - lo), r.getHeight(), 3.0f);
        g.setColour (orangeHi); g.fillEllipse (pos - 6.0f, r.getCentreY() - 6.0f, 12.0f, 12.0f);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        using namespace theme;
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        g.setColour (on ? orange.withAlpha (0.16f) : panelHi);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on ? orange : (over ? dim : edge));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        const float d = juce::jmin (10.0f, r.getHeight() - 8.0f);
        const auto led = juce::Rectangle<float> (r.getX() + 7.0f, r.getCentreY() - d * 0.5f, d, d);
        g.setColour (on ? orange : track); g.fillEllipse (led);
        if (on) { g.setColour (orange.withAlpha (0.35f)); g.fillEllipse (led.expanded (3.0f)); }
        g.setColour (on ? text : dim);
        g.setFont (theme::font (12.5f, true));
        g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (d + 12.0f).toNearestInt(), juce::Justification::centredLeft, 1);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace theme;
        const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (panelHi); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (box.hasKeyboardFocus (true) ? orange : edge); g.drawRoundedRectangle (r, 4.0f, 1.0f);
        juce::Path arrow;
        const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour (orange); g.fillPath (arrow);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return theme::font (13.0f); }
    juce::Font getPopupMenuFont() override { return theme::font (13.5f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return theme::font (13.0f, true); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        using namespace theme;
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        g.setColour (on ? orange : (down ? orangeLo : (over ? juce::Colour (0xff262a32) : panelHi)));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on ? orangeHi : edge);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }
};
