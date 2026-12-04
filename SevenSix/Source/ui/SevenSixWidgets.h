// EXCLA 76 interface components (shared EXCLA controls and fonts come from Shared/).
#pragma once

#include "ExclaWidgets.h"
#include "../dsp/FetEngine.h"

namespace ui
{
namespace sevensix
{
    inline constexpr float kSweep = juce::MathConstants<float>::pi * 143.0f / 180.0f; // knobs turn about 143 degrees each way

    // brushed-chrome knob: dark rim, lime value arc, lime pointer
    inline void knob (juce::Graphics& g, juce::Point<float> c, float discR, float a0, float av)
    {
        const float rimR = discR * 1.07f, arcR = discR * 1.05f;
        juce::Path rim; rim.addEllipse (c.x - rimR, c.y - rimR, 2 * rimR, 2 * rimR);
        juce::DropShadow (juce::Colours::black.withAlpha (0.38f), juce::roundToInt (discR * 0.18f), { 0, juce::roundToInt (discR * 0.08f) }).drawForPath (g, rim);
        juce::ColourGradient rimGrad (juce::Colour (0xffd5d9dd), c.x, c.y - rimR, juce::Colour (0xff24272b), c.x, c.y + rimR, false);
        rimGrad.addColour (0.5, juce::Colour (0xff7d838a));
        g.setGradientFill (rimGrad); g.fillPath (rim);
        const float arcW = juce::jmax (2.5f, discR * 0.065f);
        if (av > a0 + 0.01f)
        {
            juce::Path val; val.addCentredArc (c.x, c.y, arcR, arcR, 0, a0, av, true);
            g.setColour (col::lime.withAlpha (0.35f)); g.strokePath (val, { arcW * 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
            g.setColour (col::limeHi); g.strokePath (val, { arcW, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
        }
        const float r = discR * 0.98f;
        juce::Path disc; disc.addEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        juce::ColourGradient grad (juce::Colour (0xfff8f9fa), c.x - 0.35f * r, c.y - 0.45f * r, juce::Colour (0xff9ca3aa), c.x + 0.8f * r, c.y + 0.9f * r, true);
        grad.addColour (0.45, juce::Colour (0xffe0e3e6));
        g.setGradientFill (grad); g.fillPath (disc);
        g.saveState();
        g.reduceClipRegion (disc);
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
        const auto p1 = c.getPointOnCircumference (r * 0.30f, av), p2 = c.getPointOnCircumference (r * 0.84f, av);
        const float w = juce::jmax (3.5f, r * 0.085f);
        g.setColour (juce::Colour (0xff5d7a00)); g.drawLine ({ p1, p2 }, w + 2.0f);
        g.setColour (col::limeHi); g.drawLine ({ p1, p2 }, w);
    }

    // numbers and ticks around a big knob (static, painted on the canvas)
    inline void bigScale (juce::Graphics& g, juce::Point<float> c, float rTick, float rNum, const juce::StringArray& numbers, float px)
    {
        const auto f = Fonts::inter (px, 700);
        for (int i = 0; i < numbers.size(); ++i)
        {
            const float a = -kSweep + 2.0f * kSweep * (float) i / (float) (numbers.size() - 1);
            g.setColour (col::ink);
            g.drawLine ({ c.getPointOnCircumference (rTick, a), c.getPointOnCircumference (rTick + 10.0f, a) }, 3.0f);
            const auto p = c.getPointOnCircumference (rNum, a);
            draw::text (g, numbers[i], { p.x - 40.0f, p.y - px * 0.62f, 80.0f, px * 1.24f }, f, col::ink);
        }
    }

    // dot ring around a small knob, with end labels
    inline void dotScale (juce::Graphics& g, juce::Point<float> c, float rDot, int dots, const juce::String& lo, const juce::String& hi, float rLabel, float px)
    {
        g.setColour (col::ink);
        for (int i = 0; i < dots; ++i)
        {
            const float a = -kSweep + 2.0f * kSweep * (float) i / (float) (dots - 1);
            const auto p = c.getPointOnCircumference (rDot, a);
            g.fillEllipse (p.x - 2.6f, p.y - 2.6f, 5.2f, 5.2f);
        }
        const auto f = Fonts::inter (px, 700);
        for (int side = 0; side < 2; ++side)
        {
            const auto p = c.getPointOnCircumference (rLabel, side == 0 ? -kSweep : kSweep);
            draw::text (g, side == 0 ? lo : hi, { p.x - 50.0f, p.y - px * 0.62f, 100.0f, px * 1.24f }, f, col::ink);
        }
    }
}

//==============================================================================
class SevenSixLookAndFeel final : public LookAndFeel
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override
    {
        const auto box = juce::Rectangle<int> (x, y, w, h).toFloat();
        const float discR = juce::jmin (box.getWidth(), box.getHeight()) * 0.5f / 1.12f;
        sevensix::knob (g, box.getCentre(), discR, a0, a0 + pos * (a1 - a0));
    }
};

class SevenSixKnob final : public juce::Slider
{
public:
    SevenSixKnob()
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::twoPi - sevensix::kSweep, juce::MathConstants<float>::twoPi + sevensix::kSweep, true);
        setMouseDragSensitivity (260);
        setPopupDisplayEnabled (true, true, nullptr);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        setMouseDragSensitivity (e.mods.isShiftDown() ? 1000 : 260); // shift = fine adjust
        juce::Slider::mouseDown (e);
    }
};

//==============================================================================
// Lamp above the meter: lime while running; red for a moment when the output goes over 0 dBFS (click to clear).
class Lamp final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Lamp() { setTooltip ("Lights red when the output goes over 0 dBFS. Click to clear."); }
    void setState (bool on, bool overNow, float dt)
    {
        if (overNow) overHold = 1.5f; else overHold = juce::jmax (0.0f, overHold - dt);
        const int s = ! on ? 0 : overHold > 0.0f ? 2 : 1;
        if (s != state) { state = s; repaint(); }
    }
    void mouseDown (const juce::MouseEvent&) override { overHold = 0.0f; state = -1; repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (4.0f);
        const auto c = r.getCentre();
        const float rad = r.getWidth() * 0.5f;
        const juce::Colour lit = state == 2 ? juce::Colour (0xffff3b30) : col::limeHi;
        if (state > 0) { g.setColour (lit.withAlpha (0.35f)); g.fillEllipse (r.expanded (3.0f)); }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f3f5), c.x, c.y - rad, juce::Colour (0xff70767d), c.x, c.y + rad, false));
        g.fillEllipse (r);
        const auto bulb = r.reduced (rad * 0.18f);
        juce::ColourGradient bg (state > 0 ? lit.brighter (0.6f) : juce::Colour (0xff9aa0a6), bulb.getCentreX() - bulb.getWidth() * 0.2f, bulb.getY() + bulb.getHeight() * 0.25f,
                                 state > 0 ? lit.darker (0.4f) : juce::Colour (0xff4a4f55), bulb.getCentreX(), bulb.getBottom(), true);
        g.setGradientFill (bg); g.fillEllipse (bulb);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.fillEllipse (bulb.getX() + bulb.getWidth() * 0.25f, bulb.getY() + bulb.getHeight() * 0.15f, bulb.getWidth() * 0.3f, bulb.getHeight() * 0.22f);
    }
