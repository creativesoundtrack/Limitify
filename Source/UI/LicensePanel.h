// Limitify by Creative Audio Tools - licence panel (inside the plug-in): enter the licence key you received from Payhip (or an offline serial number).
#pragma once

#include "LookAndFeel.h"
#include "../License/License.h"

namespace lmf::ui
{
class LicensePanel : public juce::Component
{
public:
    explicit LicensePanel (lic::Controller& c) : ctl (c)
    {
        title.setText ("LICENCE", juce::dontSendNotification);
        title.setFont (fontOf (15.0f, true));
        title.setColour (juce::Label::textColourId, col::amber);
        status.setFont (fontOf (13.0f, true));
        status.setJustificationType (juce::Justification::topLeft);
        info.setFont (fontOf (12.0f));
        info.setColour (juce::Label::textColourId, col::textDim);
        info.setJustificationType (juce::Justification::topLeft);
        message.setFont (fontOf (12.0f, true));
        message.setJustificationType (juce::Justification::topLeft);
        key.setFont (fontOf (13.0f));
        key.setColour (juce::TextEditor::backgroundColourId, col::bg);
        key.setColour (juce::TextEditor::textColourId, col::text);
        key.setColour (juce::TextEditor::outlineColourId, col::border);
        key.setTextToShowWhenEmpty ("Paste your licence key here", col::textDim);
        key.setMultiLine (false);
        keyTitle.setText ("LICENCE KEY  (from your Payhip purchase e-mail)", juce::dontSendNotification);
        keyTitle.setFont (fontOf (11.5f, true));
        keyTitle.setColour (juce::Label::textColourId, col::textDim);
        activate.setButtonText ("Activate");
        activate.onClick = [this] {
            message.setColour (juce::Label::textColourId, col::textDim);
            message.setText ("Checking the key...", juce::dontSendNotification);
            activate.setEnabled (false);
            juce::Component::SafePointer<LicensePanel> safe (this);       // (not an init-capture: MSVC resolves 'this' wrongly there)
            ctl.submit (key.getText(), [safe] (juce::String err)
            {
                if (safe == nullptr) return;
                safe->activate.setEnabled (true);
                if (err.isEmpty()) safe->key.clear();
                safe->showResult (err);
            });
        };
        remove.setButtonText ("Sign out");
        buy.setButtonText ("Buy a licence");
        close.setButtonText ("Close");
        checkNow.setButtonText ("Check now");
        checkNow.onClick = [this] {
            message.setColour (juce::Label::textColourId, col::textDim);
            message.setText ("Checking...", juce::dontSendNotification);
            checkNow.setEnabled (false);
            juce::Component::SafePointer<LicensePanel> safe (this);
            ctl.checkNow ([safe] (juce::String err) { if (safe != nullptr) safe->showResult (err); });
        };
        remove.onClick = [this] { ctl.deactivate(); message.setText ({}, juce::dontSendNotification); update(); };
        close.onClick = [this] { setVisible (false); };
        for (auto* c2 : { (juce::Component*) &title, (juce::Component*) &status, (juce::Component*) &info, (juce::Component*) &message,
                          (juce::Component*) &keyTitle, (juce::Component*) &key, (juce::Component*) &activate, (juce::Component*) &buy, (juce::Component*) &checkNow, (juce::Component*) &remove, (juce::Component*) &close })
            addAndMakeVisible (c2);
        buy.onClick = [] { juce::URL (lic::kBuyUrl).launchInDefaultBrowser(); };
        buy.setVisible (juce::String (lic::kBuyUrl).isNotEmpty());
        update();
    }

    void showResult (const juce::String& err)
    {
        checkNow.setEnabled (true);
        if (err.isEmpty())
        {
            message.setColour (juce::Label::textColourId, col::amber);
            message.setText (ctl.status().allowed() ? "Licence OK. Thank you!" : "Done.", juce::dontSendNotification);
        }
        else { message.setColour (juce::Label::textColourId, col::red); message.setText (err, juce::dontSendNotification); }
        update();
    }

    void update()
    {
        const auto s = ctl.status();
        status.setText (s.shortText() + (s.name.isNotEmpty() ? "   -   licensed to " + s.name : ""), juce::dontSendNotification);
        status.setColour (juce::Label::textColourId, s.allowed() ? col::amber : col::red);
        juce::String t;
        if (s.kind == lic::Kind::Trial) t = "You are using the free trial. To keep using the plug-in afterwards, buy a licence and paste the key you receive below.";
        else if (s.kind == lic::Kind::Licensed && s.online)
            t = s.daysLeft < 0 ? "Licence verified online. Permanent licence: the plug-in checks it about once a day and also works offline for a few days."
                               : "Licence valid for " + juce::String (s.daysLeft) + " more day(s). The plug-in checks it online about once a day and also works offline for a few days.";
        else if (s.kind == lic::Kind::Licensed) t = s.daysLeft < 0 ? "Permanent licence. Nothing else to do." : "Licence valid for " + juce::String (s.daysLeft) + " more day(s). Enter the new serial number you receive at renewal.";
        else if (s.kind == lic::Kind::CheckRequired) t = "The plug-in must verify your licence online (no connection for too long, or the licence is not confirmed). Connect to the internet and press Check now.";
        else if (s.kind == lic::Kind::LicenseExpired && s.online) t = "This licence has expired. Contact Creative Audio Tools to renew it, then press Check now.";
        else t = "The plug-in is muted. Buy a licence and paste the key you receive below.";
        if (ctl.lastServerMessage().isNotEmpty() && ! s.allowed()) t += "\n" + ctl.lastServerMessage();
        t += "\n\nTerms and conditions: creativeaudiotools.com/terms-and-conditions";
        info.setText (t, juce::dontSendNotification);
        remove.setVisible (s.kind == lic::Kind::Licensed || s.kind == lic::Kind::LicenseExpired || s.kind == lic::Kind::CheckRequired);
        checkNow.setVisible (s.online);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.72f));
        const auto r = box();
        g.setColour (col::panel);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (col::border);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
    }
    void resized() override
    {
        auto r = box().reduced (22);
        title.setBounds (r.removeFromTop (26));
        status.setBounds (r.removeFromTop (24));
        info.setBounds (r.removeFromTop (70));
        r.removeFromTop (10);
        keyTitle.setBounds (r.removeFromTop (16));
        r.removeFromTop (4);
        { auto row = r.removeFromTop (30); activate.setBounds (row.removeFromRight (110)); row.removeFromRight (8); key.setBounds (row); }
        r.removeFromTop (8);
        message.setBounds (r.removeFromTop (44));
        auto row = r.removeFromBottom (32);
        close.setBounds (row.removeFromRight (90));
        row.removeFromRight (8);
        remove.setBounds (row.removeFromRight (130));
        row.removeFromRight (8);
        checkNow.setBounds (row.removeFromRight (110));
        buy.setBounds (row.removeFromLeft (130));
    }
    void mouseDown (const juce::MouseEvent&) override {}   // swallow clicks on the dimmed backdrop

private:
    juce::Rectangle<int> box() const { return juce::Rectangle<int> (560, 350).withCentre (getLocalBounds().getCentre()); }
    lic::Controller& ctl;
    juce::Label title, status, info, message;
    juce::TextEditor key;
    juce::Label keyTitle;
    juce::TextButton checkNow, remove, close, activate, buy;
};
} // namespace lmf::ui
