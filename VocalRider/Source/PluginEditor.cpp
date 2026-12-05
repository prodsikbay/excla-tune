#include "PluginEditor.h"

using namespace ui;

namespace
{
    kit::KnobLook look()
    {
        kit::KnobLook l;
        l.brushed = false;
        l.discScale = 0.66f;
        l.ringScale = 0.78f;
        l.pointerFrom = 0.45f;
        l.pointerTo = 0.92f;
        l.pointerWidth = 6.0f;
        l.arcWidth = 8.0f;
        l.track = juce::Colour (0xffd5d9de);
        return l;
    }

    juce::String oneDecimal (float v) { return juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1); }

    // a dark readout pill with a light rim
    void darkPill (juce::Graphics& g, juce::Rectangle<float> r)
    {
        juce::Path p; p.addRoundedRectangle (r, 12.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.2f), 10, { 0, 3 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffd5d9de), 0, r.getBottom(), false));
        g.fillPath (p);
        const auto in = r.reduced (3.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff24272b), 0, in.getY(), juce::Colour (0xff0d0e10), 0, in.getBottom(), false));
        g.fillRoundedRectangle (in, 9.0f);
    }

    // a white ribbed fader cap with its lime line through the middle
    void ribbedCap (juce::Graphics& g, juce::Rectangle<float> cap)
    {
        juce::Path p; p.addRoundedRectangle (cap, 8.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.32f), 16, { 0, 7 }).drawForPath (g, p);
        juce::ColourGradient body (juce::Colour (0xffd0d5da), cap.getX(), 0, juce::Colour (0xffc7ccd2), cap.getRight(), 0, false);
        body.addColour (0.12, juce::Colours::white);
        body.addColour (0.6, juce::Colour (0xfff3f4f6));
        body.addColour (0.9, juce::Colour (0xffe1e4e8));
        g.setGradientFill (body); g.fillPath (p);
        const float cy = cap.getCentreY();
        const int ribs = juce::jmax (3, (int) (cap.getHeight() / 17.0f));
        for (int i = 1; i < ribs; ++i)
        {
            const float ry = cap.getY() + (float) i * cap.getHeight() / (float) ribs;
            if (std::abs (ry - cy) < 8.0f) continue;
            g.setColour (juce::Colours::black.withAlpha (0.11f)); g.fillRect (cap.getX() + 4.0f, ry, cap.getWidth() - 8.0f, 1.8f);
            g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (cap.getX() + 4.0f, ry + 1.8f, cap.getWidth() - 8.0f, 1.3f);
        }
        g.setColour (juce::Colour (0xffa9afb6)); g.strokePath (p, juce::PathStrokeType (1.1f));
        g.setColour (col::glow.withAlpha (0.45f)); g.fillRoundedRectangle (cap.getX() + 2.0f, cy - 6.0f, cap.getWidth() - 4.0f, 12.0f, 6.0f);
        g.setColour (col::lime); g.fillRect (cap.getX() + 2.0f, cy - 2.5f, cap.getWidth() - 4.0f, 5.0f);
        g.setColour (col::limeHi); g.fillRect (cap.getX() + 4.0f, cy - 0.8f, cap.getWidth() - 8.0f, 1.4f);
    }
}

//==============================================================================
ExclaVocalRiderEditor::TargetBar::TargetBar (juce::RangedAudioParameter& p)
    : param (p), att (p, [this] (float) { repaint(); })
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

