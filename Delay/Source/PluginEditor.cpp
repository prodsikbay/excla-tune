#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    const juce::Colour kLcdLime { 0xffc8f51e };

    kit::KnobLook look (float half, float ring, float disc, float pointerW, float arcW, float pFrom = 0.4f, float pTo = 0.95f)
    {
        kit::KnobLook l;
        l.brushed = false;
        l.discScale = disc / half;
        l.ringScale = ring / half;
        l.pointerFrom = pFrom;
        l.pointerTo = pTo;
        l.pointerWidth = pointerW;
        l.arcWidth = arcW;
        l.track = juce::Colour (0xffdfe2e5);
        return l;
    }

    juce::Font label (float px = 24.0f, int w = 800) { return Fonts::inter (px, w); }

    void ticks (juce::Graphics& g, juce::Point<float> c, float r0, float r1, int n, float w = 2.4f)
    {
        g.setColour (col::inkSoft);
        for (int i = 0; i < n; ++i)
        {
            const float a = 1.25f * kPi + 1.5f * kPi * (float) i / (float) (n - 1);
            g.drawLine ({ c.getPointOnCircumference (r0, a), c.getPointOnCircumference (r1, a) }, w);
        }
    }

    // a chain-link icon (two interlocked rounded loops)
    void linkIcon (juce::Graphics& g, float cx, float cy, float s, juce::Colour c)
    {
        g.setColour (c);
        const float w = s * 0.72f, h = s * 0.56f, t = juce::jmax (2.0f, s * 0.16f);
        g.drawRoundedRectangle (cx - s * 0.62f, cy - h * 0.5f, w, h, h * 0.5f, t);
        g.drawRoundedRectangle (cx - s * 0.10f, cy - h * 0.5f, w, h, h * 0.5f, t);
    }

    // italic text (Inter, sheared)
    void italic (juce::Graphics& g, const juce::String& t, float rightX, float baseline, const juce::Font& f, juce::Colour c)
    {
        g.saveState();
        const float x = rightX - draw::textWidth (f, t);
        g.addTransform (juce::AffineTransform::translation (-x, -baseline).sheared (-0.18f, 0.0f).translated (x, baseline));
        draw::textAt (g, t, x, baseline, f, c);
        g.restoreState();
    }

    //==========================================================================
    // seven-segment LCD characters (slanted), lit segments in lime, the others faintly visible
    void segChar (juce::Graphics& g, juce::juce_wchar ch, float x, float y, float w, float h, float t, juce::Colour on, float alpha = 1.0f)
    {
        static const int map[] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
        int bits = 0;
        if (ch >= '0' && ch <= '9') bits = map[ch - '0'];
        else if (ch == '-') bits = 0x40;
        const float gp = t * 0.2f;
        auto hSeg = [t] (juce::Path& p, float yc, float x0, float x1)
        {
            p.startNewSubPath (x0, yc); p.lineTo (x0 + t * 0.5f, yc - t * 0.5f); p.lineTo (x1 - t * 0.5f, yc - t * 0.5f);
            p.lineTo (x1, yc); p.lineTo (x1 - t * 0.5f, yc + t * 0.5f); p.lineTo (x0 + t * 0.5f, yc + t * 0.5f); p.closeSubPath();
        };
        auto vSeg = [t] (juce::Path& p, float xc, float y0, float y1)
        {
            p.startNewSubPath (xc, y0); p.lineTo (xc + t * 0.5f, y0 + t * 0.5f); p.lineTo (xc + t * 0.5f, y1 - t * 0.5f);
            p.lineTo (xc, y1); p.lineTo (xc - t * 0.5f, y1 - t * 0.5f); p.lineTo (xc - t * 0.5f, y0 + t * 0.5f); p.closeSubPath();
        };
        juce::Path lit, off;
        for (int s = 0; s < 7; ++s)
        {
            juce::Path& p = (bits >> s) & 1 ? lit : off;
            switch (s)
            {
                case 0: hSeg (p, t * 0.5f, t * 0.5f + gp, w - t * 0.5f - gp); break;
                case 1: vSeg (p, w - t * 0.5f, t * 0.5f + gp, h * 0.5f - gp); break;
                case 2: vSeg (p, w - t * 0.5f, h * 0.5f + gp, h - t * 0.5f - gp); break;
                case 3: hSeg (p, h - t * 0.5f, t * 0.5f + gp, w - t * 0.5f - gp); break;
                case 4: vSeg (p, t * 0.5f, h * 0.5f + gp, h - t * 0.5f - gp); break;
                case 5: vSeg (p, t * 0.5f, t * 0.5f + gp, h * 0.5f - gp); break;
                default: hSeg (p, h * 0.5f, t * 0.5f + gp, w - t * 0.5f - gp); break;
            }
        }
        const auto tr = juce::AffineTransform::translation (0.0f, -h).sheared (-0.12f, 0.0f).translated (x, y + h);
        lit.applyTransform (tr); off.applyTransform (tr);
        g.setColour (on.withAlpha (0.055f * alpha)); g.fillPath (off);
        if (! lit.isEmpty())
        {
            g.setColour (on.withAlpha (0.28f * alpha)); g.strokePath (lit, juce::PathStrokeType (t * 0.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (on.withAlpha (alpha)); g.fillPath (lit);
        }
    }

    // a string of LCD characters, right-aligned at rightX ('.' is a small dot after the previous digit)
    void segText (juce::Graphics& g, const juce::String& s, float rightX, float y, float w, float h, float t, float pitch, juce::Colour on, float alpha = 1.0f)
    {
        float x = rightX;
        for (int i = s.length() - 1; i >= 0; --i)
        {
            const auto ch = s[i];
            if (ch == '.')
            {
                g.setColour (on.withAlpha (alpha)); g.fillRect (x - t * 1.1f, y + h - t, t, t);
                x -= t * 1.6f;
                continue;
            }
            x -= pitch;
            segChar (g, ch, x + pitch - w, y, w, h, t, on, alpha);
        }
    }

    // a note symbol: half (hollow), quarter, or with 1-4 flags; T adds a small 3, D a dot
    void noteGlyph (juce::Graphics& g, juce::Point<float> head, float s, int den, char kind, juce::Colour c, float alpha)
    {
        g.setColour (c.withAlpha (alpha));
        juce::Path h; h.addEllipse (-s * 0.42f, -s * 0.30f, s * 0.84f, s * 0.60f);
        h.applyTransform (juce::AffineTransform::rotation (-0.42f).translated (head.x, head.y));
        if (den <= 2) g.strokePath (h, juce::PathStrokeType (s * 0.14f)); else g.fillPath (h);
        const float sx = head.x + s * 0.36f, top = head.y - s * 1.75f;
        g.fillRect (sx - s * 0.06f, top, s * 0.12f, head.y - top - s * 0.05f);
        const int flags = den >= 64 ? 4 : den >= 32 ? 3 : den >= 16 ? 2 : den >= 8 ? 1 : 0;
        for (int f = 0; f < flags; ++f)
        {
            const float fy = top + (float) f * s * 0.32f;
            juce::Path fl;
            fl.startNewSubPath (sx, fy);
            fl.cubicTo (sx + s * 0.1f, fy + s * 0.35f, sx + s * 0.72f, fy + s * 0.45f, sx + s * 0.55f, fy + s * 1.05f);
            fl.cubicTo (sx + s * 0.62f, fy + s * 0.6f, sx + s * 0.25f, fy + s * 0.48f, sx, fy + s * 0.42f);
            fl.closeSubPath();
            g.fillPath (fl);
        }
        if (kind == 'D') g.fillEllipse (head.x + s * 0.62f, head.y - s * 0.02f, s * 0.2f, s * 0.2f);
        if (kind == 'T') segChar (g, '3', head.x + s * 1.3f, head.y - s * 0.62f, s * 0.38f, s * 0.62f, s * 0.11f, c, alpha);
    }

    juce::String tempoText (double bpm)
    {
        return std::abs (bpm - std::round (bpm)) < 0.05 ? juce::String (juce::roundToInt (bpm)) : juce::String (bpm, 1);
    }
    juce::String msText (double ms)
    {
        return ms < 10.0 ? juce::String (ms, 1) : juce::String (juce::roundToInt (ms));
    }

    void setNow (juce::RangedAudioParameter& p, float plain)
    {
        p.beginChangeGesture(); p.setValueNotifyingHost (p.convertTo0to1 (plain)); p.endChangeGesture();
    }
}

//==============================================================================
void ExclaDelayEditor::TapPad::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (8.0f);
    juce::Path p; p.addRoundedRectangle (r, 34.0f);
    juce::DropShadow (col::glow.withAlpha (0.55f), 16, { 0, 2 }).drawForPath (g, p);
    g.setGradientFill (juce::ColourGradient (col::limeHi, 0, r.getY(), col::lime, 0, r.getBottom(), false));
    g.fillPath (p);
    const auto inner = r.reduced (8.0f);
    draw::chrome (g, inner, 27.0f, false, down);
    if (flash > 0.0f) { g.setColour (col::glow.withAlpha (0.3f * flash)); g.fillRoundedRectangle (inner, 27.0f); }
    // the waveform
    const float hs[] = { 8.0f, 16.0f, 26.0f, 44.0f, 60.0f, 40.0f, 30.0f, 18.0f, 10.0f };
    const auto c = inner.getCentre();
    g.setColour (col::lime);
    for (int i = 0; i < 9; ++i)
    {
        const float x = c.x + ((float) i - 4.0f) * 8.5f;
        g.fillRoundedRectangle (x - 1.8f, c.y - hs[i] * 0.5f, 3.6f, hs[i], 1.8f);
    }
}

