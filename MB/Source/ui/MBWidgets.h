// EXCLA MB interface components (shared EXCLA controls and fonts come from Shared/).
#pragma once

#include "ExclaWidgets.h"
#include "../dsp/MultibandEngine.h"

namespace ui
{
//==============================================================================
// Preset selector:  ‹   Default ▼   ›
class PresetBar final : public juce::Component
{
public:
    std::function<void (int)> onChoose;
    std::function<int()> currentIndex;
    juce::StringArray names;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float radius = r.getHeight() * 0.5f;
        juce::Path p; p.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 8, { 0, 3 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffe9ebee), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
        chevron (g, { r.getX() + 35.0f, r.getCentreY() }, -1);
        chevron (g, { r.getRight() - 33.0f, r.getCentreY() }, 1);
        const int idx = currentIndex ? currentIndex() : 0;
        draw::text (g, names[idx], r.withSizeKeepingCentre (250.0f, r.getHeight()), Fonts::inter (24.0f, 600), col::ink);
        juce::Path tri; const float cx = r.getRight() - 78.0f, cy = r.getCentreY();
        tri.addTriangle (cx - 8, cy - 5, cx + 8, cy - 5, cx, cy + 6);
        g.setColour (col::ink); g.fillPath (tri);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int idx = currentIndex ? currentIndex() : 0, n = names.size();
        if (e.position.x < 70.0f) { if (onChoose) onChoose ((idx + n - 1) % n); return; }
        if (e.position.x > (float) getWidth() - 60.0f) { if (onChoose) onChoose ((idx + 1) % n); return; }
        juce::PopupMenu m;
        for (int i = 0; i < n; ++i) m.addItem (names[i], true, i == idx, [this, i] { if (onChoose) onChoose (i); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()));
    }

private:
    static void chevron (juce::Graphics& g, juce::Point<float> c, int dir)
    {
        juce::Path p; p.startNewSubPath (c.x - 5.0f * (float) dir, c.y - 11.0f); p.lineTo (c.x + 5.0f * (float) dir, c.y); p.lineTo (c.x - 5.0f * (float) dir, c.y + 11.0f);
        g.setColour (col::ink); g.strokePath (p, { 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
};

//==============================================================================
// Power button: lime when the plugin is active, grey when bypassed.
class PowerButton final : public juce::Button
{
public:
    PowerButton() : juce::Button ("Power") { setClickingTogglesState (true); setTooltip ("Power: switch EXCLA MB on or off (bypass)"); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        if (on) { juce::Path p; p.addRoundedRectangle (r, 14.0f); juce::DropShadow (col::lime.withAlpha (0.55f), 12, { 0, 2 }).drawForPath (g, p); }
        draw::chrome (g, r, 14.0f, on, down);
        if (over && ! on) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (r, 14.0f); }
        const auto c = r.getCentre();
        const float rad = r.getHeight() * 0.22f;
        juce::Path arc; arc.addCentredArc (c.x, c.y + 1.0f, rad, rad, 0, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
        g.setColour (on ? col::ink : juce::Colour (0xff8a9097));
        g.strokePath (arc, { 3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.drawLine (c.x, c.y - rad - 3.0f, c.x, c.y - 2.0f, 3.4f);
    }
};

//==============================================================================
// A parameter readout you can drag (up/down), scroll, type into (double-click) or reset (alt-click).
class ParamPill final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Style { Inset, Raised };

    ParamPill (juce::RangedAudioParameter& p, float fontPx, Style s = Style::Inset, float radius = 9.0f, bool withArrows = false)
        : param (p), att (p, [this] (float) { repaint(); }), px (fontPx), style (s), corner (radius), arrows (withArrows)
    {
        att.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTooltip ("Drag up or down (shift for fine), scroll, or double-click to type. Alt-click resets.");
    }

    float arrowStep = 0.05f;     // plain units per arrow click
    float dragPixels = 260.0f;   // drag distance for the whole range
    int fontWeight = 700;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        if (style == Style::Inset) draw::inset (g, r, corner);
        else
        {
            juce::Path p; p.addRoundedRectangle (r, corner);
            juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 6, { 0, 2 }).drawForPath (g, p);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffeceef1), 0, r.getBottom(), false));
            g.fillPath (p);
            g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
        }
        auto textArea = r;
        if (arrows)
        {
            const auto a = arrowArea();
            const float cx = a.getCentreX(), cy = a.getCentreY();
            juce::Path up, dn;
            up.addTriangle (cx - 7, cy - 4, cx + 7, cy - 4, cx, cy - 13);
            dn.addTriangle (cx - 7, cy + 4, cx + 7, cy + 4, cx, cy + 13);
            g.setColour (col::ink); g.fillPath (up); g.fillPath (dn);
            textArea = r.withRight (a.getX()).withTrimmedLeft (25.0f);
        }
        if (editor == nullptr)
            draw::text (g, param.getCurrentValueAsText(), textArea, Fonts::inter (px, fontWeight), col::ink,
                        arrows ? juce::Justification::centredLeft : juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isAltDown()) { att.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); return; }
        if (arrows && arrowArea().contains (e.position))
        {
            const float plain = param.convertFrom0to1 (param.getValue());
            att.setValueAsCompleteGesture (plain + (e.position.y < (float) getHeight() * 0.5f ? arrowStep : -arrowStep));
            return;
        }
        dragging = true;
        startNorm = param.getValue();
        att.beginGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const float span = e.mods.isShiftDown() ? dragPixels * 5.0f : dragPixels;
        const float norm = juce::jlimit (0.0f, 1.0f, startNorm - (float) e.getDistanceFromDragStartY() / span);
        att.setValueAsPartOfGesture (param.convertFrom0to1 (norm));
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) att.endGesture(); dragging = false; }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float step = (e.mods.isShiftDown() ? 0.004f : 0.02f) * (w.deltaY > 0 ? 1.0f : w.deltaY < 0 ? -1.0f : 0.0f);
        att.setValueAsCompleteGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValue() + step)));
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (arrows && arrowArea().contains (e.position)) return;
        dragging = false;
        editor = std::make_unique<juce::TextEditor>();
        editor->setJustification (juce::Justification::centred);
        editor->setFont (Fonts::inter (px * 0.95f, 700));
        editor->setText (param.getCurrentValueAsText(), false);
        editor->selectAll();
        editor->onReturnKey = [this] { commit(); };
        editor->onFocusLost = [this] { commit(); };
        editor->onEscapeKey = [this] { closeEditor(); };
        addAndMakeVisible (*editor);
        editor->setBounds (getLocalBounds().reduced (2));
        editor->grabKeyboardFocus();
        repaint();
    }

