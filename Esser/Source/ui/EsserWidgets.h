// EXCLA ESSER interface components (shared EXCLA controls come from Shared/ExclaWidgets.h).
#pragma once

#include "ExclaWidgets.h"
#include "../dsp/EsserEngine.h"

namespace ui
{
//==============================================================================
// Rounded segmented switch (Split | Broadband). Segments can draw an icon instead of text,
// and an optional trailing ▼ segment opens a menu.
class SegmentedControl final : public juce::Component, public juce::SettableTooltipClient
{
public:
    using IconPainter = std::function<void (juce::Graphics&, juce::Rectangle<float>, bool selected)>;

    std::function<void (int)> onSelect;
    std::function<void()> onMenu;

    explicit SegmentedControl (juce::StringArray segmentLabels, float fontPx = 17.0f, float menuSegmentWidth = 0.0f)
        : labels (std::move (segmentLabels)), px (fontPx), menuW (menuSegmentWidth) {}

    void setIcons (std::vector<IconPainter> painters) { icons = std::move (painters); repaint(); }
    void setSelected (int i) { if (i != selected) { selected = i; repaint(); } }
    int getSelected() const noexcept { return selected; }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float radius = 12.0f;
        juce::Path outline; outline.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colours::black.withAlpha (0.08f), 4, { 0, 2 }).drawForPath (g, outline);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffeef0f2), 0, r.getBottom(), false));
        g.fillPath (outline);
        g.setColour (col::border); g.strokePath (outline, juce::PathStrokeType (1.0f));

        for (int i = 0; i < labels.size(); ++i)
        {
            const auto seg = segmentBounds (i);
            const bool sel = i == selected;
            if (sel)
            {
                const auto lit = seg.reduced (2.0f);
                juce::Path p; p.addRoundedRectangle (lit, radius - 2.0f);
                juce::DropShadow (col::lime.withAlpha (0.45f), 8, { 0, 2 }).drawForPath (g, p);
                draw::chrome (g, lit, radius - 2.0f, true, false, false);
            }
            else if (i > 0 && i - 1 != selected)
            {
                g.setColour (col::divider);
                g.fillRect (seg.getX(), seg.getY() + 10.0f, 1.0f, seg.getHeight() - 20.0f);
            }
            if (i < (int) icons.size() && icons[(size_t) i]) icons[(size_t) i] (g, seg, sel);
            else draw::text (g, labels[i], seg, Fonts::inter (px, sel ? 700 : 600), col::ink);
        }
        if (menuW > 0.0f)
        {
            const auto m = menuBounds();
            g.setColour (col::divider); g.fillRect (m.getX(), m.getY() + 10.0f, 1.0f, m.getHeight() - 20.0f);
            juce::Path tri; const float cx = m.getCentreX(), cy = m.getCentreY();
            tri.addTriangle (cx - 7, cy - 4, cx + 7, cy - 4, cx, cy + 5);
            g.setColour (col::ink); g.fillPath (tri);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (menuW > 0.0f && menuBounds().contains (e.position)) { if (onMenu) onMenu(); return; }
        for (int i = 0; i < labels.size(); ++i)
            if (segmentBounds (i).contains (e.position)) { if (onSelect) onSelect (i); return; }
    }

private:
    juce::Rectangle<float> segmentBounds (int i) const
    {
        const auto r = getLocalBounds().toFloat();
        const float w = (r.getWidth() - menuW) / (float) labels.size();
        return { r.getX() + w * (float) i, r.getY(), w, r.getHeight() };
    }
    juce::Rectangle<float> menuBounds() const { const auto r = getLocalBounds().toFloat(); return r.withLeft (r.getRight() - menuW); }

    juce::StringArray labels;
    std::vector<IconPainter> icons;
    float px, menuW;
    int selected = 0;
};

