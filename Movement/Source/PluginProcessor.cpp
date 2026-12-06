#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaMovementProcessor::ExclaMovementProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_MOVEMENT", 0.55f, 0.35f, 1.0f, true, MvIDs::power })
{
    pSync = raw (MvIDs::sync);       pHz = raw (MvIDs::hz);           pFactor = raw (MvIDs::factor);   pWave = raw (MvIDs::wave);
    pAmOn = raw (MvIDs::amOn);       pAmDepth = raw (MvIDs::amDepth); pAmPhase = raw (MvIDs::amPhase);
    pFmOn = raw (MvIDs::fmOn);       pFmDepth = raw (MvIDs::fmDepth); pFmPhase = raw (MvIDs::fmPhase);
    pRotOn = raw (MvIDs::rotOn);     pCenter = raw (MvIDs::center);   pRange = raw (MvIDs::range);
    pPanOn = raw (MvIDs::panOn);     pPanDepth = raw (MvIDs::panDepth); pPanPhase = raw (MvIDs::panPhase);
    pGain = raw (MvIDs::gain);       pMix = raw (MvIDs::mix);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaMovementProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto choice = [&layout] (const char* id, const char* name, StringArray items, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto toggle = [&layout] (const char* id, const char* name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto num = [&layout] (const char* id, const char* name, NormalisableRange<float> r, float def, AudioParameterFloatAttributes a)
    { layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, a)); };
    auto attr = [] (const char* label, std::function<String (float, int)> f)
    {
        return AudioParameterFloatAttributes().withLabel (label).withStringFromValueFunction (std::move (f))
                                              .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("0123456789.-").getFloatValue(); });
    };
    const StringArray phases { String (CharPointer_UTF8 ("0\xc2\xb0")), String (CharPointer_UTF8 ("90\xc2\xb0")),
                               String (CharPointer_UTF8 ("180\xc2\xb0")), String (CharPointer_UTF8 ("270\xc2\xb0")) };
    auto deg = [] (float v, int) { return String (roundToInt (v)) + String (CharPointer_UTF8 ("\xc2\xb0")); };

    choice (MvIDs::sync, "Sync", { "MANUAL", "SYNC" }, 0);
    num (MvIDs::hz, "Rate", fmt::logRange (0.01f, 60.0f, 0.01f), 0.2f,
         attr ("Hz", [] (float v, int) { return String (v, v < 10.0f ? 2 : 1); }));
    choice (MvIDs::factor, "Multiplier", { "x0.25", "x0.333", "x0.5", "x0.666", "x1", "x1.25", "x1.333", "x2", "x2.666", "x3", "x4",
                                           "x5.333", "x6", "x8", "x10", "x10.666", "x16", "x100" }, 4);
    choice (MvIDs::wave, "Waveform", { "Sine", "Triangle", "Saw Up", "Saw Down", "Square" }, 0);
    toggle (MvIDs::amOn, "AM On", true);
    num (MvIDs::amDepth, "AM Depth", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, fmt::pctAttr());
    choice (MvIDs::amPhase, "AM Phase", phases, 3);
    toggle (MvIDs::fmOn, "FM On", true);
    num (MvIDs::fmDepth, "FM Depth", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, fmt::pctAttr());
    choice (MvIDs::fmPhase, "FM Phase", phases, 2);
    toggle (MvIDs::rotOn, "Rotation On", true);
    num (MvIDs::center, "Rotation Center", NormalisableRange<float> (-180.0f, 180.0f, 1.0f), 0.0f, attr ("deg", deg));
    NormalisableRange<float> rangeR (0.0f, 360.0f, 1.0f);
    rangeR.setSkewForCentre (90.0f);   // finer control over the useful 0-180 sweep; 90 sits at the top of the knob
    num (MvIDs::range, "Rotation Range", rangeR, 90.0f, attr ("deg", deg));
    toggle (MvIDs::panOn, "Pan On", true);
    num (MvIDs::panDepth, "Pan Depth", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 70.0f, fmt::pctAttr());
    choice (MvIDs::panPhase, "Pan Phase", phases, 0);
    num (MvIDs::gain, "Gain", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, fmt::dbAttr());
    num (MvIDs::mix, "Mix", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, fmt::pctAttr());
    toggle (MvIDs::power, "Bypass", false);
    return layout;
}

movement::Settings ExclaMovementProcessor::readSettings() const
{
    movement::Settings s;
    auto on = [] (const std::atomic<float>* p) { return p->load() > 0.5f; };
    auto idx = [] (const std::atomic<float>* p) { return juce::roundToInt (p->load()); };
    s.sync = idx (pSync) == 1; s.hz = pHz->load(); s.factor = idx (pFactor); s.wave = idx (pWave);
    s.amOn = on (pAmOn); s.amDepth = pAmDepth->load(); s.amPhase = idx (pAmPhase);
    s.fmOn = on (pFmOn); s.fmDepth = pFmDepth->load(); s.fmPhase = idx (pFmPhase);
    s.rotOn = on (pRotOn); s.center = pCenter->load(); s.range = pRange->load();
    s.panOn = on (pPanOn); s.panDepth = pPanDepth->load(); s.panPhase = idx (pPanPhase);
    s.gainDb = pGain->load(); s.mix = pMix->load();
    s.bypassed = isBypassed();
    return s;
}

void ExclaMovementProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    preparedStereoIn = getTotalNumInputChannels() > 1;
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels, preparedStereoIn);
}

void ExclaMovementProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = prepareBuffer (buffer);
    if (n == 0) return;
    const bool stereoIn = getTotalNumInputChannels() > 1;
    if (ch != preparedChannels || stereoIn != preparedStereoIn)
    {
        preparedChannels = ch; preparedStereoIn = stereoIn;
        engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch, stereoIn);
    }
    auto s = readSettings();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) s.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) s.ppq = *ppq;
            s.playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
        }
    hostBpm = s.bpm;
    engine.setSettings (s);
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    rotationAngle = engine.rotationAngle();
    panPosition = engine.panPosition();
    for (int c = 0; c < 2; ++c)
        storeMax (outPeak[(size_t) c], buffer.getMagnitude (juce::jmin (c, ch - 1), 0, n));
}

//==============================================================================
const juce::StringArray& ExclaMovementProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Slow Swirl", "Vintage Tremolo", "Wide Vibrato", "Rotary Speaker", "Chopper",
                                       "Auto-Pan 8ths", "Seasick", "Underwater", "Ring Mod", "Wide Auto-Pan", "Pan Tremolo" };
    return n;
}

void ExclaMovementProcessor::presetValues (int index)
{
    using namespace MvIDs;
    auto mods = [this] (bool am, float amD, int amP, bool fm, float fmD, int fmP, bool rot, float c, float r)
    {
        setParam (amOn, am ? 1.0f : 0.0f); setParam (amDepth, amD); setParam (amPhase, (float) amP);
        setParam (fmOn, fm ? 1.0f : 0.0f); setParam (fmDepth, fmD); setParam (fmPhase, (float) fmP);
        setParam (rotOn, rot ? 1.0f : 0.0f); setParam (center, c); setParam (range, r);
    };
    auto pan = [this] (bool onV, float depth, int ph)
    {
        setParam (panOn, onV ? 1.0f : 0.0f); setParam (panDepth, depth); setParam (panPhase, (float) ph);
    };
    switch (index)
    {
        case 1: // Slow Swirl: everything gentle and slow
            setParam (hz, 0.12f); mods (true, 25.0f, 2, true, 30.0f, 2, true, 0.0f, 180.0f); pan (true, 40.0f, 1);
            break;
        case 2: // Vintage Tremolo: AM only, triangle
            setParam (hz, 5.5f); setParam (wave, 1.0f); mods (true, 60.0f, 0, false, 0.0f, 2, false, 0.0f, 0.0f); pan (false, 0.0f, 0);
            break;
        case 3: // Wide Vibrato
            setParam (hz, 5.0f); mods (false, 0.0f, 0, true, 35.0f, 0, true, 0.0f, 60.0f); pan (true, 30.0f, 1);
            break;
        case 4: // Rotary Speaker: tremolo, vibrato and rotation together at a Leslie-like speed
            setParam (hz, 6.5f); mods (true, 35.0f, 0, true, 20.0f, 1, true, 0.0f, 300.0f); pan (true, 40.0f, 0);
            break;
        case 5: // Chopper: square tremolo in sixteenths
            setParam (MvIDs::sync, 1.0f); setParam (factor, 10.0f); setParam (wave, 4.0f); mods (true, 100.0f, 0, false, 0.0f, 2, false, 0.0f, 0.0f);
            pan (false, 0.0f, 0);
            break;
        case 6: // Auto-Pan 8ths: hard left / right in eighth notes
            setParam (MvIDs::sync, 1.0f); setParam (factor, 7.0f); mods (false, 0.0f, 0, false, 0.0f, 2, false, 0.0f, 90.0f);
            pan (true, 100.0f, 0);
            break;
        case 7: // Seasick: slow, deep vibrato
            setParam (hz, 0.6f); mods (false, 0.0f, 0, true, 100.0f, 2, true, 0.0f, 40.0f); pan (true, 35.0f, 1);
            break;
        case 8: // Underwater: rotation behind the listener, slow vibrato
            setParam (hz, 0.35f); mods (true, 20.0f, 2, true, 60.0f, 2, true, 180.0f, 120.0f); pan (true, 40.0f, 2);
            break;
        case 9: // Ring Mod: AM at audio rate
            setParam (hz, 3.0f); setParam (factor, 17.0f); mods (true, 100.0f, 0, false, 0.0f, 2, false, 0.0f, 0.0f);
            pan (false, 0.0f, 0); setParam (mix, 60.0f);
            break;
        case 10: // Wide Auto-Pan: a slow, smooth sweep from hard left to hard right
            setParam (hz, 0.25f); mods (false, 0.0f, 0, false, 0.0f, 2, false, 0.0f, 90.0f); pan (true, 100.0f, 0);
            break;
        case 11: // Pan Tremolo: a quarter-note pan with a gentle tremolo on top
            setParam (MvIDs::sync, 1.0f); setParam (factor, 4.0f); mods (true, 40.0f, 1, false, 0.0f, 2, false, 0.0f, 90.0f);
            pan (true, 90.0f, 0);
            break;
        default: break; // Default: the parameter defaults
    }
}

juce::AudioProcessorEditor* ExclaMovementProcessor::createEditor() { return new ExclaMovementEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaMovementProcessor(); }
