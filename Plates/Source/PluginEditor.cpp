#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    const float faderMarks[] = { 601.0f, 644.0f, 687.0f, 729.0f, 772.0f, 815.0f, 858.0f, 901.0f };
    const char* faderLabels[] = { "18", "6", "0", "6", "18", "24", "48", "Inf" };

    kit::KnobLook knobLook (float half)
    {
        kit::KnobLook l;
        l.brushed = false;
        l.discScale = 40.0f / half;
        l.ringScale = 49.0f / half;
        l.pointerFrom = 0.4f;
        l.pointerTo = 0.9f;
        l.pointerWidth = 4.5f;
        l.arcWidth = 6.0f;
        l.track = juce::Colour (0xffdfe2e5);
        return l;
    }

    juce::Font label (float px = 22.0f, int w = 800) { return Fonts::inter (px, w); }

    void ticks (juce::Graphics& g, juce::Point<float> c, float r0, float r1, int n, float a0 = 1.25f * kPi, float a1 = 2.75f * kPi)
    {
        g.setColour (juce::Colour (0xff6d737a));
        for (int i = 0; i < n; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / (float) (n - 1);
            g.drawLine ({ c.getPointOnCircumference (r0, a), c.getPointOnCircumference (r1, a) }, 1.6f);
        }
    }

    void faderScale (juce::Graphics& g, float tickX, float labelX)
    {
        const auto f = Fonts::inter (19.0f, 700);
        for (int i = 0; i < 8; ++i)
        {
            g.setColour (col::ink); g.fillRect (tickX, faderMarks[i] - 1.0f, 10.0f, 2.0f);
            draw::text (g, faderLabels[i], { labelX, faderMarks[i] - 12.0f, 50.0f, 24.0f }, f, col::ink, juce::Justification::centredLeft);
        }
    }

    void screwHead (juce::Graphics& g, float x, float y, float r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f6), x - r, y - r, juce::Colour (0xff80868d), x + r, y + r, false));
        g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
        g.setColour (juce::Colour (0xff50565c)); g.drawEllipse (x - r, y - r, 2 * r, 2 * r, 1.0f);
        g.fillEllipse (x - r * 0.35f, y - r * 0.35f, r * 0.7f, r * 0.7f);
    }
}

