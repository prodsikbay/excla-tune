#include "PluginEditor.h"

using namespace ui;

namespace
{
    // the meter scale (design pixels): 0 dB at the top, -48 dB at the bottom
    constexpr float kMeterZero = 383.0f, kMeterSpan = 565.0f;
    // the fader scale: 0 and 100
    constexpr float kFaderZero = 1041.0f;
    const juce::Rectangle<int> kMeterBounds { 206, 350, 116, 630 }, kFaderBounds { 647, 120, 256, 1110 };
}

//==============================================================================
float ExclaNS1Editor::AttenMeter::yFor (float db) const noexcept
{
    return kMeterZero - (float) kMeterBounds.getY() + juce::jlimit (0.0f, 48.0f, -db) / 48.0f * kMeterSpan;
}

void ExclaNS1Editor::AttenMeter::setDb (float db)
{
    db = juce::jlimit (-48.0f, 0.0f, db);
    if (std::abs (db - shown) > 0.05f) { shown = db; repaint(); }
}

void ExclaNS1Editor::AttenMeter::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    juce::Path outer; outer.addRoundedRectangle (r.reduced (1.0f), 22.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffc5cad0), 0, r.getBottom(), false));
    g.fillPath (outer);
    g.setColour (juce::Colour (0xffb3b9bf)); g.strokePath (outer, juce::PathStrokeType (1.0f));
    const auto t = r.reduced (11.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a2410), 0, t.getY(), juce::Colour (0xff0a0d07), 0, t.getBottom(), false));
    g.fillRoundedRectangle (t, 14.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (t, 14.0f, 1.5f);
    // 24 segments of 2 dB, lit from 0 dB down to the attenuation
    const float x0 = t.getX() + 10.0f, w = t.getWidth() - 20.0f, removed = -shown;
    for (int i = 0; i < 24; ++i)
    {
        const float ya = yFor (-2.0f * (float) i) + 2.5f, yb = yFor (-2.0f * (float) (i + 1)) - 2.5f;
        const float f = juce::jlimit (0.0f, 1.0f, (removed - 2.0f * (float) i) / 2.0f);
        const auto seg = juce::Rectangle<float> (x0, ya, w, yb - ya);
        g.setColour (juce::Colour (0xff1f2b14)); g.fillRoundedRectangle (seg, 2.0f);
        if (f > 0.0f)
        {
            g.setColour (col::glow.withAlpha (0.35f * f)); g.fillRoundedRectangle (seg.expanded (3.0f, 2.0f), 4.0f);
            g.setGradientFill (juce::ColourGradient (col::limeHi.withAlpha (f), x0, 0, col::lime.withAlpha (f), x0 + w, 0, false));
            g.fillRoundedRectangle (seg, 2.0f);
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.fillRoundedRectangle (t.withWidth (t.getWidth() * 0.35f).translated (4.0f, 0.0f).reduced (0.0f, 4.0f), 8.0f);
}

//==============================================================================
void ExclaNS1Editor::Readout::set (float db)
{
    const float v = std::round (juce::jlimit (-60.0f, 0.0f, db) * 10.0f) / 10.0f;
    if (std::abs (v - value) > 0.01f) { value = v; repaint(); }
}

void ExclaNS1Editor::Readout::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c1e21), 0, r.getY(), juce::Colour (0xff0c0d0f), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (juce::Colours::black); g.drawRoundedRectangle (r, 12.0f, 1.0f);
    draw::text (g, value > -0.05f ? juce::String ("0.0") : juce::String (value, 1), r, Fonts::inter (36.0f, 600), col::lime);
}

//==============================================================================
ExclaNS1Editor::BigFader::BigFader() : juce::Slider (juce::Slider::LinearVertical, juce::Slider::NoTextBox)
{
    setVelocityBasedMode (false);
    setSliderSnapsToMousePosition (false);   // drags move the cap from where it is
}

float ExclaNS1Editor::BigFader::lineY()
{
    return kFaderZero - (float) kFaderBounds.getY() - (float) valueToProportionOfLength (getValue()) * kTravel;
}

bool ExclaNS1Editor::BigFader::hitTest (int x, int)
{
    return std::abs ((float) x - (float) getWidth() * 0.5f) < 102.0f;
}

void ExclaNS1Editor::BigFader::mouseDown (const juce::MouseEvent& e)
{
    setMouseDragSensitivity (e.mods.isShiftDown() ? 4000 : (int) kTravel);   // the cap follows the mouse
    juce::Slider::mouseDown (e);
}

