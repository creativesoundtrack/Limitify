// Limitify by Creative Audio Tools - editor.
#include "PluginEditor.h"

using namespace lmf::ui;

LimitifyAudioProcessorEditor::LimitifyAudioProcessorEditor (LimitifyAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      autoAttach (p.apvts, lmf::ids::autoRel, autoButton),
      tpAttach (p.apvts, lmf::ids::truePeak, tpButton),
      gain (p.apvts, lmf::ids::gain, "Gain"),
      ceiling (p.apvts, lmf::ids::ceiling, "Ceiling"),
      release (p.apvts, lmf::ids::release, "Release"),
      link (p.apvts, lmf::ids::link, "Stereo Link"),
      target (p.apvts, lmf::ids::target, "Target"),
      licensePanel (p.licensing)
{
    setLookAndFeel (&lnf);
    for (auto* k : { &gain, &ceiling, &release, &link, &target })
        addAndMakeVisible (*k);
    addAndMakeVisible (meters);
    meters.onReset = [this] { proc.resetLoudness(); proc.assistCancel(); };
    meters.onAssist = [this] {
        if (proc.readAssist().listening) proc.assistApplyNow(); else proc.assistStart();
    };

    site.setFont (fontOf (11.0f), false, juce::Justification::centredRight);
    site.setColour (juce::HyperlinkButton::textColourId, col::gold);
    site.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (site);

    autoButton.setTooltip ("Program-dependent release: faster on short peaks, slower on sustained limiting (scales the RELEASE knob)");
    tpButton.setTooltip ("True-peak (inter-sample) detection, 8x oversampled. Off = sample peaks only");
    addAndMakeVisible (autoButton);
    addAndMakeVisible (tpButton);

    presetBox.setJustificationType (juce::Justification::centredLeft);
    presetBox.setTextWhenNothingSelected ("Default");
    presetBox.onChange = [this] {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id <= lmf::kNumFactory)
            loadFactory (id - 1);
        else if (id >= 1000 && id - 1000 < userFiles.size())
            loadFile (userFiles[id - 1000]);
    };
    saveButton.onClick = [this] { saveDialog(); };
    loadButton.onClick = [this] { loadDialog(); };
    addAndMakeVisible (presetBox);
    addAndMakeVisible (saveButton);
    addAndMakeVisible (loadButton);

    licenseBtn.setTooltip ("Licence: paste the key from your Payhip purchase. 7-day free trial; without a licence afterwards the plug-in is muted.");
    licenseBtn.onClick = [this] { showLicense(); };
    addAndMakeVisible (licenseBtn);

    addChildComponent (licensePanel);      // last child = on top of everything
   #if LMF_LICENSING
    proc.licensing.onChange = [safe = juce::Component::SafePointer<LimitifyAudioProcessorEditor> (this)] {
        if (safe == nullptr) return;
        safe->licensePanel.update();
        safe->updateStatus();
        if (! safe->proc.licensing.allowed()) safe->showLicense();
    };
    if (! proc.licensing.allowed()) showLicense();
   #else
    licenseBtn.setVisible (false);
   #endif

    rebuildMenu();
    updateComboText();
    updateStatus();
    startTimerHz (30);
    setSize (kW, kH);
}

LimitifyAudioProcessorEditor::~LimitifyAudioProcessorEditor()
{
    stopTimer();
    proc.licensing.onChange = nullptr;
    chooser.reset();
    setLookAndFeel (nullptr);
}

void LimitifyAudioProcessorEditor::showLicense()
{
    licensePanel.update();
    licensePanel.setVisible (true);
    licensePanel.toFront (true);
}

void LimitifyAudioProcessorEditor::rebuildMenu()
{
    presetBox.clear (juce::dontSendNotification);
    int id = 1;
    auto lastGroup = lmf::Group::Default;
    for (const auto& f : lmf::factoryPresets())
    {
        if (f.group != lastGroup)
        {
            presetBox.addSeparator();
            presetBox.addSectionHeading (lmf::groupTitle (f.group));
            lastGroup = f.group;
        }
        presetBox.addItem (f.name, id++);
    }
    userFiles = lmf::presetfile::userPresets();
    if (! userFiles.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("User presets");
        for (int i = 0; i < userFiles.size(); ++i)
            presetBox.addItem (userFiles[i].getFileNameWithoutExtension(), 1000 + i);
    }
}

void LimitifyAudioProcessorEditor::loadFactory (int index)
{
    proc.applyFactory (index);
    updateComboText();
}

