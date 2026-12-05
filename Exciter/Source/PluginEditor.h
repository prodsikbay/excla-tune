#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaExciterEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaExciterEditor (ExclaExciterProcessor&);
    ~ExclaExciterEditor() override;

    static constexpr float kW = 1774.0f, kH = 887.0f;

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    ExclaExciterProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;

    ui::kit::VUMeter vu;
    ui::kit::Segmented modeSel, meterSel, analogSel;
    ui::kit::Knob input, axMix, output, mains;
    std::unique_ptr<SA> inputAtt, axMixAtt, outputAtt, mainsAtt;
    ui::kit::ParamPill inputPill, outputPill;

    double lastTick = 0.0;
    float vuDb = -40.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaExciterEditor)
};
