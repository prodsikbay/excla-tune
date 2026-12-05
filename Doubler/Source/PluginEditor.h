#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaDoublerEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaDoublerEditor (ExclaDoublerProcessor&);
    ~ExclaDoublerEditor() override;

    static constexpr float kW = 1536.0f, kH = 1024.0f;

    // a graph that edits parameters by dragging its points; repaints when any of its parameters change
    class Graph : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Graph (ExclaDoublerProcessor& p) : proc (p) {}
        void refresh();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;

    protected:
        struct Handle { juce::Point<float> pos; juce::RangedAudioParameter* x; juce::RangedAudioParameter* y; juce::RangedAudioParameter* toggle; };
        virtual juce::String title() const = 0;
        virtual void paintContent (juce::Graphics&) = 0;
        virtual std::vector<Handle> handles() const = 0;
        virtual void dragTo (int index, juce::Point<float> p, juce::Point<float> start, juce::Point<float> startPos) = 0;
        virtual std::vector<juce::RangedAudioParameter*> watched() const = 0;
        juce::RangedAudioParameter& P (const juce::String& id) const { return *proc.apvts.getParameter (id); }
        static float plainOf (const juce::RangedAudioParameter& p) { return p.convertFrom0to1 (p.getValue()); }
        static void setPlain (juce::RangedAudioParameter& p, float v) { p.setValueNotifyingHost (p.convertTo0to1 (v)); }

        ExclaDoublerProcessor& proc;
        juce::Rectangle<float> plot;
        int dragging = -1;
        juce::Point<float> dragStart, handleStart;
        std::vector<float> last;
    };

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    struct ValueText final : public juce::Component
    {
        ValueText (juce::RangedAudioParameter& p, float px) : param (p), att (p, [this] (float) { repaint(); }), size (px)
        { setInterceptsMouseClicks (false, false); att.sendInitialUpdate(); }
        void paint (juce::Graphics&) override;
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment att;
        float size;
    };

    // raised pill that toggles a two-state parameter, or (momentary) holds it on while pressed
    class PillButton final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        PillButton (juce::RangedAudioParameter& p, bool isMomentary, float px)
            : param (p), att (p, [this] (float v) { on = v > 0.5f; repaint(); }), momentary (isMomentary), size (px) { att.sendInitialUpdate(); }
        std::function<juce::String (bool)> textFor;
        bool litWhenOn = false;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment att;
        bool momentary, on = false, down = false;
        float size;
    };

    ExclaDoublerProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::RangedAudioParameter& P (const juce::String& id) { return *proc.apvts.getParameter (id); }

    std::unique_ptr<Graph> spatial, delays, eq;
    ui::kit::Knob dGain, dPan, lGain, hGain;
    std::array<std::unique_ptr<ui::kit::Knob>, 2> vGain, vPan;
    std::vector<std::unique_ptr<juce::Component>> owned;     // value texts, pills and buttons
    ui::kit::Fader fader;
    ui::kit::BarMeter meterL, meterR;
    std::unique_ptr<ui::kit::ParamPill> outPill;
    std::vector<std::unique_ptr<SA>> attachments;            // last, so they go before the sliders they hold

    template <typename T> T& own (std::unique_ptr<T> c) { auto& r = *c; owned.push_back (std::move (c)); canvas.addAndMakeVisible (r); return r; }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaDoublerEditor)
};
