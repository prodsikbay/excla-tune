#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

namespace
{
    juce::String noiseText (float v, int)
    {
        if (v <= 0.001f) return "Off";
        if (v >= 0.999f) return "Orig";
        return juce::String (-exciter::Tuning::kNoiseRangeDb * (1.0f - v), 1) + " dB";
    }
    float noiseFromText (const juce::String& t)
    {
        const auto s = t.trim().toLowerCase();
        if (s.startsWith ("off")) return 0.0f;
        if (s.startsWith ("orig")) return 1.0f;
        const float db = -std::abs (s.retainCharacters ("0123456789.").getFloatValue());
        return juce::jlimit (0.0f, 1.0f, 1.0f + db / exciter::Tuning::kNoiseRangeDb);
    }
}

ExclaExciterProcessor::ExclaExciterProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_EXCITER", 0.62f, 0.4f, 1.0f, false, ExciterIDs::power })
{
    pMode   = raw (ExciterIDs::mode);
    pAxMix  = raw (ExciterIDs::axMix);
    pInput  = raw (ExciterIDs::input);
    pOutput = raw (ExciterIDs::output);
    pAnalog = raw (ExciterIDs::analog);
    pNoise  = raw (ExciterIDs::noise);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaExciterProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ExciterIDs::mode, 1 }, "Mode", StringArray { "BP", "MIX1", "MIX2", "AX" }, 1));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ExciterIDs::axMix, 1 }, "AX Mix", NormalisableRange<float> (0.0f, 10.0f, 0.01f), 6.0f,
        fmt::numAttr (2)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ExciterIDs::input, 1 }, "Input", NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, fmt::dbAttr()));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ExciterIDs::output, 1 }, "Output", NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, fmt::dbAttr()));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ExciterIDs::meter, 1 }, "Meter", StringArray { "IN", "OUT", "AX" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ExciterIDs::analog, 1 }, "Analog", StringArray { "Off", "50 Hz", "60 Hz" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ExciterIDs::noise, 1 }, "Noise", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.75f,
        AudioParameterFloatAttributes().withStringFromValueFunction (noiseText).withValueFromStringFunction (noiseFromText)));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ExciterIDs::power, 1 }, "Bypass", false));
    return layout;
}

exciter::Settings ExclaExciterProcessor::readSettings() const
{
    exciter::Settings s;
    s.mode = (exciter::Mode) juce::jlimit (0, 3, juce::roundToInt (pMode->load()));
    s.axMix = pAxMix->load();
    s.inputDb = pInput->load();
    s.outputDb = pOutput->load();
    s.analog = juce::jlimit (0, 2, juce::roundToInt (pAnalog->load()));
    s.noise = pNoise->load();
    s.bypassed = isBypassed();
    return s;
}

void ExclaExciterProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
}

void ExclaExciterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = prepareBuffer (buffer);
    if (n == 0) return;
    if (ch != preparedChannels) { preparedChannels = ch; engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch); }
    engine.setSettings (readSettings());
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    vuIn.add (engine.levelIn());
    vuOut.add (engine.levelOut());
    vuAx.add (engine.levelAx());
    storeMax (outPeak, buffer.getMagnitude (0, n));
}

//==============================================================================
const juce::StringArray& ExclaExciterProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Vocal Air", "Vocal Presence", "Acoustic Sparkle", "Drum Overheads",
                                       "Snare Crack", "Bass Definition", "Mix Sheen", "Vintage Edge", "Aux Send (AX)" };
    return n;
}

void ExclaExciterProcessor::presetValues (int index)
{
    struct P { int mode; float ax, in, out; int analog; float noise; };
    static const P presets[] = {
        { 1, 6.0f,  0.0f,  0.0f, 0, 0.75f },  // Default
        { 1, 7.8f,  0.0f, -1.0f, 0, 0.75f },  // Vocal Air
        { 2, 4.2f,  0.0f, -0.5f, 0, 0.75f },  // Vocal Presence
        { 1, 6.8f,  0.0f, -0.5f, 0, 0.75f },  // Acoustic Sparkle
        { 1, 5.0f,  0.0f, -0.5f, 0, 0.75f },  // Drum Overheads
        { 2, 7.6f,  0.0f, -2.5f, 0, 0.75f },  // Snare Crack
        { 1, 8.5f,  3.0f, -2.5f, 0, 0.75f },  // Bass Definition (drive the sidechain a little)
        { 1, 3.5f,  0.0f, -0.3f, 0, 0.75f },  // Mix Sheen
        { 2, 8.6f,  0.0f, -3.5f, 2, 0.70f },  // Vintage Edge (with the hardware's hum and hiss)
        { 3, 6.0f,  0.0f,  0.0f, 0, 0.75f },  // Aux Send (AX)
    };
    const auto& p = presets[juce::jlimit (0, (int) std::size (presets) - 1, index)];
    setParam (ExciterIDs::mode, (float) p.mode);
    setParam (ExciterIDs::axMix, p.ax);
    setParam (ExciterIDs::input, p.in);
    setParam (ExciterIDs::output, p.out);
    setParam (ExciterIDs::analog, (float) p.analog);
    setParam (ExciterIDs::noise, p.noise);
}

juce::AudioProcessorEditor* ExclaExciterProcessor::createEditor() { return new ExclaExciterEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaExciterProcessor(); }
