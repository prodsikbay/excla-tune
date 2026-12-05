#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaFlangerProcessor::ExclaFlangerProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_FLANGER", 0.5f, 0.3f, 1.0f, true, FlIDs::power })
{
    pMix = raw (FlIDs::mix); pMixInv = raw (FlIDs::mixInv); pFb = raw (FlIDs::feedback); pFbInv = raw (FlIDs::fbInv);
    pFilterOn = raw (FlIDs::filterOn); pFType = raw (FlIDs::fType); pFFreq = raw (FlIDs::fFreq); pDelay = raw (FlIDs::delay);
    pTape = raw (FlIDs::tape); pRate = raw (FlIDs::rate); pSync = raw (FlIDs::sync); pDiv = raw (FlIDs::division);
    pDepth = raw (FlIDs::depth); pWave = raw (FlIDs::wave); pStop = raw (FlIDs::stop); pStereo = raw (FlIDs::stereo); pGain = raw (FlIDs::gain);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaFlangerProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto choice = [&layout] (const char* id, const char* name, StringArray items, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto toggle = [&layout] (const char* id, const char* name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto num = [&layout] (const char* id, const char* name, NormalisableRange<float> r, float def, AudioParameterFloatAttributes a)
    { layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, a)); };

    num (FlIDs::mix, "Mix", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, fmt::numAttr (0));
    toggle (FlIDs::mixInv, "Mix Phase", false);
    num (FlIDs::feedback, "Feedback", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, fmt::numAttr (0));
    toggle (FlIDs::fbInv, "Feedback Phase", false);
    toggle (FlIDs::filterOn, "Filter", false);
    choice (FlIDs::fType, "Filter Type", { "Low Pass", "High Pass" }, 1);
    num (FlIDs::fFreq, "Filter Freq", fmt::logRange (20.0f, 20000.0f, 1.0f), 1000.0f, fmt::hzAttr());
    num (FlIDs::delay, "Delay", fmt::logRange (0.1f, 20.0f, 0.01f), 2.2f, fmt::msAttr());
    toggle (FlIDs::tape, "Tape", true);
    num (FlIDs::rate, "Rate", fmt::logRange (0.01f, 10.0f, 0.001f), 0.2f, fmt::hzAttr()
         .withStringFromValueFunction ([] (float v, int) { return String (v, v < 1.0f ? 2 : 1) + " Hz"; }));
    toggle (FlIDs::sync, "Sync", false);
    StringArray divs; for (const auto& d : flanger::kDivisions) divs.add (d.name);
    choice (FlIDs::division, "Sync Rate", divs, flanger::kDefaultDivision);
    num (FlIDs::depth, "Depth", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, fmt::numAttr (0));
    toggle (FlIDs::link, "Link", false);
    choice (FlIDs::wave, "Waveform", { "Sine", "Triangle" }, 0);
    toggle (FlIDs::stop, "Stop", false);
    num (FlIDs::stereo, "Stereo", NormalisableRange<float> (0.0f, 180.0f, 1.0f), 0.0f, fmt::numAttr (0));
    num (FlIDs::gain, "Gain", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, fmt::dbAttr());
    toggle (FlIDs::power, "Bypass", false);
    return layout;
}

void ExclaFlangerProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.prepare (sampleRate, preparedChannels);
}

void ExclaFlangerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
    flanger::Settings s;
    s.mix = pMix->load(); s.mixInvert = pMixInv->load() > 0.5f; s.feedback = pFb->load(); s.fbInvert = pFbInv->load() > 0.5f;
    s.filterOn = pFilterOn->load() > 0.5f; s.filterType = juce::roundToInt (pFType->load()); s.filterHz = pFFreq->load();
    s.delayMs = pDelay->load(); s.tape = pTape->load() > 0.5f; s.depth = pDepth->load(); s.wave = juce::roundToInt (pWave->load());
    s.stop = pStop->load() > 0.5f; s.stereoDeg = pStereo->load(); s.gainDb = pGain->load(); s.bypassed = isBypassed();
    s.rateHz = pRate->load();
    // synced: the sweep period is a note value at the host tempo, locked to the host's position while it plays
    double bpm = 0.0, ppq = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }
    if (bpm > 1.0) hostBpm = bpm;
    if (pSync->load() > 0.5f)
    {
        const double beats = flanger::kDivisions[juce::jlimit (0, flanger::kNumDivisions - 1, juce::roundToInt (pDiv->load()))].beats;
        const double tempo = bpm > 1.0 ? bpm : 120.0;
        s.rateHz = (float) (tempo / 60.0 / beats);
        if (playing && bpm > 1.0) s.phaseAt = ppq / beats - std::floor (ppq / beats);
    }
    engine.setSettings (s);
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    for (int c = 0; c < 2; ++c) storeMax (outPeak[(size_t) c], engine.outputPeak (c));
}

//==============================================================================
const juce::StringArray& ExclaFlangerProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Jet Through-Zero", "Vocal Shimmer", "Classic Tape Flange", "Wide Stereo Sweep", "Metallic Resonance",
                                       "Slow Bar Sweep", "Chorus Flange", "Static Comb", "Thin Jet (High Pass)" };
    return n;
}

void ExclaFlangerProcessor::presetValues (int index)
{
    using namespace FlIDs;
    switch (index)
    {
        case 1: setParam (mixInv, 1.0f); setParam (feedback, 70.0f); setParam (rate, 0.12f); setParam (delay, 3.0f); break;
        case 2: setParam (mix, 25.0f); setParam (feedback, 20.0f); setParam (depth, 45.0f); setParam (rate, 0.15f); setParam (tape, 0.0f); setParam (stereo, 90.0f); break;
        case 3: setParam (mixInv, 1.0f); setParam (feedback, 0.0f); setParam (rate, 0.08f); setParam (delay, 4.0f); break;
        case 4: setParam (stereo, 180.0f); setParam (rate, 0.3f); setParam (feedback, 40.0f); setParam (tape, 0.0f); break;
        case 5: setParam (feedback, 90.0f); setParam (fbInv, 1.0f); setParam (delay, 5.0f); setParam (depth, 30.0f); setParam (rate, 0.1f); setParam (tape, 0.0f); break;
        case 6: setParam (FlIDs::sync, 1.0f); setParam (division, 9.0f); setParam (feedback, 60.0f); break;
        case 7: setParam (delay, 12.0f); setParam (depth, 30.0f); setParam (rate, 0.8f); setParam (feedback, 0.0f); setParam (mix, 40.0f); setParam (tape, 0.0f);
                setParam (stereo, 120.0f); break;
        case 8: setParam (stop, 1.0f); setParam (feedback, 80.0f); setParam (delay, 3.0f); setParam (depth, 0.0f); setParam (tape, 0.0f); break;
        case 9: setParam (filterOn, 1.0f); setParam (fType, 1.0f); setParam (fFreq, 1000.0f); setParam (feedback, 65.0f); setParam (mix, 60.0f); break;
        default: break; // Default: the parameter defaults
    }
}

juce::AudioProcessorEditor* ExclaFlangerProcessor::createEditor() { return new ExclaFlangerEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaFlangerProcessor(); }
