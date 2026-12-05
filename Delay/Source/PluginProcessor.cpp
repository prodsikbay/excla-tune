#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaDelayProcessor::ExclaDelayProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_DELAY", 0.55f, 0.35f, 1.0f, true, DlIDs::power })
{
    pNote = raw (DlIDs::note);   pMs = raw (DlIDs::ms);           pSync = raw (DlIDs::sync);   pBpm = raw (DlIDs::bpm);
    pMode = raw (DlIDs::mode);   pFeedback = raw (DlIDs::feedback); pHp = raw (DlIDs::hp);     pLp = raw (DlIDs::lp);
    pDepth = raw (DlIDs::depth); pRate = raw (DlIDs::rate);       pMix = raw (DlIDs::mix);     pOut = raw (DlIDs::out);
    pAnalog = raw (DlIDs::analog); pLofi = raw (DlIDs::lofi);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaDelayProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto choice = [&layout] (const char* id, const char* name, StringArray items, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto toggle = [&layout] (const char* id, const char* name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto num = [&layout] (const char* id, const char* name, NormalisableRange<float> r, float def, AudioParameterFloatAttributes a)
    { layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, a)); };

    StringArray notes;
    for (const auto& n : delay::kNotes) notes.add (n.name);
    choice (DlIDs::note, "Note", notes, delay::kDefaultNote);
    num (DlIDs::ms, "Time", fmt::logRange (1.0f, 4000.0f, 0.1f), 250.0f, fmt::msAttr());
    choice (DlIDs::sync, "Sync", { "BPM", "Host", "MS" }, 1);
    num (DlIDs::bpm, "BPM", NormalisableRange<float> (40.0f, 300.0f, 0.1f), 120.0f, fmt::numAttr (1));
    choice (DlIDs::mode, "Mode", { "L", "Ping Pong", "Dual", "R" }, 2);
    num (DlIDs::feedback, "Feedback", NormalisableRange<float> (0.0f, 200.0f, 0.1f), 80.0f, fmt::pctAttr());
    num (DlIDs::hp, "Hipass", fmt::logRange (20.0f, 20000.0f, 1.0f), 60.0f, fmt::hzAttr());
    num (DlIDs::lp, "Lopass", fmt::logRange (20.0f, 20000.0f, 1.0f), 12000.0f, fmt::hzAttr());
    toggle (DlIDs::link, "Filter Link", false);
    num (DlIDs::depth, "Mod Depth", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, fmt::numAttr (0));
    num (DlIDs::rate, "Mod Rate", fmt::logRange (0.1f, 6000.0f, 0.01f), 1.0f, fmt::hzAttr()
         .withStringFromValueFunction ([] (float v, int) { return v < 10.0f ? String (v, 2) + " Hz" : fmt::hz (v); }));
    num (DlIDs::mix, "Dry/Wet", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, fmt::pctAttr());
    num (DlIDs::out, "Output", NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, fmt::dbAttr());
    choice (DlIDs::analog, "Analog", { "Off", "1", "2", "3", "4" }, 1);
    toggle (DlIDs::lofi, "LoFi", false);
    toggle (DlIDs::power, "Bypass", false);
    return layout;
}

double ExclaDelayProcessor::tempo() const
{
    const int sync = juce::roundToInt (pSync->load());
    const double host = hostBpm.load();
    return sync == 1 && host > 0.0 ? host : (double) pBpm->load();
}

double ExclaDelayProcessor::delayMsFor (double bpmValue) const
{
    if (juce::roundToInt (pSync->load()) == 2) return juce::jlimit (1.0, 4000.0, (double) pMs->load());
    return delay::noteMs (juce::roundToInt (pNote->load()), bpmValue);
}

delay::Settings ExclaDelayProcessor::readSettings() const
{
    delay::Settings s;
    s.delayMs = (float) delayMsFor (tempo());
    s.mode = juce::roundToInt (pMode->load()); s.feedback = pFeedback->load();
    s.hpHz = pHp->load(); s.lpHz = pLp->load(); s.depth = pDepth->load(); s.rateHz = pRate->load();
    s.mix = pMix->load(); s.outDb = pOut->load(); s.analog = juce::roundToInt (pAnalog->load()); s.lofi = pLofi->load() > 0.5f;
    s.bypassed = isBypassed();
    return s;
}

