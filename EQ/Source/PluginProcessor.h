#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/EQEngine.h"

namespace EqIDs
{
    // per band: b1on, b1type, b1freq, b1gain, b1q, b1slope, b1place ... b6place
    inline juce::String band (int b, const char* what) { return "b" + juce::String (b + 1) + what; }
    inline constexpr const char* output   = "output";     // dB
    inline constexpr const char* scale    = "scale";      // GAIN SCALE, %
    inline constexpr const char* autoGain = "autogain";
    inline constexpr const char* power    = "bypass";
}

// the analyzer's feed: the latest samples (mono), written by the audio thread and read by the interface
struct AnalyzerTap
{
    static constexpr int kSize = 16384;
    void push (const float* l, const float* r, int n) noexcept
    {
        const uint32_t w = write.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
            buf[(size_t) ((w + (uint32_t) i) & (kSize - 1))].store (r != nullptr ? 0.5f * (l[i] + r[i]) : l[i], std::memory_order_relaxed);
        write.store (w + (uint32_t) n, std::memory_order_release);
    }
    // the latest n samples, oldest first
    void latest (float* out, int n) const noexcept
    {
        const uint32_t w = write.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i) out[i] = buf[(size_t) ((w - (uint32_t) n + (uint32_t) i) & (kSize - 1))].load (std::memory_order_relaxed);
    }
    uint32_t written() const noexcept { return write.load (std::memory_order_acquire); }

private:
    std::array<std::atomic<float>, kSize> buf {};
    std::atomic<uint32_t> write { 0 };
};

class ExclaEQProcessor final : public excla::ProcessorBase
{
public:
    ExclaEQProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    const juce::StringArray& presetNames() const override;

    // the settings as the parameters stand (what the display draws)
    excla::eq::Settings readSettings() const;
    double displayRate() const noexcept { const double sr = getSampleRate(); return sr > 0.0 ? sr : 48000.0; }
    float autoGainDb() const noexcept { return engine.autoGainShown.load(); }

    std::atomic<float> outPeak { 0.0f };
    std::atomic<int> solo { -1 };            // a band heard alone while the interface holds SOLO
    std::atomic<int> analyzer { 3 };         // Off / Pre / Post / Pre+Post
    std::atomic<bool> editorOpen { false };
    AnalyzerTap preTap, postTap;
    int range = 2;                           // the display range: 3 / 6 / 12 / 30 dB
    int selected = 0;                        // the band the TYPE / SLOPE / placement controls act on

    // A / B: two complete settings to compare; COPY puts the current one into the other slot
    int abSlot() const noexcept { return ab; }
    void switchAB();
    void copyAB();
    // undo / redo of every change (the interface calls historyTick about 30 times a second)
    void historyTick();
    void undo();
    void redo();
    bool canUndo() const noexcept { return ! undoStack.empty() || capture() != stable; }
    bool canRedo() const noexcept { return ! redoStack.empty(); }

protected:
    void presetValues (int index) override;
    void saveExtraState (juce::ValueTree&) override;
    void loadExtraState (const juce::ValueTree&) override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::vector<float> capture() const;
    void restore (const std::vector<float>&);
    void resetHistory();

    excla::eq::Engine engine;
    struct BandPtrs { std::atomic<float> *on, *type, *freq, *gain, *q, *slope, *place; };
    std::array<BandPtrs, excla::eq::kBands> bp {};
    std::atomic<float> *pOut, *pScale, *pAuto;
    std::vector<juce::RangedAudioParameter*> tracked;   // every parameter except bypass
    int preparedChannels = 0;

    int ab = 0;
    std::array<std::vector<float>, 2> slots;
    std::vector<std::vector<float>> undoStack, redoStack;
    std::vector<float> stable, lastSeen;
    int quiet = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaEQProcessor)
};
