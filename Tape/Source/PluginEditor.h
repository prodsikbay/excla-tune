#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaTapeEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaTapeEditor (ExclaTapeProcessor&);
    ~ExclaTapeEditor() override;

    static constexpr float kW = 1536.0f, kH = 1024.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // the tape transport: reels that turn while the host plays, rollers, the head block
    class Transport final : public juce::Component
    {
    public:
        Transport();
        void paint (juce::Graphics&) override;
        void advance (float dt, bool running, bool fast, bool lit);

    private:
        void paintBack (juce::Graphics&);
        void paintFront (juce::Graphics&);
        void paintReel (juce::Graphics&, juce::Point<float> c, float R, float angle);
        juce::Image back, front;
        float layerScale = 0.0f;
        float angle = 0.0f, speed = 0.0f, glow = 1.0f;
        juce::Path logo;   // "EXCLA" / "AUDIO" for the reels, in reel-plane units
    };

    // IN / OUT level: a column of segments that shows the setting; drag to change
    class LevelBar final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        LevelBar (juce::RangedAudioParameter& p, const juce::String& name);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        std::function<void (float delta, int phase)> onChange;   // phase: 0 begin, 1 move, 2 end
        std::function<void (const juce::String&)> onShow;        // the value while it changes ("" when done)
        juce::ParameterAttachment att;

    private:
        void setDb (float db, int phase);
        juce::RangedAudioParameter& param;
        juce::String label;
        float value = 0.0f, startDb = 0.0f;
    };

    // the machine's name plate (its last line shows a level while it changes)
    struct Plaque final : public juce::Component
    {
        Plaque() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
        void show (const juce::String& s) { if (s != shown) { shown = s; repaint(); } }
        juce::String shown;
    };

    // the four-cell counter: delay time in ms, or the tempo division when SYNC is on
    class TimeDisplay final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        TimeDisplay (juce::RangedAudioParameter& time, juce::RangedAudioParameter& div, juce::RangedAudioParameter& sync);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        bool synced() const { return syncParam.getValue() > 0.5f; }
        juce::RangedAudioParameter &timeParam, &divParam, &syncParam;
        juce::ParameterAttachment tAtt, dAtt, sAtt;
        float startNorm = 0.0f;
        int startDiv = 0;
        std::unique_ptr<juce::TextEditor> editor;
    };

    // MODELED TRACKS: two square keys (2, 3); either or both
    class TrackKeys final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit TrackKeys (juce::RangedAudioParameter& p);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        juce::Rectangle<float> key (int k) const;
        juce::ParameterAttachment att;
        int current = 0;
    };

    // VU source: IN / OUT slide switch
    class VuSwitch final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit VuSwitch (juce::RangedAudioParameter& p) : att (p, [this] (float v) { out = v > 0.5f; repaint(); }) { att.sendInitialUpdate(); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) att.setValueAsCompleteGesture (out ? 0.0f : 1.0f); }

    private:
        juce::ParameterAttachment att;
        bool out = false;
    };

    ExclaTapeProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    Transport transport;
    ui::kit::ChoiceChip f888, f811, f815, s75, s15, bNom, b3, b5, slap, fdbk, insert, send;
    LevelBar inBar, outBar;
    ui::kit::ToggleChip link, sync;
    Plaque plaque;
    TimeDisplay timeDisplay;
    TrackKeys trackKeys;
    ui::kit::Knob levelKnob, wowRate, wowDepth, flutRate, flutDepth, noiseKnob, satKnob, hpKnob, lpKnob;
    ui::kit::VUMeter vu;
    VuSwitch vuSwitch;
    std::vector<std::unique_ptr<SA>> attachments;   // after the sliders, so they are released first
    float shownVuDb = -60.0f;
    bool partnerGesture = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaTapeEditor)
};
