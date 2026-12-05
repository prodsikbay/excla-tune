#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaNS1Processor::ExclaNS1Processor()
    : ProcessorBase (createLayout(), { "EXCLA_NS1", 0.5f, 0.35f, 1.0f, false, NsIDs::power })
{
    pAmount = raw (NsIDs::amount);
    engine.prepare (48000.0, 2);
    setLatencySamples (engine.latency());
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaNS1Processor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { NsIDs::amount, 1 }, "Suppression",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, fmt::numAttr (1)));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { NsIDs::power, 1 }, "Bypass", false));
    return layout;
}

ns1::Settings ExclaNS1Processor::readSettings() const
{
    ns1::Settings s;
    s.amount = pAmount->load();
    s.bypassed = isBypassed();
    return s;
}

void ExclaNS1Processor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
    setLatencySamples (engine.latency());
}

void ExclaNS1Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
const juce::StringArray& ExclaNS1Processor::presetNames() const
{
    static const juce::StringArray n { "Default", "Gentle", "Light Clean", "Vocal Booth", "Podcast", "Home Mic",
                                       "Noisy Room", "Fan & AC", "Heavy", "Maximum" };
    return n;
}

void ExclaNS1Processor::presetValues (int index)
{
    static constexpr float amounts[] = { 0.0f, 15.0f, 25.0f, 35.0f, 45.0f, 55.0f, 65.0f, 75.0f, 85.0f, 100.0f };
    if (index > 0 && index < 10) setParam (NsIDs::amount, amounts[index]);   // Default: the parameter defaults
}

juce::AudioProcessorEditor* ExclaNS1Processor::createEditor() { return new ExclaNS1Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaNS1Processor(); }
