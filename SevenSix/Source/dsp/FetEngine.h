// EXCLA 76 — FET compressor/limiter engine (modelled on the 1176 revisions as the Waves CLA-76 presents them).
// Pure C++17, no framework dependencies, so it can be tested offline.
//
// Signal flow (as the hardware):
//   input transformer (gentle low-frequency saturation) -> Input attenuator (-inf .. 0 dB)
//     -> FET gain cell (the gain reduction; its distortion grows with the reduction, much more in All mode)
//     -> class-A preamp (mostly 2nd-harmonic colour) -> Output attenuator (-inf .. 0 dB)
//     -> output amp + transformer (soft saturation) -> Analog hum and noise -> Mix with the dry signal -> Trim
//
// Detector: stereo-linked peak level after the Input attenuator. Each ratio button has its own threshold and knee
// (higher ratios sit higher, as the hardware: about -18 dBFS at 4:1 and -12 dBFS at 20:1 with Input at -30).
// All mode over-compresses loud peaks (the output dips as the input rises) and distorts, like all buttons in.
// Attack 1 (about 1 ms) .. 7 (about 40 us); Release 1 (1 s) .. 7 (50 ms). Higher numbers are faster.
// Bluey models the early blue-stripe revision (more colour and noise, slightly slower attack),
// Blacky the later low-noise black-face revision.
// Calibration: -18 dBFS (sine) reads 0 VU. Input -30 and Output -18 is unity gain, as the CLA-76 defaults.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace excla::sevensix
{

inline constexpr double kPi = 3.14159265358979323846;

enum Ratio { r4 = 0, r8, r12, r20, rAll };

struct Settings
{
    float inputDb   = -30.0f; // -48 .. 0 (-48 = off)
    float outputDb  = -18.0f; // -48 .. 0 (-48 = off)
    float attack    = 3.0f;   // 1 (slowest) .. 7 (fastest)
    float release   = 4.0f;   // 1 (slowest) .. 7 (fastest)
    int   ratio     = r4;
    bool  bluey     = false;  // revision: Bluey or Blacky
    int   analog    = 2;      // 0 off, 1 = 50 Hz, 2 = 60 Hz
    float mix       = 1.0f;   // 0 .. 1
    float trimDb    = 0.0f;   // -18 .. +18
    bool  compOn    = true;   // off: the signal still passes the preamp and FET stage
    bool  bypassed  = false;
};

//==============================================================================
struct Scales
{
    static constexpr double kMinDb = -48.0;            // knob end = off
    static constexpr double kInGain = 30.0, kOutGain = 18.0; // Input -30 + Output -18 = unity
    static constexpr double kMaxReduction = 40.0;

    static double attackSeconds (double k, bool bluey)  { return 1.0e-3 * std::pow (0.04, (std::clamp (k, 1.0, 7.0) - 1.0) / 6.0) * (bluey ? 1.25 : 1.0); }
    static double releaseSeconds (double k, bool bluey) { return 1.0 * std::pow (0.05, (std::clamp (k, 1.0, 7.0) - 1.0) / 6.0) * (bluey ? 1.1 : 1.0); }

    static double attenuatorGain (double db, double makeup)
    {
        return db <= kMinDb + 0.05 ? 0.0 : std::pow (10.0, (db + makeup) / 20.0);
    }

    struct Curve { double ratio, threshold, knee; };
    static Curve curve (int ratio, bool bluey)
    {
        static const Curve c[] = { { 4.0, -18.0, 8.0 }, { 8.0, -16.0, 6.0 }, { 12.0, -14.0, 5.0 }, { 20.0, -12.0, 4.0 }, { 20.0, -13.0, 4.0 } };
        auto r = c[std::clamp (ratio, 0, 4)];
        if (bluey) r.threshold -= 1.0;
        return r;
    }

    // gain reduction (dB) for a steady detector level (dBFS after the Input attenuator)
    static double staticGainReduction (double levelDb, int ratio, bool bluey)
    {
        const auto c = curve (ratio, bluey);
        const double over = levelDb - c.threshold;
        const double slope = 1.0 - 1.0 / c.ratio;
        double gr;
        if (over <= -c.knee * 0.5) gr = 0.0;
        else if (over >= c.knee * 0.5) gr = slope * over;
        else gr = slope * (over + c.knee * 0.5) * (over + c.knee * 0.5) / (2.0 * c.knee);
        if (ratio == rAll && over > 10.0) gr += 0.10 * (over - 10.0); // all buttons: loud peaks are pushed down past the ratio
        return std::min (gr, kMaxReduction);
    }

    // Auto Makeup: the output level (dB, before Output) of typical program peaks (-12 dBFS) at this Input setting
    static double programOutputDb (double inputDb, int ratio, bool bluey)
    {
        if (inputDb <= kMinDb + 0.05) return -120.0;
        const double l = -12.0 + inputDb + kInGain;
        return l - staticGainReduction (l, ratio, bluey);
    }
};

//==============================================================================
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1 = 0, s2 = 0;
    inline double process (double x) noexcept
    {
        const double y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { s1 = s2 = 0.0; }
    void setHighpass (double w0, double q) noexcept
    {
        const double c = std::cos (w0), al = std::sin (w0) / (2.0 * q), ia = 1.0 / (1.0 + al);
        b0 = (1.0 + c) * 0.5 * ia; b1 = -(1.0 + c) * ia; b2 = b0; a1 = -2.0 * c * ia; a2 = (1.0 - al) * ia;
    }
};

//==============================================================================
class Engine
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        chans = std::clamp (numChannels, 1, 2);
        smooth = coef (0.010);
        xfmrLp = coef (1.0 / (2.0 * kPi * 160.0));
        for (auto& h : hp) h.setHighpass (2.0 * kPi * 8.0 / sr, 0.6);
        for (auto& h : scHp) h.setHighpass (2.0 * kPi * 20.0 / sr, 0.707);
        reset();
    }

    void reset()
    {
        for (auto& h : hp) h.reset();
        for (auto& h : scHp) h.reset();
        lowState = { 0.0, 0.0 };
        gr = 0.0;
        inLin = Scales::attenuatorGain (settings.inputDb, Scales::kInGain);
        outLin = Scales::attenuatorGain (settings.outputDb, Scales::kOutGain);
        trimLin = std::pow (10.0, settings.trimDb / 20.0);
        mixNow = settings.mix;
        wetMix = settings.bypassed ? 0.0 : 1.0;
        humPhase = 0.0;
        grPeak = 0.0f; inPeak = outPeak = 0.0f;
        inSum = outSum = 0.0; sumCount = 0;
    }

    void setSettings (const Settings& s)
    {
        settings = s;
        settings.mix = std::clamp (s.mix, 0.0f, 1.0f);
    }

    void process (float* const* channels, int numSamples) noexcept
    {
        const bool bluey = settings.bluey, all = settings.ratio == rAll;
        const double aAtt = 1.0 - std::exp (-1.0 / (Scales::attackSeconds (settings.attack, bluey) * sr));
        const double aRel = 1.0 - std::exp (-1.0 / (Scales::releaseSeconds (settings.release, bluey) * (all ? 0.8 : 1.0) * sr));
        const double inTarget = Scales::attenuatorGain (settings.inputDb, Scales::kInGain);
        const double outTarget = Scales::attenuatorGain (settings.outputDb, Scales::kOutGain);
        const double tTarget = std::pow (10.0, settings.trimDb / 20.0);
        const double wetTarget = settings.bypassed ? 0.0 : 1.0;
        const double humInc = 2.0 * kPi * (settings.analog == 1 ? 50.0 : 60.0) / sr;
        const bool analog = settings.analog != 0;
        // revision colour
        const double xfmr = bluey ? 0.035 : 0.02;          // input transformer low-end saturation
        const double fet2 = (bluey ? 0.05 : 0.035) * (all ? 5.0 : 1.0); // FET distortion grows with the reduction
        const double fet3 = all ? 0.06 : 0.0;
        const double pre2 = bluey ? 0.03 : 0.015;           // class-A preamp, 2nd harmonic
        const double noiseAmp = bluey ? 3.5e-5 : 1.0e-5;

        for (int i = 0; i < numSamples; ++i)
        {
            inLin   += (inTarget - inLin) * smooth;
            outLin  += (outTarget - outLin) * smooth;
            trimLin += (tTarget - trimLin) * smooth;
            mixNow  += (settings.mix - mixNow) * smooth;
            wetMix  += (wetTarget - wetMix) * smooth;
            if (std::abs (wetMix - wetTarget) < 1.0e-5) wetMix = wetTarget;

            double x[2] {}, s[2] {}, level = 0.0;
            for (int c = 0; c < chans; ++c)
            {
                const size_t k = (size_t) c;
                x[c] = channels[c][i];
                inPeak = std::max (inPeak, (float) std::abs (x[c]));
                inSum += std::abs (x[c]);
                lowState[k] += (x[c] - lowState[k]) * xfmrLp;
                s[c] = (x[c] - xfmr * lowState[k] * lowState[k] * lowState[k]) * inLin;
                level = std::max (level, std::abs (scHp[k].process (s[c])));
            }

            // FET cell: the reduction (dB) moves toward the target at the attack rate and recovers at the release rate
            const double target = settings.compOn ? Scales::staticGainReduction (20.0 * std::log10 (level + 1.0e-9), settings.ratio, bluey) : 0.0;
            gr += (target - gr) * (target > gr ? aAtt : aRel);
            if (gr < 1.0e-7) gr = 0.0;
            const double g = gr > 0.0 ? std::pow (10.0, -gr / 20.0) : 1.0;
            const double depth = 1.0 - g; // 0 .. 1: how hard the FET is working
            grPeak = std::max (grPeak, (float) gr);

            double hum = 0.0;
            if (analog)
            {
                humPhase += humInc;
                if (humPhase > 2.0 * kPi) humPhase -= 2.0 * kPi;
                hum = 2.6e-5 * std::sin (humPhase) + 4.0e-5 * std::sin (2.0 * humPhase + 0.4)
                    + 1.3e-5 * std::sin (3.0 * humPhase + 1.3) + 0.7e-5 * std::sin (5.0 * humPhase + 2.2);
            }

            for (int c = 0; c < chans; ++c)
            {
                const size_t k = (size_t) c;
                double y = s[c] * g;
                y += depth * (fet2 * y * y - fet3 * y * y * y);   // FET non-linearity
                y += pre2 * y * y;                                // class-A preamp
                y = kPreClip * std::tanh (y / kPreClip);
                y = hp[k].process (y);                            // removes the DC the even harmonics create
                y *= outLin;
                y = kOutClip * std::tanh (y / kOutClip);           // output amp and transformer
                if (analog) y += hum + noiseAmp * noise();
                const double out = (x[c] + mixNow * (y - x[c])) * trimLin;
                const double fin = wetMix >= 1.0 ? out : wetMix <= 0.0 ? x[c] : x[c] + wetMix * (out - x[c]);
                channels[c][i] = (float) fin;
                outPeak = std::max (outPeak, (float) std::abs (fin));
                outSum += std::abs (fin);
            }
            ++sumCount;
        }
    }

    float takeGainReductionPeak() noexcept { const float v = grPeak; grPeak = (float) currentGainReduction(); return v; }
    float takeInputPeak() noexcept { const float v = inPeak; inPeak = 0.0f; return v; }
    float takeOutputPeak() noexcept { const float v = outPeak; outPeak = 0.0f; return v; }
    void takeAverages (double& inAvg, double& outAvg) noexcept
    {
        const double n = (double) std::max<int64_t> (1, sumCount * chans);
        inAvg = inSum / n; outAvg = outSum / n;
        inSum = outSum = 0.0; sumCount = 0;
    }
    double currentGainReduction() const noexcept { return gr; }
    static constexpr int latencySamples() { return 0; }

    // VU: 0 VU = a -18 dBFS sine (average-rectified, read as RMS like a real VU)
    static double vuFromAverage (double avgRect)
    {
        return 20.0 * std::log10 (avgRect * 1.11072 / (0.125893 * 0.70711) + 1.0e-12);
    }

private:
    static constexpr double kPreClip = 3.0, kOutClip = 2.6;

    double coef (double seconds) const { return 1.0 / (seconds * sr + 0.5); }
    double noise() noexcept
    {
        rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
        return ((double) (rng >> 11) * (1.0 / 9007199254740992.0)) * 2.0 - 1.0;
    }

    Settings settings;
    double sr = 48000.0;
    int chans = 2;
    std::array<Biquad, 2> hp, scHp;
    std::array<double, 2> lowState { 0.0, 0.0 };
    double smooth = 0.002, xfmrLp = 0.02;
    double gr = 0.0;
    double inLin = 1.0, outLin = 1.0, trimLin = 1.0, mixNow = 1.0, wetMix = 1.0, humPhase = 0.0;
    uint64_t rng = 0x2545F4914F6CDD1Dull;
    float grPeak = 0.0f, inPeak = 0.0f, outPeak = 0.0f;
    double inSum = 0.0, outSum = 0.0;
    int64_t sumCount = 0;
};

} // namespace excla::sevensix
