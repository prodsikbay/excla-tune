#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

namespace verbfmt
{
    juce::String pct (float v)  { return juce::String (v, 1) + " %"; }
    juce::String ms (float v)   { return juce::String (v, 2) + " ms"; }
    juce::String sec (float v)  { return juce::String (v, 2) + " s"; }
    juce::String hz (float v)   { return juce::String (juce::roundToInt (v)) + " Hz"; }
    juce::String db (float v)   { return juce::String (std::abs (v) < 0.005f ? 0.0f : v, 2) + " dB"; }
    juce::String mult (float v) { return juce::String (v, 2) + " X"; }
    juce::String rate (float v) { return juce::String (v, 2) + " Hz"; }
}

namespace
{
    float number (const juce::String& t) { return t.retainCharacters ("0123456789.-").getFloatValue(); }
    juce::AudioParameterFloatAttributes attr (juce::String (*f) (float), const char* label)
    {
        return juce::AudioParameterFloatAttributes().withLabel (label)
                   .withStringFromValueFunction ([f] (float v, int) { return f (v); })
                   .withValueFromStringFunction ([] (const juce::String& t) { return number (t); });
    }
}

ExclaVerbProcessor::ExclaVerbProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_VERB", 0.6f, 0.4f, 1.0f, false, VerbIDs::power })
{
    pMix = raw (VerbIDs::mix); pPre = raw (VerbIDs::predelay); pDecay = raw (VerbIDs::decay); pHF = raw (VerbIDs::highFreq);
    pHS = raw (VerbIDs::highShelf); pBF = raw (VerbIDs::bassFreq); pBM = raw (VerbIDs::bassMult); pSize = raw (VerbIDs::size);
    pAtt = raw (VerbIDs::attack); pEarly = raw (VerbIDs::early); pLate = raw (VerbIDs::late); pRate = raw (VerbIDs::modRate);
    pDepth = raw (VerbIDs::modDepth); pHC = raw (VerbIDs::highCut); pLC = raw (VerbIDs::lowCut); pMode = raw (VerbIDs::mode);
    pColor = raw (VerbIDs::color);
    engine.setSettings (readSettings());
    engine.prepare (48000.0, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaVerbProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto add = [&layout] (const char* id, const char* name, NormalisableRange<float> r, float def, juce::String (*f) (float), const char* label)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, attr (f, label)));
    };
    const NormalisableRange<float> pct (0.0f, 100.0f, 0.1f);
    add (VerbIDs::mix, "Mix", pct, 100.0f, verbfmt::pct, "%");
    add (VerbIDs::predelay, "PreDelay", fmt::pieceRange ({ { 0.0f, 0.0f }, { 0.5f, 40.0f }, { 1.0f, 500.0f } }, true, 0.01f), 20.0f, verbfmt::ms, "ms");
    add (VerbIDs::decay, "Decay", fmt::logRange (0.2f, 70.0f, 0.01f), 4.0f, verbfmt::sec, "s");
    add (VerbIDs::highFreq, "HighFreq", fmt::logRange (200.0f, 20000.0f, 1.0f), 6000.0f, verbfmt::hz, "Hz");
    add (VerbIDs::highShelf, "HighShelf", NormalisableRange<float> (-24.0f, 0.0f, 0.01f), -24.0f, verbfmt::db, "dB");
    add (VerbIDs::bassFreq, "BassFreq", fmt::logRange (100.0f, 10000.0f, 1.0f), 300.0f, verbfmt::hz, "Hz");
    add (VerbIDs::bassMult, "BassMult", fmt::logRange (0.25f, 4.0f, 0.01f), 1.5f, verbfmt::mult, "X");
    add (VerbIDs::size, "Size", pct, 100.0f, verbfmt::pct, "%");
    add (VerbIDs::attack, "Attack", pct, 50.0f, verbfmt::pct, "%");
    add (VerbIDs::early, "Early Diffusion", pct, 100.0f, verbfmt::pct, "%");
    add (VerbIDs::late, "Late Diffusion", pct, 100.0f, verbfmt::pct, "%");
    add (VerbIDs::modRate, "Mod Rate", fmt::logRange (0.01f, 10.0f, 0.01f), 2.53f, verbfmt::rate, "Hz");
    add (VerbIDs::modDepth, "Mod Depth", pct, 38.0f, verbfmt::pct, "%");
    add (VerbIDs::highCut, "HighCut", fmt::logRange (200.0f, 20000.0f, 1.0f), 8000.0f, verbfmt::hz, "Hz");
    add (VerbIDs::lowCut, "LowCut", fmt::logRange (10.0f, 2000.0f, 1.0f), 10.0f, verbfmt::hz, "Hz");
    StringArray modes, colors;
    for (const auto& m : verb::kModes) modes.add (m.name);
    for (const auto& c : verb::kColors) colors.add (c.name);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { VerbIDs::mode, 1 }, "Mode", modes, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { VerbIDs::color, 1 }, "Color", colors, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { VerbIDs::power, 1 }, "Bypass", false));
    return layout;
}

