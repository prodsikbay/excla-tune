// Offline checks for the EXCLA AIR engine: exactly transparent at zero, the shape of each band's lift, the dynamics
// (quiet detail lifted more than loud), the harmonics and their (lack of) aliasing, the trim, the bypass, stereo
// linking, stability under random automation and speed.
#include "../Air/Source/dsp/AirEngine.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

using namespace excla::air;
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
static double db (double g) { return 20.0 * std::log10 (std::max (g, 1.0e-12)); }
// the level of one frequency in x[from..] (a windowed single-bin DFT, amplitude)
static double toneLevel (const std::vector<float>& x, size_t from, double hz, double sr)
{
    double a = 0.0, b = 0.0, wsum = 0.0;
    const size_t n = x.size() - from;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) n);
        const double ph = 2 * kPi * hz * (double) i / sr;
        a += w * x[from + i] * std::cos (ph); b += w * x[from + i] * std::sin (ph); wsum += w;
    }
    return 2.0 * std::sqrt (a * a + b * b) / wsum;
}
static std::vector<float> sine (size_t n, double hz, double amp, double sr)
{
    std::vector<float> x (n);
    for (size_t i = 0; i < n; ++i) x[i] = (float) (amp * std::sin (2 * kPi * hz * (double) i / sr));
    return x;
}
// the gain (dB) one sine gets at a level and setting
static double liftAt (float mid, float high, double hz, double levelDb, double sr = 48000.0)
{
    Settings s; s.mid = mid; s.high = high;
    Engine e; e.setSettings (s); e.prepare (sr, 1);
    auto x = sine ((size_t) (sr * 0.5), hz, std::pow (10.0, levelDb / 20.0), sr);
    auto L = x; std::vector<float> R; run (e, L, R);
    return db (toneLevel (L, (size_t) (sr * 0.25), hz, sr)) - db (toneLevel (x, (size_t) (sr * 0.25), hz, sr));
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    // 1. both knobs at 0, TRIM 0: the output is the input, bit for bit
    {
        Settings s; s.mid = 0.0f; s.high = 0.0f;
        Engine e; e.setSettings (s); e.prepare (48000.0, 2);
        std::mt19937 rng (1); std::normal_distribution<float> nd (0.0f, 0.2f);
        std::vector<float> L (48000), R (48000);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = nd (rng); R[i] = nd (rng); }
        const auto l0 = L, r0 = R;
        run (e, L, R);
        check (L == l0 && R == r0, "MID AIR and HIGH AIR at 0: bit exact (and no latency)");
    }
    // 2. the shape of the lift on quiet material (-50 dBFS sines)
    {
        std::printf ("lift of a -50 dBFS sine (dB):      100 Hz   1 kHz   3 kHz   5 kHz   8 kHz  12 kHz  16 kHz\n");
        const double f[] = { 100, 1000, 3000, 5000, 8000, 12000, 16000 };
        double m[7], h[7], mh[7];
        for (int i = 0; i < 7; ++i) { m[i] = liftAt (100, 0, f[i], -50); h[i] = liftAt (0, 100, f[i], -50); mh[i] = liftAt (50, 50, f[i], -50); }
        auto row = [] (const char* name, const double* v) { std::printf ("  %-30s", name); for (int i = 0; i < 7; ++i) std::printf (" %+6.2f", v[i]); std::printf ("\n"); };
        row ("MID AIR 100", m); row ("HIGH AIR 100", h); row ("both at 50", mh);
        bool noDip = true;
        for (int i = 0; i < 7; ++i) noDip = noDip && m[i] > -0.05 && h[i] > -0.05 && mh[i] > -0.05;
        check (noDip, "nothing is ever cut (no dips under the bands)");
        check (std::abs (m[0]) < 0.05 && m[1] < 3.0 && m[3] > 9.0 && m[3] < 11.5, "MID AIR lifts the presence band (about +10 dB at 5 kHz) and leaves the lows alone");
        check (std::abs (h[0]) < 0.05 && std::abs (h[1]) < 0.15 && h[3] > -0.05 && h[3] < 3.0 && h[5] > 7.0 && h[6] > 9.5 && h[6] < 13.0, "HIGH AIR lifts the top (about +11 dB at 16 kHz) and leaves the mids alone");
        check (mh[3] > 1.5 && mh[3] < m[3] && mh[6] > 2.0 && mh[6] < h[6], "half-way settings give part of the lift");
    }
    // 3. dynamics: loud bright material gets less lift than quiet detail
    {
        const double qM = liftAt (100, 0, 5000, -50), lM = liftAt (100, 0, 5000, -4);
        const double qH = liftAt (0, 100, 14000, -50), lH = liftAt (0, 100, 14000, -4);
        std::printf ("5 kHz with MID AIR 100: %+.2f dB at -50 dBFS, %+.2f dB at -4 dBFS; 14 kHz with HIGH AIR 100: %+.2f / %+.2f dB\n", qM, lM, qH, lH);
        check (qM - lM > 3.0 && qH - lH > 3.0 && lM > 0.0 && lH > 0.0, "loud highs are lifted less than quiet ones (smooth, never harsh)");
    }
    // 4. harmonics: the octave above the band below, at a level that follows the input
    {
        auto harm = [] (float mid, float high, double hz, double level, double& rel)
        {
            Settings s; s.mid = mid; s.high = high;
            Engine e; e.setSettings (s); e.prepare (48000.0, 1);
            auto L = sine (48000, hz, level, 48000.0); std::vector<float> R; run (e, L, R);
            const double f1 = toneLevel (L, 24000, hz, 48000.0), f2 = toneLevel (L, 24000, 2 * hz, 48000.0);
            rel = db (f2 / f1);
            return db (f2);
        };
        double rM, rH, rH2, r0;
        harm (100, 0, 2400, 0.01, rM);
        harm (0, 100, 6000, 0.01, rH);
        harm (0, 100, 6000, 0.1, rH2);
        harm (0, 0, 6000, 0.1, r0);
        std::printf ("second harmonic against the tone: MID AIR on 2.4 kHz %.1f dB, HIGH AIR on 6 kHz %.1f dB (at -40 dBFS), %.1f dB (at -20 dBFS); off %.1f dB\n", rM, rH, rH2, r0);
        check (rM > -30.0 && rM < -8.0 && rH > -30.0 && rH < -6.0, "both knobs add the octave above (MID: 4.8 kHz from 2.4 kHz, HIGH: 12 kHz from 6 kHz)");
        check (r0 < -120.0, "at 0 nothing is generated");
        // aliasing at 44.1 kHz: a loud 14 kHz tone (above fs / 4) must not fold harmonics back into the band
        Settings s; s.high = 100.0f;
        Engine e; e.setSettings (s); e.prepare (44100.0, 1);
        auto L = sine (44100, 14000.0, 0.3, 44100.0); std::vector<float> R; run (e, L, R);
        const double f1 = toneLevel (L, 22050, 14000.0, 44100.0);
        double worst = -300.0;
        for (double hz = 500.0; hz < 21500.0; hz += 250.0)
            if (std::abs (hz - 14000.0) > 300.0) worst = std::max (worst, db (toneLevel (L, 22050, hz, 44100.0) / f1));
        const double alias = db (toneLevel (L, 22050, 44100.0 - 28000.0, 44100.0) / f1);
        std::printf ("14 kHz at -10 dBFS, 44.1 kHz, HIGH AIR 100: the folded harmonic (16.1 kHz) %.1f dB, anything else %.1f dB\n", alias, worst);
        check (alias < -40.0 && worst < -40.0, "no audible aliasing from the harmonics");
    }
    // 4b. on a real mix: pink noise (the long-term spectrum of most music) at -14 dBFS RMS, both channels
    {
        auto mixLift = [] (float mid, float high, double& presence, double& air)
        {
            std::mt19937 rng (21); std::normal_distribution<float> nd (0.0f, 1.0f);
            const size_t n = 96000;
            std::vector<float> L (n), R (n);
            double b0 = 0, b1 = 0, b2 = 0, c0 = 0, c1 = 0, c2 = 0;   // Paul Kellet's pink filter, one per channel
            for (size_t i = 0; i < n; ++i)
            {
                const double w = nd (rng), v = nd (rng);
                b0 = 0.99765 * b0 + w * 0.0990460; b1 = 0.96300 * b1 + w * 0.2965164; b2 = 0.57000 * b2 + w * 1.0526913;
                c0 = 0.99765 * c0 + v * 0.0990460; c1 = 0.96300 * c1 + v * 0.2965164; c2 = 0.57000 * c2 + v * 1.0526913;
                L[i] = (float) (b0 + b1 + b2 + w * 0.1848); R[i] = (float) (c0 + c1 + c2 + v * 0.1848);
            }
            double e = 0; for (float x : L) e += (double) x * x;
            const float g = (float) (std::pow (10.0, -14.0 / 20.0) / std::sqrt (e / (double) n));
            for (size_t i = 0; i < n; ++i) { L[i] *= g; R[i] *= g; }
            const auto L0 = L;
            Settings s; s.mid = mid; s.high = high;
            Engine eng; eng.setSettings (s); eng.prepare (48000.0, 2); run (eng, L, R);
            auto bandDb = [&] (double lo, double hi)
            {
                double eo = 0, ei = 0;
                for (double f = lo; f <= hi; f *= 1.06) { const double a = toneLevel (L, 24000, f, 48000.0), b = toneLevel (L0, 24000, f, 48000.0); eo += a * a; ei += b * b; }
                return 10.0 * std::log10 (eo / ei);
            };
            presence = bandDb (2500.0, 6000.0); air = bandDb (10000.0, 16000.0);
        };
        double p35, a35, p50, a50, p100, a100;
        mixLift (35, 35, p35, a35); mixLift (50, 50, p50, a50); mixLift (100, 100, p100, a100);
        std::printf ("on a pink-noise mix at -14 dBFS: presence (2.5-6 kHz) / air (10-16 kHz) lift: %+.1f / %+.1f dB at 35, %+.1f / %+.1f at 50, %+.1f / %+.1f at 100\n",
                     p35, a35, p50, a50, p100, a100);
        check (p50 > 3.0 && a50 > 4.5 && p100 > 6.0 && a100 > 8.0, "both knobs brighten a full mix clearly (like Fresh Air)");
    }
    // 5. TRIM and the bypass
    {
        Settings s; s.mid = 0.0f; s.high = 0.0f; s.trimDb = -6.0f;
        Engine e; e.setSettings (s); e.prepare (48000.0, 1);
        auto x = sine (24000, 1000.0, 0.5, 48000.0); auto L = x; std::vector<float> R; run (e, L, R);
        const double g = db (toneLevel (L, 12000, 1000.0, 48000.0) / toneLevel (x, 12000, 1000.0, 48000.0));
        std::printf ("TRIM -6 dB: %.3f dB\n", g);
        check (std::abs (g + 6.0) < 0.01, "TRIM sets the output level");
        Settings b; b.mid = 80.0f; b.high = 80.0f; b.trimDb = 6.0f;
        Engine f; f.setSettings (b); f.prepare (48000.0, 1);
        auto y = sine (48000, 9000.0, 0.2, 48000.0); auto L2 = y; run (f, L2, R, 512);
        b.bypassed = true; f.setSettings (b);
        auto z = sine (48000, 9000.0, 0.2, 48000.0); auto L3 = z; run (f, L3, R, 512);
        bool exact = true; for (size_t i = 24000; i < z.size(); ++i) exact = exact && L3[i] == z[i];
        double jump = 0.0; for (size_t i = 1; i < 4800; ++i) jump = std::max (jump, (double) std::abs (L3[i] - L3[i - 1]));
        double natural = 0.0; for (size_t i = L2.size() - 2400; i < L2.size(); ++i) natural = std::max (natural, (double) std::abs (L2[i] - L2[i - 1]));
        std::printf ("bypass: exact after the crossfade: %s; largest step during it %.3f (the processed sine's own largest step %.3f)\n", exact ? "yes" : "no", jump, natural);
        check (exact && jump <= natural * 1.05, "the bypass crossfades (no step beyond the signal's own), then passes the input untouched");
    }
    // 6. stereo: one detector for both sides, so a bright left does not shift the image differently from the right
    {
        Settings s; s.mid = 100.0f; s.high = 100.0f;
        Engine e; e.setSettings (s); e.prepare (48000.0, 2);
        auto L = sine (48000, 12000.0, 0.3, 48000.0), R = sine (48000, 12000.0, 0.003, 48000.0);
        const auto l0 = L, r0 = R; run (e, L, R);
        const double gl = db (toneLevel (L, 24000, 12000.0, 48000.0) / toneLevel (l0, 24000, 12000.0, 48000.0));
        const double gr = db (toneLevel (R, 24000, 12000.0, 48000.0) / toneLevel (r0, 24000, 12000.0, 48000.0));
        std::printf ("loud left, quiet right (12 kHz): left %+.2f dB, right %+.2f dB\n", gl, gr);
        check (std::abs (gl - gr) < 0.05, "both channels get the same lift (the image stays put)");
    }
    // 7. stability: random automation, silence, a transient out of silence, sample rates
    {
        std::mt19937 rng (7); std::uniform_real_distribution<float> u (0.0f, 1.0f); std::normal_distribution<float> nd (0.0f, 0.3f);
        bool fin = true; double worst = 0.0;
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            Engine e; Settings s; e.setSettings (s); e.prepare (sr, 2);
            for (int blk = 0; blk < 400; ++blk)
            {
                if (blk % 5 == 0) { s.mid = 100.0f * u (rng); s.high = 100.0f * u (rng); s.trimDb = -12.0f + 24.0f * u (rng); s.bypassed = u (rng) < 0.1f; e.setSettings (s); }
                const int n = 1 + (int) (u (rng) * 700.0f);
                std::vector<float> L ((size_t) n), R ((size_t) n);
                for (int i = 0; i < n; ++i) { L[(size_t) i] = nd (rng); R[(size_t) i] = blk % 17 == 0 ? 0.0f : nd (rng); }
                float* p[2] = { L.data(), R.data() }; e.process (p, n);
                for (int i = 0; i < n; ++i) { fin = fin && std::isfinite (L[(size_t) i]) && std::isfinite (R[(size_t) i]); worst = std::max (worst, (double) std::abs (L[(size_t) i])); }
            }
        }
        std::printf ("random automation at 44.1 / 48 / 96 / 192 kHz: loudest sample %.2f (input noise peaks about 1.5, TRIM up to +12 dB)\n", worst);
        check (fin && worst < 30.0, "random automation stays finite and bounded");
        Settings s; s.mid = 100.0f; s.high = 100.0f;
        Engine e; e.setSettings (s); e.prepare (48000.0, 1);
        std::vector<float> Z (48000, 0.0f), R; run (e, Z, R);
        bool silent = true; for (float v : Z) silent = silent && v == 0.0f;
        check (silent, "silence in, silence out");
        std::vector<float> T (4800, 0.0f); T[2400] = 1.0f; run (e, T, R);
        double tp = 0.0; for (float v : T) tp = std::max (tp, (double) std::abs (v));
        std::printf ("a full-scale click out of silence, both at 100: output peak %.2f\n", tp);
        check (tp < 4.0, "a transient out of silence cannot spike the harmonics");
    }
    // 8. speed
    {
        Settings s; s.mid = 50.0f; s.high = 50.0f;
        Engine e; e.setSettings (s); e.prepare (48000.0, 2);
        std::mt19937 rng (8); std::normal_distribution<float> nd (0.0f, 0.2f);
        std::vector<float> L (480000), R (480000);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = nd (rng); R[i] = nd (rng); }
        const auto t0 = std::chrono::steady_clock::now();
        run (e, L, R);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("speed: 10 s of 48 kHz stereo in %.3f s (%.2f%% of one core)\n", secs, secs * 10.0);
    }
    std::printf ("\n%s (%d failed)\n", fails == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED", fails);
    return fails == 0 ? 0 : 1;
}
