// EXCLA TUNE interface components.
#pragma once

#include "Theme.h"
#include "../dsp/TuneEngine.h"

namespace ui
{
//==============================================================================
class Knob final : public juce::Slider
{
public:
    explicit Knob (bool glow = true)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setMouseDragSensitivity (220);
        setVelocityBasedMode (false);
        getProperties().set ("glow", glow);
        setPopupDisplayEnabled (false, false, nullptr);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        setMouseDragSensitivity (e.mods.isShiftDown() ? 900 : 220); // shift = fine adjust
        juce::Slider::mouseDown (e);
    }
};

//==============================================================================
// Rounded value readout: big number + small unit. Double-click to type a value.
class ValuePill final : public juce::Component, public juce::SettableTooltipClient, private juce::Slider::Listener
{
public:
    using Formatter = std::function<std::pair<juce::String, juce::String> (double)>;

    ValuePill (juce::Slider& s, Formatter f, float numPx, float unitPx, float radius)
        : slider (s), sliderRef (&s), format (std::move (f)), numberPx (numPx), unitSize (unitPx), corner (radius)
    {
        slider.addListener (this);
        setMouseCursor (juce::MouseCursor::IBeamCursor);
        setTooltip ("Double-click to type a value");
    }
    ~ValuePill() override { if (sliderRef != nullptr) slider.removeListener (this); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        draw::inset (g, r, corner);
        if (editor != nullptr) return;
        const auto [num, unit] = format (slider.getValue());
        const auto fNum = Fonts::inter (numberPx, 800), fUnit = Fonts::inter (unitSize, 700);
        const float wNum = juce::GlyphArrangement::getStringWidth (fNum, num);
        const float wUnit = unit.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (fUnit, unit) + 4.0f;
        float x = r.getCentreX() - (wNum + wUnit) * 0.5f;
        g.setColour (col::ink);
        g.setFont (fNum); g.drawText (num, juce::Rectangle<float> (x, r.getY(), wNum + 2, r.getHeight()), juce::Justification::centredLeft, false);
        if (unit.isNotEmpty())
        {
            g.setFont (fUnit);
            g.drawText (unit, juce::Rectangle<float> (x + wNum + 4.0f, r.getY() + 1.5f, wUnit + 2, r.getHeight()), juce::Justification::centredLeft, false);
        }
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        editor = std::make_unique<juce::TextEditor>();
        editor->setJustification (juce::Justification::centred);
        editor->setFont (Fonts::inter (numberPx * 0.85f, 700));
        editor->setText (format (slider.getValue()).first, false);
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
    void commit()
    {
        if (editor == nullptr) return;
        const auto t = editor->getText().trim();
        if (t.equalsIgnoreCase ("off")) slider.setValue (0.0, juce::sendNotificationSync);
        else if (t.containsAnyOf ("0123456789")) slider.setValue (t.getDoubleValue(), juce::sendNotificationSync);
        closeEditor();
    }
    void closeEditor()
    {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ValuePill> (this)] { if (safe != nullptr) { safe->editor.reset(); safe->repaint(); } });
    }
    void sliderValueChanged (juce::Slider*) override { repaint(); }

    juce::Slider& slider;
    juce::Component::SafePointer<juce::Slider> sliderRef; // guards the destructor if the slider goes first
    Formatter format;
    float numberPx, unitSize, corner;
    std::unique_ptr<juce::TextEditor> editor;
};

//==============================================================================
// ON/OFF pill switch
class PillSwitch final : public juce::ToggleButton
{
public:
    PillSwitch() { setClickingTogglesState (true); }
    void paintButton (juce::Graphics& g, bool, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool on = getToggleState();
        juce::Path p; p.addRoundedRectangle (r, r.getHeight() * 0.5f);
        if (on) g.setGradientFill (juce::ColourGradient (col::limeHi, 0, r.getY(), col::limeLo, 0, r.getBottom(), false));
        else g.setColour (juce::Colour (0xffc9ced4));
        g.fillPath (p);
        g.setColour (on ? col::limeEdge : juce::Colour (0xffb5bbc2)); g.strokePath (p, juce::PathStrokeType (1.0f));
        const float d = r.getHeight() - 6.0f;
        const float kx = on ? r.getRight() - 3.0f - d : r.getX() + 3.0f;
        juce::Path k; k.addEllipse (kx, r.getY() + 3.0f, d, d);
        juce::DropShadow (juce::Colours::black.withAlpha (0.3f), 3, { 0, 1 }).drawForPath (g, k);
        g.setColour (down ? juce::Colour (0xfff0f0f0) : juce::Colours::white); g.fillPath (k);
        g.setColour (on ? col::limeText : col::inkMuted);
        g.setFont (Fonts::inter (11.0f, 800));
        if (on) g.drawText ("ON", r.withTrimmedLeft (9).withTrimmedRight (d + 6), juce::Justification::centredLeft, false);
        else    g.drawText ("OFF", r.withTrimmedLeft (d + 6).withTrimmedRight (7), juce::Justification::centredRight, false);
    }
};