void LimitifyAudioProcessorEditor::loadFile (const juce::File& f)
{
    lmf::PresetValues v;
    juce::String name;
    const auto err = lmf::presetfile::read (f, v, name);
    if (err.isNotEmpty())
    {
        showMessage (err);
        updateComboText();
        return;
    }
    proc.applyPreset (v, lmf::mAll, name);
    updateComboText();
}

void LimitifyAudioProcessorEditor::showMessage (const juce::String& text)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Limitify", text);
}

void LimitifyAudioProcessorEditor::saveDialog()
{
    auto dir = lmf::presetfile::userFolder();
    dir.createDirectory();
    const auto base = proc.presetStillMatches() ? proc.presetName() : juce::String ("My Preset");
    chooser = std::make_unique<juce::FileChooser> ("Save preset", dir.getChildFile (juce::File::createLegalFileName (base) + lmf::presetfile::extension),
                                                   lmf::presetfile::wildcard);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe = juce::Component::SafePointer<LimitifyAudioProcessorEditor> (this)] (const juce::FileChooser& fc) {
                              if (safe == nullptr)
                                  return;
                              auto f = fc.getResult();
                              if (f == juce::File())
                                  return;
                              f = f.withFileExtension (lmf::presetfile::extension);
                              const auto name = f.getFileNameWithoutExtension();
                              const auto v = safe->proc.currentValues();
                              if (! lmf::presetfile::write (f, v, name))
                              {
                                  safe->showMessage ("The preset could not be saved here.");
                                  return;
                              }
                              safe->proc.tagPreset (name, v, lmf::mAll);
                              safe->rebuildMenu();
                              safe->updateComboText();
                          });
}

void LimitifyAudioProcessorEditor::loadDialog()
{
    auto dir = lmf::presetfile::userFolder();
    chooser = std::make_unique<juce::FileChooser> ("Load preset", dir.isDirectory() ? dir : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   lmf::presetfile::wildcard);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<LimitifyAudioProcessorEditor> (this)] (const juce::FileChooser& fc) {
                              if (safe == nullptr)
                                  return;
                              const auto f = fc.getResult();
                              if (f != juce::File())
                                  safe->loadFile (f);
                          });
}

// Shows the preset name while the controls still match it, "Custom" as soon as one is moved.
void LimitifyAudioProcessorEditor::updateComboText()
{
    const juce::String text = proc.presetStillMatches() ? proc.presetName() : juce::String ("Custom");
    if (text != shownName)
    {
        shownName = text;
        presetBox.setText (text, juce::dontSendNotification);
    }
}

void LimitifyAudioProcessorEditor::updateStatus()
{
   #if LMF_LICENSING
    const auto s = proc.licensing.status();
    shownStatus = s.shortText();
    licenseBtn.setColour (juce::TextButton::textColourOffId, s.allowed() ? col::text : col::red);
   #endif
    repaint (kW - 330, 10, 320, 24);
}

