#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kDeg = juce::MathConstants<float>::pi / 180.0f;

    // VU meter in the box (1640, 150) - (2112, 360) of the design: black bezel, cream face, red zone
    kit::VUStyle eqVU()
    {
        kit::VUStyle s;
        s.face = { 15.0f, 12.0f, 443.0f, 184.0f };
        s.arcCentre = { 235.0f, 413.0f };
        s.radius = 342.0f;
        s.halfAngle = 0.505f;
        s.pivot = { 235.0f, 321.0f };
        s.numberPx = 18.5f;
        s.cornerVU = false;
        s.minusTwoLabel = true;
        s.darkBezel = true;
        s.hot = juce::Colour (0xffd8141a);
        s.logoY = 145.0f;
        s.logoPx = 39.0f * 110.0f / draw::textWidth (Fonts::display (39.0f), "EXCLA");
        s.corner = 20.0f;
        s.faceHi = juce::Colour (0xfffcfcf8);
        s.faceLo = juce::Colour (0xffe2dbc3);
        return s;
    }

    const juce::Font labelFont() { return Fonts::inter (26.0f, 800); }
    const juce::Font scaleFont() { return Fonts::inter (21.0f, 700); }
    const juce::StringArray zeroToTen { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" };

    // the three stepped switches: knob centre, angles of the first and last position
    struct Step { float cx, cy, a0, a1; };
    constexpr Step kAttenSel { 1453.0f, 282.0f, -45.0f * kDeg, 45.0f * kDeg };
    constexpr Step kLowFreq  { 491.0f, 598.0f, -97.0f * kDeg, 68.0f * kDeg };
    constexpr Step kHighFreq { 1236.0f, 600.0f, -85.0f * kDeg, 119.0f * kDeg };
}