//==============================================================================
ExclaDelayEditor::DelayKnob::DelayKnob (juce::RangedAudioParameter& note, juce::RangedAudioParameter& ms, juce::RangedAudioParameter& sync)
    : noteParam (note), msParam (ms), syncParam (sync),
      noteAtt (note, [this] (float) { repaint(); }), msAtt (ms, [this] (float) { repaint(); }), syncAtt (sync, [this] (float) { repaint(); })
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

float ExclaDelayEditor::DelayKnob::proportion() const
{
    if (msMode()) return msParam.getValue();
    return (float) juce::roundToInt (noteParam.convertFrom0to1 (noteParam.getValue())) / (float) (excla::delay::kNumNotes - 1);
}

void ExclaDelayEditor::DelayKnob::paint (juce::Graphics& g)
{
    const auto box = juce::Rectangle<float> (20.0f, 2.0f, 280.0f, 280.0f);
    const auto lk = look (140.0f, 125.0f, 112.0f, 7.0f, 11.0f, 0.52f, 0.97f);
    const auto c = box.getCentre();
    const float r = 140.0f * lk.discScale, av = lk.a0 + proportion() * (lk.a1 - lk.a0);
    kit::knobArc (g, c, 140.0f, av, lk);
    const float scale = juce::jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! body.isValid() || std::abs (scale - bodyScale) > 0.01f)
    {
        bodyScale = scale;
        body = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) getWidth() * scale), juce::roundToInt ((float) getHeight() * scale), true);
        juce::Graphics bg (body);
        bg.addTransform (juce::AffineTransform::scale (scale));
        kit::knobBody (bg, c, r, false);
    }
    g.drawImageTransformed (body, juce::AffineTransform::scale (1.0f / bodyScale));
    kit::knobPointer (g, c, r, av, lk);
    const auto f = label (21.0f, 700);
    const bool ms = msMode();
    kit::centred (g, ms ? "1 MS" : "1/64T", 41.0f, 294.0f, f);
    kit::centred (g, ms ? "4 S" : "2 BAR", 276.0f, 294.0f, f);
}

