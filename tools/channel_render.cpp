// Offline checks for the EXCLA CHANNEL engine: EQ and filter shapes, compressor and expander curves, preamp
// harmonics, routing, bypass, stress and speed.
#include "../Channel/Source/dsp/ChannelEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::channel;

static double toneDb (Settings s, double freq, double amp = 0.01, double sr = 48000.0, double* h2 = nullptr, double* h3 = nullptr)
{
    Engine e; e.setSettings (s); e.prepare (sr, 1);
    const int n = (int) sr;
    std::vector<float> b ((size_t) n);
    for (int i = 0; i < n; ++i) b[(size_t) i] = (float) (amp * std::sin (2.0 * excla::dsp::kPi * freq * i / sr));
    float* p[2] = { b.data(), nullptr };
    e.process (p, n);
    auto mag = [&] (double f)
    {
        double re = 0, im = 0;
        for (int i = n / 2; i < n; ++i) { const double ph = 2.0 * excla::dsp::kPi * f * i / sr; re += b[(size_t) i] * std::cos (ph); im += b[(size_t) i] * std::sin (ph); }
        return 2.0 * std::sqrt (re * re + im * im) / (n / 2);
    };
    const double m1 = mag (freq);
    if (h2) *h2 = 20 * std::log10 (mag (2 * freq) / m1 + 1e-12);
    if (h3) *h3 = 20 * std::log10 (mag (3 * freq) / m1 + 1e-12);
    return 20.0 * std::log10 (m1 / amp);
}

static void row (const char* name, Settings s, const std::vector<double>& fr)
{
    std::printf ("%-30s", name);
    for (double f : fr) std::printf ("%7.2f", toneDb (s, f));
    std::printf ("\n");
}