void ExclaNS1Editor::BigFader::paint (juce::Graphics& g)
{
    const float cx = (float) getWidth() * 0.5f;
    // the slot
    const auto slot = juce::Rectangle<float> (cx - 13.0f, 75.0f, 26.0f, 977.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d31), slot.getX(), 0, juce::Colour (0xff0e0f11), slot.getRight(), 0, false));
    g.fillRoundedRectangle (slot, 13.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (slot.reduced (0.5f), 13.0f, 1.5f);
    // the cap: its lime line marks the value
    const float y = lineY();
    const auto cap = juce::Rectangle<float> (cx - 100.0f, y - 105.0f, 200.0f, 265.0f);
    juce::Path p; p.addRoundedRectangle (cap, 12.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.35f), 22, { 0, 10 }).drawForPath (g, p);
    juce::ColourGradient body (juce::Colour (0xffcfd4d9), cap.getX(), 0, juce::Colour (0xffc6cbd1), cap.getRight(), 0, false);
    body.addColour (0.12, juce::Colours::white);
    body.addColour (0.6, juce::Colour (0xfff3f4f6));
    body.addColour (0.9, juce::Colour (0xffe1e4e8));
    g.setGradientFill (body); g.fillPath (p);
    // ribs
    for (int i = 0; i < 9; ++i)
    {
        const float ry = cap.getY() + 20.0f + (float) i * 28.5f;
        if (std::abs (ry - y) < 12.0f) continue;
        g.setColour (juce::Colours::black.withAlpha (0.11f)); g.fillRect (cap.getX() + 5.0f, ry, cap.getWidth() - 10.0f, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (cap.getX() + 5.0f, ry + 2.0f, cap.getWidth() - 10.0f, 1.5f);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.0f), 0, cap.getBottom() - 40.0f, juce::Colours::black.withAlpha (0.12f), 0, cap.getBottom(), false));
    g.fillRoundedRectangle (cap.withTop (cap.getBottom() - 40.0f), 12.0f);
    g.setColour (juce::Colour (0xffa9afb6)); g.strokePath (p, juce::PathStrokeType (1.2f));
    g.setColour (juce::Colours::white); g.drawLine (cap.getX() + 10.0f, cap.getY() + 3.0f, cap.getRight() - 10.0f, cap.getY() + 3.0f, 2.0f);
    g.setColour (col::glow.withAlpha (0.45f)); g.fillRoundedRectangle (cap.getX() + 2.0f, y - 7.0f, cap.getWidth() - 4.0f, 14.0f, 7.0f);
    g.setColour (col::lime); g.fillRect (cap.getX() + 2.0f, y - 2.5f, cap.getWidth() - 4.0f, 5.0f);
    g.setColour (col::limeHi); g.fillRect (cap.getX() + 4.0f, y - 1.0f, cap.getWidth() - 8.0f, 1.5f);
}

