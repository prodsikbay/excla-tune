#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/ExciterEngine.h"

namespace ExciterIDs
{
    inline constexpr const char* mode   = "mode";    // BP / MIX1 / MIX2 / AX
    inline constexpr const char* axMix  = "axmix";   // 0 .. 10
    inline constexpr const char* input  = "input";
    inline constexpr const char* output = "output";
    inline constexpr const char* meter  = "meter";   // In / Out / AX
    inline constexpr const char* analog = "analog";  // Off / 50 Hz / 60 Hz
    inline constexpr const char* noise  = "noise";   // OFF .. ORIG
    inline constexpr const char* power  = "bypass";
}

class ExclaExciterProcessor final : public excla::ProcessorBase
{
public:
    ExclaExciterProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    excla::VUFeed vuIn, vuOut, vuAx;
    std::atomic<float> outPeak { 0.0f };

protected:
    void presetValues (int index) override;
    bool keepOnPreset (const juce::String& id) const override { return id == ExciterIDs::meter; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::exciter::Settings readSettings() const;

    excla::exciter::Engine engine;
    std::atomic<float> *pMode, *pAxMix, *pInput, *pOutput, *pAnalog, *pNoise;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaExciterProcessor)
};
