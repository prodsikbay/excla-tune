// Offline checks for the EXCLA ESSER engine on a synthetic voice: vowels (plain and EQ'd bright and airy) must be left
// alone, loud "s" and "sh" sounds must be cut, quiet ones must not, and the split cut must stay on the sibilance band
// (lows, mids and most of the air untouched).
#include "../Esser/Source/dsp/EsserEngine.h"
#include <cstdio>
#include <random>
#include <vector>

using namespace excla::esser;
static constexpr double sr = 48000.0;

static double rms (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0.0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i]; return std::sqrt (s / (double) (b - a));
}
static void scale (std::vector<float>& x, size_t a, size_t b, double targetDb)
{
    const double g = std::pow (10.0, targetDb / 20.0) / std::max (rms (x, a, b), 1.0e-12);
    for (size_t i = a; i < b; ++i) x[i] = (float) (x[i] * g);
}
// a vowel: harmonics of 140 Hz shaped by three formants, a little breath noise on top; bright = EQ'd +10 dB above 4 kHz
static std::vector<float> vowel (size_t n, bool bright, uint32_t seed)
{
    std::vector<float> x (n, 0.0f);
    auto formant = [] (double f, double fc, double bw) { const double u = (f - fc) / bw; return 1.0 / (1.0 + u * u); };
    for (int k = 1; k <= 120; ++k)
    {
        const double f = 140.0 * k;
        if (f > 20000.0) break;
        double a = (formant (f, 700, 130) + 0.6 * formant (f, 1200, 150) + 0.3 * formant (f, 2600, 250) + 0.02) / std::sqrt ((double) k);
        if (bright && f > 4000.0) a *= 3.16;
        for (size_t i = 0; i < n; ++i) x[i] += (float) (a * std::sin (2.0 * kPi * f * (double) i / sr + 0.7 * k));
    }
    std::mt19937 rng (seed); std::normal_distribution<float> nd (0.0f, 1.0f);
    Biquad hp; hp.setHighpass (2.0 * kPi * 5000.0 / sr, 0.707);
    const double breath = bright ? 0.03 : 0.01;
    for (size_t i = 0; i < n; ++i) x[i] += (float) (breath * hp.process (nd (rng)));
    return x;
}
// a sibilant: noise band-passed between lo and hi (4th order each side)
static std::vector<float> hiss (size_t n, double lo, double hi, uint32_t seed)
{
    std::mt19937 rng (seed); std::normal_distribution<float> nd (0.0f, 1.0f);
    Biquad a, b, c, d; a.setHighpass (2.0 * kPi * lo / sr, 0.54); b.setHighpass (2.0 * kPi * lo / sr, 1.31);
    c.setLowpass (2.0 * kPi * hi / sr, 0.54); d.setLowpass (2.0 * kPi * hi / sr, 1.31);
    std::vector<float> x (n);
    for (size_t i = 0; i < n; ++i) x[i] = (float) d.process (c.process (b.process (a.process (nd (rng)))));
    return x;
}

