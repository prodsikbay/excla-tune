#include "PluginEditor.h"

using namespace ui;

namespace
{
    kit::KnobLook look()
    {
        kit::KnobLook l;
        l.brushed = false;
        l.discScale = 45.0f / 60.0f;
        l.ringScale = 52.0f / 60.0f;
        l.pointerFrom = 0.5f;
        l.pointerTo = 0.92f;
        l.pointerWidth = 5.0f;
        l.arcWidth = 8.0f;
        l.track = juce::Colour (0xffdfe2e5);
        return l;
    }

    juce::Font label (float px = 30.0f, int w = 600) { return Fonts::inter (px, w); }

    juce::String freqText (float hz)
    {
        if (hz >= 1000.0f) return juce::String (hz / 1000.0f, hz >= 10000.0f ? 0 : 1) + "k";
        return juce::String (juce::roundToInt (hz));
    }

    void setNow (juce::RangedAudioParameter& p, float plain)
    {
        p.beginChangeGesture(); p.setValueNotifyingHost (p.convertTo0to1 (plain)); p.endChangeGesture();
    }

    // the filter shapes for the type icon
    void filterIcon (juce::Graphics& g, juce::Rectangle<float> r, int type, juce::Colour c)
    {
        juce::Path p;
        if (type == 1) { p.startNewSubPath (r.getX(), r.getBottom()); p.quadraticTo (r.getX() + r.getWidth() * 0.35f, r.getY(), r.getRight(), r.getY()); }
        else { p.startNewSubPath (r.getX(), r.getY()); p.quadraticTo (r.getX() + r.getWidth() * 0.65f, r.getY(), r.getRight(), r.getBottom()); }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void darkScreen (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        juce::Path p; p.addRoundedRectangle (r, radius);
        g.setColour (juce::Colours::white); g.strokePath (p, juce::PathStrokeType (5.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d2a12), r.getX(), r.getY(), juce::Colour (0xff0b0f08), r.getX(), r.getBottom(), false));
        g.fillPath (p);
        g.setColour (juce::Colour (0xffc9ced3)); g.strokePath (p, juce::PathStrokeType (1.2f));
    }
}

//==============================================================================
void ExclaFlangerEditor::Led::paint (juce::Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x, c.y - 22.0f, juce::Colour (0xffb7bdc3), c.x, c.y + 22.0f, false));
    g.fillEllipse (c.x - 22.0f, c.y - 22.0f, 44.0f, 44.0f);
    kit::ledLight (g, c, 14.0f, on);
    if (! on) { g.setColour (juce::Colour (0xff1b1d20)); g.fillEllipse (c.x - 14.0f, c.y - 14.0f, 28.0f, 28.0f); }
}

//==============================================================================
ExclaFlangerEditor::FilterBox::FilterBox (juce::RangedAudioParameter& t, juce::RangedAudioParameter& f)
    : typeParam (t), freqParam (f),
      typeAtt (t, [this] (float v) { type = juce::roundToInt (v); repaint(); }),
      freqAtt (f, [this] (float v) { freq = v; repaint(); })
{
    typeAtt.sendInitialUpdate(); freqAtt.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void ExclaFlangerEditor::FilterBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    draw::chrome (g, r, r.getHeight() * 0.5f, false);
    filterIcon (g, { r.getX() + 24.0f, r.getCentreY() - 11.0f, 36.0f, 22.0f }, type, col::ink);
    draw::text (g, freqText (freq), r.withLeft (r.getX() + 70.0f).withRight (r.getRight() - 56.0f), Fonts::inter (28.0f, 600), col::ink);
    juce::Path t; const float cx = r.getRight() - 34.0f, cy = r.getCentreY();
    t.addTriangle (cx - 10.0f, cy - 5.0f, cx + 10.0f, cy - 5.0f, cx, cy + 7.0f);
    g.setColour (col::ink); g.fillPath (t);
}

