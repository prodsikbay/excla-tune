#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaNS1Editor final : public ui::kit::EditorBase
{
public:
    explicit ExclaNS1Editor (ExclaNS1Processor&);
    ~ExclaNS1Editor() override;

    static constexpr float kW = 1068.0f, kH = 1474.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // the attenuation meter: lime segments grow down from 0 dB as noise is removed
    class AttenMeter final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        void setDb (float db);
        void paint (juce::Graphics&) override;

    private:
        float yFor (float db) const noexcept;
        float shown = 0.0f;
    };

    // the attenuation in dB under the meter
    struct Readout final : public juce::Component, public juce::SettableTooltipClient
    {
        void paint (juce::Graphics&) override;
        void set (float db);
        float value = 0.0f;
    };

    // the big suppression fader with a ribbed cap
    class BigFader final : public juce::Slider
    {
    public:
        BigFader();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        bool hitTest (int x, int y) override;
        static constexpr float kTravel = 789.0f;   // design pixels from 0 to 100

    private:
        float lineY();
    };

    ExclaNS1Processor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;

    BigFader fader;
    ui::kit::ParamPill amountPill;
    AttenMeter meter;
    Readout readout;
    std::vector<std::unique_ptr<SA>> attachments;   // after the slider, so they are released first
    int readoutTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaNS1Editor)
};
