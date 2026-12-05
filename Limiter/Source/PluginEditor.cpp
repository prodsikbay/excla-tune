#include "PluginEditor.h"

using namespace ui;
namespace lim = excla::limiter;

namespace
{
    const juce::Colour kScreenTop { 0xff232521 }, kScreenBottom { 0xff151614 };
    const juce::Colour kLabel { 0xffc6c9c2 }, kDim { 0xff8f938c };
    constexpr float kRowY[7] = { 156.0f, 224.0f, 291.0f, 359.0f, 427.0f, 493.0f, 560.0f };
    constexpr float kRangeVals[3][7] = { { 0, -2, -4, -6, -8, -10, -12 }, { 0, -3, -6, -9, -12, -15, -24 }, { 0, -6, -12, -18, -24, -30, -48 } };

    juce::String minus() { return juce::String::fromUTF8 ("\xe2\x88\x92"); }
    juce::String dbText (float db, int decimals = 1)
    {
        if (db < -99.0f) return minus() + "INF";
        const float r = std::abs (db) < 0.05f ? 0.0f : db;
        return (r < 0.0f ? minus() : (r > 0.0f ? juce::String ("+") : juce::String())) + juce::String (std::abs (r), decimals);
    }
    void chevronDown (juce::Graphics& g, juce::Point<float> c, juce::Colour col)
    {
        juce::Path p; p.addTriangle (c.x - 8.0f, c.y - 4.5f, c.x + 8.0f, c.y - 4.5f, c.x, c.y + 5.5f);
        g.setColour (col); g.fillPath (p);
    }
    void raised (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        juce::Path p; p.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 10, { 0, 3 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffe9ebee), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
    }
    void litPill (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        juce::Path p; p.addRoundedRectangle (r, radius);
        juce::DropShadow (col::lime.withAlpha (0.5f), 10, { 0, 2 }).drawForPath (g, p);
        draw::chrome (g, r, radius, true, false);
    }
    kit::KnobLook bigLook()
    {
        kit::KnobLook l; l.discScale = 0.70f; l.ringScale = 0.885f; l.arcWidth = 9.0f; l.pointerWidth = 6.0f; l.pointerFrom = 0.50f; l.pointerTo = 0.90f;
        return l;
    }
    kit::KnobLook smallLook()
    {
        kit::KnobLook l; l.discScale = 0.68f; l.ringScale = 0.88f; l.arcWidth = 7.0f; l.pointerWidth = 4.5f; l.pointerFrom = 0.45f; l.pointerTo = 0.88f;
        return l;
    }
}

float ExclaLimiterEditor::yForDb (float db) const
{
    const auto& v = kRangeVals[juce::jlimit (0, 2, proc.range)];
    if (db >= 0.0f) return kRowY[0];
    for (int k = 1; k < 7; ++k)
        if (db >= v[k]) return kRowY[k - 1] + (db - v[k - 1]) / (v[k] - v[k - 1]) * (kRowY[k] - kRowY[k - 1]);
    const float slope = (kRowY[6] - kRowY[5]) / (v[6] - v[5]);
    return juce::jmin (604.0f, kRowY[6] + (db - v[6]) * slope);
}

juce::String ExclaLimiterEditor::labelFor (int k) const
{
    const float v = kRangeVals[juce::jlimit (0, 2, proc.range)][k];
    return (v < 0.0f ? minus() + juce::String (juce::roundToInt (-v)) : juce::String ("0")) + " dB";
}

void ExclaLimiterEditor::setPlain (juce::RangedAudioParameter& p, float v)
{
    p.beginChangeGesture();
    p.setValueNotifyingHost (p.convertTo0to1 (p.getNormalisableRange().snapToLegalValue (v)));
    p.endChangeGesture();
}

//==============================================================================
ExclaLimiterEditor::Display::Display (ExclaLimiterEditor& e) : ed (e)
{
    hist.assign ((size_t) (kX1 - kX0), {});
    setTooltip ("Gain reduction (lime, from the top) over the input (dark) and the output (light) of the last five seconds. "
                "Right: the output meters; above them the output peak and the most gain reduction (click to reset).");
}

void ExclaLimiterEditor::Display::tick()
{
    // new frames scroll the history
    const uint32_t w = ed.proc.frames.written();
    if (! started) { seen = w; started = true; }
    uint32_t avail = w - seen;
    if (avail > (uint32_t) hist.size()) { seen = w - (uint32_t) hist.size(); avail = (uint32_t) hist.size(); }
    for (uint32_t i = 0; i < avail; ++i)
    {
        hist[(size_t) head] = ed.proc.frames.at (seen + i);
        head = (head + 1) % (int) hist.size();
    }
    seen = w;
    for (int c = 0; c < 2; ++c)
    {
        const float pk = ed.proc.takePeak (c, ed.proc.meterTruePeak);
        level[c] = juce::jmax (pk, level[c] * 0.88f);
        hold[c] = juce::jmax (hold[c], pk);
    }
    peakHold = juce::jmax (hold[0], hold[1]);
    grHold = juce::jmax (grHold, ed.proc.gainReduction());
    repaint();
}

