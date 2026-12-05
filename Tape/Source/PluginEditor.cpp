#include "PluginEditor.h"

using namespace ui;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    constexpr float kSquash = 0.6f;   // how flat the reels look (the deck is seen from above and in front)
    const juce::Colour tapeBrown { 0xff3b2518 }, tapeHi { 0xff6e4c37 };

    kit::KnobLook knobLook()
    {
        kit::KnobLook l;
        l.brushed = false;
        l.discScale = 0.66f;
        l.ringScale = 0.88f;
        l.pointerFrom = 0.42f;
        l.pointerTo = 0.88f;
        l.pointerWidth = 4.0f;
        l.arcWidth = 6.0f;
        l.track = juce::Colour (0xffdfe2e5);
        return l;
    }

    juce::Font label (float px = 22.0f, int w = 800) { return Fonts::inter (px, w); }

    // a brushed-metal cylinder standing on the deck: the body, an optional band of tape, the top face
    void cylinder (juce::Graphics& g, float cx, float top, float rx, float ry, float h, float tape0 = -1.0f, float tape1 = -1.0f, bool cap = true)
    {
        juce::Path body;
        body.startNewSubPath (cx - rx, top);
        body.lineTo (cx - rx, top + h);
        body.addCentredArc (cx, top + h, rx, ry, 0.0f, 1.5f * kPi, 0.5f * kPi);
        body.lineTo (cx + rx, top);
        body.closeSubPath();
        juce::DropShadow (juce::Colours::black.withAlpha (0.28f), juce::roundToInt (rx * 0.5f + 8.0f), { juce::roundToInt (rx * 0.12f + 3.0f), juce::roundToInt (ry * 0.35f + 4.0f) }).drawForPath (g, body);
        juce::ColourGradient side (juce::Colour (0xff7c838a), cx - rx, 0, juce::Colour (0xff5f666d), cx + rx, 0, false);
        side.addColour (0.18, juce::Colour (0xffe9ecef));
        side.addColour (0.32, juce::Colour (0xfffbfcfc));
        side.addColour (0.62, juce::Colour (0xffbfc5ca));
        g.setGradientFill (side); g.fillPath (body);
        if (tape1 > tape0 && tape0 >= 0.0f)
        {
            const float y0 = top + h * tape0, y1 = top + h * tape1;
            juce::Path band;
            band.startNewSubPath (cx - rx - 0.5f, y0);
            band.addCentredArc (cx, y0, rx + 0.5f, ry, 0.0f, 1.5f * kPi, 0.5f * kPi);
            band.lineTo (cx + rx + 0.5f, y1);
            band.addCentredArc (cx, y1, rx + 0.5f, ry, 0.0f, 0.5f * kPi, 1.5f * kPi);
            band.closeSubPath();
            juce::ColourGradient tg (juce::Colour (0xff24160e), cx - rx, 0, juce::Colour (0xff1c110b), cx + rx, 0, false);
            tg.addColour (0.3, juce::Colour (0xff5d3f2c));
            tg.addColour (0.6, juce::Colour (0xff3a2619));
            g.setGradientFill (tg); g.fillPath (band);
            g.setColour (tapeHi.withAlpha (0.6f));
            juce::Path edge; edge.addCentredArc (cx, y0, rx, ry, 0.0f, 1.5f * kPi, 0.5f * kPi, true);
            g.strokePath (edge, juce::PathStrokeType (1.2f));
        }
        g.setColour (juce::Colours::black.withAlpha (0.25f)); g.strokePath (body, juce::PathStrokeType (0.8f));
        if (! cap) return;
        const auto face = juce::Rectangle<float> (cx - rx, top - ry, 2 * rx, 2 * ry);
        juce::ColourGradient fg (juce::Colours::white, cx - rx * 0.3f, top - ry * 0.5f, juce::Colour (0xffb3b9bf), cx + rx, top + ry, true);
        fg.addColour (0.55, juce::Colour (0xffe1e4e7));
        g.setGradientFill (fg); g.fillEllipse (face);
        g.setColour (juce::Colours::black.withAlpha (0.06f));
        for (int k = 1; k < 6; ++k) g.drawEllipse (face.reduced (rx * 0.16f * (float) k, ry * 0.16f * (float) k), 0.8f);
        g.setColour (juce::Colour (0xff8e959c)); g.drawEllipse (face, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.drawEllipse (face.reduced (1.5f), 0.8f);
        // centre screw
        const float sr = juce::jmax (4.0f, rx * 0.11f);
        g.setColour (juce::Colour (0xff4b5157)); g.fillEllipse (cx - sr, top - sr * 0.65f, 2 * sr, 1.3f * sr);
        g.setColour (juce::Colour (0xffd9dde1)); g.fillEllipse (cx - sr * 0.55f, top - sr * 0.4f, 1.1f * sr, 0.75f * sr);
    }

    void screw (juce::Graphics& g, float x, float y, float r = 5.0f)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f3f4), x - r, y - r, juce::Colour (0xff7b8188), x + r, y + r, false));
        g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
        g.setColour (juce::Colour (0xff50565c)); g.drawEllipse (x - r, y - r, 2 * r, 2 * r, 0.8f);
        g.drawLine (x - r * 0.6f, y - r * 0.6f, x + r * 0.6f, y + r * 0.6f, 1.2f);
    }

    void tapeStrip (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, float w = 15.0f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.18f)); g.drawLine ({ a.translated (3, 6), b.translated (3, 6) }, w);
        g.setColour (tapeBrown); g.drawLine ({ a, b }, w);
        const auto n = (b - a); const float len = juce::jmax (1.0f, n.getDistanceFromOrigin());
        const juce::Point<float> off (n.y / len * (w * 0.32f), -n.x / len * (w * 0.32f));
        g.setColour (tapeHi.withAlpha (0.7f)); g.drawLine ({ a + off, b + off }, 2.0f);
    }

    void bracket (juce::Graphics& g, float x0, float x1, float y, float gap0, float gap1)
    {
        juce::Path p;
        p.startNewSubPath (x0, y + 10.0f); p.quadraticTo (x0, y, x0 + 10.0f, y); p.lineTo (gap0, y);
        p.startNewSubPath (gap1, y); p.lineTo (x1 - 10.0f, y); p.quadraticTo (x1, y, x1, y + 10.0f);
        g.setColour (juce::Colour (0xffb6bcc2)); g.strokePath (p, juce::PathStrokeType (1.4f));
    }

    juce::Path textPath (const juce::String& t, const juce::Font& f, float cx, float baseline)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, t, 0.0f, 0.0f);
        juce::Path p; ga.createPath (p);
        const auto b = p.getBounds();
        p.applyTransform (juce::AffineTransform::translation (cx - b.getCentreX(), baseline));
        return p;
    }
}

