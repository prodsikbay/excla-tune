// Offline checks for the EXCLA MOVEMENT engine: AM depth, FM pitch swing, rotation positions, auto-pan, tempo lock, mix,
// bypass, smooth square edges and speed.
#include "../Movement/Source/dsp/MovementEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::movement;
static constexpr double kPi = excla::dsp::kPi;

static Settings only (bool am, bool fm, bool rot)
{
    Settings s; s.amOn = am; s.fmOn = fm; s.rotOn = rot; s.panOn = false; s.mix = 100.0f;
    return s;
}

static void run (const Settings& s, std::vector<float>& L, std::vector<float>* R, bool stereoIn, double sr = 48000.0)
{
    Engine e; e.setSettings (s); e.prepare (sr, R ? 2 : 1, stereoIn);
    for (size_t i = 0; i < L.size(); i += 256)
    {
        const int m = (int) std::min<size_t> (256, L.size() - i);
        float* p[2] = { L.data() + i, R ? R->data() + i : nullptr };
        e.process (p, m);
    }
}

int main()
{
    const double sr = 48000.0;
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };
    auto sine = [sr] (size_t n, double f, double a) { std::vector<float> x (n); for (size_t i = 0; i < n; ++i) x[i] = (float) (a * std::sin (2 * kPi * f * (double) i / sr)); return x; };

    // 1. bypass and MIX 0 are exact
    {
        Settings s; s.bypassed = true;
        auto L = sine (48000, 440, 0.5), R = sine (48000, 660, 0.5); const auto L0 = L, R0 = R;
        run (s, L, &R, true);
        double e = 0; for (size_t i = 0; i < L.size(); ++i) e = std::max (e, (double) std::max (std::abs (L[i] - L0[i]), std::abs (R[i] - R0[i])));
        check (e == 0.0, "bypass exact");
        Settings m; m.mix = 0.0f;
        L = L0; R = R0; run (m, L, &R, true);
        e = 0; for (size_t i = 0; i < L.size(); ++i) e = std::max (e, (double) std::max (std::abs (L[i] - L0[i]), std::abs (R[i] - R0[i])));
        check (e < 1e-6, "MIX 0 is the dry signal");
    }
    // 2. AM depth: 50 % swings the gain between 0.5 and 1, 100 % reaches silence
    for (float depth : { 50.0f, 100.0f })
    {
        auto s = only (true, false, false); s.amDepth = depth; s.hz = 2.0f; s.wave = 0;
        auto L = sine ((size_t) sr * 2, 1000, 0.5);
        run (s, L, nullptr, false);
        float lo = 1e9f, hi = 0;
        for (size_t b = 24000; b + 48 <= L.size(); b += 48)
        {
            float pk = 0; for (size_t i = b; i < b + 48; ++i) pk = std::max (pk, std::abs (L[i]));
            lo = std::min (lo, pk); hi = std::max (hi, pk);
        }
        std::printf ("AM depth %.0f%%: gain swings %.3f .. %.3f\n", depth, lo / 0.5f, hi / 0.5f);
        check (std::abs (hi / 0.5f - 1.0f) < 0.02f && std::abs (lo / 0.5f - (1.0f - depth * 0.01f)) < 0.03f, "AM depth");
    }
    // 3. FM: 1 kHz tone, 5 Hz LFO, depth 100 % swings about a semitone each way
    {
        auto s = only (false, true, false); s.fmDepth = 100.0f; s.hz = 5.0f;
        auto L = sine ((size_t) sr * 2, 1000, 0.5);
        run (s, L, nullptr, false);
        // instantaneous frequency from zero crossings
        double fmin = 1e9, fmax = 0; double lastX = -1;
        for (size_t i = 24000; i + 1 < L.size(); ++i)
            if (L[i] <= 0 && L[i + 1] > 0)
            {
                const double x = (double) i + L[i] / (L[i] - L[i + 1]);
                if (lastX > 0) { const double f = sr / (x - lastX); fmin = std::min (fmin, f); fmax = std::max (fmax, f); }
                lastX = x;
            }
        std::printf ("FM depth 100%% at 5 Hz: %.1f .. %.1f Hz (a semitone each way: 943.9 .. 1059.5)\n", fmin, fmax);
        check (fmin > 930 && fmin < 955 && fmax > 1048 && fmax < 1072, "FM swing about a semitone");
        s.fmDepth = 0.0f; L = sine ((size_t) sr, 1000, 0.5); const auto L0 = L;
        run (s, L, nullptr, false);
        // depth 0: a steady tone (a plain short delay, no pitch movement)
        double fmin0 = 1e9, fmax0 = 0, last0 = -1;
        for (size_t i = 24000; i + 1 < L.size(); ++i)
            if (L[i] <= 0 && L[i + 1] > 0)
            {
                const double x = (double) i + L[i] / (L[i] - L[i + 1]);
                if (last0 > 0) { const double f = sr / (x - last0); fmin0 = std::min (fmin0, f); fmax0 = std::max (fmax0, f); }
                last0 = x;
            }
        std::printf ("FM depth 0: %.2f .. %.2f Hz\n", fmin0, fmax0);
        check (fmax0 - fmin0 < 0.5 && L0.size() == L.size(), "FM depth 0 leaves the pitch alone");
    }
    // 4. rotation: positions
    {
        auto s = only (false, false, true); s.range = 0.0f;
        for (float c : { 0.0f, 90.0f, -90.0f, 180.0f })
        {
            s.center = c;
            auto L = sine (24000, 500, 0.5); std::vector<float> R = L;
            run (s, L, &R, false);
            float pl = 0, pr = 0; for (size_t i = 12000; i < L.size(); ++i) { pl = std::max (pl, std::abs (L[i])); pr = std::max (pr, std::abs (R[i])); }
            std::printf ("rotation centre %+4.0f: left %.3f right %.3f\n", c, pl / 0.5f, pr / 0.5f);
            if (c == 0.0f)  check (std::abs (pl - pr) < 1e-3f && std::abs (pl / 0.5f - 1.0f) < 0.01f, "front is centred at unity");
            if (c == 90.0f) check (pl < 1e-3f, "+90 is hard right");
            if (c == -90.0f) check (pr < 1e-3f, "-90 is hard left");
            if (c == 180.0f) check (std::abs (pl - pr) < 1e-3f && pl / 0.5f < 0.8f, "behind: centred, quieter");
        }
        // range 360 at 1 Hz: the sound visits both sides
        s.center = 0.0f; s.range = 360.0f; s.hz = 1.0f;
        auto L = sine (96000, 500, 0.5); std::vector<float> R = L;
        run (s, L, &R, false);
        float minL = 1, minR = 1;
        for (size_t b = 0; b + 480 <= L.size(); b += 480)
        {
            float a = 0, c = 0; for (size_t i = b; i < b + 480; ++i) { a = std::max (a, std::abs (L[i])); c = std::max (c, std::abs (R[i])); }
            minL = std::min (minL, a); minR = std::min (minR, c);
        }
        check (minL < 0.02f && minR < 0.02f, "a full rotation reaches both sides");
    }
    // 4b. PAN: DEPTH 100 % swings hard left to hard right, 50 % half way; it sits on top of the rotation; PHASE offsets it
    {
        auto swing = [&] (float depth, bool stereo, int phase, float& minL, float& minR, float& firstPos)
        {
            auto s = only (false, false, false); s.panOn = true; s.panDepth = depth; s.panPhase = phase; s.hz = 1.0f;
            auto L = sine (96000, 500, 0.5); std::vector<float> R = stereo ? sine (96000, 700, 0.5) : L;
            Engine e; e.setSettings (s); e.prepare (sr, 2, stereo);
            minL = 1.0f; minR = 1.0f; firstPos = 0.0f;
            for (size_t i = 0; i < L.size(); i += 480)
            {
                float* p[2] = { L.data() + i, R.data() + i }; e.process (p, 480);
                if (i == 12000) firstPos = e.panPosition();   // a quarter cycle in
                float a = 0, c = 0; for (size_t k = i; k < i + 480; ++k) { a = std::max (a, std::abs (L[k])); c = std::max (c, std::abs (R[k])); }
                if (i >= 4800) { minL = std::min (minL, a); minR = std::min (minR, c); }
            }
        };
        float l100, r100, l50, r50, ls, rs, p0, p90, dummy;
        swing (100.0f, false, 0, l100, r100, p0);
        swing (50.0f, false, 0, l50, r50, dummy);
        swing (100.0f, true, 1, ls, rs, p90);
        std::printf ("pan 1 Hz, mono in: DEPTH 100 lowest left %.3f right %.3f; DEPTH 50 lowest left %.3f right %.3f\n", l100, r100, l50, r50);
        std::printf ("pan position a quarter cycle in: %.2f at PHASE 0, %.2f at PHASE 90; stereo in at DEPTH 100: lowest left %.3f right %.3f\n", p0, p90, ls, rs);
        check (l100 < 0.01f && r100 < 0.01f, "PAN 100 % reaches hard left and hard right");
        check (l50 > 0.15f && r50 > 0.15f && l50 < 0.5f && r50 < 0.5f, "PAN 50 % swings half way");
        check (p0 > 0.95f && std::abs (p90) < 0.1f, "PAN PHASE offsets the swing");
        check (ls < 0.01f && rs < 0.01f, "a stereo source pans all the way too");
        // centred at the LFO's zero crossing: unity, like the rotation's front
        auto s = only (false, false, false); s.panOn = true; s.panDepth = 0.0f;
        auto L = sine (24000, 500, 0.5); std::vector<float> R = L; run (s, L, &R, false);
        float pl = 0, pr = 0; for (size_t i = 12000; i < L.size(); ++i) { pl = std::max (pl, std::abs (L[i])); pr = std::max (pr, std::abs (R[i])); }
        check (std::abs (pl / 0.5f - 1.0f) < 0.01f && std::abs (pr / 0.5f - 1.0f) < 0.01f, "PAN DEPTH 0 leaves the sound centred at unity");
    }
    // 5. tempo lock: SYNC x1 at 120 BPM, song position on a beat -> the LFO starts its cycle there
    {
        auto s = only (true, false, false); s.sync = true; s.playing = true; s.bpm = 120.0; s.ppq = 8.0; s.amDepth = 100.0f; s.amPhase = 0;
        Engine e; e.setSettings (s); e.prepare (sr, 1, false);
        std::vector<float> L (256, 1.0f); float* p[2] = { L.data(), nullptr }; e.process (p, 256);
        std::printf ("sync: LFO phase after one block on a beat %.4f (expected %.4f), rate %.2f Hz\n", e.lfoPhase(), 256.0 / 24000.0, e.rateHz());
        check (std::abs (e.lfoPhase() - 256.0 / 24000.0) < 1e-4 && std::abs (e.rateHz() - 2.0) < 1e-9, "tempo lock");
        s.factor = 17; e.setSettings (s); e.process (p, 256);
        check (std::abs (e.rateHz() - 200.0) < 1e-6, "x100 runs at audio rate");
    }
    // 6. square AM has no hard steps
    {
        auto s = only (true, false, false); s.wave = 4; s.amDepth = 100.0f; s.hz = 5.0f;
        std::vector<float> L ((size_t) sr, 1.0f);
        run (s, L, nullptr, false);
        float step = 0; for (size_t i = 4800; i < L.size(); ++i) step = std::max (step, std::abs (L[i] - L[i - 1]));   // after the delay line fills
        std::printf ("square AM 5 Hz: largest step between samples %.4f\n", step);
        check (step < 0.02f, "square edges are smoothed");
    }
    // 7. silence
    {
        Settings s; std::vector<float> L (9600, 0.0f), R (9600, 0.0f);
        run (s, L, &R, true);
        float pk = 0; for (size_t i = 0; i < L.size(); ++i) pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i])));
        check (pk == 0.0f, "silence in, silence out");
    }
    // 8. speed
    {
        Settings s; s.hz = 3.0f;
        Engine e; e.setSettings (s); e.prepare (96000.0, 2, true);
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
