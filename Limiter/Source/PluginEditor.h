#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaLimiterEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaLimiterEditor (ExclaLimiterProcessor&);
    ~ExclaLimiterEditor() override;

    static constexpr float kW = 1536.0f, kH = 1024.0f;
    static constexpr float kX0 = 44.0f, kX1 = 1290.0f;   // the history's span
    // the display's level scale: the label values for the range at fixed heights
    float yForDb (float db) const;
    juce::String labelFor (int k) const;

    ExclaLimiterProcessor& proc;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }
    float plain (juce::RangedAudioParameter& p) const { return p.convertFrom0to1 (p.getValue()); }
    void setPlain (juce::RangedAudioParameter& p, float v);

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // the history of gain reduction and levels, the output meters and their readouts
    class Display final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Display (ExclaLimiterEditor&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void tick();

    private:
        ExclaLimiterEditor& ed;
        std::vector<excla::limiter::Frame> hist;
        int head = 0;
        uint32_t seen = 0;
        bool started = false;
        float level[2] = { 0.0f, 0.0f }, hold[2] = { 0.0f, 0.0f }, peakHold = 0.0f, grHold = 0.0f;
    };

    // a dropdown pill (white, or lime for STYLE)
    class Menu final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<int()> value;
        std::function<juce::StringArray()> items;
        std::function<void (int)> choose;
        std::function<juce::String()> text;   // optional: what the pill shows instead of the chosen item
        bool lime = false;
        float fontPx = 20.0f;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void poll() { const auto t = shown(); if (t != last) { last = t; repaint(); } }

    private:
        juce::String shown() const { if (text) return text(); const int v = value ? value() : 0; return items ? items()[v] : juce::String(); }
        juce::String last;
    };

    class HistoryPill final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit HistoryPill (ExclaLimiterEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        bool undoOk = false, redoOk = false;

    private:
        ExclaLimiterEditor& ed;
    };
    class ABPill final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit ABPill (ExclaLimiterEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        int flash = 0;

    private:
        ExclaLimiterEditor& ed;
    };

    // a square icon button
    class IconToggle final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<bool()> isOn;
        std::function<void()> onClick;
        std::function<void (juce::Graphics&, juce::Rectangle<float>, bool)> icon;
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); repaint(); }
        void poll() { const bool v = isOn && isOn(); if (v != last) { last = v; repaint(); } }

    private:
        bool last = false;
    };

    // TP | waveform | range
    class ViewChips final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit ViewChips (ExclaLimiterEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        ExclaLimiterEditor& ed;
    };

    // > ADVANCED: DC filter, audition, loudness reset
    class Advanced final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Advanced (ExclaLimiterEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        ExclaLimiterEditor& ed;
    };

    // a value to drag, scroll, double-click to type or alt-click to reset: GAIN (a dark pill) and OUT (plain text)
    class Value final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Value (juce::RangedAudioParameter&, std::function<juce::String (float)> text, bool darkPill);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        void commit();
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment att;
        std::function<juce::String (float)> textFor;
        bool dark;
        std::unique_ptr<juce::TextEditor> editor;
        bool dragging = false;
        float startNorm = 0.0f;
    };

    Display display;
    Value gainVal, outVal;
    ui::kit::Knob lookKnob, attKnob, relKnob, linkTKnob, linkRKnob;
    juce::SliderParameterAttachment lookAtt, attAtt, relAtt, linkTAtt, linkRAtt;
    Menu styleMenu, loudMenu, tpMenu, osMenu, ditherMenu;
    HistoryPill history;
    ABPill abPill;
    ViewChips chips;
    Advanced advanced;
    IconToggle unityBtn, expandBtn;
    int lastAb = -1, lastRange = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaLimiterEditor)
};