//==============================================================================
ExclaTapeEditor::Transport::Transport()
{
    setInterceptsMouseClicks (false, false);
    setOpaque (false);
    // reel logo in reel-plane units (reel radius 1): on the spoke that faces the front at rest
    auto big = textPath ("EXCLA", Fonts::display (100.0f), 0.0f, 0.0f);
    auto small = textPath ("AUDIO", Fonts::brandSmall (34.0f, 0.62f), 0.0f, 42.0f);
    logo.addPath (big); logo.addPath (small);
    const float k = 0.0015f;
    logo.applyTransform (juce::AffineTransform::scale (k).translated (0.0f, 0.6f));
}

void ExclaTapeEditor::Transport::advance (float dt, bool running, bool fast, bool lit)
{
    const float target = running ? (fast ? 1.5f : 0.75f) : 0.0f;
    speed += (target - speed) * juce::jmin (1.0f, dt * 2.5f);
    if (! running && std::abs (speed) < 0.002f) speed = 0.0f;
    const bool turning = std::abs (speed) > 1.0e-6f;
    const float glowT = lit ? 1.0f : 0.15f;
    const bool glowMoved = std::abs (glowT - glow) > 0.01f;
    glow += (glowT - glow) * juce::jmin (1.0f, dt * 6.0f);
    if (turning) angle = std::fmod (angle + speed * dt, 2.0f * kPi);
    if (turning || glowMoved) repaint();
}

void ExclaTapeEditor::Transport::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::translation ((float) -getX(), (float) -getY()));   // draw in design coordinates
    const float scale = juce::jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto area = getBounds().toFloat();
    if (! back.isValid() || std::abs (scale - layerScale) > 0.01f)
    {
        layerScale = scale;
        const int w = juce::roundToInt (area.getWidth() * scale), h = juce::roundToInt (area.getHeight() * scale);
        back = juce::Image (juce::Image::ARGB, w, h, true);
        front = juce::Image (juce::Image::ARGB, w, h, true);
        for (int k = 0; k < 2; ++k)
        {
            juce::Graphics lg (k == 0 ? back : front);
            lg.addTransform (juce::AffineTransform::translation (-area.getX(), -area.getY()).scaled (scale));
            if (k == 0) paintBack (lg); else paintFront (lg);
        }
    }
    const auto toArea = juce::AffineTransform::scale (1.0f / layerScale).translated (area.getX(), area.getY());
    g.drawImageTransformed (back, toArea);
    juce::Path clip; clip.addRoundedRectangle (juce::Rectangle<float> (15.0f, 88.0f, 1506.0f, 452.0f).reduced (3.0f), 38.0f);
    g.saveState();
    g.reduceClipRegion (clip);
    paintReel (g, { 378.0f, 128.0f }, 310.0f, angle);
    paintReel (g, { 1166.0f, 120.0f }, 308.0f, angle + 0.9f);
    g.restoreState();
    g.drawImageTransformed (front, toArea);
    // the head's indicator
    const auto bar = juce::Rectangle<float> (726.0f, 417.0f, 94.0f, 10.0f);
    for (int k = 3; k >= 1; --k)
    {
        g.setColour (col::glow.withAlpha (0.13f * glow));
        g.fillRoundedRectangle (bar.expanded (4.0f * (float) k, 3.0f * (float) k), 8.0f);
    }
    g.setGradientFill (juce::ColourGradient (col::limeHi.interpolatedWith (juce::Colour (0xff9aa08c), 1.0f - glow), bar.getX(), bar.getY(),
                                             col::lime.interpolatedWith (juce::Colour (0xff7d8270), 1.0f - glow), bar.getX(), bar.getBottom(), false));
    g.fillRoundedRectangle (bar, 5.0f);
}


void ExclaTapeEditor::Transport::paintReel (juce::Graphics& g, juce::Point<float> c, float R, float a)
{
    const auto toScreen = juce::AffineTransform::rotation (a).scaled (R, R * kSquash).translated (c);
    // the flange with its three windows
    juce::Path flange;
    flange.addEllipse (-1.0f, -1.0f, 2.0f, 2.0f);
    for (int k = 0; k < 3; ++k)
    {
        const float mid = (float) k * 2.0f * kPi / 3.0f;
        juce::Path w; w.addPieSegment (-0.86f, -0.86f, 1.72f, 1.72f, mid - 0.58f, mid + 0.58f, 0.40f);
        flange.addPath (w.createPathWithRoundedCorners (0.07f));
    }
    flange.setUsingNonZeroWinding (false);
    flange.applyTransform (toScreen);
    juce::DropShadow (juce::Colours::black.withAlpha (0.22f), 16, { 0, 8 }).drawForPath (g, flange);
    juce::ColourGradient metal (juce::Colour (0xfffafbfb), c.x - R * 0.6f, c.y - R * 0.7f, juce::Colour (0xff9aa1a8), c.x + R * 0.9f, c.y + R * 0.6f, false);
    metal.addColour (0.35, juce::Colour (0xffe7eaec));
    metal.addColour (0.6, juce::Colour (0xffcdd2d6));
    g.setGradientFill (metal); g.fillPath (flange);
    g.setColour (juce::Colour (0xff8a9198)); g.strokePath (flange, juce::PathStrokeType (1.2f));
    // spun-metal rings and a soft sheen
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawEllipse (c.x - R * 0.97f, c.y - R * 0.97f * kSquash, R * 1.94f, R * 1.94f * kSquash, 1.4f);
    g.setColour (juce::Colours::black.withAlpha (0.06f));
    g.drawEllipse (c.x - R * 0.3f, c.y - R * 0.3f * kSquash, R * 0.6f, R * 0.6f * kSquash, 1.0f);
    // the logo turns with the reel
    auto l = logo; l.applyTransform (toScreen);
    g.setColour (col::ink.withAlpha (0.85f)); g.fillPath (l);
    // hub
    cylinder (g, c.x, c.y - 38.0f, 46.0f, 26.0f, 38.0f);
    g.setColour (juce::Colour (0xff6f767d));
    g.drawEllipse (c.x - 20.0f, c.y - 38.0f - 11.0f, 40.0f, 22.0f, 2.0f);
}

