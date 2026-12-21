// Limitify by Creative Audio Tools - editor (5 knobs, platform presets, meters, licence panel).
#pragma once

#include "PluginProcessor.h"
#include "UI/Knob.h"
#include "UI/Meters.h"
#include "UI/LicensePanel.h"
#include "PresetFile.h"

class LimitifyAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LimitifyAudioProcessorEditor (LimitifyAudioProcessor&);
    ~LimitifyAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void showLicense();
    bool isLicenseShown() const { return licensePanel.isVisible(); }
    lmf::ui::LicensePanel& getLicensePanel() { return licensePanel; }

    static constexpr int kW = 640, kH = 480;

private:
    void timerCallback() override;
    void rebuildMenu();
    void loadFactory (int index);
    void loadFile (const juce::File& f);
    void saveDialog();
    void loadDialog();
    void showMessage (const juce::String& text);
    void updateComboText();
    void updateStatus();
    void updateAssist();

    LimitifyAudioProcessor& proc;
    juce::ComboBox presetBox;
    juce::TextButton saveButton { "SAVE" }, loadButton { "LOAD" }, licenseBtn { "LICENSE" };
    juce::ToggleButton autoButton { "AUTO REL" }, tpButton { "TRUE PEAK" };
    juce::AudioProcessorValueTreeState::ButtonAttachment autoAttach, tpAttach;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    juce::String shownName, shownStatus;
    lmf::ui::LimitifyLookAndFeel lnf;
    lmf::ui::Knob gain, ceiling, release, link, target;
    lmf::ui::MeterPanel meters;
    juce::HyperlinkButton site { "creativeaudiotools.com", juce::URL ("https://creativeaudiotools.com") };
    lmf::ui::LicensePanel licensePanel;
};
