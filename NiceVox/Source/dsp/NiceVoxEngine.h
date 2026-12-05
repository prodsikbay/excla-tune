// EXCLA NICE VOX engine: an adaptive vocal smoother in the spirit of the Waves Silk Vocal.
//
// The voice runs through a short-time spectrum (75 % overlapped, latency one frame). In each frame every bin is compared
// with the local spectral envelope (its neighbours, about a third of an octave wide): bins that stick out (resonances,
// harshness, sibilant whistles) are pulled down by as much as they stick out, scaled by the band's amount, with attack /
// release smoothing. Three bands: LOW 20-300 Hz (boom, mud, proximity), MID (300 Hz-4 kHz, narrowed with the two
// handles: honk, harshness), HIGH above 4 kHz (sibilance as peaks, or HIGH mode: a broad shelf that tames the whole top
// when it gets too bright for the voice). MALE / FEMALE moves the band focus and the low-end and top-end targets.
// LOW also lowers a boomy low end as a whole when it is heavy for the voice type.
// Left and right share one set of gains (linked), so the image holds. DELTA plays what is removed; a band's headphones
// play only that band. DYN is a smooth leveller after the smoothing (0 = off), OUT the output gain.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace excla::nicevox
{
struct Settings
{
    int voice = 0;                       // 0 = male, 1 = female
    float amount[3] { 45.0f, 35.0f, 50.0f };   // low, mid, high (0..100)
    bool on[3] { true, true, true };
    int solo = -1;                       // -1 none, else band 0..2
    int highMode = 0;                    // 0 = sibilance (peaks), 1 = high (shelf)
    float midLo = 300.0f, midHi = 4000.0f;
    bool delta = false;
    bool dynOn = true;
    float dyn = 0.0f;                    // 0..10
    float outDb = 0.0f;
    int speed = 1;                       // 0 fast, 1 medium, 2 slow
    int precision = 1;                   // 0 sharp, 1 medium, 2 smooth
    bool bypassed = false;
};

inline constexpr int kCurvePoints = 128;   // display: gain (dB) at log-spaced frequencies 20 Hz .. 20 kHz
inline double curveHz (int i) noexcept { return 20.0 * std::pow (1000.0, (double) i / (kCurvePoints - 1)); }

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
        gainDb.assign ((size_t) bins, 0.0f); target.assign ((size_t) bins, 0.0f); logMag.assign ((size_t) bins, 0.0f); avgPow.assign ((size_t) bins, 0.0f);
        prefix.assign ((size_t) bins + 1, 0.0); weight.assign ((size_t) bins * 3, 0.0f); bandIdx.assign ((size_t) bins, 0);
        pos = 0; filled = 0;
        outS.setTime (0.03, sampleRate);
        dynEnv = 0.0f; dynGain = 1.0f;
        cur = next;
        configured = false; first = true;
        for (auto& v : curve) v.store (0.0f);
    }

    void process (float* const* io, int n) noexcept
    {
        const bool changed = ! configured || next.voice != cur.voice || std::abs (next.midLo - cur.midLo) > 0.5f
                             || std::abs (next.midHi - cur.midHi) > 0.5f || next.precision != cur.precision || next.speed != cur.speed;
        cur = next;
        if (changed) configure();
        const float outT = dsp::dbToGain (cur.outDb);
        if (first) { outS.reset (outT); first = false; }
        // leveller: threshold falls and makeup rises with DYN
        const float dynAmt = cur.dynOn ? std::clamp (cur.dyn, 0.0f, 10.0f) / 10.0f : 0.0f;
        const float thrDb = -12.0f - 22.0f * dynAmt, ratio = 1.0f + 3.0f * dynAmt, makeDb = 0.35f * (-thrDb - 12.0f) * (1.0f - 1.0f / ratio) * dynAmt;
        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float x[2] = { L[i], R != nullptr ? R[i] : L[i] };
            float y[2];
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
            if (++pos >= N) pos = 0;
            if (++filled >= hop) { filled = 0; frame(); }
            if (! cur.bypassed)
            {
                // DYN: a smooth RMS leveller (linked)
                if (dynAmt > 0.0f)
                {
                    const float p = 0.5f * (y[0] * y[0] + (channels > 1 ? y[1] * y[1] : y[0] * y[0]));
                    dynEnv += (p > dynEnv ? dynAtt : dynRel) * (p - dynEnv);
                    const float lev = 10.0f * std::log10 (dynEnv + 1.0e-12f);
                    const float grDb = lev > thrDb ? (lev - thrDb) * (1.0f - 1.0f / ratio) : 0.0f;
                    const float gT = dsp::dbToGain (makeDb - grDb);
                    dynGain += 0.002f * (gT - dynGain);
                }
                else dynGain += 0.002f * (1.0f - dynGain);
                const float g = outS.next (outT) * dynGain;
                y[0] *= g; y[1] *= g;
            }
            L[i] = y[0]; if (R != nullptr) R[i] = channels > 1 ? y[1] : y[0];
            pk = std::max (pk, std::max (std::abs (y[0]), std::abs (channels > 1 ? y[1] : y[0])));
        }
        peak = pk;
    }

    float outputPeak() const noexcept { return peak; }
    float dynGainDb() const noexcept { return 20.0f * std::log10 (std::max (1.0e-6f, dynGain)); }
    std::array<std::atomic<float>, kCurvePoints> curve;   // the smoothing curve for the display (dB)

