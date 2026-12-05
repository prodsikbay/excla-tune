// EXCLA AUDIO interface kit: the building blocks shared by the newer EXCLA plugins
// (design-canvas editor, header controls, parameter-bound controls, meters, knob scales and the quick guide).
#pragma once

#include "ExclaWidgets.h"

namespace ui::kit
{
//==============================================================================
// Knob drawing: chrome or brushed-metal disc, optional lime value arc, black pointer.
struct KnobLook
{
    bool arc = true;          // lime value arc around the disc
    bool brushed = true;      // brushed-metal texture on the disc
    bool fromCentre = false;  // arc grows from the middle (bipolar controls)
    float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
    float discScale = 0.765f; // disc radius as a share of the half size
    float pointerWidth = 0.0f; // 0 = automatic
    float pointerFrom = 0.22f, pointerTo = 0.84f; // pointer span as a share of the disc radius
    float ringScale = 0.90f;   // value arc radius as a share of the half size
    float arcWidth = 0.0f;     // value arc stroke (0 = automatic)
    juce::Colour pointer = col::ink;
    juce::Colour track { 0xffdfe2e6 };
};

// spun (conic-brushed) metal: bright and dark lobes around the centre with fine radial grain
inline void brushedDisc (juce::Graphics& g, juce::Point<float> c, float r)
{
    juce::Path disc; disc.addEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.saveState();
    g.reduceClipRegion (disc);
    constexpr int n = 360;
    juce::Random grain (1234);
    const float step = juce::MathConstants<float>::twoPi / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float a = (float) i * step;
        // two bright lobes (upper left and lower right) like a lit spun-metal cap
        const float lobe = 0.5f + 0.5f * std::cos (2.0f * (a + 0.62f));
        const float b = 0.74f + 0.22f * lobe + 0.035f * (grain.nextFloat() - 0.5f);
        juce::Path w; w.addPieSegment (c.x - r - 1, c.y - r - 1, 2 * r + 2, 2 * r + 2, a - step * 0.6f, a + step * 0.6f, 0.0f);
        g.setColour (juce::Colour::fromFloatRGBA (b * 0.985f, b * 0.99f, b, 1.0f));
        g.fillPath (w);
    }
    // soft light from the top left and a darker rim
    juce::ColourGradient light (juce::Colours::white.withAlpha (0.38f), c.x - 0.45f * r, c.y - 0.55f * r,
                                juce::Colours::white.withAlpha (0.0f), c.x + 0.4f * r, c.y + 0.5f * r, true);
    g.setGradientFill (light); g.fillPath (disc);
    juce::ColourGradient rim (juce::Colours::black.withAlpha (0.0f), c.x, c.y, juce::Colours::black.withAlpha (0.10f), c.x + r, c.y, true);
    rim.addColour (0.82, juce::Colours::black.withAlpha (0.0f));
    g.setGradientFill (rim); g.fillPath (disc);
    g.setColour (juce::Colours::white.withAlpha (0.5f)); g.fillEllipse (c.x - r * 0.04f, c.y - r * 0.04f, r * 0.08f, r * 0.08f);
    g.restoreState();
}

// the knob body: drop shadow, chrome rim and the disc (does not move with the value, so it can be cached)
inline void knobBody (juce::Graphics& g, juce::Point<float> c, float r, bool brushed)
{
    juce::Path disc; disc.addEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    const float rr = r * 1.07f;
    juce::Path rimPath; rimPath.addEllipse (c.x - rr, c.y - rr, 2 * rr, 2 * rr);
    juce::DropShadow (juce::Colours::black.withAlpha (0.32f), juce::roundToInt (r * 0.38f), { 0, juce::roundToInt (r * 0.18f) }).drawForPath (g, rimPath);
    juce::ColourGradient ring (juce::Colours::white, c.x - rr * 0.5f, c.y - rr, juce::Colour (0xff8f979f), c.x + rr * 0.4f, c.y + rr, false);
    ring.addColour (0.55, juce::Colour (0xffd5d9de));
    g.setGradientFill (ring); g.fillPath (rimPath);
    g.setColour (juce::Colour (0xffa0a7ae)); g.strokePath (rimPath, juce::PathStrokeType (0.8f));
    if (brushed) brushedDisc (g, c, r);
    else
    {
        juce::ColourGradient grad (juce::Colours::white, c.x - 0.30f * r, c.y - 0.44f * r, juce::Colour (0xffb2b8bf), c.x + r * 0.9f, c.y + r * 0.9f, true);
        grad.addColour (0.42, juce::Colour (0xffe8eaed));
        g.setGradientFill (grad); g.fillPath (disc);
    }
    g.setColour (juce::Colour (0xff9ea5ac)); g.strokePath (disc, juce::PathStrokeType (1.0f));
    juce::Path hl; hl.addCentredArc (c.x, c.y, r - 1.2f, r - 1.2f, 0, -1.3f, 0.9f, true);
    g.setColour (juce::Colours::white.withAlpha (0.85f)); g.strokePath (hl, juce::PathStrokeType (1.4f));
}

