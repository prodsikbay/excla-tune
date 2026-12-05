#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaEQP1AEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaEQP1AEditor (ExclaEQP1AProcessor&);
    ~ExclaEQP1AEditor() override;

    static constexpr float kW = 2172.0f, kH = 724.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    ExclaEQP1AProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;

    ui::kit::Knob lowBoost, lowAtten, highBoost, highAtten, bandwidth, gain;
    ui::kit::StepKnob attenSel, lowFreq, highFreq;
    std::vector<std::unique_ptr<SA>> attachments;
    ui::kit::ChoiceLabels attenSelLabels;
    ui::kit::BatToggle inSwitch;
    ui::kit::ParamLED inLed;
    ui::kit::ChoiceChip mainsOff, mains60, mains50;
    ui::kit::VUMeter vu;

    double lastTick = 0.0;
    float vuDb = -40.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaEQP1AEditor)
};