void ExclaVocalRiderEditor::TargetBar::paint (juce::Graphics& g)
{
    const auto t = track();
    juce::Path rim; rim.addRoundedRectangle (t.expanded (5.0f), 12.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, t.getY() - 5.0f, juce::Colour (0xffcdd2d7), 0, t.getBottom() + 5.0f, false));
    g.fillPath (rim);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1f241b), 0, t.getY(), juce::Colour (0xff0e110c), 0, t.getBottom(), false));
    g.fillRoundedRectangle (t, 8.0f);
    // the vocal's level
    if (level > -42.0f)
    {
        const auto lit = t.withRight (juce::jmin (t.getRight(), xFor (level))).reduced (0.0f, 3.0f);
        g.saveState();
        juce::Path clip; clip.addRoundedRectangle (t, 8.0f); g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff27330f), lit.getX(), 0, col::lime, lit.getRight(), 0, false));
        g.fillRect (lit);
        g.setColour (col::glow.withAlpha (0.7f)); g.fillRect (lit.getRight() - 3.0f, lit.getY(), 3.0f, lit.getHeight());
        g.restoreState();
    }
    // the glass cap at the target
    const float x = xFor (value());
    const auto cap = juce::Rectangle<float> (x - 48.0f, 4.0f, 96.0f, (float) getHeight() - 8.0f);
    juce::Path cp; cp.addRoundedRectangle (cap, 9.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 10, { 0, 3 }).drawForPath (g, cp);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.92f), 0, cap.getY(), juce::Colour (0xffd9dde2).withAlpha (0.88f), 0, cap.getBottom(), false));
    g.fillPath (cp);
    g.setColour (juce::Colour (0xffaab0b7)); g.strokePath (cp, juce::PathStrokeType (1.2f));
    g.setColour (juce::Colours::black.withAlpha (0.12f)); g.fillRect (x - 2.0f, cap.getY() + 6.0f, 1.0f, cap.getHeight() - 12.0f);
    g.setColour (col::glow.withAlpha (0.5f)); g.fillRect (x - 3.0f, cap.getY() + 3.0f, 6.0f, cap.getHeight() - 6.0f);
    g.setColour (col::lime); g.fillRect (x - 1.5f, cap.getY() + 3.0f, 3.0f, cap.getHeight() - 6.0f);
}

void ExclaVocalRiderEditor::TargetBar::mouseDown (const juce::MouseEvent& e)
{
    dragging = true;
    if (std::abs (e.position.x - xFor (value())) > 48.0f)   // a click on the bar moves the cap there
        att.setValueAsCompleteGesture (juce::jlimit (-42.0f, 0.0f, (e.position.x - track().getX()) / track().getWidth() * 42.0f - 42.0f));
    startValue = value();
    att.beginGesture();
}

void ExclaVocalRiderEditor::TargetBar::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float k = 42.0f / track().getWidth() * (e.mods.isShiftDown() ? 0.2f : 1.0f);
    att.setValueAsPartOfGesture (juce::jlimit (-42.0f, 0.0f, std::round ((startValue + (float) e.getDistanceFromDragStartX() * k) * 10.0f) / 10.0f));
}

void ExclaVocalRiderEditor::TargetBar::mouseUp (const juce::MouseEvent&) { if (dragging) att.endGesture(); dragging = false; }
void ExclaVocalRiderEditor::TargetBar::mouseDoubleClick (const juce::MouseEvent&) { att.setValueAsCompleteGesture (-21.0f); }
void ExclaVocalRiderEditor::TargetBar::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    att.setValueAsCompleteGesture (juce::jlimit (-42.0f, 0.0f, value() + (w.deltaY > 0 ? 0.5f : -0.5f)));
}