inline void knobArc (juce::Graphics& g, juce::Point<float> c, float half, float av, const KnobLook& look)
{
    const float ringR = half * look.ringScale;
    const float stroke = look.arcWidth > 0.0f ? look.arcWidth : juce::jmax (3.0f, half * 0.085f);
    juce::Path track; track.addCentredArc (c.x, c.y, ringR, ringR, 0, look.a0, look.a1, true);
    g.setColour (look.track); g.strokePath (track, { stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    const float from = look.fromCentre ? 0.5f * (look.a0 + look.a1) : look.a0;
    if (std::abs (av - from) > 0.01f)
    {
        juce::Path val; val.addCentredArc (c.x, c.y, ringR, ringR, 0, juce::jmin (from, av), juce::jmax (from, av), true);
        g.setColour (col::lime.withAlpha (0.25f)); g.strokePath (val, { stroke * 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.setColour (col::lime); g.strokePath (val, { stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
}

inline void knobPointer (juce::Graphics& g, juce::Point<float> c, float r, float av, const KnobLook& look)
{
    const auto p1 = c.getPointOnCircumference (r * look.pointerFrom, av), p2 = c.getPointOnCircumference (r * look.pointerTo, av);
    g.setColour (look.pointer);
    g.drawLine ({ p1, p2 }, look.pointerWidth > 0.0f ? look.pointerWidth : juce::jmax (3.0f, r * 0.085f));
}

inline void knobFace (juce::Graphics& g, juce::Rectangle<float> box, float proportion, const KnobLook& look)
{
    const float half = juce::jmin (box.getWidth(), box.getHeight()) * 0.5f;
    const auto c = box.getCentre();
    const float r = half * look.discScale, av = look.a0 + proportion * (look.a1 - look.a0);
    if (look.arc) knobArc (g, c, half, av, look);
    knobBody (g, c, r, look.brushed);
    knobPointer (g, c, r, av, look);
}

// numbers (and optional ticks) evenly spread around a knob
inline void knobScale (juce::Graphics& g, juce::Point<float> c, float rLabel, const juce::StringArray& labels, const juce::Font& f,
                       juce::Colour colour = col::ink, float a0 = juce::MathConstants<float>::pi * 1.25f,
                       float a1 = juce::MathConstants<float>::pi * 2.75f, float tickR0 = 0.0f, float tickR1 = 0.0f, float tickW = 2.0f)
{
    const int n = labels.size();
    for (int i = 0; i < n; ++i)
    {
        const float a = n > 1 ? a0 + (a1 - a0) * (float) i / (float) (n - 1) : a0;
        if (tickR1 > tickR0) { g.setColour (colour); g.drawLine ({ c.getPointOnCircumference (tickR0, a), c.getPointOnCircumference (tickR1, a) }, tickW); }
        if (labels[i].isNotEmpty())
        {
            const auto p = c.getPointOnCircumference (rLabel, a);
            draw::text (g, labels[i], { p.x - 40.0f, p.y - f.getHeight() * 0.62f, 80.0f, f.getHeight() * 1.24f }, f, colour);
        }
    }
}

// dot ticks around a knob
inline void knobDots (juce::Graphics& g, juce::Point<float> c, float r, int n, float dot = 2.6f, juce::Colour colour = col::ink,
                      float a0 = juce::MathConstants<float>::pi * 1.25f, float a1 = juce::MathConstants<float>::pi * 2.75f)
{
    g.setColour (colour);
    for (int i = 0; i < n; ++i)
    {
        const auto p = c.getPointOnCircumference (r, a0 + (a1 - a0) * (float) i / (float) juce::jmax (1, n - 1));
        g.fillEllipse (p.x - dot, p.y - dot, 2 * dot, 2 * dot);
    }
}

class Knob final : public juce::Slider
{
public:
    explicit Knob (KnobLook l = {}) : look (l)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (look.a0, look.a1, true);
        setMouseDragSensitivity (240);
        setVelocityBasedMode (false);
    }
    KnobLook look;
    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat();
        const float half = juce::jmin (box.getWidth(), box.getHeight()) * 0.5f;
        const auto c = box.getCentre();
        const float r = half * look.discScale;
        const float av = look.a0 + (float) valueToProportionOfLength (getValue()) * (look.a1 - look.a0);
        if (look.arc) knobArc (g, c, half, av, look);
        // the body is cached at the screen's pixel density
        const float scale = juce::jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (! body.isValid() || std::abs (scale - bodyScale) > 0.01f || bodySize != getLocalBounds())
        {
            bodyScale = scale; bodySize = getLocalBounds();
            body = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt (box.getWidth() * scale)), juce::jmax (1, juce::roundToInt (box.getHeight() * scale)), true);
            juce::Graphics bg (body);
            bg.addTransform (juce::AffineTransform::scale (scale));
            knobBody (bg, c, r, look.brushed);
        }
        g.drawImageTransformed (body, juce::AffineTransform::scale (1.0f / bodyScale));
        knobPointer (g, c, r, av, look);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        setMouseDragSensitivity (e.mods.isShiftDown() ? 1000 : 240); // shift = fine adjust
        juce::Slider::mouseDown (e);
    }

private:
    juce::Image body;
    float bodyScale = 0.0f;
    juce::Rectangle<int> bodySize;
};

//==============================================================================
// Preset selector:  ‹ | Default ▼ | ›
class PresetBar final : public juce::Component
{
public:
    std::function<void (int)> onChoose;
    std::function<int()> currentIndex;
    juce::StringArray names;
    bool dividers = true;
    bool arrow = true;
    float fontPx = 24.0f;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float radius = r.getHeight() * 0.5f, side = r.getHeight() * 1.05f;
        juce::Path p; p.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 8, { 0, 3 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffe9ebee), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
        if (dividers)
        {
            g.setColour (col::divider);
            g.fillRect (r.getX() + side, r.getY() + 9.0f, 1.0f, r.getHeight() - 18.0f);
            g.fillRect (r.getRight() - side, r.getY() + 9.0f, 1.0f, r.getHeight() - 18.0f);
        }
        chevron (g, { r.getX() + side * 0.55f, r.getCentreY() }, -1, r.getHeight());
        chevron (g, { r.getRight() - side * 0.55f, r.getCentreY() }, 1, r.getHeight());
        const int idx = currentIndex ? currentIndex() : 0;
        auto mid = r.reduced (side, 0);
        if (arrow)
        {
            juce::Path tri; const float cx = mid.getRight() - 26.0f, cy = r.getCentreY();
            tri.addTriangle (cx - 9, cy - 5.5f, cx + 9, cy - 5.5f, cx, cy + 6.5f);
            g.setColour (col::ink); g.fillPath (tri);
            mid = mid.withTrimmedRight (40.0f).withTrimmedLeft (10.0f);
        }
        draw::text (g, names[idx], mid, Fonts::inter (fontPx, 600), col::ink);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int idx = currentIndex ? currentIndex() : 0, n = names.size();
        const float side = (float) getHeight() * 1.05f;
        if (e.position.x < side) { if (onChoose) onChoose ((idx + n - 1) % n); return; }
        if (e.position.x > (float) getWidth() - side) { if (onChoose) onChoose ((idx + 1) % n); return; }
        juce::PopupMenu m;
        for (int i = 0; i < n; ++i) m.addItem (names[i], true, i == idx, [this, i] { if (onChoose) onChoose (i); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()));
    }

private:
    static void chevron (juce::Graphics& g, juce::Point<float> c, int dir, float h)
    {
        const float s = h / 56.0f;
        juce::Path p; p.startNewSubPath (c.x - 6.0f * s * (float) dir, c.y - 12.0f * s); p.lineTo (c.x + 6.0f * s * (float) dir, c.y); p.lineTo (c.x - 6.0f * s * (float) dir, c.y + 12.0f * s);
        g.setColour (col::ink); g.strokePath (p, { 3.2f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
};

//==============================================================================
// Power button: lime when the plugin is active, grey when bypassed.
class PowerButton final : public juce::Button
{
public:
    explicit PowerButton (bool roundShape = false) : juce::Button ("Power"), round (roundShape)
    {
        setClickingTogglesState (true);
        setTooltip ("Power: switch the plugin on or off (bypass)");
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        const float radius = round ? r.getHeight() * 0.5f : 14.0f;
        if (on) { juce::Path p; p.addRoundedRectangle (r, radius); juce::DropShadow (col::lime.withAlpha (0.55f), 12, { 0, 2 }).drawForPath (g, p); }
        draw::chrome (g, r, radius, on, down);
        if (over && ! on) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (r, radius); }
        const auto c = r.getCentre();
        const float rad = r.getHeight() * 0.22f;
        juce::Path arc; arc.addCentredArc (c.x, c.y + 1.0f, rad, rad, 0, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
        g.setColour (on ? col::ink : juce::Colour (0xff8a9097));
        g.strokePath (arc, { 3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.drawLine (c.x, c.y - rad - 3.0f, c.x, c.y - 2.0f, 3.4f);
    }

private:
    bool round;
};

//==============================================================================
// A parameter readout you can drag (up/down), scroll, type into (double-click) or reset (alt-click).
class ParamPill final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Style { Inset, Raised, Dark };

    ParamPill (juce::RangedAudioParameter& p, float fontPx, Style s = Style::Inset, float radius = 10.0f, bool withArrows = false)
        : param (p), att (p, [this] (float) { repaint(); }), px (fontPx), style (s), corner (radius), arrows (withArrows)
    {
        att.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTooltip ("Drag up or down (shift for fine), scroll, or double-click to type. Alt-click resets.");
    }

    float arrowStep = 0.05f;     // plain units per arrow click
    float dragPixels = 260.0f;   // drag distance for the whole range
    int fontWeight = 700;
    juce::Colour textColour = col::ink;
    std::function<juce::String (float)> textFor; // optional custom text for a plain value

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        if (style == Style::Inset) draw::inset (g, r, corner);
        else if (style == Style::Dark)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c1e21), 0, r.getY(), juce::Colour (0xff0c0d0f), 0, r.getBottom(), false));
            g.fillRoundedRectangle (r, corner);
            g.setColour (juce::Colours::black); g.drawRoundedRectangle (r, corner, 1.0f);
        }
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
            g.setColour (textColour); g.fillPath (up); g.fillPath (dn);
            textArea = r.withRight (a.getX());
        }
        if (editor == nullptr)
        {
            const auto t = textFor ? textFor (param.convertFrom0to1 (param.getValue())) : param.getCurrentValueAsText();
            draw::text (g, t, textArea, Fonts::inter (px, fontWeight), textColour);
        }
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
    juce::Rectangle<float> arrowArea() const { return getLocalBounds().toFloat().withLeft ((float) getWidth() - 40.0f); }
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
// Rounded segmented switch bound to a choice (or bool) parameter: the selected segment is lime.
class Segmented final : public juce::Component, public juce::SettableTooltipClient
{
public:
    // values: the parameter index for each segment (defaults to 0, 1, 2 ...)
    Segmented (juce::RangedAudioParameter& p, juce::StringArray segmentLabels, float fontPx = 19.0f, std::vector<int> segValues = {})
        : param (p), att (p, [this] (float v) { current = juce::roundToInt (v); repaint(); }), labels (std::move (segmentLabels)),
          values (std::move (segValues)), px (fontPx)
    {
        if (values.empty()) for (int i = 0; i < labels.size(); ++i) values.push_back (i);
        att.sendInitialUpdate();
    }
    bool vertical = false;
    float radius = 14.0f;
    int weight = 600, litWeight = 700;
    std::vector<std::function<void (juce::Graphics&, juce::Rectangle<float>, bool)>> icons; // optional per-segment painters

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        juce::Path outline; outline.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colours::black.withAlpha (0.09f), 6, { 0, 2 }).drawForPath (g, outline);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffeceef1), 0, r.getBottom(), false));
        g.fillPath (outline);
        g.setColour (col::border); g.strokePath (outline, juce::PathStrokeType (1.0f));
        for (int i = 0; i < labels.size(); ++i)
        {
            const auto seg = segment (i);
            const bool sel = values[(size_t) i] == current;
            if (sel)
            {
                const auto lit = seg.reduced (2.5f);
                juce::Path p; p.addRoundedRectangle (lit, radius - 2.5f);
                juce::DropShadow (col::lime.withAlpha (0.5f), 9, { 0, 2 }).drawForPath (g, p);
                draw::chrome (g, lit, radius - 2.5f, true, false, false);
            }
            else if (i > 0 && values[(size_t) i - 1] != current)
            {
                g.setColour (col::divider);
                if (vertical) g.fillRect (seg.getX() + 10.0f, seg.getY(), seg.getWidth() - 20.0f, 1.0f);
                else g.fillRect (seg.getX(), seg.getY() + 10.0f, 1.0f, seg.getHeight() - 20.0f);
            }
            if (i < (int) icons.size() && icons[(size_t) i]) icons[(size_t) i] (g, seg, sel);
            else draw::text (g, labels[i], seg, Fonts::inter (px, sel ? litWeight : weight), col::ink);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < labels.size(); ++i)
            if (segment (i).contains (e.position)) { att.setValueAsCompleteGesture ((float) values[(size_t) i]); return; }
    }

