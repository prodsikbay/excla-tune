#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

namespace
{
    juce::String toText (const std::vector<float>& v)
    {
        juce::StringArray a;
        for (float x : v) a.add (juce::String (x, 6));
        return a.joinIntoString (",");
    }
    std::vector<float> fromText (const juce::String& t)
    {
        std::vector<float> v;
        if (t.isEmpty()) return v;
        for (const auto& s : juce::StringArray::fromTokens (t, ",", "")) v.push_back (juce::jlimit (0.0f, 1.0f, s.getFloatValue()));
        return v;
    }
    juce::String seconds (float v, int)
    {
        if (v <= 0.0f) return "0 s";
        if (v < 1.0f) return juce::String (v * 1000.0f, v < 0.01f ? 2 : (v < 0.1f ? 1 : 0)) + " ms";
        return juce::String (v, 2) + " s";
    }
    float secondsIn (const juce::String& t)
    {
        const auto s = t.trim().toLowerCase();
        const float v = s.retainCharacters ("0123456789.").getFloatValue();
        return s.endsWith ("ms") ? v * 0.001f : (s.endsWith ("s") ? v : v * 0.001f);
    }
    juce::NormalisableRange<float> timeRange()
    {
        return fmt::pieceRange ({ { 0.0f, 0.0f }, { 0.1f, 0.001f }, { 0.4f, 0.05f }, { 0.7f, 1.0f }, { 1.0f, 10.0f } }, true, 0.0001f);
    }
}

ExclaLimiterProcessor::ExclaLimiterProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_LIMITER", 0.6f, 0.4f, 1.0f, false, LimIDs::power })
{
    pGain = raw (LimIDs::gain); pOut = raw (LimIDs::out); pStyle = raw (LimIDs::style); pLook = raw (LimIDs::lookahead);
    pAtt = raw (LimIDs::attack); pRel = raw (LimIDs::release); pLinkT = raw (LimIDs::linkT); pLinkR = raw (LimIDs::linkR);
    pTP = raw (LimIDs::truePeak); pOS = raw (LimIDs::os); pDither = raw (LimIDs::dither); pDC = raw (LimIDs::dc);
    pUnity = raw (LimIDs::unity); pAudition = raw (LimIDs::audition);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID() != LimIDs::power) tracked.push_back (rp);
    engine.setSettings (readSettings());
    engine.prepare (48000.0, 2, 512);
    setLatencySamples (engine.latency());
    resetHistory();
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaLimiterProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const auto timeAttr = AudioParameterFloatAttributes().withLabel ("s").withStringFromValueFunction (seconds).withValueFromStringFunction (secondsIn);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { LimIDs::gain, 1 }, "Gain", NormalisableRange<float> (0.0f, 30.0f, 0.01f), 0.0f, fmt::dbAttr()));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { LimIDs::out, 1 }, "Output Level", NormalisableRange<float> (-30.0f, 0.0f, 0.01f), 0.0f, fmt::dbAttr()));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { LimIDs::style, 1 }, "Style",
        StringArray { "Transparent", "Punchy", "Dynamic", "Allround", "Aggressive", "Modern", "Bus", "Safe" }, limiter::Modern));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { LimIDs::lookahead, 1 }, "Lookahead", NormalisableRange<float> (0.0f, 5.0f, 0.01f), 2.0f,
        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (fmt::ms).withValueFromStringFunction (fmt::msIn)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { LimIDs::attack, 1 }, "Attack", timeRange(), 0.05f, timeAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { LimIDs::release, 1 }, "Release", timeRange(), 0.5f, timeAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { LimIDs::linkT, 1 }, "Link Transients", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 75.0f, fmt::pctAttr()));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { LimIDs::linkR, 1 }, "Link Release", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, fmt::pctAttr()));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { LimIDs::truePeak, 1 }, "True Peak Limiting", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { LimIDs::os, 1 }, "Oversampling", StringArray { "Off", "2x", "4x", "8x" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { LimIDs::dither, 1 }, "Dither", StringArray { "Off", "16 bit", "16 bit NS", "20 bit", "24 bit" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { LimIDs::dc, 1 }, "DC Offset Filter", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { LimIDs::unity, 1 }, "Unity Gain", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { LimIDs::audition, 1 }, "Audition Limiting", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { LimIDs::power, 1 }, "Bypass", false));
    return layout;
}

