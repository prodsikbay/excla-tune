// Offline checks for the EXCLA DOUBLER engine: delays, detune and octave accuracy, ALIGN latency, pan, voice EQ,
// feedback stability, bypass and speed.
#include "../Doubler/Source/dsp/DoublerEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::doubler;

static Settings soloVoice()   // direct off, voice 1 only, centred, no detune
{
    Settings s;
    s.directOn = false;
    s.voice[1].on = false;
    auto& v = s.voice[0];
    v.pan = 0; v.detune = 0; v.depth = 0; v.delayMs = 20; v.gainDb = 0;
    return s;
}

static void run (Settings s, std::vector<float>& L, std::vector<float>* R, double sr, bool stereoIn)
{
    Engine e; e.setSettings (s); e.prepare (sr, R ? 2 : 1, stereoIn);
    const int n = (int) L.size();
    for (int i = 0; i < n; i += 512)
    {
        const int m = std::min (512, n - i);
        float* p[2] = { L.data() + i, R ? R->data() + i : nullptr };
        e.process (p, m);
    }
}

// frequency of the strongest component between lo and hi (DFT search with parabolic refinement)
static double peakFreq (const std::vector<float>& x, double sr, double lo, double hi, int start)
{
    const int n = (int) x.size() - start;
    auto mag = [&] (double f)
    {
        double re = 0, im = 0;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * excla::dsp::kPi * i / (n - 1));
            const double ph = 2.0 * excla::dsp::kPi * f * i / sr;
            re += w * x[(size_t) (start + i)] * std::cos (ph); im += w * x[(size_t) (start + i)] * std::sin (ph);
        }
        return std::sqrt (re * re + im * im);
    };
    double best = lo, bm = 0;
    for (double f = lo; f <= hi; f += 0.5) { const double m = mag (f); if (m > bm) { bm = m; best = f; } }
    for (double step : { 0.1, 0.01 })
    {
        double b2 = best;
        for (double f = best - 10 * step; f <= best + 10 * step; f += step) { const double m = mag (f); if (m > bm) { bm = m; b2 = f; } }
        best = b2;
    }
    return best;
}

static double toneGainDb (Settings s, double freq, double sr = 48000.0)
{
    const int n = (int) sr;
    std::vector<float> b ((size_t) n);
    for (int i = 0; i < n; ++i) b[(size_t) i] = (float) (0.1 * std::sin (2.0 * excla::dsp::kPi * freq * i / sr));
    run (s, b, nullptr, sr, false);
    double re = 0, im = 0;
    for (int i = n / 2; i < n; ++i) { const double ph = 2.0 * excla::dsp::kPi * freq * i / sr; re += b[(size_t) i] * std::cos (ph); im += b[(size_t) i] * std::sin (ph); }
    return 20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im) / (n / 2) / 0.1);
}

