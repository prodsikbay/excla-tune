#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaVocalRiderEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaVocalRiderEditor (ExclaVocalRiderProcessor&);
    ~ExclaVocalRiderEditor() override;

    static constexpr float kW = 1024.0f, kH = 1536.0f;
    // the fader scale (design pixels): +12 dB at 632, 0 at 889, -12 at 1145
    static float yForDb (float db) { return 889.0f - juce::jlimit (-12.0f, 12.0f, db) * 21.375f; }
    static float dbForY (float y) { return juce::jlimit (-12.0f, 12.0f, (889.0f - y) / 21.375f); }

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // TARGET: the vocal's level as a lime bar, and the glass cap that sets the target
    class TargetBar final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit TargetBar (juce::RangedAudioParameter& p);
        void setLevel (float db) { if (std::abs (db - level) > 0.2f) { level = db; repaint(); } }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        juce::Rectangle<float> track() const { return getLocalBounds().toFloat().reduced (6.0f, 15.0f); }
        float xFor (float db) const { const auto t = track(); return t.getX() + (db + 42.0f) / 42.0f * t.getWidth(); }
        float value() const { return param.convertFrom0to1 (param.getValue()); }
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment att;
        float level = -100.0f, startValue = 0.0f;
        bool dragging = false;
    };

    // a fader slot with ribbed caps: one value (OUTPUT, RIDER) or two (RANGE)
    class CapFader final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        CapFader (juce::RangedAudioParameter& a, juce::RangedAudioParameter* b, float capW, float capH);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void show (float db) { if (std::abs (db - shown) > 0.02f) { shown = db; repaint(); } }   // RIDER: the ride being applied
        bool follows = false;                       // RIDER: draws the ride (shown) unless it is being dragged
        std::function<void (bool)> onHold;          // RIDER: held / released

    private:
        float valueOf (int i) const { auto& p = i == 0 ? pa : *pb; return p.convertFrom0to1 (p.getValue()); }
        float yLocal (float db) const { return yForDb (db) - (float) getY(); }
        juce::RangedAudioParameter& pa;
        juce::RangedAudioParameter* pb;
        juce::ParameterAttachment attA;
        std::unique_ptr<juce::ParameterAttachment> attB;
        float capW, capH, shown = 0.0f, startValue = 0.0f;
        int grabbed = -1;
    };

    // IDLE: the arrow left of the range, where the ride rests between phrases
    class IdleArrow final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit IdleArrow (juce::RangedAudioParameter& p);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override { att.setValueAsCompleteGesture (0.0f); }
        bool hitTest (int x, int) override { return x < 44; }   // only the arrow; the line to the right is a guide

    private:
        float value() const { return param.convertFrom0to1 (param.getValue()); }
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment att;
        float startValue = 0.0f;
    };

    // FAST / SLOW
    class SpeedSwitch final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SpeedSwitch (juce::RangedAudioParameter& p) : att (p, [this] (float v) { fast = v > 0.5f; repaint(); })
        { att.sendInitialUpdate(); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) att.setValueAsCompleteGesture (fast ? 0.0f : 1.0f); }

    private:
        juce::ParameterAttachment att;
        bool fast = false;
    };

    // small displays
    struct Leds final : public juce::Component, public juce::SettableTooltipClient { void paint (juce::Graphics&) override; bool ride = false; };
    struct Grill final : public juce::Component, public juce::SettableTooltipClient { void paint (juce::Graphics&) override; float glow = 0.0f; bool connected = false; };
    struct ClipLed final : public juce::Component, public juce::SettableTooltipClient { void paint (juce::Graphics&) override; bool lit = false; };
    struct Readout final : public juce::Component, public juce::SettableTooltipClient
    {
        void paint (juce::Graphics&) override;
        void set (const juce::String& t) { if (t != text) { text = t; repaint(); } }
        juce::String text { "0.0" };
    };
    struct LearnButton final : public juce::Component, public juce::SettableTooltipClient
    {
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); }
        std::function<void()> onClick;
    };

    ExclaVocalRiderProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    TargetBar targetBar;
    ui::kit::Knob vocalKnob, musicKnob;
    SpeedSwitch speed;
    Leds leds;
    Grill grill;
    LearnButton learn;
    CapFader rangeFader, riderFader, outFader;
    IdleArrow idleArrow;
    ClipLed clip;
    Readout rangeRead, riderRead, outRead;
    ui::kit::ChoiceChip offChip, writeChip, readChip;
    std::vector<std::unique_ptr<SA>> attachments;   // after the sliders, so they are released first
    float learned = -100.0f;
    int clipHold = 0;
    bool writing = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaVocalRiderEditor)
};
