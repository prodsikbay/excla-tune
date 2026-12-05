#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/LimiterEngine.h"

namespace LimIDs
{
    inline constexpr const char* gain      = "gain";        // dB
    inline constexpr const char* out       = "out";         // the ceiling, dB
    inline constexpr const char* style     = "style";
    inline constexpr const char* lookahead = "lookahead";   // ms
    inline constexpr const char* attack    = "attack";      // s
    inline constexpr const char* release   = "release";     // s
    inline constexpr const char* linkT     = "linktransients";   // %
    inline constexpr const char* linkR     = "linkrelease";      // %
    inline constexpr const char* truePeak  = "truepeak";
    inline constexpr const char* os        = "oversampling";
    inline constexpr const char* dither    = "dither";
    inline constexpr const char* dc        = "dcfilter";
    inline constexpr const char* unity     = "unitygain";
    inline constexpr const char* audition  = "audition";
    inline constexpr const char* power     = "bypass";
}

// the display's history: frames written by the audio thread, read by the interface
struct FrameRing
{
    static constexpr int kSize = 4096;
    void push (const excla::limiter::Frame& f) noexcept
    {
        const uint32_t w = write.load (std::memory_order_relaxed);
        const size_t i = (size_t) (w & (kSize - 1));
        in[i].store (f.in, std::memory_order_relaxed); out[i].store (f.out, std::memory_order_relaxed); gr[i].store (f.gr, std::memory_order_relaxed);
        write.store (w + 1, std::memory_order_release);
    }
    uint32_t written() const noexcept { return write.load (std::memory_order_acquire); }
    excla::limiter::Frame at (uint32_t n) const noexcept
    {
        const size_t i = (size_t) (n & (kSize - 1));
        return { in[i].load (std::memory_order_relaxed), out[i].load (std::memory_order_relaxed), gr[i].load (std::memory_order_relaxed) };
    }

private:
    std::array<std::atomic<float>, kSize> in {}, out {}, gr {};
    std::atomic<uint32_t> write { 0 };
};

class ExclaLimiterProcessor final : public excla::ProcessorBase
{
public:
    ExclaLimiterProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    double getTailLengthSeconds() const override { return 0.0; }

    const juce::StringArray& presetNames() const override;

    // meters (linear peaks since the last read, gain reduction in dB, loudness in LUFS)
    float takePeak (int c, bool truePeakMeter) noexcept { return (truePeakMeter ? engine.outTruePeak : engine.outPeak)[(size_t) c].exchange (0.0f); }
    float gainReduction() const noexcept { return engine.grNow.load(); }
    float loudness (int mode) const noexcept { return mode == 0 ? engine.loud.momentary.load() : (mode == 1 ? engine.loud.shortTerm.load() : engine.loud.integrated.load()); }
    void resetLoudness() noexcept { engine.loud.resetRequested = true; }
    bool truePeakForcesOversampling() const noexcept;
    FrameRing frames;

    // interface state, saved with the session
    bool meterTruePeak = true, showWaveform = true;
    int range = 1;          // the display: 12 / 24 / 48 dB
    int loudMode = 2;       // momentary / short-term / integrated

    // A / B and undo / redo
    int abSlot() const noexcept { return ab; }
    void switchAB();
    void copyAB();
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
    excla::limiter::Settings readSettings() const;
    std::vector<float> capture() const;
    void restore (const std::vector<float>&);
    void resetHistory();

    excla::limiter::Engine engine;
    std::atomic<float> *pGain, *pOut, *pStyle, *pLook, *pAtt, *pRel, *pLinkT, *pLinkR, *pTP, *pOS, *pDither, *pDC, *pUnity, *pAudition;
    std::vector<juce::RangedAudioParameter*> tracked;
    int preparedChannels = 0, reportedLatency = -1;

    int ab = 0;
    std::array<std::vector<float>, 2> slots;
    std::vector<std::vector<float>> undoStack, redoStack;
    std::vector<float> stable, lastSeen;
    int quiet = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaLimiterProcessor)
};
