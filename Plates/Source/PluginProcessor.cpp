#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaPlatesProcessor::ExclaPlatesProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_PLATES", 0.6f, 0.35f, 1.0f, true, PlIDs::power })
{
    pIn = raw (PlIDs::input);          pPlate = raw (PlIDs::plate);       pDamper = raw (PlIDs::damper);   pBassCut = raw (PlIDs::bassCut);
    pTreble = raw (PlIDs::treble);     pEqOn = raw (PlIDs::eqOn);         pPredelay = raw (PlIDs::predelay); pDrive = raw (PlIDs::drive);
    pMix = raw (PlIDs::mix);           pAnalog = raw (PlIDs::analog);     pOutL = raw (PlIDs::outL);       pOutR = raw (PlIDs::outR);
    pCollapse = raw (PlIDs::collapse);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaPlatesProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto choice = [&layout] (const char* id, const char* name, StringArray items, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto toggle = [&layout] (const char* id, const char* name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto num = [&layout] (const char* id, const char* name, NormalisableRange<float> r, float def, AudioParameterFloatAttributes a)
    { layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, a)); };
    auto attr = [] (std::function<String (float, int)> f)
    {
        return AudioParameterFloatAttributes().withStringFromValueFunction (std::move (f))
                                              .withValueFromStringFunction ([] (const String& t)
                                              { return t.trim().startsWithIgnoreCase ("off") || t.containsIgnoreCase ("inf") ? -1000.0f : t.retainCharacters ("0123456789.-").getFloatValue(); });
    };
    // the faders' marks are evenly spaced: -Inf, -48, -24, -18, -6, 0, +6, +18
    auto faderRange = [] { return fmt::anchorRange ({ -60.0f, -48.0f, -24.0f, -18.0f, -6.0f, 0.0f, 6.0f, 18.0f }, false, 0.1f); };
    auto faderText = attr ([] (float v, int) { return v <= -59.9f ? String ("-Inf dB") : (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; });

    num (PlIDs::input, "Input", faderRange(), 0.0f, faderText);
    choice (PlIDs::plate, "Plate", { "A", "B", "C", "D" }, 0);
    num (PlIDs::damper, "Damper", NormalisableRange<float> (0.0f, 10.0f, 0.1f), 4.0f, fmt::numAttr (1));
    choice (PlIDs::bassCut, "Bass Cut", { "0", "1", "2", "3" }, 0);
    num (PlIDs::treble, "Treble", NormalisableRange<float> (-20.0f, 20.0f, 0.1f), 0.0f, fmt::dbAttr());
    toggle (PlIDs::eqOn, "EQ", true);
    num (PlIDs::predelay, "Predelay", NormalisableRange<float> (0.0f, 500.0f, 1.0f), 0.0f, fmt::msAttr());
    num (PlIDs::drive, "Drive", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, fmt::numAttr (0));
    num (PlIDs::mix, "Dry/Wet", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, fmt::pctAttr());
    num (PlIDs::analog, "Analog", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
         attr ([] (float v, int) { return v <= 0.05f ? String ("Off") : String (roundToInt (v)); }));
    num (PlIDs::outL, "Output L", faderRange(), 0.0f, faderText);
    num (PlIDs::outR, "Output R", faderRange(), 0.0f, faderText);
    toggle (PlIDs::link, "Output Link", true);
    toggle (PlIDs::collapse, "Collapse", false);
    toggle (PlIDs::power, "Bypass", false);
    return layout;
}

plates::Settings ExclaPlatesProcessor::readSettings() const
{
    plates::Settings s;
    auto idx = [] (const std::atomic<float>* p) { return juce::roundToInt (p->load()); };
    s.inDb = pIn->load(); s.plate = idx (pPlate); s.damper = pDamper->load(); s.bassCut = idx (pBassCut);
    s.trebleDb = pTreble->load(); s.eqOn = pEqOn->load() > 0.5f; s.predelayMs = pPredelay->load(); s.drive = pDrive->load();
    s.mix = pMix->load(); s.analog = pAnalog->load(); s.outLDb = pOutL->load(); s.outRDb = pOutR->load();
    s.collapse = pCollapse->load() > 0.5f; s.bypassed = isBypassed();
    return s;
}

void ExclaPlatesProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
}

void ExclaPlatesProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
    const float g = pIn->load() <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (pIn->load());
    for (int c = 0; c < 2; ++c) storeMax (inPeak[(size_t) c], buffer.getMagnitude (juce::jmin (c, ch - 1), 0, n) * g);
    engine.setSettings (readSettings());
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    for (int c = 0; c < 2; ++c) storeMax (outPeak[(size_t) c], buffer.getMagnitude (juce::jmin (c, ch - 1), 0, n));
}

//==============================================================================
const juce::StringArray& ExclaPlatesProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Vocal Plate", "Snare Plate", "Long Ballad", "Dark Plate", "Bright Air",
                                       "Short Drum Plate", "Vintage Drive", "Sixties Send", "Mono Plate" };
    return n;
}

void ExclaPlatesProcessor::presetValues (int index)
{
    using namespace PlIDs;
    switch (index)
    {
        case 1: setParam (plate, 0.0f); setParam (damper, 3.0f); setParam (predelay, 40.0f); setParam (bassCut, 1.0f); setParam (treble, 2.0f); setParam (mix, 25.0f); break;
        case 2: setParam (plate, 2.0f); setParam (damper, 3.0f); setParam (bassCut, 2.0f); setParam (treble, 3.0f); setParam (mix, 30.0f); break;
        case 3: setParam (plate, 0.0f); setParam (damper, 8.0f); setParam (predelay, 60.0f); setParam (bassCut, 1.0f); setParam (mix, 25.0f); break;
        case 4: setParam (plate, 1.0f); setParam (damper, 5.0f); setParam (treble, -4.0f); setParam (mix, 30.0f); break;
        case 5: setParam (plate, 3.0f); setParam (damper, 6.0f); setParam (treble, 5.0f); setParam (predelay, 25.0f); setParam (mix, 25.0f); break;
        case 6: setParam (plate, 2.0f); setParam (damper, 1.0f); setParam (bassCut, 1.0f); setParam (mix, 20.0f); break;
        case 7: setParam (plate, 1.0f); setParam (damper, 4.0f); setParam (drive, 45.0f); setParam (analog, 30.0f); setParam (mix, 30.0f); break;
        case 8: setParam (plate, 0.0f); setParam (damper, 4.0f); setParam (bassCut, 1.0f); setParam (predelay, 20.0f); break;
        case 9: setParam (plate, 0.0f); setParam (damper, 4.0f); setParam (collapse, 1.0f); setParam (mix, 30.0f); break;
        default: break; // Default: the parameter defaults (100 % wet, for an aux return)
    }
}

juce::AudioProcessorEditor* ExclaPlatesProcessor::createEditor() { return new ExclaPlatesEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaPlatesProcessor(); }
