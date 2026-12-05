#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/PlatesEngine.h"

namespace PlIDs
{
    inline constexpr const char* input    = "input";
    inline constexpr const char* plate    = "plate";      // A / B / C / D
    inline constexpr const char* damper   = "damper";     // 0..10
    inline constexpr const char* bassCut  = "basscut";    // 0..3
    inline constexpr const char* treble   = "treble";
    inline constexpr const char* eqOn     = "eqon";
    inline constexpr const char* predelay = "predelay";
    inline constexpr const char* drive    = "drive";
    inline constexpr const char* mix      = "mix";
    inline constexpr const char* analog   = "analog";
    inline constexpr const char* outL     = "outl";
    inline constexpr const char* outR     = "outr";
    inline constexpr const char* link     = "link";       // the two output faders move together (interface)
    inline constexpr const char* collapse = "collapse";
    inline constexpr const char* power    = "bypass";
}

class ExclaPlatesProcessor final : public excla::ProcessorBase
{
public:
    ExclaPlatesProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    std::array<std::atomic<float>, 2> inPeak { 0.0f, 0.0f }, outPeak { 0.0f, 0.0f };

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::plates::Settings readSettings() const;

    excla::plates::Engine engine;
    std::atomic<float> *pIn, *pPlate, *pDamper, *pBassCut, *pTreble, *pEqOn, *pPredelay, *pDrive, *pMix, *pAnalog, *pOutL, *pOutR, *pCollapse;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaPlatesProcessor)
};
