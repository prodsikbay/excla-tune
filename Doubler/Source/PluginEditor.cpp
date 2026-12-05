#include "PluginEditor.h"
#include <complex>

using namespace ui;
using Graph = ExclaDoublerEditor::Graph;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    const juce::Colour voiceColour[2] { col::lime, juce::Colour (0xffe8f8a8) };
    const juce::Colour panelTop { 0xff26282b }, panelBottom { 0xff17181a };

    juce::Font labelFont() { return Fonts::inter (18.5f, 800); }
    juce::Font headFont()  { return Fonts::inter (20.0f, 800); }
    juce::Font scaleFont() { return Fonts::inter (17.5f, 700); }
    juce::Font graphFont() { return Fonts::inter (17.5f, 600); }

    kit::KnobLook knobLook (bool bipolar)
    {
        kit::KnobLook l;
        l.brushed = false;
        l.fromCentre = bipolar;
        l.discScale = 0.74f;
        l.ringScale = 0.92f;
        l.pointerFrom = 0.48f;
        l.pointerTo = 0.86f;
        l.pointerWidth = 3.4f;
        l.arcWidth = 6.0f;
        l.track = juce::Colour (0xffd9dcdf);
        return l;
    }

    // spatial view: gain <-> distance from the centre (0 dB sits at 0.87 of the arc)
    float gainToRadius (float g)
    {
        if (g <= excla::doubler::Tuning::kOffDb) return 0.04f;
        return g <= 0.0f ? 0.87f * (g + 48.0f) / 48.0f : 0.87f + 0.23f * g / 12.0f;
    }
    float radiusToGain (float r)
    {
        return juce::jlimit (-48.0f, 12.0f, r <= 0.87f ? r / 0.87f * 48.0f - 48.0f : (r - 0.87f) / 0.23f * 12.0f);
    }

    // voice EQ magnitude (analog prototypes of the engine's shelves and cuts)
    float shelfDb (bool low, float f, float f0, float gainDb)
    {
        using C = std::complex<double>;
        const C s (0.0, (double) f / (double) f0);
        const double q = 0.707;
        if (gainDb <= excla::doubler::Tuning::kCutDb)
        {
            const C h = low ? (s * s) / (s * s + s / q + 1.0) : 1.0 / (s * s + s / q + 1.0);
            return (float) (20.0 * std::log10 (std::abs (h) + 1.0e-9));
        }
        const double A = std::pow (10.0, gainDb / 40.0), k = std::sqrt (A) / q;
        const C h = low ? A * (s * s + k * s + A) / (A * s * s + k * s + 1.0)
                        : A * (A * s * s + k * s + 1.0) / (s * s + k * s + A);
        return (float) (20.0 * std::log10 (std::abs (h)));
    }

    void dot (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, bool enabled, bool glow)
    {
        if (! enabled)
        {
            g.setColour (colour.withAlpha (0.55f));
            g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 2.0f);
            return;
        }
        if (glow)
            for (int k = 2; k >= 1; --k)
            {
                const float rr = r + 2.5f * (float) k;
                g.setColour (colour.withAlpha (0.09f));
                g.fillEllipse (c.x - rr, c.y - rr, 2 * rr, 2 * rr);
            }
        g.setGradientFill (juce::ColourGradient (colour.brighter (0.35f), c.x - r * 0.4f, c.y - r * 0.5f, colour.darker (0.08f), c.x + r, c.y + r, true));
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.6f, r * 0.55f, r * 0.38f);
    }

    void triangleIcon (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        juce::Path p; p.addTriangle (c.x - 10.0f, c.y - 7.0f, c.x + 10.0f, c.y - 7.0f, c.x, c.y + 9.0f);
        g.setColour (col::ink); g.fillPath (p);
    }

    std::function<void (juce::Graphics&, juce::Rectangle<float>, bool)> letterIcon (const juce::String& letter)
    {
        return [letter] (juce::Graphics& g, juce::Rectangle<float> r, bool lit)
        {
            if (lit)
            {
                g.setColour (col::lime.withAlpha (0.35f)); g.drawEllipse (r.reduced (1.5f), 4.0f);
                g.setColour (col::lime); g.drawEllipse (r.reduced (2.0f), 2.2f);
            }
            draw::text (g, letter, r, Fonts::inter (20.0f, 800), lit ? col::ink : juce::Colour (0xff9aa0a6));
        };
    }

    //==============================================================================
    class SpatialGraph final : public Graph
    {
    public:
        explicit SpatialGraph (ExclaDoublerProcessor& p) : Graph (p) {}

    private:
        static constexpr float cx = 252.0f, cy = 249.0f, rx = 220.0f, ry = 200.0f;
        juce::String title() const override { return "SPATIAL"; }

        juce::Point<float> at (float pan, float radius) const
        {
            const float a = juce::jlimit (-1.0f, 1.0f, pan * 0.01f) * kPi * 0.5f;
            return { cx + std::sin (a) * rx * radius, cy - std::cos (a) * ry * radius };
        }
        std::vector<juce::RangedAudioParameter*> watched() const override
        {
            std::vector<juce::RangedAudioParameter*> w { &P (DbIDs::direct), &P (DbIDs::dGain), &P (DbIDs::dPan) };
            for (int k = 0; k < 2; ++k)
                for (auto* id : { DbIDs::on, DbIDs::gain, DbIDs::pan }) w.push_back (&P (DbIDs::v (k, id)));
            return w;
        }
        std::vector<Handle> handles() const override
        {
            std::vector<Handle> h;
            // voices first so they win over the direct dot when they overlap
            for (int k = 1; k >= 0; --k)
            {
                auto& pan = P (DbIDs::v (k, DbIDs::pan)); auto& gain = P (DbIDs::v (k, DbIDs::gain));
                h.push_back ({ at (plainOf (pan), gainToRadius (plainOf (gain))), &pan, &gain, &P (DbIDs::v (k, DbIDs::on)) });
            }
            auto& pan = P (DbIDs::dPan); auto& gain = P (DbIDs::dGain);
            h.push_back ({ at (plainOf (pan), gainToRadius (plainOf (gain))), &pan, &gain, &P (DbIDs::direct) });
            return h;
        }
        void dragTo (int index, juce::Point<float> p, juce::Point<float>, juce::Point<float>) override
        {
            const auto h = handles()[(size_t) index];
            const float nx = (p.x - cx) / rx, ny = juce::jmax (0.0f, (cy - p.y) / ry);
            const float a = std::atan2 (nx, ny);
            setPlain (*h.x, juce::jlimit (-100.0f, 100.0f, std::round (a / (kPi * 0.5f) * 100.0f)));
            setPlain (*h.y, radiusToGain (std::sqrt (nx * nx + ny * ny)));
        }
        void paintContent (juce::Graphics& g) override
        {
            auto arc = [] (float k)
            {
                juce::Path p;
                p.addCentredArc (cx, cy, rx * k, ry * k, 0.0f, -kPi * 0.5f, kPi * 0.5f, true);
                return p;
            };
            juce::Path half = arc (1.0f); half.closeSubPath();
            g.setColour (col::lime.withAlpha (0.07f)); g.fillPath (half);
            {
                juce::Path band = arc (1.0f);
                band.addCentredArc (cx, cy, rx * 0.77f, ry * 0.77f, 0.0f, kPi * 0.5f, -kPi * 0.5f, false);
                band.closeSubPath();
                g.setColour (col::lime.withAlpha (0.06f)); g.fillPath (band);
            }
            // sectors between each voice and its side of the horizon
            for (int k = 0; k < 2; ++k)
            {
                if (plainOf (P (DbIDs::v (k, DbIDs::on))) < 0.5f) continue;
                const float pan = plainOf (P (DbIDs::v (k, DbIDs::pan)));
                if (std::abs (pan) < 1.0f) continue;
                const float a = pan * 0.01f * kPi * 0.5f, edge = pan > 0 ? kPi * 0.5f : -kPi * 0.5f;
                juce::Path sec; sec.startNewSubPath (cx, cy);
                sec.addCentredArc (cx, cy, rx, ry, 0.0f, juce::jmin (a, edge), juce::jmax (a, edge), false);
                sec.closeSubPath();
                g.setColour (col::lime.withAlpha (0.07f)); g.fillPath (sec);
            }
            g.setColour (col::lime.withAlpha (0.38f));
            for (float k : { 0.77f, 0.54f }) g.strokePath (arc (k), juce::PathStrokeType (1.2f));
            g.setColour (col::lime.withAlpha (0.85f));
            g.strokePath (arc (1.0f), juce::PathStrokeType (1.6f));
            g.drawLine (cx - rx, cy, cx + rx, cy, 1.6f);

            const auto hs = handles();
            // spokes, then the dots (direct, voice 2, voice 1 on top)
            for (int i = (int) hs.size() - 1; i >= 0; --i)
            {
                const bool on = plainOf (*hs[(size_t) i].toggle) > 0.5f;
                const float a = plainOf (*hs[(size_t) i].x) * 0.01f * kPi * 0.5f;
                const bool isDirect = i == (int) hs.size() - 1;   // the direct's spoke stops at its dot
                const juce::Point<float> tip = isDirect ? hs[(size_t) i].pos
                                                        : juce::Point<float> (cx + std::sin (a) * rx * 1.14f, cy - std::cos (a) * ry * 1.14f);
                g.setColour (col::lime.withAlpha (on ? 0.95f : 0.3f));
                g.drawLine ({ { cx, cy }, tip }, 2.0f);
            }
            for (int i : { 2, 0, 1 })   // direct, voice 2, voice 1 on top
            {
                const bool on = plainOf (*hs[(size_t) i].toggle) > 0.5f;
                const auto colour = i == (int) hs.size() - 1 ? juce::Colours::white : voiceColour[i == 1 ? 0 : 1];
                dot (g, hs[(size_t) i].pos, i == (int) hs.size() - 1 ? 14.0f : 14.5f, colour, on, true);
            }
        }
    };

    //==============================================================================
    class DelayGraph final : public Graph
    {
    public:
        explicit DelayGraph (ExclaDoublerProcessor& p) : Graph (p) { plot = { 24.0f, 44.5f, 364.0f, 187.0f }; }

    private:
        juce::String title() const override { return "DELAY (ms)"; }
        float xFor (float ms) const { return plot.getX() + plot.getWidth() * juce::jlimit (0.0f, 1.0f, ms / 100.0f); }
        float yFor (float cents) const { return plot.getCentreY() - plot.getHeight() * 0.5f * juce::jlimit (-1.0f, 1.0f, cents / 100.0f); }

        std::vector<juce::RangedAudioParameter*> watched() const override
        {
            std::vector<juce::RangedAudioParameter*> w { &P (DbIDs::align), &P (DbIDs::range), &P (DbIDs::direct) };
            for (int k = 0; k < 2; ++k)
                for (auto* id : { DbIDs::on, DbIDs::delay, DbIDs::detune, DbIDs::depth, DbIDs::fdbk, DbIDs::oct })
                    w.push_back (&P (DbIDs::v (k, id)));
            return w;
        }
        std::vector<Handle> handles() const override
        {
            std::vector<Handle> h;
            for (int k = 0; k < 2; ++k)
            {
                auto& d = P (DbIDs::v (k, DbIDs::delay)); auto& t = P (DbIDs::v (k, DbIDs::detune));
                h.push_back ({ { xFor (plainOf (d)), yFor (plainOf (t)) }, &d, &t, &P (DbIDs::v (k, DbIDs::on)) });
            }
            return h;
        }
        void dragTo (int index, juce::Point<float> p, juce::Point<float>, juce::Point<float>) override
        {
            const auto h = handles()[(size_t) index];
            setPlain (*h.x, juce::jlimit (0.0f, 100.0f, (p.x - plot.getX()) / plot.getWidth() * 100.0f));
            setPlain (*h.y, juce::jlimit (-100.0f, 100.0f, std::round ((plot.getCentreY() - p.y) / (plot.getHeight() * 0.5f) * 100.0f)));
        }
        void paintContent (juce::Graphics& g) override
        {
            const bool align = plainOf (P (DbIDs::align)) > 0.5f, range80 = plainOf (P (DbIDs::range)) > 0.5f;
            // the zone a voice cannot reach with ALIGN off (the pitch window's inherent delay)
            if (! align)
            {
                const float inherent = range80 ? 7.0f : 24.0f;
                g.setColour (juce::Colours::white.withAlpha (0.06f));
                g.fillRect (juce::Rectangle<float> (plot.getX(), plot.getY(), xFor (inherent) - plot.getX(), plot.getHeight()));
            }
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            for (int i = 1; i < 5; ++i) g.fillRect (xFor (20.0f * (float) i) - 0.6f, plot.getY(), 1.2f, plot.getHeight());
            for (float c : { 50.0f, -50.0f }) g.fillRect (plot.getX(), yFor (c) - 0.6f, plot.getWidth(), 1.2f);
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawRect (plot, 1.2f);
            // ticks
            for (int i = 0; i <= 5; ++i) g.fillRect (xFor (20.0f * (float) i) - 0.6f, plot.getBottom(), 1.2f, 7.0f);
            for (float c : { 100.0f, 0.0f, -100.0f }) g.fillRect (plot.getRight(), yFor (c) - 0.6f, 7.0f, 1.2f);
            g.setColour (col::lime.withAlpha (0.9f));
            g.fillRect (plot.getX(), yFor (0.0f) - 1.0f, plot.getWidth(), 2.0f);

            const auto f = graphFont();
            for (int i = 0; i <= 5; ++i) draw::text (g, juce::String (i * 20), { xFor (20.0f * (float) i) - 30.0f, 243.0f, 60.0f, 24.0f }, f, juce::Colours::white);
            draw::text (g, "100", { plot.getRight() + 12.0f, yFor (100.0f) - 12.0f, 50.0f, 24.0f }, f, juce::Colours::white, juce::Justification::centredLeft);
            draw::text (g, "0", { plot.getRight() + 16.0f, yFor (0.0f) - 12.0f, 40.0f, 24.0f }, f, juce::Colours::white, juce::Justification::centredLeft);
            draw::text (g, "-100", { plot.getRight() + 12.0f, yFor (-100.0f) - 12.0f, 56.0f, 24.0f }, f, juce::Colours::white, juce::Justification::centredLeft);

            // the direct sound: a white marker at 0 ms, 0 cents
            {
                const auto c = juce::Point<float> (plot.getX() + 1.0f, yFor (0.0f));
                g.setColour (juce::Colours::white.withAlpha (plainOf (P (DbIDs::direct)) > 0.5f ? 1.0f : 0.4f));
                g.fillRoundedRectangle (c.x, c.y - 2.0f, 22.0f, 4.0f, 2.0f);
                g.fillEllipse (c.x - 1.0f, c.y - 8.0f, 16.0f, 16.0f);
            }

            g.saveState();
            g.reduceClipRegion (plot.expanded (16.0f).toNearestInt());
            const auto hs = handles();
            for (int k = 1; k >= 0; --k)
            {
                const bool on = plainOf (*hs[(size_t) k].toggle) > 0.5f;
                const auto colour = voiceColour[k];
                const float setMs = plainOf (*hs[(size_t) k].x);
                const float eff = excla::doubler::Engine::effectiveDelayMs (setMs, align, range80);
                const float cents = plainOf (*hs[(size_t) k].y);
                const float depth = std::abs (plainOf (P (DbIDs::v (k, DbIDs::depth))));
                const float fb = plainOf (P (DbIDs::v (k, DbIDs::fdbk))) * 0.01f;
                const bool oct = plainOf (P (DbIDs::v (k, DbIDs::oct))) > 0.5f;
                const float x = xFor (eff), y = yFor (cents);
                // modulation range
                if (depth > 0.5f && on)
                {
                    const float y0 = yFor (cents + depth), y1 = yFor (cents - depth);
                    g.setColour (colour.withAlpha (0.28f));
                    g.fillRoundedRectangle (x - 5.0f, y0, 10.0f, juce::jmax (2.0f, y1 - y0), 5.0f);
                }
                // feedback repeats: later and further shifted
                if (fb > 0.005f && on)
                    for (int r = 2; r <= 5; ++r)
                    {
                        const float a = std::pow (fb, (float) (r - 1));
                        if (a < 0.03f) break;
                        g.setColour (colour.withAlpha (0.8f * a));
                        const auto p = juce::Point<float> (xFor (eff * (float) r), yFor (cents * (float) r));
                        g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
                    }
                // a set delay below the reachable minimum is shown where it ends up
                if (eff - setMs > 0.05f)
                {
                    g.setColour (colour.withAlpha (0.6f));
                    g.drawLine (xFor (setMs), y, x, y, 1.5f);
                    g.drawEllipse (xFor (setMs) - 6.0f, y - 6.0f, 12.0f, 12.0f, 1.5f);
                }
                dot (g, { x, y }, 12.5f, colour, on, true);
                if (oct && on)
                {
                    juce::Path tri; tri.addTriangle (x - 5.5f, y - 3.5f, x + 5.5f, y - 3.5f, x, y + 5.0f);
                    g.setColour (col::ink); g.fillPath (tri);
                }
            }
            g.restoreState();
        }
    };

    //==============================================================================
    class EqGraph final : public Graph
    {
    public:
        explicit EqGraph (ExclaDoublerProcessor& p) : Graph (p) { plot = { 32.5f, 44.5f, 375.5f, 187.0f }; }

    private:
        static constexpr float fLo = 20.0f, fHi = 16000.0f, range = 24.0f;
        juce::String title() const override { return "EQ"; }
        float xFor (float f) const { return plot.getX() + plot.getWidth() * std::log (f / fLo) / std::log (fHi / fLo); }
        float fFor (float x) const { return fLo * std::pow (fHi / fLo, (x - plot.getX()) / plot.getWidth()); }
        float yFor (float db) const { return plot.getCentreY() - plot.getHeight() * 0.5f * juce::jlimit (-1.1f, 1.1f, db / range); }

        std::vector<juce::RangedAudioParameter*> watched() const override
        {
            return { &P (DbIDs::lowOn), &P (DbIDs::lowGain), &P (DbIDs::lowFreq), &P (DbIDs::highOn), &P (DbIDs::highGain), &P (DbIDs::highFreq) };
        }
        std::vector<Handle> handles() const override
        {
            auto& lf = P (DbIDs::lowFreq); auto& lg = P (DbIDs::lowGain); auto& hf = P (DbIDs::highFreq); auto& hg = P (DbIDs::highGain);
            return { { { xFor (plainOf (lf)), yFor (0.5f * plainOf (lg)) }, &lf, &lg, &P (DbIDs::lowOn) },
                     { { xFor (plainOf (hf)), yFor (0.5f * plainOf (hg)) }, &hf, &hg, &P (DbIDs::highOn) } };
        }
        void dragTo (int index, juce::Point<float> p, juce::Point<float>, juce::Point<float>) override
        {
            const auto h = handles()[(size_t) index];
            setPlain (*h.x, h.x->getNormalisableRange().snapToLegalValue (fFor (p.x)));
            setPlain (*h.y, juce::jlimit (-24.0f, 12.0f, 2.0f * (plot.getCentreY() - p.y) / (plot.getHeight() * 0.5f) * range));
        }
        void paintContent (juce::Graphics& g) override
        {
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            for (float f : { 62.0f, 250.0f, 1000.0f, 4000.0f }) g.fillRect (xFor (f) - 0.6f, plot.getY(), 1.2f, plot.getHeight());
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.fillRect (plot.getX(), yFor (0.0f) - 0.6f, plot.getWidth(), 1.2f);
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawRect (plot, 1.2f);
            const auto f = graphFont();
            for (auto [freq, text] : std::initializer_list<std::pair<float, const char*>> { { 62.0f, "62" }, { 250.0f, "250" }, { 1000.0f, "1K" }, { 4000.0f, "4K" } })
                draw::text (g, text, { xFor (freq) - 30.0f, 243.0f, 60.0f, 24.0f }, f, juce::Colours::white);
            draw::text (g, "0", { plot.getRight() + 14.0f, yFor (0.0f) - 12.0f, 40.0f, 24.0f }, f, juce::Colours::white, juce::Justification::centredLeft);

            const bool lOn = plainOf (P (DbIDs::lowOn)) > 0.5f, hOn = plainOf (P (DbIDs::highOn)) > 0.5f;
            const float lf = plainOf (P (DbIDs::lowFreq)), lg = plainOf (P (DbIDs::lowGain));
            const float hf = plainOf (P (DbIDs::highFreq)), hg = plainOf (P (DbIDs::highGain));
            juce::Path curve;
            for (float x = plot.getX(); x <= plot.getRight() + 0.1f; x += 2.0f)
            {
                const float fr = fFor (x);
                float db = 0.0f;
                if (lOn) db += shelfDb (true, fr, lf, lg);
                if (hOn) db += shelfDb (false, fr, hf, hg);
                const float y = juce::jlimit (plot.getY() + 1.0f, plot.getBottom() - 1.0f, yFor (db));
                if (x <= plot.getX()) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
            }
            g.saveState();
            g.reduceClipRegion (plot.toNearestInt());
            juce::Path fill = curve;
            fill.lineTo (plot.getRight(), plot.getBottom()); fill.lineTo (plot.getX(), plot.getBottom()); fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (col::lime.withAlpha (0.38f), 0, plot.getY() + 40.0f, col::lime.withAlpha (0.06f), 0, plot.getBottom(), false));
            g.fillPath (fill);
            g.restoreState();
            g.setColour (col::lime.withAlpha (0.25f)); g.strokePath (curve, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (col::lime); g.strokePath (curve, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            const auto hs = handles();
            const char* letters[] = { "L", "H" };
            for (int i = 0; i < 2; ++i)
            {
                const bool on = plainOf (*hs[(size_t) i].toggle) > 0.5f;
                const auto c = hs[(size_t) i].pos;
                const float r = 17.0f;
                juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 8, { 0, 2 }).drawForRectangle (g, juce::Rectangle<float> (c.x - r, c.y - r, 2 * r, 2 * r).toNearestInt());
                g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x, c.y - r, juce::Colour (0xffd9dde1), c.x, c.y + r, false));
                g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
                if (! on) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r); }
                draw::text (g, letters[i], { c.x - r, c.y - r, 2 * r, 2 * r }, Fonts::inter (19.0f, 800), on ? col::ink : juce::Colour (0xff6c7177));
            }
        }
    };
}

