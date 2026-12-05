#include "PluginEditor.h"

using namespace ui;

//==============================================================================
float ExclaMV2Editor::Scale::yFor (float value) const
{
    // v runs in one direction (rising or falling); find the segment
    const bool rising = v.back() > v.front();
    if (rising ? value <= v.front() : value >= v.front()) return y.front();
    for (size_t i = 1; i < v.size(); ++i)
        if (rising ? value <= v[i] : value >= v[i])
            return y[i - 1] + (value - v[i - 1]) / (v[i] - v[i - 1]) * (y[i] - y[i - 1]);
    return y.back();
}

float ExclaMV2Editor::Scale::valueFor (float yPos) const
{
    const bool down = y.back() > y.front();
    if (down ? yPos <= y.front() : yPos >= y.front()) return v.front();
    for (size_t i = 1; i < y.size(); ++i)
        if (down ? yPos <= y[i] : yPos >= y[i])
            return v[i - 1] + (yPos - y[i - 1]) / (y[i] - y[i - 1]) * (v[i] - v[i - 1]);
    return v.back();
}

namespace
{
    // a dark pill with a light rim (the faders' value and the readouts)
    void darkPill (juce::Graphics& g, juce::Rectangle<float> r)
    {
        juce::Path p; p.addRoundedRectangle (r, 15.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.22f), 12, { 0, 4 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffd5d9de), 0, r.getBottom(), false));
        g.fillPath (p);
        const auto in = r.reduced (4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff24272b), 0, in.getY(), juce::Colour (0xff0d0e10), 0, in.getBottom(), false));
        g.fillRoundedRectangle (in, 11.0f);
    }
    juce::String oneDecimal (float v) { return juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1); }
}

//==============================================================================
ExclaMV2Editor::PillFader::PillFader (juce::RangedAudioParameter& p, const Scale& s, float lx, float px, bool right)
    : param (p), att (p, [this] (float) { repaint(); }), scale (s), lineX (lx), pillX (px), pointerRight (right)
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

juce::Rectangle<float> ExclaMV2Editor::PillFader::pill() const
{
    const float y = scale.yFor (value()) - (float) getY();
    return { pillX, y - 29.0f, 140.0f, 58.0f };
}

bool ExclaMV2Editor::PillFader::hitTest (int x, int y)
{
    const auto pt = juce::Point<float> ((float) x, (float) y);
    return pill().expanded (6.0f).contains (pt) || std::abs (pt.x - lineX) < 14.0f;
}

void ExclaMV2Editor::PillFader::paint (juce::Graphics& g)
{
    const float y0 = scale.y.front() - (float) getY(), y1 = scale.y.back() - (float) getY();
    g.setColour (col::ink);
    g.fillRoundedRectangle (lineX - 2.0f, std::min (y0, y1), 4.0f, std::abs (y1 - y0), 2.0f);
    const auto r = pill();
    darkPill (g, r);
    draw::text (g, oneDecimal (value()), r, Fonts::inter (30.0f, 600), col::lime);
    // the pointer to the scale
    juce::Path t; const float cy = r.getCentreY();
    if (pointerRight) { const float x = r.getRight() + 5.0f; t.addTriangle (x, cy - 9.0f, x, cy + 9.0f, x + 13.0f, cy); }
    else { const float x = r.getX() - 5.0f; t.addTriangle (x, cy - 9.0f, x, cy + 9.0f, x - 13.0f, cy); }
    g.setColour (juce::Colour (0xff9aa0a7)); g.fillPath (t);
}

void ExclaMV2Editor::PillFader::mouseDown (const juce::MouseEvent& e)
{
    dragging = true;
    // a click on the line jumps the pill there; a click on the pill drags it from where it is
    if (! pill().expanded (6.0f).contains (e.position))
        att.setValueAsCompleteGesture (scale.valueFor (e.position.y + (float) getY()));
    startY = scale.yFor (value());
    att.beginGesture();
}

void ExclaMV2Editor::PillFader::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float dy = (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.2f : 1.0f);
    att.setValueAsPartOfGesture (std::round (scale.valueFor (startY + dy) * 10.0f) / 10.0f);
}

