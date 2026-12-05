#pragma once

#include <JuceHeader.h>
#include "dsp/MultibandEngine.h"

namespace MBIDs
{
    // per band: "b1_freq" ... "b6_freq"
    inline constexpr const char* on      = "on";
    inline constexpr const char* freq    = "freq";
    inline constexpr const char* q       = "q";
    inline constexpr const char* thresh  = "thresh";
    inline constexpr const char* gain    = "gain";
    inline constexpr const char* range   = "range";
    inline constexpr const char* attack  = "attack";
    inline constexpr const char* release = "release";
    inline constexpr const char* solo    = "solo";
    inline constexpr const char* bypass  = "byp";

    inline juce::String band (int b, const char* name) { return "b" + juce::String (b + 1) + "_" + name; }

    // global
    inline constexpr const char* mode    = "mode";    // Multiband / Wideband
    inline constexpr const char* detect  = "detect";  // RMS / Peak
    inline constexpr const char* knee    = "knee";
    inline constexpr const char* output  = "output";
    inline constexpr const char* mix     = "mix";
    inline constexpr const char* power   = "bypass";  // plugin bypass
}

class ExclaMBProcessor final : public juce::AudioProcessor
{
public:
    ExclaMBProcessor();
    ~ExclaMBProcessor() override = default;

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

    // presets live in the plugin's own preset bar, so hosts see no program parameter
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

    float uiScale = 0.62f;
    int selectedBand = 2;

    // metering, written by the audio thread and taken by the editor
    std::atomic<float> inPeak { 0.0f };
    std::array<std::atomic<float>, 2> outPeak {};
    std::array<std::atomic<float>, excla::mb::kBands> bandChange {}; // current gain change per band (dB)

    // analyzer: mono input samples for the spectrum display (single producer, single consumer)
    int readAnalyzer (float* dest, int maxSamples);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::mb::Settings readSettings() const;
    static void storeMax (std::atomic<float>& a, float v) noexcept
    {
        float cur = a.load (std::memory_order_relaxed);
        while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    }

    struct BandParams
    {
        std::atomic<float>* on = nullptr; std::atomic<float>* freq = nullptr; std::atomic<float>* q = nullptr;
        std::atomic<float>* thresh = nullptr; std::atomic<float>* gain = nullptr; std::atomic<float>* range = nullptr;
        std::atomic<float>* attack = nullptr; std::atomic<float>* release = nullptr;
        std::atomic<float>* solo = nullptr; std::atomic<float>* bypass = nullptr;
    };

    excla::mb::Engine engine;
    std::array<BandParams, excla::mb::kBands> bp;
    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pDetect = nullptr;
    std::atomic<float>* pKnee = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pBypass = nullptr;
    juce::AudioProcessorParameter* bypassParam = nullptr;
    std::atomic<int> presetIndex { 0 };

    juce::AbstractFifo fifo { 16384 };
    std::vector<float> fifoData = std::vector<float> (16384, 0.0f);
    std::vector<float> monoScratch;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaMBProcessor)
};
