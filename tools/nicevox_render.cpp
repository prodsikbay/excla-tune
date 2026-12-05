// Offline checks for the EXCLA NICE VOX engine: transparent at zero, resonance and sibilance taming, the low and high
// broadband targets, delta, solo, bypass, the leveller, silence and speed.
#include "../NiceVox/Source/dsp/NiceVoxEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::nicevox;
static constexpr double sr = 48000.0, kPi = excla::dsp::kPi;

static void run (const Settings& s, std::vector<float>& L, std::vector<float>& R, int* lat = nullptr)
{
    Engine e; e.setSettings (s); e.prepare (sr, 2);
    if (lat) *lat = e.latency();
    for (size_t i = 0; i < L.size(); i += 256)
    {
        const int m = (int) std::min<size_t> (256, L.size() - i);
        float* p[2] = { L.data() + i, R.data() + i };
        e.process (p, m);
    }
}

// a voice-like test signal: pink-ish noise with an optional strong tone
static std::vector<float> voiceLike (size_t n, double toneHz, double toneAmp, double lowBoost = 0.0, double hiBoost = 0.0)
{
    std::vector<float> x (n);
    excla::dsp::Noise nz (11);
    double b0 = 0, b1 = 0, b2 = 0, lp = 0, hp = 0, prev = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = nz.next();
        b0 = 0.99765 * b0 + w * 0.0990460; b1 = 0.96300 * b1 + w * 0.2965164; b2 = 0.57000 * b2 + w * 1.0526913;
        double pink = (b0 + b1 + b2 + w * 0.1848) * 0.05;
        lp += 0.02 * (pink - lp);                  // low end
        hp = 0.7 * (hp + pink - prev); prev = pink; // top end
        pink += lowBoost * lp * 6.0 + hiBoost * hp;
        x[i] = (float) (pink + toneAmp * std::sin (2 * kPi * toneHz * (double) i / sr));
    }
    return x;
}

