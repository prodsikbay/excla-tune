#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/FlangerEngine.h"

namespace FlIDs
{
    inline constexpr const char* mix      = "mix";
    inline constexpr const char* mixInv   = "mixinv";
    inline constexpr const char* feedback = "feedback";
    inline constexpr const char* fbInv    = "fbinv";
    inline constexpr const char* filterOn = "filter";
    inline constexpr const char* fType    = "ftype";     // Low Pass / High Pass
    inline constexpr const char* fFreq    = "ffreq";
    inline constexpr const char* delay    = "delay";
    inline constexpr const char* tape     = "tape";
    inline constexpr const char* rate     = "rate";      // Hz (manual)
    inline constexpr const char* sync     = "sync";      // off = M (manual), on = host tempo
    inline constexpr const char* division = "division";  // the sweep period when synced
    inline constexpr const char* depth    = "depth";
    inline constexpr const char* link     = "link";      // rate and depth move together (interface)
    inline constexpr const char* wave     = "wave";
    inline constexpr const char* stop     = "stop";
    inline constexpr const char* stereo   = "stereo";
    inline constexpr const char* gain     = "gain";
    inline constexpr const char* power    = "bypass";
}

namespace excla::flanger
{
    struct Division { const char* name; double beats; };
    inline constexpr Division kDivisions[] = { { "1/16", 0.25 }, { "1/8T", 1.0 / 3.0 }, { "1/8", 0.5 }, { "1/4T", 2.0 / 3.0 }, { "1/4", 1.0 },
                                               { "1/4D", 1.5 }, { "1/2", 2.0 }, { "1/2D", 3.0 }, { "1 BAR", 4.0 }, { "2 BAR", 8.0 },
                                               { "4 BAR", 16.0 }, { "8 BAR", 32.0 }, { "16 BAR", 64.0 } };
    inline constexpr int kNumDivisions = (int) (sizeof (kDivisions) / sizeof (kDivisions[0]));
    inline constexpr int kDefaultDivision = 8;   // 1 BAR
}

class ExclaFlangerProcessor final : public excla::ProcessorBase
{
public:
    ExclaFlangerProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    std::array<std::atomic<float>, 2> outPeak { 0.0f, 0.0f };
    std::atomic<double> hostBpm { 0.0 };
    float lfo (int c) const noexcept { return engine.lfoNow[(size_t) (c & 1)].load(); }
    float lfoPhase() const noexcept { return engine.phaseNow.load(); }

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    excla::flanger::Engine engine;
    std::atomic<float> *pMix, *pMixInv, *pFb, *pFbInv, *pFilterOn, *pFType, *pFFreq, *pDelay, *pTape, *pRate, *pSync, *pDiv, *pDepth,
                       *pWave, *pStop, *pStereo, *pGain;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaFlangerProcessor)
};
