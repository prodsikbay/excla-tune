#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    constexpr float kA0 = 1.25f * kPi, kA1 = 2.75f * kPi;

    void headphones (juce::Graphics& g, juce::Point<float> c, float s, juce::Colour col)
    {
        juce::Path band; band.addCentredArc (c.x, c.y + s * 0.1f, s * 0.42f, s * 0.42f, 0.0f, -1.45f, 1.45f, true);
        g.setColour (col); g.strokePath (band, juce::PathStrokeType (s * 0.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (float sx : { -1.0f, 1.0f })
            g.fillRoundedRectangle (c.x + sx * s * 0.42f - s * 0.11f, c.y + s * 0.05f, s * 0.22f, s * 0.36f, s * 0.08f);
    }

    // piecewise-logarithmic frequency axis
    float logMap (double hz, std::initializer_list<std::pair<double, float>> anchors)
    {
        auto prev = *anchors.begin();
        if (hz <= prev.first) return prev.second;
        for (auto a : anchors)
        {
            if (hz <= a.first)
                return prev.second + (a.second - prev.second) * (float) (std::log (hz / prev.first) / std::log (a.first / prev.first));
            prev = a;
        }
        return prev.second;
    }
}

//==============================================================================
ExclaNiceVoxEditor::BandKnob::BandKnob (juce::RangedAudioParameter& amount, juce::RangedAudioParameter& solo, int b, float defaultValue)
    : att (amount, [this] (float v) { value = v; repaint(); }),
      soloAtt (solo, [this] (float v) { soloed = juce::roundToInt (v) == band + 1; repaint(); }), band (b), def (defaultValue)
{
    att.sendInitialUpdate(); soloAtt.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

bool ExclaNiceVoxEditor::BandKnob::overPhones (juce::Point<float> p) const
{
    const float R = (float) getWidth() * 0.5f - 6.0f;
    return p.getDistanceFrom ({ (float) getWidth() * 0.5f, (float) getHeight() * 0.5f + 0.52f * R }) < 0.16f * R + 8.0f;
}

void ExclaNiceVoxEditor::BandKnob::paint (juce::Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float R = (float) getWidth() * 0.5f - 6.0f;
    juce::Path outer; outer.addEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    juce::DropShadow (juce::Colours::black.withAlpha (0.25f), juce::roundToInt (R * 0.16f), { 0, juce::roundToInt (R * 0.06f) }).drawForPath (g, outer);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - R * 0.5f, c.y - R, juce::Colour (0xffaab0b6), c.x + R * 0.5f, c.y + R, false));
    g.fillPath (outer);
    // groove and the lime arc
    const float tr = R * 0.86f, tw = R * 0.075f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd7dbdf), c.x, c.y - tr, juce::Colour (0xfff3f4f5), c.x, c.y + tr, false));
    g.fillEllipse (c.x - tr - tw, c.y - tr - tw, 2 * (tr + tw), 2 * (tr + tw));
    const float frac = juce::jlimit (0.0f, 1.0f, value / 100.0f);
    if (frac > 0.002f)
    {
        juce::Path arc; arc.addCentredArc (c.x, c.y, tr, tr, 0.0f, kA0, kA0 + frac * (kA1 - kA0), true);
        g.setColour (col::glow.withAlpha (0.3f)); g.strokePath (arc, juce::PathStrokeType (tw * 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col::lime); g.strokePath (arc, juce::PathStrokeType (tw * 1.15f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // the disc
    const float dr = R * 0.76f;
    juce::Path disc; disc.addEllipse (c.x - dr, c.y - dr, 2 * dr, 2 * dr);
    juce::DropShadow (juce::Colours::black.withAlpha (0.25f), juce::roundToInt (dr * 0.12f), { 0, juce::roundToInt (dr * 0.05f) }).drawForPath (g, disc);
    juce::ColourGradient dg (juce::Colours::white, c.x - dr * 0.35f, c.y - dr * 0.5f, juce::Colour (0xffc4c9ce), c.x + dr * 0.7f, c.y + dr * 0.9f, true);
    dg.addColour (0.55, juce::Colour (0xffeceef0));
    g.setGradientFill (dg); g.fillPath (disc);
    g.setColour (juce::Colours::white); g.drawEllipse (c.x - dr + 1.0f, c.y - dr + 1.0f, 2 * dr - 2.0f, 2 * dr - 2.0f, 1.2f);
    draw::text (g, juce::String (juce::roundToInt (value)), { c.x - dr, c.y - R * 0.25f, 2 * dr, R * 0.38f }, Fonts::inter (R * 0.2f + 15.0f, 700), col::ink);
    // headphones: this band alone
    const juce::Point<float> hp (c.x, c.y + 0.52f * R);
    if (soloed)
    {
        const float hr = 0.16f * R + 8.0f;
        g.setColour (col::glow.withAlpha (0.35f)); g.fillEllipse (hp.x - hr - 3.0f, hp.y - hr - 3.0f, 2 * hr + 6.0f, 2 * hr + 6.0f);
        g.setColour (col::lime); g.fillEllipse (hp.x - hr, hp.y - hr, 2 * hr, 2 * hr);
    }
    headphones (g, hp.translated (0.0f, -0.04f * R), 0.17f * R + 7.0f, col::inkSoft);
}

void ExclaNiceVoxEditor::BandKnob::mouseDown (const juce::MouseEvent& e)
{
    dragging = ! overPhones (e.position);
    if (dragging) { start = value; att.beginGesture(); }
}
void ExclaNiceVoxEditor::BandKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float span = e.mods.isShiftDown() ? 1200.0f : 250.0f;
    att.setValueAsPartOfGesture (juce::jlimit (0.0f, 100.0f, std::round (start - (float) e.getDistanceFromDragStartY() / span * 100.0f)));
}
void ExclaNiceVoxEditor::BandKnob::mouseUp (const juce::MouseEvent& e)
{
    if (dragging) { att.endGesture(); dragging = false; return; }
    if (overPhones (e.position)) soloAtt.setValueAsCompleteGesture (soloed ? 0.0f : (float) (band + 1));
}
void ExclaNiceVoxEditor::BandKnob::mouseDoubleClick (const juce::MouseEvent& e) { if (! overPhones (e.position)) att.setValueAsCompleteGesture (def); }
void ExclaNiceVoxEditor::BandKnob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    att.setValueAsCompleteGesture (juce::jlimit (0.0f, 100.0f, value + (w.deltaY > 0 ? 1.0f : -1.0f)));
}

//==============================================================================
void ExclaNiceVoxEditor::VoicePill::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    juce::Path p; p.addRoundedRectangle (r, r.getHeight() * 0.5f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.14f), 10, { 0, 3 }).drawForPath (g, p);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffe8eaed), 0, r.getBottom(), false));
    g.fillPath (p);
    g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
    draw::text (g, current == 0 ? "Male" : "Female", r.withLeft (r.getX() + 26.0f), Fonts::inter (27.0f, 500), col::ink, juce::Justification::centredLeft);
    juce::Path t; const float cx = r.getRight() - 34.0f, cy = r.getCentreY();
    t.addTriangle (cx - 12.0f, cy - 6.0f, cx + 12.0f, cy - 6.0f, cx, cy + 8.0f);
    g.setColour (col::ink); g.fillPath (t);
}