//==============================================================================
ExclaVocalRiderEditor::CapFader::CapFader (juce::RangedAudioParameter& a, juce::RangedAudioParameter* b, float w, float h)
    : pa (a), pb (b), attA (a, [this] (float) { repaint(); }), capW (w), capH (h)
{
    attA.sendInitialUpdate();
    if (pb != nullptr) { attB = std::make_unique<juce::ParameterAttachment> (*pb, [this] (float) { repaint(); }); attB->sendInitialUpdate(); }
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void ExclaVocalRiderEditor::CapFader::paint (juce::Graphics& g)
{
    const float cx = (float) getWidth() * 0.5f;
    const auto slot = juce::Rectangle<float> (cx - 28.0f, yLocal (12.0f) - 42.0f, 56.0f, yLocal (-12.0f) - yLocal (12.0f) + 84.0f);
    juce::Path sp; sp.addRoundedRectangle (slot, 14.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 10, { 0, 3 }).drawForPath (g, sp);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffdfe2e6), slot.getX(), 0, juce::Colour (0xffd2d6db), slot.getRight(), 0, false));
    g.fillPath (sp);
    g.setColour (juce::Colours::white.withAlpha (0.7f)); g.strokePath (sp, juce::PathStrokeType (1.5f));
    const auto line = juce::Rectangle<float> (cx - 5.0f, slot.getY() + 14.0f, 10.0f, slot.getHeight() - 28.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d31), line.getX(), 0, juce::Colour (0xff0e0f11), line.getRight(), 0, false));
    g.fillRoundedRectangle (line, 5.0f);
    if (pb != nullptr)
    {
        // RANGE: light up the span between the two caps
        const float y0 = yLocal (valueOf (0)), y1 = yLocal (valueOf (1));
        g.setGradientFill (juce::ColourGradient (col::glow.withAlpha (0.22f), cx + 28.0f, 0, col::glow.withAlpha (0.0f), (float) getWidth(), 0, false));
        g.fillRect (cx + 28.0f, y0, (float) getWidth() - cx - 28.0f, y1 - y0);
        g.setColour (col::lime.withAlpha (0.35f)); g.fillRect (line.getX() + 2.0f, y0, line.getWidth() - 4.0f, y1 - y0);
        ribbedCap (g, { cx - capW * 0.5f, y1 - capH * 0.5f, capW, capH });
        ribbedCap (g, { cx - capW * 0.5f, y0 - capH * 0.5f, capW, capH });
        return;
    }
    const float v = follows && grabbed < 0 ? shown : valueOf (0);
    ribbedCap (g, { cx - capW * 0.5f, yLocal (v) - capH * 0.5f, capW, capH });
}

void ExclaVocalRiderEditor::CapFader::mouseDown (const juce::MouseEvent& e)
{
    grabbed = 0;
    if (pb != nullptr && std::abs (e.position.y - yLocal (valueOf (1))) < std::abs (e.position.y - yLocal (valueOf (0)))) grabbed = 1;
    if (follows)
    {
        attA.setValueAsCompleteGesture (std::round (shown * 10.0f) / 10.0f);   // pick the fader up where the ride is
        if (onHold) onHold (true);
    }
    startValue = valueOf (grabbed);
    (grabbed == 0 ? attA : *attB).beginGesture();
}

void ExclaVocalRiderEditor::CapFader::mouseDrag (const juce::MouseEvent& e)
{
    if (grabbed < 0) return;
    float v = startValue - (float) e.getDistanceFromDragStartY() / 21.375f * (e.mods.isShiftDown() ? 0.2f : 1.0f);
    v = std::round (v * 10.0f) / 10.0f;
    if (pb != nullptr) v = grabbed == 0 ? juce::jlimit (valueOf (1) + 1.0f, 12.0f, v) : juce::jlimit (-12.0f, valueOf (0) - 1.0f, v);
    (grabbed == 0 ? attA : *attB).setValueAsPartOfGesture (juce::jlimit (-12.0f, 12.0f, v));
}

void ExclaVocalRiderEditor::CapFader::mouseUp (const juce::MouseEvent&)
{
    if (grabbed >= 0) (grabbed == 0 ? attA : *attB).endGesture();
    grabbed = -1;
    if (follows && onHold) onHold (false);
    repaint();
}

void ExclaVocalRiderEditor::CapFader::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (pb != nullptr)
    {
        const bool lower = std::abs (e.position.y - yLocal (valueOf (1))) < std::abs (e.position.y - yLocal (valueOf (0)));
        if (lower) attB->setValueAsCompleteGesture (-6.0f); else attA.setValueAsCompleteGesture (6.0f);
    }
    else attA.setValueAsCompleteGesture (pa.convertFrom0to1 (pa.getDefaultValue()));
}