//==============================================================================
// Chrome push button; lit (lime) when toggled on. Text may contain a newline.
class ChromeButton final : public juce::Button
{
public:
    ChromeButton (const juce::String& buttonText, float px = 12.5f, int weight = 700, float radius = 10.0f)
        : juce::Button (buttonText), fontPx (px), fontWeight (weight), corner (radius) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f, 1.5f).translated (0, -0.5f);
        const bool lit = getToggleState();
        draw::chrome (g, r, corner, lit, down);
        if (over && ! lit) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (r, corner); }
        g.setColour (col::ink);
        g.setFont (Fonts::inter (fontPx, lit ? juce::jmax (fontWeight, 800) : fontWeight));
        const auto lines = juce::StringArray::fromLines (getButtonText());
        const float lh = fontPx * 1.18f;
        float y = r.getCentreY() - lh * (float) lines.size() * 0.5f;
        for (const auto& l : lines) { g.drawText (l, juce::Rectangle<float> (r.getX(), y, r.getWidth(), lh), juce::Justification::centred, false); y += lh; }
    }

private:
    float fontPx; int fontWeight; float corner;
};

//==============================================================================
class IconButton final : public juce::Button
{
public:
    enum class Icon { Info, Menu, OctaveDown, OctaveUp };
    IconButton (const juce::String& name, Icon i) : juce::Button (name), icon (i) { setTooltip (name); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat();
        if (icon == Icon::OctaveDown || icon == Icon::OctaveUp)
        {
            draw::chrome (g, r.reduced (1.0f), 10.0f, false, down);
            g.setColour (col::ink);
            g.setFont (Fonts::inter (11.0f, 700));
            const float cx = r.getCentreX(), cy = r.getCentreY();
            juce::Path up, dn;
            up.addTriangle (cx - 5, cy - 26, cx + 5, cy - 26, cx, cy - 33);
            dn.addTriangle (cx - 5, cy + 26, cx + 5, cy + 26, cx, cy + 33);
            g.fillPath (icon == Icon::OctaveUp ? up : dn);
            g.drawText ("OCT", juce::Rectangle<float> (r.getX(), cy - 16, r.getWidth(), 14), juce::Justification::centred, false);
            g.drawText (icon == Icon::OctaveUp ? "+1" : "-1", juce::Rectangle<float> (r.getX(), cy, r.getWidth(), 14), juce::Justification::centred, false);
            return;
        }
        g.setColour (over || down ? col::ink.withAlpha (0.75f) : col::ink);
        const auto c = r.getCentre();
        if (icon == Icon::Info)
        {
            g.drawEllipse (c.x - 12, c.y - 12, 24, 24, 1.8f);
            g.fillRoundedRectangle (c.x - 1.2f, c.y - 2.0f, 2.4f, 8.5f, 1.0f);
            g.fillEllipse (c.x - 1.6f, c.y - 7.2f, 3.2f, 3.2f);
        }
        else
        {
            for (int i = -1; i <= 1; ++i) g.fillRoundedRectangle (c.x - 12, c.y + (float) i * 7.0f - 1.0f, 24, 2.2f, 1.0f);
        }
    }

private:
    Icon icon;
};