void ExclaLimiterEditor::Display::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position + getPosition().toFloat();
    if (p.x > 1390.0f && p.y < 165.0f) { hold[0] = hold[1] = peakHold = 0.0f; grHold = 0.0f; }
}

void ExclaLimiterEditor::Display::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::translation (-(float) getX(), -(float) getY()));
    const juce::Rectangle<float> screen { 32.0f, 118.0f, 1472.0f, 490.0f };
    g.saveState();
    { juce::Path clip; clip.addRoundedRectangle (screen, 24.0f); g.reduceClipRegion (clip); }

    // grid rows and their labels
    const auto lf = Fonts::inter (21.0f, 500);
    for (int k = 0; k < 7; ++k)
    {
        g.setColour (juce::Colours::white.withAlpha (k == 0 ? 0.0f : 0.05f));
        g.fillRect (40.0f, kRowY[k], 1252.0f, 1.0f);
        const auto t = ed.labelFor (k);
        draw::textAt (g, t, 1354.0f - draw::textWidth (lf, t), kRowY[k] + 7.0f, lf, kLabel);
    }

    // levels: the input (after GAIN) dark, the output lighter
    const int n = (int) hist.size();
    auto levelPath = [&] (bool input)
    {
        juce::Path p;
        p.startNewSubPath (kX0, 604.0f);
        for (int i = 0; i < n; ++i)
        {
            const auto& f = hist[(size_t) ((head + i) % n)];
            const float v = input ? f.in : f.out;
            const float y = v > 1.0e-6f ? ed.yForDb (juce::Decibels::gainToDecibels (v)) : 604.0f;
            p.lineTo (kX0 + (float) i, y);
        }
        p.lineTo (kX0 + (float) n, 604.0f); p.closeSubPath();
        return p;
    };
    if (ed.proc.showWaveform)
    {
        g.setColour (juce::Colour (0xff3a3d36)); g.fillPath (levelPath (true));
        g.setColour (juce::Colour (0xff6b7163).withAlpha (0.55f)); g.fillPath (levelPath (false));
    }

    // gain reduction, from the 0 dB line down
    juce::Path gr, edge;
    gr.startNewSubPath (kX0, kRowY[0]);
    for (int i = 0; i < n; ++i)
    {
        const auto& f = hist[(size_t) ((head + i) % n)];
        const float y = ed.yForDb (-f.gr);
        gr.lineTo (kX0 + (float) i, y);
        if (i == 0) edge.startNewSubPath (kX0, y); else edge.lineTo (kX0 + (float) i, y);
    }
    gr.lineTo (kX0 + (float) n, kRowY[0]); gr.closeSubPath();
    g.setGradientFill (juce::ColourGradient (col::lime.withAlpha (0.55f), 0, kRowY[0], col::lime.withAlpha (0.12f), 0, 420.0f, false));
    g.fillPath (gr);
    g.setColour (col::glow.withAlpha (0.25f)); g.strokePath (edge, juce::PathStrokeType (6.0f));
    g.setColour (col::lime); g.strokePath (edge, juce::PathStrokeType (2.2f));
    // the 0 dB line
    g.setColour (col::lime.withAlpha (0.25f)); g.fillRect (36.0f, kRowY[0] - 3.0f, 1262.0f, 6.0f);
    g.setColour (col::lime); g.fillRect (36.0f, kRowY[0] - 1.0f, 1262.0f, 2.5f);

    // GAIN's label under its pill
    kit::centred (g, "GAIN", 120.0f, 591.0f, Fonts::inter (19.0f, 600), kLabel);

    // output meters
    const float top = 168.0f, bottom = 594.0f;
    for (int c = 0; c < 2; ++c)
    {
        const juce::Rectangle<float> tube { c == 0 ? 1408.0f : 1458.0f, top, 32.0f, bottom - top };
        g.setColour (juce::Colour (0xff111210)); g.fillRoundedRectangle (tube, 6.0f);
        g.setColour (juce::Colour (0xff3a3d37)); g.drawRoundedRectangle (tube, 6.0f, 1.2f);
        const auto in = tube.reduced (4.0f);
        const float db = juce::Decibels::gainToDecibels (level[c], -100.0f);
        const float y = juce::jlimit (in.getY(), in.getBottom(), in.getY() + (-db / 48.0f) * in.getHeight());
        // unlit segments, then the lit part
        for (float sy = in.getY(); sy < in.getBottom(); sy += 8.0f)
        {
            const bool lit = sy + 6.0f > y;
            g.setColour (lit ? (db > 0.0f && sy < in.getY() + 8.0f ? juce::Colour (0xffff4b3e) : col::lime) : juce::Colour (0xff23251f));
            g.fillRect (in.getX(), sy, in.getWidth(), 6.0f);
        }
        if (level[c] > 1.0e-5f) { g.setColour (col::glow.withAlpha (0.15f)); g.fillRect (in.withTop (y)); }
        const float hy = juce::jlimit (in.getY(), in.getBottom(), in.getY() + (-juce::Decibels::gainToDecibels (hold[c], -100.0f) / 48.0f) * in.getHeight());
        if (hold[c] > 1.0e-5f) { g.setColour (juce::Colours::white.withAlpha (0.8f)); g.fillRect (in.getX(), hy - 1.0f, in.getWidth(), 2.0f); }
    }
    // readouts: the output peak (true peak with TP) and the most gain reduction
    const auto rf = Fonts::inter (22.0f, 700);
    const float pk = juce::Decibels::gainToDecibels (peakHold, -200.0f);
    const auto pt = dbText (pk);
    const bool over = pk > ed.plain (ed.P (LimIDs::out)) + 0.005f;
    draw::textAt (g, pt, 1424.0f - draw::textWidth (rf, pt) * 0.5f, 151.0f, rf, over ? juce::Colour (0xffff5a4e) : col::lime);
    const auto gt = grHold > 0.05f ? minus() + juce::String (grHold, 1) : juce::String ("0.0");
    draw::textAt (g, gt, 1476.0f - draw::textWidth (rf, gt) * 0.5f, 151.0f, rf, juce::Colour (0xffe4e7e1));
    g.restoreState();
}