private:
    juce::Rectangle<float> arrowArea() const { return getLocalBounds().toFloat().withLeft ((float) getWidth() - 42.0f); }
    void commit()
    {
        if (editor == nullptr) return;
        const auto t = editor->getText().trim();
        if (t.containsAnyOf ("0123456789"))
            att.setValueAsCompleteGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValueForText (t))));
        closeEditor();
    }
    void closeEditor()
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ParamPill> (this)] { if (safe != nullptr) { safe->editor.reset(); safe->repaint(); } });
    }

    juce::RangedAudioParameter& param;
    juce::ParameterAttachment att;
    float px; Style style; float corner; bool arrows;
    bool dragging = false;
    float startNorm = 0.0f;
    std::unique_ptr<juce::TextEditor> editor;
};

//==============================================================================
// Rounded choice box with ▼ (Detect: RMS / Peak).
class ChoiceBox final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ChoiceBox (juce::RangedAudioParameter& p) : param (p), att (p, [this] (float) { repaint(); }) { att.sendInitialUpdate(); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        juce::Path p; p.addRoundedRectangle (r, 12.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 6, { 0, 2 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffeceef1), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
        draw::text (g, param.getCurrentValueAsText(), r.withTrimmedLeft (24.0f), Fonts::inter (19.0f, 700), col::ink, juce::Justification::centredLeft);
        juce::Path tri; const float cx = r.getRight() - 24.0f, cy = r.getCentreY();
        tri.addTriangle (cx - 7, cy - 4, cx + 7, cy - 4, cx, cy + 5);
        g.setColour (col::ink); g.fillPath (tri);
    }
    void mouseDown (const juce::MouseEvent&) override
    {
        juce::PopupMenu m;
        const auto choices = param.getAllValueStrings();
        const int cur = juce::roundToInt (param.convertFrom0to1 (param.getValue()));
        for (int i = 0; i < choices.size(); ++i)
            m.addItem (choices[i], true, i == cur, [this, i] { att.setValueAsCompleteGesture ((float) i); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()));
    }

private:
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment att;
};

//==============================================================================
// Small chip toggles under each band: S (solo, lime) and BYP (bypass).
class ChipButton final : public juce::Button
{
public:
    ChipButton (const juce::String& label, bool limeChip) : juce::Button (label), lime (limeChip) { setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        juce::Path p; p.addRoundedRectangle (r, 7.0f);
        if (lime)
        {
            if (on) juce::DropShadow (col::lime.withAlpha (0.8f), 9, { 0, 0 }).drawForPath (g, p);
            draw::chrome (g, r, 7.0f, true, down || on);
            if (on) { g.setColour (col::ink); g.strokePath (p, juce::PathStrokeType (1.6f)); }
            g.setColour (col::limeText);
        }
        else if (on)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3e44), 0, r.getY(), col::ink, 0, r.getBottom(), false));
            g.fillPath (p);
            g.setColour (juce::Colours::white);
        }
        else
        {
            draw::chrome (g, r, 7.0f, false, down);
            if (over) { g.setColour (juce::Colours::white.withAlpha (0.3f)); g.fillPath (p); }
            g.setColour (col::ink);
        }
        g.setFont (Fonts::inter (13.0f, 800));
        g.drawText (getButtonText(), r, juce::Justification::centred, false);
    }

