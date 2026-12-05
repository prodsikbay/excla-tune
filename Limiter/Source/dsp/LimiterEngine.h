// EXCLA LIMITER engine: a lookahead brickwall limiter in the spirit of the FabFilter Pro-L 2.
//
// Signal path: GAIN (and an optional DC filter) -> optional 2x / 4x / 8x oversampling (linear-phase halfband stages)
// -> the limiter -> back to the session rate -> UNITY GAIN / AUDITION for monitoring -> optional dither.
//
// The limiter works on a delayed copy of the signal. For each sample the detector works out how far the peak is over
// the ceiling (with TRUE PEAK on, the peak between samples too, from a 4x sinc interpolator). Two stages ask for gain
// reduction: the transient stage (exactly what each peak needs) and a leveling stage that follows a share of it with
// the ATTACK and RELEASE times (how big a share depends on the STYLE). The larger demand goes through a sliding minimum
// as long as the LOOKAHEAD and a moving average of the same length, so the gain glides down over the lookahead and
// arrives exactly when the peak does: the output never passes the ceiling. Then the gain recovers with the style's
// transient release (scaled by RELEASE, slower while the leveling stage is busy). CHANNEL LINKING mixes each channel's
// demand with the louder channel's: TRANSIENTS for the transient stage, RELEASE for the leveling stage and the recovery.
// The delay is always the longest lookahead, so the latency stays the same when LOOKAHEAD moves. TRUE PEAK limiting
// runs at least 2x oversampled. Oversampled, a short peak guard after the filters (see PeakGuard) keeps the promise.
//
// Also measured here: output peaks (sample and true peak), gain reduction, and loudness (ITU-R BS.1770 K-weighting:
// momentary 400 ms, short-term 3 s, integrated with the -70 LUFS and -10 LU gates).
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>
#include <atomic>
#include <vector>
#include <algorithm>

namespace excla::limiter
{
enum Style { Transparent = 0, Punchy, Dynamic, Allround, Aggressive, Modern, Bus, Safe, kNumStyles };
enum Dither { DitherOff = 0, Dither16, Dither16Shaped, Dither20, Dither24, kNumDither };

struct Settings
{
    float gainDb = 0.0f;        // 0 .. +30
    float ceilingDb = 0.0f;     // OUT: -30 .. 0
    int style = Modern;
    float lookaheadMs = 2.0f;   // 0 .. 5
    float attackS = 0.05f;      // leveling stage: 0 .. 10 s
    float releaseS = 0.5f;      // 0 .. 10 s
    float linkTransients = 0.75f, linkRelease = 1.0f;   // 0 .. 1
    bool truePeak = true;
    int oversampling = 0;       // 0: off, 1: 2x, 2: 4x, 3: 8x
    int dither = DitherOff;
    bool dcFilter = false, unityGain = false, audition = false, bypassed = false;
};

// how each style behaves: the leveling stage's share of the demand, the transient release, how much the release
// slows while the leveling stage is working, and how much of the lookahead the gain ramp uses
struct StyleShape { float share, fastReleaseMs, programDependence, lookScale; };
inline StyleShape styleShape (int s) noexcept
{
    static const StyleShape t[kNumStyles] = {
        { 0.35f,  40.0f, 2.0f, 1.0f },   // TRANSPARENT: gentle, a long ramp, a release that waits on dense material
        { 0.15f,  15.0f, 1.0f, 0.6f },   // PUNCHY: lets the front of the transient through the shorter ramp
        { 0.10f,  25.0f, 0.5f, 1.0f },   // DYNAMIC: mostly the transient stage, little leveling
        { 0.45f,  50.0f, 1.5f, 1.0f },   // ALLROUND
        { 0.00f,   6.0f, 0.0f, 0.5f },   // AGGRESSIVE: fast and loud, no leveling
        { 0.40f,  30.0f, 2.0f, 1.0f },   // MODERN
        { 0.65f,  90.0f, 1.0f, 1.0f },   // BUS: mostly leveling, glue
        { 0.55f, 160.0f, 1.0f, 1.0f },   // SAFE: slow and clean
    };
    return t[std::clamp (s, 0, kNumStyles - 1)];
}

namespace detail
{
    inline double besselI0 (double x)
    {
        double s = 1.0, t = 1.0;
        for (int k = 1; k < 40; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; }
        return s;
    }
    inline double sinc (double x) { return std::abs (x) < 1.0e-12 ? 1.0 : std::sin (dsp::kPi * x) / (dsp::kPi * x); }