void ExclaTapeEditor::Transport::paintBack (juce::Graphics& g)
{
    const auto card = juce::Rectangle<float> (15.0f, 88.0f, 1506.0f, 452.0f);
    juce::Path cp; cp.addRoundedRectangle (card, 40.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.16f), 18, { 0, 6 }).drawForPath (g, cp);
    juce::ColourGradient deck (juce::Colour (0xfff3f4f6), card.getX(), card.getY(), juce::Colour (0xffd5d9dd), card.getX(), card.getBottom(), false);
    deck.addColour (0.55, juce::Colour (0xffe6e9ec));
    g.setGradientFill (deck); g.fillPath (cp);
    // brushed sheen
    g.saveState();
    g.reduceClipRegion (cp);
    for (int i = 0; i < 90; ++i)
    {
        const float y = card.getY() + (float) i * 5.1f;
        g.setColour ((i % 3 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (i % 3 == 0 ? 0.10f : 0.012f));
        g.fillRect (card.getX(), y, card.getWidth(), 1.0f);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.35f), 400.0f, 88.0f, juce::Colours::white.withAlpha (0.0f), 900.0f, 540.0f, false));
    g.fillRect (card);
    // the reels' lower flanges and tape packs
    const juce::Point<float> reels[] = { { 378.0f, 128.0f }, { 1166.0f, 120.0f } };
    const float radii[] = { 310.0f, 308.0f };
    for (int k = 0; k < 2; ++k)
    {
        const auto c = reels[k]; const float R = radii[k];
        const auto lower = juce::Rectangle<float> (c.x - R, c.y + 36.0f - R * kSquash, 2 * R, 2 * R * kSquash);
        juce::Path lp; lp.addEllipse (lower);
        juce::DropShadow (juce::Colours::black.withAlpha (0.3f), 22, { 0, 12 }).drawForPath (g, lp);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8dce0), c.x - R, lower.getY(), juce::Colour (0xff868d94), c.x + R, lower.getBottom(), false));
        g.fillPath (lp);
        g.setColour (juce::Colour (0xff7a8188)); g.strokePath (lp, juce::PathStrokeType (1.2f));
        const float pr = R * 0.84f;
        const auto pack = juce::Rectangle<float> (c.x - pr, c.y + 18.0f - pr * kSquash, 2 * pr, 2 * pr * kSquash);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a4632), c.x - pr * 0.3f, pack.getY(), juce::Colour (0xff24150d), c.x + pr * 0.4f, pack.getBottom(), false));
        g.fillEllipse (pack);
        for (int r = 1; r < 14; ++r)
        {
            const float f = 1.0f - (float) r * 0.05f;
            g.setColour ((r % 2 == 0 ? juce::Colour (0xff7a5540) : juce::Colour (0xff1f120b)).withAlpha (0.35f));
            g.drawEllipse (pack.withSizeKeepingCentre (pack.getWidth() * f, pack.getHeight() * f), 0.8f);
        }
    }
    g.restoreState();
    // the lime tab under the header
    const auto tab = juce::Rectangle<float> (660.0f, 86.0f, 226.0f, 12.0f);
    for (int k = 3; k >= 1; --k) { g.setColour (col::glow.withAlpha (0.12f)); g.fillRoundedRectangle (tab.expanded (3.0f * (float) k, 2.0f * (float) k), 8.0f); }
    g.setGradientFill (juce::ColourGradient (col::limeHi, 0, tab.getY(), col::lime, 0, tab.getBottom(), false));
    g.fillRoundedRectangle (tab, 6.0f);
    g.setColour (juce::Colour (0xffc9ced4)); g.drawRoundedRectangle (card, 40.0f, 1.2f);
}

