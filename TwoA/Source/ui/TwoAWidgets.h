// EXCLA 2A interface components (shared EXCLA controls and fonts come from Shared/).
#pragma once

#include "ExclaWidgets.h"
#include "../dsp/OptoEngine.h"

namespace ui
{
namespace twoa
{
    inline constexpr float kSweep = juce::MathConstants<float>::pi * 145.0f / 180.0f; // knobs turn ±145°, as the design's scales
    inline const juce::Colour readoutLime { 0xffd2f53c };

    // brushed-chrome knob with a lime value arc on its rim
    inline void knob (juce::Graphics& g, juce::Point<float> c, float discR, float a0, float av)
    {
        const float rimR = discR * 1.06f, arcR = discR * 1.045f;
        // shadow and dark rim
        juce::Path rim; rim.addEllipse (c.x - rimR, c.y - rimR, 2 * rimR, 2 * rimR);
        juce::DropShadow (juce::Colours::black.withAlpha (0.35f), juce::roundToInt (discR * 0.16f), { 0, juce::roundToInt (discR * 0.07f) }).drawForPath (g, rim);
        juce::ColourGradient rimGrad (juce::Colour (0xffc9cdd2), c.x, c.y - rimR, juce::Colour (0xff2b2e32), c.x, c.y + rimR, false);
        rimGrad.addColour (0.55, juce::Colour (0xff6e747b));
        g.setGradientFill (rimGrad);
        g.fillPath (rim);
        // lime value arc on the rim
        const float arcW = juce::jmax (2.5f, discR * 0.06f);
        if (av > a0 + 0.01f)
        {
            juce::Path val; val.addCentredArc (c.x, c.y, arcR, arcR, 0, a0, av, true);
            g.setColour (col::lime.withAlpha (0.35f)); g.strokePath (val, { arcW * 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
            g.setColour (col::limeHi); g.strokePath (val, { arcW, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
        }
        // brushed chrome disc
        const float r = discR * 0.985f;
        juce::Path disc; disc.addEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        juce::ColourGradient grad (juce::Colour (0xfff7f8f9), c.x - 0.35f * r, c.y - 0.45f * r, juce::Colour (0xff9aa1a8), c.x + 0.8f * r, c.y + 0.9f * r, true);
        grad.addColour (0.45, juce::Colour (0xffdfe2e5));
        g.setGradientFill (grad); g.fillPath (disc);
        g.saveState();
        g.reduceClipRegion (disc);
        // concentric brushing and two soft light wedges
        for (float rr = r * 0.08f; rr < r; rr += juce::jmax (1.5f, r * 0.028f))
        {
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.drawEllipse (c.x - rr, c.y - rr, 2 * rr, 2 * rr, 0.7f);
        }
        for (float a : { -0.7f, 2.45f })
        {
            juce::Path w; w.addPieSegment (c.x - r, c.y - r, 2 * r, 2 * r, a - 0.28f, a + 0.28f, 0.0f);
            g.setColour (juce::Colours::white.withAlpha (0.26f)); g.fillPath (w);
        }
        for (float a : { 0.85f, 4.0f })
        {
            juce::Path w; w.addPieSegment (c.x - r, c.y - r, 2 * r, 2 * r, a - 0.35f, a + 0.35f, 0.0f);
            g.setColour (juce::Colours::black.withAlpha (0.07f)); g.fillPath (w);
        }
        g.restoreState();
        g.setColour (juce::Colour (0xff7c838a)); g.strokePath (disc, juce::PathStrokeType (1.0f));
        // pointer
        const auto p1 = c.getPointOnCircumference (r * 0.42f, av), p2 = c.getPointOnCircumference (r * 0.86f, av);
        g.setColour (col::ink);
        g.drawLine ({ p1, p2 }, juce::jmax (3.0f, r * 0.075f));
    }

    // tick ring and numbers around a big knob (static, painted on the canvas)
    inline void knobScale (juce::Graphics& g, juce::Point<float> c, float rIn, float rOut, float rNum, juce::StringArray numbers, float px)
    {
        const float a0 = -kSweep, a1 = kSweep;
        g.setColour (col::ink);
        for (int i = 0; i <= 50; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / 50.0f;
            const bool major = i % 5 == 0;
            const auto p1 = c.getPointOnCircumference (major ? rIn - 4.0f : rIn, a), p2 = c.getPointOnCircumference (major ? rOut + 3.0f : rOut, a);
            g.drawLine ({ p1, p2 }, major ? 3.0f : 1.6f);
        }
        const auto f = Fonts::inter (px, 500);
        for (int i = 0; i < numbers.size(); ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / (float) (numbers.size() - 1);
            const auto p = c.getPointOnCircumference (rNum, a);
            draw::text (g, numbers[i], { p.x - 40.0f, p.y - px * 0.62f, 80.0f, px * 1.24f }, f, col::ink);
        }
    }
}

//==============================================================================
class TwoALookAndFeel final : public LookAndFeel
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override
    {
        const auto box = juce::Rectangle<int> (x, y, w, h).toFloat();
        const float discR = juce::jmin (box.getWidth(), box.getHeight()) * 0.5f / 1.12f;
        twoa::knob (g, box.getCentre(), discR, a0, a0 + pos * (a1 - a0));
    }
};

class TwoAKnob final : public juce::Slider
{
public:
    TwoAKnob()
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::twoPi - twoa::kSweep, juce::MathConstants<float>::twoPi + twoa::kSweep, true);
        setMouseDragSensitivity (260);
        setPopupDisplayEnabled (false, false, nullptr);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        setMouseDragSensitivity (e.mods.isShiftDown() ? 1000 : 260); // shift = fine adjust
        juce::Slider::mouseDown (e);
    }
};

//==============================================================================
// Dark readout with lime digits under a knob. Double-click to type a value.
class DarkReadout final : public juce::Component, public juce::SettableTooltipClient, private juce::Slider::Listener
{
public:
    std::function<juce::String (double)> format;
    std::function<double (const juce::String&)> parse;

