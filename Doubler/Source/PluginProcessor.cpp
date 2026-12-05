#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

namespace
{
    juce::NormalisableRange<float> gainRange() { return fmt::pieceRange ({ { 0.0f, -48.0f }, { 0.5f, 0.0f }, { 1.0f, 12.0f } }, false, 0.1f); }
    juce::NormalisableRange<float> shelfRange() { return fmt::pieceRange ({ { 0.0f, -24.0f }, { 0.5f, 0.0f }, { 1.0f, 12.0f } }, false, 0.1f); }

    juce::String gainText (float v, int) { return v <= doubler::Tuning::kOffDb ? juce::String ("-inf dB") : fmt::db (v); }
    juce::String panText (float v, int)
    {
        const int p = juce::roundToInt (v);
        return p == 0 ? juce::String ("C") : (p < 0 ? "L" : "R") + juce::String (std::abs (p));
    }
    float panIn (const juce::String& t)
    {
        const auto s = t.trim().toUpperCase();
        if (s.startsWithChar ('C')) return 0.0f;
        const float v = std::abs (s.retainCharacters ("0123456789.").getFloatValue());
        return s.startsWithChar ('L') || s.startsWithChar ('-') ? -v : v;
    }
    juce::String plain (float v, int decimals) { return juce::String (std::abs (v) < 0.5f * std::pow (10.0f, (float) -decimals) ? 0.0f : v, decimals); }
    float plainIn (const juce::String& t) { return t.retainCharacters ("0123456789.-").getFloatValue(); }
    juce::String rateText (float v, int) { return v < 1.0f ? juce::String (v, 2) : v < 10.0f ? juce::String (v, 1) : juce::String (juce::roundToInt (v)); }
    juce::String fbText (float v, int) { return v < 1000.0f ? juce::String (juce::roundToInt (v)) : juce::String (v / 1000.0f, v < 10000.0f ? 1 : 0) + "k"; }

    juce::AudioParameterFloatAttributes attr (const char* label, std::function<juce::String (float, int)> toText,
                                              std::function<float (const juce::String&)> fromText)
    {
        return juce::AudioParameterFloatAttributes().withLabel (label).withStringFromValueFunction (std::move (toText)).withValueFromStringFunction (std::move (fromText));
    }
}