void ExclaDelayEditor::DelayKnob::mouseDown (const juce::MouseEvent&)
{
    dragMs = msMode();
    startNorm = msParam.getValue();
    startNote = juce::roundToInt (noteParam.convertFrom0to1 (noteParam.getValue()));
    if (dragMs) msAtt.beginGesture(); else noteAtt.beginGesture();
}
void ExclaDelayEditor::DelayKnob::mouseDrag (const juce::MouseEvent& e)
{
    const float dy = (float) -e.getDistanceFromDragStartY();
    if (dragMs)
    {
        const float span = e.mods.isShiftDown() ? 1200.0f : 280.0f;
        msAtt.setValueAsPartOfGesture (msParam.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, startNorm + dy / span)));
    }
    else noteAtt.setValueAsPartOfGesture ((float) juce::jlimit (0, excla::delay::kNumNotes - 1, startNote + juce::roundToInt (dy / 14.0f)));
}
void ExclaDelayEditor::DelayKnob::mouseUp (const juce::MouseEvent&) { if (dragMs) msAtt.endGesture(); else noteAtt.endGesture(); }
void ExclaDelayEditor::DelayKnob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (msMode()) msAtt.setValueAsCompleteGesture (250.0f);
    else noteAtt.setValueAsCompleteGesture ((float) excla::delay::kDefaultNote);
}
void ExclaDelayEditor::DelayKnob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const int step = w.deltaY > 0 ? 1 : -1;
    if (msMode()) msAtt.setValueAsCompleteGesture (msParam.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, msParam.getValue() + 0.01f * (float) step)));
    else noteAtt.setValueAsCompleteGesture ((float) juce::jlimit (0, excla::delay::kNumNotes - 1, juce::roundToInt (noteParam.convertFrom0to1 (noteParam.getValue())) + step));
}

//==============================================================================
ExclaDelayEditor::Lcd::Lcd (ExclaDelayProcessor& p)
    : proc (p),
      noteAtt (*p.apvts.getParameter (DlIDs::note), [this] (float) { repaint(); }),
      msAtt (*p.apvts.getParameter (DlIDs::ms), [this] (float) { repaint(); }),
      syncAtt (*p.apvts.getParameter (DlIDs::sync), [this] (float) { repaint(); }),
      bpmAtt (*p.apvts.getParameter (DlIDs::bpm), [this] (float) { repaint(); })
{
}

int ExclaDelayEditor::Lcd::sync() const { return juce::roundToInt (proc.apvts.getRawParameterValue (DlIDs::sync)->load()); }

juce::RangedAudioParameter* ExclaDelayEditor::Lcd::dragTarget() const
{
    const int s = sync();
    return s == 0 ? proc.apvts.getParameter (DlIDs::bpm) : (s == 2 ? proc.apvts.getParameter (DlIDs::ms) : nullptr);
}

void ExclaDelayEditor::Lcd::refresh()
{
    const auto t = tempoText (proc.tempo());
    if (t != shownTempo) { shownTempo = t; repaint(); }
}

void ExclaDelayEditor::Lcd::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1d20), 0, 0, juce::Colour (0xff08090a), 0, r.getHeight(), false));
    g.fillRoundedRectangle (r, 22.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), 0, 4.0f, juce::Colours::white.withAlpha (0.0f), 0, r.getHeight() * 0.5f, false));
    g.fillRoundedRectangle (r.reduced (5.0f), 18.0f);
    g.setColour (juce::Colour (0xff3a3d42)); g.fillRect (180.0f, 38.0f, 1.5f, 92.0f);

    const int s = sync();
    const double tempo = proc.tempo();
    const int noteIdx = s == 2 ? excla::delay::nearestNote (proc.delayMsFor (tempo), tempo)
                               : juce::roundToInt (proc.apvts.getRawParameterValue (DlIDs::note)->load());
    const auto& nt = excla::delay::kNotes[juce::jlimit (0, excla::delay::kNumNotes - 1, noteIdx)];
    const float a = s == 2 ? 0.4f : 1.0f;   // in MS mode the note is only the nearest one
    if (nt.kind == 'B')
    {
        segChar (g, (juce::juce_wchar) nt.num[0], 50.0f, 52.0f, 30.0f, 56.0f, 7.0f, kLcdLime, a);
        italic (g, "BAR", 150.0f, 108.0f, Fonts::inter (26.0f, 800), kLcdLime.withAlpha (a));
    }
    else
    {
        const juce::String den (nt.den);
        segChar (g, '1', 50.0f, 30.0f, 19.0f, 36.0f, 5.5f, kLcdLime, a);
        g.setColour (kLcdLime.withAlpha (a));
        g.drawLine (43.0f, 80.0f, 72.0f, 78.0f, 4.0f);
        if (den.length() == 1) segChar (g, den[0], 44.0f, 86.0f, 24.0f, 42.0f, 6.5f, kLcdLime, a);
        else segText (g, den, 76.0f, 88.0f, 18.0f, 38.0f, 5.5f, 22.0f, kLcdLime, a);
        noteGlyph (g, { 104.0f, 92.0f }, 26.0f, den.getIntValue(), nt.kind, kLcdLime, a);
    }

    // right: the tempo (or the time in MS mode)
    const juce::String big = s == 2 ? msText (proc.delayMsFor (tempo)) : tempoText (tempo);
    if (editor == nullptr) segText (g, big, 358.0f, 42.0f, 31.0f, 56.0f, 7.5f, 39.0f, kLcdLime);
    italic (g, s == 2 ? "MS" : (s == 1 ? "HOST BPM" : "BPM"), 358.0f, 140.0f, Fonts::inter (22.0f, 800), kLcdLime);
}