//==============================================================================
// Round chrome button used in the MIDI panel
class RoundButton final : public juce::ToggleButton
{
public:
    enum class Style { ReferenceTone, TargetPitch };
    RoundButton (const juce::String& tip, Style s) : style (s) { setTooltip (tip); setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (2.0f);
        const auto c = r.getCentre();
        const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
        juce::Path disc; disc.addEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
        juce::DropShadow (juce::Colours::black.withAlpha (0.22f), 6, { 0, 3 }).drawForPath (g, disc);
        juce::ColourGradient grad (juce::Colours::white, c.x - rad * 0.3f, c.y - rad * 0.45f, juce::Colour (0xffc4c9cf), c.x + rad, c.y + rad, true);
        grad.addColour (0.6, juce::Colour (0xffe3e6e9));
        g.setGradientFill (grad); g.fillPath (disc);
        g.setColour (juce::Colour (0xffbfc5cb)); g.strokePath (disc, juce::PathStrokeType (1.0f));
        const bool on = getToggleState();
        if (style == Style::ReferenceTone)
        {
            const auto ring = on ? col::lime : juce::Colour (0xffb9c08f);
            g.setColour (ring.withAlpha (on ? 1.0f : 0.8f));
            g.drawEllipse (c.x - rad * 0.62f, c.y - rad * 0.62f, rad * 1.24f, rad * 1.24f, rad * 0.16f);
            g.setColour (on ? col::limeHi : juce::Colour (0xffd5dab0));
            g.drawEllipse (c.x - rad * 0.36f, c.y - rad * 0.36f, rad * 0.72f, rad * 0.72f, rad * 0.12f);
            if (on) { g.setColour (col::lime.withAlpha (0.25f)); g.drawEllipse (c.x - rad * 0.85f, c.y - rad * 0.85f, rad * 1.7f, rad * 1.7f, 3.0f); }
        }
        else
        {
            if (on) { g.setColour (col::lime); g.drawEllipse (c.x - rad + 2, c.y - rad + 2, rad * 2 - 4, rad * 2 - 4, 3.0f); }
            g.setColour (col::ink);
            const float cr = rad * 0.32f;
            g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 1.8f);
            g.drawLine (c.x, c.y - rad * 0.48f, c.x, c.y - cr * 0.45f, 1.8f);
            g.drawLine (c.x, c.y + cr * 0.45f, c.x, c.y + rad * 0.48f, 1.8f);
            g.drawLine (c.x - rad * 0.48f, c.y, c.x - cr * 0.45f, c.y, 1.8f);
            g.drawLine (c.x + cr * 0.45f, c.y, c.x + rad * 0.48f, c.y, 1.8f);
        }
        if (over || down) { g.setColour (juce::Colours::black.withAlpha (down ? 0.08f : 0.03f)); g.fillPath (disc); }
    }

private:
    Style style;
};

