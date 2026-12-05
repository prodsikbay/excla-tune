#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

namespace
{
    juce::String hzText (float v, int) { return v <= 15.0f ? "Out" : fmt::hz (v); }
    juce::String lpfText (float v, int) { return v >= 20000.0f ? "Out" : fmt::hz (v); }
    juce::String outText (float v, int) { return v <= -59.9f ? "-Inf" : fmt::db (v); }
    juce::String secText (float v, int) { return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s"; }
    float secIn (const juce::String& t) { return fmt::msIn (t) / 1000.0f; }
    juce::String ratioText (float v, int) { return juce::String (v, v < 10.0f ? 1 : 0) + ":1"; }
}

ExclaChannelProcessor::ExclaChannelProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_CHANNEL", 0.55f, 0.4f, 1.0f, false, ChIDs::power })
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaChannelProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout L;
    auto fl = [&L] (const char* id, const char* name, NormalisableRange<float> r, float def, AudioParameterFloatAttributes a)
    { L.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, a)); };
    auto bl = [&L] (const char* id, const char* name, bool def) { L.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto hzA = AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return fmt::hz (v); }).withValueFromStringFunction (fmt::hzIn);
    auto dbA = fmt::dbAttr();

    // input
    fl (ChIDs::line, "Line", NormalisableRange<float> (-20.0f, 20.0f, 0.1f), 0.0f, dbA);
    fl (ChIDs::mic, "Mic Drive", NormalisableRange<float> (0.0f, 50.0f, 0.1f), 25.0f, fmt::numAttr (1));
    bl (ChIDs::analog, "Analog", true);
    bl (ChIDs::pad, "-20 dB Pad", false);
    bl (ChIDs::phase, "Phase", false);
    // filters
    fl (ChIDs::hpf, "HPF", fmt::anchorRange ({ 10.0f, 16.0f, 70.0f, 120.0f, 200.0f, 350.0f }, true, 0.1f), 10.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hzText).withValueFromStringFunction (fmt::hzIn));
    fl (ChIDs::lpf, "LPF", fmt::anchorRange ({ 22000.0f, 12000.0f, 8000.0f, 5000.0f, 4000.0f, 3500.0f }, true, 1.0f), 22000.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (lpfText).withValueFromStringFunction (fmt::hzIn));
    bl (ChIDs::split, "Split", false);
    // EQ
    L.add (std::make_unique<AudioParameterChoice> (ParameterID { ChIDs::eqType, 1 }, "EQ Type", StringArray { "E (Brown)", "G (Black)" }, 0));
    bl (ChIDs::eqIn, "EQ In", true);
    auto gainR = NormalisableRange<float> (-15.0f, 15.0f, 0.1f);
    fl (ChIDs::hfGain, "HF Gain", gainR, 0.0f, dbA);
    fl (ChIDs::hfFreq, "HF Freq", fmt::anchorRange ({ 1500.0f, 2500.0f, 5000.0f, 8000.0f, 10000.0f, 12000.0f, 16000.0f }, true, 1.0f), 8000.0f, hzA);
    bl (ChIDs::hfBell, "HF Bell", false);
    fl (ChIDs::hmfGain, "HMF Gain", gainR, 0.0f, dbA);
    fl (ChIDs::hmfFreq, "HMF Freq", fmt::anchorRange ({ 600.0f, 800.0f, 1500.0f, 3000.0f, 4500.0f, 6000.0f, 7000.0f }, true, 1.0f), 3000.0f, hzA);
    L.add (std::make_unique<AudioParameterChoice> (ParameterID { ChIDs::hmfQ, 1 }, "HMF Q", StringArray { "Narrow", "Wide" }, 1));
    fl (ChIDs::lmfGain, "LMF Gain", gainR, 0.0f, dbA);
    fl (ChIDs::lmfFreq, "LMF Freq", fmt::anchorRange ({ 200.0f, 400.0f, 800.0f, 1000.0f, 1500.0f, 2000.0f, 2500.0f }, true, 1.0f), 1000.0f, hzA);
    L.add (std::make_unique<AudioParameterChoice> (ParameterID { ChIDs::lmfQ, 1 }, "LMF Q", StringArray { "Narrow", "Wide" }, 1));
    fl (ChIDs::lfGain, "LF Gain", gainR, 0.0f, dbA);
    fl (ChIDs::lfFreq, "LF Freq", fmt::anchorRange ({ 30.0f, 50.0f, 100.0f, 200.0f, 300.0f, 350.0f, 450.0f }, true, 0.1f), 200.0f, hzA);
    bl (ChIDs::lfBell, "LF Bell", false);
    bl (ChIDs::eqToSc, "EQ to Dyn S.C", false);
    bl (ChIDs::dynToOut, "Dyn to Ch Out", false);
    // dynamics
    fl (ChIDs::ratio, "Ratio", fmt::pieceRange ({ { 0.0f, 1.0f }, { 0.256f, 2.0f }, { 0.4f, 3.0f }, { 0.5f, 5.0f }, { 0.607f, 8.0f }, { 1.0f, 20.0f } }, true, 0.01f), 4.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (ratioText).withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); }));
    fl (ChIDs::cThresh, "Comp Threshold", fmt::anchorRange ({ 10.0f, -20.0f }, false, 0.1f), 10.0f, dbA);
    auto relR = fmt::anchorRange ({ 0.1f, 0.15f, 0.2f, 0.4f, 1.0f, 2.0f, 4.0f }, true, 0.001f);
    auto relA = AudioParameterFloatAttributes().withLabel ("s").withStringFromValueFunction (secText).withValueFromStringFunction (secIn);
    fl (ChIDs::cRelease, "Comp Release", relR, 0.4f, relA);
    bl (ChIDs::cFast, "Comp Fast Attack", false);
    fl (ChIDs::gRange, "Exp Range", fmt::anchorRange ({ 0.0f, 5.0f, 10.0f, 20.0f, 30.0f, 35.0f, 40.0f }, false, 0.1f), 0.0f, dbA);
    fl (ChIDs::gThresh, "Exp Threshold", NormalisableRange<float> (-30.0f, 5.0f, 0.1f), -30.0f, dbA);
    fl (ChIDs::gRelease, "Exp Release", relR, 0.4f, relA);
    bl (ChIDs::gFast, "Exp Fast Attack", false);
    bl (ChIDs::gate, "Gate", false);
    // output
    fl (ChIDs::output, "Output", fmt::pieceRange ({ { 0.0f, -60.0f }, { 0.0642f, -48.0f }, { 1.0f, 12.0f } }, false, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (outText).withValueFromStringFunction (fmt::dbIn));
    L.add (std::make_unique<AudioParameterChoice> (ParameterID { ChIDs::meter, 1 }, "Meter", StringArray { "IN", "OUT" }, 1));
    bl (ChIDs::power, "Bypass", false);
    return L;
}

