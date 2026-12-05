#include "PluginEditor.h"

using namespace ui;
namespace eq = excla::eq;

namespace
{
    const juce::Colour kScreenTop { 0xff232521 }, kScreenBottom { 0xff181917 };
    const juce::Colour kGainText { 0xffd9f23c }, kLevelText { 0xff8f938c }, kHzText { 0xffc9ccc5 };

    bool same (const eq::Settings& a, const eq::Settings& b)
    {
        for (int i = 0; i < eq::kBands; ++i)
        {
            const auto& x = a.bands[(size_t) i];
            const auto& y = b.bands[(size_t) i];
            if (x.on != y.on || x.type != y.type || x.slope != y.slope || x.place != y.place
                || std::abs (x.freq - y.freq) > 1.0e-4f || std::abs (x.gain - y.gain) > 1.0e-5f || std::abs (x.q - y.q) > 1.0e-6f)
                return false;
        }
        return std::abs (a.scale - b.scale) < 1.0e-4f && std::abs (a.outDb - b.outDb) < 1.0e-5f && a.autoGain == b.autoGain
            && a.solo == b.solo && a.bypassed == b.bypassed;
    }

    juce::String typeName (int t)
    {
        static const char* n[] = { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt Shelf" };
        return n[juce::jlimit (0, eq::kNumTypes - 1, t)];
    }
    juce::String signedDb (float v) { const float r = std::abs (v) < 0.05f ? 0.0f : v; return (r > 0.0f ? "+" : "") + juce::String (r, 1) + " dB"; }

    // a small picture of a band shape
    void shapeIcon (juce::Graphics& g, juce::Rectangle<float> r, int type, juce::Colour c, float stroke = 2.6f)
    {
        auto f = [type] (float u)   // 0 = top, 1 = bottom of the icon
        {
            const float s = 1.0f / (1.0f + std::exp (-(u - 0.5f) * 14.0f));   // a step at the middle
            switch (type)
            {
                case eq::Bell:      return 0.72f - 0.55f * std::exp (-std::pow ((u - 0.5f) / 0.16f, 2.0f));
                case eq::LowShelf:  return 0.22f + 0.5f * s;
                case eq::HighShelf: return 0.72f - 0.5f * s;
                case eq::LowCut:    return u < 0.45f ? 0.95f - 0.6f * (u / 0.45f) * (u / 0.45f) : 0.35f;
                case eq::HighCut:   return u > 0.55f ? 0.95f - 0.6f * ((1.0f - u) / 0.45f) * ((1.0f - u) / 0.45f) : 0.35f;
                case eq::Notch:     return 0.3f + 0.65f * std::exp (-std::pow ((u - 0.5f) / 0.06f, 2.0f));
                case eq::BandPass:  return 0.95f - 0.75f * std::exp (-std::pow ((u - 0.5f) / 0.14f, 2.0f));
                case eq::TiltShelf: return 0.78f - 0.56f * s;
                default:            return 0.5f;
            }
        };
        juce::Path p;
        for (int i = 0; i <= 40; ++i)
        {
            const float u = (float) i / 40.0f;
            const juce::Point<float> pt { r.getX() + u * r.getWidth(), r.getY() + f (u) * r.getHeight() };
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (c);
        g.strokePath (p, { stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }

    void chevronDown (juce::Graphics& g, juce::Point<float> c, float s, juce::Colour col)
    {
        juce::Path p; p.startNewSubPath (c.x - 7.0f * s, c.y - 3.5f * s); p.lineTo (c.x, c.y + 3.5f * s); p.lineTo (c.x + 7.0f * s, c.y - 3.5f * s);
        g.setColour (col); g.strokePath (p, { 3.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
    void chevronSide (juce::Graphics& g, juce::Point<float> c, int dir, juce::Colour col)
    {
        juce::Path p; p.startNewSubPath (c.x - 5.0f * (float) dir, c.y - 10.0f); p.lineTo (c.x + 5.0f * (float) dir, c.y); p.lineTo (c.x - 5.0f * (float) dir, c.y + 10.0f);
        g.setColour (col); g.strokePath (p, { 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
    void powerIcon (juce::Graphics& g, juce::Point<float> c, float rad, juce::Colour col)
    {
        juce::Path arc; arc.addCentredArc (c.x, c.y + 1.0f, rad, rad, 0, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
        g.setColour (col);
        g.strokePath (arc, { 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.drawLine (c.x, c.y - rad - 2.5f, c.x, c.y - 1.5f, 3.0f);
    }
    // a white raised pill
    void raised (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        juce::Path p; p.addRoundedRectangle (r, radius);
        juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 10, { 0, 3 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0, r.getY(), juce::Colour (0xffe9ebee), 0, r.getBottom(), false));
        g.fillPath (p);
        g.setColour (col::border); g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    // a radix-2 FFT for the analyzer
    void fftRun (std::vector<std::complex<float>>& x, const std::vector<int>& rev, const std::vector<std::complex<float>>& tw)
    {
        const int n = (int) x.size();
        for (int i = 0; i < n; ++i) if (i < rev[(size_t) i]) std::swap (x[(size_t) i], x[(size_t) rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const auto u = x[(size_t) (i + j)], v = x[(size_t) (i + j + half)] * tw[(size_t) (j * step)];
                    x[(size_t) (i + j)] = u + v; x[(size_t) (i + j + half)] = u - v;
                }
        }
    }
}

float ExclaEQEditor::yForLevel (float db)
{
    static const float v[] = { 0.0f, -10.0f, -20.0f, -30.0f, -40.0f, -50.0f, -60.0f, -80.0f, -90.0f, -130.0f };
    static const float y[] = { 150.0f, 209.0f, 258.0f, 313.0f, 352.0f, 391.0f, 430.0f, 470.0f, 512.0f, 557.0f };
    if (db >= 0.0f) return juce::jmax (118.0f, 150.0f - db * 5.9f);
    for (int i = 1; i < 10; ++i)
        if (db >= v[i]) return y[i - 1] + (db - v[i - 1]) / (v[i] - v[i - 1]) * (y[i] - y[i - 1]);
    return 557.0f;
}

void ExclaEQEditor::setPlain (juce::RangedAudioParameter& p, float v)
{
    p.beginChangeGesture();
    p.setValueNotifyingHost (p.convertTo0to1 (p.getNormalisableRange().snapToLegalValue (v)));
    p.endChangeGesture();
}

void ExclaEQEditor::select (int b)
{
    proc.selected = juce::jlimit (0, eq::kBands - 1, b);
}

void ExclaEQEditor::showBandMenu (int b, juce::Component* target)
{
    select (b);
    juce::PopupMenu shapes, slopes, places, m;
    const int t = juce::roundToInt (plain (B (b, "type"))), sl = juce::roundToInt (plain (B (b, "slope"))), pl = juce::roundToInt (plain (B (b, "place")));
    for (int i = 0; i < eq::kNumTypes; ++i) shapes.addItem (typeName (i), true, i == t, [this, b, i] { setPlain (B (b, "type"), (float) i); });
    for (int i = 0; i < eq::kNumSlopes; ++i) slopes.addItem (juce::String (eq::kSlopes[i]) + " dB/oct", eq::hasSlope (t), i == sl, [this, b, i] { setPlain (B (b, "slope"), (float) i); });
    const char* pn[] = { "Stereo", "Mid", "Side", "Left", "Right" };
    for (int i = 0; i < 5; ++i) places.addItem (pn[i], true, i == pl, [this, b, i] { setPlain (B (b, "place"), (float) i); });
    m.addSectionHeader ("Band " + juce::String (b + 1));
    m.addSubMenu ("Shape", shapes);
    m.addSubMenu ("Slope", slopes, eq::hasSlope (t));
    m.addSubMenu ("Placement", places);
    m.addSeparator();
    const bool on = plain (B (b, "on")) > 0.5f;
    m.addItem ("Band on", true, on, [this, b, on] { setPlain (B (b, "on"), on ? 0.0f : 1.0f); });
    m.addItem ("Solo", true, soloOn && proc.selected == b, [this] { soloOn = ! soloOn; });
    m.addItem ("Reset band", [this, b]
    {
        for (const char* w : { "on", "type", "freq", "gain", "q", "slope", "place" })
            setPlain (B (b, w), B (b, w).convertFrom0to1 (B (b, w).getDefaultValue()));
    });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target).withMousePosition());
}

//==============================================================================
// Display
ExclaEQEditor::Display::Display (ExclaEQEditor& e) : ed (e)
{
    const int cols = (int) (kX1 - kX0) + 1;
    curve.assign ((size_t) cols, 0.0f); selCurve = curve;
    pre.assign ((size_t) cols, -200.0f); post = pre;
    sketch.assign ((size_t) cols, std::numeric_limits<float>::quiet_NaN());
    setTooltip ("Drag a point: frequency and gain (shift for fine moves). Scroll on a point: Q. Double-click: band on / off. "
                "Right-click: shape, slope, placement. Alt-click: gain to 0.");
}

void ExclaEQEditor::Display::computeCurve()
{
    const double sr = ed.proc.displayRate();
    std::array<eq::Design, eq::kBands> d;
    for (int b = 0; b < eq::kBands; ++b) d[(size_t) b] = eq::design (eq::Engine::scaledBand (shown, b), sr);
    const int sel = ed.proc.selected;
    for (size_t i = 0; i < curve.size(); ++i)
    {
        const double hz = juce::jmin ((double) hzForX (kX0 + (float) i), sr * 0.4995);
        double sum = 0.0;
        for (int b = 0; b < eq::kBands; ++b)
            if (shown.bands[(size_t) b].on) sum += d[(size_t) b].magDb (hz, sr);
        curve[i] = (float) juce::jlimit (-200.0, 200.0, sum);
        selCurve[i] = (float) juce::jlimit (-200.0, 200.0, d[(size_t) sel].magDb (hz, sr));
    }
    // cuts sit on their own curve at the corner; notches and band passes on the 0 dB line
    for (int b = 0; b < eq::kBands; ++b)
    {
        const auto& x = shown.bands[(size_t) b];
        nodeDb[(size_t) b] = (x.type == eq::LowCut || x.type == eq::HighCut)
            ? (float) juce::jlimit (-60.0, 60.0, d[(size_t) b].magDb (juce::jmin ((double) x.freq, sr * 0.4995), sr)) : 0.0f;
    }
}

void ExclaEQEditor::Display::analyze (const AnalyzerTap& tap, std::vector<float>& out, uint32_t& lastWritten)
{
    const double sr = ed.proc.displayRate();
    const int order = sr <= 50000.0 ? 12 : (sr <= 100000.0 ? 13 : 14);
    const int n = 1 << order;
    if (order != fftOrder)
    {
        fftOrder = order;
        window.resize ((size_t) n); samples.resize ((size_t) n); fft.resize ((size_t) n); rev.resize ((size_t) n); tw.resize ((size_t) n / 2);
        for (int i = 0; i < n; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) n);
        for (int i = 0; i < n; ++i) { int r = 0; for (int k = 0; k < order; ++k) if (i & (1 << k)) r |= 1 << (order - 1 - k); rev[(size_t) i] = r; }
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar (1.0f, -juce::MathConstants<float>::twoPi * (float) i / (float) n);
    }
    const uint32_t w = tap.written();
    const bool fresh = w != lastWritten;
    lastWritten = w;
    std::vector<float> now (out.size(), -200.0f);
    if (fresh)
    {
        tap.latest (samples.data(), n);
        for (int i = 0; i < n; ++i) fft[(size_t) i] = { samples[(size_t) i] * window[(size_t) i], 0.0f };
        fftRun (fft, rev, tw);
        const float norm = 4.0f / (float) n;   // a full-scale sine reads 0 dB
        auto powerAt = [&] (int bin) { const auto c = fft[(size_t) juce::jlimit (0, n / 2, bin)] * norm; return std::norm (c); };
        for (size_t i = 0; i < out.size(); ++i)
        {
            const float x = kX0 + (float) i;
            const double f0 = hzForX (x - 0.5f), f1 = hzForX (x + 0.5f), fc = hzForX (x);
            if (fc >= sr * 0.5) break;
            const double b0 = f0 * n / sr, b1 = f1 * n / sr;
            double p = 0.0;
            if (b1 - b0 < 1.0)
            {
                const double bc = fc * n / sr;
                const int k = (int) bc; const double t = bc - k;
                p = (1.0 - t) * powerAt (k) + t * powerAt (k + 1);
            }
            else
                for (int k = (int) std::ceil (b0); k <= (int) b1; ++k) p = std::max (p, (double) powerAt (k));
            // tilted 4.5 dB per octave around 1 kHz, so a mix's spectrum reads about level
            now[i] = (float) (10.0 * std::log10 (p + 1.0e-20) + 4.5 * std::log2 (fc / 1000.0));
        }
    }
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = now[i] > out[i] ? 0.55f * now[i] + 0.45f * out[i] : juce::jmax (now[i], out[i] - 1.6f);
}

void ExclaEQEditor::Display::refresh (bool settingsChanged)
{
    if (settingsChanged) { shown = ed.proc.readSettings(); computeCurve(); }
    const int an = ed.proc.analyzer.load();
    if (an == 1 || an == 3) analyze (ed.proc.preTap, pre, preSeen); else std::fill (pre.begin(), pre.end(), -200.0f);
    if (an >= 2) analyze (ed.proc.postTap, post, postSeen); else std::fill (post.begin(), post.end(), -200.0f);
    const float pk = ed.proc.outPeak.exchange (0.0f);
    level = juce::jmax (pk, level * 0.85f);
    peakHold = juce::jmax (peakHold, pk);
    repaint();
}

juce::Point<float> ExclaEQEditor::Display::nodeAt (int b) const
{
    const auto& x = shown.bands[(size_t) b];
    const float px = juce::jlimit (kX0, kX1, xForHz (x.freq));
    const float py = eq::hasGain (x.type) ? ed.yForGain (x.gain) : ed.yForGain (nodeDb[(size_t) b]);
    return { px, juce::jlimit (124.0f, 545.0f, py) };
}

int ExclaEQEditor::Display::hitNode (juce::Point<float> p) const
{
    const int sel = ed.proc.selected;
    if (nodeAt (sel).getDistanceFrom (p) < 18.0f) return sel;
    for (int b = eq::kBands - 1; b >= 0; --b)
        if (nodeAt (b).getDistanceFrom (p) < 18.0f) return b;
    return -1;
}

void ExclaEQEditor::Display::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::translation (-(float) getX(), -(float) getY()));   // draw in design coordinates
    const juce::Rectangle<float> screen { 32.0f, 112.0f, 1473.0f, 445.0f };
    g.saveState();
    { juce::Path clip; clip.addRoundedRectangle (screen, 22.0f); g.reduceClipRegion (clip); }

    // the analyzer: before the EQ dark, after it lighter
    auto spectrum = [&g] (const std::vector<float>& s, juce::Colour fill, juce::Colour line)
    {
        juce::Path p; bool any = false;
        p.startNewSubPath (kX0, 557.0f);
        for (size_t i = 0; i < s.size(); ++i)
        {
            const float y = s[i] < -150.0f ? 557.0f : juce::jlimit (118.0f, 557.0f, yForLevel (s[i]));
            any = any || y < 556.0f;
            p.lineTo (kX0 + (float) i, y);
        }
        p.lineTo (kX1, 557.0f); p.closeSubPath();
        if (! any) return;
        g.setColour (fill); g.fillPath (p);
        if (! line.isTransparent()) { g.setColour (line); g.strokePath (p, juce::PathStrokeType (1.3f)); }
    };
    spectrum (pre, juce::Colour (0xff3a3e36).withAlpha (0.85f), juce::Colours::transparentBlack);
    spectrum (post, juce::Colour (0xffb9c2ad).withAlpha (0.16f), juce::Colour (0xffcfd8c2).withAlpha (0.45f));

    // frequency labels, over the analyzer
    {
        const auto hf = Fonts::inter (21.0f, 500);
        const std::pair<float, const char*> hz[] = { { 20.0f, "20" }, { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" },
                                                     { 1000.0f, "1k" }, { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" }, { 20000.0f, "20k" } };
        for (const auto& [f, t] : hz)
        {
            const float x = xForHz (f);
            if (f < 30.0f) draw::textAt (g, t, x + 7.0f, 541.0f, hf, kHzText);   // beside the sketch button
            else kit::centred (g, t, x, 541.0f, hf, kHzText);
        }
    }

    const auto& sel = shown.bands[(size_t) ed.proc.selected];
    const bool bypassed = shown.bypassed;
    const juce::Colour lime = bypassed ? juce::Colour (0xff7d8277) : col::lime;
    auto curvePath = [this] (const std::vector<float>& c)
    {
        juce::Path p;
        for (size_t i = 0; i < c.size(); ++i)
        {
            const juce::Point<float> pt { kX0 + (float) i, juce::jlimit (100.0f, 570.0f, ed.yForGain (c[i])) };
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        return p;
    };
    // the selected band's own shape, shaded
    if (sel.on)
    {
        auto p = curvePath (selCurve);
        p.lineTo (kX1, kZeroY); p.lineTo (kX0, kZeroY); p.closeSubPath();
        g.setColour (lime.withAlpha (0.10f)); g.fillPath (p);
    }
    // the whole curve
    {
        const auto p = curvePath (curve);
        g.setColour (lime.withAlpha (0.10f)); g.strokePath (p, { 14.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.setColour (lime.withAlpha (0.22f)); g.strokePath (p, { 7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.setColour (lime); g.strokePath (p, { 3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
    // a sketch in progress
    if (ed.sketching)
    {
        juce::Path p; bool started = false;
        for (size_t i = 0; i < sketch.size(); ++i)
        {
            if (std::isnan (sketch[i])) { started = false; continue; }
            const juce::Point<float> pt { kX0 + (float) i, ed.yForGain (sketch[i]) };
            if (! started) { p.startNewSubPath (pt); started = true; } else p.lineTo (pt);
        }
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.strokePath (p, { 2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    }
    // the nodes, the selected one last (on top)
    auto node = [&] (int b)
    {
        const auto c = nodeAt (b);
        const auto& x = shown.bands[(size_t) b];
        const bool isSel = b == ed.proc.selected, on = x.on;
        const juce::Colour ring = on ? lime : juce::Colour (0xff6c7168);
        if (on) { g.setColour (ring.withAlpha (isSel ? 0.40f : 0.22f)); g.fillEllipse (c.x - 17.0f, c.y - 17.0f, 34.0f, 34.0f); }
        const float r = isSel ? 12.5f : 11.0f;
        g.setColour (ring); g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        const float ri = r - (isSel ? 4.5f : 4.0f);
        g.setColour (on ? juce::Colours::white : juce::Colour (0xffb5b9b1)); g.fillEllipse (c.x - ri, c.y - ri, 2 * ri, 2 * ri);
        if (ed.soloOn && isSel) { g.setColour (col::ink); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f); }
        if (x.place != eq::Stereo)   // M, S, L or R over a band that is not on both channels
        {
            static const char* tag[] = { "", "M", "S", "L", "R" };
            kit::centred (g, tag[juce::jlimit (0, 4, x.place)], c.x, c.y - 21.0f, Fonts::inter (15.0f, 800), on ? lime : juce::Colour (0xff8a9087));
        }
    };
    for (int b = 0; b < eq::kBands; ++b) if (b != ed.proc.selected) node (b);
    node (ed.proc.selected);

    // a readout by the point being moved or pointed at
    const int shownNode = dragging >= 0 ? dragging : hover;
    if (shownNode >= 0)
    {
        const auto& x = shown.bands[(size_t) shownNode];
        const auto c = nodeAt (shownNode);
        juce::String t = juce::String (shownNode + 1) + "   " + excla::fmt::hz (x.freq);
        if (eq::hasGain (x.type)) t << "   " << signedDb (x.gain);
        t << "   Q " << juce::String (x.q, 2);
        const auto f = Fonts::inter (19.0f, 700);
        const float w = draw::textWidth (f, t) + 28.0f;
        auto r = juce::Rectangle<float> (c.x - w * 0.5f, c.y - 62.0f, w, 34.0f);
        if (r.getY() < 120.0f) r.setY (c.y + 26.0f);
        r.setX (juce::jlimit (40.0f, 1380.0f - w, r.getX()));
        g.setColour (juce::Colour (0xf0101110)); g.fillRoundedRectangle (r, 9.0f);
        g.setColour (juce::Colour (0xff4a4e46)); g.drawRoundedRectangle (r, 9.0f, 1.0f);
        draw::text (g, t, r, f, col::lime);
    }

    // the output meter and its peak
    {
        const juce::Rectangle<float> tube { 1476.0f, 142.0f, 20.0f, 398.0f };
        g.setColour (juce::Colour (0xff2b2d29)); g.fillRoundedRectangle (tube, 10.0f);
        const float db = juce::Decibels::gainToDecibels (level, -200.0f);
        if (db > -130.0f)
        {
            const float y = juce::jlimit (tube.getY(), tube.getBottom(), yForLevel (db));
            g.saveState();
            juce::Path clip; clip.addRoundedRectangle (tube.reduced (3.0f), 7.0f); g.reduceClipRegion (clip);
            const auto lit = tube.withTop (y);
            g.setGradientFill (juce::ColourGradient (col::limeHi, lit.getX(), 0, col::lime, lit.getRight(), 0, false));
            g.fillRect (lit);
            if (db > 0.0f) { g.setColour (juce::Colour (0xffff4b3e)); g.fillRect (tube.withBottom (yForLevel (0.0f))); }
            g.restoreState();
        }
        const float ph = juce::Decibels::gainToDecibels (peakHold, -200.0f);
        const juce::String t = ph < -120.0f ? juce::String::fromUTF8 ("\xe2\x88\x92INF") : (ph > 0.0f ? "+" : "") + juce::String (ph, 1);
        const auto f = Fonts::inter (17.0f, 600);
        draw::textAt (g, t, 1498.0f - draw::textWidth (f, t), 139.0f, f, ph > 0.0f ? juce::Colour (0xffff5a4e) : kLevelText);
    }
    g.restoreState();
}

void ExclaEQEditor::Display::mouseMove (const juce::MouseEvent& e)
{
    const int h = ed.sketching ? -1 : hitNode (toDesign (e.position));
    setMouseCursor (ed.sketching ? juce::MouseCursor::CrosshairCursor : (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor));
    if (h != hover) { hover = h; repaint(); }
}

void ExclaEQEditor::Display::mouseExit (const juce::MouseEvent&) { if (hover >= 0) { hover = -1; repaint(); } }

void ExclaEQEditor::Display::mouseDown (const juce::MouseEvent& e)
{
    const auto p = toDesign (e.position);
    if (juce::Rectangle<float> (1295.0f, 130.0f, 95.0f, 36.0f).contains (p))
    {
        ed.proc.range = (ed.proc.range + 1) % 4;
        return;
    }
    if (juce::Rectangle<float> (1450.0f, 118.0f, 52.0f, 26.0f).contains (p)) { peakHold = 0.0f; return; }
    if (ed.sketching)
    {
        sketchDown = true;
        std::fill (sketch.begin(), sketch.end(), std::numeric_limits<float>::quiet_NaN());
        dragStart = p;
        mouseDrag (e);
        return;
    }
    const int b = hitNode (p);
    if (b < 0) return;
    ed.select (b);
    if (e.mods.isPopupMenu()) { ed.showBandMenu (b, this); return; }
    if (e.mods.isAltDown()) { ed.setPlain (ed.B (b, "gain"), 0.0f); return; }
    dragging = b;
    dragStart = p;
    startHz = ed.plain (ed.B (b, "freq"));
    startGain = ed.plain (ed.B (b, "gain"));
    ed.B (b, "freq").beginChangeGesture();
    ed.B (b, "gain").beginChangeGesture();
}

void ExclaEQEditor::Display::mouseDrag (const juce::MouseEvent& e)
{
    const auto p = toDesign (e.position);
    if (sketchDown)
    {
        // fill every column between the last point and this one
        const float x0 = juce::jlimit (kX0, kX1, dragStart.x), x1 = juce::jlimit (kX0, kX1, p.x);
        const float g0 = juce::jlimit (-30.0f, 30.0f, ed.gainForY (dragStart.y)), g1 = juce::jlimit (-30.0f, 30.0f, ed.gainForY (p.y));
        const int i0 = juce::roundToInt (juce::jmin (x0, x1) - kX0), i1 = juce::roundToInt (juce::jmax (x0, x1) - kX0);
        for (int i = i0; i <= i1; ++i)
        {
            const float t = i1 == i0 ? 1.0f : ((float) i - (x0 - kX0)) / (x1 - x0);
            sketch[(size_t) juce::jlimit (0, (int) sketch.size() - 1, i)] = g0 + juce::jlimit (0.0f, 1.0f, t) * (g1 - g0);
        }
        dragStart = p;
        repaint();
        return;
    }
    if (dragging < 0) return;
    const float k = e.mods.isShiftDown() ? 0.15f : 1.0f;
    auto& fp = ed.B (dragging, "freq");
    const float hz = juce::jlimit (10.0f, 30000.0f, hzForX (xForHz (startHz) + (p.x - dragStart.x) * k));
    fp.setValueNotifyingHost (fp.convertTo0to1 (fp.getNormalisableRange().snapToLegalValue (hz)));
    if (eq::hasGain (shown.bands[(size_t) dragging].type))
    {
        auto& gp = ed.B (dragging, "gain");
        const float gn = juce::jlimit (-30.0f, 30.0f, startGain + (ed.gainForY (p.y) - ed.gainForY (dragStart.y)) * k);
        gp.setValueNotifyingHost (gp.convertTo0to1 (gp.getNormalisableRange().snapToLegalValue (gn)));
    }
}

void ExclaEQEditor::Display::mouseUp (const juce::MouseEvent&)
{
    if (sketchDown) { sketchDown = false; fitSketch(); return; }
    if (dragging >= 0)
    {
        ed.B (dragging, "freq").endChangeGesture();
        ed.B (dragging, "gain").endChangeGesture();
        dragging = -1;
    }
}

void ExclaEQEditor::Display::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (ed.sketching) return;
    const int b = hitNode (toDesign (e.position));
    if (b >= 0) ed.setPlain (ed.B (b, "on"), ed.plain (ed.B (b, "on")) > 0.5f ? 0.0f : 1.0f);
}

void ExclaEQEditor::Display::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (ed.sketching) return;
    const auto p = toDesign (e.position);
    if (juce::Rectangle<float> (1295.0f, 130.0f, 95.0f, 36.0f).contains (p))
    {
        ed.proc.range = juce::jlimit (0, 3, ed.proc.range + (w.deltaY > 0 ? 1 : -1));
        return;
    }
    const int b = dragging >= 0 ? dragging : hitNode (p);
    if (b < 0 || std::abs (w.deltaY) < 1.0e-6f) return;
    auto& qp = ed.B (b, "q");
    const float step = e.mods.isShiftDown() ? 1.03f : 1.12f;
    ed.setPlain (qp, juce::jlimit (0.025f, 40.0f, ed.plain (qp) * (w.deltaY > 0 ? step : 1.0f / step)));
}

// EQ SKETCH: the gain bands follow the drawn curve
void ExclaEQEditor::Display::fitSketch()
{
    std::vector<std::pair<double, float>> target;
    for (size_t i = 0; i < sketch.size(); i += 3)
        if (! std::isnan (sketch[i])) target.emplace_back ((double) hzForX (kX0 + (float) i), sketch[i]);
    if (target.size() < 3) return;
    auto s = ed.proc.readSettings();
    eq::fitGains (s, target, ed.proc.displayRate());
    for (int b = 0; b < eq::kBands; ++b)
        if (s.bands[(size_t) b].on && eq::hasGain (s.bands[(size_t) b].type))
            ed.setPlain (ed.B (b, "gain"), std::round (s.bands[(size_t) b].gain * 10.0f) / 10.0f);
}

//==============================================================================
// Strip
ExclaEQEditor::Strip::Strip (ExclaEQEditor& e, int b)
    : ed (e), band (b),
      freq (e.B (b, "freq"), 16.0f, kit::ParamPill::Style::Raised, 10.0f),
      q (e.B (b, "q"), 16.0f, kit::ParamPill::Style::Raised, 10.0f),
      gain (e.B (b, "gain"), 16.0f, kit::ParamPill::Style::Raised, 10.0f),
      knob ([] { kit::KnobLook l; l.discScale = 0.70f; l.ringScale = 0.885f; l.arcWidth = 9.0f; l.pointerWidth = 6.0f; l.pointerFrom = 0.50f; l.pointerTo = 0.90f; return l; }()),
      knobAtt (e.B (b, "gain"), knob)
{
    for (auto* c : std::initializer_list<juce::Component*> { &freq, &q, &gain, &knob }) addAndMakeVisible (c);
    q.textFor = [] (float v) { return juce::String (v, v < 10.0f ? 2 : 1); };
    freq.dragPixels = 500.0f;
    knob.setDoubleClickReturnValue (true, 0.0);
    knob.setTooltip ("Band " + juce::String (b + 1) + " gain: drag (shift for fine), double-click for 0 dB");
    freq.setTooltip ("Band " + juce::String (b + 1) + " frequency: drag, scroll or double-click to type (\"2.5k\" works)");
    q.setTooltip ("Band " + juce::String (b + 1) + " Q: the width of a bell, the bump of a shelf or cut");
    gain.setTooltip ("Band " + juce::String (b + 1) + " gain");
    update();
}

void ExclaEQEditor::Strip::resized()
{
    freq.setBounds (10, 88, 76, 36);
    q.setBounds (89, 88, 48, 36);
    gain.setBounds (140, 88, 72, 36);
    knob.setBounds (43, 143, 136, 136);
}

void ExclaEQEditor::Strip::update()
{
    const bool sel = ed.proc.selected == band;
    const bool on = ed.plain (ed.B (band, "on")) > 0.5f;
    const int type = juce::roundToInt (ed.plain (ed.B (band, "type")));
    if (sel == wasSelected && on == wasOn && type == wasType) return;
    wasSelected = sel; wasOn = on; wasType = type;
    const bool g = eq::hasGain (type);
    freq.setAlpha (on ? 1.0f : 0.45f);
    q.setAlpha (on ? 1.0f : 0.45f);
    gain.setAlpha (on && g ? 1.0f : 0.3f);
    knob.setAlpha (on && g ? 1.0f : 0.3f);
    gain.setEnabled (g); knob.setEnabled (g);
    repaint();
}

void ExclaEQEditor::Strip::paint (juce::Graphics& g)
{
    const bool sel = wasSelected, on = wasOn;
    if (sel)
    {
        const juce::Rectangle<float> o { 2.0f, 0.5f, 214.0f, 302.0f };
        juce::Path p; p.addRoundedRectangle (o, 22.0f);
        juce::DropShadow (col::lime.withAlpha (0.45f), 12, {}).drawForPath (g, p);
        g.setColour (juce::Colour (0xfff7f8f9)); g.fillPath (p);
        g.setColour (col::lime); g.strokePath (p, juce::PathStrokeType (2.4f));
    }
    const juce::Rectangle<float> head { 9.0f, 8.0f, 200.0f, 42.0f };
    if (sel) { juce::Path p; p.addRoundedRectangle (head, 21.0f); juce::DropShadow (col::lime.withAlpha (0.5f), 10, { 0, 2 }).drawForPath (g, p); }
    draw::chrome (g, head, 21.0f, sel, false);
    const juce::Colour txt = on ? col::ink : juce::Colour (0xff8a9097);
    draw::text (g, juce::String (band + 1), { 9.0f, 8.0f, 124.0f, 42.0f }, Fonts::inter (26.0f, 800), txt);
    powerIcon (g, { 163.0f, 29.0f }, 9.5f, on ? col::ink : juce::Colour (0xff8a9097));
    const auto lf = Fonts::inter (15.0f, 700);
    kit::centred (g, "FREQ", 48.0f, 79.0f, lf, txt);
    kit::centred (g, "Q", 113.0f, 79.0f, lf, txt);
    kit::centred (g, "GAIN", 176.0f, 79.0f, lf, txt);
}

void ExclaEQEditor::Strip::mouseDown (const juce::MouseEvent& e)
{
    if (e.position.y < 52.0f && e.position.x > 134.0f)
    {
        ed.setPlain (ed.B (band, "on"), ed.plain (ed.B (band, "on")) > 0.5f ? 0.0f : 1.0f);
        return;
    }
    ed.select (band);
    if (e.mods.isPopupMenu()) ed.showBandMenu (band, this);
}

//==============================================================================
void ExclaEQEditor::Menu::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    raised (g, r, r.getHeight() * 0.42f);
    const int v = value ? value() : 0;
    const auto t = items ? items()[v] : juce::String();
    auto area = r.reduced (12.0f, 0.0f).withTrimmedRight (24.0f);
    if (icon) { icon (g, area.removeFromLeft (30.0f).reduced (0.0f, 13.0f), v); area.removeFromLeft (7.0f); }
    g.setColour (col::ink); g.setFont (Fonts::inter (fontPx, 700));
    g.drawText (t, area, icon ? juce::Justification::centredLeft : juce::Justification::centred, true);
    chevronDown (g, { r.getRight() - 24.0f, r.getCentreY() }, 1.0f, col::ink);
}

void ExclaEQEditor::Menu::mouseDown (const juce::MouseEvent&)
{
    if (! items) return;
    const auto list = items();
    const int v = value ? value() : 0;
    juce::PopupMenu m;
    for (int i = 0; i < list.size(); ++i) m.addItem (list[i], true, i == v, [this, i] { if (choose) choose (i); repaint(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()));
}

void ExclaEQEditor::BandSelector::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    raised (g, r, r.getHeight() * 0.5f);
    const float side = 60.0f;
    g.setColour (col::divider);
    g.fillRect (r.getX() + side, r.getY() + 10.0f, 1.0f, r.getHeight() - 20.0f);
    g.fillRect (r.getRight() - side, r.getY() + 10.0f, 1.0f, r.getHeight() - 20.0f);
    chevronSide (g, { r.getX() + side * 0.5f, r.getCentreY() }, -1, col::ink);
    chevronSide (g, { r.getRight() - side * 0.5f, r.getCentreY() }, 1, col::ink);
    const int b = ed.proc.selected;
    const int t = juce::roundToInt (ed.plain (ed.B (b, "type")));
    draw::text (g, "Band " + juce::String (b + 1) + juce::String::fromUTF8 ("  \xc2\xb7  ") + typeName (t), r.reduced (side, 0.0f), Fonts::inter (20.0f, 700), col::ink);
}

void ExclaEQEditor::BandSelector::mouseDown (const juce::MouseEvent& e)
{
    const int b = ed.proc.selected;
    if (e.position.x < 60.0f) { ed.select ((b + eq::kBands - 1) % eq::kBands); return; }
    if (e.position.x > (float) getWidth() - 60.0f) { ed.select ((b + 1) % eq::kBands); return; }
    juce::PopupMenu m;
    for (int i = 0; i < eq::kBands; ++i)
    {
        const int t = juce::roundToInt (ed.plain (ed.B (i, "type")));
        juce::String s = "Band " + juce::String (i + 1) + "   " + typeName (t) + "   " + excla::fmt::hz (ed.plain (ed.B (i, "freq")));
        if (eq::hasGain (t)) s << "   " << signedDb (ed.plain (ed.B (i, "gain")));
        m.addItem (s, true, i == b, [this, i] { ed.select (i); });
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()));
}

//==============================================================================
void ExclaEQEditor::HistoryPill::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    raised (g, r, r.getHeight() * 0.5f);
    auto arrow = [&g] (juce::Point<float> c, bool redo, bool ok)
    {
        juce::Path p; p.addCentredArc (c.x, c.y + 2.0f, 10.0f, 10.0f, 0, -1.57f, 1.9f, true);
        juce::Path head; head.addTriangle (c.x - 16.5f, c.y - 1.0f, c.x - 3.5f, c.y - 1.0f, c.x - 10.0f, c.y + 8.0f);
        if (redo) { const auto t = juce::AffineTransform::scale (-1.0f, 1.0f, c.x, c.y); p.applyTransform (t); head.applyTransform (t); }
        g.setColour (ok ? col::ink : juce::Colour (0xffa9aeb4));
        g.strokePath (p, { 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.fillPath (head);
    };
    arrow ({ r.getX() + r.getWidth() * 0.28f, r.getCentreY() }, false, undoOk);
    arrow ({ r.getX() + r.getWidth() * 0.72f, r.getCentreY() }, true, redoOk);
}

void ExclaEQEditor::HistoryPill::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    if (e.position.x < (float) getWidth() * 0.5f) ed.proc.undo(); else ed.proc.redo();
}

void ExclaEQEditor::ABPill::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    raised (g, r, r.getHeight() * 0.5f);
    const int ab = ed.proc.abSlot();
    const auto f = Fonts::inter (24.0f, 800);
    const juce::Rectangle<float> a { 3.0f, 3.0f, 40.0f, r.getHeight() - 4.0f }, b { 52.0f, 3.0f, 34.0f, r.getHeight() - 4.0f };
    auto lit = [&g] (juce::Rectangle<float> box)
    {
        juce::Path p; p.addRoundedRectangle (box, 14.0f);
        juce::DropShadow (col::lime.withAlpha (0.5f), 8, {}).drawForPath (g, p);
        draw::chrome (g, box, 14.0f, true, false, false);
    };
    lit (ab == 0 ? a : b);
    draw::text (g, "A", a, f, col::ink);
    draw::text (g, "/", { 41.0f, 3.0f, 14.0f, r.getHeight() - 4.0f }, Fonts::inter (24.0f, 600), col::ink);
    draw::text (g, "B", b, f, col::ink);
    draw::text (g, "Copy", { 92.0f, 3.0f, 62.0f, r.getHeight() - 4.0f }, Fonts::inter (22.0f, 700), flash > 0 ? col::limeEdge : col::ink);
}

void ExclaEQEditor::ABPill::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition())) return;
    if (e.position.x < 90.0f) ed.proc.switchAB();
    else { ed.proc.copyAB(); flash = 12; }
    repaint();
}

void ExclaEQEditor::IconToggle::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = isOn && isOn();
    if (dark)
    {
        g.setColour (on ? col::lime.withAlpha (0.25f) : juce::Colour (0xff2b2d29)); g.fillRoundedRectangle (r, 10.0f);
        g.setColour (on ? col::lime : juce::Colour (0xff474b44)); g.drawRoundedRectangle (r, 10.0f, 1.2f);
    }
    else if (on)
    {
        juce::Path p; p.addRoundedRectangle (r, 18.0f);
        juce::DropShadow (col::lime.withAlpha (0.5f), 10, { 0, 2 }).drawForPath (g, p);
        draw::chrome (g, r, 18.0f, true, false);
    }
    else raised (g, r, 18.0f);
    if (icon) icon (g, r, on);
}

//==============================================================================
ExclaEQEditor::BareValue::BareValue (juce::RangedAudioParameter& p, std::function<juce::String (float)> text)
    : param (p), att (p, [this] (float) { repaint(); }), textFor (std::move (text))
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void ExclaEQEditor::BareValue::paint (juce::Graphics& g)
{
    if (editor != nullptr) return;
    draw::text (g, textFor (param.convertFrom0to1 (param.getValue())), getLocalBounds().toFloat(), Fonts::inter (20.0f, 700), col::ink);
}

void ExclaEQEditor::BareValue::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isAltDown()) { att.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); return; }
    dragging = true; startNorm = param.getValue(); att.beginGesture();
}

void ExclaEQEditor::BareValue::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float span = e.mods.isShiftDown() ? 1500.0f : 300.0f;
    att.setValueAsPartOfGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, startNorm - (float) e.getDistanceFromDragStartY() / span)));
}

void ExclaEQEditor::BareValue::mouseUp (const juce::MouseEvent&) { if (dragging) att.endGesture(); dragging = false; }

void ExclaEQEditor::BareValue::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float step = (e.mods.isShiftDown() ? 0.002f : 0.01f) * (w.deltaY > 0 ? 1.0f : w.deltaY < 0 ? -1.0f : 0.0f);
    att.setValueAsCompleteGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValue() + step)));
}