//==============================================================================
class CentsDial final : public juce::Component
{
public:
    void setState (bool isVoiced, const juce::String& noteName, float inputCents, float outputCents, bool isBypassed)
    {
        if (isVoiced == voiced && noteName == note && std::abs (inputCents - inCents) < 0.5f && std::abs (outputCents - outCents) < 0.05f && isBypassed == bypassed) return;
        voiced = isVoiced; note = noteName; inCents = inputCents; outCents = outputCents; bypassed = isBypassed;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float S = (float) getWidth() / 280.0f;
        g.addTransform (juce::AffineTransform::scale (S));
        const juce::Point<float> c (140, 140);
        // bezel
        juce::ColourGradient bez (juce::Colours::white, 112, 84, juce::Colour (0xffe4e6e9), 140 + 139 * 0.9f, 140 + 139 * 0.9f, true);
        bez.addColour (0.5, juce::Colour (0xffc9cdd2)); bez.addColour (0.8, juce::Colour (0xff8c9299));
        g.setGradientFill (bez); g.fillEllipse (1, 1, 278, 278);
        g.setColour (col::dial); g.fillEllipse (14, 14, 252, 252);
        g.setColour (col::segOff); g.drawEllipse (14, 14, 252, 252, 2.0f);

        auto pt = [&] (float cents, float r) { return c.getPointOnCircumference (r, juce::degreesToRadians (cents / 50.0f * 120.0f)); };
        for (float ct = -50.0f; ct <= 50.0f; ct += 12.5f) { g.setColour (juce::Colour (0xff5a5f66)); g.drawLine ({ pt (ct, 80), pt (ct, 86) }, 2.0f); }

        const float dev = voiced ? juce::jlimit (-50.0f, 50.0f, inCents) : 0.0f;
        for (int i = 0; i <= 40; ++i)
        {
            const float ct = -50.0f + (float) i * 2.5f;
            const bool lit = voiced && ! bypassed && ((dev >= 0 && ct >= -1.0f && ct <= dev + 1.0f) || (dev < 0 && ct <= 1.0f && ct >= dev - 1.0f));
            const bool centre = i == 20;
            const juce::Line<float> ln (pt (ct, centre ? 88.0f : 96.0f), pt (ct, 114.0f));
            if (lit)
            {
                const bool near = std::abs (ct) <= 10.0f;
                g.setColour (col::glow.withAlpha (0.25f)); g.drawLine (ln, 11.0f);
                g.setColour (near ? col::limeHi : juce::Colour (0xff9ed600)); g.drawLine (ln, 7.0f);
            }
            else
            {
                g.setColour (centre ? juce::Colour (0xff6a6f76) : col::segOff); g.drawLine (ln, 7.0f);
            }
        }
        g.setFont (Fonts::inter (14.0f, 600));
        g.setColour (col::dialText);
        const std::pair<float, const char*> labels[] = { { -50.f, "-50" }, { -25.f, "-25" }, { 0.f, "0" }, { 25.f, "+25" }, { 50.f, "+50" } };
        for (const auto& [ct, txt] : labels)
        {
            const auto p = pt (ct, std::abs (ct) < 0.1f ? 64.0f : 66.0f);
            g.drawText (txt, juce::Rectangle<float> (p.x - 22, p.y - 9, 44, 18), juce::Justification::centred, false);
        }
        // note + in-tune bar
        const auto noteCol = voiced ? (bypassed ? col::dialText : col::glow) : juce::Colour (0xff4a4f56);
        g.setColour (noteCol.withAlpha (voiced ? 0.3f : 0.0f));
        g.setFont (Fonts::mont (34.0f, 800));
        g.setColour (noteCol);
        g.drawText (voiced ? note : juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94")), juce::Rectangle<float> (70, 94, 140, 42), juce::Justification::centred, false);
        const bool inTune = voiced && ! bypassed && std::abs (outCents) < 5.0f;
        g.setColour (inTune ? col::glow.withAlpha (0.35f) : juce::Colours::transparentBlack);
        g.fillRoundedRectangle (114, 140, 52, 12, 3);
        g.setColour (inTune ? col::glow : juce::Colour (0xff4a4f56));
        g.fillRoundedRectangle (118, 142, 44, 8, 2);
        g.setFont (Fonts::inter (12.0f, 600, 0.33f));
        g.setColour (col::dialText);
        g.drawText ("CENTS", juce::Rectangle<float> (90, 184, 100, 18), juce::Justification::centred, false);

        // pitch pill
        const juce::Rectangle<float> pill (20, 222, 240, 46);
        g.setColour (juce::Colour (0xffc9cdd2)); g.fillRoundedRectangle (pill, 23);
        g.setColour (col::dial); g.fillRoundedRectangle (pill.reduced (3), 20);
        g.setColour (col::dialText); g.setFont (Fonts::inter (11.0f, 600, 0.22f));
        g.drawText ("PITCH", pill.withTrimmedLeft (22), juce::Justification::centredLeft, false);
        g.drawText ("CENTS", pill.withTrimmedRight (22), juce::Justification::centredRight, false);
        g.setColour (col::glow); g.setFont (Fonts::mont (26.0f, 800));
        const juce::String v = voiced && ! bypassed ? juce::String (std::abs (outCents) < 0.05f ? 0.0f : outCents, 1) : juce::String ("--");
        g.drawText (v, pill, juce::Justification::centred, false);
    }

private:
    bool voiced = false, bypassed = false;
    juce::String note;
    float inCents = 0.0f, outCents = 0.0f;
};

//==============================================================================
class LevelMeter final : public juce::Component
{
public:
    void setLevel (float linearPeak)
    {
        const float db = juce::Decibels::gainToDecibels (linearPeak, -100.0f);
        display = juce::jmax (db, display - 1.6f);
        int lit = 0;
        static const float marks[7] = { 0, -6, -12, -18, -24, -30, -40 };
        if (display > -40.0f)
        {
            float pos = 6.0f;
            for (int i = 0; i < 6; ++i)
                if (display <= marks[i] && display >= marks[i + 1]) { pos = (float) i + (marks[i] - display) / (marks[i] - marks[i + 1]); break; }
            if (display > 0) pos = 0;
            lit = juce::jlimit (0, 20, (int) std::round ((6.0f - pos) / 6.0f * 20.0f));
        }
        if (lit != litSegments) { litSegments = lit; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff9ea4ab)); g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colour (0xff121316)); g.fillRoundedRectangle (r.reduced (1.0f), 4.0f);
        const auto in = r.reduced (4.0f);
        const float segH = (in.getHeight() - 19 * 2.0f) / 20.0f;
        for (int i = 0; i < 20; ++i)
        {
            const float y = in.getBottom() - (float) (i + 1) * segH - (float) i * 2.0f;
            const bool on = i < litSegments;
            g.setColour (on ? (i >= 18 ? juce::Colour (0xffffd23a) : col::lime) : juce::Colour (0xff2b2e33));
            g.fillRoundedRectangle (in.getX(), y, in.getWidth(), segH, 1.0f);
        }
    }

