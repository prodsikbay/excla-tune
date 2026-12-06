#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kDeg = juce::MathConstants<float>::pi / 180.0f;
    const juce::String degree (juce::CharPointer_UTF8 ("\xc2\xb0"));
    const char* factorNames[] = { "0.25", "0.33", "0.50", "0.67", "1.00", "1.25", "1.33", "2.00", "2.67", "3.00", "4.00", "5.33", "6.00",
                                  "8.00", "10.0", "10.7", "16.0", "100" };

    juce::Font titleFont() { return Fonts::inter (31.0f, 800); }
    juce::Font labelFont() { return Fonts::inter (22.0f, 800); }

    kit::KnobLook knobLook()
    {
        kit::KnobLook l;
        l.brushed = false;
        l.discScale = 0.86f;
        l.ringScale = 0.95f;
        l.pointerFrom = 0.5f;
        l.pointerTo = 0.86f;
        l.pointerWidth = 4.0f;
        l.arcWidth = 7.0f;
        l.track = juce::Colour (0xffdfe2e5);
        return l;
    }

    void wavePath (juce::Graphics& g, juce::Rectangle<float> r, int shape, juce::Colour c, float stroke)
    {
        juce::Path p;
        const int n = 80;
        for (int i = 0; i <= n; ++i)
        {
            const double t = (double) i / n;
            const float v = excla::movement::waveAt (shape, t);
            const float x = r.getX() + r.getWidth() * (float) t, y = r.getCentreY() - v * r.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (c.withAlpha (0.3f)); g.strokePath (p, juce::PathStrokeType (stroke * 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void downTriangle (juce::Graphics& g, float cx, float cy, float w = 18.0f)
    {
        juce::Path t; t.addTriangle (cx - w * 0.5f, cy - w * 0.32f, cx + w * 0.5f, cy - w * 0.32f, cx, cy + w * 0.4f);
        g.setColour (col::ink); g.fillPath (t);
    }

    void raisedPill (juce::Graphics& g, juce::Rectangle<float> r, float corner)
    {
        juce::Path p; p.addRoundedRectangle (r, corner);
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 6, { 0, 2 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffeceef1), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
    }
}

//==============================================================================
ExclaMovementEditor::Dial::Dial (juce::RangedAudioParameter& c, juce::RangedAudioParameter& r, juce::RangedAudioParameter& on)
    : centre (c), range (r), onParam (on),
      cAtt (c, [this] (float) { repaint(); }), rAtt (r, [this] (float) { repaint(); }), oAtt (on, [this] (float) { repaint(); })
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ExclaMovementEditor::Dial::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 12.0f;
    const bool on = onParam.getValue() > 0.5f;
    const float ctr = centre.convertFrom0to1 (centre.getValue()), rng = range.convertFrom0to1 (range.getValue());
    const float a0 = (ctr - 0.5f * rng) * kDeg, a1 = (ctr + 0.5f * rng) * kDeg;

    juce::Path sphere; sphere.addEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 26, { 0, 12 }).drawForPath (g, sphere);
    // rim ring: grey track with the swept range in lime
    {
        const float rr = R + 6.0f;
        juce::Path track; track.addCentredArc (c.x, c.y, rr, rr, 0.0f, 0.0f, juce::MathConstants<float>::twoPi, true);
        g.setColour (juce::Colour (0xffd5d8dc)); g.strokePath (track, juce::PathStrokeType (7.0f));
        if (on && rng > 0.5f)
        {
            juce::Path arc; arc.addCentredArc (c.x, c.y, rr, rr, 0.0f, a0, rng >= 359.5f ? a0 + juce::MathConstants<float>::twoPi : a1, true);
            g.setColour (col::glow.withAlpha (0.35f)); g.strokePath (arc, juce::PathStrokeType (14.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (col::lime); g.strokePath (arc, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    // the sphere
    {
        juce::ColourGradient body (juce::Colours::white, c.x - R * 0.35f, c.y - R * 0.45f, juce::Colour (0xffcdd1d6), c.x + R * 0.8f, c.y + R * 0.9f, true);
        body.addColour (0.55, juce::Colour (0xfff0f1f3));
        g.setGradientFill (body); g.fillPath (sphere);
    }
    g.saveState();
    g.reduceClipRegion (sphere);
    if (rng > 0.5f)
    {
        juce::Path wedge;
        if (rng >= 359.5f) wedge.addEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
        else wedge.addPieSegment (c.x - R, c.y - R, 2 * R, 2 * R, a0, a1, 0.0f);
        const auto top = on ? col::limeHi : juce::Colour (0xffd9dcdf), bottom = on ? col::lime : juce::Colour (0xffc4c8cd);
        g.setGradientFill (juce::ColourGradient (top.withAlpha (0.95f), c.x, c.y - R, bottom.withAlpha (0.9f), c.x, c.y + R * 0.2f, false));
        g.fillPath (wedge);
    }
    // the wedge's edges run through the centre, making the cross of the design
    g.setColour (juce::Colour (0xffaab0b6).withAlpha (0.8f));
    for (float a : { a0, a1 })
        g.drawLine ({ c.getPointOnCircumference (R, a), c.getPointOnCircumference (R, a + juce::MathConstants<float>::pi) }, 1.3f);
    // gloss
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.55f), c.x - R * 0.2f, c.y - R, juce::Colours::white.withAlpha (0.0f), c.x, c.y - R * 0.1f, false));
    g.fillEllipse (c.x - R * 0.72f, c.y - R * 0.95f, R * 1.44f, R * 0.95f);
    // the sound's position, drawn over the gloss so it stays readable
    if (on)
    {
        const auto tip = c.getPointOnCircumference (R - 2.0f, angle * kDeg);
        g.setColour (juce::Colour (0xff5d6640).withAlpha (0.35f)); g.drawLine ({ c, tip }, 6.5f);
        g.setColour (juce::Colours::white); g.drawLine ({ c, tip }, 3.5f);
        g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (c));
    }
    g.restoreState();
    g.setColour (juce::Colours::white.withAlpha (0.9f)); g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 1.5f);
}

void ExclaMovementEditor::Dial::setFrom (juce::Point<float> p)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float a = std::atan2 (p.x - c.x, c.y - p.y) / kDeg;
    cAtt.setValueAsPartOfGesture (std::round (a));
}
void ExclaMovementEditor::Dial::mouseDown (const juce::MouseEvent& e) { cAtt.beginGesture(); setFrom (e.position); }
void ExclaMovementEditor::Dial::mouseDrag (const juce::MouseEvent& e) { setFrom (e.position); }
void ExclaMovementEditor::Dial::mouseUp (const juce::MouseEvent&) { cAtt.endGesture(); }