//==============================================================================
void ExclaPlatesEditor::PlateView::paintStatic (juce::Graphics& g)
{
    // housing
    const auto housing = juce::Rectangle<float> (228.0f, 98.0f, 1082.0f, 364.0f);
    juce::Path hp; hp.addRoundedRectangle (housing, 38.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.18f), 14, { 0, 5 }).drawForPath (g, hp);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, housing.getY(), juce::Colour (0xffd4d8dc), 0, housing.getBottom(), false));
    g.fillPath (hp);
    g.setColour (juce::Colour (0xffc3c8cd)); g.strokePath (hp, juce::PathStrokeType (1.2f));
    // mounting tabs and their bolts
    for (float x : { 246.0f, 1246.0f })
    {
        const auto tab = juce::Rectangle<float> (x, 112.0f, 46.0f, 336.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff5f6f7), tab.getX(), 0, juce::Colour (0xffc2c7cc), tab.getRight(), 0, false));
        g.fillRoundedRectangle (tab, 8.0f);
        g.setColour (juce::Colour (0xffaab0b6)); g.drawRoundedRectangle (tab, 8.0f, 1.0f);
        screwHead (g, tab.getCentreX(), 130.0f, 5.0f); screwHead (g, tab.getCentreX(), 432.0f, 5.0f);
        const float bx = x < 500.0f ? 262.0f : 1278.0f;
        g.setColour (juce::Colour (0xffe6e9ec)); g.fillEllipse (bx - 18.0f, 257.0f, 36.0f, 36.0f);
        screwHead (g, bx, 275.0f, 9.0f);
    }
    // the dark box the plate hangs in
    const auto box = juce::Rectangle<float> (298.0f, 110.0f, 942.0f, 346.0f);
    g.setColour (juce::Colour (0xff1d1f22)); g.fillRoundedRectangle (box, 6.0f);
    // warm side walls
    for (auto wall : { juce::Rectangle<float> (304.0f, 118.0f, 34.0f, 330.0f), juce::Rectangle<float> (1200.0f, 118.0f, 34.0f, 330.0f) })
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6d5641), wall.getX(), 0, juce::Colour (0xff3b2e23), wall.getRight(), 0, false));
        g.fillRect (wall);
    }
    // the plate: brushed steel lit from above
    const auto plateR = juce::Rectangle<float> (346.0f, 148.0f, 846.0f, 284.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4c50), 0, plateR.getY(), juce::Colour (0xff232427), 0, plateR.getBottom(), false));
    g.fillRect (plateR);
    for (int i = 0; i < 140; ++i)
    {
        const float y = plateR.getY() + (float) i * 2.03f;
        g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (0.025f));
        g.fillRect (plateR.getX(), y, plateR.getWidth(), 1.0f);
    }
    for (float lx : { 590.0f, 930.0f })
    {
        juce::ColourGradient pool (juce::Colour (0xfffff4df).withAlpha (0.42f), lx, 150.0f, juce::Colour (0xfffff4df).withAlpha (0.0f), lx, 420.0f, true);
        g.setGradientFill (pool); g.fillRect (plateR);
    }
    // the frame: rails, struts and clamps in bright steel
    auto steel = [&g] (juce::Rectangle<float> r)
    {
        const bool vertical = r.getHeight() > r.getWidth();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f4f5), vertical ? r.getX() : 0, vertical ? 0 : r.getY(),
                                                 juce::Colour (0xff8d949b), vertical ? r.getRight() : 0, vertical ? 0 : r.getBottom(), false));
        g.fillRect (r);
        g.setColour (juce::Colour (0xff5f666d)); g.drawRect (r, 0.8f);
    };
    steel ({ 330.0f, 134.0f, 880.0f, 12.0f }); steel ({ 330.0f, 428.0f, 880.0f, 12.0f });
    steel ({ 336.0f, 134.0f, 12.0f, 306.0f }); steel ({ 1190.0f, 134.0f, 12.0f, 306.0f });
    for (float x : { 448.0f, 664.0f, 722.0f, 1068.0f }) steel ({ x, 140.0f, 14.0f, 292.0f });
    auto clamp = [&g] (juce::Rectangle<float> r, bool knob)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5b6066), r.getX(), r.getY(), juce::Colour (0xff1d1f22), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (0xffb9bec4)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        for (auto p : { r.getTopLeft().translated (5, 5), r.getTopRight().translated (-5, 5), r.getBottomLeft().translated (5, -5), r.getBottomRight().translated (-5, -5) })
            screwHead (g, p.x, p.y, 2.2f);
        if (knob) { const auto c = r.getCentre(); screwHead (g, c.x, c.y, 10.0f); }
    };
    clamp ({ 418.0f, 254.0f, 36.0f, 36.0f }, false);
    clamp ({ 666.0f, 230.0f, 66.0f, 52.0f }, true);
    clamp ({ 1044.0f, 254.0f, 36.0f, 36.0f }, false);
    // lamps
    for (float lx : { 590.0f, 930.0f })
    {
        for (int k = 4; k >= 1; --k) { g.setColour (juce::Colour (0xfffff2d6).withAlpha (0.12f)); g.fillEllipse (lx - 30.0f - 6.0f * (float) k, 112.0f - 2.0f * (float) k, 60.0f + 12.0f * (float) k, 12.0f + 4.0f * (float) k); }
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, lx, 114.0f, juce::Colour (0xffe8d7b0), lx, 124.0f, false));
        g.fillEllipse (lx - 30.0f, 113.0f, 60.0f, 11.0f);
    }
}

void ExclaPlatesEditor::PlateView::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::translation ((float) -getX(), (float) -getY()));
    const float scale = juce::jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto area = getBounds().toFloat();
    if (! cache.isValid() || std::abs (scale - cacheScale) > 0.01f)
    {
        cacheScale = scale;
        cache = juce::Image (juce::Image::ARGB, juce::roundToInt (area.getWidth() * scale), juce::roundToInt (area.getHeight() * scale), true);
        juce::Graphics cg (cache);
        cg.addTransform (juce::AffineTransform::translation (-area.getX(), -area.getY()).scaled (scale));
        paintStatic (cg);
    }
    g.drawImageTransformed (cache, juce::AffineTransform::scale (1.0f / cacheScale).translated (area.getX(), area.getY()));
    // the plate rings with the reverb
    const auto plateR = juce::Rectangle<float> (346.0f, 148.0f, 846.0f, 284.0f);
    if (level > 0.005f)
    {
        g.saveState();
        g.reduceClipRegion (plateR.toNearestInt());
        juce::ColourGradient ring (col::glow.withAlpha (0.20f * level), 699.0f, 256.0f, col::glow.withAlpha (0.0f), 699.0f + 420.0f, 256.0f, true);
        ring.addColour (0.35, juce::Colours::white.withAlpha (0.10f * level));
        g.setGradientFill (ring); g.fillRect (plateR);
        g.restoreState();
    }
    const auto f = Fonts::inter (15.0f, 800, 0.2f);
    draw::text (g, juce::String ("PLATE ") + juce::String::charToString ((juce::juce_wchar) ('A' + plate)), { 352.0f, 404.0f, 120.0f, 20.0f }, f,
                juce::Colours::white.withAlpha (0.55f), juce::Justification::centredLeft);
}