//==============================================================================
void Graph::refresh()
{
    std::vector<float> now;
    for (auto* p : watched()) now.push_back (p->getValue());
    if (now != last) { last = std::move (now); repaint(); }
}

void Graph::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (panelTop, 0, 0, panelBottom, 0, r.getHeight(), false));
    g.fillRoundedRectangle (r, 20.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (r.reduced (0.6f), 20.0f, 1.2f);
    draw::text (g, title(), { 22.0f, 14.0f, 260.0f, 26.0f }, Fonts::inter (19.0f, 700), juce::Colours::white, juce::Justification::centredLeft);
    paintContent (g);
}

void Graph::mouseMove (const juce::MouseEvent& e)
{
    bool over = false;
    for (const auto& h : handles()) over = over || h.pos.getDistanceFrom (e.position) < 26.0f;
    setMouseCursor (over ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void Graph::mouseDown (const juce::MouseEvent& e)
{
    const auto hs = handles();
    dragging = -1;
    float best = 28.0f;
    for (int i = 0; i < (int) hs.size(); ++i)
    {
        const float d = hs[(size_t) i].pos.getDistanceFrom (e.position);
        if (d < best) { best = d; dragging = i; }
    }
    if (dragging < 0) return;
    dragStart = e.position;
    handleStart = hs[(size_t) dragging].pos;
    hs[(size_t) dragging].x->beginChangeGesture();
    hs[(size_t) dragging].y->beginChangeGesture();
}

void Graph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    // move the handle by the drag (shift = fine), so grabbing it off-centre does not make it jump
    const float k = e.mods.isShiftDown() ? 0.2f : 1.0f;
    const auto p = handleStart + (e.position - dragStart) * k;
    dragTo (dragging, p, dragStart, handleStart);
    refresh();
}

void Graph::mouseUp (const juce::MouseEvent&)
{
    if (dragging < 0) return;
    const auto hs = handles();
    hs[(size_t) dragging].x->endChangeGesture();
    hs[(size_t) dragging].y->endChangeGesture();
    dragging = -1;
}

void Graph::mouseDoubleClick (const juce::MouseEvent& e)
{
    for (const auto& h : handles())
        if (h.pos.getDistanceFrom (e.position) < 26.0f && h.toggle != nullptr)
        {
            h.toggle->beginChangeGesture();
            h.toggle->setValueNotifyingHost (h.toggle->getValue() > 0.5f ? 0.0f : 1.0f);
            h.toggle->endChangeGesture();
            refresh();
            return;
        }
}

//==============================================================================
void ExclaDoublerEditor::ValueText::paint (juce::Graphics& g)
{
    draw::text (g, param.getCurrentValueAsText(), getLocalBounds().toFloat(), Fonts::inter (size, 700), col::ink);
}

void ExclaDoublerEditor::PillButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float corner = r.getHeight() * 0.5f;
    const bool lit = litWhenOn && on;
    if (lit) { juce::Path p; p.addRoundedRectangle (r, corner); juce::DropShadow (col::lime.withAlpha (0.45f), 9, { 0, 2 }).drawForPath (g, p); }
    draw::chrome (g, r, corner, lit, down);
    const auto t = textFor ? textFor (on) : param.getCurrentValueAsText();
    draw::text (g, t, r, Fonts::inter (size, 700), col::ink);
}

