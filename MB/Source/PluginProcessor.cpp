#include "PluginProcessor.h"
#include "PluginEditor.h"

using excla::mb::kBands;

namespace
{
    juce::String dbText (float v, int) { return juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; }
    float dbFromText (const juce::String& t) { return t.retainCharacters ("0123456789.-+").getFloatValue(); }

    juce::String freqText (float f, int)
    {
        if (f < 1000.0f) return juce::String (juce::roundToInt (f)) + " Hz";
        if (f < 10000.0f) return juce::String (f / 1000.0f, 2) + " kHz";
        return juce::String (f / 1000.0f, 1) + " kHz";
    }
    float freqFromText (const juce::String& t)
    {
        const auto s = t.trim().toLowerCase();
        const float v = s.retainCharacters ("0123456789.").getFloatValue();
        return s.containsChar ('k') ? v * 1000.0f : v;
    }
    juce::String msText (float v, int)
    {
        if (v < 100.0f) return juce::String (v, 1) + " ms";
        if (v < 1000.0f) return juce::String (juce::roundToInt (v)) + " ms";
        return juce::String (v / 1000.0f, 2) + " s";
    }
    float msFromText (const juce::String& t)
    {
        const auto s = t.trim().toLowerCase();
        const float v = s.retainCharacters ("0123456789.").getFloatValue();
        return s.endsWith ("s") && ! s.endsWith ("ms") ? v * 1000.0f : v;
    }

    // logarithmic range; values snap to a fine grid so saved settings restore exactly
    juce::NormalisableRange<float> logRange (float lo, float hi, float grid)
    {
        return { lo, hi,
                 [] (float s, float e, float p) { return s * std::pow (e / s, p); },
                 [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
                 [grid] (float s, float e, float v) { return juce::jlimit (s, e, std::round (v / grid) * grid); } };
    }

    // threshold: -60 .. 0 dB on the left half of the knob, 0 .. +12 dB on the right (0 dB points straight up)
    juce::NormalisableRange<float> threshRange()
    {
        return { -60.0f, 12.0f,
                 [] (float, float, float p) { return p < 0.5f ? -60.0f + p * 120.0f : (p - 0.5f) * 24.0f; },
                 [] (float, float, float v) { return v < 0.0f ? (v + 60.0f) / 120.0f : 0.5f + v / 24.0f; },
                 [] (float s, float e, float v) { return juce::jlimit (s, e, std::round (v * 10.0f) / 10.0f); } };
    }

    // the design's starting point
    constexpr float kFreq[kBands]    = { 92.0f, 250.0f, 1000.0f, 2500.0f, 5000.0f, 11000.0f };
    constexpr float kAttack[kBands]  = { 16.0f, 34.9f, 16.0f, 5.0f, 2.0f, 16.0f };
    constexpr float kRelease[kBands] = { 160.0f, 40.3f, 25.0f, 10.0f, 5.0f, 160.0f };
}

ExclaMBProcessor::ExclaMBProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EXCLA_MB", createLayout())
{
    for (int b = 0; b < kBands; ++b)
    {
        auto& p = bp[(size_t) b];
        auto get = [this, b] (const char* name) { return apvts.getRawParameterValue (MBIDs::band (b, name)); };
        p.on = get (MBIDs::on); p.freq = get (MBIDs::freq); p.q = get (MBIDs::q);
        p.thresh = get (MBIDs::thresh); p.gain = get (MBIDs::gain); p.range = get (MBIDs::range);
        p.attack = get (MBIDs::attack); p.release = get (MBIDs::release);
        p.solo = get (MBIDs::solo); p.bypass = get (MBIDs::bypass);
    }
    pMode   = apvts.getRawParameterValue (MBIDs::mode);
    pDetect = apvts.getRawParameterValue (MBIDs::detect);
    pKnee   = apvts.getRawParameterValue (MBIDs::knee);
    pOutput = apvts.getRawParameterValue (MBIDs::output);
    pMix    = apvts.getRawParameterValue (MBIDs::mix);
    pBypass = apvts.getRawParameterValue (MBIDs::power);
    bypassParam = apvts.getParameter (MBIDs::power);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaMBProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    for (int b = 0; b < kBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";
        auto id = [b] (const char* name) { return ParameterID { MBIDs::band (b, name), 1 }; };
        auto group = std::make_unique<AudioProcessorParameterGroup> ("band" + String (b + 1), "Band " + String (b + 1), "|");
        group->addChild (std::make_unique<AudioParameterBool> (id (MBIDs::on), n + "On", true));
        group->addChild (std::make_unique<AudioParameterFloat> (id (MBIDs::freq), n + "Freq", logRange (16.0f, 20000.0f, 0.01f), kFreq[b],
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (freqText).withValueFromStringFunction (freqFromText)));
        group->addChild (std::make_unique<AudioParameterFloat> (id (MBIDs::q), n + "Q", logRange (0.1f, 20.0f, 0.001f), 1.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2); })));
        group->addChild (std::make_unique<AudioParameterFloat> (id (MBIDs::thresh), n + "Threshold", threshRange(), 0.0f,
            AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText).withValueFromStringFunction (dbFromText)));
        group->addChild (std::make_unique<AudioParameterFloat> (id (MBIDs::gain), n + "Gain", NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f,
            AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText).withValueFromStringFunction (dbFromText)));
        group->addChild (std::make_unique<AudioParameterFloat> (id (MBIDs::range), n + "Range", NormalisableRange<float> (-24.0f, 18.0f, 0.1f), -8.0f,
            AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText).withValueFromStringFunction (dbFromText)));
        group->addChild (std::make_unique<AudioParameterFloat> (id (MBIDs::attack), n + "Attack", logRange (0.5f, 500.0f, 0.001f), kAttack[b],
            AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText).withValueFromStringFunction (msFromText)));
        group->addChild (std::make_unique<AudioParameterFloat> (id (MBIDs::release), n + "Release", logRange (5.0f, 5000.0f, 0.01f), kRelease[b],
            AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText).withValueFromStringFunction (msFromText)));
        group->addChild (std::make_unique<AudioParameterBool> (id (MBIDs::solo), n + "Solo", false));
        group->addChild (std::make_unique<AudioParameterBool> (id (MBIDs::bypass), n + "Bypass", false));
        layout.add (std::move (group));
    }

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { MBIDs::mode, 1 }, "Mode", StringArray { "Multiband", "Wideband" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { MBIDs::detect, 1 }, "Detect", StringArray { "RMS", "Peak" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { MBIDs::knee, 1 }, "Knee", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { MBIDs::output, 1 }, "Output", NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText).withValueFromStringFunction (dbFromText)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { MBIDs::mix, 1 }, "Mix", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { MBIDs::power, 1 }, "Bypass", false));
    return layout;
}