//==============================================================================
ExclaMovementEditor::DropPill::DropPill (juce::RangedAudioParameter& p, juce::StringArray shownNames, bool waveformDisplay)
    : param (p), att (p, [this] (float v) { current = juce::roundToInt (v); repaint(); }), names (std::move (shownNames)), waveform (waveformDisplay)
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ExclaMovementEditor::DropPill::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    raisedPill (g, r, waveform ? 18.0f : r.getHeight() * 0.5f);
    if (waveform)
    {
        downTriangle (g, r.getX() + 31.0f, r.getCentreY());
        const auto screen = juce::Rectangle<float> (r.getX() + 62.0f, r.getY() + 4.0f, r.getWidth() - 70.0f, r.getHeight() - 8.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d2410), 0, screen.getY(), juce::Colour (0xff0c0f07), 0, screen.getBottom(), false));
        g.fillRoundedRectangle (screen, 12.0f);
        wavePath (g, screen.reduced (22.0f, 15.0f), current, col::lime, 5.0f);
    }
    else
    {
        downTriangle (g, r.getX() + 37.0f, r.getCentreY());
        const auto t = juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) + names[current];
        draw::text (g, t, r.withLeft (r.getX() + 60.0f).withTrimmedRight (14.0f), Fonts::inter (22.0f, 700), col::ink);
    }
}

void ExclaMovementEditor::DropPill::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    juce::PopupMenu m;
    auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&param);
    const auto items = choice != nullptr ? choice->choices : names;
    for (int i = 0; i < items.size(); ++i)
        m.addItem (i + 1, waveform ? items[i] : juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) + names[i], true, i == current);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                     [safe = juce::Component::SafePointer<DropPill> (this)] (int r)
                     { if (safe != nullptr && r > 0) safe->att.setValueAsCompleteGesture ((float) (r - 1)); });
}

