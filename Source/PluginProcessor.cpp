// Limitify by Creative Audio Tools - JUCE audio processor.
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace lmf;

namespace
{
juce::String dbText (float v, int) { return juce::String (v, 1) + " dB"; }
float dbValue (const juce::String& t) { return t.getFloatValue(); }
juce::String lufsText (float v, int) { return juce::String (v, 1) + " LUFS"; }
juce::String msText (float v, int) { return v >= 100.0f ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v, 1) + " ms"; }
juce::String pctText (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
juce::String onOff (bool b, int) { return b ? "On" : "Off"; }

float toDb (float lin) { return lin <= 1e-6f ? -100.0f : 20.0f * std::log10 (lin); }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout LimitifyAudioProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using A = juce::AudioParameterFloatAttributes;
    using B = juce::AudioParameterBool;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    // IDs are part of the saved-project / automation contract: never rename them.
    layout.add (std::make_unique<F> (juce::ParameterID { ids::gain, 1 }, "Gain",
                                     juce::NormalisableRange<float> (range::gainMin, range::gainMax, 0.1f), range::gainDef,
                                     A().withStringFromValueFunction (dbText).withValueFromStringFunction (dbValue)));
    layout.add (std::make_unique<F> (juce::ParameterID { ids::ceiling, 1 }, "Ceiling",
                                     juce::NormalisableRange<float> (range::ceilMin, range::ceilMax, 0.1f), range::ceilDef,
                                     A().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dBTP"; })
                                        .withValueFromStringFunction (dbValue)));
    juce::NormalisableRange<float> rel (range::relMin, range::relMax, 0.1f);
    rel.setSkewForCentre (100.0f);
    layout.add (std::make_unique<F> (juce::ParameterID { ids::release, 1 }, "Release", rel, range::relDef,
                                     A().withStringFromValueFunction (msText).withValueFromStringFunction (dbValue)));
    layout.add (std::make_unique<F> (juce::ParameterID { ids::link, 1 }, "Stereo Link",
                                     juce::NormalisableRange<float> (range::linkMin, range::linkMax, 1.0f), range::linkDef,
                                     A().withStringFromValueFunction (pctText).withValueFromStringFunction (dbValue)));
    layout.add (std::make_unique<F> (juce::ParameterID { ids::target, 1 }, "Target",
                                     juce::NormalisableRange<float> (range::targetMin, range::targetMax, 0.5f), range::targetDef,
                                     A().withStringFromValueFunction (lufsText).withValueFromStringFunction (dbValue)));
    layout.add (std::make_unique<B> (juce::ParameterID { ids::autoRel, 1 }, "Auto Release", true,
                                     juce::AudioParameterBoolAttributes().withStringFromValueFunction (onOff)));
    layout.add (std::make_unique<B> (juce::ParameterID { ids::truePeak, 1 }, "True Peak", true,
                                     juce::AudioParameterBoolAttributes().withStringFromValueFunction (onOff)));
    return layout;
}

LimitifyAudioProcessor::LimitifyAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool LimitifyAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
           && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

lmf::LimiterParams LimitifyAudioProcessor::readParams() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    lmf::LimiterParams p;
    p.gainDb = get (ids::gain);
    p.ceilingDb = get (ids::ceiling);
    p.releaseMs = get (ids::release);
    p.link = get (ids::link) * 0.01f;
    p.autoRelease = get (ids::autoRel) > 0.5f;
    p.truePeak = get (ids::truePeak) > 0.5f;
    return p;
}

lmf::PresetValues LimitifyAudioProcessor::currentValues() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    return { get (ids::gain), get (ids::ceiling), get (ids::release), get (ids::link), get (ids::target),
             get (ids::autoRel), get (ids::truePeak) };
}

void LimitifyAudioProcessor::applyPreset (const lmf::PresetValues& v, int mask, const juce::String& name)
{
    auto set = [this] (const char* id, float value) {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    };
    if (mask & mGain)     set (ids::gain, v.gain);
    if (mask & mCeiling)  set (ids::ceiling, v.ceiling);
    if (mask & mRelease)  set (ids::release, v.release);
    if (mask & mLink)     set (ids::link, v.link);
    if (mask & mTarget)   set (ids::target, v.target);
    if (mask & mAuto)     set (ids::autoRel, v.autoRelease);
    if (mask & mTruePeak) set (ids::truePeak, v.truePeak);
    tagPreset (name, v, mask);
}

void LimitifyAudioProcessor::applyFactory (int index)
{
    const auto& f = factoryPresets()[(size_t) juce::jlimit (0, kNumFactory - 1, index)];
    PresetValues v = currentValues();
    v.ceiling = f.ceiling;
    v.target = f.target;
    applyPreset (v, mPlatform, f.name);
}

void LimitifyAudioProcessor::tagPreset (const juce::String& name, const lmf::PresetValues& v, int mask)
{
    apvts.state.setProperty ("preset", name, nullptr);
    apvts.state.setProperty ("presetMask", mask, nullptr);
    apvts.state.setProperty ("presetVals", juce::String (v.gain) + "," + juce::String (v.ceiling) + "," + juce::String (v.release) + ","
                                               + juce::String (v.link) + "," + juce::String (v.target) + "," + juce::String (v.autoRelease)
                                               + "," + juce::String (v.truePeak), nullptr);
}