private:
    struct Chan { std::vector<float> in, out; std::vector<std::complex<float>> spec; dsp::DelayLine raw; };

    double binHz (int k) const noexcept { return k * sampleRate / N; }

    void configure() noexcept
    {
        configured = true;
        const int bins = N / 2 + 1;
        const bool female = cur.voice == 1;
        const double lo = std::clamp ((double) std::min (cur.midLo, cur.midHi), 300.0, 4000.0);
        const double hi = std::clamp ((double) std::max (cur.midLo, cur.midHi), 300.0, 4000.0);
        // band weights with soft (third-octave) edges; female voices shift the focus up by about a third
        const double shift = female ? 1.26 : 1.0;
        auto edge = [] (double f, double fc, bool rising) { const double t = std::log2 (f / fc) * 3.0; const double s = 1.0 / (1.0 + std::exp (-4.0 * t)); return rising ? s : 1.0 - s; };
        for (int k = 0; k < bins; ++k)
        {
            const double f = std::max (1.0, binHz (k));
            const double wl = (f >= 20.0 ? 1.0 : 0.0) * edge (f, 300.0 * shift, false);
            const double wm = edge (f, std::max (300.0, lo * (lo <= 300.5 ? shift : 1.0)), true) * edge (f, std::min (4000.0, hi * (hi >= 3999.5 ? shift : 1.0)), false);
            const double wh = edge (f, 4000.0 * shift, true) * (f < 20000.0 ? 1.0 : 0.0);
            weight[(size_t) k * 3] = (float) wl; weight[(size_t) k * 3 + 1] = (float) wm; weight[(size_t) k * 3 + 2] = (float) wh;
            bandIdx[(size_t) k] = f < 300.0 * shift ? 0 : (f < 4000.0 * shift ? 1 : 2);
        }
        const double widths[] = { 1.0 / 6.0, 1.0 / 3.0, 2.0 / 3.0 };
        smoothRatio = std::pow (2.0, widths[std::clamp (cur.precision, 0, 2)] * 0.5);
        const double frameSec = (double) hop / sampleRate;
        const double rel[] = { 0.03, 0.09, 0.25 }, att[] = { 0.003, 0.008, 0.02 };
        aRel = (float) (1.0 - std::exp (-frameSec / rel[std::clamp (cur.speed, 0, 2)]));
        aAtt = (float) (1.0 - std::exp (-frameSec / att[std::clamp (cur.speed, 0, 2)]));
        dynAtt = (float) (1.0 - std::exp (-1.0 / (0.010 * sampleRate)));
        dynRel = (float) (1.0 - std::exp (-1.0 / (0.25 * sampleRate)));
        aPow = (float) (1.0 - std::exp (-frameSec / 0.02));   // resonances last; random peaks in noisy sounds do not
        lowTargetDb = female ? -8.0f : -4.0f;   // low band level vs the mid band that counts as "boomy"
        highTargetDb = female ? -4.0f : -7.0f;  // top band level vs the mid band that counts as "too bright"
    }

    void frame() noexcept
    {
        const int bins = N / 2 + 1;
        // analysis
        std::vector<float>& lm = logMag;
        std::fill (lm.begin(), lm.end(), 0.0f);
        double pBand[3] { 0.0, 0.0, 0.0 };
        for (int c = 0; c < channels; ++c)
        {
            auto& s = ch[(size_t) c];
            for (int i = 0; i < N; ++i) s.spec[(size_t) i] = { s.in[(size_t) ((pos + i) % N)] * win[(size_t) i], 0.0f };
            fft.run (s.spec.data(), false);
            for (int k = 0; k < bins; ++k) lm[(size_t) k] += std::norm (s.spec[(size_t) k]);
        }
        double total = 0.0;
        for (int k = 1; k < bins; ++k) { total += lm[(size_t) k]; pBand[bandIdx[(size_t) k]] += lm[(size_t) k]; }
        const float frameDb = 10.0f * std::log10 ((float) (total / (N * N * 0.375 * channels)) + 1.0e-20f);
        for (int k = 0; k < bins; ++k)
        {
            avgPow[(size_t) k] += aPow * (lm[(size_t) k] - avgPow[(size_t) k]);
            lm[(size_t) k] = 10.0f * std::log10 (avgPow[(size_t) k] + 1.0e-20f);
        }
        prefix[0] = 0.0;
        for (int k = 0; k < bins; ++k) prefix[(size_t) k + 1] = prefix[(size_t) k] + lm[(size_t) k];
        const bool active = frameDb > -65.0f;
        // broadband targets: a heavy low end, a too-bright top (HIGH mode)
        const float midDb = 10.0f * std::log10 ((float) pBand[1] + 1.0e-20f);
        const float lowExcess = std::max (0.0f, 10.0f * std::log10 ((float) pBand[0] + 1.0e-20f) - midDb - lowTargetDb);
        const float highExcess = std::max (0.0f, 10.0f * std::log10 ((float) pBand[2] + 1.0e-20f) - midDb - highTargetDb);
        float amt[3];
        for (int b = 0; b < 3; ++b) amt[b] = cur.on[b] ? std::clamp (cur.amount[b], 0.0f, 100.0f) * 0.012f : 0.0f;
        for (int k = 1; k < bins; ++k)
        {
            float t = 0.0f;
            if (active)
            {
                const int a = std::max (1, (int) std::floor (k / smoothRatio)), b = std::min (bins - 1, (int) std::ceil (k * smoothRatio));
                const float env = (float) ((prefix[(size_t) b + 1] - prefix[(size_t) a]) / (b - a + 1));
                const float excess = std::max (0.0f, lm[(size_t) k] - env - 3.0f);
                const float w0 = weight[(size_t) k * 3], w1 = weight[(size_t) k * 3 + 1], w2 = weight[(size_t) k * 3 + 2];
                const float peakCut = 1.1f * excess;
                t -= w0 * amt[0] * (peakCut + 0.6f * lowExcess);
                t -= w1 * amt[1] * peakCut;
                t -= w2 * amt[2] * (cur.highMode == 1 ? 0.8f * highExcess + 0.25f * peakCut : peakCut);
            }
            target[(size_t) k] = std::max (-15.0f, t);
        }
        target[0] = target[1];
        // time smoothing, then a little smoothing across bins
        for (int k = 0; k < bins; ++k)
        {
            float& g = gainDb[(size_t) k];
            g += (target[(size_t) k] < g ? aAtt : aRel) * (target[(size_t) k] - g);
        }
        // synthesis
        for (int c = 0; c < channels; ++c)
        {
            auto& s = ch[(size_t) c];
            for (int k = 0; k < bins; ++k)
            {
                const float gm = 0.25f * gainDb[(size_t) std::max (0, k - 1)] + 0.5f * gainDb[(size_t) k] + 0.25f * gainDb[(size_t) std::min (bins - 1, k + 1)];
                float g = dsp::dbToGain (gm);
                if (cur.delta) g = 1.0f - g;
                if (cur.solo >= 0) g *= weight[(size_t) k * 3 + (size_t) std::clamp (cur.solo, 0, 2)];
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
        // display
        for (int p = 0; p < kCurvePoints; ++p)
        {
            // average the bins a point covers; between sparse low bins, interpolate
            const double kf = curveHz (p) * N / sampleRate;
            const int a = std::clamp ((int) std::ceil (kf * 0.972), 1, bins - 1), b = std::clamp ((int) std::floor (kf * 1.028), 1, bins - 1);
            float v;
            if (b > a) { double acc = 0.0; for (int k = a; k <= b; ++k) acc += gainDb[(size_t) k]; v = (float) (acc / (b - a + 1)); }
            else
            {
                const int k0 = std::clamp ((int) std::floor (kf), 1, bins - 2);
                const float t = (float) std::clamp (kf - k0, 0.0, 1.0);
                v = gainDb[(size_t) k0] + t * (gainDb[(size_t) k0 + 1] - gainDb[(size_t) k0]);
            }
            curve[(size_t) p].store (v);
        }
    }

    Settings next, cur;
    double sampleRate = 48000.0, smoothRatio = 1.12;
    int channels = 2, N = 1024, hop = 256, pos = 0, filled = 0;
    bool configured = false, first = true;
    FFT fft;
    std::vector<float> win, gainDb, target, logMag, avgPow, weight;
    std::vector<int> bandIdx;
    std::vector<double> prefix;
    std::array<Chan, 2> ch;
    float aAtt = 0.5f, aRel = 0.1f, aPow = 0.3f, dynAtt = 0.01f, dynRel = 0.001f, dynEnv = 0.0f, dynGain = 1.0f, lowTargetDb = -4.0f, highTargetDb = -7.0f, peak = 0.0f;
    dsp::Smooth outS;
};
} // namespace excla::nicevox