//==============================================================================
ExclaMovementEditor::BpmPill::BpmPill (juce::RangedAudioParameter& hz, juce::RangedAudioParameter& sync, ExclaMovementProcessor& p)
    : hzParam (hz), syncParam (sync), proc (p), att (hz, [this] (float) { refresh(); })
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void ExclaMovementEditor::BpmPill::refresh()
{
    const double bpm = synced() ? proc.hostBpm.load() : 60.0 * hzParam.convertFrom0to1 (hzParam.getValue()) * factor();
    const auto t = juce::String (bpm, 1);
    if (t != shown) { shown = t; repaint(); }
}

void ExclaMovementEditor::BpmPill::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    raisedPill (g, r, r.getHeight() * 0.5f);
    if (editor == nullptr) draw::text (g, shown, r, Fonts::inter (22.0f, 700), synced() ? col::inkMuted : col::ink);
}

void ExclaMovementEditor::BpmPill::mouseDown (const juce::MouseEvent&)
{
    if (synced()) return;
    dragging = true; startNorm = hzParam.getValue(); att.beginGesture();
}
void ExclaMovementEditor::BpmPill::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float span = e.mods.isShiftDown() ? 1300.0f : 260.0f;
    att.setValueAsPartOfGesture (hzParam.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, startNorm - (float) e.getDistanceFromDragStartY() / span)));
}
void ExclaMovementEditor::BpmPill::mouseUp (const juce::MouseEvent&) { if (dragging) att.endGesture(); dragging = false; }
void ExclaMovementEditor::BpmPill::mouseDoubleClick (const juce::MouseEvent&)
{
    if (synced()) return;
    dragging = false;
    editor = std::make_unique<juce::TextEditor>();
    editor->setJustification (juce::Justification::centred);
    editor->setFont (Fonts::inter (20.0f, 700));
    editor->setText (shown, false);
    editor->selectAll();
    // (the SafePointer is made here, outside any lambda: MSVC mis-reads 'this' in a nested init-capture)
    auto close = [safe = juce::Component::SafePointer<BpmPill> (this)] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->editor.reset(); safe->repaint(); } }); };
    editor->onReturnKey = [this, close]
    {
        const float bpm = editor->getText().retainCharacters ("0123456789.").getFloatValue();
        if (bpm > 0.0f) att.setValueAsCompleteGesture (juce::jlimit (hzParam.getNormalisableRange().start, hzParam.getNormalisableRange().end, (float) (bpm / 60.0 / factor())));
        close();
    };
    editor->onEscapeKey = close;
    editor->onFocusLost = close;
    addAndMakeVisible (*editor);
    editor->setBounds (getLocalBounds().reduced (3));
    editor->grabKeyboardFocus();
}

void ExclaMovementEditor::ValueText::paint (juce::Graphics& g)
{
    draw::text (g, param.getCurrentValueAsText(), getLocalBounds().toFloat(), Fonts::inter (size, w), col::ink);
}

void ExclaMovementEditor::PeakPill::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    raisedPill (g, r, r.getHeight() * 0.5f);
    const auto t = peakDb < -120.0f ? juce::String ("-Inf") : juce::String (peakDb, 1);
    draw::text (g, t, r, Fonts::inter (21.0f, 700), peakDb > -0.05f ? juce::Colour (0xffd8141a) : col::ink);
}

