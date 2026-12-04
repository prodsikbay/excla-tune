#pragma once

#include "PluginProcessor.h"
#include "ui/Widgets.h"

// Everything is laid out on a fixed 1200 x 800 design canvas that is scaled to the window size.
class TuneCanvas final : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
    void invalidateCache() { cache = {}; repaint(); }

private:
    void paintStatic (juce::Graphics& g);
    juce::Image cache;
    float cacheScale = 0.0f;
};

class ExclaTuneEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ExclaTuneEditor (ExclaTuneProcessor&);
    ~ExclaTuneEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    void timerCallback() override;
    void showMenu();
    void layout();
    void addChoiceButtons (juce::OwnedArray<ui::ChromeButton>& buttons, const juce::StringArray& names, const char* paramId,
                           std::unique_ptr<juce::ParameterAttachment>& attachment, float px);

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    ExclaTuneProcessor& proc;
    ui::Fonts::Holder fonts; // declared first so the typefaces outlive every component
    ui::LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };
    TuneCanvas canvas;

    ui::IconButton infoButton { "About EXCLA TUNE", ui::IconButton::Icon::Info };
    ui::IconButton menuButton { "Presets and options", ui::IconButton::Icon::Menu };

    // controls before the readouts that listen to them: members are destroyed in reverse order
    ui::Knob speedKnob, transitionKnob, tolCentsKnob { false }, tolTimeKnob { false }, correctionKnob, formantKnob { false };
    juce::Slider vibratoSlider;
    std::unique_ptr<ui::ValuePill> speedPill, transitionPill, tolCentsPill, tolTimePill, correctionPill, vibratoPill, formantPill;
    ui::PillSwitch vibratoSwitch, formantSwitch;

    ui::CentsDial dial;
    ui::LevelMeter inMeter, outMeter;

    ui::IconButton octDown { "Octave down", ui::IconButton::Icon::OctaveDown }, octUp { "Octave up", ui::IconButton::Icon::OctaveUp };
    ui::KeyboardView keyboard;

    juce::OwnedArray<ui::ChromeButton> voiceButtons, rootButtons, accidentalButtons;
    juce::ComboBox scaleBox;

    ui::RoundButton refToneButton { "Reference tone: plays a tone at the MIDI note you hold", ui::RoundButton::Style::ReferenceTone };
    ui::RoundButton targetPitchButton { "Target pitch: incoming MIDI notes set the exact note to tune to", ui::RoundButton::Style::TargetPitch };
    ui::HzStepper hzStepper;

    ui::ChromeButton resetScaleButton { "RESET\nSCALE" }, sendButton { "SEND\nTO ALL" }, groupButton { "GROUP\nOCTAVES" }, receiveButton { "RECEIVE" };

    ui::InfoOverlay info;

    std::vector<std::unique_ptr<SliderAtt>> sliderAtts;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts;
    std::unique_ptr<ComboAtt> scaleAtt;
    std::unique_ptr<juce::ParameterAttachment> voiceAtt, rootAtt, accidentalAtt, hzAtt;

    int lastMidiCounter = 0, ledFrames = 0;
    bool ledOn = false;
    uint64_t lastNotesSig = 0;
    struct Led final : public juce::Component { bool on = false; void paint (juce::Graphics& g) override; } led;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ExclaTuneEditor)
};
