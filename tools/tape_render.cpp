// Offline checks for the EXCLA TAPE engine: latency and bypass, frequency response per formula / speed / bias,
// saturation, wow, hiss, the tape echo (slap, feedback, send / return), tracks 2 + 3, silence and speed.
#include "../Tape/Source/dsp/TapeEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::tape;
static constexpr double kPi = excla::dsp::kPi;
static constexpr double sr = 48000.0;

static void run (const Settings& s, std::vector<float>& L, std::vector<float>* R, Engine* keep = nullptr)
{
    Engine local; Engine& e = keep ? *keep : local;
    e.setSettings (s); e.prepare (sr, R ? 2 : 1);
    for (size_t i = 0; i < L.size(); i += 256)
    {
        const int m = (int) std::min<size_t> (256, L.size() - i);
        float* p[2] = { L.data() + i, R ? R->data() + i : nullptr };
        e.process (p, m);
    }
}

static std::vector<float> sine (size_t n, double f, double a)
{
    std::vector<float> x (n);
    for (size_t i = 0; i < n; ++i) x[i] = (float) (a * std::sin (2 * kPi * f * (double) i / sr));
    return x;
}

// amplitude of harmonic k of f over the last len samples (integer number of cycles)
static double harm (const std::vector<float>& y, double f, int k, size_t len)
{
    const size_t start = y.size() - len;
    double re = 0, im = 0;
    for (size_t i = start; i < y.size(); ++i)
    {
        const double w = 2 * kPi * f * k * (double) i / sr;
        re += y[i] * std::cos (w); im += y[i] * std::sin (w);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) len;
}

static double gainDb (Settings s, double f, double amp = 0.0316)
{
    s.wowDepth = s.flutDepth = -50.0f;   // a steady tone for the measurement
    auto L = sine (48000, f, amp);
    run (s, L, nullptr);
    const size_t len = (size_t) (std::floor (24000.0 * f / sr) * sr / f);
    return 20.0 * std::log10 (harm (L, f, 1, len) / amp);
}