void ExclaMovementEditor::PanStrip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d2410), 0, r.getY(), juce::Colour (0xff0c0f07), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    const float x0 = r.getX() + 42.0f, x1 = r.getRight() - 42.0f, cy = r.getCentreY();
    // the track, its centre mark and L / R
    g.setColour (col::lime.withAlpha (0.22f)); g.fillRoundedRectangle (x0, cy - 2.0f, x1 - x0, 4.0f, 2.0f);
    g.fillRect (0.5f * (x0 + x1) - 1.0f, cy - 9.0f, 2.0f, 18.0f);
    const auto f = Fonts::inter (17.0f, 800);
    draw::text (g, "L", { r.getX() + 6.0f, r.getY(), 24.0f, r.getHeight() }, f, col::lime.withAlpha (0.8f));
    draw::text (g, "R", { r.getRight() - 30.0f, r.getY(), 24.0f, r.getHeight() }, f, col::lime.withAlpha (0.8f));
    // the sound's position
    const float x = x0 + (juce::jlimit (-1.0f, 1.0f, pos) + 1.0f) * 0.5f * (x1 - x0);
    const auto c = active ? col::limeHi : juce::Colour (0xff6d7560);
    if (active)
    {
        g.setColour (col::lime.withAlpha (0.55f));
        g.fillRoundedRectangle (juce::jmin (x, 0.5f * (x0 + x1)), cy - 2.0f, std::abs (x - 0.5f * (x0 + x1)), 4.0f, 2.0f);
        g.setColour (col::glow.withAlpha (0.35f)); g.fillEllipse (x - 14.0f, cy - 14.0f, 28.0f, 28.0f);
    }
    g.setColour (c); g.fillEllipse (x - 8.0f, cy - 8.0f, 16.0f, 16.0f);
}

void ExclaMovementEditor::HMeter::setLevel (float linearPeak)
{
    const float db = juce::Decibels::gainToDecibels (linearPeak, -100.0f);
    display = juce::jmax (db, display - 1.2f);
    const float inner = (float) getWidth() - 6.0f;
    const float w = juce::jlimit (0.0f, inner, (display + 48.0f) / 48.0f * inner);
    if (std::abs (w - shownW) > 0.4f) { shownW = w; repaint(); }
}

void ExclaMovementEditor::HMeter::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc8ccd1), 0, 0, juce::Colour (0xfff7f8f9), 0, r.getHeight(), false));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    const auto t = r.reduced (3.0f);
    g.setColour (juce::Colour (0xff3a3f2c)); g.fillRoundedRectangle (t, t.getHeight() * 0.5f);
    if (shownW > 1.0f)
    {
        const auto bar = t.withWidth (juce::jmax (t.getHeight(), shownW)).reduced (1.5f);
        g.setGradientFill (juce::ColourGradient (col::lime, bar.getX(), 0, col::limeHi, bar.getRight(), 0, false));
        g.fillRoundedRectangle (bar, bar.getHeight() * 0.5f);
    }
}