private:
    float display = -100.0f;
    int litSegments = 0;
};

//==============================================================================
// 5-octave keyboard: shows the corrected note, notes switched off (grey) and bypassed notes (blue dot).
// Click a key to switch it off/on, right-click (or Alt-click) to bypass it.
class KeyboardView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<excla::NoteStatus (int)> statusOf;
    std::function<void (int, bool)> onEdit;

    KeyboardView() { setTooltip ("Click a key to stop correcting to that note. Right-click to leave it uncorrected (bypass)."); }

    void setStartOctave (int o) { startOctave = juce::jlimit (0, 5, o); repaint(); }
    int getStartOctave() const { return startOctave; }

    void setLive (int targetNote, int heldNote)
    {
        if (targetNote != target || heldNote != held) { target = targetNote; held = heldNote; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const float kw = (float) getWidth() / 35.0f, h = (float) getHeight();
        const int base = (startOctave + 1) * 12; // MIDI note of the first C
        static const int whitePc[7] = { 0, 2, 4, 5, 7, 9, 11 };
        g.setColour (juce::Colour (0xffb9bec5)); g.fillRect (getLocalBounds());
        for (int i = 0; i < 35; ++i)
        {
            const int note = base + (i / 7) * 12 + whitePc[i % 7];
            const auto r = juce::Rectangle<float> ((float) i * kw + 0.5f, 0.0f, kw - 1.0f, h - 0.5f);
            const auto st = statusOf ? statusOf (note) : excla::NoteStatus::Legal;
            if (note == target) g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe2ff6a), 0, 0, col::lime, 0, h, false));
            else if (st == excla::NoteStatus::Illegal) g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc3c8ce), 0, 0, juce::Colour (0xffb3b8bf), 0, h, false));
            else g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, 0, juce::Colour (0xffeef0f2), 0, h, false));
            g.fillRoundedRectangle (r, 3.0f);
            if (st == excla::NoteStatus::Bypass) { g.setColour (juce::Colour (0xff3d7bd9)); g.fillEllipse (r.getCentreX() - 4, h - 34, 8, 8); }
            if (note == held) { g.setColour (col::ink); g.fillEllipse (r.getCentreX() - 3, h - 46, 6, 6); }
            if (i % 7 == 0)
            {
                g.setColour (col::ink); g.setFont (Fonts::inter (12.0f, 700));
                g.drawText ("C" + juce::String (startOctave + i / 7), juce::Rectangle<float> (r.getX(), h - 22, r.getWidth(), 16), juce::Justification::centred, false);
            }
        }
        static const int blackAfter[5] = { 0, 1, 3, 4, 5 }, blackPc[5] = { 1, 3, 6, 8, 10 };
        for (int o = 0; o < 5; ++o)
            for (int b = 0; b < 5; ++b)
            {
                const int note = base + o * 12 + blackPc[b];
                const float x = (float) (o * 7 + blackAfter[b] + 1) * kw - kw * 0.31f;
                const auto r = juce::Rectangle<float> (x, 0.0f, kw * 0.62f, h * 0.6f);
                const auto st = statusOf ? statusOf (note) : excla::NoteStatus::Legal;
                juce::DropShadow (juce::Colours::black.withAlpha (0.35f), 4, { 0, 3 }).drawForRectangle (g, r.toNearestInt());
                if (note == target) g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe2ff6a), 0, 0, col::lime, 0, r.getBottom(), false));
                else if (st == excla::NoteStatus::Illegal) g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a6e74), 0, 0, juce::Colour (0xff53575c), 0, r.getBottom(), false));
                else g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2c30), 0, 0, juce::Colour (0xff0e0f11), 0, r.getBottom(), false));
                g.fillRoundedRectangle (r, 2.5f);
                if (st == excla::NoteStatus::Bypass) { g.setColour (juce::Colour (0xff6fa8ff)); g.fillEllipse (r.getCentreX() - 3.5f, r.getBottom() - 14, 7, 7); }
                if (note == held) { g.setColour (col::lime); g.fillEllipse (r.getCentreX() - 3, r.getBottom() - 24, 6, 6); }
            }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition()) || e.mouseWasDraggedSinceMouseDown()) return;
        const int note = noteAt (e.position);
        if (note >= 0 && onEdit) onEdit (note, e.mods.isPopupMenu() || e.mods.isAltDown());
        repaint();
    }

