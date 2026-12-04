#pragma once

#include <JuceHeader.h>
#include <mutex>
#include "dsp/TuneEngine.h"

namespace ParamIDs
{
    inline constexpr const char* speed          = "speed";
    inline constexpr const char* transition     = "transition";
    inline constexpr const char* tolCents       = "tolCents";
    inline constexpr const char* tolTime        = "tolTime";
    inline constexpr const char* correction     = "correction";
    inline constexpr const char* vibrato        = "vibrato";
    inline constexpr const char* vibratoDepth   = "vibratoDepth";
    inline constexpr const char* formant        = "formant";
    inline constexpr const char* formantAmount  = "formantAmount";
    inline constexpr const char* voice          = "voice";
    inline constexpr const char* refHz          = "refHz";
    inline constexpr const char* rootLetter     = "rootLetter";
    inline constexpr const char* rootAccidental = "rootAccidental";
    inline constexpr const char* scale          = "scale";
    inline constexpr const char* groupOctaves   = "groupOctaves";
    inline constexpr const char* targetPitch    = "targetPitch";
    inline constexpr const char* refTone        = "refTone";
    inline constexpr const char* receive        = "receive";
}

struct ScaleInfo
{
    static const juce::StringArray& names();
    static int userIndex();
    static uint16_t mask (int scaleIndex); // bit n = pitch class n relative to root
    static const juce::StringArray& voiceNames();
    static std::pair<float, float> voiceRange (int voiceIndex);
    static const juce::StringArray& letterNames();   // A..G
    static int letterPitchClass (int letterIndex);
    static juce::String noteName (int midiNote);
};

class ExclaTuneProcessor final : public juce::AudioProcessor,
                                 private juce::AudioProcessorValueTreeState::Listener,
                                 private juce::Timer
{
public:
    ExclaTuneProcessor();
    ~ExclaTuneProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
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

    juce::AudioProcessorValueTreeState apvts;

    // ---- scale editing (message thread) ----
    excla::NoteStatus getNoteStatus (int note) const { return (excla::NoteStatus) notes[(size_t) juce::jlimit (0, 127, note)].load(); }
    void editNote (int note, bool bypassClick);
    void resetScale();
    void sendScaleToAll();
    void applyPreset (int index);
    static const juce::StringArray& presetNames();

    // ---- meters for the interface ----
    struct Meters
    {
        std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f };
        std::atomic<float> detected { 0.0f }, inCents { 0.0f }, outCents { 0.0f };
        std::atomic<int> target { -1 }, heldNote { -1 }, midiCounter { 0 };
        std::atomic<bool> voiced { false }, bypassed { false };
    } meters;

    float uiScale = 0.85f;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float newValue) override;
    void timerCallback() override;
    void applyScalePattern();
    int currentRootPitchClass() const;
    void setParam (const char* id, float plainValue);
    juce::String notesToString() const;
    void notesFromString (const juce::String&);

    excla::TuneEngine engine;
    excla::TuneSettings settings;
    std::array<std::atomic<uint8_t>, 128> notes {};
    std::atomic<bool> suppressScaleListener { false };
    int lastBaseScale = 0;
    uint32_t lastSeenShareVersion = 0;

    std::vector<int> heldNotes;
    double toneSr = 48000.0, tonePhase = 0.0, toneEnv = 0.0;

    std::atomic<float>* pSpeed = nullptr; std::atomic<float>* pTransition = nullptr;
    std::atomic<float>* pTolCents = nullptr; std::atomic<float>* pTolTime = nullptr;
    std::atomic<float>* pCorrection = nullptr; std::atomic<float>* pVibrato = nullptr;
    std::atomic<float>* pVibratoDepth = nullptr; std::atomic<float>* pFormant = nullptr;
    std::atomic<float>* pFormantAmount = nullptr; std::atomic<float>* pVoice = nullptr;
    std::atomic<float>* pRefHz = nullptr; std::atomic<float>* pTargetPitch = nullptr;
    std::atomic<float>* pRefTone = nullptr; std::atomic<float>* pReceive = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaTuneProcessor)
};
