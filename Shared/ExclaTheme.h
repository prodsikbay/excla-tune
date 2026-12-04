// EXCLA AUDIO shared interface theme, used by every EXCLA plugin so they look like one family:
// colours, the brand typefaces, the EXCLA AUDIO / PLUGIN logo lockup, shared drawing and the LookAndFeel.
//
// Typefaces (SIL Open Font License):
//   Archivo Expanded Black Italic - the EXCLA logo and every plugin name
//   Archivo Expanded SemiBold     - the spaced "AUDIO" under the logo
//   Inter                         - all labels, values and menus
#pragma once

#include <JuceHeader.h>

namespace ui
{
namespace col
{
    inline const juce::Colour lime      { 0xffb4ec00 };
    inline const juce::Colour limeHi    { 0xffd4ff4a };
    inline const juce::Colour limeLo    { 0xffa8e000 };
    inline const juce::Colour limeEdge  { 0xff9fc400 };
    inline const juce::Colour limeText  { 0xff1a2400 };
    inline const juce::Colour glow      { 0xffc6ff1a };
    inline const juce::Colour ink       { 0xff16181b };
    inline const juce::Colour inkSoft   { 0xff2a2d31 };
    inline const juce::Colour inkMuted  { 0xff3a3e44 };
    inline const juce::Colour border    { 0xffcdd2d7 };
    inline const juce::Colour pillBorder{ 0xffd2d6db };
    inline const juce::Colour divider   { 0xffc9ced4 };
    inline const juce::Colour track     { 0xffd3d7dc };
    inline const juce::Colour dial      { 0xff0b0c0e };
    inline const juce::Colour segOff    { 0xff3a3d42 };
    inline const juce::Colour dialText  { 0xffe9ecef };
}

//==============================================================================
// Typefaces are shared by every open editor and released with the last one while JUCE is still running.
// (A static would be destroyed after JUCE has shut down when a host unloads the plugin.)
struct Fonts
{
    struct Set
    {
        Set()
        {
            auto load = [] (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); };
            brandHeavy     = load (BinaryData::ArchivoExpandedBlackItalic_ttf, BinaryData::ArchivoExpandedBlackItalic_ttfSize);
            brandSmall     = load (BinaryData::ArchivoExpandedSemiBold_ttf, BinaryData::ArchivoExpandedSemiBold_ttfSize);
            interRegular   = load (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize);
            interMedium    = load (BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize);
            interSemiBold  = load (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize);
            interBold      = load (BinaryData::InterBold_ttf, BinaryData::InterBold_ttfSize);
            interExtraBold = load (BinaryData::InterExtraBold_ttf, BinaryData::InterExtraBold_ttfSize);
        }

        juce::Typeface::Ptr brandHeavy, brandSmall, interRegular, interMedium, interSemiBold, interBold, interExtraBold;
    };

    // keep one of these alive for as long as the interface exists
    using Holder = juce::SharedResourcePointer<Set>;

    // px = CSS-style font size (em) on the design canvas
    static juce::Font inter (float px, int weight = 600, float tracking = 0.0f)
    {
        Holder f;
        auto tf = weight >= 800 ? f->interExtraBold : weight >= 700 ? f->interBold : weight >= 600 ? f->interSemiBold
                : weight >= 500 ? f->interMedium : f->interRegular;
        return juce::Font (juce::FontOptions (tf).withPointHeight (px).withKerningFactor (tracking));
    }
    // the EXCLA logo face, also used for plugin names and big readouts
    static juce::Font display (float px, float tracking = 0.0f)
    {
        Holder f;
        return juce::Font (juce::FontOptions (f->brandHeavy).withPointHeight (px).withKerningFactor (tracking));
    }
    static juce::Font brandSmall (float px, float tracking = 0.0f)
    {
        Holder f;
        return juce::Font (juce::FontOptions (f->brandSmall).withPointHeight (px).withKerningFactor (tracking));
    }
};

//==============================================================================
namespace draw
{
    inline float textWidth (const juce::Font& f, const juce::String& t) { return juce::GlyphArrangement::getStringWidth (f, t); }