void ExclaNiceVoxEditor::VoicePill::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    juce::PopupMenu m;
    m.addItem (1, "Male", true, current == 0);
    m.addItem (2, "Female", true, current == 1);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                     [safe = juce::Component::SafePointer<VoicePill> (this)] (int r) { if (safe != nullptr && r > 0) safe->att.setValueAsCompleteGesture ((float) (r - 1)); });
}

//==============================================================================
void ExclaNiceVoxEditor::DynColumn::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const auto frame = juce::Rectangle<float> (r.getX() + 2.0f, 40.0f, r.getWidth() - 4.0f, r.getHeight() - 42.0f);
    juce::Path fp; fp.addRoundedRectangle (frame, 22.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.2f), 10, { 0, 4 }).drawForPath (g, fp);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f3f5), frame.getX(), 0, juce::Colour (0xffb8bdc2), frame.getRight(), 0, false));
    g.fillPath (fp);
    const auto tube = frame.reduced (9.0f, 12.0f).withTrimmedTop (16.0f);
    g.setColour (juce::Colour (0xff15171a)); g.fillRoundedRectangle (tube, 14.0f);
    shownLevel += 0.5f * (level - shownLevel);
    const float frac = juce::jlimit (0.0f, 1.0f, (level + 60.0f) / 60.0f);
    if (frac > 0.01f)
    {
        const auto fill = tube.reduced (5.0f).withTop (tube.getBottom() - 5.0f - frac * (tube.getHeight() - 10.0f));
        g.setColour (col::glow.withAlpha (0.3f)); g.fillRoundedRectangle (fill.expanded (2.0f), 10.0f);
        g.setGradientFill (juce::ColourGradient (col::limeHi, fill.getX(), 0, col::lime, fill.getRight(), 0, false));
        g.fillRoundedRectangle (fill, 9.0f);
    }
    // the readout
    const auto ro = juce::Rectangle<float> (r.getX() + 2.0f, 2.0f, r.getWidth() - 4.0f, 52.0f);
    g.setColour (juce::Colour (0xff0e0f11)); g.fillRoundedRectangle (ro, 12.0f);
    g.setColour (juce::Colours::white); g.drawRoundedRectangle (ro.reduced (1.5f), 11.0f, 2.5f);
    draw::text (g, juce::String (value, 1), ro, Fonts::inter (27.0f, 600), juce::Colours::white);
}
void ExclaNiceVoxEditor::DynColumn::mouseDown (const juce::MouseEvent&) { start = value; att.beginGesture(); }
void ExclaNiceVoxEditor::DynColumn::mouseDrag (const juce::MouseEvent& e)
{
    const float span = e.mods.isShiftDown() ? 1000.0f : 220.0f;
    att.setValueAsPartOfGesture (juce::jlimit (0.0f, 10.0f, std::round ((start - (float) e.getDistanceFromDragStartY() / span * 10.0f) * 10.0f) / 10.0f));
}
void ExclaNiceVoxEditor::DynColumn::mouseUp (const juce::MouseEvent&) { att.endGesture(); }
void ExclaNiceVoxEditor::DynColumn::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) { step (w.deltaY > 0 ? 0.1f : -0.1f); }

