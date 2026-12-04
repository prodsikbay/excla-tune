#pragma once

#include <JuceHeader.h>
#include "dsp/FetEngine.h"

namespace SevenSixIDs
{
    inline constexpr const char* input      = "input";
    inline constexpr const char* output     = "output";
    inline constexpr const char* attack     = "attack";
    inline constexpr const char* release    = "release";
    inline constexpr const char* ratio      = "ratio";      // 4:1 / 8:1 / 12:1 / 20:1 / All
    inline constexpr const char* revision   = "revision";   // Bluey / Blacky
    inline constexpr const char* analog     = "analog";     // 50 Hz / 60 Hz / Off
    inline constexpr const char* meter      = "meter";      // GR / In / Out
    inline constexpr const char* autoMakeup = "autoMakeup";
    inline constexpr const char* comp       = "comp";       // compression on/off
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* trim       = "trim";
    inline constexpr const char* bypass     = "bypass";
}

class ExclaSevenSixProcessor final : public juce::AudioProcessor,
                                     private juce::AudioProcessorValueTreeState::Listener,
                                     private juce::AsyncUpdater
{
public:
    ExclaSevenSixProcessor();
    ~ExclaSevenSixProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // presets live in the plugin's own menu (click the EXCLA 76 header), so hosts see no program parameter
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;

    static const juce::StringArray& presetNames();
    void applyPreset (int index);
    int getPresetIndex() const noexcept { return presetIndex.load(); }

    float uiScale = 0.52f;

    // metering, written by the audio thread and taken by the editor
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f }, grNow { 0.0f };
    std::atomic<double> inAvgSum { 0.0 }, outAvgSum { 0.0 };
    std::atomic<int> avgCount { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::sevensix::Settings readSettings() const;
    void parameterChanged (const juce::String& id, float) override;
    void handleAsyncUpdate() override;
    void resyncAutoMakeup();
    double programOutput() const;
    static void storeMax (std::atomic<float>& a, float v) noexcept
    {
        float cur = a.load (std::memory_order_relaxed);
        while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    }

    excla::sevensix::Engine engine;
    std::atomic<float>* pIn = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pAttack = nullptr;
    std::atomic<float>* pRelease = nullptr;
    std::atomic<float>* pRatio = nullptr;
    std::atomic<float>* pRevision = nullptr;
    std::atomic<float>* pAnalog = nullptr;
    std::atomic<float>* pAuto = nullptr;
    std::atomic<float>* pComp = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pTrim = nullptr;
    std::atomic<float>* pBypass = nullptr;
    juce::AudioProcessorParameter* bypassParam = nullptr;
    std::atomic<int> presetIndex { 0 };
    std::atomic<double> makeupRef { 0.0 }; // Auto Makeup: the program level Output was last matched to
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaSevenSixProcessor)
};
