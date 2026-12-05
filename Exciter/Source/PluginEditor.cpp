#include "PluginEditor.h"

using namespace ui;

namespace
{
    // the VU meter sits in the box (36, 150) - (806, 392) of the design
    kit::VUStyle exciterVU()
    {
        kit::VUStyle s;
        s.face = { 14.0f, 14.0f, 742.0f, 216.0f };
        s.arcCentre = { 384.0f, 762.0f };
        s.radius = 662.0f;
        s.halfAngle = 0.371f;
        s.pivot = { 384.0f, 450.0f };
        s.numberPx = 24.0f;
        s.vuInsetX = 40.0f; s.vuInsetY = 24.0f;
        s.minusTwoTick = false;
        s.logoY = 175.0f;
        s.logoPx = 39.0f * 138.0f / draw::textWidth (Fonts::display (39.0f), "EXCLA");
        s.corner = 18.0f;
        return s;
    }

    kit::KnobLook smallKnob()
    {
        kit::KnobLook l;
        return l;
    }
    kit::KnobLook bigKnob()
    {
        kit::KnobLook l;
        l.pointerFrom = 0.42f; l.pointerTo = 1.0f;
        return l;
    }
    kit::KnobLook plainKnob()
    {
        kit::KnobLook l;
        l.arc = false;
        return l;
    }

    const juce::Font labelFont() { return Fonts::inter (27.5f, 800); }

    // text spread evenly across a width (the spaced subtitle), slanted like an italic
    void spacedItalic (juce::Graphics& g, const juce::String& t, float x, float baseline, float width, const juce::Font& f, juce::Colour c)
    {
        float natural = 0.0f;
        for (int i = 0; i < t.length(); ++i) natural += draw::textWidth (f, t.substring (i, i + 1));
        const float gap = t.length() > 1 ? (width - natural) / (float) (t.length() - 1) : 0.0f;
        g.saveState();
        g.addTransform (juce::AffineTransform::shear (-0.2f, 0.0f).translated (0.2f * baseline, 0.0f));
        float cx = x;
        for (int i = 0; i < t.length(); ++i)
        {
            const auto ch = t.substring (i, i + 1);
            draw::textAt (g, ch, cx, baseline, f, c);
            cx += draw::textWidth (f, ch) + gap;
        }
        g.restoreState();
    }
}

