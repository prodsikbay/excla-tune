#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/MV2Engine.h"

namespace MvIDs
{
    inline constexpr const char* low   = "low";    // LOW LEVEL: 0..48
    inline constexpr const char* high  = "high";   // HIGH LEVEL: 0..-48 dBFS
    inline constexpr const char* out   = "out";    // OUTPUT: 0..-48 dB
    inline constexpr const char* power = "bypass";
}

class ExclaMV2Processor final : public excla::ProcessorBase
{
public:
    ExclaMV2Processor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    float boostDb() const noexcept { return engine.boostNow.load(); }
    float cutDb() const noexcept { return engine.cutNow.load(); }
    float maxBoostDb() const noexcept { return engine.maxBoostShown.load(); }
    float maxCutDb() const noexcept { return engine.maxCutShown.load(); }
    float maxOutput() const noexcept { return engine.maxOutShown.load(); }
    void clearMaxima() noexcept { engine.clearMaxima(); }
    std::atomic<float> outPeak { 0.0f };

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::mv2::Settings readSettings() const;

    excla::mv2::Engine engine;
    std::atomic<float> *pLow = nullptr, *pHigh = nullptr, *pOut = nullptr;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaMV2Processor)
};
