#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaDelayEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaDelayEditor (ExclaDelayProcessor&);
    ~ExclaDelayEditor() override;

    static constexpr float kW = 1774.0f, kH = 887.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);
    void tap();

    // TAP: the square pad (tap the beat; it sets the tempo, or the time in MS mode)
    struct TapPad final : public juce::Component, public juce::SettableTooltipClient
    {
        TapPad() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override { down = true; flash = 1.0f; repaint(); if (onTap) onTap(); }
        void mouseUp (const juce::MouseEvent&) override { down = false; repaint(); }
        void fade() { if (flash > 0.0f) { flash = juce::jmax (0.0f, flash - 0.2f); repaint(); } }
        std::function<void()> onTap;
        bool down = false;
        float flash = 0.0f;
    };

    // DELAY: one knob for the note value (BPM / HOST) or the time (MS), with its end labels
    class DelayKnob final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        DelayKnob (juce::RangedAudioParameter& note, juce::RangedAudioParameter& ms, juce::RangedAudioParameter& sync);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        bool msMode() const { return juce::roundToInt (syncParam.convertFrom0to1 (syncParam.getValue())) == 2; }
        float proportion() const;
        juce::RangedAudioParameter &noteParam, &msParam, &syncParam;
        juce::ParameterAttachment noteAtt, msAtt, syncAtt;
        juce::Image body;
        float bodyScale = 0.0f, startNorm = 0.0f;
        int startNote = 0;
        bool dragMs = false;
    };

    // the LCD: the note value and the tempo (or the time in MS mode)
    class Lcd final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Lcd (ExclaDelayProcessor& p);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void refresh();

    private:
        int sync() const;
        juce::RangedAudioParameter* dragTarget() const;   // what dragging the right half changes (BPM or the time)
        ExclaDelayProcessor& proc;
        juce::ParameterAttachment noteAtt, msAtt, syncAtt, bpmAtt;
        juce::String shownTempo;
        float startNorm = 0.0f;
        bool dragging = false;
        std::unique_ptr<juce::TextEditor> editor;
    };

    // the tempo light: blinks once per delay period
    struct TempoLed final : public juce::Component, public juce::SettableTooltipClient
    {
        void paint (juce::Graphics& g) override { ui::kit::ledLight (g, getLocalBounds().toFloat().getCentre(), 11.0f, lit > 0); }
        void update (int ticks)
        {
            if (ticks != lastTicks) { lastTicks = ticks; if (lit == 0) repaint(); lit = 2; }
            else if (lit > 0 && --lit == 0) repaint();
        }
        int lastTicks = 0, lit = 0;
    };

    // the notched wheel between the filters: turns both together
    class FilterWheel final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        FilterWheel (juce::RangedAudioParameter& hp, juce::RangedAudioParameter& lp);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool busy = false;   // true while the wheel moves the filters (LINK must not move them again)

    private:
        void shift (float octaves, bool gesture);
        juce::RangedAudioParameter &hpParam, &lpParam;
        juce::ParameterAttachment hpAtt, lpAtt;
        float startHp = 60.0f, startLp = 12000.0f, angle = 0.0f, startAngle = 0.0f;
    };

    ExclaDelayProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    TapPad tapPad;
    ui::kit::ToggleChip lofiChip;
    DelayKnob delayKnob;
    ui::kit::ChoiceChip modeL, modePing, modeDual, modeR, syncBpm, syncHost, syncMs;
    Lcd lcd;
    ui::kit::Knob feedbackKnob, mixKnob, outKnob, analogKnob, depthKnob, rateKnob, hpKnob, lpKnob;
    TempoLed led;
    ui::kit::BarMeter meterL, meterR;
    ui::kit::ToggleChip linkChip;
    FilterWheel wheel;
    std::vector<std::unique_ptr<SA>> attachments;   // after the sliders, so they are released first
    std::vector<double> taps;
    double lastHp = 60.0, lastLp = 12000.0;
    bool linking = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaDelayEditor)
};