void ExclaDelayEditor::Lcd::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    const int s = sync();
    if (e.position.x < 180.0f)
    {
        if (s == 2) return;
        auto* np = proc.apvts.getParameter (DlIDs::note);
        const int curN = juce::roundToInt (np->convertFrom0to1 (np->getValue()));
        juce::PopupMenu m;
        for (int i = excla::delay::kNumNotes - 1; i >= 0; --i) m.addItem (i + 1, excla::delay::kNotes[i].name, true, i == curN);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<Lcd> (this)] (int r) { if (safe != nullptr && r > 0) safe->noteAtt.setValueAsCompleteGesture ((float) (r - 1)); });
        return;
    }
    if (auto* p = dragTarget())
    {
        dragging = true;
        startNorm = p->getValue();
        p->beginChangeGesture();
    }
}
void ExclaDelayEditor::Lcd::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    if (auto* p = dragTarget())
    {
        const float span = e.mods.isShiftDown() ? 2400.0f : (sync() == 0 ? 520.0f : 300.0f);
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startNorm - (float) e.getDistanceFromDragStartY() / span));
    }
}
void ExclaDelayEditor::Lcd::mouseUp (const juce::MouseEvent&)
{
    if (dragging) if (auto* p = dragTarget()) p->endChangeGesture();
    dragging = false;
}
void ExclaDelayEditor::Lcd::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int step = w.deltaY > 0 ? 1 : -1;
    if (e.position.x < 180.0f)
    {
        if (sync() == 2) return;
        auto* np = proc.apvts.getParameter (DlIDs::note);
        noteAtt.setValueAsCompleteGesture ((float) juce::jlimit (0, excla::delay::kNumNotes - 1, juce::roundToInt (np->convertFrom0to1 (np->getValue())) + step));
        return;
    }
    if (auto* p = dragTarget())
    {
        const float v = p->convertFrom0to1 (p->getValue());
        setNow (*p, sync() == 0 ? std::round (v) + (float) step : v * (1.0f + 0.02f * (float) step));
    }
}
void ExclaDelayEditor::Lcd::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto* p = dragTarget();
    if (p == nullptr || e.position.x < 180.0f) return;
    editor = std::make_unique<juce::TextEditor>();
    editor->setJustification (juce::Justification::centredRight);
    editor->setFont (Fonts::inter (40.0f, 700));
    editor->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff111214));
    editor->setColour (juce::TextEditor::textColourId, kLcdLime);
    editor->setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    editor->setText (juce::String (p->convertFrom0to1 (p->getValue()), sync() == 0 ? 1 : 0), false);
    editor->selectAll();
    // (the SafePointer is made here, outside any lambda: MSVC mis-reads 'this' in a nested init-capture)
    auto close = [safe = juce::Component::SafePointer<Lcd> (this)] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->editor.reset(); safe->repaint(); } }); };
    editor->onReturnKey = [this, p, close]
    {
        const float v = editor->getText().retainCharacters ("0123456789.").getFloatValue();
        if (v > 0.0f) setNow (*p, p->getNormalisableRange().snapToLegalValue (v));
        close();
    };
    editor->onEscapeKey = close;
    editor->onFocusLost = close;
    addAndMakeVisible (*editor);
    editor->setBounds (196, 34, 172, 72);
    editor->grabKeyboardFocus();
}

//==============================================================================
ExclaDelayEditor::FilterWheel::FilterWheel (juce::RangedAudioParameter& hp, juce::RangedAudioParameter& lp)
    : hpParam (hp), lpParam (lp), hpAtt (hp, [] (float) {}), lpAtt (lp, [] (float) {})
{
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

void ExclaDelayEditor::FilterWheel::paint (juce::Graphics& g)
{
    const juce::Point<float> c (55.0f, 48.0f);
    // the arrows
    g.setColour (col::ink);
    { juce::Path t; t.addTriangle (c.x - 52.0f, c.y, c.x - 45.0f, c.y - 6.0f, c.x - 45.0f, c.y + 6.0f); g.fillPath (t); }
    { juce::Path t; t.addTriangle (c.x + 52.0f, c.y, c.x + 45.0f, c.y - 6.0f, c.x + 45.0f, c.y + 6.0f); g.fillPath (t); }
    // the recess
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc3c8cd), c.x, c.y - 44.0f, juce::Colour (0xfff4f5f6), c.x, c.y + 44.0f, false));
    g.fillEllipse (c.x - 43.0f, c.y - 43.0f, 86.0f, 86.0f);
    // the notched wheel
    juce::Path gear;
    constexpr int teeth = 9;
    for (int i = 0; i < teeth * 4; ++i)
    {
        const float a = angle + juce::MathConstants<float>::twoPi * (float) i / (float) (teeth * 4);
        const float rr = (i % 4 == 0 || i % 4 == 1) ? 36.0f : 30.0f;
        const auto p = c.getPointOnCircumference (rr, a);
        if (i == 0) gear.startNewSubPath (p); else gear.lineTo (p);
    }
    gear.closeSubPath();
    gear = gear.createPathWithRoundedCorners (3.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.3f), 8, { 0, 3 }).drawForPath (g, gear);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - 20.0f, c.y - 30.0f, juce::Colour (0xffc2c7cc), c.x + 20.0f, c.y + 34.0f, false));
    g.fillPath (gear);
    g.setColour (juce::Colour (0xffa9afb5)); g.strokePath (gear, juce::PathStrokeType (1.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffafbfb), c.x, c.y - 24.0f, juce::Colour (0xffdde0e3), c.x, c.y + 24.0f, false));
    g.fillEllipse (c.x - 24.0f, c.y - 24.0f, 48.0f, 48.0f);
    g.setColour (juce::Colours::white); g.drawEllipse (c.x - 23.0f, c.y - 23.0f, 46.0f, 46.0f, 1.2f);
}

