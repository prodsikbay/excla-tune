// Offline checks for the EXCLA VERB engine: dry at MIX 0, the decay time it is asked for (in every mode family and at
// several lengths), BASS MULT, the high shelf, the pre-delay, ATTACK, stereo width, the 1970s bandwidth, NONLIN gating,
// mode switching, stability in every mode and colour at extreme settings, silence, and speed.
#include "../Verb/Source/dsp/VerbEngine.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

using namespace excla::verb;
static constexpr double kPi = excla::dsp::kPi;

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, int block = 512)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block)
    {
        const int m = (int) std::min<size_t> ((size_t) block, L.size() - i);
        float* p[2] = { L.data() + i, R.empty() ? nullptr : R.data() + i };
        e.process (p, m);
    }
}
static double db (double g) { return 10.0 * std::log10 (std::max (g, 1.0e-30)); }   // of an energy
static Settings neutral (int mode, float decay)
{
    Settings s; s.mode = mode; s.color = 2; s.decayS = decay; s.highShelfDb = 0.0f; s.bassMult = 1.0f; s.highCut = 20000.0f;
    s.lowCut = 10.0f; s.modDepth = 10.0f; s.predelayMs = 0.0f; s.mix = 100.0f; s.attack = 0.0f;
    return s;
}
// the impulse response (left out) of a setting
static std::vector<float> impulse (const Settings& s, double seconds, double sr = 48000.0, std::vector<float>* right = nullptr)
{
    Engine e; e.setSettings (s); e.prepare (sr, 2);
    std::vector<float> L ((size_t) (seconds * sr), 0.0f), R = L;
    L[0] = 1.0f; R[0] = 1.0f;
    run (e, L, R);
    if (right) *right = R;
    return L;
}
// RT60 from Schroeder's backward integration (T20: -5 to -25 dB, times 3)
static double rt60 (const std::vector<float>& x, double sr)
{
    std::vector<double> e (x.size());
    double acc = 0.0;
    for (size_t i = x.size(); i-- > 0;) { acc += (double) x[i] * x[i]; e[i] = acc; }
    const double top = e[0];
    double t5 = -1.0, t25 = -1.0;
    for (size_t i = 0; i < e.size(); ++i)
    {
        const double l = db (e[i] / top);
        if (t5 < 0.0 && l <= -5.0) t5 = (double) i / sr;
        if (t25 < 0.0 && l <= -25.0) { t25 = (double) i / sr; break; }
    }
    return t5 < 0.0 || t25 < 0.0 ? -1.0 : 3.0 * (t25 - t5);
}
static std::vector<float> band (const std::vector<float>& x, double hz, double sr, double q = 1.4)
{
    excla::dsp::SVF f; f.set (hz, q, sr);
    std::vector<float> y (x.size());
    for (size_t i = 0; i < x.size(); ++i) y[i] = f.bpNorm (x[i]);
    return y;
}
// the energy above a frequency (an 8th order Butterworth high-pass)
static std::vector<float> above (const std::vector<float>& x, double hz, double sr)
{
    static constexpr double q8[] = { 0.50980, 0.60134, 0.89998, 2.56292 };
    std::vector<float> y = x;
    for (double q : q8) { excla::dsp::SVF f; f.set (hz, q, sr); for (auto& v : y) v = f.hp (v); }
    return y;
}
static double energy (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0.0; for (size_t i = a; i < std::min (b, x.size()); ++i) s += (double) x[i] * x[i]; return s;
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };
    const double sr = 48000.0;

    // 1. MIX 0: the dry signal, untouched
    {
        Settings s; s.mix = 0.0f;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        std::mt19937 rng (1); std::normal_distribution<float> nd (0.0f, 0.2f);
        std::vector<float> L (48000), R (48000);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = nd (rng); R[i] = nd (rng); }
        const auto l0 = L, r0 = R; run (e, L, R);
        check (L == l0 && R == r0, "MIX 0: bit exact dry, no latency");
    }
    // 2. DECAY: the measured RT60 against the setting, across the mode families
    {
        bool ok = true;
        const int modes[] = { 0, 2, 3, 4, 5, 18, 19, 21 };
        std::printf ("RT60 (s) measured for DECAY 1 / 4 / 10 s:\n");
        for (int m : modes)
        {
            std::printf ("  %-16s", kModes[m].name);
            for (float d : { 1.0f, 4.0f, 10.0f })
            {
                const double t = rt60 (impulse (neutral (m, d), d * 1.6 + 0.5, sr), sr);
                std::printf (" %6.2f", t);
                ok = ok && t > d * 0.8 && t < d * 1.25;
            }
            std::printf ("\n");
        }
        check (ok, "the decay time is what DECAY asks for (within 20 %) in every family");
    }
    // 3. BASS MULT: the lows decay that many times longer
    {
        Settings s = neutral (0, 2.0f); s.bassMult = 2.5f; s.bassFreq = 600.0f;
        const auto ir = impulse (s, 8.0, sr);
        const double lo = rt60 (band (ir, 150.0, sr), sr), hi = rt60 (band (ir, 3000.0, sr), sr);
        std::printf ("BASS MULT 2.5 below 600 Hz, DECAY 2 s: RT60 %.2f s at 150 Hz, %.2f s at 3 kHz (ratio %.2f)\n", lo, hi, lo / hi);
        check (lo / hi > 1.8 && lo / hi < 3.2, "BASS MULT sets the low decay against the rest");
    }
    // 4. HIGH SHELF: the cut per pass darkens the tail
    {
        Settings a = neutral (0, 3.0f), b = a; b.highFreq = 4000.0f; b.highShelfDb = -12.0f;
        const auto ia = impulse (a, 2.0, sr), ib = impulse (b, 2.0, sr);
        const size_t t0 = (size_t) (0.5 * sr), t1 = (size_t) (1.0 * sr);
        const double ra = db (energy (band (ia, 10000.0, sr), t0, t1) / energy (band (ia, 1000.0, sr), t0, t1));
        const double rb = db (energy (band (ib, 10000.0, sr), t0, t1) / energy (band (ib, 1000.0, sr), t0, t1));
        std::printf ("10 kHz against 1 kHz in the tail (0.5-1 s): %.1f dB flat, %.1f dB with -12 dB above 4 kHz\n", ra, rb);
        check (rb < ra - 15.0, "HIGH SHELF darkens the tail pass after pass");
    }
    // 5. PRE-DELAY: nothing comes out before it
    {
        Settings s = neutral (2, 2.0f); s.predelayMs = 120.0f;
        const auto ir = impulse (s, 0.5, sr);
        size_t first = 0; while (first < ir.size() && std::abs (ir[first]) < 1.0e-4f) ++first;
        std::printf ("PRE-DELAY 120 ms (Plate): the first sound at %.1f ms\n", (double) first / 48.0);
        check (first >= (size_t) (0.120 * sr) && first < (size_t) (0.125 * sr), "PRE-DELAY holds the reverb back, and it starts right after");
    }
    // 6. ATTACK: a slower onset
    {
        auto centroid = [&] (float att)
        {
            Settings s = neutral (0, 3.0f); s.attack = att;
            const auto ir = impulse (s, 0.4, sr);
            double num = 0.0, den = 0.0;
            for (size_t i = 0; i < ir.size(); ++i) { num += (double) i * ir[i] * ir[i]; den += (double) ir[i] * ir[i]; }
            return num / den / 48.0;
        };
        const double a0 = centroid (0.0f), a1 = centroid (100.0f);
        std::printf ("Concert Hall: the energy centre of the first 400 ms at %.0f ms (ATTACK 0) and %.0f ms (ATTACK 100)\n", a0, a1);
        check (a1 > a0 + 25.0, "ATTACK slows the build-up");
    }
    // 7. stereo: a mono impulse comes back wide
    {
        std::vector<float> R;
        const auto L = impulse (neutral (0, 3.0f), 2.0, sr, &R);
        double lr = 0.0, ll = 0.0, rr = 0.0;
        for (size_t i = 2400; i < L.size(); ++i) { lr += (double) L[i] * R[i]; ll += (double) L[i] * L[i]; rr += (double) R[i] * R[i]; }
        const double corr = lr / std::sqrt (ll * rr);
        std::printf ("left / right correlation of the tail for a centred impulse: %.3f\n", corr);
        check (std::abs (corr) < 0.3, "the reverb is wide (left and right decorrelated)");
    }
    // 8. the 1970s colour: 10 kHz bandwidth
    {
        Settings a = neutral (2, 2.0f); a.color = 0;
        Settings b = a; b.color = 2;
        const auto ia = impulse (a, 1.0, sr), ib = impulse (b, 1.0, sr);
        const double ra = db (energy (above (ia, 13000.0, sr), 0, ia.size()) / energy (ia, 0, ia.size()));
        const double rb = db (energy (above (ib, 13000.0, sr), 0, ib.size()) / energy (ib, 0, ib.size()));
        std::printf ("the share of the reverb above 13 kHz: %.1f dB in 1970s, %.1f dB in Now\n", ra, rb);
        check (ra < rb - 30.0, "1970s cuts the bandwidth to 10 kHz");
    }
    // 9. NONLIN: gated and reverse
    {
        Settings g = neutral (14, 2.0f); g.attack = 0.0f;   // gated, about 0.58 s long
        const auto ig = impulse (g, 1.5, sr);
        const double in = energy (ig, (size_t) (0.1 * sr), (size_t) (0.5 * sr)), after = energy (ig, (size_t) (0.75 * sr), ig.size());
        Settings r = g; r.attack = 100.0f;
        const auto ir = impulse (r, 1.5, sr);
        const double early = energy (ir, 0, (size_t) (0.2 * sr)), late = energy (ir, (size_t) (0.35 * sr), (size_t) (0.55 * sr));
        std::printf ("NONLIN gated: after the gate %.1f dB under the body; reverse: the end %.1f dB over the start\n", db (after / in), db (late / early));
        check (db (after / in) < -40.0 && db (late / early) > 6.0, "NONLIN gates (ATTACK 0) and reverses (ATTACK 100)");
    }
    // 10. switching modes while playing: no blow-up, no click
    {
        Settings s; Engine e; e.setSettings (s); e.prepare (sr, 2);
        std::mt19937 rng (3); std::normal_distribution<float> nd (0.0f, 0.1f);
        double jump = 0.0, prev = 0.0; bool fin = true;
        for (int blk = 0; blk < 600; ++blk)
        {
            if (blk % 40 == 0) { s.mode = (blk / 40) % kNumModes; s.color = (blk / 40) % 3; e.setSettings (s); }
            std::vector<float> L (256), R (256);
            for (size_t i = 0; i < L.size(); ++i) { L[i] = nd (rng); R[i] = nd (rng); }
            run (e, L, R, 256);
            for (float v : L) { fin = fin && std::isfinite (v); jump = std::max (jump, std::abs ((double) v - prev)); prev = v; }
        }
        std::printf ("cycling through all 22 modes and 3 colours while playing: largest step %.3f\n", jump);
        check (fin && jump < 2.0, "mode and colour changes crossfade cleanly");
    }
    // 11. stability: every mode and colour at the extremes, then silence
    {
        bool fin = true; double worst = 0.0, tail = 0.0;
        for (int m = 0; m < kNumModes; ++m)
            for (int c = 0; c < 3; ++c)
            {
                Settings s; s.mode = m; s.color = c; s.decayS = 70.0f; s.bassMult = 4.0f; s.bassFreq = 10000.0f; s.highShelfDb = 0.0f;
                s.size = (m % 2) ? 0.0f : 100.0f; s.modDepth = 100.0f; s.modRate = 10.0f; s.lateDiff = 100.0f; s.earlyDiff = 100.0f;
                s.highCut = 20000.0f; s.lowCut = 10.0f; s.attack = 100.0f;
                Engine e; e.setSettings (s); e.prepare (m % 3 == 0 ? 44100.0 : 96000.0, 2);
                std::mt19937 rng ((unsigned) (m * 3 + c)); std::normal_distribution<float> nd (0.0f, 0.3f);
                std::vector<float> L (48000), R (48000);
                for (size_t i = 0; i < 24000; ++i) { L[i] = nd (rng); R[i] = nd (rng); }
                run (e, L, R);
                for (size_t i = 0; i < L.size(); ++i) { fin = fin && std::isfinite (L[i]) && std::isfinite (R[i]); worst = std::max (worst, (double) std::abs (L[i])); }
                tail = std::max (tail, (double) std::abs (L.back()));
            }
        std::printf ("all modes and colours, DECAY 70 s, BASS MULT 4, depth and rate at maximum: loudest sample %.2f\n", worst);
        check (fin && worst < 12.0, "stable in every mode and colour at the extremes");
        Settings s; Engine e; e.setSettings (s); e.prepare (sr, 2);
        std::vector<float> Z (96000, 0.0f), Z2 = Z; run (e, Z, Z2);
        bool silent = true; for (size_t i = 0; i < Z.size(); ++i) silent = silent && Z[i] == 0.0f && Z2[i] == 0.0f;
        check (silent, "silence in, silence out");
        // random automation
        std::mt19937 rng (11); std::uniform_real_distribution<float> u (0.0f, 1.0f); std::normal_distribution<float> nd (0.0f, 0.3f);
        Engine f; Settings t; f.setSettings (t); f.prepare (sr, 2);
        bool fin2 = true;
        for (int blk = 0; blk < 800; ++blk)
        {
            if (blk % 3 == 0)
            {
                t.mix = 100.0f * u (rng); t.predelayMs = 500.0f * u (rng); t.decayS = 0.2f + 69.8f * u (rng) * u (rng); t.highFreq = 200.0f + 19800.0f * u (rng);
                t.highShelfDb = -24.0f * u (rng); t.bassFreq = 100.0f + 9900.0f * u (rng); t.bassMult = 0.25f + 3.75f * u (rng); t.size = 100.0f * u (rng);
                t.attack = 100.0f * u (rng); t.earlyDiff = 100.0f * u (rng); t.lateDiff = 100.0f * u (rng); t.modRate = 0.01f + 9.99f * u (rng);
                t.modDepth = 100.0f * u (rng); t.highCut = 200.0f + 19800.0f * u (rng); t.lowCut = 10.0f + 1990.0f * u (rng);
                if (blk % 30 == 0) { t.mode = (int) (u (rng) * 22.0f) % 22; t.color = (int) (u (rng) * 3.0f) % 3; }
                t.bypassed = u (rng) < 0.05f;
                f.setSettings (t);
            }
            const int n = 1 + (int) (u (rng) * 900.0f);
            std::vector<float> L ((size_t) n), R ((size_t) n);
            for (int i = 0; i < n; ++i) { L[(size_t) i] = nd (rng); R[(size_t) i] = nd (rng); }
            float* p[2] = { L.data(), R.data() }; f.process (p, n);
            for (int i = 0; i < n; ++i) fin2 = fin2 && std::isfinite (L[(size_t) i]) && std::abs (L[(size_t) i]) < 50.0f;
        }
        check (fin2, "random automation of every control stays finite and bounded");
    }
    // 12. the wet level against the dry (noise in, MIX 100)
    {
        for (int m : { 0, 2, 3, 18 })
        {
            Settings s; s.mode = m;
            Engine e; e.setSettings (s); e.prepare (sr, 2);
            std::mt19937 rng (5); std::normal_distribution<float> nd (0.0f, 0.1f);
            std::vector<float> L ((size_t) (sr * 4)), R ((size_t) (sr * 4));
            for (size_t i = 0; i < L.size(); ++i) { L[i] = nd (rng); R[i] = nd (rng); }
            const auto l0 = L; run (e, L, R);
            std::printf ("  wet level, %-14s (design defaults): %+.1f dB against the input\n", kModes[m].name, db (energy (L, 96000, L.size()) / energy (l0, 96000, l0.size())));
        }
    }
    // 13. speed
    {
        for (int m : { 0, 14 })
        {
            Settings s; s.mode = m; Engine e; e.setSettings (s); e.prepare (sr, 2);
            std::mt19937 rng (8); std::normal_distribution<float> nd (0.0f, 0.2f);
            std::vector<float> L (480000), R (480000);
            for (size_t i = 0; i < L.size(); ++i) { L[i] = nd (rng); R[i] = nd (rng); }
            const auto t0 = std::chrono::steady_clock::now();
            run (e, L, R);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("speed (%s): 10 s of 48 kHz stereo in %.3f s (%.2f%% of one core)\n", kModes[m].name, secs, secs * 10.0);
        }
    }
    std::printf ("\n%s (%d failed)\n", fails == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED", fails);
    return fails == 0 ? 0 : 1;
}