private:
    juce::Rectangle<float> segment (int i) const
    {
        const auto r = getLocalBounds().toFloat();
        if (vertical) { const float h = r.getHeight() / (float) labels.size(); return { r.getX(), r.getY() + h * (float) i, r.getWidth(), h }; }
        const float w = r.getWidth() / (float) labels.size();
        return { r.getX() + w * (float) i, r.getY(), w, r.getHeight() };
    }

    juce::RangedAudioParameter& param;
    juce::ParameterAttachment att;
    juce::StringArray labels;
    std::vector<int> values;
    float px;
    int current = 0;
};

//==============================================================================
// Chrome push button bound to a bool parameter (lime when on). Text may contain a newline.
class ToggleChip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ToggleChip (juce::RangedAudioParameter& p, const juce::String& text, float fontPx = 16.0f, float radius = 10.0f)
        : param (p), att (p, [this] (float v) { on = v > 0.5f; repaint(); }), label (text), px (fontPx), corner (radius)
    { att.sendInitialUpdate(); }

    bool invert = false;      // lit when the parameter is off
    bool led = false;         // draw a small LED to the left instead of lighting the chip
    std::function<void (juce::Graphics&, juce::Rectangle<float>, bool)> icon;

    void paint (juce::Graphics& g) override
    {
        const bool lit = on != invert;
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        if (lit && ! led) { juce::Path p; p.addRoundedRectangle (r, corner); juce::DropShadow (col::lime.withAlpha (0.45f), 9, { 0, 2 }).drawForPath (g, p); }
        draw::chrome (g, r, corner, lit && ! led, down);
        if (icon) { icon (g, r, lit); return; }
        g.setColour (col::ink);
        g.setFont (Fonts::inter (px, lit ? 800 : 700));
        const auto lines = juce::StringArray::fromLines (label);
        const float lh = px * 1.15f;
        float y = r.getCentreY() - lh * (float) lines.size() * 0.5f;
        for (const auto& l : lines) { g.drawText (l, juce::Rectangle<float> (r.getX(), y, r.getWidth(), lh), juce::Justification::centred, false); y += lh; }
    }
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false;
        if (getLocalBounds().contains (e.getPosition())) att.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
        repaint();
    }

private:
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment att;
    juce::String label;
    float px, corner;
    bool on = false, down = false;
};

// round LED (lime when lit)
inline void ledLight (juce::Graphics& g, juce::Point<float> c, float r, bool lit, juce::Colour litColour = col::lime)
{
    g.setColour (juce::Colour (0xffb9bec4)); g.fillEllipse (c.x - r - 2.0f, c.y - r - 2.0f, 2 * r + 4.0f, 2 * r + 4.0f);
    if (lit)
    {
        for (int k = 3; k >= 1; --k)
        {
            const float gr = r + 2.5f * (float) k;
            g.setColour (litColour.withAlpha (0.16f)); g.fillEllipse (c.x - gr, c.y - gr, 2 * gr, 2 * gr);
        }
        juce::ColourGradient bg (litColour.brighter (0.7f), c.x - r * 0.25f, c.y - r * 0.35f, litColour, c.x + r * 0.6f, c.y + r * 0.8f, true);
        g.setGradientFill (bg);
    }
    else
    {
        juce::ColourGradient bg (juce::Colour (0xff9aa0a6), c.x - r * 0.3f, c.y - r * 0.4f, juce::Colour (0xff5a5f65), c.x, c.y + r, true);
        g.setGradientFill (bg);
    }
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::white.withAlpha (lit ? 0.75f : 0.5f)); g.fillEllipse (c.x - r * 0.5f, c.y - r * 0.72f, r * 0.7f, r * 0.42f);
}