void ExclaEQEditor::BareValue::mouseDoubleClick (const juce::MouseEvent&)
{
    dragging = false;
    editor = std::make_unique<juce::TextEditor>();
    editor->setJustification (juce::Justification::centred);
    editor->setFont (Fonts::inter (20.0f, 700));
    editor->setText (param.getCurrentValueAsText(), false);
    editor->selectAll();
    editor->onReturnKey = [this] { commit(); };
    editor->onFocusLost = [this] { commit(); };
    // (the SafePointer is made here, outside the inner lambda: MSVC mis-reads 'this' in a nested init-capture)
    editor->onEscapeKey = [safe = juce::Component::SafePointer<BareValue> (this)] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->editor.reset(); safe->repaint(); } }); };
    addAndMakeVisible (*editor);
    editor->setBounds (getLocalBounds().reduced (2));
    editor->grabKeyboardFocus();
    repaint();
}

void ExclaEQEditor::BareValue::commit()
{
    if (editor == nullptr) return;
    const auto t = editor->getText().trim();
    if (t.containsAnyOf ("0123456789")) att.setValueAsCompleteGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param.getValueForText (t))));
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<BareValue> (this)] { if (safe != nullptr) { safe->editor.reset(); safe->repaint(); } });
}

//==============================================================================
ExclaEQEditor::ExclaEQEditor (ExclaEQProcessor& p)
    : EditorBase (p, kW, kH, p.uiScale), proc (p), display (*this), bandSel (*this), history (*this), abPill (*this),
      scaleVal (P (EqIDs::scale), [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; }),
      outVal (P (EqIDs::output), [] (float v) { return juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; })
{
    proc.editorOpen = true;
    canvas.paintStatic = [this] (juce::Graphics& g) { paintArtwork (g); };
    canvas.addAndMakeVisible (display);
    for (int b = 0; b < eq::kBands; ++b)
    {
        strips.push_back (std::make_unique<Strip> (*this, b));
        canvas.addAndMakeVisible (*strips.back());
    }

    // the selected band's shape / slope / placement
    auto bandParam = [this] (const char* w) -> juce::RangedAudioParameter& { return B (proc.selected, w); };
    typeMenu.value = [this, bandParam] { return juce::roundToInt (plain (bandParam ("type"))); };
    typeMenu.items = [] { juce::StringArray s; for (int i = 0; i < eq::kNumTypes; ++i) s.add (typeName (i)); return s; };
    typeMenu.choose = [this, bandParam] (int i) { setPlain (bandParam ("type"), (float) i); };
    typeMenu.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, int t) { shapeIcon (g, r, t, col::ink); };
    typeMenu.fontPx = 16.0f;
    typeMenu.setTooltip ("The selected band's shape: bell, shelves, cuts, notch, band pass or tilt");
    slopeMenu.value = [this, bandParam] { return juce::roundToInt (plain (bandParam ("slope"))); };
    slopeMenu.items = [this, bandParam]
    {
        juce::StringArray s;
        const bool has = eq::hasSlope (juce::roundToInt (plain (bandParam ("type"))));
        for (int i = 0; i < eq::kNumSlopes; ++i) s.add (has ? juce::String (eq::kSlopes[i]) + " dB/oct" : juce::String::fromUTF8 ("\xe2\x80\x94"));
        return s;
    };
    slopeMenu.choose = [this, bandParam] (int i) { setPlain (bandParam ("slope"), (float) i); };
    slopeMenu.setTooltip ("The selected band's slope (shelves, cuts, band pass and tilt): 6 to 96 dB per octave");
    placeMenu.value = [this, bandParam] { return juce::roundToInt (plain (bandParam ("place"))); };
    placeMenu.items = [] { return juce::StringArray { "Stereo", "Mid", "Side", "Left", "Right" }; };
    placeMenu.choose = [this, bandParam] (int i) { setPlain (bandParam ("place"), (float) i); };
    placeMenu.setTooltip ("Where the selected band works: both channels, the middle, the sides, or one channel");
    analyzerMenu.value = [this] { return proc.analyzer.load(); };
    analyzerMenu.items = [] { return juce::StringArray { "Off", "Pre", "Post", "Pre+Post" }; };
    analyzerMenu.choose = [this] (int i) { proc.analyzer = i; };
    analyzerMenu.setTooltip ("The spectrum analyzer: before the EQ (dark), after it (light), both or off");
    for (auto* m : { &typeMenu, &slopeMenu, &placeMenu, &analyzerMenu }) canvas.addAndMakeVisible (m);
    canvas.addAndMakeVisible (bandSel);
    canvas.addAndMakeVisible (history);
    canvas.addAndMakeVisible (abPill);
    history.setTooltip ("Undo / redo");
    abPill.setTooltip ("A / B: two settings to compare. COPY puts this one into the other slot.");

    soloBtn.isOn = [this] { return soloOn; };
    soloBtn.onClick = [this] { soloOn = ! soloOn; };
    soloBtn.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        juce::Path band; band.addCentredArc (c.x, c.y + 2.0f, 12.0f, 12.0f, 0, -1.75f, 1.75f, true);
        g.setColour (col::ink); g.strokePath (band, { 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        g.fillRoundedRectangle (c.x - 14.5f, c.y + 1.0f, 7.0f, 12.0f, 2.5f);
        g.fillRoundedRectangle (c.x + 7.5f, c.y + 1.0f, 7.0f, 12.0f, 2.5f);
    };
    soloBtn.setTooltip ("SOLO: hear only the selected band's region");
    autoBtn.isOn = [this] { return plain (P (EqIDs::autoGain)) > 0.5f; };
    autoBtn.onClick = [this] { setPlain (P (EqIDs::autoGain), plain (P (EqIDs::autoGain)) > 0.5f ? 0.0f : 1.0f); };
    autoBtn.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        g.setColour (col::ink);
        g.fillRoundedRectangle (c.x - 12.0f, c.y - 12.0f, 24.0f, 3.5f, 1.5f);
        juce::Path tray; tray.startNewSubPath (c.x - 12.0f, c.y - 3.0f); tray.lineTo (c.x - 12.0f, c.y + 11.0f); tray.lineTo (c.x + 12.0f, c.y + 11.0f); tray.lineTo (c.x + 12.0f, c.y - 3.0f);
        g.strokePath (tray, { 3.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded });
        g.fillRect (c.x - 5.0f, c.y + 2.0f, 10.0f, 3.0f);
    };
    autoBtn.setTooltip ("AUTO GAIN: keeps the level about the same as you boost or cut");
    expandBtn.isOn = [] { return false; };
    expandBtn.onClick = [this]
    {
        const float target = uiScale < 0.95f ? 1.0f : 0.6f;
        setSize (juce::roundToInt (kW * target), juce::roundToInt (kH * target));
    };
    expandBtn.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        g.setColour (col::ink);
        g.drawLine (c.x - 10.0f, c.y - 10.0f, c.x + 10.0f, c.y + 10.0f, 2.8f);
        juce::Path h;
        h.addTriangle (c.x - 13.0f, c.y - 13.0f, c.x - 2.0f, c.y - 13.0f, c.x - 13.0f, c.y - 2.0f);
        h.addTriangle (c.x + 13.0f, c.y + 13.0f, c.x + 2.0f, c.y + 13.0f, c.x + 13.0f, c.y + 2.0f);
        g.fillPath (h);
    };
    expandBtn.setTooltip ("Full size / smaller window");
    sketchBtn.dark = true;
    sketchBtn.isOn = [this] { return sketching; };
    sketchBtn.onClick = [this] { sketching = ! sketching; };
    sketchBtn.icon = [] (juce::Graphics& g, juce::Rectangle<float> r, bool)
    {
        const auto c = r.getCentre();
        juce::Path pen;
        pen.addRoundedRectangle (-3.5f, -14.0f, 7.0f, 21.0f, 1.5f);
        pen.addTriangle (-3.5f, 8.5f, 3.5f, 8.5f, 0.0f, 15.0f);
        pen.applyTransform (juce::AffineTransform::rotation (0.75f).translated (c.x, c.y));
        g.setColour (col::lime); g.fillPath (pen);
    };
    sketchBtn.setTooltip ("EQ SKETCH: draw the curve you want across the display; the gain bands follow it. Click again to stop.");
    for (auto* t : { &soloBtn, &autoBtn, &expandBtn, &sketchBtn }) canvas.addAndMakeVisible (t);
    canvas.addAndMakeVisible (scaleVal);
    canvas.addAndMakeVisible (outVal);
    scaleVal.setTooltip ("GAIN SCALE: scales every band's gain (0 to 200 %). Drag, scroll, double-click to type, alt-click resets.");
    outVal.setTooltip ("OUTPUT: the level after the EQ (-36 to +36 dB). Drag, scroll, double-click to type, alt-click resets.");

    attachHeader (proc.apvts, EqIDs::power, proc.presetNames(),
                  [this] { return proc.getPresetIndex(); }, [this] (int i) { proc.applyPreset (i); });
    presetBar.fontPx = 23.0f;
    guide.title = "EXCLA EQ";
    guide.subtitle = "SIX BAND PARAMETRIC EQUALIZER";
    guide.cardW = 1240.0f; guide.cardH = 820.0f; guide.headW = 190.0f;
    guide.lines = {
        "POINTS  Drag a point for frequency and gain (shift for fine moves), scroll on it for Q, double-click it to switch the band off, right-click it for its shape, slope and placement.",
        "BANDS  Each strip shows a band's frequency, Q and gain (drag, scroll or double-click to type) and its gain knob. Click the number to select it, the power icon to switch it off.",
        "SHAPES  Bell, low and high shelf, low and high cut, notch, band pass and tilt. Shelves, cuts and tilt take slopes from 6 to 96 dB/oct; Q above 1 adds a bump at the corner.",
        "PLACEMENT  A band can work on both channels, the middle (Mid), the sides (Side), or just the left or right channel.",
        "ANALYZER  The spectrum before (dark) and after (light) the EQ. The right scale and meter show the output level; click the readout above it to reset the peak.",
        "SKETCH  Click the pencil, draw the curve you want, and the gain bands follow it.",
        "TOOLS  12 dB sets the display range (3, 6, 12 or 30 dB). SOLO plays the selected band's region alone. AUTO GAIN keeps the level steady. 100% scales all gains; then OUTPUT.",
        "A / B  Two settings to compare; COPY puts this one into the other. Undo and redo cover every change. Zero latency: nothing to compensate.",
    };

    layout();
    finishSetup (proc.uiScale, 0.4f, 1.0f);
}