private:
    bool lime;
};

//==============================================================================
// Band header pill: the band number (click to select) and its power switch.
class BandHeader final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onSelect, onPower;
    explicit BandHeader (int bandIndex) : band (bandIndex) { setTooltip ("Click to select the band. The power icon switches the band on or off."); }

    void setState (bool isSelected, bool isOn)
    {
        if (isSelected != selected || isOn != on) { selected = isSelected; on = isOn; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        if (selected) { juce::Path p; p.addRoundedRectangle (r, 13.0f); juce::DropShadow (col::lime.withAlpha (0.45f), 10, { 0, 2 }).drawForPath (g, p); }
        draw::chrome (g, r, 13.0f, selected);
        const float split = r.getX() + r.getWidth() * 0.585f;
        g.setColour (selected ? col::limeEdge.withAlpha (0.7f) : col::divider);
        g.fillRect (split, r.getY() + 9.0f, 1.0f, r.getHeight() - 18.0f);
        draw::text (g, juce::String (band + 1), r.withRight (split), Fonts::inter (21.0f, 800), on ? col::ink : col::ink.withAlpha (0.45f));
        const auto c = juce::Rectangle<float> (split, r.getY(), r.getRight() - split, r.getHeight()).getCentre();
        const float rad = 8.5f;
        juce::Path arc; arc.addCentredArc (c.x, c.y + 1.0f, rad, rad, 0, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
        g.setColour (on ? col::ink : juce::Colour (0xff9aa0a6));
        g.strokePath (arc, { 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.drawLine (c.x, c.y - rad - 2.0f, c.x, c.y - 1.0f, 2.4f);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.position.x > (float) getWidth() * 0.585f) { if (onPower) onPower(); }
        else if (onSelect) onSelect();
    }

private:
    int band;
    bool selected = false, on = true;
};

//==============================================================================
// Global controls (left column): drag up/down to move a setting on every band at once, keeping their offsets.
class MasterButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Kind { Threshold, Gain, Range, Attack, Release };

    MasterButton (Kind k, std::vector<juce::RangedAudioParameter*> bandParams)
        : kind (k), params (std::move (bandParams))
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTooltip ("Global " + name() + ": drag up or down (or scroll) to move every band's " + name().toLowerCase()
                    + " together, keeping their differences. Shift for fine steps.");
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f, 1.5f);
        if (dragging) { juce::Path p; p.addRoundedRectangle (r, 12.0f); juce::DropShadow (col::lime.withAlpha (0.45f), 10, { 0, 2 }).drawForPath (g, p); }
        draw::chrome (g, r, 12.0f, dragging, false);
        if (hover && ! dragging) { g.setColour (juce::Colours::white.withAlpha (0.3f)); g.fillRoundedRectangle (r, 12.0f); }
        paintIcon (g, { r.getX() + 30.0f, r.getCentreY() });
        if (dragging)
        {
            draw::text (g, deltaText(), r.withTrimmedLeft (52.0f), Fonts::inter (17.0f, 800), col::ink, juce::Justification::centredLeft);
            return;
        }
        draw::text (g, name(), r.withTrimmedLeft (60.0f), Fonts::inter (17.5f, 700), col::ink, juce::Justification::centredLeft);
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { begin(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float d = -(float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.2f : 1.0f);
        apply (d);
    }
    void mouseUp (const juce::MouseEvent&) override { end(); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        begin();
        apply ((w.deltaY > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 2.0f : 10.0f));
        end();
    }

private:
    juce::String name() const
    {
        switch (kind)
        {
            case Kind::Threshold: return "Threshold";
            case Kind::Gain:      return "Gain";
            case Kind::Range:     return "Range";
            case Kind::Attack:    return "Attack";
            case Kind::Release:   return "Release";
        }
        return {};
    }
    bool timeKind() const { return kind == Kind::Attack || kind == Kind::Release; }

    void begin()
    {
        start.clear();
        for (auto* p : params) { start.push_back (p->convertFrom0to1 (p->getValue())); p->beginChangeGesture(); }
        delta = 0.0f; dragging = true; repaint();
    }
    void apply (float pixels)
    {
        // dB controls: 0.1 dB per pixel; times: doubling every 60 pixels
        delta = timeKind() ? std::pow (2.0f, pixels / 60.0f) : pixels * 0.1f;
        for (size_t i = 0; i < params.size(); ++i)
        {
            auto* p = params[i];
            const auto& range = p->getNormalisableRange();
            const float v = timeKind() ? start[i] * delta : start[i] + delta;
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (range.start, range.end, v)));
        }
        repaint();
    }
    void end()
    {
        if (! dragging) return;
        for (auto* p : params) p->endChangeGesture();
        dragging = false; repaint();
    }
    juce::String deltaText() const
    {
        if (timeKind()) return juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) + juce::String (delta, 2);
        return (delta >= 0.05f ? "+" : "") + juce::String (std::abs (delta) < 0.05f ? 0.0f : delta, 1) + " dB";
    }

    void paintIcon (juce::Graphics& g, juce::Point<float> c) const
    {
        g.setColour (col::ink);
        const juce::PathStrokeType st (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        juce::Path p;
        switch (kind)
        {
            case Kind::Threshold:
                p.startNewSubPath (c.x - 12, c.y + 7);
                p.cubicTo (c.x - 4, c.y + 7, c.x - 4, c.y - 7, c.x + 4, c.y - 7);
                p.lineTo (c.x + 12, c.y - 7);
                g.strokePath (p, st);
                break;
            case Kind::Gain:
                p.startNewSubPath (c.x - 13, c.y + 8); p.lineTo (c.x - 5, c.y - 1); p.lineTo (c.x + 2, c.y + 4); p.lineTo (c.x + 12, c.y - 7);
                g.strokePath (p, st);
                for (auto pt : { juce::Point<float> (c.x - 5, c.y - 1), juce::Point<float> (c.x + 2, c.y + 4), juce::Point<float> (c.x + 12, c.y - 7) })
                    g.fillEllipse (pt.x - 2.6f, pt.y - 2.6f, 5.2f, 5.2f);
                break;
            case Kind::Range:
                p.startNewSubPath (c.x - 12, c.y - 7); p.lineTo (c.x - 12, c.y + 7);
                p.startNewSubPath (c.x + 12, c.y - 7); p.lineTo (c.x + 12, c.y + 7);
                p.startNewSubPath (c.x - 12, c.y); p.lineTo (c.x + 12, c.y);
                g.strokePath (p, st);
                break;
            case Kind::Attack:
                p.addCentredArc (c.x, c.y + 6, 12, 12, 0, -1.45f, 1.45f, true);
                g.strokePath (p, st);
                g.fillEllipse (c.x - 2.5f, c.y + 1.5f, 5, 5);
                g.drawLine (c.x, c.y + 4, c.x + 5, c.y - 2, 2.2f);
                for (float a : { -1.0f, 1.0f }) { const auto q = juce::Point<float> (c.x, c.y + 6).getPointOnCircumference (8.5f, a * 0.95f); g.fillEllipse (q.x - 1.4f, q.y - 1.4f, 2.8f, 2.8f); }
                break;
            case Kind::Release:
                p.addCentredArc (c.x, c.y, 10, 10, 0, 0.9f, juce::MathConstants<float>::twoPi - 0.3f, true);
                g.strokePath (p, st);
                {
                    const auto tip = c.getPointOnCircumference (10.0f, 0.9f);
                    juce::Path head; head.addTriangle (tip.x - 1.0f, tip.y - 6.0f, tip.x + 5.0f, tip.y + 1.0f, tip.x - 4.0f, tip.y + 2.5f);
                    g.fillPath (head);
                }
                g.fillEllipse (c.x - 2.8f, c.y - 2.8f, 5.6f, 5.6f);
                break;
        }
    }

    Kind kind;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<float> start;
    float delta = 0.0f;
    bool dragging = false, hover = false;
};