ExclaExciterEditor::ExclaExciterEditor (ExclaExciterProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      vu (exciterVU()),
      modeSel (*p.apvts.getParameter (ExciterIDs::mode), { "BP", "MIX1", "MIX2", "AX" }, 20.0f),
      meterSel (*p.apvts.getParameter (ExciterIDs::meter), { "IN", "OUT", "AX" }, 21.0f),
      analogSel (*p.apvts.getParameter (ExciterIDs::analog), { "OFF", "50 Hz", "60 Hz" }, 22.5f),
      input (smallKnob()), axMix (bigKnob()), output (smallKnob()), mains (plainKnob()),
      inputPill (*p.apvts.getParameter (ExciterIDs::input), 21.0f, kit::ParamPill::Style::Raised, 21.0f),
      outputPill (*p.apvts.getParameter (ExciterIDs::output), 21.0f, kit::ParamPill::Style::Raised, 21.0f)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };

    for (auto* c : std::initializer_list<juce::Component*> { &vu, &modeSel, &meterSel, &analogSel, &input, &axMix, &output, &mains, &inputPill, &outputPill })
        canvas.addAndMakeVisible (c);

    modeSel.radius = meterSel.radius = 15.0f;
    analogSel.radius = 16.0f;
    modeSel.setTooltip ("BP: the hardware bypass (colour only).  MIX1: smooth presence and air.  MIX2: the original phase mix (subtle, then a dip, then a strong edge).  AX: the processed signal only, for an aux return.");
    meterSel.setTooltip ("What the VU meter reads: the input, the output or the AX (processed) signal");
    analogSel.setTooltip ("Analog noise floor: off, or the unit's hiss with 50 Hz or 60 Hz mains hum");

    inputAtt  = std::make_unique<SA> (proc.apvts, ExciterIDs::input, input);
    axMixAtt  = std::make_unique<SA> (proc.apvts, ExciterIDs::axMix, axMix);
    outputAtt = std::make_unique<SA> (proc.apvts, ExciterIDs::output, output);
    mainsAtt  = std::make_unique<SA> (proc.apvts, ExciterIDs::noise, mains);
    input.setDoubleClickReturnValue (true, 0.0);
    output.setDoubleClickReturnValue (true, 0.0);
    axMix.setDoubleClickReturnValue (true, 6.0);
    mains.setDoubleClickReturnValue (true, 0.75);
    input.setTooltip ("Input level into the exciter (double-click for 0 dB)");
    output.setTooltip ("Output level (double-click for 0 dB)");
    axMix.setTooltip ("How much of the processed (AX) signal is mixed in. Works in MIX1 and MIX2.");
    mains.setTooltip ("Level of the analog noise floor, from off to the original unit's level (ANALOG must be 50 or 60 Hz)");

    attachHeader (proc.apvts, ExciterIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 29.0f;

    guide.title = "EXCLA EXCITER";
    guide.subtitle = "VINTAGE AURAL EXCITER";
    guide.lines = {
        "MODE  BP passes the signal through the modeled hardware only. MIX1 adds a smooth lift of presence and air with fresh harmonics. MIX2 is the original's phase mix: subtle low down, a dip in the top end around 4.5 to 7, then a strong edge.",
        "AX MIX  How much of the processed (AX) signal joins the dry one, from 0 to 10. Works in MIX1 and MIX2.",
        "AX  Outputs the processed signal alone: put EXCLA EXCITER on an aux, set MODE to AX and blend the return to taste.",
        "INPUT  Drives the exciter. Hotter input makes the harmonics stronger.",
        "OUTPUT  Final level, to match the bypassed sound.",
        "METER  The VU reads the input, the output or the AX signal (0 VU = -18 dBFS).",
        "ANALOG  Adds the unit's hiss and 50 Hz or 60 Hz mains hum. MAINS (NOISE) sets its level, from off to the original.",
        "TIPS  Shift-drag for fine moves. Double-click a knob to reset it, or a readout to type a value. Alt-click a readout to reset it.",
    };
    guide.cardH = 760.0f;

    layout();
    finishSetup (proc.uiScale, 0.4f, 1.0f);
}

ExclaExciterEditor::~ExclaExciterEditor() { stopTimer(); }

void ExclaExciterEditor::layout()
{
    presetBar.setBounds (1036, 30, 462, 62);
    power.setBounds (1546, 28, 78, 66);
    gear.setBounds (1655, 28, 80, 66);

    vu.setBounds (36, 150, 770, 242);
    modeSel.setBounds (214, 437, 412, 52);
    meterSel.setBounds (930, 437, 340, 52);
    analogSel.setBounds (1385, 236, 340, 60);

    auto knobAt = [] (juce::Component& k, float cx, float cy, float half)
    { k.setBounds (juce::Rectangle<float> (cx - half, cy - half, 2 * half, 2 * half).toNearestInt()); };
    knobAt (input, 265.0f, 672.0f, 97.8f);
    knobAt (output, 1116.0f, 672.0f, 97.8f);
    knobAt (axMix, 696.0f, 712.0f, 125.6f);
    knobAt (mains, 1555.0f, 480.0f, 94.5f);

    inputPill.setBounds (198, 788, 132, 42);
    outputPill.setBounds (1050, 788, 136, 42);
}

void ExclaExciterEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    kit::card (g, { 6.0f, 6.0f, 1762.0f, 110.0f }, 28.0f);
    kit::card (g, { 6.0f, 128.0f, 1762.0f, 752.0f }, 30.0f);

    // header lockup: EXCLA AUDIO / EXCITER (the same lockup in every EXCLA plugin)
    kit::lockup (g, 80.0f, 64.0f, 198.0f, "EXCITER");

    // title block
    {
        const juce::String title ("EXCLA EXCITER");
        const auto f = Fonts::display (50.0f);
        const auto ft = Fonts::display (50.0f * 464.0f / draw::textWidth (f, title));
        draw::textAt (g, title, 848.0f, 234.0f, ft, col::ink);
        spacedItalic (g, "VINTAGE AURAL EXCITER", 851.0f, 271.0f, 452.0f, Fonts::inter (16.5f, 500), col::inkSoft);
        kit::slashes (g, 990.0f, 332.0f, 29.0f, 40.0f, 11.0f);
        g.setColour (juce::Colour (0xff8e949b));
        g.fillRect (837.0f, 356.0f, 139.0f, 1.4f);
        g.fillRect (1156.0f, 356.0f, 160.0f, 1.4f);
    }

    // lower panel: mode, meter, input, AX mix, output
    kit::card (g, { 28.0f, 415.0f, 1300.0f, 442.0f }, 26.0f);
    const auto fl = labelFont();
    draw::textAt (g, "MODE", 85.0f, 472.0f, fl, col::ink);
    draw::textAt (g, "METER", 768.0f, 472.0f, fl, col::ink);
    kit::vDivider (g, 696.0f, 437.0f, 490.0f);
    kit::hDivider (g, 85.0f, 602.0f, 513.0f);
    kit::hDivider (g, 812.0f, 1273.0f, 513.0f);
    kit::vDivider (g, 459.0f, 567.0f, 824.0f);
    kit::vDivider (g, 924.0f, 567.0f, 824.0f);
    kit::centred (g, "INPUT", 268.0f, 566.0f, fl);
    kit::centred (g, "AX MIX", 696.0f, 545.0f, fl);
    kit::centred (g, "OUTPUT", 1116.0f, 566.0f, fl);
    const auto fs = Fonts::inter (20.5f, 700);
    kit::centred (g, "-18", 176.0f, 773.0f, fs);
    kit::centred (g, "+18", 352.0f, 773.0f, fs);
    kit::centred (g, "-18", 1032.0f, 774.0f, fs);
    kit::centred (g, "+18", 1208.0f, 774.0f, fs);
    kit::knobScale (g, { 696.0f, 712.0f }, 142.0f, { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" }, Fonts::inter (22.0f, 700));

    // right panel: analog noise floor
    kit::card (g, { 1348.0f, 150.0f, 407.0f, 708.0f }, 26.0f);
    draw::textAt (g, "ANALOG", 1385.0f, 202.0f, fl, col::ink);
    kit::hDivider (g, 1385.0f, 1725.0f, 332.0f);
    kit::centred (g, "MAINS", 1555.0f, 389.0f, fl);
    const auto fo = Fonts::inter (18.5f, 700);
    kit::centred (g, "OFF", 1465.0f, 559.0f, fo);
    kit::centred (g, "ORIG", 1652.0f, 559.0f, fo);
    kit::centred (g, "NOISE", 1555.0f, 630.0f, fl);
    kit::hDivider (g, 1385.0f, 1483.0f, 621.0f);
    kit::hDivider (g, 1627.0f, 1725.0f, 621.0f);
}

void ExclaExciterEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = lastTick > 0.0 ? (float) juce::jlimit (0.001, 0.1, (now - lastTick) * 0.001) : 1.0f / 30.0f;
    lastTick = now;

    float in = -60.0f, out = -60.0f, ax = -60.0f;
    const bool hasIn = proc.vuIn.take (in), hasOut = proc.vuOut.take (out), hasAx = proc.vuAx.take (ax);
    juce::ignoreUnused (hasIn, hasAx);
    const int sel = juce::roundToInt (proc.apvts.getRawParameterValue (ExciterIDs::meter)->load());
    if (hasOut) vuDb = sel == 0 ? in : sel == 2 ? ax : out;
    proc.outPeak.store (0.0f);
    vu.step (vuDb, dt);
    refreshPresetName (proc.getPresetIndex());
}
