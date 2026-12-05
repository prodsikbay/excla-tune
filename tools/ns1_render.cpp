// Offline checks for the EXCLA NS1 engine: untouched at 0, bypass, how far steady noise is pulled down at each fader
// setting (and that the meter agrees), a voice in noise (the voice keeps its level, the gaps go quiet), adapting to a
// louder noise, a steady tone in the first seconds, linking, silence, stability, latency and speed.
#include "../NS1/Source/dsp/NS1Engine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace excla::ns1;
static constexpr double sr = 48000.0, kPi = excla::dsp::kPi;

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R, int block = 256)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block)
    {
        const int m = (int) std::min<size_t> ((size_t) block, L.size() - i);
        float* p[2] = { L.data() + i, R.data() + i };
        e.process (p, m);
    }
}
static double rmsDb (const std::vector<float>& y, size_t a, size_t b)
{
    double s = 0.0; for (size_t i = a; i < b && i < y.size(); ++i) s += (double) y[i] * y[i];
    return 10.0 * std::log10 (s / (double) std::max<size_t> (1, std::min (b, y.size()) - a) + 1e-30);
}
static std::vector<float> noise (size_t n, double rmsDbFs, int seed)
{
    std::vector<float> x (n); excla::dsp::Noise nz (seed);
    const double g = std::pow (10.0, rmsDbFs / 20.0) * std::sqrt (3.0);   // uniform noise: rms = peak / sqrt 3
    for (auto& v : x) v = (float) (g * nz.next());
    return x;
}
// a voice-like signal: a gliding harmonic series with vowel-ish formants, in syllables (on 400 ms, off 300 ms)
static std::vector<float> voice (size_t n, double rmsDbFs, std::vector<char>& on)
{
    std::vector<float> x (n); on.assign (n, 0);
    double ph = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / sr;
        const double f0 = 150.0 + 20.0 * std::sin (2 * kPi * 0.7 * t) + 3.0 * std::sin (2 * kPi * 5.5 * t);
        ph += f0 / sr;
        double s = 0.0;
        for (int h = 1; h * f0 < 6000.0; ++h)
        {
            const double f = h * f0;
            const double form = 1.0 / (1.0 + std::pow ((f - 600.0) / 300.0, 2)) + 0.6 / (1.0 + std::pow ((f - 1800.0) / 400.0, 2)) + 0.3 / (1.0 + std::pow ((f - 2800.0) / 500.0, 2));
            s += form / std::sqrt ((double) h) * std::sin (2 * kPi * h * ph);
        }
        const double cyc = std::fmod (t, 0.7);
        double env = cyc < 0.4 ? std::min (1.0, std::min (cyc, 0.4 - cyc) / 0.02) : 0.0;
        env *= 0.75 + 0.25 * std::sin (2 * kPi * 4.0 * t);
        x[i] = (float) (s * env);
        on[i] = cyc > 0.05 && cyc < 0.35;
    }
    double e = 0.0; size_t cnt = 0;
    for (size_t i = 0; i < n; ++i) if (on[i]) { e += (double) x[i] * x[i]; ++cnt; }
    const double g = std::pow (10.0, rmsDbFs / 20.0) / std::sqrt (e / (double) cnt);
    for (auto& v : x) v = (float) (v * g);
    return x;
}
static double maxErrDelayed (const std::vector<float>& y, const std::vector<float>& x, int d)
{
    double err = 0.0;
    for (size_t i = (size_t) d; i < y.size(); ++i) err = std::max (err, (double) std::abs (y[i] - x[i - (size_t) d]));
    return err;
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    // 1. at 0 the sound passes untouched (one frame late); bypass is the delayed dry
    {
        Engine e; Settings s; e.setSettings (s); e.prepare (sr, 2);
        auto x = noise (96000, -20.0, 3), xr = noise (96000, -20.0, 4); auto L = x, R = xr; run (e, L, R, 333);
        const double err = std::max (maxErrDelayed (L, x, e.latency()), maxErrDelayed (R, xr, e.latency()));
        std::printf ("latency %d samples (%.1f ms); fader 0: largest difference from the delayed input %.2e\n", e.latency(), 1000.0 * e.latency() / sr, err);
        check (err < 1.0e-5, "fader 0 leaves the sound untouched");
        Engine b; Settings bs; bs.amount = 80.0f; bs.bypassed = true; b.setSettings (bs); b.prepare (sr, 2);
        L = x; R = xr; run (b, L, R);
        check (maxErrDelayed (L, x, b.latency()) < 1.0e-7, "bypass is the delayed dry");
    }
    // 2. steady noise: how far each fader setting pulls it down, and what the meter says
    {
        double prev = 0.0; bool mono = true, meterOk = true;
        for (float amt : { 10.0f, 25.0f, 50.0f, 75.0f, 100.0f })
        {
            Engine e; Settings s; s.amount = amt; e.setSettings (s); e.prepare (sr, 2);
            auto x = noise ((size_t) (sr * 6), -40.0, 7), xr = noise (x.size(), -40.0, 8); auto L = x, R = xr; run (e, L, R);
            const double red = rmsDb (L, (size_t) (sr * 4), L.size()) - rmsDb (x, (size_t) (sr * 4), x.size());
            const float meter = e.attenuation.load();
            std::printf ("white noise at -40 dBFS, fader %3.0f: %6.1f dB (meter %6.1f)\n", amt, red, meter);
            mono = mono && red < prev - 1.0; prev = red;
            meterOk = meterOk && std::abs (meter - red) < 3.0;
            if (amt == 50.0f) check (red < -15.0, "fader 50 pulls steady noise down by more than 15 dB");
            if (amt == 100.0f) check (red < -32.0, "fader 100 pulls it down by more than 32 dB");
        }
        check (mono, "more fader, more suppression");
        check (meterOk, "the meter shows the energy removed (within 3 dB)");
        // coloured noise (hum and rumble heavy) too
        Engine e; Settings s; s.amount = 60.0f; e.setSettings (s); e.prepare (sr, 2);
        auto w = noise ((size_t) (sr * 6), -30.0, 9); std::vector<float> x (w.size()); float lp = 0.0f;
        for (size_t i = 0; i < w.size(); ++i) { lp += 0.02f * (w[i] - lp); x[i] = 4.0f * lp + 0.01f * (float) std::sin (2 * kPi * 60.0 * (double) i / sr); }
        auto L = x, R = x; run (e, L, R);
        const double red = rmsDb (L, (size_t) (sr * 4), L.size()) - rmsDb (x, (size_t) (sr * 4), x.size());
        std::printf ("rumble and 60 Hz hum, fader 60: %.1f dB\n", red);
        check (red < -15.0, "coloured noise and hum are pulled down too");
    }
    // 3. a voice in noise: the voice keeps its level, the gaps go quiet
    {
        std::vector<char> on;
        const size_t n = (size_t) (sr * 10);
        auto v = voice (n, -20.0, on);
        auto nz = noise (n, -52.0, 11);
        std::vector<float> x (n); for (size_t i = 0; i < n; ++i) x[i] = v[i] + nz[i];
        for (float amt : { 40.0f, 70.0f })
        {
            Engine e; Settings s; s.amount = amt; e.setSettings (s); e.prepare (sr, 2);
            auto L = x, R = x; run (e, L, R);
            const int d = e.latency();
            double vIn = 0, vOut = 0, gIn = 0, gOut = 0, err = 0, nIn = 0; size_t vc = 0, gc = 0;
            for (size_t i = (size_t) (sr * 3); i + (size_t) d < n; ++i)
            {
                const double y = L[i + (size_t) d];
                if (on[i]) { vIn += (double) v[i] * v[i]; vOut += y * y; ++vc; }
                const double cyc = std::fmod ((double) i / sr, 0.7);
                if (cyc > 0.45 && cyc < 0.68) { gIn += (double) x[i] * x[i]; gOut += y * y; ++gc; }
                err += (y - v[i]) * (y - v[i]); nIn += (double) nz[i] * nz[i];
            }
            const double voiceDb = 10.0 * std::log10 (vOut / vIn), gapDb = 10.0 * std::log10 (gOut / gIn), snrGain = 10.0 * std::log10 (nIn / err);
            std::printf ("voice at -20 dBFS in noise at -52, fader %.0f: voice %+.2f dB, gaps %.1f dB, error vs the clean voice %.1f dB below the noise\n",
                         amt, voiceDb, gapDb, snrGain);
            if (amt == 40.0f) check (std::abs (voiceDb) < 1.0 && gapDb < -14.0 && snrGain > 4.0, "fader 40: the voice holds (within 1 dB), the gaps drop more than 14 dB, the error is 4 dB under the noise");
            else check (std::abs (voiceDb) < 1.5 && gapDb < -22.0 && snrGain > 2.0, "fader 70: the voice holds (within 1.5 dB), the gaps drop more than 22 dB, the error is 2 dB under the noise");
        }
        // the first moments: a voice that starts at once is not taken for noise; noise alone is learned in half a second
        Engine e; Settings s; s.amount = 50.0f; e.setSettings (s); e.prepare (sr, 2);
        auto L = x, R = x; run (e, L, R);
        const int d = e.latency();
        double vIn = 0, vOut = 0, gIn = 0, gOut = 0;
        for (size_t i = 0; i < (size_t) (sr * 0.7); ++i)
        {
            const double y = L[i + (size_t) d];
            if (on[i]) { vIn += (double) v[i] * v[i]; vOut += y * y; }
            if (i > (size_t) (sr * 0.5) && i < (size_t) (sr * 0.68)) { gIn += (double) x[i] * x[i]; gOut += y * y; }
        }
        std::printf ("from a cold start (fader 50): the first syllable %+.2f dB, the first pause %.1f dB\n", 10.0 * std::log10 (vOut / vIn), 10.0 * std::log10 (gOut / gIn));
        check (std::abs (10.0 * std::log10 (vOut / vIn)) < 1.0 && 10.0 * std::log10 (gOut / gIn) < -12.0, "a voice from the first moment keeps its level; the first pause is cleaned");
        Engine f; f.setSettings (s); f.prepare (sr, 2);
        auto w = noise ((size_t) sr * 2, -45.0, 31); auto wl = w, wr = w; run (f, wl, wr);
        const double early = rmsDb (wl, (size_t) (sr * 0.5), (size_t) sr) - rmsDb (w, (size_t) (sr * 0.5), (size_t) sr);
        std::printf ("noise alone from a cold start (fader 50): %.1f dB from 0.5 s\n", early);
        check (early < -18.0, "noise alone is learned within half a second");
    }
    // 4. the noise gets louder: NS1 learns the new floor
    {
        Engine e; Settings s; s.amount = 60.0f; e.setSettings (s); e.prepare (sr, 2);
        auto x = noise ((size_t) (sr * 12), -55.0, 13);
        for (size_t i = (size_t) (sr * 4); i < x.size(); ++i) x[i] *= 5.6f;   // +15 dB
        auto L = x, R = x; run (e, L, R);
        const double early = rmsDb (L, (size_t) (sr * 4.1), (size_t) (sr * 4.6)) - rmsDb (x, (size_t) (sr * 4.1), (size_t) (sr * 4.6));
        const double late = rmsDb (L, (size_t) (sr * 10), x.size()) - rmsDb (x, (size_t) (sr * 10), x.size());
        std::printf ("noise up 15 dB at 4 s (fader 60): just after %.1f dB, 6 s later %.1f dB\n", early, late);
        check (late < -15.0, "a louder noise floor is learned within seconds");
    }
    // 5. a steady tone well above the noise is kept for the first seconds (a held note)
    {
        Engine e; Settings s; s.amount = 50.0f; e.setSettings (s); e.prepare (sr, 2);
        auto nz = noise ((size_t) (sr * 3), -60.0, 17);
        std::vector<float> x (nz.size()), t (nz.size());
        for (size_t i = 0; i < x.size(); ++i) { t[i] = 0.1f * (float) std::sin (2 * kPi * 440.0 * (double) i / sr) * (i < (size_t) (sr * 0.5) ? 0.0f : 1.0f); x[i] = nz[i] + t[i]; }
        auto L = x, R = x; run (e, L, R);
        const int d = e.latency();
        double a = 0, b = 0; for (size_t i = (size_t) (sr * 1.0); i + (size_t) d < x.size(); ++i) { a += (double) L[i + (size_t) d] * L[i + (size_t) d]; b += (double) t[i] * t[i]; }
        std::printf ("a held 440 Hz note, 2.5 s long: %+.2f dB\n", 10.0 * std::log10 (a / b));
        check (std::abs (10.0 * std::log10 (a / b)) < 1.0, "a held note keeps its level");
    }
    // 6. linking, mono, silence, stability
    {
        Engine e; Settings s; s.amount = 70.0f; e.setSettings (s); e.prepare (sr, 2);
        auto x = noise ((size_t) sr * 2, -30.0, 19); auto L = x, R = x; run (e, L, R);
        double diff = 0; for (size_t i = 0; i < L.size(); ++i) diff = std::max (diff, (double) std::abs (L[i] - R[i]));
        check (diff == 0.0, "identical channels stay identical (linked gains)");
        Engine m; m.setSettings (s); m.prepare (sr, 1);
        auto M = x, D = x; run (m, M, D);
        double dm = 0; for (size_t i = 0; i < M.size(); ++i) dm = std::max (dm, (double) std::abs (M[i] - L[i]));
        check (dm < 1.0e-6, "mono matches one side of stereo");

        Engine z; z.setSettings (s); z.prepare (sr, 2);
        std::vector<float> zl (48000, 0.0f), zr = zl; run (z, zl, zr);
        float pk = 0; for (float v : zl) pk = std::max (pk, std::abs (v));
        check (pk == 0.0f, "silence in, silence out");
        // noise, digital silence, noise again: no jump, still suppressing
        auto y = noise ((size_t) (sr * 6), -45.0, 21);
        for (size_t i = (size_t) (sr * 2); i < (size_t) (sr * 3); ++i) y[i] = 0.0f;
        auto yl = y, yr = y; run (z, yl, yr);
        const double red = rmsDb (yl, (size_t) (sr * 3.2), (size_t) (sr * 3.7)) - rmsDb (y, (size_t) (sr * 3.2), (size_t) (sr * 3.7));
        std::printf ("noise after a second of digital silence: %.1f dB at once\n", red);
        check (red < -15.0, "a gap of digital silence does not make it forget the noise");

        Settings hs; hs.amount = 100.0f; Engine h; h.setSettings (hs); h.prepare (sr, 2);
        std::vector<float> hl ((size_t) sr * 4), hr (hl.size()); excla::dsp::Noise nz (23);
        for (size_t i = 0; i < hl.size(); ++i)
        {
            const float sq = (i / 120) % 2 ? 0.98f : -0.98f;
            hl[i] = (i % 9000 == 0) ? 1.0f : (i < hl.size() / 2 ? sq : 0.5f * nz.next()); hr[i] = -hl[i];
        }
        run (h, hl, hr, 77);
        float hp = 0; bool fin = true; for (size_t i = 0; i < hl.size(); ++i) { hp = std::max (hp, std::abs (hl[i])); fin = fin && std::isfinite (hl[i]) && std::isfinite (hr[i]); }
        std::printf ("full-scale square, clicks and noise at fader 100: peak %.2f\n", hp);
        check (fin && hp < 1.6f, "loud, odd material stays finite and bounded");
    }
    // 7. other sample rates keep the same behaviour
    {
        for (double rate : { 44100.0, 96000.0 })
        {
            Engine e; Settings s; s.amount = 50.0f; e.setSettings (s); e.prepare (rate, 2);
            std::vector<float> x ((size_t) (rate * 6)); excla::dsp::Noise nz (29);
            for (auto& v : x) v = 0.017f * nz.next();
            auto L = x, R = x;
            for (size_t i = 0; i < L.size(); i += 512) { const int m = (int) std::min<size_t> (512, L.size() - i); float* p[2] = { L.data() + i, R.data() + i }; e.process (p, m); }
            const double red = rmsDb (L, (size_t) (rate * 4), L.size()) - rmsDb (x, (size_t) (rate * 4), x.size());
            std::printf ("%.1f kHz, fader 50: %.1f dB (latency %.1f ms)\n", rate / 1000.0, red, 1000.0 * e.latency() / rate);
            check (red < -15.0, "the same suppression at other sample rates");
        }
    }
    // 8. speed
    {
        Settings s; s.amount = 60.0f;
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