ExclaEQEditor::~ExclaEQEditor()
{
    stopTimer();
    proc.editorOpen = false;
    proc.solo = -1;
}

void ExclaEQEditor::layout()
{
    history.setBounds (655, 22, 115, 52);
    abPill.setBounds (787, 22, 160, 52);
    presetBar.setBounds (972, 22, 352, 52);
    power.setBounds (1358, 14, 70, 70);
    gear.setBounds (1444, 16, 66, 66);
    display.setBounds (32, 112, 1473, 445);
    sketchBtn.setBounds (52, 492, 48, 48);
    for (int b = 0; b < eq::kBands; ++b) strips[(size_t) b]->setBounds (220 + 218 * b, 582, 218, 304);
    typeMenu.setBounds (33, 648, 172, 48);
    slopeMenu.setBounds (33, 788, 172, 48);
    placeMenu.setBounds (30, 922, 175, 56);
    bandSel.setBounds (488, 922, 348, 56);
    analyzerMenu.setBounds (990, 922, 158, 56);
    soloBtn.setBounds (1166, 922, 58, 56);
    autoBtn.setBounds (1230, 922, 58, 56);
    scaleVal.setBounds (1299, 926, 66, 48);
    outVal.setBounds (1367, 926, 70, 48);
    expandBtn.setBounds (1450, 922, 58, 56);
}

