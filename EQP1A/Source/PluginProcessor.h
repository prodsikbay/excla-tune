#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/PultecEngine.h"

namespace EQIDs
{
    inline constexpr const char* lowBoost  = "lboost";
    inline constexpr const char* lowAtten  = "latten";
    inline constexpr const char* lowFreq   = "lfreq";     // 20 / 30 / 60 / 100 Hz
    inline constexpr const char* highBoost = "hboost";
    inline constexpr const char* bandwidth = "bandwidth";
    inline constexpr const char* highFreq  = "hfreq";     // 3 / 4 / 5 / 8 / 10 / 12 / 16 kHz
    inline constexpr const char* highAtten = "hatten";
    inline constexpr const char* attenSel  = "attensel";  // 5 / 10 / 20 kHz
    inline constexpr const char* eqIn      = "in";
    inline constexpr const char* mains     = "mains";     // Off / 50 Hz / 60 Hz
    inline constexpr const char* gain      = "gain";
    inline constexpr const char* power     = "bypass";
}

class ExclaEQP1AProcessor final : public excla::ProcessorBase
{
public:
    ExclaEQP1AProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    excla::VUFeed vuOut;

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::eqp1a::Settings readSettings() const;

    excla::eqp1a::Engine engine;
    std::atomic<float> *pLowBoost, *pLowAtten, *pLowFreq, *pHighBoost, *pBandwidth, *pHighFreq, *pHighAtten, *pAttenSel, *pIn, *pMains, *pGain;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaEQP1AProcessor)
};
