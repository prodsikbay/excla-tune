#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kDeg = juce::MathConstants<float>::pi / 180.0f;
    constexpr float T = ExclaChannelEditor::kTop;

    juce::Font labelFont() { return Fonts::inter (18.5f, 700); }
    juce::Font numFont()   { return Fonts::inter (16.5f, 600); }
    juce::Font headFont()  { return Fonts::inter (23.0f, 800); }

    kit::KnobLook look (float a1Deg = 135.0f)
    {
        kit::KnobLook l;
        l.a1 = juce::MathConstants<float>::twoPi + a1Deg * kDeg;
        return l;
    }

    // the output meters' scale: label value -> design y (the meter reads dBFS + 16, so the top 16 is 0 dBFS)
    const std::vector<std::pair<float, float>> meterScale {
        { 16, 503 }, { 12, 563 }, { 8, 625 }, { 4, 690 }, { 0, 754 }, { -4, 818 }, { -8, 883 }, { -12, 947 },
        { -16, 1011 }, { -20, 1075 }, { -26, 1139 }, { -36, 1204 } };
    float meterY (float label)
    {
        if (label >= meterScale.front().first) return 488.0f;
        for (size_t i = 1; i < meterScale.size(); ++i)
            if (label >= meterScale[i].first)
            {
                const auto& a = meterScale[i - 1]; const auto& b = meterScale[i];
                return a.second + (b.second - a.second) * (a.first - label) / (a.first - b.first);
            }
        return 1225.0f;
    }

    void speakerIcon (juce::Graphics& g, juce::Rectangle<float> r, bool on)
    {
        const auto c = r.getCentre().translated (-8.0f, 0.0f);
        juce::Path body;
        body.startNewSubPath (c.x - 11, c.y - 5); body.lineTo (c.x - 4, c.y - 5); body.lineTo (c.x + 4, c.y - 12);
        body.lineTo (c.x + 4, c.y + 12); body.lineTo (c.x - 4, c.y + 5); body.lineTo (c.x - 11, c.y + 5); body.closeSubPath();
        g.setColour (on ? col::ink : juce::Colour (0xff8a9097)); g.fillPath (body);
        if (on)
            for (int k = 0; k < 2; ++k)
            {
                juce::Path w; const float rr = 9.0f + 7.0f * (float) k;
                w.addCentredArc (c.x + 4, c.y, rr, rr, 0, 0.55f, juce::MathConstants<float>::pi - 0.55f, true);
                g.strokePath (w, { 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
            }
        else
        {
            g.drawLine (c.x + 10, c.y - 7, c.x + 22, c.y + 7, 2.6f);
            g.drawLine (c.x + 10, c.y + 7, c.x + 22, c.y - 7, 2.6f);
        }
    }
    void peakIcon (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        juce::Path p; p.startNewSubPath (c.x - 15, c.y + 7); p.quadraticTo (c.x - 6, c.y + 6, c.x, c.y - 8); p.quadraticTo (c.x + 6, c.y + 6, c.x + 15, c.y + 7);
        g.setColour (col::ink); g.strokePath (p, { 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
    void wideIcon (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        juce::Path p; p.startNewSubPath (c.x - 15, c.y + 7); p.lineTo (c.x - 6, c.y + 7); p.quadraticTo (c.x, c.y + 7, c.x + 4, c.y - 7); p.lineTo (c.x + 15, c.y - 7);
        g.setColour (col::ink); g.strokePath (p, { 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
    std::function<void (juce::Graphics&, juce::Rectangle<float>, bool)> dotIcon (juce::Colour c)
    {
        return [c] (juce::Graphics& g, juce::Rectangle<float> r, bool)
        {
            const auto p = r.getCentre().translated (0.0f, r.getHeight() * 0.12f);
            if (c == col::lime) { g.setColour (col::lime.withAlpha (0.35f)); g.fillEllipse (p.x - 15, p.y - 15, 30, 30); }
            g.setColour (c); g.fillEllipse (p.x - 11, p.y - 11, 22, 22);
            g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillEllipse (p.x - 6, p.y - 8, 7, 5);
        };
    }
}

//==============================================================================
void ExclaChannelEditor::GRLeds::paint (juce::Graphics& g)
{
    const float steps[] = { 20.0f, 14.0f, 10.0f, 6.0f, 3.0f };
    for (int i = 0; i < 5; ++i)
    {
        const float y = 33.0f + 39.5f * (float) i;
        const bool lit = gr >= steps[i];
        kit::ledLight (g, { 32.0f, y }, 8.0f, lit, i >= 3 ? juce::Colour (0xffffd21a) : col::lime);
        draw::text (g, juce::String ((int) steps[i]), { 60.0f, y - 12.0f, 46.0f, 24.0f }, numFont(), col::ink);
    }
}

void ExclaChannelEditor::PeakReadout::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    juce::Path p; p.addRoundedRectangle (r, r.getHeight() * 0.5f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 6, { 0, 2 }).drawForPath (g, p);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffeceef1), 0, r.getBottom(), false));
    g.fillPath (p);
    g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
    const auto t = peakDb < -120.0f ? juce::String ("-Inf") : juce::String (peakDb, 1);
    draw::text (g, t, r, Fonts::inter (20.0f, 700), peakDb > -0.05f ? juce::Colour (0xffd8141a) : col::ink);
}

//==============================================================================
ExclaChannelEditor::ExclaChannelEditor (ExclaChannelProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      line (look()), mic (look()), ratio (look()), cThresh (look()), cRelease (look()), gThresh (look()), gRange (look()),
      gRelease (look()), hpf (look (90.0f)), lpf (look (90.0f)),
      hfGain (look()), hfFreq (look()), hmfGain (look()), hmfFreq (look()), lmfGain (look()), lmfFreq (look()), lfGain (look()), lfFreq (look()),
      analog (P (ChIDs::analog), "ANALOG", 19.0f, 12.0f), pad (P (ChIDs::pad), "-20 dB", 19.0f, 12.0f),
      phase (P (ChIDs::phase), juce::String (juce::CharPointer_UTF8 ("\xc3\x98")), 24.0f, 12.0f),
      gate (P (ChIDs::gate), "GATE", 19.0f, 12.0f), split (P (ChIDs::split), "SPLIT", 18.0f, 12.0f),
      hfBell (P (ChIDs::hfBell), "BELL", 18.0f, 12.0f), lfBell (P (ChIDs::lfBell), "BELL", 18.0f, 12.0f),
      eqIn (P (ChIDs::eqIn), "", 18.0f, 12.0f),
      analogLed (P (ChIDs::analog)), padLed (P (ChIDs::pad)), phaseLed (P (ChIDs::phase)), gateLed (P (ChIDs::gate)),
      splitLed (P (ChIDs::split)), hfBellLed (P (ChIDs::hfBell)), lfBellLed (P (ChIDs::lfBell)), eqInLed (P (ChIDs::eqIn)),
      dynByp (P (ChIDs::dynToOut), 0, "BYP", 19.0f, 10.0f), dynOut (P (ChIDs::dynToOut), 1, "CH.\nOUT", 17.0f, 10.0f),
      eqByp (P (ChIDs::eqToSc), 0, "BYP", 19.0f, 10.0f), eqSc (P (ChIDs::eqToSc), 1, "DYN\nS.C", 17.0f, 10.0f),
      typeE (P (ChIDs::eqType), 0, "", 16.0f, 10.0f), typeG (P (ChIDs::eqType), 1, "", 16.0f, 10.0f),
      meterIn (P (ChIDs::meter), 0, "IN", 19.0f, 10.0f), meterOut (P (ChIDs::meter), 1, "OUT", 19.0f, 10.0f),
      dynBypLed (P (ChIDs::dynToOut), false), dynOutLed (P (ChIDs::dynToOut)), eqBypLed (P (ChIDs::eqToSc), false), eqScLed (P (ChIDs::eqToSc)),
      hmfQ (P (ChIDs::hmfQ), { "N", "W" }, 16.0f), lmfQ (P (ChIDs::lmfQ), { "N", "W" }, 16.0f),
      cFast (P (ChIDs::cFast)), gFast (P (ChIDs::gFast)),
      outPill (P (ChIDs::output), 21.0f, kit::ParamPill::Style::Raised, 20.0f)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };

    std::initializer_list<juce::Component*> all {
        &line, &mic, &ratio, &cThresh, &cRelease, &gThresh, &gRange, &gRelease, &hpf, &lpf, &hfGain, &hfFreq, &hmfGain, &hmfFreq,
        &lmfGain, &lmfFreq, &lfGain, &lfFreq, &fader, &analog, &pad, &phase, &gate, &split, &hfBell, &lfBell, &eqIn,
        &analogLed, &padLed, &phaseLed, &gateLed, &splitLed, &hfBellLed, &lfBellLed, &eqInLed, &dynByp, &dynOut, &eqByp, &eqSc,
        &typeE, &typeG, &meterIn, &meterOut, &dynBypLed, &dynOutLed, &eqBypLed, &eqScLed, &hmfQ, &lmfQ, &cFast, &gFast,
        &meterL, &meterR, &outPill, &grLeds, &peak };
    for (auto* c : all) canvas.addAndMakeVisible (c);

    auto attach = [this] (const char* id, juce::Slider& s) { attachments.push_back (std::make_unique<SA> (proc.apvts, id, s)); };
    attach (ChIDs::line, line); attach (ChIDs::mic, mic); attach (ChIDs::ratio, ratio); attach (ChIDs::cThresh, cThresh);
    attach (ChIDs::cRelease, cRelease); attach (ChIDs::gThresh, gThresh); attach (ChIDs::gRange, gRange); attach (ChIDs::gRelease, gRelease);
    attach (ChIDs::hpf, hpf); attach (ChIDs::lpf, lpf); attach (ChIDs::hfGain, hfGain); attach (ChIDs::hfFreq, hfFreq);
    attach (ChIDs::hmfGain, hmfGain); attach (ChIDs::hmfFreq, hmfFreq); attach (ChIDs::lmfGain, lmfGain); attach (ChIDs::lmfFreq, lmfFreq);
    attach (ChIDs::lfGain, lfGain); attach (ChIDs::lfFreq, lfFreq); attach (ChIDs::output, fader);
    for (auto* k : { &line, &hfGain, &hmfGain, &lmfGain, &lfGain }) k->setDoubleClickReturnValue (true, 0.0);
    eqIn.led = true;   // a white button; the LED beside it shows the state
    mic.setDoubleClickReturnValue (true, 25.0);
    cThresh.setDoubleClickReturnValue (true, 10.0);
    fader.setDoubleClickReturnValue (true, 0.0);
    fader.topPad = 28.0f; fader.bottomPad = 28.0f; fader.capW = 54.0f; fader.capH = 104.0f;

    typeE.outlineWhenOn = typeG.outlineWhenOn = true;
    typeE.icon = dotIcon (col::lime);
    typeG.icon = dotIcon (col::ink);
    eqIn.icon = speakerIcon;
    hmfQ.icons = { peakIcon, wideIcon };
    lmfQ.icons = { peakIcon, wideIcon };
    hmfQ.radius = lmfQ.radius = 12.0f;

    for (auto* m : { &meterL, &meterR })
    {
        m->corner = 6.0f;
        m->yFor = [] (float dbfs) { return meterY (dbfs + 16.0f) - 488.0f; };
    }

    // tooltips
    line.setTooltip ("LINE: input trim, -20 to +20 dB");
    mic.setTooltip ("MIC: how hard the analog preamp is driven (with ANALOG on)");
    analog.setTooltip ("ANALOG: the console's preamp colour and saturation");
    pad.setTooltip ("-20 dB pad on the input");
    phase.setTooltip ("Polarity invert");
    hpf.setTooltip ("High-pass filter, 18 dB/oct (OUT, 16 to 350 Hz)");
    lpf.setTooltip ("Low-pass filter, 12 dB/oct (OUT, 12 to 3.5 kHz)");
    split.setTooltip ("SPLIT: put the filters before the dynamics");
    typeE.setTooltip ("EQ TYPE E (brown): constant-Q curves");
    typeG.setTooltip ("EQ TYPE G (black): bells narrow as you boost or cut, shelves with a little overshoot");
    eqIn.setTooltip ("EQ in / out");
    hfBell.setTooltip ("HF band as a bell instead of a shelf");
    lfBell.setTooltip ("LF band as a bell instead of a shelf");
    hmfQ.setTooltip ("HMF Q: narrow or wide");
    lmfQ.setTooltip ("LMF Q: narrow or wide");
    eqByp.setTooltip ("EQ TO DYN S.C: off (the EQ is in the signal path)");
    eqSc.setTooltip ("EQ TO DYN S.C: the EQ shapes what the dynamics hear instead of the sound");
    dynByp.setTooltip ("DYN TO CH OUT off: dynamics before the EQ");
    dynOut.setTooltip ("DYN TO CH OUT: dynamics after the EQ");
    ratio.setTooltip ("Compressor ratio, 1:1 to 20:1");
    cThresh.setTooltip ("Compressor threshold (+10 = off). Make-up gain follows automatically.");
    cRelease.setTooltip ("Compressor release, 0.1 to 4 s");
    cFast.setTooltip ("Fast attack for the compressor");
    gRange.setTooltip ("Expander / gate range: how far it turns down (0 = off)");
    gThresh.setTooltip ("Expander / gate threshold");
    gRelease.setTooltip ("Expander / gate release");
    gFast.setTooltip ("Fast attack for the expander / gate");
    gate.setTooltip ("GATE: a gate instead of a 1:2 expander");
    fader.setTooltip ("Output fader (double-click for 0 dB)");
    peak.setTooltip ("Peak level (click to reset)");

    attachHeader (proc.apvts, ChIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 27.0f;

    guide.title = "EXCLA CHANNEL";
    guide.subtitle = "SSL-STYLE CHANNEL STRIP";
    guide.cardW = 1020.0f; guide.cardH = 980.0f; guide.headW = 190.0f;
    guide.lines = {
        "INPUT  LINE trims the level. ANALOG adds the console preamp; MIC sets how hard it is driven. -20 dB pad and polarity.",
        "FILTERS  High-pass 18 dB/oct and low-pass 12 dB/oct, OUT at the far left. SPLIT puts them before the dynamics.",
        "EQ  Four bands, +-15 dB. HF and LF are shelves (or bells with BELL); HMF and LMF have narrow or wide Q.",
        "EQ TYPE  E (lime): constant-Q, smooth. G (black): bells narrow as you push them, punchier shelves.",
        "COMPRESS  RATIO, THRESHOLD (+10 is off), RELEASE and F. ATK. Make-up gain is automatic.",
        "EXPAND  RANGE (0 is off), THRESHOLD, RELEASE, F. ATK. GATE switches to a gate. The LEDs show gain reduction.",
        "ROUTING  Dynamics sit before the EQ. DYN TO CH.OUT moves them after it. EQ TO DYN S.C makes the EQ shape what the dynamics hear.",
        "OUTPUT  Fader -inf to +12 dB. METER shows input or output peaks (16 at the top is 0 dBFS).",
        "TIPS  Shift-drag for fine moves. Double-click a knob to reset it.",
    };

    layout();
    finishSetup (proc.uiScale, 0.4f, 1.0f);
}

ExclaChannelEditor::~ExclaChannelEditor() { stopTimer(); }

void ExclaChannelEditor::layout()
{
    presetBar.setBounds (24, 14, 640, 58);
    power.setBounds (953, 12, 66, 62);
    gear.setBounds (1029, 12, 66, 62);

    auto knobAt = [] (juce::Component& k, float cx, float cy, float half)
    { k.setBounds (juce::Rectangle<float> (cx - half, cy + T - half, 2 * half, 2 * half).toNearestInt()); };
    auto at = [] (juce::Component& c, int x, int y, int w, int h) { c.setBounds (x, y + (int) T, w, h); };

    knobAt (line, 119, 105, 58); knobAt (mic, 119, 268, 58);
    at (analogLed, 221, 60, 24, 24); at (analog, 256, 50, 116, 44);
    at (padLed, 221, 118, 24, 24);   at (pad, 256, 108, 116, 44);
    at (phaseLed, 221, 175, 24, 24); at (phase, 256, 166, 116, 44);
    at (dynByp, 232, 274, 64, 70); at (dynOut, 300, 274, 64, 70);
    at (dynBypLed, 253, 349, 24, 24); at (dynOutLed, 318, 349, 24, 24);

    knobAt (ratio, 113, 478, 56); knobAt (cThresh, 290, 483, 56);
    knobAt (cRelease, 113, 690, 52); knobAt (gThresh, 295, 690, 54);
    at (cFast, 121, 779, 50, 26);

    knobAt (gRange, 113, 901, 52);
    at (gateLed, 219, 859, 24, 24); at (gate, 256, 848, 114, 46);
    knobAt (gRelease, 113, 1075, 50);
    at (gFast, 121, 1149, 50, 26);
    at (grLeds, 229, 915, 126, 225);

    knobAt (hpf, 113, 1283, 54); knobAt (lpf, 295, 1316, 50);
    at (splitLed, 43, 1351, 24, 24); at (split, 80, 1340, 96, 46);

    at (typeE, 519, 66, 60, 88); at (typeG, 598, 66, 60, 88);
    at (eqInLed, 420, 207, 24, 24); at (eqIn, 626, 195, 121, 49);
    knobAt (hfGain, 492, 350, 57); knobAt (hfFreq, 690, 378, 47);
    at (hfBellLed, 624, 276, 24, 24); at (hfBell, 660, 265, 101, 45);
    knobAt (hmfGain, 492, 585, 57); knobAt (hmfFreq, 690, 610, 47);
    at (hmfQ, 434, 696, 142, 42);
    at (eqByp, 634, 793, 64, 71); at (eqSc, 700, 793, 62, 71);
    at (eqBypLed, 656, 873, 24, 24); at (eqScLed, 718, 873, 24, 24);
    knobAt (lmfGain, 492, 856, 57); knobAt (lmfFreq, 690, 996, 47);
    at (lmfQ, 434, 987, 140, 40);
    knobAt (lfGain, 492, 1148, 57); knobAt (lfFreq, 690, 1170, 47);
    at (lfBellLed, 610, 1302, 24, 24); at (lfBell, 648, 1291, 106, 46);

    at (meterIn, 951, 396, 64, 51); at (meterOut, 1018, 396, 67, 51);
    at (fader, 810, 446, 90, 804);
    at (meterL, 985, 488, 28, 737); at (meterR, 1024, 488, 28, 737);
    at (outPill, 807, 1265, 116, 44);
    at (peak, 963, 1265, 116, 44);
}

void ExclaChannelEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    // header strip (presets, power, settings)
    kit::card (g, { 10.0f, 6.0f, 1091.0f, 74.0f }, 22.0f);

    g.saveState();
    g.addTransform (juce::AffineTransform::translation (0.0f, T));
    const auto fl = labelFont(), fn = numFont(), fh = headFont();
    auto txt = [&g] (const juce::String& t, float cx, float cy, const juce::Font& f, juce::Colour c = col::ink)
    { draw::text (g, t, { cx - 70.0f, cy - 14.0f, 140.0f, 28.0f }, f, c); };
    auto scale = [&g, &fn] (float cx, float cy, float r, const juce::StringArray& labels, float a0Deg = -135.0f, float a1Deg = 135.0f)
    { kit::knobScale (g, { cx, cy }, r, labels, fn, col::ink, a0Deg * kDeg, a1Deg * kDeg); };
    auto ticks = [&g] (float cx, float cy, float r0, float r1, int n)
    {
        g.setColour (juce::Colour (0xff7d838a));
        for (int i = 0; i < n; ++i)
        {
            const float a = (-135.0f + 270.0f * (float) i / (float) (n - 1)) * kDeg;
            g.drawLine ({ juce::Point<float> (cx, cy).getPointOnCircumference (r0, a), juce::Point<float> (cx, cy).getPointOnCircumference (r1, a) }, 1.4f);
        }
    };
    auto box = [&g] (juce::Rectangle<float> r, const juce::String& title, const juce::Font& f)
    {
        g.setColour (juce::Colour (0xffb9bfc5)); g.drawRoundedRectangle (r, 10.0f, 1.2f);
        const float w = draw::textWidth (f, title) + 18.0f;
        g.setColour (juce::Colour (0xfff2f3f5)); g.fillRect (r.getCentreX() - w * 0.5f, r.getY() - 2.0f, w, 4.0f);
        draw::text (g, title, { r.getCentreX() - w * 0.5f, r.getY() - 14.0f, w, 28.0f }, f, col::ink);
    };

    // ---- cards
    for (auto r : { juce::Rectangle<float> (10, 10, 375, 375), { 10, 392, 375, 426 }, { 10, 826, 375, 358 }, { 10, 1192, 375, 213 },
                    { 395, 10, 390, 1395 }, { 795, 10, 305, 302 }, { 795, 322, 305, 1083 } })
        kit::card (g, r, 22.0f);

    // ---- input
    ticks (119, 105, 62, 68, 11); txt ("0", 119, 38, fn); txt ("-20", 60, 160, fn); txt ("+20", 178, 160, fn); txt ("LINE", 119, 186, fl);
    ticks (119, 268, 62, 68, 11); txt ("0", 66, 328, fn); txt ("50", 174, 328, fn); txt ("MIC", 119, 352, fl);
    box ({ 221, 253, 152, 125 }, "DYN TO", Fonts::inter (19.5f, 800));

    // ---- compressor
    scale (113, 478, 64, { "1", "", "", "", "", "", "", "", "", "", "20" });
    for (auto [lab, pv] : std::initializer_list<std::pair<const char*, float>> { { "2", 0.256f }, { "3", 0.4f }, { "5", 0.5f }, { "8", 0.607f } })
    {
        const auto pt = juce::Point<float> (113, 478).getPointOnCircumference (68.0f, (-135.0f + 270.0f * pv) * kDeg);
        txt (lab, pt.x, pt.y, fn);
    }
    txt ("RATIO", 113, 548, fl);
    for (auto [lab, v] : std::initializer_list<std::pair<const char*, float>> { { "0", 0.0f }, { "-5", -5.0f }, { "-10", -10.0f }, { "-15", -15.0f }, { "-20", -20.0f } })
    {
        const auto pt = juce::Point<float> (290, 483).getPointOnCircumference (68.0f, (-135.0f + 270.0f * (10.0f - v) / 30.0f) * kDeg);
        txt (lab, pt.x, pt.y, fn);
    }
    txt ("THRESHOLD", 293, 556, fl);
    draw::textAt (g, "COMPRESS", 35, 597, fh, col::ink);
    kit::hDivider (g, 193, 365, 589);
    scale (113, 690, 62, { ".1", ".15", ".2", ".4", "1", "2", "4" });
    txt ("RELEASE", 113, 760, fl);
    for (auto [lab, v] : std::initializer_list<std::pair<const char*, float>> { { "-30", -30.0f }, { "-25", -25.0f }, { "-12", -12.5f }, { "-4", -4.0f }, { "+5", 5.0f } })
    {
        const auto pt = juce::Point<float> (295, 690).getPointOnCircumference (68.0f, (-135.0f + 270.0f * (v + 30.0f) / 35.0f) * kDeg);
        txt (lab, pt.x, pt.y, fn);
    }
    txt ("THRESHOLD", 298, 765, fl);
    txt ("F. ATK", 77, 792, Fonts::inter (16.5f, 600));

    // ---- expander
    scale (113, 901, 60, { "", "5", "10", "20", "30", "35", "" });
    txt ("RANGE", 115, 960, fl);
    draw::textAt (g, "EXPAND", 35, 1002, fh, col::ink);
    kit::hDivider (g, 148, 212, 994);
    scale (113, 1075, 60, { "", ".15", ".2", ".4", "1", "2", "" });
    txt ("RELEASE", 115, 1133, fl);
    txt ("F. ATK", 77, 1162, Fonts::inter (16.5f, 600));
    {
        const juce::Rectangle<float> r (229, 915, 126, 225);
        g.setColour (juce::Colour (0xfff7f8f9)); g.fillRoundedRectangle (r, 10.0f);
        g.setColour (juce::Colour (0xffb9bfc5)); g.drawRoundedRectangle (r, 10.0f, 1.2f);
    }

    // ---- filters
    scale (113, 1283, 64, { "OUT", "16", "70", "120", "200", "350" }, -135.0f, 90.0f);
    txt ("Hz", 170, 1316, fn);
    draw::textAt (g, "FILTERS", 245, 1230, Fonts::inter (22.0f, 800), col::ink);
    scale (295, 1316, 60, { "OUT", "12", "8", "5", "4", "3.5" }, -135.0f, 90.0f);
    txt ("kHz", 295, 1377, fn);

    // ---- EQ
    box ({ 420, 42, 337, 126 }, "EQ TYPE", Fonts::inter (20.0f, 800));
    g.setColour (juce::Colour (0xffb9bfc5)); g.fillRect (450.0f, 218.5f, 162.0f, 1.2f); g.fillRect (762.0f, 218.5f, 14.0f, 1.2f);
    const juce::StringArray db { "-15", "-12", "9", "6", "3", "0", "3", "6", "9", "12", "+15" };
    for (auto [cy, dbY] : std::initializer_list<std::pair<float, float>> { { 350.0f, 420.0f }, { 585.0f, 655.0f }, { 856.0f, 938.0f }, { 1148.0f, 1243.0f } })
    {
        scale (492, cy, 70, db);
        txt ("dB", 492, dbY, fn);
    }
    const auto fb = Fonts::inter (21.0f, 800);
    txt ("HF", 580, 436, fb); txt ("HMF", 580, 670, fb); txt ("LMF", 578, 955, fb); txt ("LF", 578, 1251, fb);
    scale (690, 378, 58, { "1.5", "2.5", "5", "8", "10", "12", "16" }); txt ("kHz", 690, 463, fn);
    scale (690, 610, 58, { ".6", ".8", "1.5", "3", "4.5", "6", "7" });  txt ("kHz", 690, 672, fn);
    scale (690, 996, 58, { ".2", ".4", ".8", "1", "1.5", "2", "2.5" });  txt ("kHz", 690, 1071, fn);
    scale (690, 1170, 58, { "30", "50", "100", "200", "300", "350", "450" }); txt ("Hz", 690, 1261, fn);
    // section separators with the design's step
    auto step = [&g] (float y0, float xStep, float y1)
    {
        juce::Path p; p.startNewSubPath (408.0f, y0); p.lineTo (xStep - 18.0f, y0);
        p.quadraticTo (xStep, y0, xStep + 4.0f, (y0 + y1) * 0.5f); p.quadraticTo (xStep + 8.0f, y1, xStep + 26.0f, y1); p.lineTo (772.0f, y1);
        g.setColour (juce::Colour (0xffc9ced4)); g.strokePath (p, juce::PathStrokeType (1.2f));
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.strokePath (p, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (0.0f, 1.2f));
    };
    step (472.0f, 572.0f, 496.0f);
    step (742.0f, 590.0f, 722.0f);
    step (1056.0f, 580.0f, 1092.0f);
    box ({ 623, 762, 148, 143 }, "EQ TO", Fonts::inter (20.0f, 800));

    // ---- logo card: EXCLA / AUDIO / slash / EXCLA CHANNEL (the brand fonts, stacked)
    {
        const auto f39 = Fonts::display (39.0f);
        const float k = 210.0f / draw::textWidth (f39, "EXCLA");
        const auto fLogo = Fonts::display (39.0f * k);
        draw::textAt (g, "EXCLA", 840.0f, 83.0f, fLogo, col::ink);
        const auto fAudio = Fonts::brandSmall (12.1f * k, 0.62f);
        const float wa = draw::textWidth (fAudio, "AUDIO") - 0.62f * 12.1f * k;
        draw::textAt (g, "AUDIO", 945.0f - wa * 0.5f, 106.0f, fAudio, col::ink);
        g.setColour (col::lime); g.drawLine (937.0f, 163.0f, 961.0f, 122.0f, 4.5f);
        const float kn = 242.0f / draw::textWidth (Fonts::display (46.5f), "CHANNEL");
        const auto fName = Fonts::display (46.5f * kn);
        draw::textAt (g, "EXCLA", 820.0f, 207.0f, fName, col::ink);
        draw::textAt (g, "CHANNEL", 818.0f, 243.0f, fName, col::ink);
        const juce::String tag ("SSL-STYLE CHANNEL STRIP");
        const auto ft = Fonts::inter (13.5f, 600, 0.22f);
        draw::textAt (g, tag, 959.0f - (draw::textWidth (ft, tag) - 0.22f * 13.5f) * 0.5f, 275.0f, ft, col::ink);
    }

    // ---- output and meters
    txt ("OUTPUT", 865, 368, Fonts::inter (21.0f, 800)); txt ("METER", 1020, 368, Fonts::inter (21.0f, 800));
    kit::vDivider (g, 932, 470, 1310);
    {
        const char* labs[] = { "12", "6", "0", "6", "12", "18", "24", "30", "36", "42", "48" };
        for (int i = 0; i < 11; ++i)
        {
            const float y = 474.0f + 70.0f * (float) i;
            g.setColour (col::ink); g.fillRect (873.0f, y - 0.6f, 8.0f, 1.3f);
            draw::text (g, labs[i], { 887.0f, y - 11.0f, 30.0f, 22.0f }, fn, col::ink, juce::Justification::centredLeft);
        }
        for (const auto& [lab, y] : meterScale)
        {
            const auto s = juce::String ((int) std::abs (lab));
            draw::text (g, s, { 944.0f, y - 11.0f, 36.0f, 22.0f }, fn, col::ink);
            draw::text (g, s, { 1057.0f, y - 11.0f, 36.0f, 22.0f }, fn, col::ink);
        }
    }
    g.restoreState();
}

void ExclaChannelEditor::timerCallback()
{
    const bool showIn = proc.apvts.getRawParameterValue (ChIDs::meter)->load() < 0.5f;
    float lv[2];
    for (int c = 0; c < 2; ++c)
    {
        const float i = proc.inPeak[(size_t) c].exchange (0.0f), o = proc.outPeak[(size_t) c].exchange (0.0f);
        lv[c] = showIn ? i : o;
    }
    meterL.setLevel (lv[0]);
    meterR.setLevel (lv[1]);
    const float pk = juce::Decibels::gainToDecibels (juce::jmax (lv[0], lv[1]), -200.0f);
    if (pk > peak.peakDb + 0.05f) { peak.peakDb = pk; peak.repaint(); }
    const float gr = proc.grDb.exchange (0.0f);
    grLeds.gr = juce::jmax (gr, grLeds.gr * 0.85f);
    grLeds.repaint();
    refreshPresetName (proc.getPresetIndex());
}
