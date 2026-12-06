#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaMovementEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaMovementEditor (ExclaMovementProcessor&);
    ~ExclaMovementEditor() override;

    static constexpr float kW = 1774.0f, kH = 887.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // the rotation sphere: the swept range as a lime wedge, the sound's position as a needle; drag to turn the centre
    class Dial final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Dial (juce::RangedAudioParameter& c, juce::RangedAudioParameter& r, juce::RangedAudioParameter& on);
        void setAngle (float a) { if (std::abs (a - angle) > 0.2f) { angle = a; repaint(); } }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        void setFrom (juce::Point<float>);
        juce::RangedAudioParameter &centre, &range, &onParam;
        juce::ParameterAttachment cAtt, rAtt, oAtt;
        float angle = 0.0f;
    };

    // a pill that opens a menu of a choice parameter's values
    class DropPill final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        DropPill (juce::RangedAudioParameter& p, juce::StringArray shownNames, bool waveformDisplay);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment att;
        juce::StringArray names;
        bool waveform;
        int current = 0;
    };

    // BPM: the rate in beats per minute (MANUAL) or the host tempo (SYNC)
    class BpmPill final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        BpmPill (juce::RangedAudioParameter& hz, juce::RangedAudioParameter& sync, ExclaMovementProcessor& p);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void refresh();

    private:
        bool synced() const { return syncParam.getValue() > 0.5f; }
        double factor() const
        {
            const auto i = juce::jlimit (0, (int) excla::movement::kFactors.size() - 1, juce::roundToInt (proc.apvts.getRawParameterValue (MvIDs::factor)->load()));
            return excla::movement::kFactors[(size_t) i];
        }
        juce::RangedAudioParameter &hzParam, &syncParam;
        ExclaMovementProcessor& proc;
        juce::ParameterAttachment att;
        float startNorm = 0.0f;
        bool dragging = false;
        juce::String shown;
        std::unique_ptr<juce::TextEditor> editor;
    };

    struct ValueText final : public juce::Component
    {
        ValueText (juce::RangedAudioParameter& p, float px, int weight) : param (p), att (p, [this] (float) { repaint(); }), size (px), w (weight)
        { setInterceptsMouseClicks (false, false); att.sendInitialUpdate(); }
        void paint (juce::Graphics& g) override;
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment att;
        float size; int w;
    };

    // PAN: where the sound is between left and right right now (pan and rotation together)
    struct PanStrip final : public juce::Component, public juce::SettableTooltipClient
    {
        float pos = 0.0f; bool active = true;
        void set (float p, bool on) { if (std::abs (p - pos) > 0.004f || on != active) { pos = p; active = on; repaint(); } }
        void paint (juce::Graphics&) override;
    };

    // a horizontal level meter (dBFS, -48 to 0)
    struct HMeter final : public juce::Component
    {
        float display = -100.0f, shownW = 0.0f;
        void setLevel (float linearPeak);
        void paint (juce::Graphics&) override;
    };

    struct PeakPill final : public juce::Component, public juce::SettableTooltipClient
    {
        float peakDb = -200.0f;
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override { peakDb = -200.0f; repaint(); }
    };

    ExclaMovementProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    ui::kit::Knob centreKnob, rangeKnob, gainKnob, mixKnob, panKnob;
    ui::kit::Fader amFader, fmFader;
    ui::kit::Segmented syncSeg, amSeg, fmSeg, panSeg;
    ui::kit::ParamPill hzPill, amPhase, fmPhase, panPhase;
    ui::kit::ToggleChip link;
    DropPill factorPill, wavePill;
    BpmPill bpmPill;
    Dial dial;
    ValueText centreText, rangeText, gainText, mixText, panText;
    PanStrip panStrip;
    HMeter meterL, meterR;
    PeakPill peakL, peakR;
    std::vector<std::unique_ptr<SA>> attachments;   // after the sliders, so they are released first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaMovementEditor)
};