//==============================================================================
// Stepped rotary switch for a choice parameter (attach with a SliderAttachment). Positions are spread evenly from
// a0 to a1 (radians, clockwise from 12 o'clock). Looks: a brushed knob with a pointer, a white chicken-head, or a
// white knob with a raised bar.
class StepKnob final : public juce::Slider
{
public:
    enum class Look { Metal, ChickenHead, Bar };
    StepKnob (Look l, float startAngle, float endAngle) : look (l)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        const float twoPi = juce::MathConstants<float>::twoPi;
        setRotaryParameters (startAngle + twoPi, endAngle + twoPi, true);
        setMouseDragSensitivity (160);
        setVelocityBasedMode (false);
    }
    Look look;
    float discScale = 0.78f;      // knob radius as a share of the half size
    KnobLook metal;               // pointer settings for the Metal look

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat();
        const float half = juce::jmin (box.getWidth(), box.getHeight()) * 0.5f;
        const auto c = box.getCentre();
        const auto rp = getRotaryParameters();
        const float av = rp.startAngleRadians + (float) valueToProportionOfLength (getValue()) * (rp.endAngleRadians - rp.startAngleRadians);
        const float r = half * discScale;
        if (look == Look::Metal) { knobBody (g, c, r, true); knobPointer (g, c, r, av, metal); return; }

        // white bakelite-style knob
        juce::Path disc; disc.addEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        juce::DropShadow (juce::Colours::black.withAlpha (0.30f), juce::roundToInt (r * 0.35f), { 0, juce::roundToInt (r * 0.16f) }).drawForPath (g, disc);
        juce::ColourGradient body (juce::Colours::white, c.x - r * 0.4f, c.y - r * 0.6f, juce::Colour (0xffc9ced3), c.x + r * 0.5f, c.y + r, true);
        body.addColour (0.55, juce::Colour (0xffeef0f2));
        g.setGradientFill (body); g.fillPath (disc);
        g.setColour (juce::Colour (0xffb4bac0)); g.strokePath (disc, juce::PathStrokeType (1.0f));
        juce::Path hl; hl.addCentredArc (c.x, c.y, r - 1.5f, r - 1.5f, 0, -1.4f, 0.8f, true);
        g.setColour (juce::Colours::white); g.strokePath (hl, juce::PathStrokeType (1.6f));

        const auto rot = juce::AffineTransform::rotation (av, c.x, c.y);
        juce::Path bar;
        if (look == Look::ChickenHead) bar.addRoundedRectangle (c.x - r * 0.30f, c.y - r * 1.12f, r * 0.60f, r * 2.02f, r * 0.30f);
        else                           bar.addRoundedRectangle (c.x - r * 0.24f, c.y - r * 1.02f, r * 0.48f, r * 2.04f, r * 0.20f);
        bar.applyTransform (rot);
        juce::DropShadow (juce::Colours::black.withAlpha (0.28f), juce::roundToInt (r * 0.2f), { 0, juce::roundToInt (r * 0.08f) }).drawForPath (g, bar);
        const auto b = bar.getBounds();
        juce::ColourGradient bg (juce::Colours::white, b.getX(), b.getY(), juce::Colour (0xffd9dde1), b.getRight(), b.getBottom(), false);
        g.setGradientFill (bg); g.fillPath (bar);
        g.setColour (juce::Colour (0xffaeb4ba)); g.strokePath (bar, juce::PathStrokeType (1.0f));
        // lime index line on the pointing half
        juce::Path line;
        line.addRoundedRectangle (c.x - r * 0.055f, c.y - r * (look == Look::ChickenHead ? 1.02f : 0.94f), r * 0.11f, r * 0.62f, r * 0.05f);
        line.applyTransform (rot);
        g.setColour (col::lime); g.fillPath (line);
    }
    void mouseDown (const juce::MouseEvent& e) override { setMouseDragSensitivity (e.mods.isShiftDown() ? 600 : 160); juce::Slider::mouseDown (e); }
};

//==============================================================================
// Labels around a stepped control; the current one can be shown as a lime pill.
class ChoiceLabels final : public juce::Component
{
public:
    struct Item { juce::String text; juce::Point<float> centre; };
    ChoiceLabels (juce::RangedAudioParameter& p, std::vector<Item> it, juce::Font f)
        : att (p, [this] (float v) { current = juce::roundToInt (v); repaint(); }), items (std::move (it)), font (f)
    {
        setInterceptsMouseClicks (false, false);
        att.sendInitialUpdate();
    }
    bool pill = true;
    void paint (juce::Graphics& g) override
    {
        for (int i = 0; i < (int) items.size(); ++i)
        {
            const auto& it = items[(size_t) i];
            const float w = draw::textWidth (font, it.text) + font.getHeight() * 0.9f, h = font.getHeight() * 1.35f;
            const juce::Rectangle<float> r (it.centre.x - w * 0.5f, it.centre.y - h * 0.5f, w, h);
            if (pill && i == current)
            {
                juce::Path p; p.addRoundedRectangle (r, h * 0.5f);
                juce::DropShadow (col::lime.withAlpha (0.45f), 7, { 0, 1 }).drawForPath (g, p);
                g.setColour (col::lime); g.fillPath (p);
            }
            draw::text (g, it.text, r, font, col::ink);
        }
    }

private:
    juce::ParameterAttachment att;
    std::vector<Item> items;
    juce::Font font;
    int current = 0;
};

//==============================================================================
// One button of a choice parameter (lime when that choice is selected), for button groups in any layout.
class ChoiceChip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceChip (juce::RangedAudioParameter& p, int choiceIndex, const juce::String& text, float fontPx = 18.0f, float radius = 12.0f)
        : att (p, [this] (float v) { on = juce::roundToInt (v) == index; repaint(); }), index (choiceIndex), label (text), px (fontPx), corner (radius)
    { att.sendInitialUpdate(); }

    bool outlineWhenOn = false;   // show the selection as a lime outline instead of a lime fill
    std::function<void (juce::Graphics&, juce::Rectangle<float>, bool)> icon;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (2.0f);
        const bool fill = on && ! outlineWhenOn;
        if (on) { juce::Path p; p.addRoundedRectangle (r, corner); juce::DropShadow (col::lime.withAlpha (outlineWhenOn ? 0.35f : 0.5f), 10, { 0, 2 }).drawForPath (g, p); }
        draw::chrome (g, r, corner, fill, down);
        if (on && outlineWhenOn) { g.setColour (col::lime); g.drawRoundedRectangle (r.reduced (1.0f), corner, 2.5f); }
        if (icon) { icon (g, r, on); return; }
        g.setColour (col::ink);
        g.setFont (Fonts::inter (px, on ? 800 : 700));
        const auto lines = juce::StringArray::fromLines (label);
        const float lh = px * 1.15f;
        float y = r.getCentreY() - lh * (float) lines.size() * 0.5f;
        for (const auto& l : lines) { g.drawText (l, juce::Rectangle<float> (r.getX(), y, r.getWidth(), lh), juce::Justification::centred, false); y += lh; }
    }
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false;
        if (getLocalBounds().contains (e.getPosition())) att.setValueAsCompleteGesture ((float) index);
        repaint();
    }

private:
    juce::ParameterAttachment att;
    int index;
    juce::String label;
    float px, corner;
    bool on = false, down = false;
};

//==============================================================================
// Small pill switch for a bool parameter: knob on the right and a lime track when on.
class PillToggle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PillToggle (juce::RangedAudioParameter& p) : att (p, [this] (float v) { on = v > 0.5f; repaint(); }) { att.sendInitialUpdate(); }
    juce::String onText, offText;   // optional words on the track ("ON" / "OFF")
    float textPx = 0.0f;            // 0 = from the height
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.5f);
        const float rad = r.getHeight() * 0.5f;
        juce::Path p; p.addRoundedRectangle (r, rad);
        juce::DropShadow (juce::Colours::black.withAlpha (0.12f), 4, { 0, 1 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe2e5e8), 0, r.getY(), juce::Colours::white, 0, r.getBottom(), false));
        g.fillPath (p);
        if (on)
        {
            juce::Path lit; lit.addRoundedRectangle (r.withWidth (r.getWidth() * 0.62f), rad);
            g.setGradientFill (juce::ColourGradient (col::limeHi, 0, r.getY(), col::lime, 0, r.getBottom(), false));
            g.fillPath (lit);
        }
        g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
        const float d = r.getHeight() - 2.0f;
        const auto k = juce::Rectangle<float> (on ? r.getRight() - d - 1.0f : r.getX() + 1.0f, r.getY() + 1.0f, d, d);
        if ((on ? onText : offText).isNotEmpty())
        {
            const auto area = on ? r.withRight (k.getX()) : r.withLeft (k.getRight());
            draw::text (g, on ? onText : offText, area, Fonts::inter (textPx > 0.0f ? textPx : r.getHeight() * 0.55f, 700), on ? col::ink : col::inkMuted);
        }
        juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 4, { 0, 1 }).drawForRectangle (g, k.toNearestInt());
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, k.getX(), k.getY(), juce::Colour (0xffd5d9dd), k.getRight(), k.getBottom(), false));
        g.fillEllipse (k);
        g.setColour (juce::Colour (0xffb0b6bc)); g.drawEllipse (k, 0.8f);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

private:
    juce::ParameterAttachment att;
    bool on = false;
};

