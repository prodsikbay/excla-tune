#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaPlatesEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaPlatesEditor (ExclaPlatesProcessor&);
    ~ExclaPlatesEditor() override;

    static constexpr float kW = 1536.0f, kH = 1024.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // the plate in its frame; it glows with the reverb's level
    class PlateView final : public juce::Component
    {
    public:
        PlateView() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
        void setLevel (float l) { if (std::abs (l - level) > 0.01f) { level = l; repaint(); } }
        void setPlate (int p) { if (p != plate) { plate = p; repaint(); } }

    private:
        void paintStatic (juce::Graphics&);
        juce::Image cache;
        float cacheScale = 0.0f, level = 0.0f;
        int plate = 0;
    };

    // PLATE SELECTOR: a wheel that turns to the chosen plate, with the letters under it
    class PlateWheel final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit PlateWheel (juce::RangedAudioParameter& p);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        juce::Point<float> letterAt (int k) const;
        juce::ParameterAttachment att;
        int current = 0;
    };

    // DAMPER: the glass gauge (drag to set) and its + / - buttons
    class DamperGauge final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit DamperGauge (juce::RangedAudioParameter& p);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void step (int dir) { att.setValueAsCompleteGesture (juce::jlimit (0.0f, 10.0f, std::round (value) + (float) dir)); }

    private:
        float yFor (float v) const { return 204.0f - v * 17.0f; }
        juce::ParameterAttachment att;
        float value = 4.0f, start = 4.0f;
    };

    struct StepButton final : public juce::Component, public juce::SettableTooltipClient
    {
        StepButton (bool isPlus) : plus (isPlus) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { down = false; repaint(); if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); }
        std::function<void()> onClick;
        bool plus, down = false;
    };

    struct PeakText final : public juce::Component, public juce::SettableTooltipClient
    {
        float peakDb = -200.0f;
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override { peakDb = -200.0f; repaint(); }
    };

    ExclaPlatesProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    PlateView plateView;
    ui::kit::BarMeter inL, inR, outMeterL, outMeterR;
    PeakText inPkL, inPkR, outPkL, outPkR;
    ui::kit::Fader inFader, outLFader, outRFader;
    PlateWheel wheel;
    DamperGauge damper;
    StepButton plusBtn { true }, minusBtn { false };
    ui::kit::Knob trebleKnob, bassKnob, predelayKnob, driveKnob, mixKnob, analogKnob;
    ui::kit::ToggleChip eqChip, linkChip, collapseChip;
    std::vector<std::unique_ptr<SA>> attachments;   // after the sliders, so they are released first
    double lastL = 0.0, lastR = 0.0;
    bool linking = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaPlatesEditor)
};
