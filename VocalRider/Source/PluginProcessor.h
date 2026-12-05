#pragma once

#include <JuceHeader.h>
#include "ExclaProcessor.h"
#include "dsp/VocalRiderEngine.h"

namespace VrIDs
{
    inline constexpr const char* target    = "target";      // dBFS
    inline constexpr const char* vocalSens = "vocalsens";
    inline constexpr const char* musicSens = "musicsens";
    inline constexpr const char* attack    = "attack";      // Slow / Fast
    inline constexpr const char* rangeMin  = "rangemin";
    inline constexpr const char* rangeMax  = "rangemax";
    inline constexpr const char* idle      = "idle";
    inline constexpr const char* rider     = "rider";       // the RIDER fader: written in WRITE, played in READ
    inline constexpr const char* output    = "output";
    inline constexpr const char* mode      = "automation";  // Off / Write / Read
    inline constexpr const char* power     = "bypass";
}

class ExclaVocalRiderProcessor final : public excla::ProcessorBase
{
public:
    ExclaVocalRiderProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;

    const juce::StringArray& presetNames() const override;

    float vocalDb() const noexcept { return engine.vocalDb.load(); }
    float rideDb() const noexcept { return engine.rideDb.load(); }
    float autoRideDb() const noexcept { return engine.autoRideDb.load(); }
    float musicInfluence() const noexcept { return engine.musicInfluence.load(); }
    bool riding() const noexcept { return engine.activity.load(); }
    bool hasMusic() const noexcept { return musicConnected.load(); }
    std::atomic<bool> riderHeld { false };   // the interface is holding the RIDER fader
    std::atomic<float> outPeak { 0.0f };

protected:
    void presetValues (int index) override;
    bool keepOnPreset (const juce::String& id) const override { return id == VrIDs::rider || id == VrIDs::mode; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    excla::vocalrider::Settings readSettings() const;

    excla::vocalrider::Engine engine;
    std::atomic<float> *pTarget, *pVocal, *pMusic, *pAttack, *pMin, *pMax, *pIdle, *pRider, *pOut, *pMode;
    std::atomic<bool> musicConnected { false };
    int preparedChannels = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaVocalRiderProcessor)
};
