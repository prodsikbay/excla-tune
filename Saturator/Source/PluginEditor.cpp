#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kDeg = juce::MathConstants<float>::pi / 180.0f;

    juce::Font titleFont() { return Fonts::inter (27.0f, 800); }
    juce::Font labelFont() { return Fonts::inter (20.0f, 800); }
    juce::Font scaleFont() { return Fonts::inter (17.0f, 600); }
    juce::Font smallFont() { return Fonts::inter (15.5f, 600); }

    // brushed knob with a lime pointer; arc only where the design shows one
    kit::KnobLook look (float discScale, bool arc, float ringScale = 0.93f, float arcWidth = 6.0f)
    {
        kit::KnobLook l;
        l.arc = arc;
        l.discScale = discScale;
        l.ringScale = ringScale;
        l.arcWidth = arcWidth;
        l.track = juce::Colours::transparentBlack;
        l.pointer = col::lime;
        l.pointerFrom = 0.42f;
        l.pointerTo = 0.92f;
        l.pointerWidth = 0.0f;
        return l;
    }

    void icon (juce::Graphics& g, juce::Rectangle<float> r, int kind)
    {
        const auto c = r.getCentre();
        juce::Path p;
        const float w = 24.0f, h = 9.0f;
        if (kind == 0)        // low shelf: up on the left
        {
            p.startNewSubPath (c.x - w, c.y - h); p.lineTo (c.x - 8.0f, c.y - h);
            p.cubicTo (c.x - 1.0f, c.y - h, c.x + 1.0f, c.y + h, c.x + 8.0f, c.y + h); p.lineTo (c.x + w, c.y + h);
        }
        else if (kind == 1)   // bell
        {
            p.startNewSubPath (c.x - w, c.y + h); p.lineTo (c.x - 12.0f, c.y + h);
            p.cubicTo (c.x - 5.0f, c.y + h, c.x - 6.0f, c.y - h, c.x, c.y - h);
            p.cubicTo (c.x + 6.0f, c.y - h, c.x + 5.0f, c.y + h, c.x + 12.0f, c.y + h); p.lineTo (c.x + w, c.y + h);
        }
        else                  // high shelf: up on the right
        {
            p.startNewSubPath (c.x - w, c.y + h); p.lineTo (c.x - 8.0f, c.y + h);
            p.cubicTo (c.x - 1.0f, c.y + h, c.x + 1.0f, c.y - h, c.x + 8.0f, c.y - h); p.lineTo (c.x + w, c.y - h);
        }
        g.setColour (col::ink);
        g.strokePath (p, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void screw (juce::Graphics& g, float x, float y, float r = 12.0f)
    {
        juce::DropShadow (juce::Colours::black.withAlpha (0.3f), 4, { 0, 1 }).drawForRectangle (g, juce::Rectangle<float> (x - r, y - r, 2 * r, 2 * r).toNearestInt());
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, x - r * 0.6f, y - r * 0.7f, juce::Colour (0xff7d838a), x + r * 0.7f, y + r * 0.8f, false));
        g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
        g.setColour (juce::Colour (0xff5d6268)); g.drawEllipse (x - r, y - r, 2 * r, 2 * r, 1.0f);
        g.setColour (juce::Colour (0xff4a4f55));
        const float a = 0.7f;
        g.drawLine (x - std::cos (a) * r * 0.7f, y + std::sin (a) * r * 0.7f, x + std::cos (a) * r * 0.7f, y - std::sin (a) * r * 0.7f, 2.2f);
    }

    // tick marks around a knob between r0 and r1 (every 'major' tick a little longer)
    void ticks (juce::Graphics& g, juce::Point<float> c, float r0, float r1, int n, int major, float w = 1.8f)
    {
        g.setColour (col::ink);
        for (int i = 0; i < n; ++i)
        {
            const float a = (-135.0f + 270.0f * (float) i / (float) (n - 1)) * kDeg;
            const bool big = major > 0 && i % major == 0;
            g.drawLine ({ c.getPointOnCircumference (big ? r0 - 3.0f : r0, a), c.getPointOnCircumference (r1, a) }, big ? w * 1.25f : w);
        }
    }

    kit::VUStyle satVU()
    {
        kit::VUStyle s;
        s.face = { 11.0f, 11.0f, 424.0f, 200.0f };
        s.arcCentre = { 222.0f, 510.0f };
        s.radius = 428.0f;
        s.halfAngle = 0.36f;
        s.pivot = { 222.0f, 300.0f };
        s.numberPx = 20.5f;
        s.hotLabels = false;
        s.cornerVU = false;
        s.topVU = true;
        s.minusTwoLabel = false;   // the true VU law puts -2 too close to -3 and -1 for a number
        s.darkBezel = false;
        s.hot = col::lime;
        s.thickHot = true;
        s.logo = "EXCLA AUDIO";
        s.logoSub = "";
        s.logoY = 153.0f;
        s.logoPx = 39.0f * 132.0f / draw::textWidth (Fonts::display (39.0f), "EXCLA AUDIO");
        s.bezel = 11.0f;
        s.corner = 28.0f;
        s.faceHi = juce::Colour (0xfffbfbfb);
        s.faceLo = juce::Colour (0xffe3e5e8);
        return s;
    }
}