    // 4x interpolation for true peaks: the three points between a sample and the next, from a Kaiser-windowed sinc of
    // kTaps taps (kTaps / 2 samples late). At the session rate it takes 64 taps to follow content near the top of the
    // band; inside the limiter, oversampled, the content sits far below Nyquist and 12 taps do.
    template <int kTaps>
    struct TruePeakT
    {
        static constexpr int kDelay = kTaps / 2;
        std::array<std::array<float, (size_t) kTaps>, 3> c {};
        std::array<float, (size_t) (2 * kTaps)> h {};   // each sample written twice, so the newest kTaps are always contiguous
        int pos = 0;
        TruePeakT()
        {
            const double half = kTaps / 2 + 0.5, beta = kTaps >= 64 ? 10.0 : (kTaps >= 32 ? 9.0 : 7.0);
            for (int k = 0; k < 3; ++k)
            {
                const double f = (k + 1) / 4.0;
                double sum = 0.0;
                for (int t = 0; t < kTaps; ++t)
                {
                    const double tau = (double) (t - (kTaps / 2 - 1)) - f;   // tap t holds sample m + t - (kTaps / 2 - 1)
                    const double w = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - (tau / half) * (tau / half)))) / besselI0 (beta);
                    c[(size_t) k][(size_t) t] = (float) (sinc (tau) * w); sum += sinc (tau) * w;
                }
                for (auto& v : c[(size_t) k]) v = (float) (v / sum);
            }
        }
        void reset() { h.fill (0.0f); pos = 0; last = 0.0f; }
        // push the newest sample; returns the peak of the sample kDelay back and of the stretch up to the next one. The
        // interpolated points are refined with a parabola through the largest one and its neighbours, which takes the
        // error of plain 4x measuring (up to half a dB near the top of the band) down to a few hundredths.
        float push (float x, bool interpolate) noexcept
        {
            h[(size_t) pos] = x; h[(size_t) (pos + kTaps)] = x;
            pos = (pos + 1) % kTaps;
            const float* o = h.data() + pos;   // oldest .. newest
            const float centre = o[kTaps / 2 - 1];
            if (! interpolate) return std::abs (centre);
            float v[6];
            v[0] = last; v[1] = centre; v[5] = o[kTaps / 2];
            for (int k = 0; k < 3; ++k)
            {
                const float* ck = c[(size_t) k].data();
                float a0 = 0.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;   // four running sums keep the loop vectorisable
                for (int t = 0; t < kTaps; t += 4) { a0 += ck[t] * o[t]; a1 += ck[t + 1] * o[t + 1]; a2 += ck[t + 2] * o[t + 2]; a3 += ck[t + 3] * o[t + 3]; }
                v[k + 2] = (a0 + a1) + (a2 + a3);
            }
            last = v[4];
            float p = 0.0f;
            for (int k = 1; k <= 4; ++k)
            {
                const float a = v[k - 1], b = v[k], d = v[k + 1];
                p = std::max (p, std::abs (b));
                if (std::abs (b) >= std::abs (a) && std::abs (b) >= std::abs (d))
                {
                    const float den = a - 2.0f * b + d;
                    if (std::abs (den) > 1.0e-12f)
                    {
                        const float off = std::clamp (0.5f * (a - d) / den, -0.5f, 0.5f);
                        p = std::max (p, std::abs (b - 0.25f * (a - d) * off));
                    }
                }
            }
            return p;
        }
        float last = 0.0f;
    };
    using TruePeakMeter = TruePeakT<64>;   // the output meter at the session rate, when nothing is oversampled
    using TruePeakGuard = TruePeakT<64>;   // the peak guard's detector
    using TruePeak = TruePeakT<12>;        // the detector, at 2x or more

    // one 2x halfband stage (129 taps, linear phase, delay 64 samples at the higher rate; flat to 0.47 of the lower
    // rate). Every other tap is zero, so upsampling is a pure delay for one phase and 64 taps for the other.
    struct Halfband
    {
        static constexpr int kTaps = 129, kCentre = 64, kOdd = 64;
        static const std::array<double, kTaps>& taps()
        {
            static const std::array<double, kTaps> h = []
            {
                std::array<double, kTaps> t {};
                double s = 0.0;
                for (int i = 0; i < kTaps; ++i)
                {
                    const int n = i - kCentre;
                    const double r = (double) n / kCentre;
                    t[(size_t) i] = (n % 2 == 0 && n != 0) ? 0.0 : 0.5 * sinc (n * 0.5) * besselI0 (8.0 * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (8.0);
                    s += t[(size_t) i];
                }
                for (auto& v : t) v /= s;
                return t;
            }();
            return h;
        }
        std::array<float, kOdd + 1> up {};   // the last 65 input samples (upsampling)
        std::array<float, kTaps> dn {};      // the last 129 samples at the higher rate (downsampling)
        int upPos = 0, dnPos = 0;
        void reset() { up.fill (0.0f); dn.fill (0.0f); upPos = dnPos = 0; }
        // one sample in, two out: y0 = x delayed 32, y1 = 2 * the odd taps
        void upsample (float x, float& y0, float& y1) noexcept
        {
            const auto& h = taps();
            up[(size_t) upPos] = x;
            upPos = (upPos + 1) % (kOdd + 1);
            // x[n - m] for m = 0 .. kOdd; the odd taps are symmetric (h[2m + 1] = h[2 (kOdd - 1 - m) + 1])
            int a = upPos - 1, b = upPos + 1;   // x[n], x[n - (kOdd - 1)]
            if (a < 0) a += kOdd + 1;
            if (b >= kOdd + 1) b -= kOdd + 1;
            double acc = 0.0;
            for (int m = 0; m < kOdd / 2; ++m)
            {
                acc += h[(size_t) (2 * m + 1)] * ((double) up[(size_t) a] + (double) up[(size_t) b]);
                if (--a < 0) a += kOdd + 1;
                if (++b == kOdd + 1) b = 0;
            }
            y1 = (float) (2.0 * acc);
            int c0 = upPos - 1 - kCentre / 2; if (c0 < 0) c0 += kOdd + 1;
            y0 = 2.0f * (float) h[kCentre] * up[(size_t) c0];
        }
        // two samples in, one out
        float downsample (float x0, float x1) noexcept
        {
            const auto& h = taps();
            dn[(size_t) dnPos] = x0; dnPos = (dnPos + 1) % kTaps;
            dn[(size_t) dnPos] = x1; dnPos = (dnPos + 1) % kTaps;
            // u[2n + 1 - k]: k and kTaps - 1 - k share a tap; only odd k (and the centre) are non-zero
            int a = dnPos - 2, b = dnPos + 1;   // k = 1 and k = kTaps - 2
            if (a < 0) a += kTaps;
            if (b >= kTaps) b -= kTaps;
            double acc = 0.0;
            for (int k = 1; k < kCentre; k += 2)
            {
                acc += h[(size_t) k] * ((double) dn[(size_t) a] + (double) dn[(size_t) b]);
                a -= 2; if (a < 0) a += kTaps;
                b += 2; if (b >= kTaps) b -= kTaps;
            }
            int c0 = dnPos - 1 - kCentre; if (c0 < 0) c0 += kTaps;
            return (float) (acc + h[kCentre] * dn[(size_t) c0]);
        }
    };

    // the last step back to the session rate: a sharper lowpass than the halfband (193 taps, flat to 0.45 of the session
    // rate, 80 dB down from 0.5), so nothing is left near Nyquist where the peaks between samples are hard to see
    struct FinalDecimator
    {
        static constexpr int kTaps = 193, kCentre = 96;
        static const std::array<double, kTaps>& taps()
        {
            static const std::array<double, kTaps> h = []
            {
                std::array<double, kTaps> t {};
                double s = 0.0;
                for (int i = 0; i < kTaps; ++i)
                {
                    const int n = i - kCentre;
                    const double r = (double) n / kCentre;
                    t[(size_t) i] = 2.0 * 0.2375 * sinc (2.0 * 0.2375 * n) * besselI0 (8.0 * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (8.0);
                    s += t[(size_t) i];
                }
                for (auto& v : t) v /= s;
                return t;
            }();
            return h;
        }
        std::array<float, kTaps> dn {};
        int pos = 0;
        void reset() { dn.fill (0.0f); pos = 0; }
        float downsample (float x0, float x1) noexcept
        {
            const auto& h = taps();
            dn[(size_t) pos] = x0; pos = (pos + 1) % kTaps;
            dn[(size_t) pos] = x1; pos = (pos + 1) % kTaps;
            // the taps are symmetric: fold the history around the centre
            int a = pos - 1, b = pos;   // newest, oldest
            if (a < 0) a += kTaps;
            double acc = 0.0;
            for (int k = 0; k < kCentre; ++k)
            {
                acc += h[(size_t) k] * ((double) dn[(size_t) a] + (double) dn[(size_t) b]);
                if (--a < 0) a += kTaps;
                if (++b == kTaps) b = 0;
            }
            return (float) (acc + h[kCentre] * dn[(size_t) a]);
        }
    };

    // the last word after oversampling: the filters back to the session rate can lift a peak a little, so a small
    // lookahead stage (1 ms ramp, 20 ms release, both channels together) catches what is left, measuring true peaks
    // with TRUE PEAK on and sample peaks otherwise. Its own gain moves are a fraction of a dB, so it adds no colour.
    struct PeakGuard
    {
        int L = 48, D = 80, size = 128, w = 0, t = 0, head = 0, tail = 0, boxPos = 0;
        std::array<std::vector<float>, 2> ring;
        std::vector<float> dqVal, box; std::vector<int> dqIdx;
        double sum = 0.0;
        float g = 1.0f, rc = 0.999f;
        std::array<TruePeakGuard, 2> det;
        std::array<float, 2> outTp {};   // the true peak of what came out, from the detector and the gain
        void prepare (double sr)
        {
            L = std::max (1, (int) std::lround (0.001 * sr));
            D = L + TruePeakGuard::kDelay;
            size = D + 8;
            for (auto& r : ring) r.assign ((size_t) size, 0.0f);
            dqVal.assign ((size_t) size, 1.0f); dqIdx.assign ((size_t) size, 0); box.assign ((size_t) L, 1.0f);
            rc = (float) std::exp (-1.0 / (0.02 * sr));
            reset();
        }
        void reset()
        {
            for (auto& r : ring) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& d : det) d.reset();
            std::fill (box.begin(), box.end(), 1.0f);
            sum = (double) L; boxPos = 0; head = tail = 0; w = t = 0; g = 1.0f;
        }
        int latency() const noexcept { return D; }
        // returns the most gain reduction it applied (dB)
        float process (float* const* io, int nc, int n, float T, bool truePeak) noexcept
        {
            float most = 1.0f;
            outTp = { 0.0f, 0.0f };
            for (int i = 0; i < n; ++i)
            {
                float gd = 1.0f;
                for (int c = 0; c < nc; ++c)
                {
                    ring[(size_t) c][(size_t) w] = io[c][i];
                    const float p = det[(size_t) c].push (io[c][i], truePeak);
                    if (p > T) gd = std::min (gd, T / p);
                    outTp[(size_t) c] = std::max (outTp[(size_t) c], p * g);
                }
                while (tail > head && dqVal[(size_t) ((tail - 1) % size)] >= gd) --tail;
                dqVal[(size_t) (tail % size)] = gd; dqIdx[(size_t) (tail % size)] = t; ++tail;
                while (dqIdx[(size_t) (head % size)] <= t - (L + 1)) ++head;
                if (head >= size) { head -= size; tail -= size; }
                const float hm = dqVal[(size_t) (head % size)];
                sum += (double) hm - (double) box[(size_t) boxPos];
                box[(size_t) boxPos] = hm;
                boxPos = (boxPos + 1) % L;
                if ((t & 4095) == 0) { double s2 = 0.0; for (float v : box) s2 += v; sum = s2; }
                const float boxed = std::min (1.0f, (float) (sum / L));
                g = boxed <= g ? boxed : boxed + (g - boxed) * rc;
                most = std::min (most, g);
                const int r = (w - D + size) % size;
                for (int c = 0; c < nc; ++c) io[c][i] = ring[(size_t) c][(size_t) r] * g;
                w = (w + 1) % size;
                if (++t > 1000000000)
                {
                    const int shift = t - 2 * size;
                    for (int k = head; k < tail; ++k) dqIdx[(size_t) (k % size)] -= shift;
                    t -= shift;
                }
            }
            return most < 1.0f ? -20.0f * std::log10 (most) : 0.0f;
        }
    };

    // ITU-R BS.1770 loudness
    struct Loudness
    {
        struct Biquad { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
            double run (double x) noexcept { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
        std::array<Biquad, 2> pre, rlb;
        int sub = 4800, subCount = 0, filled = 0, ring = 0;
        double subSum = 0.0;
        std::array<double, 30> subs {};   // the last 3 s in 100 ms pieces
        std::array<double, 1000> binSum {}; std::array<uint32_t, 1000> binCount {};
        std::atomic<float> momentary { -200.0f }, shortTerm { -200.0f }, integrated { -200.0f };
        std::atomic<bool> resetRequested { false };

        void prepare (double sr)
        {
            for (int c = 0; c < 2; ++c)
            {
                double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
                double K = std::tan (dsp::kPi * f0 / sr), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
                double a0 = 1.0 + K / Q + K * K;
                auto& p = pre[(size_t) c];
                p = {}; p.b0 = (Vh + Vb * K / Q + K * K) / a0; p.b1 = 2.0 * (K * K - Vh) / a0; p.b2 = (Vh - Vb * K / Q + K * K) / a0;
                p.a1 = 2.0 * (K * K - 1.0) / a0; p.a2 = (1.0 - K / Q + K * K) / a0;
                f0 = 38.13547087602444; Q = 0.5003270373238773; K = std::tan (dsp::kPi * f0 / sr);
                auto& r = rlb[(size_t) c];
                r = {}; r.b0 = 1.0; r.b1 = -2.0; r.b2 = 1.0;
                r.a1 = 2.0 * (K * K - 1.0) / (1.0 + K / Q + K * K); r.a2 = (1.0 - K / Q + K * K) / (1.0 + K / Q + K * K);
            }
            sub = std::max (1, (int) std::lround (sr * 0.1));
            clear();
        }
        void clear()
        {
            subCount = filled = ring = 0; subSum = 0.0; subs.fill (0.0); binSum.fill (0.0); binCount.fill (0);
            momentary = shortTerm = integrated = -200.0f;
        }
        static float lufs (double power) { return power > 1.0e-20 ? (float) (-0.691 + 10.0 * std::log10 (power)) : -200.0f; }
        void process (const float* l, const float* r, int n) noexcept
        {
            if (resetRequested.exchange (false)) clear();
            for (int i = 0; i < n; ++i)
            {
                const double a = rlb[0].run (pre[0].run (l[i]));
                double s = a * a;
                if (r != nullptr) { const double b = rlb[1].run (pre[1].run (r[i])); s += b * b; }
                subSum += s;
                if (++subCount < sub) continue;
                subs[(size_t) ring] = subSum / sub; ring = (ring + 1) % 30; filled = std::min (filled + 1, 30);
                subSum = 0.0; subCount = 0;
                double m = 0.0, st = 0.0;
                for (int k = 1; k <= std::min (filled, 4); ++k) m += subs[(size_t) ((ring - k + 30) % 30)];
                for (int k = 1; k <= filled; ++k) st += subs[(size_t) ((ring - k + 30) % 30)];
                if (filled >= 4)
                {
                    const double block = m / 4.0;
                    momentary = lufs (block);
                    const float lb = lufs (block);
                    if (lb > -70.0f)
                    {
                        const int bin = std::clamp ((int) ((lb + 70.0f) * 10.0f), 0, 999);
                        binSum[(size_t) bin] += block; ++binCount[(size_t) bin];
                        // integrated: the mean over the blocks above -70 LUFS, then again over those above that mean - 10 LU
                        double ps = 0.0; uint64_t pc = 0;
                        for (int b = 0; b < 1000; ++b) { ps += binSum[(size_t) b]; pc += binCount[(size_t) b]; }
                        const float gate = lufs (ps / (double) pc) - 10.0f;
                        double gs = 0.0; uint64_t gc = 0;
                        for (int b = std::max (0, (int) std::ceil ((gate + 70.0f) * 10.0f - 0.5f)); b < 1000; ++b) { gs += binSum[(size_t) b]; gc += binCount[(size_t) b]; }
                        if (gc > 0) integrated = lufs (gs / (double) gc);
                    }
                }
                else momentary = lufs (m / std::max (1, filled));
                shortTerm = lufs (st / std::max (1, filled));
            }
        }
    };
}

// one display frame (about 4 ms): the input peak after GAIN, the output peak, the most gain reduction (dB)
struct Frame { float in = 0.0f, out = 0.0f, gr = 0.0f; };

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }

    void prepare (double sr, int numChannels, int maxBlock)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        maxBlockSize = std::clamp (maxBlock, 1, 8192);
        // room for 8x
        const int maxL = (int) std::ceil (0.005 * sampleRate * 8.0);
        ringSize = maxL + detail::TruePeak::kDelay + 8 * 8;
        for (auto& c : ch)
        {
            c.ring.assign ((size_t) ringSize, 0.0f);
            c.dqVal.assign ((size_t) ringSize, 0.0f); c.dqIdx.assign ((size_t) ringSize, 0);
            c.box.assign ((size_t) ringSize, 1.0f);
            c.work.assign ((size_t) maxBlockSize * 8, 0.0f);
            c.base.assign ((size_t) maxBlockSize, 0.0f);
            c.grBase.assign ((size_t) maxBlockSize, 0.0f);
            c.dry.assign ((size_t) 4096 + (size_t) maxL / 8 + 128, 0.0f);
        }
        frames.resize ((size_t) (maxBlockSize / 16 + 4));
        loud.prepare (sampleRate);
        guard.prepare (sampleRate);
        cur = next;
        resetState();
        gainS.setTime (0.03, sampleRate); gainS.reset (dsp::dbToGain (cur.gainDb));
        ceilS.setTime (0.03, sampleRate); ceilS.reset (cur.ceilingDb); Tdb = cur.ceilingDb; T = dsp::dbToGain (Tdb);
        frameLen = std::max (16, (int) std::lround (sampleRate * 0.004));
        frameCount = 0; frame = {};
        for (auto& p : outPeak) p.store (0.0f);
        for (auto& p : outTruePeak) p.store (0.0f);
        grNow.store (0.0f);
    }

    // TRUE PEAK limiting runs at least 2x oversampled: the peaks between samples come from the limiter's own gain
    // changes as much as from the signal, and only a higher rate sees both
    static int factorFor (const Settings& s) noexcept { return std::max (s.truePeak ? 2 : 1, 1 << std::clamp (s.oversampling, 0, 3)); }
    int latency() const noexcept { return latencyFor (next); }
    int latencyFor (const Settings& s) const noexcept
    {
        const int f = factorFor (s);
        const int osDelay = f == 1 ? 0 : (f == 2 ? 80 : (f == 4 ? 112 : 128)) + guard.latency();
        return delayFor (f) / f + osDelay;
    }

    void process (float* const* io, int n) noexcept
    {
        const bool osChanged = factorFor (next) != factorFor (cur);
        cur = next;
        if (osChanged) resetState();
        nFrames = 0;
        if (n <= 0) return;
        if (n > maxBlockSize)   // keep within the prepared buffers
        {
            for (int s = 0; s < n; s += maxBlockSize)
            {
                const int m = std::min (maxBlockSize, n - s);
                float* p[2] = { io[0] + s, channels > 1 ? io[1] + s : nullptr };
                processBlock (p, m);
            }
            return;
        }
        processBlock (io, n);
    }

    // after process(): the display frames that completed in this block
    int framesReady() const noexcept { return nFrames; }
    const Frame& frameAt (int i) const noexcept { return frames[(size_t) i]; }

    std::array<std::atomic<float>, 2> outPeak {}, outTruePeak {};   // since the last read (linear)
    std::atomic<float> grNow { 0.0f };                                // the most gain reduction in the last block (dB)
    detail::Loudness loud;
    float osMarginDb = 0.05f;   // headroom the main stage keeps for the oversampling filters (twice this at 4x and 8x)

