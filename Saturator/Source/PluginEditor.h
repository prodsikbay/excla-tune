#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaSaturatorEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaSaturatorEditor (ExclaSaturatorProcessor&);
    ~ExclaSaturatorEditor() override;

    static constexpr float kW = 1122.0f, kH = 1402.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // round status light: off, lime, yellow or red
    struct Led final : public juce::Component
    {
        int state = 0;
        void set (int s) { if (s != state) { state = s; repaint(); } }
        void paint (juce::Graphics&) override;
    };

    // the X-OVER frequencies: a row of labelled dots, one lit
    class FreqDots final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit FreqDots (juce::RangedAudioParameter& p) : att (p, [this] (float v) { current = juce::roundToInt (v); repaint(); }) { att.sendInitialUpdate(); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        float xFor (int i) const;
        juce::ParameterAttachment att;
        int current = 2;
    };

    ExclaSaturatorProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    ui::kit::Knob input, output, ratio, drive, preGain, preFreq, preQ, postGain, postFreq, postQ;
    ui::kit::Fader blend, mix;
    ui::kit::VUMeter vu;
    ui::kit::Segmented routing, meter, xover, mode, preType, postType;
    ui::kit::PillToggle preOn, postOn, compOn;
    FreqDots freqDots;
    Led inLed, outLed;
    std::vector<std::unique_ptr<SA>> attachments;   // after the sliders, so they are released first

    float vuDb = -60.0f, inHold = 0.0f, limHold = 1.0f;
    double lastTick = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaSaturatorEditor)
};
