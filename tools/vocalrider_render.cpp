// Offline checks for the EXCLA VOCAL RIDER engine: phrases ridden to the target, the range limits, idle between
// phrases, vocal sensitivity, the music sidechain lifting the target, READ / held fader, fast against slow, output,
// bypass, silence, stability and speed.
#include "../VocalRider/Source/dsp/VocalRiderEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::vocalrider;
static constexpr double sr = 48000.0, kPi = excla::dsp::kPi;

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, const std::vector<float>* music = nullptr, int block = 256)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block)
    {
        const int m = (int) std::min<size_t> ((size_t) block, L.size() - i);
        float* p[2] = { L.data() + i, R.data() + i };
        if (music != nullptr) { const float* s[1] = { music->data() + i }; e.process (p, m, s, 1); }
        else e.process (p, m, nullptr, 0);
    }
}
static double rmsDb (const std::vector<float>& y, size_t a, size_t b)
{
    double s = 0.0; for (size_t i = a; i < b && i < y.size(); ++i) s += (double) y[i] * y[i];
    return 10.0 * std::log10 (s / (double) std::max<size_t> (1, std::min (b, y.size()) - a) * 2.0 + 1e-30);   // sine peak level
}
// phrases of a harmonic "voice" (1.5 s sung, 0.5 s pause) at the given levels (sine-peak dBFS)
static std::vector<float> phrases (const std::vector<double>& levels, double floorDb = -200.0, double pause = 0.5)
{
    const size_t per = (size_t) (sr * (1.5 + pause));
    std::vector<float> x (per * levels.size());
    excla::dsp::Noise nz (5);
    const double fl = std::pow (10.0, floorDb / 20.0);
    for (size_t p = 0; p < levels.size(); ++p)
    {
        const double a = std::pow (10.0, levels[p] / 20.0);
        for (size_t i = 0; i < per; ++i)
        {
            const double t = (double) i / sr;
            const double env = t < 1.5 ? std::min (1.0, std::min (t, 1.5 - t) / 0.01) : 0.0;
            const double v = 0.62 * std::sin (2 * kPi * 220.0 * t) + 0.31 * std::sin (2 * kPi * 440.0 * t + 0.5) + 0.2 * std::sin (2 * kPi * 880.0 * t + 1.0);
            x[p * per + i] = (float) (a * env * v / 0.75 + fl * nz.next());
        }
    }
    return x;
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    // 1. phrases at different levels are ridden to the target
    {
        Settings s; s.rangeMin = -12.0f; s.rangeMax = 12.0f;   // target -21
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        auto x = phrases ({ -30.0, -12.0, -27.0, -15.0 }); auto L = x, R = x; run (e, L, R);
        bool ok = true;
        for (int p = 0; p < 4; ++p)
        {
            const size_t a = (size_t) (sr * (2.0 * p + 0.8)), b = (size_t) (sr * (2.0 * p + 1.4));
            const double in = rmsDb (x, a, b), out = rmsDb (L, a, b);
            std::printf ("phrase at %6.1f dBFS comes out at %6.1f dBFS\n", in, out);
            ok = ok && std::abs (out - (-21.0)) < 1.0;
        }
        check (ok, "every phrase settles within 1 dB of the -21 dBFS target");
    }
    // 2. the range limits the ride
    {
        Settings s;   // range -6..+6
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        auto x = phrases ({ -36.0, -6.0 }); auto L = x, R = x;
        float lo = 100.0f, hi = -100.0f;
        for (size_t i = 0; i < L.size(); i += 256)
        {
            float* p[2] = { L.data() + i, R.data() + i }; e.process (p, (int) std::min<size_t> (256, L.size() - i), nullptr, 0);
            lo = std::min (lo, e.rideDb.load()); hi = std::max (hi, e.rideDb.load());
        }
        std::printf ("range -6..+6, phrases at -36 and -6 dBFS: the ride went from %+.2f to %+.2f dB\n", lo, hi);
        check (lo >= -6.01f && hi <= 6.01f && lo < -5.5f && hi > 5.5f, "the ride stops at RANGE MIN / MAX");
    }
    // 3. idle between phrases; vocal sensitivity decides what counts as a phrase
    {
        Settings s; s.idle = 3.0f;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        auto x = phrases ({ -12.0 }, -60.0, 2.0); auto L = x, R = x;
        run (e, L, R);
        const float rideEnd = e.rideDb.load();
        std::printf ("2 s after a loud phrase (noise at -60 dBFS): ride %+.2f dB (idle +3), %s\n", rideEnd, e.activity.load() ? "Ride" : "Idle");
        check (std::abs (rideEnd - 3.0f) < 0.6f && ! e.activity.load(), "between phrases it rests at IDLE");
        Settings q; Engine f; f.setSettings (q); f.prepare (sr, 2);
        auto n50 = phrases ({ -200.0 }, -50.0); auto a = n50, b = n50; run (f, a, b);
        const bool atZero = f.activity.load();
        q.vocalSens = 12.0f; Engine h; h.setSettings (q); h.prepare (sr, 2);
        a = n50; b = n50; run (h, a, b);
        std::printf ("a -50 dBFS floor: %s at VOCAL SENSITIVITY 0, %s at +12\n", atZero ? "Ride" : "Idle", h.activity.load() ? "Ride" : "Idle");
        check (! atZero && h.activity.load(), "higher vocal sensitivity hears quieter material as a phrase");
    }
    // 4. the music sidechain lifts the target
    {
        Settings s; s.rangeMin = -12.0f; s.rangeMax = 12.0f;
        auto x = phrases ({ -21.0, -21.0 });
        std::vector<float> m (x.size());
        excla::dsp::Noise nz (9);
        for (auto& v : m) v = (float) (0.2 * 1.7320508 * nz.next());   // -14 dBFS (sine-peak reading)
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        auto L = x, R = x; run (e, L, R, &m);
        const double with = rmsDb (L, (size_t) (sr * 2.8), (size_t) (sr * 3.4));
        Engine f; f.setSettings (s); f.prepare (sr, 2);
        auto L2 = x, R2 = x; run (f, L2, R2);
        const double without = rmsDb (L2, (size_t) (sr * 2.8), (size_t) (sr * 3.4));
        std::printf ("music at -14 dBFS on the sidechain: the vocal comes out at %.1f dBFS (%.1f without), influence %.2f\n", with, without, e.musicInfluence.load());
        check (with - without > 5.0 && with - without < 8.0 && e.musicInfluence.load() > 0.4f, "louder music lifts the vocal (about 8 dB here)");
        s.musicSens = -12.0f; Engine g; g.setSettings (s); g.prepare (sr, 2);
        auto L3 = x, R3 = x; run (g, L3, R3, &m);
        const double less = rmsDb (L3, (size_t) (sr * 2.8), (size_t) (sr * 3.4));
        std::printf ("MUSIC SENSITIVITY -12: %.1f dBFS\n", less);
        check (less < with - 4.0, "lower music sensitivity lifts it less");
    }
    // 5. READ plays the RIDER parameter; holding the fader overrides; OUTPUT trims; bypass
    {
        Settings s; s.mode = 2; s.rider = -4.5f;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        auto x = phrases ({ -30.0 }); auto L = x, R = x; run (e, L, R);
        const double g = rmsDb (L, (size_t) (sr * 0.8), (size_t) (sr * 1.4)) - rmsDb (x, (size_t) (sr * 0.8), (size_t) (sr * 1.4));
        std::printf ("READ with the rider at -4.5 dB: %+.2f dB\n", g);
        check (std::abs (g + 4.5) < 0.05, "READ applies the rider parameter");
        Settings h; h.held = true; h.rider = 2.0f; h.outDb = -3.0f;
        Engine f; f.setSettings (h); f.prepare (sr, 2);
        L = x; R = x; run (f, L, R);
        const double g2 = rmsDb (L, (size_t) (sr * 0.8), (size_t) (sr * 1.4)) - rmsDb (x, (size_t) (sr * 0.8), (size_t) (sr * 1.4));
        std::printf ("rider held at +2 dB, OUTPUT -3 dB: %+.2f dB\n", g2);
        check (std::abs (g2 + 1.0) < 0.05, "a held fader overrides the ride; OUTPUT trims after it");
        Settings b; b.bypassed = true; b.outDb = 6.0f;
        Engine k; k.setSettings (b); k.prepare (sr, 2);
        L = x; R = x; run (k, L, R);
        double err = 0; for (size_t i = 0; i < x.size(); ++i) err = std::max (err, (double) std::abs (L[i] - x[i]));
        check (err == 0.0, "bypass is the dry signal (no latency)");
    }
    // 6. FAST reacts sooner than SLOW
    {
        auto timeTo = [] (bool fast)
        {
            Settings s; s.fast = fast; s.rangeMin = -12.0f; s.rangeMax = 12.0f;
            Engine e; e.setSettings (s); e.prepare (sr, 2);
            auto x = phrases ({ -15.0 }); auto L = x, R = x;
            std::vector<float> ride;
            for (size_t i = 0; i < L.size(); i += 64)
            {
                float* p[2] = { L.data() + i, R.data() + i }; e.process (p, (int) std::min<size_t> (64, L.size() - i), nullptr, 0);
                ride.push_back (e.rideDb.load());
            }
            const float settled = ride[(size_t) (1.4 * sr / 64)];   // where it ends up in the phrase
            for (size_t k = 0; k < ride.size(); ++k) if (ride[k] < 0.9f * settled) return (double) k * 64.0 / sr;
            return 99.0;
        };
        const double tf = timeTo (true), ts = timeTo (false);
        std::printf ("a phrase 6 dB over the target: 90%% of the ride in %.0f ms (FAST), %.0f ms (SLOW)\n", tf * 1000.0, ts * 1000.0);
        check (tf < 0.2 && ts > tf * 2.0 && ts < 1.0, "FAST rides within 200 ms, SLOW takes longer");
    }
    // 7. silence, stability
    {
        Settings s; s.rangeMin = -12.0f; s.rangeMax = 12.0f; s.vocalSens = 12.0f; s.fast = true;
        Engine e; e.setSettings (s); e.prepare (sr, 2);
        std::vector<float> z (48000, 0.0f), z2 = z; run (e, z, z2);
        float pk = 0; for (float v : z) pk = std::max (pk, std::abs (v));
        check (pk == 0.0f, "silence in, silence out");
        std::vector<float> L ((size_t) sr * 3), R (L.size()), M (L.size()); excla::dsp::Noise nz (11);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = (i / 4800) % 2 ? nz.next() : 0.0f; R[i] = (i % 5000 == 0) ? 1.0f : L[i]; M[i] = nz.next(); }
        run (e, L, R, &M, 37);
        float hp = 0; bool fin = true; for (size_t i = 0; i < L.size(); ++i) { hp = std::max ({ hp, std::abs (L[i]), std::abs (R[i]) }); fin = fin && std::isfinite (L[i]) && std::isfinite (R[i]); }
        std::printf ("full-scale bursts, clicks and loud music: peak %.2f\n", hp);
        check (fin && hp < 4.1f, "loud, jumpy material stays finite and within the range (+12 dB)");
    }
    // 8. speed
    {
        Settings s;
        Engine e; e.setSettings (s); e.prepare (96000.0, 2);
        std::vector<float> L (512), R (512), M (512); excla::dsp::Noise nz (1);
        const int blocks = 96000 * 10 / 512;
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i) { L[(size_t) i] = 0.3f * nz.next(); R[(size_t) i] = 0.3f * nz.next(); M[(size_t) i] = 0.2f * nz.next(); }
            float* p[2] = { L.data(), R.data() }; const float* sc[1] = { M.data() }; e.process (p, 512, sc, 1);
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("speed: 10 s of 96 kHz stereo in %.3f s (%.2f%% of one core)\n", secs, secs * 10.0);
    }
    std::printf ("\n%s (%d failed)\n", fails == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED", fails);
    return fails == 0 ? 0 : 1;
}
