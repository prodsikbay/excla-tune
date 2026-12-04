#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String dbText (float v, int) { return juce::String (v, 1) + " dB"; }
}

ExclaEsserProcessor::ExclaEsserProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EXCLA_ESSER", createLayout())
{
    pThr     = apvts.getRawParameterValue (EsserIDs::threshold);
    pAtten   = apvts.getRawParameterValue (EsserIDs::atten);
    pFreq    = apvts.getRawParameterValue (EsserIDs::frequency);
    pMode    = apvts.getRawParameterValue (EsserIDs::mode);
    pFilter  = apvts.getRawParameterValue (EsserIDs::filter);
    pSlope   = apvts.getRawParameterValue (EsserIDs::slope);
    pMonitor = apvts.getRawParameterValue (EsserIDs::monitor);
    pOutput  = apvts.getRawParameterValue (EsserIDs::output);
    pBypass  = apvts.getRawParameterValue (EsserIDs::bypass);
    bypassParam = apvts.getParameter (EsserIDs::bypass);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaEsserProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { EsserIDs::threshold, 1 }, "Threshold",
        NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -30.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { EsserIDs::atten, 1 }, "Atten",
        NormalisableRange<float> (0.0f, 40.0f, 0.1f), 12.0f,
        AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return (v > 0.04f ? "-" : "") + String (v, 1) + " dB"; })
            .withValueFromStringFunction ([] (const String& t) { return std::abs (t.retainCharacters ("0123456789.-").getFloatValue()); })));

    NormalisableRange<float> freqRange (1000.0f, 16000.0f, 1.0f);
    freqRange.setSkewForCentre (4000.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { EsserIDs::frequency, 1 }, "Frequency", freqRange, 5506.0f,
        AudioParameterFloatAttributes().withLabel ("Hz")
            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " Hz"; })
            .withValueFromStringFunction ([] (const String& t)
            {
                const auto s = t.trim().toLowerCase();
                const float v = s.retainCharacters ("0123456789.").getFloatValue();
                return s.containsChar ('k') ? v * 1000.0f : v;
            })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EsserIDs::mode, 1 }, "Audio", StringArray { "Split", "Broadband" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EsserIDs::filter, 1 }, "Sidechain", StringArray { "Highpass", "Bandpass" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EsserIDs::slope, 1 }, "Sidechain Slope", StringArray { "12 dB/oct", "24 dB/oct" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EsserIDs::monitor, 1 }, "Monitor", StringArray { "Audio", "S-Chain" }, 0));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { EsserIDs::output, 1 }, "Output",
        NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText)));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { EsserIDs::bypass, 1 }, "Bypass", false));
    return layout;
}

excla::esser::Settings ExclaEsserProcessor::readSettings() const
{
    excla::esser::Settings s;
    s.thresholdDb = pThr->load();
    s.attenDb = pAtten->load();
    s.freqHz = pFreq->load();
    s.split = pMode->load() < 0.5f;
    s.bandpass = pFilter->load() > 0.5f;
    s.steep = pSlope->load() > 0.5f;
    s.monitorSidechain = pMonitor->load() > 0.5f;
    s.outputDb = pOutput->load();
    s.bypassed = pBypass->load() > 0.5f;
    return s;
}

bool ExclaEsserProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void ExclaEsserProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumInputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
    monoScratch.assign ((size_t) juce::jmax (512, samplesPerBlock), 0.0f);
    setLatencySamples (excla::esser::Engine::latencySamples());
}

void ExclaEsserProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    for (int c = numIn; c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0 || numIn == 0) return;

    const int ch = juce::jlimit (1, 2, numIn);
    if (ch != preparedChannels) { preparedChannels = ch; engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch); }
    engine.setSettings (readSettings());

    // feed the analyzer with the incoming (pre-processing) signal
    for (int pos = 0; pos < n;)
    {
        const int chunk = juce::jmin (n - pos, (int) monoScratch.size());
        const float* l = buffer.getReadPointer (0, pos);
        const float* r = ch > 1 ? buffer.getReadPointer (1, pos) : l;
        for (int i = 0; i < chunk; ++i) monoScratch[(size_t) i] = 0.5f * (l[i] + r[i]);
        const auto scope = fifo.write (chunk);
        if (scope.blockSize1 > 0) std::copy_n (monoScratch.data(), scope.blockSize1, fifoData.data() + scope.startIndex1);
        if (scope.blockSize2 > 0) std::copy_n (monoScratch.data() + scope.blockSize1, scope.blockSize2, fifoData.data() + scope.startIndex2);
        pos += chunk;
    }

    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);

    storeMax (inPeak, engine.takeInputPeak());
    storeMax (outPeak, engine.takeOutputPeak());
    storeMax (grPeak, engine.takeGainReductionPeak());
}

int ExclaEsserProcessor::readAnalyzer (float* dest, int maxSamples)
{
    const auto scope = fifo.read (juce::jmin (maxSamples, fifo.getNumReady()));
    if (scope.blockSize1 > 0) std::copy_n (fifoData.data() + scope.startIndex1, scope.blockSize1, dest);
    if (scope.blockSize2 > 0) std::copy_n (fifoData.data() + scope.startIndex2, scope.blockSize2, dest + scope.blockSize1);
    return scope.blockSize1 + scope.blockSize2;
}

//==============================================================================
const juce::StringArray& ExclaEsserProcessor::presetNames()
{
    static const juce::StringArray n { "Default", "Male Ess", "Male Shh", "Female Ess", "Female Shh",
                                       "Gentle", "Aggressive", "Broadband Smooth" };
    return n;
}

void ExclaEsserProcessor::applyPreset (int index)
{
    struct P { float thr, atten, freq; int mode, filter, slope; };
    // starting points modelled on the classic de-esser presets (male/female ess and shh frequencies)
    static const P presets[] = {
        { -30.0f, 12.0f, 5506.0f, 0, 0, 1 },  // Default
        { -30.0f, 12.0f, 4500.0f, 0, 1, 1 },  // Male Ess
        { -30.0f, 12.0f, 3385.0f, 0, 1, 1 },  // Male Shh
        { -30.0f, 12.0f, 6779.0f, 0, 1, 1 },  // Female Ess
        { -30.0f, 12.0f, 5077.0f, 0, 1, 1 },  // Female Shh
        { -24.0f,  6.0f, 6000.0f, 0, 0, 1 },  // Gentle
        { -40.0f, 20.0f, 5000.0f, 0, 0, 1 },  // Aggressive
        { -30.0f,  8.0f, 6000.0f, 1, 0, 1 },  // Broadband Smooth
    };
    index = juce::jlimit (0, (int) std::size (presets) - 1, index);
    const auto& p = presets[index];
    auto set = [this] (const char* id, float v)
    {
        auto* prm = apvts.getParameter (id);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    };
    set (EsserIDs::threshold, p.thr);
    set (EsserIDs::atten, p.atten);
    set (EsserIDs::frequency, p.freq);
    set (EsserIDs::mode, (float) p.mode);
    set (EsserIDs::filter, (float) p.filter);
    set (EsserIDs::slope, (float) p.slope);
    set (EsserIDs::monitor, 0.0f);
    set (EsserIDs::output, 0.0f);
    presetIndex = index;
}

//==============================================================================
void ExclaEsserProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", presetIndex.load(), nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void ExclaEsserProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.hasType (apvts.state.getType())) return;
        presetIndex = juce::jlimit (0, presetNames().size() - 1, (int) tree.getProperty ("preset", 0));
        uiScale = juce::jlimit (0.6f, 1.5f, (float) (double) tree.getProperty ("uiScale", 0.85));
        apvts.replaceState (tree);
    }
}

juce::AudioProcessorEditor* ExclaEsserProcessor::createEditor() { return new ExclaEsserEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaEsserProcessor(); }
