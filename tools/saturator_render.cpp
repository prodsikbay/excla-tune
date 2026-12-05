// Offline checks for the EXCLA SATURATOR engine: latency and clean paths, harmonics against DRIVE for TG and REDD,
// aliasing, compander lift, EQ shapes, routing, output limiter, bypass and speed.
#include "../Saturator/Source/dsp/SaturatorEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::saturator;
static constexpr double kPi = excla::dsp::kPi;

static Settings clean()   // everything neutral: no EQ, no compander, saturator off, fully wet
{
    Settings s;
    s.preOn = s.postOn = false; s.compOn = false; s.mode = 2; s.mix = 100.0f;
    return s;
}

static void run (const Settings& s, std::vector<float>& L, std::vector<float>* R, double sr = 48000.0)
{
    Engine e; e.setSettings (s); e.prepare (sr, R ? 2 : 1);
    for (size_t i = 0; i < L.size(); i += 256)
    {
        const int m = (int) std::min<size_t> (256, L.size() - i);
        float* p[2] = { L.data() + i, R ? R->data() + i : nullptr };
        e.process (p, m);
    }
}

static double magAt (const std::vector<float>& x, double f, double sr, size_t from)
{
    double re = 0, im = 0;
    const size_t n = x.size() - from;
    for (size_t i = from; i < x.size(); ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * kPi * (double) (i - from) / (double) (n - 1));
        const double ph = 2.0 * kPi * f * (double) i / sr;
        re += w * x[i] * std::cos (ph); im += w * x[i] * std::sin (ph);
    }
    return 4.0 * std::sqrt (re * re + im * im) / (double) n;   // Hann: amplitude
}

struct Tone { double gainDb, h2, h3, h5; };
static Tone tone (const Settings& s, double freq, double levelDb, double sr = 48000.0)
{
    const double a = std::pow (10.0, levelDb / 20.0);
    std::vector<float> x ((size_t) sr);
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (a * std::sin (2.0 * kPi * freq * (double) i / sr));
    run (s, x, nullptr, sr);
    const size_t from = x.size() / 2;
    const double m1 = magAt (x, freq, sr, from);
    auto rel = [&] (int k) { return k * freq < sr / 2 ? 20.0 * std::log10 (magAt (x, k * freq, sr, from) / m1 + 1e-12) : -200.0; };
    return { 20.0 * std::log10 (m1 / a), rel (2), rel (3), rel (5) };
}