//==============================================================================
// Output meter tube on the design's 0 / -3 / -6 / -12 / -18 / -24 / -30 / -36 scale.
namespace meterScale
{
    inline float yFor (float db) // canvas y
    {
        static const float d[] = { 0, -3, -6, -12, -18, -24, -30, -36 };
        static const float y[] = { 195.0f, 248.0f, 301.0f, 355.0f, 409.0f, 463.0f, 517.0f, 571.0f };
        if (db >= 0.0f) return y[0] - juce::jmin (db, 0.6f) * 12.0f;
        for (int i = 0; i < 7; ++i)
            if (db >= d[i + 1]) return juce::jmap (db, d[i], d[i + 1], y[i], y[i + 1]);
        return 571.0f + (-36.0f - db) * 6.0f;
    }
}

class BarMeter final : public juce::Component
{
public:
    void setLevel (float linearPeak)
    {
        const float db = juce::Decibels::gainToDecibels (linearPeak, -100.0f);
        display = juce::jmax (db, display - 1.2f);
        const float y = juce::jlimit ((float) getY() + 5.0f, (float) getBottom(), meterScale::yFor (display));
        if (std::abs (y - shownY) > 0.4f) { shownY = y; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const float radius = 6.0f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc8ccd1), 0, 0, juce::Colour (0xfff7f8f9), r.getWidth(), 0, false));
        g.fillRoundedRectangle (r, radius);
        const auto tube = r.reduced (3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff23262a), 0, tube.getY(), juce::Colour (0xff101113), 0, tube.getBottom(), false));
        g.fillRoundedRectangle (tube, radius - 2.0f);
        const float fillTop = shownY - (float) getY();
        if (fillTop < tube.getBottom() - 2.0f)
        {
            const auto bar = juce::Rectangle<float> (tube.getX() + 1.5f, fillTop, tube.getWidth() - 3.0f, tube.getBottom() - 1.5f - fillTop);
            g.setGradientFill (juce::ColourGradient (col::limeHi, 0, bar.getY(), col::lime, 0, bar.getBottom(), false));
            g.fillRoundedRectangle (bar, 3.0f);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * 0.35f).translated (2.0f, 0), 2.0f);
        }
    }