ExclaDoublerProcessor::ExclaDoublerProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_DOUBLER", 0.65f, 0.4f, 1.0f, true, DbIDs::power })
{
    pDirect = raw (DbIDs::direct);   pDGain = raw (DbIDs::dGain);     pDPan = raw (DbIDs::dPan);     pAlign = raw (DbIDs::align);
    pFbHp = raw (DbIDs::fbHp);       pRange = raw (DbIDs::range);     pModReset = raw (DbIDs::modReset);
    pLowOn = raw (DbIDs::lowOn);     pLowGain = raw (DbIDs::lowGain); pLowFreq = raw (DbIDs::lowFreq);
    pHighOn = raw (DbIDs::highOn);   pHighGain = raw (DbIDs::highGain); pHighFreq = raw (DbIDs::highFreq);
    pOutput = raw (DbIDs::output);
    for (int k = 0; k < doubler::kVoices; ++k)
    {
        auto r = [this, k] (const char* w) { return apvts.getRawParameterValue (DbIDs::v (k, w)); };
        pv[(size_t) k] = { r (DbIDs::on), r (DbIDs::gain), r (DbIDs::pan), r (DbIDs::delay), r (DbIDs::fdbk), r (DbIDs::oct),
                           r (DbIDs::detune), r (DbIDs::depth), r (DbIDs::rate) };
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaDoublerProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto boolParam = [&layout] (const String& id, const String& name, bool def, const char* offText = "Off", const char* onText = "On")
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def,
            AudioParameterBoolAttributes().withStringFromValueFunction ([offText, onText] (bool v, int) { return String (v ? onText : offText); })
                                          .withValueFromStringFunction ([onText] (const String& t) { return t.trim().equalsIgnoreCase (onText) || t.getIntValue() != 0; })));
    };
    auto floatParam = [&layout] (const String& id, const String& name, NormalisableRange<float> r, float def, AudioParameterFloatAttributes a)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, a));
    };

    boolParam (DbIDs::direct, "Direct", true);
    floatParam (DbIDs::dGain, "Direct Gain", gainRange(), 0.0f, attr ("dB", gainText, fmt::dbIn));
    floatParam (DbIDs::dPan, "Direct Pan", NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, attr ("", panText, panIn));
    boolParam (DbIDs::align, "Align", false, "NO", "YES");
    floatParam (DbIDs::fbHp, "FB High-Pass", fmt::logRange (16.0f, 12000.0f, 1.0f), 16.0f,
                attr ("Hz", fbText, [] (const String& t) { return fmt::hzIn (t.containsChar ('k') || t.containsChar ('K') ? t + "Hz" : t); }));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { DbIDs::range, 1 }, "Range", StringArray { "20 Hz", "80 Hz" }, 1));
    boolParam (DbIDs::modReset, "Modulation Reset", false);

    for (int k = 0; k < doubler::kVoices; ++k)
    {
        const String n = "Voice " + String (k + 1) + " ";
        const bool first = k == 0;
        boolParam (DbIDs::v (k, DbIDs::on), n + "On", true);
        floatParam (DbIDs::v (k, DbIDs::gain), n + "Gain", gainRange(), 0.0f, attr ("dB", gainText, fmt::dbIn));
        floatParam (DbIDs::v (k, DbIDs::pan), n + "Pan", NormalisableRange<float> (-100.0f, 100.0f, 1.0f), first ? 50.0f : -50.0f, attr ("", panText, panIn));
        floatParam (DbIDs::v (k, DbIDs::delay), n + "Delay", NormalisableRange<float> (0.0f, 100.0f, 0.1f), first ? 9.4f : 23.7f,
                    attr ("ms", [] (float v, int) { return plain (v, 1); }, plainIn));
        floatParam (DbIDs::v (k, DbIDs::fdbk), n + "Feedback", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f,
                    attr ("%", [] (float v, int) { return plain (v, 0); }, plainIn));
        boolParam (DbIDs::v (k, DbIDs::oct), n + "Octave Down", false);
        floatParam (DbIDs::v (k, DbIDs::detune), n + "Detune", NormalisableRange<float> (-100.0f, 100.0f, 1.0f), first ? 6.0f : -6.0f,
                    attr ("cents", [] (float v, int) { return plain (v, 0); }, plainIn));
        floatParam (DbIDs::v (k, DbIDs::depth), n + "Mod Depth", NormalisableRange<float> (-200.0f, 200.0f, 1.0f), 0.0f,
                    attr ("cents", [] (float v, int) { return plain (v, 0); }, plainIn));
        floatParam (DbIDs::v (k, DbIDs::rate), n + "Mod Rate", fmt::logRange (0.1f, 200.0f, 0.01f), 1.0f, attr ("Hz", rateText, plainIn));
    }

    boolParam (DbIDs::lowOn, "Low Shelf On", true);
    floatParam (DbIDs::lowGain, "Low Shelf Gain", shelfRange(), 0.0f,
                attr ("dB", [] (float v, int) { return v <= doubler::Tuning::kCutDb ? String ("Cut") : fmt::db (v); }, fmt::dbIn));
    floatParam (DbIDs::lowFreq, "Low Shelf Freq", fmt::logRange (16.0f, 1600.0f, 1.0f), 101.0f, fmt::hzAttr());
    boolParam (DbIDs::highOn, "High Shelf On", true);
    floatParam (DbIDs::highGain, "High Shelf Gain", shelfRange(), 0.0f,
                attr ("dB", [] (float v, int) { return v <= doubler::Tuning::kCutDb ? String ("Cut") : fmt::db (v); }, fmt::dbIn));
    floatParam (DbIDs::highFreq, "High Shelf Freq", fmt::logRange (1000.0f, 21000.0f, 10.0f), 1300.0f, fmt::hzAttr());
    floatParam (DbIDs::output, "Output", fmt::pieceRange ({ { 0.0f, -60.0f }, { 0.045f, -24.0f }, { 1.0f, 0.0f } }, false, 0.1f), 0.0f,
                attr ("dB", [] (float v, int) { return v <= -59.9f ? String ("-inf dB") : fmt::db (v); }, fmt::dbIn));
    boolParam (DbIDs::power, "Bypass", false);
    return layout;
}

