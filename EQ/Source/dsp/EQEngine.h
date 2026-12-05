// EXCLA EQ engine: a six band zero-latency parametric equalizer in the spirit of the FabFilter Pro-Q 4.
//
// Every band is a cascade of up to eight biquads (bilinear transform, pre-warped). Shapes: BELL (peaking, gain and Q),
// LOW / HIGH SHELF (Butterworth shelves of the chosen slope, 6 to 96 dB/oct), LOW / HIGH CUT (Butterworth of the
// chosen slope; Q above 1 adds resonance at the corner), NOTCH, BAND PASS (steeper slopes cascade it) and TILT SHELF
// (a shelf pivoting around the frequency: half the gain down below, half up above). Each band can work on both
// channels, the mid or the side, or one channel only.
// GAIN SCALE scales every band's gain (0..200 %); AUTO GAIN offsets the level change of the curve (its average over a
// pink spectrum); SOLO plays the selected band's region alone (a band pass at its frequency and Q). Parameter moves are
// smoothed and the coefficients refreshed every 32 samples, so automation does not click.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>
#include <atomic>
#include <complex>
#include <vector>
#include <algorithm>

namespace excla::eq
{
inline constexpr int kBands = 6, kMaxSections = 8;
enum Type { Bell = 0, LowShelf, HighShelf, LowCut, HighCut, Notch, BandPass, TiltShelf, kNumTypes };
enum Place { Stereo = 0, Mid, Side, Left, Right };
inline constexpr int kSlopes[] = { 6, 12, 18, 24, 36, 48, 72, 96 };
inline constexpr int kNumSlopes = 8;
inline bool hasGain (int t) noexcept { return t == Bell || t == LowShelf || t == HighShelf || t == TiltShelf; }
inline bool hasSlope (int t) noexcept { return t == LowShelf || t == HighShelf || t == LowCut || t == HighCut || t == BandPass || t == TiltShelf; }

struct Band
{
    bool on = true;
    int type = Bell;
    float freq = 1000.0f, gain = 0.0f, q = 1.0f;
    int slope = 1;      // index into kSlopes
    int place = Stereo;
};

struct Settings
{
    std::array<Band, kBands> bands;
    float outDb = 0.0f;
    float scale = 100.0f;   // %
    bool autoGain = false;
    int solo = -1;          // a band to hear alone
    bool bypassed = false;
};

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    std::complex<double> at (double w) const noexcept
    {
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
    }
};

// a band's sections for a sample rate
struct Design
{
    std::array<Biquad, kMaxSections> s;
    int n = 0;
    double gain = 1.0;   // a plain gain (the tilt's offset)
    double magDb (double hz, double sr) const noexcept
    {
        const double w = 2.0 * dsp::kPi * hz / sr;
        double m = gain;
        for (int i = 0; i < n; ++i) m *= std::abs (s[(size_t) i].at (w));
        return 20.0 * std::log10 (std::max (1.0e-12, m));
    }
};

namespace detail
{
    inline Biquad norm (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        Biquad q; q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = a1 / a0; q.a2 = a2 / a0; return q;
    }
    // RBJ cookbook second-order sections
    inline Biquad peak (double w, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), c = std::cos (w), al = std::sin (w) / (2.0 * q);
        return norm (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    inline Biquad lowShelf2 (double w, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), c = std::cos (w), al = std::sin (w) / (2.0 * q), r = 2 * std::sqrt (A) * al;
        return norm (A * ((A + 1) - (A - 1) * c + r), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - r),
                     (A + 1) + (A - 1) * c + r, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - r);
    }
    inline Biquad highShelf2 (double w, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), c = std::cos (w), al = std::sin (w) / (2.0 * q), r = 2 * std::sqrt (A) * al;
        return norm (A * ((A + 1) + (A - 1) * c + r), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - r),
                     (A + 1) - (A - 1) * c + r, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - r);
    }
    inline Biquad lp2 (double w, double q) { const double c = std::cos (w), al = std::sin (w) / (2 * q); return norm ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al); }
    inline Biquad hp2 (double w, double q) { const double c = std::cos (w), al = std::sin (w) / (2 * q); return norm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al); }
    inline Biquad bp2 (double w, double q) { const double c = std::cos (w), al = std::sin (w) / (2 * q); return norm (al, 0, -al, 1 + al, -2 * c, 1 - al); }
    inline Biquad notch2 (double w, double q) { const double c = std::cos (w), al = std::sin (w) / (2 * q); return norm (1, -2 * c, 1, 1 + al, -2 * c, 1 - al); }
    // first-order sections (bilinear, K = tan (w / 2))
    inline Biquad lp1 (double w) { const double K = std::tan (w / 2); return norm (K, K, 0, 1 + K, K - 1, 0); }
    inline Biquad hp1 (double w) { const double K = std::tan (w / 2); return norm (1, -1, 0, 1 + K, K - 1, 0); }
    inline Biquad highShelf1 (double w, double db)
    {
        const double V = std::pow (10.0, db / 20.0), K = std::tan (w / 2) * std::sqrt (V);   // the half-gain point lands on w
        return norm (V + K, K - V, 0, 1 + K, K - 1, 0);
    }
    inline Biquad lowShelf1 (double w, double db)
    {
        const double V = std::pow (10.0, db / 20.0), K = std::tan (w / 2), r = std::sqrt (V);
        return norm (1 + K * r, K * r - 1, 0, 1 + K / r, K / r - 1, 0);
    }
}