void ExclaEQEditor::paintArtwork (juce::Graphics& g)
{
    kit::background (g, kW, kH);
    kit::lockup (g, 57.0f, 50.0f, 150.0f, "EXCLA EQ");

    // the display
    kit::card (g, { 12.0f, 96.0f, 1512.0f, 474.0f }, 34.0f);
    const juce::Rectangle<float> screen { 32.0f, 112.0f, 1473.0f, 445.0f };
    {
        juce::Path p; p.addRoundedRectangle (screen, 22.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.30f), 12, { 0, 3 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (kScreenTop, 0, screen.getY(), kScreenBottom, 0, screen.getBottom(), false));
        g.fillPath (p);
        g.saveState(); g.reduceClipRegion (p);
        // grid: every frequency decade step, every label step of the range
        for (float dec : { 10.0f, 100.0f, 1000.0f, 10000.0f })
            for (int m = 1; m <= 9; ++m)
            {
                const float x = xForHz (dec * (float) m);
                if (x < 34.0f || x > 1392.0f || dec * (float) m > 30000.0f) continue;
                g.setColour (juce::Colours::white.withAlpha (m == 1 ? 0.075f : 0.04f));
                g.fillRect (x, 116.0f, 1.0f, 437.0f);
            }
        const float r = rangeDb (proc.range), step = proc.range == 3 ? 10.0f : r / 4.0f;
        const float st = proc.range == 0 ? 1.0f : (proc.range == 1 ? 2.0f : step);
        for (float v = -r; v <= r + 0.01f; v += st)
        {
            const float y = yForGain (v);
            g.setColour (juce::Colours::white.withAlpha (std::abs (v) < 0.01f ? 0.09f : 0.045f));
            g.fillRect (36.0f, y, 1356.0f, 1.0f);
        }
        for (float y = 140.0f; y < 557.0f; y += 39.5f) { g.setColour (juce::Colours::white.withAlpha (0.018f)); g.fillRect (36.0f, y, 1356.0f, 1.0f); }
        g.restoreState();

        // gain labels (the top one sits under the range chip)
        const auto gf = Fonts::inter (22.0f, 600);
        for (float v = -r; v < r - 0.01f; v += st)
        {
            const juce::String t = std::abs (v) < 0.01f ? juce::String ("0") : (v > 0 ? "+" : juce::String::fromUTF8 ("\xe2\x88\x92")) + juce::String (juce::roundToInt (std::abs (v)));
            draw::textAt (g, t, 1377.0f - draw::textWidth (gf, t), yForGain (v) + 8.0f, gf, kGainText);
        }
        // level labels for the analyzer and the meter
        const auto lf = Fonts::inter (20.0f, 500);
        for (float v : { 0.0f, -10.0f, -20.0f, -30.0f, -40.0f, -50.0f, -60.0f, -80.0f, -90.0f })
        {
            const juce::String t = std::abs (v) < 0.01f ? juce::String ("0") : juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (juce::roundToInt (-v));
            draw::textAt (g, t, 1446.0f - draw::textWidth (lf, t), yForLevel (v) + 7.0f, lf, kLevelText);
        }
        // the range chip
        const juce::Rectangle<float> chip { 1295.0f, 130.0f, 95.0f, 36.0f };
        g.setColour (juce::Colour (0xff262824)); g.fillRoundedRectangle (chip, 10.0f);
        g.setColour (juce::Colour (0xff4b4e47)); g.drawRoundedRectangle (chip, 10.0f, 1.2f);
        draw::text (g, juce::String (juce::roundToInt (r)) + " dB", chip, Fonts::inter (22.0f, 700), kGainText);
    }

    // the band strips
    kit::card (g, { 12.0f, 578.0f, 1512.0f, 316.0f }, 34.0f);
    kit::card (g, { 20.0f, 588.0f, 194.0f, 296.0f }, 26.0f);
    const auto tf = Fonts::inter (23.0f, 800);
    draw::textAt (g, "TYPE", 45.0f, 629.0f, tf, col::ink);
    draw::textAt (g, "SLOPE", 45.0f, 770.0f, tf, col::ink);
    for (int k = 1; k < eq::kBands; ++k) kit::vDivider (g, 220.0f + 218.0f * (float) k - 1.0f, 602.0f, 866.0f);

    // the bottom bar
    kit::card (g, { 12.0f, 906.0f, 1512.0f, 92.0f }, 34.0f);
    raised (g, { 228.0f, 922.0f, 152.0f, 56.0f }, 22.0f);
    draw::text (g, "Zero Latency", { 228.0f, 922.0f, 152.0f, 56.0f }, Fonts::inter (20.0f, 700), col::ink);
    draw::textAt (g, "Analyzer:", 886.0f, 956.0f, Fonts::inter (20.0f, 700), col::ink);
    raised (g, { 1295.0f, 922.0f, 145.0f, 56.0f }, 22.0f);
}

void ExclaEQEditor::timerCallback()
{
    proc.historyTick();
    const auto s = proc.readSettings();
    bool changed = first || ! same (s, lastSettings);
    if (proc.range != lastRange) { lastRange = proc.range; canvas.invalidate(); changed = true; }
    if (proc.selected != lastSelected) { lastSelected = proc.selected; changed = true; bandSel.repaint(); }
    lastSettings = s;
    first = false;
    proc.solo = soloOn ? proc.selected : -1;
    display.refresh (changed);
    if (changed) bandSel.repaint();
    for (auto& st : strips) st->update();
    for (auto* m : { &typeMenu, &slopeMenu, &placeMenu, &analyzerMenu }) m->poll();
    for (auto* t : { &soloBtn, &autoBtn, &sketchBtn }) t->poll();
    const bool u = proc.canUndo(), r = proc.canRedo();
    if (u != history.undoOk || r != history.redoOk) { history.undoOk = u; history.redoOk = r; history.repaint(); }
    if (abPill.flash > 0 && --abPill.flash == 0) abPill.repaint();
    if (proc.abSlot() != lastAb) { lastAb = proc.abSlot(); abPill.repaint(); }
    refreshPresetName (proc.getPresetIndex());
}
