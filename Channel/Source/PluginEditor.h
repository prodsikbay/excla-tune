#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ExclaKit.h"

class ExclaChannelEditor final : public ui::kit::EditorBase
{
public:
    explicit ExclaChannelEditor (ExclaChannelProcessor&);
    ~ExclaChannelEditor() override;

    static constexpr float kW = 1111.0f, kH = 1502.0f, kTop = 86.0f; // the design (1111 x 1416) under an 86 px header

private:
    void timerCallback() override;
    void layout();
    void paintArtwork (juce::Graphics&);

    // gain-reduction LEDs (3 / 6 / 10 / 14 / 20 dB)
    struct GRLeds final : public juce::Component
    {
        float gr = 0.0f;
        void paint (juce::Graphics&) override;
    };
    // peak readout under the meters (click to reset)
    struct PeakReadout final : public juce::Component, public juce::SettableTooltipClient
    {
        float peakDb = -200.0f;
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override { peakDb = -200.0f; repaint(); }
    };

    ExclaChannelProcessor& proc;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    juce::RangedAudioParameter& P (const char* id) { return *proc.apvts.getParameter (id); }

    ui::kit::Knob line, mic, ratio, cThresh, cRelease, gThresh, gRange, gRelease, hpf, lpf,
                  hfGain, hfFreq, hmfGain, hmfFreq, lmfGain, lmfFreq, lfGain, lfFreq;
    ui::kit::Fader fader;
    std::vector<std::unique_ptr<SA>> attachments;
    ui::kit::ToggleChip analog, pad, phase, gate, split, hfBell, lfBell, eqIn;
    ui::kit::ParamLED analogLed, padLed, phaseLed, gateLed, splitLed, hfBellLed, lfBellLed, eqInLed;
    ui::kit::ChoiceChip dynByp, dynOut, eqByp, eqSc, typeE, typeG, meterIn, meterOut;
    ui::kit::ParamLED dynBypLed, dynOutLed, eqBypLed, eqScLed;
    ui::kit::Segmented hmfQ, lmfQ;
    ui::kit::PillToggle cFast, gFast;
    ui::kit::BarMeter meterL, meterR;
    ui::kit::ParamPill outPill;
    GRLeds grLeds;
    PeakReadout peak;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaChannelEditor)
};
