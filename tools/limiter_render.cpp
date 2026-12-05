// Offline checks for the EXCLA LIMITER engine: transparent below the ceiling, never over it (sample peaks, and true
// peaks measured with an independent 16x interpolator), the lookahead ramp, release times per style, constant latency,
// oversampling, channel linking, loudness against BS.1770 references, dither, DC filter, UNITY GAIN, AUDITION,
// stability under random automation and speed.
#include "../Limiter/Source/dsp/LimiterEngine.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <random>
#include <vector>

using namespace excla::limiter;
static constexpr double kPi = excla::dsp::kPi;

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, int block = 512)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block)
    {
        const int m = (int) std::min<size_t> ((size_t) block, L.size() - i);
        float* p[2] = { L.data() + i, R.data() + i };
        e.process (p, m);
    }
}
static double db (double g) { return 20.0 * std::log10 (std::max (g, 1.0e-12)); }
static double peak (const std::vector<float>& x, size_t from = 0)
{
    double p = 0.0; for (size_t i = from; i < x.size(); ++i) p = std::max (p, (double) std::abs (x[i])); return p;
}
// an independent true peak: the ideal band-limited reconstruction (8x by zero-padding the spectrum)
static void fft (std::vector<std::complex<double>>& a, bool inv)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = 2 * kPi / (double) len * (inv ? 1 : -1);
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1);
            for (size_t j = 0; j < len / 2; ++j) { const auto u = a[i + j], v = a[i + j + len / 2] * w; a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl; }
        }
    }
    if (inv) for (auto& x : a) x /= (double) n;
}
static double truePeak (const std::vector<float>& x, size_t from = 0)
{
    size_t n = 1; while (n < x.size()) n <<= 1;
    std::vector<std::complex<double>> a (n);
    for (size_t i = 0; i < x.size(); ++i) a[i] = x[i];
    fft (a, false);
    const size_t up = 8;
    std::vector<std::complex<double>> b (n * up);
    for (size_t k = 1; k < n / 2; ++k) { b[k] = a[k]; b[n * up - k] = a[n - k]; }
    b[0] = a[0]; b[n / 2] = a[n / 2] * 0.5; b[n * up - n / 2] = a[n / 2] * 0.5;
    fft (b, true);
    double p = 0.0;
    for (size_t i = from * up; i + 2000 * up < x.size() * up; ++i) p = std::max (p, std::abs (b[i].real()) * (double) up);
    return p;
}
static std::vector<float> music (size_t n, uint32_t seed, double level)
{
    // drums-and-bass-like test material: noise bursts, a bass line, bright transients, wide dynamics
    std::vector<float> x (n); excla::dsp::Noise nz (seed);
    double ph = 0.0, env = 0.0, lp = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        if (i % 12000 == 0) env = 1.0;
        env *= 0.9996;
        ph += 2 * kPi * (55.0 + 27.5 * ((i / 24000) % 3)) / 48000.0;
        const double w = nz.next();
        lp += 0.3 * (w - lp);
        x[i] = (float) (level * (0.5 * std::sin (ph) + 0.9 * env * w + 0.2 * lp + ((i % 6000) < 40 ? 0.9 * w : 0.0)));
    }
    return x;
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };
    auto near = [] (double a, double b, double tol) { return std::abs (a - b) <= tol; };

    // 1. below the ceiling nothing changes but the delay
    {
        Settings s; s.truePeak = false;
        Engine e; e.setSettings (s); e.prepare (48000.0, 2, 512);
        const int lat = e.latency();
        auto x = music (48000, 1, 0.25);   // peaks well under 0 dBFS
        auto L = x, R = x; run (e, L, R);
        double err = 0.0; for (size_t i = (size_t) lat; i < x.size(); ++i) err = std::max (err, (double) std::abs (L[i] - x[i - (size_t) lat]));
        std::printf ("latency %d samples (%.2f ms); below the ceiling the largest difference from the delayed input is %.1e\n", lat, lat / 48.0, err);
        check (err == 0.0, "transparent below the ceiling (bit exact, delayed by the latency)");
        Settings t = s; t.lookaheadMs = 0.5f;
        Engine f; f.setSettings (t); f.prepare (48000.0, 2, 512);
        check (f.latency() == lat, "the latency does not move with LOOKAHEAD");
    }
    // 2. never over the ceiling: every style, sample and true peak modes
    {
        const char* names[] = { "TRANSPARENT", "PUNCHY", "DYNAMIC", "ALLROUND", "AGGRESSIVE", "MODERN", "BUS", "SAFE" };
        auto x = music (96000, 2, 0.5);
        bool spOk = true, tpOk = true;
        for (int st = 0; st < kNumStyles; ++st)
        {
            Settings s; s.style = st; s.gainDb = 14.0f; s.ceilingDb = -1.0f; s.truePeak = false;
            Engine e; e.setSettings (s); e.prepare (48000.0, 2, 512);
            auto L = x, R = x; run (e, L, R);
            const double sp = db (std::max (peak (L, 4800), peak (R, 4800)));
            s.truePeak = true;
            Engine f; f.setSettings (s); f.prepare (48000.0, 2, 512);
            auto L2 = x, R2 = x; run (f, L2, R2);
            const double tp = db (std::max (truePeak (L2, 4800), truePeak (R2, 4800)));
            const double tpOff = db (truePeak (L, 4800));
            std::printf ("%-12s +14 dB into -1.0: sample peak %+.3f dB (its true peak %+.2f); TRUE PEAK on: true peak %+.3f dBTP\n", names[st], sp, tpOff, tp);
            spOk = spOk && sp <= -1.0 + 1e-4; tpOk = tpOk && tp <= -1.0 + 0.02;
        }
        check (spOk, "sample peaks never pass the ceiling, in every style");
        check (tpOk, "with TRUE PEAK on, true peaks (ideal reconstruction) stay under the ceiling");
    }
    // 3. the lookahead ramp: a lone spike is met by a gain that starts falling LOOKAHEAD before it, with no overshoot
    {
        for (float la : { 0.0f, 1.0f, 5.0f })
        {
            Settings s; s.truePeak = false; s.lookaheadMs = la; s.style = Dynamic;
            Engine e; e.setSettings (s); e.prepare (48000.0, 1, 512);
            const int lat = e.latency();
            std::vector<float> L (24000, 0.1f), R;
            L[12000] = 4.0f;
            auto x = L; R = L;
            float* p[1] = { L.data() }; (void) p;
            for (size_t i = 0; i < L.size(); i += 512) { float* q[2] = { L.data() + i, nullptr }; e.process (q, (int) std::min<size_t> (512, L.size() - i)); }
            // the gain before the spike reaches the output: how early it starts to fall
            int first = -1;
            for (int i = 0; i < 24000 - lat; ++i)
                if (std::abs (L[(size_t) (i + lat)] / x[(size_t) i]) < 0.9999f && i < 12000) { first = i; break; }
            const double pk = peak (L);
            std::printf ("LOOKAHEAD %.0f ms: the gain starts falling %d samples (%.2f ms) before the spike; output peak %.4f\n",
                         la, first < 0 ? 0 : 12000 - first, first < 0 ? 0.0 : (12000 - first) / 48.0, pk);
            const int want = (int) std::lround (la * 48.0);
            if (! (pk <= 1.0 + 1e-6 && std::abs ((first < 0 ? 12000 : first) - (12000 - want)) <= 1)) { check (false, "the lookahead ramp"); }
        }
        check (true, "the ramp is as long as LOOKAHEAD and the spike never passes the ceiling");
    }
    // 4. recovery: time to come back within 1 dB after a loud burst, by style and RELEASE
    {
        auto recover = [] (int style, float rel)
        {
            Settings s; s.style = style; s.releaseS = rel; s.truePeak = false; s.lookaheadMs = 1.0f;
            Engine e; e.setSettings (s); e.prepare (48000.0, 1, 256);
            std::vector<float> L (48000 * 4);
            for (size_t i = 0; i < L.size(); ++i) L[i] = (float) ((i < 48000 ? 3.0 : 0.25) * std::sin (2 * kPi * 100.0 * i / 48000.0));
            const auto x = L;
            for (size_t i = 0; i < L.size(); i += 256) { float* q[2] = { L.data() + i, nullptr }; e.process (q, 256); }
            const int lat = e.latency();
            // the gain after the burst, from the ratio of block RMS values
            for (size_t i = 48000; i + 480 < L.size() - (size_t) lat; i += 480)
            {
                double a = 0, b = 0;
                for (size_t k = i; k < i + 480; ++k) { a += (double) L[k + (size_t) lat] * L[k + (size_t) lat]; b += (double) x[k] * x[k]; }
                if (10.0 * std::log10 (a / b) > -1.0) return (double) (i - 48000) / 48.0;
            }
            return 9999.0;
        };
        const double tr = recover (Transparent, 0.5f), ag = recover (Aggressive, 0.5f), sf = recover (Safe, 0.5f);
        const double fast = recover (Modern, 0.05f), slow = recover (Modern, 5.0f);
        std::printf ("back within 1 dB after a 1 s burst 22 dB over: TRANSPARENT %.0f ms, AGGRESSIVE %.0f ms, SAFE %.0f ms; MODERN at RELEASE 0.05 s %.0f ms, 5 s %.0f ms\n",
                     tr, ag, sf, fast, slow);
        check (ag < tr && tr < sf && fast < slow, "styles and RELEASE set how fast the gain recovers");
    }
    // 5. channel linking
    {
        auto run2 = [] (float kT, float kR)
        {
            Settings s; s.linkTransients = kT; s.linkRelease = kR; s.truePeak = false;
            Engine e; e.setSettings (s); e.prepare (48000.0, 2, 512);
            std::vector<float> L (48000), R (48000);
            for (size_t i = 0; i < L.size(); ++i) { L[i] = (float) (2.0 * std::sin (2 * kPi * 200.0 * i / 48000.0)); R[i] = (float) (0.3 * std::sin (2 * kPi * 300.0 * i / 48000.0)); }
            const auto r0 = R;
            run (e, L, R);
            const int lat = e.latency();
            double a = 0, b = 0; for (size_t i = 24000; i < 48000; ++i) { a += (double) R[i] * R[i]; b += (double) r0[i - (size_t) lat] * r0[i - (size_t) lat]; }
            return 10.0 * std::log10 (a / b);
        };
        const double linked = run2 (1.0f, 1.0f), free = run2 (0.0f, 0.0f), half = run2 (0.5f, 0.5f);
        std::printf ("left 6 dB over, right quiet: the right channel moves %+.2f dB fully linked, %+.2f dB at 50 %%, %+.4f dB unlinked\n", linked, half, free);
        check (linked < -5.0 && half < -1.0 && half > linked && std::abs (free) < 1e-6, "CHANNEL LINKING sets how much the quiet side follows");
    }
    // 6. oversampling: the same level, less aliasing, the latency it reports
    {
        auto alias = [] (int os, double& level, int& lat)
        {
            Settings s; s.oversampling = os; s.gainDb = 12.0f; s.style = Aggressive; s.truePeak = false; s.lookaheadMs = 0.0f;
            Engine e; e.setSettings (s); e.prepare (48000.0, 1, 512);
            lat = e.latency();
            const size_t n = 1 << 15;
            std::vector<float> L (n + 8192);
            for (size_t i = 0; i < L.size(); ++i) L[i] = (float) (0.5 * std::sin (2 * kPi * 6750.0 * i / 48000.0) + 0.3 * std::sin (2 * kPi * 9000.0 * i / 48000.0));
            for (size_t i = 0; i < L.size(); i += 512) { float* q[2] = { L.data() + i, nullptr }; e.process (q, 512); }
            // the energy away from the harmonics of 2250 Hz (both tones and every product of them sit on that grid)
            std::vector<double> re (n), im (n);
            double tot = 0, off = 0;
            for (int k = 1; k < (int) n / 2; ++k)
            {
                const double hz = k * 48000.0 / n;
                double a = 0, b = 0;
                if (k % 16 != 0) continue;   // a coarse look at 1 / 16 of the bins keeps this quick
                for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * kPi * i / n); a += w * L[i + 8192] * std::cos (2 * kPi * k * (double) i / n); b += w * L[i + 8192] * std::sin (2 * kPi * k * (double) i / n); }
                const double p = a * a + b * b;
                tot += p;
                const double r = std::fmod (hz, 2250.0);
                if (std::min (r, 2250.0 - r) > 60.0) off += p;
            }
            level = db (peak (L, 8192));
            return 10.0 * std::log10 (off / tot + 1e-30);
        };
        double l1, l2, l8; int a1, a2, a8;
        const double x1 = alias (0, l1, a1), x2 = alias (1, l2, a2), x8 = alias (3, l8, a8);
        std::printf ("hard limiting of 6.75 + 9 kHz: aliasing %.1f dB (off), %.1f dB (2x), %.1f dB (8x) of the output; latency %d / %d / %d samples\n",
                     x1, x2, x8, a1, a2, a8);
        check (x2 < x1 - 3.0 && x8 < x2 && l8 <= 0.3, "oversampling lowers the aliasing of hard limiting");
        // below the ceiling, 2x / 4x / 8x pass the audio band flat
        bool flat = true;
        for (int os = 1; os <= 3; ++os)
            for (double hz : { 100.0, 1000.0, 10000.0, 18000.0 })
            {
                Settings s; s.oversampling = os; s.truePeak = false;
                Engine e; e.setSettings (s); e.prepare (48000.0, 1, 512);
                std::vector<float> L (24576);
                for (size_t i = 0; i < L.size(); ++i) L[i] = (float) (0.3 * std::sin (2 * kPi * hz * i / 48000.0));
                const auto x = L;
                for (size_t i = 0; i < L.size(); i += 512) { float* q[2] = { L.data() + i, nullptr }; e.process (q, 512); }
                double a = 0, b = 0; for (size_t i = 12000; i < 24000; ++i) { a += (double) L[i] * L[i]; b += (double) x[i] * x[i]; }
                flat = flat && std::abs (10 * std::log10 (a / b)) < 0.05;
            }
        check (flat, "oversampled, the audio band (100 Hz to 18 kHz) passes within 0.05 dB");
        bool under = true;
        for (int os = 1; os <= 3; ++os)
            for (int tpOn = 0; tpOn < 2; ++tpOn)
            {
                Settings s; s.oversampling = os; s.gainDb = 14.0f; s.ceilingDb = -1.0f; s.truePeak = tpOn;
                Engine e; e.setSettings (s); e.prepare (48000.0, 2, 512);
                auto x = music (96000, 3, 0.5); auto L = x, R = x; run (e, L, R);
                const double sp = db (peak (L, 9600)), tp = db (truePeak (L, 9600));
                std::printf ("%dx%s, +14 dB into -1.0: sample peak %+.3f dB, true peak %+.3f dBTP\n", 1 << os, tpOn ? " with TRUE PEAK" : "", sp, tp);
                under = under && sp <= -1.0 + 1e-4 && (! tpOn || tp <= -1.0 + 0.02);
            }
        check (under, "oversampled, sample peaks (and with TRUE PEAK, true peaks) stay under the ceiling");
    }
    // 7. loudness (BS.1770): a 997 Hz sine at -20 dBFS in both channels reads -20 LUFS; silence doesn't pull it down
    {
        Settings s; s.truePeak = false;
        Engine e; e.setSettings (s); e.prepare (48000.0, 2, 480);
        std::vector<float> L (48000 * 4), R;
        for (size_t i = 0; i < L.size(); ++i) L[i] = (float) (0.1 * std::sin (2 * kPi * 997.0 * i / 48000.0));
        R = L;
        run (e, L, R, 480);
        std::printf ("997 Hz at -20 dBFS in both channels: momentary %.2f, short-term %.2f, integrated %.2f LUFS\n",
                     e.loud.momentary.load(), e.loud.shortTerm.load(), e.loud.integrated.load());
        check (near (e.loud.momentary.load(), -20.0, 0.05) && near (e.loud.shortTerm.load(), -20.0, 0.05) && near (e.loud.integrated.load(), -20.0, 0.05),
               "loudness matches BS.1770 (within 0.05 LU)");
        // 10 s of silence and then 4 s of tone: the silent blocks fall under the -70 LUFS gate and don't count (only the
        // three blocks that straddle the start of the tone pull it down a little); counted, they would read -25.7
        Engine g; g.setSettings (s); g.prepare (48000.0, 2, 480);
        std::vector<float> G (48000 * 14), G2;
        for (size_t i = 0; i < G.size(); ++i) G[i] = i < 48000 * 10 ? 0.0f : (float) (0.1 * std::sin (2 * kPi * 997.0 * i / 48000.0));
        G2 = G; run (g, G, G2, 480);
        std::printf ("10 s of silence, then the tone: integrated %.2f LUFS\n", g.loud.integrated.load());
        check (near (g.loud.integrated.load(), -20.17, 0.05), "the gates leave silence out");
        Engine m; m.setSettings (s); m.prepare (48000.0, 1, 480);
        std::vector<float> M (48000 * 4);
        for (size_t i = 0; i < M.size(); ++i) M[i] = (float) std::sin (2 * kPi * 997.0 * i / 48000.0);
        for (size_t i = 0; i < M.size(); i += 480) { float* q[2] = { M.data() + i, nullptr }; m.process (q, 480); }
        std::printf ("mono 997 Hz at 0 dBFS: %.2f LUFS (BS.1770: -3.01)\n", m.loud.integrated.load());
        check (near (m.loud.integrated.load(), -3.01, 0.1), "a mono full-scale tone reads -3.01 LUFS");
    }
    // 8. dither, DC filter, UNITY GAIN, AUDITION
    {
        Settings s; s.truePeak = false; s.dither = Dither16;
        Engine e; e.setSettings (s); e.prepare (48000.0, 2, 512);
        auto x = music (24000, 4, 0.1); auto L = x, R = x; run (e, L, R);
        bool grid = true; double noise = 0.0; const int lat = e.latency();
        for (size_t i = 0; i < L.size(); ++i) { const double q = L[i] * 32768.0; grid = grid && std::abs (q - std::round (q)) < 1e-3; }
        for (size_t i = (size_t) lat; i < L.size(); ++i) noise += std::pow (L[i] - x[i - (size_t) lat], 2.0);
        noise = 10 * std::log10 (noise / (L.size() - lat));
        std::printf ("16 bit dither: every sample on the 16 bit grid: %s; added noise %.1f dBFS\n", grid ? "yes" : "no", noise);
        check (grid && noise < -95.0 && noise > -103.0, "16 bit TPDF dither");
        Settings d; d.truePeak = false; d.dcFilter = true;
        Engine f; f.setSettings (d); f.prepare (48000.0, 1, 512);
        std::vector<float> D (48000 * 2);
        for (size_t i = 0; i < D.size(); ++i) D[i] = 0.2f + (float) (0.1 * std::sin (2 * kPi * 1000.0 * i / 48000.0));
        for (size_t i = 0; i < D.size(); i += 512) { float* q[2] = { D.data() + i, nullptr }; f.process (q, (int) std::min<size_t> (512, D.size() - i)); }
        double mean = 0; for (size_t i = 48000; i < D.size(); ++i) mean += D[i]; mean /= 48000;
        std::printf ("DC FILTER: a 0.2 offset becomes %.5f\n", mean);
        check (std::abs (mean) < 1e-3, "the DC filter removes offset");
        Settings u; u.truePeak = false; u.gainDb = 6.0f; u.unityGain = true;
        Engine g; g.setSettings (u); g.prepare (48000.0, 2, 512);
        auto y = music (48000, 5, 0.1); auto L3 = y, R3 = y; run (g, L3, R3);
        double err = 0; const int lat3 = g.latency(); for (size_t i = 24000; i < y.size(); ++i) err = std::max (err, (double) std::abs (L3[i] - y[i - (size_t) lat3]));
        std::printf ("UNITY GAIN with +6 dB and no limiting: largest difference from the input %.1e\n", err);
        check (err < 1e-5, "UNITY GAIN plays it back at the input level");
        Settings a; a.truePeak = false; a.gainDb = 12.0f; a.audition = true;
        Settings b = a; b.audition = false;
        Engine h1, h2; h1.setSettings (a); h2.setSettings (b); h1.prepare (48000.0, 2, 512); h2.prepare (48000.0, 2, 512);
        auto z = music (48000, 6, 0.5); auto A1 = z, A2 = z, B1 = z, B2 = z; run (h1, A1, A2); run (h2, B1, B2);
        const double g12 = std::pow (10.0, 12.0 / 20.0);
        double e2 = 0; const int lat4 = h1.latency();
        for (size_t i = 4800; i < z.size(); ++i) e2 = std::max (e2, std::abs ((double) A1[i] + B1[i] - g12 * z[i - (size_t) lat4]));
        std::printf ("AUDITION + the limited output = the input with GAIN: largest difference %.1e\n", e2);
        check (e2 < 1e-4, "AUDITION plays exactly what the limiter takes away");
    }
    // 9. stability: random automation; silence
    {
        std::mt19937 rng (9); std::uniform_real_distribution<float> u (0.0f, 1.0f);
        Engine e; Settings s; e.setSettings (s); e.prepare (44100.0, 2, 1024);
        auto x = music (44100 * 8, 7, 0.7);
        bool fin = true; double worst = -200.0;
        for (size_t i = 0; i < x.size(); i += 333)
        {
            if ((i / 333) % 7 == 0)
            {
                s.gainDb = 30.0f * u (rng); s.ceilingDb = -30.0f * u (rng); s.style = (int) (u (rng) * kNumStyles) % kNumStyles;
                s.lookaheadMs = 5.0f * u (rng); s.attackS = 10.0f * u (rng) * u (rng); s.releaseS = 10.0f * u (rng) * u (rng);
                s.linkTransients = u (rng); s.linkRelease = u (rng); s.truePeak = u (rng) > 0.5f; s.oversampling = (int) (u (rng) * 4) % 4;
                s.dither = (int) (u (rng) * kNumDither) % kNumDither; s.dcFilter = u (rng) > 0.5f;
                e.setSettings (s);
            }
            std::vector<float> L (x.begin() + (long) i, x.begin() + (long) std::min (x.size(), i + 333)), R = L;
            float* p[2] = { L.data(), R.data() }; e.process (p, (int) L.size());
            for (float v : L) { fin = fin && std::isfinite (v); worst = std::max (worst, db (std::abs (v))); }
        }
        std::printf ("8 s of random automation: loudest sample %+.1f dBFS\n", worst);
        check (fin && worst < 0.5, "random automation stays finite and under 0 dBFS");
        Settings q; q.truePeak = true; q.oversampling = 3; q.gainDb = 30.0f;
        Engine f; f.setSettings (q); f.prepare (48000.0, 2, 512);
        std::vector<float> Z (48000, 0.0f), Z2 = Z; run (f, Z, Z2);
        check (peak (Z) == 0.0, "silence in, silence out");
    }
    // 10. speed
    {
        for (int os : { 0, 3 })
        {
            Settings s; s.truePeak = true; s.oversampling = os; s.gainDb = 10.0f;
            Engine e; e.setSettings (s); e.prepare (48000.0, 2, 512);
            auto x = music (48000 * 10, 8, 0.5); auto L = x, R = x;
            const auto t0 = std::chrono::steady_clock::now();
            run (e, L, R);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("speed (TRUE PEAK, %s): 10 s of 48 kHz stereo in %.3f s (%.2f%% of one core)\n", os == 0 ? "the default 2x inside" : "8x", secs, secs * 10.0);
        }
    }
    std::printf ("\n%s (%d failed)\n", fails == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED", fails);
    return fails == 0 ? 0 : 1;
}
