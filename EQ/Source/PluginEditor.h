#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaEQEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaEQEditor (ExclaEQProcessor&);
    ~ExclaEQEditor() override;

    static constexpr float kW = 1536.0f, kH = 1024.0f;

    // the display's frequency axis (design pixels): about 400 px per decade, 10 Hz just off the left edge
    static float xForHz (float hz) { return -414.0f + 397.5f * std::log10 (juce::jmax (1.0f, hz)); }
    static float hzForX (float x) { return std::pow (10.0f, (x + 414.0f) / 397.5f); }
    static constexpr float kX0 = 36.0f, kX1 = 1392.0f;          // the curve's span
    static constexpr float kZeroY = 313.0f, kSpanPx = 158.0f;   // the 0 dB line; pixels from 0 dB to the range's edge
    static float rangeDb (int r) { static const float v[] = { 3.0f, 6.0f, 12.0f, 30.0f }; return v[juce::jlimit (0, 3, r)]; }
    float yForGain (float db) const { return kZeroY - db * kSpanPx / rangeDb (proc.range); }
    float gainForY (float y) const { return (kZeroY - y) * rangeDb (proc.range) / kSpanPx; }
    // the analyzer / output meter scale on the right (dBFS at design y)
    static float yForLevel (float db);

    ExclaEQProcessor& proc;
    juce::RangedAudioParameter& P (const juce::String& id) { return *proc.apvts.getParameter (id); }
    juce::RangedAudioParameter& B (int b, const char* what) { return P (EqIDs::band (b, what)); }
    float plain (juce::RangedAudioParameter& p) const { return p.convertFrom0to1 (p.getValue()); }
    void setPlain (juce::RangedAudioParameter& p, float v);   // one complete gesture
    void select (int b);
    void showBandMenu (int b, juce::Component* target);
    bool sketching = false;
    bool soloOn = false;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    //==========================================================================
    // the dark display: grid labels live in the artwork; this draws the analyzer, the curve, the nodes and the meter
    class Display final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Display (ExclaEQEditor&);
        void paint (juce::Graphics&) override;
        void refresh (bool settingsChanged);   // called by the editor's timer
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        juce::Point<float> nodeAt (int b) const;     // design coordinates
        int hitNode (juce::Point<float> design) const;
        juce::Point<float> toDesign (juce::Point<float> local) const { return local + getPosition().toFloat(); }
        void computeCurve();
        void analyze (const AnalyzerTap&, std::vector<float>& shown, uint32_t& lastWritten);
        void fitSketch();

        ExclaEQEditor& ed;
        excla::eq::Settings shown;
        std::vector<float> curve, selCurve, pre, post, sketch;
        std::array<float, excla::eq::kBands> nodeDb {};
        uint32_t preSeen = 0, postSeen = 0;
        int fftOrder = 0;
        std::vector<float> window, samples;
        std::vector<std::complex<float>> fft;
        std::vector<int> rev;
        std::vector<std::complex<float>> tw;
        float level = 0.0f, peakHold = 0.0f;
        int hover = -1, dragging = -1;
        juce::Point<float> dragStart;
        float startHz = 1000.0f, startGain = 0.0f;
        bool sketchDown = false;
    };

    // one band's strip: header (number + power), FREQ / Q / GAIN readouts and the gain knob
    class Strip final : public juce::Component
    {
    public:
        Strip (ExclaEQEditor&, int band);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void update();   // dims and enables controls for the band's state

    private:
        ExclaEQEditor& ed;
        int band;
        ui::kit::ParamPill freq, q, gain;
        ui::kit::Knob knob;
        juce::SliderParameterAttachment knobAtt;
        bool wasSelected = false, wasOn = true;
        int wasType = -1;
    };

    // a white pill that opens a list (the selected band's shape, slope, placement; the analyzer mode)
    class Menu final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<int()> value;
        std::function<juce::StringArray()> items;
        std::function<void (int)> choose;
        std::function<void (juce::Graphics&, juce::Rectangle<float>, int)> icon;   // optional, drawn left of the text
        float fontPx = 20.0f;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void poll() { const int v = value ? value() : 0; const auto t = items ? items()[v] : juce::String(); if (v != last || t != lastText) { last = v; lastText = t; repaint(); } }

    private:
        int last = -1;
        juce::String lastText;
    };

    // ‹ Band 1 ›
    class BandSelector final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit BandSelector (ExclaEQEditor& e) : ed (e) { setTooltip ("The selected band: the arrows step through the six, the middle lists them"); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        ExclaEQEditor& ed;
    };

    // undo / redo, and A / B with COPY
    class HistoryPill final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit HistoryPill (ExclaEQEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        bool undoOk = false, redoOk = false;

    private:
        ExclaEQEditor& ed;
    };
    class ABPill final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit ABPill (ExclaEQEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        int flash = 0;

    private:
        ExclaEQEditor& ed;
    };

    // a square icon button (SOLO, AUTO GAIN, expand, sketch)
    class IconToggle final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<bool()> isOn;
        std::function<void()> onClick;
        std::function<void (juce::Graphics&, juce::Rectangle<float>, bool)> icon;
        bool dark = false;   // the sketch button sits on the dark display
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); repaint(); }
        void poll() { const bool v = isOn && isOn(); if (v != last) { last = v; repaint(); } }

    private:
        bool last = false;
    };

    // a value inside a shared pill (GAIN SCALE and OUTPUT): drag, scroll, double-click to type, alt-click resets
    class BareValue final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        BareValue (juce::RangedAudioParameter&, std::function<juce::String (float)> text);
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
        std::unique_ptr<juce::TextEditor> editor;
        bool dragging = false;
        float startNorm = 0.0f;
    };

    Display display;
    std::vector<std::unique_ptr<Strip>> strips;
    Menu typeMenu, slopeMenu, placeMenu, analyzerMenu;
    BandSelector bandSel;
    HistoryPill history;
    ABPill abPill;
    IconToggle soloBtn, autoBtn, expandBtn, sketchBtn;
    BareValue scaleVal, outVal;
    excla::eq::Settings lastSettings;
    int lastRange = -1, lastSelected = -1, lastAb = -1;
    bool first = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaEQEditor)
};