//==============================================================================
// Frequency box with ▲▼: drag the number, click the arrows (shift = fine), double-click to type.
class FreqStepper final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (float)> onChange;
    std::function<void()> onGestureStart, onGestureEnd;

    FreqStepper() { setTooltip ("Sidechain frequency. Drag the number or use the arrows (shift for fine steps). Double-click to type, e.g. 6.2k"); }

    void setValue (float hz) { if (std::abs (hz - value) > 0.01f) { value = hz; repaint(); } }

    static juce::String format (float hz)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        juce::Path p; p.addRoundedRectangle (r, 12.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.08f), 4, { 0, 2 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffeef0f2), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
        const auto arrows = r.withLeft (r.getRight() - kArrowW);
        g.setColour (col::divider); g.fillRect (arrows.getX(), r.getY() + 10.0f, 1.0f, r.getHeight() - 20.0f);
        const float cx = arrows.getCentreX(), cy = arrows.getCentreY();
        juce::Path up, dn;
        up.addTriangle (cx - 7, cy - 5, cx + 7, cy - 5, cx, cy - 14);
        dn.addTriangle (cx - 7, cy + 5, cx + 7, cy + 5, cx, cy + 14);
        g.setColour (col::ink); g.fillPath (up); g.fillPath (dn);
        if (editor == nullptr)
            draw::text (g, format (value), r.withRight (arrows.getX()), Fonts::inter (25.0f, 600), col::ink);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStart = value;
        if (e.position.x > (float) getWidth() - kArrowW)
        {
            const float semis = e.mods.isShiftDown() ? 0.25f : 1.0f;
            step (e.position.y < (float) getHeight() * 0.5f ? semis : -semis);
            return;
        }
        if (onGestureStart) onGestureStart();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mouseDownPosition.x > (float) getWidth() - kArrowW) return;
        const float octaves = -(float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 600.0f : 150.0f);
        if (onChange) onChange (juce::jlimit (1000.0f, 16000.0f, dragStart * std::pow (2.0f, octaves)));
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseDownPosition.x <= (float) getWidth() - kArrowW && onGestureEnd) onGestureEnd();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.position.x > (float) getWidth() - kArrowW) return;
        auto* ed = new juce::TextEditor();
        ed->setJustification (juce::Justification::centred);
        ed->setFont (Fonts::inter (20.0f, 600));
        ed->setText (format (value), false);
        ed->selectAll();
        const juce::Component::SafePointer<FreqStepper> safeThis (this);
        auto finish = [this, ed, safeThis] (bool apply)
        {
            if (apply)
            {
                const auto t = ed->getText().trim().toLowerCase();
                float v = t.retainCharacters ("0123456789.").getFloatValue();
                if (t.containsChar ('k') || v < 100.0f) v *= 1000.0f;
                if (v > 0.0f)
                {
                    if (onGestureStart) onGestureStart();
                    if (onChange) onChange (juce::jlimit (1000.0f, 16000.0f, v));
                    if (onGestureEnd) onGestureEnd();
                }
            }
            juce::MessageManager::callAsync ([safeThis] { if (auto* self = safeThis.getComponent()) { self->editor.reset(); self->repaint(); } });
        };
        ed->onReturnKey = [finish] { finish (true); };
        ed->onFocusLost = [finish] { finish (true); };
        ed->onEscapeKey = [finish] { finish (false); };
        editor.reset (ed);
        addAndMakeVisible (ed);
        ed->setBounds (getLocalBounds().withTrimmedRight ((int) kArrowW).reduced (8, 12));
        ed->grabKeyboardFocus();
        repaint();
    }

private:
    static constexpr float kArrowW = 54.0f;

    void step (float semis)
    {
        if (onGestureStart) onGestureStart();
        if (onChange) onChange (juce::jlimit (1000.0f, 16000.0f, value * std::pow (2.0f, semis / 12.0f)));
        if (onGestureEnd) onGestureEnd();
    }

    float value = 5506.0f, dragStart = 5506.0f;
    std::unique_ptr<juce::TextEditor> editor;
};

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
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 6, { 0, 2 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffe9ebee), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
        g.setColour (col::divider);
        g.fillRect (r.getX() + kSide, r.getY() + 8.0f, 1.0f, r.getHeight() - 16.0f);
        g.fillRect (r.getRight() - kSide, r.getY() + 8.0f, 1.0f, r.getHeight() - 16.0f);
        chevron (g, { r.getX() + kSide * 0.5f, r.getCentreY() }, -1);
        chevron (g, { r.getRight() - kSide * 0.5f, r.getCentreY() }, 1);
        const int idx = currentIndex ? currentIndex() : 0;
        const auto mid = r.reduced (kSide, 0);
        draw::text (g, names[idx], mid.withTrimmedRight (34.0f).withTrimmedLeft (16.0f), Fonts::inter (20.0f, 600), col::ink);
        juce::Path tri; const float cx = mid.getRight() - 24.0f, cy = r.getCentreY();
        tri.addTriangle (cx - 8, cy - 5, cx + 8, cy - 5, cx, cy + 6);
        g.setColour (col::ink); g.fillPath (tri);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int idx = currentIndex ? currentIndex() : 0, n = names.size();
        if (e.position.x < kSide) { if (onChoose) onChoose ((idx + n - 1) % n); return; }
        if (e.position.x > (float) getWidth() - kSide) { if (onChoose) onChoose ((idx + 1) % n); return; }
        juce::PopupMenu m;
        for (int i = 0; i < n; ++i) m.addItem (names[i], true, i == idx, [this, i] { if (onChoose) onChoose (i); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()));
    }

