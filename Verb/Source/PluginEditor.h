#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaVerbEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaVerbEditor (ExclaVerbProcessor&);
    ~ExclaVerbEditor() override;

    static constexpr float kW = 1774.0f, kH = 887.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // a knob with its value pill underneath
    struct Control
    {
        Control (juce::RangedAudioParameter& p, ui::kit::KnobLook look, std::function<juce::String (float)> text, float pillPx);
        ui::kit::Knob knob;
        juce::SliderParameterAttachment att;
        ui::kit::ParamPill pill;
    };

    // MODE: a dropdown of the 22 modes
    class ModeMenu final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit ModeMenu (juce::RangedAudioParameter&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        juce::RangedAudioParameter& param;
        juce::ParameterAttachment att;
        int current = 0;
    };

    // the description of the mode and the colour
    class Description final : public juce::Component
    {
    public:
        void paint (juce::Graphics&) override;
        void set (int mode, int color) { if (mode != m || color != c) { m = mode; c = color; repaint(); } }

    private:
        int m = 0, c = 0;
    };

    ExclaVerbProcessor& proc;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    std::vector<std::unique_ptr<Control>> controls;   // MIX, PREDELAY, DECAY, then the twelve small ones
    ModeMenu modeMenu;
    ui::kit::Segmented colorSeg;
    ui::kit::PresetBar presets2;
    Description description;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaVerbEditor)
};
