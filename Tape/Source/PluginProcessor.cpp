#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaTapeProcessor::ExclaTapeProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_TAPE", 0.6f, 0.35f, 1.0f, false, TpIDs::power })
{
    pFormula = raw (TpIDs::formula);   pSpeed = raw (TpIDs::speed);       pBias = raw (TpIDs::bias);         pTracks = raw (TpIDs::tracks);
    pIn = raw (TpIDs::input);          pOut = raw (TpIDs::output);
    pWowRate = raw (TpIDs::wowRate);   pWowDepth = raw (TpIDs::wowDepth); pFlutRate = raw (TpIDs::flutRate); pFlutDepth = raw (TpIDs::flutDepth);
    pNoise = raw (TpIDs::noise);       pSat = raw (TpIDs::sat);
    pDType = raw (TpIDs::dType);       pDMode = raw (TpIDs::dMode);       pDSync = raw (TpIDs::dSync);       pDTime = raw (TpIDs::dTime);
    pDDiv = raw (TpIDs::dDiv);         pDLevel = raw (TpIDs::dLevel);     pHp = raw (TpIDs::hp);             pLp = raw (TpIDs::lp);
    engine.prepare (48000.0, 2);
    setLatencySamples (engine.latency());
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaTapeProcessor::createLayout()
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
                                              { return t.trim().equalsIgnoreCase ("off") ? -1000.0f : t.retainCharacters ("0123456789.-").getFloatValue(); });
    };
    auto signedInt = [] (float v, int) { const int i = roundToInt (v); return (i > 0 ? "+" : "") + String (i); };
    auto depthText = [signedInt] (float v, int n) { return v <= -49.5f ? String ("Off") : signedInt (v, n); };

    choice (TpIDs::formula, "Formula", { "888", "811", "815" }, 2);
    choice (TpIDs::speed, "Speed", { "7.5 ips", "15 ips" }, 1);
    choice (TpIDs::bias, "Bias", { "NOM", "+3", "+5" }, 0);
    choice (TpIDs::tracks, "Modeled Tracks", { "2", "3", "2+3" }, 0);
    num (TpIDs::input, "Input", NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, fmt::dbAttr());
    num (TpIDs::output, "Output", NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, fmt::dbAttr());
    toggle (TpIDs::link, "Level Link", true);
    num (TpIDs::wowRate, "Wow Rate", NormalisableRange<float> (-50.0f, 50.0f, 1.0f), 0.0f, attr (signedInt));
    num (TpIDs::wowDepth, "Wow Depth", NormalisableRange<float> (-50.0f, 50.0f, 1.0f), 0.0f, attr (depthText));
    num (TpIDs::flutRate, "Flutter Rate", NormalisableRange<float> (-50.0f, 50.0f, 1.0f), 0.0f, attr (signedInt));
    num (TpIDs::flutDepth, "Flutter Depth", NormalisableRange<float> (-50.0f, 50.0f, 1.0f), 0.0f, attr (depthText));
    num (TpIDs::noise, "Noise Level", NormalisableRange<float> (-25.0f, 24.0f, 0.1f), -25.0f,
         attr ([] (float v, int) { return v <= -24.5f ? String ("Off") : (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; }));
    num (TpIDs::sat, "Saturation", NormalisableRange<float> (0.0f, 30.0f, 0.1f), 0.0f, fmt::numAttr (1));
    choice (TpIDs::dType, "Delay Type", { "SLAP", "FDBK" }, 0);
    choice (TpIDs::dMode, "Delay Mode", { "INSERT", "SEND/RETURN" }, 0);
    toggle (TpIDs::dSync, "Delay Sync", false);
    num (TpIDs::dTime, "Delay Time", fmt::pieceRange ({ { 0.0f, 1.0f }, { 0.5f, 184.0f }, { 1.0f, 2000.0f } }, true, 1.0f), 184.0f, fmt::msAttr());
    StringArray divs; for (const auto& d : tapediv::list) divs.add (d.name);
    choice (TpIDs::dDiv, "Delay Division", divs, 6);
    num (TpIDs::dLevel, "Delay Level", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
         attr ([] (float v, int) { return v <= 0.05f ? String ("Off") : String (v, 1); }));
    num (TpIDs::hp, "Delay HP", fmt::pieceRange ({ { 0.0f, 16.0f }, { 0.5f, 400.0f }, { 1.0f, 21000.0f } }, true, 1.0f), 120.0f,
         attr ([] (float v, int) { return v <= 16.5f ? String ("Off") : fmt::hz (v, 0); }));
    num (TpIDs::lp, "Delay LP", fmt::pieceRange ({ { 0.0f, 16.0f }, { 0.5f, 3000.0f }, { 1.0f, 21000.0f } }, true, 1.0f), 7000.0f,
         attr ([] (float v, int) { return v >= 20900.0f ? String ("Off") : fmt::hz (v, 0); }));
    choice (TpIDs::vuSource, "VU Meter", { "IN", "OUT" }, 0);
    toggle (TpIDs::power, "Bypass", false);
    return layout;
}