// energy in a band via a single-bin DFT sweep (coarse): sum of tone-detector powers at a few frequencies
static double bandDb (const std::vector<float>& y, double f0, double f1, size_t start)
{
    double sum = 0.0; int cnt = 0;
    for (double f = f0; f <= f1; f *= 1.06)
    {
        double re = 0, im = 0;
        for (size_t i = start; i < y.size(); ++i) { const double w = 2 * kPi * f * (double) i / sr; re += y[i] * std::cos (w); im += y[i] * std::sin (w); }
        sum += re * re + im * im; ++cnt;
    }
    return 10.0 * std::log10 (sum / cnt + 1e-30);
}
static double toneDb (const std::vector<float>& y, double f, size_t start) { return bandDb (y, f, f, start); }

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };
    const size_t n = (size_t) sr * 3, st = (size_t) sr;

    // 1. transparent with every amount at 0 (perfect reconstruction, delayed by the latency)
    {
        Settings s; s.amount[0] = s.amount[1] = s.amount[2] = 0.0f;
        auto x = voiceLike (n, 1000.0, 0.0); auto L = x, R = x; int lat = 0;
        run (s, L, R, &lat);
        double err = 0; for (size_t i = (size_t) lat + 4096; i < n; ++i) err = std::max (err, (double) std::abs (L[i] - x[i - (size_t) lat]));
        std::printf ("latency %d samples; amounts at 0: max error %.2e\n", lat, err);
        check (err < 1e-4, "amounts at 0 are transparent");
        Settings b; b.bypassed = true; L = x; R = x; run (b, L, R);
        err = 0; for (size_t i = (size_t) lat; i < n; ++i) err = std::max (err, (double) std::abs (L[i] - x[i - (size_t) lat]));
        check (err == 0.0, "bypass is the input, delayed by the latency");
    }
    // 2. a mid resonance
    {
        auto x = voiceLike (n, 2500.0, 0.08);
        Settings off; off.amount[0] = off.amount[1] = off.amount[2] = 0.0f;
        Settings on = off; on.amount[1] = 100.0f;
        auto a = x, ar = x, b = x, br = x; run (off, a, ar); run (on, b, br);
        const double t0 = toneDb (a, 2500.0, st), t1 = toneDb (b, 2500.0, st), n0 = bandDb (a, 500.0, 900.0, st), n1 = bandDb (b, 500.0, 900.0, st);
        std::printf ("2.5 kHz resonance: %.1f dB tamed; the 500-900 Hz bed moves %.2f dB\n", t0 - t1, n1 - n0);
        check (t0 - t1 > 6.0, "MID pulls a resonance down");
        check (std::abs (n1 - n0) < 2.0, "the rest of the mids stay put");
        Settings narrow = on; narrow.midLo = 300.0f; narrow.midHi = 1200.0f;
        auto c = x, cr = x; run (narrow, c, cr);
        std::printf ("with the mid range narrowed to 300-1200 Hz: %.1f dB tamed\n", t0 - toneDb (c, 2500.0, st));
        check (t0 - toneDb (c, 2500.0, st) < 2.0, "the handles narrow the mid band");
    }
    // 3. sibilance
    {
        auto x = voiceLike (n, 7000.0, 0.06);
        Settings off; off.amount[0] = off.amount[1] = off.amount[2] = 0.0f;
        Settings on = off; on.amount[2] = 100.0f;
        auto a = x, ar = x, b = x, br = x; run (off, a, ar); run (on, b, br);
        const double d = toneDb (a, 7000.0, st) - toneDb (b, 7000.0, st);
        std::printf ("7 kHz whistle: %.1f dB tamed\n", d);
        check (d > 6.0, "HIGH tames a sibilant peak");
    }
    // 4. boomy low end, bright top (HIGH mode)
    {
        auto x = voiceLike (n, 100.0, 0.0, 1.0, 0.0);
        Settings off; off.amount[0] = off.amount[1] = off.amount[2] = 0.0f;
        Settings on = off; on.amount[0] = 100.0f;
        auto a = x, ar = x, b = x, br = x; run (off, a, ar); run (on, b, br);
        const double d = bandDb (a, 60.0, 200.0, st) - bandDb (b, 60.0, 200.0, st);
        std::printf ("boomy low end: 60-200 Hz down %.1f dB with LOW at 100\n", d);
        check (d > 3.0, "LOW lowers a heavy low end");
        auto y = voiceLike (n, 100.0, 0.0, 0.0, 3.0);
        Settings hm = off; hm.amount[2] = 100.0f; hm.highMode = 1;
        auto c = y, cr = y, e = y, er = y; run (off, c, cr); run (hm, e, er);
        const double dh = bandDb (c, 6000.0, 12000.0, st) - bandDb (e, 6000.0, 12000.0, st);
        std::printf ("bright top: 6-12 kHz down %.1f dB in HIGH mode\n", dh);
        check (dh > 3.0, "HIGH mode tames a bright top as a whole");
    }
    // 5. delta and solo
    {
        auto x = voiceLike (n, 2500.0, 0.08);
        Settings p; p.amount[1] = 100.0f; Settings d = p; d.delta = true; int lat = 0;
        auto a = x, ar = x, b = x, br = x; run (p, a, ar, &lat); run (d, b, br);
        double err = 0; for (size_t i = (size_t) lat + 4096; i < n; ++i) err = std::max (err, (double) std::abs (a[i] + b[i] - x[i - (size_t) lat]));
        std::printf ("processed + delta vs the input: max error %.2e\n", err);
        check (err < 1e-3, "DELTA is exactly what is removed");
        Settings so = p; so.solo = 1; auto c = x, cr = x; run (so, c, cr);
        const double lowE = bandDb (c, 60.0, 150.0, st), midE = bandDb (c, 600.0, 1500.0, st);
        std::printf ("mid solo: 60-150 Hz %.1f dB below 600-1500 Hz\n", midE - lowE);
        check (midE - lowE > 20.0, "a band's headphones play only that band");
    }
    // 6. leveller, silence
    {
        auto x = voiceLike (n, 1000.0, 0.3);
        for (auto& v : x) v *= 2.0f;
        Settings s; s.amount[0] = s.amount[1] = s.amount[2] = 0.0f; Settings d = s; d.dyn = 10.0f;
        auto a = x, ar = x, b = x, br = x; run (s, a, ar); run (d, b, br);
        double ea = 0, eb = 0; for (size_t i = st; i < n; ++i) { ea += (double) a[i] * a[i]; eb += (double) b[i] * b[i]; }
        std::printf ("DYN 10 on a loud voice: %.1f dB of levelling\n", 10 * std::log10 (ea / eb));
        check (10 * std::log10 (ea / eb) > 2.0, "DYN levels a loud voice");
        Settings z; std::vector<float> L (48000, 0.0f), R = L; run (z, L, R);
        float pk = 0; for (float v : L) pk = std::max (pk, std::abs (v));
        check (pk == 0.0f, "silence in, silence out");
    }
    // 7. speed
    {
        Settings s; Engine e; e.setSettings (s); e.prepare (96000.0, 2);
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
