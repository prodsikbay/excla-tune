#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/NS1Engine.h"

namespace NsIDs
{
    inline constexpr const char* amount = "amount";   // the fader: how much noise to suppress (0..100)
    inline constexpr const char* power  = "bypass";
}

class ExclaNS1Processor final : public excla::ProcessorBase
{
public:
    ExclaNS1Processor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    float attenuationDb() const noexcept { return engine.attenuation.load(); }
    std::atomic<float> outPeak { 0.0f };

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::ns1::Settings readSettings() const;

    excla::ns1::Engine engine;
    std::atomic<float>* pAmount = nullptr;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaNS1Processor)
};