private:
    float display = -100.0f, shownY = 10000.0f;
};

//==============================================================================
// The band display: band regions, the live response, a faint input spectrum, and draggable band nodes
// (drag sideways for frequency, up/down for gain, scroll for Q, double-click to reset the gain).
class BandGraph final : public juce::Component, public juce::SettableTooltipClient
{
public:
    struct BandRefs
    {
        juce::RangedAudioParameter* freq = nullptr;
        juce::RangedAudioParameter* q = nullptr;
        juce::RangedAudioParameter* gain = nullptr;
        std::atomic<float>* on = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* range = nullptr;
    };
    std::function<void (int)> onSelect;

    explicit BandGraph (std::array<BandRefs, excla::mb::kBands> refs) : bands (refs), fft (kOrder)
    {
        setTooltip ("Drag a band's dot sideways for frequency and up or down for gain. Scroll for Q (width). Double-click resets the gain.");
        for (int i = 0; i < kSize; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (kSize - 1));
        smoothed.fill (-200.0f);
        change.fill (0.0f);
    }

    // canvas mapping (graph-local coordinates)
    static float xFor (double f) { return (float) (65.0 + 98.3 * std::log2 (f / 16.0)); }
    static double fFor (float x) { return 16.0 * std::pow (2.0, (x - 65.0) / 98.3); }
    static float yFor (double db) { return (float) (171.0 - db * 7.889); }
    static double dbFor (float y) { return (171.0 - y) / 7.889; }
    static constexpr float kPlotX0 = 55.0f, kPlotX1 = 1093.0f;

    void push (const float* data, int n)
    {
        for (int i = 0; i < n; ++i) { ring[(size_t) ringPos] = data[i]; ringPos = (ringPos + 1) % kSize; }
        fresh += n;
    }
    void setSampleRate (double s) { if (s > 0.0) sr = s; }
    void setSelected (int b) { if (b != selected) { selected = b; repaint(); } }
    void setChanges (const std::array<float, excla::mb::kBands>& c) { change = c; }

