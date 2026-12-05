#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kDeg = juce::MathConstants<float>::pi / 180.0f;
    // the meter's arc (component coordinates of the display at 24, 134): its centre and radii
    constexpr float kCx = 748.0f, kCy = 609.0f, kRin = 482.0f, kRout = 522.0f, kRdot = 503.0f, kRlabel = 449.0f;
    constexpr float kA0 = -48.5f, kA1 = 48.5f;   // degrees from straight up
    // the scale: levels (dBFS) at angles (degrees)
    constexpr float kDb[]  = { -120.0f, -96.0f, -48.0f, -24.0f, -12.0f, -6.0f, -3.0f, 0.0f };
    constexpr float kAng[] = { -48.5f, -33.2f, -17.0f, 0.0f, 16.5f, 31.6f, 40.7f, 48.5f };

    float angleFor (float db)
    {
        if (db <= kDb[0]) return kAng[0];
        for (int i = 1; i < 8; ++i)
            if (db <= kDb[i]) return kAng[i - 1] + (db - kDb[i - 1]) / (kDb[i] - kDb[i - 1]) * (kAng[i] - kAng[i - 1]);
        return kAng[7];
    }
    juce::Point<float> onArc (float deg, float r) { return { kCx + r * std::sin (deg * kDeg), kCy - r * std::cos (deg * kDeg) }; }
    juce::String minus() { return juce::String::fromUTF8 ("\xe2\x88\x92"); }

    kit::KnobLook bigLook()
    {
        kit::KnobLook l; l.discScale = 0.86f; l.ringScale = 0.94f; l.arcWidth = 11.0f;
        l.pointerWidth = 9.0f; l.pointerFrom = 0.51f; l.pointerTo = 0.91f;
        return l;
    }
    kit::KnobLook trimLook()
    {
        kit::KnobLook l; l.discScale = 0.76f; l.ringScale = 0.89f; l.arcWidth = 6.0f; l.fromCentre = true;
        l.pointerWidth = 5.0f; l.pointerFrom = 0.55f; l.pointerTo = 0.74f;
        return l;
    }
    // text drawn along the arc (rotated to its angle), centred on a point
    void arcText (juce::Graphics& g, const juce::String& t, float deg, float r, const juce::Font& f, juce::Colour c, bool upright = false)
    {
        const auto p = onArc (deg, r);
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (upright ? 0.0f : deg * kDeg).translated (p.x, p.y));
        draw::textAt (g, t, -draw::textWidth (f, t) * 0.5f, f.getAscent() * 0.36f, f, c);
        g.restoreState();
    }
    // a thick radial bar on the arc
    void radialBar (juce::Graphics& g, float deg, float r0, float r1, float w, juce::Colour c, bool glow)
    {
        const auto a = onArc (deg, r0), b = onArc (deg, r1);
        if (glow) { g.setColour (c.withAlpha (0.3f)); g.drawLine ({ a, b }, w * 2.4f); }
        g.setColour (c); g.drawLine ({ a, b }, w);
    }
}

//==============================================================================
ExclaAirEditor::ArcMeter::ArcMeter()
{
    setTooltip ("AIR: the output level (dBFS). The lit arc and the ball are the RMS level, the bright line the peak. "
                "The bar at the right end turns red if the output goes over 0 dBFS (click to reset).");
}

void ExclaAirEditor::ArcMeter::update (float rmsDb, float peakDb, bool clipped)
{
    const int c = clipped ? 1 : 0;
    if (std::abs (rmsDb - rms) > 0.05f || std::abs (peakDb - peak) > 0.05f || (clip > 0) != (c > 0))
    {
        rms = rmsDb; peak = peakDb; clip = c;
        repaint();
    }
}