    explicit DarkReadout (juce::Slider& s) : slider (s), sliderRef (&s)
    {
        slider.addListener (this);
        setMouseCursor (juce::MouseCursor::IBeamCursor);
        setTooltip ("Double-click to type a value");
    }
    ~DarkReadout() override { if (sliderRef != nullptr) slider.removeListener (this); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float rad = 9.0f;
        juce::Path p; p.addRoundedRectangle (r, rad);
        juce::DropShadow (juce::Colours::white.withAlpha (0.9f), 2, { 0, 1 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff070809), 0, r.getY(), juce::Colour (0xff1f2225), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (juce::Colour (0xff4b5056)); g.strokePath (p, juce::PathStrokeType (1.2f));
        if (editor != nullptr) return;
        draw::text (g, format ? format (slider.getValue()) : juce::String (slider.getValue(), 1), r.translated (0, 0.5f),
                    Fonts::inter (r.getHeight() * 0.62f, 700), twoa::readoutLime);
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        editor = std::make_unique<juce::TextEditor>();
        editor->setJustification (juce::Justification::centred);
        editor->setFont (Fonts::inter ((float) getHeight() * 0.5f, 700));
        editor->setText (format ? format (slider.getValue()) : juce::String (slider.getValue(), 1), false);
        editor->selectAll();
        editor->onReturnKey = [this] { commit(); };
        editor->onFocusLost = [this] { commit(); };
        editor->onEscapeKey = [this] { closeEditor(); };
        addAndMakeVisible (*editor);
        editor->setBounds (getLocalBounds().reduced (3));
        editor->grabKeyboardFocus();
        repaint();
    }

private:
    void commit()
    {
        if (editor == nullptr) return;
        const auto t = editor->getText().trim();
        if (t.containsAnyOf ("0123456789") || t.containsIgnoreCase ("inf") || t.equalsIgnoreCase ("flat"))
            slider.setValue (parse ? parse (t) : t.getDoubleValue(), juce::sendNotificationSync);
        closeEditor();
    }
    void closeEditor()
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<DarkReadout> (this)] { if (safe != nullptr) { safe->editor.reset(); safe->repaint(); } });
    }
    void sliderValueChanged (juce::Slider*) override { repaint(); }

    juce::Slider& slider;
    juce::Component::SafePointer<juce::Slider> sliderRef;
    std::unique_ptr<juce::TextEditor> editor;
};

