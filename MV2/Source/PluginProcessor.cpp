#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaMV2Processor::ExclaMV2Processor()
    : ProcessorBase (createLayout(), { "EXCLA_MV2", 0.5f, 0.35f, 1.0f, false, MvIDs::power })
{
    pLow = raw (MvIDs::low); pHigh = raw (MvIDs::high); pOut = raw (MvIDs::out);
    engine.prepare (48000.0, 2);
    setLatencySamples (engine.latency());
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaMV2Processor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { MvIDs::low, 1 }, "Low Level",
                                                       NormalisableRange<float> (0.0f, 48.0f, 0.1f), 0.0f, fmt::numAttr (1)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { MvIDs::high, 1 }, "High Level",
                                                       NormalisableRange<float> (-48.0f, 0.0f, 0.1f), 0.0f, fmt::dbAttr()));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { MvIDs::out, 1 }, "Output",
                                                       NormalisableRange<float> (-48.0f, 0.0f, 0.1f), 0.0f, fmt::dbAttr()));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { MvIDs::power, 1 }, "Bypass", false));
    return layout;
}

mv2::Settings ExclaMV2Processor::readSettings() const
{
    mv2::Settings s;
    s.low = pLow->load(); s.high = pHigh->load(); s.out = pOut->load();
    s.bypassed = isBypassed();
    return s;
}

void ExclaMV2Processor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
    setLatencySamples (engine.latency());
}

void ExclaMV2Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
    storeMax (outPeak, engine.outPeak.load());
}

//==============================================================================
const juce::StringArray& ExclaMV2Processor::presetNames() const
{
    static const juce::StringArray n { "Default", "Vocal Lift", "Rap Vocal", "Podcast", "Thick Vox", "Breath Up",
                                       "Drum Bus", "Bass Even", "Loud Mix", "Glue" };
    return n;
}

void ExclaMV2Processor::presetValues (int index)
{
    struct P { float low, high, out; };
    static constexpr P p[] = { { 0.0f, 0.0f, 0.0f }, { 12.0f, -12.0f, 0.0f }, { 18.0f, -20.0f, -1.0f }, { 24.0f, -18.0f, -1.0f },
                               { 10.0f, -24.0f, -1.0f }, { 30.0f, -10.0f, -2.0f }, { 16.0f, -30.0f, -2.0f }, { 8.0f, -20.0f, -1.0f },
                               { 6.0f, -10.0f, -0.3f }, { 6.0f, -8.0f, 0.0f } };
    if (index > 0 && index < 10)   // Default: the parameter defaults
    {
        setParam (MvIDs::low, p[index].low); setParam (MvIDs::high, p[index].high); setParam (MvIDs::out, p[index].out);
    }
}

juce::AudioProcessorEditor* ExclaMV2Processor::createEditor() { return new ExclaMV2Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaMV2Processor(); }
