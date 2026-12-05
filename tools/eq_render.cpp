// Offline checks for the EXCLA EQ engine: transparent when flat, every shape where it belongs (measured with sines
// and against the curve the display draws), slopes, mid / side placement, gain scale, auto gain, solo, EQ sketch,
// smooth automation, other sample rates, silence, stability under random automation and speed.
#include "../EQ/Source/dsp/EQEngine.h"
#include <chrono>
#include <random>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace excla::eq;
static constexpr double kPi = excla::dsp::kPi;

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, int block = 256)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block)
    {
        const int m = (int) std::min<size_t> ((size_t) block, L.size() - i);
        float* p[2] = { L.data() + i, R.data() + i };
        e.process (p, m);
    }
}
static double rmsDb (const std::vector<float>& y, size_t a, size_t b)
{
    double s = 0.0; for (size_t i = a; i < b; ++i) s += (double) y[i] * y[i];
    return 10.0 * std::log10 (s / (double) (b - a) + 1e-30);
}
static Settings flat()
{
    Settings s;
    for (auto& b : s.bands) b.on = false;
    return s;
}
// the gain (dB) at a frequency, measured with a sine
static double gainAt (const Settings& s, double hz, double sr = 48000.0)
{
    Engine e; e.setSettings (s); e.prepare (sr, 2);
    const size_t n = (size_t) (sr * 0.6);
    std::vector<float> x (n);
    for (size_t i = 0; i < n; ++i) x[i] = (float) (0.25 * std::sin (2 * kPi * hz * (double) i / sr));
    auto L = x, R = x; run (e, L, R);
    return rmsDb (L, n / 2, n) - rmsDb (x, n / 2, n);
}
static Settings one (int type, float hz, float gain, float q = 1.0f, int slope = 1)
{
    Settings s = flat();
    s.bands[0].on = true; s.bands[0].type = type; s.bands[0].freq = hz; s.bands[0].gain = gain; s.bands[0].q = q; s.bands[0].slope = slope;
    return s;
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };
    auto near = [] (double a, double b, double tol) { return std::abs (a - b) <= tol; };

    // 1. flat is transparent: the default bands (all at 0 dB) and bypass
    {
        Settings s;   // six bands on, 0 dB
        Engine e; e.setSettings (s); e.prepare (48000.0, 2);
        std::vector<float> x (48000), xr (48000); excla::dsp::Noise nz (3);
        for (size_t i = 0; i < x.size(); ++i) { x[i] = 0.5f * nz.next(); xr[i] = 0.5f * nz.next(); }
        auto L = x, R = xr; run (e, L, R, 333);
        double err = 0; for (size_t i = 0; i < x.size(); ++i) err = std::max ({ err, (double) std::abs (L[i] - x[i]), (double) std::abs (R[i] - xr[i]) });
        std::printf ("six bands at 0 dB: largest difference %.2e (no latency)\n", err);
        check (err < 1.0e-5, "a flat curve leaves the sound untouched");
        Settings b = one (Bell, 1000.0f, 12.0f); b.bypassed = true;
        Engine f; f.setSettings (b); f.prepare (48000.0, 2);
        L = x; R = xr; run (f, L, R);
        err = 0; for (size_t i = 0; i < x.size(); ++i) err = std::max (err, (double) std::abs (L[i] - x[i]));
        check (err == 0.0, "bypass is the dry signal");
    }
    // 2. the shapes, measured with sines, and the display's curve agrees with what is heard
    {
        struct Case { const char* name; Settings s; double hz, want, tol; };
        const Case cases[] = {
            { "BELL +6 dB at 1 kHz, at 1 kHz", one (Bell, 1000.0f, 6.0f), 1000.0, 6.0, 0.1 },
            { "BELL +6 dB at 1 kHz, at 100 Hz", one (Bell, 1000.0f, 6.0f), 100.0, 0.0, 0.25 },
            { "BELL -12 dB Q 4 at 3 kHz, at 3 kHz", one (Bell, 3000.0f, -12.0f, 4.0f), 3000.0, -12.0, 0.15 },
            { "LOW SHELF +6 dB at 200 Hz, at 30 Hz", one (LowShelf, 200.0f, 6.0f, 1.0f), 30.0, 6.0, 0.3 },
            { "LOW SHELF +6 dB at 200 Hz, at 200 Hz", one (LowShelf, 200.0f, 6.0f, 1.0f), 200.0, 3.0, 0.3 },
            { "LOW SHELF +6 dB at 200 Hz, at 5 kHz", one (LowShelf, 200.0f, 6.0f, 1.0f), 5000.0, 0.0, 0.2 },
            { "HIGH SHELF -6 dB at 4 kHz (6 dB/oct), at 4 kHz", one (HighShelf, 4000.0f, -6.0f, 1.0f, 0), 4000.0, -3.0, 0.3 },
            { "HIGH CUT 1 kHz 24 dB/oct, at 1 kHz", one (HighCut, 1000.0f, 0.0f, 1.0f, 3), 1000.0, -3.0, 0.2 },
            { "HIGH CUT 1 kHz 24 dB/oct, at 2 kHz", one (HighCut, 1000.0f, 0.0f, 1.0f, 3), 2000.0, -24.1, 0.5 },
            { "HIGH CUT 1 kHz 96 dB/oct, at 2 kHz", one (HighCut, 1000.0f, 0.0f, 1.0f, 7), 2000.0, -96.3, 2.0 },
            { "LOW CUT 100 Hz 6 dB/oct, at 50 Hz", one (LowCut, 100.0f, 0.0f, 1.0f, 0), 50.0, -7.0, 0.3 },
            { "LOW CUT 100 Hz 18 dB/oct, at 50 Hz", one (LowCut, 100.0f, 0.0f, 1.0f, 2), 50.0, -18.1, 0.5 },
            { "NOTCH 1 kHz, at 1 kHz", one (Notch, 1000.0f, 0.0f, 2.0f), 1000.0, -60.0, 20.0 },
            { "BAND PASS 1 kHz, at 1 kHz", one (BandPass, 1000.0f, 0.0f, 1.0f), 1000.0, 0.0, 0.2 },
            { "TILT +6 dB at 1 kHz, at 20 kHz", one (TiltShelf, 1000.0f, 6.0f, 1.0f, 0), 20000.0, 3.0, 0.4 },
            { "TILT +6 dB at 1 kHz, at 30 Hz", one (TiltShelf, 1000.0f, 6.0f, 1.0f, 0), 30.0, -3.0, 0.4 },
        };
        bool all = true, agree = true;
        for (const auto& c : cases)
        {
            const double g = gainAt (c.s, c.hz), drawn = design (Engine::scaledBand (c.s, 0), 48000.0).magDb (c.hz, 48000.0);
            const bool ok = near (g, c.want, c.tol) || (c.want < -50.0 && g < -40.0);
            std::printf ("%-48s %+7.2f dB (want %+6.1f, drawn %+7.2f)\n", c.name, g, c.want, drawn);
            all = all && ok; agree = agree && (near (g, drawn, 0.15) || (drawn < -40.0 && g < -40.0));
        }
        check (all, "every shape lands where it should");
        check (agree, "the display's curve is what you hear (within 0.15 dB)");
        const double resonant = gainAt (one (HighCut, 1000.0f, 0.0f, 4.0f, 1), 1000.0);
        std::printf ("HIGH CUT 12 dB/oct with Q 4: %+.1f dB at the corner\n", resonant);
        check (resonant > 8.0, "Q adds a resonant peak to a cut");
        // steeper shelves: the same half-gain point, a narrower transition
        const auto s12 = one (LowShelf, 200.0f, 12.0f, 1.0f, 1), s48 = one (LowShelf, 200.0f, 12.0f, 1.0f, 5), s6 = one (LowShelf, 200.0f, 12.0f, 1.0f, 0);
        const double a12 = gainAt (s12, 141.4), b12 = gainAt (s12, 282.8), a48 = gainAt (s48, 141.4), b48 = gainAt (s48, 282.8), m48 = gainAt (s48, 200.0), m6 = gainAt (s6, 200.0);
        std::printf ("LOW SHELF +12 dB at 200 Hz: 12 dB/oct %+.1f / %+.1f dB half an octave below / above; 48 dB/oct %+.1f / %+.1f (and %+.1f at 200); 6 dB/oct %+.1f at 200\n", a12, b12, a48, b48, m48, m6);
        check (a48 > a12 + 1.5 && b48 < b12 - 1.5 && near (m48, 6.0, 0.2) && near (m6, 6.0, 0.2), "steeper shelf slopes narrow the transition around the same point");
    }
    // 3. mid / side placement
    {
        Settings s = one (Bell, 1000.0f, 12.0f); s.bands[0].place = Mid;
        Engine e; e.setSettings (s); e.prepare (48000.0, 2);
        const size_t n = 24000;
        std::vector<float> m (n);
        for (size_t i = 0; i < n; ++i) m[i] = (float) (0.2 * std::sin (2 * kPi * 1000.0 * (double) i / 48000.0));
        auto L = m, R = m; run (e, L, R);
        const double midGain = rmsDb (L, n / 2, n) - rmsDb (m, n / 2, n);
        Engine f; f.setSettings (s); f.prepare (48000.0, 2);
        auto L2 = m; std::vector<float> R2 (n); for (size_t i = 0; i < n; ++i) R2[i] = -m[i];
        run (f, L2, R2);
        const double sideGain = rmsDb (L2, n / 2, n) - rmsDb (m, n / 2, n);
        std::printf ("BELL +12 dB on the MID: centred content %+.2f dB, side content %+.2f dB\n", midGain, sideGain);
        check (near (midGain, 12.0, 0.15) && near (sideGain, 0.0, 0.05), "MID changes only the middle of the image");
        s.bands[0].place = Left;
        Engine g; g.setSettings (s); g.prepare (48000.0, 2);
        auto L3 = m, R3 = m; run (g, L3, R3);
        std::printf ("on the LEFT: left %+.2f dB, right %+.2f dB\n", rmsDb (L3, n / 2, n) - rmsDb (m, n / 2, n), rmsDb (R3, n / 2, n) - rmsDb (m, n / 2, n));
        check (near (rmsDb (L3, n / 2, n) - rmsDb (m, n / 2, n), 12.0, 0.15) && near (rmsDb (R3, n / 2, n) - rmsDb (m, n / 2, n), 0.0, 0.01), "LEFT changes only the left");
    }
    // 4. gain scale, output, auto gain, solo
    {
        Settings s = one (Bell, 1000.0f, 12.0f); s.scale = 50.0f; s.outDb = -2.0f;
        const double g = gainAt (s, 1000.0);
        std::printf ("BELL +12 dB at GAIN SCALE 50 %%, OUTPUT -2 dB: %+.2f dB at 1 kHz\n", g);
        check (near (g, 4.0, 0.15), "GAIN SCALE scales the bands; OUTPUT trims");
        // pink-ish noise through a big high shelf, with and without AUTO GAIN
        auto level = [] (const Settings& st)
        {
            Engine e; e.setSettings (st); e.prepare (48000.0, 2);
            std::vector<float> x (96000); excla::dsp::Noise nz (7);
            double b0 = 0, b1 = 0, b2 = 0;
            for (auto& v : x) { const double w = nz.next(); b0 = 0.99765 * b0 + w * 0.0990460; b1 = 0.96300 * b1 + w * 0.2965164; b2 = 0.57000 * b2 + w * 1.0526913; v = (float) (0.1 * (b0 + b1 + b2 + w * 0.1848)); }
            auto L = x, R = x; run (e, L, R);
            return rmsDb (L, 48000, 96000) - rmsDb (x, 48000, 96000);
        };
        Settings h = one (HighShelf, 1000.0f, 9.0f, 1.0f);
        const double plain = level (h); h.autoGain = true; const double comp = level (h);
        std::printf ("HIGH SHELF +9 dB on pink noise: %+.1f dB, with AUTO GAIN %+.1f dB\n", plain, comp);
        check (plain > 4.0 && std::abs (comp) < 1.5, "AUTO GAIN keeps the level about the same");
        Settings so = one (Bell, 1000.0f, 0.0f, 2.0f); so.solo = 0;
        const double at = gainAt (so, 1000.0), off = gainAt (so, 100.0);
        std::printf ("SOLO band 1 (1 kHz, Q 2): 1 kHz %+.1f dB, 100 Hz %+.1f dB\n", at, off);
        check (near (at, 0.0, 0.3) && off < -20.0, "SOLO plays only the band's region");
    }
    // 4b. EQ SKETCH: the gain bands follow a drawn curve
    {
        // a curve drawn from the plugin's default bands with three gains changed; the fit starts from all at 0 dB
        Settings want, s;
        want.bands[1].gain = 6.0f; want.bands[3].gain = -4.0f; want.bands[5].gain = 2.0f;
        const float hz[] = { 92.0f, 250.0f, 1000.0f, 2500.0f, 5000.0f, 11000.0f };
        for (int b = 0; b < kBands; ++b) { s.bands[(size_t) b].freq = hz[b]; want.bands[(size_t) b].freq = hz[b]; }
        s.bands[0].type = want.bands[0].type = LowShelf; s.bands[5].type = want.bands[5].type = HighShelf;
        std::vector<std::pair<double, float>> target;
        for (int i = 0; i <= 120; ++i)
        {
            const double f = 30.0 * std::pow (600.0, i / 120.0);
            double db = 0.0;
            for (int b = 0; b < kBands; ++b) db += design (Engine::scaledBand (want, b), 48000.0).magDb (f, 48000.0);
            target.emplace_back (f, (float) db);
        }
        fitGains (s, target, 48000.0);
        double worst = 0.0;
        for (int b = 0; b < kBands; ++b) worst = std::max (worst, (double) std::abs (s.bands[(size_t) b].gain - want.bands[(size_t) b].gain));
        std::printf ("sketch fit: gains %+.1f %+.1f %+.1f %+.1f %+.1f %+.1f (drawn from +0 +6 +0 -4 +0 +2)\n",
                     s.bands[0].gain, s.bands[1].gain, s.bands[2].gain, s.bands[3].gain, s.bands[4].gain, s.bands[5].gain);
        check (worst < 0.5, "EQ SKETCH finds the gains of a drawn curve");
        // six bands stacked on one frequency must not run away
        Settings stack;
        fitGains (stack, target, 48000.0);
        bool sane = true; for (const auto& b : stack.bands) sane = sane && std::isfinite (b.gain) && std::abs (b.gain) < 30.0f;
        std::printf ("six bands all at 1 kHz: gains %+.1f %+.1f %+.1f %+.1f %+.1f %+.1f\n", stack.bands[0].gain, stack.bands[1].gain,
                     stack.bands[2].gain, stack.bands[3].gain, stack.bands[4].gain, stack.bands[5].gain);
        check (sane, "overlapping bands share the work instead of running away");
        Settings c; for (int b = 0; b < kBands; ++b) c.bands[(size_t) b].freq = hz[b];
        c.bands[0].type = LowCut; c.bands[0].freq = 100.0f; c.bands[5].type = HighShelf;
        std::vector<std::pair<double, float>> flatTarget;
        for (int i = 0; i <= 60; ++i) flatTarget.emplace_back (300.0 * std::pow (50.0, i / 60.0), 3.0f);
        fitGains (c, flatTarget, 48000.0);
        std::printf ("sketch of a flat +3 dB above 300 Hz with a low cut in place: gains %+.1f %+.1f %+.1f %+.1f %+.1f (cut untouched: %s)\n",
                     c.bands[1].gain, c.bands[2].gain, c.bands[3].gain, c.bands[4].gain, c.bands[5].gain, c.bands[0].gain == 0.0f ? "yes" : "no");
        double e = 0.0;
        for (const auto& t : flatTarget)
        {
            double db = 0.0;
            for (int b = 0; b < kBands; ++b) db += design (Engine::scaledBand (c, b), 48000.0).magDb (t.first, 48000.0);
            e = std::max (e, std::abs (db - t.second));
        }
        std::printf ("  largest miss %.2f dB\n", e);
        check (e < 1.0, "EQ SKETCH follows a curve the bands can make");
    }
    // 5. automation: a fast sweep stays smooth
    {
        Settings s = one (Bell, 100.0f, 12.0f, 2.0f);
        Engine e; e.setSettings (s); e.prepare (48000.0, 2);
        const size_t n = 48000;
        std::vector<float> L (n), R (n);
        for (size_t i = 0; i < n; ++i) L[i] = R[i] = (float) (0.2 * std::sin (2 * kPi * 440.0 * (double) i / 48000.0));
        double jump = 0.0; float prev = 0.0f; bool fin = true;
        for (size_t i = 0; i < n; i += 64)
        {
            s.bands[0].freq = (float) (100.0 * std::pow (100.0, (double) i / n));   // 100 Hz -> 10 kHz in a second
            e.setSettings (s);
            float* p[2] = { L.data() + i, R.data() + i }; e.process (p, 64);
            for (size_t k = i; k < i + 64; ++k) { jump = std::max (jump, (double) std::abs (L[k] - prev)); prev = L[k]; fin = fin && std::isfinite (L[k]); }
        }
        std::printf ("a bell swept 100 Hz -> 10 kHz in one second: largest step between samples %.3f\n", jump);
        check (fin && jump < 0.25, "automation sweeps without clicks");
    }
    // 6. other sample rates
    {
        bool ok = true;
        for (double sr : { 44100.0, 96000.0, 192000.0 })
        {
            const Settings cut = one (HighCut, 5000.0f, 0.0f, 1.0f, 3);
            const double g = gainAt (one (Bell, 1000.0f, 6.0f), 1000.0, sr), corner = gainAt (cut, 5000.0, sr), c = gainAt (cut, 10000.0, sr);
            const double drawn = design (Engine::scaledBand (cut, 0), sr).magDb (10000.0, sr);
            std::printf ("%.1f kHz: BELL +6 at 1 kHz %+.2f dB; HIGH CUT 5 kHz 24 dB/oct: %+.2f dB at 5 kHz, %+.1f dB at 10 kHz (drawn %+.1f)\n", sr / 1000.0, g, corner, c, drawn);
            ok = ok && near (g, 6.0, 0.15) && near (corner, -3.01, 0.1) && c < -23.5 && near (c, drawn, 0.2);
        }
        check (ok, "the same curves at 44.1, 96 and 192 kHz");
    }
    // 7. silence, stability
    {
        Settings s;
        for (int b = 0; b < kBands; ++b) { s.bands[(size_t) b].type = b % 2 ? LowCut : Bell; s.bands[(size_t) b].slope = 7; s.bands[(size_t) b].gain = 30.0f; s.bands[(size_t) b].q = 40.0f; }
        Engine e; e.setSettings (s); e.prepare (48000.0, 2);
        std::vector<float> z (48000, 0.0f), z2 = z; run (e, z, z2);
        float pk = 0; for (float v : z) pk = std::max (pk, std::abs (v));
        check (pk == 0.0f, "silence in, silence out");
        std::vector<float> L (96000), R (96000); excla::dsp::Noise nz (9);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = (i % 3000 == 0) ? 1.0f : 0.3f * nz.next(); R[i] = -L[i]; }
        run (e, L, R, 41);
        bool fin = true; for (float v : L) fin = fin && std::isfinite (v);
        check (fin, "extreme settings (30 dB, Q 40, 96 dB/oct) stay finite");
    }
    // 7b. random settings: after random automation the engine sounds exactly like a fresh one with the final settings
    {
        std::mt19937 rng (5);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        double worst = 0.0; bool fin = true;
        for (int trial = 0; trial < 20; ++trial)
        {
            Engine e; Settings s; e.setSettings (s); e.prepare (48000.0, 2);
            std::vector<float> L (512), R (512); excla::dsp::Noise nz ((uint32_t) trial + 11);
            auto randomise = [&] (Settings& x)
            {
                for (auto& b : x.bands)
                {
                    b.on = u (rng) > 0.2f; b.type = (int) (u (rng) * kNumTypes) % kNumTypes; b.freq = 10.0f * std::pow (3000.0f, u (rng));
                    b.gain = -30.0f + 60.0f * u (rng); b.q = 0.025f * std::pow (1600.0f, u (rng)); b.slope = (int) (u (rng) * kNumSlopes) % kNumSlopes;
                    b.place = 0;
                }
                x.scale = 200.0f * u (rng); x.outDb = -36.0f + 72.0f * u (rng);
            };
            for (int blk = 0; blk < 200; ++blk)   // random automation every block
            {
                if (blk % 3 == 0) { randomise (s); e.setSettings (s); }
                for (int i = 0; i < 512; ++i) { L[(size_t) i] = 0.1f * nz.next(); R[(size_t) i] = L[(size_t) i]; }
                float* p[2] = { L.data(), R.data() }; e.process (p, 512);
                for (float v : L) fin = fin && std::isfinite (v);
            }
            // settle on one random setting and let the tails die away, then compare the impulse response with a fresh engine's
            Settings last = s; randomise (last); e.setSettings (last);
            for (int blk = 0; blk < 940; ++blk)   // 10 s of silence
            {
                std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
                float* p[2] = { L.data(), R.data() }; e.process (p, 512);
            }
            Engine fresh; fresh.setSettings (last); fresh.prepare (48000.0, 2);
            const size_t n = 512 * 282;   // about 3 s, whole blocks
            std::vector<float> a (n, 0.0f), a2 (n, 0.0f), c (n, 0.0f), c2 (n, 0.0f);
            a[0] = a2[0] = c[0] = c2[0] = 1.0f;
            float* pa[2] = { a.data(), a2.data() }; float* pc[2] = { c.data(), c2.data() };
            for (size_t i = 0; i < n; i += 512) { float* qa[2] = { pa[0] + i, pa[1] + i }; float* qc[2] = { pc[0] + i, pc[1] + i }; e.process (qa, 512); fresh.process (qc, 512); }
            double ea = 0.0, ec = 0.0, diff = 0.0, peak = 0.0;
            for (size_t i = 0; i < n; ++i) { ea += (double) a[i] * a[i]; ec += (double) c[i] * c[i]; diff = std::max (diff, (double) std::abs (a[i] - c[i])); peak = std::max (peak, (double) std::abs (c[i])); fin = fin && std::isfinite (a[i]); }
            const double want = 10.0 * std::log10 (ec + 1e-300), got = 10.0 * std::log10 (ea + 1e-300);
            worst = std::max (worst, want < -150.0 ? 0.0 : std::max (std::abs (want - got), diff / std::max (peak, 1e-30) > 1e-2 ? 99.0 : 0.0));
            if (std::getenv ("EQ_DEBUG") != nullptr) std::printf ("trial %d fresh %.3f after automation %.3f, largest difference %.2e of the peak\n", trial, want, got, diff / std::max (peak, 1e-30));
        }
        std::printf ("20 random settings after random automation: the impulse response matches a fresh engine within %.3f dB\n", worst);
        check (fin && worst < 0.05, "stable under random automation: it always settles to exactly the new settings");
    }
    // 8. speed: six 96 dB/oct bands on stereo at 96 kHz
    {
        Settings s;
        for (int b = 0; b < kBands; ++b) { s.bands[(size_t) b].type = b < 3 ? LowCut : HighCut; s.bands[(size_t) b].slope = 7; s.bands[(size_t) b].freq = 30.0f + 3000.0f * (float) b; }
        Engine e; e.setSettings (s); e.prepare (96000.0, 2);
        std::vector<float> L (512), R (512); excla::dsp::Noise nz (1);
        const int blocks = 96000 * 10 / 512;
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i) { L[(size_t) i] = 0.3f * nz.next(); R[(size_t) i] = 0.3f * nz.next(); }
            float* p[2] = { L.data(), R.data() }; e.process (p, 512);
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("speed: 48 sections x 2 channels, 10 s of 96 kHz in %.3f s (%.2f%% of one core)\n", secs, secs * 10.0);
    }
    std::printf ("\n%s (%d failed)\n", fails == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED", fails);
    return fails == 0 ? 0 : 1;
}
