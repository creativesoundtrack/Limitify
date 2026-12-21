// Limitify by Creative Audio Tools - level / gain-reduction bars and loudness read-outs.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "LookAndFeel.h"

namespace lmf::ui
{
struct MeterData
{
    float inPeakDb = -100, grDb = 0, outPeakDb = -100, outTruePeakDb = -100, momentary = -100, shortTerm = -100, integrated = -100;
};

class MeterPanel : public juce::Component
{
public:
    MeterPanel()
    {
        reset.setButtonText ("RESET");
        reset.setTooltip ("Restart the integrated loudness measurement and clear the true-peak hold");
        reset.onClick = [this] { clearHold(); if (onReset) onReset(); };
        addAndMakeVisible (reset);
        assist.setTooltip ("ASSIST: press, play the WHOLE track, then press APPLY (or stop the transport): Gain is set so the limited track reaches the Target without passing the Ceiling");
        assist.onClick = [this] { if (onAssist) onAssist(); };
        addAndMakeVisible (assist);
    }

    std::function<void()> onAssist;

    void setAssist (bool listening, const juce::String& text, juce::Colour c)
    {
        const auto label = listening ? juce::String ("APPLY") : juce::String ("ASSIST");
        if (assist.getButtonText() != label) assist.setButtonText (label);
        assist.setColour (juce::TextButton::textColourOffId, listening ? col::amber : col::text);
        if (text != assistText || c != assistCol) { assistText = text; assistCol = c; repaint(); }
    }

    std::function<void()> onReset;

    void clearHold() { tpHold = -100.0f; repaint(); }