    // text placed on a baseline (precise, unlike box-centred drawText)
    inline void textAt (juce::Graphics& g, const juce::String& t, float x, float baseline, const juce::Font& f, juce::Colour c)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, t, x, baseline);
        g.setColour (c);
        ga.draw (g);
    }

    // The EXCLA AUDIO / PLUGIN NAME lockup, identical in every EXCLA plugin.
    // x = left edge of "EXCLA", centreY = vertical centre of the lockup. Returns the right edge.
    inline float brandLockup (juce::Graphics& g, float x, float centreY, const juce::String& pluginName, juce::Colour ink = juce::Colour (0xff111214))
    {
        const auto fLogo = Fonts::display (39.0f), fName = Fonts::display (46.5f), fAudio = Fonts::brandSmall (12.1f, 0.62f);
        const float wLogo = textWidth (fLogo, "EXCLA");
        textAt (g, "EXCLA", x, centreY + 6.3f, fLogo, ink);
        const float wAudio = textWidth (fAudio, "AUDIO") - 0.62f * 12.1f; // drop the trailing tracking
        textAt (g, "AUDIO", x + (wLogo - wAudio) * 0.5f, centreY + 22.6f, fAudio, ink);
        const float sx = x + wLogo + 36.0f;
        g.setColour (col::lime);
        g.drawLine (sx, centreY + 23.4f, sx + 26.5f, centreY - 23.4f, 3.0f);
        const float nx = sx + 57.0f;
        textAt (g, pluginName, nx, centreY + 16.4f, fName, ink);
        return nx + textWidth (fName, pluginName);
    }

    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, float radius = 18.0f)
    {
        juce::Path p; p.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 14, { 0, 6 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffafbfc), r.getX(), r.getY(), juce::Colour (0xffebedf0), r.getX(), r.getBottom(), false));
        g.fillPath (p);
        g.setColour (juce::Colour (0xffc3c8ce));
        g.drawLine (r.getX() + radius, r.getBottom() + 0.5f, r.getRight() - radius, r.getBottom() + 0.5f, 1.0f);
        g.setColour (juce::Colours::white);
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    inline void chrome (juce::Graphics& g, juce::Rectangle<float> r, float radius, bool lit, bool pressed = false, bool shadow = true)
    {
        juce::Path p; p.addRoundedRectangle (r, radius);
        if (shadow) juce::DropShadow (juce::Colours::black.withAlpha (0.13f), 4, { 0, 2 }).drawForPath (g, p);
        if (lit) g.setGradientFill (juce::ColourGradient (col::limeHi, r.getX(), r.getY(), col::limeLo, r.getX(), r.getBottom(), false));
        else     g.setGradientFill (juce::ColourGradient (juce::Colours::white, r.getX(), r.getY(), juce::Colour (0xffe4e7ea), r.getX(), r.getBottom(), false));
        g.fillPath (p);
        if (pressed) { g.setColour (juce::Colours::black.withAlpha (0.06f)); g.fillPath (p); }
        g.setColour (lit ? col::limeEdge : col::border);
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    inline void inset (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        juce::Path p; p.addRoundedRectangle (r, radius);
        g.setColour (juce::Colour (0xfffdfdfe)); g.fillPath (p);
        g.saveState();
        g.reduceClipRegion (p);
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 3, { 0, 1 }).drawForRectangle (g, r.withHeight (2.0f).translated (0, -2).toNearestInt());
        g.restoreState();
        g.setColour (col::pillBorder); g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    inline void text (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, const juce::Font& f, juce::Colour c,
                      juce::Justification j = juce::Justification::centred)
    {
        g.setColour (c); g.setFont (f); g.drawText (t, r, j, false);
    }

    inline void label (juce::Graphics& g, const juce::String& t, float x, float y, float w, float px = 13.0f,
                       juce::Justification j = juce::Justification::centred)
    {
        text (g, t, { x, y, w, px + 6.0f }, Fonts::inter (px, 700), col::ink, j);
    }

    // chrome knob with a lime value arc
    inline void knob (juce::Graphics& g, juce::Rectangle<float> box, float proportion, bool glow)
    {
        const float size = juce::jmin (box.getWidth(), box.getHeight());
        const auto c = box.getCentre();
        const float s = size / 100.0f;
        const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
        const float av = a0 + proportion * (a1 - a0);
        const float stroke = (size < 70 ? 8.0f : 6.0f) * s;

        juce::Path track; track.addCentredArc (c.x, c.y, 44 * s, 44 * s, 0, a0, a1, true);
        g.setColour (col::track); g.strokePath (track, { stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        if (proportion > 0.002f)
        {
            juce::Path val; val.addCentredArc (c.x, c.y, 44 * s, 44 * s, 0, a0, av, true);
            if (glow)
            {
                g.setColour (col::lime.withAlpha (0.25f)); g.strokePath (val, { stroke * 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
            }
            g.setColour (col::lime); g.strokePath (val, { stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        }
        const float r = 36 * s;
        juce::Path disc; disc.addEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        juce::DropShadow (juce::Colours::black.withAlpha (0.28f), juce::roundToInt (12 * s), { 0, juce::roundToInt (6 * s) }).drawForPath (g, disc);
        juce::ColourGradient grad (juce::Colours::white, c.x - 0.30f * r, c.y - 0.44f * r, juce::Colour (0xffb2b8bf), c.x + r * 0.9f, c.y + r * 0.9f, true);
        grad.addColour (0.42, juce::Colour (0xffe8eaed));
        g.setGradientFill (grad); g.fillPath (disc);
        g.setColour (juce::Colour (0xffa9afb6)); g.strokePath (disc, juce::PathStrokeType (1.0f));
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        juce::Path hl; hl.addCentredArc (c.x, c.y, r - 1.5f, r - 1.5f, 0, -1.2f, 1.2f, true);
        g.strokePath (hl, juce::PathStrokeType (1.2f));
        const auto p1 = c.getPointOnCircumference (12 * s, av), p2 = c.getPointOnCircumference (29 * s, av);
        g.setColour (col::ink);
        g.drawLine ({ p1, p2 }, (size < 70 ? 6.0f : 4.0f) * s);
    }
}

//==============================================================================
class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xfffbfbfc));
        setColour (juce::PopupMenu::textColourId, col::ink);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::lime);
        setColour (juce::PopupMenu::highlightedTextColourId, col::limeText);
        setColour (juce::TextEditor::backgroundColourId, juce::Colours::white);
        setColour (juce::TextEditor::textColourId, col::ink);
        setColour (juce::TextEditor::highlightColourId, col::lime.withAlpha (0.5f));
        setColour (juce::TextEditor::outlineColourId, col::border);
        setColour (juce::TextEditor::focusedOutlineColourId, col::limeEdge);
        setColour (juce::CaretComponent::caretColourId, col::ink);
        setColour (juce::ComboBox::textColourId, col::ink);
        setColour (juce::TooltipWindow::backgroundColourId, col::ink);
        setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider& s) override
    {
        draw::knob (g, juce::Rectangle<int> (x, y, w, h).toFloat(), pos, (bool) s.getProperties().getWithDefault ("glow", false));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos, float, float, juce::Slider::SliderStyle, juce::Slider&) override
    {
        const auto r = juce::Rectangle<int> (x, y, w, h).toFloat();
        const float cy = r.getCentreY(), th = 6.0f;
        const auto trackR = juce::Rectangle<float> (r.getX(), cy - th / 2, r.getWidth(), th);
        g.setColour (juce::Colour (0xffc9ced4)); g.fillRoundedRectangle (trackR, th / 2);
        g.setGradientFill (juce::ColourGradient (col::limeHi, 0, cy - 3, col::limeLo, 0, cy + 3, false));
        g.fillRoundedRectangle (trackR.withRight (sliderPos), th / 2);
        const float tr = 9.0f;
        juce::Path thumb; thumb.addEllipse (sliderPos - tr, cy - tr, 2 * tr, 2 * tr);
        juce::DropShadow (juce::Colours::black.withAlpha (0.3f), 4, { 0, 1 }).drawForPath (g, thumb);
        juce::ColourGradient grad (juce::Colours::white, sliderPos - 3, cy - 4, juce::Colour (0xffc4c9cf), sliderPos + tr, cy + tr, true);
        g.setGradientFill (grad); g.fillPath (thumb);
        g.setColour (juce::Colour (0xffa9afb6)); g.strokePath (thumb, juce::PathStrokeType (1.0f));
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        juce::Path p; p.addRoundedRectangle (r, 10.0f);
        g.setColour (juce::Colour (0xfffdfdfe)); g.fillPath (p);
        g.setColour (box.hasKeyboardFocus (true) ? col::limeEdge : col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
        juce::Path tri; const float cx = (float) w - 24.0f, cy = (float) h * 0.5f;
        tri.addTriangle (cx - 6, cy - 3.5f, cx + 6, cy - 3.5f, cx, cy + 4.5f);
        g.setColour (col::ink); g.fillPath (tri);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return Fonts::inter (19.0f, 700); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 44, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    juce::Font getPopupMenuFont() override { return Fonts::inter (15.0f, 600); }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
        g.setColour (col::border); g.drawRect (0, 0, w, h);
    }

    juce::Font getLabelFont (juce::Label&) override { return Fonts::inter (16.0f, 700); }
};
} // namespace ui