//==============================================================================
ExclaMovementEditor::ExclaMovementEditor (ExclaMovementProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      centreKnob (knobLook()), rangeKnob (knobLook()), gainKnob (knobLook()), mixKnob (knobLook()), panKnob (knobLook()),
      syncSeg (P (MvIDs::sync), { "MANUAL", "SYNC" }, 21.0f),
      amSeg (P (MvIDs::amOn), { "ON", "OFF" }, 21.0f, { 1, 0 }),
      fmSeg (P (MvIDs::fmOn), { "ON", "OFF" }, 21.0f, { 1, 0 }),
      panSeg (P (MvIDs::panOn), { "ON", "OFF" }, 20.0f, { 1, 0 }),
      hzPill (P (MvIDs::hz), 22.0f, kit::ParamPill::Style::Raised, 23.0f),
      amPhase (P (MvIDs::amPhase), 22.0f, kit::ParamPill::Style::Raised, 24.0f),
      fmPhase (P (MvIDs::fmPhase), 22.0f, kit::ParamPill::Style::Raised, 24.0f),
      panPhase (P (MvIDs::panPhase), 22.0f, kit::ParamPill::Style::Raised, 23.0f),
      link (P (MvIDs::rotOn), "", 16.0f, 19.0f),
      factorPill (P (MvIDs::factor), juce::StringArray (factorNames, 18), false),
      wavePill (P (MvIDs::wave), {}, true),
      bpmPill (P (MvIDs::hz), P (MvIDs::sync), p),
      dial (P (MvIDs::center), P (MvIDs::range), P (MvIDs::rotOn)),
      centreText (P (MvIDs::center), 22.0f, 800), rangeText (P (MvIDs::range), 22.0f, 800),
      gainText (P (MvIDs::gain), 21.0f, 700), mixText (P (MvIDs::mix), 21.0f, 700), panText (P (MvIDs::panDepth), 21.0f, 700)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    for (auto* c : std::initializer_list<juce::Component*> { &centreKnob, &rangeKnob, &gainKnob, &mixKnob, &panKnob, &amFader, &fmFader, &syncSeg, &amSeg,
                                                             &fmSeg, &panSeg, &hzPill, &amPhase, &fmPhase, &panPhase, &link, &factorPill, &wavePill,
                                                             &bpmPill, &dial, &centreText, &rangeText, &gainText, &mixText, &panText, &panStrip,
                                                             &meterL, &meterR, &peakL, &peakR })
        canvas.addAndMakeVisible (c);

    auto attach = [this] (const char* id, juce::Slider& s) { attachments.push_back (std::make_unique<SA> (proc.apvts, id, s)); };
    attach (MvIDs::center, centreKnob); attach (MvIDs::range, rangeKnob); attach (MvIDs::gain, gainKnob); attach (MvIDs::mix, mixKnob);
    attach (MvIDs::amDepth, amFader); attach (MvIDs::fmDepth, fmFader); attach (MvIDs::panDepth, panKnob);
    panKnob.setDoubleClickReturnValue (true, 70.0);
    centreKnob.setDoubleClickReturnValue (true, 0.0); rangeKnob.setDoubleClickReturnValue (true, 90.0);
    gainKnob.setDoubleClickReturnValue (true, 0.0); mixKnob.setDoubleClickReturnValue (true, 100.0);
    for (auto* f : { &amFader, &fmFader })
    {
        f->litBelow = true; f->lightSlot = true; f->slotWidth = 31.0f;
        f->capW = 67.0f; f->capH = 43.0f; f->topPad = 34.0f; f->bottomPad = 34.0f;
        f->setDoubleClickReturnValue (true, 50.0);
    }
    for (auto* s : { &syncSeg, &amSeg, &fmSeg }) s->radius = 23.0f;
    panSeg.radius = 21.0f;
    hzPill.textFor = [] (float v) { return juce::String (v, v < 10.0f ? 2 : 1); };
    link.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        g.setColour (col::ink);
        g.drawRoundedRectangle (c.x - 19.0f, c.y - 7.0f, 22.0f, 14.0f, 7.0f, 3.2f);
        g.drawRoundedRectangle (c.x - 3.0f, c.y - 7.0f, 22.0f, 14.0f, 7.0f, 3.2f);
        g.fillRect (c.x - 7.0f, c.y - 1.6f, 14.0f, 3.2f);
    };

    syncSeg.setTooltip ("MANUAL: the rate in Hz. SYNC: locked to the host tempo; the multiplier is cycles per beat.");
    hzPill.setTooltip ("LFO rate in Hz (MANUAL). Drag, scroll or double-click to type.");
    factorPill.setTooltip ("Rate multiplier (x100 takes the LFO to audio rate)");
    bpmPill.setTooltip ("The rate in beats per minute (MANUAL, drag or double-click to type) or the host tempo (SYNC)");
    wavePill.setTooltip ("LFO waveform: sine, triangle, saw up, saw down or square");
    amFader.setTooltip ("AM depth (tremolo): 50 % halves the level at the LFO's low point, 100 % reaches silence");
    fmFader.setTooltip ("FM depth (vibrato): 100 % is about a semitone each way");
    amSeg.setTooltip ("AM on / off"); fmSeg.setTooltip ("FM on / off");
    amPhase.setTooltip ("AM phase: where in the LFO cycle the tremolo peaks (rotation is the 0 reference)");
    fmPhase.setTooltip ("FM phase: where in the LFO cycle the vibrato peaks");
    dial.setTooltip ("Rotation: the lime wedge is the sweep, the white needle the sound's position. Drag to turn the centre.");
    centreKnob.setTooltip ("Rotation centre: 0 = front, +90 = right, -90 = left, 180 = behind");
    rangeKnob.setTooltip ("Rotation range: how far the sound sweeps around the centre (0 to 360 degrees)");
    link.setTooltip ("Rotation on / off (linked to the LFO)");
    panSeg.setTooltip ("Auto-pan on / off");
    panKnob.setTooltip ("Pan depth: 100 % swings the sound from hard left to hard right, 50 % half way. Double-click to reset.");
    panPhase.setTooltip ("Pan phase: where in the LFO cycle the pan reaches the right (rotation is the 0 reference)");
    panStrip.setTooltip ("Where the sound is between left and right right now (pan and rotation together)");
    gainKnob.setTooltip ("Output gain, -12 to +12 dB");
    mixKnob.setTooltip ("Mix: dry (0 %) to fully modulated (100 %)");
    peakL.setTooltip ("Peak level (click to reset)"); peakR.setTooltip ("Peak level (click to reset)");

    attachHeader (proc.apvts, MvIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 24.0f;
    guide.title = "EXCLA MOVEMENT";
    guide.subtitle = "AM / FM / ROTATION / PAN MODULATOR";
    guide.cardW = 1300.0f; guide.cardH = 760.0f; guide.headW = 190.0f;
    guide.lines = {
        "LFO  One LFO drives all four: HZ x the multiplier (MANUAL) or the host tempo (SYNC: the multiplier is cycles per beat).",
        "WAVEFORM  Sine, triangle, saw up, saw down or square (with softened edges).",
        "AM  Tremolo. DEPTH 50 % halves the level at the low point; 100 % chops to silence.",
        "FM  Vibrato. DEPTH 100 % is about a semitone each way (less at very slow rates).",
        "ROTATION  The sound circles the listener: CENTER sets where (0 front, 90 right, -90 left, 180 behind), RANGE how far it sweeps.",
        "PAN  Auto-pan: DEPTH 100 % swings hard left to hard right, 50 % half way. It adds to the rotation; the strip shows where the sound is.",
        "PHASE  Where AM, FM and PAN peak in the LFO cycle, relative to the rotation (0 degrees).",
        "LINK  Switches the rotation on and off. Drag the sphere to turn the centre.",
        "OUTPUT  GAIN and MIX (dry to modulated). The readouts under the meters hold the peak; click to reset.",
        "TIPS  Shift-drag for fine moves. Double-click a control to reset it.",
    };

    layout();
    finishSetup (proc.uiScale, 0.35f, 1.0f);
}