    void update()
    {
        if (fresh > 0)
        {
            fresh = 0;
            for (int i = 0; i < kSize; ++i) fftData[(size_t) i] = ring[(size_t) ((ringPos + i) % kSize)] * window[(size_t) i];
            std::fill (fftData.begin() + kSize, fftData.end(), 0.0f);
            fft.performFrequencyOnlyForwardTransform (fftData.data(), true);
            const float norm = 4.0f / (float) kSize;
            for (int b = 0; b < kSize / 2; ++b)
            {
                const float db = juce::Decibels::gainToDecibels (fftData[(size_t) b] * norm, -200.0f);
                smoothed[(size_t) b] = db > smoothed[(size_t) b] ? db : smoothed[(size_t) b] - 1.0f;
            }
        }
        else
            for (auto& v : smoothed) v -= 1.0f;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        juce::Path frame; frame.addRoundedRectangle (r, 20.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d1f22), 0, 0, juce::Colour (0xff121315), 0, r.getBottom(), false));
        g.fillPath (frame);
        g.saveState();
        g.reduceClipRegion (frame);

        const float top = yFor (18.0), bottom = yFor (-18.0);
        // grid
        for (int db = -18; db <= 18; db += 6)
        {
            g.setColour (db == 0 ? juce::Colour (0xff3a3d42) : juce::Colour (0xff2a2d31));
            g.fillRect (kPlotX0, yFor (db) - 0.5f, kPlotX1 - kPlotX0, 1.0f);
        }
        const double marks[] = { 16, 32, 64, 128, 250, 500, 1000, 2000, 4000, 8000, 16000 };
        for (double f : marks) { g.setColour (juce::Colour (0xff25282b)); g.fillRect (xFor (f) - 0.5f, top, 1.0f, bottom - top); }

        paintSpectrum (g, top, bottom);

        // band regions
        std::vector<int> order;
        for (int b = 0; b < excla::mb::kBands; ++b) if (isOn (b)) order.push_back (b);
        std::sort (order.begin(), order.end(), [this] (int a, int b) { return freqOf (a) < freqOf (b); });
        for (size_t i = 0; i + 1 < order.size(); ++i)
        {
            const float x = xFor (std::sqrt (freqOf (order[i]) * freqOf (order[i + 1])));
            juce::Path dash; dash.startNewSubPath (x, top); dash.lineTo (x, bottom);
            juce::Path dashed; const float pattern[] = { 5.0f, 5.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, dash, pattern, 2);
            g.setColour (juce::Colour (0xff9aa0a6).withAlpha (0.55f)); g.fillPath (dashed);
            juce::Path tri; tri.addTriangle (x - 4.0f, bottom, x + 4.0f, bottom, x, bottom - 6.0f);
            g.setColour (juce::Colour (0xff9aa0a6).withAlpha (0.7f)); g.fillPath (tri);
        }
        for (int b = 0; b < excla::mb::kBands; ++b) if (b != selected && isOn (b)) paintBand (g, b, false, bottom);
        if (isOn (selected)) paintBand (g, selected, true, bottom);

        // live response of all bands together
        juce::Path resp;
        bool first = true;
        for (float x = kPlotX0; x <= kPlotX1; x += 2.0f)
        {
            const double f = fFor (x);
            double db = 0.0;
            for (int b = 0; b < excla::mb::kBands; ++b)
                if (isOn (b) && ! isBypassed (b))
                    db += excla::mb::Scales::bandDb (b, f, freqOf (b), qOf (b), gainOf (b) + change[(size_t) b], sr);
            const float y = juce::jlimit (top - 4.0f, bottom + 4.0f, yFor (db));
            if (first) { resp.startNewSubPath (x, y); first = false; } else resp.lineTo (x, y);
        }
        g.setColour (col::lime.withAlpha (0.22f)); g.strokePath (resp, juce::PathStrokeType (10.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col::limeHi); g.strokePath (resp, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // glass sheen
        juce::Path sheen;
        sheen.startNewSubPath (r.getRight() * 0.52f, 0); sheen.lineTo (r.getRight() * 0.80f, 0);
        sheen.lineTo (r.getRight() * 0.62f, r.getBottom()); sheen.lineTo (r.getRight() * 0.34f, r.getBottom()); sheen.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.045f), 0, 0, juce::Colours::white.withAlpha (0.0f), 0, r.getBottom(), false));
        g.fillPath (sheen);

        // scales
        const auto fScale = Fonts::inter (16.5f, 600);
        for (int db = -18; db <= 18; db += 6)
            draw::text (g, juce::String (db), { 6.0f, yFor (db) - 11.0f, 50.0f, 22.0f }, fScale, juce::Colour (0xffd6d9dd));
        const char* labels[] = { "16", "32", "64", "128", "250", "500", "1k", "2k", "4k", "8k", "16k" };
        for (int i = 0; i < 11; ++i)
            draw::text (g, labels[i], { xFor (marks[i]) - 30.0f, 324.0f, 60.0f, 24.0f }, fScale, juce::Colour (0xffd6d9dd));

        // nodes (with live gain change below or above the dot)
        for (int b = 0; b < excla::mb::kBands; ++b)
        {
            if (! isOn (b)) continue;
            const auto c = nodePos (b);
            const float ch = change[(size_t) b];
            if (std::abs (ch) > 0.1f && ! isBypassed (b))
            {
                const float y2 = juce::jlimit (top, bottom, yFor (gainOf (b) + ch));
                g.setColour (col::lime.withAlpha (0.55f));
                g.fillRoundedRectangle (c.x - 3.0f, juce::jmin (c.y, y2), 6.0f, std::abs (y2 - c.y), 3.0f);
            }
            const bool sel = b == selected;
            const float rad = sel ? 10.5f : 9.0f;
            if (sel) { g.setColour (col::lime.withAlpha (0.35f)); g.fillEllipse (c.x - rad - 5, c.y - rad - 5, (rad + 5) * 2, (rad + 5) * 2); }
            g.setColour (isBypassed (b) ? juce::Colour (0xff9aa0a6) : col::lime); g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
            g.setColour (juce::Colours::white); g.fillEllipse (c.x - rad + 3.2f, c.y - rad + 3.2f, (rad - 3.2f) * 2, (rad - 3.2f) * 2);
            g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2, 1.0f);
            if (sel || b == hoverBand)
                draw::text (g, juce::String (b + 1), { c.x - 12.0f, c.y - rad - 26.0f, 24.0f, 20.0f }, Fonts::inter (14.0f, 800), juce::Colour (0xffe9ecef));
        }

        g.restoreState();
        juce::Path inner; inner.addRoundedRectangle (r.reduced (0.5f), 20.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f)); g.strokePath (inner, juce::PathStrokeType (1.0f));
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = hitNode (e.position);
        if (h != hoverBand) { hoverBand = h; repaint(); }
        setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { if (hoverBand != -1) { hoverBand = -1; repaint(); } }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragBand = hitNode (e.position);
        if (dragBand < 0)
        {
            const int near = nearestBand (e.position.x);
            if (near >= 0 && onSelect) onSelect (near);
            return;
        }
        if (onSelect) onSelect (dragBand);
        auto& b = bands[(size_t) dragBand];
        b.freq->beginChangeGesture(); b.gain->beginChangeGesture();
        startNode = nodePos (dragBand);
        grabOffset = e.position - startNode;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragBand < 0) return;
        auto& b = bands[(size_t) dragBand];
        const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
        const auto p = startNode + (e.position - e.mouseDownPosition) * fine;
        const double f = juce::jlimit (16.0, 20000.0, fFor (p.x));
        const double gdb = juce::jlimit (-18.0, 18.0, dbFor (p.y));
        b.freq->setValueNotifyingHost (b.freq->convertTo0to1 ((float) f));
        b.gain->setValueNotifyingHost (b.gain->convertTo0to1 ((float) (std::round (gdb * 10.0) / 10.0)));
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragBand < 0) return;
        auto& b = bands[(size_t) dragBand];
        b.freq->endChangeGesture(); b.gain->endChangeGesture();
        dragBand = -1;
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int h = hitNode (e.position);
        if (h < 0) return;
        auto* gp = bands[(size_t) h].gain;
        gp->beginChangeGesture(); gp->setValueNotifyingHost (gp->convertTo0to1 (0.0f)); gp->endChangeGesture();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        int b = hitNode (e.position);
        if (b < 0) b = selected;
        if (b < 0 || ! isOn (b)) return;
        auto* qp = bands[(size_t) b].q;
        const float q = qp->convertFrom0to1 (qp->getValue()) * std::pow (2.0f, (w.deltaY > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.05f : 0.25f));
        qp->beginChangeGesture(); qp->setValueNotifyingHost (qp->convertTo0to1 (juce::jlimit (0.1f, 20.0f, q))); qp->endChangeGesture();
    }

