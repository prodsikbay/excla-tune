#include "PluginProcessor.h"
#include "PluginEditor.h"

using excla::sevensix::Scales;

namespace
{
    juce::String attenText (float db, int)
    {
        if (db <= (float) Scales::kMinDb + 0.05f) return "-inf dB";
        return juce::String (db, 1) + " dB";
    }
    float attenFromText (const juce::String& t)
    {
        if (t.containsIgnoreCase ("inf")) return (float) Scales::kMinDb;
        return juce::jlimit ((float) Scales::kMinDb, 0.0f, -std::abs (t.retainCharacters ("0123456789.").getFloatValue()));
    }
}

ExclaSevenSixProcessor::ExclaSevenSixProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EXCLA_76", createLayout())
{
    pIn       = apvts.getRawParameterValue (SevenSixIDs::input);
    pOut      = apvts.getRawParameterValue (SevenSixIDs::output);
    pAttack   = apvts.getRawParameterValue (SevenSixIDs::attack);
    pRelease  = apvts.getRawParameterValue (SevenSixIDs::release);
    pRatio    = apvts.getRawParameterValue (SevenSixIDs::ratio);
    pRevision = apvts.getRawParameterValue (SevenSixIDs::revision);
    pAnalog   = apvts.getRawParameterValue (SevenSixIDs::analog);
    pAuto     = apvts.getRawParameterValue (SevenSixIDs::autoMakeup);
    pComp     = apvts.getRawParameterValue (SevenSixIDs::comp);
    pMix      = apvts.getRawParameterValue (SevenSixIDs::mix);
    pTrim     = apvts.getRawParameterValue (SevenSixIDs::trim);
    pBypass   = apvts.getRawParameterValue (SevenSixIDs::bypass);
    bypassParam = apvts.getParameter (SevenSixIDs::bypass);
    for (auto* id : { SevenSixIDs::input, SevenSixIDs::ratio, SevenSixIDs::revision, SevenSixIDs::autoMakeup })
        apvts.addParameterListener (id, this);
    resyncAutoMakeup();
}

ExclaSevenSixProcessor::~ExclaSevenSixProcessor()
{
    for (auto* id : { SevenSixIDs::input, SevenSixIDs::ratio, SevenSixIDs::revision, SevenSixIDs::autoMakeup })
        apvts.removeParameterListener (id, this);
    cancelPendingUpdate();
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaSevenSixProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const NormalisableRange<float> atten ((float) Scales::kMinDb, 0.0f, 0.1f);

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { SevenSixIDs::input, 1 }, "Input", atten, -30.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (attenText).withValueFromStringFunction (attenFromText)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { SevenSixIDs::output, 1 }, "Output", atten, -18.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (attenText).withValueFromStringFunction (attenFromText)));

    auto timeText = [] (bool att)
    {
        return [att] (float v, int)
        {
            const double s = att ? Scales::attackSeconds (v, false) : Scales::releaseSeconds (v, false);
            const String t = att ? String (roundToInt (s * 1.0e6)) + " us" : String (roundToInt (s * 1.0e3)) + " ms";
            return String (v, 2) + " (" + t + ")";
        };
    };
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { SevenSixIDs::attack, 1 }, "Attack",
        NormalisableRange<float> (1.0f, 7.0f, 0.01f), 3.0f, AudioParameterFloatAttributes().withStringFromValueFunction (timeText (true))));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { SevenSixIDs::release, 1 }, "Release",
        NormalisableRange<float> (1.0f, 7.0f, 0.01f), 4.0f, AudioParameterFloatAttributes().withStringFromValueFunction (timeText (false))));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { SevenSixIDs::ratio, 1 }, "Ratio", StringArray { "4:1", "8:1", "12:1", "20:1", "All" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { SevenSixIDs::revision, 1 }, "Revision", StringArray { "Bluey", "Blacky" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { SevenSixIDs::analog, 1 }, "Analog", StringArray { "50 Hz", "60 Hz", "Off" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { SevenSixIDs::meter, 1 }, "Meter", StringArray { "GR", "In", "Out" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { SevenSixIDs::autoMakeup, 1 }, "Auto Makeup", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { SevenSixIDs::comp, 1 }, "Compression", true));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { SevenSixIDs::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " %"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { SevenSixIDs::trim, 1 }, "Trim",
        NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return (v > 0.04f ? "+" : "") + String (v, 1) + " dB"; })));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { SevenSixIDs::bypass, 1 }, "Bypass", false));
    return layout;
}

excla::sevensix::Settings ExclaSevenSixProcessor::readSettings() const
{
    excla::sevensix::Settings s;
    s.inputDb = pIn->load();
    s.outputDb = pOut->load();
    s.attack = pAttack->load();
    s.release = pRelease->load();
    s.ratio = juce::jlimit (0, 4, juce::roundToInt (pRatio->load()));
    s.bluey = pRevision->load() < 0.5f;
    const int a = juce::roundToInt (pAnalog->load()); // 0 = 50 Hz, 1 = 60 Hz, 2 = Off
    s.analog = a == 0 ? 1 : a == 1 ? 2 : 0;
    s.compOn = pComp->load() > 0.5f;
    s.mix = pMix->load() / 100.0f;
    s.trimDb = pTrim->load();
    s.bypassed = pBypass->load() > 0.5f;
    return s;
}

bool ExclaSevenSixProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void ExclaSevenSixProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumInputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
    setLatencySamples (excla::sevensix::Engine::latencySamples());
}

void ExclaSevenSixProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    for (int c = numIn; c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0 || numIn == 0) return;

    const int ch = juce::jlimit (1, 2, numIn);
    if (ch != preparedChannels) { preparedChannels = ch; engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch); }
    engine.setSettings (readSettings());

    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);

    storeMax (inPeak, engine.takeInputPeak());
    storeMax (outPeak, engine.takeOutputPeak());
    grNow.store ((float) engine.currentGainReduction());
    double ia = 0.0, oa = 0.0;
    engine.takeAverages (ia, oa);
    inAvgSum.store (inAvgSum.load() + ia);
    outAvgSum.store (outAvgSum.load() + oa);
    avgCount.fetch_add (1);
}

//==============================================================================
// Auto Makeup: when Input (or the ratio or revision) changes, Output moves the other way by the estimated change in
// program level, so the output stays about the same. Moving Output never moves Input. Runs on the message thread.
double ExclaSevenSixProcessor::programOutput() const
{
    return Scales::programOutputDb (pIn->load(), juce::roundToInt (pRatio->load()), pRevision->load() < 0.5f);
}

void ExclaSevenSixProcessor::parameterChanged (const juce::String& id, float)
{
    if (id == SevenSixIDs::autoMakeup) resyncAutoMakeup(); // switching it on starts from the current settings
    else triggerAsyncUpdate();
}

void ExclaSevenSixProcessor::resyncAutoMakeup() { makeupRef.store (programOutput()); }

void ExclaSevenSixProcessor::handleAsyncUpdate()
{
    const double now = programOutput();
    const double before = makeupRef.exchange (now);
    if (pAuto->load() < 0.5f || now < -100.0 || before < -100.0) return;
    const double delta = now - before;
    if (std::abs (delta) < 0.01) return;
    auto* o = apvts.getParameter (SevenSixIDs::output);
    const float target = (float) juce::jlimit (Scales::kMinDb + 0.1, 0.0, (double) pOut->load() - delta);
    o->beginChangeGesture();
    o->setValueNotifyingHost (o->convertTo0to1 (target));
    o->endChangeGesture();
}

//==============================================================================
const juce::StringArray& ExclaSevenSixProcessor::presetNames()
{
    static const juce::StringArray n { "Default", "Vocal Presence", "Vocal Aggressive", "Bass Control", "Snare Punch",
                                       "Room Smash (All)", "Parallel Drums (All)", "Peak Limiter", "Bluey Grit" };
    return n;
}

void ExclaSevenSixProcessor::applyPreset (int index)
{
    struct P { float in; float out; float att, rel; int ratio, rev; float mix; };
    // starting points; Default is the CLA-76's (Input -30, Output -18, Attack 3, Release 4, 4:1, Blacky).
    // out = 1 means: level-match typical program automatically
    static const P presets[] = {
        { -30.0f, -18.0f, 3.0f, 4.0f, 0, 1, 100.0f }, // Default
        { -24.0f,   1.0f, 3.0f, 5.0f, 0, 1, 100.0f }, // Vocal Presence
        { -18.0f,   1.0f, 5.0f, 6.0f, 1, 1, 100.0f }, // Vocal Aggressive
        { -24.0f,   1.0f, 2.0f, 4.0f, 0, 1, 100.0f }, // Bass Control
        { -22.0f,   1.0f, 1.0f, 6.0f, 1, 1, 100.0f }, // Snare Punch: slow attack lets the crack through
        { -14.0f,   1.0f, 3.0f, 7.0f, 4, 1, 100.0f }, // Room Smash (All)
        { -14.0f,   1.0f, 4.0f, 7.0f, 4, 1,  40.0f }, // Parallel Drums (All)
        { -20.0f,   1.0f, 7.0f, 5.0f, 3, 1, 100.0f }, // Peak Limiter
        { -16.0f,   1.0f, 7.0f, 7.0f, 2, 0, 100.0f }, // Bluey Grit
    };
    index = juce::jlimit (0, (int) std::size (presets) - 1, index);
    const auto& p = presets[index];
    const float out = p.out > 0.5f ? (float) juce::jlimit (Scales::kMinDb + 0.1, 0.0, -30.0 - Scales::programOutputDb (p.in, p.ratio, p.rev == 0))
                                   : p.out;
    auto set = [this] (const char* id, float v)
    {
        auto* prm = apvts.getParameter (id);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    };
    set (SevenSixIDs::input, p.in);
    set (SevenSixIDs::output, out);
    set (SevenSixIDs::attack, p.att);
    set (SevenSixIDs::release, p.rel);
    set (SevenSixIDs::ratio, (float) p.ratio);
    set (SevenSixIDs::revision, (float) p.rev);
    set (SevenSixIDs::mix, p.mix);
    set (SevenSixIDs::trim, 0.0f);
    set (SevenSixIDs::comp, 1.0f);
    resyncAutoMakeup(); // a preset sets Output itself
    presetIndex = index;
}

//==============================================================================
void ExclaSevenSixProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", presetIndex.load(), nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void ExclaSevenSixProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.hasType (apvts.state.getType())) return;
        presetIndex = juce::jlimit (0, presetNames().size() - 1, (int) tree.getProperty ("preset", 0));
        uiScale = juce::jlimit (0.33f, 1.0f, (float) (double) tree.getProperty ("uiScale", 0.52));
        apvts.replaceState (tree);
        resyncAutoMakeup(); // restored settings are already matched
    }
}

juce::AudioProcessorEditor* ExclaSevenSixProcessor::createEditor() { return new ExclaSevenSixEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaSevenSixProcessor(); }