//==============================================================================
// Console fader (attach with a SliderAttachment): a slot and a white cap with a lime line.
class Fader final : public juce::Slider
{
public:
    Fader() : juce::Slider (juce::Slider::LinearVertical, juce::Slider::NoTextBox)
    {
        setVelocityBasedMode (false);
        setSliderSnapsToMousePosition (false);   // drags move the cap from where it is
    }
    float slotX = 0.5f;           // slot position as a share of the width
    float slotWidth = 9.0f;
    bool litBelow = false;        // fill the slot below the cap with lime (a level-style fader)
    bool lightSlot = false;       // a pale recessed slot instead of the dark one
    float capW = 52.0f, capH = 104.0f;
    float topPad = 0.0f, bottomPad = 0.0f;   // travel insets (the cap centre runs from topPad to height - bottomPad)

    float yForProportion (float p) const { return topPad + (1.0f - p) * ((float) getHeight() - topPad - bottomPad); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const float x = r.getWidth() * slotX;
        const float sw = slotWidth;
        const auto slot = juce::Rectangle<float> (x - sw * 0.5f, topPad - 14.0f, sw, r.getHeight() - topPad - bottomPad + 28.0f);
        g.setColour (juce::Colours::white.withAlpha (0.8f)); g.fillRoundedRectangle (slot.expanded (2.0f), sw * 0.5f + 1.5f);
        if (lightSlot)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffcfd3d7), slot.getX(), 0, juce::Colour (0xffe9ebee), slot.getRight(), 0, false));
            g.fillRoundedRectangle (slot, sw * 0.5f);
            g.setColour (juce::Colours::black.withAlpha (0.08f)); g.drawRoundedRectangle (slot.reduced (0.5f), sw * 0.5f, 1.0f);
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d31), slot.getX(), 0, juce::Colour (0xff111214), slot.getRight(), 0, false));
            g.fillRoundedRectangle (slot, sw * 0.5f);
        }
        const float y = yForProportion ((float) valueToProportionOfLength (getValue()));
        if (litBelow && y < slot.getBottom() - sw)
        {
            const auto lit = juce::Rectangle<float> (slot.getX() + 2.5f, y, slot.getWidth() - 5.0f, slot.getBottom() - 3.0f - y);
            g.setColour (col::glow.withAlpha (0.35f)); g.fillRoundedRectangle (lit.expanded (2.0f, 0.0f), sw * 0.5f);
            g.setGradientFill (juce::ColourGradient (col::limeHi, lit.getX(), 0, col::lime, lit.getRight(), 0, false));
            g.fillRoundedRectangle (lit, sw * 0.5f - 2.0f);
        }
        const auto cap = juce::Rectangle<float> (x - capW * 0.5f, y - capH * 0.5f, capW, capH);
        juce::Path p; p.addRoundedRectangle (cap, 8.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.35f), 10, { 0, 4 }).drawForPath (g, p);
        juce::ColourGradient cg (juce::Colours::white, 0, cap.getY(), juce::Colour (0xffd2d6db), 0, cap.getBottom(), false);
        cg.addColour (0.45, juce::Colour (0xfff2f3f5));
        cg.addColour (0.55, juce::Colour (0xffe1e4e8));
        g.setGradientFill (cg); g.fillPath (p);
        g.setColour (juce::Colour (0xffaeb4ba)); g.strokePath (p, juce::PathStrokeType (1.0f));
        g.setColour (juce::Colours::white); g.drawLine (cap.getX() + 6.0f, cap.getY() + 3.0f, cap.getRight() - 6.0f, cap.getY() + 3.0f, 1.5f);
        g.setColour (col::lime.withAlpha (0.4f)); g.fillRoundedRectangle (cap.getCentreX() - capW * 0.32f, y - 4.0f, capW * 0.64f, 8.0f, 4.0f);
        g.setColour (col::lime); g.fillRoundedRectangle (cap.getCentreX() - capW * 0.3f, y - 2.0f, capW * 0.6f, 4.0f, 2.0f);
    }
    void mouseDown (const juce::MouseEvent& e) override { setMouseDragSensitivity (e.mods.isShiftDown() ? 1200 : 300); juce::Slider::mouseDown (e); }
};

//==============================================================================
// Vintage bat-handle toggle for a bool parameter (handle up = on), with a lime glow when on.
class BatToggle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BatToggle (juce::RangedAudioParameter& p) : att (p, [this] (float v) { on = v > 0.5f; repaint(); }) { att.sendInitialUpdate(); }
    bool isOn() const noexcept { return on; }
    std::function<void()> onChange;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto c = r.getCentre();
        const float w = r.getWidth() * 0.5f;
        // plate
        auto plate = juce::Rectangle<float> (c.x - w * 0.5f, r.getY() + r.getHeight() * 0.12f, w, r.getHeight() * 0.76f);
        juce::Path pp; pp.addRoundedRectangle (plate, w * 0.5f);
        if (on) { juce::DropShadow (col::lime.withAlpha (0.8f), juce::roundToInt (w * 0.35f), { 0, 0 }).drawForPath (g, pp); }
        juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 6, { 0, 2 }).drawForPath (g, pp);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f6), plate.getX(), 0, juce::Colour (0xffb7bdc3), plate.getRight(), 0, false));
        g.fillPath (pp);
        g.setColour (on ? col::limeEdge : juce::Colour (0xff9aa0a6)); g.strokePath (pp, juce::PathStrokeType (on ? 2.0f : 1.0f));
        // nut
        const float nr = w * 0.34f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9ecef), c.x - nr, c.y - nr, juce::Colour (0xff5d6369), c.x + nr, c.y + nr, false));
        g.fillEllipse (c.x - nr, c.y - nr, 2 * nr, 2 * nr);
        g.setColour (juce::Colour (0xff3a3e43)); g.drawEllipse (c.x - nr, c.y - nr, 2 * nr, 2 * nr, 1.0f);
        // handle
        const float len = r.getHeight() * 0.36f, hw = w * 0.26f;
        const float tipY = on ? c.y - len : c.y + len;
        juce::Path h;
        h.startNewSubPath (c.x - hw * 0.45f, c.y);
        h.lineTo (c.x - hw * 0.7f, tipY);
        h.lineTo (c.x + hw * 0.7f, tipY);
        h.lineTo (c.x + hw * 0.45f, c.y);
        h.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffafbfc), c.x - hw, 0, juce::Colour (0xff6f757b), c.x + hw, 0, false));
        g.fillPath (h);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - hw, tipY - hw * 0.6f, juce::Colour (0xff7d838a), c.x + hw, tipY + hw * 0.6f, false));
        g.fillEllipse (c.x - hw * 0.8f, tipY - hw * 0.8f, hw * 1.6f, hw * 1.6f);
        g.setColour (juce::Colour (0xff5b6066)); g.drawEllipse (c.x - hw * 0.8f, tipY - hw * 0.8f, hw * 1.6f, hw * 1.6f, 0.8f);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition())) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); if (onChange) onChange(); }
    }

private:
    juce::ParameterAttachment att;
    bool on = false;
};

// round LED that follows a bool parameter
class ParamLED final : public juce::Component
{
public:
    explicit ParamLED (juce::RangedAudioParameter& p, bool litWhenOn = true)
        : att (p, [this, litWhenOn] (float v) { lit = (v > 0.5f) == litWhenOn; repaint(); }) { setInterceptsMouseClicks (false, false); att.sendInitialUpdate(); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        ledLight (g, r.getCentre(), juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - 5.0f, lit);
    }

private:
    juce::ParameterAttachment att;
    bool lit = false;
};

