#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaAirProcessor::ExclaAirProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_AIR", 0.6f, 0.35f, 1.0f, false, AirIDs::power })
{
    pMid = raw (AirIDs::mid); pHigh = raw (AirIDs::high); pTrim = raw (AirIDs::trim);
    engine.setSettings (readSettings());
    engine.prepare (48000.0, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaAirProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { AirIDs::mid, 1 }, "Mid Air",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f, fmt::numAttr (1)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { AirIDs::high, 1 }, "High Air",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f, fmt::numAttr (1)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { AirIDs::trim, 1 }, "Trim",
                                                       NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, fmt::dbAttr()));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { AirIDs::link, 1 }, "Link", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { AirIDs::power, 1 }, "Bypass", false));
    return layout;
}

air::Settings ExclaAirProcessor::readSettings() const
{
    air::Settings s;
    s.mid = pMid->load(); s.high = pHigh->load(); s.trimDb = pTrim->load();
    s.bypassed = isBypassed();
    return s;
}

void ExclaAirProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
}

void ExclaAirProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
const juce::StringArray& ExclaAirProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Vocal Air", "Vocal Presence", "Rap Vocal", "Bright Mix", "Master Sheen",
                                       "Drum Snap", "Acoustic", "Pads and Keys", "Max Air" };
    return n;
}

void ExclaAirProcessor::presetValues (int index)
{
    struct P { float mid, high, trim; };
    static constexpr P p[] = { { 35.0f, 35.0f, 0.0f }, { 30.0f, 55.0f, -0.5f }, { 55.0f, 25.0f, -0.5f }, { 45.0f, 45.0f, -1.0f },
                               { 20.0f, 30.0f, -0.5f }, { 12.0f, 22.0f, -0.3f }, { 45.0f, 30.0f, -1.0f }, { 25.0f, 40.0f, -0.5f },
                               { 15.0f, 45.0f, -0.5f }, { 70.0f, 80.0f, -2.0f } };
    if (index > 0 && index < 10)   // Default: the parameter defaults
    {
        setParam (AirIDs::mid, p[index].mid); setParam (AirIDs::high, p[index].high); setParam (AirIDs::trim, p[index].trim);
    }
}

juce::AudioProcessorEditor* ExclaAirProcessor::createEditor() { return new ExclaAirEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaAirProcessor(); }
