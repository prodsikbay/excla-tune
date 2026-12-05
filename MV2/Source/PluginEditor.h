#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaMV2Editor final : public ui::kit::EditorBase
{
public:
    explicit ExclaMV2Editor (ExclaMV2Processor&);
    ~ExclaMV2Editor() override;

    static constexpr float kW = 1216.0f, kH = 1294.0f;

    // a scale: values at design y positions (piecewise linear between them)
    struct Scale
    {
        std::vector<float> v, y;
        float yFor (float value) const;
        float valueFor (float yPos) const;
    };

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // a fader drawn as a thin line with a dark value pill and a pointer to the scale
    class PillFader final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        PillFader (juce::RangedAudioParameter& p, const Scale& s, float lineX, float pillX, bool pointerRight);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool hitTest (int x, int y) override;

    private:
        float value() const { return param.convertFrom0to1 (param.getValue()); }
        juce::Rectangle<float> pill() const;
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment att;
        const Scale& scale;
        float lineX, pillX;
        bool pointerRight;
        float startY = 0.0f;
        bool dragging = false;
    };

    // a meter bar: from the bottom (boost, level) or from the top (cut)
    class Bar final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Bar (const Scale& s, bool fromTop) : scale (s), top (fromTop) {}
        void set (float value);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override { if (onClick) onClick(); }
        std::function<void()> onClick;

    private:
        const Scale& scale;
        bool top;
        float shown = -1000.0f;
    };

    // a dark readout with lime text
    struct Readout final : public juce::Component, public juce::SettableTooltipClient
    {
        void paint (juce::Graphics&) override;
        void set (const juce::String& t, bool hot);
        void mouseUp (const juce::MouseEvent&) override { if (onClick) onClick(); }
        std::function<void()> onClick;
        juce::String text { "0.0" };
        bool red = false;
    };

    // signal / clip light over the output meter
    struct Light final : public juce::Component, public juce::SettableTooltipClient
    {
        void paint (juce::Graphics&) override;
        int state = 0;   // 0 off, 1 signal, 2 clip
    };

    ExclaMV2Processor& proc;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    Scale lowScale, highScale, outScale;
    PillFader lowFader, highFader, outFader;
    Bar lowBar, highBar, outBar;
    Readout lowRead, highRead, outRead;
    Light light;
    float outLevel = 0.0f;
    int clipHold = 0, readTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaMV2Editor)
};