private:
    detail::PeakGuard guard;
    struct Channel
    {
        std::vector<float> ring, dqVal, box, work, base, grBase, dry;
        std::vector<int> dqIdx;
        int dqHead = 0, dqTail = 0;
        double boxSum = 0.0;
        int boxPos = 0;
        float slow = 0.0f, gr = 0.0f, dc1x = 0.0f, dc1y = 0.0f, ditherErr = 0.0f;
        detail::TruePeak tp;
        detail::TruePeakMeter outTp;
        std::array<detail::Halfband, 3> stages;
        detail::FinalDecimator last;
    };

    int delayFor (int f) const noexcept
    {
        const int maxL = (int) std::ceil (0.005 * sampleRate * f);
        const int d = maxL + detail::TruePeak::kDelay + 1;
        return ((d + f - 1) / f) * f;   // a whole number of session-rate samples
    }

    void resetState() noexcept
    {
        factor = factorFor (cur);
        D = delayFor (factor);
        L = -1;   // rebuilt on the first sample
        t = 0;
        for (auto& c : ch)
        {
            std::fill (c.ring.begin(), c.ring.end(), 0.0f);
            std::fill (c.dry.begin(), c.dry.end(), 0.0f);
            c.dqHead = c.dqTail = 0; c.boxSum = 0.0; c.boxPos = 0;
            c.slow = c.gr = 0.0f; c.dc1x = c.dc1y = 0.0f; c.ditherErr = 0.0f;
            c.tp.reset(); c.outTp.reset();
            for (auto& s : c.stages) s.reset();
            c.last.reset();
        }
        guard.reset();
        w = 0; dryPos = 0;
    }

    void setLookahead (int newL) noexcept
    {
        L = newL;
        for (auto& c : ch)
        {
            c.dqHead = c.dqTail = 0;
            const float g = dsp::dbToGain (-c.gr);
            for (int i = 0; i < std::max (1, L); ++i) c.box[(size_t) i] = g;
            c.boxSum = (double) g * std::max (1, L); c.boxPos = 0;
        }
    }

    void processBlock (float* const* io, int n) noexcept
    {
        const int nc = channels;
        const auto shape = styleShape (cur.style);
        const double fs = sampleRate * factor;
        const int wantL = std::clamp ((int) std::lround (cur.lookaheadMs * 0.001 * fs * shape.lookScale), 0, D - detail::TruePeak::kDelay - 1);
        if (wantL != L) setLookahead (wantL);
        const float aA = cur.attackS <= 0.0f ? 1.0f : (float) (1.0 - std::exp (-1.0 / (cur.attackS * fs)));
        const float aR = cur.releaseS <= 0.0f ? 1.0f : (float) (1.0 - std::exp (-1.0 / (cur.releaseS * fs)));
        const float fastBase = shape.fastReleaseMs * 0.001f * std::sqrt (std::max (0.01f, cur.releaseS) / 0.5f);
        const float kT = std::clamp (cur.linkTransients, 0.0f, 1.0f), kR = std::clamp (cur.linkRelease, 0.0f, 1.0f);
        const int lat = latencyFor (cur);
        const float gainTarget = dsp::dbToGain (cur.gainDb);

        // 1. input gain, DC filter; keep a delayed dry copy for AUDITION
        const float dcR = (float) std::exp (-2.0 * dsp::kPi * 5.0 / sampleRate);
        for (int i = 0; i < n; ++i)
        {
            const float g = gainS.next (gainTarget);
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                float x = io[c][i] * g;
                if (cur.dcFilter) { const float y = x - C.dc1x + dcR * C.dc1y; C.dc1x = x; C.dc1y = y; x = y; }
                C.base[(size_t) i] = x;
            }
        }
        // the display's input peak
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f; for (int c = 0; c < nc; ++c) a = std::max (a, std::abs (ch[(size_t) c].base[(size_t) i]));
            inPeakBase[(size_t) std::min (i, (int) inPeakBase.size() - 1)] = a;
        }

        if (cur.bypassed)
        {
            // the dry signal, delayed like the limited one so the latency holds
            const int ds = (int) ch[0].dry.size();
            for (int c = 0; c < nc; ++c)
                for (int i = 0; i < n; ++i)
                {
                    auto& C = ch[(size_t) c];
                    C.dry[(size_t) ((dryPos + i) % ds)] = io[c][i];
                    io[c][i] = C.dry[(size_t) ((dryPos + i - lat + 2 * ds) % ds)];
                }
            dryPos = (dryPos + n) % ds;
            return;
        }

        // 2. up to the processing rate
        for (int c = 0; c < nc; ++c)
        {
            auto& C = ch[(size_t) c];
            float* src = C.base.data();
            float* dst = C.work.data();
            int len = n;
            if (factor == 1) std::copy (src, src + n, dst);
            else
            {
                std::copy (src, src + n, dst);
                for (int s = 0; (1 << (s + 1)) <= factor; ++s)
                {
                    for (int i = len - 1; i >= 0; --i) tmp[(size_t) i] = dst[i];
                    for (int i = 0; i < len; ++i) C.stages[(size_t) s].upsample (tmp[(size_t) i], dst[2 * i], dst[2 * i + 1]);
                    len *= 2;
                }
            }
        }

        // 3. the limiter, sample by sample at the processing rate
        const int total = n * factor;
        const float ceilDbTarget = cur.ceilingDb;
        const float margin = dsp::dbToGain (-(factor == 1 ? 0.0f : (factor == 2 ? osMarginDb : 2.0f * osMarginDb)));
        float grMax = 0.0f;
        for (int c = 0; c < nc; ++c) std::fill (ch[(size_t) c].grBase.begin(), ch[(size_t) c].grBase.begin() + n, 0.0f);
        for (int i = 0; i < total; ++i)
        {
            if (i % factor == 0) { const float cd = ceilS.next (ceilDbTarget); if (std::abs (cd - Tdb) > 1.0e-6f) { Tdb = cd; T = dsp::dbToGain (cd); } }
            const float Tdet = T * margin;
            float req[2] = { 0.0f, 0.0f };
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                C.ring[(size_t) w] = C.work[(size_t) i];
                const float p = C.tp.push (C.ring[(size_t) ((w - (D - L - detail::TruePeak::kDelay) + ringSize) % ringSize)], cur.truePeak);
                req[c] = p > Tdet ? 20.0f * std::log10 (p / Tdet) : 0.0f;
            }
            if (nc == 2) { const float m = std::max (req[0], req[1]); for (int c = 0; c < 2; ++c) req[c] += kT * (m - req[c]); }
            float slowL[2] = { 0.0f, 0.0f };
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                const float target = shape.share * req[c];
                C.slow += (target - C.slow) * (target > C.slow ? aA : aR);
                slowL[c] = C.slow;
            }
            if (nc == 2) { const float m = std::max (slowL[0], slowL[1]); for (int c = 0; c < 2; ++c) slowL[c] += kR * (m - slowL[c]); }
            float gr[2] = { 0.0f, 0.0f };
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                const float demand = std::max (req[c], slowL[c]);
                const float gd = demand > 0.0f ? dsp::dbToGain (-demand) : 1.0f;
                // sliding minimum over L + 1 samples
                while (C.dqTail > C.dqHead && C.dqVal[(size_t) ((C.dqTail - 1) % ringSize)] >= gd) --C.dqTail;
                C.dqVal[(size_t) (C.dqTail % ringSize)] = gd; C.dqIdx[(size_t) (C.dqTail % ringSize)] = t; ++C.dqTail;
                while (C.dqIdx[(size_t) (C.dqHead % ringSize)] <= t - (L + 1)) ++C.dqHead;
                if (C.dqHead >= ringSize) { C.dqHead -= ringSize; C.dqTail -= ringSize; }
                const float hm = C.dqVal[(size_t) (C.dqHead % ringSize)];
                // moving average over L samples
                float boxed = hm;
                if (L > 0)
                {
                    C.boxSum += (double) hm - (double) C.box[(size_t) C.boxPos];
                    C.box[(size_t) C.boxPos] = hm;
                    C.boxPos = (C.boxPos + 1) % L;
                    boxed = (float) (C.boxSum / L);
                    if ((t & 4095) == 0) { double s = 0.0; for (int k = 0; k < L; ++k) s += C.box[(size_t) k]; C.boxSum = s; }
                    boxed = std::min (boxed, 1.0f);
                }
                const float grBox = boxed < 0.999999f ? -20.0f * std::log10 (std::max (boxed, 1.0e-6f)) : 0.0f;
                // recovery: the transient release, slower while the leveling stage holds gain down
                const float rel = fastBase * (1.0f + shape.programDependence * std::min (1.0f, slowL[c] / 3.0f));
                const float rc = std::max (0.0f, 1.0f - 1.0f / (std::max (0.0005f, rel) * (float) fs));
                C.gr = grBox >= C.gr ? grBox : grBox + (C.gr - grBox) * rc;
                gr[c] = C.gr;
            }
            if (nc == 2) { const float m = std::max (gr[0], gr[1]); for (int c = 0; c < 2; ++c) gr[c] += kR * (m - gr[c]); }
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                const float x = C.ring[(size_t) ((w - D + ringSize) % ringSize)];
                C.work[(size_t) i] = gr[c] > 0.0f ? x * dsp::dbToGain (-gr[c]) : x;
                auto& gb = C.grBase[(size_t) (i / factor)];
                gb = std::max (gb, gr[c]);
                grMax = std::max (grMax, gr[c]);
            }
            w = (w + 1) % ringSize;
            ++t;
            if (t > 1000000000) { rebaseTime(); }
        }
        grNow.store (grMax);

        // 4. back to the session rate
        for (int c = 0; c < nc; ++c)
        {
            auto& C = ch[(size_t) c];
            float* buf = C.work.data();
            int len = total;
            for (int s = 2; s >= 0; --s)
            {
                if ((1 << (s + 1)) > factor) continue;
                if (s == 0) for (int i = 0; i < len / 2; ++i) buf[i] = C.last.downsample (buf[2 * i], buf[2 * i + 1]);
                else for (int i = 0; i < len / 2; ++i) buf[i] = C.stages[(size_t) s].downsample (buf[2 * i], buf[2 * i + 1]);
                len /= 2;
            }
        }

        // the peak guard, after the filters
        if (factor > 1)
        {
            float* g[2] = { ch[0].work.data(), ch[1].work.data() };
            const float extra = guard.process (g, nc, n, cur.truePeak ? T * 0.99655f : T, cur.truePeak);   // 0.03 dB to spare for true peaks
            grNow.store (std::max (grNow.load(), extra));
        }

        // 5. meters, monitoring, dither
        const float unity = cur.unityGain ? dsp::dbToGain (-cur.gainDb) : 1.0f;
        const int bits = cur.dither == Dither16 || cur.dither == Dither16Shaped ? 16 : (cur.dither == Dither20 ? 20 : 24);
        const float lsb = std::ldexp (1.0f, -(bits - 1));
        for (int c = 0; c < nc; ++c)
        {
            auto& C = ch[(size_t) c];
            float pk = 0.0f, tpk = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                float y = C.work[(size_t) i];
                if (cur.dither != DitherOff && ! cur.audition)
                {
                    const float d = (ditherNoise.next() + ditherNoise.next()) * 0.5f;   // triangular, +-1 LSB
                    const float v = cur.dither == Dither16Shaped ? y - C.ditherErr : y;
                    const float q = lsb * std::round (v / lsb + d);
                    C.ditherErr = q - v;
                    y = q;
                }
                C.work[(size_t) i] = y;
                pk = std::max (pk, std::abs (y));
                if (factor == 1) tpk = std::max (tpk, C.outTp.push (y, true));
            }
            if (factor > 1) tpk = std::max (pk, guard.outTp[(size_t) c]);
            storeMax (outPeak[(size_t) c], pk);
            storeMax (outTruePeak[(size_t) c], tpk);
        }
        loud.process (ch[0].work.data(), nc > 1 ? ch[1].work.data() : nullptr, n);
        // display frames
        for (int i = 0; i < n; ++i)
        {
            float o = 0.0f, g = 0.0f;
            for (int c = 0; c < nc; ++c) { o = std::max (o, std::abs (ch[(size_t) c].work[(size_t) i])); g = std::max (g, ch[(size_t) c].grBase[(size_t) i]); }
            frame.in = std::max (frame.in, inPeakBase[(size_t) std::min (i, (int) inPeakBase.size() - 1)]);
            frame.out = std::max (frame.out, o); frame.gr = std::max (frame.gr, g);
            if (++frameCount >= frameLen)
            {
                if (nFrames < (int) frames.size()) frames[(size_t) nFrames++] = frame;
                frame = {}; frameCount = 0;
            }
        }
        // write out: AUDITION plays what the limiter took away; UNITY GAIN undoes GAIN for listening
        for (int c = 0; c < nc; ++c)
        {
            auto& C = ch[(size_t) c];
            for (int i = 0; i < n; ++i)
            {
                const int ds = (int) C.dry.size();
                C.dry[(size_t) ((dryPos + i) % ds)] = C.base[(size_t) i];
                const float dryDelayed = C.dry[(size_t) ((dryPos + i - lat + 2 * ds) % ds)];
                const float y = cur.audition ? dryDelayed - C.work[(size_t) i] : C.work[(size_t) i];
                io[c][i] = y * unity;
            }
        }
        dryPos = (dryPos + n) % (int) ch[0].dry.size();
    }

    void rebaseTime() noexcept
    {
        const int shift = t - 2 * ringSize;
        for (auto& C : ch) for (int k = C.dqHead; k < C.dqTail; ++k) C.dqIdx[(size_t) (k % ringSize)] -= shift;
        t -= shift;
    }

    static void storeMax (std::atomic<float>& a, float v) noexcept
    {
        float c = a.load (std::memory_order_relaxed);
        while (v > c && ! a.compare_exchange_weak (c, v, std::memory_order_relaxed)) {}
    }

    Settings next, cur;
    double sampleRate = 48000.0;
    int channels = 2, maxBlockSize = 512, factor = 1, D = 8, L = -1, ringSize = 64, w = 0, t = 0, dryPos = 0;
    std::array<Channel, 2> ch;
    std::array<float, 8192 * 8> tmp {};
    std::array<float, 8192> inPeakBase {};
    std::vector<Frame> frames;
    int nFrames = 0, frameLen = 192, frameCount = 0;
    Frame frame;
    dsp::Smooth gainS, ceilS;
    float Tdb = 0.0f, T = 1.0f;
    dsp::Noise ditherNoise { 0x2545f491u };
};
} // namespace excla::limiter