private:
    static constexpr float kSide = 46.0f;
    static void chevron (juce::Graphics& g, juce::Point<float> c, int dir)
    {
        juce::Path p; p.startNewSubPath (c.x - 4.0f * (float) dir, c.y - 9.0f); p.lineTo (c.x + 4.0f * (float) dir, c.y); p.lineTo (c.x - 4.0f * (float) dir, c.y + 9.0f);
        g.setColour (col::ink); g.strokePath (p, { 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
};

//==============================================================================
// Power button: lime when the plugin is active, grey when bypassed.
class PowerButton final : public juce::Button
{
public:
    PowerButton() : juce::Button ("Power") { setClickingTogglesState (true); setTooltip ("Power: switch EXCLA ESSER on or off (bypass)"); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        if (on) { juce::Path p; p.addRoundedRectangle (r, 12.0f); juce::DropShadow (col::lime.withAlpha (0.55f), 10, { 0, 2 }).drawForPath (g, p); }
        draw::chrome (g, r, 12.0f, on, down);
        if (over && ! on) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (r, 12.0f); }
        const auto c = r.getCentre();
        const float rad = r.getHeight() * 0.24f;
        juce::Path arc; arc.addCentredArc (c.x, c.y + 1.0f, rad, rad, 0, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
        g.setColour (on ? col::ink : juce::Colour (0xff8a9097));
        g.strokePath (arc, { 3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.drawLine (c.x, c.y - rad - 3.0f, c.x, c.y - 2.0f, 3.2f);
    }
};

//==============================================================================
// Spectrum of the input with the sidechain band highlighted, and live gain reduction.
class Analyzer final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (float)> onFrequency;
    std::function<void()> onGestureStart, onGestureEnd;

    Analyzer() : fft (kOrder)
    {
        setTooltip ("Input spectrum. The lime region is what the sidechain listens to. Drag to move the frequency.");
        for (int i = 0; i < kSize; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (kSize - 1));
        smoothed.fill (-200.0f);
    }

    // called by the editor's timer with fresh input samples
    void push (const float* data, int n)
    {
        for (int i = 0; i < n; ++i) { ring[(size_t) ringPos] = data[i]; ringPos = (ringPos + 1) % kSize; }
        fresh += n;
    }

    void setSampleRate (double sr) { if (sr > 0.0) binHz = (float) (sr / kSize); }

    void setState (float hz, bool bp, bool steep, float grDb, bool active)
    {
        freq = hz; bandpass = bp; steepSlope = steep;
        gr = grDb; enabled = active;
    }

    void update()
    {
        if (fresh > 0)
        {
            fresh = 0;
            for (int i = 0; i < kSize; ++i) fftData[(size_t) i] = ring[(size_t) ((ringPos + i) % kSize)] * window[(size_t) i];
            std::fill (fftData.begin() + kSize, fftData.end(), 0.0f);
            fft.performFrequencyOnlyForwardTransform (fftData.data(), true);
            const float norm = 4.0f / (float) kSize; // Hann coherent gain 0.5, one-sided
            for (int b = 0; b < kSize / 2; ++b)
            {
                const float db = juce::Decibels::gainToDecibels (fftData[(size_t) b] * norm, -200.0f);
                smoothed[(size_t) b] = db > smoothed[(size_t) b] ? db : smoothed[(size_t) b] - 1.2f;
            }
        }
        else
            for (auto& v : smoothed) v -= 1.2f;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        juce::Path frame; frame.addRoundedRectangle (r, 18.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0c0e), 0, 0, juce::Colour (0xff17191c), 0, r.getBottom(), false));
        g.fillPath (frame);
        g.saveState();
        g.reduceClipRegion (frame);

        const float W = r.getWidth(), H = r.getHeight();

        // band shading
        const auto [loHz, hiHz] = bandEdges();
        const float bx0 = freqToX (loHz, W), bx1 = hiHz >= 20000.0f ? W : freqToX (hiHz, W);
        const float act = juce::jlimit (0.0f, 1.0f, gr / 6.0f);
        g.setColour (col::lime.withAlpha (0.10f + 0.10f * act));
        g.fillRect (bx0, 0.0f, bx1 - bx0, H);

        // spectrum path
        juce::Path spec; spec.startNewSubPath (0, H);
        for (float x = 0; x <= W; x += 2.0f)
        {
            const float f0 = xToFreq (x - 1.0f, W), f1 = xToFreq (x + 1.0f, W);
            float db = -200.0f;
            const int b0 = juce::jlimit (1, kSize / 2 - 1, (int) (f0 / binHz)), b1 = juce::jlimit (b0, kSize / 2 - 1, (int) (f1 / binHz));
            for (int b = b0; b <= b1; ++b) db = std::max (db, smoothed[(size_t) b]);
            db += 3.0f * std::log2 (juce::jmax (20.0f, 0.5f * (f0 + f1)) / 1000.0f); // +3 dB/oct tilt so highs read like the ear hears them
            const float y = juce::jmap (juce::jlimit (kBottomDb, kTopDb, db), kBottomDb, kTopDb, H, H * 0.06f);
            spec.lineTo (x, y);
        }
        spec.lineTo (W, H); spec.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4e54), 0, 0, juce::Colour (0xff2a2d31), 0, H, false));
        g.fillPath (spec);
        // lime where the sidechain listens, fading with its filter response
        juce::ColourGradient limeFill (col::lime.withAlpha (0.0f), 0, 0, col::lime.withAlpha (0.0f), W, 0, false);
        for (float x = 0; x <= W; x += W / 60.0f)
        {
            const double resp = excla::esser::Engine::sidechainResponse (xToFreq (x, W), freq, bandpass, steepSlope);
            const float a = (float) juce::jlimit (0.0, 1.0, 1.0 + juce::Decibels::gainToDecibels (resp, -60.0) / 30.0);
            limeFill.addColour (juce::jlimit (0.0, 1.0, (double) (x / W)), col::lime.withAlpha (0.95f * a * a));
        }
        g.setGradientFill (limeFill);
        g.fillPath (spec);

        // band edges
        g.setColour (col::lime.withAlpha (0.75f + 0.25f * act));
        g.fillRect (bx0 - 1.0f, 0.0f, 2.5f, H);
        if (hiHz < 20000.0f) g.fillRect (bx1 - 1.0f, 0.0f, 2.5f, H);

        // gain reduction readout
        if (enabled)
        {
            const auto box = juce::Rectangle<float> (W - 138.0f, 12.0f, 124.0f, 28.0f);
            g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (box, 8.0f);
            draw::text (g, "GR", box.withWidth (36.0f), Fonts::inter (12.0f, 700, 0.1f), juce::Colour (0xff8a9097));
            draw::text (g, (gr > 0.05f ? "-" : "") + juce::String (gr, 1) + " dB", box.withTrimmedLeft (30.0f), Fonts::inter (16.0f, 700),
                        gr > 0.05f ? col::glow : juce::Colour (0xffc9cdd2));
        }
        g.restoreState();
        juce::Path inner; inner.addRoundedRectangle (r.reduced (0.5f), 18.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.strokePath (inner, juce::PathStrokeType (1.0f));
    }

    void mouseDown (const juce::MouseEvent& e) override { if (onGestureStart) onGestureStart(); mouseDrag (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (onFrequency) onFrequency (juce::jlimit (1000.0f, 16000.0f, xToFreq (e.position.x, (float) getWidth())));
    }
    void mouseUp (const juce::MouseEvent&) override { if (onGestureEnd) onGestureEnd(); }

    static float xToFreq (float x, float w) { return 40.0f * std::pow (500.0f, juce::jlimit (0.0f, 1.0f, x / w)); }
    static float freqToX (float f, float w) { return w * std::log (f / 40.0f) / std::log (500.0f); }

private:
    static constexpr int kOrder = 12, kSize = 1 << kOrder;
    static constexpr float kTopDb = -12.0f, kBottomDb = -100.0f;

    std::pair<float, float> bandEdges() const
    {
        if (bandpass) return { freq / 1.41421356f, freq * 1.41421356f };
        return { freq, 20000.0f };
    }

    juce::dsp::FFT fft;
    std::array<float, kSize> window {}, ring {};
    std::array<float, kSize * 2> fftData {};
    std::array<float, kSize / 2> smoothed {};
    int ringPos = 0, fresh = 0;
    float binHz = 48000.0f / (float) kSize;
    float freq = 5506.0f, gr = 0.0f;
    bool bandpass = false, steepSlope = true, enabled = true;
};