limiter::Settings ExclaLimiterProcessor::readSettings() const
{
    limiter::Settings s;
    s.gainDb = pGain->load(); s.ceilingDb = pOut->load();
    s.style = juce::jlimit (0, limiter::kNumStyles - 1, juce::roundToInt (pStyle->load()));
    s.lookaheadMs = pLook->load(); s.attackS = pAtt->load(); s.releaseS = pRel->load();
    s.linkTransients = pLinkT->load() * 0.01f; s.linkRelease = pLinkR->load() * 0.01f;
    s.truePeak = pTP->load() > 0.5f;
    s.oversampling = juce::jlimit (0, 3, juce::roundToInt (pOS->load()));
    s.dither = juce::jlimit (0, limiter::kNumDither - 1, juce::roundToInt (pDither->load()));
    s.dcFilter = pDC->load() > 0.5f; s.unityGain = pUnity->load() > 0.5f; s.audition = pAudition->load() > 0.5f;
    s.bypassed = isBypassed();
    return s;
}

bool ExclaLimiterProcessor::truePeakForcesOversampling() const noexcept { return pTP->load() > 0.5f && pOS->load() < 0.5f; }

void ExclaLimiterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedChannels = juce::jlimit (1, 2, getMainBusNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels, juce::jmax (1, samplesPerBlock));
    reportedLatency = engine.latency();
    setLatencySamples (reportedLatency);
}

void ExclaLimiterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = prepareBuffer (buffer);
    if (n == 0) return;
    if (ch != preparedChannels)
    {
        preparedChannels = ch;
        engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch, juce::jmax (n, getBlockSize()));
    }
    engine.setSettings (readSettings());
    if (engine.latency() != reportedLatency) { reportedLatency = engine.latency(); setLatencySamples (reportedLatency); }
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    for (int i = 0; i < engine.framesReady(); ++i) frames.push (engine.frameAt (i));
}

//==============================================================================
std::vector<float> ExclaLimiterProcessor::capture() const
{
    std::vector<float> v;
    v.reserve (tracked.size());
    for (auto* p : tracked) v.push_back (p->getValue());
    return v;
}

void ExclaLimiterProcessor::restore (const std::vector<float>& v)
{
    if (v.size() != tracked.size()) return;
    for (size_t i = 0; i < v.size(); ++i)
        if (std::abs (tracked[i]->getValue() - v[i]) > 1.0e-7f)
        {
            tracked[i]->beginChangeGesture();
            tracked[i]->setValueNotifyingHost (v[i]);
            tracked[i]->endChangeGesture();
        }
}

void ExclaLimiterProcessor::switchAB()
{
    slots[(size_t) ab] = capture();
    ab ^= 1;
    if (slots[(size_t) ab].size() == tracked.size()) restore (slots[(size_t) ab]);
    else slots[(size_t) ab] = slots[(size_t) (ab ^ 1)];
}

void ExclaLimiterProcessor::copyAB() { slots[(size_t) (ab ^ 1)] = capture(); }

void ExclaLimiterProcessor::resetHistory()
{
    undoStack.clear(); redoStack.clear();
    stable = capture(); lastSeen = stable; quiet = 0;
}

void ExclaLimiterProcessor::historyTick()
{
    const auto now = capture();
    if (now == stable) { lastSeen = now; quiet = 0; return; }
    if (now != lastSeen) { lastSeen = now; quiet = 0; return; }   // still moving
    if (++quiet < 9) return;                                     // settled for about 0.3 s: one step
    undoStack.push_back (stable);
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    redoStack.clear();
    stable = now; quiet = 0;
}

