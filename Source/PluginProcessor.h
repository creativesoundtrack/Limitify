// Limitify by Creative Audio Tools - JUCE audio processor.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/Limiter.h"
#include "DSP/Loudness.h"
#include "DSP/Assist.h"
#include "PresetData.h"
#include "License/License.h"

namespace lmf::ids
{
    inline constexpr const char* gain = "gain";
    inline constexpr const char* ceiling = "ceiling";
    inline constexpr const char* release = "release";
    inline constexpr const char* link = "link";
    inline constexpr const char* target = "target";
    inline constexpr const char* autoRel = "autorelease";
    inline constexpr const char* truePeak = "truepeak";
}

class LimitifyAudioProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    LimitifyAudioProcessor();
    ~LimitifyAudioProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Limitify"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    lmf::lic::Controller licensing;       // 7-day trial / Payhip key / signed serial; the audio thread only reads licensing.allowed()

    // ---- presets (values go through the host parameters: undo / automation friendly)
    lmf::PresetValues currentValues() const;
    void applyPreset (const lmf::PresetValues&, int mask, const juce::String& name);
    void applyFactory (int index);
    juce::String presetName() const;
    void tagPreset (const juce::String& name, const lmf::PresetValues& v, int mask);
    bool presetStillMatches() const;

    // ---- meters (written by the audio thread, read by the editor)
    struct Meters
    {
        float inPeakDb, grDb, outPeakDb, outTruePeakDb, momentary, shortTerm, integrated;
    };
    Meters readMeters() const;
    void resetLoudness() { resetRequested.store (true); }

    // ---- ASSIST: listen to the whole track, then set GAIN so the limited output reaches TARGET (never above it)
    struct AssistInfo
    {
        bool listening;
        float seconds;
        lmf::AssistEstimate est;      // running estimate while listening
        int appliedStatus;            // -1 = nothing applied yet, else an lmf::AssistStatus
        float appliedGain;
        float appliedLufs;
    };
    void assistStart();               // message thread: restart the measurement and begin listening
    void assistApplyNow();            // message thread: stop and apply the current estimate to GAIN
    void assistCancel();              // message thread: stop without changing anything
    AssistInfo readAssist() const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    lmf::LimiterParams readParams() const;

    void handleAsyncUpdate() override;
    void commitAssist (float gainDb, float lufs, int status);

    lmf::StereoLimiter limiter;
    lmf::LoudnessMeter loudness;
    lmf::AssistEngine assist;
    std::atomic<bool> assistStartReq { false }, assistListening { false };
    std::atomic<float> assistSeconds { 0.0f }, estGain { 0.0f }, estLufs { -100.0f }, pendGain { 0.0f }, pendLufs { -100.0f },
                       appliedGain { 0.0f }, appliedLufs { -100.0f };
    std::atomic<int> estStatus { 0 }, pendStatus { -1 }, appliedStatus { -1 };
    double listenedSec = 0.0, assistFs = 0.0;
    int assistBlock = 0;
    bool wasPlaying = false;
    std::atomic<bool> resetRequested { false };
    double sampleRateHz = 48000.0;
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimitifyAudioProcessor)
};