//==============================================================================
ExclaPlatesEditor::PlateWheel::PlateWheel (juce::RangedAudioParameter& p)
    : att (p, [this] (float v) { current = juce::roundToInt (v); repaint(); })
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Point<float> ExclaPlatesEditor::PlateWheel::letterAt (int k) const
{
    const juce::Point<float> pts[] = { { 22.0f, 260.0f }, { 90.0f, 273.0f }, { 161.0f, 273.0f }, { 226.0f, 258.0f } };
    return pts[juce::jlimit (0, 3, k)];
}

void ExclaPlatesEditor::PlateWheel::paint (juce::Graphics& g)
{
    const juce::Point<float> c (121.0f, 117.0f);
    const float R = 110.0f;
    const float spokeAngles[] = { 215.0f, 191.0f, 169.0f, 143.0f };
    const float a = spokeAngles[juce::jlimit (0, 3, current)] * kPi / 180.0f;
    // the ring
    juce::Path ring; ring.addEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    juce::DropShadow (juce::Colours::black.withAlpha (0.28f), 22, { 0, 10 }).drawForPath (g, ring);
    juce::ColourGradient rg (juce::Colours::white, c.x - R * 0.4f, c.y - R, juce::Colour (0xffc3c8cd), c.x + R * 0.5f, c.y + R, false);
    g.setGradientFill (rg); g.fillPath (ring);
    juce::Path arc; arc.addCentredArc (c.x, c.y, R - 7.0f, R - 7.0f, 0.0f, -0.95f, 0.95f, true);
    g.setColour (col::glow.withAlpha (0.35f)); g.strokePath (arc, juce::PathStrokeType (12.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::lime); g.strokePath (arc, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // the wheel: a light disc with three windows; one spoke points at the chosen plate
    const float rw = R - 18.0f;
    juce::Path disc; disc.addEllipse (c.x - rw, c.y - rw, 2 * rw, 2 * rw);
    g.setColour (juce::Colours::black.withAlpha (0.12f)); g.strokePath (disc, juce::PathStrokeType (3.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffafbfb), c.x, c.y - rw, juce::Colour (0xffd9dde1), c.x, c.y + rw, false));
    g.fillPath (disc);
    for (int k = 0; k < 3; ++k)
    {
        const float mid = a + kPi / 3.0f + (float) k * 2.0f * kPi / 3.0f;
        juce::Path w; w.addPieSegment (c.x - rw * 0.86f, c.y - rw * 0.86f, rw * 1.72f, rw * 1.72f, mid - 0.68f, mid + 0.68f, 0.36f);
        w = w.createPathWithRoundedCorners (9.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd3d7db), c.x, c.y - rw, juce::Colour (0xfff1f3f4), c.x, c.y + rw, false));
        g.fillPath (w);
        g.setColour (juce::Colours::black.withAlpha (0.10f)); g.strokePath (w, juce::PathStrokeType (3.0f));
        g.setColour (juce::Colour (0xffb4bac0)); g.strokePath (w, juce::PathStrokeType (1.0f));
    }
    // hub
    for (float r : { 22.0f, 13.0f })
    {
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - r, c.y - r, juce::Colour (0xffa5abb1), c.x + r, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour (juce::Colour (0xff8e959c)); g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.0f);
    }
    // the scale under the wheel
    juce::Path scale; scale.addCentredArc (c.x, c.y, R + 10.0f, R + 10.0f, 0.0f, 0.78f * kPi, 1.22f * kPi, true);
    g.setColour (col::ink); g.strokePath (scale, juce::PathStrokeType (1.6f));
    for (float d : spokeAngles)
    {
        const float t = d * kPi / 180.0f;
        g.drawLine ({ c.getPointOnCircumference (R + 10.0f, t), c.getPointOnCircumference (R + 22.0f, t) }, 1.6f);
    }
    for (int k = 0; k < 4; ++k)
    {
        const auto p = letterAt (k);
        const auto r = juce::Rectangle<float> (32.0f, 32.0f).withCentre (p);
        if (k == current)
        {
            juce::Path pill; pill.addRoundedRectangle (r, 6.0f);
            juce::DropShadow (col::lime.withAlpha (0.5f), 8, { 0, 1 }).drawForPath (g, pill);
            g.setColour (col::lime); g.fillPath (pill);
        }
        draw::text (g, juce::String::charToString ((juce::juce_wchar) ('A' + k)), r, Fonts::inter (23.0f, 700), col::ink);
    }
}