void ExclaFlangerEditor::FilterBox::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    if (e.position.x < 70.0f) { typeAtt.setValueAsCompleteGesture (type == 0 ? 1.0f : 0.0f); return; }
    if (e.position.x > (float) getWidth() - 60.0f)
    {
        juce::PopupMenu m;
        m.addItem (1, "Low Pass", true, type == 0);
        m.addItem (2, "High Pass", true, type == 1);
        m.addSeparator();
        const float fs[] = { 100.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f };
        for (int i = 0; i < 7; ++i) m.addItem (10 + i, freqText (fs[i]) + " Hz");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<FilterBox> (this)] (int r)
                         {
                             const float list[] = { 100.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f };
                             if (safe == nullptr || r <= 0) return;
                             if (r < 10) safe->typeAtt.setValueAsCompleteGesture ((float) (r - 1));
                             else safe->freqAtt.setValueAsCompleteGesture (list[r - 10]);
                         });
        return;
    }
    dragging = true;
    startNorm = freqParam.getValue();
    freqAtt.beginGesture();
}
void ExclaFlangerEditor::FilterBox::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float span = e.mods.isShiftDown() ? 1200.0f : 260.0f;
    freqAtt.setValueAsPartOfGesture (freqParam.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, startNorm - (float) e.getDistanceFromDragStartY() / span)));
}
void ExclaFlangerEditor::FilterBox::mouseUp (const juce::MouseEvent&) { if (dragging) freqAtt.endGesture(); dragging = false; }
void ExclaFlangerEditor::FilterBox::mouseDoubleClick (const juce::MouseEvent& e) { if (e.position.x >= 70.0f && e.position.x <= (float) getWidth() - 60.0f) freqAtt.setValueAsCompleteGesture (1000.0f); }
void ExclaFlangerEditor::FilterBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    freqAtt.setValueAsCompleteGesture (freqParam.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, freqParam.getValue() + (w.deltaY > 0 ? 0.01f : -0.01f))));
}

//==============================================================================
ExclaFlangerEditor::RateBox::RateBox (juce::RangedAudioParameter& rate, juce::RangedAudioParameter& division, juce::RangedAudioParameter& sync)
    : rateParam (rate), divParam (division), syncParam (sync),
      rateAtt (rate, [this] (float) { repaint(); }), divAtt (division, [this] (float) { repaint(); }), syncAtt (sync, [this] (float) { repaint(); })
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void ExclaFlangerEditor::RateBox::paint (juce::Graphics& g)
{
    const bool s = synced();
    draw::textAt (g, s ? "Rate (Sync)" : "Rate (Hz)", 3.0f, 42.0f, label(), col::ink);
    const auto r = box().reduced (2.0f);
    draw::chrome (g, r, 18.0f, false);
    juce::Path t; const float cx = r.getX() + 40.0f, cy = r.getCentreY();
    t.addTriangle (cx - 10.0f, cy - 5.0f, cx + 10.0f, cy - 5.0f, cx, cy + 7.0f);
    g.setColour (col::ink); g.fillPath (t);
    juce::String v;
    if (s) v = excla::flanger::kDivisions[juce::jlimit (0, excla::flanger::kNumDivisions - 1, juce::roundToInt (divParam.convertFrom0to1 (divParam.getValue())))].name;
    else { const float hz = rateParam.convertFrom0to1 (rateParam.getValue()); v = juce::String (hz, hz < 1.0f ? 2 : 1); }
    draw::text (g, v, r.withLeft (r.getX() + 70.0f).withTrimmedRight (20.0f), Fonts::inter (29.0f, 600), col::ink);
}

void ExclaFlangerEditor::RateBox::setRate (float hz, bool gesture)
{
    const float old = rateParam.convertFrom0to1 (rateParam.getValue());
    hz = juce::jlimit (0.01f, 10.0f, hz);
    if (gesture) rateAtt.setValueAsPartOfGesture (hz); else rateAtt.setValueAsCompleteGesture (hz);
    if (onManualRate) onManualRate (old, rateParam.convertFrom0to1 (rateParam.getValue()));
}

