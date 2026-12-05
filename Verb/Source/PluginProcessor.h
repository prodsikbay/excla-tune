#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/VerbEngine.h"

namespace VerbIDs
{
    inline constexpr const char* mix       = "mix";        // 0..100 %
    inline constexpr const char* predelay  = "predelay";   // 0..500 ms
    inline constexpr const char* decay     = "decay";      // 0.2..70 s
    inline constexpr const char* highFreq  = "highfreq";   // 200..20000 Hz
    inline constexpr const char* highShelf = "highshelf";  // -24..0 dB
    inline constexpr const char* bassFreq  = "bassfreq";   // 100..10000 Hz
    inline constexpr const char* bassMult  = "bassmult";   // 0.25..4 X
    inline constexpr const char* size      = "size";       // 0..100 %
    inline constexpr const char* attack    = "attack";     // 0..100 %
    inline constexpr const char* early     = "earlydiff";  // 0..100 %
    inline constexpr const char* late      = "latediff";   // 0..100 %
    inline constexpr const char* modRate   = "modrate";    // 0.01..10 Hz
    inline constexpr const char* modDepth  = "moddepth";   // 0..100 %
    inline constexpr const char* highCut   = "highcut";    // 200..20000 Hz
    inline constexpr const char* lowCut    = "lowcut";     // 10..2000 Hz
    inline constexpr const char* mode      = "mode";       // 22 modes
    inline constexpr const char* color     = "color";      // 1970s, 1980s, Now
    inline constexpr const char* power     = "bypass";
}

namespace verbfmt
{
    juce::String pct (float v);
    juce::String ms (float v);
    juce::String sec (float v);
    juce::String hz (float v);
    juce::String db (float v);
    juce::String mult (float v);
    juce::String rate (float v);
}

class ExclaVerbProcessor final : public excla::ProcessorBase
{
public:
    ExclaVerbProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::verb::Settings readSettings() const;

    excla::verb::Engine engine;
    std::atomic<float> *pMix = nullptr, *pPre = nullptr, *pDecay = nullptr, *pHF = nullptr, *pHS = nullptr, *pBF = nullptr, *pBM = nullptr,
                       *pSize = nullptr, *pAtt = nullptr, *pEarly = nullptr, *pLate = nullptr, *pRate = nullptr, *pDepth = nullptr,
                       *pHC = nullptr, *pLC = nullptr, *pMode = nullptr, *pColor = nullptr;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaVerbProcessor)
};
