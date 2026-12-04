#pragma once

#include "PluginProcessor.h"
#include "ui/EsserWidgets.h"

// Everything is laid out on a fixed 1200 x 800 design canvas that is scaled to the window size.
class EsserCanvas final : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;

private:
    void paintStatic (juce::Graphics& g);
    juce::Image cache;
    float cacheScale = 0.0f;
};

class ExclaEsserEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ExclaEsserEditor (ExclaEsserProcessor&);
    ~ExclaEsserEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    void timerCallback() override;
    void layout();
    void bindChoice (ui::SegmentedControl& seg, const char* paramId, std::unique_ptr<juce::ParameterAttachment>& att);
    void setFrequency (float hz) { freqAtt->setValueAsPartOfGesture (hz); }
    void showSidechainMenu();
    void showSettingsMenu();

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;

    ExclaEsserProcessor& proc;
    ui::Fonts::Holder fonts; // declared first so the typefaces outlive every component
    ui::LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };
    EsserCanvas canvas;

    ui::PresetBar presetBar;
    ui::PowerButton power;
    ui::IconButton gear { "Settings", ui::IconButton::Icon::Gear };

    ui::SegmentedControl audioSeg { { "Split", "Broadband" }, 17.0f };
    ui::FreqStepper freqStepper;
    ui::SegmentedControl sidechainSeg { { "Highpass", "Bandpass" }, 17.0f, 46.0f };
    ui::SegmentedControl monitorSeg { { "Audio", "S-Chain" }, 17.0f };

    ui::Analyzer analyzer;
    ui::FilterDisplay filterDisplay;

    // controls before the readouts that listen to them: members are destroyed in reverse order
    ui::Knob thrKnob, attenKnob, outKnob;
    std::unique_ptr<ui::ValuePill> thrPill, attenPill, outPill;

    ui::BarMeter inMeter, outMeter;
    ui::EsserGuide guide;

    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::unique_ptr<juce::ParameterAttachment> modeAtt, filterAtt, monitorAtt, freqAtt, bypassAtt, slopeAtt;

    std::vector<float> scratch = std::vector<float> (16384);
    float grShown = 0.0f;
    int lastPreset = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaEsserEditor)
};
