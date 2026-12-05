#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace excla;

ExclaVocalRiderProcessor::ExclaVocalRiderProcessor()
    : ProcessorBase (createLayout(), { "EXCLA_VOCALRIDER", 0.5f, 0.35f, 1.0f, false, VrIDs::power, true })
{
    pTarget = raw (VrIDs::target); pVocal = raw (VrIDs::vocalSens); pMusic = raw (VrIDs::musicSens); pAttack = raw (VrIDs::attack);
    pMin = raw (VrIDs::rangeMin); pMax = raw (VrIDs::rangeMax); pIdle = raw (VrIDs::idle); pRider = raw (VrIDs::rider);
    pOut = raw (VrIDs::output); pMode = raw (VrIDs::mode);
    engine.prepare (48000.0, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout ExclaVocalRiderProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto num = [&layout] (const char* id, const char* name, float lo, float hi, float def, AudioParameterFloatAttributes a)
    { layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def, a)); };
    num (VrIDs::target, "Target", -42.0f, 0.0f, -21.0f, fmt::dbAttr());
    num (VrIDs::vocalSens, "Vocal Sensitivity", -12.0f, 12.0f, 0.0f, fmt::dbAttr());
    num (VrIDs::musicSens, "Music Sensitivity", -12.0f, 12.0f, 0.0f, fmt::dbAttr());
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { VrIDs::attack, 1 }, "Attack", StringArray { "Slow", "Fast" }, 0));
    num (VrIDs::rangeMin, "Range Min", -12.0f, 11.0f, -6.0f, fmt::dbAttr());
    num (VrIDs::rangeMax, "Range Max", -11.0f, 12.0f, 6.0f, fmt::dbAttr());
    num (VrIDs::idle, "Idle", -12.0f, 12.0f, 0.0f, fmt::dbAttr());
    num (VrIDs::rider, "Rider", -12.0f, 12.0f, 0.0f, fmt::dbAttr());
    num (VrIDs::output, "Output", -12.0f, 12.0f, 0.0f, fmt::dbAttr());
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { VrIDs::mode, 1 }, "Automation", StringArray { "Off", "Write", "Read" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { VrIDs::power, 1 }, "Bypass", false));
    return layout;
}

vocalrider::Settings ExclaVocalRiderProcessor::readSettings() const
{
    vocalrider::Settings s;
    s.target = pTarget->load(); s.vocalSens = pVocal->load(); s.musicSens = pMusic->load();
    s.fast = pAttack->load() > 0.5f;
    s.rangeMin = pMin->load(); s.rangeMax = pMax->load(); s.idle = pIdle->load();
    s.mode = juce::roundToInt (pMode->load()); s.rider = pRider->load(); s.held = riderHeld.load();
    s.outDb = pOut->load(); s.bypassed = isBypassed();
    return s;
}

void ExclaVocalRiderProcessor::prepareToPlay (double sampleRate, int)
{
    preparedChannels = juce::jlimit (1, 2, getMainBusNumOutputChannels());
    engine.setSettings (readSettings());
    engine.prepare (sampleRate, preparedChannels);
}

void ExclaVocalRiderProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
    // the instrumental on the sidechain, when the host routes one
    const float* sc[2] = { nullptr, nullptr };
    int scCh = 0;
    if (getBusCount (true) > 1)
        if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
        {
            auto scBuf = getBusBuffer (buffer, true, 1);
            scCh = juce::jmin (2, scBuf.getNumChannels());
            for (int c = 0; c < scCh; ++c) sc[c] = scBuf.getReadPointer (c);
        }
    musicConnected = scCh > 0;
    engine.setSettings (readSettings());
    float* ptrs[2] = { buffer.getWritePointer (0), ch > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n, scCh > 0 ? sc : nullptr, scCh);
    storeMax (outPeak, engine.outPeak.load());
}

//==============================================================================
const juce::StringArray& ExclaVocalRiderProcessor::presetNames() const
{
    static const juce::StringArray n { "Default", "Lead Vox", "Rap", "Gentle", "Wide", "Podcast", "Backing", "Live", "Quiet", "Big Mix" };
    return n;
}

void ExclaVocalRiderProcessor::presetValues (int index)
{
    using namespace VrIDs;
    switch (index)
    {
        case 1: setParam (target, -18.0f); break;
        case 2: setParam (target, -16.0f); setParam (attack, 1.0f); setParam (rangeMin, -8.0f); break;
        case 3: setParam (rangeMin, -3.0f); setParam (rangeMax, 3.0f); break;
        case 4: setParam (rangeMin, -12.0f); setParam (rangeMax, 12.0f); break;
        case 5: setParam (target, -20.0f); setParam (attack, 1.0f); setParam (rangeMin, -9.0f); setParam (rangeMax, 9.0f); setParam (vocalSens, -3.0f); break;
        case 6: setParam (target, -26.0f); setParam (rangeMin, -4.0f); setParam (rangeMax, 4.0f); break;
        case 7: setParam (vocalSens, -6.0f); setParam (attack, 1.0f); break;
        case 8: setParam (vocalSens, 6.0f); setParam (idle, -3.0f); setParam (rangeMax, 9.0f); break;
        case 9: setParam (musicSens, 6.0f); setParam (target, -19.0f); break;
        default: break;   // Default: the parameter defaults
    }
}

juce::AudioProcessorEditor* ExclaVocalRiderProcessor::createEditor() { return new ExclaVocalRiderEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ExclaVocalRiderProcessor(); }