private:
    int noteAt (juce::Point<float> p) const
    {
        const float kw = (float) getWidth() / 35.0f, h = (float) getHeight();
        const int base = (startOctave + 1) * 12;
        static const int blackAfter[5] = { 0, 1, 3, 4, 5 }, blackPc[5] = { 1, 3, 6, 8, 10 }, whitePc[7] = { 0, 2, 4, 5, 7, 9, 11 };
        if (p.y < h * 0.6f)
            for (int o = 0; o < 5; ++o)
                for (int b = 0; b < 5; ++b)
                {
                    const float x = (float) (o * 7 + blackAfter[b] + 1) * kw - kw * 0.31f;
                    if (p.x >= x && p.x <= x + kw * 0.62f) return base + o * 12 + blackPc[b];
                }
        const int i = juce::jlimit (0, 34, (int) (p.x / kw));
        return base + (i / 7) * 12 + whitePc[i % 7];
    }

    int startOctave = 1, target = -1, held = -1;
};

//==============================================================================
// Reference pitch stepper:  < 440.00 >   (drag the number, double-click to type)
class HzStepper final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (float)> onChange;
    std::function<void()> onGestureStart, onGestureEnd;

    HzStepper() { setTooltip ("Reference pitch for A4. Click the arrows, drag the number, or double-click to type."); }

    void setValue (float v) { if (std::abs (v - value) > 0.001f) { value = v; repaint(); } }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
        draw::chrome (g, r, 10.0f, false);
        g.setColour (juce::Colour (0xfffdfdfe)); g.fillRoundedRectangle (r.reduced (1.0f), 9.0f);
        g.setColour (col::ink);
        g.setFont (Fonts::inter (18.0f, 700));
        g.drawText ("<", r.withWidth (34), juce::Justification::centred, false);
        g.drawText (">", r.withTrimmedLeft (r.getWidth() - 34), juce::Justification::centred, false);
        g.setFont (Fonts::inter (20.0f, 800));
        g.drawText (juce::String (value, 2), r.reduced (34, 0), juce::Justification::centred, false);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStart = value;
        if (e.x < 34) step (e.mods.isShiftDown() ? -0.1f : -1.0f);
        else if (e.x > getWidth() - 34) step (e.mods.isShiftDown() ? 0.1f : 1.0f);
        else if (onGestureStart) onGestureStart();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mouseDownPosition.x < 34 || e.mouseDownPosition.x > (float) getWidth() - 34) return;
        const float v = juce::jlimit (415.3f, 466.16f, dragStart - (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.01f : 0.1f));
        if (onChange) onChange (v);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseDownPosition.x >= 34 && e.mouseDownPosition.x <= (float) getWidth() - 34 && onGestureEnd) onGestureEnd();
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        auto* ed = new juce::TextEditor();
        ed->setJustification (juce::Justification::centred);
        ed->setFont (Fonts::inter (17.0f, 700));
        ed->setText (juce::String (value, 2), false);
        ed->selectAll();
        const juce::Component::SafePointer<HzStepper> safeThis (this);
        auto finish = [this, ed, safeThis] (bool apply)
        {
            if (apply && ed->getText().containsAnyOf ("0123456789"))
            {
                if (onGestureStart) onGestureStart();
                if (onChange) onChange (juce::jlimit (415.3f, 466.16f, ed->getText().getFloatValue()));
                if (onGestureEnd) onGestureEnd();
            }
            juce::MessageManager::callAsync ([safeThis] { if (auto* self = safeThis.getComponent()) self->textEditor.reset(); });
        };
        ed->onReturnKey = [finish] { finish (true); };
        ed->onFocusLost = [finish] { finish (true); };
        ed->onEscapeKey = [finish] { finish (false); };
        textEditor.reset (ed);
        addAndMakeVisible (ed);
        ed->setBounds (getLocalBounds().reduced (34, 6));
        ed->grabKeyboardFocus();
    }