ExclaMovementEditor::~ExclaMovementEditor() { stopTimer(); }

void ExclaMovementEditor::layout()
{
    presetBar.setBounds (1137, 20, 370, 57);
    power.setBounds (1568, 20, 72, 57);
    gear.setBounds (1664, 20, 71, 57);

    syncSeg.setBounds (66, 265, 267, 47);
    hzPill.setBounds (184, 356, 149, 46);
    factorPill.setBounds (147, 437, 187, 47);
    bpmPill.setBounds (184, 517, 149, 46);
    wavePill.setBounds (66, 723, 267, 74);

    amFader.setBounds (480, 205, 70, 386);
    fmFader.setBounds (1223, 205, 70, 386);
    amSeg.setBounds (417, 657, 181, 46);
    fmSeg.setBounds (1176, 657, 181, 46);
    amPhase.setBounds (444, 773, 127, 48);
    fmPhase.setBounds (1203, 773, 127, 48);

    dial.setBounds (652, 163, 468, 468);
    auto knobAt = [] (juce::Component& k, float cx, float cy, float half)
    { k.setBounds (juce::Rectangle<float> (cx - half, cy - half, 2 * half, 2 * half).toNearestInt()); };
    knobAt (centreKnob, 725, 747, 64);
    knobAt (rangeKnob, 1045, 747, 64);
    link.setBounds (846, 731, 81, 39);
    centreText.setBounds (667, 816, 120, 28);
    rangeText.setBounds (986, 816, 120, 28);

    knobAt (gainKnob, 1503, 292, 56);
    knobAt (mixKnob, 1661, 292, 56);
    gainText.setBounds (1442, 352, 120, 26);
    mixText.setBounds (1601, 352, 120, 26);

    panSeg.setBounds (1577, 428, 143, 42);
    panStrip.setBounds (1440, 486, 281, 44);
    knobAt (panKnob, 1503, 628, 50);
    panText.setBounds (1443, 682, 120, 26);
    panPhase.setBounds (1600, 606, 122, 46);

    meterL.setBounds (1470, 752, 158, 26);
    meterR.setBounds (1470, 794, 158, 26);
    peakL.setBounds (1640, 747, 82, 36);
    peakR.setBounds (1640, 789, 82, 36);
}

void ExclaMovementEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    kit::card (g, { 8.0f, 4.0f, 1758.0f, 92.0f }, 44.0f);
    kit::lockup (g, 75.0f, 49.0f, 180.0f, "EXCLA MOVEMENT");
    kit::card (g, { 18.0f, 120.0f, 354.0f, 745.0f }, 40.0f);
    kit::card (g, { 383.0f, 112.0f, 1002.0f, 756.0f }, 40.0f);
    kit::card (g, { 1400.0f, 120.0f, 355.0f, 745.0f }, 40.0f);

    const auto ft = titleFont(), fl = labelFont();
    auto centredAt = [&g] (const juce::String& t, float cx, float baseline, const juce::Font& f, juce::Colour c = col::ink)
    { kit::centred (g, t, cx, baseline, f, c); };

    // tempo and waveform
    draw::textAt (g, "TEMPO", 66.0f, 180.0f, ft, col::ink);
    draw::textAt (g, "SYNC", 66.0f, 247.0f, fl, col::ink);
    draw::textAt (g, "HZ", 66.0f, 388.0f, fl, col::ink);
    draw::textAt (g, "BPM", 66.0f, 548.0f, fl, col::ink);
    kit::hDivider (g, 66.0f, 333.0f, 604.0f);
    draw::textAt (g, "WAVEFORM", 66.0f, 685.0f, ft, col::ink);

    // AM / rotation / FM
    centredAt ("AM DEPTH", 522.0f, 175.0f, Fonts::inter (27.0f, 800));
    centredAt ("PHASE", 507.0f, 755.0f, fl);
    centredAt ("ROTATION", 886.0f, 152.0f, Fonts::inter (27.0f, 800));
    centredAt ("FM DEPTH", 1250.0f, 175.0f, Fonts::inter (27.0f, 800));
    centredAt ("PHASE", 1265.0f, 755.0f, fl);
    centredAt ("CENTER", 725.0f, 663.0f, fl);
    centredAt ("RANGE", 1043.0f, 663.0f, fl);
    const auto fs = Fonts::inter (22.0f, 600);
    centredAt ("-180" + degree, 655.0f, 836.0f, fs);
    centredAt ("180" + degree, 799.0f, 836.0f, fs);
    centredAt ("0" + degree, 976.0f, 836.0f, fs);
    centredAt ("360" + degree, 1119.0f, 836.0f, fs);

    // output
    draw::textAt (g, "OUTPUT", 1441.0f, 180.0f, ft, col::ink);
    centredAt ("GAIN", 1502.0f, 229.0f, fl);
    centredAt ("MIX", 1659.0f, 229.0f, fl);
    kit::hDivider (g, 1440.0f, 1720.0f, 400.0f);
    // pan
    draw::textAt (g, "PAN", 1441.0f, 460.0f, ft, col::ink);
    centredAt ("DEPTH", 1503.0f, 567.0f, fl);
    centredAt ("PHASE", 1661.0f, 590.0f, fl);
    kit::hDivider (g, 1440.0f, 1720.0f, 725.0f);
    draw::textAt (g, "L", 1444.0f, 773.0f, fl, col::ink);
    draw::textAt (g, "R", 1444.0f, 815.0f, fl, col::ink);
}

void ExclaMovementEditor::timerCallback()
{
    dial.setAngle (proc.rotationAngle.load());
    panStrip.set (proc.panPosition.load(), P (MvIDs::panOn).getValue() > 0.5f || P (MvIDs::rotOn).getValue() > 0.5f);
    bpmPill.refresh();
    float lv[2];
    for (int c = 0; c < 2; ++c) lv[c] = proc.outPeak[(size_t) c].exchange (0.0f);
    meterL.setLevel (lv[0]); meterR.setLevel (lv[1]);
    for (int c = 0; c < 2; ++c)
    {
        auto& pk = c == 0 ? peakL : peakR;
        const float db = juce::Decibels::gainToDecibels (lv[c], -200.0f);
        if (db > pk.peakDb + 0.05f) { pk.peakDb = db; pk.repaint(); }
    }
    refreshPresetName (proc.getPresetIndex());
}