private:
    float overHold = 0.0f;
    int state = -1;
};

//==============================================================================
// VU meter: black bezel, cream face with the EXCLA 76 mark, lime needle with VU ballistics.
class VUMeter76 final : public juce::Component
{
public:
    enum class Mode { GR, Input, Output };
    void setMode (Mode m) { if (m != mode) { mode = m; face = {}; repaint(); } }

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

        const auto fr = faceBounds();
        g.saveState();
        g.reduceClipRegion (fr.toNearestInt());
        const auto piv = pivot();
        const auto tip = scalePoint (shown, kArcR + 14.0f);
        const auto dir = (tip - piv) / tip.getDistanceFrom (piv);
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.drawLine ({ piv.translated (4, 5), tip.translated (4, 5) }, 3.0f);
        g.setColour (juce::Colour (0xff6f8f00)); g.drawLine ({ piv, tip }, 4.0f);
        g.setColour (col::limeHi); g.drawLine ({ piv, tip - dir * 1.0f }, 2.4f);
        // glass reflection
        juce::Path glass;
        glass.startNewSubPath (fr.getX(), fr.getY());
        glass.lineTo (fr.getRight(), fr.getY());
        glass.lineTo (fr.getRight(), fr.getY() + fr.getHeight() * 0.16f);
        glass.quadraticTo (fr.getCentreX(), fr.getY() + fr.getHeight() * 0.40f, fr.getX(), fr.getY() + fr.getHeight() * 0.28f);
        glass.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.30f), 0, fr.getY(), juce::Colours::white.withAlpha (0.02f), 0, fr.getY() + fr.getHeight() * 0.4f, false));
        g.fillPath (glass);
        // inner shadow
        for (int i = 0; i < 6; ++i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.10f - 0.015f * (float) i));
            g.drawRect (fr.reduced ((float) i), 1.0f);
        }
        g.restoreState();
    }