void ExclaTapeEditor::Transport::paintFront (juce::Graphics& g)
{
    juce::Path cp; cp.addRoundedRectangle (juce::Rectangle<float> (15.0f, 88.0f, 1506.0f, 452.0f).reduced (3.0f), 38.0f);
    g.reduceClipRegion (cp);
    // the tape path
    tapeStrip (g, { 214.0f, 296.0f }, { 66.0f, 430.0f }, 17.0f);
    tapeStrip (g, { 212.0f, 470.0f }, { 290.0f, 452.0f });
    tapeStrip (g, { 312.0f, 452.0f }, { 352.0f, 478.0f });
    tapeStrip (g, { 386.0f, 476.0f }, { 446.0f, 462.0f });
    tapeStrip (g, { 556.0f, 462.0f }, { 980.0f, 462.0f });
    tapeStrip (g, { 1030.0f, 462.0f }, { 1072.0f, 448.0f });
    tapeStrip (g, { 1158.0f, 446.0f }, { 1338.0f, 456.0f });
    tapeStrip (g, { 1482.0f, 418.0f }, { 1384.0f, 288.0f }, 17.0f);

    // left: the big tension roller, the guide post and arm, a roller
    cylinder (g, 140.0f, 386.0f, 82.0f, 50.0f, 108.0f, 0.36f, 0.94f);
    {
        const auto plate = juce::Rectangle<float> (262.0f, 428.0f, 180.0f, 86.0f);
        juce::Path pp; pp.addEllipse (plate);
        juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 12, { 0, 5 }).drawForPath (g, pp);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, plate.getX(), plate.getY(), juce::Colour (0xffa9b0b6), plate.getRight(), plate.getBottom(), false));
        g.fillPath (pp);
        g.setColour (juce::Colour (0xff8a9198)); g.strokePath (pp, juce::PathStrokeType (1.0f));
    }
    cylinder (g, 300.0f, 360.0f, 21.0f, 11.0f, 120.0f);
    cylinder (g, 366.0f, 426.0f, 23.0f, 13.0f, 60.0f, 0.2f, 0.85f);
    cylinder (g, 500.0f, 380.0f, 58.0f, 36.0f, 108.0f, 0.46f, 0.92f);

    // the head block
    {
        const auto base = juce::Rectangle<float> (684.0f, 440.0f, 214.0f, 56.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3d4146), 0, base.getY(), juce::Colour (0xff15171a), 0, base.getBottom(), false));
        g.fillRoundedRectangle (base, 8.0f);
        for (int i = 0; i < 6; ++i) { g.setColour (juce::Colour (0xff595e64)); g.fillRoundedRectangle (base.getX() + 18.0f + 32.0f * (float) i, base.getY() + 30.0f, 20.0f, 12.0f, 3.0f); }
        const auto frontFace = juce::Rectangle<float> (566.0f, 356.0f, 408.0f, 108.0f);
        const auto top = juce::Rectangle<float> (574.0f, 246.0f, 392.0f, 160.0f);
        juce::Path body; body.addRoundedRectangle (top.getUnion (frontFace), 34.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.35f), 24, { 4, 12 }).drawForPath (g, body);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc9ced3), 0, frontFace.getY(), juce::Colour (0xff7b8289), 0, frontFace.getBottom(), false));
        g.fillPath (body);
        juce::Path tp; tp.addRoundedRectangle (top, 32.0f);
        juce::ColourGradient tg (juce::Colours::white, top.getX(), top.getY(), juce::Colour (0xffc4c9ce), top.getRight(), top.getBottom(), false);
        tg.addColour (0.45, juce::Colour (0xffeceef0));
        g.setGradientFill (tg); g.fillPath (tp);
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.strokePath (tp, juce::PathStrokeType (1.5f));
        g.setColour (juce::Colour (0xff80878e)); g.strokePath (body, juce::PathStrokeType (1.0f));
        // logo, screws, vents
        const auto fBig = Fonts::display (34.0f);
        const float w = draw::textWidth (fBig, "EXCLA");
        draw::textAt (g, "EXCLA", 772.0f - w * 0.5f, 296.0f, fBig, col::ink);
        const auto fSub = Fonts::brandSmall (14.0f, 0.7f);
        const float ws = draw::textWidth (fSub, "TAPE") - 0.7f * 14.0f;
        draw::textAt (g, "TAPE", 772.0f - ws * 0.5f, 318.0f, fSub, col::ink);
        screw (g, 604.0f, 336.0f); screw (g, 936.0f, 336.0f);
        g.setColour (juce::Colour (0xff6f767d));
        for (int i = 0; i < 7; ++i)
        {
            const float x = 676.0f + 28.0f * (float) i;
            g.drawLine (x + 20.0f, 352.0f, x, 384.0f, 1.6f);
        }
        g.drawLine (676.0f, 384.0f, 872.0f, 384.0f, 1.6f);
        g.drawLine (696.0f, 352.0f, 892.0f, 352.0f, 1.6f);
        // the indicator's housing
        g.setColour (juce::Colour (0xff5d636a)); g.fillRoundedRectangle (720.0f, 412.0f, 106.0f, 20.0f, 8.0f);
    }

    // right: capstan, roller, the big arm roller with its guard
    cylinder (g, 1003.0f, 396.0f, 30.0f, 17.0f, 98.0f);
    g.setColour (juce::Colour (0xff7a8188).withAlpha (0.8f));
    for (int i = 0; i < 9; ++i)
    {
        juce::Path ridge; const float y = 440.0f + 6.0f * (float) i;
        ridge.addCentredArc (1003.0f, y, 30.0f, 17.0f, 0.0f, 1.5f * kPi, 0.5f * kPi, true);
        g.strokePath (ridge, juce::PathStrokeType (1.2f));
    }
    cylinder (g, 1115.0f, 372.0f, 45.0f, 27.0f, 96.0f, 0.36f, 0.9f);
    cylinder (g, 1410.0f, 400.0f, 76.0f, 46.0f, 100.0f, 0.45f, 0.95f);
    {
        juce::Path guard;
        guard.addCentredArc (1410.0f, 392.0f, 92.0f, 58.0f, 0.0f, -0.6f * kPi, 0.55f * kPi, true);
        g.setColour (juce::Colour (0xff8a9198)); g.strokePath (guard, juce::PathStrokeType (16.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xffe9ecee)); g.strokePath (guard, juce::PathStrokeType (12.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        screw (g, 1340.0f, 438.0f, 6.0f); screw (g, 1394.0f, 322.0f, 7.0f);
    }
}

//==============================================================================
ExclaTapeEditor::LevelBar::LevelBar (juce::RangedAudioParameter& p, const juce::String& name)
    : att (p, [this] (float v) { value = v; repaint(); }), param (p), label (name)
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void ExclaTapeEditor::LevelBar::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101113)); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (juce::Colours::white.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    const int n = 7;
    const float gap = 2.0f, segH = (r.getHeight() - 6.0f - gap * (float) (n - 1)) / (float) n;
    for (int k = 0; k < n; ++k)
    {
        const auto seg = juce::Rectangle<float> (r.getX() + 3.0f, r.getBottom() - 3.0f - (float) (k + 1) * segH - (float) k * gap, r.getWidth() - 6.0f, segH);
        const bool lit = value >= -18.0f + 36.0f * (float) k / (float) n - 0.01f;
        if (lit) g.setGradientFill (juce::ColourGradient (col::limeHi, 0, seg.getY(), col::lime, 0, seg.getBottom(), false));
        else g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4d52), 0, seg.getY(), juce::Colour (0xff2c2e32), 0, seg.getBottom(), false));
        g.fillRoundedRectangle (seg, 2.0f);
    }
}

void ExclaTapeEditor::LevelBar::setDb (float db, int phase)
{
    db = juce::jlimit (-18.0f, 18.0f, std::round (db * 10.0f) / 10.0f);
    if (phase == 3) att.setValueAsCompleteGesture (db); else att.setValueAsPartOfGesture (db);
    if (onChange) onChange (db - startDb, phase);
    if (onShow) onShow (label + "  " + param.getCurrentValueAsText());
}
void ExclaTapeEditor::LevelBar::mouseDown (const juce::MouseEvent&)
{
    startDb = value; att.beginGesture();
    if (onChange) onChange (0.0f, 0);
    if (onShow) onShow (label + "  " + param.getCurrentValueAsText());
}
void ExclaTapeEditor::LevelBar::mouseDrag (const juce::MouseEvent& e)
{
    const float span = e.mods.isShiftDown() ? 900.0f : 180.0f;
    setDb (startDb - (float) e.getDistanceFromDragStartY() / span * 36.0f, 1);
}
void ExclaTapeEditor::LevelBar::mouseUp (const juce::MouseEvent&)
{
    att.endGesture();
    if (onChange) onChange (value - startDb, 2);
    if (onShow) onShow ({});
}
void ExclaTapeEditor::LevelBar::mouseDoubleClick (const juce::MouseEvent&) { startDb = value; setDb (0.0f, 3); if (onShow) onShow ({}); }
void ExclaTapeEditor::LevelBar::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    startDb = value;
    setDb (value + (w.deltaY > 0 ? 0.5f : -0.5f), 3);
}

void ExclaTapeEditor::Plaque::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    juce::Path p; p.addRoundedRectangle (r, 10.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.2f), 8, { 0, 3 }).drawForPath (g, p);
    juce::ColourGradient pg (juce::Colours::white, r.getX(), r.getY(), juce::Colour (0xffcfd4d8), r.getRight(), r.getBottom(), false);
    pg.addColour (0.5, juce::Colour (0xffeef0f2));
    g.setGradientFill (pg); g.fillPath (p);
    g.setColour (juce::Colour (0xffa3a9af)); g.strokePath (p, juce::PathStrokeType (1.2f));
    g.setColour (juce::Colours::white); g.drawRoundedRectangle (r.reduced (3.0f), 8.0f, 1.0f);
    for (auto pt : { juce::Point<float> (r.getX() + 13.0f, r.getY() + 13.0f), juce::Point<float> (r.getRight() - 13.0f, r.getY() + 13.0f),
                     juce::Point<float> (r.getX() + 13.0f, r.getBottom() - 13.0f), juce::Point<float> (r.getRight() - 13.0f, r.getBottom() - 13.0f) })
        screw (g, pt.x, pt.y, 4.5f);
    const float cx = r.getCentreX();
    kit::centred (g, "EXCLA AUDIO", cx, r.getY() + 33.0f, Fonts::inter (15.0f, 700), col::ink);
    kit::centred (g, "TAPE MACHINE", cx, r.getY() + 50.0f, Fonts::inter (15.0f, 700), col::ink);
    const auto line3 = shown.isNotEmpty() ? shown : juce::String (juce::CharPointer_UTF8 ("J37 N\xc2\xb0" "1"));
    kit::centred (g, line3, cx, r.getY() + 84.0f, Fonts::inter (shown.isNotEmpty() ? 18.0f : 23.0f, 800), col::ink);
}

