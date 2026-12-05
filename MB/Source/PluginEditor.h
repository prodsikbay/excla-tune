#pragma once

#include "PluginProcessor.h"
#include "ui/MBWidgets.h"

// Everything is laid out on a fixed 1536 x 1024 design canvas that is scaled to the window size.
class MBCanvas final : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;

private:
    void paintStatic (juce::Graphics& g);
    juce::Image cache;
    float cacheScale = 0.0f;
};

// One band's column: header, FREQ / Q, solo / bypass, threshold, range / attack / release.
class BandStrip final : public juce::Component
{
public:
    BandStrip (ExclaMBProcessor& p, int bandIndex);
    ~BandStrip() override;

    std::function<void (int)> onSelect;
    void setSelected (bool s);
    void refresh();

    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;

    ExclaMBProcessor& proc;
    int band;
    bool selected = false, bandOn = true;

    ui::BandHeader header;
    ui::ChipButton solo { "S", true }, byp { "BYP", false };
    ui::Knob thresh { true }, range { false }, attack { false }, release { false };
    std::unique_ptr<ui::ParamPill> freqPill, qPill, threshPill, rangePill, attackPill, releasePill;
    std::unique_ptr<juce::ButtonParameterAttachment> soloAtt, bypAtt;
    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    juce::RangedAudioParameter* onParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandStrip)
};

class ExclaMBEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ExclaMBEditor (ExclaMBProcessor&);
    ~ExclaMBEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr float kW = 1536.0f, kH = 1024.0f;

private:
    void timerCallback() override;
    void layout();
    void select (int band);
    void showSettingsMenu();

    ExclaMBProcessor& proc;
    ui::Fonts::Holder fonts; // declared first so the typefaces outlive every component
    ui::LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };
    MBCanvas canvas;

    ui::PresetBar presetBar;
    ui::PowerButton power;
    ui::IconButton gear { "Settings", ui::IconButton::Icon::Gear };

    ui::ChromeButton multiBtn { "Multiband", 18.0f, 600, 12.0f }, wideBtn { "Wideband", 18.0f, 600, 12.0f };
    std::unique_ptr<ui::ChoiceBox> detectBox;
    std::unique_ptr<ui::ParamPill> kneePill;
    std::vector<std::unique_ptr<ui::MasterButton>> masters;

    std::unique_ptr<ui::BandGraph> graph;
    std::vector<std::unique_ptr<BandStrip>> strips;

    ui::BarMeter meterL, meterR;
    ui::Knob mixKnob { true };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAtt;
    std::unique_ptr<ui::ParamPill> outPill, mixPill;
    ui::MBGuide guide;

    std::unique_ptr<juce::ParameterAttachment> modeAtt, bypassAtt;
    std::vector<float> scratch = std::vector<float> (16384);
    int selected = 2, lastPreset = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaMBEditor)
};