doubler::Settings ExclaDoublerProcessor::readSettings()
{
    doubler::Settings s;
    s.directOn = pDirect->load() > 0.5f;
    s.directDb = pDGain->load(); s.directPan = pDPan->load();
    s.align = pAlign->load() > 0.5f;
    s.fbHpHz = pFbHp->load();
    s.range80 = pRange->load() > 0.5f;
    const bool resetNow = pModReset->load() > 0.5f;
    if (resetNow && ! lastResetState) ++resetCount;
    lastResetState = resetNow;
    s.modReset = resetCount;
    for (int k = 0; k < doubler::kVoices; ++k)
    {
        const auto& p = pv[(size_t) k];
        auto& v = s.voice[(size_t) k];
        v.on = p.on->load() > 0.5f;
        v.gainDb = p.gain->load(); v.pan = p.pan->load(); v.delayMs = p.delay->load(); v.feedback = p.fdbk->load();
        v.octave = p.oct->load() > 0.5f;
        v.detune = p.detune->load(); v.depth = p.depth->load(); v.rateHz = p.rate->load();
    }
    s.lowOn = pLowOn->load() > 0.5f;   s.lowDb = pLowGain->load();   s.lowHz = pLowFreq->load();
    s.highOn = pHighOn->load() > 0.5f; s.highDb = pHighGain->load(); s.highHz = pHighFreq->load();
    s.outputDb = pOutput->load();
    s.bypassed = isBypassed();
    return s;
}

void ExclaDoublerProcessor::prepareToPlay (double sampleRate, int)
{
    lastRate = sampleRate;
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    preparedStereoIn = getTotalNumInputChannels() > 1;
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels, preparedStereoIn);
    setLatencySamples (engine.latencySamples());
}

void ExclaDoublerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = prepareBuffer (buffer);
    if (n == 0) return;
    const bool stereoIn = getTotalNumInputChannels() > 1;
    const double sr = getSampleRate() > 0 ? getSampleRate() : 48000.0;
    if (ch != preparedChannels || stereoIn != preparedStereoIn)
    {
        preparedChannels = ch; preparedStereoIn = stereoIn;
        engine.prepare (sr, ch, stereoIn);
    }
    engine.setSettings (readSettings());
    const int lat = engine.latencySamples();
    if (lat != getLatencySamples()) setLatencySamples (lat);

    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    for (int c = 0; c < 2; ++c)
        storeMax (outPeak[(size_t) c], buffer.getMagnitude (juce::jmin (c, ch - 1), 0, n));
}

//==============================================================================
const juce::StringArray& ExclaDoublerProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Tight Double", "Wide Vocal", "Backing Stack", "Octave Down",
                                       "Guitar Double", "Slapback Double", "Chorus Shimmer", "ADT (Tape Style)", "Thick Synth" };
    return n;
}