//==============================================================================
ExclaTapeEditor::TimeDisplay::TimeDisplay (juce::RangedAudioParameter& time, juce::RangedAudioParameter& div, juce::RangedAudioParameter& sync)
    : timeParam (time), divParam (div), syncParam (sync),
      tAtt (time, [this] (float) { repaint(); }), dAtt (div, [this] (float) { repaint(); }), sAtt (sync, [this] (float) { repaint(); })
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void ExclaTapeEditor::TimeDisplay::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xffb8bdc2)); g.fillRoundedRectangle (r, 4.0f);
    const auto inner = r.reduced (2.0f);
    juce::String cells;
    if (synced())
    {
        const int d = juce::jlimit (0, tapediv::count - 1, juce::roundToInt (divParam.convertFrom0to1 (divParam.getValue())));
        cells = juce::String (tapediv::list[d].code).paddedRight (' ', 4);
    }
    else cells = juce::String (juce::jlimit (1, 2000, juce::roundToInt (timeParam.convertFrom0to1 (timeParam.getValue())))).paddedLeft ('0', 4);
    const float cw = inner.getWidth() / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        const auto cell = juce::Rectangle<float> (inner.getX() + cw * (float) i, inner.getY(), cw, inner.getHeight()).reduced (0.75f, 0.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3c40), 0, cell.getY(), juce::Colour (0xff101113), 0, cell.getCentreY(), false));
        g.fillRect (cell);
        if (editor == nullptr) draw::text (g, cells.substring (i, i + 1), cell, Fonts::inter (21.0f, 600), juce::Colour (0xffeceeef));
    }
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRect (inner.withHeight (inner.getHeight() * 0.45f));
}

void ExclaTapeEditor::TimeDisplay::mouseDown (const juce::MouseEvent&)
{
    startNorm = timeParam.getValue();
    startDiv = juce::roundToInt (divParam.convertFrom0to1 (divParam.getValue()));
    if (synced()) dAtt.beginGesture(); else tAtt.beginGesture();
}
void ExclaTapeEditor::TimeDisplay::mouseDrag (const juce::MouseEvent& e)
{
    const float dy = (float) -e.getDistanceFromDragStartY();
    if (synced()) dAtt.setValueAsPartOfGesture ((float) juce::jlimit (0, tapediv::count - 1, startDiv + (int) (dy / 14.0f)));
    else
    {
        const float span = e.mods.isShiftDown() ? 1200.0f : 240.0f;
        tAtt.setValueAsPartOfGesture (timeParam.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, startNorm + dy / span)));
    }
}
void ExclaTapeEditor::TimeDisplay::mouseUp (const juce::MouseEvent&) { if (synced()) dAtt.endGesture(); else tAtt.endGesture(); }
void ExclaTapeEditor::TimeDisplay::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const int step = w.deltaY > 0 ? 1 : -1;
    if (synced())
        dAtt.setValueAsCompleteGesture ((float) juce::jlimit (0, tapediv::count - 1, juce::roundToInt (divParam.convertFrom0to1 (divParam.getValue())) + step));
    else
        tAtt.setValueAsCompleteGesture (juce::jlimit (1.0f, 2000.0f, timeParam.convertFrom0to1 (timeParam.getValue()) + (float) step));
}
void ExclaTapeEditor::TimeDisplay::mouseDoubleClick (const juce::MouseEvent&)
{
    if (synced()) return;
    editor = std::make_unique<juce::TextEditor>();
    editor->setJustification (juce::Justification::centred);
    editor->setFont (Fonts::inter (18.0f, 700));
    editor->setText (juce::String (juce::roundToInt (timeParam.convertFrom0to1 (timeParam.getValue()))), false);
    editor->selectAll();
    // (the SafePointer is made here, outside any lambda: MSVC mis-reads 'this' in a nested init-capture)
    auto close = [safe = juce::Component::SafePointer<TimeDisplay> (this)] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->editor.reset(); safe->repaint(); } }); };
    editor->onReturnKey = [this, close]
    {
        const float ms = editor->getText().retainCharacters ("0123456789.").getFloatValue();
        if (ms > 0.0f) tAtt.setValueAsCompleteGesture (juce::jlimit (1.0f, 2000.0f, ms));
        close();
    };
    editor->onEscapeKey = close;
    editor->onFocusLost = close;
    addAndMakeVisible (*editor);
    editor->setBounds (getLocalBounds());
    editor->grabKeyboardFocus();
}

//==============================================================================
ExclaTapeEditor::TrackKeys::TrackKeys (juce::RangedAudioParameter& p)
    : att (p, [this] (float v) { current = juce::roundToInt (v); repaint(); })
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<float> ExclaTapeEditor::TrackKeys::key (int k) const { return { 5.0f + 53.0f * (float) k, 5.0f, 50.0f, 82.0f }; }

void ExclaTapeEditor::TrackKeys::paint (juce::Graphics& g)
{
    for (int k = 0; k < 2; ++k)
    {
        const bool lit = current == 2 || current == k;
        const auto r = key (k);
        juce::Path p; p.addRoundedRectangle (r, 9.0f);
        if (lit) juce::DropShadow (col::lime.withAlpha (0.55f), 12, { 0, 3 }).drawForPath (g, p);
        draw::chrome (g, r, 9.0f, lit, false);
        kit::centred (g, k == 0 ? "2" : "3", r.getCentreX(), 124.0f, Fonts::inter (21.0f, 800), lit ? col::limeEdge : col::ink);
    }
}