void ExclaDelayEditor::FilterWheel::mouseDown (const juce::MouseEvent&)
{
    startHp = hpParam.convertFrom0to1 (hpParam.getValue());
    startLp = lpParam.convertFrom0to1 (lpParam.getValue());
    startAngle = angle;
    hpAtt.beginGesture(); lpAtt.beginGesture();
}
void ExclaDelayEditor::FilterWheel::mouseDrag (const juce::MouseEvent& e)
{
    const float px = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    shift (px / (e.mods.isShiftDown() ? 400.0f : 90.0f), true);
}
void ExclaDelayEditor::FilterWheel::mouseUp (const juce::MouseEvent&) { hpAtt.endGesture(); lpAtt.endGesture(); }
void ExclaDelayEditor::FilterWheel::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    startHp = hpParam.convertFrom0to1 (hpParam.getValue());
    startLp = lpParam.convertFrom0to1 (lpParam.getValue());
    startAngle = angle;
    shift (w.deltaY > 0 ? 1.0f / 12.0f : -1.0f / 12.0f, false);
}
void ExclaDelayEditor::FilterWheel::shift (float octaves, bool gesture)
{
    // both move by the same ratio, and stop together at the ends of the range
    const float lo = juce::jmin (startHp, startLp), hi = juce::jmax (startHp, startLp);
    octaves = juce::jlimit (std::log2 (20.0f / lo), std::log2 (20000.0f / hi), octaves);
    const float k = std::pow (2.0f, octaves);
    busy = true;
    if (gesture) { hpAtt.setValueAsPartOfGesture (startHp * k); lpAtt.setValueAsPartOfGesture (startLp * k); }
    else { hpAtt.setValueAsCompleteGesture (startHp * k); lpAtt.setValueAsCompleteGesture (startLp * k); }
    busy = false;
    angle = startAngle + octaves * 1.3f;
    repaint();
}

