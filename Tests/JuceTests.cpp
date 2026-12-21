// Limitify - test con JUCE: licenza (prova 7 giorni, seriale offline, chiave online senza server), muto a fine prova,
// preset .catlmf, stato del processore, lettura dei loudness dal processore e GUI (snapshot opzionale con LMF_SNAPSHOT_DIR).
// I seriali di esempio sono firmati con la chiave DEV: se LicensePublicKey.h contiene la chiave di produzione quei controlli sono saltati.
#include "PluginEditor.h"
#include "PresetFile.h"
#include <juce_events/juce_events.h>
#include <cstdlib>
#include <iostream>

namespace
{
const char* kSerialOk    = "LMFY-AECAB-52KAA-AAAAA-AAAFW-42MUP-FZUAW-VRQP3-YUZ6J-4KXQ2-VPXK4-3SG38-R3M94-ZWHFL-Z6QU8-UHN7T-A2JV3-6YQN2-249HH-KEGVK-ZQJZP-92RNM-4MJCA-4F4GG-PLFPK-GJKK5-3EHDX-8JXGJ-9SECA";   // "Mario Rossi", permanente, prodotto 4
const char* kSerialOther = "LMFY-AEASB-52KAA-AAAAA-AAAFW-42MUP-FZUAW-VRQP3-YVDJ2-26RLR-WLMVM-RYHXV-U6M9G-CVGWL-SBJMP-KD2VG-JX59S-3675H-C2BCR-7HQ3L-2LDYT-MQZAA-963PT-CFXHE-FR47V-UQB72-3HX4W-2YVPB-RJSHS";   // prodotto 1 (altro plug-in)

float peakOf (LimitifyAudioProcessor& p)
{
    juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer mb;
    float pk = 0.0f;
    for (int k = 0; k < 40; ++k)
    {
        for (int i = 0; i < 512; ++i) { const float v = 0.3f * std::sin (0.05f * (float) (i + 512 * k)); b.setSample (0, i, v); b.setSample (1, i, v); }
        p.processBlock (b, mb);
        if (k >= 30) pk = std::max (pk, b.getMagnitude (0, 512));
    }
    return pk;
}

void snapshot (juce::Component& c, const juce::String& name)
{
    if (auto dir = juce::SystemStats::getEnvironmentVariable ("LMF_SNAPSHOT_DIR", {}); dir.isNotEmpty())
    {
        auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
        juce::File f (juce::File (dir).getChildFile (name)); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
    }
}
} // namespace

struct LimitifyTests : juce::UnitTest
{
    LimitifyTests() : juce::UnitTest ("Limitify", "LMF") {}

