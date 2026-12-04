#pragma once

#include "PluginProcessor.h"
#include "ui/SevenSixWidgets.h"

// Everything is laid out on a fixed 2172 x 724 design canvas that is scaled to the window size.
class SevenSixCanvas final : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;

private:
    void paintStatic (juce::Graphics& g);
    juce::Image cache;
    float cacheScale = 0.0f;
};

// Clicking the EXCLA AUDIO / 76 lockup opens presets and settings.
class SevenSixHeader final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onClick;
    SevenSixHeader() { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTooltip ("Presets and settings"); }
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
};

class ExclaSevenSixEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ExclaSevenSixEditor (ExclaSevenSixProcessor&);
    ~ExclaSevenSixEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr float kW = 2172.0f, kH = 724.0f;

private:
    struct RadioGroup
    {
        std::vector<std::unique_ptr<ui::ChromeButton>> buttons;
        std::vector<int> values; // parameter index for each button
        std::unique_ptr<juce::ParameterAttachment> att;
    };

    void timerCallback() override;
    void layout();
    void bindGroup (RadioGroup& grp, const char* paramId, juce::StringArray labels, std::vector<int> values, float px);
    void showMenu();

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    ExclaSevenSixProcessor& proc;
    ui::Fonts::Holder fonts; // declared first so the typefaces outlive every component
    ui::SevenSixLookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };
    SevenSixCanvas canvas;
    SevenSixHeader header;

    ui::SevenSixKnob inputKnob, outputKnob, attackKnob, releaseKnob, mixKnob, trimKnob;
    RadioGroup ratioGroup, meterGroup, analogGroup, revisionGroup;
    ui::PillSwitch autoMakeup;
    ui::Lamp lamp;
    ui::VUMeter76 vu;
    ui::SevenSixGuide guide;

    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::unique_ptr<ButtonAtt> autoAtt;

    double lastTick = 0.0;
    float vuDb = -40.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaSevenSixEditor)
};