void ExclaNiceVoxEditor::Stepper::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (3.0f);
    juce::Path p; p.addRoundedRectangle (r, r.getWidth() * 0.5f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.18f), 8, { 0, 3 }).drawForPath (g, p);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffdfe2e5), 0, r.getBottom(), false));
    g.fillPath (p);
    g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
    const float cx = r.getCentreX();
    juce::Path up, dn;
    up.addTriangle (cx - 11.0f, r.getY() + 28.0f, cx + 11.0f, r.getY() + 28.0f, cx, r.getY() + 14.0f);
    dn.addTriangle (cx - 11.0f, r.getBottom() - 28.0f, cx + 11.0f, r.getBottom() - 28.0f, cx, r.getBottom() - 14.0f);
    g.setColour (col::ink); g.fillPath (up); g.fillPath (dn);
    g.fillRect (cx - 11.0f, r.getCentreY() - 1.0f, 22.0f, 2.0f);
}

//==============================================================================
ExclaNiceVoxEditor::CurveDisplay::CurveDisplay (ExclaNiceVoxProcessor& p)
    : proc (p),
      loAtt (*p.apvts.getParameter (NvIDs::midLo), [this] (float v) { lo = v; repaint(); }),
      hiAtt (*p.apvts.getParameter (NvIDs::midHi), [this] (float v) { hi = v; repaint(); })
{
    loAtt.sendInitialUpdate(); hiAtt.sendInitialUpdate();
}

float ExclaNiceVoxEditor::CurveDisplay::xFor (double hz) const
{
    if (hz < 300.0) return logMap (hz, { { 20.0, 86.0f }, { 150.0, 217.0f }, { 300.0, 381.0f } });
    if (hz <= 4000.0) return logMap (hz, { { 300.0, 417.0f }, { 2000.0, 710.0f }, { 4000.0, 962.0f } });
    return juce::jmin (1294.0f, 1022.0f + (float) (hz - 4000.0) * 0.0305f);
}