//==============================================================================
void ExclaSaturatorEditor::Led::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const juce::Colour colours[] = { col::lime, col::lime, juce::Colour (0xffffd21a), juce::Colour (0xffff3b30) };
    kit::ledLight (g, r.getCentre(), juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - 4.0f, state > 0, colours[juce::jlimit (0, 3, state)]);
}

float ExclaSaturatorEditor::FreqDots::xFor (int i) const { return 15.0f + 38.6f * (float) i; }

void ExclaSaturatorEditor::FreqDots::paint (juce::Graphics& g)
{
    const char* labels[] = { "80", "160", "380", "750", "1.5k", "3k" };
    for (int i = 0; i < 6; ++i)
    {
        const float x = xFor (i);
        draw::text (g, labels[i], { x - 24.0f, 4.0f, 48.0f, 24.0f }, smallFont(), col::ink);
        const juce::Point<float> c (x, 40.0f);
        if (i == current)
        {
            g.setColour (col::glow.withAlpha (0.35f)); g.fillEllipse (c.x - 10.0f, c.y - 10.0f, 20.0f, 20.0f);
            g.setGradientFill (juce::ColourGradient (col::limeHi, c.x - 3.0f, c.y - 4.0f, col::lime, c.x + 5.0f, c.y + 6.0f, true));
            g.fillEllipse (c.x - 6.5f, c.y - 6.5f, 13.0f, 13.0f);
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb7bcc2), c.x, c.y - 6.0f, juce::Colour (0xffe4e7ea), c.x, c.y + 6.0f, false));
            g.fillEllipse (c.x - 6.5f, c.y - 6.5f, 13.0f, 13.0f);
            g.setColour (juce::Colour (0xff9aa0a6)); g.drawEllipse (c.x - 6.5f, c.y - 6.5f, 13.0f, 13.0f, 1.0f);
        }
    }
}

void ExclaSaturatorEditor::FreqDots::mouseUp (const juce::MouseEvent& e)
{
    int best = 0;
    for (int i = 1; i < 6; ++i)
        if (std::abs (e.position.x - xFor (i)) < std::abs (e.position.x - xFor (best))) best = i;
    att.setValueAsCompleteGesture ((float) best);
}

