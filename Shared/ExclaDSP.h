// EXCLA AUDIO DSP building blocks (no JUCE): filters, smoothing, noise, delay lines and saturation curves
// shared by the newer EXCLA plugins and their offline test tools.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace excla::dsp
{
inline constexpr double kPi = 3.14159265358979323846;

// One-pole smoother (time constant in seconds)
struct Smooth
{
    float value = 0.0f, coeff = 1.0f;
    void setTime (double seconds, double sampleRate) { coeff = seconds <= 0.0 ? 1.0f : (float) (1.0 - std::exp (-1.0 / (seconds * sampleRate))); }
    void reset (float v) { value = v; }
    float next (float target) noexcept { value += coeff * (target - value); return value; }
};

inline float onePoleCoeff (double seconds, double sampleRate)
{
    return seconds <= 0.0 ? 1.0f : (float) (1.0 - std::exp (-1.0 / (seconds * sampleRate)));
}

// Topology-preserving first-order filter (lowpass, highpass, allpass)
struct OnePole
{
    float G = 0.0f, s = 0.0f;
    void set (double fc, double sampleRate)
    {
        const double g = std::tan (kPi * std::clamp (fc, 1.0, sampleRate * 0.49) / sampleRate);
        G = (float) (g / (1.0 + g));
    }
    void reset() { s = 0.0f; }
    float lp (float x) noexcept { const float v = (x - s) * G; const float y = v + s; s = y + v; return y; }
    float hp (float x) noexcept { return x - lp (x); }
    float ap (float x) noexcept { const float l = lp (x); return 2.0f * l - x; }
};

// Cytomic (Simper) state-variable filter: modulation-stable, all outputs at once
struct SVF
{
    double a1 = 0, a2 = 0, a3 = 0, k = 1.414;
    double ic1 = 0, ic2 = 0;
    double lpOut = 0, bpOut = 0, hpOut = 0;

    void set (double fc, double q, double sampleRate)
    {
        const double g = std::tan (kPi * std::clamp (fc, 1.0, sampleRate * 0.49) / sampleRate);
        k = 1.0 / std::max (0.025, q);
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    void tick (double x) noexcept
    {
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        lpOut = v2; bpOut = v1; hpOut = x - k * v1 - v2;
    }
    float lp (float x) noexcept { tick (x); return (float) lpOut; }
    float hp (float x) noexcept { tick (x); return (float) hpOut; }
    float bp (float x) noexcept { tick (x); return (float) bpOut; }        // peak gain 1/k
    float bpNorm (float x) noexcept { tick (x); return (float) (k * bpOut); } // unity at the centre
    float notch (float x) noexcept { tick (x); return (float) (x - k * bpOut); }
};

// RBJ-style peaking / shelving built on the SVF (exact analog prototypes, bilinear-warped)
struct SVFEq
{
    enum class Type { Bell, LowShelf, HighShelf };
    double a1 = 0, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;
    double ic1 = 0, ic2 = 0;

    void set (Type t, double fc, double q, double gainDb, double sampleRate)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        double g = std::tan (kPi * std::clamp (fc, 1.0, sampleRate * 0.49) / sampleRate);
        double k;
        if (t == Type::Bell) { k = 1.0 / (std::max (0.025, q) * A); m0 = 1; m1 = k * (A * A - 1.0); m2 = 0; }
        else if (t == Type::LowShelf) { k = 1.0 / std::max (0.025, q); g /= std::sqrt (A); m0 = 1; m1 = k * (A - 1.0); m2 = A * A - 1.0; }
        else { k = 1.0 / std::max (0.025, q); g *= std::sqrt (A); m0 = A * A; m1 = k * (1.0 - A) * A; m2 = 1.0 - A * A; }
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    float process (float xf) noexcept
    {
        const double x = xf;
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return (float) (m0 * x + m1 * v1 + m2 * v2);
    }
};

// DC blocker (one-pole highpass)
struct DCBlock
{
    float r = 0.9995f, x1 = 0.0f, y1 = 0.0f;
    void set (double fc, double sampleRate) { r = (float) std::exp (-2.0 * kPi * fc / sampleRate); }
    void reset() { x1 = y1 = 0.0f; }
    float process (float x) noexcept { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
};

// Fast deterministic white noise in [-1, 1)
struct Noise
{
    uint32_t state = 0x9e3779b9u;
    explicit Noise (uint32_t seed = 0x9e3779b9u) : state (seed ? seed : 1u) {}
    float next() noexcept
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (float) ((double) state * (2.0 / 4294967296.0) - 1.0);
    }
};

// Peak / envelope follower with separate attack and release
struct Envelope
{
    float att = 1.0f, rel = 1.0f, env = 0.0f;
    void set (double attackSeconds, double releaseSeconds, double sampleRate)
    {
        att = onePoleCoeff (attackSeconds, sampleRate);
        rel = onePoleCoeff (releaseSeconds, sampleRate);
    }
    void reset() { env = 0.0f; }
    float process (float x) noexcept { const float a = std::abs (x); env += (a > env ? att : rel) * (a - env); return env; }
};

// Delay line with fractional (cubic Hermite) reads
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;

    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // delay in samples (>= 2 for the interpolated read) measured back from the next write position
    float read (float delay) const noexcept
    {
        delay = std::clamp (delay, 2.0f, (float) (mask - 3));
        const float pos = (float) w - delay;
        const int i = (int) std::floor (pos);
        const float f = pos - (float) i;
        const float y0 = buf[(size_t) ((i - 1) & mask)], y1 = buf[(size_t) (i & mask)];
        const float y2 = buf[(size_t) ((i + 1) & mask)], y3 = buf[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    float readInt (int delay) const noexcept { return buf[(size_t) ((w - std::clamp (delay, 1, mask)) & mask)]; }
};

// Smooth saturation curves
inline float softClip (float x) noexcept   // tanh-like, exact slope 1 at 0, limits at +-1
{
    const float a = std::abs (x);
    if (a < 1e-6f) return x;
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x) * (a < 3.0f ? 1.0f : 0.0f) + (a >= 3.0f ? (x > 0 ? 1.0f : -1.0f) : 0.0f);
}

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g, float floorDb = -120.0f) noexcept { return g > 0.0f ? std::max (floorDb, 20.0f * std::log10 (g)) : floorDb; }
} // namespace excla::dsp
