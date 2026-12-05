#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaAirEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaAirEditor (ExclaAirProcessor&);
    ~ExclaAirEditor() override;

    static constexpr float kW = 1536.0f, kH = 1024.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);
    void linkFrom (ui::kit::Knob& moved, float& last, ui::kit::Knob& other, float& otherLast);

    // the AIR meter: the output level on an arc (RMS lights the arc and rides it as a ball, the peak is a line)
    class ArcMeter final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ArcMeter();
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override { if (onReset) onReset(); }
        std::function<void()> onReset;
        void update (float rmsDb, float peakDb, bool clipped);

    private:
        float rms = -200.0f, peak = -200.0f;
        int clip = 0;
    };

    // the chain-link button between the two big knobs
    class LinkButton final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit LinkButton (juce::RangedAudioParameter&);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        bool on() const { return param.getValue() > 0.5f; }

    private:
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment att;
    };

    ExclaAirProcessor& proc;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    ArcMeter meter;
    ui::kit::Knob midKnob, highKnob, trimKnob;
    juce::SliderParameterAttachment midAtt, highAtt, trimAtt;
    LinkButton linkBtn;
    ui::kit::PowerButton bigPower { true };
    juce::ParameterAttachment bigPowerAtt;
    ui::kit::ParamPill trimPill;
    float lastMid = 0.0f, lastHigh = 0.0f;
    bool linking = false;
    float vuDb = -200.0f, peakDb = -200.0f;
    int clipHold = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaAirEditor)
};