private:
    // component = the bezel at canvas 1372,185 (530 x 287)
    static constexpr float kOriginX = 1372.0f, kOriginY = 185.0f;
    static constexpr float kArcR = 283.0f, kArcHalf = 36.7f * juce::MathConstants<float>::pi / 180.0f;
    juce::Point<float> arcCentre() const { return { 1639.0f - kOriginX, 565.0f - kOriginY }; }
    juce::Point<float> pivot() const { return { 1639.0f - kOriginX, 478.0f - kOriginY }; }
    juce::Rectangle<float> faceBounds() const { return { 1398.0f - kOriginX, 205.0f - kOriginY, 480.0f, 245.0f }; }

    static float positionFor (float db) { return (std::pow (10.0f, db / 20.0f) - 0.1f) / (1.4125375f - 0.1f); }
    juce::Point<float> scalePoint (float p, float radius) const
    {
        const float a = -kArcHalf + 2.0f * kArcHalf * p;
        return arcCentre() + juce::Point<float> (std::sin (a), -std::cos (a)) * radius;
    }

    void paintFace (juce::Graphics& g)
    {
        const auto outer = getLocalBounds().toFloat().reduced (2.0f);
        juce::Path bezel; bezel.addRoundedRectangle (outer, 18.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.35f), 16, { 0, 7 }).drawForPath (g, bezel);
        juce::ColourGradient bz (juce::Colour (0xff3a3d41), 0, outer.getY(), juce::Colour (0xff0c0d0f), 0, outer.getBottom(), false);
        bz.addColour (0.08, juce::Colour (0xff1b1d20));
        g.setGradientFill (bz); g.fillPath (bezel);
        g.setColour (juce::Colour (0xff5b6066)); g.strokePath (bezel, juce::PathStrokeType (1.4f));
        const auto lip = outer.reduced (12.0f);
        g.setColour (juce::Colour (0xff050506)); g.fillRoundedRectangle (lip, 8.0f);

        const auto fr = faceBounds();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffcfaf4), fr.getCentreX(), fr.getY() + fr.getHeight() * 0.40f,
                                                 juce::Colour (0xffd9d3c4), fr.getX(), fr.getBottom(), true));
        g.fillRect (fr);

        const float p0 = positionFor (0.0f);
        juce::Path a;
        for (int i = 0; i <= 60; ++i)
        {
            const auto pt = scalePoint (p0 * (float) i / 60.0f, kArcR);
            if (i == 0) a.startNewSubPath (pt); else a.lineTo (pt);
        }
        g.setColour (col::ink); g.strokePath (a, { 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::butt });
        // lime wedge over the 0 .. +3 zone, widening to the right
        juce::Path wedge;
        const int n = 40;
        for (int i = 0; i <= n; ++i)
        {
            const auto pt = scalePoint (p0 + (1.0f - p0) * (float) i / (float) n, kArcR);
            if (i == 0) wedge.startNewSubPath (pt); else wedge.lineTo (pt);
        }
        for (int i = n; i >= 0; --i) { const float p = p0 + (1.0f - p0) * (float) i / (float) n; wedge.lineTo (scalePoint (p, kArcR - 2.0f - 11.0f * (float) i / (float) n)); }
        wedge.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col::lime, scalePoint (p0, kArcR).x, 0, juce::Colour (0xff8ab800), scalePoint (1.0f, kArcR).x, 0, false));
        g.fillPath (wedge);

        const juce::Colour green (0xff7aa600);
        struct Mark { float db; const char* label; bool major; };
        const Mark marks[] = { { -20, "-20", true }, { -15, "", false }, { -10, "-10", true }, { -7, "-7", true }, { -5, "-5", true },
                               { -3, "", true }, { -2, "-2", true }, { -1, "-1", true }, { 0, "0", true },
                               { 1, "1", true }, { 2, "2", true }, { 3, "3", true } };
        const auto fNum = Fonts::inter (22.0f, 600);
        for (const auto& m : marks)
        {
            const float p = positionFor (m.db);
            const auto c = m.db > 0.01f ? green : col::ink;
            g.setColour (c);
            g.drawLine ({ scalePoint (p, kArcR - 1.0f), scalePoint (p, kArcR + (m.major ? 18.0f : 10.0f)) }, m.major ? 2.4f : 1.6f);
            if (*m.label)
            {
                const auto lp = scalePoint (p, kArcR + 38.0f);
                juce::String t (m.label);
                if (m.db < 0) t = juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) + t.substring (1);
                draw::text (g, t, { lp.x - 32.0f, lp.y - 13.0f, 64.0f, 26.0f }, fNum, c);
            }
        }
        for (float p : { 0.0f, 1.0f })
        {
            const auto e = scalePoint (p, kArcR);
            const float s = p < 0.5f ? 1.0f : -1.0f;
            g.setColour (p < 0.5f ? col::ink : green);
            g.drawLine (e.x, e.y, e.x + 9.0f * s, e.y - 9.0f, 2.4f);
        }

        // the EXCLA 76 mark (the brand face) and what the meter shows
        const float cx = arcCentre().x;
        const auto fMark = Fonts::display (34.0f), fNum76 = Fonts::display (27.0f);
        draw::textAt (g, "EXCLA", cx - draw::textWidth (fMark, "EXCLA") * 0.5f, 380.0f - kOriginY, fMark, col::ink);
        draw::textAt (g, "76", cx - draw::textWidth (fNum76, "76") * 0.5f, 412.0f - kOriginY, fNum76, col::ink);
        const juce::String caption = mode == Mode::GR ? "GAIN REDUCTION" : mode == Mode::Input ? "INPUT LEVEL" : "OUTPUT LEVEL";
        draw::text (g, caption, { cx - 140.0f, 425.0f - kOriginY, 280.0f, 20.0f }, Fonts::inter (13.5f, 700, 0.3f), juce::Colour (0xff6b6457));
    }

    Mode mode = Mode::GR;
    juce::Image face;
    float faceScale = 0.0f;
    float pos = 0.686f, vel = 0.0f, shown = -1.0f;
};

