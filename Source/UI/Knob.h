// Limitify by Creative Audio Tools - labelled rotary knob bound to a host parameter.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "LookAndFeel.h"

namespace lmf::ui
{
struct Knob : public juce::Component
{
    Knob (juce::AudioProcessorValueTreeState& s, const char* id, const juce::String& t)
        : title (t), attach (*s.getParameter (id), slider)
    {
        auto* p = s.getParameter (id);
        slider.textFromValueFunction = [p] (double v) { return p->getText (p->convertTo0to1 ((float) v), 0); };
        slider.valueFromTextFunction = [p] (const juce::String& txt) { return (double) p->convertFrom0to1 (p->getValueForText (txt)); };
        slider.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
        slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        slider.setTooltip (t + " (double-click to reset)");
        slider.updateText();
        addAndMakeVisible (slider);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::textDim);
        g.setFont (fontOf (12.0f, true));
        g.drawText (title.toUpperCase(), 0, 0, getWidth(), 16, juce::Justification::centred);
    }
    void resized() override { slider.setBounds (getLocalBounds().withTrimmedTop (16)); }

    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::String title;
    juce::SliderParameterAttachment attach;
};
} // namespace lmf::ui