//==============================================================================
void ExclaLimiterEditor::Menu::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    if (lime) litPill (g, r, r.getHeight() * 0.45f); else raised (g, r, r.getHeight() * 0.42f);
    g.setColour (col::ink); g.setFont (Fonts::inter (fontPx, 700));
    g.drawText (shown(), r.reduced (14.0f, 0.0f).withTrimmedRight (24.0f), juce::Justification::centred, true);
    chevronDown (g, { r.getRight() - 26.0f, r.getCentreY() }, col::ink);
}

void ExclaLimiterEditor::Menu::mouseDown (const juce::MouseEvent&)
{
    if (! items) return;
    const auto list = items();
    const int v = value ? value() : -1;
    juce::PopupMenu m;
    for (int i = 0; i < list.size(); ++i) m.addItem (list[i], true, i == v, [this, i] { if (choose) choose (i); repaint(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()));
}

void ExclaLimiterEditor::HistoryPill::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    raised (g, r, r.getHeight() * 0.5f);
    g.setColour (col::divider); g.fillRect (r.getCentreX(), r.getY() + 10.0f, 1.0f, r.getHeight() - 20.0f);
    auto arrow = [&g] (juce::Point<float> c, bool redo, bool ok)
    {
        juce::Path p; p.addCentredArc (c.x, c.y + 2.0f, 10.0f, 10.0f, 0, -1.57f, 1.9f, true);
        juce::Path head; head.addTriangle (c.x - 16.5f, c.y - 1.0f, c.x - 3.5f, c.y - 1.0f, c.x - 10.0f, c.y + 8.0f);
        if (redo) { const auto t = juce::AffineTransform::scale (-1.0f, 1.0f, c.x, c.y); p.applyTransform (t); head.applyTransform (t); }
        g.setColour (ok ? col::ink : juce::Colour (0xffa9aeb4));
        g.strokePath (p, { 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.fillPath (head);
    };
    arrow ({ r.getX() + r.getWidth() * 0.27f, r.getCentreY() }, false, undoOk);
    arrow ({ r.getX() + r.getWidth() * 0.73f, r.getCentreY() }, true, redoOk);
}

void ExclaLimiterEditor::HistoryPill::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    if (e.position.x < (float) getWidth() * 0.5f) ed.proc.undo(); else ed.proc.redo();
}

void ExclaLimiterEditor::ABPill::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    raised (g, r, r.getHeight() * 0.5f);
    const juce::Rectangle<float> seg { 3.0f, 3.0f, 60.0f, r.getHeight() - 4.0f };
    litPill (g, seg, seg.getHeight() * 0.5f);
    const int ab = ed.proc.abSlot();
    const auto on = Fonts::inter (23.0f, 800), off = Fonts::inter (23.0f, 500);
    const float wA = draw::textWidth (ab == 0 ? on : off, "A"), wS = draw::textWidth (off, "/"), wB = draw::textWidth (ab == 1 ? on : off, "B");
    float x = seg.getCentreX() - (wA + wS + wB) * 0.5f;
    const float base = seg.getCentreY() + 8.0f;
    draw::textAt (g, "A", x, base, ab == 0 ? on : off, col::ink); x += wA;
    draw::textAt (g, "/", x, base, off, col::ink); x += wS;
    draw::textAt (g, "B", x, base, ab == 1 ? on : off, col::ink);
    draw::text (g, "Copy", { 66.0f, 3.0f, 66.0f, r.getHeight() - 4.0f }, Fonts::inter (22.0f, 700), flash > 0 ? col::limeEdge : col::ink);
}