channel::Settings ExclaChannelProcessor::readSettings() const
{
    channel::Settings s;
    s.lineDb = get (ChIDs::line); s.mic = get (ChIDs::mic);
    s.analog = get (ChIDs::analog) > 0.5f; s.pad = get (ChIDs::pad) > 0.5f; s.phase = get (ChIDs::phase) > 0.5f;
    s.hpfHz = get (ChIDs::hpf); s.lpfHz = get (ChIDs::lpf); s.split = get (ChIDs::split) > 0.5f;
    s.typeG = get (ChIDs::eqType) > 0.5f; s.eqIn = get (ChIDs::eqIn) > 0.5f;
    s.hfDb = get (ChIDs::hfGain); s.hfHz = get (ChIDs::hfFreq); s.hfBell = get (ChIDs::hfBell) > 0.5f;
    s.hmfDb = get (ChIDs::hmfGain); s.hmfHz = get (ChIDs::hmfFreq); s.hmfNarrow = get (ChIDs::hmfQ) < 0.5f;
    s.lmfDb = get (ChIDs::lmfGain); s.lmfHz = get (ChIDs::lmfFreq); s.lmfNarrow = get (ChIDs::lmfQ) < 0.5f;
    s.lfDb = get (ChIDs::lfGain); s.lfHz = get (ChIDs::lfFreq); s.lfBell = get (ChIDs::lfBell) > 0.5f;
    s.eqToSidechain = get (ChIDs::eqToSc) > 0.5f; s.dynToOut = get (ChIDs::dynToOut) > 0.5f;
    s.ratio = get (ChIDs::ratio); s.compThreshDb = get (ChIDs::cThresh); s.compReleaseS = get (ChIDs::cRelease); s.compFast = get (ChIDs::cFast) > 0.5f;
    s.gateRangeDb = get (ChIDs::gRange); s.gateThreshDb = get (ChIDs::gThresh); s.gateReleaseS = get (ChIDs::gRelease);
    s.gateFast = get (ChIDs::gFast) > 0.5f; s.gateMode = get (ChIDs::gate) > 0.5f;
    s.outputDb = get (ChIDs::output);
    s.bypassed = isBypassed();
    return s;
}

void ExclaChannelProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
}

void ExclaChannelProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = prepareBuffer (buffer);
    if (n == 0) return;
    if (ch != preparedChannels) { preparedChannels = ch; engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch); }
    engine.setSettings (readSettings());
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    for (int c = 0; c < 2; ++c) { storeMax (inPeak[(size_t) c], engine.inputPeak (c)); storeMax (outPeak[(size_t) c], engine.outputPeak (c)); }
    storeMax (grDb, engine.gainReductionDb());
}

//==============================================================================
const juce::StringArray& ExclaChannelProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Vocal Chain", "Rap Vocal", "Kick", "Snare", "Bass DI", "Acoustic Guitar",
                                       "Drum Bus Glue", "Tight Gate", "Clean (Analog Off)" };
    return n;
}

void ExclaChannelProcessor::presetValues (int index)
{
    using namespace ChIDs;
    struct V { const char* id; float v; };
    static const std::vector<std::vector<V>> presets {
        {},                                                                                                  // Default
        { { hpf, 80 }, { lmfGain, -2.5f }, { lmfFreq, 400 }, { hmfGain, 2 }, { hmfFreq, 3000 }, { hfGain, 3 }, { hfFreq, 12000 },
          { ratio, 4 }, { cThresh, -6 }, { cRelease, 0.2f } },                                                // Vocal Chain
        { { hpf, 100 }, { lmfGain, -3 }, { lmfFreq, 300 }, { hmfGain, 3 }, { hmfFreq, 4500 }, { hmfQ, 1 }, { hfGain, 4 }, { hfFreq, 10000 },
          { ratio, 8 }, { cThresh, -10 }, { cRelease, 0.15f }, { cFast, 1 }, { eqType, 1 } },                 // Rap Vocal
        { { lfGain, 5 }, { lfFreq, 50 }, { lmfGain, -5 }, { lmfFreq, 400 }, { lmfQ, 0 }, { hmfGain, 4 }, { hmfFreq, 3000 },
          { ratio, 4 }, { cThresh, -4 }, { cRelease, 0.15f }, { gRange, 20 }, { gThresh, -20 }, { gRelease, 0.15f }, { gate, 1 } }, // Kick
        { { hpf, 70 }, { lfGain, 3 }, { lfFreq, 200 }, { lfBell, 1 }, { hmfGain, 3 }, { hmfFreq, 4500 }, { hfGain, 2 }, { hfFreq, 10000 },
          { ratio, 3 }, { cThresh, -5 }, { cRelease, 0.1f }, { gRange, 15 }, { gThresh, -18 }, { gRelease, 0.2f } },  // Snare
        { { hpf, 30 }, { lfGain, 3 }, { lfFreq, 100 }, { lmfGain, -3 }, { lmfFreq, 400 }, { hmfGain, 2 }, { hmfFreq, 1500 },
          { ratio, 5 }, { cThresh, -8 }, { cRelease, 0.4f }, { lpf, 8000 } },                                // Bass DI
        { { hpf, 100 }, { lmfGain, -3 }, { lmfFreq, 250 }, { hfGain, 3 }, { hfFreq, 12000 }, { ratio, 2 }, { cThresh, -5 } }, // Acoustic Guitar
        { { ratio, 2 }, { cThresh, -6 }, { cRelease, 0.4f }, { lfGain, 1.5f }, { lfFreq, 100 }, { hfGain, 1.5f }, { hfFreq, 10000 },
          { dynToOut, 1 } },                                                                                  // Drum Bus Glue
        { { gRange, 40 }, { gThresh, -15 }, { gRelease, 0.1f }, { gFast, 1 }, { gate, 1 } },                  // Tight Gate
        { { analog, 0 } },                                                                                   // Clean (Analog Off)
    };
    for (const auto& v : presets[(size_t) juce::jlimit (0, (int) presets.size() - 1, index)]) setParam (v.id, v.v);
}

juce::AudioProcessorEditor* ExclaChannelProcessor::createEditor() { return new ExclaChannelEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaChannelProcessor(); }