double ExclaDelayProcessor::getTailLengthSeconds() const
{
    const float g = delay::loopGain (pFeedback->load());
    const double d = delayMsFor (tempo()) * 0.001;
    if (g >= 0.995f) return 60.0;
    const double repeats = g > 0.001f ? std::log (0.001) / std::log ((double) g) : 0.0;   // to -60 dB
    return juce::jlimit (0.5, 60.0, d * (repeats + 1.0) + 0.1);
}

void ExclaDelayProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
}

void ExclaDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = prepareBuffer (buffer);
    if (n == 0) return;
    if (ch != preparedChannels)
    {
        preparedChannels = ch;
        engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch);
    }
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                if (*b > 1.0) hostBpm = *b;
    engine.setSettings (readSettings());
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    for (int c = 0; c < 2; ++c) storeMax (outPeak[(size_t) c], engine.outputPeak (c));
}

//==============================================================================
const juce::StringArray& ExclaDelayProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Vocal Slap", "Quarter Throw", "Dotted Eighth", "Ping Pong Eighths", "Dub Echo",
                                       "LoFi Phone", "Chorus Slap", "Haas Widener", "Tape Space" };
    return n;
}

void ExclaDelayProcessor::presetValues (int index)
{
    using namespace DlIDs;
    auto noteIndex = [] (const char* name)
    {
        for (int i = 0; i < delay::kNumNotes; ++i) if (juce::String (delay::kNotes[i].name) == name) return (float) i;
        return (float) delay::kDefaultNote;
    };
    switch (index)
    {
        case 1: setParam (DlIDs::sync, 2.0f); setParam (ms, 110.0f); setParam (feedback, 15.0f); setParam (mix, 22.0f); setParam (hp, 180.0f); setParam (lp, 6500.0f); setParam (analog, 2.0f); break;
        case 2: setParam (note, noteIndex ("1/4")); setParam (feedback, 60.0f); setParam (mix, 25.0f); setParam (hp, 200.0f); setParam (lp, 5000.0f); break;
        case 3: setParam (note, noteIndex ("1/8D")); setParam (feedback, 95.0f); setParam (mix, 28.0f); setParam (hp, 150.0f); setParam (lp, 7000.0f); break;
        case 4: setParam (note, noteIndex ("1/8")); setParam (mode, 1.0f); setParam (feedback, 100.0f); setParam (mix, 30.0f); setParam (hp, 150.0f); setParam (lp, 8000.0f); break;
        case 5: setParam (note, noteIndex ("1/4D")); setParam (feedback, 150.0f); setParam (analog, 3.0f); setParam (hp, 220.0f); setParam (lp, 2600.0f); setParam (mix, 35.0f);
                setParam (depth, 12.0f); setParam (rate, 0.4f); break;
        case 6: setParam (note, noteIndex ("1/8")); setParam (lofi, 1.0f); setParam (feedback, 85.0f); setParam (mix, 30.0f); setParam (analog, 2.0f); break;
        case 7: setParam (DlIDs::sync, 2.0f); setParam (ms, 28.0f); setParam (feedback, 20.0f); setParam (depth, 45.0f); setParam (rate, 0.8f); setParam (mix, 40.0f); setParam (analog, 0.0f); break;
        case 8: setParam (DlIDs::sync, 2.0f); setParam (ms, 16.0f); setParam (mode, 3.0f); setParam (feedback, 0.0f); setParam (mix, 50.0f); setParam (analog, 0.0f); setParam (hp, 120.0f); break;
        case 9: setParam (note, noteIndex ("1/4")); setParam (analog, 4.0f); setParam (depth, 18.0f); setParam (rate, 0.6f); setParam (feedback, 110.0f); setParam (lp, 4200.0f);
                setParam (hp, 120.0f); setParam (mix, 30.0f); break;
        default: break; // Default: the parameter defaults (1/8 at the host tempo, dual, 30 % wet)
    }
}

juce::AudioProcessorEditor* ExclaDelayProcessor::createEditor() { return new ExclaDelayEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaDelayProcessor(); }