int main()
{
    const double sr = 48000.0;
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    // 1. bypass: the input delayed by the latency, exactly
    {
        Settings s; s.bypassed = true;
        std::vector<float> L (4800), R (4800);
        excla::dsp::Noise nz (3);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = 0.5f * nz.next(); R[i] = 0.5f * nz.next(); }
        const auto L0 = L, R0 = R;
        run (s, L, &R);
        double err = 0;
        for (size_t i = (size_t) Engine::latency(); i < L.size(); ++i)
            err = std::max (err, (double) std::max (std::abs (L[i] - L0[i - (size_t) Engine::latency()]), std::abs (R[i] - R0[i - (size_t) Engine::latency()])));
        std::printf ("bypass: max error vs input delayed %d samples: %.3g\n", Engine::latency(), err);
        check (err == 0.0, "bypass exact (latency compensated)");
    }
    // 2. clean path: impulse lands at the latency; flat response
    {
        std::vector<float> L (2000, 0.0f); L[100] = 1.0f;
        run (clean(), L, nullptr);
        int at = 0; float pk = 0; for (int i = 0; i < (int) L.size(); ++i) if (std::abs (L[(size_t) i]) > pk) { pk = std::abs (L[(size_t) i]); at = i; }
        std::printf ("clean path: impulse at +%d samples (latency %d)\n", at - 100, Engine::latency());
        check (at - 100 == Engine::latency(), "latency");
        double worst = 0;
        for (double f : { 50.0, 1000.0, 5000.0, 10000.0, 15000.0 }) worst = std::max (worst, std::abs (tone (clean(), f, -18).gainDb));
        std::printf ("clean path: worst deviation 50 Hz..15 kHz %.3f dB\n", worst);
        check (worst < 0.05, "clean path flat");
        auto s = clean(); s.mode = 0; s.mix = 0.0f;
        std::vector<float> M (4800); excla::dsp::Noise nz (9);
        for (auto& v : M) v = 0.5f * nz.next();
        auto M0 = M; run (s, M, nullptr);
        double err = 0; for (size_t i = 26; i < M.size(); ++i) err = std::max (err, (double) std::abs (M[i] - M0[i - 26]));
        check (err < 1e-6, "MIX 0 is the clean input");
    }
    // 3. harmonics against drive (1 kHz)
    for (int mode : { 0, 1 })
    {
        std::printf ("\n%s  level  drive:   0     25     50     75    100   (H2 / H3 dBc, gain dB)\n", mode == 0 ? "TG  " : "REDD");
        for (double lv : { -18.0, -6.0 })
        {
            std::printf ("      %4.0f dBFS  ", lv);
            for (float d : { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f })
            {
                auto s = clean(); s.mode = mode; s.drive = d;
                const auto t = tone (s, 1000, lv);
                std::printf (" %4.0f/%4.0f %+4.1f", t.h2, t.h3, t.gainDb);
            }
            std::printf ("\n");
        }
    }
    {
        auto s = clean(); s.mode = 0; s.drive = 50;
        const auto t = tone (s, 1000, -18);
        check (t.h3 < -30 && t.h3 > -70 && std::abs (t.gainDb) < 1.0, "TG 50: gentle harmonics, level held");
        s.drive = 100; const auto t2 = tone (s, 1000, -18);
        check (t2.h3 > -20 && std::abs (t2.gainDb) < 4.0, "TG 100: crunch, level within 4 dB");
        s.mode = 1; s.drive = 50; const auto r = tone (s, 1000, -18);
        check (r.h2 > t.h2 + 6, "REDD has more 2nd harmonic than TG");
    }
    // 4. aliasing: 5 kHz at -3 dBFS, REDD drive 100; the strongest component that is not a harmonic
    {
        auto s = clean(); s.mode = 1; s.drive = 100;
        const double f0 = 4987.0;
        std::vector<float> x ((size_t) sr);
        for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (0.7 * std::sin (2.0 * kPi * f0 * (double) i / sr));
        run (s, x, nullptr);
        const size_t from = x.size() / 2;
        const double m1 = magAt (x, f0, sr, from);
        double worst = 0, wf = 0;
        for (double f = 100; f < 20000; f += 37.0)
        {
            bool nearHarm = false;
            for (int k = 1; k * f0 < 24000 && ! nearHarm; ++k) nearHarm = std::abs (f - k * f0) < 60;
            if (nearHarm) continue;
            const double m = magAt (x, f, sr, from);
            if (m > worst) { worst = m; wf = f; }
        }
        std::printf ("\naliasing (REDD 100, 5 kHz at -3 dBFS): worst inharmonic %.1f dBc at %.0f Hz\n", 20 * std::log10 (worst / m1), wf);
        check (20 * std::log10 (worst / m1) < -60, "aliasing below -60 dBc");
    }
    // 5. compander: quiet detail in the band is lifted, loud content much less
    {
        auto s = clean(); s.compOn = true; s.blend = 100; s.ratio = 4.0f; s.xoverHigh = true; s.xover = 2;
        const double quiet = tone (s, 3000, -60).gainDb, loud = tone (s, 3000, -6).gainDb, below = tone (s, 60, -60).gainDb;
        std::printf ("\ncompander (HIGH 380, ratio 4, blend 100): 3 kHz at -60 dBFS %+.1f dB, at -6 dBFS %+.1f dB; 60 Hz at -60 %+.1f dB\n", quiet, loud, below);
        check (quiet > 7.0 && loud < 3.0, "compander lifts quiet detail");
        s.xoverHigh = false;
        std::printf ("compander LOW 380: 60 Hz at -60 dBFS %+.1f dB, 3 kHz %+.1f dB\n", tone (s, 60, -60).gainDb, tone (s, 3000, -60).gainDb);
        s.ratio = 1.0f; s.xoverHigh = true;
        std::printf ("compander ratio 1 (static lift): 3 kHz %+.1f dB at -60 and %+.1f dB at -6\n", tone (s, 3000, -60).gainDb, tone (s, 3000, -6).gainDb);
    }
    // 6. EQ
    {
        const std::vector<double> fr { 30, 100, 300, 1000, 3000, 10000 };
        std::printf ("\n%-26s", "EQ (dB)"); for (double f : fr) std::printf ("%7.0f", f); std::printf ("\n");
        auto row = [&] (const char* name, Settings s) { std::printf ("%-26s", name); for (double f : fr) std::printf ("%7.2f", tone (s, f, -30).gainDb); std::printf ("\n"); };
        auto s = clean(); s.preOn = true; s.preType = 1; s.preDb = 12; s.preHz = 1000; s.preQ = 2; row ("pre bell +12 1k Q2", s);
        s.preType = 0; s.preHz = 100; row ("pre low shelf +12 100", s);
        s.preOn = false; s.postOn = true; s.postType = 2; s.postDb = -12; s.postHz = 3000; s.postQ = 2; row ("post high shelf -12 3k", s);
        const double g = tone (s, 10000, -30).gainDb;
        check (g < -10.0, "post high shelf cuts");
    }
    // 7. MONO routing leaves the sides clean
    {
        auto s = clean(); s.mode = 1; s.drive = 100; s.routing = 0;
        std::vector<float> L (9600), R (9600);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = (float) (0.5 * std::sin (2 * kPi * 1000 * (double) i / sr)); R[i] = -L[i]; }   // pure side
        const auto L0 = L;
        run (s, L, &R);
        double err = 0; for (size_t i = 26; i < L.size(); ++i) err = std::max (err, (double) std::abs (L[i] - L0[i - 26]));
        std::printf ("\nMONO routing, side-only input: max change %.2e\n", err);
        check (err < 1e-5, "MONO saturates the mid only");
    }
    // 8. output limiter
    {
        auto s = clean(); s.outputDb = 24.0f;
        std::vector<float> L (48000), R (48000);
        excla::dsp::Noise nz (5); for (size_t i = 0; i < L.size(); ++i) { L[i] = 0.5f * nz.next(); R[i] = 0.5f * nz.next(); }
        run (s, L, &R);
        float pk = 0; for (size_t i = 0; i < L.size(); ++i) pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i])));
        std::printf ("limiter: peak %.4f (%.2f dBFS)\n", pk, 20 * std::log10 (pk));
        check (pk <= 0.9017f, "output never above -0.9 dBFS");
    }
    // 9. silence
    {
        Settings s; std::vector<float> L (9600, 0.0f), R (9600, 0.0f);
        run (s, L, &R);
        float pk = 0; for (size_t i = 0; i < L.size(); ++i) pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i])));
        check (pk < 1e-9f, "silence in, silence out");
    }
    // 10. defaults on a mix-like signal
    {
        Settings s;
        const auto t = tone (s, 1000, -18);
        std::printf ("\ndefaults (TG 50, compander on, blend 70, mix 80): 1 kHz at -18 dBFS %+.2f dB, H2 %.0f, H3 %.0f dBc\n", t.gainDb, t.h2, t.h3);
    }
    // 11. speed
    {
        Settings s; s.mode = 1; s.drive = 80;
        Engine e; e.setSettings (s); e.prepare (96000.0, 2);
        std::vector<float> L (512), R (512);
        excla::dsp::Noise nz (1);
        const int blocks = 96000 * 10 / 512;
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i) { L[(size_t) i] = 0.3f * nz.next(); R[(size_t) i] = 0.3f * nz.next(); }
            float* p[2] = { L.data(), R.data() };
            e.process (p, 512);
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("speed: 10 s of 96 kHz stereo in %.3f s (%.2f%% of one core)\n", secs, secs * 10.0);
    }
    std::printf ("\n%s (%d failed)\n", fails == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED", fails);
    return fails == 0 ? 0 : 1;
}