verb::Settings ExclaVerbProcessor::readSettings() const
{
    verb::Settings s;
    s.mix = pMix->load(); s.predelayMs = pPre->load(); s.decayS = pDecay->load(); s.highFreq = pHF->load(); s.highShelfDb = pHS->load();
    s.bassFreq = pBF->load(); s.bassMult = pBM->load(); s.size = pSize->load(); s.attack = pAtt->load(); s.earlyDiff = pEarly->load();
    s.lateDiff = pLate->load(); s.modRate = pRate->load(); s.modDepth = pDepth->load(); s.highCut = pHC->load(); s.lowCut = pLC->load();
    s.mode = juce::jlimit (0, verb::kNumModes - 1, juce::roundToInt (pMode->load()));
    s.color = juce::jlimit (0, verb::kNumColors - 1, juce::roundToInt (pColor->load()));
    s.bypassed = isBypassed();
    return s;
}

void ExclaVerbProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
}

void ExclaVerbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = prepareBuffer (buffer);
    if (n == 0) return;
    if (ch != preparedChannels)
    {
        preparedChannels = ch;
        engine.setSettings (readSettings());
        engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch);
    }
    engine.setSettings (readSettings());
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
}

//==============================================================================
const juce::StringArray& ExclaVerbProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Vocal Plate", "Big Vocal Hall", "Drum Room", "Snare Plate", "Lush Pad",
                                       "Ambience Air", "Dark Cathedral", "Gated Snare", "80s Hall" };
    return n;
}

void ExclaVerbProcessor::presetValues (int index)
{
    using namespace VerbIDs;
    auto set = [this] (const char* id, float v) { setParam (id, v); };
    switch (index)
    {
        case 1: set (mode, 2); set (color, 2); set (decay, 1.8f); set (predelay, 30.0f); set (highShelf, -6.0f); set (highFreq, 7000.0f);
                set (bassMult, 1.0f); set (attack, 20.0f); set (modDepth, 30.0f); set (highCut, 12000.0f); set (lowCut, 150.0f); break;
        case 2: set (mode, 0); set (color, 2); set (decay, 3.2f); set (predelay, 40.0f); set (highShelf, -9.0f); set (highFreq, 6000.0f);
                set (bassMult, 1.2f); set (lowCut, 120.0f); set (highCut, 11000.0f); break;
        case 3: set (mode, 3); set (color, 1); set (decay, 0.9f); set (predelay, 0.0f); set (size, 60.0f); set (attack, 20.0f);
                set (highShelf, -6.0f); set (bassMult, 0.8f); set (highCut, 10000.0f); set (lowCut, 80.0f); break;
        case 4: set (mode, 2); set (color, 1); set (decay, 1.4f); set (predelay, 10.0f); set (size, 70.0f); set (attack, 10.0f);
                set (highShelf, -3.0f); set (highFreq, 8000.0f); set (bassMult, 0.7f); set (highCut, 14000.0f); set (lowCut, 200.0f); break;
        case 5: set (mode, 5); set (color, 2); set (decay, 9.0f); set (predelay, 60.0f); set (attack, 80.0f); set (modDepth, 60.0f);
                set (modRate, 0.6f); set (highShelf, -12.0f); set (highFreq, 5000.0f); set (bassMult, 1.4f); set (highCut, 9000.0f); set (lowCut, 100.0f); break;
        case 6: set (mode, 7); set (color, 2); set (decay, 0.6f); set (predelay, 0.0f); set (size, 50.0f); set (attack, 30.0f);
                set (highShelf, -3.0f); set (bassMult, 0.6f); set (highCut, 16000.0f); set (lowCut, 200.0f); break;
        case 7: set (mode, 18); set (color, 0); set (decay, 7.5f); set (predelay, 30.0f); set (attack, 60.0f); set (highShelf, -18.0f);
                set (highFreq, 4000.0f); set (bassMult, 1.6f); set (highCut, 7000.0f); set (lowCut, 60.0f); break;
        case 8: set (mode, 14); set (color, 1); set (decay, 1.2f); set (predelay, 0.0f); set (size, 70.0f); set (attack, 0.0f);
                set (highShelf, -3.0f); set (highCut, 12000.0f); set (lowCut, 150.0f); break;
        case 9: set (mode, 21); set (color, 1); set (decay, 2.6f); set (predelay, 25.0f); set (modDepth, 45.0f); set (highShelf, -9.0f);
                set (highFreq, 6500.0f); set (bassMult, 1.1f); set (highCut, 10000.0f); set (lowCut, 100.0f); break;
        default: break;   // Default: the parameter defaults (Concert Hall, 1970s)
    }
}

juce::AudioProcessorEditor* ExclaVerbProcessor::createEditor() { return new ExclaVerbEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaVerbProcessor(); }