void ExclaPlatesEditor::PlateWheel::mouseUp (const juce::MouseEvent& e)
{
    for (int k = 0; k < 4; ++k)
        if (e.position.getDistanceFrom (letterAt (k)) < 24.0f) { att.setValueAsCompleteGesture ((float) k); return; }
    if (e.position.getDistanceFrom ({ 121.0f, 117.0f }) < 110.0f)
        att.setValueAsCompleteGesture ((float) ((current + (e.mods.isShiftDown() ? 3 : 1)) % 4));
}

void ExclaPlatesEditor::PlateWheel::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    att.setValueAsCompleteGesture ((float) juce::jlimit (0, 3, current + (w.deltaY > 0 ? 1 : -1)));
}

//==============================================================================
ExclaPlatesEditor::DamperGauge::DamperGauge (juce::RangedAudioParameter& p)
    : att (p, [this] (float v) { value = v; repaint(); })
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void ExclaPlatesEditor::DamperGauge::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    juce::Path bezel; bezel.addRoundedRectangle (r, 18.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.2f), 10, { 0, 4 }).drawForPath (g, bezel);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7f8f9), r.getX(), 0, juce::Colour (0xffb9bec3), r.getRight(), 0, false));
    g.fillPath (bezel);
    g.setColour (juce::Colour (0xff9aa0a6)); g.strokePath (bezel, juce::PathStrokeType (1.0f));
    const auto glass = juce::Rectangle<float> (13.0f, 10.0f, 80.0f, 222.0f);
    g.setColour (juce::Colour (0xff6f757b)); g.fillRoundedRectangle (glass.expanded (2.0f), 11.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9ecee), glass.getX(), 0, juce::Colour (0xffcdd2d6), glass.getRight(), 0, false));
    g.fillRoundedRectangle (glass, 10.0f);
    const auto f = Fonts::inter (17.0f, 700);
    for (int v = 0; v <= 10; v += 2)
    {
        const float y = yFor ((float) v);
        draw::text (g, juce::String (v), { 34.0f, y - 11.0f, 40.0f, 22.0f }, f, col::ink);
        g.setColour (col::ink); g.fillRect (72.0f, y - 0.75f, 12.0f, 1.5f);
    }
    // the indicator
    const float y = yFor (value);
    g.setColour (col::glow.withAlpha (0.35f)); g.fillRect (glass.getX(), y - 5.0f, glass.getWidth(), 10.0f);
    g.setColour (col::lime); g.fillRect (glass.getX(), y - 2.0f, glass.getWidth(), 4.0f);
    g.setColour (col::ink);
    g.fillRoundedRectangle (glass.getX() - 2.0f, y - 6.0f, 4.0f, 12.0f, 2.0f);
    g.fillRoundedRectangle (glass.getRight() - 2.0f, y - 6.0f, 4.0f, 12.0f, 2.0f);
    // glass sheen
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.55f), glass.getX(), 0, juce::Colours::white.withAlpha (0.0f), glass.getX() + 26.0f, 0, false));
    g.fillRoundedRectangle (glass.withWidth (30.0f), 10.0f);
}

void ExclaPlatesEditor::DamperGauge::mouseDown (const juce::MouseEvent&) { start = value; att.beginGesture(); }
void ExclaPlatesEditor::DamperGauge::mouseDrag (const juce::MouseEvent& e)
{
    const float span = e.mods.isShiftDown() ? 850.0f : 170.0f;
    att.setValueAsPartOfGesture (juce::jlimit (0.0f, 10.0f, std::round ((start - (float) e.getDistanceFromDragStartY() / span * 10.0f) * 10.0f) / 10.0f));
}
void ExclaPlatesEditor::DamperGauge::mouseUp (const juce::MouseEvent&) { att.endGesture(); }
void ExclaPlatesEditor::DamperGauge::mouseDoubleClick (const juce::MouseEvent&) { att.setValueAsCompleteGesture (4.0f); }
void ExclaPlatesEditor::DamperGauge::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    att.setValueAsCompleteGesture (juce::jlimit (0.0f, 10.0f, value + (w.deltaY > 0 ? 0.1f : -0.1f)));
}

void ExclaPlatesEditor::StepButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (3.0f);
    juce::Path p; p.addEllipse (r);
    if (plus) juce::DropShadow (col::lime.withAlpha (0.5f), 10, { 0, 2 }).drawForPath (g, p);
    else juce::DropShadow (juce::Colours::black.withAlpha (0.2f), 8, { 0, 3 }).drawForPath (g, p);
    draw::chrome (g, r, r.getWidth() * 0.5f, plus, down);
    const auto c = r.getCentre();
    g.setColour (col::ink);
    g.fillRoundedRectangle (c.x - 10.0f, c.y - 1.6f, 20.0f, 3.2f, 1.6f);
    if (plus) g.fillRoundedRectangle (c.x - 1.6f, c.y - 10.0f, 3.2f, 20.0f, 1.6f);
}