//==============================================================================
ExclaSaturatorEditor::ExclaSaturatorEditor (ExclaSaturatorProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      input (look (0.86f, true, 0.93f, 6.0f)), output (look (0.86f, true, 0.93f, 6.0f)),
      ratio (look (0.87f, false)), drive (look (0.90f, true, 0.975f, 6.5f)),
      preGain (look (0.925f, false)), preFreq (look (0.925f, false)), preQ (look (0.925f, false)),
      postGain (look (0.925f, false)), postFreq (look (0.925f, false)), postQ (look (0.925f, false)),
      vu (satVU()),
      routing (P (SatIDs::routing), { "MONO", "M/S", "ST" }, 17.0f),
      meter (P (SatIDs::meter), { "IN", "OUT" }, 18.0f),
      xover (P (SatIDs::xover), { "LOW", "HIGH" }, 17.0f),
      mode (P (SatIDs::mode), { "TG", "REDD", "OFF" }, 19.0f),
      preType (P (SatIDs::preType), { "LOW", "BELL", "HIGH" }, 16.0f),
      postType (P (SatIDs::postType), { "LOW", "BELL", "HIGH" }, 16.0f),
      preOn (P (SatIDs::preOn)), postOn (P (SatIDs::postOn)), compOn (P (SatIDs::compOn)),
      freqDots (P (SatIDs::xfreq))
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };

    for (auto* c : std::initializer_list<juce::Component*> { &input, &output, &ratio, &drive, &preGain, &preFreq, &preQ, &postGain, &postFreq, &postQ,
                                                             &blend, &mix, &vu, &routing, &meter, &xover, &mode, &preType, &postType,
                                                             &preOn, &postOn, &compOn, &freqDots, &inLed, &outLed })
        canvas.addAndMakeVisible (c);

    auto attach = [this] (const char* id, juce::Slider& s) { attachments.push_back (std::make_unique<SA> (proc.apvts, id, s)); };
    attach (SatIDs::input, input);   attach (SatIDs::output, output); attach (SatIDs::ratio, ratio); attach (SatIDs::drive, drive);
    attach (SatIDs::preGain, preGain); attach (SatIDs::preFreq, preFreq); attach (SatIDs::preQ, preQ);
    attach (SatIDs::postGain, postGain); attach (SatIDs::postFreq, postFreq); attach (SatIDs::postQ, postQ);
    attach (SatIDs::blend, blend); attach (SatIDs::mix, mix);
    for (auto* k : { &input, &output, &preGain, &postGain }) k->setDoubleClickReturnValue (true, 0.0);
    preFreq.setDoubleClickReturnValue (true, 600.0); postFreq.setDoubleClickReturnValue (true, 600.0);
    preQ.setDoubleClickReturnValue (true, 2.0); postQ.setDoubleClickReturnValue (true, 2.0);
    ratio.setDoubleClickReturnValue (true, 2.5); drive.setDoubleClickReturnValue (true, 50.0);
    blend.setDoubleClickReturnValue (true, 70.0); mix.setDoubleClickReturnValue (true, 80.0);

    for (auto* f : { &blend, &mix })
    {
        f->litBelow = true;
        f->slotWidth = 16.0f;
        f->capW = 51.0f; f->capH = 42.0f;
        f->topPad = 32.0f; f->bottomPad = 32.0f;
    }
    for (auto* s : { &preOn, &postOn, &compOn }) { s->onText = "ON"; s->offText = "OFF"; s->textPx = 18.0f; }
    for (auto* s : { &routing, &meter, &xover, &mode }) s->radius = 16.0f;
    for (auto* s : { &preType, &postType })
    {
        s->radius = 10.0f;
        s->icons = { [] (juce::Graphics& g, juce::Rectangle<float> r, bool) { icon (g, r, 0); },
                     [] (juce::Graphics& g, juce::Rectangle<float> r, bool) { icon (g, r, 1); },
                     [] (juce::Graphics& g, juce::Rectangle<float> r, bool) { icon (g, r, 2); } };
    }

    input.setTooltip ("Input gain, -24 to +24 dB. The light turns yellow near full scale and red when the input clips.");
    output.setTooltip ("Output gain, -24 to +24 dB. A limiter holds the output under -0.9 dBFS; the light turns red while it works.");
    routing.setTooltip ("MONO: saturate the mid only (the sides stay clean). M/S: mid and side separately. ST: left and right.");
    meter.setTooltip ("The VU shows the input or the output (0 VU = -18 dBFS)");
    preOn.setTooltip ("Pre EQ on / off (before the compander and the saturator: shapes what gets driven)");
    postOn.setTooltip ("Post EQ on / off (after the saturator)");
    compOn.setTooltip ("Compander on / off: lifts quiet detail in one band so it drives the saturator harder");
    ratio.setTooltip ("Compander ratio, 1.0 to 4.0: how strongly quiet detail is lifted (low ratios lean lower, high ratios higher)");
    xover.setTooltip ("Compander band: LOW (below the frequency) or HIGH (above it)");
    freqDots.setTooltip ("Compander crossover frequency");
    mode.setTooltip ("TG: solid state, round and warm. REDD: valve, edgier. OFF: no saturation (EQ and compander only).");
    drive.setTooltip ("Drive: up to 50 adds harmonics with headroom; 50 to 100 goes from gentle clipping to full crunch. Level stays near steady.");
    blend.setTooltip ("Compander blend, 0 to 100");
    mix.setTooltip ("Mix: dry (0) to fully saturated (100). Parallel saturation below 100.");
    for (auto* k : { &preGain, &postGain }) k->setTooltip ("EQ gain, -36 to +36 dB");
    for (auto* k : { &preFreq, &postFreq }) k->setTooltip ("EQ frequency, 18 Hz to 18 kHz");
    for (auto* k : { &preQ, &postQ }) k->setTooltip ("EQ Q, 0.5 to 10 (the bell's width; the shelves' slope)");
    for (auto* s : { &preType, &postType }) s->setTooltip ("EQ shape: low shelf, bell or high shelf");

    attachHeader (proc.apvts, SatIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 19.0f;
    guide.title = "EXCLA SATURATOR";
    guide.subtitle = "ANALOG HARMONIC SATURATOR";
    guide.cardW = 1020.0f; guide.cardH = 900.0f; guide.headW = 180.0f;
    guide.lines = {
        "FLOW  Input -> Pre EQ -> Compander -> Saturator (mixed with the dry input) -> Post EQ -> Output.",
        "SATURATOR  TG is solid state: round and warm. REDD is valve: edgier, with more even harmonics. OFF leaves the EQ and compander.",
        "DRIVE  0 to 50 adds harmonics with clean headroom; 50 to 100 runs from gentle clipping to full crunch. Level is held near steady.",
        "COMPANDER  Lifts quiet detail in a band (LOW = below, HIGH = above the X-OVER frequency) so it drives harder. RATIO sets how much; BLEND how much is used.",
        "MIX  Below 100 it is parallel saturation: the dry input under the driven signal.",
        "EQ  Pre EQ shapes what gets driven; Post EQ shapes the result. Low shelf, bell or high shelf, +-36 dB.",
        "ROUTING  ST: left and right. M/S: mid and side separately. MONO: only the mid is driven, the sides stay clean.",
        "OUTPUT  A limiter keeps the output under -0.9 dBFS. The lights: input level (yellow near clipping, red clipping) and limiter (red).",
        "TIPS  Shift-drag for fine moves. Double-click a control to reset it.",
    };

    layout();
    finishSetup (proc.uiScale, 0.4f, 1.0f);
}