void ExclaDoublerEditor::PillButton::mouseDown (const juce::MouseEvent&)
{
    down = true;
    if (momentary) { att.beginGesture(); att.setValueAsPartOfGesture (1.0f); }
    repaint();
}

void ExclaDoublerEditor::PillButton::mouseUp (const juce::MouseEvent& e)
{
    down = false;
    if (momentary) { att.setValueAsPartOfGesture (0.0f); att.endGesture(); }
    else if (getLocalBounds().contains (e.getPosition())) att.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
    repaint();
}

//==============================================================================
ExclaDoublerEditor::ExclaDoublerEditor (ExclaDoublerProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p),
      dGain (knobLook (false)), dPan (knobLook (true)), lGain (knobLook (false)), hGain (knobLook (false))
{
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };

    spatial = std::make_unique<SpatialGraph> (proc);
    delays = std::make_unique<DelayGraph> (proc);
    eq = std::make_unique<EqGraph> (proc);
    for (auto* gph : { spatial.get(), delays.get(), eq.get() }) canvas.addAndMakeVisible (gph);
    spatial->setTooltip ("Drag a dot: around for pan, in and out for gain. Double-click switches it on or off. White is the direct sound.");
    delays->setTooltip ("Drag a voice: across for delay, up and down for detune. Double-click switches it on or off.");
    eq->setTooltip ("Drag L or H: across for frequency, up and down for gain. Double-click switches the shelf on or off.");

    auto attach = [this] (const juce::String& id, juce::Slider& s) { attachments.push_back (std::make_unique<SA> (proc.apvts, id, s)); };
    for (auto* k : { &dGain, &dPan, &lGain, &hGain }) canvas.addAndMakeVisible (k);
    attach (DbIDs::dGain, dGain); attach (DbIDs::dPan, dPan); attach (DbIDs::lowGain, lGain); attach (DbIDs::highGain, hGain);
    dGain.setDoubleClickReturnValue (true, 0.0); dPan.setDoubleClickReturnValue (true, 0.0);
    lGain.setDoubleClickReturnValue (true, 0.0); hGain.setDoubleClickReturnValue (true, 0.0);
    dGain.setTooltip ("Direct gain"); dPan.setTooltip ("Direct pan");
    lGain.setTooltip ("Low shelf gain (voices only). All the way down cuts below the frequency.");
    hGain.setTooltip ("High shelf gain (voices only). All the way down cuts above the frequency.");

    // direct on / off
    {
        auto& b = own (std::make_unique<kit::ToggleChip> (P (DbIDs::direct), "", 16.0f, 21.0f));
        b.led = true;
        b.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool lit) { kit::ledLight (g, r.getCentre(), 9.5f, lit); };
        b.setTooltip ("Direct sound on / off");
        b.setBounds (55, 485, 44, 44);
    }
    own (std::make_unique<ValueText> (P (DbIDs::dGain), 19.0f)).setBounds (140, 546, 130, 26);
    own (std::make_unique<ValueText> (P (DbIDs::dPan), 19.0f)).setBounds (254, 546, 130, 26);

    {
        auto& a = own (std::make_unique<PillButton> (P (DbIDs::align), false, 19.0f));
        a.textFor = [] (bool on) { return juce::String (on ? "YES" : "NO"); };
        a.litWhenOn = true;
        a.setTooltip ("ALIGN: delay the direct sound by the voices' inherent delay (reported to the host) so a voice can sit at 0 ms");
        a.setBounds (391, 485, 93, 39);
        auto& fb = own (std::make_unique<kit::ParamPill> (P (DbIDs::fbHp), 19.0f, kit::ParamPill::Style::Raised, 19.5f));
        fb.textFor = [] (float v) { return v < 1000.0f ? juce::String (juce::roundToInt (v)) : juce::String (v / 1000.0f, v < 10000.0f ? 1 : 0) + "k"; };
        fb.setTooltip ("High-pass filter in the feedback path (Hz). Drag, scroll or double-click to type.");
        fb.setBounds (533, 485, 93, 39);
        auto& rg = own (std::make_unique<PillButton> (P (DbIDs::range), false, 19.0f));
        rg.setTooltip ("RANGE: 80 Hz = 7 ms inherent delay; 20 Hz = 24 ms, cleaner on bass, full mixes and the octave");
        rg.setBounds (653, 485, 106, 39);
        auto& rs = own (std::make_unique<PillButton> (P (DbIDs::modReset), true, 19.0f));
        rs.textFor = [] (bool) { return juce::String ("RESET"); };
        rs.setTooltip ("Restart both voices' modulation together");
        rs.setBounds (815, 485, 123, 39);
    }
    // voice EQ
    {
        auto& l = own (std::make_unique<kit::ToggleChip> (P (DbIDs::lowOn), "L", 20.0f, 20.0f));
        l.led = true; l.icon = letterIcon ("L"); l.setTooltip ("Low shelf on / off"); l.setBounds (994, 484, 42, 42);
        auto& h = own (std::make_unique<kit::ToggleChip> (P (DbIDs::highOn), "H", 20.0f, 20.0f));
        h.led = true; h.icon = letterIcon ("H"); h.setTooltip ("High shelf on / off"); h.setBounds (1255, 484, 42, 42);
        auto& lf = own (std::make_unique<kit::ParamPill> (P (DbIDs::lowFreq), 19.0f, kit::ParamPill::Style::Raised, 19.5f));
        lf.setBounds (1137, 485, 93, 39);
        auto& hf = own (std::make_unique<kit::ParamPill> (P (DbIDs::highFreq), 19.0f, kit::ParamPill::Style::Raised, 19.5f));
        hf.setBounds (1399, 485, 93, 39);
    }

    // voices
    for (int k = 0; k < 2; ++k)
    {
        const float y = k == 0 ? 693.0f : 820.0f;
        const int iy = (int) y;
        const float cy = y + 14.5f;
        auto& on = own (std::make_unique<kit::ToggleChip> (P (DbIDs::v (k, DbIDs::on)), juce::String (k + 1), 25.0f, 10.0f));
        on.setTooltip ("Voice " + juce::String (k + 1) + " on / off");
        on.setBounds (52, iy + 5, 51, 48);
        vGain[(size_t) k] = std::make_unique<kit::Knob> (knobLook (false));
        vPan[(size_t) k] = std::make_unique<kit::Knob> (knobLook (true));
        canvas.addAndMakeVisible (*vGain[(size_t) k]); canvas.addAndMakeVisible (*vPan[(size_t) k]);
        attach (DbIDs::v (k, DbIDs::gain), *vGain[(size_t) k]); attach (DbIDs::v (k, DbIDs::pan), *vPan[(size_t) k]);
        vGain[(size_t) k]->setDoubleClickReturnValue (true, 0.0); vPan[(size_t) k]->setDoubleClickReturnValue (true, 0.0);
        vGain[(size_t) k]->setBounds (149, (int) (cy - 41.0f), 82, 82);
        vPan[(size_t) k]->setBounds (263, (int) (cy - 41.0f), 82, 82);
        vGain[(size_t) k]->setTooltip ("Voice gain");
        vPan[(size_t) k]->setTooltip ("Voice pan");
        own (std::make_unique<ValueText> (P (DbIDs::v (k, DbIDs::gain)), 19.0f)).setBounds (125, iy + 56, 130, 26);
        own (std::make_unique<ValueText> (P (DbIDs::v (k, DbIDs::pan)), 19.0f)).setBounds (239, iy + 56, 130, 26);

        struct PillDef { const char* id; int x, w; const char* tip; };
        for (const auto& d : { PillDef { DbIDs::delay, 383, 102, "Delay after the direct sound, 0 to 100 ms" },
                               PillDef { DbIDs::fdbk, 510, 97, "Feedback, 0 to 100 % (above 25 % it builds up fast)" },
                               PillDef { DbIDs::detune, 726, 97, "Detune, -100 to +100 cents" },
                               PillDef { DbIDs::depth, 846, 97, "Pitch modulation depth, -200 to +200 cents around the detune" },
                               PillDef { DbIDs::rate, 966, 97, "Pitch modulation rate, 0.1 to 200 Hz" } })
        {
            auto& pill = own (std::make_unique<kit::ParamPill> (P (DbIDs::v (k, d.id)), 21.0f, kit::ParamPill::Style::Raised, 12.0f));
            pill.setTooltip (juce::String (d.tip) + ". Drag, scroll or double-click to type.");
            pill.setBounds (d.x, iy, d.w, 48);
        }
        auto& oct = own (std::make_unique<kit::ToggleChip> (P (DbIDs::v (k, DbIDs::oct)), "", 16.0f, 12.0f));
        oct.icon = triangleIcon;
        oct.setTooltip ("Octave down");
        oct.setBounds (631, iy, 66, 48);
    }

    // output
    canvas.addAndMakeVisible (fader);
    attach (DbIDs::output, fader);
    fader.setDoubleClickReturnValue (true, 0.0);
    fader.topPad = 35.0f; fader.bottomPad = 35.0f; fader.capW = 45.0f; fader.capH = 66.0f;
    fader.setTooltip ("Output (double-click for 0 dB)");
    fader.setBounds (1160, 640, 61, 270);
    outPill = std::make_unique<kit::ParamPill> (P (DbIDs::output), 19.0f, kit::ParamPill::Style::Raised, 19.5f);
    canvas.addAndMakeVisible (*outPill);
    outPill->setBounds (1153, 890, 107, 39);
    for (auto* m : { &meterL, &meterR })
    {
        m->corner = 7.0f;
        m->yFor = [] (float dbfs) { return 5.0f - dbfs * 8.0f; };
        canvas.addAndMakeVisible (m);
    }
    meterL.setBounds (1346, 670, 30, 214);
    meterR.setBounds (1394, 670, 30, 214);

    attachHeader (proc.apvts, DbIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 25.0f;
    guide.title = "EXCLA DOUBLER";
    guide.subtitle = "TWO-VOICE DOUBLER";
    guide.cardW = 1180.0f; guide.cardH = 820.0f; guide.headW = 190.0f;
    guide.lines = {
        "VOICES  Two copies of the sound, each with gain, pan, DELAY (ms), feedback (FDBK), octave down (OCT), DETUNE (cents) and pitch modulation (DEPTH, RATE).",
        "GRAPHS  Drag the dots. SPATIAL: pan and gain. DELAY: delay and detune. EQ: the voice shelves. Double-click a dot to switch it.",
        "DIRECT  The original sound's on / off, gain and pan.",
        "ALIGN  Off: the direct keeps its timing and a voice is at least 7 ms (or 24 ms) late. On: the direct is delayed to match, so voices can sit at 0 ms.",
        "RANGE  80 Hz: 7 ms inherent delay, fine for vocals and guitars. 20 Hz: 24 ms, cleaner for bass, full mixes and the octave.",
        "FB  High-pass filter in the feedback path. MODULATION RESET restarts both voices' modulation together.",
        "EQ  Low and high shelves on the voices only (+12 to -24 dB; at -24 they cut).",
        "START  Detune the voices a few cents apart (6 and -6), delay them 10 to 30 ms and pan them apart.",
        "TIPS  Drag the boxes up or down (shift for fine), scroll, or double-click to type. Alt-click resets a box.",
    };

    layout();
    finishSetup (proc.uiScale, 0.4f, 1.0f);
}