void ExclaPlatesEditor::PeakText::paint (juce::Graphics& g)
{
    const auto t = peakDb < -120.0f ? juce::String ("-Inf") : juce::String (peakDb, 1);
    draw::text (g, t, getLocalBounds().toFloat(), Fonts::inter (18.0f, 700), peakDb > -0.05f ? juce::Colour (0xffd8141a) : col::ink);
}

//==============================================================================
ExclaPlatesEditor::ExclaPlatesEditor (ExclaPlatesProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      wheel (P (PlIDs::plate)), damper (P (PlIDs::damper)),
      trebleKnob (knobLook (56.0f)), bassKnob (knobLook (43.0f)), predelayKnob (knobLook (56.0f)), driveKnob (knobLook (56.0f)),
      mixKnob (knobLook (56.0f)), analogKnob (knobLook (56.0f)),
      eqChip (P (PlIDs::eqOn), "EQ", 20.0f, 14.0f), linkChip (P (PlIDs::link), "", 14.0f, 15.0f), collapseChip (P (PlIDs::collapse), "COLLAPSE", 15.0f, 15.0f)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    for (auto* c : std::initializer_list<juce::Component*> { &plateView, &inL, &inR, &outMeterL, &outMeterR, &inPkL, &inPkR, &outPkL, &outPkR,
                                                             &inFader, &outLFader, &outRFader, &wheel, &damper, &plusBtn, &minusBtn, &trebleKnob, &bassKnob,
                                                             &predelayKnob, &driveKnob, &mixKnob, &analogKnob, &eqChip, &linkChip, &collapseChip })
        canvas.addAndMakeVisible (c);

    trebleKnob.look.fromCentre = true;
    bassKnob.look.a0 = 2.0f * kPi - 1.13f; bassKnob.look.a1 = 2.0f * kPi + 0.70f;
    bassKnob.setRotaryParameters (bassKnob.look.a0, bassKnob.look.a1, true);
    auto attach = [this] (const char* id, juce::Slider& s, double reset)
    {
        attachments.push_back (std::make_unique<SA> (proc.apvts, id, s));
        s.setDoubleClickReturnValue (true, reset);
        s.setPopupDisplayEnabled (true, true, &canvas);
    };
    attach (PlIDs::treble, trebleKnob, 0.0); attach (PlIDs::bassCut, bassKnob, 0.0); attach (PlIDs::predelay, predelayKnob, 0.0);
    attach (PlIDs::drive, driveKnob, 0.0); attach (PlIDs::mix, mixKnob, 100.0); attach (PlIDs::analog, analogKnob, 0.0);
    attach (PlIDs::input, inFader, 0.0); attach (PlIDs::outL, outLFader, 0.0); attach (PlIDs::outR, outRFader, 0.0);
    for (auto* f : { &inFader, &outLFader, &outRFader })
    {
        f->slotWidth = 10.0f; f->capW = 46.0f; f->capH = 30.0f; f->topPad = 16.0f; f->bottomPad = 16.0f;
    }
    for (auto* m : { &inL, &inR, &outMeterL, &outMeterR })
    {
        m->corner = 6.0f;
        m->tube = juce::Colour (0xff2f3326);
        m->yFor = [m] (float dbfs) { return juce::jlimit (0.0f, (float) m->getHeight(), -dbfs / 60.0f * (float) m->getHeight()); };
    }
    // OUTPUT link: the faders move together
    lastL = outLFader.getValue(); lastR = outRFader.getValue();
    auto follow = [this] (juce::Slider& moved, juce::Slider& other, double& lastMoved, double& lastOther)
    {
        const double v = moved.getValue(), d = v - lastMoved;
        lastMoved = v;
        if (linking || proc.apvts.getRawParameterValue (PlIDs::link)->load() < 0.5f || std::abs (d) < 1.0e-9) return;
        linking = true;
        other.setValue (juce::jlimit (other.getMinimum(), other.getMaximum(), other.getValue() + d), juce::sendNotificationSync);
        lastOther = other.getValue();
        linking = false;
    };
    outLFader.onValueChange = [this, follow] { follow (outLFader, outRFader, lastL, lastR); };
    outRFader.onValueChange = [this, follow] { follow (outRFader, outLFader, lastR, lastL); };
    plusBtn.onClick = [this] { damper.step (1); };
    minusBtn.onClick = [this] { damper.step (-1); };
    linkChip.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        g.setColour (col::ink);
        g.drawRoundedRectangle (c.x - 15.0f, c.y - 6.0f, 17.0f, 12.0f, 6.0f, 2.6f);
        g.drawRoundedRectangle (c.x - 2.0f, c.y - 6.0f, 17.0f, 12.0f, 6.0f, 2.6f);
    };

    wheel.setTooltip ("Plate: A (big, bright, long), B (warmer), C (smaller and shorter), D (airy and bright). Click a letter or the wheel.");
    damper.setTooltip ("Damper: how long the plate rings, 0 (short) to 10 (long). Drag, scroll or use + / -.");
    plusBtn.setTooltip ("Longer decay"); minusBtn.setTooltip ("Shorter decay");
    trebleKnob.setTooltip ("Treble: a high shelf on the plate's return, -20 to +20 dB");
    bassKnob.setTooltip ("Bass cut: a high-pass on the plate's input (0 = off, 3 = thinnest)");
    eqChip.setTooltip ("EQ in / out (treble and bass cut)");
    predelayKnob.setTooltip ("Predelay: 0 to 500 ms before the plate starts");
    driveKnob.setTooltip ("Drive: the plate's driver amplifier pushed into saturation");
    mixKnob.setTooltip ("Dry / wet. 100 % wet suits an aux return; lower it to use the plate on a track.");
    analogKnob.setTooltip ("Analog: the plates' hum and hiss (off at the far left)");
    inFader.setTooltip ("Input level"); outLFader.setTooltip ("Output left"); outRFader.setTooltip ("Output right");
    linkChip.setTooltip ("Link the output faders"); collapseChip.setTooltip ("Collapse: the plate's return in mono");
    for (auto* pk : { &inPkL, &inPkR, &outPkL, &outPkR }) pk->setTooltip ("Peak level (click to reset)");

    attachHeader (proc.apvts, PlIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 22.0f;
    guide.title = "EXCLA PLATES";
    guide.subtitle = "PLATE REVERB";
    guide.cardW = 1240.0f; guide.cardH = 860.0f; guide.headW = 190.0f;
    guide.lines = {
        "PLATE  Four plates: A (big, bright, long), B (warmer, darker), C (smaller, mid-forward, short), D (airy, brightest).",
        "DAMPER  How long the plate rings, 0 (short) to 10 (long); the same number is shorter on C than on A.",
        "PREDELAY  Up to 500 ms before the plate starts: keeps a vocal clear of its reverb.",
        "BASS CUT  A high-pass on the plate's input (0 off, 3 thinnest). TREBLE shapes the return. EQ switches both.",
        "DRIVE  The driver amplifier pushed into saturation. ANALOG adds the plates' hum and hiss.",
        "DRY/WET  100 % wet (the default) suits an aux return; lower it to use the plate as an insert.",
        "OUTPUT  Left and right faders (linked by the chain button). COLLAPSE folds the return to mono.",
        "TIPS  Shift-drag for fine moves. Double-click a control to reset it. Click a peak readout to reset it.",
    };

    layout();
    finishSetup (proc.uiScale, 0.35f, 1.0f);
}