ExclaSaturatorEditor::~ExclaSaturatorEditor() { stopTimer(); }

void ExclaSaturatorEditor::layout()
{
    power.setBounds (902, 30, 62, 52);
    gear.setBounds (974, 30, 62, 52);
    presetBar.setBounds (842, 494, 238, 54);

    auto knobAt = [] (juce::Component& k, float cx, float cy, float half)
    { k.setBounds (juce::Rectangle<float> (cx - half, cy - half, 2 * half, 2 * half).toNearestInt()); };
    knobAt (input, 162, 307, 80);   knobAt (output, 961, 307, 80);
    knobAt (ratio, 426, 575, 46);   knobAt (drive, 561, 857, 122);
    knobAt (preGain, 190, 777, 54); knobAt (preFreq, 189, 949, 54); knobAt (preQ, 188, 1122, 54);
    knobAt (postGain, 991, 777, 54); knobAt (postFreq, 991, 949, 54); knobAt (postQ, 990, 1122, 54);

    inLed.setBounds (254, 146, 24, 24);
    outLed.setBounds (1056, 146, 24, 24);
    vu.setBounds (338, 130, 446, 222);
    meter.setBounds (513, 365, 189, 33);
    routing.setBounds (46, 514, 236, 35);
    preOn.setBounds (199, 625, 81, 33);
    postOn.setBounds (1002, 625, 81, 33);
    compOn.setBounds (701, 437, 80, 33);
    xover.setBounds (586, 518, 160, 32);
    freqDots.setBounds (556, 560, 225, 52);
    mode.setBounds (548, 661, 242, 34);
    preType.setBounds (52, 1234, 221, 38);
    postType.setBounds (852, 1234, 221, 38);
    blend.setBounds (429, 1060, 60, 282);
    mix.setBounds (673, 1060, 60, 282);
}

void ExclaSaturatorEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);

    // ---- chassis: silver frame, lighter face
    {
        const juce::Rectangle<float> frame (6.0f, 6.0f, kW - 12.0f, kH - 12.0f);
        juce::Path fp; fp.addRoundedRectangle (frame, 30.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 12, { 0, 4 }).drawForPath (g, fp);
        juce::ColourGradient fg (juce::Colour (0xfff7f8f9), 0, frame.getY(), juce::Colour (0xffc4c9ce), 0, frame.getBottom(), false);
        fg.addColour (0.5, juce::Colour (0xffe6e9ec));
        g.setGradientFill (fg); g.fillPath (fp);
        g.setColour (juce::Colour (0xff9aa1a8)); g.strokePath (fp, juce::PathStrokeType (1.4f));
        const auto face = frame.reduced (10.0f);
        juce::Path facep; facep.addRoundedRectangle (face, 22.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff3f4f6), 0, face.getY(), juce::Colour (0xffe2e5e8), 0, face.getBottom(), false));
        g.fillPath (facep);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.strokePath (facep, juce::PathStrokeType (1.2f));
        // diagonal glare across the top right
        juce::Path glare; glare.startNewSubPath (880, 16); glare.lineTo (1060, 16); glare.lineTo (980, 100); glare.lineTo (800, 100); glare.closeSubPath();
        g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillPath (glare);
        // lime accent on the top edge, slashes in a tab at the bottom
        g.setColour (col::glow.withAlpha (0.3f)); g.fillRoundedRectangle (118.0f, 0.0f, 192.0f, 9.0f, 4.0f);
        g.setColour (col::lime); g.fillRoundedRectangle (122.0f, 0.0f, 184.0f, 6.0f, 3.0f);
        juce::Path tab; tab.addRoundedRectangle (500.0f, 1356.0f, 122.0f, 40.0f, 10.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f3f5), 0, 1356.0f, juce::Colour (0xffcfd3d8), 0, 1396.0f, false));
        g.fillPath (tab);
        kit::slashes (g, 540.0f, 1368.0f, 16.0f, 12.0f, 5.0f);
        for (auto [x, y] : std::initializer_list<std::pair<float, float>> { { 44, 44 }, { 1078, 44 }, { 42, 1361 }, { 1080, 1360 } })
            screw (g, x, y);
    }

    // ---- header: the EXCLA AUDIO / EXCLA SATURATOR lockup and the subtitle
    kit::lockup (g, 85.0f, 63.0f, 148.0f, "EXCLA SATURATOR");
    draw::textAt (g, "Analog Harmonic Saturator", 330.0f, 95.0f, Fonts::inter (19.0f, 500, 0.06f), col::inkMuted);

    // ---- panels
    for (auto r : { juce::Rectangle<float> (20, 103, 282, 1238), { 820, 103, 284, 1238 }, { 313, 106, 495, 306 }, { 315, 424, 493, 212 }, { 315, 645, 493, 697 } })
        kit::card (g, r, 18.0f);

    const auto ft = titleFont(), fl = labelFont(), fs = scaleFont(), fsm = smallFont();
    auto centredAt = [&g] (const juce::String& t, float cx, float cy, const juce::Font& f, juce::Colour c = col::ink)
    { draw::text (g, t, { cx - 60.0f, cy - 13.0f, 120.0f, 26.0f }, f, c); };

    // ---- input / output
    for (auto [name, x, cx] : std::initializer_list<std::tuple<const char*, float, float>> { { "INPUT", 53.0f, 162.0f }, { "OUTPUT", 852.0f, 961.0f } })
    {
        draw::textAt (g, name, x, 170.0f, ft, col::ink);
        ticks (g, { cx, 307.0f }, 84.0f, 93.0f, 25, 6);
        centredAt ("0", cx - 0.5f, 197.0f, fs);
        centredAt ("-24", cx - 82.0f, 392.0f, fs);
        centredAt ("+24", cx + 79.0f, 392.0f, fs);
        centredAt ("dB", cx - 0.5f, 416.0f, fs, juce::Colour (0xff3a3e44));
    }
    kit::hDivider (g, 47.0f, 277.0f, 461.0f);
    kit::hDivider (g, 848.0f, 1077.0f, 461.0f);

    // ---- routing and the EQ columns
    draw::textAt (g, "ROUTING", 57.0f, 494.0f, Fonts::inter (19.0f, 800), col::ink);
    kit::hDivider (g, 37.0f, 283.0f, 592.0f);
    kit::hDivider (g, 838.0f, 1086.0f, 592.0f);
    for (auto [name, x, dx] : std::initializer_list<std::tuple<const char*, float, float>> { { "PRE EQ", 44.0f, 0.0f }, { "POST EQ", 845.0f, 801.0f } })
    {
        draw::textAt (g, name, x, 649.0f, Fonts::inter (29.0f, 800), col::ink);
        kit::hDivider (g, x, x + 121.0f, 669.0f);
        draw::textAt (g, "GAIN", x, 735.0f, fl, col::ink);
        draw::textAt (g, "FREQ", x, 902.0f, fl, col::ink);
        draw::textAt (g, "Q", x + 4.0f, 1073.0f, fl, col::ink);
        // gain
        kit::knobDots (g, { 190.0f + dx, 777.0f }, 62.0f, 25, 1.9f);
        centredAt ("0", 191.0f + dx, 702.0f, fs); centredAt ("-36", 120.0f + dx, 824.0f, fs); centredAt ("+36", 260.0f + dx, 824.0f, fs);
        centredAt ("dB", 189.0f + dx, 856.0f, fs, juce::Colour (0xff3a3e44));
        // frequency
        kit::knobDots (g, { 189.0f + dx, 949.0f }, 62.0f, 25, 1.9f);
        centredAt ("18", 120.0f + dx, 994.0f, fs); centredAt ("18k", 259.0f + dx, 994.0f, fs);
        centredAt ("Hz", 187.0f + dx, 1026.0f, fs, juce::Colour (0xff3a3e44));
        // Q
        kit::knobDots (g, { 188.0f + dx, 1122.0f }, 62.0f, 25, 1.9f);
        centredAt ("0.5", 117.0f + dx, 1166.0f, fs); centredAt ("10", 255.0f + dx, 1166.0f, fs);
        centredAt ("Q", 185.0f + dx, 1196.0f, fs, juce::Colour (0xff3a3e44));
        // shape labels
        centredAt ("LOW", 85.0f + dx, 1291.0f, Fonts::inter (17.0f, 700));
        centredAt ("BELL", 161.0f + dx, 1291.0f, Fonts::inter (17.0f, 700));
        centredAt ("HIGH", 237.0f + dx, 1291.0f, Fonts::inter (17.0f, 700));
    }

    // ---- meter
    centredAt ("METER", 456.0f, 381.0f, Fonts::inter (19.0f, 800), juce::Colour (0xff55595e));

    // ---- compander
    draw::textAt (g, "COMPANDER", 340.0f, 463.0f, ft, col::ink);
    kit::hDivider (g, 340.0f, 690.0f, 476.0f);
    centredAt ("RATIO", 427.0f, 492.0f, Fonts::inter (18.0f, 800));
    kit::knobDots (g, { 426.0f, 575.0f }, 53.0f, 13, 2.0f);
    centredAt ("2.5", 426.0f, 513.0f, fsm); centredAt ("1.0", 364.0f, 610.0f, fsm); centredAt ("4.0", 486.0f, 610.0f, fsm);
    kit::vDivider (g, 530.0f, 500.0f, 618.0f);
    centredAt ("X-OVER", 666.0f, 492.0f, Fonts::inter (18.0f, 800));

    // ---- saturator
    draw::textAt (g, "SATURATOR", 339.0f, 686.0f, ft, col::ink);
    kit::hDivider (g, 339.0f, 790.0f, 703.0f);
    {
        const juce::Point<float> c (561.0f, 857.0f);
        ticks (g, c, 126.0f, 134.0f, 21, 2, 2.0f);
        for (int i = 0; i <= 20; ++i)
        {
            const float a = (-135.0f + 270.0f * (float) i / 20.0f) * kDeg;
            const auto pt = c.getPointOnCircumference (148.0f, a);
            draw::text (g, juce::String (i * 5), { pt.x - 22.0f, pt.y - 11.0f, 44.0f, 22.0f }, fs, col::ink);
        }
        centredAt ("DRIVE", 561.0f, 1006.0f, Fonts::inter (23.0f, 800));
    }
    kit::hDivider (g, 333.0f, 790.0f, 1032.0f);
    kit::vDivider (g, 561.0f, 1062.0f, 1330.0f);
    for (auto [name, cx, numRight, dashX] : std::initializer_list<std::tuple<const char*, float, float, float>> {
             { "BLEND", 439.0f, 405.0f, 418.0f }, { "MIX", 685.0f, 650.0f, 662.0f } })
    {
        centredAt (name, cx, 1066.0f, Fonts::inter (23.0f, 800));
        for (int v = 0; v <= 100; v += 10)
        {
            const float y = 1310.0f - 2.18f * (float) v;
            draw::text (g, juce::String (v), { numRight - 50.0f, y - 10.0f, 50.0f, 20.0f }, Fonts::inter (16.0f, 600), col::ink, juce::Justification::centredRight);
            g.setColour (col::ink); g.fillRect (dashX, y - 0.8f, 10.0f, 1.6f);
        }
    }
}

void ExclaSaturatorEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = lastTick > 0.0 ? (float) juce::jlimit (0.001, 0.1, (now - lastTick) * 0.001) : 1.0f / 30.0f;
    lastTick = now;
    const bool showOut = proc.apvts.getRawParameterValue (SatIDs::meter)->load() > 0.5f;
    float inDb = -60.0f, outDb = -60.0f;
    const bool hasIn = proc.vuIn.take (inDb), hasOut = proc.vuOut.take (outDb);
    if (showOut ? hasOut : hasIn) vuDb = showOut ? outDb : inDb;
    else vuDb = -60.0f;
    vu.step (vuDb, dt);

    // lights: input level, output limiter
    inHold = juce::jmax (proc.inPeak.exchange (0.0f), inHold * 0.8f);
    const float inPk = juce::Decibels::gainToDecibels (inHold, -100.0f);
    inLed.set (inPk >= -0.3f ? 3 : inPk > -6.0f ? 2 : inPk > -50.0f ? 1 : 0);
    limHold = juce::jmin (proc.limiterMin.exchange (1.0f), juce::jmin (1.0f, limHold + 0.05f));
    outLed.set (limHold < 0.99f ? 3 : (hasOut && outDb > -40.0f) || inPk > -50.0f ? 1 : 0);
    refreshPresetName (proc.getPresetIndex());
}
