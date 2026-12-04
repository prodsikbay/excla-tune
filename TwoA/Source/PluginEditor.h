#pragma once

#include "PluginProcessor.h"
#include "ui/TwoAWidgets.h"

// Everything is laid out on a fixed 2048 x 768 design canvas that is scaled to the window size.
class TwoACanvas final : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;

private:
    void paintStatic (juce::Graphics& g);
    juce::Image cache;
    float cacheScale = 0.0f;
};

// Clicking the EXCLA AUDIO / 2A lockup opens presets and settings.
class HeaderButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onClick;
    HeaderButton() { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTooltip ("Presets and settings"); }
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
};

class ExclaTwoAEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ExclaTwoAEditor (ExclaTwoAProcessor&);
    ~ExclaTwoAEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr float kW = 2048.0f, kH = 768.0f;
    static juce::Rectangle<float> lockupBounds();

private:
    void timerCallback() override;
    void layout();
    void bindChoice (ui::Switch& sw, const char* paramId, std::unique_ptr<juce::ParameterAttachment>& att);
    void showMenu();

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    ExclaTwoAProcessor& proc;
    ui::Fonts::Holder fonts; // declared first so the typefaces outlive every component
    ui::TwoALookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };
    TwoACanvas canvas;
    HeaderButton header;

    ui::Switch compSwitch { { "COMPRESS", "LIMIT" }, true, 19.0f };
    ui::PillSwitch autoMakeup;
    ui::Switch meterSwitch { { "GR", "INPUT", "OUTPUT" }, false, 21.0f };
    ui::Switch analogSwitch { { "50 Hz", "60 Hz", "OFF" }, false, 20.0f };
    ui::VUMeter vu;
    ui::LedMeter inMeter, outMeter;

    // controls before the readouts that listen to them: members are destroyed in reverse order
    ui::TwoAKnob gainKnob, prKnob, hiFreqKnob, mixKnob, trimKnob;
    std::unique_ptr<ui::DarkReadout> gainReadout, prReadout, trimReadout;
    std::unique_ptr<ui::BracketValue> hiFreqValue;
    ui::TwoAGuide guide;

    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::unique_ptr<ButtonAtt> autoAtt;
    std::unique_ptr<juce::ParameterAttachment> modeAtt, meterAtt, analogAtt;

    double lastTick = 0.0;
    float vuDb = -40.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaTwoAEditor)
};