void ExclaLimiterProcessor::undo()
{
    const auto now = capture();
    if (now != stable) { undoStack.push_back (stable); redoStack.clear(); stable = now; }
    if (undoStack.empty()) return;
    redoStack.push_back (stable);
    stable = undoStack.back(); undoStack.pop_back();
    restore (stable);
    lastSeen = stable; quiet = 0;
}

void ExclaLimiterProcessor::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back (capture());
    stable = redoStack.back(); redoStack.pop_back();
    restore (stable);
    lastSeen = stable; quiet = 0;
}

void ExclaLimiterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    ProcessorBase::setStateInformation (data, sizeInBytes);
    resetHistory();
}

void ExclaLimiterProcessor::saveExtraState (juce::ValueTree& t)
{
    t.setProperty ("meterTP", meterTruePeak, nullptr);
    t.setProperty ("waveform", showWaveform, nullptr);
    t.setProperty ("range", range, nullptr);
    t.setProperty ("loudMode", loudMode, nullptr);
    t.setProperty ("ab", ab, nullptr);
    t.setProperty ("slotA", toText (slots[0]), nullptr);
    t.setProperty ("slotB", toText (slots[1]), nullptr);
}

void ExclaLimiterProcessor::loadExtraState (const juce::ValueTree& t)
{
    meterTruePeak = (bool) t.getProperty ("meterTP", true);
    showWaveform = (bool) t.getProperty ("waveform", true);
    range = juce::jlimit (0, 2, (int) t.getProperty ("range", 1));
    loudMode = juce::jlimit (0, 2, (int) t.getProperty ("loudMode", 2));
    ab = juce::jlimit (0, 1, (int) t.getProperty ("ab", 0));
    slots[0] = fromText (t.getProperty ("slotA", "").toString());
    slots[1] = fromText (t.getProperty ("slotB", "").toString());
    for (auto& s : slots) if (s.size() != tracked.size()) s.clear();
}

//==============================================================================
const juce::StringArray& ExclaLimiterProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Streaming -14", "Loud Master", "Transparent", "Punchy Beat", "Vocal Catch",
                                       "Bus Glue", "Club Loud", "Safe Broadcast", "Clean 2x" };
    return n;
}

void ExclaLimiterProcessor::presetValues (int index)
{
    using namespace LimIDs;
    switch (index)
    {
        case 1: setParam (gain, 4.0f); setParam (out, -1.0f); setParam (style, (float) limiter::Transparent); setParam (release, 1.0f); break;
        case 2: setParam (gain, 8.0f); setParam (out, -0.3f); setParam (style, (float) limiter::Modern); setParam (os, 2.0f); break;
        case 3: setParam (gain, 3.0f); setParam (out, -1.0f); setParam (style, (float) limiter::Transparent); setParam (lookahead, 5.0f); setParam (release, 1.5f); break;
        case 4: setParam (gain, 6.0f); setParam (out, -0.5f); setParam (style, (float) limiter::Punchy); setParam (lookahead, 1.0f); setParam (linkT, 50.0f); break;
        case 5: setParam (gain, 3.0f); setParam (out, -2.0f); setParam (style, (float) limiter::Dynamic); setParam (lookahead, 1.0f); setParam (release, 0.2f); break;
        case 6: setParam (gain, 3.0f); setParam (out, -1.0f); setParam (style, (float) limiter::Bus); setParam (attack, 0.1f); setParam (release, 2.0f); break;
        case 7: setParam (gain, 10.0f); setParam (out, -0.2f); setParam (style, (float) limiter::Aggressive); setParam (lookahead, 0.5f); setParam (os, 2.0f); break;
        case 8: setParam (gain, 2.0f); setParam (out, -2.0f); setParam (style, (float) limiter::Safe); setParam (lookahead, 5.0f); break;
        case 9: setParam (gain, 4.0f); setParam (out, -1.0f); setParam (style, (float) limiter::Allround); setParam (os, 1.0f); break;
        default: break;   // Default: the parameter defaults
    }
}

juce::AudioProcessorEditor* ExclaLimiterProcessor::createEditor() { return new ExclaLimiterEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaLimiterProcessor(); }