// the Q of a Butterworth filter's k-th pole pair (order 2 .. 16), lowest first
inline double butterworthQ (int order, int k) { return 1.0 / (2.0 * std::cos ((2.0 * k + 1.0 + (order % 2)) * dsp::kPi / (2.0 * order))); }

// the sections for a band (gain already scaled)
inline Design design (const Band& b, double sr)
{
    using namespace detail;
    Design d;
    const double nyq = 0.5 * sr;
    const double f = std::clamp ((double) b.freq, 5.0, nyq * 0.98);
    const double w = 2.0 * dsp::kPi * f / sr, q = std::clamp ((double) b.q, 0.025, 40.0), g = b.gain;
    const int slope = kSlopes[std::clamp (b.slope, 0, kNumSlopes - 1)];
    auto add = [&d] (const Biquad& s) { if (d.n < kMaxSections) d.s[(size_t) d.n++] = s; };
    switch (b.type)
    {
        case Bell: add (peak (w, q, g)); break;
        case LowShelf:
        case HighShelf:
        case TiltShelf:
        {
            // a Butterworth shelf of order slope / 6 (Holters / Zolzer): second-order shelves with the Butterworth pole Qs
            // sharing the gain, plus a first-order shelf when the order is odd. Every section is centred on the frequency,
            // so the curve passes half the gain there whatever the slope. Q 1 is the smooth shape; more adds a bump.
            const bool low = b.type == LowShelf;
            const int order = slope / 6;
            for (int k = 0; k < order / 2; ++k)
            {
                double qk = butterworthQ (order, k);
                if (k == 0) qk *= q;
                const double sg = g * 2.0 / order;
                add (low ? lowShelf2 (w, qk, sg) : highShelf2 (w, qk, sg));
            }
            if (order % 2 == 1) add (low ? lowShelf1 (w, g / order) : highShelf1 (w, g / order));
            if (b.type == TiltShelf) d.gain = std::pow (10.0, -g / 40.0);   // the tilt: a high shelf moved down by half its gain
            break;
        }
        case LowCut:
        case HighCut:
        {
            const int order = slope / 6;
            const bool hp = b.type == LowCut;
            // Butterworth of the slope's order; Q 1 is the flat Butterworth, more adds a resonant peak at the corner
            for (int k = 0; k < order / 2; ++k)
            {
                double qk = butterworthQ (order, k);
                if (k == 0) qk *= q;
                add (hp ? hp2 (w, qk) : lp2 (w, qk));
            }
            if (order % 2 == 1) add (hp ? hp1 (w) : lp1 (w));
            break;
        }
        case Notch: add (notch2 (w, q)); break;
        case BandPass:
        {
            const int k = std::max (1, slope / 12);
            for (int i = 0; i < k; ++i) add (bp2 (w, q * std::sqrt ((double) k)));
            break;
        }
        default: break;
    }
    return d;
}

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }

    void prepare (double sr, int numChannels)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        cur = next;
        for (int b = 0; b < kBands; ++b) { sm[(size_t) b] = target (b); for (auto& st : state[(size_t) b]) st = {}; }
        for (int b = 0; b < kBands; ++b) designs[(size_t) b] = design (sm[(size_t) b], sampleRate);
        soloState = {};
        autoOn = cur.autoGain; autoDb = cur.autoGain ? autoGainDb() : 0.0f;
        outS.setTime (0.03, sampleRate); outS.reset (dsp::dbToGain (cur.outDb + autoDb));
        peak.store (0.0f);
    }

    void process (float* const* io, int n) noexcept
    {
        cur = next;
        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        const float aS = (float) (1.0 - std::exp (-32.0 / (0.03 * sampleRate)));
        float pk = 0.0f;
        for (int start = 0; start < n; start += 32)
        {
            const int m = std::min (32, n - start);
            // smooth the parameters and refresh the coefficients
            bool moved = false;
            for (int b = 0; b < kBands; ++b)
            {
                const auto t = target (b);
                auto& s = sm[(size_t) b];
                bool bandMoved = false;
                if (s.type != t.type || s.slope != t.slope) { s = t; for (auto& st : state[(size_t) b]) st = {}; bandMoved = true; }
                else
                {
                    const float lf = std::log (s.freq), lt = std::log (t.freq), lq = std::log (s.q), lqt = std::log (t.q);
                    if (std::abs (lf - lt) > 1.0e-4f || std::abs (s.gain - t.gain) > 1.0e-3f || std::abs (lq - lqt) > 1.0e-4f)
                    {
                        s.freq = std::exp (lf + aS * (lt - lf)); s.gain += aS * (t.gain - s.gain); s.q = std::exp (lq + aS * (lqt - lq));
                        bandMoved = true;
                    }
                    else if (std::abs (s.freq - t.freq) > 0.0f || std::abs (s.gain - t.gain) > 0.0f || std::abs (s.q - t.q) > 0.0f) { s.freq = t.freq; s.gain = t.gain; s.q = t.q; bandMoved = true; }
                    if (s.on != t.on) bandMoved = true;
                    s.on = t.on; s.place = t.place;
                }
                if (bandMoved) designs[(size_t) b] = design (s, sampleRate);
                moved = moved || bandMoved;
            }
            if (moved || cur.autoGain != autoOn) { autoOn = cur.autoGain; autoDb = cur.autoGain ? autoGainDb() : 0.0f; }
            const float outT = dsp::dbToGain (cur.outDb + (cur.autoGain ? autoDb : 0.0f));
            const bool solo = cur.solo >= 0 && cur.solo < kBands;
            if (solo)
            {
                const auto& sb = sm[(size_t) cur.solo];
                soloDesign = detail::bp2 (2.0 * dsp::kPi * std::clamp ((double) sb.freq, 5.0, sampleRate * 0.49) / sampleRate, std::clamp ((double) sb.q, 0.2, 40.0));
            }
            for (int i = start; i < start + m; ++i)
            {
                double l = L[i], r = R != nullptr ? R[i] : L[i];
                if (! cur.bypassed)
                {
                    if (solo) { l = run (soloDesign, soloState[0], l); if (channels > 1) r = run (soloDesign, soloState[1], r); }
                    else
                        for (int b = 0; b < kBands; ++b)
                        {
                            const auto& s = sm[(size_t) b];
                            if (! s.on) continue;
                            const auto& d = designs[(size_t) b];
                            auto& st = state[(size_t) b];
                            switch (channels > 1 ? s.place : (s.place == Side || s.place == Right ? -1 : Stereo))
                            {
                                case Stereo: l = cascade (d, st[0], l); if (channels > 1) r = cascade (d, st[1], r); break;
                                case Left: l = cascade (d, st[0], l); break;
                                case Right: r = cascade (d, st[1], r); break;
                                case Mid: { double mid = 0.5 * (l + r); const double side = 0.5 * (l - r); mid = cascade (d, st[0], mid); l = mid + side; r = mid - side; break; }
                                case Side: { const double mid = 0.5 * (l + r); double side = 0.5 * (l - r); side = cascade (d, st[1], side); l = mid + side; r = mid - side; break; }
                                default: break;
                            }
                        }
                    const double g = outS.next (outT);
                    l *= g; r *= g;
                }
                L[i] = (float) l; if (R != nullptr) R[i] = channels > 1 ? (float) r : (float) l;
                pk = std::max (pk, std::max (std::abs ((float) l), channels > 1 ? std::abs ((float) r) : 0.0f));
            }
        }
        peak.store (pk);
        autoGainShown.store (cur.autoGain ? autoDb : 0.0f);
    }

    std::atomic<float> peak { 0.0f }, autoGainShown { 0.0f };

    // the band as it sounds (gain scaled), for the display
    static Band scaledBand (const Settings& s, int b)
    {
        Band x = s.bands[(size_t) b];
        x.gain = hasGain (x.type) ? x.gain * std::clamp (s.scale, 0.0f, 200.0f) / 100.0f : 0.0f;
        x.freq = std::clamp (x.freq, 10.0f, 30000.0f); x.q = std::clamp (x.q, 0.025f, 40.0f);
        return x;
    }
    // AUTO GAIN: minus the curve's average gain over a pink spectrum (equal weight per octave, 20 Hz .. 20 kHz)
    static float autoGainFor (const Settings& s, double sr)
    {
        std::array<Design, kBands> ds;
        for (int b = 0; b < kBands; ++b) ds[(size_t) b] = design (scaledBand (s, b), sr);
        double sum = 0.0; int cnt = 0;
        for (int i = 0; i < 64; ++i)
        {
            const double hz = 20.0 * std::pow (1000.0, (double) i / 63.0);
            if (hz >= sr * 0.49) break;
            double db = 0.0;
            for (int b = 0; b < kBands; ++b) if (s.bands[(size_t) b].on) db += ds[(size_t) b].magDb (hz, sr);
            sum += std::pow (10.0, db / 10.0); ++cnt;
        }
        return cnt > 0 ? (float) std::clamp (-10.0 * std::log10 (sum / cnt), -24.0, 24.0) : 0.0f;
    }