double ExclaNiceVoxEditor::CurveDisplay::hzForMid (float x) const
{
    x = juce::jlimit (417.0f, 962.0f, x);
    if (x <= 710.0f) return 300.0 * std::pow (2000.0 / 300.0, (x - 417.0f) / (710.0f - 417.0f));
    return 2000.0 * std::pow (2.0, (x - 710.0f) / (962.0f - 710.0f));
}

void ExclaNiceVoxEditor::CurveDisplay::refresh()
{
    bool moved = false;
    for (int i = 0; i < excla::nicevox::kCurvePoints; ++i)
    {
        const float v = pts[i] + 0.4f * (proc.curvePoint (i) - pts[i]);   // eased, so the curve moves smoothly
        if (std::abs (v - pts[i]) > 0.02f) moved = true;
        pts[i] = v;
    }
    if (moved) repaint();
}

void ExclaNiceVoxEditor::CurveDisplay::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::translation ((float) -getX(), (float) -getY()));
    const juce::Rectangle<float> panels[] = { { 82.0f, 622.0f, 301.0f, 178.0f }, { 393.0f, 622.0f, 597.0f, 178.0f }, { 1018.0f, 622.0f, 280.0f, 178.0f } };
    const double ranges[3][2] = { { 20.0, 300.0 }, { 300.0, 4000.0 }, { 4000.0, 20000.0 } };
    for (int b = 0; b < 3; ++b)
    {
        const auto r = panels[b];
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeef0f2), 0, r.getY(), juce::Colour (0xfff9fafa), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (juce::Colour (0xffd5d9dd)); g.drawRoundedRectangle (r, 12.0f, 1.2f);
        g.setColour (juce::Colour (0xffe1e4e7));
        for (float db : { -3.0f, -6.0f, -10.0f }) g.drawHorizontalLine (juce::roundToInt (yFor (db)), r.getX() + 4.0f, r.getRight() - 4.0f);
        for (int k = 1; k < 5; ++k) g.drawVerticalLine (juce::roundToInt (r.getX() + r.getWidth() * (float) k / 5.0f), r.getY() + 4.0f, r.getBottom() - 4.0f);
        // the curve
        juce::Path line, fill;
        bool started = false;
        float lastX = r.getX();
        for (int i = 0; i < excla::nicevox::kCurvePoints; ++i)
        {
            const double f = excla::nicevox::curveHz (i);
            if (f < ranges[b][0] || f > ranges[b][1]) continue;
            const float x = juce::jlimit (r.getX() + 2.0f, r.getRight() - 2.0f, xFor (f)), y = yFor (pts[i]);
            if (! started) { line.startNewSubPath (r.getX() + 2.0f, y); fill.startNewSubPath (r.getX() + 2.0f, r.getBottom() - 2.0f); fill.lineTo (r.getX() + 2.0f, y); started = true; }
            line.lineTo (x, y); fill.lineTo (x, y); lastX = x;
        }
        if (started)
        {
            fill.lineTo (lastX, r.getBottom() - 2.0f); fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (col::lime.withAlpha (0.38f), 0, r.getY(), col::lime.withAlpha (0.05f), 0, r.getBottom(), false));
            g.fillPath (fill);
            g.setColour (col::lime); g.strokePath (line, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    // the mid range handles
    auto gainAt = [this] (double hz) { const int i = juce::jlimit (0, excla::nicevox::kCurvePoints - 1, juce::roundToInt (std::log (hz / 20.0) / std::log (1000.0) * (excla::nicevox::kCurvePoints - 1))); return pts[i]; };
    for (int k = 0; k < 2; ++k)
    {
        const double f = k == 0 ? std::min (lo, hi) : std::max (lo, hi);
        const float x = xFor (f), y = juce::jlimit (630.0f, 790.0f, yFor (gainAt (f)));
        g.setColour (col::inkSoft); g.fillRect (x - 1.0f, y, 2.0f, 800.0f - y);
        g.setColour (col::glow.withAlpha (0.35f)); g.fillEllipse (x - 19.0f, y - 19.0f, 38.0f, 38.0f);
        g.setColour (col::lime); g.fillEllipse (x - 14.0f, y - 14.0f, 28.0f, 28.0f);
        g.setColour (col::inkSoft); g.drawEllipse (x - 14.0f, y - 14.0f, 28.0f, 28.0f, 2.5f);
    }
    // axes
    const auto f = Fonts::inter (21.0f, 500);
    const std::pair<const char*, float> labels[] = { { "20", 92.0f }, { "150", 217.0f }, { "300", 390.0f }, { "2k", 710.0f }, { "4k", 960.0f },
                                                     { "4k", 1025.0f }, { "6k", 1086.0f }, { "8k", 1147.0f }, { "10k", 1207.0f }, { "12k", 1266.0f } };
    for (auto [t, x] : labels) kit::centred (g, t, x, 838.0f, f, col::inkSoft);
    for (float db : { -3.0f, -6.0f, -10.0f })
        draw::text (g, juce::String ((int) db), { 1316.0f, yFor (db) - 12.0f, 48.0f, 24.0f }, f, col::inkSoft, juce::Justification::centredRight);
    juce::Path tri; tri.addTriangle (1307.0f, 825.0f, 1325.0f, 825.0f, 1316.0f, 837.0f);
    g.setColour (col::ink); g.fillPath (tri);
}