void ExclaAirEditor::ArcMeter::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    // the screen: near black, with a soft sheen from the top right
    juce::Path screen; screen.addRoundedRectangle (r, 30.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff111311), 0, 0, juce::Colour (0xff050605), 0, r.getHeight(), false));
    g.fillPath (screen);
    g.saveState(); g.reduceClipRegion (screen);
    {
        juce::Path sheen;
        sheen.startNewSubPath (1180.0f, 0.0f); sheen.lineTo (r.getWidth(), 0.0f); sheen.lineTo (r.getWidth(), 150.0f); sheen.lineTo (1290.0f, 200.0f); sheen.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), r.getWidth(), 0.0f, juce::Colours::white.withAlpha (0.0f), 1200.0f, 180.0f, false));
        g.fillPath (sheen);
        juce::ColourGradient vig (juce::Colours::transparentBlack, kCx, 260.0f, juce::Colours::black.withAlpha (0.45f), 0.0f, r.getHeight(), true);
        g.setGradientFill (vig); g.fillRect (r);
    }
    g.restoreState();
    g.setColour (juce::Colours::black); g.strokePath (screen, juce::PathStrokeType (1.5f));

    // the title
    const auto tf = Fonts::inter (41.0f, 700, 0.62f);
    kit::centred (g, "AIR", 744.0f + 0.31f * 41.0f * 0.5f, 58.0f, tf, juce::Colours::white);

    // glow under the lit part of the arc
    const float aR = angleFor (rms), aP = angleFor (peak), hot = angleFor (-6.0f);
    const bool any = rms > -119.0f;
    if (any)
    {
        juce::Path lit; lit.addCentredArc (kCx, kCy, 0.5f * (kRin + kRout), 0.5f * (kRin + kRout), 0.0f, kA0 * kDeg, aR * kDeg, true);
        g.setColour (col::glow.withAlpha (0.10f)); g.strokePath (lit, juce::PathStrokeType (kRout - kRin + 22.0f));
    }
    // the ticks
    for (float a = kA0; a <= kA1 + 0.01f; a += 0.6f)
    {
        const float t = (a - kA0) / (kA1 - kA0);
        juce::Colour c;
        if (any && a <= aR) c = a >= hot ? col::limeHi : col::lime.withAlpha (0.50f + 0.45f * t);
        else c = col::lime.withAlpha (0.12f + 0.12f * t);
        g.setColour (c);
        g.drawLine ({ onArc (a, kRin), onArc (a, kRout) }, 2.2f);
    }
    // the ends: a lime start mark, and the clip mark at the top end
    radialBar (g, kA0 - 1.8f, kRin + 4.0f, kRout + 6.0f, 9.0f, col::lime, true);
    const juce::Colour endC = clip > 0 ? juce::Colour (0xffff4b3e) : (peak > -0.5f ? col::limeHi : col::lime.withAlpha (0.45f));
    radialBar (g, kA1 + 1.8f, kRin + 4.0f, kRout + 6.0f, 9.0f, endC, clip > 0 || peak > -0.5f);

    // the dots and the labels of the scale
    const auto lf = Fonts::inter (25.0f, 600);
    const char* labels[] = { "-Inf", "-96", "-48", "-24", "-12", "-6", "-3", "+" };
    for (int i = 0; i < 8; ++i)
    {
        if (i > 0 && i < 7)
        {
            const auto d = onArc (kAng[i], kRdot);
            g.setColour (juce::Colours::white); g.fillEllipse (d.x - 4.5f, d.y - 4.5f, 9.0f, 9.0f);
        }
        juce::String t (labels[i]);
        if (t.startsWithChar ('-')) t = minus() + t.substring (1);
        const bool hotLabel = i >= 5;
        const juce::Colour lc = i == 7 && clip > 0 ? juce::Colour (0xffff5a4e) : (hotLabel ? col::lime : juce::Colours::white.withAlpha (0.92f));
        arcText (g, t, kAng[i] + (i == 0 ? 1.0f : 0.0f), i == 0 ? kRlabel - 6.0f : (i == 7 ? kRlabel - 4.0f : kRlabel), i == 7 ? Fonts::inter (34.0f, 700) : lf, lc, i == 7);
    }

    // the peak line and the RMS ball
    if (peak > -119.0f)
        radialBar (g, aP, kRin - 4.0f, kRout + 4.0f, 3.0f, juce::Colours::white.withAlpha (0.9f), false);
    if (any)
    {
        const auto b = onArc (aR, kRdot);
        g.setGradientFill (juce::ColourGradient (col::glow.withAlpha (0.55f), b.x, b.y, col::glow.withAlpha (0.0f), b.x + 22.0f, b.y, true));
        g.fillEllipse (b.x - 22.0f, b.y - 22.0f, 44.0f, 44.0f);
        g.setColour (col::limeHi); g.fillEllipse (b.x - 8.5f, b.y - 8.5f, 17.0f, 17.0f);
        g.setColour (juce::Colours::white.withAlpha (0.85f)); g.fillEllipse (b.x - 4.0f, b.y - 5.0f, 7.0f, 7.0f);
    }
}

