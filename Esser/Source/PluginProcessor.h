#pragma once

#include <JuceHeader.h>
#include "dsp/EsserEngine.h"

namespace EsserIDs
{
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* atten     = "atten";
    inline constexpr const char* frequency = "frequency";
    inline constexpr const char* mode      = "mode";      // Split / Broadband
    inline constexpr const char* filter    = "filter";    // Highpass / Bandpass
    inline constexpr const char* slope     = "slope";     // 12 / 24 dB/oct
    inline constexpr const char* monitor   = "monitor";   // Audio / S-Chain
    inline constexpr const char* output    = "output";
    inline constexpr const char* bypass    = "bypass";
}

class ExclaEsserProcessor final : public juce::AudioProcessor
{
public:
    ExclaEsserProcessor();
    ~ExclaEsserProcessor() override = default;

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

    float uiScale = 0.85f;

    // metering, written by the audio thread and taken by the editor
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f }, grPeak { 0.0f };

    // analyzer: mono input samples for the spectrum display (single producer, single consumer)
    int readAnalyzer (float* dest, int maxSamples);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::esser::Settings readSettings() const;
    static void storeMax (std::atomic<float>& a, float v) noexcept
    {
        float cur = a.load (std::memory_order_relaxed);
        while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    }

    excla::esser::Engine engine;
    std::atomic<float>* pThr = nullptr;
    std::atomic<float>* pAtten = nullptr;
    std::atomic<float>* pFreq = nullptr;
    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pFilter = nullptr;
    std::atomic<float>* pSlope = nullptr;
    std::atomic<float>* pMonitor = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pBypass = nullptr;
    juce::AudioProcessorParameter* bypassParam = nullptr;
    std::atomic<int> presetIndex { 0 };

    juce::AbstractFifo fifo { 16384 };
    std::vector<float> fifoData = std::vector<float> (16384, 0.0f);
    std::vector<float> monoScratch;
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaEsserProcessor)
};
