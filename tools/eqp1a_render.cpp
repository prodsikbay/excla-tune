// Offline checks for the EXCLA EQP1A engine: band shapes, the low "trick", harmonics, noise floor, speed.
#include "../EQP1A/Source/dsp/PultecEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::eqp1a;

static double gainDb (Settings s, double freq, double amp = 0.01, double sr = 48000.0)
{
    Engine e; e.setSettings (s); e.prepare (sr, 1);
    const int n = (int) sr;
    std::vector<float> buf ((size_t) n);
    for (int i = 0; i < n; ++i) buf[(size_t) i] = (float) (amp * std::sin (2.0 * excla::dsp::kPi * freq * i / sr));
    float* p[2] = { buf.data(), nullptr };
    e.process (p, n);
    double re = 0, im = 0;
    for (int i = n / 2; i < n; ++i)
    {
        const double ph = 2.0 * excla::dsp::kPi * freq * i / sr;
        re += buf[(size_t) i] * std::cos (ph); im += buf[(size_t) i] * std::sin (ph);
    }
    return 20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im) / (n / 2) / amp);
}

static void row (const char* name, Settings s, const std::vector<double>& fr)
{
    std::printf ("%-26s", name);
    for (double f : fr) std::printf ("%7.2f", gainDb (s, f));
    std::printf ("\n");
}

int main()
{
    const std::vector<double> lo { 20, 30, 40, 60, 100, 150, 200, 300, 500, 1000, 5000, 12000, 16000, 20000 };
    std::printf ("%-26s", ""); for (double f : lo) std::printf ("%7.0f", f); std::printf ("\n");
    Settings s;
    row ("flat (IN)", s, lo);
    { auto o = s; o.eqIn = false; row ("IN off", o, lo); }
    for (int lf = 0; lf < 4; ++lf)
    {
        char nm[64];
        auto o = s; o.lowFreq = lf; o.lowBoost = 10; std::snprintf (nm, 64, "%gHz boost 10", kLowFreqs[lf]); row (nm, o, lo);
        o.lowBoost = 0; o.lowAtten = 10; std::snprintf (nm, 64, "%gHz atten 10", kLowFreqs[lf]); row (nm, o, lo);
        o.lowBoost = 10; std::snprintf (nm, 64, "%gHz boost+atten 10", kLowFreqs[lf]); row (nm, o, lo);
        o.lowBoost = 5; o.lowAtten = 5; std::snprintf (nm, 64, "%gHz boost+atten 5", kLowFreqs[lf]); row (nm, o, lo);
    }
    const std::vector<double> hi { 500, 1000, 2000, 3000, 4000, 5000, 6000, 8000, 10000, 12000, 16000, 20000 };
    std::printf ("\n%-26s", ""); for (double f : hi) std::printf ("%7.0f", f); std::printf ("\n");
    for (int hf : { 0, 3, 6 })
        for (float bw : { 0.0f, 5.0f, 10.0f })
        {
            char nm[64]; auto o = s; o.highFreq = hf; o.highBoost = 10; o.bandwidth = bw;
            std::snprintf (nm, 64, "%gk boost 10 bw %g", kHighFreqs[hf] / 1000, bw); row (nm, o, hi);
        }
    for (int a = 0; a < 3; ++a)
    {
        char nm[64]; auto o = s; o.attenSel = a; o.highAtten = 10;
        std::snprintf (nm, 64, "atten sel %gk, atten 10", kAttenSel[a] / 1000); row (nm, o, hi);
    }

    // harmonics of the tube stage at -6 dBFS, 100 Hz
    {
        Engine e; e.setSettings (s); e.prepare (48000, 1);
        const int n = 48000; std::vector<float> b ((size_t) n);
        for (int i = 0; i < n; ++i) b[(size_t) i] = (float) (0.5 * std::sin (2.0 * excla::dsp::kPi * 100.0 * i / 48000.0));
        float* p[2] = { b.data(), nullptr }; e.process (p, n);
        double h[4] {};
        for (int k = 1; k <= 3; ++k)
        {
            double re = 0, im = 0;
            for (int i = n / 2; i < n; ++i) { const double ph = 2.0 * excla::dsp::kPi * 100.0 * k * i / 48000.0; re += b[(size_t) i] * std::cos (ph); im += b[(size_t) i] * std::sin (ph); }
            h[k] = 2.0 * std::sqrt (re * re + im * im) / (n / 2);
        }
        std::printf ("\ntube stage at -6 dBFS: H2 %.1f dBc, H3 %.1f dBc\n", 20 * std::log10 (h[2] / h[1]), 20 * std::log10 (h[3] / h[1]));
    }
    // silence and the mains noise floor
    {
        Engine e; e.setSettings (s); e.prepare (48000, 2);
        std::vector<float> l (48000, 0.0f), r (48000, 0.0f); float* p[2] = { l.data(), r.data() };
        e.process (p, 48000);
        double mx = 0; for (float v : l) mx = std::max (mx, (double) std::abs (v));
        std::printf ("silence, mains off: peak %g\n", mx);
        for (int m : { 1, 2 })
        {
            auto o = s; o.mains = m; e.setSettings (o); e.prepare (48000, 2);
            std::fill (l.begin(), l.end(), 0.0f); e.process (p, 48000);
            double sum = 0; for (int i = 4800; i < 48000; ++i) sum += (double) l[(size_t) i] * l[(size_t) i];
            std::printf ("mains %d Hz: %.1f dBFS RMS\n", m == 1 ? 50 : 60, 10 * std::log10 (sum / 43200));
        }
    }
    // bypass
    {
        auto o = s; o.bypassed = true; o.lowBoost = 10; o.mains = 2; Engine e; e.setSettings (o); e.prepare (48000, 1);
        std::vector<float> b (4800); for (int i = 0; i < 4800; ++i) b[(size_t) i] = (float) std::sin (i * 0.05);
        auto ref = b; float* p[2] = { b.data(), nullptr }; e.process (p, 4800);
        double mx = 0; for (int i = 0; i < 4800; ++i) mx = std::max (mx, (double) std::abs (b[(size_t) i] - ref[(size_t) i]));
        std::printf ("bypassed: max difference %g\n", mx);
    }
    // stress and speed: everything at the extremes, switches flipping, 96 kHz stereo
    {
        Settings o; o.lowBoost = 10; o.lowAtten = 10; o.highBoost = 10; o.highAtten = 10; o.bandwidth = 0; o.gainDb = 18; o.mains = 1;
        Engine e; e.setSettings (o); e.prepare (96000, 2);
        std::vector<float> l (512), r (512); float* p[2] = { l.data(), r.data() };
        excla::dsp::Noise nz (3); bool finite = true;
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < 96000 * 10 / 512; ++b)
        {
            for (int i = 0; i < 512; ++i) { l[(size_t) i] = nz.next() * 2.0f; r[(size_t) i] = nz.next() * 2.0f; }
            if (b % 40 == 0) { o.lowFreq = (b / 40) % 4; o.highFreq = (b / 40) % 7; o.attenSel = (b / 40) % 3; o.eqIn = (b / 40) % 5 != 0; e.setSettings (o); }
            e.process (p, 512);
            for (float v : l) finite = finite && std::isfinite (v);
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("stress finite: %s, CPU %.2f%% of one core (96 kHz stereo)\n", finite ? "yes" : "NO", 100.0 * secs / 10.0);
    }
    return 0;
}