tape::Settings ExclaTapeProcessor::readSettings() const
{
    tape::Settings s;
    auto idx = [] (const std::atomic<float>* p) { return juce::roundToInt (p->load()); };
    s.formula = idx (pFormula); s.speed = idx (pSpeed); s.bias = idx (pBias); s.tracks = idx (pTracks);
    s.inDb = pIn->load(); s.outDb = pOut->load();
    s.wowRate = pWowRate->load(); s.wowDepth = pWowDepth->load(); s.flutRate = pFlutRate->load(); s.flutDepth = pFlutDepth->load();
    s.noiseDb = pNoise->load(); s.sat = pSat->load();
    s.dType = idx (pDType); s.dMode = idx (pDMode); s.dLevel = pDLevel->load(); s.hpHz = pHp->load(); s.lpHz = pLp->load();
    if (pDSync->load() > 0.5f)
    {
        const int d = juce::jlimit (0, tapediv::count - 1, idx (pDDiv));
        s.dTimeMs = (float) juce::jlimit (1.0, 2000.0, tapediv::list[d].beats * 60000.0 / juce::jmax (20.0, bpm));
    }
    else s.dTimeMs = pDTime->load();
    s.bypassed = isBypassed();
    return s;
}

void ExclaTapeProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
    setLatencySamples (engine.latency());
}

void ExclaTapeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
        }
    transportRunning = playing;
    hostBpm = bpm;
    engine.setSettings (readSettings());
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    inRms = engine.inputRms();
    outRms = engine.outputRms();
}

//==============================================================================
const juce::StringArray& ExclaTapeProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Vocal Tape", "Sixties Slap", "Warm Bus", "Drum Crush", "Bass Weight", "Lo-Fi 888",
                                       "Worn Tape", "Dub Echo", "Clean Glue" };
    return n;
}

void ExclaTapeProcessor::presetValues (int index)
{
    using namespace TpIDs;
    auto level = [this] (float in, float out) { setParam (input, in); setParam (output, out); };
    switch (index)
    {
        case 1: // Vocal Tape: 815, a little drive and a short, low slap
            setParam (formula, 2.0f); level (3.0f, -3.0f); setParam (sat, 6.0f);
            setParam (dLevel, 45.0f); setParam (dTime, 95.0f); setParam (hp, 250.0f); setParam (lp, 5000.0f);
            break;
        case 2: // Sixties Slap: the classic single repeat
            setParam (formula, 1.0f); level (4.0f, -4.0f); setParam (dLevel, 70.0f); setParam (dTime, 120.0f);
            setParam (hp, 180.0f); setParam (lp, 4500.0f); setParam (tracks, 2.0f);
            break;
        case 3: // Warm Bus
            setParam (formula, 1.0f); level (4.0f, -4.0f); setParam (sat, 5.0f); setParam (tracks, 2.0f);
            break;
        case 4: // Drum Crush
            setParam (formula, 0.0f); level (10.0f, -9.0f); setParam (sat, 18.0f);
            break;
        case 5: // Bass Weight: 7.5 ips for the lower, bigger head bump
            setParam (speed, 0.0f); setParam (formula, 1.0f); level (3.0f, -3.0f);
            break;
        case 6: // Lo-Fi 888
            setParam (formula, 0.0f); setParam (speed, 0.0f); level (6.0f, -6.0f); setParam (noise, 6.0f);
            setParam (wowDepth, 15.0f); setParam (flutDepth, 12.0f);
            break;
        case 7: // Worn Tape: deep wow and flutter, hiss
            setParam (formula, 0.0f); setParam (wowDepth, 32.0f); setParam (flutDepth, 25.0f); setParam (wowRate, -10.0f);
            setParam (noise, 8.0f); setParam (sat, 6.0f);
            break;
        case 8: // Dub Echo: dotted-quarter feedback, dark repeats
            setParam (dType, 1.0f); setParam (dSync, 1.0f); setParam (dDiv, 10.0f); setParam (dLevel, 62.0f);
            setParam (hp, 300.0f); setParam (lp, 2800.0f); setParam (formula, 1.0f);
            break;
        case 9: // Clean Glue: 815 with over-bias, gently driven
            setParam (bias, 1.0f); level (3.0f, -3.0f); setParam (tracks, 2.0f);
            break;
        default: break; // Default: the parameter defaults
    }
}

juce::AudioProcessorEditor* ExclaTapeProcessor::createEditor() { return new ExclaTapeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaTapeProcessor(); }
