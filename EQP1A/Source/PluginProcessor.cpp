#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaEQP1AProcessor::ExclaEQP1AProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_EQP1A", 0.5f, 0.4f, 1.0f, false, EQIDs::power })
{
    pLowBoost = raw (EQIDs::lowBoost);   pLowAtten = raw (EQIDs::lowAtten);   pLowFreq = raw (EQIDs::lowFreq);
    pHighBoost = raw (EQIDs::highBoost); pBandwidth = raw (EQIDs::bandwidth); pHighFreq = raw (EQIDs::highFreq);
    pHighAtten = raw (EQIDs::highAtten); pAttenSel = raw (EQIDs::attenSel);   pIn = raw (EQIDs::eqIn);
    pMains = raw (EQIDs::mains);         pGain = raw (EQIDs::gain);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaEQP1AProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto knob = [&layout] (const char* id, const char* name, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def, fmt::numAttr (1)));
    };
    knob (EQIDs::lowBoost, "Low Boost", 0.0f);
    knob (EQIDs::lowAtten, "Low Atten", 0.0f);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EQIDs::lowFreq, 1 }, "Low Frequency", StringArray { "20 Hz", "30 Hz", "60 Hz", "100 Hz" }, 1));
    knob (EQIDs::highBoost, "High Boost", 0.0f);
    knob (EQIDs::bandwidth, "Bandwidth", 5.0f);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EQIDs::highFreq, 1 }, "High Frequency",
                                                         StringArray { "3 kHz", "4 kHz", "5 kHz", "8 kHz", "10 kHz", "12 kHz", "16 kHz" }, 3));
    knob (EQIDs::highAtten, "High Atten", 0.0f);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EQIDs::attenSel, 1 }, "Atten Sel", StringArray { "5 kHz", "10 kHz", "20 kHz" }, 2));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { EQIDs::eqIn, 1 }, "In", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EQIDs::mains, 1 }, "Mains", StringArray { "Off", "50 Hz", "60 Hz" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { EQIDs::gain, 1 }, "Gain", NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, fmt::dbAttr()));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { EQIDs::power, 1 }, "Bypass", false));
    return layout;
}

eqp1a::Settings ExclaEQP1AProcessor::readSettings() const
{
    eqp1a::Settings s;
    s.lowBoost = pLowBoost->load();   s.lowAtten = pLowAtten->load();   s.lowFreq = juce::roundToInt (pLowFreq->load());
    s.highBoost = pHighBoost->load(); s.bandwidth = pBandwidth->load(); s.highFreq = juce::roundToInt (pHighFreq->load());
    s.highAtten = pHighAtten->load(); s.attenSel = juce::roundToInt (pAttenSel->load());
    s.eqIn = pIn->load() > 0.5f;
    s.mains = juce::roundToInt (pMains->load());
    s.gainDb = pGain->load();
    s.bypassed = isBypassed();
    return s;
}

void ExclaEQP1AProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
}

void ExclaEQP1AProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = prepareBuffer (buffer);
    if (n == 0) return;
    if (ch != preparedChannels) { preparedChannels = ch; engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch); }
    engine.setSettings (readSettings());
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    vuOut.add (engine.levelOut());
}

//==============================================================================
const juce::StringArray& ExclaEQP1AProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Kick Trick", "Bass Weight", "Low-End Tighten", "Vocal Air", "Vocal Presence",
                                       "Snare Crack", "Acoustic Sparkle", "Mix Bus Sheen", "Dark and Warm" };
    return n;
}

void ExclaEQP1AProcessor::presetValues (int index)
{
    struct P { float lb, la; int lf; float hb, bw; int hf; float ha; int as; };
    static const P presets[] = {
        { 0, 0, 1, 0, 5, 3, 0, 2 },        // Default (flat)
        { 6, 4, 2, 0, 5, 3, 0, 2 },        // Kick Trick: 60 Hz boost and atten together
        { 5, 2, 1, 0, 5, 3, 0, 2 },        // Bass Weight
        { 0, 4, 3, 0, 5, 3, 0, 2 },        // Low-End Tighten: clear out mud under 100 Hz
        { 0, 0, 1, 4, 7, 5, 1, 2 },        // Vocal Air: broad 12 kHz lift
        { 0, 2, 3, 3, 6, 2, 0, 2 },        // Vocal Presence: 5 kHz, a little low cut
        { 3, 0, 3, 4, 4, 2, 0, 2 },        // Snare Crack: 100 Hz body and a 5 kHz crack
        { 0, 3, 3, 3, 8, 4, 1, 2 },        // Acoustic Sparkle
        { 2, 1, 1, 2, 8, 4, 1, 2 },        // Mix Bus Sheen
        { 3, 0, 2, 0, 5, 3, 4, 1 },        // Dark and Warm: 10 kHz shelf down, some low end
    };
    const auto& p = presets[juce::jlimit (0, (int) std::size (presets) - 1, index)];
    setParam (EQIDs::lowBoost, p.lb);  setParam (EQIDs::lowAtten, p.la);   setParam (EQIDs::lowFreq, (float) p.lf);
    setParam (EQIDs::highBoost, p.hb); setParam (EQIDs::bandwidth, p.bw);  setParam (EQIDs::highFreq, (float) p.hf);
    setParam (EQIDs::highAtten, p.ha); setParam (EQIDs::attenSel, (float) p.as);
}

juce::AudioProcessorEditor* ExclaEQP1AProcessor::createEditor() { return new ExclaEQP1AEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaEQP1AProcessor(); }