//==============================================================================
// "[ FLAT ]" next to the HiFreq knob
class BracketValue final : public juce::Component, private juce::Slider::Listener
{
public:
    explicit BracketValue (juce::Slider& s) : slider (s), sliderRef (&s) { slider.addListener (this); setInterceptsMouseClicks (false, false); }
    ~BracketValue() override { if (sliderRef != nullptr) slider.removeListener (this); }
    void paint (juce::Graphics& g) override
    {
        const double v = slider.getValue();
        const juce::String t = v >= 99.95 ? "FLAT" : juce::String (v, 1);
        const auto r = getLocalBounds().toFloat();
        const auto f = Fonts::inter (19.0f, 700, 0.32f);
        draw::text (g, "[", r.withWidth (20.0f), Fonts::inter (21.0f, 600), col::ink);
        draw::text (g, "]", r.withLeft (r.getRight() - 20.0f), Fonts::inter (21.0f, 600), col::ink);
        draw::text (g, t, r.reduced (20.0f, 0).translated (3.0f, 0), f, col::ink);
    }
private:
    void sliderValueChanged (juce::Slider*) override { repaint(); }
    juce::Slider& slider;
    juce::Component::SafePointer<juce::Slider> sliderRef;
};

//==============================================================================
// Rounded segmented switch, horizontal (METER, ANALOG) or stacked (COMPRESS / LIMIT).
class Switch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (int)> onSelect;

    Switch (juce::StringArray segmentLabels, bool stacked, float fontPx) : labels (std::move (segmentLabels)), vertical (stacked), px (fontPx) {}
    void setSelected (int i) { if (i != selected) { selected = i; repaint(); } }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float radius = vertical ? 18.0f : r.getHeight() * 0.5f;
        juce::Path outline; outline.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colours::black.withAlpha (0.14f), 6, { 0, 3 }).drawForPath (g, outline);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff9fafb), 0, r.getY(), juce::Colour (0xffd9dde1), 0, r.getBottom(), false));
        g.fillPath (outline);
        g.setColour (juce::Colour (0xffa7adb4)); g.strokePath (outline, juce::PathStrokeType (1.4f));
        g.setColour (juce::Colours::white); g.strokePath (outline, juce::PathStrokeType (0.6f), juce::AffineTransform::translation (0, 1.0f));

        for (int i = 0; i < labels.size(); ++i)
        {
            auto seg = segment (i);
            const bool sel = i == selected;
            if (vertical || sel)
            {
                const auto lit = seg.reduced (4.0f);
                const float rr = vertical ? 13.0f : lit.getHeight() * 0.34f;
                if (sel) { juce::Path p; p.addRoundedRectangle (lit, rr); juce::DropShadow (col::lime.withAlpha (0.5f), 10, { 0, 2 }).drawForPath (g, p); }
                draw::chrome (g, lit, rr, sel, false, ! sel);
            }
            else if (i > 0 && i - 1 != selected)
            {
                g.setColour (juce::Colour (0xffaab0b6));
                g.fillRect (seg.getX(), seg.getY() + seg.getHeight() * 0.22f, 1.2f, seg.getHeight() * 0.56f);
            }
            draw::text (g, labels[i], seg, Fonts::inter (px, sel ? 800 : 700), col::ink);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < labels.size(); ++i)
            if (segment (i).contains (e.position)) { if (onSelect) onSelect (i); return; }
    }

private:
    juce::Rectangle<float> segment (int i) const
    {
        const auto r = getLocalBounds().toFloat().reduced (2.0f);
        const float n = (float) labels.size();
        if (vertical) { const float h = r.getHeight() / n; return { r.getX(), r.getY() + h * (float) i, r.getWidth(), h }; }
        const float w = r.getWidth() / n;
        return { r.getX() + w * (float) i, r.getY(), w, r.getHeight() };
    }

    juce::StringArray labels;
    bool vertical;
    float px;
    int selected = 0;
};

//==============================================================================
// LED ladder meter, 0 to -30 dB (canvas scale: y = 171 + 10.7 px per dB)
class LedMeter final : public juce::Component
{
public:
    static float yFor (float db) { return 171.0f + 10.7f * -db; } // canvas coordinates

    void setLevel (float linearPeak, float dt)
    {
        const float db = juce::Decibels::gainToDecibels (linearPeak, -100.0f);
        display = db > display ? db : juce::jmax (db, display - 24.0f * dt);
        const int lit = litCount();
        if (lit != lastLit) { lastLit = lit; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffbfc4ca), r.getX(), 0, juce::Colour (0xfff4f5f6), r.getRight(), 0, false));
        g.fillRoundedRectangle (r, 7.0f);
        const auto slot = r.reduced (3.0f);
        g.setColour (juce::Colour (0xff0d0e10)); g.fillRoundedRectangle (slot, 5.0f);
        const int lit = litCount();
        for (int i = 0; i < kSegs; ++i)
        {
            const auto seg = segment (i);
            const bool on = (kSegs - i) <= lit;
            if (on)
            {
                g.setColour (col::lime.withAlpha (0.35f)); g.fillRoundedRectangle (seg.expanded (1.5f), 2.5f);
                g.setGradientFill (juce::ColourGradient (col::limeHi, seg.getX(), 0, col::limeLo, seg.getRight(), 0, false));
            }
            else g.setColour (juce::Colour (0xff23262a));
            g.fillRoundedRectangle (seg, 1.5f);
        }
    }

