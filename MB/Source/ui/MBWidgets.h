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