void ExclaTapeEditor::TrackKeys::mouseUp (const juce::MouseEvent& e)
{
    for (int k = 0; k < 2; ++k)
        if (key (k).expanded (2.0f, 30.0f).contains (e.position))
        {
            const bool has2 = current == 0 || current == 2, has3 = current == 1 || current == 2;
            bool n2 = has2, n3 = has3;
            if (k == 0) n2 = ! has2; else n3 = ! has3;
            if (! n2 && ! n3) return;   // one track at least
            att.setValueAsCompleteGesture ((float) (n2 && n3 ? 2 : (n2 ? 0 : 1)));
            return;
        }
}

void ExclaTapeEditor::VuSwitch::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    juce::Path p; p.addRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7d8389), 0, r.getY(), juce::Colour (0xffb4b9be), 0, r.getBottom(), false));
    g.fillPath (p);
    g.setColour (juce::Colour (0xff6a7076)); g.strokePath (p, juce::PathStrokeType (1.0f));
    const auto k = juce::Rectangle<float> (out ? r.getRight() - 46.0f : r.getX() + 1.0f, r.getY() + 1.0f, 45.0f, r.getHeight() - 2.0f);
    juce::Path kp; kp.addRoundedRectangle (k, k.getHeight() * 0.5f);
    juce::DropShadow (col::lime.withAlpha (0.5f), 8, { 0, 1 }).drawForPath (g, kp);
    g.setGradientFill (juce::ColourGradient (col::limeHi, 0, k.getY(), col::lime, 0, k.getBottom(), false));
    g.fillPath (kp);
    g.setColour (col::limeEdge); g.strokePath (kp, juce::PathStrokeType (1.0f));
    g.setColour (col::limeEdge.darker (0.2f)); g.drawLine (k.getCentreX(), k.getY() + 6.0f, k.getCentreX(), k.getBottom() - 6.0f, 1.2f);
}