ExclaDoublerEditor::~ExclaDoublerEditor() { stopTimer(); }

void ExclaDoublerEditor::layout()
{
    presetBar.setBounds (955, 15, 360, 59);
    power.setBounds (1352, 15, 66, 59);
    gear.setBounds (1434, 15, 64, 59);
    spatial->setBounds (36, 122, 497, 279);
    delays->setBounds (556, 122, 460, 279);
    eq->setBounds (1039, 122, 462, 279);
    dGain.setBounds (164, 464, 82, 82);
    dPan.setBounds (277, 464, 82, 82);
    lGain.setBounds (1043, 464, 82, 82);
    hGain.setBounds (1306, 464, 82, 82);
}

void ExclaDoublerEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);

    // ---- base plate with the lime strip and the centre tab
    draw::panel (g, { 6.0f, 0.0f, 1524.0f, 996.0f }, 38.0f);
    {
        const juce::Rectangle<float> strip (26.0f, 973.0f, 1484.0f, 11.0f);
        for (int k = 3; k >= 1; --k)
        {
            g.setColour (col::glow.withAlpha (0.10f));
            g.fillRoundedRectangle (strip.expanded (2.5f * (float) k), 6.0f + 2.5f * (float) k);
        }
        g.setGradientFill (juce::ColourGradient (col::limeHi, 0, strip.getY(), col::lime, 0, strip.getBottom(), false));
        g.fillRoundedRectangle (strip, 5.5f);
        juce::Path tab;
        tab.startNewSubPath (535.0f, 955.0f);
        tab.cubicTo (565.0f, 955.0f, 572.0f, 962.0f, 585.0f, 990.0f);
        tab.cubicTo (595.0f, 1012.0f, 604.0f, 1017.0f, 630.0f, 1017.0f);
        tab.lineTo (906.0f, 1017.0f);
        tab.cubicTo (932.0f, 1017.0f, 941.0f, 1012.0f, 951.0f, 990.0f);
        tab.cubicTo (964.0f, 962.0f, 971.0f, 955.0f, 1001.0f, 955.0f);
        tab.closeSubPath();
        juce::DropShadow (juce::Colours::black.withAlpha (0.16f), 10, { 0, 3 }).drawForPath (g, tab);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff9fafb), 0, 955.0f, juce::Colour (0xffe6e9ec), 0, 1017.0f, false));
        g.fillPath (tab);
        g.setColour (juce::Colours::white); g.strokePath (tab, juce::PathStrokeType (1.0f));
        kit::slashes (g, 700.0f, 972.0f, 22.0f, 32.0f, 12.0f);
    }

    // ---- header
    kit::card (g, { 17.0f, 3.0f, 1501.0f, 82.0f }, 40.0f);
    kit::lockup (g, 82.0f, 46.0f, 148.0f, "EXCLA DOUBLER");

    // ---- cards
    kit::card (g, { 17.0f, 100.0f, 1501.0f, 318.0f }, 30.0f);
    kit::card (g, { 17.0f, 431.0f, 1501.0f, 143.0f }, 30.0f);
    kit::card (g, { 17.0f, 606.0f, 1079.0f, 344.0f }, 30.0f);
    kit::card (g, { 1115.0f, 605.0f, 403.0f, 345.0f }, 30.0f);
    // shadows under the dark graph panels
    for (auto r : { juce::Rectangle<float> (36, 122, 497, 279), { 556, 122, 460, 279 }, { 1039, 122, 462, 279 } })
    {
        juce::Path p; p.addRoundedRectangle (r, 20.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.28f), 12, { 0, 4 }).drawForPath (g, p);
    }

    // ---- direct / global row
    const auto fl = labelFont();
    for (auto [t, x] : std::initializer_list<std::pair<const char*, float>> {
             { "DIRECT", 77.0f }, { "GAIN", 205.0f }, { "PAN", 318.5f }, { "ALIGN", 437.5f }, { "RANGE", 706.0f },
             { "MODULATION", 876.5f }, { "GAIN", 1084.0f }, { "FREQ", 1183.5f }, { "GAIN", 1347.0f }, { "FREQ", 1445.5f } })
        kit::centred (g, t, x, 463.0f, fl);
    draw::textAt (g, "FB", 581.0f, 463.0f, fl, col::ink);
    {
        juce::Path hp; hp.startNewSubPath (551.0f, 464.0f); hp.lineTo (559.0f, 450.5f); hp.lineTo (573.0f, 450.5f);
        g.setColour (col::ink); g.strokePath (hp, juce::PathStrokeType (2.2f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
    }
    for (float x : { 135.0f, 507.5f, 786.5f, 964.0f }) kit::vDivider (g, x, 461.0f, 548.0f);

    // ---- voices
    const auto fh = headFont();
    for (auto [t, x] : std::initializer_list<std::pair<const char*, float>> {
             { "VOICE", 77.5f }, { "GAIN", 190.0f }, { "PAN", 302.5f }, { "DELAY (ms)", 439.0f }, { "FDBK", 560.0f }, { "OCT", 663.5f },
             { "DETUNE", 775.0f }, { "DEPTH", 893.0f }, { "RATE (Hz)", 1013.0f } })
        kit::centred (g, t, x, 654.5f, fh);

    // ---- output
    draw::textAt (g, "OUTPUT", 1162.0f, 640.0f, Fonts::inter (24.0f, 800), col::ink);
    const auto fs = scaleFont();
    for (int i = 0; i <= 4; ++i)
    {
        const float y = 675.0f + 48.0f * (float) i;
        const auto t = i == 0 ? juce::String ("0") : "-" + juce::String (6 * i);
        g.setColour (juce::Colour (0xff9aa0a6));
        g.fillRect (1238.0f, y - 0.7f, 10.0f, 1.4f);
        g.fillRect (1437.0f, y - 0.7f, 10.0f, 1.4f);
        draw::text (g, t, { 1255.0f, y - 12.0f, 50.0f, 24.0f }, fs, col::ink, juce::Justification::centredLeft);
        draw::text (g, t, { 1454.0f, y - 12.0f, 50.0f, 24.0f }, fs, col::ink, juce::Justification::centredLeft);
    }
}

void ExclaDoublerEditor::timerCallback()
{
    meterL.setLevel (proc.outPeak[0].exchange (0.0f));
    meterR.setLevel (proc.outPeak[1].exchange (0.0f));
    for (auto* gph : { spatial.get(), delays.get(), eq.get() }) gph->refresh();
    refreshPresetName (proc.getPresetIndex());
}