ExclaPlatesEditor::~ExclaPlatesEditor() { stopTimer(); }

void ExclaPlatesEditor::layout()
{
    presetBar.setBounds (955, 14, 350, 52);
    power.setBounds (1336, 10, 64, 62);
    gear.setBounds (1420, 10, 64, 62);
    plateView.setBounds (226, 96, 1086, 370);
    inL.setBounds (114, 182, 24, 214); inR.setBounds (150, 182, 24, 214);
    outMeterL.setBounds (1368, 182, 24, 212); outMeterR.setBounds (1404, 182, 24, 212);
    inPkL.setBounds (96, 408, 48, 24); inPkR.setBounds (140, 408, 48, 24);
    outPkL.setBounds (1352, 405, 48, 24); outPkR.setBounds (1396, 405, 48, 24);
    inFader.setBounds (70, 585, 50, 332);
    outLFader.setBounds (1207, 585, 50, 332); outRFader.setBounds (1355, 585, 50, 332);
    wheel.setBounds (232, 655, 250, 295);
    damper.setBounds (528, 547, 106, 242);
    plusBtn.setBounds (552, 806, 58, 58); minusBtn.setBounds (552, 876, 58, 58);
    auto knobAt = [] (juce::Component& k, float cx, float cy, float half)
    { k.setBounds (juce::Rectangle<float> (cx - half, cy - half, 2 * half, 2 * half).toNearestInt()); };
    knobAt (trebleKnob, 738, 636, 56); knobAt (bassKnob, 740, 810, 43);
    knobAt (predelayKnob, 910, 636, 56); knobAt (driveKnob, 910, 815, 56);
    knobAt (mixKnob, 1082, 636, 56); knobAt (analogKnob, 1082, 815, 56);
    eqChip.setBounds (677, 900, 128, 44);
    linkChip.setBounds (1270, 501, 68, 34);
    collapseChip.setBounds (1393, 497, 109, 34);
}

void ExclaPlatesEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    // lime accents around the frame
    for (float x : { -6.0f, 1522.0f })
    {
        juce::Path c; c.addRoundedRectangle (x, 160.0f, 20.0f, 250.0f, 10.0f);
        g.setColour (col::glow.withAlpha (0.25f)); g.fillPath (c);
        g.setColour (col::lime); g.fillRoundedRectangle (x + 5.0f, 170.0f, 10.0f, 230.0f, 5.0f);
    }
    {
        const auto strip = juce::Rectangle<float> (24.0f, 984.0f, 1488.0f, 14.0f);
        g.setColour (col::glow.withAlpha (0.22f)); g.fillRoundedRectangle (strip.expanded (0.0f, 5.0f), 10.0f);
        g.setGradientFill (juce::ColourGradient (col::limeHi, 0, strip.getY(), col::lime, 0, strip.getBottom(), false));
        g.fillRoundedRectangle (strip, 7.0f);
    }
    kit::card (g, { 8.0f, 4.0f, 1520.0f, 78.0f }, 40.0f);
    kit::lockup (g, 97.0f, 47.0f, 158.0f, "EXCLA PLATES");
    kit::card (g, { 30.0f, 92.0f, 1476.0f, 378.0f }, 40.0f);
    kit::card (g, { 4.0f, 478.0f, 1528.0f, 500.0f }, 40.0f);
    kit::slashes (g, 690.0f, 986.0f, 16.0f, 34.0f, 12.0f, 3);
    for (auto r : { juce::Rectangle<float> (12.0f, 487.0f, 496.0f, 474.0f), juce::Rectangle<float> (512.0f, 487.0f, 143.0f, 474.0f),
                    juce::Rectangle<float> (658.0f, 487.0f, 507.0f, 474.0f), juce::Rectangle<float> (1172.0f, 487.0f, 352.0f, 474.0f) })
        kit::card (g, r, 30.0f);

    // meters
    kit::centred (g, "IN", 143.0f, 162.0f, label());
    kit::centred (g, "OUT", 1398.0f, 162.0f, label());

    // input
    kit::centred (g, "INPUT", 116.0f, 529.0f, label());
    auto recess = [&g] (juce::Rectangle<float> r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9ecee), 0, r.getY(), juce::Colour (0xfff7f8f9), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 18.0f);
        g.setColour (juce::Colour (0xffd0d5da)); g.drawRoundedRectangle (r, 18.0f, 1.2f);
    };
    recess ({ 48.0f, 565.0f, 140.0f, 380.0f });
    faderScale (g, 123.0f, 145.0f);
    kit::vDivider (g, 201.0f, 505.0f, 940.0f);
    // the EXCLA AUDIO | PLATES mark
    {
        const auto fLogo = Fonts::display (34.0f);
        const float w = draw::textWidth (fLogo, "EXCLA"), k = 124.0f / w;
        g.saveState();
        g.addTransform (juce::AffineTransform::scale (k, k, 226.0f, 544.0f));
        draw::textAt (g, "EXCLA", 226.0f, 544.0f, fLogo, col::ink);
        g.restoreState();
        draw::textAt (g, "AUDIO", 236.0f, 561.0f, Fonts::brandSmall (13.0f, 0.62f), col::ink);
        g.setColour (col::ink); g.fillRect (367.0f, 520.0f, 2.0f, 46.0f);
        const auto fP = Fonts::inter (56.0f, 800);
        const float kx = 98.0f / draw::textWidth (fP, "PLATES");   // a condensed word mark, 98 px wide
        g.saveState();
        g.addTransform (juce::AffineTransform::scale (kx, 1.0f, 386.0f, 564.0f));
        draw::textAt (g, "PLATES", 386.0f, 564.0f, fP, col::ink);
        g.restoreState();
    }
    kit::centred (g, "PLATE SELECTOR", 360.0f, 644.0f, label (21.0f));

    // damper
    kit::centred (g, "DAMPER", 581.0f, 528.0f, label (21.0f));

    // treble, bass cut, predelay, drive, dry/wet, analog
    kit::centred (g, "TREBLE", 739.0f, 528.0f, label (21.0f));
    kit::centred (g, "[dB]", 739.0f, 552.0f, label (18.0f, 700));
    ticks (g, { 738.0f, 636.0f }, 59.0f, 64.0f, 11);
    const auto fs = Fonts::inter (18.0f, 700);
    kit::centred (g, "0", 739.0f, 579.0f, fs); kit::centred (g, "-20", 686.0f, 710.0f, fs); kit::centred (g, "+20", 791.0f, 710.0f, fs);
    ticks (g, { 740.0f, 810.0f }, 45.0f, 50.0f, 4, 2.0f * kPi - 1.13f, 2.0f * kPi + 0.70f);
    kit::centred (g, "0", 683.0f, 790.0f, fs); kit::centred (g, "1", 705.0f, 767.0f, fs);
    kit::centred (g, "2", 740.0f, 756.0f, fs); kit::centred (g, "3", 781.0f, 769.0f, fs);
    kit::centred (g, "BASS CUT", 741.0f, 883.0f, label (19.0f, 800));
    kit::vDivider (g, 825.0f, 505.0f, 940.0f);
    kit::centred (g, "PREDELAY", 913.0f, 528.0f, label (21.0f));
    kit::centred (g, "[ms]", 913.0f, 552.0f, label (18.0f, 700));
    ticks (g, { 910.0f, 636.0f }, 59.0f, 64.0f, 11);
    kit::centred (g, "250", 913.0f, 580.0f, fs); kit::centred (g, "0", 867.0f, 710.0f, fs); kit::centred (g, "500", 954.0f, 710.0f, fs);
    ticks (g, { 910.0f, 815.0f }, 59.0f, 64.0f, 11);
    kit::centred (g, "50", 912.0f, 755.0f, fs); kit::centred (g, "0", 867.0f, 888.0f, fs); kit::centred (g, "100", 959.0f, 888.0f, fs);
    kit::centred (g, "DRIVE", 916.0f, 928.0f, label (20.0f));
    kit::vDivider (g, 997.0f, 505.0f, 940.0f);
    kit::centred (g, "DRY/WET", 1081.0f, 528.0f, label (21.0f));
    kit::centred (g, "[%]", 1081.0f, 552.0f, label (18.0f, 700));
    ticks (g, { 1082.0f, 636.0f }, 59.0f, 64.0f, 11);
    kit::centred (g, "50", 1082.0f, 580.0f, fs); kit::centred (g, "0", 1036.0f, 710.0f, fs); kit::centred (g, "100", 1127.0f, 710.0f, fs);
    ticks (g, { 1082.0f, 815.0f }, 59.0f, 64.0f, 11);
    kit::centred (g, "50", 1082.0f, 755.0f, fs); kit::centred (g, "OFF", 1036.0f, 888.0f, fs); kit::centred (g, "100", 1131.0f, 888.0f, fs);
    kit::centred (g, "ANALOG", 1082.0f, 928.0f, label (20.0f));

    // output
    {
        const auto r = juce::Rectangle<float> (1186.0f, 555.0f, 302.0f, 390.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeef0f2), 0, r.getY(), juce::Colour (0xfff8f9fa), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 20.0f);
        juce::Path border; border.addRoundedRectangle (r, 20.0f);
        g.setColour (juce::Colour (0xffd0d5da)); g.strokePath (border, juce::PathStrokeType (1.2f));
        g.setColour (juce::Colour (0xfff4f5f7)); g.fillRect (1250.0f, 550.0f, 120.0f, 12.0f);
    }
    kit::centred (g, "OUTPUT", 1310.0f, 570.0f, label());
    faderScale (g, 1262.0f, 1283.0f);
    faderScale (g, 1410.0f, 1430.0f);
    kit::vDivider (g, 1334.0f, 590.0f, 925.0f);
}