private:
    struct State { double z1 = 0.0, z2 = 0.0; };
    using Chain = std::array<State, kMaxSections>;

    Band target (int b) const { return scaledBand (cur, b); }
    float autoGainDb() const
    {
        Settings tmp = cur;
        for (int b = 0; b < kBands; ++b) { tmp.bands[(size_t) b] = sm[(size_t) b]; }
        tmp.scale = 100.0f;   // sm is already scaled
        return autoGainFor (tmp, sampleRate);
    }
    static double run (const Biquad& q, State& s, double x) noexcept
    {
        const double y = q.b0 * x + s.z1;
        s.z1 = q.b1 * x - q.a1 * y + s.z2;
        s.z2 = q.b2 * x - q.a2 * y;
        return y;
    }
    static double cascade (const Design& d, Chain& c, double x) noexcept
    {
        for (int i = 0; i < d.n; ++i) x = run (d.s[(size_t) i], c[(size_t) i], x);
        return x * d.gain;
    }

    Settings next, cur;
    double sampleRate = 48000.0;
    int channels = 2;
    bool autoOn = false;
    float autoDb = 0.0f;
    std::array<Band, kBands> sm;
    std::array<Design, kBands> designs;
    std::array<std::array<Chain, 2>, kBands> state {};
    Biquad soloDesign;
    std::array<State, 2> soloState {};
    dsp::Smooth outS;
};