//==============================================================================
ExclaNS1Editor::ExclaNS1Editor (ExclaNS1Processor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      amountPill (*p.apvts.getParameter (NsIDs::amount), 36.0f, kit::ParamPill::Style::Dark, 12.0f)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    for (auto* c : std::initializer_list<juce::Component*> { &meter, &readout, &fader, &amountPill })
        canvas.addAndMakeVisible (c);

    attachments.push_back (std::make_unique<SA> (proc.apvts, NsIDs::amount, fader));
    fader.setDoubleClickReturnValue (true, 0.0);
    amountPill.textFor = [] (float v) { return juce::String (v, 1); };
    amountPill.textColour = col::lime;
    amountPill.fontWeight = 600;

    fader.setTooltip ("Suppression: raise it to pull the noise down (0 leaves the sound untouched). Shift-drag for fine moves, double-click resets.");
    meter.setTooltip ("Attenuation: how much energy is being removed right now");
    readout.setTooltip ("Attenuation in dB");

    attachHeader (proc.apvts, NsIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 24.0f;
    guide.title = "EXCLA NS1";
    guide.subtitle = "NOISE SUPPRESSOR";
    guide.cardW = 980.0f; guide.cardH = 760.0f; guide.headW = 170.0f;
    guide.lines = {
        "FADER  Raise it to pull the noise down. At 0 the sound passes untouched; 30-50 cleans most vocals; higher removes more, at some cost to quiet details.",
        "METER  The energy being removed right now, in dB. In the pauses it shows how far the noise comes down.",
        "LEARNING  NS1 keeps learning the steady noise (hiss, hum, room tone, fans) and lowers it wherever the voice is not, frequency by frequency.",
        "START  It needs a moment of noise, or the first pause, to learn the noise; until then nothing is cut.",
        "TIPS  Put it first in the chain, before compression. Latency: about 21 ms, compensated by your DAW.",
    };

    layout();
    finishSetup (proc.uiScale, 0.35f, 1.0f);
}

ExclaNS1Editor::~ExclaNS1Editor() { stopTimer(); }

void ExclaNS1Editor::layout()
{
    presetBar.setBounds (544, 42, 318, 58);
    power.setBounds (873, 30, 84, 84);
    gear.setBounds (962, 33, 78, 78);
    meter.setBounds (kMeterBounds);
    readout.setBounds (177, 1008, 176, 62);
    fader.setBounds (kFaderBounds);
    amountPill.setBounds (687, 1250, 176, 62);
}

void ExclaNS1Editor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    // lime along the bottom corners, under the main card
    g.setColour (col::glow.withAlpha (0.3f));
    g.fillRoundedRectangle (10.0f, 1352.0f, 266.0f, 74.0f, 30.0f); g.fillRoundedRectangle (760.0f, 1352.0f, 298.0f, 74.0f, 30.0f);
    g.setColour (col::lime);
    g.fillRoundedRectangle (14.0f, 1356.0f, 258.0f, 66.0f, 28.0f); g.fillRoundedRectangle (764.0f, 1356.0f, 290.0f, 66.0f, 28.0f);
    kit::card (g, { 12.0f, 10.0f, 1044.0f, 120.0f }, 46.0f);
    kit::lockup (g, 60.0f, 73.0f, 132.0f, "EXCLA NS1");
    kit::card (g, { 12.0f, 140.0f, 1044.0f, 1260.0f }, 40.0f);
    kit::card (g, { 22.0f, 288.0f, 492.0f, 826.0f }, 34.0f);

    // the meter scales
    const auto sf = Fonts::inter (32.0f, 500);
    g.setColour (col::ink);
    g.fillRect (177.0f, kMeterZero - 1.0f, 2.0f, kMeterSpan + 2.0f);
    g.fillRect (349.0f, kMeterZero - 1.0f, 2.0f, kMeterSpan + 2.0f);
    for (int db = 0; db <= 48; db += 3)
    {
        const float y = kMeterZero + (float) db / 48.0f * kMeterSpan;
        const bool major = db % 6 == 0;
        const float len = major ? 31.0f : 14.0f;
        g.setColour (col::ink);
        g.fillRect (179.0f - len, y - 1.0f, len, 2.0f);
        g.fillRect (349.0f, y - 1.0f, len, 2.0f);
        if (major)
        {
            const juce::String t = db == 0 ? juce::String ("0") : "-" + juce::String (db);
            draw::textAt (g, t, 131.0f - draw::textWidth (sf, t), y + 11.5f, sf, col::ink);
            draw::textAt (g, t, 397.0f, y + 11.5f, sf, col::ink);
        }
    }

    // the fader's rail and scales
    {
        const auto rail = juce::Rectangle<float> (734.0f, 165.0f, 82.0f, 1025.0f);
        juce::Path rp; rp.addRoundedRectangle (rail, 41.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.16f), 16, { 0, 5 }).drawForPath (g, rp);
        juce::ColourGradient cg (juce::Colour (0xffdfe2e6), rail.getX(), 0, juce::Colour (0xffd3d7dc), rail.getRight(), 0, false);
        cg.addColour (0.3, juce::Colours::white);
        cg.addColour (0.7, juce::Colour (0xfff1f2f4));
        g.setGradientFill (cg); g.fillPath (rp);
        g.setColour (juce::Colour (0xffc2c7cd)); g.strokePath (rp, juce::PathStrokeType (1.2f));
    }
    const auto ff = Fonts::inter (34.0f, 500);
    for (int v = 0; v <= 100; v += 10)
    {
        const float y = kFaderZero - (float) v * BigFader::kTravel / 100.0f;
        g.setColour (col::ink);
        g.fillRect (648.0f, y - 1.0f, 64.0f, 2.0f);
        g.fillRect (840.0f, y - 1.0f, 65.0f, 2.0f);
        const juce::String t (v);
        draw::textAt (g, t, 633.0f - draw::textWidth (ff, t), y + 12.0f, ff, col::ink);
        draw::textAt (g, t, 920.0f, y + 12.0f, ff, col::ink);
    }

    // NS1 / NOISE SUPPRESSOR
    {
        const auto big = Fonts::display (118.0f);
        draw::textAt (g, "NS", 108.0f, 1262.0f, big, col::ink);
        const float x1 = 108.0f + draw::textWidth (big, "NS") + 8.0f, top = 1186.0f, bh = 78.0f, bw = 100.0f, sk = 17.0f;
        juce::Path box;
        box.addQuadrilateral (x1 + sk, top, x1 + bw + sk, top, x1 + bw, top + bh, x1, top + bh);
        g.setColour (col::ink); g.fillPath (box.createPathWithRoundedCorners (11.0f));
        kit::centred (g, "1", x1 + (bw + sk) * 0.5f, top + bh - 9.0f, Fonts::display (92.0f), juce::Colour (0xfff2f3f5));
        const juce::String sub ("NOISE SUPPRESSOR");
        const float px = 25.0f, want = 370.0f;
        // letter-space it to the width of the logo
        const float w0 = draw::textWidth (Fonts::inter (px, 600), sub), w1 = draw::textWidth (Fonts::inter (px, 600, 0.3f), sub);
        const float track = w1 > w0 ? juce::jmax (0.0f, 0.3f * (want - w0) / (w1 - w0)) : 0.0f;
        draw::textAt (g, sub, 92.0f, 1308.0f, Fonts::inter (px, 600, track), col::ink);
    }
}

void ExclaNS1Editor::timerCallback()
{
    const float att = proc.attenuationDb();
    meter.setDb (att);
    if (++readoutTick >= 4) { readoutTick = 0; readout.set (att); }
    proc.outPeak.exchange (0.0f);
    refreshPresetName (proc.getPresetIndex());
}