void ExclaVocalRiderEditor::CapFader::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float step = w.deltaY > 0 ? 0.5f : -0.5f;
    if (pb != nullptr)
    {
        const bool lower = std::abs (e.position.y - yLocal (valueOf (1))) < std::abs (e.position.y - yLocal (valueOf (0)));
        if (lower) attB->setValueAsCompleteGesture (juce::jlimit (-12.0f, valueOf (0) - 1.0f, valueOf (1) + step));
        else attA.setValueAsCompleteGesture (juce::jlimit (valueOf (1) + 1.0f, 12.0f, valueOf (0) + step));
    }
    else if (! follows) attA.setValueAsCompleteGesture (juce::jlimit (-12.0f, 12.0f, valueOf (0) + step));
}

//==============================================================================
ExclaVocalRiderEditor::IdleArrow::IdleArrow (juce::RangedAudioParameter& p)
    : param (p), att (p, [this] (float) { repaint(); })
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setInterceptsMouseClicks (true, false);
}

void ExclaVocalRiderEditor::IdleArrow::paint (juce::Graphics& g)
{
    const float y = yForDb (value()) - (float) getY();
    juce::Path t; t.addTriangle (14.0f, y - 13.0f, 14.0f, y + 13.0f, 34.0f, y);
    g.setColour (col::glow.withAlpha (0.4f)); g.strokePath (t, juce::PathStrokeType (4.0f));
    g.setColour (col::lime); g.fillPath (t);
    g.setColour (col::lime); g.fillRect (144.0f, y - 1.0f, (float) getWidth() - 144.0f, 2.0f);
}

void ExclaVocalRiderEditor::IdleArrow::mouseDown (const juce::MouseEvent&) { startValue = value(); att.beginGesture(); }
void ExclaVocalRiderEditor::IdleArrow::mouseDrag (const juce::MouseEvent& e)
{
    const float v = startValue - (float) e.getDistanceFromDragStartY() / 21.375f * (e.mods.isShiftDown() ? 0.2f : 1.0f);
    att.setValueAsPartOfGesture (juce::jlimit (-12.0f, 12.0f, std::round (v * 10.0f) / 10.0f));
}
void ExclaVocalRiderEditor::IdleArrow::mouseUp (const juce::MouseEvent&) { att.endGesture(); }

//==============================================================================
void ExclaVocalRiderEditor::SpeedSwitch::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    juce::Path p; p.addRoundedRectangle (r, 9.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffc9ced3), 0, r.getBottom(), false));
    g.fillPath (p);
    const auto in = r.reduced (4.0f);
    g.setColour (juce::Colour (0xff15171a)); g.fillRoundedRectangle (in, 6.0f);
    const auto knob = fast ? in.withTrimmedBottom (in.getHeight() * 0.48f) : in.withTrimmedTop (in.getHeight() * 0.48f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, knob.getY(), juce::Colour (0xffd4d8dd), 0, knob.getBottom(), false));
    g.fillRoundedRectangle (knob.reduced (1.0f), 5.0f);
    for (int i = 1; i < 4; ++i)
    {
        const float ry = knob.getY() + (float) i * knob.getHeight() / 4.0f;
        g.setColour (juce::Colours::black.withAlpha (0.12f)); g.fillRect (knob.getX() + 3.0f, ry, knob.getWidth() - 6.0f, 1.2f);
    }
    const float ly = fast ? knob.getY() + 5.0f : knob.getBottom() - 8.0f;
    g.setColour (col::glow.withAlpha (0.5f)); g.fillRect (knob.getX() + 2.0f, ly - 2.0f, knob.getWidth() - 4.0f, 7.0f);
    g.setColour (col::lime); g.fillRect (knob.getX() + 3.0f, ly, knob.getWidth() - 6.0f, 3.0f);
}

void ExclaVocalRiderEditor::Leds::paint (juce::Graphics& g)
{
    kit::ledLight (g, { 25.0f, 27.0f }, 14.0f, ride);
    kit::ledLight (g, { 25.0f, 76.0f }, 14.0f, ! ride);
}