//==============================================================================
ExclaAirEditor::LinkButton::LinkButton (juce::RangedAudioParameter& p)
    : param (p), att (p, [this] (float) { repaint(); })
{
    att.sendInitialUpdate();
    setTooltip ("LINK: MID AIR and HIGH AIR move together (each keeps its distance from the other)");
}

void ExclaAirEditor::LinkButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    const float rad = r.getHeight() * 0.5f;
    if (on())
    {
        juce::Path p; p.addRoundedRectangle (r, rad);
        juce::DropShadow (col::lime.withAlpha (0.5f), 12, { 0, 2 }).drawForPath (g, p);
    }
    draw::chrome (g, r, rad, on(), false);
    // two interlocking links
    const auto c = r.getCentre();
    g.setColour (col::ink);
    const juce::PathStrokeType st (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path a; a.addRoundedRectangle (c.x - 24.0f, c.y - 8.5f, 26.0f, 17.0f, 8.5f);
    juce::Path b; b.addRoundedRectangle (c.x - 2.0f, c.y - 8.5f, 26.0f, 17.0f, 8.5f);
    g.saveState();
    g.excludeClipRegion (juce::Rectangle<float> (c.x - 5.0f, c.y - 12.0f, 10.0f, 24.0f).toNearestInt());
    g.strokePath (a, st); g.strokePath (b, st);
    g.restoreState();
    g.drawLine (c.x - 7.0f, c.y, c.x + 7.0f, c.y, 3.6f);
}

void ExclaAirEditor::LinkButton::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    att.setValueAsCompleteGesture (on() ? 0.0f : 1.0f);
}

