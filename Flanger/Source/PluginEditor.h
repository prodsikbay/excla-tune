#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaFlangerEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaFlangerEditor (ExclaFlangerProcessor&);
    ~ExclaFlangerEditor() override;

    static constexpr float kW = 2172.0f, kH = 724.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // a round LED that switches a bool parameter
    class Led final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Led (juce::RangedAudioParameter& p) : att (p, [this] (float v) { on = v > 0.5f; repaint(); })
        { att.sendInitialUpdate(); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

    private:
        juce::ParameterAttachment att;
        bool on = false;
    };

    // TYPE / FREQ: the filter shape (click the icon to swap low / high pass), the frequency (drag) and a menu
    class FilterBox final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        FilterBox (juce::RangedAudioParameter& type, juce::RangedAudioParameter& freq);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        juce::RangedAudioParameter &typeParam, &freqParam;
        juce::ParameterAttachment typeAtt, freqAtt;
        int type = 1;
        float freq = 1000.0f, startNorm = 0.0f;
        bool dragging = false;
    };

    // RATE: Hz (manual) or a note value (synced); drag, scroll, or pick from the menu
    class RateBox final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        RateBox (juce::RangedAudioParameter& rate, juce::RangedAudioParameter& division, juce::RangedAudioParameter& sync);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        std::function<void (float oldHz, float newHz)> onManualRate;   // for LINK

    private:
        bool synced() const { return syncParam.getValue() > 0.5f; }
        juce::Rectangle<float> box() const { return getLocalBounds().toFloat().withTrimmedTop (64.0f); }
        void setRate (float hz, bool gesture);
        juce::RangedAudioParameter &rateParam, &divParam, &syncParam;
        juce::ParameterAttachment rateAtt, divAtt, syncAtt;
        float startNorm = 0.0f;
        int startDiv = 0;
        bool dragging = false;
    };

    // SYNC: M (manual rate) or H (the host's tempo)
    class SyncButton final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SyncButton (juce::RangedAudioParameter& p) : att (p, [this] (float v) { on = v > 0.5f; repaint(); })
        { att.sendInitialUpdate(); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

    private:
        juce::ParameterAttachment att;
        bool on = false;
    };

    // WAVEFORM: Sine / Triangle
    class WaveBox final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit WaveBox (juce::RangedAudioParameter& p) : att (p, [this] (float v) { wave = juce::roundToInt (v); repaint(); })
        { att.sendInitialUpdate(); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        juce::ParameterAttachment att;
        int wave = 0;
    };

    // the screens: the waveform with the sweep's position, the modulation bar, the stereo figure
    class Screen final : public juce::Component
    {
    public:
        enum class Kind { Wave, Mod, Scope };
        Screen (ExclaFlangerProcessor& p, Kind k) : proc (p), kind (k) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
        void refresh();

    private:
        void paintWave (juce::Graphics&, juce::Rectangle<float>);
        void paintMod (juce::Graphics&, juce::Rectangle<float>);
        void paintScope (juce::Graphics&, juce::Rectangle<float>);
        ExclaFlangerProcessor& proc;
        Kind kind;
        float phase = 0.0f, uL = 0.0f, uR = 0.0f, stereo = 0.0f;
        int wave = 0;
    };

    // the output readouts: peak hold in dB
    struct PeakReadout final : public juce::Component
    {
        void paint (juce::Graphics&) override;
        void push (float linear);
        float held = -200.0f;
        int holdFrames = 0;
    };

    ExclaFlangerProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    ui::kit::ParamPill mixPill, fbPill, delayPill, depthPill, stereoPill, gainPill;
    ui::kit::Knob mixKnob, fbKnob, delayKnob, depthKnob, stereoKnob;
    ui::kit::ToggleChip mixInvChip, fbInvChip, stopChip;
    FilterBox filterBox;
    Led filterLed, tapeLed, linkLed;
    RateBox rateBox;
    SyncButton syncButton;
    WaveBox waveBox;
    Screen waveScreen, modScreen, scopeScreen;
    ui::kit::Fader gainFader;
    ui::kit::BarMeter meterL, meterR;
    PeakReadout peakL, peakR;
    std::vector<std::unique_ptr<SA>> attachments;   // after the sliders, so they are released first
    bool linking = false;
    double lastDepth = 100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaFlangerEditor)
};