void ExclaLimiterEditor::ABPill::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    if (e.position.x < 64.0f) ed.proc.switchAB();
    else { ed.proc.copyAB(); flash = 12; }
    repaint();
}

void ExclaLimiterEditor::IconToggle::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = isOn && isOn();
    if (on) litPill (g, r, 14.0f); else raised (g, r, 14.0f);
    if (icon) icon (g, r, on);
}

void ExclaLimiterEditor::ViewChips::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    raised (g, r, 14.0f);
    const juce::Rectangle<float> tp { r.getX() + 2.0f, r.getY() + 2.0f, 56.0f, r.getHeight() - 4.0f };
    if (ed.proc.meterTruePeak) litPill (g, tp, 12.0f);
    draw::text (g, "TP", tp, Fonts::inter (21.0f, 800), col::ink);
    g.setColour (col::divider);
    g.fillRect (r.getX() + 59.0f, r.getY() + 8.0f, 1.0f, r.getHeight() - 16.0f);
    g.fillRect (r.getX() + 114.0f, r.getY() + 8.0f, 1.0f, r.getHeight() - 16.0f);
    // the waveform icon
    const float cx = r.getX() + 87.0f, cy = r.getCentreY();
    const float hs[] = { 3.0f, 7.0f, 11.0f, 6.0f, 13.0f, 5.0f, 9.0f };
    g.setColour (ed.proc.showWaveform ? col::ink : juce::Colour (0xffa9aeb4));
    for (int i = 0; i < 7; ++i) g.fillRoundedRectangle (cx - 15.0f + (float) i * 5.0f, cy - hs[i], 2.6f, 2.0f * hs[i], 1.2f);
    static const int rv[] = { 12, 24, 48 };
    const auto t = minus() + juce::String (rv[juce::jlimit (0, 2, ed.proc.range)]) + " dB";
    draw::text (g, t, { r.getX() + 115.0f, r.getY(), r.getWidth() - 115.0f, r.getHeight() }, Fonts::inter (21.0f, 700), col::ink);
}

void ExclaLimiterEditor::ViewChips::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    if (e.position.x < 60.0f) ed.proc.meterTruePeak = ! ed.proc.meterTruePeak;
    else if (e.position.x < 115.0f) ed.proc.showWaveform = ! ed.proc.showWaveform;
    else ed.proc.range = (ed.proc.range + 1) % 3;
    repaint();
}

void ExclaLimiterEditor::Advanced::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool any = ed.plain (ed.P (LimIDs::dc)) > 0.5f || ed.plain (ed.P (LimIDs::audition)) > 0.5f;
    if (any) litPill (g, r, 14.0f); else raised (g, r, 14.0f);
    g.setColour (col::divider); g.fillRect (r.getX() + 36.0f, r.getY() + 9.0f, 1.0f, r.getHeight() - 18.0f);
    juce::Path p; const float cx = r.getX() + 18.0f, cy = r.getCentreY();
    p.startNewSubPath (cx - 4.0f, cy - 8.0f); p.lineTo (cx + 4.0f, cy); p.lineTo (cx - 4.0f, cy + 8.0f);
    g.setColour (col::ink); g.strokePath (p, { 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    draw::text (g, "ADVANCED", r.withTrimmedLeft (37.0f), Fonts::inter (15.5f, 800), col::ink);
}

void ExclaLimiterEditor::Advanced::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    juce::PopupMenu m;
    const bool dc = ed.plain (ed.P (LimIDs::dc)) > 0.5f, au = ed.plain (ed.P (LimIDs::audition)) > 0.5f;
    m.addSectionHeader ("Advanced");
    m.addItem ("DC offset filter", true, dc, [this, dc] { ed.setPlain (ed.P (LimIDs::dc), dc ? 0.0f : 1.0f); repaint(); });
    m.addItem ("Audition limiting (hear what is taken away)", true, au, [this, au] { ed.setPlain (ed.P (LimIDs::audition), au ? 0.0f : 1.0f); repaint(); });
    m.addSeparator();
    m.addItem ("Reset loudness", [this] { ed.proc.resetLoudness(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

//==============================================================================
ExclaLimiterEditor::Value::Value (juce::RangedAudioParameter& p, std::function<juce::String (float)> text, bool darkPill)
    : param (p), att (p, [this] (float) { repaint(); }), textFor (std::move (text)), dark (darkPill)
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void ExclaLimiterEditor::Value::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    if (dark)
    {
        g.setColour (juce::Colour (0xff0d0e0c)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (juce::Colour (0xff50544b)); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.3f);
    }
    if (editor != nullptr) return;
    draw::text (g, textFor (param.convertFrom0to1 (param.getValue())), r, Fonts::inter (dark ? 22.0f : 21.0f, 700), dark ? col::lime : col::ink);
}

void ExclaLimiterEditor::Value::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isAltDown()) { att.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); return; }
    dragging = true; startNorm = param.getValue(); att.beginGesture();
}

