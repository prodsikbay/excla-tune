// EXCLA ESSER — de-esser engine.
// Pure C++17, no framework dependencies, so it can be tested offline.
//
// Signal flow (modelled on the classic Waves DeEsser):
//   input -> sidechain filter (high-pass above, or band-pass around, the frequency; 12 or 24 dB/oct)
//         -> energy detector (linked across channels) -> hard-knee gain computer with a ceiling (Atten)
//         -> attack/release smoothing -> attenuation applied to the audio path:
//              Split:     a Linkwitz-Riley crossover (24 dB/oct) half an octave below the frequency splits the audio and
//                         only the high band is turned down; with no attenuation the bands sum back to a flat response
//              Broadband: the whole signal is turned down
//   Monitor S-Chain lets you hear the sidechain (what the detector listens to).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace excla::esser
{

inline constexpr double kPi = 3.14159265358979323846;

struct Settings
{
    float thresholdDb = -30.0f;  // -60 .. 0 dBFS: sidechain level where attenuation starts
    float attenDb     = 12.0f;   // 0 .. 40: maximum attenuation (shown as a negative number)
    float freqHz      = 5506.0f; // 1 kHz .. 16 kHz
    bool  split       = true;    // false = broadband
    bool  bandpass    = false;   // sidechain filter: false = high-pass, true = band-pass
    bool  steep       = true;    // 24 dB/oct (true) or 12 dB/oct sidechain filter
    bool  monitorSidechain = false;
    float outputDb    = 0.0f;    // -12 .. +12
    bool  bypassed    = false;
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
    void setIdentity() noexcept { b0 = 1; b1 = b2 = a1 = a2 = 0; }
    void set (double B0, double B1, double B2, double A0, double A1, double A2) noexcept
    {
        const double ia = 1.0 / A0;
        b0 = B0 * ia; b1 = B1 * ia; b2 = B2 * ia; a1 = A1 * ia; a2 = A2 * ia;
    }
    void setHighpass (double w0, double q) noexcept
    {
        const double c = std::cos (w0), al = std::sin (w0) / (2.0 * q);
        set ((1.0 + c) * 0.5, -(1.0 + c), (1.0 + c) * 0.5, 1.0 + al, -2.0 * c, 1.0 - al);
    }
    void setLowpass (double w0, double q) noexcept
    {
        const double c = std::cos (w0), al = std::sin (w0) / (2.0 * q);
        set ((1.0 - c) * 0.5, 1.0 - c, (1.0 - c) * 0.5, 1.0 + al, -2.0 * c, 1.0 - al);
    }
    void setBandpass (double w0, double q) noexcept // 0 dB peak gain
    {
        const double c = std::cos (w0), al = std::sin (w0) / (2.0 * q);
        set (al, 0.0, -al, 1.0 + al, -2.0 * c, 1.0 - al);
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
        attackCoef  = std::exp (-1.0 / (0.0004 * sr)); // 0.4 ms
        releaseCoef = std::exp (-1.0 / (0.045 * sr));  // 45 ms
        smoothCoef  = std::exp (-1.0 / (0.010 * sr));  // 10 ms for output gain and bypass
        freqCoef    = std::exp (-(double) kSub / (0.030 * sr)); // 30 ms glide when the frequency moves
        reset();
    }

    void reset()
    {
        for (auto& ch : sc) for (auto& f : ch) f.reset();
        for (auto& ch : xLow) for (auto& f : ch) f.reset();
        for (auto& ch : xHigh) for (auto& f : ch) f.reset();
        gr = 0.0;
        curFreq = settings.freqHz; designFor (curFreq, true);
        outGain = std::pow (10.0, settings.outputDb / 20.0);
        wetMix = settings.bypassed ? 0.0 : 1.0;
        subPos = 0;
        grPeak = 0.0f; inPeak = outPeak = 0.0f;
    }

    void setSettings (const Settings& s)
    {
        const bool shapeChanged = s.bandpass != settings.bandpass || s.steep != settings.steep || s.split != settings.split;
        settings = s;
        settings.freqHz = std::clamp (s.freqHz, 1000.0f, 16000.0f);
        if (shapeChanged) designFor (curFreq, true);
    }

    // channels: 1 or 2 pointers, processed in place
    void process (float* const* channels, int numSamples) noexcept
    {
        const double thr = settings.thresholdDb, ceilDb = std::max (0.0f, settings.attenDb);
        const double outTarget = std::pow (10.0, settings.outputDb / 20.0);
        const double wetTarget = settings.bypassed ? 0.0 : 1.0;
        constexpr double knee = 2.0; // dB, nearly hard

        for (int i = 0; i < numSamples; ++i)
        {
            if (subPos == 0) updateFrequency();
            if (++subPos >= kSub) subPos = 0;

            double x[2] {}, s[2] {}, level = 0.0;
            for (int c = 0; c < chans; ++c)
            {
                x[c] = channels[c][i];
                double v = sc[(size_t) c][0].process (x[c]);
                v = sc[(size_t) c][1].process (v);
                s[c] = v;
                level = std::max (level, std::abs (v));
                inPeak = std::max (inPeak, (float) std::abs (x[c]));
            }

            // hard-knee gain computer: attenuation = how far the sidechain is above threshold, up to the ceiling
            const double levelDb = 20.0 * std::log10 (level + 1.0e-12);
            const double over = levelDb - thr;
            double target = over <= -knee * 0.5 ? 0.0
                          : over >= knee * 0.5  ? over
                                                : (over + knee * 0.5) * (over + knee * 0.5) / (2.0 * knee);
            target = std::min (target, ceilDb);
            gr = target > gr ? attackCoef * gr + (1.0 - attackCoef) * target
                             : releaseCoef * gr + (1.0 - releaseCoef) * target;
            if (gr < 1.0e-6) gr = 0.0;
            grPeak = std::max (grPeak, (float) gr);

            outGain = smoothCoef * outGain + (1.0 - smoothCoef) * outTarget;
            wetMix  = smoothCoef * wetMix  + (1.0 - smoothCoef) * wetTarget;
            if (std::abs (wetMix - wetTarget) < 1.0e-5) wetMix = wetTarget;

            // the crossover always runs so switching modes or starting to attenuate never meets stale filter state
            const double g = gr > 0.0 ? std::pow (10.0, -gr / 20.0) : 1.0;
            double y[2] {};
            for (int c = 0; c < chans; ++c)
            {
                const double lo = xLow[(size_t) c][1].process (xLow[(size_t) c][0].process (x[c]));
                const double hi = xHigh[(size_t) c][1].process (xHigh[(size_t) c][0].process (x[c]));
                y[c] = settings.split ? lo + g * hi : x[c] * g;
            }

            for (int c = 0; c < chans; ++c)
            {
                const double wet = (settings.monitorSidechain ? s[c] : y[c]) * outGain;
                const double out = wetMix >= 1.0 ? wet : wetMix <= 0.0 ? x[c] : x[c] + wetMix * (wet - x[c]);
                channels[c][i] = (float) out;
                outPeak = std::max (outPeak, (float) std::abs (out));
            }
        }
    }

    // metering (read and cleared by the caller, e.g. once per UI frame)
    float takeGainReductionPeak() noexcept { const float v = grPeak; grPeak = (float) gr; return v; }
    float takeInputPeak() noexcept { const float v = inPeak; inPeak = 0.0f; return v; }
    float takeOutputPeak() noexcept { const float v = outPeak; outPeak = 0.0f; return v; }
    double currentGainReduction() const noexcept { return gr; }
    double currentFrequency() const noexcept { return curFreq; }
    static constexpr int latencySamples() { return 0; }

    // magnitude (linear) of the sidechain filter at frequency f, for drawing
    static double sidechainResponse (double f, double fc, bool bandpass, bool steep)
    {
        const double r = f / fc;
        if (bandpass)
        {
            const double q = steep ? kBpQSteep : kBpQ, u = r - 1.0 / r;
            const double one = 1.0 / std::sqrt (1.0 + q * q * u * u);
            return steep ? one * one : one;
        }
        const double r2 = r * r, r4 = r2 * r2;
        return steep ? r4 / std::sqrt (1.0 + r4 * r4) : r2 / std::sqrt (1.0 + r4);
    }

private:
    static constexpr int kSub = 32;
    static constexpr double kBpQ = 1.414, kBpQSteep = 0.91, kSplitRatio = 0.70710678;

    void updateFrequency() noexcept
    {
        const double target = settings.freqHz;
        if (std::abs (target - curFreq) < 0.01) return;
        // glide in the log domain so automation and dragging never click
        double lf = std::log (curFreq), lt = std::log (target);
        lf = freqCoef * lf + (1.0 - freqCoef) * lt;
        curFreq = std::abs (lf - lt) < 1.0e-4 ? target : std::exp (lf);
        designFor (curFreq, false);
    }

    void designFor (double f, bool /*hard*/) noexcept
    {
        const double fc = std::min (f, 0.45 * sr);
        w0 = 2.0 * kPi * fc / sr;
        const double wx = 2.0 * kPi * (fc * kSplitRatio) / sr;
        for (int c = 0; c < 2; ++c)
        {
            // Linkwitz-Riley 4th order: two identical Butterworth sections per band; low + high is an all-pass.
            // The split sits half an octave below the detection frequency, so the cut covers what the sidechain hears
            // (as the original: the 5506 Hz default works down to about 3 kHz, mostly 5 kHz and up).
            for (auto& lp : xLow[(size_t) c]) lp.setLowpass (wx, 0.70710678);
            for (auto& hp : xHigh[(size_t) c]) hp.setHighpass (wx, 0.70710678);
            auto& a = sc[(size_t) c][0];
            auto& b = sc[(size_t) c][1];
            if (settings.bandpass)
            {
                if (settings.steep) { a.setBandpass (w0, kBpQSteep); b.setBandpass (w0, kBpQSteep); }
                else { a.setBandpass (w0, kBpQ); b.setIdentity(); }
            }
            else
            {
                if (settings.steep) { a.setHighpass (w0, 0.54119610); b.setHighpass (w0, 1.30656296); }
                else { a.setHighpass (w0, 0.70710678); b.setIdentity(); }
            }
        }
    }

    Settings settings;
    double sr = 48000.0;
    int chans = 2, subPos = 0;
    std::array<std::array<Biquad, 2>, 2> sc, xLow, xHigh;
    double w0 = 0.7;
    double attackCoef = 0.9, releaseCoef = 0.999, smoothCoef = 0.999, freqCoef = 0.9;
    double gr = 0.0, curFreq = 5506.0, outGain = 1.0, wetMix = 1.0;
    float grPeak = 0.0f, inPeak = 0.0f, outPeak = 0.0f;
};

} // namespace excla::esser