void ExclaDoublerProcessor::presetValues (int index)
{
    using namespace DbIDs;
    auto voice = [this] (int k, float gainDb, float pan, float delay, float detune, float depth = 0.0f, float rate = 1.0f, float fdbk = 0.0f, bool octave = false)
    {
        setParam (v (k, on), 1.0f);       setParam (v (k, gain), gainDb); setParam (v (k, DbIDs::pan), pan);
        setParam (v (k, DbIDs::delay), delay); setParam (v (k, DbIDs::detune), detune); setParam (v (k, DbIDs::depth), depth);
        setParam (v (k, DbIDs::rate), rate);   setParam (v (k, DbIDs::fdbk), fdbk);     setParam (v (k, oct), octave ? 1.0f : 0.0f);
    };
    switch (index)
    {
        case 1: // Tight Double: close, lightly detuned pair just behind the lead
            voice (0, -4.0f, 60.0f, 12.0f, 9.0f, 4.0f, 0.6f);
            voice (1, -4.0f, -60.0f, 18.0f, -8.0f, -4.0f, 0.8f);
            break;
        case 2: // Wide Vocal: hard-panned doubles, lows cleared out of them
            voice (0, -3.0f, 100.0f, 15.0f, 12.0f);
            voice (1, -3.0f, -100.0f, 22.0f, -11.0f);
            setParam (lowGain, -6.0f); setParam (lowFreq, 200.0f);
            setParam (highGain, 2.0f); setParam (highFreq, 6000.0f);
            break;
        case 3: // Backing Stack: a looser, moving pair for harmonies
            setParam (dGain, -3.0f);
            voice (0, -2.0f, 80.0f, 25.0f, 15.0f, 6.0f, 0.4f);
            voice (1, -2.0f, -80.0f, 35.0f, -14.0f, -6.0f, 0.5f);
            setParam (lowGain, -24.0f); setParam (lowFreq, 180.0f);
            break;
        case 4: // Octave Down: one voice an octave under the source
            setParam (range, 0.0f);
            voice (0, -6.0f, 0.0f, 10.0f, 0.0f, 0.0f, 1.0f, 0.0f, true);
            setParam (v (1, on), 0.0f);
            setParam (highGain, -6.0f); setParam (highFreq, 4000.0f);
            break;
        case 5: // Guitar Double: source left, double right
            setParam (dPan, -60.0f);
            voice (0, 0.0f, 100.0f, 18.0f, 7.0f, 3.0f, 0.5f);
            setParam (v (1, on), 0.0f);
            break;
        case 6: // Slapback Double: two short echoes with a touch of feedback
            voice (0, -8.0f, 30.0f, 85.0f, 3.0f, 0.0f, 1.0f, 10.0f);
            voice (1, -10.0f, -30.0f, 95.0f, -3.0f, 0.0f, 1.0f, 10.0f);
            setParam (fbHp, 300.0f);
            setParam (highGain, -6.0f); setParam (highFreq, 3000.0f);
            break;
        case 7: // Chorus Shimmer: no fixed detune, opposite modulation on each side
            voice (0, -3.0f, 70.0f, 14.0f, 0.0f, 12.0f, 1.2f);
            voice (1, -3.0f, -70.0f, 19.0f, 0.0f, -12.0f, 1.5f);
            setParam (highGain, 3.0f); setParam (highFreq, 6000.0f);
            break;
        case 8: // ADT (Tape Style): source left, a wowing tape copy right
            setParam (dPan, -100.0f);
            voice (0, 0.0f, 100.0f, 25.0f, 0.0f, 8.0f, 0.5f);
            setParam (v (1, on), 0.0f);
            break;
        case 9: // Thick Synth: wide detuned pair with the 20 Hz range for clean lows
            setParam (range, 0.0f);
            voice (0, -2.0f, 100.0f, 8.0f, 15.0f, 5.0f, 0.3f);
            voice (1, -2.0f, -100.0f, 11.0f, -15.0f, -5.0f, 0.35f);
            setParam (lowGain, -3.0f); setParam (lowFreq, 150.0f);
            break;
        default: break; // Default: the parameter defaults
    }
}

juce::AudioProcessorEditor* ExclaDoublerProcessor::createEditor() { return new ExclaDoublerEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaDoublerProcessor(); }