void ExclaFlangerEditor::RateBox::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    if (e.position.y < 64.0f) return;
    if (e.position.x < 80.0f)
    {
        juce::PopupMenu m;
        if (synced())
        {
            const int cur = juce::roundToInt (divParam.convertFrom0to1 (divParam.getValue()));
            for (int i = 0; i < excla::flanger::kNumDivisions; ++i) m.addItem (1 + i, excla::flanger::kDivisions[i].name, true, i == cur);
        }
        else
        {
            const float hz[] = { 0.05f, 0.1f, 0.2f, 0.3f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f };
            for (int i = 0; i < 9; ++i) m.addItem (100 + i, juce::String (hz[i], hz[i] < 1.0f ? 2 : 1) + " Hz");
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<RateBox> (this)] (int r)
                         {
                             const float hz[] = { 0.05f, 0.1f, 0.2f, 0.3f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f };
                             if (safe == nullptr || r <= 0) return;
                             if (r >= 100) safe->setRate (hz[r - 100], false);
                             else safe->divAtt.setValueAsCompleteGesture ((float) (r - 1));
                         });
        return;
    }
    dragging = true;
    startNorm = rateParam.getValue();
    startDiv = juce::roundToInt (divParam.convertFrom0to1 (divParam.getValue()));
    if (synced()) divAtt.beginGesture(); else rateAtt.beginGesture();
}
void ExclaFlangerEditor::RateBox::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float dy = (float) -e.getDistanceFromDragStartY();
    if (synced()) divAtt.setValueAsPartOfGesture ((float) juce::jlimit (0, excla::flanger::kNumDivisions - 1, startDiv + juce::roundToInt (dy / 16.0f)));
    else setRate (rateParam.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, startNorm + dy / (e.mods.isShiftDown() ? 1200.0f : 280.0f))), true);
}
void ExclaFlangerEditor::RateBox::mouseUp (const juce::MouseEvent&)
{
    if (dragging) { if (synced()) divAtt.endGesture(); else rateAtt.endGesture(); }
    dragging = false;
}
void ExclaFlangerEditor::RateBox::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.position.y < 64.0f || e.position.x < 80.0f) return;
    if (synced()) divAtt.setValueAsCompleteGesture ((float) excla::flanger::kDefaultDivision);
    else setRate (0.2f, false);
}
void ExclaFlangerEditor::RateBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const int step = w.deltaY > 0 ? 1 : -1;
    if (synced()) divAtt.setValueAsCompleteGesture ((float) juce::jlimit (0, excla::flanger::kNumDivisions - 1, juce::roundToInt (divParam.convertFrom0to1 (divParam.getValue())) + step));
    else setRate (rateParam.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, rateParam.getValue() + 0.01f * (float) step)), false);
}

//==============================================================================
void ExclaFlangerEditor::SyncButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    draw::chrome (g, r, 16.0f, on);
    draw::text (g, on ? "H" : "M", r, Fonts::inter (29.0f, 700), col::ink);
}

void ExclaFlangerEditor::WaveBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    draw::chrome (g, r, 18.0f, false);
    draw::text (g, wave == 0 ? "Sine" : "Triangle", r.withTrimmedRight (60.0f), Fonts::inter (29.0f, 600), col::ink);
    juce::Path t; const float cx = r.getRight() - 40.0f, cy = r.getCentreY();
    t.addTriangle (cx - 10.0f, cy - 5.0f, cx + 10.0f, cy - 5.0f, cx, cy + 7.0f);
    g.setColour (col::ink); g.fillPath (t);
}

void ExclaFlangerEditor::WaveBox::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    juce::PopupMenu m;
    m.addItem (1, "Sine", true, wave == 0);
    m.addItem (2, "Triangle", true, wave == 1);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                     [safe = juce::Component::SafePointer<WaveBox> (this)] (int r) { if (safe != nullptr && r > 0) safe->att.setValueAsCompleteGesture ((float) (r - 1)); });
}

//==============================================================================
void ExclaFlangerEditor::Screen::refresh()
{
    const float p = proc.lfoPhase(), l = proc.lfo (0), r = proc.lfo (1);
    const int w = juce::roundToInt (proc.apvts.getRawParameterValue (FlIDs::wave)->load());
    const float st = proc.apvts.getRawParameterValue (FlIDs::stereo)->load();
    if (std::abs (p - phase) > 0.001f || std::abs (l - uL) > 0.002f || std::abs (r - uR) > 0.002f || w != wave || std::abs (st - stereo) > 0.1f)
    {
        phase = p; uL = l; uR = r; wave = w; stereo = st;
        repaint();
    }
}