//==============================================================================
// Analog VU meter: bezel, cream face, -20..+3 scale with a coloured hot zone, logo and a needle with VU ballistics.
struct VUStyle
{
    juce::Rectangle<float> face;          // the face (component coordinates)
    juce::Point<float> arcCentre, pivot;  // centre of the scale arc and the needle pivot
    float radius = 200.0f, halfAngle = 0.62f;
    juce::Colour hot = col::lime;         // +1..+3 zone and labels
    bool hotLabels = true;                // draw the +1..+3 numbers and ticks in the hot colour
    bool thickHot = true;                 // a thick bar under the hot zone
    bool darkBezel = false;
    bool cornerVU = true;                 // "VU" in both top corners
    bool topVU = false;                   // a single "VU" centred above the scale
    bool leftVU = false;                  // a single "VU" in the top-left corner
    float vuInsetX = 18.0f, vuInsetY = 14.0f;
    bool minusTwoTick = true;             // a tick at -2
    bool minusTwoLabel = false;           // ... with its number
    float numberPx = 22.0f;
    float logoY = 0.0f, logoPx = 30.0f;   // logo baseline (0 = none)
    juce::String logo = "EXCLA", logoSub = "AUDIO";
    float bezel = 14.0f, corner = 16.0f;
    juce::Colour faceHi { 0xfffdfdfb }, faceLo { 0xffe4e4de };
};

class VUMeter final : public juce::Component
{
public:
    explicit VUMeter (VUStyle s) : style (std::move (s)) {}
    void setStyle (VUStyle s) { style = std::move (s); face = {}; repaint(); }
    void setCaption (const juce::String& c) { if (c != caption) { caption = c; face = {}; repaint(); } }

    static float positionFor (float db) { return (std::pow (10.0f, db / 20.0f) - 0.1f) / (1.4125375f - 0.1f); }

    void step (float targetDb, float dt)
    {
        const float target = juce::jlimit (-0.06f, 1.05f, positionFor (targetDb));
        constexpr float w = 2.0f * juce::MathConstants<float>::pi * 2.1f, zeta = 0.78f;
        const int sub = juce::jmax (1, (int) (dt / 0.001f));
        const float h = dt / (float) sub;
        for (int i = 0; i < sub; ++i)
        {
            const float acc = w * w * (target - pos) - 2.0f * zeta * w * vel;
            vel += acc * h;
            pos += vel * h;
            if (pos < -0.06f) { pos = -0.06f; vel = juce::jmax (0.0f, vel); }
            if (pos > 1.07f) { pos = 1.07f; vel = juce::jmin (0.0f, vel); }
        }
        if (std::abs (pos - shown) > 0.0008f) { shown = pos; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const float scale = juce::jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (! face.isValid() || std::abs (scale - faceScale) > 0.01f)
        {
            faceScale = scale;
            face = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) getWidth() * scale), juce::roundToInt ((float) getHeight() * scale), true);
            juce::Graphics fg (face);
            fg.addTransform (juce::AffineTransform::scale (scale));
            paintFace (fg);
        }
        g.drawImageTransformed (face, juce::AffineTransform::scale (1.0f / faceScale));

        const auto fr = style.face;
        g.saveState();
        g.reduceClipRegion (fr.toNearestInt());
        const auto tip = scalePoint (shown, style.radius + 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        g.drawLine ({ style.pivot.translated (3, 4), tip.translated (3, 4) }, 3.0f);
        g.setColour (juce::Colour (0xff141517)); g.drawLine ({ style.pivot, tip }, 3.0f);
        // glass
        juce::Path glass;
        glass.startNewSubPath (fr.getRight() - fr.getWidth() * 0.32f, fr.getY());
        glass.lineTo (fr.getRight(), fr.getY());
        glass.lineTo (fr.getRight(), fr.getBottom());
        glass.lineTo (fr.getRight() - fr.getWidth() * 0.12f, fr.getBottom());
        glass.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.28f), fr.getRight(), fr.getY(), juce::Colours::white.withAlpha (0.0f), fr.getRight() - fr.getWidth() * 0.3f, fr.getBottom(), false));
        g.fillPath (glass);
        for (int i = 0; i < 5; ++i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.08f - 0.015f * (float) i));
            g.drawRoundedRectangle (fr.reduced ((float) i), style.corner * 0.5f, 1.0f);
        }
        g.restoreState();
    }

