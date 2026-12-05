#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/DoublerEngine.h"

namespace DbIDs
{
    inline constexpr const char* direct    = "direct";
    inline constexpr const char* dGain     = "dgain";
    inline constexpr const char* dPan      = "dpan";
    inline constexpr const char* align     = "align";
    inline constexpr const char* fbHp      = "fbhp";
    inline constexpr const char* range     = "range";      // 20 Hz / 80 Hz
    inline constexpr const char* modReset  = "modreset";   // momentary
    inline constexpr const char* lowOn     = "lon";
    inline constexpr const char* lowGain   = "lgain";
    inline constexpr const char* lowFreq   = "lfreq";
    inline constexpr const char* highOn    = "hon";
    inline constexpr const char* highGain  = "hgain";
    inline constexpr const char* highFreq  = "hfreq";
    inline constexpr const char* output    = "output";
    inline constexpr const char* power     = "bypass";

    // per voice: "v1on", "v1gain" ... "v2rate"
    inline juce::String v (int voice, const char* what) { return "v" + juce::String (voice + 1) + what; }
    inline constexpr const char* on = "on";
    inline constexpr const char* gain = "gain";
    inline constexpr const char* pan = "pan";
    inline constexpr const char* delay = "delay";
    inline constexpr const char* fdbk = "fdbk";
    inline constexpr const char* oct = "oct";
    inline constexpr const char* detune = "detune";
    inline constexpr const char* depth = "depth";
    inline constexpr const char* rate = "rate";
}

class ExclaDoublerProcessor final : public excla::ProcessorBase
{
public:
    ExclaDoublerProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 2.0; }

    const juce::StringArray& presetNames() const override;

    std::array<std::atomic<float>, 2> outPeak { 0.0f, 0.0f };
    double currentSampleRate() const noexcept { return lastRate.load(); }

protected:
    void presetValues (int index) override;
    bool keepOnPreset (const juce::String& id) const override { return id == DbIDs::modReset; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::doubler::Settings readSettings();

    excla::doubler::Engine engine;
    struct VoicePtrs { std::atomic<float> *on, *gain, *pan, *delay, *fdbk, *oct, *detune, *depth, *rate; };
    std::array<VoicePtrs, excla::doubler::kVoices> pv {};
    std::atomic<float> *pDirect, *pDGain, *pDPan, *pAlign, *pFbHp, *pRange, *pModReset, *pLowOn, *pLowGain, *pLowFreq,
                       *pHighOn, *pHighGain, *pHighFreq, *pOutput;
    int preparedChannels = 0;
    bool preparedStereoIn = true;
    bool lastResetState = false;
    int resetCount = 0;
    std::atomic<double> lastRate { 48000.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaDoublerProcessor)
};