//==============================================================================
ExclaDelayEditor::ExclaDelayEditor (ExclaDelayProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      lofiChip (P (DlIDs::lofi), "LOFI", 21.0f, 24.0f),
      delayKnob (P (DlIDs::note), P (DlIDs::ms), P (DlIDs::sync)),
      modeL (P (DlIDs::mode), 0, "", 21.0f, 20.0f), modePing (P (DlIDs::mode), 1, "PING PONG", 21.0f, 20.0f),
      modeDual (P (DlIDs::mode), 2, "DUAL", 21.0f, 20.0f), modeR (P (DlIDs::mode), 3, "", 21.0f, 20.0f),
      syncBpm (P (DlIDs::sync), 0, "BPM", 23.0f, 22.0f), syncHost (P (DlIDs::sync), 1, "HOST", 23.0f, 22.0f), syncMs (P (DlIDs::sync), 2, "MS", 23.0f, 22.0f),
      lcd (p),
      feedbackKnob (look (140.0f, 125.0f, 112.0f, 7.0f, 11.0f, 0.52f, 0.97f)),
      mixKnob (look (64.0f, 53.0f, 44.0f, 5.0f, 8.0f)), outKnob (look (64.0f, 53.0f, 44.0f, 5.0f, 8.0f)), analogKnob (look (58.0f, 47.0f, 40.0f, 5.0f, 7.0f)),
      depthKnob (look (72.0f, 62.0f, 50.0f, 5.0f, 8.0f)), rateKnob (look (72.0f, 62.0f, 50.0f, 5.0f, 8.0f)),
      hpKnob (look (72.0f, 62.0f, 50.0f, 5.0f, 8.0f)), lpKnob (look (72.0f, 62.0f, 50.0f, 5.0f, 8.0f)),
      linkChip (P (DlIDs::link), "", 18.0f, 12.0f),
      wheel (P (DlIDs::hp), P (DlIDs::lp))
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    for (auto* c : std::initializer_list<juce::Component*> { &tapPad, &lofiChip, &delayKnob, &modeL, &modePing, &modeDual, &modeR, &lcd, &syncBpm, &syncHost,
                                                             &syncMs, &feedbackKnob, &led, &meterL, &meterR, &mixKnob, &outKnob, &analogKnob, &depthKnob,
                                                             &rateKnob, &hpKnob, &lpKnob, &linkChip, &wheel })
        canvas.addAndMakeVisible (c);

    outKnob.look.fromCentre = true;
    auto attach = [this] (const char* id, juce::Slider& s, double reset)
    {
        attachments.push_back (std::make_unique<SA> (proc.apvts, id, s));
        s.setDoubleClickReturnValue (true, reset);
        s.setPopupDisplayEnabled (true, true, &canvas);
    };
    attach (DlIDs::feedback, feedbackKnob, 80.0); attach (DlIDs::mix, mixKnob, 30.0); attach (DlIDs::out, outKnob, 0.0);
    attach (DlIDs::analog, analogKnob, 1.0); attach (DlIDs::depth, depthKnob, 0.0); attach (DlIDs::rate, rateKnob, 1.0);
    attach (DlIDs::hp, hpKnob, 60.0); attach (DlIDs::lp, lpKnob, 12000.0);
    analogKnob.setMouseDragSensitivity (160);

    for (auto* m : { &meterL, &meterR })
    {
        m->corner = 6.0f;
        m->segmented = true;
        m->tube = juce::Colour (0xff2c3414);
        // the scale is not linear: 0, -3, -6, -12, -24, -36, -48 at the marks drawn beside the bars
        m->yFor = [] (float db)
        {
            static const float pts[][2] = { { 0.0f, 6.0f }, { -3.0f, 55.0f }, { -6.0f, 106.0f }, { -12.0f, 176.0f }, { -24.0f, 251.0f },
                                            { -36.0f, 308.0f }, { -48.0f, 363.0f }, { -60.0f, 394.0f } };
            if (db >= 0.0f) return 6.0f;
            for (int i = 1; i < 8; ++i)
                if (db >= pts[i][0]) return pts[i - 1][1] + (pts[i][1] - pts[i - 1][1]) * (db - pts[i - 1][0]) / (pts[i][0] - pts[i - 1][0]);
            return 394.0f;
        };
    }

    // LINK: dragging one filter moves the other by the same ratio
    lastHp = hpKnob.getValue(); lastLp = lpKnob.getValue();
    auto follow = [this] (juce::Slider& moved, juce::Slider& other, double& lastMoved, double& lastOther)
    {
        const double v = moved.getValue(), ratio = lastMoved > 0.0 ? v / lastMoved : 1.0;
        lastMoved = v;
        if (linking || wheel.busy || ! moved.isMouseButtonDown() || proc.apvts.getRawParameterValue (DlIDs::link)->load() < 0.5f || std::abs (ratio - 1.0) < 1.0e-9) return;
        linking = true;
        other.setValue (juce::jlimit (other.getMinimum(), other.getMaximum(), other.getValue() * ratio), juce::sendNotificationSync);
        lastOther = other.getValue();
        linking = false;
    };
    hpKnob.onValueChange = [this, follow] { follow (hpKnob, lpKnob, lastHp, lastLp); };
    lpKnob.onValueChange = [this, follow] { follow (lpKnob, hpKnob, lastLp, lastHp); };

    tapPad.onTap = [this] { tap(); };
    auto sideIcon = [] (const char* letter)
    {
        return [letter] (juce::Graphics& g, juce::Rectangle<float> r, bool on)
        {
            const auto c = r.getCentre();
            linkIcon (g, c.x - 9.0f, c.y, 22.0f, col::ink);
            draw::textAt (g, letter, c.x + 7.0f, c.y + 8.0f, Fonts::inter (21.0f, on ? 800 : 700), col::ink);
        };
    };
    modeL.icon = sideIcon ("L");
    modeR.icon = sideIcon ("R");
    linkChip.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool on)
    {
        const auto c = r.getCentre();
        linkIcon (g, c.x - 26.0f, c.y, 20.0f, col::ink);
        draw::textAt (g, "LINK", c.x - 10.0f, c.y + 7.0f, Fonts::inter (19.0f, on ? 800 : 700), col::ink);
    };

    tapPad.setTooltip ("Tap the beat: sets the BPM (switching from HOST to BPM), or the time itself in MS mode");
    lofiChip.setTooltip ("LoFi: a telephone-band, slightly driven echo");
    delayKnob.setTooltip ("Delay: the note value (BPM / HOST), or the time from 1 ms to 4 s (MS). Double-click to reset.");
    modeL.setTooltip ("L: one echo line, heard on the left only");
    modePing.setTooltip ("Ping pong: the echoes alternate left and right");
    modeDual.setTooltip ("Dual: left and right each echo themselves");
    modeR.setTooltip ("R: one echo line, heard on the right only");
    lcd.setTooltip ("Click the note to pick one. Drag the number to change the BPM (BPM mode) or the time (MS mode); double-click to type it.");
    syncBpm.setTooltip ("BPM: the note value at the tempo shown (set it here or with TAP)");
    syncHost.setTooltip ("HOST: the note value at your session's tempo");
    syncMs.setTooltip ("MS: a free time in milliseconds");
    feedbackKnob.setTooltip ("Feedback: how many repeats. 180 % holds forever; above that the echoes grow into a saturated runaway.");
    led.setTooltip ("Blinks once per delay");
    mixKnob.setTooltip ("Dry / wet: the dry stays at full level up to 50 %, the echoes are at full level from 50 %");
    outKnob.setTooltip ("Output gain");
    analogKnob.setTooltip ("Analog: off (clean), then 1-4: more saturation, a darker tone, drift, hiss and (at 3 and 4) hum on the echoes");
    depthKnob.setTooltip ("Modulation depth: wobbles the delay time");
    rateKnob.setTooltip ("Modulation rate: 0.1 Hz (slow chorus) to 6 kHz (FM effects)");
    hpKnob.setTooltip ("Hipass on every repeat (20 Hz = off)");
    lpKnob.setTooltip ("Lopass on every repeat (20 kHz = off)");
    linkChip.setTooltip ("Link: dragging one filter moves the other with it");
    wheel.setTooltip ("Turn (drag left / right or scroll) to move both filters together");

    attachHeader (proc.apvts, DlIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 25.0f;
    guide.title = "EXCLA DELAY";
    guide.subtitle = "ANALOG TEMPO DELAY";
    guide.cardW = 1400.0f; guide.cardH = 800.0f; guide.headW = 200.0f;
    guide.lines = {
        "DELAY  The note value at the tempo (BPM or HOST), or a free time in MS mode. Big jumps crossfade; small moves glide like tape.",
        "TAP  Tap the beat to set the tempo (or the time in MS mode). The light blinks once per delay.",
        "MODE  DUAL: each side echoes itself. PING PONG: the echoes bounce left and right. L / R: the echoes on one side only.",
        "FEEDBACK  The repeats. 180 % holds forever; above that they build into a saturated runaway.",
        "FILTERS  Hipass and lopass on every repeat, so they thin and darken as they fade. LINK or the wheel moves both.",
        "MODULATION  Depth and rate of a wobble on the time: slow for chorus and tape wow, fast for FM effects.",
        "ANALOG  Off is clean; 1-4 add saturation, a darker tone, drift, hiss and hum. LOFI makes the echo telephone-thin.",
        "DRY / WET  The dry stays at full level up to 50 %. OUTPUT sets the level.",
    };

    layout();
    finishSetup (proc.uiScale, 0.35f, 1.0f);
}