juce::String LimitifyAudioProcessor::presetName() const
{
    return apvts.state.getProperty ("preset", factoryPresets()[0].name).toString();
}

bool LimitifyAudioProcessor::presetStillMatches() const
{
    PresetValues ref;
    ref.ceiling = factoryPresets()[0].ceiling;
    ref.target = factoryPresets()[0].target;
    int mask = mPlatform;
    const auto tok = juce::StringArray::fromTokens (apvts.state.getProperty ("presetVals", {}).toString(), ",", "");
    if (tok.size() == 7)
    {
        ref = { tok[0].getFloatValue(), tok[1].getFloatValue(), tok[2].getFloatValue(), tok[3].getFloatValue(),
                tok[4].getFloatValue(), tok[5].getFloatValue(), tok[6].getFloatValue() };
        mask = (int) apvts.state.getProperty ("presetMask", (int) mAll);
    }
    return ref.nearlyEquals (currentValues(), mask);
}

void LimitifyAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateHz = sampleRate;
    limiter.prepare (sampleRate);
    limiter.setParams (readParams());
    loudness.prepare (sampleRate);
    // Many hosts call prepareToPlay every time the transport starts: an armed ASSIST must survive it. Only a real change of
    // sample rate / block size (which invalidates the shadow meters) restarts the measurement, and it keeps listening.
    if (sampleRate != assistFs || samplesPerBlock > assistBlock)
    {
        assist.prepare (sampleRate, samplesPerBlock);
        assistFs = sampleRate; assistBlock = samplesPerBlock;
        if (assistListening.load())
        {
            assistStartReq.store (true);
            assistSeconds.store (0.0f);
        }
    }
    wasPlaying = false;
    setLatencySamples (limiter.latencySamples());
    prepared = true;
}

void LimitifyAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (! prepared || buffer.getNumChannels() < 2 || n <= 0)
        return;

    if (! licensing.allowed())          // trial over / licence expired: silence (one atomic flag, no lock)
    {
        buffer.clear();
        return;
    }

    if (resetRequested.exchange (false))
        loudness.reset();

    if (assistStartReq.exchange (false))
    {
        assist.start (readParams());
        listenedSec = 0.0; wasPlaying = false;
    }
    if (assistListening.load())
    {
        bool playing = true;                                            // hosts without a play head: always listening
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                playing = pos->getIsPlaying();
        if (playing)
        {
            assist.setParams (readParams());
            assist.process (buffer.getReadPointer (0), buffer.getReadPointer (1), n);     // input BEFORE the real limiter
            listenedSec += (double) n / sampleRateHz;
        }
        const auto e = assist.estimate (apvts.getRawParameterValue (ids::target)->load());
        estGain.store (e.gainDb); estLufs.store (e.predictedLufs); estStatus.store ((int) e.status);
        assistSeconds.store ((float) listenedSec);
        if (wasPlaying && ! playing && listenedSec >= 10.0)             // transport stopped after a real pass: apply by itself
        {
            pendGain.store (e.gainDb); pendLufs.store (e.predictedLufs); pendStatus.store ((int) e.status);
            assistListening.store (false);
            triggerAsyncUpdate();
        }
        wasPlaying = playing;
    }

    limiter.setParams (readParams());
    limiter.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    loudness.process (buffer.getReadPointer (0), buffer.getReadPointer (1), n);
}

LimitifyAudioProcessor::Meters LimitifyAudioProcessor::readMeters() const
{
    return { toDb (limiter.inPk.load()), -toDb (limiter.grLin.load()), toDb (limiter.outPk.load()), toDb (limiter.outTp.load()),
             loudness.momentary.load(), loudness.shortTerm.load(), loudness.integrated.load() };
}

void LimitifyAudioProcessor::assistStart()
{
    appliedStatus.store (-1);
    estStatus.store (0); estGain.store (0.0f); estLufs.store (-100.0f); assistSeconds.store (0.0f);
    assistStartReq.store (true);
    assistListening.store (true);
}

void LimitifyAudioProcessor::assistCancel() { assistListening.store (false); }

void LimitifyAudioProcessor::assistApplyNow()
{
    if (! assistListening.exchange (false))
        return;
    commitAssist (estGain.load(), estLufs.load(), estStatus.load());
}

void LimitifyAudioProcessor::handleAsyncUpdate()
{
    commitAssist (pendGain.load(), pendLufs.load(), pendStatus.load());
}

void LimitifyAudioProcessor::commitAssist (float gainDb, float lufs, int status)
{
    if (status != (int) lmf::AssistStatus::NoSignal)
        if (auto* p = apvts.getParameter (ids::gain))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (gainDb));
            p->endChangeGesture();
        }
    appliedGain.store (gainDb); appliedLufs.store (lufs); appliedStatus.store (status);
}

LimitifyAudioProcessor::AssistInfo LimitifyAudioProcessor::readAssist() const
{
    lmf::AssistEstimate e;
    e.gainDb = estGain.load(); e.predictedLufs = estLufs.load(); e.status = (lmf::AssistStatus) estStatus.load();
    return { assistListening.load(), assistSeconds.load(), e, appliedStatus.load(), appliedGain.load(), appliedLufs.load() };
}

juce::AudioProcessorEditor* LimitifyAudioProcessor::createEditor()
{
    return new LimitifyAudioProcessorEditor (*this);
}

void LimitifyAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void LimitifyAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LimitifyAudioProcessor();
}
