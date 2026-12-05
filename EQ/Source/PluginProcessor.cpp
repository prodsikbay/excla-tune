#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

namespace
{
    constexpr float kFreqs[eq::kBands] = { 92.0f, 250.0f, 1000.0f, 2500.0f, 5000.0f, 11000.0f };
    constexpr int kTypes[eq::kBands] = { eq::LowShelf, eq::Bell, eq::Bell, eq::Bell, eq::Bell, eq::HighShelf };

    juce::String toText (const std::vector<float>& v)
    {
        juce::StringArray a;
        for (float x : v) a.add (juce::String (x, 6));
        return a.joinIntoString (",");
    }
    std::vector<float> fromText (const juce::String& t)
    {
        std::vector<float> v;
        if (t.isEmpty()) return v;
        for (const auto& s : juce::StringArray::fromTokens (t, ",", "")) v.push_back (juce::jlimit (0.0f, 1.0f, s.getFloatValue()));
        return v;
    }
}

ExclaEQProcessor::ExclaEQProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_EQ", 0.6f, 0.4f, 1.0f, false, EqIDs::power })
{
    for (int b = 0; b < eq::kBands; ++b)
    {
        auto r = [this, b] (const char* w) { auto* p = apvts.getRawParameterValue (EqIDs::band (b, w)); jassert (p != nullptr); return p; };
        bp[(size_t) b] = { r ("on"), r ("type"), r ("freq"), r ("gain"), r ("q"), r ("slope"), r ("place") };
    }
    pOut = raw (EqIDs::output); pScale = raw (EqIDs::scale); pAuto = raw (EqIDs::autoGain);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID() != EqIDs::power) tracked.push_back (rp);
    engine.setSettings (readSettings());
    engine.prepare (48000.0, 2);
    resetHistory();
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaEQProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const StringArray types { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt Shelf" };
    StringArray slopes;
    for (int s : eq::kSlopes) slopes.add (String (s) + " dB/oct");
    const StringArray places { "Stereo", "Mid", "Side", "Left", "Right" };
    for (int b = 0; b < eq::kBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { EqIDs::band (b, "on"), 1 }, n + "On", true));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EqIDs::band (b, "type"), 1 }, n + "Shape", types, kTypes[b]));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { EqIDs::band (b, "freq"), 1 }, n + "Freq", fmt::logRange (10.0f, 30000.0f, 0.1f), kFreqs[b], fmt::hzAttr()));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { EqIDs::band (b, "gain"), 1 }, n + "Gain", NormalisableRange<float> (-30.0f, 30.0f, 0.01f), 0.0f, fmt::dbAttr()));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { EqIDs::band (b, "q"), 1 }, n + "Q", fmt::logRange (0.025f, 40.0f, 0.001f), 1.0f, fmt::numAttr (2)));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EqIDs::band (b, "slope"), 1 }, n + "Slope", slopes, 1));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { EqIDs::band (b, "place"), 1 }, n + "Placement", places, 0));
    }
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { EqIDs::output, 1 }, "Output", NormalisableRange<float> (-36.0f, 36.0f, 0.01f), 0.0f, fmt::dbAttr()));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { EqIDs::scale, 1 }, "Gain Scale", NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f, fmt::pctAttr()));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { EqIDs::autoGain, 1 }, "Auto Gain", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { EqIDs::power, 1 }, "Bypass", false));
    return layout;
}

eq::Settings ExclaEQProcessor::readSettings() const
{
    eq::Settings s;
    for (int b = 0; b < eq::kBands; ++b)
    {
        const auto& p = bp[(size_t) b];
        auto& x = s.bands[(size_t) b];
        x.on = p.on->load() > 0.5f;
        x.type = juce::jlimit (0, eq::kNumTypes - 1, juce::roundToInt (p.type->load()));
        x.freq = p.freq->load(); x.gain = p.gain->load(); x.q = p.q->load();
        x.slope = juce::jlimit (0, eq::kNumSlopes - 1, juce::roundToInt (p.slope->load()));
        x.place = juce::jlimit (0, 4, juce::roundToInt (p.place->load()));
    }
    s.outDb = pOut->load(); s.scale = pScale->load(); s.autoGain = pAuto->load() > 0.5f;
    s.solo = solo.load(); s.bypassed = isBypassed();
    return s;
}

void ExclaEQProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getMainBusNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
}

void ExclaEQProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
    const int an = editorOpen.load() ? analyzer.load() : 0;
    if (an == 1 || an == 3) preTap.push (ptrs[0], ptrs[1], n);
    engine.process (ptrs, n);
    if (an >= 2) postTap.push (ptrs[0], ptrs[1], n);
    storeMax (outPeak, engine.peak.load());
}

//==============================================================================
std::vector<float> ExclaEQProcessor::capture() const
{
    std::vector<float> v;
    v.reserve (tracked.size());
    for (auto* p : tracked) v.push_back (p->getValue());
    return v;
}

void ExclaEQProcessor::restore (const std::vector<float>& v)
{
    if (v.size() != tracked.size()) return;
    for (size_t i = 0; i < v.size(); ++i)
        if (std::abs (tracked[i]->getValue() - v[i]) > 1.0e-7f)
        {
            tracked[i]->beginChangeGesture();
            tracked[i]->setValueNotifyingHost (v[i]);
            tracked[i]->endChangeGesture();
        }
}

void ExclaEQProcessor::switchAB()
{
    slots[(size_t) ab] = capture();
    ab ^= 1;
    if (slots[(size_t) ab].size() == tracked.size()) restore (slots[(size_t) ab]);
    else slots[(size_t) ab] = slots[(size_t) (ab ^ 1)];
}