private:
    static constexpr int kOrder = 12, kSize = 1 << kOrder;

    float val (juce::RangedAudioParameter* p) const { return p->convertFrom0to1 (p->getValue()); }
    double freqOf (int b) const { return val (bands[(size_t) b].freq); }
    double qOf (int b) const { return val (bands[(size_t) b].q); }
    double gainOf (int b) const { return val (bands[(size_t) b].gain); }
    bool isOn (int b) const { return b >= 0 && bands[(size_t) b].on->load() > 0.5f; }
    bool isBypassed (int b) const { return bands[(size_t) b].bypass->load() > 0.5f; }

    juce::Point<float> nodePos (int b) const
    {
        return { juce::jlimit (kPlotX0, kPlotX1, xFor (freqOf (b))), juce::jlimit (yFor (18.0), yFor (-18.0), yFor (gainOf (b))) };
    }
    int hitNode (juce::Point<float> p) const
    {
        int best = -1; float bestD = 16.0f;
        for (int b = 0; b < excla::mb::kBands; ++b)
            if (isOn (b)) { const float d = nodePos (b).getDistanceFrom (p); if (d < bestD) { bestD = d; best = b; } }
        return best;
    }
    int nearestBand (float x) const
    {
        int best = -1; float bestD = 1.0e9f;
        for (int b = 0; b < excla::mb::kBands; ++b)
            if (isOn (b)) { const float d = std::abs (xFor (freqOf (b)) - x); if (d < bestD) { bestD = d; best = b; } }
        return best;
    }

    void paintBand (juce::Graphics& g, int b, bool sel, float bottom)
    {
        const double fc = freqOf (b), q = qOf (b), gdb = gainOf (b);
        juce::Path edge, fill;
        bool started = false, penDown = false;
        for (float x = kPlotX0; x <= kPlotX1; x += 2.0f)
        {
            const double shape = excla::mb::Scales::shapeDb (b, fFor (x), fc, q, sr);
            const float y = juce::jmin (bottom + 2.0f, yFor (gdb + juce::jmax (-60.0, shape)));
            if (! started) { fill.startNewSubPath (x, bottom); started = true; }
            fill.lineTo (x, y);
            if (y < bottom) { if (penDown) edge.lineTo (x, y); else { edge.startNewSubPath (x, y); penDown = true; } }
            else penDown = false;
        }
        fill.lineTo (kPlotX1, bottom); fill.closeSubPath();
        const bool byp = isBypassed (b);
        const juce::Colour c = byp ? juce::Colour (0xff8a9097) : col::lime;
        const float top = yFor (gdb);
        g.setGradientFill (juce::ColourGradient (c.withAlpha (sel ? 0.58f : 0.20f), 0, top, c.withAlpha (sel ? 0.04f : 0.0f), 0, bottom, false));
        g.fillPath (fill);
        g.setColour (sel ? c.brighter (0.2f) : c.withAlpha (0.45f));
        g.strokePath (edge, juce::PathStrokeType (sel ? 2.2f : 1.4f));
        if (sel && ! byp && bands[(size_t) b].range != nullptr)
        {
            // the band's range: how far the dynamics can move it
            const float rng = bands[(size_t) b].range->load();
            const float x = xFor (fc), y0 = yFor (gdb), y1 = juce::jlimit (yFor (18.0), bottom, yFor (gdb + rng));
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.fillRoundedRectangle (x - 9.0f, juce::jmin (y0, y1), 18.0f, std::abs (y1 - y0), 9.0f);
        }
    }

    void paintSpectrum (juce::Graphics& g, float top, float bottom)
    {
        const float binHz = (float) sr / (float) kSize;
        juce::Path spec; spec.startNewSubPath (kPlotX0, bottom);
        for (float x = kPlotX0; x <= kPlotX1; x += 3.0f)
        {
            const float f0 = (float) fFor (x - 1.5f), f1 = (float) fFor (x + 1.5f);
            float db = -200.0f;
            const int b0 = juce::jlimit (1, kSize / 2 - 1, (int) (f0 / binHz)), b1 = juce::jlimit (b0, kSize / 2 - 1, (int) (f1 / binHz));
            for (int k = b0; k <= b1; ++k) db = std::max (db, smoothed[(size_t) k]);
            db += 3.0f * std::log2 (juce::jmax (20.0f, 0.5f * (f0 + f1)) / 1000.0f);
            const float y = juce::jmap (juce::jlimit (-96.0f, -6.0f, db), -96.0f, -6.0f, bottom, top);
            spec.lineTo (x, y);
        }
        spec.lineTo (kPlotX1, bottom); spec.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c4045).withAlpha (0.75f), 0, top, juce::Colour (0xff2a2d31).withAlpha (0.4f), 0, bottom, false));
        g.fillPath (spec);
    }

    std::array<BandRefs, excla::mb::kBands> bands;
    std::array<float, excla::mb::kBands> change {};
    juce::dsp::FFT fft;
    std::array<float, kSize> window {}, ring {};
    std::array<float, kSize * 2> fftData {};
    std::array<float, kSize / 2> smoothed {};
    int ringPos = 0, fresh = 0;
    double sr = 48000.0;
    int selected = 2, hoverBand = -1, dragBand = -1;
    juce::Point<float> startNode, grabOffset;
};