int main()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    // a phrase: vowel / "s" / bright vowel / "sh" / vowel / quiet "s" / bright vowel / "s"
    struct Seg { const char* name; int kind; double ms, db; };   // kind: 0 vowel, 1 bright vowel, 2 s, 3 sh
    const Seg segs[] = { { "vowel", 0, 500, -16 }, { "loud s", 2, 160, -20 }, { "bright vowel", 1, 500, -14 }, { "loud sh", 3, 160, -20 },
                         { "loud vowel", 0, 500, -8 }, { "quiet s", 2, 160, -52 }, { "bright vowel", 1, 500, -12 }, { "loud s", 2, 160, -18 },
                         { "vowel", 0, 400, -16 } };
    std::vector<float> in;
    std::vector<std::pair<size_t, size_t>> spans;
    uint32_t seed = 1;
    for (const auto& s : segs)
    {
        const size_t n = (size_t) (s.ms * 0.001 * sr);
        auto part = s.kind <= 1 ? vowel (n, s.kind == 1, seed++) : (s.kind == 2 ? hiss (n, 4500, 10000, seed++) : hiss (n, 2500, 5500, seed++));
        scale (part, 0, n, s.db);
        // 5 ms fades so the joins don't click
        for (size_t i = 0; i < 240 && i < n; ++i) { const float w = (float) i / 240.0f; part[i] *= w; part[n - 1 - i] *= w; }
        spans.push_back ({ in.size(), in.size() + n });
        in.insert (in.end(), part.begin(), part.end());
    }

    for (int filter = 0; filter < 2; ++filter)
    {
        Settings st; st.thresholdDb = -30.0f; st.attenDb = 12.0f; st.bandpass = filter == 1;
        st.freqHz = filter == 1 ? 6000.0f : 5506.0f;
        if (filter == 1) st.freqHz = 6000.0f;
        Engine e; e.setSettings (st); e.prepare (sr, 1); e.setSettings (st);
        std::vector<float> out = in, gr (in.size());
        for (size_t i = 0; i < out.size(); ++i) { float* p[1] = { out.data() + i }; e.process (p, 1); gr[i] = (float) e.currentGainReduction(); }
        std::printf ("%s sidechain at %.0f Hz, THRESHOLD -30, ATTEN 12:\n", filter ? "band-pass" : "high-pass", st.freqHz);
        bool vowelsClean = true, essCut = true, quietClean = true;
        for (size_t k = 0; k < spans.size(); ++k)
        {
            const auto [a, b] = spans[k];
            // skip the release from the previous segment (the cut lets go within about 120 ms of an "s" ending)
            const size_t a2 = a + (size_t) ((k > 0 && segs[k - 1].kind >= 2 ? 0.12 : 0.03) * sr);
            double mx = 0.0, mean = 0.0;
            for (size_t i = a2; i < b; ++i) { mx = std::max (mx, (double) gr[i]); mean += gr[i]; }
            mean /= (double) (b - a2);
            std::printf ("  %-13s (%+3.0f dBFS): most %5.2f dB, average %5.2f dB\n", segs[k].name, segs[k].db, mx, mean);
            if (segs[k].kind <= 1) vowelsClean = vowelsClean && mx < 0.5;
            else if (segs[k].db > -30) essCut = essCut && mean > 6.0;
            else quietClean = quietClean && mx < 0.5;
        }
        check (vowelsClean, "vowels, even loud or EQ'd bright and airy, are left alone");
        check (essCut, "loud s and sh sounds are cut (more than 6 dB on average)");
        check (quietClean, "a quiet s, under the threshold, is left alone");
        // bit-exact where nothing is cut
        const auto [a, b] = spans[0];
        bool exact = true; for (size_t i = a; i < b; ++i) exact = exact && out[i] == in[i];
        check (exact, "where nothing is cut, the output is the input (bit for bit)");
    }

    // the shape of the split cut during a long "s" (white noise: every band shows)
    {
        Settings st; st.thresholdDb = -40.0f; st.attenDb = 12.0f;
        Engine e; e.setSettings (st); e.prepare (sr, 1); e.setSettings (st);
        std::mt19937 rng (9); std::normal_distribution<float> nd (0.0f, 0.1f);
        std::vector<float> x ((size_t) sr), y;
        for (auto& v : x) v = nd (rng);
        y = x;
        for (size_t i = 0; i < y.size(); i += 256) { float* p[1] = { y.data() + i }; e.process (p, (int) std::min<size_t> (256, y.size() - i)); }
        auto bandGain = [&] (double f)
        {
            Biquad b1, b2; b1.setBandpass (2.0 * kPi * f / sr, 4.0); b2.setBandpass (2.0 * kPi * f / sr, 4.0);
            Biquad c1, c2; c1.setBandpass (2.0 * kPi * f / sr, 4.0); c2.setBandpass (2.0 * kPi * f / sr, 4.0);
            double ex = 0.0, ey = 0.0;
            for (size_t i = 0; i < x.size(); ++i)
            {
                const double a = b2.process (b1.process (x[i])), b = c2.process (c1.process (y[i]));
                if (i > 4800) { ex += a * a; ey += b * b; }
            }
            return 10.0 * std::log10 (ey / ex);
        };
        const double g200 = bandGain (200), g1k = bandGain (1000), g3k = bandGain (3000), g7k = bandGain (7400), g16k = bandGain (16000);
        std::printf ("split cut during a held s (12 dB): 200 Hz %+.1f, 1 kHz %+.1f, 3 kHz %+.1f, 7.4 kHz %+.1f, 16 kHz %+.1f dB\n", g200, g1k, g3k, g7k, g16k);
        check (std::abs (g200) < 0.3 && std::abs (g1k) < 0.5 && g7k < -9.0 && g16k > -4.0 && g3k > -4.0,
               "the split cut sits on the sibilance band: lows, mids and the air above stay");
    }
    // broadband mode turns everything down during the s, nothing during vowels
    {
        Settings st; st.split = false;
        Engine e; e.setSettings (st); e.prepare (sr, 1); e.setSettings (st);
        std::vector<float> out = in;
        for (size_t i = 0; i < out.size(); i += 128) { float* p[1] = { out.data() + i }; e.process (p, (int) std::min<size_t> (128, out.size() - i)); }
        const auto [a, b] = spans[1];
        const auto [c, d] = spans[2];
        const double ess = 20.0 * std::log10 (rms (out, a + 1440, b) / rms (in, a + 1440, b));
        const double vow = 20.0 * std::log10 (rms (out, c + 1440, d) / rms (in, c + 1440, d));
        std::printf ("broadband: the s %+.1f dB, the bright vowel after it %+.2f dB\n", ess, vow);
        check (ess < -6.0 && vow > -0.5, "broadband turns down the s only");
    }
    std::printf ("\n%s (%d failed)\n", fails == 0 ? "ALL CHECKS PASSED" : "SOME CHECKS FAILED", fails);
    return fails == 0 ? 0 : 1;
}