void LimitifyAudioProcessorEditor::updateAssist()
{
    using lmf::AssistStatus;
    const auto a = proc.readAssist();
    auto sgn = [] (float v) { return (v >= 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; };
    juce::String text;
    juce::Colour c = col::textDim;
    if (a.listening)
    {
        const int sec = (int) a.seconds;
        const auto t = juce::String::formatted ("%d:%02d", sec / 60, sec % 60);
        c = col::amber;
        switch (a.est.status)
        {
            case AssistStatus::NoSignal:   text = a.seconds < 0.05f ? juce::String ("ARMED - PRESS PLAY") : "LISTENING " + t + "  -- dB"; break;
            case AssistStatus::Ok:         text = "LISTENING " + t + "  > " + sgn (a.est.gainDb); break;
            case AssistStatus::MaxReached: text = "LISTENING " + t + "  max " + sgn (a.est.gainDb); break;
            case AssistStatus::MinReached: text = "LISTENING " + t + "  min " + sgn (a.est.gainDb); break;
        }
    }
    else if (a.appliedStatus >= 0)
    {
        switch ((AssistStatus) a.appliedStatus)
        {
            case AssistStatus::NoSignal:   text = "No signal heard"; break;
            case AssistStatus::Ok:         text = "Gain set " + sgn (a.appliedGain); c = col::green; break;
            case AssistStatus::MaxReached: text = "Max " + sgn (a.appliedGain) + " (" + juce::String (a.appliedLufs, 1) + " LUFS)"; c = col::orange; break;
            case AssistStatus::MinReached: text = "Too loud: Gain " + sgn (a.appliedGain); c = col::orange; break;
        }
    }
    meters.setAssist (a.listening, text, c);
}

void LimitifyAudioProcessorEditor::timerCallback()
{
    updateComboText();
    const auto m = proc.readMeters();
    MeterData d;
    d.inPeakDb = m.inPeakDb; d.grDb = m.grDb; d.outPeakDb = m.outPeakDb; d.outTruePeakDb = m.outTruePeakDb;
    d.momentary = m.momentary; d.shortTerm = m.shortTerm; d.integrated = m.integrated;
    updateAssist();
    meters.update (d, proc.apvts.getRawParameterValue (lmf::ids::ceiling)->load(), proc.apvts.getRawParameterValue (lmf::ids::target)->load());
}

void LimitifyAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);

    // header
    juce::ColourGradient hg (col::panelHi, 0, 0, col::bg, 0, 70.0f, false);
    g.setGradientFill (hg);
    g.fillRect (0, 0, kW, 70);
    g.setColour (col::border);
    g.drawHorizontalLine (70, 0.0f, (float) kW);

    // logo: gold ring with a waveform whose peaks are flattened by the limiter (same ring as the other Creative Audio Tools plug-ins)
    const juce::Rectangle<float> logo (22.0f, 14.0f, 42.0f, 42.0f);
    g.setColour (col::amber);
    g.drawEllipse (logo, 2.2f);
    {
        juce::Path wave;
        const float cy = logo.getCentreY(), lim = 6.5f;
        for (int i = 0; i <= 26; ++i)
        {
            const float x = logo.getX() + 8.0f + (float) i * 1.0f;
            const float y = cy - juce::jlimit (-lim, lim, 15.0f * std::sin ((float) i * 0.55f));
            if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
        }
        g.setColour (col::gold);
        g.strokePath (wave, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col::orange.withAlpha (0.7f));
        g.drawHorizontalLine ((int) (cy - lim - 1.0f), logo.getX() + 8.0f, logo.getX() + 34.0f);
    }

    g.setColour (col::text);
    g.setFont (fontOf (24.0f, true));
    g.drawText ("LIMITIFY", 78, 12, 300, 30, juce::Justification::centredLeft);
    g.setColour (col::gold);
    g.setFont (fontOf (12.0f));
    g.drawText (juce::String ("BY CREATIVE AUDIO TOOLS  -  v") + JucePlugin_VersionString, 80, 40, 360, 16, juce::Justification::centredLeft);

    // licence status (top right)
   #if LMF_LICENSING
    {
        const auto s = proc.licensing.status();
        g.setColour (s.allowed() ? col::amber : col::red);
        g.setFont (fontOf (11.0f, true));
        g.drawText (shownStatus, kW - 340, 12, 224 + 0, 18, juce::Justification::centredRight);
    }
   #endif

    // knob panel
    const juce::Rectangle<float> panel (20.0f, 124.0f, (float) kW - 40.0f, 170.0f);
    g.setColour (col::panel);
    g.fillRoundedRectangle (panel, 8.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (panel.reduced (0.5f), 8.0f, 1.0f);

    // footer
    g.setColour (col::textDim);
    g.setFont (fontOf (11.0f));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xa9")) + " 2026 Creative Audio Tools. All rights reserved.",
                20, 448, 300, 24, juce::Justification::centredLeft);
}

void LimitifyAudioProcessorEditor::resized()
{
    presetBox.setBounds (20, 84, 226, 28);
    autoButton.setBounds (254, 84, 94, 28);
    tpButton.setBounds (354, 84, 100, 28);
    saveButton.setBounds (kW - 20 - 160, 84, 76, 28);
    loadButton.setBounds (kW - 20 - 76, 84, 76, 28);
    licenseBtn.setBounds (kW - 20 - 96, 34, 96, 24);

    auto area = juce::Rectangle<int> (20, 124, kW - 40, 170).reduced (8, 12);
    const int w = area.getWidth() / 5;
    for (auto* k : { &gain, &ceiling, &release, &link, &target })
        k->setBounds (area.removeFromLeft (w).reduced (4, 0));

    meters.setBounds (20, 306, kW - 40, 134);
    site.setBounds (kW - 20 - 170, 448, 170, 24);
    licensePanel.setBounds (0, 0, kW, kH);
}