void ExclaLimiterEditor::Value::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float span = e.mods.isShiftDown() ? 1500.0f : 300.0f;
    att.setValueAsPartOfGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, startNorm - (float) e.getDistanceFromDragStartY() / span)));
}

void ExclaLimiterEditor::Value::mouseUp (const juce::MouseEvent&) { if (dragging) att.endGesture(); dragging = false; }

void ExclaLimiterEditor::Value::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float step = (e.mods.isShiftDown() ? 0.002f : 0.01f) * (w.deltaY > 0 ? 1.0f : w.deltaY < 0 ? -1.0f : 0.0f);
    att.setValueAsCompleteGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValue() + step)));
}

void ExclaLimiterEditor::Value::mouseDoubleClick (const juce::MouseEvent&)
{
    dragging = false;
    editor = std::make_unique<juce::TextEditor>();
    editor->setJustification (juce::Justification::centred);
    editor->setFont (Fonts::inter (20.0f, 700));
    editor->setText (param.getCurrentValueAsText(), false);
    editor->selectAll();
    editor->onReturnKey = [this] { commit(); };
    editor->onFocusLost = [this] { commit(); };
    // (the SafePointer is made here, outside the inner lambda: MSVC mis-reads 'this' in a nested init-capture)
    editor->onEscapeKey = [safe = juce::Component::SafePointer<Value> (this)] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->editor.reset(); safe->repaint(); } }); };
    addAndMakeVisible (*editor);
    editor->setBounds (getLocalBounds().reduced (4));
    editor->grabKeyboardFocus();
    repaint();
}

void ExclaLimiterEditor::Value::commit()
{
    if (editor == nullptr) return;
    const auto t = editor->getText().trim();
    if (t.containsAnyOf ("0123456789")) att.setValueAsCompleteGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValueForText (t))));
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Value> (this)] { if (safe != nullptr) { safe->editor.reset(); safe->repaint(); } });
}

