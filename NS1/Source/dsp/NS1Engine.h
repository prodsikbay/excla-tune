// EXCLA NS1 engine: an adaptive broadband noise suppressor in the spirit of the Waves NS1 (one fader).
//
// The signal runs through a short-time spectrum (75 % overlapped, latency one frame). The noise floor is learned
// continuously in every bin: it follows the quietest moments of the smoothed spectrum down at once and creeps up slowly,
// so steady noise (hiss, hum, room tone, fans, air conditioning) is learned while the voice, which comes and goes, is not.
// Each bin's gain is a Wiener gain from a decision-directed estimate of its signal-to-noise ratio (which keeps the
// leftover noise smooth instead of "musical"). The fader sets how hard: over-subtraction rises from 1 to 2.5 and the
// deepest cut from 0 to -42 dB. At 0 the gains are exactly 1 and the sound passes untouched (delayed by the frame).
// Left and right share one set of gains, so the image holds. The meter shows the energy removed from the input.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace excla::ns1
{
struct Settings
{
    float amount = 0.0f;   // 0..100
    bool bypassed = false;
};

// minimal radix-2 complex FFT (in place)
class FFT
{
public:
    void prepare (int n)
    {
        size = n; bits = 0; while ((1 << bits) < n) ++bits;
        rev.resize ((size_t) n); tw.resize ((size_t) n / 2);
        for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar (1.0f, (float) (-2.0 * dsp::kPi * i / n));
    }
    void run (std::complex<float>* x, bool inverse) const noexcept
    {
        for (int i = 0; i < size; ++i) if (i < rev[(size_t) i]) std::swap (x[i], x[rev[(size_t) i]]);
        for (int len = 2; len <= size; len <<= 1)
        {
            const int half = len / 2, step = size / len;
            for (int i = 0; i < size; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto w = tw[(size_t) (j * step)];
                    if (inverse) w = std::conj (w);
                    const auto u = x[i + j], v = x[i + j + half] * w;
                    x[i + j] = u + v; x[i + j + half] = u - v;
                }
        }
    }

private:
    int size = 0, bits = 0;
    std::vector<int> rev;
    std::vector<std::complex<float>> tw;
};

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }
    int latency() const noexcept { return N; }

    void prepare (double sr, int numChannels)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        N = sampleRate <= 50000.0 ? 1024 : (sampleRate <= 100000.0 ? 2048 : 4096);
        hop = N / 4;
        fft.prepare (N);
        win.resize ((size_t) N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = (float) std::sqrt (0.5 - 0.5 * std::cos (2.0 * dsp::kPi * i / N));
        for (auto& c : ch)
        {
            c.in.assign ((size_t) N, 0.0f); c.out.assign ((size_t) N, 0.0f);
            c.spec.assign ((size_t) N, {}); c.raw.prepare (N + 8);
        }
        const int bins = N / 2 + 1;
        pw.assign ((size_t) bins, 0.0f); smooth.assign ((size_t) bins, 0.0f); noise.assign ((size_t) bins, 0.0f);
        clean.assign ((size_t) bins, 0.0f); gainDb.assign ((size_t) bins, 0.0f); gain.assign ((size_t) bins, 1.0f);
        const double frameSec = (double) hop / sampleRate;
        aSmooth = (float) std::exp (-frameSec / 0.035);                  // the spectrum the floor is read from
        rise = (float) std::pow (10.0, 5.0 / 10.0 * frameSec);          // the floor creeps up at 5 dB a second
        aOpen = (float) (1.0 - std::exp (-frameSec / 0.004));           // gains open at once for the voice...
        aClose = (float) (1.0 - std::exp (-frameSec / 0.045));          // ...and close smoothly behind it
        aMeter = (float) (1.0 - std::exp (-frameSec / 0.08));
        riseWarm = (float) std::pow (10.0, 40.0 / 10.0 * frameSec);     // 40 dB a second for the first 0.3 s
        warmFrames = (int) std::ceil (0.3 / frameSec);
        trustFrames = (int) std::ceil (3.0 / frameSec);
        trusted = false; loudest = -300.0f; history.fill (0.0f);
        pos = 0; filled = 0; zeroRun = 0; sinceZeros = 0; learnFrames = 0; learned = false; meterDb = 0.0f;
        attenuation.store (0.0f);
        cur = next;
    }

    void process (float* const* io, int n) noexcept
    {
        cur = next;
        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { L[i], R != nullptr ? R[i] : L[i] };
            float y[2] = { 0.0f, 0.0f };
            for (int c = 0; c < channels; ++c)
            {
                auto& s = ch[(size_t) c];
                s.in[(size_t) pos] = x[c];
                y[c] = s.out[(size_t) pos];
                s.out[(size_t) pos] = 0.0f;
                const float dl = s.raw.readInt (N);
                s.raw.push (x[c]);
                if (cur.bypassed) y[c] = dl;
            }
            // runs of exact digital silence (64 samples or more) mark the frames that overlap them
            zeroRun = (std::abs (x[0]) <= 0.0f && std::abs (x[1]) <= 0.0f) ? zeroRun + 1 : 0;
            sinceZeros = zeroRun >= 64 ? 0 : std::min (sinceZeros + 1, 1 << 30);
            if (++pos >= N) pos = 0;
            if (++filled >= hop) { filled = 0; frame(); }
            L[i] = y[0]; if (R != nullptr) R[i] = channels > 1 ? y[1] : y[0];
            pk = std::max (pk, std::max (std::abs (y[0]), std::abs (channels > 1 ? y[1] : y[0])));
        }
        peak = pk;
    }

    float outputPeak() const noexcept { return peak; }
    std::atomic<float> attenuation { 0.0f };   // energy removed, dB (0 or below), smoothed for the meter