//==============================================================================
class MBGuide final : public juce::Component
{
public:
    MBGuide() { setInterceptsMouseClicks (true, false); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.45f));
        const auto card = getLocalBounds().toFloat().withSizeKeepingCentre (1060, 800);
        draw::panel (g, card, 26.0f);
        auto r = card.reduced (54, 40);
        draw::textAt (g, "EXCLA MB", r.getX(), r.getY() + 44.0f, Fonts::display (42.0f), col::ink);
        r.removeFromTop (58);
        g.setFont (Fonts::inter (17.0f, 600, 0.2f)); g.setColour (col::inkMuted);
        g.drawText (juce::String ("SIX-BAND DYNAMICS  ") + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  EXCLA AUDIO  "
                        + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  v" JucePlugin_VersionString,
                    r.removeFromTop (28), juce::Justification::centredLeft, false);
        r.removeFromTop (14);
        const char* lines[] = {
            "BANDS  Six bands: a low shelf, four bells and a high shelf. Each turns its own region up or down as its level changes.",
            "THRESH  The band's own level where it starts to act. Lower it until the band moves.",
            "RANGE  The most the band can move: negative compresses, positive expands upward. 0 makes it a static EQ.",
            "ATTACK / RELEASE  How fast the band reacts and recovers.",
            "GRAPH  Drag a dot sideways for frequency and up or down for gain. Scroll for Q (width). Double-click resets gain.",
            "S / BYP  Solo plays only that band; BYP switches its processing off. The power icon removes the band.",
            "MODE  Multiband: each band listens to its own region. Wideband: every band listens to the whole signal.",
            "DETECT / KNEE  RMS follows loudness, Peak follows transients. Knee softens the start of the action.",
            "GLOBAL  Drag Threshold, Gain, Range, Attack or Release on the left to move every band together.",
            "OUTPUT / MIX  Final level, and the blend of processed with dry signal.",
        };
        for (auto* l : lines)
        {
            const juce::String s { juce::CharPointer_UTF8 (l) };
            const auto head = s.upToFirstOccurrenceOf ("  ", false, false), body = s.fromFirstOccurrenceOf ("  ", false, false);
            auto row = r.removeFromTop (56);
            g.setColour (col::ink); g.setFont (Fonts::inter (17.0f, 800));
            g.drawText (head, row.removeFromLeft (200), juce::Justification::topLeft, false);
            g.setFont (Fonts::inter (18.0f, 500)); g.setColour (col::inkSoft);
            g.drawFittedText (body, row.toNearestInt(), juce::Justification::topLeft, 2);
        }
        g.setFont (Fonts::inter (15.0f, 600)); g.setColour (col::inkMuted);
        g.drawText ("Click anywhere to close", r, juce::Justification::bottomRight, false);
    }
    void mouseUp (const juce::MouseEvent&) override { setVisible (false); }
};
} // namespace ui
