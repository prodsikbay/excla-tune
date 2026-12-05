#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaNiceVoxProcessor::ExclaNiceVoxProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_NICEVOX", 0.55f, 0.35f, 1.0f, false, NvIDs::power })
{
    pVoice = raw (NvIDs::voice);
    pAmt[0] = raw (NvIDs::low); pAmt[1] = raw (NvIDs::mid); pAmt[2] = raw (NvIDs::high);
    pOn[0] = raw (NvIDs::lowOn); pOn[1] = raw (NvIDs::midOn); pOn[2] = raw (NvIDs::highOn);
    pSolo = raw (NvIDs::solo); pHighMode = raw (NvIDs::highMode); pMidLo = raw (NvIDs::midLo); pMidHi = raw (NvIDs::midHi);
    pDelta = raw (NvIDs::delta); pDynOn = raw (NvIDs::dynOn); pDyn = raw (NvIDs::dyn); pOut = raw (NvIDs::out);
    pSpeed = raw (NvIDs::speed); pPrecision = raw (NvIDs::precision);
    engine.prepare (48000.0, 2);
    setLatencySamples (engine.latency());
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaNiceVoxProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto choice = [&layout] (const char* id, const char* name, StringArray items, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto toggle = [&layout] (const char* id, const char* name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto num = [&layout] (const char* id, const char* name, NormalisableRange<float> r, float def, AudioParameterFloatAttributes a)
    { layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, a)); };

    choice (NvIDs::voice, "Voice", { "Male", "Female" }, 0);
    num (NvIDs::low, "Low", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 45.0f, fmt::numAttr (0));
    num (NvIDs::mid, "Mid", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 35.0f, fmt::numAttr (0));
    num (NvIDs::high, "High", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, fmt::numAttr (0));
    toggle (NvIDs::lowOn, "Low On", true); toggle (NvIDs::midOn, "Mid On", true); toggle (NvIDs::highOn, "High On", true);
    choice (NvIDs::solo, "Solo", { "None", "Low", "Mid", "High" }, 0);
    choice (NvIDs::highMode, "High Mode", { "Sibilance", "High" }, 0);
    num (NvIDs::midLo, "Mid Range Low", fmt::logRange (300.0f, 4000.0f, 1.0f), 300.0f, fmt::hzAttr());
    num (NvIDs::midHi, "Mid Range High", fmt::logRange (300.0f, 4000.0f, 1.0f), 4000.0f, fmt::hzAttr());
    toggle (NvIDs::delta, "Delta", false);
    toggle (NvIDs::dynOn, "Dyn On", true);
    num (NvIDs::dyn, "Dyn", NormalisableRange<float> (0.0f, 10.0f, 0.1f), 0.0f, fmt::numAttr (1));
    num (NvIDs::out, "Out", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, fmt::dbAttr());
    choice (NvIDs::speed, "Speed", { "Fast", "Medium", "Slow" }, 1);
    choice (NvIDs::precision, "Precision", { "Sharp", "Medium", "Smooth" }, 1);
    toggle (NvIDs::power, "Bypass", false);
    return layout;
}

nicevox::Settings ExclaNiceVoxProcessor::readSettings() const
{
    nicevox::Settings s;
    auto idx = [] (const std::atomic<float>* p) { return juce::roundToInt (p->load()); };
    s.voice = idx (pVoice);
    for (int b = 0; b < 3; ++b) { s.amount[b] = pAmt[b]->load(); s.on[b] = pOn[b]->load() > 0.5f; }
    s.solo = idx (pSolo) - 1; s.highMode = idx (pHighMode); s.midLo = pMidLo->load(); s.midHi = pMidHi->load();
    s.delta = pDelta->load() > 0.5f; s.dynOn = pDynOn->load() > 0.5f; s.dyn = pDyn->load(); s.outDb = pOut->load();
    s.speed = idx (pSpeed); s.precision = idx (pPrecision); s.bypassed = isBypassed();
    return s;
}

void ExclaNiceVoxProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
    setLatencySamples (engine.latency());
}

void ExclaNiceVoxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
    engine.setSettings (readSettings());
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    storeMax (outPeak, engine.outputPeak());
}

//==============================================================================
const juce::StringArray& ExclaNiceVoxProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Gentle Polish", "Rap Vocal", "Female Pop", "Harsh Singer", "Boomy Mic",
                                       "Sibilant Fix", "Podcast Voice", "Airy Female", "Level & Smooth" };
    return n;
}

void ExclaNiceVoxProcessor::presetValues (int index)
{
    using namespace NvIDs;
    auto amts = [this] (float l, float m, float h) { setParam (low, l); setParam (mid, m); setParam (high, h); };
    switch (index)
    {
        case 1: amts (30.0f, 25.0f, 30.0f); break;
        case 2: amts (55.0f, 45.0f, 55.0f); setParam (dyn, 4.0f); setParam (speed, 0.0f); break;
        case 3: setParam (voice, 1.0f); amts (40.0f, 40.0f, 50.0f); break;
        case 4: amts (40.0f, 75.0f, 55.0f); setParam (precision, 0.0f); break;
        case 5: amts (85.0f, 30.0f, 40.0f); break;
        case 6: amts (40.0f, 30.0f, 85.0f); setParam (speed, 0.0f); break;
        case 7: amts (60.0f, 45.0f, 50.0f); setParam (dyn, 6.0f); setParam (highMode, 1.0f); break;
        case 8: setParam (voice, 1.0f); amts (35.0f, 30.0f, 35.0f); setParam (highMode, 1.0f); setParam (precision, 2.0f); break;
        case 9: amts (45.0f, 40.0f, 50.0f); setParam (dyn, 5.0f); setParam (speed, 2.0f); break;
        default: break;   // Default: the parameter defaults
    }
}

juce::AudioProcessorEditor* ExclaNiceVoxProcessor::createEditor() { return new ExclaNiceVoxEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaNiceVoxProcessor(); }