//==============================================================================
class SevenSixGuide final : public juce::Component
{
public:
    SevenSixGuide() { setInterceptsMouseClicks (true, false); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.45f));
        const auto card = getLocalBounds().toFloat().withSizeKeepingCentre (1240, 660);
        draw::panel (g, card, 26.0f);
        auto r = card.reduced (56, 38);
        draw::textAt (g, "EXCLA 76", r.getX(), r.getY() + 44.0f, Fonts::display (44.0f), col::ink);
        r.removeFromTop (60);
        g.setFont (Fonts::inter (18.0f, 600, 0.2f)); g.setColour (col::inkMuted);
        g.drawText (juce::String (juce::CharPointer_UTF8 ("FET COMPRESSOR  \xc2\xb7  EXCLA AUDIO  \xc2\xb7  v" JucePlugin_VersionString)),
                    r.removeFromTop (30), juce::Justification::centredLeft, false);
        r.removeFromTop (16);
        const char* lines[] = {
            "INPUT  How hard you drive it: turn it up for more compression (the threshold is fixed).",
            "OUTPUT  Level after the compression. Input -30 with Output -18 is unity gain.",
            "ATTACK / RELEASE  1 is slowest, 7 is fastest: attack about 1 ms to 40 us, release 1 s to 50 ms.",
            "RATIO  4, 8, 12 or 20 to 1; higher ratios also sit higher. ALL is the all-buttons-in sound: aggressive and gritty.",
            "AUTO MAKEUP  Output follows Input so the level stays about the same. Moving Output never moves Input.",
            "REVISION  Bluey: the early blue-stripe unit, more colour and noise. Blacky: the later low-noise black-face unit.",
            "ANALOG  Power-supply hum and noise at 50 or 60 Hz mains, or off.",
            "MIX / TRIM  Blend in the dry signal for parallel compression; Trim sets the final level.",
            "METER  The VU shows gain reduction, input or output (0 VU = -18 dBFS). The lamp lights red if the output clips.",
        };
        for (auto* l : lines)
        {
            const juce::String s { juce::CharPointer_UTF8 (l) };
            const auto head = s.upToFirstOccurrenceOf ("  ", false, false), body = s.fromFirstOccurrenceOf ("  ", false, false);
            auto row = r.removeFromTop (52);
            g.setColour (col::ink); g.setFont (Fonts::inter (18.0f, 800));
            g.drawText (head, row.removeFromLeft (240), juce::Justification::topLeft, false);
            g.setFont (Fonts::inter (19.0f, 500)); g.setColour (col::inkSoft);
            g.drawFittedText (body, row.toNearestInt(), juce::Justification::topLeft, 2);
        }
        g.setFont (Fonts::inter (16.0f, 600)); g.setColour (col::inkMuted);
        g.drawText ("Click anywhere to close", r, juce::Justification::bottomRight, false);
    }
    void mouseUp (const juce::MouseEvent&) override { setVisible (false); }
};
} // namespace ui