//==============================================================================
// Sidechain filter shape on a 0-20 kHz scale (drag to move the frequency).
class FilterDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (float)> onFrequency;
    std::function<void()> onGestureStart, onGestureEnd;

    FilterDisplay() { setTooltip ("Sidechain filter. Drag to move the frequency."); }

    void setState (float hz, bool bp, bool steep)
    {
        if (std::abs (hz - freq) > 0.01f || bp != bandpass || steep != steepSlope) { freq = hz; bandpass = bp; steepSlope = steep; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const float x0 = kPad, x1 = (float) getWidth() - kPad, base = kBase, top = kBase - 40.0f;
        juce::Path fill; fill.startNewSubPath (x0, base);
        juce::Path edge;
        bool started = false;
        for (float x = x0; x <= x1; x += 1.0f)
        {
            const float f = juce::jmax (1.0f, (x - x0) / (x1 - x0) * 20000.0f);
            const double resp = excla::esser::Engine::sidechainResponse (f, freq, bandpass, steepSlope);
            const float h = (float) juce::jlimit (0.0, 1.0, 1.0 + juce::Decibels::gainToDecibels (resp, -60.0) / 24.0);
            const float y = base - h * (base - top);
            fill.lineTo (x, y);
            if (h > 0.001f) { if (! started) { edge.startNewSubPath (x, base); started = true; } edge.lineTo (x, y); }
        }
        fill.lineTo (x1, base); fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col::limeHi, 0, top, col::lime.withAlpha (0.85f), 0, base, false));
        g.fillPath (fill);
        g.setColour (col::limeEdge); g.strokePath (edge, juce::PathStrokeType (2.0f));

        g.setColour (col::ink);
        g.fillRect (x0, base, x1 - x0, 2.0f);
        for (int k = 0; k <= 5; ++k)
        {
            const float x = x0 + (x1 - x0) * (float) k / 5.0f;
            g.fillRect (x - 1.0f, base, 2.0f, 9.0f);
            const juce::String t = k == 0 ? "0" : juce::String (k * 4) + "k";
            draw::text (g, t, { x - 30.0f, base + 14.0f, 60.0f, 24.0f }, Fonts::inter (17.0f, 500), col::ink);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { if (onGestureStart) onGestureStart(); mouseDrag (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float x0 = kPad, x1 = (float) getWidth() - kPad;
        if (onFrequency) onFrequency (juce::jlimit (1000.0f, 16000.0f, (e.position.x - x0) / (x1 - x0) * 20000.0f));
    }
    void mouseUp (const juce::MouseEvent&) override { if (onGestureEnd) onGestureEnd(); }

    static constexpr float kPad = 14.0f, kBase = 51.0f;

private:
    float freq = 5506.0f;
    bool bandpass = false, steepSlope = true;
};

//==============================================================================
// Level meter tube on the 0 / -3 / -6 / -12 / -18 / -24 / -30 scale of the design.
namespace meterScale
{
    // dB -> y (canvas) through the design's tick positions
    inline float yFor (float db)
    {
        static const float d[] = { 0, -3, -6, -12, -18, -24, -30 };
        static const float y[] = { 219.0f, 277.0f, 337.5f, 412.5f, 489.0f, 564.0f, 641.0f };
        if (db >= 0.0f) return y[0] - juce::jmin (db, 1.0f) * 16.0f;
        for (int i = 0; i < 6; ++i)
            if (db >= d[i + 1]) return juce::jmap (db, d[i], d[i + 1], y[i], y[i + 1]);
        return 641.0f + (-30.0f - db) * 12.8f;
    }
}

class BarMeter final : public juce::Component
{
public:
    void setLevel (float linearPeak)
    {
        const float db = juce::Decibels::gainToDecibels (linearPeak, -100.0f);
        display = juce::jmax (db, display - 1.5f);
        const float y = juce::jlimit (top() + 4.0f, bottom(), meterScale::yFor (display));
        if (std::abs (y - shownY) > 0.4f) { shownY = y; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const float radius = r.getWidth() * 0.5f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc8ccd1), 0, 0, juce::Colour (0xfff7f8f9), r.getWidth(), 0, false));
        g.fillRoundedRectangle (r, radius);
        const auto tube = r.reduced (3.5f);
        g.setColour (juce::Colour (0xff141619)); g.fillRoundedRectangle (tube, tube.getWidth() * 0.5f);
        const float fillTop = shownY - (float) getY(); // shownY is in canvas coordinates
        if (fillTop < tube.getBottom() - 2.0f)
        {
            const auto bar = juce::Rectangle<float> (tube.getX() + 3.0f, fillTop, tube.getWidth() - 6.0f, tube.getBottom() - 3.0f - fillTop);
            g.setGradientFill (juce::ColourGradient (col::limeHi, 0, bar.getY(), col::limeLo, 0, bar.getBottom(), false));
            g.fillRoundedRectangle (bar, bar.getWidth() * 0.5f);
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * 0.35f).translated (2.0f, 0), bar.getWidth() * 0.2f);
        }
    }