private:
    juce::Point<float> scalePoint (float p, float radius) const
    {
        const float a = -style.halfAngle + 2.0f * style.halfAngle * p;
        return style.arcCentre + juce::Point<float> (std::sin (a), -std::cos (a)) * radius;
    }

    void paintFace (juce::Graphics& g)
    {
        const auto outer = getLocalBounds().toFloat().reduced (2.0f);
        juce::Path bezel; bezel.addRoundedRectangle (outer, style.corner);
        juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 14, { 0, 5 }).drawForPath (g, bezel);
        if (style.darkBezel)
        {
            juce::ColourGradient bz (juce::Colour (0xff3a3d41), 0, outer.getY(), juce::Colour (0xff0c0d0f), 0, outer.getBottom(), false);
            g.setGradientFill (bz); g.fillPath (bezel);
            g.setColour (juce::Colour (0xff5b6066)); g.strokePath (bezel, juce::PathStrokeType (1.4f));
        }
        else
        {
            juce::ColourGradient bz (juce::Colour (0xfffdfdfe), 0, outer.getY(), juce::Colour (0xffb9bfc5), 0, outer.getBottom(), false);
            bz.addColour (0.5, juce::Colour (0xffe3e6e9));
            g.setGradientFill (bz); g.fillPath (bezel);
            g.setColour (juce::Colour (0xffa7adb3)); g.strokePath (bezel, juce::PathStrokeType (1.2f));
            juce::Path inner; inner.addRoundedRectangle (outer.reduced (style.bezel * 0.5f), style.corner * 0.7f);
            g.setColour (juce::Colour (0xff9da3a9)); g.strokePath (inner, juce::PathStrokeType (1.2f));
        }
        const auto fr = style.face;
        {
            // chrome frame around the face
            const auto fo = fr.expanded (style.darkBezel ? 5.0f : 7.0f);
            juce::Path frame; frame.addRoundedRectangle (fo, style.corner * 0.75f);
            juce::ColourGradient fg (juce::Colour (0xffaeb4ba), 0, fo.getY(), juce::Colour (0xff9aa0a7), 0, fo.getBottom(), false);
            fg.addColour (0.12, juce::Colour (0xfff7f8f9));
            fg.addColour (0.85, juce::Colour (0xffe9ebed));
            g.setGradientFill (fg); g.fillPath (frame);
            g.setColour (juce::Colour (0xff8d939a)); g.strokePath (frame, juce::PathStrokeType (1.0f));
        }
        juce::Path fp; fp.addRoundedRectangle (fr, style.corner * 0.5f);
        g.setGradientFill (juce::ColourGradient (style.faceHi, fr.getCentreX(), fr.getY() + fr.getHeight() * 0.35f,
                                                 style.faceLo, fr.getX(), fr.getBottom(), true));
        g.fillPath (fp);

        const float p0 = positionFor (0.0f);
        juce::Path a;
        for (int i = 0; i <= 60; ++i) { const auto pt = scalePoint (p0 * (float) i / 60.0f, style.radius); if (i == 0) a.startNewSubPath (pt); else a.lineTo (pt); }
        g.setColour (col::ink); g.strokePath (a, { 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
        if (style.thickHot)
        {
            juce::Path hot;
            const int n = 40;
            for (int i = 0; i <= n; ++i) { const auto pt = scalePoint (p0 + (1.0f - p0) * (float) i / (float) n, style.radius + 2.0f); if (i == 0) hot.startNewSubPath (pt); else hot.lineTo (pt); }
            for (int i = n; i >= 0; --i) { const float p = p0 + (1.0f - p0) * (float) i / (float) n; hot.lineTo (scalePoint (p, style.radius - 7.0f - 3.0f * (float) i / (float) n)); }
            hot.closeSubPath();
            g.setColour (style.hot); g.fillPath (hot);
        }
        else
        {
            juce::Path hot;
            for (int i = 0; i <= 30; ++i) { const auto pt = scalePoint (p0 + (1.0f - p0) * (float) i / 30.0f, style.radius); if (i == 0) hot.startNewSubPath (pt); else hot.lineTo (pt); }
            g.setColour (style.hot); g.strokePath (hot, { 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
        }

        struct Mark { float db; const char* label; };
        const Mark marks[] = { { -20, "-20" }, { -10, "-10" }, { -7, "-7" }, { -5, "-5" }, { -3, "-3" }, { -2, "" }, { -1, "-1" },
                               { 0, "0" }, { 1, "+1" }, { 2, "+2" }, { 3, "+3" } };
        const auto fNum = Fonts::inter (style.numberPx, 600);
        for (const auto& m : marks)
        {
            if (! *m.label && ! style.minusTwoTick) continue;
            const char* label = (! *m.label && style.minusTwoLabel) ? "-2" : m.label;
            const float p = positionFor (m.db);
            const auto c = m.db > 0.01f && style.hotLabels ? style.hot : col::ink;
            g.setColour (c);
            g.drawLine ({ scalePoint (p, style.radius - 1.0f), scalePoint (p, style.radius + 14.0f) }, 2.2f);
            if (*label)
            {
                const auto lp = scalePoint (p, style.radius + 14.0f + style.numberPx * 0.95f);
                draw::text (g, label, { lp.x - 34.0f, lp.y - style.numberPx * 0.62f, 68.0f, style.numberPx * 1.24f }, fNum, c);
            }
        }
        const auto fVU = Fonts::inter (style.numberPx * 1.1f, 700);
        if (style.cornerVU)
        {
            draw::text (g, "VU", { fr.getX() + style.vuInsetX, fr.getY() + style.vuInsetY, 60.0f, 30.0f }, fVU, col::ink, juce::Justification::centredLeft);
            draw::text (g, "VU", { fr.getRight() - style.vuInsetX - 60.0f, fr.getY() + style.vuInsetY, 60.0f, 30.0f }, fVU, col::ink, juce::Justification::centredRight);
        }
        if (style.topVU)
            draw::text (g, "VU", { style.arcCentre.x - 40.0f, fr.getY() + 6.0f, 80.0f, 28.0f }, fVU, col::ink);
        if (style.leftVU)
            draw::text (g, "VU", { fr.getX() + style.vuInsetX, fr.getY() + style.vuInsetY, 60.0f, 30.0f }, fVU, col::ink, juce::Justification::centredLeft);
        if (style.logoY > 0.0f)
        {
            const auto fLogo = Fonts::display (style.logoPx);
            const float w = draw::textWidth (fLogo, style.logo);
            draw::textAt (g, style.logo, style.arcCentre.x - w * 0.5f, style.logoY, fLogo, col::ink);
            if (style.logoSub.isNotEmpty())
            {
                const auto fSub = Fonts::brandSmall (style.logoPx * 0.36f, 0.62f);
                const float ws = draw::textWidth (fSub, style.logoSub) - 0.62f * style.logoPx * 0.36f;
                draw::textAt (g, style.logoSub, style.arcCentre.x - ws * 0.5f, style.logoY + style.logoPx * 0.62f, fSub, col::ink);
            }
        }
        if (caption.isNotEmpty())
            draw::text (g, caption, { style.arcCentre.x - 120.0f, fr.getBottom() - 28.0f, 240.0f, 20.0f }, Fonts::inter (13.0f, 700, 0.25f), juce::Colour (0xff6b6457));
    }

    VUStyle style;
    juce::String caption;
    juce::Image face;
    float faceScale = 0.0f;
    float pos = 0.0f, vel = 0.0f, shown = -1.0f;
};

//==============================================================================
// Vertical tube meter; yFor maps dB to a y position in the component (top = loud).
class BarMeter final : public juce::Component
{
public:
    std::function<float (float)> yFor;
    juce::Colour tube { 0xff15171a };
    bool segmented = false;
    float corner = 7.0f;

    void setLevel (float linearPeak)
    {
        const float db = juce::Decibels::gainToDecibels (linearPeak, -100.0f);
        display = juce::jmax (db, display - 1.2f);
        const float y = juce::jlimit (3.0f, (float) getHeight(), yFor ? yFor (display) : (float) getHeight() * (1.0f - juce::jlimit (0.0f, 1.0f, (display + 60.0f) / 60.0f)));
        if (std::abs (y - shownY) > 0.4f) { shownY = y; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc8ccd1), 0, 0, juce::Colour (0xfff7f8f9), r.getWidth(), 0, false));
        g.fillRoundedRectangle (r, corner);
        const auto t = r.reduced (3.0f);
        g.setGradientFill (juce::ColourGradient (tube.brighter (0.15f), 0, t.getY(), tube, 0, t.getBottom(), false));
        g.fillRoundedRectangle (t, corner - 2.0f);
        if (shownY < t.getBottom() - 2.0f)
        {
            const auto bar = juce::Rectangle<float> (t.getX() + 1.5f, juce::jmax (t.getY() + 1.5f, shownY), t.getWidth() - 3.0f, t.getBottom() - 1.5f - juce::jmax (t.getY() + 1.5f, shownY));
            g.setGradientFill (juce::ColourGradient (col::limeHi, 0, bar.getY(), col::lime, 0, bar.getBottom(), false));
            g.fillRoundedRectangle (bar, juce::jmax (1.0f, corner - 4.0f));
            if (segmented)
            {
                g.setColour (tube);
                for (float y = bar.getBottom() - 9.0f; y > bar.getY(); y -= 9.0f) g.fillRect (bar.getX(), y, bar.getWidth(), 2.0f);
            }
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * 0.35f).translated (2.0f, 0), 2.0f);
        }
    }

private:
    float display = -100.0f, shownY = 10000.0f;
};

//==============================================================================
// Quick guide overlay: a card with a title, a subtitle and "HEAD  body" lines.
class Guide final : public juce::Component
{
public:
    juce::String title, subtitle;
    juce::StringArray lines;
    float cardW = 1100.0f, cardH = 720.0f, headW = 200.0f;

    Guide() { setInterceptsMouseClicks (true, false); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.45f));
        const auto card = getLocalBounds().toFloat().withSizeKeepingCentre (juce::jmin (cardW, (float) getWidth() - 40.0f), juce::jmin (cardH, (float) getHeight() - 40.0f));
        draw::panel (g, card, 26.0f);
        auto r = card.reduced (50, 36);
        draw::textAt (g, title, r.getX(), r.getY() + 40.0f, Fonts::display (38.0f), col::ink);
        r.removeFromTop (54);
        g.setFont (Fonts::inter (16.0f, 600, 0.2f)); g.setColour (col::inkMuted);
        g.drawText (subtitle + juce::String (juce::CharPointer_UTF8 ("  \xc2\xb7  EXCLA AUDIO  \xc2\xb7  v")) + JucePlugin_VersionString,
                    r.removeFromTop (26), juce::Justification::centredLeft, false);
        r.removeFromTop (12);
        const float rowH = juce::jmin (54.0f, (r.getHeight() - 30.0f) / (float) juce::jmax (1, lines.size()));
        for (const auto& s : lines)
        {
            const auto head = s.upToFirstOccurrenceOf ("  ", false, false), body = s.fromFirstOccurrenceOf ("  ", false, false);
            auto row = r.removeFromTop (rowH);
            g.setColour (col::ink); g.setFont (Fonts::inter (16.5f, 800));
            g.drawText (head, row.removeFromLeft (headW), juce::Justification::topLeft, false);
            g.setFont (Fonts::inter (17.0f, 500)); g.setColour (col::inkSoft);
            g.drawFittedText (body, row.toNearestInt(), juce::Justification::topLeft, 2);
        }
        g.setFont (Fonts::inter (15.0f, 600)); g.setColour (col::inkMuted);
        g.drawText ("Click anywhere to close", r, juce::Justification::bottomRight, false);
    }
    void mouseUp (const juce::MouseEvent&) override { setVisible (false); }
};