void ExclaVocalRiderEditor::Grill::paint (juce::Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float r = (float) getWidth() * 0.5f - 4.0f;
    juce::DropShadow (juce::Colours::black.withAlpha (0.2f), 10, { 0, 3 }).drawForPath (g, [&] { juce::Path p; p.addEllipse (c.x - r, c.y - r, 2 * r, 2 * r); return p; }());
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x, c.y - r, juce::Colour (0xffb9bfc5), c.x, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    const float ri = r - 6.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9ebee), c.x, c.y - ri, juce::Colour (0xffcfd3d8), c.x, c.y + ri, false));
    g.fillEllipse (c.x - ri, c.y - ri, 2 * ri, 2 * ri);
    // the perforation lights up as the music lifts the vocal
    const juce::Colour off (0xff9da3aa), on = col::lime;
    for (int yi = -4; yi <= 4; ++yi)
        for (int xi = -4; xi <= 4; ++xi)
        {
            const float dx = (float) xi * 5.6f + ((yi & 1) ? 2.8f : 0.0f), dy = (float) yi * 5.0f;
            if (dx * dx + dy * dy > (ri - 5.0f) * (ri - 5.0f)) continue;
            g.setColour (connected ? off.interpolatedWith (on, glow) : off.withAlpha (0.6f));
            g.fillEllipse (c.x + dx - 1.6f, c.y + dy - 1.6f, 3.2f, 3.2f);
        }
}

void ExclaVocalRiderEditor::ClipLed::paint (juce::Graphics& g)
{
    kit::ledLight (g, getLocalBounds().toFloat().getCentre(), 14.0f, lit, juce::Colour (0xffff4b3e));
}

void ExclaVocalRiderEditor::Readout::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (3.0f);
    darkPill (g, r);
    draw::text (g, text, r, Fonts::inter (31.0f, 600), col::lime);
}

void ExclaVocalRiderEditor::LearnButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffc9ced3), 0, r.getBottom(), false));
    g.fillEllipse (r);
    g.setColour (col::ink); g.drawEllipse (r.reduced (1.5f), 2.0f);
    const auto c = r.getCentre();
    g.fillRect (c.x - 7.0f, c.y - 1.2f, 14.0f, 2.4f);
    g.fillRect (c.x - 1.2f, c.y - 7.0f, 2.4f, 14.0f);
}

