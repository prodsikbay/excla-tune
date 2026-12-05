#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/NiceVoxEngine.h"

namespace NvIDs
{
    inline constexpr const char* voice     = "voice";      // MALE / FEMALE
    inline constexpr const char* low       = "low";
    inline constexpr const char* mid       = "mid";
    inline constexpr const char* high      = "high";
    inline constexpr const char* lowOn     = "lowon";
    inline constexpr const char* midOn     = "midon";
    inline constexpr const char* highOn    = "highon";
    inline constexpr const char* solo      = "solo";       // none / low / mid / high
    inline constexpr const char* highMode  = "highmode";   // SIBILANCE / HIGH
    inline constexpr const char* midLo     = "midlo";
    inline constexpr const char* midHi     = "midhi";
    inline constexpr const char* delta     = "delta";
    inline constexpr const char* dynOn     = "dynon";
    inline constexpr const char* dyn       = "dyn";
    inline constexpr const char* out       = "out";
    inline constexpr const char* speed     = "speed";      // FAST / MEDIUM / SLOW
    inline constexpr const char* precision = "precision";  // SHARP / MEDIUM / SMOOTH
    inline constexpr const char* power     = "bypass";
}

class ExclaNiceVoxProcessor final : public excla::ProcessorBase
{
public:
    ExclaNiceVoxProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    float curvePoint (int i) const noexcept { return engine.curve[(size_t) juce::jlimit (0, excla::nicevox::kCurvePoints - 1, i)].load(); }
    std::atomic<float> outPeak { 0.0f };

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::nicevox::Settings readSettings() const;

    excla::nicevox::Engine engine;
    std::atomic<float> *pVoice, *pAmt[3], *pOn[3], *pSolo, *pHighMode, *pMidLo, *pMidHi, *pDelta, *pDynOn, *pDyn, *pOut, *pSpeed, *pPrecision;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaNiceVoxProcessor)
};