ExclaDelayEditor::~ExclaDelayEditor() { stopTimer(); }

void ExclaDelayEditor::tap()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (! taps.empty() && now - taps.back() > 2000.0) taps.clear();
    taps.push_back (now);
    if (taps.size() > 5) taps.erase (taps.begin());
    if (taps.size() < 2) return;
    const double interval = (taps.back() - taps.front()) / (double) (taps.size() - 1);
    const int sync = juce::roundToInt (proc.apvts.getRawParameterValue (DlIDs::sync)->load());
    if (sync == 2) { setNow (P (DlIDs::ms), (float) juce::jlimit (1.0, 4000.0, interval)); return; }
    setNow (P (DlIDs::bpm), (float) juce::jlimit (40.0, 300.0, std::round (600000.0 / interval) / 10.0));
    if (sync == 1) setNow (P (DlIDs::sync), 0.0f);
}

void ExclaDelayEditor::layout()
{
    presetBar.setBounds (1104, 26, 378, 60);
    power.setBounds (1517, 15, 80, 80);
    gear.setBounds (1632, 17, 76, 76);
    tapPad.setBounds (66, 204, 202, 206);
    lofiChip.setBounds (82, 466, 172, 58);
    delayKnob.setBounds (300, 180, 320, 302);
    modeL.setBounds (622, 147, 90, 64); modePing.setBounds (708, 147, 158, 64); modeDual.setBounds (862, 147, 128, 64); modeR.setBounds (986, 147, 86, 64);
    lcd.setBounds (652, 240, 392, 166);
    syncBpm.setBounds (648, 440, 136, 62); syncHost.setBounds (780, 440, 142, 62); syncMs.setBounds (918, 440, 132, 62);
    feedbackKnob.setBounds (1096, 182, 280, 280);
    led.setBounds (1441, 156, 44, 44);
    meterL.setBounds (1414, 298, 28, 394); meterR.setBounds (1492, 298, 28, 394);
    mixKnob.setBounds (1573, 154, 128, 128);
    outKnob.setBounds (1579, 350, 128, 128);
    analogKnob.setBounds (1587, 587, 116, 116);
    depthKnob.setBounds (259, 611, 144, 144); rateKnob.setBounds (501, 611, 144, 144);
    hpKnob.setBounds (780, 611, 144, 144); lpKnob.setBounds (1151, 611, 144, 144);
    linkChip.setBounds (994, 597, 98, 46);
    wheel.setBounds (990, 655, 110, 96);
}

void ExclaDelayEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    // the lime tab under the main card
    g.setColour (col::glow.withAlpha (0.3f)); g.fillRoundedRectangle (778.0f, 836.0f, 220.0f, 40.0f, 12.0f);
    g.setColour (col::lime); g.fillRoundedRectangle (784.0f, 840.0f, 208.0f, 30.0f, 10.0f);
    kit::card (g, { 14.0f, 10.0f, 1746.0f, 96.0f }, 46.0f);
    kit::lockup (g, 95.0f, 64.0f, 140.0f, "EXCLA DELAY");
    const juce::Rectangle<float> main (14.0f, 112.0f, 1746.0f, 746.0f);
    kit::card (g, main, 60.0f);
    // lime stripes in the bottom corners
    {
        juce::Path clip; clip.addRoundedRectangle (main.reduced (2.0f), 58.0f);
        g.saveState();
        g.reduceClipRegion (clip);
        g.setColour (col::lime);
        { juce::Path s; s.addQuadrilateral (16.0f, 758.0f, 26.0f, 758.0f, 114.0f, 858.0f, 92.0f, 858.0f); g.fillPath (s); }
        { juce::Path s; s.addQuadrilateral (1758.0f, 758.0f, 1748.0f, 758.0f, 1660.0f, 858.0f, 1682.0f, 858.0f); g.fillPath (s); }
        g.restoreState();
    }

    // TAP / DELAY
    kit::centred (g, "TAP", 167.0f, 443.0f, label (27.0f));
    ticks (g, { 460.0f, 322.0f }, 140.0f, 153.0f, 17);
    kit::centred (g, "DELAY", 457.0f, 518.0f, label (29.0f));

    // the LCD's bezel
    {
        const juce::Rectangle<float> bz (643.0f, 231.0f, 410.0f, 184.0f);
        juce::Path p; p.addRoundedRectangle (bz, 30.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.22f), 14, { 0, 4 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, bz.getY(), juce::Colour (0xffcfd3d8), 0, bz.getBottom(), false));
        g.fillPath (p);
        g.setColour (juce::Colour (0xffbfc4ca)); g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    // FEEDBACK
    ticks (g, { 1236.0f, 322.0f }, 140.0f, 153.0f, 17);
    const auto ends = label (21.0f, 700);
    kit::centred (g, "0", 1140.0f, 474.0f, ends);
    kit::centred (g, "200", 1340.0f, 474.0f, ends);
    kit::centred (g, "FEEDBACK", 1235.0f, 518.0f, label (29.0f));

    // the tempo light's bezel
    {
        const juce::Point<float> c (1463.0f, 178.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x, c.y - 22.0f, juce::Colour (0xffaab0b6), c.x, c.y + 22.0f, false));
        g.fillEllipse (c.x - 22.0f, c.y - 22.0f, 44.0f, 44.0f);
        g.setColour (juce::Colour (0xff1c1e21)); g.fillEllipse (c.x - 16.0f, c.y - 16.0f, 32.0f, 32.0f);
    }
    // the meter
    kit::card (g, { 1400.0f, 228.0f, 132.0f, 514.0f }, 30.0f);
    {
        const auto f = label (19.0f, 700);
        const std::pair<const char*, float> marks[] = { { "0", 304.0f }, { "-3", 353.0f }, { "-6", 404.0f }, { "-12", 474.0f }, { "-24", 549.0f }, { "-36", 606.0f }, { "-48", 661.0f } };
        for (auto [t, y] : marks) kit::centred (g, t, 1467.0f, y + 7.0f, f);
    }

    // DRY / WET, OUTPUT, ANALOG
    kit::centred (g, "0", 1577.0f, 284.0f, ends); kit::centred (g, "100", 1701.0f, 284.0f, ends);
    kit::centred (g, "DRY / WET", 1640.0f, 321.0f, label (24.0f));
    kit::centred (g, "-18", 1581.0f, 480.0f, ends); kit::centred (g, "+18", 1703.0f, 480.0f, ends);
    kit::centred (g, "OUTPUT", 1641.0f, 517.0f, label (24.0f));
    {
        const juce::Point<float> c (1645.0f, 645.0f);
        const char* names[] = { "OFF", "1", "2", "3", "4" };
        for (int i = 0; i < 5; ++i)
        {
            const float a = 1.25f * kPi + 1.5f * kPi * (float) i / 4.0f;
            g.setColour (col::inkSoft);
            g.drawLine ({ c.getPointOnCircumference (54.0f, a), c.getPointOnCircumference (62.0f, a) }, 2.0f);
            const auto lp = c.getPointOnCircumference (i == 0 ? 82.0f : 76.0f, a);
            kit::centred (g, names[i], lp.x, lp.y + 8.0f, ends);
        }
        kit::centred (g, "ANALOG", 1644.0f, 744.0f, label (24.0f));
    }

    // the lower row
    kit::hDivider (g, 57.0f, 1368.0f, 553.0f);
    kit::vDivider (g, 207.0f, 590.0f, 812.0f);
    kit::vDivider (g, 719.0f, 590.0f, 812.0f);
    for (auto [t, x] : { std::pair<const char*, float> { "DEPTH", 333.0f }, { "RATE", 575.0f }, { "HIPASS", 854.0f }, { "LOPASS", 1223.0f } })
        kit::centred (g, t, x, 599.0f, label (24.0f));
    for (auto [t, x] : { std::pair<const char*, float> { "0", 265.0f }, { "100", 397.0f }, { "0.1", 500.0f }, { "6K", 642.0f },
                         { "20 Hz", 788.0f }, { "20 kHz", 917.0f }, { "20 Hz", 1157.0f }, { "20 kHz", 1297.0f } })
        kit::centred (g, t, x, 763.0f, ends);
    auto bracket = [&g] (float x0, float x1, const char* t)
    {
        const auto f = label (24.0f);
        const float cx = 0.5f * (x0 + x1), half = draw::textWidth (f, t) * 0.5f + 16.0f;
        g.setColour (juce::Colour (0xff9aa0a6));
        juce::Path p;
        p.startNewSubPath (x0, 790.0f); p.lineTo (x0, 797.0f); p.quadraticTo (x0, 803.0f, x0 + 6.0f, 803.0f); p.lineTo (cx - half, 803.0f);
        p.startNewSubPath (cx + half, 803.0f); p.lineTo (x1 - 6.0f, 803.0f); p.quadraticTo (x1, 803.0f, x1, 797.0f); p.lineTo (x1, 790.0f);
        g.strokePath (p, juce::PathStrokeType (1.6f));
        kit::centred (g, t, cx, 811.0f, f);
    };
    bracket (292.0f, 632.0f, "MODULATION");
    bracket (817.0f, 1275.0f, "FILTERS");
}

void ExclaDelayEditor::timerCallback()
{
    meterL.setLevel (proc.outPeak[0].exchange (0.0f));
    meterR.setLevel (proc.outPeak[1].exchange (0.0f));
    led.update (proc.tickCount());
    tapPad.fade();
    lcd.refresh();
    refreshPresetName (proc.getPresetIndex());
}