void ExclaPlatesEditor::timerCallback()
{
    float lvIn[2], lvOut[2];
    for (int c = 0; c < 2; ++c) { lvIn[c] = proc.inPeak[(size_t) c].exchange (0.0f); lvOut[c] = proc.outPeak[(size_t) c].exchange (0.0f); }
    inL.setLevel (lvIn[0]); inR.setLevel (lvIn[1]); outMeterL.setLevel (lvOut[0]); outMeterR.setLevel (lvOut[1]);
    auto hold = [] (PeakText& t, float lin)
    {
        const float db = juce::Decibels::gainToDecibels (lin, -200.0f);
        if (db > t.peakDb + 0.05f) { t.peakDb = db; t.repaint(); }
    };
    hold (inPkL, lvIn[0]); hold (inPkR, lvIn[1]); hold (outPkL, lvOut[0]); hold (outPkR, lvOut[1]);
    const float outDb = juce::Decibels::gainToDecibels (juce::jmax (lvOut[0], lvOut[1]), -80.0f);
    plateView.setLevel (proc.isBypassed() ? 0.0f : juce::jlimit (0.0f, 1.0f, (outDb + 50.0f) / 44.0f));
    plateView.setPlate (juce::roundToInt (proc.apvts.getRawParameterValue (PlIDs::plate)->load()));
    refreshPresetName (proc.getPresetIndex());
}