//==============================================================================
ExclaLimiterEditor::ExclaLimiterEditor (ExclaLimiterProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p), display (*this),
      gainVal (P (LimIDs::gain), [] (float v) { return dbText (v) + " dB"; }, true),
      outVal (P (LimIDs::out), [] (float v) { return "Out: " + dbText (v) + " dB"; }, false),
      lookKnob (bigLook()), attKnob (bigLook()), relKnob (bigLook()), linkTKnob (smallLook()), linkRKnob (smallLook()),
      lookAtt (P (LimIDs::lookahead), lookKnob), attAtt (P (LimIDs::attack), attKnob), relAtt (P (LimIDs::release), relKnob),
      linkTAtt (P (LimIDs::linkT), linkTKnob), linkRAtt (P (LimIDs::linkR), linkRKnob),
      history (*this), abPill (*this), chips (*this), advanced (*this)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    canvas.addAndMakeVisible (display);
    canvas.addAndMakeVisible (gainVal);
    gainVal.setTooltip ("GAIN: how hard the signal is pushed into the limiter (0 to +30 dB). Drag, scroll, double-click to type, alt-click resets.");
    for (auto* k : { &lookKnob, &attKnob, &relKnob, &linkTKnob, &linkRKnob }) { canvas.addAndMakeVisible (k); k->setPopupDisplayEnabled (false, false, nullptr); }
    lookKnob.setDoubleClickReturnValue (true, 2.0);
    attKnob.setDoubleClickReturnValue (true, 0.05);
    relKnob.setDoubleClickReturnValue (true, 0.5);
    linkTKnob.setDoubleClickReturnValue (true, 75.0);
    linkRKnob.setDoubleClickReturnValue (true, 100.0);
    lookKnob.setTooltip ("LOOKAHEAD: how early the gain starts to fall before a peak (0 to 5 ms). More is cleaner; less keeps the front of transients.");
    attKnob.setTooltip ("ATTACK: how quickly the leveling stage takes over when the music stays loud (0 to 10 s)");
    relKnob.setTooltip ("RELEASE: how quickly the gain comes back (0 to 10 s); it also scales the style's own transient release");
    linkTKnob.setTooltip ("CHANNEL LINKING, TRANSIENTS: how much one channel's peaks pull the other down (0 % = each on its own)");
    linkRKnob.setTooltip ("CHANNEL LINKING, RELEASE: how much the two channels share the leveling and the recovery");

    styleMenu.lime = true; styleMenu.fontPx = 21.0f;
    styleMenu.value = [this] { return juce::roundToInt (plain (P (LimIDs::style))); };
    styleMenu.items = [] { return juce::StringArray { "Transparent", "Punchy", "Dynamic", "Allround", "Aggressive", "Modern", "Bus", "Safe" }; };
    styleMenu.choose = [this] (int i) { setPlain (P (LimIDs::style), (float) i); };
    styleMenu.setTooltip ("STYLE: the character of the limiting. Transparent and Safe are gentle, Punchy and Aggressive keep the hit, Bus glues, Modern is the all-rounder.");
    loudMenu.fontPx = 18.0f;
    loudMenu.value = [this] { return proc.loudMode; };
    loudMenu.items = [] { return juce::StringArray { "Momentary", "Short-term", "Integrated", "Reset loudness" }; };
    loudMenu.choose = [this] (int i) { if (i == 3) proc.resetLoudness(); else proc.loudMode = i; };
    loudMenu.text = [this]
    {
        const float l = proc.loudness (proc.loudMode);
        static const char* tag[] = { "M", "S", "I" };
        return juce::String (tag[juce::jlimit (0, 2, proc.loudMode)]) + "  " + (l < -99.0f ? minus() + "INF" : dbText (l)) + " LUFS";
    };
    loudMenu.setTooltip ("Loudness of the output (ITU-R BS.1770): momentary (0.4 s), short-term (3 s) or integrated since the last reset");
    tpMenu.fontPx = 20.0f;
    tpMenu.value = [this] { return plain (P (LimIDs::truePeak)) > 0.5f ? 0 : 1; };
    tpMenu.items = [] { return juce::StringArray { "True Peak Limiting", "Sample Peak Limiting" }; };
    tpMenu.choose = [this] (int i) { setPlain (P (LimIDs::truePeak), i == 0 ? 1.0f : 0.0f); };
    tpMenu.setTooltip ("True peak limiting keeps the peaks between samples under OUT too (it runs at least 2x oversampled)");
    osMenu.value = [this] { return juce::roundToInt (plain (P (LimIDs::os))); };
    osMenu.items = [] { return juce::StringArray { "Off", "2x", "4x", "8x" }; };
    osMenu.choose = [this] (int i) { setPlain (P (LimIDs::os), (float) i); };
    osMenu.setTooltip ("Oversampling: less aliasing when limiting hard, more CPU and latency. With true peak limiting, Off still runs at 2x.");
    ditherMenu.fontPx = 18.0f;
    ditherMenu.value = [this] { return juce::roundToInt (plain (P (LimIDs::dither))); };
    ditherMenu.items = [] { return juce::StringArray { "Off", "16 bit", "16 bit NS", "20 bit", "24 bit" }; };
    ditherMenu.choose = [this] (int i) { setPlain (P (LimIDs::dither), (float) i); };
    ditherMenu.setTooltip ("Dither for the final bit depth (NS: noise shaped). Use it on the last bounce only.");
    for (auto* m : { &styleMenu, &loudMenu, &tpMenu, &osMenu, &ditherMenu }) canvas.addAndMakeVisible (m);

    canvas.addAndMakeVisible (history);
    canvas.addAndMakeVisible (abPill);
    canvas.addAndMakeVisible (chips);
    canvas.addAndMakeVisible (advanced);
    canvas.addAndMakeVisible (outVal);
    history.setTooltip ("Undo / redo");
    abPill.setTooltip ("A / B: two settings to compare. COPY puts this one into the other slot.");
    chips.setTooltip ("TP: meters show true peaks (or sample peaks). The waveform shows or hides the levels. The range sets the display's scale.");
    advanced.setTooltip ("Advanced: DC offset filter, audition limiting, reset loudness");
    outVal.setTooltip ("OUT: the ceiling the output never passes (-30 to 0 dB). Drag, scroll, double-click to type, alt-click resets.");

    unityBtn.isOn = [this] { return plain (P (LimIDs::unity)) > 0.5f; };
    unityBtn.onClick = [this] { setPlain (P (LimIDs::unity), plain (P (LimIDs::unity)) > 0.5f ? 0.0f : 1.0f); };
    unityBtn.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        g.setColour (col::ink);
        g.fillRoundedRectangle (c.x - 11.0f, c.y - 11.0f, 22.0f, 3.2f, 1.5f);
        juce::Path tray; tray.startNewSubPath (c.x - 11.0f, c.y - 3.0f); tray.lineTo (c.x - 11.0f, c.y + 10.0f); tray.lineTo (c.x + 11.0f, c.y + 10.0f); tray.lineTo (c.x + 11.0f, c.y - 3.0f);
        g.strokePath (tray, { 2.8f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded });
        g.fillRect (c.x - 5.0f, c.y + 1.5f, 10.0f, 3.0f);
    };
    unityBtn.setTooltip ("UNITY GAIN: plays the result back at the level that went in, so you hear the limiting and not the loudness (monitoring only)");
    expandBtn.isOn = [] { return false; };
    expandBtn.onClick = [this]
    {
        const float target = uiScale < 0.95f ? 1.0f : 0.6f;
        setSize (juce::roundToInt (kW * target), juce::roundToInt (kH * target));
    };
    expandBtn.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        g.setColour (col::ink);
        g.drawLine (c.x - 9.0f, c.y - 9.0f, c.x + 9.0f, c.y + 9.0f, 2.6f);
        juce::Path h;
        h.addTriangle (c.x - 12.0f, c.y - 12.0f, c.x - 2.0f, c.y - 12.0f, c.x - 12.0f, c.y - 2.0f);
        h.addTriangle (c.x + 12.0f, c.y + 12.0f, c.x + 2.0f, c.y + 12.0f, c.x + 12.0f, c.y + 2.0f);
        g.fillPath (h);
    };
    expandBtn.setTooltip ("Full size / smaller window");
    canvas.addAndMakeVisible (unityBtn);
    canvas.addAndMakeVisible (expandBtn);

    attachHeader (proc.apvts, LimIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 22.0f;
    guide.title = "EXCLA LIMITER";
    guide.subtitle = "TRUE PEAK LOOKAHEAD LIMITER";
    guide.cardW = 1240.0f; guide.cardH = 820.0f; guide.headW = 190.0f;
    guide.lines = {
        "GAIN  Pushes the signal into the limiter (the pill on the display). OUT (bottom right) is the ceiling the output never passes.",
        "STYLE  The character: Transparent, Punchy, Dynamic, Allround, Aggressive, Modern, Bus or Safe. Each balances a fast transient stage against a slower leveling stage.",
        "LOOKAHEAD  How early the gain starts falling before a peak (0 to 5 ms). The latency stays the same whatever you set.",
        "ATTACK / RELEASE  The leveling stage's times; RELEASE also scales the style's transient release. Longer is smoother, shorter is louder.",
        "LINKING  How much the channels share the gain reduction: TRANSIENTS for peaks, RELEASE for leveling and recovery. 100 % keeps the stereo image still.",
        "TRUE PEAK  Keeps the peaks between samples under OUT (runs at least 2x). Oversampling 2x to 8x lowers aliasing when you limit hard.",
        "DISPLAY  Lime from the top is gain reduction; dark is the input after GAIN, light is the output. TP / waveform / range chips set the view. Loudness bottom left.",
        "TOOLS  Dither for the final bounce, UNITY GAIN to compare at equal level, ADVANCED for a DC filter and audition. Undo / redo and A / B at the top.",
    };

    layout();
    finishSetup (proc.uiScale, 0.4f, 1.0f);
}