// EQ SKETCH: moves the gains of the bands that are on and have a gain so the curve follows the target points (Hz, dB),
// by coordinate descent on the squared error in dB; frequencies, Q and shapes stay as they are.
inline void fitGains (Settings& s, const std::vector<std::pair<double, float>>& target, double sr, int rounds = 40)
{
    std::vector<int> bands;
    for (int b = 0; b < kBands; ++b) if (s.bands[(size_t) b].on && hasGain (s.bands[(size_t) b].type)) bands.push_back (b);
    if (bands.empty() || target.empty()) return;
    const float scale = std::max (0.01f, s.scale / 100.0f);
    auto hzOf = [sr] (double hz) { return std::min (hz, sr * 0.4995); };
    // the bands that are not moved (cuts, notches ...) are summed once
    std::vector<double> fixed (target.size(), 0.0);
    for (int b = 0; b < kBands; ++b)
        if (s.bands[(size_t) b].on && std::find (bands.begin(), bands.end(), b) == bands.end())
        {
            const auto d = design (Engine::scaledBand (s, b), sr);
            for (size_t j = 0; j < target.size(); ++j) fixed[j] += d.magDb (hzOf (target[j].first), sr);
        }
    // each band's reach: its shape at +6 dB, per dB
    std::vector<std::vector<double>> reach (bands.size());
    for (size_t k = 0; k < bands.size(); ++k)
    {
        auto x = Engine::scaledBand (s, bands[k]); x.gain = 6.0f;
        const auto d = design (x, sr);
        for (const auto& t : target) reach[k].push_back (std::abs (d.magDb (hzOf (t.first), sr)) / 6.0);
    }
    // coordinate descent: one band at a time takes the least-squares step for the error that is left
    std::vector<double> total (fixed);
    std::vector<std::vector<double>> part (bands.size(), std::vector<double> (target.size(), 0.0));
    auto contribution = [&] (size_t k)
    {
        const auto d = design (Engine::scaledBand (s, bands[k]), sr);
        for (size_t j = 0; j < target.size(); ++j)
        {
            const double v = d.magDb (hzOf (target[j].first), sr);
            total[j] += v - part[k][j];
            part[k][j] = v;
        }
    };
    for (size_t k = 0; k < bands.size(); ++k) contribution (k);
    for (int it = 0; it < rounds; ++it)
        for (size_t k = 0; k < bands.size(); ++k)
        {
            double num = 0.0, den = 0.0;
            for (size_t j = 0; j < target.size(); ++j) { num += reach[k][j] * (target[j].second - total[j]); den += reach[k][j] * reach[k][j]; }
            if (den < 1.0e-3) continue;
            auto& g = s.bands[(size_t) bands[k]].gain;
            g = std::clamp (g + 0.9f * (float) (num / den) / scale, -30.0f, 30.0f);
            contribution (k);
        }
}
} // namespace excla::eq