void ExclaNiceVoxEditor::CurveDisplay::mouseDown (const juce::MouseEvent& e)
{
    const auto p = toDesign (e.position);
    dragging = -1;
    for (int k = 0; k < 2; ++k)
    {
        const double f = k == 0 ? lo : hi;
        if (std::abs (p.x - xFor (f)) < 20.0f && p.y > 610.0f && p.y < 805.0f) { dragging = k; (k == 0 ? loAtt : hiAtt).beginGesture(); return; }
    }
    if (p.x > 1298.0f && p.x < 1336.0f && p.y > 812.0f && p.y < 848.0f)
    {
        auto* sp = proc.apvts.getParameter (NvIDs::speed);
        auto* pr = proc.apvts.getParameter (NvIDs::precision);
        const int curS = juce::roundToInt (sp->convertFrom0to1 (sp->getValue())), curP = juce::roundToInt (pr->convertFrom0to1 (pr->getValue()));
        juce::PopupMenu speed, precision, m;
        const char* sn[] = { "Fast", "Medium", "Slow" };
        const char* pn[] = { "Sharp", "Medium", "Smooth" };
        for (int i = 0; i < 3; ++i) { speed.addItem (10 + i, sn[i], true, curS == i); precision.addItem (20 + i, pn[i], true, curP == i); }
        m.addSubMenu ("Speed", speed); m.addSubMenu ("Precision", precision);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [sp, pr] (int r)
        {
            auto set = [] (juce::RangedAudioParameter* q, int v) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) v)); q->endChangeGesture(); };
            if (r >= 20) set (pr, r - 20); else if (r >= 10) set (sp, r - 10);
        });
    }
}
void ExclaNiceVoxEditor::CurveDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const double f = hzForMid (toDesign (e.position).x);
    if (dragging == 0) loAtt.setValueAsPartOfGesture ((float) std::min (f, (double) hi / 1.25));
    else hiAtt.setValueAsPartOfGesture ((float) std::max (f, (double) lo * 1.25));
}
void ExclaNiceVoxEditor::CurveDisplay::mouseUp (const juce::MouseEvent&) { if (dragging >= 0) (dragging == 0 ? loAtt : hiAtt).endGesture(); dragging = -1; }