ExclaEQP1AEditor::ExclaEQP1AEditor (ExclaEQP1AProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      attenSel (kit::StepKnob::Look::Metal, kAttenSel.a0, kAttenSel.a1),
      lowFreq (kit::StepKnob::Look::ChickenHead, kLowFreq.a0, kLowFreq.a1),
      highFreq (kit::StepKnob::Look::Bar, kHighFreq.a0, kHighFreq.a1),
      attenSelLabels (*p.apvts.getParameter (EQIDs::attenSel),
                      { { "5", { 1375.0f - 1340.0f, 203.0f - 150.0f } }, { "10", { 1455.0f - 1340.0f, 172.0f - 150.0f } }, { "20", { 1536.0f - 1340.0f, 201.0f - 150.0f } } },
                      Fonts::inter (21.0f, 800)),
      inSwitch (*p.apvts.getParameter (EQIDs::eqIn)),
      inLed (*p.apvts.getParameter (EQIDs::eqIn)),
      mainsOff (*p.apvts.getParameter (EQIDs::mains), 0, "OFF", 21.0f, 13.0f),
      mains60 (*p.apvts.getParameter (EQIDs::mains), 2, "60 Hz", 21.0f, 13.0f),
      mains50 (*p.apvts.getParameter (EQIDs::mains), 1, "50 Hz", 21.0f, 13.0f),
      vu (eqVU())
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };

    for (auto* c : std::initializer_list<juce::Component*> { &lowBoost, &lowAtten, &highBoost, &highAtten, &bandwidth, &gain,
                                                             &attenSel, &lowFreq, &highFreq, &attenSelLabels, &inSwitch, &inLed,
                                                             &mainsOff, &mains60, &mains50, &vu })
        canvas.addAndMakeVisible (c);

    auto attach = [this] (const char* id, juce::Slider& s) { attachments.push_back (std::make_unique<SA> (proc.apvts, id, s)); };
    attach (EQIDs::lowBoost, lowBoost);   attach (EQIDs::lowAtten, lowAtten);
    attach (EQIDs::highBoost, highBoost); attach (EQIDs::highAtten, highAtten);
    attach (EQIDs::bandwidth, bandwidth); attach (EQIDs::gain, gain);
    attach (EQIDs::attenSel, attenSel);   attach (EQIDs::lowFreq, lowFreq); attach (EQIDs::highFreq, highFreq);
    for (auto* k : { &lowBoost, &lowAtten, &highBoost, &highAtten }) k->setDoubleClickReturnValue (true, 0.0);
    bandwidth.setDoubleClickReturnValue (true, 5.0);
    gain.setDoubleClickReturnValue (true, 0.0);

    lowBoost.setTooltip ("Low BOOST: a resonant shelf at the LOW FREQUENCY (up to +13.5 dB)");
    lowAtten.setTooltip ("Low ATTEN: a gentle shelf cut that reaches higher than the boost. Use both together for the Pultec low end.");
    highBoost.setTooltip ("High BOOST: a bell at the HIGH FREQUENCY (up to +16 dB); BANDWIDTH sets how wide");
    highAtten.setTooltip ("High ATTEN: a shelf cut at the ATTEN SEL frequency (up to -16 dB)");
    attenSel.setTooltip ("ATTEN SEL: where the high attenuation shelf sits (5, 10 or 20 kHz)");
    lowFreq.setTooltip ("LOW FREQUENCY: 20, 30, 60 or 100 Hz for the low boost and atten");
    highFreq.setTooltip ("HIGH FREQUENCY: 3, 4, 5, 8, 10, 12 or 16 kHz for the high boost");
    bandwidth.setTooltip ("BANDWIDTH of the high boost: sharp (low) to broad (high)");
    gain.setTooltip ("GAIN: output trim, -18 to +18 dB (double-click for 0 dB)");
    inSwitch.setTooltip ("IN: switches the EQ network in or out (the tube stage stays, like the hardware)");
    mainsOff.setTooltip ("MAINS: the original power supply's hum and hiss: off, 50 Hz or 60 Hz");
    mains60.setTooltip (mainsOff.getTooltip());
    mains50.setTooltip (mainsOff.getTooltip());

    attachHeader (proc.apvts, EQIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 29.0f;

    guide.title = "EXCLA EQP1A";
    guide.subtitle = "PROGRAM EQUALIZER";
    guide.cardW = 1300.0f; guide.cardH = 640.0f; guide.headW = 230.0f;
    guide.lines = {
        "LOW BOOST / ATTEN  Pick the LOW FREQUENCY (20, 30, 60, 100 Hz). BOOST adds weight; ATTEN cuts with a gentler shelf that reaches higher, so both together give a tight boost with a dip just above it.",
        "HIGH BOOST  A bell at the HIGH FREQUENCY (3 to 16 kHz). BANDWIDTH runs from sharp to broad.",
        "HIGH ATTEN  A shelf cut at the ATTEN SEL frequency (5, 10, 20 kHz) to smooth or darken the top.",
        "IN  Switches the EQ in and out to compare. The tube stage stays in, like the original.",
        "MAINS  Adds the original power supply's hum (50 or 60 Hz) and hiss. OFF for none.",
        "GAIN  Output trim to match levels. The VU reads the output (0 VU = -18 dBFS).",
        "TIPS  Shift-drag for fine moves. Double-click a knob to reset it.",
    };

    layout();
    finishSetup (proc.uiScale, 0.4f, 1.0f);
}

ExclaEQP1AEditor::~ExclaEQP1AEditor() { stopTimer(); }

void ExclaEQP1AEditor::layout()
{
    presetBar.setBounds (1401, 17, 491, 60);
    power.setBounds (1945, 16, 74, 62);
    gear.setBounds (2048, 16, 74, 62);

    auto knobAt = [] (juce::Component& k, float cx, float cy, float half)
    { k.setBounds (juce::Rectangle<float> (cx - half, cy - half, 2 * half, 2 * half).toNearestInt()); };
    knobAt (lowBoost, 251.0f, 280.0f, 97.8f);
    knobAt (lowAtten, 558.0f, 280.0f, 97.8f);
    knobAt (highBoost, 866.0f, 280.0f, 97.8f);
    knobAt (highAtten, 1160.0f, 280.0f, 97.8f);
    knobAt (attenSel, kAttenSel.cx, kAttenSel.cy, 88.0f);
    knobAt (lowFreq, kLowFreq.cx, kLowFreq.cy, 90.0f);
    knobAt (bandwidth, 870.0f, 587.0f, 86.0f);
    knobAt (highFreq, kHighFreq.cx, kHighFreq.cy, 89.0f);
    knobAt (gain, 1940.0f, 585.0f, 84.0f);

    attenSelLabels.setBounds (1340, 150, 240, 80);
    vu.setBounds (1640, 150, 472, 210);
    inSwitch.setBounds (100, 522, 60, 96);
    inLed.setBounds (200, 550, 36, 36);
    mainsOff.setBounds (1470, 514, 120, 58);
    mains60.setBounds (1597, 514, 125, 58);
    mains50.setBounds (1470, 586, 252, 58);
}