int main()
{
    const double sr = 48000.0;
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    // 1. bypass is exact
    {
        Settings s; s.bypassed = true;
        std::vector<float> L (48000), R (48000);
        excla::dsp::Noise nz (7);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = 0.3f * nz.next(); R[i] = 0.3f * nz.next(); }
        auto L0 = L, R0 = R;
        run (s, L, &R, sr, true);
        double err = 0; for (size_t i = 0; i < L.size(); ++i) err = std::max (err, (double) std::max (std::abs (L[i] - L0[i]), std::abs (R[i] - R0[i])));
        std::printf ("bypass max error %.3g\n", err);
        check (err == 0.0, "bypass exact");
    }
    // 2. a voice with no detune is a clean delay
    for (bool range80 : { true, false })
    {
        auto s = soloVoice(); s.range80 = range80;
        for (float d : { 30.0f, 9.5f })
        {
            s.voice[0].delayMs = d;
            std::vector<float> L (24000, 0.0f); L[1000] = 1.0f;
            run (s, L, nullptr, sr, false);
            int at = 0; float pk = 0; for (int i = 0; i < (int) L.size(); ++i) if (std::abs (L[(size_t) i]) > pk) { pk = std::abs (L[(size_t) i]); at = i; }
            const float eff = Engine::effectiveDelayMs (d, false, range80);
            std::printf ("range %s, delay %.1f ms: impulse at +%.2f ms (expected %.2f), peak %.4f\n", range80 ? "80" : "20", d, (at - 1000) / 48.0, eff, pk);
            check (std::abs ((at - 1000) / 48.0 - eff) < 0.03 && pk > 0.98f, "voice delay");
        }
    }
    // 3. detune and octave accuracy (1 kHz in)
    for (auto [cents, oct] : std::initializer_list<std::pair<float, bool>> { { 6.0f, false }, { -6.0f, false }, { 100.0f, false }, { -100.0f, false }, { 0.0f, true }, { 12.0f, true } })
    {
        auto s = soloVoice(); s.voice[0].detune = cents; s.voice[0].octave = oct;
        for (bool range80 : { true, false })
        {
            s.range80 = range80;
            std::vector<float> L ((size_t) (sr * 3));
            for (size_t i = 0; i < L.size(); ++i) L[i] = (float) (0.2 * std::sin (2.0 * excla::dsp::kPi * 1000.0 * i / sr));
            run (s, L, nullptr, sr, false);
            const double expect = 1000.0 * std::exp2 (cents / 1200.0) * (oct ? 0.5 : 1.0);
            const double f = peakFreq (L, sr, expect - 40, expect + 40, (int) sr);
            std::printf ("detune %+5.0f c%s range %s: %.2f Hz (expected %.2f)\n", cents, oct ? " oct" : "    ", range80 ? "80" : "20", f, expect);
            check (std::abs (f - expect) < 0.6, "pitch");
        }
    }
    // 4. ALIGN: the direct is delayed by the reported latency and a 0 ms voice lines up with it
    {
        Settings s; s.align = true; s.voice[1].on = false; s.voice[0].delayMs = 0; s.voice[0].detune = 0; s.voice[0].pan = 0;
        Engine e; e.setSettings (s); e.prepare (sr, 1, false);
        std::printf ("ALIGN latency %d samples (%.2f ms)\n", e.latencySamples(), e.latencySamples() / 48.0);
        check (e.latencySamples() == 336, "latency 7 ms at 80 Hz");
        std::vector<float> L (8000, 0.0f); L[100] = 1.0f;
        float* p[2] = { L.data(), nullptr }; e.process (p, (int) L.size());
        std::printf ("  direct + voice impulse at %d: %.3f (expected 2.0 at 436)\n", 436, L[436]);
        check (std::abs (L[436] - 2.0f) < 0.02f, "aligned voice on the direct");
        s.range80 = false; e.setSettings (s);
        check (e.latencySamples() == 1152, "latency 24 ms at 20 Hz");
    }
    // 5. pan (mono source)
    {
        auto s = soloVoice(); s.voice[0].pan = 100;
        std::vector<float> L (9600, 0.0f), R; L[100] = 1.0f; R = L;
        run (s, L, &R, sr, false);
        float pl = 0, pr = 0; for (size_t i = 0; i < L.size(); ++i) { pl = std::max (pl, std::abs (L[i])); pr = std::max (pr, std::abs (R[i])); }
        std::printf ("pan R100: left %.4f right %.4f\n", pl, pr);
        check (pl < 1e-6f && std::abs (pr - 1.41421f) < 0.01f, "hard pan");
        s.voice[0].pan = 0; L.assign (9600, 0.0f); L[100] = 1.0f; R = L;
        run (s, L, &R, sr, false);
        pl = pr = 0; for (size_t i = 0; i < L.size(); ++i) { pl = std::max (pl, std::abs (L[i])); pr = std::max (pr, std::abs (R[i])); }
        check (std::abs (pl - 1.0f) < 0.01f && std::abs (pr - 1.0f) < 0.01f, "centre pan unity");
    }
    // 6. stereo source keeps its width at the centre
    {
        auto s = soloVoice();
        std::vector<float> L (9600, 0.0f), R (9600, 0.0f); L[100] = 1.0f; R[100] = -0.5f;
        run (s, L, &R, sr, true);
        float pl = 0, pr = 0; for (size_t i = 0; i < L.size(); ++i) { if (std::abs (L[i]) > std::abs (pl)) pl = L[i]; if (std::abs (R[i]) > std::abs (pr)) pr = R[i]; }
        std::printf ("stereo voice: L %.3f R %.3f (expected 1.0 / -0.5)\n", pl, pr);
        check (std::abs (pl - 1.0f) < 0.01f && std::abs (pr + 0.5f) < 0.01f, "stereo width kept");
    }
    // 7. voice EQ shapes the voices only
    {
        const std::vector<double> fr { 30, 60, 100, 200, 500, 1000, 2000, 5000, 10000, 16000 };
        std::printf ("\n%-34s", "voice EQ (dB)"); for (double f : fr) std::printf ("%7.0f", f); std::printf ("\n");
        auto row = [&] (const char* name, Settings s)
        {
            std::printf ("%-34s", name);
            for (double f : fr) std::printf ("%7.2f", toneGainDb (s, f));
            std::printf ("\n");
        };
        auto s = soloVoice(); row ("flat", s);
        s.lowDb = 12; s.lowHz = 101; row ("low +12 @101", s);
        s.lowDb = -12; row ("low -12 @101", s);
        s.lowDb = -24; row ("low -24 @101 (cut)", s);
        s.lowDb = 0; s.highDb = 6; s.highHz = 1300; row ("high +6 @1.3k", s);
        s.highDb = -24; s.highHz = 5000; row ("high -24 @5k (cut)", s);
        s.highOn = false; row ("high off", s);
        Settings d; d.voice[0].on = d.voice[1].on = false; d.highDb = -24; d.lowDb = -24;
        const double g = toneGainDb (d, 1000);
        std::printf ("direct only with both shelves at -24: %.3f dB\n", g);
        check (std::abs (g) < 0.01, "EQ leaves the direct alone");
    }
    // 8. feedback 100 % stays bounded
    {
        auto s = soloVoice(); s.voice[0].feedback = 100; s.voice[0].detune = 6; s.fbHpHz = 16;
        std::vector<float> L ((size_t) (sr * 10), 0.0f);
        excla::dsp::Noise nz (3);
        for (int i = 0; i < (int) sr / 2; ++i) L[(size_t) i] = 0.5f * nz.next();
        run (s, L, nullptr, sr, false);
        float pk = 0; for (float v : L) pk = std::max (pk, std::abs (v));
        bool finite = true; for (float v : L) finite = finite && std::isfinite (v);
        float tail = 0; for (size_t i = L.size() - 4800; i < L.size(); ++i) tail = std::max (tail, std::abs (L[i]));
        std::printf ("\nfeedback 100%%: peak %.3f, last 0.1 s peak %.3f\n", pk, tail);
        check (finite && pk < 4.0f, "feedback bounded");
        s.fbHpHz = 2000; L.assign ((size_t) (sr * 4), 0.0f);
        for (int i = 0; i < (int) sr / 2; ++i) L[(size_t) i] = 0.5f * nz.next();
        s.voice[0].feedback = 60;
        run (s, L, nullptr, sr, false);
        tail = 0; for (size_t i = L.size() - 4800; i < L.size(); ++i) tail = std::max (tail, std::abs (L[i]));
        std::printf ("feedback 60%% with FB HP 2 kHz: last 0.1 s peak %.2e\n", tail);
        check (tail < 1e-3f, "feedback decays");
    }
    // 9. silence stays silent; modulation runs without trouble
    {
        Settings s; s.voice[0].depth = 200; s.voice[0].rateHz = 200; s.voice[1].depth = -50; s.voice[1].rateHz = 0.1f;
        std::vector<float> L (96000, 0.0f), R (96000, 0.0f);
        run (s, L, &R, sr, true);
        float pk = 0; for (size_t i = 0; i < L.size(); ++i) pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i])));
        check (pk == 0.0f, "silence in, silence out");
        excla::dsp::Noise nz (11);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = 0.5f * nz.next(); R[i] = 0.5f * nz.next(); }
        run (s, L, &R, sr, true);
        bool finite = true; for (size_t i = 0; i < L.size(); ++i) finite = finite && std::isfinite (L[i]) && std::isfinite (R[i]);
        check (finite, "heavy modulation finite");
    }
    // 10. default settings: level of a doubled vocal-like signal
    {
        Settings s; s.voice[0].pan = 50; s.voice[0].delayMs = 9.4f; s.voice[0].detune = 6;
        s.voice[1].pan = -50; s.voice[1].delayMs = 23.7f; s.voice[1].detune = -6;
        std::vector<float> L ((size_t) sr * 2), R;
        excla::dsp::Noise nz (5);
        excla::dsp::OnePole lp; lp.set (2000, sr);
        for (auto& v : L) v = lp.lp (0.3f * nz.next());
        R = L;
        double in = 0; for (size_t i = 24000; i < L.size(); ++i) in += (double) L[i] * L[i];
        run (s, L, &R, sr, false);
        double ol = 0, orr = 0; for (size_t i = 24000; i < L.size(); ++i) { ol += (double) L[i] * L[i]; orr += (double) R[i] * R[i]; }
        std::printf ("\ndefault doubling: output %+.2f dB L, %+.2f dB R (RMS vs input)\n", 10 * std::log10 (ol / in), 10 * std::log10 (orr / in));
    }
    // 11. speed
    {
        Settings s; s.voice[0].depth = 20; s.voice[0].feedback = 30; s.voice[1].octave = true;
        Engine e; e.setSettings (s); e.prepare (96000.0, 2, true);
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