void ExclaMV2Editor::PillFader::mouseUp (const juce::MouseEvent&) { if (dragging) att.endGesture(); dragging = false; }
void ExclaMV2Editor::PillFader::mouseDoubleClick (const juce::MouseEvent&) { att.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); }

void ExclaMV2Editor::PillFader::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const float step = (w.deltaY > 0 ? 0.5f : -0.5f) * (scale.v.back() > scale.v.front() ? 1.0f : -1.0f) * (scale.y.back() > scale.y.front() ? -1.0f : 1.0f);
    att.setValueAsCompleteGesture (param.getNormalisableRange().snapToLegalValue (value() + step));
}

//==============================================================================
void ExclaMV2Editor::Bar::set (float value)
{
    if (std::abs (value - shown) > 0.05f) { shown = value; repaint(); }
}

void ExclaMV2Editor::Bar::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    juce::Path outer; outer.addRoundedRectangle (r.reduced (1.0f), r.getWidth() * 0.45f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.12f), 10, { 0, 3 }).drawForPath (g, outer);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffd2d6db), 0, r.getBottom(), false));
    g.fillPath (outer);
    const auto t = r.reduced (10.0f);
    const float rad = t.getWidth() * 0.45f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff353a33), t.getX(), 0, juce::Colour (0xff1e211d), t.getRight(), 0, false));
    g.fillRoundedRectangle (t, rad);
    // the lit part, clipped to the tube
    const float yv = scale.yFor (shown) - (float) getY();
    const float yA = std::min (scale.y.front(), scale.y.back()) - (float) getY(), yB = std::max (scale.y.front(), scale.y.back()) - (float) getY();
    const bool empty = top ? yv <= yA + 0.5f : yv >= yB - 0.5f;   // at the start of the scale nothing is lit
    const auto lit = top ? t.withBottom (juce::jlimit (t.getY(), t.getBottom(), yv)) : t.withTop (juce::jlimit (t.getY(), t.getBottom(), yv));
    if (! empty && lit.getHeight() > 1.0f)
    {
        g.saveState();
        juce::Path clip; clip.addRoundedRectangle (t, rad);
        g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (col::limeHi, lit.getX(), 0, col::lime, lit.getRight(), 0, false));
        g.fillRect (lit);
        const float edge = top ? lit.getBottom() : lit.getY();
        g.setColour (col::glow.withAlpha (0.6f)); g.fillRect (lit.getX(), edge - 2.0f, lit.getWidth(), 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRect (lit.withWidth (lit.getWidth() * 0.3f).translated (4.0f, 0.0f));
        g.restoreState();
    }
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (t, rad, 1.5f);
}

//==============================================================================
void ExclaMV2Editor::Readout::set (const juce::String& t, bool hot)
{
    if (t != text || hot != red) { text = t; red = hot; repaint(); }
}

void ExclaMV2Editor::Readout::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (4.0f);
    darkPill (g, r);
    draw::text (g, text, r, Fonts::inter (32.0f, 600), red ? juce::Colour (0xffff5a4e) : col::lime);
}

void ExclaMV2Editor::Light::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    const juce::Colour c = state == 2 ? juce::Colour (0xffff4b3e) : (state == 1 ? col::lime : juce::Colour (0xff3a3f38));
    if (state > 0) { g.setColour (c.withAlpha (0.35f)); g.fillRoundedRectangle (r.expanded (2.0f), r.getHeight() * 0.5f + 2.0f); }
    g.setColour (juce::Colours::white); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    const auto in = r.reduced (3.0f);
    g.setGradientFill (juce::ColourGradient (c.brighter (0.3f), 0, in.getY(), c, 0, in.getBottom(), false));
    g.fillRoundedRectangle (in, in.getHeight() * 0.5f);
}

