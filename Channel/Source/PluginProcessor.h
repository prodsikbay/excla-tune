#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/ChannelEngine.h"

namespace ChIDs
{
    inline constexpr const char* line = "line";        inline constexpr const char* mic = "mic";
    inline constexpr const char* analog = "analog";    inline constexpr const char* pad = "pad";        inline constexpr const char* phase = "phase";
    inline constexpr const char* hpf = "hpf";          inline constexpr const char* lpf = "lpf";        inline constexpr const char* split = "split";
    inline constexpr const char* eqType = "eqtype";    inline constexpr const char* eqIn = "eqin";
    inline constexpr const char* hfGain = "hfgain";    inline constexpr const char* hfFreq = "hffreq";  inline constexpr const char* hfBell = "hfbell";
    inline constexpr const char* hmfGain = "hmfgain";  inline constexpr const char* hmfFreq = "hmffreq"; inline constexpr const char* hmfQ = "hmfq";
    inline constexpr const char* lmfGain = "lmfgain";  inline constexpr const char* lmfFreq = "lmffreq"; inline constexpr const char* lmfQ = "lmfq";
    inline constexpr const char* lfGain = "lfgain";    inline constexpr const char* lfFreq = "lffreq";  inline constexpr const char* lfBell = "lfbell";
    inline constexpr const char* eqToSc = "eqtosc";    inline constexpr const char* dynToOut = "dyntoout";
    inline constexpr const char* ratio = "ratio";      inline constexpr const char* cThresh = "cthresh";
    inline constexpr const char* cRelease = "crelease"; inline constexpr const char* cFast = "cfast";
    inline constexpr const char* gRange = "grange";    inline constexpr const char* gThresh = "gthresh";
    inline constexpr const char* gRelease = "grelease"; inline constexpr const char* gFast = "gfast";  inline constexpr const char* gate = "gate";
    inline constexpr const char* output = "output";    inline constexpr const char* meter = "meter";
    inline constexpr const char* power = "bypass";
}

class ExclaChannelProcessor final : public excla::ProcessorBase
{
public:
    ExclaChannelProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    std::array<std::atomic<float>, 2> inPeak {}, outPeak {};
    std::atomic<float> grDb { 0.0f };

protected:
    void presetValues (int index) override;
    bool keepOnPreset (const juce::String& id) const override { return id == ChIDs::meter; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::channel::Settings readSettings() const;
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    excla::channel::Engine engine;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaChannelProcessor)
};
