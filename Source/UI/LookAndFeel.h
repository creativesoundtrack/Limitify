// Limitify by Creative Audio Tools - look & feel shared with Minimal Simple Reverb / Scoring Stage Reverb 2
// (black/anthracite with amber accents, JUCE system font).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace lmf::ui
{
namespace col
{
    inline const juce::Colour bg { 0xff0b0b0d };
    inline const juce::Colour panel { 0xff15161a };
    inline const juce::Colour panelHi { 0xff1d1e23 };
    inline const juce::Colour border { 0xff2b2c32 };
    inline const juce::Colour text { 0xffdcd8cf };
    inline const juce::Colour textDim { 0xff8d8a82 };
    inline const juce::Colour amber { 0xffe8a33d };
    inline const juce::Colour orange { 0xfff0782a };
    inline const juce::Colour gold { 0xffc9a45c };
    inline const juce::Colour red { 0xffe0584f };
    inline const juce::Colour green { 0xff8fbf7a };
} // namespace col

inline juce::Font fontOf (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

class LimitifyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LimitifyLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, col::bg);
        setColour (juce::Slider::textBoxTextColourId, col::text);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, col::amber.withAlpha (0.4f));
        setColour (juce::Label::textColourId, col::text);
        setColour (juce::ComboBox::backgroundColourId, col::panelHi);
        setColour (juce::ComboBox::outlineColourId, col::border);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::arrowColourId, col::amber);
        setColour (juce::PopupMenu::backgroundColourId, col::panelHi);
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::amber.withAlpha (0.25f));
        setColour (juce::PopupMenu::highlightedTextColourId, col::text);
        setColour (juce::TextButton::buttonColourId, col::panelHi);
        setColour (juce::TextButton::textColourOffId, col::text);
        setColour (juce::TextEditor::backgroundColourId, col::bg);
        setColour (juce::TextEditor::textColourId, col::text);
        setColour (juce::TextEditor::outlineColourId, col::border);
        setColour (juce::TextEditor::focusedOutlineColourId, col::amber);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (fontOf (13.0f));
        l->setJustificationType (juce::Justification::centred);
        return l;
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end,
                           juce::Slider& s) override
    {
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = start + pos * (end - start);
        const bool active = s.isEnabled();

        juce::Path track;
        track.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, end, true);
        g.setColour (col::border);
        g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, angle, true);
        juce::ColourGradient grad (col::gold, c.x - r, c.y + r, col::orange, c.x + r, c.y - r, false);
        g.setGradientFill (grad);
        g.strokePath (arc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float br = r - 8.0f;
        juce::ColourGradient body (juce::Colour (0xff34353b), c.x - br * 0.4f, c.y - br * 0.6f, juce::Colour (0xff131417),
                                   c.x + br * 0.5f, c.y + br * 0.7f, false);
        g.setGradientFill (body);
        g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
        g.setColour ((s.isMouseOverOrDragging() ? col::amber : col::border).withAlpha (active ? 1.0f : 0.4f));
        g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.2f);

        juce::Path p;
        p.addRoundedRectangle (-1.6f, -br + 4.0f, 3.2f, br * 0.45f, 1.5f);
        g.setColour (active ? col::amber : col::textDim);
        g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (down ? col::amber.withAlpha (0.25f) : (highlighted ? col::panelHi.brighter (0.12f) : col::panelHi));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (highlighted ? col::amber.withAlpha (0.7f) : col::border);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return fontOf (13.0f, true); }

    // Toggle buttons (AUTO REL / TRUE PEAK) look like lit pills.
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        g.setColour (on ? col::amber.withAlpha (0.18f) : col::panelHi);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on ? col::amber : (highlighted ? col::amber.withAlpha (0.6f) : col::border));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        const float d = 8.0f;
        const float cy = r.getCentreY();
        g.setColour (on ? col::amber : col::textDim.withAlpha (0.5f));
        g.fillEllipse (r.getX() + 10.0f, cy - d * 0.5f, d, d);
        g.setColour (on ? col::text : col::textDim);
        g.setFont (fontOf (12.0f, true));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (24.0f), juce::Justification::centredLeft);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (col::panelHi);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (box.hasKeyboardFocus (true) ? col::amber : col::border);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        juce::Path arrow;
        const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
        arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour (col::amber);
        g.fillPath (arrow);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return fontOf (13.0f); }
};
} // namespace lmf::ui