int main()
{
    const std::vector<double> fr { 20, 50, 100, 200, 500, 1000, 2000, 3000, 5000, 8000, 12000, 16000 };
    std::printf ("%-30s", ""); for (double f : fr) std::printf ("%7.0f", f); std::printf ("\n");
    Settings clean; clean.analog = false;
    row ("analog off, flat", clean, fr);
    { Settings s; row ("analog on (MIC 25), flat", s, fr); }
    { auto s = clean; s.hpfHz = 120; row ("HPF 120 Hz", s, fr); }
    { auto s = clean; s.lpfHz = 5000; row ("LPF 5 kHz", s, fr); }
    { auto s = clean; s.lfDb = 15; s.lfHz = 100; row ("LF +15 shelf 100 Hz (E)", s, fr); s.typeG = true; row ("LF +15 shelf 100 Hz (G)", s, fr); }
    { auto s = clean; s.lfDb = -15; s.lfHz = 100; s.lfBell = true; row ("LF -15 bell 100 Hz", s, fr); }
    { auto s = clean; s.lmfDb = 12; s.lmfHz = 1000; row ("LMF +12 1k wide (E)", s, fr); s.lmfNarrow = true; row ("LMF +12 1k narrow (E)", s, fr);
      s.typeG = true; row ("LMF +12 1k narrow (G)", s, fr); s.lmfDb = 4; row ("LMF +4 1k narrow (G)", s, fr); }
    { auto s = clean; s.hmfDb = -12; s.hmfHz = 3000; row ("HMF -12 3k wide", s, fr); }
    { auto s = clean; s.hfDb = 15; s.hfHz = 8000; row ("HF +15 shelf 8k", s, fr); s.hfBell = true; row ("HF +15 bell 8k", s, fr); }
    { auto s = clean; s.hfDb = 15; s.eqIn = false; row ("EQ out (HF +15 set)", s, fr); }
    { auto s = clean; s.outputDb = -60; row ("fader -inf", s, fr); }

    // compressor static curve (1 kHz, levels in dBFS)
    std::printf ("\ncompressor (thresh knob -10 = -20 dBFS):\n");
    for (float ratio : { 2.0f, 4.0f, 20.0f })
    {
        std::printf ("  ratio %4.0f:", ratio);
        for (double lv : { -40.0, -30.0, -20.0, -10.0, 0.0 })
        {
            auto s = clean; s.ratio = ratio; s.compThreshDb = -10; s.compReleaseS = 0.1f;
            std::printf ("  %5.0f -> %6.1f", lv, lv + toneDb (s, 1000, std::pow (10.0, lv / 20.0)));
        }
        std::printf ("\n");
    }
    // expander and gate
    std::printf ("expander / gate (range 30, thresh knob -20 = -30 dBFS):\n");
    for (bool gm : { false, true })
    {
        std::printf ("  %s:", gm ? "gate    " : "expander");
        for (double lv : { -60.0, -45.0, -35.0, -30.0, -20.0 })
        {
            auto s = clean; s.gateRangeDb = 30; s.gateThreshDb = -20; s.gateMode = gm;
            std::printf ("  %5.0f -> %6.1f", lv, lv + toneDb (s, 1000, std::pow (10.0, lv / 20.0)));
        }
        std::printf ("\n");
    }
    // compressor attack / release timing: step from -30 to -10 dBFS, ratio 20, thresh -20 dBFS
    {
        auto s = clean; s.ratio = 20; s.compThreshDb = -10; s.compReleaseS = 0.4f;
        Engine e; e.setSettings (s); e.prepare (48000, 1);
        const int n = 48000; std::vector<float> b ((size_t) n);
        for (int i = 0; i < n; ++i) b[(size_t) i] = (float) ((i < 24000 ? 0.0316 : 0.316) * std::sin (2.0 * excla::dsp::kPi * 1000.0 * i / 48000.0));
        float* p[2] = { b.data(), nullptr }; e.process (p, n);
        auto rms = [&] (int a, int len) { double q = 0; for (int i = a; i < a + len; ++i) q += (double) b[(size_t) i] * b[(size_t) i]; return 10 * std::log10 (q / len) + 3.01; };
        std::printf ("comp step -30 -> -10 dBFS (ratio 20): 0-1 ms %.1f, 4-5 ms %.1f, 20-21 ms %.1f, 400 ms %.1f dBFS\n",
                     rms (24000, 48), rms (24192, 48), rms (24960, 48), rms (43200, 480));
    }
    // preamp harmonics at MIC 25 and 50
    for (float m : { 25.0f, 50.0f })
    {
        Settings s; s.mic = m; double h2, h3;
        const double g = toneDb (s, 200, 0.125, 48000, &h2, &h3);
        std::printf ("preamp MIC %.0f at -18 dBFS: gain %.2f dB, H2 %.1f dBc, H3 %.1f dBc\n", m, g, h2, h3);
        toneDb (s, 200, 0.7, 48000, &h2, &h3);
        std::printf ("preamp MIC %.0f at -3 dBFS:  H2 %.1f dBc, H3 %.1f dBc\n", m, h2, h3);
    }
    // routing: dynamics before / after a big LF boost should differ in level
    {
        auto s = clean; s.lfDb = 12; s.lfHz = 100; s.ratio = 10; s.compThreshDb = -5;
        const double pre = toneDb (s, 60, 0.1); s.dynToOut = true; const double post = toneDb (s, 60, 0.1);
        s.dynToOut = false; s.eqToSidechain = true; const double sc = toneDb (s, 60, 0.1);
        std::printf ("routing (60 Hz, LF +12, comp): dyn before EQ %.1f dB, after EQ %.1f dB, EQ in side chain %.1f dB\n", pre, post, sc);
    }
    // bypass exactness and silence
    {
        Settings s; s.bypassed = true; s.lfDb = 10; s.ratio = 10; s.compThreshDb = -20;
        Engine e; e.setSettings (s); e.prepare (48000, 1);
        std::vector<float> b (4800); for (int i = 0; i < 4800; ++i) b[(size_t) i] = (float) (0.5 * std::sin (i * 0.05));
        auto ref = b; float* p[2] = { b.data(), nullptr }; e.process (p, 4800);
        double mx = 0; for (int i = 0; i < 4800; ++i) mx = std::max (mx, (double) std::abs (b[(size_t) i] - ref[(size_t) i]));
        std::printf ("bypassed: max difference %g\n", mx);
        Settings z; Engine e2; e2.setSettings (z); e2.prepare (48000, 2);
        std::vector<float> l (4800, 0.0f), r (4800, 0.0f); float* q[2] = { l.data(), r.data() }; e2.process (q, 4800);
        double m2 = 0; for (float v : l) m2 = std::max (m2, (double) std::abs (v));
        std::printf ("silence in: peak out %g\n", m2);
    }
    // stress and speed
    {
        Settings s; s.mic = 50; s.lineDb = 20; s.hpfHz = 200; s.lpfHz = 4000; s.hfDb = 15; s.hfBell = true; s.lmfDb = -15; s.hmfDb = 15;
        s.lfDb = 15; s.typeG = true; s.ratio = 20; s.compThreshDb = -20; s.gateRangeDb = 40; s.gateThreshDb = 5; s.gateMode = true; s.outputDb = 12;
        Engine e; e.setSettings (s); e.prepare (96000, 2);
        std::vector<float> l (512), r (512); float* p[2] = { l.data(), r.data() };
        excla::dsp::Noise nz (5); bool finite = true;
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < 96000 * 10 / 512; ++b)
        {
            for (int i = 0; i < 512; ++i) { l[(size_t) i] = nz.next(); r[(size_t) i] = nz.next(); }
            if (b % 30 == 0) { s.split = (b / 30) % 2; s.dynToOut = (b / 60) % 2; s.eqToSidechain = (b / 90) % 2; s.hfBell = ! s.hfBell; s.eqIn = (b / 30) % 5 != 0; e.setSettings (s); }
            e.process (p, 512);
            for (float v : l) finite = finite && std::isfinite (v);
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("stress finite: %s, CPU %.2f%% of one core (96 kHz stereo)\n", finite ? "yes" : "NO", 100.0 * secs / 10.0);
    }
    return 0;
}