private:
    static constexpr int kSegs = 26;
    juce::Rectangle<float> segment (int i) const // i = 0 at the top
    {
        const float top = 10.0f, bottom = (float) getHeight() - 7.0f, pitch = (bottom - top) / (float) kSegs;
        return { 6.0f, top + pitch * (float) i, (float) getWidth() - 12.0f, pitch * 0.68f };
    }
    int litCount() const
    {
        // segment k (from the bottom, 1-based) lights at -30 + (k - 1) * 30 / 26 dB
        if (display < -30.0f) return 0;
        return juce::jlimit (0, kSegs, (int) std::floor ((display + 30.0f) / 30.0f * (float) (kSegs - 1)) + 1);
    }
    float display = -100.0f;
    int lastLit = -1;
};

//==============================================================================
// VU meter: chrome bezel, cream face, lime needle with VU ballistics (about 300 ms, slight overshoot).
class VUMeter final : public juce::Component
{
public:
    enum class Mode { GR, Input, Output };

    void setMode (Mode m) { if (m != mode) { mode = m; face = {}; repaint(); } }

    // dB on the VU scale (GR mode: minus the gain reduction)
    void step (float targetDb, float dt)
    {
        const float target = juce::jlimit (-0.05f, 1.04f, positionFor (targetDb));
        constexpr float w = 2.0f * juce::MathConstants<float>::pi * 2.1f, zeta = 0.78f;
        const int sub = juce::jmax (1, (int) (dt / 0.001f));
        const float h = dt / (float) sub;
        for (int i = 0; i < sub; ++i)
        {
            const float acc = w * w * (target - pos) - 2.0f * zeta * w * vel;
            vel += acc * h;
            pos += vel * h;
            if (pos < -0.05f) { pos = -0.05f; vel = juce::jmax (0.0f, vel); }
            if (pos > 1.06f) { pos = 1.06f; vel = juce::jmin (0.0f, vel); }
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

        const auto faceR = faceBounds();
        g.saveState();
        g.reduceClipRegion (faceR.toNearestInt());
        // needle
        const auto piv = pivot();
        const auto tip = scalePoint (shown, kArcR + 16.0f);
        const auto dir = (tip - piv) / tip.getDistanceFrom (piv);
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.drawLine ({ piv.translated (4, 5), tip.translated (4, 5) }, 3.2f);
        g.setColour (juce::Colour (0xff7a9a00));
        g.drawLine ({ piv, tip }, 4.2f);
        g.setColour (col::limeHi);
        g.drawLine ({ piv, tip - dir * 1.0f }, 2.6f);
        // needle base
        const float br = 40.0f;
        juce::Path base; base.addEllipse (piv.x - br, piv.y - br, 2 * br, 2 * br);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4e53), piv.x, piv.y - br, juce::Colour (0xff0e0f11), piv.x, piv.y, false));
        g.fillPath (base);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawEllipse (piv.x - br + 1, piv.y - br + 1, 2 * br - 2, 2 * br - 2, 1.0f);
        // glass reflection
        juce::Path glass;
        glass.startNewSubPath (faceR.getX(), faceR.getY());
        glass.lineTo (faceR.getRight(), faceR.getY());
        glass.lineTo (faceR.getRight(), faceR.getY() + faceR.getHeight() * 0.18f);
        glass.quadraticTo (faceR.getCentreX(), faceR.getY() + faceR.getHeight() * 0.42f, faceR.getX(), faceR.getY() + faceR.getHeight() * 0.30f);
        glass.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.34f), 0, faceR.getY(), juce::Colours::white.withAlpha (0.02f), 0, faceR.getY() + faceR.getHeight() * 0.4f, false));
        g.fillPath (glass);
        g.restoreState();
        // inner shadow over the face edge
        juce::Path fp; fp.addRoundedRectangle (faceR, kFaceRadius);
        g.setColour (juce::Colours::black.withAlpha (0.25f)); g.strokePath (fp, juce::PathStrokeType (2.0f));
    }