    // call at ~30 Hz from the editor
    void update (const MeterData& m, float ceilingDb, float targetLufs)
    {
        data = m; ceiling = ceilingDb; target = targetLufs;
        inLevel  = std::max (m.inPeakDb,  inLevel  - 1.4f);
        outLevel = std::max (m.outPeakDb, outLevel - 1.4f);
        gr       = std::max (m.grDb,      gr       - 0.35f);
        tpHold   = std::max (tpHold, m.outTruePeakDb);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (col::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (col::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

        // ---- bars
        const float x0 = 52.0f, w = 270.0f;
        drawBar (g, "IN",  12.0f, x0, w, inLevel, false);
        drawBar (g, "GR",  40.0f, x0, w, gr, true);
        drawBar (g, "OUT", 68.0f, x0, w, outLevel, false);
        // ceiling marker on IN / OUT scale
        const float cx = x0 + w * dbToPos (ceiling);
        g.setColour (col::red.withAlpha (0.9f));
        g.drawLine (cx, 8.0f, cx, 12.0f + 2 * 28.0f + 18.0f, 1.2f);
        g.setColour (col::textDim);
        g.setFont (fontOf (10.0f));
        for (int db : { -36, -24, -12, -6, 0 })
        {
            const float x = x0 + w * dbToPos ((float) db);
            g.drawText (juce::String (db), (int) x - 14, 90, 28, 12, juce::Justification::centred);
        }

        // ---- read-outs
        const bool have = data.integrated > -99.0f;
        const float delta = data.integrated - target;
        const float pgain = target - data.integrated;
        juce::Colour dc = ! have ? col::textDim : (std::abs (delta) <= 0.5f ? col::green : (delta > 0 ? col::orange : col::text));
        auto lu = [] (float v) { return v <= -99.0f ? juce::String ("--") : juce::String (v, 1); };
        const juce::String sign = delta >= 0 ? "+" : "";
        const juce::String psign = pgain >= 0 ? "+" : "";
        cell (g, 0, 0, "MOMENTARY", lu (data.momentary), "LUFS", col::text);
        cell (g, 1, 0, "SHORT-TERM", lu (data.shortTerm), "LUFS", col::text);
        cell (g, 2, 0, "INTEGRATED", lu (data.integrated), "LUFS", col::amber);
        cell (g, 0, 1, "TRUE PEAK", tpHold <= -99.0f ? juce::String ("--") : juce::String (tpHold, 1), "dBTP",
              tpHold > ceiling + 0.15f ? col::red : col::text);
        cell (g, 1, 1, "VS TARGET", have ? sign + juce::String (delta, 1) : juce::String ("--"), "LU", dc);
        if (assistText.isNotEmpty())
        {
            g.setColour (assistCol);
            g.setFont (fontOf (11.0f, true));
            g.drawText (assistText, 180, getHeight() - 30, 166, 22, juce::Justification::centredLeft);
        }
        cell (g, 2, 1, "PLATFORM GAIN", have ? psign + juce::String (pgain, 1) : juce::String ("--"), "dB", have ? col::gold : col::textDim);
    }

    void resized() override
    {
        reset.setBounds (12, getHeight() - 30, 70, 22);
        assist.setBounds (88, getHeight() - 30, 84, 22);
    }

private:
    static float dbToPos (float db) { return juce::jlimit (0.0f, 1.0f, (db + 36.0f) / 36.0f); }

    void drawBar (juce::Graphics& g, const char* name, float y, float x0, float w, float level, bool isGr) const
    {
        g.setColour (col::textDim);
        g.setFont (fontOf (11.0f, true));
        g.drawText (name, 10, (int) y, 36, 18, juce::Justification::centredLeft);
        const juce::Rectangle<float> track (x0, y, w, 18.0f);
        g.setColour (col::bg);
        g.fillRoundedRectangle (track, 3.0f);
        float frac, from = 0.0f;
        if (isGr) { frac = juce::jlimit (0.0f, 1.0f, level / 12.0f); from = 1.0f - frac; }
        else      frac = dbToPos (level);
        auto bar = juce::Rectangle<float> (x0 + from * w, y + 2.0f, frac * w, 14.0f);
        if (frac > 0.001f)
        {
            juce::ColourGradient grad (col::gold, x0, y, isGr ? col::orange : (level > ceiling ? col::red : col::orange), x0 + w, y, false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (bar, 2.0f);
        }
        g.setColour (col::border);
        g.drawRoundedRectangle (track.reduced (0.5f), 3.0f, 1.0f);
        if (isGr)
        {
            g.setColour (col::text);
            g.setFont (fontOf (11.0f));
            g.drawText (level < 0.05f ? juce::String ("0.0 dB") : "-" + juce::String (level, 1) + " dB", (int) (x0 + 6), (int) y, 80, 18, juce::Justification::centredLeft);
        }
    }

    void cell (juce::Graphics& g, int col_, int row, const char* label, const juce::String& value, const char* unit, juce::Colour c) const
    {
        const int cw = 80, ch = 56;
        const int x = 352 + col_ * (cw + 2), y = 10 + row * (ch + 4);
        const juce::Rectangle<float> r ((float) x, (float) y, (float) cw, (float) ch);
        g.setColour (col::bg.withAlpha (0.6f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (col::textDim);
        g.setFont (fontOf (9.5f, true));
        g.drawText (label, r.withTrimmedTop (4.0f).withHeight (14.0f), juce::Justification::centred);
        g.setColour (c);
        g.setFont (fontOf (20.0f, true));
        g.drawText (value, r.withTrimmedTop (16.0f).withHeight (26.0f), juce::Justification::centred);
        g.setColour (col::textDim);
        g.setFont (fontOf (9.5f));
        g.drawText (unit, r.withTrimmedTop (40.0f).withHeight (12.0f), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.x >= 352 && e.y >= 70 && e.y < 126 && e.x < 352 + 82) clearHold();       // click the TRUE PEAK cell
    }

    MeterData data;
    float ceiling = -1.0f, target = -14.0f;
    float inLevel = -100.0f, outLevel = -100.0f, gr = 0.0f, tpHold = -100.0f;
    juce::TextButton reset, assist { "ASSIST" };
    juce::String assistText;
    juce::Colour assistCol { col::textDim };
};
} // namespace lmf::ui
