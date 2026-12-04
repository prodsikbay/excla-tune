// EXCLA AUDIO shared controls, used by every EXCLA plugin.
#pragma once

#include "ExclaTheme.h"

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
    std::function<double (const juce::String&)> parse; // optional: turn typed text into a value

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
        else if (t.containsAnyOf ("0123456789")) slider.setValue (parse ? parse (t) : t.getDoubleValue(), juce::sendNotificationSync);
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
    enum class Icon { Info, Menu, OctaveDown, OctaveUp, Gear };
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
        if (icon == Icon::Gear)
        {
            // chrome square with a gear
            draw::chrome (g, r.reduced (1.0f), 12.0f, false, down);
            if (over) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (r.reduced (1.0f), 12.0f); }
            const auto c = r.getCentre();
            const float ro = juce::jmin (r.getWidth(), r.getHeight()) * 0.25f, ri = ro * 0.72f;
            juce::Path gear;
            for (int k = 0; k < 8; ++k)
            {
                const float a = (float) k * juce::MathConstants<float>::twoPi / 8.0f;
                juce::Path tooth; tooth.addRoundedRectangle (-ro * 0.2f, -ro * 1.18f, ro * 0.4f, ro * 0.5f, ro * 0.08f);
                gear.addPath (tooth, juce::AffineTransform::rotation (a).translated (c.x, c.y));
            }
            gear.addEllipse (c.x - ri * 1.18f, c.y - ri * 1.18f, ri * 2.36f, ri * 2.36f);
            g.setColour (col::ink); g.fillPath (gear);
            g.setColour (juce::Colour (0xfff2f3f5)); g.fillEllipse (c.x - ri * 0.5f, c.y - ri * 0.5f, ri, ri);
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
} // namespace ui