void ExclaFlangerEditor::Screen::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (3.0f);
    if (kind == Kind::Wave) paintWave (g, r);
    else if (kind == Kind::Mod) paintMod (g, r);
    else paintScope (g, r);
}

void ExclaFlangerEditor::Screen::paintWave (juce::Graphics& g, juce::Rectangle<float> r)
{
    darkScreen (g, r, 16.0f);
    const auto a = r.reduced (24.0f, 20.0f);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    for (float x = a.getX(); x < a.getRight(); x += 9.0f) g.fillEllipse (x, a.getCentreY() - 1.2f, 2.4f, 2.4f);
    juce::Path p;
    for (int i = 0; i <= 120; ++i)
    {
        const float t = (float) i / 120.0f;
        // the curve runs the other way up from the sweep shape: high = short delay
        const float u = excla::flanger::lfoShape (wave, t + 0.25);
        const juce::Point<float> pt (a.getX() + t * a.getWidth(), a.getBottom() - u * a.getHeight());
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour (col::glow.withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::lime); g.strokePath (p, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // where the sweep is now
    float t = phase - 0.25f; t -= std::floor (t);
    const juce::Point<float> now (a.getX() + t * a.getWidth(), a.getBottom() - uL * a.getHeight());
    g.setColour (col::glow.withAlpha (0.5f)); g.fillEllipse (now.x - 11.0f, now.y - 11.0f, 22.0f, 22.0f);
    g.setColour (col::limeHi); g.fillEllipse (now.x - 6.0f, now.y - 6.0f, 12.0f, 12.0f);
}

void ExclaFlangerEditor::Screen::paintMod (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::Path p; p.addRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (juce::Colours::white); g.strokePath (p, juce::PathStrokeType (4.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff15200d), 0, r.getY(), juce::Colour (0xff1f2d13), 0, r.getBottom(), false));
    g.fillPath (p);
    g.setColour (juce::Colour (0xffb9bec4)); g.strokePath (p, juce::PathStrokeType (1.0f));
    const auto in = r.reduced (16.0f, 0.0f);
    const float x = in.getX() + 30.0f + uL * (in.getWidth() - 60.0f);
    const auto m = juce::Rectangle<float> (x - 28.0f, r.getCentreY() - 8.0f, 56.0f, 16.0f);
    g.setColour (col::glow.withAlpha (0.45f)); g.fillRoundedRectangle (m.expanded (8.0f, 5.0f), 12.0f);
    g.setGradientFill (juce::ColourGradient (col::limeHi, 0, m.getY(), col::lime, 0, m.getBottom(), false));
    g.fillRoundedRectangle (m, 8.0f);
}

void ExclaFlangerEditor::Screen::paintScope (juce::Graphics& g, juce::Rectangle<float> r)
{
    darkScreen (g, r, 16.0f);
    // the figure the two sweeps trace (left across, right up): a line in mono, a circle at 90 degrees
    const double off = (double) stereo / 360.0;
    std::array<juce::Point<float>, 96> curve;
    const auto c = r.getCentre();
    const float s = r.getHeight() * 0.62f;
    for (size_t i = 0; i < curve.size(); ++i)
    {
        const double t = (double) i / (double) curve.size();
        curve[i] = { c.x + (excla::flanger::lfoShape (wave, t) - 0.5f) * s, c.y - (excla::flanger::lfoShape (wave, t + off) - 0.5f) * s };
    }
    const juce::Point<float> now (c.x + (uL - 0.5f) * s, c.y - (uR - 0.5f) * s);
    const float pitch = 13.5f;
    const int cols = (int) ((r.getWidth() - 20.0f) / pitch), rows = (int) ((r.getHeight() - 14.0f) / pitch);
    const float x0 = c.x - (float) (cols - 1) * pitch * 0.5f, y0 = c.y - (float) (rows - 1) * pitch * 0.5f;
    for (int yi = 0; yi < rows; ++yi)
        for (int xi = 0; xi < cols; ++xi)
        {
            const juce::Point<float> d (x0 + (float) xi * pitch, y0 + (float) yi * pitch);
            float best = 1.0e9f;
            for (const auto& q : curve) best = juce::jmin (best, d.getDistanceSquaredFrom (q));
            const float lit = std::exp (-best / 40.0f), hot = std::exp (-d.getDistanceSquaredFrom (now) / 60.0f);
            const float v = juce::jmin (1.0f, 0.75f * lit + hot);
            g.setColour (juce::Colour (0xff2c3b1c).interpolatedWith (col::limeHi, v));
            const float rad = 3.2f + 1.0f * v;
            g.fillEllipse (d.x - rad, d.y - rad, 2.0f * rad, 2.0f * rad);
        }
}

//==============================================================================
void ExclaFlangerEditor::PeakReadout::push (float linear)
{
    const float db = juce::Decibels::gainToDecibels (linear, -200.0f);
    if (db >= held) { held = db; holdFrames = 60; repaint(); }
    else if (--holdFrames <= 0) { held = juce::jmax (-200.0f, held - 1.5f); if (held < -90.0f) held = -200.0f; repaint(); }
}

void ExclaFlangerEditor::PeakReadout::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (juce::Colour (0xff111214)); g.fillRoundedRectangle (r, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawRoundedRectangle (r.expanded (1.0f), 11.0f, 2.0f);
    draw::text (g, held <= -90.0f ? juce::String ("-Inf") : juce::String (held, 1), r, Fonts::inter (27.0f, 600), held > -0.05f ? juce::Colour (0xffff5a4e) : col::lime);
}

//==============================================================================
ExclaFlangerEditor::ExclaFlangerEditor (ExclaFlangerProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      mixPill (P (FlIDs::mix), 28.0f, kit::ParamPill::Style::Inset, 27.0f), fbPill (P (FlIDs::feedback), 28.0f, kit::ParamPill::Style::Inset, 27.0f),
      delayPill (P (FlIDs::delay), 28.0f, kit::ParamPill::Style::Inset, 27.0f), depthPill (P (FlIDs::depth), 28.0f, kit::ParamPill::Style::Inset, 27.0f),
      stereoPill (P (FlIDs::stereo), 28.0f, kit::ParamPill::Style::Inset, 27.0f), gainPill (P (FlIDs::gain), 27.0f, kit::ParamPill::Style::Dark, 10.0f),
      mixKnob (look()), fbKnob (look()), delayKnob (look()), depthKnob (look()), stereoKnob (look()),
      mixInvChip (P (FlIDs::mixInv), "", 20.0f, 18.0f), fbInvChip (P (FlIDs::fbInv), "", 20.0f, 18.0f), stopChip (P (FlIDs::stop), "Stop", 29.0f, 18.0f),
      filterBox (P (FlIDs::fType), P (FlIDs::fFreq)),
      filterLed (P (FlIDs::filterOn)), tapeLed (P (FlIDs::tape)), linkLed (P (FlIDs::link)),
      rateBox (P (FlIDs::rate), P (FlIDs::division), P (FlIDs::sync)),
      syncButton (P (FlIDs::sync)), waveBox (P (FlIDs::wave)),
      waveScreen (p, Screen::Kind::Wave), modScreen (p, Screen::Kind::Mod), scopeScreen (p, Screen::Kind::Scope)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    // pills first: the knobs sit over their left ends
    for (auto* c : std::initializer_list<juce::Component*> { &mixPill, &fbPill, &delayPill, &depthPill, &stereoPill, &mixKnob, &fbKnob, &delayKnob, &depthKnob,
                                                             &stereoKnob, &mixInvChip, &fbInvChip, &filterBox, &filterLed, &tapeLed, &linkLed, &rateBox,
                                                             &syncButton, &waveBox, &waveScreen, &modScreen, &stopChip, &scopeScreen, &gainFader, &gainPill,
                                                             &meterL, &meterR, &peakL, &peakR })
        canvas.addAndMakeVisible (c);

    auto attach = [this] (const char* id, juce::Slider& s, double reset)
    {
        attachments.push_back (std::make_unique<SA> (proc.apvts, id, s));
        s.setDoubleClickReturnValue (true, reset);
    };
    attach (FlIDs::mix, mixKnob, 50.0); attach (FlIDs::feedback, fbKnob, 50.0); attach (FlIDs::delay, delayKnob, 2.2);
    attach (FlIDs::depth, depthKnob, 100.0); attach (FlIDs::stereo, stereoKnob, 0.0); attach (FlIDs::gain, gainFader, 0.0);
    gainFader.slotWidth = 10.0f; gainFader.capW = 66.0f; gainFader.capH = 46.0f; gainFader.topPad = 23.0f; gainFader.bottomPad = 23.0f;

    auto intText = [] (float v) { return juce::String (juce::roundToInt (v)); };
    for (auto* pill : { &mixPill, &fbPill, &depthPill, &stereoPill }) { pill->textFor = intText; pill->fontWeight = 600; }
    delayPill.textFor = [] (float v) { return juce::String (v, v < 10.0f ? 1 : 0); };
    delayPill.fontWeight = 600;
    gainPill.textFor = [] (float v) { return juce::String (v, 1); };
    gainPill.textColour = col::lime;

    auto phaseIcon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        g.setColour (col::ink);
        g.drawEllipse (c.x - 13.0f, c.y - 13.0f, 26.0f, 26.0f, 3.0f);
        g.drawLine (c.x - 15.0f, c.y + 17.0f, c.x + 15.0f, c.y - 17.0f, 3.0f);
    };
    mixInvChip.icon = phaseIcon;
    fbInvChip.icon = phaseIcon;

    for (auto* m : { &meterL, &meterR })
    {
        m->segmented = true;
        m->corner = 12.0f;
        m->tube = juce::Colour (0xff1c2812);
    }

    // LINK: moving the rate or the depth moves the other the opposite way (the sweep's pitch change stays the same)
    lastDepth = depthKnob.getValue();
    rateBox.onManualRate = [this] (float oldHz, float newHz)
    {
        if (linking || proc.apvts.getRawParameterValue (FlIDs::link)->load() < 0.5f || oldHz <= 0.0f || std::abs (newHz - oldHz) < 1.0e-6f) return;
        linking = true;
        depthKnob.setValue (juce::jlimit (0.0, 100.0, depthKnob.getValue() * (double) oldHz / (double) newHz), juce::sendNotificationSync);
        lastDepth = depthKnob.getValue();
        linking = false;
    };
    depthKnob.onValueChange = [this]
    {
        const double v = depthKnob.getValue(), old = lastDepth;
        lastDepth = v;
        if (linking || ! depthKnob.isMouseButtonDown() || proc.apvts.getRawParameterValue (FlIDs::link)->load() < 0.5f
            || proc.apvts.getRawParameterValue (FlIDs::sync)->load() > 0.5f || v < 0.5 || old < 0.5) return;
        linking = true;
        auto& rp = P (FlIDs::rate);
        setNow (rp, juce::jlimit (0.01f, 10.0f, rp.convertFrom0to1 (rp.getValue()) * (float) (old / v)));
        linking = false;
    };

    mixKnob.setTooltip ("Mix: 0 is dry, 50 is equal dry and flanged (the deepest notches), 100 is the flanged signal alone");
    mixInvChip.setTooltip ("Mix phase: inverts the flanged signal (the notches move; with TAPE it cancels through zero)");
    fbKnob.setTooltip ("Feedback: sends the flanged signal back for a sharper, ringing sweep");
    fbInvChip.setTooltip ("Feedback phase: inverts the feedback for a hollow, metallic sound");
    filterBox.setTooltip ("Filter on the flanged signal: click the icon for low / high pass, drag the frequency, the arrow for a menu");
    filterLed.setTooltip ("Filter on / off");
    delayKnob.setTooltip ("Delay: the longest delay of the sweep (0.1 to 20 ms)");
    tapeLed.setTooltip ("Tape: two-machine tape flanging - the dry is delayed too and the sweep passes through it (through-zero)");
    rateBox.setTooltip ("Rate: drag or scroll; the arrow opens a menu. In sync mode, the sweep's length as a note value.");
    syncButton.setTooltip ("Sync: M = manual rate in Hz, H = locked to the host's tempo and position");
    depthKnob.setTooltip ("Depth: how far the sweep reaches (0 = no sweep)");
    linkLed.setTooltip ("Link: moving the rate or depth moves the other the opposite way, so the sweep keeps its flavour");
    waveBox.setTooltip ("Waveform of the sweep");
    stopChip.setTooltip ("Stop: freezes the sweep where it is");
    stereoKnob.setTooltip ("Stereo: offsets the right sweep from the left (0 = mono, 180 = opposite)");
    gainFader.setTooltip ("Output gain (-12 to +12 dB)");

    attachHeader (proc.apvts, FlIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 27.0f;
    guide.title = "EXCLA FLANGER";
    guide.subtitle = "TAPE FLANGER";
    guide.cardW = 1500.0f; guide.cardH = 640.0f; guide.headW = 230.0f;
    guide.lines = {
        "MIX  0 dry, 50 equal dry and flanged (deepest), 100 flanged only. The phase button inverts the flanged signal.",
        "FEEDBACK  Sends the flanged signal back for a sharper sweep; its phase button makes it hollow and metallic.",
        "DELAY / DEPTH  The longest delay of the sweep, and how far it reaches towards zero.",
        "TAPE  Two-machine tape flanging: the sweep passes through the dry - invert the mix for the deep through-zero jet.",
        "RATE / SYNC  M: a rate in Hz. H: a note value locked to your session. LINK keeps the sweep's flavour when you move either.",
        "STOP  Freezes the sweep. STEREO offsets the right side (0 mono, 180 opposite). FILTER thins or warms the flanged signal.",
        "TIPS  Shift-drag for fine moves. Double-click to reset. GAIN sets the output.",
    };

    layout();
    finishSetup (proc.uiScale, 0.3f, 1.0f);
}

ExclaFlangerEditor::~ExclaFlangerEditor() { stopTimer(); }

void ExclaFlangerEditor::layout()
{
    presetBar.setBounds (1500, 24, 408, 62);
    power.setBounds (1942, 14, 84, 84);
    gear.setBounds (2054, 18, 78, 78);
    // mix / feedback / filter
    mixPill.setBounds (180, 218, 126, 56); mixKnob.setBounds (92, 186, 120, 120); mixInvChip.setBounds (341, 214, 84, 64);
    fbPill.setBounds (180, 380, 126, 56); fbKnob.setBounds (92, 348, 120, 120); fbInvChip.setBounds (341, 376, 84, 64);
    filterBox.setBounds (68, 528, 236, 66); filterLed.setBounds (356, 536, 52, 52);
    // delay / rate / depth
    delayPill.setBounds (596, 218, 126, 56); delayKnob.setBounds (508, 186, 120, 120); tapeLed.setBounds (816, 220, 52, 52);
    rateBox.setBounds (500, 300, 224, 132); syncButton.setBounds (800, 364, 84, 66);
    depthPill.setBounds (596, 539, 126, 56); depthKnob.setBounds (508, 507, 120, 120); linkLed.setBounds (816, 541, 52, 52);
    // waveform / modulation / stereo
    waveBox.setBounds (956, 205, 254, 62); waveScreen.setBounds (1247, 162, 356, 140);
    modScreen.setBounds (955, 355, 500, 54); stopChip.setBounds (1470, 346, 144, 64);
    stereoPill.setBounds (1050, 535, 126, 56); stereoKnob.setBounds (962, 503, 120, 120); scopeScreen.setBounds (1207, 486, 402, 126);
    // gain / output
    gainFader.setBounds (1700, 205, 76, 320); gainPill.setBounds (1710, 551, 120, 56);
    meterL.setBounds (1933, 215, 58, 312); meterR.setBounds (2036, 215, 58, 312);
    peakL.setBounds (1901, 551, 104, 56); peakR.setBounds (2021, 551, 104, 56);
}

void ExclaFlangerEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    // lime along the bottom corners, under the main card
    g.setColour (col::glow.withAlpha (0.3f));
    g.fillRoundedRectangle (10.0f, 626.0f, 360.0f, 74.0f, 30.0f); g.fillRoundedRectangle (1814.0f, 626.0f, 348.0f, 74.0f, 30.0f);
    g.setColour (col::lime);
    g.fillRoundedRectangle (14.0f, 630.0f, 352.0f, 66.0f, 28.0f); g.fillRoundedRectangle (1820.0f, 630.0f, 340.0f, 66.0f, 28.0f);
    kit::card (g, { 12.0f, 10.0f, 2148.0f, 98.0f }, 46.0f);
    kit::lockup (g, 95.0f, 62.0f, 165.0f, "EXCLA FLANGER");
    kit::card (g, { 12.0f, 116.0f, 2148.0f, 560.0f }, 40.0f);
    for (auto r : { juce::Rectangle<float> (38.0f, 134.0f, 416.0f, 512.0f), juce::Rectangle<float> (478.0f, 134.0f, 432.0f, 512.0f),
                    juce::Rectangle<float> (932.0f, 134.0f, 714.0f, 512.0f), juce::Rectangle<float> (1668.0f, 134.0f, 478.0f, 512.0f) })
    {
        g.setColour (juce::Colour (0xffeef0f2)); g.fillRoundedRectangle (r, 26.0f);
        g.setColour (juce::Colours::white); g.drawRoundedRectangle (r.reduced (0.5f), 26.0f, 1.5f);
        g.setColour (juce::Colour (0xffd7dbdf)); g.drawRoundedRectangle (r.expanded (0.5f), 26.5f, 1.0f);
    }
    kit::hDivider (g, 952.0f, 1626.0f, 441.0f);
    const auto f = label();
    draw::textAt (g, "Mix", 70.0f, 182.0f, f, col::ink);
    draw::textAt (g, "Feedback", 70.0f, 344.0f, f, col::ink);
    draw::textAt (g, "Type / Freq", 70.0f, 508.0f, f, col::ink);
    kit::centred (g, "On / Off", 382.0f, 508.0f, f);
    draw::textAt (g, "Delay", 505.0f, 182.0f, f, col::ink);
    kit::centred (g, "Tape", 842.0f, 182.0f, f);
    kit::centred (g, "Sync", 842.0f, 342.0f, f);
    draw::textAt (g, "Depth", 505.0f, 506.0f, f, col::ink);
    kit::centred (g, "Link", 842.0f, 506.0f, f);
    draw::textAt (g, "Waveform", 960.0f, 188.0f, f, col::ink);
    draw::textAt (g, "Modulation", 960.0f, 338.0f, f, col::ink);
    draw::textAt (g, "Stereo", 960.0f, 498.0f, f, col::ink);
    draw::textAt (g, "Gain", 1705.0f, 182.0f, f, col::ink);
    kit::centred (g, "Output", 2012.0f, 182.0f, f);
    // the rate-depth link bracket
    {
        juce::Path b; b.startNewSubPath (746.0f, 397.0f); b.lineTo (765.0f, 397.0f); b.lineTo (765.0f, 567.0f); b.lineTo (746.0f, 567.0f);
        g.setColour (col::ink); g.strokePath (b, juce::PathStrokeType (2.2f));
    }
    // the gain scale
    const auto sf = Fonts::inter (27.0f, 500);
    for (auto [t, y] : { std::pair<const char*, float> { "12", 228.0f }, { "0", 365.0f }, { "-12", 502.0f } })
    {
        g.setColour (col::ink); g.fillRect (1784.0f, y - 1.0f, 14.0f, 2.0f);
        draw::textAt (g, t, 1808.0f, y + 10.0f, sf, col::ink);
    }
    kit::vDivider (g, 1878.0f, 215.0f, 605.0f);
}

void ExclaFlangerEditor::timerCallback()
{
    const float l = proc.outPeak[0].exchange (0.0f), r = proc.outPeak[1].exchange (0.0f);
    meterL.setLevel (l); meterR.setLevel (r);
    peakL.push (l); peakR.push (r);
    waveScreen.refresh(); modScreen.refresh(); scopeScreen.refresh();
    refreshPresetName (proc.getPresetIndex());
}