//==============================================================================
ExclaVocalRiderEditor::ExclaVocalRiderEditor (ExclaVocalRiderProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      targetBar (P (VrIDs::target)), vocalKnob (look()), musicKnob (look()), speed (P (VrIDs::attack)),
      rangeFader (P (VrIDs::rangeMax), &P (VrIDs::rangeMin), 114.0f, 66.0f),
      riderFader (P (VrIDs::rider), nullptr, 140.0f, 164.0f),
      outFader (P (VrIDs::output), nullptr, 114.0f, 66.0f),
      idleArrow (P (VrIDs::idle)),
      offChip (P (VrIDs::mode), 0, "OFF", 30.0f, 14.0f), writeChip (P (VrIDs::mode), 1, "WRITE", 30.0f, 14.0f), readChip (P (VrIDs::mode), 2, "READ", 30.0f, 14.0f)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    for (auto* c : std::initializer_list<juce::Component*> { &targetBar, &vocalKnob, &musicKnob, &speed, &leds, &grill, &learn, &idleArrow,
                                                             &rangeFader, &riderFader, &outFader, &clip, &rangeRead, &riderRead, &outRead,
                                                             &offChip, &writeChip, &readChip })
        canvas.addAndMakeVisible (c);

    riderFader.follows = true;
    riderFader.onHold = [this] (bool held) { proc.riderHeld = held; };
    learn.onClick = [this]
    {
        if (learned > -90.0f)
        {
            auto& t = P (VrIDs::target);
            t.beginChangeGesture(); t.setValueNotifyingHost (t.convertTo0to1 (juce::jlimit (-42.0f, 0.0f, std::round (learned * 10.0f) / 10.0f))); t.endChangeGesture();
        }
    };
    attachments.push_back (std::make_unique<SA> (proc.apvts, VrIDs::vocalSens, vocalKnob));
    attachments.push_back (std::make_unique<SA> (proc.apvts, VrIDs::musicSens, musicKnob));
    vocalKnob.setDoubleClickReturnValue (true, 0.0);
    musicKnob.setDoubleClickReturnValue (true, 0.0);

    targetBar.setTooltip ("Target: drag the glass cap to where the vocal should sit (double-click: -21 dBFS). The lime bar is the vocal's level.");
    vocalKnob.setTooltip ("Vocal sensitivity: how quiet a sound still counts as singing (higher = quieter). Ride / Idle shows what it hears.");
    musicKnob.setTooltip ("Music sensitivity: how much a louder backing lifts the vocal. Route the instrumental to this plugin's sidechain.");
    speed.setTooltip ("Attack: FAST catches word starts and moves quickly; SLOW is smoother");
    leds.setTooltip ("Ride: a phrase is being sung. Idle: the ride rests at the idle arrow.");
    grill.setTooltip ("Music: lights up as the backing on the sidechain lifts the vocal (grey: no sidechain)");
    learn.setTooltip ("Learn: sets the target from the vocal you have just played");
    rangeFader.setTooltip ("Range: the ride never goes beyond these two caps");
    idleArrow.setTooltip ("Idle: where the ride rests between phrases (double-click: 0)");
    riderFader.setTooltip ("Rider: the gain being applied. Drag to override while held; WRITE sends it to your DAW, READ plays it back.");
    outFader.setTooltip ("Output: trims after the ride (-12 to +12 dB)");
    clip.setTooltip ("Clip: red when the output goes over 0 dBFS");
    offChip.setTooltip ("Off: rides by itself, nothing is sent to the host");
    writeChip.setTooltip ("Write: rides and sends the moves to the RIDER parameter (arm its automation in your DAW; keep this window open)");
    readChip.setTooltip ("Read: plays the RIDER automation from your DAW instead of riding");

    attachHeader (proc.apvts, VrIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 22.0f;
    guide.title = "EXCLA VOCAL RIDER";
    guide.subtitle = "AUTOMATIC VOCAL RIDER";
    guide.cardW = 960.0f; guide.cardH = 900.0f; guide.headW = 190.0f;
    guide.lines = {
        "TARGET  Drag the glass cap to where the vocal should sit; the lime bar is the vocal's level. The + over RIDER sets it from what you just played.",
        "SENSITIVITY  VOCAL: how quiet a sound still counts as singing (see Ride / Idle). MUSIC: how much a louder backing lifts the vocal (route it to the sidechain).",
        "RANGE / IDLE  The ride stays between the two range caps; between phrases it rests at the idle arrow. FAST / SLOW sets how quickly it moves.",
        "RIDER  The gain being applied. Drag it to override while you hold it.",
        "AUTOMATION  WRITE sends the rider's moves to your DAW (arm the RIDER automation, keep this window open); READ plays them back to edit.",
        "OUTPUT  Trims after the ride; the light turns red over 0 dBFS. Put the rider last on the vocal.",
    };

    layout();
    finishSetup (proc.uiScale, 0.35f, 1.0f);
}

ExclaVocalRiderEditor::~ExclaVocalRiderEditor()
{
    stopTimer();
    if (writing) P (VrIDs::rider).endChangeGesture();
    proc.riderHeld = false;
}

void ExclaVocalRiderEditor::layout()
{
    presetBar.setBounds (585, 25, 262, 54);
    power.setBounds (854, 21, 64, 64);
    gear.setBounds (929, 22, 64, 64);
    targetBar.setBounds (226, 112, 610, 64);
    vocalKnob.setBounds (281, 235, 190, 190);
    musicKnob.setBounds (621, 235, 190, 190);
    speed.setBounds (70, 344, 40, 76);
    leds.setBounds (66, 190, 50, 100);
    grill.setBounds (876, 186, 72, 72);
    learn.setBounds (496, 496, 32, 32);
    idleArrow.setBounds (78, 570, 300, 640);
    rangeFader.setBounds (120, 570, 150, 640);
    riderFader.setBounds (430, 570, 164, 640);
    outFader.setBounds (740, 570, 164, 640);
    clip.setBounds (912, 534, 38, 38);
    rangeRead.setBounds (138, 1212, 120, 56);
    riderRead.setBounds (453, 1212, 120, 56);
    outRead.setBounds (764, 1212, 120, 56);
    offChip.setBounds (300, 1345, 141, 62);
    writeChip.setBounds (442, 1345, 141, 62);
    readChip.setBounds (583, 1345, 141, 62);
}

void ExclaVocalRiderEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    // lime along the bottom, under the main card, with the three slashes between
    g.setColour (col::glow.withAlpha (0.3f));
    g.fillRoundedRectangle (10.0f, 1432.0f, 348.0f, 70.0f, 28.0f); g.fillRoundedRectangle (666.0f, 1432.0f, 348.0f, 70.0f, 28.0f);
    g.setColour (col::lime);
    g.fillRoundedRectangle (14.0f, 1436.0f, 340.0f, 62.0f, 26.0f); g.fillRoundedRectangle (670.0f, 1436.0f, 340.0f, 62.0f, 26.0f);
    kit::card (g, { 10.0f, 6.0f, 1004.0f, 92.0f }, 40.0f);
    kit::lockup (g, 46.0f, 57.0f, 96.0f, "EXCLA VOCAL RIDER");
    kit::card (g, { 10.0f, 102.0f, 1004.0f, 378.0f }, 40.0f);
    kit::card (g, { 10.0f, 488.0f, 1004.0f, 960.0f }, 40.0f);
    kit::slashes (g, 452.0f, 1466.0f, 30.0f, 32.0f, 10.0f, 3);

    const auto big = Fonts::inter (32.0f, 700), mid = Fonts::inter (28.0f, 600), small = Fonts::inter (26.0f, 600);
    draw::textAt (g, "Target", 75.0f, 153.0f, big, col::ink);
    draw::textAt (g, "Ride", 127.0f, 226.0f, mid, col::ink);
    draw::textAt (g, "Idle", 127.0f, 276.0f, mid, col::ink);
    draw::textAt (g, "Fast", 131.0f, 367.0f, mid, col::ink);
    draw::textAt (g, "Slow", 131.0f, 412.0f, mid, col::ink);

    // Sensitivity: a rule with the two zeros and the title
    g.setColour (col::ink);
    for (auto [a, b] : { std::pair<float, float> { 258.0f, 338.0f }, { 420.0f, 462.0f }, { 636.0f, 672.0f }, { 755.0f, 835.0f } })
        g.fillRect (a, 213.0f, b - a, 2.0f);
    g.fillRect (258.0f, 213.0f, 2.0f, 9.0f); g.fillRect (833.0f, 213.0f, 2.0f, 9.0f);
    kit::centred (g, "0", 376.0f, 222.0f, small);
    kit::centred (g, "0", 716.0f, 222.0f, small);
    kit::centred (g, "Sensitivity", 549.0f, 222.0f, Fonts::inter (29.0f, 700));
    for (const float cx : { 376.0f, 716.0f })
    {
        const juce::Point<float> c (cx, 330.0f);
        for (int i = 0; i < 9; ++i)
        {
            const float a = juce::MathConstants<float>::pi * (1.25f + 1.5f * (float) i / 8.0f);
            const juce::Point<float> d (std::sin (a), -std::cos (a));
            g.drawLine ({ c + d * 90.0f, c + d * (i == 4 ? 101.0f : 99.0f) }, i == 4 ? 3.0f : 2.2f);
        }
        kit::centred (g, juce::String::fromUTF8 ("\xe2\x88\x92"), cx - 92.0f, 422.0f, Fonts::inter (30.0f, 600));
        kit::centred (g, "+", cx + 90.0f, 422.0f, Fonts::inter (30.0f, 600));
    }
    kit::centred (g, "Vocal", 376.0f, 451.0f, big);
    kit::centred (g, "Music", 716.0f, 451.0f, big);

    kit::centred (g, "Range", 193.0f, 563.0f, big);
    kit::centred (g, "Rider", 512.0f, 563.0f, big);
    kit::centred (g, "Output", 822.0f, 563.0f, big);

    // the scales: RIDER on both sides, OUTPUT on its right
    const auto sf = Fonts::inter (28.0f, 500);
    for (int db = -12; db <= 12; ++db)
    {
        const float y = yForDb ((float) db);
        const bool major = db % 6 == 0, medium = db % 3 == 0;
        g.setColour (major ? col::ink : col::ink.withAlpha (0.55f));
        const float lw = major ? 2.0f : 1.4f;
        const float lenL = major ? 63.0f : (medium ? 53.0f : 23.0f), lenR = major ? 62.0f : (medium ? 53.0f : 23.0f);
        g.fillRect (473.0f - lenL, y - lw * 0.5f, lenL, lw);
        g.fillRect (550.0f, y - lw * 0.5f, lenR, lw);
        g.fillRect (855.0f, y - lw * 0.5f, major ? 38.0f : 15.0f, lw);
        if (major)
        {
            const juce::String t = db > 0 ? "+" + juce::String (db) : (db < 0 ? juce::String (db) : juce::String ("0"));
            draw::textAt (g, t, 397.0f - draw::textWidth (sf, t), y + 10.0f, sf, col::ink);
            draw::textAt (g, t, 622.0f, y + 10.0f, sf, col::ink);
            draw::textAt (g, t, 903.0f, y + 10.0f, sf, col::ink);
        }
    }

    // Automation
    kit::centred (g, "Automation", 512.0f, 1327.0f, Fonts::inter (29.0f, 700));
    g.setColour (col::ink);
    g.fillRect (315.0f, 1320.0f, 95.0f, 2.0f); g.fillRect (615.0f, 1320.0f, 95.0f, 2.0f);
    g.fillRect (315.0f, 1320.0f, 2.0f, 12.0f); g.fillRect (708.0f, 1320.0f, 2.0f, 12.0f);
}

