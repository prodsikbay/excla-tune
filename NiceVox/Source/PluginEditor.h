#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaNiceVoxEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaNiceVoxEditor (ExclaNiceVoxProcessor&);
    ~ExclaNiceVoxEditor() override;

    static constexpr float kW = 1678.0f, kH = 937.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // a band's amount: lime arc, the value in the middle, headphones (that band alone) below it
    class BandKnob final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        BandKnob (juce::RangedAudioParameter& amount, juce::RangedAudioParameter& solo, int band, float defaultValue);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        bool overPhones (juce::Point<float>) const;
        juce::ParameterAttachment att, soloAtt;
        int band;
        float value = 0.0f, start = 0.0f, def;
        bool soloed = false, dragging = false;
    };

    // a round LED that switches a bool parameter
    class Led final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Led (juce::RangedAudioParameter& p, juce::Colour c) : att (p, [this] (float v) { on = v > 0.5f; repaint(); }), colour (c)
        { att.sendInitialUpdate(); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override { ui::kit::ledLight (g, getLocalBounds().toFloat().getCentre(), 10.0f, on, colour); }
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

    private:
        juce::ParameterAttachment att;
        juce::Colour colour;
        bool on = false;
    };

    // Male / Female
    class VoicePill final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit VoicePill (juce::RangedAudioParameter& p) : att (p, [this] (float v) { current = juce::roundToInt (v); repaint(); })
        { att.sendInitialUpdate(); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        juce::ParameterAttachment att;
        int current = 0;
    };

    // DYN: the amount (drag, scroll or the arrows) over a bar that shows the output level
    class DynColumn final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit DynColumn (juce::RangedAudioParameter& p) : att (p, [this] (float v) { value = v; repaint(); })
        { att.sendInitialUpdate(); setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void setLevel (float db) { const float d = juce::jlimit (-60.0f, 0.0f, db); if (std::abs (d - level) > 0.3f) { level = d; repaint(); } }
        void step (float d) { att.setValueAsCompleteGesture (juce::jlimit (0.0f, 10.0f, value + d)); }

    private:
        juce::ParameterAttachment att;
        float value = 0.0f, start = 0.0f, level = -60.0f, shownLevel = -60.0f;
    };

    struct Stepper final : public juce::Component, public juce::SettableTooltipClient
    {
        Stepper() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (onStep && getLocalBounds().contains (e.getPosition())) onStep (e.position.y < (float) getHeight() * 0.5f ? 0.5f : -0.5f); }
        std::function<void (float)> onStep;
    };

    // the three band displays: the smoothing curve, the mid range handles, the speed / precision menu
    class CurveDisplay final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        CurveDisplay (ExclaNiceVoxProcessor& p);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void refresh();

    private:
        float xFor (double hz) const;
        double hzForMid (float x) const;
        float yFor (float db) const { return 636.0f + juce::jlimit (0.0f, 12.0f, -db) * 12.9f; }
        juce::Point<float> toDesign (juce::Point<float> p) const { return p + getPosition().toFloat(); }
        ExclaNiceVoxProcessor& proc;
        juce::ParameterAttachment loAtt, hiAtt;
        float pts[excla::nicevox::kCurvePoints] {};
        float lo = 300.0f, hi = 4000.0f;
        int dragging = -1;
    };

    ExclaNiceVoxProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    VoicePill voicePill;
    BandKnob lowKnob, midKnob, highKnob;
    Led lowLed, midLed, highLed, dynLed;
    ui::kit::ToggleChip deltaChip;
    ui::kit::ChoiceChip sibChip, shelfChip;
    DynColumn dynColumn;
    Stepper stepper;
    ui::kit::Knob outKnob;
    CurveDisplay display;
    std::vector<std::unique_ptr<SA>> attachments;   // after the sliders, so they are released first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaNiceVoxEditor)
};
