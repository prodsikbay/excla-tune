#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaSaturatorProcessor::ExclaSaturatorProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_SATURATOR", 0.6f, 0.4f, 1.0f, false, SatIDs::power })
{
    pIn = raw (SatIDs::input);         pOut = raw (SatIDs::output);       pRouting = raw (SatIDs::routing);
    pPreOn = raw (SatIDs::preOn);      pPreType = raw (SatIDs::preType);  pPreGain = raw (SatIDs::preGain);
    pPreFreq = raw (SatIDs::preFreq);  pPreQ = raw (SatIDs::preQ);
    pPostOn = raw (SatIDs::postOn);    pPostType = raw (SatIDs::postType); pPostGain = raw (SatIDs::postGain);
    pPostFreq = raw (SatIDs::postFreq); pPostQ = raw (SatIDs::postQ);
    pCompOn = raw (SatIDs::compOn);    pRatio = raw (SatIDs::ratio);      pXover = raw (SatIDs::xover);    pXfreq = raw (SatIDs::xfreq);
    pMode = raw (SatIDs::mode);        pDrive = raw (SatIDs::drive);      pBlend = raw (SatIDs::blend);    pMix = raw (SatIDs::mix);
    setLatencySamples (saturator::Engine::latency());
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaSaturatorProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto choice = [&layout] (const char* id, const char* name, StringArray items, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto toggle = [&layout] (const char* id, const char* name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto num = [&layout] (const char* id, const char* name, NormalisableRange<float> r, float def, AudioParameterFloatAttributes a)
    { layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, a)); };

    const auto pctAttr = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)); })
                                                        .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); });
    num (SatIDs::input, "Input", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, fmt::dbAttr());
    choice (SatIDs::routing, "Routing", { "MONO", "M/S", "ST" }, 2);
    choice (SatIDs::meter, "Meter", { "IN", "OUT" }, 1);
    for (int k = 0; k < 2; ++k)
    {
        const bool pre = k == 0;
        const String n = pre ? "Pre EQ " : "Post EQ ";
        toggle (pre ? SatIDs::preOn : SatIDs::postOn, (n + "On").toRawUTF8(), true);
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pre ? SatIDs::preType : SatIDs::postType, 1 }, n + "Type", StringArray { "LOW", "BELL", "HIGH" }, 1));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre ? SatIDs::preGain : SatIDs::postGain, 1 }, n + "Gain",
                                                           NormalisableRange<float> (-36.0f, 36.0f, 0.1f), 0.0f, fmt::dbAttr()));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre ? SatIDs::preFreq : SatIDs::postFreq, 1 }, n + "Freq",
                                                           fmt::pieceRange ({ { 0.0f, 18.0f }, { 0.5f, 600.0f }, { 1.0f, 18000.0f } }, true, 1.0f), 600.0f, fmt::hzAttr()));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pre ? SatIDs::preQ : SatIDs::postQ, 1 }, n + "Q",
                                                           fmt::pieceRange ({ { 0.0f, 0.5f }, { 0.5f, 2.0f }, { 1.0f, 10.0f } }, true, 0.01f), 2.0f, fmt::numAttr (2)));
    }
    toggle (SatIDs::compOn, "Compander On", true);
    num (SatIDs::ratio, "Compander Ratio", NormalisableRange<float> (1.0f, 4.0f, 0.01f), 2.5f, fmt::numAttr (2));
    choice (SatIDs::xover, "X-Over Band", { "LOW", "HIGH" }, 1);
    choice (SatIDs::xfreq, "X-Over Freq", { "80 Hz", "160 Hz", "380 Hz", "750 Hz", "1.5 kHz", "3 kHz" }, 2);
    choice (SatIDs::mode, "Saturator", { "TG", "REDD", "OFF" }, 0);
    num (SatIDs::drive, "Drive", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, fmt::numAttr (1));
    num (SatIDs::blend, "Blend", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 70.0f, pctAttr);
    num (SatIDs::mix, "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 80.0f, pctAttr);
    num (SatIDs::output, "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, fmt::dbAttr());
    toggle (SatIDs::power, "Bypass", false);
    return layout;
}

saturator::Settings ExclaSaturatorProcessor::readSettings() const
{
    saturator::Settings s;
    auto on = [] (const std::atomic<float>* p) { return p->load() > 0.5f; };
    auto idx = [] (const std::atomic<float>* p) { return juce::roundToInt (p->load()); };
    s.inputDb = pIn->load(); s.outputDb = pOut->load(); s.routing = idx (pRouting);
    s.preOn = on (pPreOn);   s.preType = idx (pPreType);   s.preDb = pPreGain->load();   s.preHz = pPreFreq->load();   s.preQ = pPreQ->load();
    s.postOn = on (pPostOn); s.postType = idx (pPostType); s.postDb = pPostGain->load(); s.postHz = pPostFreq->load(); s.postQ = pPostQ->load();
    s.compOn = on (pCompOn); s.ratio = pRatio->load(); s.xoverHigh = idx (pXover) == 1; s.xover = idx (pXfreq);
    s.mode = idx (pMode); s.drive = pDrive->load(); s.blend = pBlend->load(); s.mix = pMix->load();
    s.bypassed = isBypassed();
    return s;
}

void ExclaSaturatorProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getTotalNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
    setLatencySamples (saturator::Engine::latency());
}

void ExclaSaturatorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = prepareBuffer (buffer);
    if (n == 0) return;
    if (ch != preparedChannels) { preparedChannels = ch; engine.prepare (getSampleRate() > 0 ? getSampleRate() : 48000.0, ch); }
    engine.setSettings (readSettings());
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    vuIn.add (engine.averageIn());
    vuOut.add (engine.averageOut());
    storeMax (inPeak, engine.inputPeak());
    float cur = limiterMin.load (std::memory_order_relaxed);
    const float lg = engine.limiterGain();
    while (lg < cur && ! limiterMin.compare_exchange_weak (cur, lg, std::memory_order_relaxed)) {}
}

//==============================================================================
const juce::StringArray& ExclaSaturatorProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Vocal Warmth", "Vocal Grit", "Drum Bus Crunch", "Parallel Smash", "Bass Weight",
                                       "Acoustic Sheen", "Mix Bus Glue", "Lo-Fi Radio", "Snare Crack" };
    return n;
}

void ExclaSaturatorProcessor::presetValues (int index)
{
    using namespace SatIDs;
    auto eq = [this] (bool pre, int type, float gainDb, float hz, float q)
    {
        setParam (pre ? preOn : postOn, 1.0f); setParam (pre ? preType : postType, (float) type);
        setParam (pre ? preGain : postGain, gainDb); setParam (pre ? preFreq : postFreq, hz); setParam (pre ? preQ : postQ, q);
    };
    auto comp = [this] (bool onOff, float r, bool high, int f, float bl)
    {
        setParam (compOn, onOff ? 1.0f : 0.0f); setParam (ratio, r); setParam (xover, high ? 1.0f : 0.0f); setParam (xfreq, (float) f); setParam (blend, bl);
    };
    switch (index)
    {
        case 1: // Vocal Warmth: TG, gentle drive, presence lifted by the compander
            setParam (mode, 0.0f); setParam (drive, 42.0f); setParam (mix, 70.0f);
            comp (true, 2.0f, true, 4, 50.0f);
            eq (false, 2, 2.0f, 9000.0f, 2.0f);
            break;
        case 2: // Vocal Grit: REDD pushed for edge, low end kept out of the drive
            setParam (mode, 1.0f); setParam (drive, 68.0f); setParam (mix, 55.0f);
            eq (true, 0, -6.0f, 150.0f, 2.0f);
            comp (true, 3.0f, true, 3, 60.0f);
            setParam (output, -2.0f);
            break;
        case 3: // Drum Bus Crunch
            setParam (mode, 1.0f); setParam (drive, 75.0f); setParam (mix, 60.0f);
            comp (true, 3.5f, true, 2, 80.0f);
            eq (false, 0, 2.0f, 80.0f, 2.0f);
            setParam (output, -3.0f);
            break;
        case 4: // Parallel Smash: full crunch, blended in under the dry
            setParam (mode, 0.0f); setParam (drive, 95.0f); setParam (mix, 30.0f);
            comp (true, 4.0f, true, 2, 100.0f);
            break;
        case 5: // Bass Weight: TG on the lows
            setParam (mode, 0.0f); setParam (drive, 58.0f); setParam (mix, 75.0f);
            comp (true, 1.5f, false, 3, 60.0f);
            eq (true, 0, 3.0f, 120.0f, 2.0f);
            break;
        case 6: // Acoustic Sheen: light drive, compander on the top
            setParam (mode, 0.0f); setParam (drive, 35.0f); setParam (mix, 60.0f);
            comp (true, 2.5f, true, 5, 60.0f);
            eq (false, 2, 1.5f, 10000.0f, 2.0f);
            break;
        case 7: // Mix Bus Glue: barely there TG
            setParam (mode, 0.0f); setParam (drive, 30.0f); setParam (mix, 50.0f);
            comp (false, 2.0f, true, 2, 30.0f);
            break;
        case 8: // Lo-Fi Radio: band-limited and driven
            setParam (mode, 1.0f); setParam (drive, 80.0f); setParam (mix, 100.0f);
            eq (true, 1, 8.0f, 1500.0f, 1.2f);
            eq (false, 2, -18.0f, 4000.0f, 2.0f);
            setParam (routing, 0.0f);
            setParam (output, -4.0f);
            break;
        case 9: // Snare Crack: REDD with the compander on the crack
            setParam (mode, 1.0f); setParam (drive, 70.0f); setParam (mix, 65.0f);
            comp (true, 3.5f, true, 4, 85.0f);
            eq (false, 1, 2.0f, 200.0f, 1.5f);
            break;
        default: break; // Default: the parameter defaults
    }
}

juce::AudioProcessorEditor* ExclaSaturatorProcessor::createEditor() { return new ExclaSaturatorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaSaturatorProcessor(); }
