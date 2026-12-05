// Offline checks for the EXCLA FLANGER engine: the comb (notches where they belong), the mix phase switch, feedback
// resonance, tape through-zero cancellation, the sweep, stereo, the filter, stability, silence, bypass and speed.
#include "../Flanger/Source/dsp/FlangerEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::flanger;
static constexpr double sr = 48000.0, kPi = excla::dsp::kPi;

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, int block = 256)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block)
    {
        const int m = (int) std::min<size_t> ((size_t) block, L.size() - i);
        float* p[2] = { L.data() + i, R.data() + i };
        e.process (p, m);
    }
}
static std::vector<float> sine (size_t n, double hz, double amp = 0.5)
{
    std::vector<float> x (n);
    for (size_t i = 0; i < n; ++i) x[i] = (float) (amp * std::sin (2 * kPi * hz * (double) i / sr));
    return x;
}
static double rmsDb (const std::vector<float>& y, size_t a, size_t b)
{
    double s = 0.0; for (size_t i = a; i < b && i < y.size(); ++i) s += (double) y[i] * y[i];
    return 10.0 * std::log10 (s / (double) std::max<size_t> (1, b - a) + 1e-30);
}
// a static comb: no sweep, tape off
static Settings comb (float delayMs, float mix, bool inv, float fb)
{
    Settings s; s.depth = 0.0f; s.tape = false; s.delayMs = delayMs; s.mix = mix; s.mixInvert = inv; s.feedback = fb; s.filterOn = false;
    return s;
}
static double gainAt (const Settings& s, double hz)
{
    Engine e; e.setSettings (s); e.prepare (sr, 2);
    auto x = sine ((size_t) sr, hz); auto L = x, R = x; run (e, L, R);
    return rmsDb (L, (size_t) (sr * 0.5), x.size()) - rmsDb (x, (size_t) (sr * 0.5), x.size());
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    // 1. dry at mix 0, bypass
    {
        Settings s; s.mix = 0.0f; s.tape = false;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        auto x = sine (48000, 440.0); auto L = x, R = x; run (e, L, R);
        double err = 0; for (size_t i = 0; i < x.size(); ++i) err = std::max (err, (double) std::abs (L[i] - x[i]));
        check (err < 1e-6, "MIX 0 is the dry signal");
        Settings b; b.bypassed = true; Engine f; f.setSettings (b); f.prepare (sr, 2);
        L = x; R = x; run (f, L, R);
        err = 0; for (size_t i = 0; i < x.size(); ++i) err = std::max (err, (double) std::abs (L[i] - x[i]));
        check (err < 1e-6, "bypass is the dry signal");
    }
    // 2. the comb: 1 ms -> notches at 500, 1500 Hz, peaks at 1000 Hz; inverted -> notch at 1000 Hz
    {
        const double n500 = gainAt (comb (1.0f, 50.0f, false, 0.0f), 500.0), p1k = gainAt (comb (1.0f, 50.0f, false, 0.0f), 1000.0);
        const double i1k = gainAt (comb (1.0f, 50.0f, true, 0.0f), 1000.0), i500 = gainAt (comb (1.0f, 50.0f, true, 0.0f), 500.0);
        std::printf ("1 ms comb: 500 Hz %.1f dB, 1 kHz %.2f dB; mix phase inverted: 1 kHz %.1f dB, 500 Hz %.2f dB\n", n500, p1k, i1k, i500);
        check (n500 < -30.0 && std::abs (p1k) < 0.3, "notches and peaks where a 1 ms comb puts them");
        check (i1k < -30.0 && std::abs (i500) < 0.3, "the mix phase switch moves the notches");
        const double r = gainAt (comb (1.0f, 50.0f, false, 90.0f), 1000.0);
        std::printf ("FEEDBACK 90: the 1 kHz peak rises to %.1f dB\n", r);
        check (r > 6.0 && r < 20.0, "feedback makes the peaks resonate");
    }
    // 3. tape through-zero: with the wet crossing the dry and the mix inverted, they cancel
    {
        Settings s; s.tape = true; s.mix = 50.0f; s.mixInvert = true; s.feedback = 0.0f; s.depth = 100.0f; s.rateHz = 0.001f; s.phaseAt = 0.25; s.filterOn = false;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        auto x = sine ((size_t) sr, 1000.0); auto L = x, R = x; run (e, L, R);
        const double z = rmsDb (L, (size_t) (sr * 0.5), x.size()) - rmsDb (x, 0, x.size());
        std::printf ("TAPE, mix inverted, at the crossing: %.1f dB\n", z);
        check (z < -50.0, "tape flanging cancels through zero");
    }
    // 4. the sweep moves the notches
    {
        Settings s; s.tape = false; s.mix = 50.0f; s.feedback = 0.0f; s.depth = 100.0f; s.rateHz = 1.0f; s.delayMs = 4.0f; s.filterOn = false;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        auto x = sine ((size_t) (sr * 2), 2000.0); auto L = x, R = x; run (e, L, R);
        double lo = 1e9, hi = -1e9;
        for (size_t b = (size_t) (sr * 0.5); b + 240 < L.size(); b += 240) { const double v = rmsDb (L, b, b + 240); lo = std::min (lo, v); hi = std::max (hi, v); }
        std::printf ("sweep at 1 Hz on a 2 kHz tone: the level moves over %.1f dB\n", hi - lo);
        check (hi - lo > 15.0, "the sweep moves the notches through the tone");
    }
    // 5. stereo
    {
        Settings s; s.tape = false; s.rateHz = 0.5f; s.stereoDeg = 0.0f; s.filterOn = false;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        auto x = sine ((size_t) sr, 1500.0); auto L = x, R = x; run (e, L, R);
        double diff = 0; for (size_t i = 0; i < L.size(); ++i) diff = std::max (diff, (double) std::abs (L[i] - R[i]));
        check (diff < 1e-7, "STEREO 0 is mono");
        s.stereoDeg = 180.0f; Engine f; f.setSettings (s); f.prepare (sr, 2);
        L = x; R = x; run (f, L, R);
        std::vector<float> d (L.size()); for (size_t i = 0; i < L.size(); ++i) d[i] = L[i] - R[i];
        std::printf ("STEREO 180: left minus right at %.1f dB below the signal\n", rmsDb (x, 0, x.size()) - rmsDb (d, 0, d.size()));
        check (rmsDb (d, 0, d.size()) > rmsDb (x, 0, x.size()) - 12.0, "STEREO 180 sweeps the sides apart");
    }
    // 6. the filter
    {
        Settings s = comb (1.0f, 100.0f, false, 0.0f); s.filterOn = true; s.filterType = 0; s.filterHz = 500.0f;
        const double lp = gainAt (s, 5000.0);
        s.filterType = 1; s.filterHz = 5000.0f; const double hp = gainAt (s, 500.0);
        std::printf ("FILTER low pass 500 Hz on 5 kHz: %.1f dB; high pass 5 kHz on 500 Hz: %.1f dB\n", lp, hp);
        check (lp < -20.0 && hp < -20.0, "the filter shapes the flanged signal");
    }
    // 7. stability, silence
    {
        for (bool inv : { false, true })
        {
            Settings s; s.feedback = 100.0f; s.fbInvert = inv; s.mix = 100.0f; s.depth = 100.0f; s.rateHz = 5.0f; s.delayMs = 0.5f;
            Engine e; e.setSettings (s); e.prepare (sr, 2);
            std::vector<float> L ((size_t) (sr * 5)), R (L.size()); excla::dsp::Noise nz (5);
            for (size_t i = 0; i < L.size(); ++i) { L[i] = 0.9f * nz.next(); R[i] = 0.9f * nz.next(); }
            run (e, L, R);
            float pk = 0; bool fin = true; for (size_t i = 0; i < L.size(); ++i) { pk = std::max (pk, std::abs (L[i])); fin = fin && std::isfinite (L[i]); }
            std::printf ("FEEDBACK 100%s on loud noise: peak %.2f\n", inv ? " (inverted)" : "", pk);
            check (fin && pk < 3.0f, "full feedback stays bounded");
        }
        Settings z; Engine e; e.setSettings (z); e.prepare (sr, 2);
        std::vector<float> L (48000, 0.0f), R = L; run (e, L, R);
        float pk = 0; for (float v : L) pk = std::max (pk, std::abs (v));
        check (pk <= 0.0f, "silence in, silence out");
    }
    // 8. speed
    {
        Settings s; s.filterOn = true; s.stereoDeg = 90.0f;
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
        std::printf ("speed: 10 s of 96 kHz stereo in %.3f s (%.2f%% of one core)\n", secs, secs * 10.0);
    }
    std::printf ("\n%s (%d failed)\n", fails == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED", fails);
    return fails == 0 ? 0 : 1;
}