ExclaLimiterEditor::~ExclaLimiterEditor() { stopTimer(); }

void ExclaLimiterEditor::layout()
{
    history.setBounds (722, 22, 104, 52);
    abPill.setBounds (836, 22, 136, 52);
    presetBar.setBounds (1003, 22, 326, 52);
    power.setBounds (1356, 16, 64, 64);
    gear.setBounds (1444, 16, 64, 64);
    display.setBounds (32, 118, 1472, 490);
    gainVal.setBounds (60, 520, 122, 46);
    styleMenu.setBounds (36, 718, 178, 46);
    lookKnob.setBounds (267, 680, 128, 128);
    attKnob.setBounds (450, 680, 128, 128);
    relKnob.setBounds (633, 680, 128, 128);
    linkTKnob.setBounds (820, 707, 92, 92);
    linkRKnob.setBounds (966, 707, 92, 92);
    advanced.setBounds (1106, 708, 130, 48);
    chips.setBounds (1292, 808, 212, 46);
    loudMenu.setBounds (36, 902, 198, 46);
    tpMenu.setBounds (264, 902, 256, 46);
    osMenu.setBounds (758, 902, 112, 46);
    ditherMenu.setBounds (1040, 902, 120, 46);
    unityBtn.setBounds (1226, 902, 48, 46);
    outVal.setBounds (1300, 902, 140, 46);
    expandBtn.setBounds (1452, 902, 48, 46);
}

void ExclaLimiterEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    kit::lockup (g, 57.0f, 52.0f, 140.0f, "EXCLA LIMITER");

    // the display
    kit::card (g, { 14.0f, 100.0f, 1508.0f, 524.0f }, 34.0f);
    const juce::Rectangle<float> screen { 32.0f, 118.0f, 1472.0f, 490.0f };
    juce::Path sp; sp.addRoundedRectangle (screen, 24.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.30f), 12, { 0, 3 }).drawForPath (g, sp);
    g.setGradientFill (juce::ColourGradient (kScreenTop, 0, screen.getY(), kScreenBottom, 0, screen.getBottom(), false));
    g.fillPath (sp);
    g.saveState(); g.reduceClipRegion (sp);
    for (float x = 100.0f; x < 1292.0f; x += 148.0f) { g.setColour (juce::Colours::white.withAlpha (0.025f)); g.fillRect (x, 160.0f, 1.0f, 440.0f); }
    g.restoreState();

    // the controls
    kit::card (g, { 16.0f, 632.0f, 1232.0f, 226.0f }, 30.0f);
    const auto tf = Fonts::inter (22.0f, 800);
    kit::centred (g, "STYLE", 125.0f, 692.0f, tf);
    kit::centred (g, "LOOKAHEAD", 331.0f, 667.0f, tf);
    kit::centred (g, "ATTACK", 514.0f, 667.0f, tf);
    kit::centred (g, "RELEASE", 697.0f, 667.0f, tf);
    kit::centred (g, "CHANNEL LINKING", 940.0f, 667.0f, tf);
    g.setColour (col::inkMuted); g.fillRect (810.0f, 659.0f, 26.0f, 1.5f); g.fillRect (1044.0f, 659.0f, 26.0f, 1.5f);
    const auto sf = Fonts::inter (16.5f, 700);
    kit::centred (g, "TRANSIENTS", 866.0f, 696.0f, sf);
    kit::centred (g, "RELEASE", 1012.0f, 696.0f, sf);
    const auto nf = Fonts::inter (19.0f, 600);
    auto ends = [&] (float cx, float spread, float y, const char* a, const char* b)
    {
        kit::centred (g, a, cx - spread, y, nf); kit::centred (g, b, cx + spread, y, nf);
    };
    ends (331.0f, 50.0f, 828.0f, "0 ms", "5 ms");
    ends (514.0f, 47.0f, 828.0f, "0 s", "10 s");
    ends (697.0f, 47.0f, 828.0f, "0 s", "10 s");
    ends (866.0f, 36.0f, 826.0f, "0 %", "100%");
    ends (1012.0f, 36.0f, 826.0f, "0 %", "100%");
    for (float x : { 237.0f, 425.0f, 607.0f, 789.0f, 1090.0f }) kit::vDivider (g, x, 655.0f, 830.0f);

    // the bottom bar
    kit::card (g, { 16.0f, 882.0f, 1504.0f, 88.0f }, 30.0f);
    for (float x : { 568.0f, 917.0f, 1189.0f, 1292.0f }) kit::vDivider (g, x, 907.0f, 944.0f);
    const auto bf = Fonts::inter (21.0f, 600);
    draw::textAt (g, "Oversampling:", 742.0f - draw::textWidth (bf, "Oversampling:"), 933.0f, bf, col::ink);
    draw::textAt (g, "Dither:", 1024.0f - draw::textWidth (bf, "Dither:"), 933.0f, bf, col::ink);

    // the lime rails along the bottom edge
    g.setColour (col::glow.withAlpha (0.35f));
    g.fillRoundedRectangle (18.0f, 984.0f, 600.0f, 16.0f, 8.0f); g.fillRoundedRectangle (918.0f, 984.0f, 600.0f, 16.0f, 8.0f);
    g.setColour (col::lime);
    g.fillRoundedRectangle (20.0f, 986.0f, 596.0f, 11.0f, 5.5f); g.fillRoundedRectangle (920.0f, 986.0f, 596.0f, 11.0f, 5.5f);
    kit::slashes (g, 712.0f, 970.0f, 30.0f, 28.0f, 10.0f, 3);
}

void ExclaLimiterEditor::timerCallback()
{
    proc.historyTick();
    display.tick();
    for (auto* m : { &styleMenu, &loudMenu, &tpMenu, &osMenu, &ditherMenu }) m->poll();
    unityBtn.poll();
    const bool u = proc.canUndo(), r = proc.canRedo();
    if (u != history.undoOk || r != history.redoOk) { history.undoOk = u; history.redoOk = r; history.repaint(); }
    if (abPill.flash > 0 && --abPill.flash == 0) abPill.repaint();
    if (proc.abSlot() != lastAb) { lastAb = proc.abSlot(); abPill.repaint(); }
    if (proc.range != lastRange) { lastRange = proc.range; chips.repaint(); }
    advanced.repaint();
    refreshPresetName (proc.getPresetIndex());
}