excla::mb::Settings ExclaMBProcessor::readSettings() const
{
    excla::mb::Settings s;
    for (int b = 0; b < kBands; ++b)
    {
        const auto& p = bp[(size_t) b];
        auto& d = s.band[(size_t) b];
        d.on = p.on->load() > 0.5f;
        d.freq = p.freq->load();
        d.q = p.q->load();
        d.threshDb = p.thresh->load();
        d.gainDb = p.gain->load();
        d.rangeDb = p.range->load();
        d.attackMs = p.attack->load();
        d.releaseMs = p.release->load();
        d.solo = p.solo->load() > 0.5f;
        d.bypass = p.bypass->load() > 0.5f;
    }
    s.wideband = pMode->load() > 0.5f;
    s.peak = pDetect->load() > 0.5f;
    s.knee = pKnee->load();
    s.outputDb = pOutput->load();
    s.mix = pMix->load() / 100.0f;
    s.bypassed = pBypass->load() > 0.5f;
    return s;
}

bool ExclaMBProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void ExclaMBProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumInputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
    monoScratch.assign ((size_t) juce::jmax (512, samplesPerBlock), 0.0f);
    setLatencySamples (excla::mb::Engine::latencySamples());
}

void ExclaMBProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    for (int c = numIn; c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0 || numIn == 0) return;

    const int ch = juce::jlimit (1, 2, numIn);
    if (ch != preparedChannels) { preparedChannels = ch; engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch); }
    engine.setSettings (readSettings());

    // feed the analyzer with the incoming signal
    if (monoScratch.empty()) monoScratch.assign (512, 0.0f);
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
    storeMax (outPeak[0], engine.takeOutputPeak (0));
    storeMax (outPeak[1], ch > 1 ? engine.takeOutputPeak (1) : outPeak[0].load());
    for (int b = 0; b < kBands; ++b) bandChange[(size_t) b].store (engine.gainChangeDb (b));
}

int ExclaMBProcessor::readAnalyzer (float* dest, int maxSamples)
{
    const auto scope = fifo.read (juce::jmin (maxSamples, fifo.getNumReady()));
    if (scope.blockSize1 > 0) std::copy_n (fifoData.data() + scope.startIndex1, scope.blockSize1, dest);
    if (scope.blockSize2 > 0) std::copy_n (fifoData.data() + scope.startIndex2, scope.blockSize2, dest + scope.blockSize1);
    return scope.blockSize1 + scope.blockSize2;
}

//==============================================================================
const juce::StringArray& ExclaMBProcessor::presetNames()
{
    static const juce::StringArray n { "Default", "Master Glue", "Mix Bus Control", "Vocal Smoother", "De-Esser",
                                       "Bass Tamer", "Drum Punch", "Harshness Control" };
    return n;
}

