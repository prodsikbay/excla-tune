// Offline checks for the EXCLA MV2 engine: untouched at the defaults, bypass, the LOW LEVEL boost curve, the HIGH
// LEVEL cut and its makeup, the output trim, the 2 ms look-ahead (no burst after a pause), the quiet floor left alone,
// linked stereo, the meters and their maxima, stability, silence and speed.
#include "../MV2/Source/dsp/MV2Engine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::mv2;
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
static double peakDb (const std::vector<float>& y, size_t a, size_t b)
{
    double p = 0.0; for (size_t i = a; i < b && i < y.size(); ++i) p = std::max (p, (double) std::abs (y[i]));
    return 20.0 * std::log10 (p + 1e-30);
}
static std::vector<float> sine (size_t n, double hz, double peakDbFs)
{
    std::vector<float> x (n); const double a = std::pow (10.0, peakDbFs / 20.0);
    for (size_t i = 0; i < n; ++i) x[i] = (float) (a * std::sin (2 * kPi * hz * (double) i / sr));
    return x;
}
// the steady gain (dB) for a sine at a peak level
static double gainFor (const Settings& s, double peakDbFs)
{
    Engine e; e.setSettings (s); e.prepare (sr, 2);
    auto x = sine ((size_t) sr * 2, 300.0, peakDbFs); auto L = x, R = x; run (e, L, R);
    return peakDb (L, (size_t) sr, L.size()) - peakDbFs;
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    // 1. the defaults are transparent (2 ms late); bypass is the delayed dry
    {
        Engine e; Settings s; e.setSettings (s); e.prepare (sr, 2);
        excla::dsp::Noise nz (3); std::vector<float> x (96000), xr (96000);
        for (size_t i = 0; i < x.size(); ++i) { x[i] = 0.5f * nz.next() * (float) (0.5 + 0.5 * std::sin ((double) i * 0.001)); xr[i] = 0.3f * nz.next(); }
        auto L = x, R = xr; run (e, L, R, 333);
        const int d = e.latency();
        double err = 0; for (size_t i = (size_t) d; i < x.size(); ++i) err = std::max ({ err, (double) std::abs (L[i] - x[i - (size_t) d]), (double) std::abs (R[i] - xr[i - (size_t) d]) });
        std::printf ("latency %d samples (%.2f ms); defaults: largest difference from the delayed input %.2e\n", d, 1000.0 * d / sr, err);
        check (err < 1.0e-6, "LOW 0, HIGH 0, OUTPUT 0 leave the sound untouched");
        Settings b; b.low = 30.0f; b.high = -30.0f; b.out = -6.0f; b.bypassed = true;
        Engine f; f.setSettings (b); f.prepare (sr, 2);
        L = x; R = xr; run (f, L, R);
        err = 0; for (size_t i = (size_t) d; i < x.size(); ++i) err = std::max (err, (double) std::abs (L[i] - x[i - (size_t) d]));
        check (err < 1.0e-7, "bypass is the delayed dry");
    }
    // 2. LOW LEVEL: quiet material comes up, loud material is left alone
    {
        Settings s; s.low = 24.0f;   // threshold -24 dBFS, up to +24 dB
        bool ok = true;
        for (double lev : { -6.0, -18.0, -30.0, -40.0, -60.0 })
        {
            const double g = gainFor (s, lev), want = lowBoostDb (24.0f, (float) lev);
            std::printf ("LOW 24, a sine at %5.1f dBFS: %+5.1f dB (curve %+5.1f)\n", lev, g, want);
            ok = ok && std::abs (g - want) < 0.6;
        }
        check (ok, "LOW 24 follows its curve (within 0.6 dB)");
        check (std::abs (gainFor (s, -6.0)) < 0.05 && gainFor (s, -60.0) > 20.0, "loud parts untouched, quiet parts raised by up to 24 dB");
        Settings m; m.low = 48.0f;
        const double g6 = gainFor (m, -6.0), g40 = gainFor (m, -40.0);
        std::printf ("LOW 48: -6 dBFS %+.1f dB, -40 dBFS %+.1f dB\n", g6, g40);
        check (g6 > 2.0 && g6 < 5.0 && g40 > 20.0, "LOW 48 lifts everything below 0 dBFS, the quiet parts most");
        // the quiet floor between takes is left alone
        const double gFloor = gainFor (m, -84.0);
        std::printf ("LOW 48 on a -84 dBFS floor: %+.1f dB\n", gFloor);
        check (gFloor < 1.0, "a floor below -80 dBFS is not pulled up");
    }
    // 3. HIGH LEVEL: compression above the threshold with makeup (0 dBFS stays 0 dBFS)
    {
        Settings s; s.high = -24.0f;
        bool ok = true;
        for (double lev : { 0.0, -6.0, -12.0, -24.0, -40.0 })
        {
            const double g = gainFor (s, lev), want = makeupDb (-24.0f) - highCutDb (-24.0f, (float) lev);
            std::printf ("HIGH -24, a sine at %5.1f dBFS: %+5.1f dB (curve %+5.1f)\n", lev, g, want);
            ok = ok && std::abs (g - want) < 0.6;
        }
        check (ok, "HIGH -24 follows its curve (within 0.6 dB)");
        check (std::abs (gainFor (s, 0.0)) < 0.6, "the makeup keeps a 0 dBFS peak at 0 dBFS");
        check (gainFor (s, -40.0) > 17.0, "everything under the threshold comes up by the makeup (18 dB)");
    }
    // 4. OUTPUT trims; both stages together
    {
        Settings s; s.out = -12.0f;
        const double g = gainFor (s, -10.0);
        std::printf ("OUTPUT -12: %+.2f dB\n", g);
        check (std::abs (g + 12.0) < 0.05, "OUTPUT trims exactly");
        Settings b; b.low = 20.0f; b.high = -20.0f;
        const double loud = gainFor (b, -3.0) + (-3.0), quiet = gainFor (b, -45.0) + (-45.0);
        std::printf ("LOW 20 + HIGH -20: -3 dBFS comes out at %.1f, -45 dBFS at %.1f (range 42 dB -> %.1f dB)\n", loud, quiet, loud - quiet);
        check (loud - quiet < 22.0 && loud < 0.5, "together they squeeze 42 dB of range to under 22 dB without going over 0 dBFS");
    }
    // 5. look-ahead: after a pause the boost has gone before the note arrives
    {
        Settings s; s.low = 48.0f;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        const size_t n = (size_t) sr * 2;
        std::vector<float> x (n, 0.0f);
        excla::dsp::Noise nz (7);
        for (size_t i = 0; i < n; ++i) x[i] = 0.0005f * nz.next();   // a -66 dBFS floor
        for (size_t i = n / 2; i < n; ++i) x[i] += (float) (0.5 * std::sin (2 * kPi * 440.0 * (double) i / sr));   // a -6 dBFS note
        auto L = x, R = x; run (e, L, R);
        const int d = e.latency();
        const double first = peakDb (L, n / 2 + (size_t) d, n / 2 + (size_t) d + 480), steady = peakDb (L, n - 4800, n);
        std::printf ("LOW 48, a -6 dBFS note after a pause: first 10 ms peak %.1f dBFS, steady %.1f dBFS\n", first, steady);
        check (first < steady + 1.0 && first > steady - 1.5, "no burst and no dip at the start of a note (the 2 ms look-ahead)");
        Settings h; h.high = -30.0f;
        Engine f; f.setSettings (h); f.prepare (sr, 2);
        std::vector<float> y (n, 0.0f);
        for (size_t i = n / 2; i < n; ++i) y[i] = (float) std::sin (2 * kPi * 440.0 * (double) i / sr);
        auto yl = y, yr = y; run (f, yl, yr);
        const double over = peakDb (yl, n / 2, n);
        std::printf ("HIGH -30, a 0 dBFS note from silence: peak %.2f dBFS\n", over);
        check (over < 0.6, "the compressor catches a sudden note (no overshoot past 0.6 dB)");
    }
    // 6. linking, meters, maxima
    {
        Settings s; s.low = 24.0f; s.high = -18.0f;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        auto x = sine ((size_t) sr, 200.0, -6.0); std::vector<float> L = x, R (x.size(), 0.0f);
        for (size_t i = 0; i < R.size(); ++i) R[i] = 0.001f * (float) std::sin ((double) i * 0.05);
        auto r0 = R; run (e, L, R);
        const int d = e.latency();
        double ratio = 0; size_t cnt = 0;
        for (size_t i = (size_t) sr / 2; i < R.size(); ++i) if (std::abs (r0[i - (size_t) d]) > 5.0e-4f) { ratio += R[i] / r0[i - (size_t) d]; ++cnt; }
        const double gR = 20.0 * std::log10 (ratio / (double) cnt), gL = peakDb (L, (size_t) sr / 2, L.size()) + 6.0;
        std::printf ("loud left, quiet right: left %+.2f dB, right %+.2f dB\n", gL, gR);
        check (std::abs (gL - gR) < 0.2, "left and right share one gain (the image holds)");
        const float cut = e.cutNow.load(), mc = e.maxCutShown.load();
        std::printf ("meters: boost %.1f dB, cut %.1f dB, largest cut %.1f dB\n", e.boostNow.load(), cut, mc);
        check (cut > 5.0f && mc >= cut - 0.01f, "the cut meter and its maximum follow the compressor");
        e.clearMaxima();
        std::vector<float> q (256, 0.0f), q2 = q; run (e, q, q2);
        check (e.maxCutShown.load() < cut, "clearing the maxima starts them again");
    }
    // 7. silence, stability
    {
        Settings s; s.low = 48.0f; s.high = -48.0f;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        std::vector<float> z (48000, 0.0f), z2 = z; run (e, z, z2);
        float pk = 0; for (float v : z) pk = std::max (pk, std::abs (v));
        check (pk == 0.0f, "silence in, silence out");
        std::vector<float> L ((size_t) sr * 3), R (L.size()); excla::dsp::Noise nz (11);
        for (size_t i = 0; i < L.size(); ++i)
        {
            const double env = (i / 9600) % 2 ? 1.0 : 0.001;
            L[i] = (float) (env * nz.next()); R[i] = (i % 7000 == 0) ? 1.0f : (float) (env * nz.next());
        }
        run (e, L, R, 61);
        float hp = 0; bool fin = true; for (size_t i = 0; i < L.size(); ++i) { hp = std::max ({ hp, std::abs (L[i]), std::abs (R[i]) }); fin = fin && std::isfinite (L[i]) && std::isfinite (R[i]); }
        std::printf ("LOW 48 + HIGH -48 on bursts of full-scale noise and clicks: peak %.2f\n", hp);
        check (fin && hp < 1.5f, "extreme settings on loud, jumpy material stay finite and bounded");
    }
    // 8. other sample rates
    {
        for (double rate : { 44100.0, 96000.0 })
        {
            Settings s; s.high = -24.0f;
            Engine e; e.setSettings (s); e.prepare (rate, 2);
            std::vector<float> x ((size_t) rate * 2);
            for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (0.5 * std::sin (2 * kPi * 300.0 * (double) i / rate));
            auto L = x, R = x;
            for (size_t i = 0; i < L.size(); i += 512) { const int m = (int) std::min<size_t> (512, L.size() - i); float* p[2] = { L.data() + i, R.data() + i }; e.process (p, m); }
            const double g = peakDb (L, (size_t) rate, L.size()) + 6.02;
            std::printf ("%.1f kHz, HIGH -24, -6 dBFS: %+.2f dB (latency %d samples)\n", rate / 1000.0, g, e.latency());
            check (std::abs (g - (makeupDb (-24.0f) - highCutDb (-24.0f, -6.02f))) < 0.6, "the same curve at other sample rates");
        }
    }
    // 9. speed
    {
        Settings s; s.low = 24.0f; s.high = -20.0f;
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
