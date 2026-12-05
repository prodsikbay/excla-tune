#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/SaturatorEngine.h"

namespace SatIDs
{
    inline constexpr const char* input    = "input";
    inline constexpr const char* output   = "output";
    inline constexpr const char* routing  = "routing";   // MONO / M/S / ST
    inline constexpr const char* meter    = "meter";     // IN / OUT
    inline constexpr const char* preOn    = "preon";
    inline constexpr const char* preType  = "pretype";   // LOW / BELL / HIGH
    inline constexpr const char* preGain  = "pregain";
    inline constexpr const char* preFreq  = "prefreq";
    inline constexpr const char* preQ     = "preq";
    inline constexpr const char* postOn   = "poston";
    inline constexpr const char* postType = "posttype";
    inline constexpr const char* postGain = "postgain";
    inline constexpr const char* postFreq = "postfreq";
    inline constexpr const char* postQ    = "postq";
    inline constexpr const char* compOn   = "compon";
    inline constexpr const char* ratio    = "ratio";
    inline constexpr const char* xover    = "xover";     // LOW / HIGH
    inline constexpr const char* xfreq    = "xfreq";     // 80 / 160 / 380 / 750 / 1.5k / 3k
    inline constexpr const char* mode     = "mode";      // TG / REDD / OFF
    inline constexpr const char* drive    = "drive";
    inline constexpr const char* blend    = "blend";
    inline constexpr const char* mix      = "mix";
    inline constexpr const char* power    = "bypass";
}

class ExclaSaturatorProcessor final : public excla::ProcessorBase
{
public:
    ExclaSaturatorProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    excla::VUFeed vuIn, vuOut;
    std::atomic<float> inPeak { 0.0f };       // highest input peak since the editor last looked
    std::atomic<float> limiterMin { 1.0f };   // lowest output-limiter gain since the editor last looked

protected:
    void presetValues (int index) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::saturator::Settings readSettings() const;

    excla::saturator::Engine engine;
    std::atomic<float> *pIn, *pOut, *pRouting, *pPreOn, *pPreType, *pPreGain, *pPreFreq, *pPreQ, *pPostOn, *pPostType, *pPostGain,
                       *pPostFreq, *pPostQ, *pCompOn, *pRatio, *pXover, *pXfreq, *pMode, *pDrive, *pBlend, *pMix;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaSaturatorProcessor)
};