//==============================================================================
ExclaNiceVoxEditor::ExclaNiceVoxEditor (ExclaNiceVoxProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      voicePill (P (NvIDs::voice)),
      lowKnob (P (NvIDs::low), P (NvIDs::solo), 0, 45.0f), midKnob (P (NvIDs::mid), P (NvIDs::solo), 1, 35.0f), highKnob (P (NvIDs::high), P (NvIDs::solo), 2, 50.0f),
      lowLed (P (NvIDs::lowOn), col::lime), midLed (P (NvIDs::midOn), col::lime), highLed (P (NvIDs::highOn), col::lime), dynLed (P (NvIDs::dynOn), juce::Colour (0xffe8231d)),
      deltaChip (P (NvIDs::delta), "", 20.0f, 26.0f),
      sibChip (P (NvIDs::highMode), 0, "", 18.0f, 26.0f), shelfChip (P (NvIDs::highMode), 1, "", 18.0f, 26.0f),
      dynColumn (P (NvIDs::dyn)),
      outKnob ([] { kit::KnobLook l; l.brushed = false; l.discScale = 0.72f; l.ringScale = 0.9f; l.pointerFrom = 0.55f; l.pointerTo = 0.85f;
                    l.pointerWidth = 5.0f; l.arcWidth = 8.0f; l.track = juce::Colour (0xffdfe2e5); return l; }()),
      display (p)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    for (auto* c : std::initializer_list<juce::Component*> { &voicePill, &lowKnob, &midKnob, &highKnob, &lowLed, &midLed, &highLed, &dynLed, &deltaChip,
                                                             &sibChip, &shelfChip, &dynColumn, &stepper, &outKnob, &display })
        canvas.addAndMakeVisible (c);
    attachments.push_back (std::make_unique<SA> (proc.apvts, NvIDs::out, outKnob));
    outKnob.setDoubleClickReturnValue (true, 0.0);
    outKnob.setPopupDisplayEnabled (true, true, &canvas);
    stepper.onStep = [this] (float d) { dynColumn.step (d); };
    deltaChip.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        juce::Path t; t.addTriangle (c.x - 9.0f, c.y + 8.0f, c.x + 9.0f, c.y + 8.0f, c.x, c.y - 9.0f);
        g.setColour (col::ink); g.strokePath (t, juce::PathStrokeType (2.6f, juce::PathStrokeType::mitered));
    };
    sibChip.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        juce::Path s; s.startNewSubPath (c.x - 22.0f, c.y + 2.0f);
        s.cubicTo (c.x - 12.0f, c.y + 2.0f, c.x - 12.0f, c.y - 8.0f, c.x, c.y - 8.0f);
        s.cubicTo (c.x + 12.0f, c.y - 8.0f, c.x + 12.0f, c.y + 2.0f, c.x + 22.0f, c.y + 2.0f);
        g.setColour (col::ink); g.strokePath (s, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    shelfChip.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        juce::Path s; s.startNewSubPath (c.x - 20.0f, c.y - 6.0f); s.lineTo (c.x - 6.0f, c.y - 6.0f);
        s.quadraticTo (c.x, c.y - 6.0f, c.x + 4.0f, c.y + 6.0f); s.lineTo (c.x + 20.0f, c.y + 6.0f);
        g.setColour (col::ink); g.strokePath (s, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    voicePill.setTooltip ("Voice type: where the smoothing looks first");
    lowKnob.setTooltip ("Low (20-300 Hz): boom, mud and proximity. The headphones play this band alone.");
    midKnob.setTooltip ("Mid (300 Hz-4 kHz): honk and harshness. Narrow it with the handles in the display.");
    highKnob.setTooltip ("High (above 4 kHz): sibilance and brightness. The headphones play this band alone.");
    lowLed.setTooltip ("Low band on / off"); midLed.setTooltip ("Mid band on / off"); highLed.setTooltip ("High band on / off");
    dynLed.setTooltip ("Dyn on / off");
    deltaChip.setTooltip ("Delta: hear only what is being removed");
    sibChip.setTooltip ("High band: sibilance (pulls down peaks)"); shelfChip.setTooltip ("High band: high (tames the whole top when it gets too bright)");
    dynColumn.setTooltip ("Dyn: a smooth leveller after the smoothing, 0 (off) to 10. The bar shows the output level.");
    stepper.setTooltip ("Dyn up / down");
    outKnob.setTooltip ("Output gain");
    display.setTooltip ("The smoothing per band. Drag the handles to narrow the mid band; the arrow sets speed and precision.");

    attachHeader (proc.apvts, NvIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 24.0f;
    guide.title = "EXCLA NICE VOX";
    guide.subtitle = "ADAPTIVE VOCAL SMOOTHER";
    guide.cardW = 1300.0f; guide.cardH = 820.0f; guide.headW = 190.0f;
    guide.lines = {
        "HOW  Each moment of the voice is compared with its own smooth outline; what sticks out (resonance, harshness, whistle) is pulled down.",
        "VOICE  Male or Female: where it looks first and what counts as boomy or too bright.",
        "LOW  20-300 Hz: boom, mud and proximity. MID  300 Hz-4 kHz: honk and harshness (narrow it with the two handles).",
        "HIGH  Above 4 kHz. The first button pulls down sibilant peaks; the second tames the whole top when it gets too bright.",
        "LISTEN  The headphones in a knob play that band alone; DELTA plays only what is removed. The dots switch bands off.",
        "DYN  A smooth leveller after the smoothing (0 = off). OUT sets the output.",
        "MENU  The arrow under the display: Speed (fast / medium / slow) and Precision (sharp / medium / smooth).",
        "TIPS  Shift-drag for fine moves. Double-click a knob to reset it.",
    };

    layout();
    finishSetup (proc.uiScale, 0.35f, 1.0f);
}

ExclaNiceVoxEditor::~ExclaNiceVoxEditor() { stopTimer(); }

void ExclaNiceVoxEditor::layout()
{
    presetBar.setBounds (1070, 22, 350, 52);
    power.setBounds (1480, 10, 84, 74);
    gear.setBounds (1590, 15, 68, 64);
    voicePill.setBounds (78, 143, 290, 64);
    lowKnob.setBounds (112, 344, 232, 232);
    midKnob.setBounds (484, 162, 426, 426);
    highKnob.setBounds (1055, 344, 232, 232);
    lowLed.setBounds (158, 292, 26, 26); midLed.setBounds (648, 126, 26, 26); highLed.setBounds (1116, 300, 26, 26); dynLed.setBounds (1467, 133, 26, 26);
    deltaChip.setBounds (880, 123, 106, 56);
    sibChip.setBounds (1073, 195, 97, 56); shelfChip.setBounds (1178, 195, 89, 56);
    dynColumn.setBounds (1476, 181, 88, 340);
    stepper.setBounds (1492, 536, 58, 88);
    outKnob.setBounds (1436, 640, 164, 164);
    display.setBounds (70, 612, 1330, 236);
}

void ExclaNiceVoxEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    // side accents behind the cards, corner stripes over them
    g.setColour (col::lime);
    g.fillRoundedRectangle (-8.0f, 290.0f, 22.0f, 240.0f, 10.0f);
    g.fillRoundedRectangle (1664.0f, 290.0f, 22.0f, 240.0f, 10.0f);
    kit::card (g, { 8.0f, 6.0f, 1662.0f, 88.0f }, 44.0f);
    kit::lockup (g, 122.0f, 50.0f, 150.0f, "EXCLA NICE VOX");
    kit::card (g, { 18.0f, 102.0f, 1642.0f, 812.0f }, 50.0f);
    g.setColour (col::lime);
    { juce::Path s; s.addQuadrilateral (0.0f, 84.0f, 84.0f, 0.0f, 112.0f, 0.0f, 0.0f, 112.0f); g.fillPath (s); }
    { juce::Path s; s.addQuadrilateral (1678.0f, 846.0f, 1587.0f, 937.0f, 1620.0f, 937.0f, 1678.0f, 879.0f); g.fillPath (s); }
    // the mid knob's halo
    {
        const juce::Point<float> c (697.0f, 375.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe6e9ec), c.x, c.y, juce::Colour (0x00f4f5f7), c.x + 300.0f, c.y, true));
        g.fillEllipse (c.x - 300.0f, c.y - 300.0f, 600.0f, 600.0f);
    }
    const auto fl = Fonts::inter (29.0f, 500);
    draw::textAt (g, "Low", 206.0f, 314.0f, fl, col::ink);
    draw::textAt (g, "Mid", 686.0f, 148.0f, fl, col::ink);
    draw::textAt (g, "High", 1156.0f, 322.0f, fl, col::ink);
    draw::textAt (g, "Dyn", 1504.0f, 155.0f, fl, col::ink);
    kit::centred (g, "Out", 1519.0f, 840.0f, Fonts::inter (29.0f, 600));
    g.setColour (juce::Colour (0xffcfd4d9)); g.fillRect (1373.0f, 135.0f, 2.0f, 710.0f);
}

void ExclaNiceVoxEditor::timerCallback()
{
    display.refresh();
    dynColumn.setLevel (juce::Decibels::gainToDecibels (proc.outPeak.exchange (0.0f), -80.0f));
    refreshPresetName (proc.getPresetIndex());
}