private:
    struct Chan { std::vector<float> in, out; std::vector<std::complex<float>> spec; dsp::DelayLine raw; };

    void frame() noexcept
    {
        const int bins = N / 2 + 1;
        for (int k = 0; k < bins; ++k) pw[(size_t) k] = 0.0f;
        for (int c = 0; c < channels; ++c)
        {
            auto& s = ch[(size_t) c];
            for (int i = 0; i < N; ++i) s.spec[(size_t) i] = { s.in[(size_t) ((pos + i) % N)] * win[(size_t) i], 0.0f };
            fft.run (s.spec.data(), false);
            for (int k = 0; k < bins; ++k) pw[(size_t) k] += std::norm (s.spec[(size_t) k]);
        }
        double eIn = 0.0;
        for (int k = 1; k < bins; ++k) eIn += pw[(size_t) k];
        // digital silence teaches nothing about the noise, and nor does a frame that overlaps it (the edge of a dropout
        // or an edit: recorded noise never holds exact zeros for long)
        const bool silent = eIn < 1.0e-14 * (double) N * (double) N * channels;
        const bool learn = ! silent && sinceZeros > N;

        // until the floor can be trusted, nothing is cut: it can be trusted once the sound has held steady for a moment
        // (noise alone), once there has been a pause (a voice that started at once), or after three seconds
        if (learn && ! trusted)
        {
            const float eDb = 10.0f * (float) std::log10 (eIn + 1.0e-30);
            const int span = std::min (warmFrames, kHistory);   // the last 0.3 s
            history[(size_t) (learnFrames % span)] = eDb;
            loudest = learnFrames == 0 ? eDb : std::max (loudest, eDb);
            float lo = eDb, hi = eDb;
            const int seen = std::min (learnFrames + 1, span);
            for (int i = 0; i < seen; ++i) { lo = std::min (lo, history[(size_t) i]); hi = std::max (hi, history[(size_t) i]); }
            if ((learnFrames + 1 >= span && hi - lo < 4.0f) || eDb < loudest - 12.0f || learnFrames >= trustFrames)
                trusted = true;
        }
        const float a = trusted ? std::clamp (cur.amount, 0.0f, 100.0f) / 100.0f : 0.0f;
        const float over = 1.0f + 1.5f * a, floorDb = -42.0f * a;
        double eOut = 0.0;
        for (int k = 0; k < bins; ++k)
        {
            const float p = pw[(size_t) k];
            if (learn)
            {
                float& sm = smooth[(size_t) k];
                sm = learned ? aSmooth * sm + (1.0f - aSmooth) * p : p;
                float& nf = noise[(size_t) k];
                // in the first moments the floor may climb fast (one frame is a rough guess), after that slowly
                nf = learned ? std::min (nf * (learnFrames < warmFrames ? riseWarm : rise), sm) : sm;
            }
            // the floor of a smoothed spectrum sits below the noise's mean; kBias brings it back up
            const float nz = std::max (1.0e-30f, kBias * over * noise[(size_t) k]);
            const float post = p / nz;
            float prior = 0.98f * clean[(size_t) k] / nz + 0.02f * std::max (0.0f, post - 1.0f);
            if (post > 8.0f) prior = std::max (prior, post - 1.0f);   // clearly signal: open now, not a few frames late
            const float wiener = prior / (1.0f + prior);
            float t = a > 0.0f ? std::max (floorDb, 20.0f * std::log10 (std::max (1.0e-6f, wiener))) : 0.0f;
            if (silent) t = 0.0f;
            float& g = gainDb[(size_t) k];
            g += (t > g ? aOpen : aClose) * (t - g);
            if (a <= 0.0f) g = 0.0f;
            const float lin = dsp::dbToGain (g);
            gain[(size_t) k] = lin;
            clean[(size_t) k] = lin * lin * p;
        }
        if (learn) { learned = true; learnFrames = std::min (learnFrames + 1, 1 << 30); }
        // a little smoothing across neighbouring bins, then synthesis
        for (int c = 0; c < channels; ++c)
        {
            auto& s = ch[(size_t) c];
            for (int k = 0; k < bins; ++k)
            {
                const float g = a > 0.0f ? 0.25f * gain[(size_t) std::max (0, k - 1)] + 0.5f * gain[(size_t) k] + 0.25f * gain[(size_t) std::min (bins - 1, k + 1)]
                                         : 1.0f;
                if (c == 0 && k > 0) eOut += (double) (g * g) * pw[(size_t) k];
                s.spec[(size_t) k] *= g;
                if (k > 0 && k < N / 2) s.spec[(size_t) (N - k)] = std::conj (s.spec[(size_t) k]);
            }
            fft.run (s.spec.data(), true);
            const float norm = 1.0f / ((float) N * 2.0f);   // sqrt-Hann in and out (a Hann) at 75 % overlap sums to 2
            for (int i = 0; i < N; ++i)
            {
                const size_t o = (size_t) ((pos + i) % N);
                s.out[o] += s.spec[(size_t) i].real() * win[(size_t) i] * norm;
            }
        }
        // the meter: energy removed from this frame
        const float att = (silent || cur.bypassed || eIn <= 0.0) ? 0.0f
                        : std::clamp (10.0f * (float) std::log10 (std::max (1.0e-30, eOut) / eIn), -60.0f, 0.0f);
        meterDb += aMeter * (att - meterDb);
        attenuation.store (meterDb);
    }

    static constexpr float kBias = 1.9f;

    Settings next, cur;
    double sampleRate = 48000.0;
    int channels = 2, N = 1024, hop = 256, pos = 0, filled = 0, zeroRun = 0, sinceZeros = 0, learnFrames = 0, warmFrames = 57, trustFrames = 563;
    static constexpr int kHistory = 256;
    std::array<float, kHistory> history {};
    bool trusted = false;
    float loudest = -300.0f;
    bool learned = false;
    FFT fft;
    std::vector<float> win, pw, smooth, noise, clean, gainDb, gain;
    std::array<Chan, 2> ch;
    float aSmooth = 0.8f, rise = 1.003f, riseWarm = 1.05f, aOpen = 0.7f, aClose = 0.1f, aMeter = 0.06f, meterDb = 0.0f, peak = 0.0f;
};
} // namespace excla::ns1
