#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/TapeEngine.h"

namespace TpIDs
{
    inline constexpr const char* formula   = "formula";    // 888 / 811 / 815
    inline constexpr const char* speed     = "speed";      // 7.5 / 15 ips
    inline constexpr const char* bias      = "bias";       // NOM / +3 / +5
    inline constexpr const char* tracks    = "tracks";     // 2 / 3 / 2+3
    inline constexpr const char* input     = "input";
    inline constexpr const char* output    = "output";
    inline constexpr const char* link      = "link";       // input and output move in opposite directions (interface)
    inline constexpr const char* wowRate   = "wowrate";
    inline constexpr const char* wowDepth  = "wowdepth";
    inline constexpr const char* flutRate  = "flutrate";
    inline constexpr const char* flutDepth = "flutdepth";
    inline constexpr const char* noise     = "noise";
    inline constexpr const char* sat       = "sat";
    inline constexpr const char* dType     = "dtype";      // SLAP / FDBK
    inline constexpr const char* dMode     = "dmode";      // INSERT / SEND-RETURN
    inline constexpr const char* dSync     = "dsync";
    inline constexpr const char* dTime     = "dtime";
    inline constexpr const char* dDiv      = "ddiv";
    inline constexpr const char* dLevel    = "dlevel";
    inline constexpr const char* hp        = "hp";
    inline constexpr const char* lp        = "lp";
    inline constexpr const char* vuSource  = "vusource";   // IN / OUT
    inline constexpr const char* power     = "bypass";
}

namespace tapediv
{
    // tempo divisions for SYNC: the name, the four-cell display code and the length in beats
    struct Div { const char* name; const char* code; double beats; };
    inline constexpr Div list[] = { { "1/32T", "32T", 1.0 / 12.0 }, { "1/32", "1/32", 0.125 }, { "1/16T", "16T", 1.0 / 6.0 },
                                    { "1/16", "1/16", 0.25 }, { "1/16D", "16D", 0.375 }, { "1/8T", "1/8T", 1.0 / 3.0 },
                                    { "1/8", "1/8", 0.5 }, { "1/8D", "1/8D", 0.75 }, { "1/4T", "1/4T", 2.0 / 3.0 },
                                    { "1/4", "1/4", 1.0 }, { "1/4D", "1/4D", 1.5 }, { "1/2T", "1/2T", 4.0 / 3.0 },
                                    { "1/2", "1/2", 2.0 }, { "1/2D", "1/2D", 3.0 }, { "1/1", "1/1", 4.0 } };
    inline constexpr int count = (int) (sizeof (list) / sizeof (list[0]));
}

class ExclaTapeProcessor final : public excla::ProcessorBase
{
public:
    ExclaTapeProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    std::atomic<float> inRms { 0.0f }, outRms { 0.0f };   // for the VU (latest block)
    std::atomic<bool> transportRunning { false };
    std::atomic<double> hostBpm { 120.0 };

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::tape::Settings readSettings() const;

    excla::tape::Engine engine;
    std::atomic<float> *pFormula, *pSpeed, *pBias, *pTracks, *pIn, *pOut, *pWowRate, *pWowDepth, *pFlutRate, *pFlutDepth, *pNoise, *pSat,
                       *pDType, *pDMode, *pDSync, *pDTime, *pDDiv, *pDLevel, *pHp, *pLp;
    int preparedChannels = 0;
    double bpm = 120.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaTapeProcessor)
};
