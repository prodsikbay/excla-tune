// Offline checks for the EXCLA PLATES engine: decay time per plate and damper, pre-delay, stereo spread, collapse,
// bass cut, treble, drive, analog hum, mix, bypass, stability and speed.
#include "../Plates/Source/dsp/PlatesEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::plates;
static constexpr double sr = 48000.0;

static void run (const Settings& s, std::vector<float>& L, std::vector<float>& R)
{
    Engine e; e.setSettings (s); e.prepare (sr, 2);
    for (size_t i = 0; i < L.size(); i += 256)
    {
        const int m = (int) std::min<size_t> (256, L.size() - i);
        float* p[2] = { L.data() + i, R.data() + i };
        e.process (p, m);
    }
}

// T60 from the energy decay curve (-5 to -35 dB, extrapolated)
static double t60 (Settings s)
{
    s.mix = 100.0f;
    std::vector<float> L ((size_t) (sr * 14), 0.0f), R = L; L[0] = R[0] = 1.0f;
    run (s, L, R);
    std::vector<double> e (L.size());
    double acc = 0.0;
    for (size_t i = L.size(); i-- > 0;) { acc += (double) L[i] * L[i] + (double) R[i] * R[i]; e[i] = acc; }
    const double e0 = e[0];
    double t5 = -1, t35 = -1;
    for (size_t i = 0; i < e.size(); ++i)
    {
        const double db = 10.0 * std::log10 (e[i] / e0 + 1e-30);
        if (t5 < 0 && db <= -5.0) t5 = (double) i / sr;
        if (t35 < 0 && db <= -35.0) { t35 = (double) i / sr; break; }
    }
    return (t35 - t5) * 2.0;
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    // 1. decay times
    {
        Settings s;
        double tA[3], tC = 0;
        const float dampers[3] = { 0.0f, 4.0f, 10.0f };
        for (int k = 0; k < 3; ++k) { s.plate = 0; s.damper = dampers[k]; tA[k] = t60 (s); }
        s.plate = 2; s.damper = 4.0f; tC = t60 (s);
        std::printf ("plate A T60: damper 0 %.2f s (target %.2f), 4 %.2f s (%.2f), 10 %.2f s (%.2f); plate C at 4 %.2f s (%.2f)\n",
                     tA[0], decaySeconds (0, 0), tA[1], decaySeconds (0, 4), tA[2], decaySeconds (0, 10), tC, decaySeconds (2, 4));
        check (tA[0] < tA[1] && tA[1] < tA[2], "a higher damper setting decays longer");
        check (std::abs (tA[1] / decaySeconds (0, 4) - 1.0) < 0.3, "plate A at 4 is near its target decay");
        check (tC < 0.6 * tA[1], "plate C is much shorter than A at the same damper");
    }
    // 2. pre-delay, stereo, collapse, bypass, mix
    {
        Settings s; s.predelayMs = 100.0f;
        std::vector<float> L (48000, 0.0f), R = L; L[0] = R[0] = 1.0f;
        run (s, L, R);
        size_t first = 0; for (size_t i = 0; i < L.size(); ++i) if (std::abs (L[i]) > 1e-4f || std::abs (R[i]) > 1e-4f) { first = i; break; }
        std::printf ("pre-delay 100 ms: first output at %.1f ms\n", first * 1000.0 / sr);
        check (first >= 4800 && first < 4800 + 600, "pre-delay delays the onset");
        Settings st; std::vector<float> A ((size_t) sr * 2, 0.0f), B = A; A[0] = B[0] = 1.0f; run (st, A, B);
        double sab = 0, saa = 0, sbb = 0; for (size_t i = 2000; i < A.size(); ++i) { sab += A[i] * B[i]; saa += A[i] * A[i]; sbb += B[i] * B[i]; }
        const double corr = sab / std::sqrt (saa * sbb);
        Settings c = st; c.collapse = true; std::vector<float> C ((size_t) sr, 0.0f), D = C; C[0] = D[0] = 1.0f; run (c, C, D);
        double diff = 0; for (size_t i = 2000; i < C.size(); ++i) diff = std::max (diff, (double) std::abs (C[i] - D[i]));
        std::printf ("tail L/R correlation %.3f; collapse max L-R difference %.2e\n", corr, diff);
        check (std::abs (corr) < 0.4, "the tail is wide (left and right decorrelated)");
        check (diff < 1e-5, "COLLAPSE folds the return to mono");
        Settings b; b.bypassed = true; b.inDb = 6.0f;
        std::vector<float> x (9600), y; for (size_t i = 0; i < x.size(); ++i) x[i] = (float) std::sin (0.05 * i); y = x; auto yr = x;
        run (b, y, yr);
        double e = 0; for (size_t i = 0; i < x.size(); ++i) e = std::max (e, (double) std::abs (y[i] - x[i]));
        check (e == 0.0, "bypass is exact");
        Settings m; m.mix = 0.0f; m.inDb = -6.0f; y = x; yr = x; run (m, y, yr);
        e = 0; for (size_t i = 2000; i < x.size(); ++i) e = std::max (e, (double) std::abs (y[i] - 0.5012f * x[i]));
        check (e < 1e-3, "DRY/WET 0 is the input through the faders");
    }
    // 3. bass cut, treble, drive, analog
    {
        auto bandEnergy = [] (Settings s, double f)
        {
            std::vector<float> L ((size_t) sr * 3), R; for (size_t i = 0; i < L.size(); ++i) L[i] = (float) (0.1 * std::sin (2 * excla::dsp::kPi * f * i / sr)); R = L;
            run (s, L, R);
            double e = 0; for (size_t i = (size_t) sr; i < L.size(); ++i) e += (double) L[i] * L[i];
            return 10.0 * std::log10 (e / sr);
        };
        Settings s; const double lo0 = bandEnergy (s, 200.0);
        s.bassCut = 3; const double lo3 = bandEnergy (s, 200.0);
        Settings t; const double hi0 = bandEnergy (t, 9000.0); t.trebleDb = 10.0f; const double hi10 = bandEnergy (t, 9000.0);
        t.eqOn = false; const double hiOff = bandEnergy (t, 9000.0);
        std::printf ("200 Hz return: bass cut 0 %.1f dB, 3 %.1f dB; 9 kHz: treble 0 %.1f, +10 %.1f, EQ off %.1f dB\n", lo0, lo3, hi0, hi10, hiOff);
        check (lo3 < lo0 - 10.0, "BASS CUT 3 thins the plate");
        check (hi10 > hi0 + 7.0 && std::abs (hiOff - hi0) < 0.5, "TREBLE lifts the top, EQ off bypasses it");
        Settings z; z.analog = 0.0f; std::vector<float> L ((size_t) sr, 0.0f), R = L; run (z, L, R);
        float pk = 0; for (float v : L) pk = std::max (pk, std::abs (v));
        Settings h; h.analog = 100.0f; std::vector<float> H ((size_t) sr, 0.0f), I = H; run (h, H, I);
        double eh = 0; for (size_t i = 24000; i < H.size(); ++i) eh += (double) H[i] * H[i];
        std::printf ("silence: analog off peak %.2e; analog 100 %.1f dBFS RMS\n", pk, 10 * std::log10 (eh / 24000.0));
        check (pk < 1e-8f, "silence in, silence out with ANALOG off");
        check (eh > 0.0, "ANALOG adds hum and hiss");
    }
    // 4. stability: longest plate, hot input
    {
        Settings s; s.plate = 3; s.damper = 10.0f; s.inDb = 18.0f; s.drive = 100.0f;
        std::vector<float> L ((size_t) sr * 20), R; excla::dsp::Noise nz (7); for (auto& v : L) v = nz.next(); R = L;
        run (s, L, R);
        float pk = 0; bool fin = true; for (size_t i = 0; i < L.size(); ++i) { pk = std::max (pk, std::abs (L[i])); fin = fin && std::isfinite (L[i]); }
        std::printf ("20 s of loud noise into plate D at damper 10: peak %.2f\n", pk);
        check (fin && pk < 30.0f, "stays bounded");
    }
    // 5. speed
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