private:
    // geometry in component coordinates (component = the bezel, canvas 740,147 .. 1372,455)
    static constexpr float kOriginX = 740.0f, kOriginY = 147.0f;
    static constexpr float kArcR = 346.0f, kArcHalf = 38.2f * juce::MathConstants<float>::pi / 180.0f, kFaceRadius = 40.0f;
    juce::Point<float> arcCentre() const { return { 1062.0f - kOriginX, 594.4f - kOriginY }; }
    juce::Point<float> pivot() const { return { 1062.0f - kOriginX, 440.0f - kOriginY }; }
    juce::Rectangle<float> faceBounds() const { return { 757.0f - kOriginX, 164.0f - kOriginY, 600.0f, 275.0f }; }

    // VU scale: needle deflection proportional to voltage, -20 at the left end, +3 at the right end
    static float positionFor (float db) { return (std::pow (10.0f, db / 20.0f) - 0.1f) / (1.4125375f - 0.1f); }
    juce::Point<float> scalePoint (float p, float radius) const
    {
        const float a = -kArcHalf + 2.0f * kArcHalf * p;
        return arcCentre() + juce::Point<float> (std::sin (a), -std::cos (a)) * radius;
    }

    void paintFace (juce::Graphics& g)
    {
        const auto outer = getLocalBounds().toFloat().reduced (2.0f);
        // chrome bezel
        juce::Path bezel; bezel.addRoundedRectangle (outer, 56.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 14, { 0, 6 }).drawForPath (g, bezel);
        juce::ColourGradient chrome (juce::Colour (0xfffdfdfe), 0, outer.getY(), juce::Colour (0xff9ba1a8), 0, outer.getBottom(), false);
        chrome.addColour (0.5, juce::Colour (0xffd7dbdf));
        chrome.addColour (0.55, juce::Colour (0xffeef0f2));
        g.setGradientFill (chrome); g.fillPath (bezel);
        g.setColour (juce::Colour (0xff8b9197)); g.strokePath (bezel, juce::PathStrokeType (1.4f));
        const auto inner = outer.reduced (9.0f);
        juce::Path innerP; innerP.addRoundedRectangle (inner, 48.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6d737a), 0, inner.getY(), juce::Colour (0xffe9ecef), 0, inner.getBottom(), false));
        g.strokePath (innerP, juce::PathStrokeType (3.0f));

        // cream face with a soft vignette
        const auto fr = faceBounds();
        juce::Path fp; fp.addRoundedRectangle (fr, kFaceRadius);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbf8f1), fr.getCentreX(), fr.getY() + fr.getHeight() * 0.35f,
                                                 juce::Colour (0xffe4ddcf), fr.getX(), fr.getBottom(), true));
        g.fillPath (fp);

        // scale arc: ink to 0 VU, red above
        const float p0 = positionFor (0.0f);
        auto arc = [&] (float from, float to, juce::Colour c, float width)
        {
            juce::Path a;
            for (int i = 0; i <= 60; ++i)
            {
                const auto pt = scalePoint (from + (to - from) * (float) i / 60.0f, kArcR);
                if (i == 0) a.startNewSubPath (pt); else a.lineTo (pt);
            }
            g.setColour (c); g.strokePath (a, { width, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
        };
        const juce::Colour red (0xffa3161a);
        arc (0.0f, p0, col::ink, 2.6f);
        arc (p0, 1.0f, red, 3.6f);

        struct Mark { float db; const char* label; bool major; };
        const Mark marks[] = { { -20, "-20", true }, { -15, "", false }, { -10, "-10", true }, { -7, "-7", true }, { -5, "-5", true },
                               { -3, "", true }, { -2, "-2", true }, { -1, "-1", true }, { 0, "0", true },
                               { 0.5f, "", false }, { 1, "1", true }, { 1.5f, "", false }, { 2, "2", true }, { 2.5f, "", false }, { 3, "3", true } };
        const auto fNum = Fonts::inter (23.0f, 500);
        for (const auto& m : marks)
        {
            const float p = positionFor (m.db);
            const auto c = m.db > 0.01f ? red : col::ink;
            g.setColour (c);
            g.drawLine ({ scalePoint (p, kArcR - 1.0f), scalePoint (p, kArcR + (m.major ? 20.0f : 11.0f)) }, m.major ? 2.4f : 1.6f);
            if (*m.label)
            {
                const auto lp = scalePoint (p, kArcR + 42.0f);
                juce::String t (m.label);
                if (m.db < 0) t = juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) + t.substring (1); // true minus sign
                draw::text (g, t, { lp.x - 34.0f, lp.y - 14.0f, 68.0f, 28.0f }, fNum, c);
            }
        }
        // end hooks
        for (float p : { 0.0f, 1.0f })
        {
            const auto e = scalePoint (p, kArcR);
            const float s = p < 0.5f ? 1.0f : -1.0f;
            g.setColour (p < 0.5f ? col::ink : red);
            g.drawLine (e.x, e.y, e.x + 9.0f * s, e.y - 9.0f, 2.4f);
        }

        // caption and the brand mark
        const juce::String caption = mode == Mode::GR ? "GAIN REDUCTION" : mode == Mode::Input ? "INPUT LEVEL" : "OUTPUT LEVEL";
        const auto fCap = Fonts::inter (17.0f, 700, 0.36f);
        const float cx = arcCentre().x;
        draw::text (g, caption, { cx - 160.0f, 305.0f - kOriginY, 320.0f, 24.0f }, fCap, col::ink);
        const float my = 362.0f - kOriginY;
        for (float dx : { -14.0f, 6.0f })
        {
            juce::Path s;
            s.startNewSubPath (cx + dx - 6.0f, my + 17.0f); s.lineTo (cx + dx + 4.0f, my + 17.0f);
            s.lineTo (cx + dx + 22.0f, my - 17.0f); s.lineTo (cx + dx + 12.0f, my - 17.0f); s.closeSubPath();
            g.setColour (col::lime); g.fillPath (s);
        }
    }

    Mode mode = Mode::GR;
    juce::Image face;
    float faceScale = 0.0f;
    float pos = 0.686f, vel = 0.0f, shown = -1.0f;
};

