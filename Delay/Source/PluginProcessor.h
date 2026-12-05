#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/DelayEngine.h"

namespace DlIDs
{
    inline constexpr const char* note     = "note";       // the note value (BPM / HOST)
    inline constexpr const char* ms       = "ms";         // the time (MS)
    inline constexpr const char* sync     = "sync";       // BPM / HOST / MS
    inline constexpr const char* bpm      = "bpm";        // the tempo in BPM mode (TAP sets it)
    inline constexpr const char* mode     = "mode";       // L / Ping Pong / Dual / R
    inline constexpr const char* feedback = "feedback";
    inline constexpr const char* hp       = "hipass";
    inline constexpr const char* lp       = "lopass";
    inline constexpr const char* link     = "link";       // the filters move together (interface)
    inline constexpr const char* depth    = "depth";
    inline constexpr const char* rate     = "rate";
    inline constexpr const char* mix      = "mix";
    inline constexpr const char* out      = "output";
    inline constexpr const char* analog   = "analog";
    inline constexpr const char* lofi     = "lofi";
    inline constexpr const char* power    = "bypass";
}

class ExclaDelayProcessor final : public excla::ProcessorBase
{
public:
    ExclaDelayProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override;

    const juce::StringArray& presetNames() const override;

    // the delay time the settings ask for, and the tempo it is worked out from (BPM or the host's)
    double delayMsFor (double tempo) const;
    double tempo() const;

    std::array<std::atomic<float>, 2> outPeak { 0.0f, 0.0f };
    std::atomic<double> hostBpm { 0.0 };   // 0 until the host reports a tempo
    int tickCount() const noexcept { return engine.tickCount(); }

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::delay::Settings readSettings() const;

    excla::delay::Engine engine;
    std::atomic<float> *pNote, *pMs, *pSync, *pBpm, *pMode, *pFeedback, *pHp, *pLp, *pDepth, *pRate, *pMix, *pOut, *pAnalog, *pLofi;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaDelayProcessor)
};