//==============================================================================
ExclaAirEditor::ExclaAirEditor (ExclaAirProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      midKnob (bigLook()), highKnob (bigLook()), trimKnob (trimLook()),
      midAtt (P (AirIDs::mid), midKnob), highAtt (P (AirIDs::high), highKnob), trimAtt (P (AirIDs::trim), trimKnob),
      linkBtn (P (AirIDs::link)),
      bigPowerAtt (P (AirIDs::power), [this] (float v) { bigPower.setToggleState (v < 0.5f, juce::dontSendNotification); }),
      trimPill (P (AirIDs::trim), 25.0f, kit::ParamPill::Style::Raised, 14.0f)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    canvas.addAndMakeVisible (meter);
    meter.onReset = [this] { clipHold = 0; peakDb = -200.0f; meter.update (vuDb, peakDb, false); };
    for (auto* k : { &midKnob, &highKnob, &trimKnob }) { canvas.addAndMakeVisible (k); k->setPopupDisplayEnabled (false, false, nullptr); }
    midKnob.setDoubleClickReturnValue (true, 35.0);
    highKnob.setDoubleClickReturnValue (true, 35.0);
    trimKnob.setDoubleClickReturnValue (true, 0.0);
    midKnob.setTooltip ("MID AIR: lifts the presence band (around 5 kHz), most on quiet detail and least on loud, bright parts. Double-click resets.");
    highKnob.setTooltip ("HIGH AIR: lifts the top (from about 10 kHz) and adds the octave above, smoothly and without harshness. Double-click resets.");
    trimKnob.setTooltip ("TRIM: the output level (-12 to +12 dB), to level-match after the lift. Double-click resets.");

    // LINK: a move of one big knob moves the other by as much (only for moves made here, not automation or presets)
    lastMid = (float) midKnob.getValue(); lastHigh = (float) highKnob.getValue();
    midKnob.onValueChange = [this] { linkFrom (midKnob, lastMid, highKnob, lastHigh); };
    highKnob.onValueChange = [this] { linkFrom (highKnob, lastHigh, midKnob, lastMid); };
    midKnob.onDragStart = [this] { if (linkBtn.on()) P (AirIDs::high).beginChangeGesture(); };
    midKnob.onDragEnd = [this] { if (linkBtn.on()) P (AirIDs::high).endChangeGesture(); };
    highKnob.onDragStart = [this] { if (linkBtn.on()) P (AirIDs::mid).beginChangeGesture(); };
    highKnob.onDragEnd = [this] { if (linkBtn.on()) P (AirIDs::mid).endChangeGesture(); };
    canvas.addAndMakeVisible (linkBtn);

    canvas.addAndMakeVisible (bigPower);
    bigPower.onClick = [this] { bigPowerAtt.setValueAsCompleteGesture (bigPower.getToggleState() ? 0.0f : 1.0f); };
    bigPowerAtt.sendInitialUpdate();
    bigPower.setTooltip ("POWER: switch EXCLA AIR on or off (a true bypass)");

    trimPill.textFor = [] (float v) { return (v < -0.05f ? minus() : (v > 0.05f ? juce::String ("+") : juce::String())) + juce::String (std::abs (v) < 0.05f ? 0.0f : std::abs (v), 1) + " dB"; };
    trimPill.dragPixels = 300.0f;
    canvas.addAndMakeVisible (trimPill);

    attachHeader (proc.apvts, AirIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 27.0f;
    guide.title = "EXCLA AIR";
    guide.subtitle = "DYNAMIC HIGH FREQUENCY PROCESSOR";
    guide.cardW = 1180.0f; guide.cardH = 700.0f; guide.headW = 190.0f;
    guide.lines = {
        "MID AIR  Lifts the presence band (around 5 kHz, up to +6 dB). Great on vocals for a clear, forward sound.",
        "HIGH AIR  Lifts the top (from about 10 kHz, up to +8 dB) and adds the octave above for real air on dull sources.",
        "DYNAMIC  Both lifts are strongest on quiet detail and back off on loud, bright parts (sibilance, cymbals), so it stays smooth.",
        "LINK  Moves MID AIR and HIGH AIR together. TRIM sets the output (-12 to +12 dB) to level-match after the lift.",
        "METER  The output level: the lit arc and the ball are RMS, the bright line the peak; the right end turns red over 0 dBFS.",
        "TIPS  Vocals: MID 30-55, HIGH 40-60. Mix bus: 10-25 each. No latency; POWER is a true bypass.",
    };

    layout();
    finishSetup (proc.uiScale, 0.35f, 1.0f);
}

ExclaAirEditor::~ExclaAirEditor() { stopTimer(); }

void ExclaAirEditor::linkFrom (kit::Knob& moved, float& last, kit::Knob& other, float& otherLast)
{
    const float v = (float) moved.getValue();
    const float delta = v - last;
    last = v;
    if (linking || ! linkBtn.on() || ! moved.isMouseOverOrDragging() || std::abs (delta) < 1.0e-6f) return;
    const juce::ScopedValueSetter<bool> guard (linking, true);
    other.setValue (juce::jlimit (0.0, 100.0, other.getValue() + (double) delta), juce::sendNotificationSync);
    otherLast = (float) other.getValue();
}

void ExclaAirEditor::layout()
{
    presetBar.setBounds (928, 20, 372, 72);
    power.setBounds (1330, 17, 78, 78);
    gear.setBounds (1430, 17, 78, 78);
    meter.setBounds (24, 134, 1488, 378);
    bigPower.setBounds (88, 688, 88, 88);
    midKnob.setBounds (308, 545, 300, 300);
    highKnob.setBounds (903, 545, 300, 300);
    linkBtn.setBounds (705, 671, 108, 56);
    trimKnob.setBounds (1345, 672, 110, 110);
    trimPill.setBounds (1330, 792, 140, 46);
}

void ExclaAirEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    // the lime rails along the bottom
    g.setColour (col::glow.withAlpha (0.32f));
    g.fillRoundedRectangle (20.0f, 946.0f, 588.0f, 30.0f, 15.0f); g.fillRoundedRectangle (928.0f, 946.0f, 588.0f, 30.0f, 15.0f);
    g.setColour (col::lime);
    g.fillRoundedRectangle (24.0f, 950.0f, 580.0f, 22.0f, 11.0f); g.fillRoundedRectangle (932.0f, 950.0f, 580.0f, 22.0f, 11.0f);

    kit::card (g, { 10.0f, 8.0f, 1516.0f, 110.0f }, 38.0f);
    kit::lockup (g, 73.0f, 56.0f, 197.0f, "EXCLA AIR");
    kit::card (g, { 10.0f, 122.0f, 1516.0f, 404.0f }, 40.0f);
    kit::card (g, { 10.0f, 534.0f, 1516.0f, 396.0f }, 40.0f);

    // the tab under the card that carries the slashes
    {
        juce::Path tab;
        tab.startNewSubPath (552.0f, 918.0f);
        tab.lineTo (590.0f, 984.0f); tab.quadraticTo (600.0f, 1001.0f, 622.0f, 1001.0f);
        tab.lineTo (914.0f, 1001.0f); tab.quadraticTo (936.0f, 1001.0f, 946.0f, 984.0f);
        tab.lineTo (984.0f, 918.0f); tab.closeSubPath();
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 12, { 0, 5 }).drawForPath (g, tab);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeceef1), 0, 918.0f, juce::Colour (0xffe2e5e9), 0, 1001.0f, false));
        g.fillPath (tab);
        g.setColour (juce::Colours::white); g.strokePath (tab, juce::PathStrokeType (1.0f));
        // blend the tab into the card above
        g.setColour (juce::Colour (0xffeceef1)); g.fillRect (553.0f, 914.0f, 430.0f, 15.0f);
    }
    kit::slashes (g, 698.0f, 951.0f, 30.0f, 30.0f, 12.0f, 3);

    // the controls
    const auto tf = Fonts::inter (27.0f, 700);
    kit::centred (g, "POWER", 134.0f, 657.0f, tf);
    kit::centred (g, "TRIM", 1400.0f, 657.0f, tf);
    kit::vDivider (g, 244.0f, 632.0f, 812.0f);
    kit::vDivider (g, 1280.0f, 632.0f, 812.0f);
    const auto nf = Fonts::inter (26.0f, 600);
    kit::centred (g, "0", 341.0f, 840.0f, nf); kit::centred (g, "100", 593.0f, 840.0f, nf);
    kit::centred (g, "0", 936.0f, 840.0f, nf); kit::centred (g, "100", 1188.0f, 840.0f, nf);
    const auto bf = Fonts::inter (31.0f, 700, 0.18f);
    kit::centred (g, "MID AIR", 461.0f + 0.09f * 31.0f * 0.5f, 891.0f, bf);
    kit::centred (g, "HIGH AIR", 1058.0f + 0.09f * 31.0f * 0.5f, 891.0f, bf);
    g.setColour (juce::Colour (0xffc3c8ce));
    g.fillRect (628.0f, 698.0f, 57.0f, 2.0f); g.fillRect (833.0f, 698.0f, 53.0f, 2.0f);
}

void ExclaAirEditor::timerCallback()
{
    const float rp = proc.rmsPower();
    const float target = rp > 1.0e-14f ? 10.0f * std::log10 (rp) : -200.0f;
    if (target < -150.0f && vuDb < -118.0f) vuDb = -200.0f;
    else { vuDb = std::max (vuDb, -125.0f); vuDb += (std::max (target, -125.0f) - vuDb) * 0.2f; }
    const float pk = proc.takePeak();
    const float pkDb = pk > 1.0e-7f ? 20.0f * std::log10 (pk) : -200.0f;
    peakDb = std::max (pkDb, peakDb - 0.75f);
    if (pk > 1.0f) clipHold = 60;
    meter.update (vuDb, peakDb, clipHold > 0);
    if (clipHold > 0) --clipHold;
    refreshPresetName (proc.getPresetIndex());
}