void ExclaEQProcessor::copyAB() { slots[(size_t) (ab ^ 1)] = capture(); }

void ExclaEQProcessor::resetHistory()
{
    undoStack.clear(); redoStack.clear();
    stable = capture(); lastSeen = stable; quiet = 0;
}

void ExclaEQProcessor::historyTick()
{
    const auto now = capture();
    if (now == stable) { lastSeen = now; quiet = 0; return; }
    if (now != lastSeen) { lastSeen = now; quiet = 0; return; }   // still moving
    if (++quiet < 9) return;                                     // settled for about 0.3 s: one step
    undoStack.push_back (stable);
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    redoStack.clear();
    stable = now; quiet = 0;
}

void ExclaEQProcessor::undo()
{
    const auto now = capture();
    if (now != stable) { undoStack.push_back (stable); redoStack.clear(); stable = now; }
    if (undoStack.empty()) return;
    redoStack.push_back (stable);
    stable = undoStack.back(); undoStack.pop_back();
    restore (stable);
    lastSeen = stable; quiet = 0;
}

void ExclaEQProcessor::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back (capture());
    stable = redoStack.back(); redoStack.pop_back();
    restore (stable);
    lastSeen = stable; quiet = 0;
}

void ExclaEQProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    ProcessorBase::setStateInformation (data, sizeInBytes);
    resetHistory();
}

void ExclaEQProcessor::saveExtraState (juce::ValueTree& t)
{
    t.setProperty ("selected", selected, nullptr);
    t.setProperty ("range", range, nullptr);
    t.setProperty ("analyzer", analyzer.load(), nullptr);
    t.setProperty ("ab", ab, nullptr);
    t.setProperty ("slotA", toText (slots[0]), nullptr);
    t.setProperty ("slotB", toText (slots[1]), nullptr);
}

void ExclaEQProcessor::loadExtraState (const juce::ValueTree& t)
{
    selected = juce::jlimit (0, eq::kBands - 1, (int) t.getProperty ("selected", 0));
    range = juce::jlimit (0, 3, (int) t.getProperty ("range", 2));
    analyzer = juce::jlimit (0, 3, (int) t.getProperty ("analyzer", 3));
    ab = juce::jlimit (0, 1, (int) t.getProperty ("ab", 0));
    slots[0] = fromText (t.getProperty ("slotA", "").toString());
    slots[1] = fromText (t.getProperty ("slotB", "").toString());
    for (auto& s : slots) if (s.size() != tracked.size()) s.clear();
}

//==============================================================================
const juce::StringArray& ExclaEQProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Vocal Clean", "Vocal Air", "Kick Punch", "Bass Tight", "Master Polish",
                                       "Low Cut", "De-Mud", "Telephone", "Wide Air" };
    return n;
}

void ExclaEQProcessor::presetValues (int index)
{
    using namespace eq;
    auto set = [this] (int b, const char* w, float v) { setParam (EqIDs::band (b, w), v); };
    auto shape = [&set] (int b, int type, float hz, float gain, float q = 1.0f, int slope = 1)
    {
        set (b, "type", (float) type); set (b, "freq", hz); set (b, "gain", gain); set (b, "q", q); set (b, "slope", (float) slope);
    };
    switch (index)
    {
        case 1: shape (0, LowCut, 90.0f, 0.0f, 1.0f, 3); shape (1, Bell, 250.0f, -2.5f, 1.2f); shape (3, Bell, 3000.0f, 1.5f, 0.8f);
                shape (4, Bell, 5500.0f, -1.5f, 3.0f); shape (5, HighShelf, 11000.0f, 2.5f); break;
        case 2: shape (0, LowCut, 100.0f, 0.0f, 1.0f, 2); shape (3, Bell, 3500.0f, -1.5f, 2.0f); shape (5, HighShelf, 12000.0f, 4.0f); break;
        case 3: shape (0, LowCut, 30.0f, 0.0f, 1.0f, 3); shape (1, Bell, 60.0f, 4.0f, 1.4f); shape (2, Bell, 350.0f, -4.0f, 1.5f);
                shape (3, Bell, 3000.0f, 3.0f, 1.2f); break;
        case 4: shape (0, LowCut, 35.0f, 0.0f, 1.0f, 3); shape (1, Bell, 100.0f, 2.0f); shape (2, Bell, 300.0f, -3.0f, 1.5f);
                shape (5, HighCut, 6000.0f, 0.0f, 1.0f, 1); break;
        case 5: shape (0, LowCut, 25.0f, 0.0f, 1.0f, 1); shape (1, Bell, 250.0f, -1.0f, 0.8f); shape (3, Bell, 3000.0f, 0.8f, 0.7f);
                shape (5, HighShelf, 12000.0f, 1.5f); break;
        case 6: shape (0, LowCut, 100.0f, 0.0f, 1.0f, 3); break;
        case 7: shape (1, Bell, 300.0f, -3.0f, 1.4f); shape (2, Bell, 500.0f, -1.5f, 2.0f); break;
        case 8: shape (0, LowCut, 400.0f, 0.0f, 1.0f, 3); shape (3, Bell, 1500.0f, 4.0f); shape (5, HighCut, 3500.0f, 0.0f, 1.0f, 3); break;
        case 9: shape (0, LowCut, 120.0f, 0.0f, 1.0f, 1); set (0, "place", (float) Side);
                shape (5, HighShelf, 10000.0f, 3.0f); set (5, "place", (float) Side); break;
        default: break;   // Default: the parameter defaults
    }
}

juce::AudioProcessorEditor* ExclaEQProcessor::createEditor() { return new ExclaEQEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaEQProcessor(); }
