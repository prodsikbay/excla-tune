#include "PluginProcessor.h"
#include "PluginEditor.h"

using excla::twoa::Scales;

namespace
{
    juce::String gainText (float knob, int)
    {
        const double db = Scales::gainDb (knob);
        if (db <= -120.0) return "-inf dB";
        return (db > 0.04 ? "+" : "") + juce::String (db, 1) + " dB";
    }
}

ExclaTwoAProcessor::ExclaTwoAProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EXCLA_2A", createLayout())
{
    pGain   = apvts.getRawParameterValue (TwoAIDs::gain);
    pPr     = apvts.getRawParameterValue (TwoAIDs::peakReduction);
    pMode   = apvts.getRawParameterValue (TwoAIDs::mode);
    pAuto   = apvts.getRawParameterValue (TwoAIDs::autoMakeup);
    pHiFreq = apvts.getRawParameterValue (TwoAIDs::hiFreq);
    pAnalog = apvts.getRawParameterValue (TwoAIDs::analog);
    pMix    = apvts.getRawParameterValue (TwoAIDs::mix);
    pTrim   = apvts.getRawParameterValue (TwoAIDs::trim);
    pBypass = apvts.getRawParameterValue (TwoAIDs::bypass);
    bypassParam = apvts.getParameter (TwoAIDs::bypass);
    for (auto* id : { TwoAIDs::peakReduction, TwoAIDs::mode, TwoAIDs::autoMakeup })
        apvts.addParameterListener (id, this);
    resyncAutoMakeup();
}

ExclaTwoAProcessor::~ExclaTwoAProcessor()
{
    for (auto* id : { TwoAIDs::peakReduction, TwoAIDs::mode, TwoAIDs::autoMakeup })
        apvts.removeParameterListener (id, this);
    cancelPendingUpdate();
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaTwoAProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    // the Gain readout and automation show the make-up gain in dB; typed values are dB too
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { TwoAIDs::gain, 1 }, "Gain",
        NormalisableRange<float> (0.0f, 100.0f, 0.01f), 40.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (gainText)
            .withValueFromStringFunction ([] (const String& t)
            {
                const auto s = t.trim().toLowerCase();
                if (s.contains ("inf")) return 0.0f;
                return (float) Scales::gainKnobForDb (s.retainCharacters ("0123456789.-+").getDoubleValue());
            })));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { TwoAIDs::peakReduction, 1 }, "Peak Reduction",
        NormalisableRange<float> (0.0f, 100.0f, 0.01f), 46.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { TwoAIDs::mode, 1 }, "Mode", StringArray { "Compress", "Limit" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { TwoAIDs::autoMakeup, 1 }, "Auto Makeup", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { TwoAIDs::meter, 1 }, "Meter", StringArray { "GR", "Input", "Output" }, 0));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { TwoAIDs::hiFreq, 1 }, "HiFreq",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v >= 99.95f ? String ("Flat") : String (v, 1); })
            .withValueFromStringFunction ([] (const String& t) { return t.trim().equalsIgnoreCase ("flat") ? 100.0f : t.getFloatValue(); })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { TwoAIDs::analog, 1 }, "Analog", StringArray { "50 Hz", "60 Hz", "Off" }, 1));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { TwoAIDs::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " %"; })));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { TwoAIDs::trim, 1 }, "Trim",
        NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return (v > 0.04f ? "+" : "") + String (v, 1) + " dB"; })));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { TwoAIDs::bypass, 1 }, "Bypass", false));
    return layout;
}

excla::twoa::Settings ExclaTwoAProcessor::readSettings() const
{
    excla::twoa::Settings s;
    s.gain = pGain->load();
    s.peakReduction = pPr->load();
    s.limit = pMode->load() > 0.5f;
    s.hiFreq = pHiFreq->load();
    const int a = juce::roundToInt (pAnalog->load()); // 0 = 50 Hz, 1 = 60 Hz, 2 = Off
    s.analog = a == 0 ? 1 : a == 1 ? 2 : 0;
    s.mix = pMix->load() / 100.0f;
    s.trimDb = pTrim->load();
    s.bypassed = pBypass->load() > 0.5f;
    return s;
}

bool ExclaTwoAProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void ExclaTwoAProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumInputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
    setLatencySamples (excla::twoa::Engine::latencySamples());
}

void ExclaTwoAProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
// Auto Makeup: when Peak Reduction (or Compress/Limit) moves, Gain moves by the change in the estimated loudness lost,
// so the output stays about the same. Moving Gain never moves Peak Reduction. Runs on the message thread.
void ExclaTwoAProcessor::parameterChanged (const juce::String& id, float)
{
    if (id == TwoAIDs::autoMakeup) resyncAutoMakeup(); // switching it on starts from the current settings
    else triggerAsyncUpdate();
}

void ExclaTwoAProcessor::resyncAutoMakeup()
{
    makeupRef.store (Scales::makeupEstimateDb (pPr->load(), pMode->load() > 0.5f));
}

void ExclaTwoAProcessor::handleAsyncUpdate()
{
    const double est = Scales::makeupEstimateDb (pPr->load(), pMode->load() > 0.5f);
    const double delta = est - makeupRef.exchange (est);
    if (pAuto->load() < 0.5f || std::abs (delta) < 0.005) return;
    auto* g = apvts.getParameter (TwoAIDs::gain);
    const double knob = Scales::gainKnobForDb (Scales::gainDb (pGain->load()) + delta);
    g->beginChangeGesture();
    g->setValueNotifyingHost (g->convertTo0to1 ((float) knob));
    g->endChangeGesture();
}

//==============================================================================
const juce::StringArray& ExclaTwoAProcessor::presetNames()
{
    static const juce::StringArray n { "Default", "Vocal Leveler", "Smooth Vocal", "Bass Leveler", "Acoustic Guitar",
                                       "Drum Bus Glue", "Parallel Vocal", "Peak Limiter", "De-Ess Assist" };
    return n;
}

void ExclaTwoAProcessor::applyPreset (int index)
{
    struct P { float gain, pr; int mode; float hf; float mix; };
    // starting points; Default is the CLA-2A's initial setting (Gain 40, Peak Reduction 46, HiFreq 50, 60 Hz)
    static const P presets[] = {
        { 40.0f, 46.0f, 0,  50.0f, 100.0f }, // Default
        { 42.0f, 48.0f, 0, 100.0f, 100.0f }, // Vocal Leveler: 3-6 dB on a typical vocal
        { 41.0f, 42.0f, 0, 100.0f, 100.0f }, // Smooth Vocal: gentle
        { 45.0f, 52.0f, 0, 100.0f, 100.0f }, // Bass Leveler
        { 40.0f, 44.0f, 0,  80.0f, 100.0f }, // Acoustic Guitar
        { 38.0f, 40.0f, 0, 100.0f, 100.0f }, // Drum Bus Glue
        { 55.0f, 68.0f, 0, 100.0f,  40.0f }, // Parallel Vocal: squashed, blended under the dry
        { 40.0f, 50.0f, 1, 100.0f, 100.0f }, // Peak Limiter
        { 38.0f, 42.0f, 0,  10.0f, 100.0f }, // De-Ess Assist: the sidechain hears mostly the highs
    };
    index = juce::jlimit (0, (int) std::size (presets) - 1, index);
    const auto& p = presets[index];
    auto set = [this] (const char* id, float v)
    {
        auto* prm = apvts.getParameter (id);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    };
    set (TwoAIDs::gain, p.gain);
    set (TwoAIDs::peakReduction, p.pr);
    set (TwoAIDs::mode, (float) p.mode);
    set (TwoAIDs::hiFreq, p.hf);
    set (TwoAIDs::mix, p.mix);
    set (TwoAIDs::trim, 0.0f);
    resyncAutoMakeup(); // a preset sets Gain itself
    presetIndex = index;
}

//==============================================================================
void ExclaTwoAProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", presetIndex.load(), nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void ExclaTwoAProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.hasType (apvts.state.getType())) return;
        presetIndex = juce::jlimit (0, presetNames().size() - 1, (int) tree.getProperty ("preset", 0));
        uiScale = juce::jlimit (0.35f, 1.0f, (float) (double) tree.getProperty ("uiScale", 0.55));
        apvts.replaceState (tree);
        resyncAutoMakeup(); // restored settings are already matched
    }
}

juce::AudioProcessorEditor* ExclaTwoAProcessor::createEditor() { return new ExclaTwoAEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaTwoAProcessor(); }
