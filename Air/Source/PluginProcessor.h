#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/AirEngine.h"

namespace AirIDs
{
    inline constexpr const char* mid   = "mid";    // MID AIR: 0..100
    inline constexpr const char* high  = "high";   // HIGH AIR: 0..100
    inline constexpr const char* trim  = "trim";   // TRIM: -12..+12 dB
    inline constexpr const char* link  = "link";   // the two knobs move together
    inline constexpr const char* power = "bypass";
}

class ExclaAirProcessor final : public excla::ProcessorBase
{
public:
    ExclaAirProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    // the output meter: the peak since the last call, and the RMS (300 ms) now
    float takePeak() noexcept { return engine.outPeak.exchange (0.0f); }
    float rmsPower() const noexcept { return engine.outRms.load(); }
    float midLiftDb() const noexcept { return engine.boostMid.load(); }
    float highLiftDb() const noexcept { return engine.boostHigh.load(); }

protected:
    void presetValues (int index) override;
    bool keepOnPreset (const juce::String& id) const override { return id == AirIDs::link; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::air::Settings readSettings() const;

    excla::air::Engine engine;
    std::atomic<float> *pMid = nullptr, *pHigh = nullptr, *pTrim = nullptr;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaAirProcessor)
};