//==============================================================================
class TwoAGuide final : public juce::Component
{
public:
    TwoAGuide() { setInterceptsMouseClicks (true, false); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.45f));
        const auto card = getLocalBounds().toFloat().withSizeKeepingCentre (1180, 680);
        draw::panel (g, card, 26.0f);
        auto r = card.reduced (56, 40);
        draw::textAt (g, "EXCLA 2A", r.getX(), r.getY() + 46.0f, Fonts::display (46.0f), col::ink);
        r.removeFromTop (64);
        g.setFont (Fonts::inter (18.0f, 600, 0.2f)); g.setColour (col::inkMuted);
        g.drawText (juce::String (juce::CharPointer_UTF8 ("OPTO COMPRESSOR  \xc2\xb7  EXCLA AUDIO  \xc2\xb7  v" JucePlugin_VersionString)),
                    r.removeFromTop (30), juce::Justification::centredLeft, false);
        r.removeFromTop (18);
        const char* lines[] = {
            "PEAK REDUCTION  How much it compresses. Turn it up until the meter shows the reduction you want (30-50 is the usual range).",
            "GAIN  Make-up gain after the compression. 32.28 is unity; the readout shows dB.",
            "COMPRESS / LIMIT  Compress is about 3:1 and gentle; Limit is about 100:1 for catching peaks.",
            "AUTO MAKEUP  Gain follows Peak Reduction so the level stays about the same. Moving Gain never moves Peak Reduction.",
            "METER  The VU shows gain reduction, or input or output level (0 VU = -18 dBFS).",
            "HI FREQ  Makes the compression listen more to the highs (100 = flat). Lower it to tame harsh or sibilant sources.",
            "ANALOG  The hum and noise of the original's power supply, at 50 or 60 Hz mains, or off.",
            "MIX / TRIM  Blend in the dry signal for parallel compression; Trim sets the final output level.",
            "RELEASE  Like the T4 cell: half the release in about 60 ms, the rest over 1 to 15 seconds, longer after heavy compression.",
        };
        for (auto* l : lines)
        {
            const juce::String s { juce::CharPointer_UTF8 (l) };
            const auto head = s.upToFirstOccurrenceOf ("  ", false, false), body = s.fromFirstOccurrenceOf ("  ", false, false);
            auto row = r.removeFromTop (54);
            g.setColour (col::ink); g.setFont (Fonts::inter (18.0f, 800));
            g.drawText (head, row.removeFromLeft (230), juce::Justification::topLeft, false);
            g.setFont (Fonts::inter (19.0f, 500)); g.setColour (col::inkSoft);
            g.drawFittedText (body, row.toNearestInt(), juce::Justification::topLeft, 2);
        }
        g.setFont (Fonts::inter (16.0f, 600)); g.setColour (col::inkMuted);
        g.drawText ("Click anywhere to close", r, juce::Justification::bottomRight, false);
    }
    void mouseUp (const juce::MouseEvent&) override { setVisible (false); }
};
} // namespace ui
