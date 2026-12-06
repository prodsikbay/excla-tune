#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/MovementEngine.h"

namespace MvIDs
{
    inline constexpr const char* sync    = "sync";      // MANUAL / SYNC
    inline constexpr const char* hz      = "hz";
    inline constexpr const char* factor  = "factor";    // x0.25 .. x100
    inline constexpr const char* wave    = "wave";      // sine / triangle / saw up / saw down / square
    inline constexpr const char* amOn    = "amon";
    inline constexpr const char* amDepth = "amdepth";
    inline constexpr const char* amPhase = "amphase";   // 0 / 90 / 180 / 270
    inline constexpr const char* fmOn    = "fmon";
    inline constexpr const char* fmDepth = "fmdepth";
    inline constexpr const char* fmPhase = "fmphase";
    inline constexpr const char* rotOn   = "roton";
    inline constexpr const char* center  = "center";
    inline constexpr const char* range   = "range";
    inline constexpr const char* panOn    = "panon";
    inline constexpr const char* panDepth = "pandepth";
    inline constexpr const char* panPhase = "panphase";  // 0 / 90 / 180 / 270
    inline constexpr const char* gain    = "gain";
    inline constexpr const char* mix     = "mix";
    inline constexpr const char* power   = "bypass";
}

class ExclaMovementProcessor final : public excla::ProcessorBase
{
public:
    ExclaMovementProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    std::array<std::atomic<float>, 2> outPeak { 0.0f, 0.0f };
    std::atomic<float> rotationAngle { 0.0f };   // degrees, for the display
    std::atomic<float> panPosition { 0.0f };     // -1 left .. +1 right, for the display
    std::atomic<double> hostBpm { 120.0 };

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::movement::Settings readSettings() const;

    excla::movement::Engine engine;
    std::atomic<float> *pSync, *pHz, *pFactor, *pWave, *pAmOn, *pAmDepth, *pAmPhase, *pFmOn, *pFmDepth, *pFmPhase, *pRotOn, *pCenter,
                       *pRange, *pPanOn, *pPanDepth, *pPanPhase, *pGain, *pMix;
    int preparedChannels = 0;
    bool preparedStereoIn = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaMovementProcessor)
};