private:
    float top() const { return (float) getY(); }
    float bottom() const { return (float) getBottom(); }
    float display = -100.0f, shownY = 10000.0f;
};

//==============================================================================
class EsserGuide final : public juce::Component
{
public:
    EsserGuide() { setInterceptsMouseClicks (true, false); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.45f));
        const auto card = getLocalBounds().toFloat().withSizeKeepingCentre (660, 540);
        draw::panel (g, card, 18.0f);
        auto r = card.reduced (34, 28);
        draw::textAt (g, "EXCLA ESSER", r.getX(), r.getY() + 30.0f, Fonts::display (30.0f), col::ink);
        r.removeFromTop (42);
        g.setFont (Fonts::inter (12.0f, 600, 0.2f)); g.setColour (col::inkMuted);
        g.drawText (juce::String (juce::CharPointer_UTF8 ("DE-ESSER  \xc2\xb7  EXCLA AUDIO  \xc2\xb7  v" JucePlugin_VersionString)),
                    r.removeFromTop (22), juce::Justification::centredLeft, false);
        r.removeFromTop (12);
        const char* lines[] = {
            "THRESHOLD  How loud an ess must be before it is touched. It only acts when the ess also stands out from the voice.",
            "ATTEN  The most the esses can be turned down.",
            "OUTPUT  Overall level after de-essing.",
            "FREQUENCY  Where the sidechain listens. Male esses around 4-5 kHz, female 6-7 kHz, shh 3-5 kHz.",
            "AUDIO  Split dips only the ess band, only during the ess. Broadband turns the whole signal down during it.",
            "SIDECHAIN  Highpass listens to everything above the frequency, bandpass to a band around it. The menu sets the slope.",
            "MONITOR  S-Chain lets you hear what the sidechain hears, to find the esses.",
            "GR  How much the esses are being turned down right now.",
            "POWER  Switches the plugin on or off (bypass).",
        };
        for (auto* l : lines)
        {
            const juce::String s { juce::CharPointer_UTF8 (l) };
            const auto head = s.upToFirstOccurrenceOf ("  ", false, false), body = s.fromFirstOccurrenceOf ("  ", false, false);
            auto row = r.removeFromTop (42);
            g.setColour (col::ink); g.setFont (Fonts::inter (12.0f, 800));
            g.drawText (head, row.removeFromLeft (120), juce::Justification::topLeft, false);
            g.setFont (Fonts::inter (13.0f, 500)); g.setColour (col::inkSoft);
            g.drawFittedText (body, row.toNearestInt(), juce::Justification::topLeft, 2);
        }
        g.setFont (Fonts::inter (11.0f, 600)); g.setColour (col::inkMuted);
        g.drawText ("Click anywhere to close", r, juce::Justification::bottomRight, false);
    }
    void mouseUp (const juce::MouseEvent&) override { setVisible (false); }
};
} // namespace ui