void ExclaVocalRiderEditor::timerCallback()
{
    targetBar.setLevel (proc.vocalDb());
    const float ride = proc.rideDb();
    riderFader.show (ride);
    const bool r = proc.riding();
    if (r != leds.ride) { leds.ride = r; leds.repaint(); }
    const float glow = proc.musicInfluence();
    const bool conn = proc.hasMusic();
    if (std::abs (glow - grill.glow) > 0.01f || conn != grill.connected) { grill.glow = glow; grill.connected = conn; grill.repaint(); }
    if (proc.outPeak.exchange (0.0f) > 1.0f) clipHold = 45;
    const bool c = clipHold > 0;
    if (clipHold > 0) --clipHold;
    if (c != clip.lit) { clip.lit = c; clip.repaint(); }
    // the readouts
    const float lo = proc.apvts.getRawParameterValue (VrIDs::rangeMin)->load(), hi = proc.apvts.getRawParameterValue (VrIDs::rangeMax)->load();
    rangeRead.set (oneDecimal (std::abs (hi - lo)));
    riderRead.set (oneDecimal (ride));
    outRead.set (oneDecimal (proc.apvts.getRawParameterValue (VrIDs::output)->load()));
    // the level the vocal sits at while it is sung (for LEARN)
    if (r) learned = learned < -90.0f ? proc.vocalDb() : learned + 0.02f * (proc.vocalDb() - learned);
    // WRITE: send the ride to the host's RIDER automation
    auto& rp = P (VrIDs::rider);
    const bool write = juce::roundToInt (proc.apvts.getRawParameterValue (VrIDs::mode)->load()) == 1 && ! proc.riderHeld.load();
    if (write)
    {
        if (! writing) { rp.beginChangeGesture(); writing = true; }
        const float v = rp.convertTo0to1 (juce::jlimit (-12.0f, 12.0f, std::round (proc.autoRideDb() * 10.0f) / 10.0f));
        if (std::abs (v - rp.getValue()) > 1.0e-4f) rp.setValueNotifyingHost (v);
    }
    else if (writing) { rp.endChangeGesture(); writing = false; }
    refreshPresetName (proc.getPresetIndex());
}
