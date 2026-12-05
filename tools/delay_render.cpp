// Offline checks for the EXCLA DELAY engine: echo timing and level, feedback decay, ping pong / L / R routing, the
// filters, the dry / wet law, modulation, time jumps (crossfaded), runaway feedback staying bounded, tails, silence
// and speed.
#include "../Delay/Source/dsp/DelayEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::delay;
static constexpr double sr = 48000.0, kPi = excla::dsp::kPi;

static Settings clean()
{
    Settings s; s.feedback = 0.0f; s.mix = 100.0f; s.analog = 0; s.hpHz = 20.0f; s.lpHz = 20000.0f; s.depth = 0.0f; s.mode = 2;
    return s;
}

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, int block = 256)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block)
    {
        const int m = (int) std::min<size_t> ((size_t) block, L.size() - i);
        float* p[2] = { L.data() + i, R.data() + i };
        e.process (p, m);
    }
}
static void run (const Settings& s, std::vector<float>& L, std::vector<float>& R)
{
    Engine e; e.setSettings (s); e.prepare (sr, 2); run (e, L, R);
}

// a Hann-windowed tone burst at the start
static std::vector<float> burst (size_t n, double hz, double ms, double amp = 0.5)
{
    std::vector<float> x (n, 0.0f);
    const size_t len = (size_t) (ms * 0.001 * sr);
    for (size_t i = 0; i < len && i < n; ++i)
        x[i] = (float) (amp * 0.5 * (1.0 - std::cos (2 * kPi * (double) i / (double) len)) * std::sin (2 * kPi * hz * (double) i / sr));
    return x;
}
static double rmsDb (const std::vector<float>& y, size_t a, size_t b)
{
    double s = 0.0; for (size_t i = a; i < b && i < y.size(); ++i) s += (double) y[i] * y[i];
    return 10.0 * std::log10 (s / (double) std::max<size_t> (1, b - a) + 1e-30);
}
// the lag (around 'guess') at which y best matches x
static int bestLag (const std::vector<float>& x, const std::vector<float>& y, int guess, int span, size_t len)
{
    int best = guess; double bestC = -1e30;
    for (int lag = guess - span; lag <= guess + span; ++lag)
    {
        double c = 0.0;
        for (size_t i = 0; i < len; ++i) { const size_t j = i + (size_t) lag; if (j < y.size()) c += (double) x[i] * y[j]; }
        if (c > bestC) { bestC = c; best = lag; }
    }
    return best;
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };
    const size_t n = (size_t) (sr * 2.0);
    const size_t bl = (size_t) (0.04 * sr);   // the burst: 40 ms

    // 0. tempo maths
    std::printf ("1/8 at 120 = %.1f ms, 1/4D = %.1f ms, 1/8T = %.2f ms, 2 BAR = %.0f ms\n", noteMs (10, 120), noteMs (15, 120), noteMs (8, 120), noteMs (19, 120));
    check (std::abs (noteMs (10, 120) - 250.0) < 1e-9 && std::abs (noteMs (15, 120) - 750.0) < 1e-9 && std::abs (noteMs (19, 120) - 4000.0) < 1e-9, "note values at a tempo");
    check (nearestNote (370.0, 120.0) == 12, "nearest note to 370 ms at 120 BPM is 1/8D");
    // 1. one echo, on time and at unity
    {
        auto s = clean(); s.delayMs = 250.0f;
        auto x = burst (n, 1000.0, 40.0); auto L = x, R = x;
        run (s, L, R);
        const int D = (int) (0.25 * sr);
        const int lag = bestLag (x, L, D, 60, bl);
        const double g = rmsDb (L, (size_t) lag, (size_t) lag + bl) - rmsDb (x, 0, bl);
        std::printf ("echo at %d samples (expected %d), level %.2f dB; before it %.1f dBFS\n", lag, D, g, rmsDb (L, bl + 100, (size_t) D - 200));
        check (std::abs (lag - D) <= 1, "the echo comes exactly one delay later");
        check (std::abs (g) < 0.05, "the echo is at unity with the filters open and analog off");
        check (rmsDb (L, bl + 100, (size_t) D - 200) < -120.0, "nothing between the dry and the echo (100 % wet: no dry)");
    }
    // 2. feedback: each repeat falls by the loop gain
    {
        auto s = clean(); s.delayMs = 200.0f; s.feedback = 90.0f;
        auto x = burst (n, 1000.0, 40.0, 0.25); auto L = x, R = x; run (s, L, R);
        const size_t D = (size_t) (0.2 * sr);
        const double e1 = rmsDb (L, D, D + bl), e2 = rmsDb (L, 2 * D, 2 * D + bl), e3 = rmsDb (L, 3 * D, 3 * D + bl);
        std::printf ("feedback 90 %%: repeats %.2f / %.2f dB apart (expected %.2f)\n", e2 - e1, e3 - e2, 20 * std::log10 (loopGain (90.0f)));
        check (std::abs ((e2 - e1) - 20 * std::log10 (loopGain (90.0f))) < 0.3, "each repeat falls by the loop gain");
    }
    // 3. ping pong, L, R
    {
        auto s = clean(); s.delayMs = 200.0f; s.feedback = 90.0f; s.mode = 1;
        auto x = burst (n, 1000.0, 40.0, 0.25); auto L = x, R = x; run (s, L, R);
        const size_t D = (size_t) (0.2 * sr);
        const double l1 = rmsDb (L, D, D + bl), r1 = rmsDb (R, D, D + bl), l2 = rmsDb (L, 2 * D, 2 * D + bl), r2 = rmsDb (R, 2 * D, 2 * D + bl);
        std::printf ("ping pong: echo 1 L %.1f / R %.1f dB, echo 2 L %.1f / R %.1f dB\n", l1, r1, l2, r2);
        check (l1 - r1 > 60.0 && r2 - l2 > 60.0, "ping pong alternates left and right");
        Settings sl = s; sl.mode = 0; auto a = x, ar = x; run (sl, a, ar);
        Settings sr2 = s; sr2.mode = 3; auto b = x, br = x; run (sr2, b, br);
        std::printf ("L mode: echo L %.1f / R %.1f dB; R mode: echo L %.1f / R %.1f dB\n", rmsDb (a, D, D + bl), rmsDb (ar, D, D + bl), rmsDb (b, D, D + bl), rmsDb (br, D, D + bl));
        check (rmsDb (a, D, 3 * D) - rmsDb (ar, D, 3 * D) > 60.0 && rmsDb (br, D, 3 * D) - rmsDb (b, D, 3 * D) > 60.0, "L and R put the echoes on one side");
    }
    // 4. filters
    {
        auto s = clean(); s.delayMs = 100.0f; s.lpHz = 1000.0f;
        auto x = burst (n, 5000.0, 40.0); auto L = x, R = x; run (s, L, R);
        const size_t D = (size_t) (0.1 * sr);
        const double lp = rmsDb (L, D, D + bl) - rmsDb (x, 0, bl);
        auto s2 = clean(); s2.delayMs = 100.0f; s2.hpHz = 1000.0f;
        auto y = burst (n, 100.0, 40.0); auto M = y, Q = y; run (s2, M, Q);
        const double hp = rmsDb (M, D, D + bl) - rmsDb (y, 0, bl);
        std::printf ("LOPASS 1 kHz on a 5 kHz echo: %.1f dB; HIPASS 1 kHz on a 100 Hz echo: %.1f dB\n", lp, hp);
        check (lp < -20.0 && hp < -20.0, "the filters shape the echoes");
        auto s3 = clean(); s3.delayMs = 100.0f; s3.feedback = 150.0f; s3.lpHz = 3000.0f;
        auto z = burst (n, 5000.0, 40.0, 0.25); auto A = z, B = z; run (s3, A, B);
        check (rmsDb (A, 3 * D, 3 * D + bl) < rmsDb (A, D, D + bl) - 20.0, "each repeat is filtered again (darker and darker)");
    }
    // 5. dry / wet
    {
        auto s = clean(); s.delayMs = 100.0f; s.mix = 0.0f; s.feedback = 100.0f;
        auto x = burst (n, 700.0, 40.0); auto L = x, R = x; run (s, L, R);
        double err = 0; for (size_t i = 0; i < n; ++i) err = std::max (err, (double) std::abs (L[i] - x[i]));
        std::printf ("DRY / WET 0: max difference from the input %.2e\n", err);
        check (err < 1e-6, "dry / wet 0 is the dry signal");
        auto s2 = s; s2.mix = 50.0f; auto a = x, ar = x; run (s2, a, ar);
        const size_t D = (size_t) (0.1 * sr);
        check (std::abs (rmsDb (a, 0, bl) - rmsDb (x, 0, bl)) < 0.1 && std::abs (rmsDb (a, D, D + bl) - rmsDb (x, 0, bl)) < 0.3, "at 50 % both dry and echo are at full level");
    }
    // 6. modulation: a 1 kHz echo's pitch wobbles
    {
        auto s = clean(); s.delayMs = 50.0f; s.depth = 100.0f; s.rateHz = 1.0f;
        std::vector<float> x (n); for (size_t i = 0; i < n; ++i) x[i] = (float) (0.5 * std::sin (2 * kPi * 1000.0 * (double) i / sr));
        auto L = x, R = x; run (s, L, R);
        // instantaneous frequency from zero crossings
        double fmin = 1e9, fmax = 0; double last = -1;
        for (size_t i = (size_t) (0.3 * sr); i < n; ++i)
            if (L[i - 1] < 0.0f && L[i] >= 0.0f)
            {
                const double t = (double) (i - 1) + L[i - 1] / (L[i - 1] - L[i]);
                if (last > 0) { const double f = sr / (t - last); fmin = std::min (fmin, f); fmax = std::max (fmax, f); }
                last = t;
            }
        std::printf ("DEPTH 100 at 1 Hz: the echo swings %.1f .. %.1f Hz\n", fmin, fmax);
        check (fmax - fmin > 25.0 && fmax - fmin < 60.0, "modulation wobbles the echo's pitch (about +-19 Hz at 1 kHz)");
    }
    // 7. a jump in time crossfades (no click)
    {
        auto s = clean(); s.delayMs = 100.0f;
        std::vector<float> x ((size_t) (sr * 3)); for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (0.5 * std::sin (2 * kPi * 200.0 * (double) i / sr));
        auto L = x, R = x;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        double maxStep = 0.0;
        for (size_t i = 0; i < x.size(); i += 256)
        {
            if (i == (size_t) sr) { s.delayMs = 900.0f; e.setSettings (s); }
            if (i == (size_t) (sr * 2)) { s.delayMs = 330.0f; e.setSettings (s); }
            float* p[2] = { L.data() + i, R.data() + i }; e.process (p, (int) std::min<size_t> (256, x.size() - i));
        }
        for (size_t i = (size_t) (0.2 * sr); i < x.size(); ++i) maxStep = std::max (maxStep, (double) std::abs (L[i] - L[i - 1]));
        std::printf ("time jumps 100 -> 900 -> 330 ms on a 200 Hz tone: largest sample step %.4f (the tone alone: %.4f)\n", maxStep, 0.5 * 2 * kPi * 200 / sr);
        check (maxStep < 0.04, "time jumps crossfade without clicks");
        check (std::abs (e.currentDelayMs() - 330.0) < 1.0, "the new time is reached");
    }
    // 8. runaway feedback stays bounded; tails decay; silence
    {
        Settings s; s.delayMs = 120.0f; s.feedback = 200.0f; s.analog = 4; s.lofi = true; s.mix = 100.0f; s.depth = 40.0f; s.rateHz = 3.0f;
        std::vector<float> L ((size_t) (sr * 10)), R = L; excla::dsp::Noise nz (3);
        for (size_t i = 0; i < (size_t) sr; ++i) { L[i] = 0.9f * nz.next(); R[i] = 0.9f * nz.next(); }
        Engine e; e.setSettings (s); e.prepare (sr, 2); run (e, L, R);
        float pk = 0; bool finite = true; for (size_t i = 0; i < L.size(); ++i) { pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i]))); finite = finite && std::isfinite (L[i]) && std::isfinite (R[i]); }
        std::printf ("FEEDBACK 200 + ANALOG 4 + LOFI on loud noise for 10 s: peak %.2f\n", pk);
        check (finite && pk < 2.0f, "runaway feedback stays finite and bounded");
        s.analog = 0; s.lofi = false;
        std::vector<float> L2 ((size_t) (sr * 10)), R2 = L2;
        for (size_t i = 0; i < (size_t) sr; ++i) { L2[i] = 0.9f * nz.next(); R2[i] = 0.9f * nz.next(); }
        Engine e2; e2.setSettings (s); e2.prepare (sr, 2); run (e2, L2, R2);
        float pk2 = 0; for (size_t i = 0; i < L2.size(); ++i) pk2 = std::max (pk2, std::max (std::abs (L2[i]), std::abs (R2[i])));
        std::printf ("the same with ANALOG off (the clean loop's safety ceiling): peak %.2f\n", pk2);
        check (std::isfinite (pk2) && pk2 < 2.0f, "runaway feedback stays bounded with analog off too");
        for (int analogLevel : { 0, 2 })
        {
            Settings t = clean(); t.delayMs = 150.0f; t.feedback = 120.0f; t.analog = analogLevel;
            std::vector<float> A ((size_t) (sr * 30)), B; auto bb = burst (A.size(), 800.0, 40.0); A = bb; B = bb;
            Engine f; f.setSettings (t); f.prepare (sr, 2); run (f, A, B);
            std::printf ("FEEDBACK 120, ANALOG %d: the tail after 25 s is at %.1f dBFS\n", analogLevel, rmsDb (A, (size_t) (sr * 25), A.size()));
            if (analogLevel == 0) check (rmsDb (A, (size_t) (sr * 25), A.size()) < -120.0, "a long tail fades out");
            else check (rmsDb (A, (size_t) (sr * 25), A.size()) < -80.0, "with ANALOG only the hiss and hum remain");
        }
        Settings z = clean(); z.feedback = 150.0f; std::vector<float> A (48000, 0.0f), B = A; run (z, A, B);
        float zp = 0; for (float v : A) zp = std::max (zp, std::abs (v));
        check (zp <= 0.0f, "silence in, silence out (analog off)");
    }
    // 9. bypass and mono
    {
        auto s = clean(); s.bypassed = true; s.delayMs = 100.0f; s.feedback = 100.0f;
        auto x = burst (n, 700.0, 40.0); auto L = x, R = x; run (s, L, R);
        double err = 0; for (size_t i = 0; i < n; ++i) err = std::max (err, (double) std::abs (L[i] - x[i]));
        check (err < 1e-6, "bypass is the dry signal");
        Settings m = clean(); m.delayMs = 100.0f; m.mode = 1;
        Engine e; e.setSettings (m); e.prepare (sr, 1);
        auto M = burst (n, 700.0, 40.0); float* p[2] = { M.data(), nullptr };
        for (size_t i = 0; i < n; i += 256) { p[0] = M.data() + i; e.process (p, (int) std::min<size_t> (256, n - i)); }
        const size_t D = (size_t) (0.1 * sr);
        check (std::abs (rmsDb (M, D, D + bl) - rmsDb (burst (n, 700.0, 40.0), 0, bl)) < 0.3, "mono: the ping pong echoes sum to unity");
    }
    // 10. speed
    {
        Settings s; s.analog = 4; s.depth = 30.0f; s.lofi = true; s.feedback = 120.0f; s.mode = 1;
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