//==============================================================================
ExclaMV2Editor::ExclaMV2Editor (ExclaMV2Processor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      lowScale  { { 0.0f, 3.0f, 6.0f, 12.0f, 24.0f, 36.0f, 48.0f }, { 903.0f, 798.0f, 711.0f, 623.0f, 534.0f, 444.0f, 352.0f } },
      highScale { { 0.0f, -3.0f, -6.0f, -12.0f, -24.0f, -36.0f, -48.0f }, { 352.0f, 444.0f, 534.0f, 623.0f, 711.0f, 798.0f, 903.0f } },
      outScale  { { 0.0f, -3.0f, -6.0f, -12.0f, -24.0f, -36.0f, -48.0f, -60.0f }, { 372.0f, 455.0f, 529.0f, 606.0f, 682.0f, 756.0f, 831.0f, 904.0f } },
      lowFader (P (MvIDs::low), lowScale, 58.0f, 8.0f, true),
      highFader (P (MvIDs::high), highScale, 98.0f, 28.0f, false),
      outFader (P (MvIDs::out), outScale, 91.0f, 27.0f, false),
      lowBar (lowScale, false), highBar (highScale, true), outBar (outScale, false)
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    for (auto* c : std::initializer_list<juce::Component*> { &lowBar, &highBar, &outBar, &lowRead, &highRead, &outRead, &light,
                                                             &lowFader, &highFader, &outFader })
        canvas.addAndMakeVisible (c);

    auto clear = [this] { proc.clearMaxima(); };
    lowBar.onClick = clear; highBar.onClick = clear; lowRead.onClick = clear; highRead.onClick = clear;
    outBar.onClick = clear; outRead.onClick = clear;

    lowFader.setTooltip ("Low Level: raises quiet material (upward compression). Drag, shift-drag for fine moves, double-click resets.");
    highFader.setTooltip ("High Level: the compressor's threshold; makeup gain brings the level back up. Drag, shift-drag for fine moves, double-click resets.");
    outFader.setTooltip ("Output: trims the result (0 to -48 dB)");
    lowBar.setTooltip ("Boost: how much the low level stage is adding now. Click to reset the maximum.");
    highBar.setTooltip ("Cut: how much the high level stage is taking now. Click to reset the maximum.");
    outBar.setTooltip ("Output level (dBFS)");
    lowRead.setTooltip ("Most boost so far (click to reset)");
    highRead.setTooltip ("Most cut so far (click to reset)");
    outRead.setTooltip ("Output peak so far, dBFS (click to reset)");
    light.setTooltip ("Signal / clip: red when the output goes over 0 dBFS");

    attachHeader (proc.apvts, MvIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 25.0f;
    guide.title = "EXCLA MV2";
    guide.subtitle = "LOW AND HIGH LEVEL COMPRESSOR";
    guide.cardW = 1100.0f; guide.cardH = 760.0f; guide.headW = 190.0f;
    guide.lines = {
        "LOW LEVEL  Upward compression: quiet parts (tails, breaths, soft words, room) come up; loud parts are left alone. Higher = more lift.",
        "HIGH LEVEL  The threshold of a 4:1 compressor with automatic makeup: loud parts are held down and everything comes up to match.",
        "OUTPUT  Trims the result (0 to -48 dB). The light over the meter turns red when the output goes over 0 dBFS.",
        "METERS  The boost and the cut happening now. The numbers under them hold the most so far; click a meter or number to reset.",
        "TIPS  For vocals try LOW 10-20 with HIGH -12 to -20. Latency: 2 ms, compensated by your DAW.",
    };

    layout();
    finishSetup (proc.uiScale, 0.35f, 1.0f);
}

ExclaMV2Editor::~ExclaMV2Editor() { stopTimer(); }

void ExclaMV2Editor::layout()
{
    presetBar.setBounds (683, 40, 307, 60);
    power.setBounds (1004, 28, 84, 84);
    gear.setBounds (1102, 31, 78, 78);
    lowFader.setBounds (40, 300, 200, 660);
    highFader.setBounds (570, 290, 190, 660);
    outFader.setBounds (995, 300, 190, 640);
    lowBar.setBounds (270, 330, 76, 600);
    highBar.setBounds (422, 330, 76, 600);
    outBar.setBounds (927, 342, 76, 594);
    lowRead.setBounds (213, 966, 146, 68);
    highRead.setBounds (413, 966, 146, 68);
    outRead.setBounds (893, 968, 171, 68);
    light.setBounds (920, 292, 58, 29);
}

void ExclaMV2Editor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    // lime along the bottom corners, under the main card
    g.setColour (col::glow.withAlpha (0.3f));
    g.fillRoundedRectangle (10.0f, 1192.0f, 358.0f, 74.0f, 30.0f); g.fillRoundedRectangle (848.0f, 1192.0f, 358.0f, 74.0f, 30.0f);
    g.setColour (col::lime);
    g.fillRoundedRectangle (14.0f, 1196.0f, 350.0f, 66.0f, 28.0f); g.fillRoundedRectangle (852.0f, 1196.0f, 350.0f, 66.0f, 28.0f);
    kit::card (g, { 12.0f, 10.0f, 1192.0f, 120.0f }, 46.0f);
    kit::lockup (g, 60.0f, 74.0f, 165.0f, "EXCLA MV2");
    kit::card (g, { 12.0f, 140.0f, 1192.0f, 1100.0f }, 40.0f);
    kit::card (g, { 28.0f, 160.0f, 736.0f, 930.0f }, 36.0f);
    kit::card (g, { 778.0f, 160.0f, 410.0f, 930.0f }, 36.0f);
    kit::card (g, { 44.0f, 272.0f, 702.0f, 798.0f }, 30.0f);
    kit::card (g, { 796.0f, 282.0f, 376.0f, 790.0f }, 30.0f);

    const auto tf = Fonts::inter (34.0f, 700);
    kit::centred (g, "LOW LEVEL", 231.0f, 243.0f, tf);
    kit::centred (g, "HIGH LEVEL", 580.0f, 243.0f, tf);
    kit::centred (g, "OUTPUT", 976.0f, 243.0f, tf);

    const auto sf = Fonts::inter (30.0f, 600);
    auto label = [] (float v) { return v > 0.0f || std::abs (v) < 0.01f ? juce::String (juce::roundToInt (v)) : juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (juce::roundToInt (-v)); };
    for (size_t i = 0; i < lowScale.v.size(); ++i)
    {
        const float y = lowScale.y[i];
        g.setColour (col::ink); g.fillRect (133.0f, y - 1.0f, 39.0f, 2.0f);
        const auto t = label (lowScale.v[i]);
        draw::textAt (g, t, 237.0f - draw::textWidth (sf, t), y + 11.0f, sf, col::ink);
    }
    for (size_t i = 0; i < highScale.v.size(); ++i)
    {
        const float y = highScale.y[i];
        g.setColour (col::ink); g.fillRect (595.0f, y - 1.0f, 40.0f, 2.0f);
        const auto t = label (highScale.v[i]);
        draw::textAt (g, t, 571.0f - draw::textWidth (sf, t), y + 11.0f, sf, col::ink);
    }
    for (size_t i = 0; i < outScale.v.size(); ++i)
    {
        const float y = outScale.y[i];
        g.setColour (col::ink); g.fillRect (903.0f, y - 1.0f, 9.0f, 2.0f);
        const auto t = label (outScale.v[i]);
        draw::textAt (g, t, 887.0f - draw::textWidth (sf, t), y + 11.0f, sf, col::ink);
    }

    kit::centred (g, "MV2", 606.0f, 1196.0f, Fonts::display (106.0f));
}

void ExclaMV2Editor::timerCallback()
{
    lowBar.set (proc.boostDb());
    highBar.set (-proc.cutDb());
    const float pk = proc.outPeak.exchange (0.0f);
    outLevel = std::max (pk, outLevel * 0.82f);
    outBar.set (juce::Decibels::gainToDecibels (outLevel, -100.0f));
    if (pk > 1.0f) clipHold = 45;
    const int st = clipHold > 0 ? 2 : (outLevel > 0.001f ? 1 : 0);
    if (clipHold > 0) --clipHold;
    if (st != light.state) { light.state = st; light.repaint(); }
    if (++readTick >= 3)
    {
        readTick = 0;
        lowRead.set (oneDecimal (proc.maxBoostDb()), false);
        highRead.set (oneDecimal (-proc.maxCutDb()), false);
        const float mo = proc.maxOutput();
        outRead.set (mo < 3.0e-5f ? juce::String::fromUTF8 ("\xe2\x88\x92") + "Inf" : oneDecimal (juce::Decibels::gainToDecibels (mo)), mo > 1.0f);
    }
    refreshPresetName (proc.getPresetIndex());
}