private:
    void step (float d)
    {
        if (onGestureStart) onGestureStart();
        if (onChange) onChange (juce::jlimit (415.3f, 466.16f, std::round ((value + d) * 100.0f) / 100.0f));
        if (onGestureEnd) onGestureEnd();
    }

    float value = 440.0f, dragStart = 440.0f;
    std::unique_ptr<juce::TextEditor> textEditor;
};

//==============================================================================
class InfoOverlay final : public juce::Component
{
public:
    InfoOverlay() { setInterceptsMouseClicks (true, false); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.45f));
        const auto card = getLocalBounds().toFloat().withSizeKeepingCentre (640, 520);
        draw::panel (g, card, 18.0f);
        auto r = card.reduced (34, 28);
        g.setColour (col::ink);
        g.setFont (Fonts::mont (30.0f, 800)); g.drawText ("EXCLA TUNE", r.removeFromTop (38), juce::Justification::centredLeft, false);
        g.setFont (Fonts::inter (12.0f, 600, 0.2f)); g.setColour (col::inkMuted);
        g.drawText (juce::String (juce::CharPointer_UTF8 ("REAL-TIME PITCH CORRECTION  \xc2\xb7  EXCLA AUDIO  \xc2\xb7  v" JucePlugin_VersionString)),
                    r.removeFromTop (24), juce::Justification::centredLeft, false);
        r.removeFromTop (12);
        const char* lines[] = {
            "SPEED  How fast a note is pulled into tune. Low = hard, robotic snap. High = natural.",
            "NOTE TRANSITION  How fast it moves to the next note. Low = stepped, high = smooth slides.",
            "TOLERANCE  Leave notes alone if they are within these cents, or shorter than this time.",
            "CORRECTION AMOUNT  How far notes are pulled toward the target (100% = all the way).",
            "VIBRATO  When on, keeps the singer's vibrato and scales it (0-200%).",
            "FORMANT PRESERVE  Keeps the natural tone of the voice when the pitch moves.",
            "VOICE TYPE  Limits detection to the singer's range for steadier tracking.",
            "KEYBOARD  Click a key to stop correcting to it. Right-click to bypass it.",
            "MIDI  Turn on Target Pitch and send MIDI notes to set the exact target.",
            "SEND TO ALL / RECEIVE  Share this scale with every EXCLA TUNE set to Receive.",
        };
        for (auto* l : lines)
        {
            const juce::String s { juce::CharPointer_UTF8 (l) };
            const auto head = s.upToFirstOccurrenceOf ("  ", false, false), body = s.fromFirstOccurrenceOf ("  ", false, false);
            auto row = r.removeFromTop (36);
            g.setColour (col::ink); g.setFont (Fonts::inter (12.0f, 800));
            g.drawText (head, row.removeFromLeft (170), juce::Justification::topLeft, false);
            g.setFont (Fonts::inter (13.0f, 500)); g.setColour (col::inkSoft);
            g.drawFittedText (body, row.toNearestInt(), juce::Justification::topLeft, 2);
        }
        g.setFont (Fonts::inter (11.0f, 600)); g.setColour (col::inkMuted);
        g.drawText ("Click anywhere to close", r, juce::Justification::bottomRight, false);
    }
    void mouseUp (const juce::MouseEvent&) override { setVisible (false); }
};
} // namespace ui