static double h3dB (Settings s, double f, double amp)
{
    s.wowDepth = s.flutDepth = -50.0f;
    auto L = sine (48000, f, amp);
    run (s, L, nullptr);
    const size_t len = 24000;
    return 20.0 * std::log10 (std::max (1e-12, harm (L, f, 3, len) / harm (L, f, 1, len)));
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    // 1. latency and bypass
    {
        Engine e; Settings s; e.setSettings (s); e.prepare (sr, 1);
        const int lat = e.latency();
        std::vector<float> x (9600, 0.0f); x[100] = 1.0f;
        auto y = x; run (s, y, nullptr);
        size_t pk = 0; for (size_t i = 0; i < y.size(); ++i) if (std::abs (y[i]) > std::abs (y[pk])) pk = i;
        std::printf ("latency %d samples (%.2f ms); impulse peak at %zu (expected %d)\n", lat, lat * 1000.0 / sr, pk, 100 + lat);
        check (std::abs ((int) pk - (100 + lat)) <= 1, "impulse lands at the reported latency");
        Settings b; b.bypassed = true; b.sat = 30; b.dLevel = 100;
        auto z = sine (24000, 440, 0.5); const auto z0 = z;
        run (b, z, nullptr);
        double err = 0; for (size_t i = (size_t) lat; i < z.size(); ++i) err = std::max (err, (double) std::abs (z[i] - z0[i - (size_t) lat]));
        check (err == 0.0, "bypass is the input, delayed by the latency");
    }
    // 2. frequency response at -30 dBFS
    {
        Settings s;
        const double g1k = gainDb (s, 1000), g10k = gainDb (s, 10000), g55 = gainDb (s, 55), g15 = gainDb (s, 15), g40 = gainDb (s, 40);
        std::printf ("815 / 15 ips / NOM: 15 Hz %+.2f, 40 Hz %+.2f, 55 Hz %+.2f, 1 kHz %+.2f, 10 kHz %+.2f dB\n", g15, g40, g55, g1k, g10k);
        check (std::abs (g1k) < 0.3 && std::abs (g10k) < 1.0, "815 at 15 ips is flat through the mids and highs");
        check (g55 > 0.8 && g55 < 2.5 && g15 < -2.0, "head bump near 55 Hz, rolled off below");
        Settings s888 = s; s888.formula = 0;
        const double h888 = gainDb (s888, 10000);
        Settings sb = s; sb.bias = 2;
        const double hb = gainDb (sb, 12000), hn = gainDb (s, 12000);
        Settings ss = s; ss.speed = 0; ss.formula = 1;
        Settings sf = s; sf.formula = 1;
        const double h75 = gainDb (ss, 10000), h15 = gainDb (sf, 10000);
        Settings s75 = s; s75.speed = 0;
        const double b75 = gainDb (s75, 32), b15 = gainDb (s, 32);
        std::printf ("888 10 kHz %+.2f dB; bias +5 12 kHz %+.2f vs NOM %+.2f; 811 10 kHz at 7.5 ips %+.2f vs 15 ips %+.2f; 32 Hz at 7.5 ips %+.2f vs 15 ips %+.2f\n",
                     h888, hb, hn, h75, h15, b75, b15);
        check (h888 < g10k - 1.5, "888 is darker than 815");
        check (hb < hn - 2.0, "+5 bias is duller");
        check (h75 < h15 - 2.0, "7.5 ips loses top end");
        check (b75 > b15 + 0.8, "7.5 ips moves the head bump down");
    }
    // 3. saturation
    {
        Settings s;
        const double a0vu = 0.1259, a10 = 0.3162;   // -18 dBFS (0 VU) and -10 dBFS peaks
        const double h0 = h3dB (s, 1000, a0vu), h10 = h3dB (s, 1000, a10);
        Settings s888 = s; s888.formula = 0;
        const double h888 = h3dB (s888, 1000, a10);
        Settings sat = s; sat.sat = 30;
        const double hs = h3dB (sat, 1000, a0vu), gs = gainDb (sat, 1000, a0vu), g0 = gainDb (s, 1000, a0vu);
        Settings b5 = s; b5.bias = 2;
        const double hb5 = h3dB (b5, 1000, a10);
        std::printf ("H3 at 1 kHz: 815 0 VU %.1f dBc, +8 VU %.1f dBc; 888 +8 VU %.1f dBc; bias +5 +8 VU %.1f dBc; SAT 30 at 0 VU %.1f dBc (level %+.2f dB vs %+.2f)\n",
                     h0, h10, h888, hb5, hs, gs, g0);
        check (h10 > -34.0 && h10 < -26.0, "815 reaches about 3 % third harmonic 8 dB over 0 VU");
        check (h0 < -40.0, "clean at 0 VU");
        check (h888 > h10 + 3.0, "888 distorts more");
        check (hb5 < h10, "over-bias distorts less");
        check (hs > -30.0 && std::abs (gs - g0) < 1.5, "SAT adds harmonics at a matched level");
    }
    // 4. wow and flutter
    {
        auto pitchSwing = [] (Settings s)
        {
            auto L = sine (sr * 6, 1000, 0.1);
            run (s, L, nullptr);
            double fmin = 1e9, fmax = 0, last = -1;
            for (size_t i = 48000; i + 1 < L.size(); ++i)
                if (L[i] <= 0 && L[i + 1] > 0)
                {
                    const double x = (double) i + L[i] / (L[i] - L[i + 1]);
                    if (last > 0) { const double f = sr / (x - last); fmin = std::min (fmin, f); fmax = std::max (fmax, f); }
                    last = x;
                }
            return fmax - fmin;
        };
        Settings off; off.wowDepth = -50; off.flutDepth = -50;
        Settings ref;
        Settings deep; deep.wowDepth = 50; deep.flutDepth = -50;
        const double sOff = pitchSwing (off), sRef = pitchSwing (ref), sDeep = pitchSwing (deep);
        std::printf ("1 kHz pitch swing: wow / flutter off %.3f Hz, reference %.2f Hz, wow +50 %.1f Hz\n", sOff, sRef, sDeep);
        check (sOff < 0.05, "depth -50 is off");
        check (sRef > 0.5 && sRef < 4.0, "the reference wow and flutter is subtle");
        check (sDeep > 8.0 * sRef * 0.5, "+50 is a strong warble");
    }
    // 5. hiss
    {
        Settings s; s.noiseDb = 0.0f;
        std::vector<float> L (96000, 0.0f);
        run (s, L, nullptr);
        double e = 0; for (size_t i = 48000; i < L.size(); ++i) e += (double) L[i] * L[i];
        const double db = 10 * std::log10 (e / 48000.0);
        Settings s8 = s; s8.formula = 0;
        std::vector<float> M (96000, 0.0f); run (s8, M, nullptr);
        double e8 = 0; for (size_t i = 48000; i < M.size(); ++i) e8 += (double) M[i] * M[i];
        const double db8 = 10 * std::log10 (e8 / 48000.0);
        Settings s24 = s; s24.noiseDb = 24.0f;
        std::vector<float> N (96000, 0.0f); run (s24, N, nullptr);
        double e24 = 0; for (size_t i = 48000; i < N.size(); ++i) e24 += (double) N[i] * N[i];
        const double db24 = 10 * std::log10 (e24 / 48000.0);
        std::printf ("hiss at NOISE 0: 815 %.1f dBFS RMS, 888 %.1f dBFS; NOISE +24: %.1f dBFS\n", db, db8, db24);
        check (std::abs (db24 - db - 24.0) < 0.5, "NOISE sets the hiss level");
        check (db > -74.0 && db < -62.0, "hiss level");
        check (db8 > db + 1.0, "888 is noisier");
    }
    // 6. tape echo
    {
        Engine e0; Settings s0; e0.setSettings (s0); e0.prepare (sr, 1);
        const int lat = e0.latency();
        Settings s; s.dLevel = 100.0f; s.dTimeMs = 184.0f;   // slap at 0 dB
        std::vector<float> x (48000, 0.0f); x[100] = 0.5f;
        auto y = x; run (s, y, nullptr);
        const size_t at = 100 + (size_t) lat + (size_t) std::lround (0.184 * sr);
        double best = 0; size_t bi = 0;
        for (size_t i = at - 50; i < at + 50; ++i) if (std::abs (y[i]) > best) { best = std::abs (y[i]); bi = i; }
        std::printf ("slap: echo at %zu (expected %zu), %.3f of the direct\n", bi, at, best / std::abs (y[100 + (size_t) lat]));
        const double direct = std::abs (y[100 + (size_t) lat]);
        check (std::abs ((long) bi - (long) at) <= 2 && best > 0.8 * direct, "slap lands at the set time");
        double late = 0; for (size_t i = at + 2000; i < y.size(); ++i) late = std::max (late, (double) std::abs (y[i]));
        check (late < 0.01, "slap is a single repeat");
        Settings f = s; f.dType = 1; f.dLevel = 50.0f;   // feedback 0.46
        y = x; run (f, y, nullptr);
        auto peakNear = [&y] (size_t c) { double m = 0; for (size_t i = c - 40; i < c + 40; ++i) m = std::max (m, (double) std::abs (y[i])); return m; };
        const size_t d = (size_t) std::lround (0.184 * sr);
        const double e1 = peakNear (100 + lat + d), e2 = peakNear (100 + lat + 2 * d), e3 = peakNear (100 + lat + 3 * d);
        std::printf ("feedback 50: repeats %.3f %.3f %.3f (ratio %.2f)\n", e1, e2, e3, e2 / e1);
        check (e2 / e1 > 0.35 && e2 / e1 < 0.55 && e3 < e2, "feedback repeats decay by the feedback amount");
        Settings sr2 = s; sr2.dMode = 1;
        y = x; run (sr2, y, nullptr);
        check (std::abs (y[100 + (size_t) lat]) < 1e-3 * direct && peakNear (at) > 0.8 * direct, "SEND / RETURN leaves only the echo");
    }
    // 7. tracks 2 + 3
    {
        Settings s; s.tracks = 2;
        auto L = sine (48000, 6000, 0.1); auto R = L;
        run (s, L, &R);
        double sxy = 0, sxx = 0, syy = 0; for (size_t i = 24000; i < L.size(); ++i) { sxy += L[i] * R[i]; sxx += L[i] * L[i]; syy += R[i] * R[i]; }
        const double corr = sxy / std::sqrt (sxx * syy);
        std::printf ("tracks 2 + 3 at 6 kHz: L/R correlation %.4f\n", corr);
        check (corr < 0.9999 && corr > 0.95, "tracks 2 and 3 differ slightly");
    }
    // 8. silence
    {
        Settings s; std::vector<float> L (9600, 0.0f), R (9600, 0.0f);
        run (s, L, &R);
        float pk = 0; for (size_t i = 0; i < L.size(); ++i) pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i])));
        check (pk < 1e-7f, "silence in, silence out (noise off)");
    }
    // 9. hot input stays bounded
    {
        Settings s; s.inDb = 18.0f; s.sat = 30; s.dType = 1; s.dLevel = 100.0f;
        auto L = sine (96000, 200, 1.0);
        run (s, L, nullptr);
        float pk = 0; bool finite = true; for (float v : L) { pk = std::max (pk, std::abs (v)); finite = finite && std::isfinite (v); }
        std::printf ("+18 dB in, SAT 30, feedback 100: peak %.2f\n", pk);
        check (finite && pk < 12.0f, "hot settings stay bounded");
    }
    // 10. speed
    {
        Settings s; s.noiseDb = 0; s.dLevel = 60;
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
