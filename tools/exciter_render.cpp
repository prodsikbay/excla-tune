// Offline checks for the EXCLA EXCITER engine: frequency response per mode, harmonics, noise floor and speed.
#include "../Exciter/Source/dsp/ExciterEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::exciter;

static double toneGainDb (Settings s, double freq, double amp, double sr = 48000.0)
{
    Engine e; e.setSettings (s); e.prepare (sr, 1);
    const int n = (int) sr;
    std::vector<float> buf ((size_t) n);
    for (int i = 0; i < n; ++i) buf[(size_t) i] = (float) (amp * std::sin (2.0 * excla::dsp::kPi * freq * i / sr));
    float* p[2] = { buf.data(), nullptr };
    e.process (p, n);
    // correlate over the second half (settled)
    double re = 0, im = 0;
    for (int i = n / 2; i < n; ++i)
    {
        const double ph = 2.0 * excla::dsp::kPi * freq * i / sr;
        re += buf[(size_t) i] * std::cos (ph); im += buf[(size_t) i] * std::sin (ph);
    }
    const double mag = 2.0 * std::sqrt (re * re + im * im) / (n / 2);
    return 20.0 * std::log10 (mag / amp);
}

static void harmonics (Settings s, double freq, double amp, double sr = 48000.0)
{
    Engine e; e.setSettings (s); e.prepare (sr, 1);
    const int n = (int) sr;
    std::vector<float> buf ((size_t) n);
    for (int i = 0; i < n; ++i) buf[(size_t) i] = (float) (amp * std::sin (2.0 * excla::dsp::kPi * freq * i / sr));
    float* p[2] = { buf.data(), nullptr };
    e.process (p, n);
    std::printf ("  %6.0f Hz @ %5.1f dBFS:", freq, 20 * std::log10 (amp));
    double h1 = 0;
    for (int k = 1; k <= 4; ++k)
    {
        const double f = freq * k;
        if (f > sr * 0.5) break;
        double re = 0, im = 0;
        for (int i = n / 2; i < n; ++i)
        {
            const double ph = 2.0 * excla::dsp::kPi * f * i / sr;
            re += buf[(size_t) i] * std::cos (ph); im += buf[(size_t) i] * std::sin (ph);
        }
        const double mag = 2.0 * std::sqrt (re * re + im * im) / (n / 2);
        if (k == 1) { h1 = mag; std::printf (" H1 %+6.2f dB", 20 * std::log10 (mag / amp)); }
        else std::printf ("  H%d %6.1f dBc", k, 20 * std::log10 (mag / h1 + 1e-12));
    }
    std::printf ("\n");
}

int main()
{
    const double freqs[] = { 50, 200, 1000, 2000, 3000, 4000, 6000, 8000, 12000, 16000 };
    struct Case { const char* name; Mode mode; float m; };
    const Case cases[] = { { "BP", Mode::BP, 6 }, { "MIX1 m=3", Mode::Mix1, 3 }, { "MIX1 m=6", Mode::Mix1, 6 }, { "MIX1 m=10", Mode::Mix1, 10 },
                           { "MIX2 m=3", Mode::Mix2, 3 }, { "MIX2 m=5.85", Mode::Mix2, 5.85f }, { "MIX2 m=7.2", Mode::Mix2, 7.2f },
                           { "MIX2 m=10", Mode::Mix2, 10 }, { "AX", Mode::AX, 6 } };
    std::printf ("response (dB) at -30 dBFS:\n%-12s", "");
    for (double f : freqs) std::printf ("%7.0f", f);
    std::printf ("\n");
    for (const auto& c : cases)
    {
        Settings s; s.mode = c.mode; s.axMix = c.m;
        std::printf ("%-12s", c.name);
        for (double f : freqs) std::printf ("%7.2f", toneGainDb (s, f, 0.0316));
        std::printf ("\n");
    }
    std::printf ("\nharmonics:\n");
    for (auto mode : { Mode::BP, Mode::Mix1, Mode::Mix2 })
    {
        Settings s; s.mode = mode; s.axMix = 6;
        std::printf (" mode %d\n", (int) mode);
        harmonics (s, 1000, 0.125); harmonics (s, 4000, 0.125); harmonics (s, 6000, 0.25); harmonics (s, 100, 0.5);
    }

    // silence in -> silence out (analog off), noise floor with analog on
    {
        Settings s; Engine e; e.setSettings (s); e.prepare (48000, 2);
        std::vector<float> l (48000, 0.0f), r (48000, 0.0f);
        float* p[2] = { l.data(), r.data() };
        e.process (p, 48000);
        double mx = 0; for (float v : l) mx = std::max (mx, (double) std::abs (v));
        std::printf ("\nsilence, analog off: peak %g\n", mx);
        for (int an : { 1, 2 })
            for (float nz : { 0.0f, 0.75f, 1.0f })
            {
                s.analog = an; s.noise = nz; e.setSettings (s); e.prepare (48000, 2);
                std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f);
                e.process (p, 48000);
                double sum = 0; for (int i = 4800; i < 48000; ++i) sum += (double) l[(size_t) i] * l[(size_t) i];
                std::printf ("analog %d Hz noise %.2f: %.1f dBFS RMS\n", an == 1 ? 50 : 60, nz, 10 * std::log10 (sum / 43200 + 1e-30));
            }
    }

    // bypass crossfade: output equals input once settled
    {
        Settings s; s.bypassed = true; s.analog = 2; Engine e; e.setSettings (s); e.prepare (48000, 1);
        std::vector<float> b (4800); for (int i = 0; i < 4800; ++i) b[(size_t) i] = (float) std::sin (i * 0.05);
        auto ref = b; float* p[2] = { b.data(), nullptr };
        e.process (p, 4800);
        double mx = 0; for (int i = 0; i < 4800; ++i) mx = std::max (mx, (double) std::abs (b[(size_t) i] - ref[(size_t) i]));
        std::printf ("bypassed: max difference %g\n", mx);
    }

    // stress: extreme settings and a loud input stay finite; speed
    {
        Settings s; s.mode = Mode::Mix2; s.axMix = 10; s.inputDb = 18; s.outputDb = 18; s.analog = 1; s.noise = 1;
        Engine e; e.setSettings (s); e.prepare (96000, 2);
        std::vector<float> l (512), r (512);
        float* p[2] = { l.data(), r.data() };
        excla::dsp::Noise nz (7);
        bool finite = true;
        const auto t0 = std::chrono::steady_clock::now();
        const int blocks = 96000 * 10 / 512;
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i) { l[(size_t) i] = nz.next() * 2.0f; r[(size_t) i] = nz.next() * 2.0f; }
            if (b % 50 == 0) { s.mode = (Mode) ((b / 50) % 4); e.setSettings (s); }
            e.process (p, 512);
            for (float v : l) finite = finite && std::isfinite (v);
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("stress finite: %s, CPU %.2f%% of one core (96 kHz stereo)\n", finite ? "yes" : "NO", 100.0 * secs / 10.0);
    }
    return 0;
}