//==============================================================================
ExclaTapeEditor::ExclaTapeEditor (ExclaTapeProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      f888 (P (TpIDs::formula), 0, "888", 22.0f, 11.0f), f811 (P (TpIDs::formula), 1, "811", 22.0f, 11.0f), f815 (P (TpIDs::formula), 2, "815", 22.0f, 11.0f),
      s75 (P (TpIDs::speed), 0, "7.5", 22.0f, 11.0f), s15 (P (TpIDs::speed), 1, "15", 22.0f, 11.0f),
      bNom (P (TpIDs::bias), 0, "NOM", 21.0f, 11.0f), b3 (P (TpIDs::bias), 1, "+3", 22.0f, 11.0f), b5 (P (TpIDs::bias), 2, "+5", 22.0f, 11.0f),
      slap (P (TpIDs::dType), 0, "SLAP", 19.0f, 10.0f), fdbk (P (TpIDs::dType), 1, "FDBK", 19.0f, 10.0f),
      insert (P (TpIDs::dMode), 0, "INSRT", 19.0f, 10.0f), send (P (TpIDs::dMode), 1, "SEND/\nRETURN", 15.0f, 10.0f),
      inBar (P (TpIDs::input), "IN"), outBar (P (TpIDs::output), "OUT"),
      link (P (TpIDs::link), "", 14.0f, 11.0f), sync (P (TpIDs::dSync), "SYNC", 18.0f, 13.0f),
      timeDisplay (P (TpIDs::dTime), P (TpIDs::dDiv), P (TpIDs::dSync)),
      trackKeys (P (TpIDs::tracks)),
      levelKnob (knobLook()), wowRate (knobLook()), wowDepth (knobLook()), flutRate (knobLook()), flutDepth (knobLook()),
      noiseKnob (knobLook()), satKnob (knobLook()), hpKnob (knobLook()), lpKnob (knobLook()),
      vu ([] {
          kit::VUStyle s;
          s.face = { 9.0f, 8.0f, 242.0f, 128.0f };
          s.arcCentre = { 131.0f, 208.0f }; s.pivot = { 131.0f, 196.0f };
          s.radius = 155.0f; s.halfAngle = 0.6f;
          s.hot = juce::Colour (0xffc8231e);
          s.darkBezel = true; s.cornerVU = false; s.leftVU = true; s.vuInsetX = 18.0f; s.vuInsetY = 8.0f;
          s.minusTwoLabel = true; s.numberPx = 13.0f;
          s.logoY = 96.0f; s.logoPx = 21.0f;
          s.bezel = 9.0f; s.corner = 12.0f;
          return s; }()),
      vuSwitch (P (TpIDs::vuSource))
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    for (auto* c : std::initializer_list<juce::Component*> { &transport, &f888, &f811, &f815, &s75, &s15, &bNom, &b3, &b5, &slap, &fdbk, &insert, &send,
                                                             &inBar, &outBar, &link, &sync, &plaque, &timeDisplay, &trackKeys, &levelKnob, &wowRate,
                                                             &wowDepth, &flutRate, &flutDepth, &noiseKnob, &satKnob, &hpKnob, &lpKnob, &vu, &vuSwitch })
        canvas.addAndMakeVisible (c);

    auto attach = [this] (const char* id, kit::Knob& k, double reset)
    {
        attachments.push_back (std::make_unique<SA> (proc.apvts, id, k));
        k.setDoubleClickReturnValue (true, reset);
        k.setPopupDisplayEnabled (true, true, &canvas);
    };
    attach (TpIDs::dLevel, levelKnob, 0.0); attach (TpIDs::wowRate, wowRate, 0.0); attach (TpIDs::wowDepth, wowDepth, 0.0);
    attach (TpIDs::flutRate, flutRate, 0.0); attach (TpIDs::flutDepth, flutDepth, 0.0); attach (TpIDs::noise, noiseKnob, -25.0);
    attach (TpIDs::sat, satKnob, 0.0); attach (TpIDs::hp, hpKnob, 120.0); attach (TpIDs::lp, lpKnob, 7000.0);
    levelKnob.textFromValueFunction = [this] (double v)
    {
        if (v <= 0.05) return juce::String ("Off");
        if (proc.apvts.getRawParameterValue (TpIDs::dType)->load() > 0.5f) return "Feedback " + juce::String (juce::roundToInt (v)) + " %";
        return juce::String (-40.0 + 0.4 * v, 1) + " dB";
    };

    auto speedIcon = [] (const juce::String& n)
    {
        return [n] (juce::Graphics& g, juce::Rectangle<float> r, bool on)
        {
            kit::centred (g, n, r.getCentreX(), r.getCentreY() + 4.0f, Fonts::inter (22.0f, on ? 800 : 700), col::ink);
            kit::centred (g, "ips", r.getCentreX(), r.getCentreY() + 19.0f, Fonts::inter (15.0f, 600), col::ink);
        };
    };
    s75.icon = speedIcon ("7.5"); s15.icon = speedIcon ("15");
    link.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        g.setColour (col::ink);
        g.drawRoundedRectangle (c.x - 13.0f, c.y - 5.0f, 15.0f, 10.0f, 5.0f, 2.4f);
        g.drawRoundedRectangle (c.x - 2.0f, c.y - 5.0f, 15.0f, 10.0f, 5.0f, 2.4f);
    };

    // LEVEL link: the two bars move in opposite directions
    auto linkTo = [this] (LevelBar& other)
    {
        return [this, &other] (float delta, int phase)
        {
            if (proc.apvts.getRawParameterValue (TpIDs::link)->load() < 0.5f) return;
            auto* partner = proc.apvts.getParameter (&other == &outBar ? TpIDs::output : TpIDs::input);
            static thread_local float partnerStart = 0.0f;
            const float cur = partner->convertFrom0to1 (partner->getValue());
            if (phase == 0) { partnerStart = cur; other.att.beginGesture(); partnerGesture = true; return; }
            if (phase == 3) { other.att.setValueAsCompleteGesture (juce::jlimit (-18.0f, 18.0f, cur - delta)); return; }
            if (! partnerGesture) return;
            other.att.setValueAsPartOfGesture (juce::jlimit (-18.0f, 18.0f, partnerStart - delta));
            if (phase == 2) { other.att.endGesture(); partnerGesture = false; }
        };
    };
    inBar.onChange = linkTo (outBar);
    outBar.onChange = linkTo (inBar);
    inBar.onShow = [this] (const juce::String& s) { plaque.show (s); };
    outBar.onShow = [this] (const juce::String& s) { plaque.show (s); };

    for (auto* c : { &f888, &f811, &f815 }) c->setTooltip ("Tape formula: 888 (early 60s: grainy, darker, saturates first), 811 (late 60s), 815 (70s: cleanest and flattest)");
    s75.setTooltip ("7.5 ips: a lower, bigger head bump, less top end, more saturation and hiss");
    s15.setTooltip ("15 ips: the flattest, cleanest speed");
    for (auto* c : { &bNom, &b3, &b5 }) c->setTooltip ("Bias: NOM is flattest; +3 and +5 over-bias give a duller sound with less distortion");
    inBar.setTooltip ("Input level, -18 to +18 dB: how hard the tape is driven. Drag, scroll; double-click for 0 dB.");
    outBar.setTooltip ("Output level, -18 to +18 dB. Drag, scroll; double-click for 0 dB.");
    link.setTooltip ("Level link: input and output move in opposite directions, so driving the tape keeps the level");
    trackKeys.setTooltip ("Modeled tracks: 2, 3 or both (2 left, 3 right: a slightly wider image)");
    wowRate.setTooltip ("Wow rate: slower or faster than the machine's own drift");
    wowDepth.setTooltip ("Wow depth: Off at the far left, 0 = the machine's reference, +50 = a strong warble");
    flutRate.setTooltip ("Flutter rate"); flutDepth.setTooltip ("Flutter depth: Off at the far left, 0 = reference");
    noiseKnob.setTooltip ("Tape hiss, -24 to +24 dB around the machine's own level (Off at the far left)");
    satKnob.setTooltip ("Saturation: drives the tape harder at a matched level");
    levelKnob.setTooltip ("Delay level: SLAP -40 to 0 dB, FDBK the feedback amount (Off at the far left)");
    timeDisplay.setTooltip ("Delay time in ms (drag, scroll or double-click to type), or the tempo division when SYNC is on");
    sync.setTooltip ("Sync the delay to the host tempo");
    hpKnob.setTooltip ("Delay high-pass (Off at the far left)"); lpKnob.setTooltip ("Delay low-pass (Off at the far right)");
    slap.setTooltip ("SLAP: a single repeat"); fdbk.setTooltip ("FDBK: repeats that feed back into the tape");
    insert.setTooltip ("INSERT: the tape plus its echo"); send.setTooltip ("SEND / RETURN: the echo only, for an aux return");
    vuSwitch.setTooltip ("VU meter: input or output");

    attachHeader (proc.apvts, TpIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 22.0f;
    guide.title = "EXCLA TAPE";
    guide.subtitle = "TAPE MACHINE & TAPE ECHO";
    guide.cardW = 1240.0f; guide.cardH = 900.0f; guide.headW = 190.0f;
    guide.lines = {
        "FORMULA  888 (early 60s): grainy, darker, saturates first. 811: in between. 815 (70s): the cleanest and flattest.",
        "SPEED  15 ips is flattest. 7.5 ips moves the head bump lower, loses top end and saturates sooner.",
        "LEVEL  Drag the IN / OUT bars. With the link on they move in opposite directions: more tape drive at the same level.",
        "BIAS  NOM is flattest; +3 and +5 over-bias the tape: duller, with less distortion.",
        "SAT  More saturation at a matched level. NOISE adds tape hiss (off by default).",
        "WOW / FLUTTER  DEPTH: Off at the far left, 0 = the machine's reference, +50 = a strong warble. RATE: slower / faster.",
        "TRACKS  2, 3 or both: 2 + 3 puts one on each side for a slightly wider image.",
        "DELAY  A tape echo from the playback head: SLAP (one repeat) or FDBK (LEVEL sets the feedback). TIME in ms or SYNC to tempo.",
        "HP / LP  Filter the echo. INSRT adds the echo to the tape; SEND/RETURN outputs the echo alone.",
        "TIPS  Shift-drag for fine moves. Double-click a control to reset it. The reels turn while the host plays.",
    };

    layout();
    finishSetup (proc.uiScale, 0.35f, 1.0f);
}

ExclaTapeEditor::~ExclaTapeEditor() { stopTimer(); }

void ExclaTapeEditor::layout()
{
    presetBar.setBounds (944, 18, 361, 50);
    power.setBounds (1346, 14, 64, 58);
    gear.setBounds (1437, 14, 64, 58);
    transport.setBounds (0, 76, 1536, 474);

    f888.setBounds (45, 611, 83, 58); f811.setBounds (129, 611, 83, 58); f815.setBounds (213, 611, 83, 58);
    s75.setBounds (336, 611, 83, 58); s15.setBounds (422, 611, 83, 58);
    inBar.setBounds (601, 602, 24, 94); outBar.setBounds (847, 602, 24, 94);
    link.setBounds (749, 553, 44, 25);
    plaque.setBounds (641, 587, 191, 112);
    bNom.setBounds (967, 611, 83, 58); b3.setBounds (1051, 611, 83, 58); b5.setBounds (1134, 611, 83, 58);
    auto knobAt = [] (juce::Component& k, float cx, float cy, float half)
    { k.setBounds (juce::Rectangle<float> (cx - half, cy - half, 2 * half, 2 * half).toNearestInt()); };
    knobAt (levelKnob, 1289, 629, 46);
    timeDisplay.setBounds (1376, 599, 114, 30);
    sync.setBounds (1392, 637, 82, 34);

    trackKeys.setBounds (30, 834, 113, 130);
    knobAt (wowRate, 218, 875, 44); knobAt (wowDepth, 313, 875, 44);
    knobAt (flutRate, 420, 875, 44); knobAt (flutDepth, 514, 875, 44);
    knobAt (noiseKnob, 619, 875, 44); knobAt (satKnob, 720, 875, 44);
    vu.setBounds (794, 769, 260, 160);
    vuSwitch.setBounds (873, 956, 92, 27);
    knobAt (hpKnob, 1144, 810, 42); knobAt (lpKnob, 1144, 920, 42);
    slap.setBounds (1217, 857, 66, 61); fdbk.setBounds (1283, 857, 66, 61);
    insert.setBounds (1372, 857, 67, 61); send.setBounds (1439, 857, 72, 61);
}

void ExclaTapeEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    kit::card (g, { 8.0f, 4.0f, 1520.0f, 80.0f }, 40.0f);
    kit::lockup (g, 63.0f, 47.0f, 155.0f, "EXCLA TAPE");
    kit::card (g, { 10.0f, 552.0f, 1518.0f, 166.0f }, 40.0f);
    kit::card (g, { 10.0f, 738.0f, 1518.0f, 280.0f }, 40.0f);

    // upper strip
    kit::centred (g, "FORMULA", 171.0f, 591.0f, label());
    kit::centred (g, "SPEED", 420.0f, 591.0f, label());
    kit::vDivider (g, 315.0f, 577.0f, 695.0f);
    kit::vDivider (g, 528.0f, 577.0f, 695.0f);
    kit::centred (g, "LEVEL", 707.0f, 574.0f, label());
    kit::centred (g, "IN", 613.0f, 591.0f, label (18.0f));
    kit::centred (g, "OUT", 859.0f, 591.0f, label (18.0f));
    const auto fs = Fonts::inter (16.0f, 700);
    for (auto [t, y] : { std::pair<const char*, float> { "+18", 618.0f }, { "0", 653.0f }, { "-18", 689.0f } })
    {
        draw::text (g, t, { 546.0f, y - 14.0f, 37.0f, 18.0f }, fs, col::ink, juce::Justification::centredRight);
        draw::text (g, t, { 884.0f, y - 14.0f, 40.0f, 18.0f }, fs, col::ink, juce::Justification::centredLeft);
    }
    kit::vDivider (g, 945.0f, 577.0f, 695.0f);
    kit::centred (g, "BIAS", 1091.0f, 591.0f, label());
    kit::vDivider (g, 1222.0f, 577.0f, 695.0f);
    kit::centred (g, "DELAY", 1373.0f, 580.0f, label());
    kit::centred (g, "LEVEL [dB]", 1289.0f, 696.0f, label (17.0f, 700));
    kit::centred (g, "TIME", 1433.0f, 696.0f, label (17.0f, 700));

    // lower strip
    kit::centred (g, "MODELED", 98.0f, 783.0f, label (20.0f));
    kit::centred (g, "TRACKS", 98.0f, 806.0f, label (20.0f));
    kit::vDivider (g, 169.0f, 800.0f, 962.0f);
    kit::centred (g, "WOW", 264.0f, 792.0f, label (21.0f));
    bracket (g, 190.0f, 338.0f, 793.0f, 232.0f, 296.0f);
    kit::centred (g, "RATE", 218.0f, 952.0f, label (17.0f, 700));
    kit::centred (g, "DEPTH", 310.0f, 952.0f, label (17.0f, 700));
    kit::vDivider (g, 366.0f, 818.0f, 962.0f);
    kit::centred (g, "FLUTTER", 466.0f, 792.0f, label (21.0f));
    bracket (g, 386.0f, 545.0f, 793.0f, 414.0f, 518.0f);
    kit::centred (g, "RATE", 422.0f, 952.0f, label (17.0f, 700));
    kit::centred (g, "DEPTH", 513.0f, 952.0f, label (17.0f, 700));
    kit::vDivider (g, 567.0f, 818.0f, 962.0f);
    kit::centred (g, "NOISE", 612.0f, 783.0f, label (20.0f));
    kit::centred (g, "LEVEL", 612.0f, 806.0f, label (20.0f));
    kit::vDivider (g, 671.0f, 818.0f, 962.0f);
    kit::centred (g, "SAT", 717.0f, 792.0f, label (21.0f));
    {
        // the VU housing
        const auto h = juce::Rectangle<float> (783.0f, 760.0f, 281.0f, 178.0f);
        juce::Path hp; hp.addRoundedRectangle (h, 18.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.18f), 12, { 0, 4 }).drawForPath (g, hp);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, h.getY(), juce::Colour (0xffc7ccd1), 0, h.getBottom(), false));
        g.fillPath (hp);
        g.setColour (juce::Colour (0xffa9afb5)); g.strokePath (hp, juce::PathStrokeType (1.0f));
    }
    kit::centred (g, "IN", 844.0f, 977.0f, label (20.0f));
    kit::centred (g, "OUT", 1003.0f, 977.0f, label (20.0f));
    kit::vDivider (g, 1087.0f, 818.0f, 962.0f);
    kit::centred (g, "HP", 1143.0f, 872.0f, label (17.0f, 700));
    kit::centred (g, "LP", 1143.0f, 981.0f, label (17.0f, 700));
    kit::vDivider (g, 1197.0f, 818.0f, 962.0f);
    kit::centred (g, "DELAY", 1355.0f, 789.0f, label (21.0f));
    bracket (g, 1213.0f, 1499.0f, 793.0f, 1310.0f, 1400.0f);
    kit::centred (g, "TYPE", 1282.0f, 833.0f, label (19.0f));
    kit::vDivider (g, 1359.0f, 818.0f, 962.0f);
    kit::centred (g, "MODE", 1438.0f, 833.0f, label (19.0f));
}

void ExclaTapeEditor::timerCallback()
{
    constexpr float dt = 1.0f / 30.0f;
    const bool bypassed = proc.isBypassed();
    const bool running = ! bypassed && proc.transportRunning.load();
    transport.advance (dt, running, proc.apvts.getRawParameterValue (TpIDs::speed)->load() > 0.5f, ! bypassed);
    const bool showOut = proc.apvts.getRawParameterValue (TpIDs::vuSource)->load() > 0.5f;
    const float rms = showOut ? proc.outRms.load() : proc.inRms.load();
    const float db = juce::Decibels::gainToDecibels (rms, -80.0f) + 21.0f;   // 0 VU = a -18 dBFS sine
    vu.step (db, dt);
    refreshPresetName (proc.getPresetIndex());
}