//==============================================================================
// Design canvas: everything is laid out at the design's pixel size and scaled to the window.
// The static artwork is painted once into a cache.
class Canvas final : public juce::Component
{
public:
    std::function<void (juce::Graphics&)> paintStatic;
    float W = 1000.0f, H = 600.0f;
    void invalidate() { cache = {}; repaint(); }

    void paint (juce::Graphics& g) override
    {
        const float scale = juce::jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (! cache.isValid() || std::abs (scale - cacheScale) > 0.01f)
        {
            cacheScale = scale;
            cache = juce::Image (juce::Image::ARGB, juce::roundToInt (W * scale), juce::roundToInt (H * scale), true);
            juce::Graphics cg (cache);
            cg.addTransform (juce::AffineTransform::scale (scale));
            if (paintStatic) paintStatic (cg);
        }
        g.drawImageTransformed (cache, juce::AffineTransform::scale (1.0f / cacheScale));
    }

private:
    juce::Image cache;
    float cacheScale = 0.0f;
};

// Editor base: scaled canvas, shared look and feel, the header controls and the settings menu.
class EditorBase : public juce::AudioProcessorEditor, protected juce::Timer
{
public:
    EditorBase (juce::AudioProcessor& p, float designW, float designH, float& scaleRef)
        : juce::AudioProcessorEditor (&p), uiScale (scaleRef)
    {
        canvas.W = designW; canvas.H = designH;
        setLookAndFeel (&laf);
        addAndMakeVisible (canvas);
        canvas.setOpaque (true);
        canvas.addChildComponent (guide);
    }
    ~EditorBase() override { stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics&) override {}
    void resized() override
    {
        const float s = (float) getWidth() / canvas.W;
        canvas.setBounds (0, 0, (int) canvas.W, (int) canvas.H);
        canvas.setTransform (juce::AffineTransform::scale (s));
        guide.setBounds (0, 0, (int) canvas.W, (int) canvas.H);
        uiScale = s;
    }

protected:
    // call at the end of the derived constructor
    void finishSetup (float startScale, float minScale, float maxScale, int timerHz = 30)
    {
        setResizable (true, true);
        getConstrainer()->setFixedAspectRatio (canvas.W / canvas.H);
        setResizeLimits (juce::roundToInt (canvas.W * minScale), juce::roundToInt (canvas.H * minScale),
                         juce::roundToInt (canvas.W * maxScale), juce::roundToInt (canvas.H * maxScale));
        setSize (juce::roundToInt (canvas.W * startScale), juce::roundToInt (canvas.H * startScale));
        guide.toFront (false);
        startTimerHz (timerHz);
    }

    // preset bar + power + gear wiring
    void attachHeader (juce::AudioProcessorValueTreeState& vts, const juce::String& bypassId, juce::StringArray presetNames,
                       std::function<int()> current, std::function<void (int)> choose)
    {
        presetBar.names = std::move (presetNames);
        presetBar.currentIndex = std::move (current);
        presetBar.onChoose = [this, choose] (int i) { choose (i); presetBar.repaint(); };
        canvas.addAndMakeVisible (presetBar);
        canvas.addAndMakeVisible (power);
        bypassAtt = std::make_unique<juce::ParameterAttachment> (*vts.getParameter (bypassId),
            [this] (float v) { power.setToggleState (v < 0.5f, juce::dontSendNotification); });
        power.onClick = [this] { bypassAtt->setValueAsCompleteGesture (power.getToggleState() ? 0.0f : 1.0f); };
        bypassAtt->sendInitialUpdate();
        canvas.addAndMakeVisible (gear);
        gear.onClick = [this] { showSettingsMenu(); };
        resetToDefault = [choose] { choose (0); };
    }

    void showSettingsMenu()
    {
        juce::PopupMenu size, menu;
        for (int pct : sizes)
            size.addItem (juce::String (pct) + "%", true, std::abs (uiScale * 100.0f - (float) pct) < 1.0f,
                          [this, pct] { setSize (juce::roundToInt (canvas.W * (float) pct / 100.0f), juce::roundToInt (canvas.H * (float) pct / 100.0f)); });
        menu.addSectionHeader (guide.title);
        menu.addItem ("Quick guide", [this] { guide.setVisible (true); guide.toFront (false); });
        menu.addSubMenu ("Interface size", size);
        for (auto& extra : extraMenuItems) extra (menu);
        menu.addSeparator();
        menu.addItem ("Reset to default", [this] { if (resetToDefault) resetToDefault(); presetBar.repaint(); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gear));
    }

    void refreshPresetName (int idx) { if (idx != lastPreset) { lastPreset = idx; presetBar.repaint(); } }

    float& uiScale;
    Fonts::Holder fonts; // declared before the components so the typefaces outlive them
    LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };
    Canvas canvas;
    PresetBar presetBar;
    PowerButton power;
    IconButton gear { "Settings", IconButton::Icon::Gear };
    Guide guide;
    std::vector<int> sizes { 50, 65, 80, 100 };
    std::vector<std::function<void (juce::PopupMenu&)>> extraMenuItems;
    std::function<void()> resetToDefault;
    std::unique_ptr<juce::ParameterAttachment> bypassAtt;
    int lastPreset = -1;
};

//==============================================================================
// small drawing helpers for static artwork
inline void hDivider (juce::Graphics& g, float x0, float x1, float y)
{
    g.setColour (juce::Colour (0xffc9ced4)); g.fillRect (x0, y, x1 - x0, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x0, y + 1.0f, x1 - x0, 1.0f);
}
inline void vDivider (juce::Graphics& g, float x, float y0, float y1)
{
    g.setColour (juce::Colour (0xffcfd4d9)); g.fillRect (x, y0, 1.0f, y1 - y0);
    g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (x + 1.0f, y0, 1.0f, y1 - y0);
}
inline void centred (juce::Graphics& g, const juce::String& t, float cx, float baseline, const juce::Font& f, juce::Colour c = col::ink)
{
    draw::textAt (g, t, cx - draw::textWidth (f, t) * 0.5f, baseline, f, c);
}
// the EXCLA AUDIO / NAME lockup scaled so that "EXCLA" is logoWidth wide, with its baseline at logoBaseline
inline void lockup (juce::Graphics& g, float x, float logoBaseline, float logoWidth, const juce::String& name)
{
    const float k = logoWidth / draw::textWidth (Fonts::display (39.0f), "EXCLA");
    g.saveState();
    g.addTransform (juce::AffineTransform::scale (k).translated (x, logoBaseline - 6.3f * k));
    draw::brandLockup (g, 0.0f, 0.0f, name);
    g.restoreState();
}
// three lime slashes (the EXCLA accent)
inline void slashes (juce::Graphics& g, float x, float y, float h, float w = 30.0f, float gap = 10.0f, int n = 3)
{
    g.setColour (col::lime);
    for (int i = 0; i < n; ++i)
    {
        const float x0 = x + (float) i * (w + gap);
        juce::Path p; p.addQuadrilateral (x0 + h * 0.6f, y, x0 + w + h * 0.6f, y, x0 + w, y + h, x0, y + h);
        g.fillPath (p);
    }
}
// light card with a soft shadow
inline void card (juce::Graphics& g, juce::Rectangle<float> r, float radius = 24.0f) { draw::panel (g, r, radius); }
// window background
inline void background (juce::Graphics& g, float W, float H)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f3f5), 0, 0, juce::Colour (0xffdcdfe3), 0, H, false));
    g.fillRect (0.0f, 0.0f, W, H);
    juce::Path sheen; sheen.startNewSubPath (W * 0.55f, 0); sheen.lineTo (W * 0.75f, 0); sheen.lineTo (W * 0.45f, H); sheen.lineTo (W * 0.25f, H); sheen.closeSubPath();
    g.setColour (juce::Colours::white.withAlpha (0.18f)); g.fillPath (sheen);
}
} // namespace ui::kit