    void runTest() override
    {
        using namespace lmf::lic;
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lmf_test_" + juce::String (juce::Time::currentTimeMillis()));
        tmp.createDirectory();
       #if JUCE_WINDOWS
        _putenv_s ("APPDATA", tmp.getFullPathName().toRawUTF8());
       #else
        ::setenv ("HOME", tmp.getFullPathName().toRawUTF8(), 1);
        ::setenv ("XDG_CONFIG_HOME", tmp.getFullPathName().toRawUTF8(), 1);
       #endif
        auto wipe = [] { Store::removeKey(); Store::removeToken(); for (auto d : { Store::userDir(), Store::commonDir() }) d.getChildFile ("state.dat").deleteFile(); };
        wipe();

        beginTest ("Licenza: prova 7 giorni, scadenza, seriali, uscita");
        {
            LimitifyAudioProcessor p; p.prepareToPlay (48000.0, 512);
            p.licensing.serverUrl = {};       // i test non parlano mai con un server reale
            auto st = p.licensing.status();
            expect (st.kind == Kind::Trial && st.daysLeft == 7 && p.licensing.allowed(), "prima partenza = prova di 7 giorni");
            expect (peakOf (p) > 0.05f, "durante la prova l'audio passa");

            const int today = todayNumber();
            Store::saveTrial ({ false, today - 30, today });
            p.licensing.refresh();
            expect (! p.licensing.allowed() && p.licensing.status().kind == Kind::TrialEnded, "prova finita -> non consentito");
            expect (peakOf (p) < 1e-9f, "prova finita -> silenzio");

            juce::String err = "unset";
            p.licensing.submit ("not-a-key", [&] (juce::String e) { err = e; });
            expect (err.isNotEmpty() && err != "unset" && ! p.licensing.allowed(), "testo non valido rifiutato: " + err);

            if (kIsDevKey)
            {
                err = "unset";
                p.licensing.submit (kSerialOther, [&] (juce::String e) { err = e; });
                expect (err.isNotEmpty() && err != "unset" && ! p.licensing.allowed(), "seriale di un altro prodotto rifiutato: " + err);
                err = "unset";
                p.licensing.submit (kSerialOk, [&] (juce::String e) { err = e; });
                expect (err.isEmpty() && p.licensing.allowed() && p.licensing.status().kind == Kind::Licensed
                        && p.licensing.status().name == "Mario Rossi", "seriale valido attiva subito: " + err);
                expect (peakOf (p) > 0.05f, "con licenza l'audio passa di nuovo");
            }
            else
                logMessage ("[info] chiave pubblica di produzione: controlli sui seriali di esempio saltati");
            p.licensing.deactivate();
            expect (! p.licensing.allowed(), "uscita -> torna alla prova scaduta (silenzio)");
        }

        beginTest ("Licenza: chiave online senza server configurato, costanti prodotto");
        {
            LimitifyAudioProcessor p;
            p.licensing.serverUrl = {};
            juce::String err = "unset";
            p.licensing.submit ("LMFY-ABCDE-FGHJK-MNPQR-STUVW", [&] (juce::String e) { err = e; });
            expect (err.isNotEmpty() && err != "unset", "messaggio: " + err);
            expectEquals (juce::String (kServerUrl), juce::String ("https://vpcsrunejjbholsdhatr.supabase.co/functions/v1"));
            expectEquals ((int) kProduct, 4);
            expectEquals ((int) kTrialDays, 7);
        }
        wipe();

        beginTest ("Licenza GUI: pannello e riapertura automatica a fine prova");
        {
            LimitifyAudioProcessor p; p.prepareToPlay (48000.0, 512);
            p.licensing.serverUrl = {};
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            auto* e = dynamic_cast<LimitifyAudioProcessorEditor*> (ed.get());
            expect (e != nullptr && ! e->isLicenseShown(), "pannello nascosto durante la prova");
            snapshot (*ed, "main.png");
            e->showLicense();
            expect (e->isLicenseShown(), "LICENSE apre il pannello");
            snapshot (*ed, "licence_trial.png");
            e->getLicensePanel().setVisible (false);
            const int today = todayNumber();
            Store::saveTrial ({ false, today - 30, today });
            p.licensing.refresh();
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            expect (e->isLicenseShown(), "il pannello si apre da solo a fine prova");
            snapshot (*ed, "licence_ended.png");
            ed.reset();
        }
        wipe();

        beginTest ("Preset: .catlmf, file difettosi, stato del processore");
        {
            using namespace lmf;
            auto dir = tmp.getChildFile ("presets"); dir.createDirectory();
            PresetValues v; v.gain = 7.5f; v.ceiling = -2.0f; v.release = 250.0f; v.link = 60.0f; v.target = -11.0f; v.autoRelease = 0.0f; v.truePeak = 0.0f;
            auto f = dir.getChildFile ("Mine.catlmf");
            expect (presetfile::write (f, v, "Mine"), "scrittura");
            PresetValues r; juce::String n;
            expect (presetfile::read (f, r, n).isEmpty() && r.nearlyEquals (v, mAll, 0.001f) && n == "Mine", "round trip");
            auto bad = [&] (const char* fname, const juce::String& text) {
                auto b = dir.getChildFile (fname); b.replaceWithText (text);
                PresetValues x; juce::String nn;
                expect (presetfile::read (b, x, nn).isNotEmpty(), juce::String ("rifiutato: ") + fname);
            };
            bad ("empty.catlmf", ""); bad ("junk.catlmf", "hello {{{"); bad ("array.catlmf", "[1,2]");
            bad ("wrong.catlmf", R"({"format":"catmsr","version":1})");
            bad ("missing.catlmf", R"({"format":"catlmf","version":1,"gain":0})");
            bad ("nover.catlmf", R"({"format":"catlmf","gain":0,"ceiling":-1,"release":100,"link":100,"target":-14,"auto":1,"truepeak":1})");
            { auto h = dir.getChildFile ("huge.catlmf"); h.replaceWithText (juce::String::repeatedString ("x", 100000)); PresetValues x; juce::String nn; expect (presetfile::read (h, x, nn).isNotEmpty(), "file enorme"); }
            { auto c = dir.getChildFile ("Clamp.catlmf");
              c.replaceWithText (R"({"format":"catlmf","version":1,"gain":900,"ceiling":5,"release":-3,"link":1e9,"target":-100,"auto":1,"truepeak":0})");
              PresetValues x; juce::String nn;
              expect (presetfile::read (c, x, nn).isEmpty() && std::abs (x.gain - range::gainMax) < 1e-4f && std::abs (x.ceiling - range::ceilMax) < 1e-4f && std::abs (x.release - range::relMin) < 1e-4f
                      && std::abs (x.link - range::linkMax) < 1e-4f && std::abs (x.target - range::targetMin) < 1e-4f && nn == "Clamp", "valori fuori range limitati"); }

            LimitifyAudioProcessor p; p.prepareToPlay (48000.0, 512); p.licensing.serverUrl = {};
            expect (p.presetStillMatches(), "stato iniziale = Default");
            p.applyPreset ({ 0, 0, 0, 0, 0, 0, 0 }, 0, "none");
            int idx = -1; for (int i = 0; i < kNumFactory; ++i) if (juce::String (factoryPresets()[(size_t) i].name) == "Apple Music") idx = i;
            p.applyFactory (idx);
            expect (std::abs (p.currentValues().target + 16.0f) < 0.01f && std::abs (p.currentValues().ceiling + 1.0f) < 0.01f, "Apple Music = -16 LUFS / -1 dBTP");
            expect (p.presetName() == "Apple Music" && p.presetStillMatches(), "nome preset");
            p.apvts.getParameter (ids::gain)->setValueNotifyingHost (p.apvts.getParameter (ids::gain)->convertTo0to1 (9.0f));
            expect (p.presetStillMatches(), "muovere GAIN non lascia il preset di piattaforma");
            p.apvts.getParameter (ids::target)->setValueNotifyingHost (0.9f);
            expect (! p.presetStillMatches(), "muovere TARGET -> Custom");
            p.applyPreset (v, mAll, "Mine");
            juce::MemoryBlock mb; p.getStateInformation (mb);
            LimitifyAudioProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
            expect (q.currentValues().nearlyEquals (v, mAll, 0.2f) && q.presetName() == "Mine" && q.presetStillMatches(), "stato salvato e ripristinato");
            { const char junk[] = "not xml"; q.setStateInformation (junk, (int) sizeof junk); }
        }

        beginTest ("Processore: limitazione, latenza, LUFS");
        {
            LimitifyAudioProcessor p; p.prepareToPlay (48000.0, 512); p.licensing.serverUrl = {};
            expect (p.getLatencySamples() > 0, "latenza dichiarata");
            p.apvts.getParameter (lmf::ids::gain)->setValueNotifyingHost (p.apvts.getParameter (lmf::ids::gain)->convertTo0to1 (12.0f));
            p.apvts.getParameter (lmf::ids::ceiling)->setValueNotifyingHost (p.apvts.getParameter (lmf::ids::ceiling)->convertTo0to1 (-2.0f));
            juce::AudioBuffer<float> b (2, 480); juce::MidiBuffer mb; float pk = 0.0f;
            for (int k = 0; k < 400; ++k)
            {
                for (int i = 0; i < 480; ++i) { const float v = 0.5f * std::sin (0.07f * (float) (i + 480 * k)); b.setSample (0, i, v); b.setSample (1, i, -v); }
                p.processBlock (b, mb);
                if (k > 20) pk = std::max (pk, b.getMagnitude (0, 480));
            }
            expect (pk <= std::pow (10.0f, -2.0f / 20.0f) + 1e-5f, "picco <= ceiling: " + juce::String (pk));
            const auto m = p.readMeters();
            expect (m.integrated > -30.0f && m.integrated < 0.0f && m.grDb > 3.0f, "meter: LUFS " + juce::String (m.integrated) + " GR " + juce::String (m.grDb));
            p.resetLoudness(); peakOf (p);
        }
        beginTest ("Assist: ascolta il brano e imposta Gain per il Target");
        {
            LimitifyAudioProcessor p; p.prepareToPlay (48000.0, 512); p.licensing.serverUrl = {};
            auto setP = [&p] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
            setP (lmf::ids::target, -14.0f); setP (lmf::ids::ceiling, -1.0f); setP (lmf::ids::gain, 0.0f);
            juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer mb;
            auto feed = [&] (int seconds) {
                for (int k = 0; k < seconds * 48000 / 512; ++k)
                {
                    for (int i = 0; i < 512; ++i)
                    {
                        const double t = (double) (k * 512 + i) / 48000.0, env = 0.1 + 0.9 * std::pow (0.5 * (1.0 + std::sin (6.2831853 * 0.2 * t)), 2.0);
                        const float v = (float) (0.12 * env * (std::sin (6.2831853 * 220.0 * t) + 0.6 * std::sin (6.2831853 * 1830.0 * t + 1.0) + 0.4 * std::sin (6.2831853 * 6100.0 * t)));
                        b.setSample (0, i, v); b.setSample (1, i, v * 0.9f);
                    }
                    p.processBlock (b, mb);
                }
            };
            expect (! p.readAssist().listening, "assist spento all'inizio");
            p.assistStart();
            expect (p.readAssist().listening, "assist in ascolto");
            feed (25);
            const auto info = p.readAssist();
            expect (info.est.status == lmf::AssistStatus::Ok && info.seconds > 24.0f, "stima disponibile dopo 25 s");
            p.assistApplyNow();
            const float g = p.apvts.getRawParameterValue (lmf::ids::gain)->load();
            expect (! p.readAssist().listening && p.readAssist().appliedStatus == (int) lmf::AssistStatus::Ok, "applicato e fermo");
            expect (std::abs (g - info.est.gainDb) < 0.11f && g > 0.5f, "Gain impostato = stima: " + juce::String (g));
            p.resetLoudness(); feed (25);
            const float got = p.readMeters().integrated;
            expect (std::abs (got + 14.0f) < 0.4f, "dopo l'assist il brano e' a " + juce::String (got) + " LUFS (target -14)");
            p.assistStart(); p.assistCancel();
            expect (! p.readAssist().listening, "annulla");

            // l'host richiama prepareToPlay quando parte il play: l'assist armato deve restare in ascolto e contare
            p.assistStart();
            p.prepareToPlay (48000.0, 512);
            expect (p.readAssist().listening, "armato: resta in ascolto dopo prepareToPlay (stesso sample rate)");
            feed (3);
            expect (p.readAssist().seconds > 2.5f, "il conteggio parte dopo il play: " + juce::String (p.readAssist().seconds));
            p.prepareToPlay (48000.0, 256);
            feed (1);
            expect (p.readAssist().listening && p.readAssist().seconds > 3.5f, "un secondo prepareToPlay non azzera il conteggio");
            p.prepareToPlay (44100.0, 512);
            expect (p.readAssist().listening, "cambio sample rate: resta armato");
            p.assistCancel();
        }
        wipe();
        tmp.deleteRecursively();
    }
};
static LimitifyTests limitifyTests;

int main (int, char**)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.setPassesAreLogged (false);
    runner.runTestsInCategory ("LMF");
    int failures = 0, total = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        auto* r = runner.getResult (i);
        failures += r->failures; total += r->passes + r->failures;
        std::cout << (r->failures == 0 ? "[ OK ] " : "[FAIL] ") << r->unitTestName << " / " << r->subcategoryName
                  << "  (" << r->passes << " ok, " << r->failures << " fail)\n";
        for (auto& m : r->messages) std::cout << "        " << m << "\n";
    }
    std::cout << "\nTOTALE: " << total << " verifiche, " << failures << " fallite\n";
    return failures == 0 ? 0 : 1;
}