void ExclaMBProcessor::applyPreset (int index)
{
    struct B { bool on; float freq, q, thr, range, att, rel; };
    struct P { B band[kBands]; int mode, detect; float knee; };
    // starting points: thresholds are the band's own level (RMS), so they sit well below 0 dBFS
    static const P presets[] = {
        { { { true, 92, 1, 0, -8, 16, 160 }, { true, 250, 1, 0, -8, 34.9f, 40.3f }, { true, 1000, 1, 0, -8, 16, 25 },
            { true, 2500, 1, 0, -8, 5, 10 }, { true, 5000, 1, 0, -8, 2, 5 }, { true, 11000, 1, 0, -8, 16, 160 } }, 0, 0, 0.5f },   // Default
        { { { true, 80, 1, -26, -3, 30, 250 }, { true, 250, 1, -28, -3, 25, 200 }, { true, 1000, 1, -30, -3, 20, 150 },
            { true, 2500, 1, -32, -3, 15, 120 }, { true, 5000, 1, -36, -3, 10, 100 }, { true, 11000, 1, -40, -3, 10, 100 } }, 0, 0, 0.7f }, // Master Glue
        { { { true, 90, 1, -22, -4, 20, 200 }, { true, 250, 1, -24, -4, 15, 150 }, { true, 1000, 1, -26, -4, 12, 120 },
            { true, 2500, 1, -28, -4, 8, 100 }, { true, 5000, 1, -32, -4, 5, 80 }, { true, 11000, 1, -36, -4, 5, 80 } }, 0, 0, 0.5f },     // Mix Bus Control
        { { { true, 150, 1, -32, -4, 20, 150 }, { true, 320, 1.2f, -34, -4, 15, 100 }, { false, 1000, 1, 0, -8, 16, 25 },
            { true, 2800, 1.5f, -36, -5, 5, 60 }, { true, 6500, 2, -40, -8, 1, 40 }, { true, 12000, 1, -44, -3, 5, 80 } }, 0, 0, 0.5f },  // Vocal Smoother
        { { { false, 92, 1, 0, -8, 16, 160 }, { false, 250, 1, 0, -8, 34.9f, 40.3f }, { false, 1000, 1, 0, -8, 16, 25 },
            { false, 2500, 1, 0, -8, 5, 10 }, { true, 6500, 2.5f, -38, -10, 0.5f, 40 }, { false, 11000, 1, 0, -8, 16, 160 } }, 0, 1, 0.3f }, // De-Esser
        { { { true, 80, 1, -26, -6, 20, 150 }, { true, 200, 1.2f, -28, -4, 15, 100 }, { false, 1000, 1, 0, -8, 16, 25 },
            { false, 2500, 1, 0, -8, 5, 10 }, { false, 5000, 1, 0, -8, 2, 5 }, { false, 11000, 1, 0, -8, 16, 160 } }, 0, 0, 0.5f },      // Bass Tamer
        { { { true, 60, 1, -30, 4, 2, 80 }, { true, 300, 1, -30, -4, 10, 100 }, { true, 1500, 0.8f, -34, 3, 1, 60 },
            { false, 2500, 1, 0, -8, 5, 10 }, { false, 5000, 1, 0, -8, 2, 5 }, { true, 9000, 1, -40, 3, 1, 60 } }, 0, 1, 0.4f },          // Drum Punch
        { { { false, 92, 1, 0, -8, 16, 160 }, { false, 250, 1, 0, -8, 34.9f, 40.3f }, { false, 1000, 1, 0, -8, 16, 25 },
            { true, 3000, 1.4f, -34, -6, 3, 50 }, { true, 5500, 1.4f, -38, -5, 2, 40 }, { false, 11000, 1, 0, -8, 16, 160 } }, 0, 0, 0.5f }, // Harshness Control
    };
    index = juce::jlimit (0, (int) std::size (presets) - 1, index);
    const auto& p = presets[index];
    auto set = [this] (const juce::String& id, float v)
    {
        auto* prm = apvts.getParameter (id);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    };
    for (int b = 0; b < kBands; ++b)
    {
        const auto& d = p.band[b];
        set (MBIDs::band (b, MBIDs::on), d.on ? 1.0f : 0.0f);
        set (MBIDs::band (b, MBIDs::freq), d.freq);
        set (MBIDs::band (b, MBIDs::q), d.q);
        set (MBIDs::band (b, MBIDs::thresh), d.thr);
        set (MBIDs::band (b, MBIDs::gain), 0.0f);
        set (MBIDs::band (b, MBIDs::range), d.range);
        set (MBIDs::band (b, MBIDs::attack), d.att);
        set (MBIDs::band (b, MBIDs::release), d.rel);
        set (MBIDs::band (b, MBIDs::solo), 0.0f);
        set (MBIDs::band (b, MBIDs::bypass), 0.0f);
    }
    set (MBIDs::mode, (float) p.mode);
    set (MBIDs::detect, (float) p.detect);
    set (MBIDs::knee, p.knee);
    set (MBIDs::output, 0.0f);
    set (MBIDs::mix, 100.0f);
    presetIndex = index;
}

//==============================================================================
void ExclaMBProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", presetIndex.load(), nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    state.setProperty ("selectedBand", selectedBand, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void ExclaMBProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.hasType (apvts.state.getType())) return;
        presetIndex = juce::jlimit (0, presetNames().size() - 1, (int) tree.getProperty ("preset", 0));
        uiScale = juce::jlimit (0.45f, 1.0f, (float) (double) tree.getProperty ("uiScale", 0.62));
        selectedBand = juce::jlimit (0, kBands - 1, (int) tree.getProperty ("selectedBand", 2));
        apvts.replaceState (tree);
    }
}

juce::AudioProcessorEditor* ExclaMBProcessor::createEditor() { return new ExclaMBEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaMBProcessor(); }