void ExclaEQP1AEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    kit::card (g, { 14.0f, 4.0f, 2144.0f, 88.0f }, 26.0f);
    kit::lockup (g, 105.0f, 51.0f, 185.0f, "EXCLA EQP1A");

    const auto fl = labelFont(), fs = scaleFont();

    // top row: low boost / atten, high boost / atten, atten sel, VU
    kit::card (g, { 14.0f, 102.0f, 2144.0f, 300.0f }, 28.0f);
    const float topLabelY = 150.0f;
    kit::centred (g, "BOOST", 251.0f, topLabelY, fl);
    kit::centred (g, "ATTEN", 558.0f, topLabelY, fl);
    kit::centred (g, "BOOST", 866.0f, topLabelY, fl);
    kit::centred (g, "ATTEN", 1160.0f, topLabelY, fl);
    kit::centred (g, "ATTEN SEL", 1455.0f, topLabelY, fl);
    for (float cx : { 251.0f, 558.0f, 866.0f, 1160.0f })
        kit::knobScale (g, { cx, 282.0f }, 116.0f, zeroToTen, fs);
    for (float x : { 408.0f, 714.0f, 1011.0f, 1316.0f, 1606.0f })
        kit::vDivider (g, x, 175.0f, 365.0f);
    // dots for 5 and 10 kHz (20 kHz has the pill)
    kit::knobDots (g, { kAttenSel.cx, kAttenSel.cy }, 90.0f, 2, 3.0f, col::ink, kAttenSel.a0, 0.0f);

    // bottom row: in, low frequency, bandwidth, high frequency, mains, gain
    kit::card (g, { 14.0f, 416.0f, 2144.0f, 294.0f }, 28.0f);
    kit::centred (g, "IN", 130.0f, 506.0f, fl);
    kit::centred (g, "LOW FREQUENCY", 489.0f, 462.0f, fl);
    kit::centred (g, "BANDWIDTH", 869.0f, 462.0f, fl);
    kit::centred (g, "HIGH FREQUENCY", 1243.0f, 462.0f, fl);
    kit::centred (g, "MAINS", 1596.0f, 473.0f, fl);
    kit::centred (g, "GAIN", 1938.0f, 461.0f, fl);
    for (float x : { 280.0f, 693.0f, 1043.0f, 1425.0f, 1759.0f })
        kit::vDivider (g, x, 450.0f, 685.0f);

    kit::knobDots (g, { kLowFreq.cx, kLowFreq.cy }, 89.0f, 4, 3.0f, col::ink, kLowFreq.a0, kLowFreq.a1);
    auto labelAt = [&g, &fs] (const char* t, float x, float y) { draw::text (g, t, { x - 40.0f, y - 14.0f, 80.0f, 28.0f }, fs, col::ink); };
    labelAt ("20", 366.0f, 608.0f); labelAt ("30", 396.0f, 530.0f); labelAt ("60", 533.0f, 489.0f); labelAt ("100", 609.0f, 554.0f);
    kit::knobDots (g, { kHighFreq.cx, kHighFreq.cy }, 92.0f, 7, 3.0f, col::ink, kHighFreq.a0, kHighFreq.a1);
    labelAt ("3", 1119.0f, 592.0f); labelAt ("4", 1146.0f, 530.0f); labelAt ("5", 1202.0f, 496.0f); labelAt ("8", 1273.0f, 496.0f);
    labelAt ("10", 1330.0f, 530.0f); labelAt ("12", 1357.0f, 591.0f); labelAt ("16", 1346.0f, 648.0f);
    kit::knobScale (g, { 870.0f, 589.0f }, 104.0f, { "", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" }, fs);
    kit::knobScale (g, { 1940.0f, 587.0f }, 106.0f, { "-18", "-15", "-12", "-9", "-6", "-3", "0", "3", "6", "9", "12", "15", "18" }, fs);
}

void ExclaEQP1AEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = lastTick > 0.0 ? (float) juce::jlimit (0.001, 0.1, (now - lastTick) * 0.001) : 1.0f / 30.0f;
    lastTick = now;
    float out = -60.0f;
    if (proc.vuOut.take (out)) vuDb = out;
    vu.step (vuDb, dt);
    refreshPresetName (proc.getPresetIndex());
}
