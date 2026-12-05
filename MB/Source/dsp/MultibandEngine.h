// EXCLA MB engine: six dynamic bands in the spirit of the Waves C6 and FabFilter Pro-MB.
//
// Each band is a dynamic EQ section: a low shelf (band 1), four bells (bands 2-5) and a high shelf (band 6).
// The detector hears the band's region (lowpass / normalised bandpass / highpass of the input) and the gain is
// applied through the same region with state-variable bell and shelf filters (cuts mirror boosts).
// With no gain change a band is exactly transparent, so untouched bands leave the audio alone (no crossover
// colour), and the gain can move every sample without zipper noise (the filters are modulation-stable SVFs).
//
// Gain change follows the C6: Threshold sets where it starts, Range sets the most it can move
// (negative = downward compression, positive = upward expansion above the threshold), with an implied 4:1
// slope until the range is reached and an adjustable soft knee.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace excla::mb
{
inline constexpr int kBands = 6;

enum class Shape { LowShelf, Bell, HighShelf };
inline Shape shapeOf (int band) noexcept { return band == 0 ? Shape::LowShelf : band == kBands - 1 ? Shape::HighShelf : Shape::Bell; }

struct BandSettings
{
    bool on = true, solo = false, bypass = false;
    float freq = 1000.0f, q = 1.0f;
    float threshDb = 0.0f, gainDb = 0.0f, rangeDb = -8.0f;
    float attackMs = 16.0f, releaseMs = 160.0f;
};

struct Settings
{
    std::array<BandSettings, kBands> band;
    bool wideband = false;   // every detector hears the full signal (the C6 "Wide" sidechain) instead of its own band
    bool peak = false;       // detector: RMS (false) or Peak (true)
    float knee = 0.5f;       // 0 = hard ... 1 = soft (a 24 dB wide knee)
    float outputDb = 0.0f;
    float mix = 1.0f;
    bool bypassed = false;
};

struct Scales
{
    static constexpr float kKneeMaxDb = 24.0f;
    static constexpr float kSlope = 0.75f;      // implied 4:1 until the range is reached
    static constexpr float kRmsSeconds = 0.005f;

    // shelves use a Butterworth-like resonance at Q 1
    static double filterK (Shape s, double q) noexcept
    {
        q = std::max (0.05, q);
        return s == Shape::Bell ? 1.0 / q : 1.0 / (q * 0.70710678118654752);
    }

    // static gain change (dB) for a detector level (dB)
    static float gainChange (float levelDb, float threshDb, float rangeDb, float knee) noexcept
    {
        const float r = std::abs (rangeDb);
        if (r < 1.0e-3f) return 0.0f;
        const float o = levelDb - threshDb;
        const float w = knee * kKneeMaxDb;
        float e;
        if (w > 1.0e-3f) e = o <= -0.5f * w ? 0.0f : o >= 0.5f * w ? o : (o + 0.5f * w) * (o + 0.5f * w) / (2.0f * w);
        else e = std::max (0.0f, o);
        const float y = kSlope * e;
        const float t = y / r;
        const float mag = y / std::sqrt (std::sqrt (1.0f + t * t * t * t)); // smooth min (y, range)
        return rangeDb < 0.0f ? -mag : mag;
    }

    // exact response of the band filter F (the digital SVF is a bilinear-warped 2nd order section)
    static std::complex<double> filterResponse (Shape shape, double f, double fc, double q, double sr) noexcept
    {
        constexpr double pi = 3.14159265358979323846;
        fc = std::clamp (fc, 10.0, 0.45 * sr);
        f = std::clamp (f, 1.0, 0.4999 * sr);
        const double g = std::tan (pi * fc / sr);
        const double k = filterK (shape, q);
        const std::complex<double> s (0.0, std::tan (pi * f / sr) / g);
        const auto den = s * s + k * s + 1.0;
        if (shape == Shape::LowShelf) return 1.0 / den;
        if (shape == Shape::HighShelf) return s * s / den;
        return k * s / den;
    }

    // dB magnitude of the band's filter (the region it listens to and acts on)
    static double shapeDb (int band, double f, double fc, double q, double sr) noexcept
    {
        return 20.0 * std::log10 (std::max (1.0e-9, std::abs (filterResponse (shapeOf (band), f, fc, q, sr))));
    }

    // dB magnitude of a band acting with total gain gainDb
    static double bandDb (int band, double f, double fc, double q, double gainDb, double sr) noexcept
    {
        // the SVF bells and shelves are the bilinear-warped RBJ peaking and shelving filters
        const Shape shape = shapeOf (band);
        constexpr double pi = 3.14159265358979323846;
        fc = std::clamp (fc, 10.0, 0.45 * sr);
        f = std::clamp (f, 1.0, 0.4999 * sr);
        const std::complex<double> s (0.0, std::tan (pi * f / sr) / std::tan (pi * fc / sr));
        const double A = std::pow (10.0, gainDb / 40.0), k = filterK (shape, q);
        std::complex<double> h;
        if (shape == Shape::Bell) h = (s * s + (k * A) * s + 1.0) / (s * s + (k / A) * s + 1.0);
        else
        {
            const double kq = std::sqrt (A) * k;
            h = shape == Shape::LowShelf ? A * (s * s + kq * s + A) / (A * s * s + kq * s + 1.0)
                                         : A * (A * s * s + kq * s + 1.0) / (s * s + kq * s + A);
        }
        return 20.0 * std::log10 (std::max (1.0e-9, std::abs (h)));
    }
};

//==============================================================================
// Topology-preserving state-variable filter (Simper / Zavalishin): modulation-stable, cheap to retune.
struct Svf
{
    double ic1 = 0.0, ic2 = 0.0;
    void reset() noexcept { ic1 = ic2 = 0.0; }
    // returns v1 (band) and v2 (low); high = x - k*v1 - v2
    inline void tick (double x, double a1, double a2, double a3, double& v1, double& v2) noexcept
    {
        const double v3 = x - ic2;
        v1 = a1 * ic1 + a2 * v3;
        v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
    }
};

class Engine
{
public:
    static constexpr int latencySamples() noexcept { return 0; }

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        cSmooth = 1.0 - std::exp (-1.0 / (0.020 * sr));
        cCoef = 1.0 - std::exp (-1.0 / (0.010 * sr));
        cRms = 1.0 - std::exp (-1.0 / (Scales::kRmsSeconds * sr));
        setSettings (settings); // time constants depend on the sample rate
        for (int b = 0; b < kBands; ++b)
        {
            auto& st = bands[(size_t) b];
            for (auto& f : st.det) f.reset();
            for (auto& f : st.proc) f.reset();
            st.ms = 0.0; st.change = 0.0;
            const auto& p = settings.band[(size_t) b];
            st.gainDb = p.gainDb;
            st.enable = (p.on && ! p.bypass) ? 1.0 : 0.0;
            st.solo = (p.on && p.solo) ? 1.0 : 0.0;
            targetCoefs (b, st.g, st.k);
            st.gT = st.g; st.kT = st.k;
            updateA (st);
        }
        soloAll = anySolo() ? 1.0 : 0.0;
        outGain = std::pow (10.0, settings.outputDb / 20.0);
        mix = settings.mix;
        bypassMix = settings.bypassed ? 1.0 : 0.0;
        inPk = 0.0f; outPk = { 0.0f, 0.0f };
    }

    void setSettings (const Settings& s) noexcept
    {
        settings = s;
        for (int b = 0; b < kBands; ++b)
        {
            auto& st = bands[(size_t) b];
            targetCoefs (b, st.gT, st.kT);
            st.atk = 1.0 - std::exp (-1.0 / (std::max (0.05, (double) s.band[(size_t) b].attackMs) * 1.0e-3 * sr));
            st.rel = 1.0 - std::exp (-1.0 / (std::max (0.5, (double) s.band[(size_t) b].releaseMs) * 1.0e-3 * sr));
        }
    }

    void process (float* const* io, int n) noexcept
    {
        const double outT = std::pow (10.0, settings.outputDb / 20.0);
        const double mixT = std::clamp ((double) settings.mix, 0.0, 1.0);
        const double bypT = settings.bypassed ? 1.0 : 0.0;
        const double soloT = anySolo() ? 1.0 : 0.0;
        const bool peak = settings.peak, wide = settings.wideband;
        const float knee = std::clamp (settings.knee, 0.0f, 1.0f);
        constexpr double dbToNeper = 0.11512925464970228; // ln(10) / 20

        for (int i = 0; i < n; ++i)
        {
            double x[2], y[2], soloSum[2] = { 0.0, 0.0 };
            float inAbs = 0.0f;
            for (int c = 0; c < channels; ++c) { x[c] = io[c][i]; y[c] = x[c]; inAbs = std::max (inAbs, std::abs (io[c][i])); }
            inPk = std::max (inPk, inAbs);

            double wideSq = 0.0;
            if (wide) for (int c = 0; c < channels; ++c) wideSq = std::max (wideSq, x[c] * x[c]);

            for (int b = 0; b < kBands; ++b)
            {
                auto& st = bands[(size_t) b];
                const auto& p = settings.band[(size_t) b];
                const Shape shape = shapeOf (b);

                // glide frequency and Q changes
                if (std::abs (st.g - st.gT) > 1.0e-9 || std::abs (st.k - st.kT) > 1.0e-9)
                {
                    st.g += (st.gT - st.g) * cCoef;
                    st.k += (st.kT - st.k) * cCoef;
                    updateA (st);
                }

                // detector: the band itself on the input (or the full signal in Wideband)
                double detSq = 0.0;
                double fIn[2] = { 0.0, 0.0 };
                for (int c = 0; c < channels; ++c)
                {
                    double v1, v2;
                    st.det[(size_t) c].tick (x[c], st.a1, st.a2, st.a3, v1, v2);
                    fIn[c] = shape == Shape::LowShelf ? v2 : shape == Shape::HighShelf ? x[c] - st.k * v1 - v2 : st.k * v1;
                    detSq = std::max (detSq, fIn[c] * fIn[c]);
                }
                if (wide) detSq = wideSq;

                float levelDb;
                if (peak) levelDb = 10.0f * (float) std::log10 (detSq + 1.0e-20);
                else
                {
                    st.ms += (detSq - st.ms) * cRms;
                    levelDb = 10.0f * (float) std::log10 (st.ms + 1.0e-20);
                }
                st.level = levelDb;

                const double target = (double) Scales::gainChange (levelDb, p.threshDb, p.rangeDb, knee);
                const double coef = std::abs (target) > std::abs (st.change) ? st.atk : st.rel;
                st.change += (target - st.change) * coef;

                st.gainDb += ((double) p.gainDb - st.gainDb) * cSmooth;
                st.enable += (((p.on && ! p.bypass) ? 1.0 : 0.0) - st.enable) * cSmooth;
                st.solo += (((p.on && p.solo) ? 1.0 : 0.0) - st.solo) * cSmooth;

                const double totalDb = st.gainDb + st.change;
                const double effDb = totalDb * st.enable;
                const double a = std::exp (totalDb * dbToNeper);
                if (shape == Shape::Bell)
                {
                    // Simper's SVF bell: the damping moves with A, so cuts are as wide as boosts
                    const double rA = std::exp (effDb * dbToNeper * 0.25); // 10^(dB/80)
                    const double A = rA * rA;                               // 10^(dB/40)
                    const double kb = st.k / A;
                    const double a1 = 1.0 / (1.0 + st.g * (st.g + kb)), a2 = st.g * a1, a3 = st.g * a2;
                    const double m1 = kb * (A * A - 1.0);
                    for (int c = 0; c < channels; ++c)
                    {
                        double v1, v2;
                        const double v0 = y[c];
                        st.proc[(size_t) c].tick (v0, a1, a2, a3, v1, v2);
                        y[c] = v0 + m1 * v1;
                        soloSum[c] += st.solo * a * fIn[c];
                    }
                }
                else
                {
                    // Simper's SVF shelves: the cutoff moves with sqrt(A), so the gain can change every sample
                    const double rA = std::exp (effDb * dbToNeper * 0.25); // 10^(dB/80)
                    const double A = rA * rA;                               // 10^(dB/40)
                    const double g = shape == Shape::LowShelf ? st.g / rA : st.g * rA;
                    const double a1 = 1.0 / (1.0 + g * (g + st.k)), a2 = g * a1, a3 = g * a2;
                    const double m0 = shape == Shape::LowShelf ? 1.0 : A * A;
                    const double m1 = shape == Shape::LowShelf ? st.k * (A - 1.0) : st.k * (1.0 - A) * A;
                    const double m2 = shape == Shape::LowShelf ? A * A - 1.0 : 1.0 - A * A;
                    for (int c = 0; c < channels; ++c)
                    {
                        double v1, v2;
                        const double v0 = y[c];
                        st.proc[(size_t) c].tick (v0, a1, a2, a3, v1, v2);
                        y[c] = m0 * v0 + m1 * v1 + m2 * v2;
                        soloSum[c] += st.solo * a * fIn[c];
                    }
                }
            }

            soloAll += (soloT - soloAll) * cSmooth;
            outGain += (outT - outGain) * cSmooth;
            mix += (mixT - mix) * cSmooth;
            bypassMix += (bypT - bypassMix) * cSmooth;

            for (int c = 0; c < channels; ++c)
            {
                double wet = y[c] * (1.0 - soloAll) + soloSum[c];
                wet = x[c] + mix * (wet - x[c]);
                wet *= outGain;
                const double o = wet + (x[c] - wet) * bypassMix;
                io[c][i] = (float) o;
                outPk[(size_t) c] = std::max (outPk[(size_t) c], std::abs ((float) o));
            }
        }
    }

    float takeInputPeak() noexcept { const float v = inPk; inPk = 0.0f; return v; }
    float takeOutputPeak (int channel) noexcept
    {
        const auto c = (size_t) std::clamp (channel, 0, channels - 1);
        const float v = outPk[c]; outPk[c] = 0.0f; return v;
    }
    // current dynamic gain change of a band in dB (negative = reduction)
    float gainChangeDb (int band) const noexcept { return (float) bands[(size_t) band].change; }
    // the band detector's level in dB
    float detectorLevelDb (int band) const noexcept { return bands[(size_t) band].level; }
    int numChannels() const noexcept { return channels; }

private:
    struct BandState
    {
        std::array<Svf, 2> det, proc;
        double g = 0.1, k = 1.0, gT = 0.1, kT = 1.0, a1 = 1.0, a2 = 0.0, a3 = 0.0;
        double ms = 0.0, change = 0.0, gainDb = 0.0, enable = 1.0, solo = 0.0;
        double atk = 0.01, rel = 0.001;
        float level = -200.0f;
    };

    void targetCoefs (int b, double& g, double& k) const noexcept
    {
        constexpr double pi = 3.14159265358979323846;
        const auto& p = settings.band[(size_t) b];
        const double fc = std::clamp ((double) p.freq, 10.0, 0.45 * sr);
        g = std::tan (pi * fc / sr);
        k = Scales::filterK (shapeOf (b), p.q);
    }
    static void updateA (BandState& st) noexcept
    {
        st.a1 = 1.0 / (1.0 + st.g * (st.g + st.k));
        st.a2 = st.g * st.a1;
        st.a3 = st.g * st.a2;
    }
    bool anySolo() const noexcept
    {
        for (const auto& b : settings.band) if (b.on && b.solo) return true;
        return false;
    }

    Settings settings;
    std::array<BandState, kBands> bands;
    double sr = 48000.0, cSmooth = 0.001, cCoef = 0.002, cRms = 0.004;
    double soloAll = 0.0, outGain = 1.0, mix = 1.0, bypassMix = 0.0;
    int channels = 2;
    float inPk = 0.0f;
    std::array<float, 2> outPk { 0.0f, 0.0f };
};
} // namespace excla::mb
