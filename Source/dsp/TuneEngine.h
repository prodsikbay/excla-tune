// EXCLA TUNE — real-time pitch correction engine.
// Pure C++17, no framework dependencies, so it can be unit-tested offline.
//
// Signal flow (per sample):
//   input -> mono sum -> PitchDetector (decimated YIN + full-rate refinement, every hop)
//         -> Controller (note choice, speed, note transition, tolerance, vibrato, MIDI target) -> shift in semitones
//         -> SpliceShifter (variable-rate read from a delay line, pitch-synchronous splices) per channel
//         -> FormantCorrector (LPC cross-synthesis: output excitation re-coloured with the input's spectral envelope)
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace excla
{

inline constexpr double kPi = 3.14159265358979323846;

enum class NoteStatus : uint8_t { Legal = 0, Illegal = 1, Bypass = 2 };

struct TuneSettings
{
    float speedMs          = 15.0f;   // 0.1 .. 800
    float noteTransitionMs = 120.0f;  // 0.1 .. 800
    float toleranceCents   = 0.0f;    // 0 = off, up to 40
    float toleranceTimeMs  = 0.0f;    // 0 = off, up to 300
    float correction       = 1.0f;    // 0 .. 1
    bool  vibratoOn        = false;
    float vibratoDepth     = 1.0f;    // 0 .. 2
    bool  formantOn        = true;
    float formantAmount    = 1.0f;    // 0 .. 1
    float referenceHz      = 440.0f;
    float minHz            = 60.0f;
    float maxHz            = 1100.0f;
    int   midiTargetNote   = -1;      // >= 0 when a MIDI note sets the target pitch
    std::array<NoteStatus, 128> notes {};
};

struct TuneMeters
{
    bool  voiced        = false;
    float detectedMidi  = 0.0f;   // fractional MIDI note of the input
    int   targetNote    = -1;     // note being corrected to (-1 none)
    bool  bypassed      = false;  // target note is set to bypass
    float inputCents    = 0.0f;   // input deviation from target, cents
    float outputCents   = 0.0f;   // output deviation from target, cents
    float shiftSemis    = 0.0f;   // correction currently applied
};

//==============================================================================
namespace detail
{
    inline float midiFromHz (double hz, double ref) { return (float) (69.0 + 12.0 * std::log2 (hz / ref)); }

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

        void setLowpass (double sr, double fc, double q)
        {
            const double w = 2.0 * kPi * fc / sr, c = std::cos (w), s = std::sin (w), alpha = s / (2.0 * q);
            const double a0 = 1.0 + alpha;
            b0 = (1.0 - c) * 0.5 / a0; b1 = (1.0 - c) / a0; b2 = b0;
            a1 = -2.0 * c / a0;        a2 = (1.0 - alpha) / a0;
        }
        double process (double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() { z1 = z2 = 0; }
    };
}

//==============================================================================
// Pitch detector: anti-aliased decimation to ~11-12 kHz, YIN on the decimated
// signal for robustness and speed, then a full-rate refinement for precision.
class PitchDetector
{
public:
    struct Result { bool voiced = false; double periodSamples = 0.0; double hz = 0.0; float clarity = 0.0f; };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        decim = std::max (1, (int) std::lround (sr / 11025.0));
        srD = sr / decim;
        lp1.setLowpass (sr, 2000.0, 0.5412);
        lp2.setLowpass (sr, 2000.0, 1.3066);
        hopD = 24;
        envDecay = std::exp (-1.0 / (0.01 * srD));
        dBuf.assign (kDBuf, 0.0f);
        fBuf.assign (kFBuf, 0.0f);
        diff.assign (kMaxLag + 2, 0.0f);
        cmnd.assign (kMaxLag + 2, 1.0f);
        frame.assign (2 * kMaxLag + 4, 0.0f);
        reset();
    }

    void reset()
    {
        lp1.reset(); lp2.reset();
        std::fill (dBuf.begin(), dBuf.end(), 0.0f);
        std::fill (fBuf.begin(), fBuf.end(), 0.0f);
        dWrite = fWrite = 0; decimPhase = 0; hopCount = 0;
        result = {}; lastVoicedPeriod = 0.0; unvoicedRun = 0;
        env = 0.0; loudCount = 0; quietCount = 0; wasVoiced = false;
    }

    void setRange (float minHz, float maxHz) { fMin = std::max (40.0f, minHz); fMax = std::min (2000.0f, std::max (fMin * 2.0f, maxHz)); }

    int hopSamples() const { return hopD * decim; }

    // returns true when a new analysis result is ready
    bool push (float x)
    {
        fBuf[(size_t) (fWrite++ & (kFBuf - 1))] = x;
        const double y = lp2.process (lp1.process (x));
        if (++decimPhase < decim) return false;
        decimPhase = 0;
        dBuf[(size_t) (dWrite++ & (kDBuf - 1))] = (float) y;

        // onset tracking: lets the first estimate of a phrase use a shorter window
        env = std::max (std::abs (y), env * envDecay);
        if (env > 1.4e-3) { ++loudCount; quietCount = 0; }
        else if (++quietCount > (int) (0.03 * srD)) loudCount = 0;
        if (++hopCount < hopD) return false;
        hopCount = 0;
        analyse();
        return true;
    }

    const Result& getResult() const { return result; }

private:
    static constexpr int kDBuf = 4096, kFBuf = 16384, kMaxLag = 600;

    void analyse()
    {
        const int tauMin = std::max (2, (int) std::floor (srD / fMax) - 1);
        const int fullTauMax = std::min (kMaxLag, (int) std::ceil (srD / fMin) + 2);
        const int tauMax = std::min (fullTauMax, (int) (std::min<int64_t> (loudCount, 1 << 20) - 1) / 2);
        if (tauMax < tauMin + 6) { if (! wasVoiced) result = {}; return; }
        const int W = tauMax;
        const int N = W + tauMax + 1;
        if (dWrite < N) { result = {}; return; }

        double energy = 0.0;
        for (int i = 0; i < N; ++i)
        {
            frame[(size_t) i] = dBuf[(size_t) ((dWrite - N + i) & (kDBuf - 1))];
            if (i >= N - W) energy += (double) frame[(size_t) i] * frame[(size_t) i];
        }
        const double rms = std::sqrt (energy / W);

        // YIN difference + cumulative mean normalised difference
        double running = 0.0;
        cmnd[0] = 1.0f;
        const float* f = frame.data();
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double d = 0.0;
            for (int j = 0; j < W; ++j) { const float e = f[j] - f[j + tau]; d += (double) e * e; }
            diff[(size_t) tau] = (float) d;
            running += d;
            cmnd[(size_t) tau] = running > 0.0 ? (float) (d * tau / running) : 1.0f;
        }

        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (cmnd[(size_t) tau] < kThreshold)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau]) ++tau;
                best = tau; break;
            }
        }
        float clarityVal = 0.0f;
        if (best < 0)
        {
            float mn = 10.0f;
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (cmnd[(size_t) tau] < mn) { mn = cmnd[(size_t) tau]; best = tau; }
            if (mn > kWeakThreshold || (! wasVoiced && mn > kThreshold * 1.6f)) best = -1;
        }

        // octave-down guard: prefer the previous period if the halved lag is also a good dip
        if (best > 0 && lastVoicedPeriod > 0.0)
        {
            const double prevLagD = lastVoicedPeriod / decim;
            const int half = (int) std::lround (best * 0.5);
            if (std::abs (best - 2.0 * prevLagD) < 0.06 * best && half >= tauMin && cmnd[(size_t) half] < kWeakThreshold)
            {
                int h = half;
                while (h + 1 < tauMax && cmnd[(size_t) h + 1] < cmnd[(size_t) h]) ++h;
                while (h - 1 > tauMin && cmnd[(size_t) h - 1] < cmnd[(size_t) h]) --h;
                best = h;
            }
        }

        const bool loud = rms > 1.0e-3; // about -60 dBFS
        if (best > 0 && loud)
        {
            clarityVal = 1.0f - cmnd[(size_t) best];
            // parabolic interpolation on the difference function
            double t = best;
            if (best > 1 && best < tauMax)
            {
                const double a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
                const double den = a - 2.0 * b + c;
                if (std::abs (den) > 1e-12) t += 0.5 * (a - c) / den;
            }
            const double periodFull = refine (t * decim);
            result.voiced = true;
            result.periodSamples = periodFull;
            result.hz = sr / periodFull;
            result.clarity = clarityVal;
            lastVoicedPeriod = periodFull;
            wasVoiced = true;
            unvoicedRun = 0;
        }
        else
        {
            // keep the last pitch through a single dropped frame
            if (wasVoiced && ++unvoicedRun < 2) return;
            result.voiced = false;
            result.clarity = 0.0f;
            wasVoiced = false;
        }
    }

    // full-rate refinement around the decimated estimate
    double refine (double approx)
    {
        const int L0 = (int) std::lround (approx);
        const int span = decim + 1;
        const int W = std::max (32, std::min (L0, 2048));
        const int need = W + L0 + span + 2;
        if (fWrite < need || need >= kFBuf) return approx;

        auto at = [this] (int64_t idx) { return fBuf[(size_t) (idx & (kFBuf - 1))]; };
        const int64_t start = fWrite - need;
        double bestD = 1e300; int bestL = L0;
        double dv[64]; int count = 0;
        for (int L = L0 - span; L <= L0 + span && count < 64; ++L, ++count)
        {
            double d = 0.0;
            if (L > 1)
                for (int j = 0; j < W; ++j) { const double e = at (start + j) - at (start + j + L); d += e * e; }
            else d = 1e300;
            dv[count] = d;
            if (d < bestD) { bestD = d; bestL = L; }
        }
        const int idx = bestL - (L0 - span);
        double t = bestL;
        if (idx > 0 && idx < count - 1)
        {
            const double a = dv[idx - 1], b = dv[idx], c = dv[idx + 1];
            const double den = a - 2.0 * b + c;
            if (std::abs (den) > 1e-12) t += std::clamp (0.5 * (a - c) / den, -0.5, 0.5);
        }
        return t;
    }

    static constexpr float kThreshold = 0.15f, kWeakThreshold = 0.35f;

    double sr = 48000.0, srD = 12000.0;
    int decim = 4, hopD = 24, decimPhase = 0, hopCount = 0, unvoicedRun = 0;
    float fMin = 60.0f, fMax = 1100.0f;
    bool wasVoiced = false;
    double lastVoicedPeriod = 0.0, env = 0.0, envDecay = 0.99;
    int64_t loudCount = 0;
    int quietCount = 0;
    detail::Biquad lp1, lp2;
    std::vector<float> dBuf, fBuf, diff, cmnd, frame;
    int64_t dWrite = 0, fWrite = 0;
    Result result;
};

//==============================================================================
// Decides how many semitones to shift, once per analysis hop.
class CorrectionController
{
public:
    void prepare (double sampleRate, int hop) { sr = sampleRate; hopSamples = hop; reset(); }

    void reset()
    {
        curNote = -1; heldSamples = 0; shift = 0.0; transOffset = 0.0; lastDesired = 0.0;
        silentSamples = 0; c1 = c2 = 0.0; centreInit = false; meters = {};
    }

    // returns the shift (semitones) to reach by the end of the next hop
    double update (const PitchDetector::Result& det, const TuneSettings& s)
    {
        const double hopSec = (double) hopSamples / sr;
        // the times on the controls are "time to (about 95%) reach the target", i.e. three time constants
        auto coeff = [hopSec] (double ms) { return std::exp (-hopSec / std::max (1.0e-4, ms * 0.001 / 3.0)); };

        meters.voiced = det.voiced;
        double desired = 0.0;
        double speedMs = s.speedMs;

        if (! det.voiced)
        {
            silentSamples += hopSamples;
            if (silentSamples > (int) (0.15 * sr)) { curNote = -1; centreInit = false; }
            speedMs = std::min ((double) s.speedMs, 20.0);
            transOffset *= coeff (20.0);
            meters.targetNote = curNote;
        }
        else
        {
            silentSamples = 0;
            const double m = detail::midiFromHz (det.hz, s.referenceHz);

            // vibrato centre (two cascaded one-poles at ~2.4 Hz). Reset at phrase start, on a jump wider than
            // any vibrato, or when the pitch sits well away from the centre for longer than half a vibrato cycle.
            if (! centreInit) { c1 = c2 = m; centreInit = true; awaySamples = 0; }
            const double away = m - c2;
            if (std::abs (away) > 0.6 && (awaySign == 0 || (away > 0) == (awaySign > 0))) { awaySamples += hopSamples; awaySign = away > 0 ? 1 : -1; }
            else { awaySamples = 0; awaySign = 0; }
            if (std::abs (away) > 1.25 || awaySamples > (int) (0.12 * sr)) { c1 = c2 = m; awaySamples = 0; awaySign = 0; }
            const double a = std::exp (-hopSec * 2.0 * kPi * 2.4);
            c1 = a * c1 + (1.0 - a) * m;
            c2 = a * c2 + (1.0 - a) * c1;
            const double centre = s.vibratoOn ? c2 : m;

            int target; bool bypass = false;
            if (s.midiTargetNote >= 0) target = s.midiTargetNote;
            else target = chooseTarget (centre, s.notes, bypass);

            if (target < 0) { bypass = true; target = (int) std::lround (centre); }

            if (curNote < 0)
            {
                curNote = target; heldSamples = 0; transOffset = 0.0; curBypass = bypass;
                lastDesired = computeDesired (curNote, bypass, m, centre, s);
            }
            else if (target != curNote)
            {
                const bool forceSwitch = s.midiTargetNote >= 0;
                const double dNew = std::abs (centre - target), dOld = std::abs (centre - curNote);
                if (forceSwitch || dNew + kHysteresis < dOld || bypass != curBypass)
                {
                    const double newDesired = computeDesired (target, bypass, m, centre, s);
                    transOffset -= (newDesired - lastDesired);
                    transOffset = std::clamp (transOffset, -24.0, 24.0);
                    curNote = target; curBypass = bypass; heldSamples = 0;
                }
            }
            heldSamples += hopSamples;

            desired = computeDesired (curNote, curBypass, m, centre, s);

            // tolerance (time): leave a new note alone until it has been held long enough
            if (s.toleranceTimeMs > 0.0f && heldSamples < (int) (s.toleranceTimeMs * 0.001 * sr) && s.midiTargetNote < 0)
                desired = 0.0;

            lastDesired = desired;
            transOffset *= coeff (s.noteTransitionMs);

            meters.detectedMidi = (float) m;
            meters.targetNote = curNote;
            meters.bypassed = curBypass;
            meters.inputCents = (float) ((m - curNote) * 100.0);
        }

        const double total = std::clamp (desired + transOffset, -24.0, 24.0);
        const double k = coeff (speedMs);
        shift = k * shift + (1.0 - k) * total;
        meters.shiftSemis = (float) shift;
        if (det.voiced) meters.outputCents = (float) ((meters.detectedMidi + shift - curNote) * 100.0);
        return shift;
    }

    const TuneMeters& getMeters() const { return meters; }

private:
    static constexpr double kHysteresis = 0.12; // semitones past the midpoint before switching

    double computeDesired (int note, bool bypass, double m, double centre, const TuneSettings& s) const
    {
        if (bypass) return 0.0;
        if (s.toleranceCents > 0.0f && s.midiTargetNote < 0 && std::abs (centre - note) * 100.0 <= s.toleranceCents)
            return s.vibratoOn ? (s.vibratoDepth - 1.0) * (m - centre) : 0.0;
        if (s.vibratoOn)
            return s.correction * (note - centre) + (s.vibratoDepth - 1.0) * (m - centre);
        return s.correction * (note - m);
    }

    // nearest legal note; illegal notes resolve to the nearest legal neighbour
    static int chooseTarget (double m, const std::array<NoteStatus, 128>& notes, bool& bypass)
    {
        bypass = false;
        const int nearest = std::clamp ((int) std::lround (m), 0, 127);
        const NoteStatus st = notes[(size_t) nearest];
        if (st == NoteStatus::Legal) return nearest;
        if (st == NoteStatus::Bypass) { bypass = true; return nearest; }
        int best = -1; double bestD = 1e9;
        for (int k = std::max (0, nearest - 12); k <= std::min (127, nearest + 12); ++k)
            if (notes[(size_t) k] == NoteStatus::Legal && std::abs (m - k) < bestD) { bestD = std::abs (m - k); best = k; }
        if (best < 0) { bypass = true; return nearest; }
        return best;
    }

    double sr = 48000.0;
    int hopSamples = 96;
    int curNote = -1, heldSamples = 0, silentSamples = 0, awaySamples = 0, awaySign = 0;
    bool curBypass = false, centreInit = false;
    double shift = 0.0, transOffset = 0.0, lastDesired = 0.0, c1 = 0.0, c2 = 0.0;
    TuneMeters meters;
};

//==============================================================================
// Variable-rate delay-line pitch shifter with pitch-synchronous splicing
// (the classic real-time tuner approach): read speed = pitch ratio, and when the
// read head drifts too close to / too far from the write head it jumps by one
// waveform period, cross-fading between two aligned heads. Latency floats between
// a few samples and about one period.
class SpliceShifter
{
public:
    static constexpr int kMinDelay = 8;

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        chans = std::max (1, std::min (2, numChannels));
        for (auto& b : buf) b.assign (kBuf, 0.0f);
        mono.assign (kBuf, 0.0f);
        buildSincTable();
        reset();
    }

    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        std::fill (mono.begin(), mono.end(), 0.0f);
        w = 0; posA = -(double) kStartDelay; xfading = false; xfPos = xfLen = 0; lastPeriod = sr / 200.0;
    }

    // in/out: one sample per channel. ratio = output/input frequency ratio. period = detected period (samples) or <= 0
    void process (const float* in, float* out, double ratio, double period)
    {
        for (int c = 0; c < chans; ++c) buf[(size_t) c][(size_t) (w & kMask)] = in[c];
        mono[(size_t) (w & kMask)] = chans == 2 ? 0.5f * (in[0] + in[1]) : in[0];
        ++w;
        if (period > 16.0) lastPeriod = period;

        const double newest = (double) (w - 1);
        if (! xfading) maybeSplice (ratio, newest);

        if (xfading)
        {
            const double g = 0.5 - 0.5 * std::cos (kPi * (double) xfPos / (double) xfLen);
            for (int c = 0; c < chans; ++c)
                out[c] = (float) ((1.0 - g) * read (c, posA) + g * read (c, posB));
            posA += ratio; posB += ratio;
            if (++xfPos >= xfLen) { xfading = false; posA = posB; }
        }
        else
        {
            for (int c = 0; c < chans; ++c) out[c] = (float) read (c, posA);
            posA += ratio;
        }
        // hard safety limits
        const double d = (double) (w - 1) - posA;
        if (d < kMinDelay - 2) posA = (double) (w - 1) - kMinDelay;
        if (d > kBuf - 8192) posA = (double) (w - 1) - kStartDelay;
    }

    double currentDelay() const { return (double) (w - 1) - posA; }

private:
    static constexpr int kBuf = 1 << 16, kMask = kBuf - 1, kStartDelay = 24;
    static constexpr int kTaps = 8, kPhases = 1024;

    void maybeSplice (double ratio, double newest)
    {
        const double d = newest - posA;
        const double P = std::clamp (lastPeriod, 24.0, sr / 45.0);
        const int len = (int) std::clamp (P, 48.0, 0.04 * sr);

        if (ratio > 1.0 + 1e-6)
        {
            if (d - (ratio - 1.0) * len < kMinDelay + 2)
            {
                const int J = bestJump (posA, -1, P, newest);
                startXfade (posA - J, len);
            }
        }
        else if (ratio < 1.0 - 1e-6)
        {
            if (d - P - (1.0 - ratio) * 0.0 > kMinDelay + 2 + 0.1 * P)
            {
                const int J = bestJump (posA, +1, P, newest);
                if (d - J > kMinDelay + 1) startXfade (posA + J, len);
            }
        }
    }

    void startXfade (double newPos, int len) { posB = newPos; xfading = true; xfPos = 0; xfLen = std::max (16, len); }

    // search the jump (around one period) that best aligns the waveform.
    // Compares the windows just before each read position, which always exist.
    int bestJump (double pos, int dir, double P, double newest) const
    {
        const int base = (int) std::lround (P);
        const int delta = std::max (2, (int) (0.08 * P));
        const int M = std::min (512, std::max (64, base));
        const int64_t p0 = (int64_t) std::floor (pos);
        int bestJ = base; double bestScore = -2.0;
        for (int J = base - delta; J <= base + delta; ++J)
        {
            if (J < 8) continue;
            const int64_t q0 = p0 + dir * J;
            if (dir > 0 && (double) q0 + 6 > newest) continue; // must stay behind the write head
            double xy = 0, xx = 0, yy = 0;
            for (int k = 1; k <= M; k += 2)
            {
                const double a = mono[(size_t) ((p0 - k) & kMask)], b = mono[(size_t) ((q0 - k) & kMask)];
                xy += a * b; xx += a * a; yy += b * b;
            }
            const double score = xy / std::sqrt (xx * yy + 1e-20);
            if (score > bestScore) { bestScore = score; bestJ = J; }
        }
        return bestJ;
    }

    double read (int c, double pos) const
    {
        const double fl = std::floor (pos);
        const int64_t i0 = (int64_t) fl;
        const int ph = (int) ((pos - fl) * kPhases);
        const float* h = &sinc[(size_t) ph * kTaps];
        const float* b = buf[(size_t) c].data();
        double acc = 0.0;
        for (int t = 0; t < kTaps; ++t) acc += h[t] * b[(size_t) ((i0 - 3 + t) & kMask)];
        return acc;
    }

    void buildSincTable()
    {
        sinc.assign ((size_t) (kPhases + 1) * kTaps, 0.0f);
        auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 25; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        const double beta = 6.5, cutoff = 0.94;
        for (int p = 0; p <= kPhases; ++p)
        {
            const double frac = (double) p / kPhases;
            double sum = 0.0;
            for (int t = 0; t < kTaps; ++t)
            {
                const double x = (double) (t - 3) - frac;
                const double s = std::abs (x) < 1e-9 ? 1.0 : std::sin (kPi * cutoff * x) / (kPi * cutoff * x);
                const double r = x / 4.0;
                const double win = std::abs (r) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - r * r)) / bessel0 (beta);
                sinc[(size_t) p * kTaps + (size_t) t] = (float) (s * win);
                sum += s * win;
            }
            for (int t = 0; t < kTaps; ++t) sinc[(size_t) p * kTaps + (size_t) t] = (float) (sinc[(size_t) p * kTaps + (size_t) t] / sum);
        }
    }

    double sr = 48000.0;
    int chans = 1;
    std::array<std::vector<float>, 2> buf;
    std::vector<float> mono, sinc;
    int64_t w = 0;
    double posA = 0.0, posB = 0.0, lastPeriod = 240.0;
    bool xfading = false;
    int xfPos = 0, xfLen = 0;
};

//==============================================================================
// Formant correction by LPC cross-synthesis: whiten the shifted signal with its
// own spectral envelope, then re-colour it with the input's envelope.
class FormantCorrector
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        chans = std::max (1, std::min (2, numChannels));
        order = std::clamp ((int) std::lround (sr / 2400.0), 16, 40);
        hop = std::max (64, (int) std::lround (sr * 0.005));
        win = std::max (512, (int) std::lround (sr * 0.021));
        powSmooth = 1.0 - std::exp (-1.0 / (0.015 * sr));
        window.resize ((size_t) win);
        for (int i = 0; i < win; ++i) window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * (i + 0.5) / win));
        lagWin.resize ((size_t) order + 1);
        for (int k = 0; k <= order; ++k) { const double x = 2.0 * kPi * 90.0 * k / sr; lagWin[(size_t) k] = std::exp (-0.5 * x * x); }
        lpcX.assign ((size_t) win, 0.0); lpcR.assign ((size_t) order + 1, 0.0);
        lpcA.assign ((size_t) order + 1, 0.0); lpcTmp.assign ((size_t) order + 1, 0.0);
        kxTmp.assign ((size_t) order, 0.0); kyTmp.assign ((size_t) order, 0.0);
        reset();
    }

    void reset()
    {
        xRing.assign (kRing, 0.0f); yRing.assign (kRing, 0.0f);
        ringW = 0; hopPos = 0;
        kxPrev.assign ((size_t) order, 0.0); kxNext = kxPrev; kyPrev = kxPrev; kyNext = kxPrev;
        gPrev = gNext = 1.0;
        for (auto& s : firState) s.assign ((size_t) order + 1, 0.0);
        for (auto& s : iirState) s.assign ((size_t) order + 1, 0.0);
        for (int c = 0; c < 2; ++c) { preY[c] = 0; deY[c] = 0; }
        preXm = preYm = 0; amount = 0.0; ready = false; pIn = pOut = 0.0; xDelay = 0;
    }

    // xMono: input (pre-shift) mono sample; y: shifted samples per channel (in place).
    // targetAmount 0..1; delaySamples: current shifter delay, so both envelopes describe the same moment.
    void process (float xMono, float* y, double targetAmount, double delaySamples)
    {
        // analysis rings (pre-emphasised)
        const float yMono = chans == 2 ? 0.5f * (y[0] + y[1]) : y[0];
        xRing[(size_t) (ringW & (kRing - 1))] = (float) (xMono - kPre * preXm); preXm = xMono;
        yRing[(size_t) (ringW & (kRing - 1))] = (float) (yMono - kPre * preYm); preYm = yMono;
        ++ringW;
        xDelay = (int) std::clamp (delaySamples, 0.0, (double) (kRing - win - 8));
        if (++hopPos >= hop) { hopPos = 0; analyse(); }

        // engage slowly, disengage fast (consonants, breaths, transients)
        amount += (targetAmount - amount) * (targetAmount > amount ? 0.002 : 0.02);
        const double frac = (double) hopPos / hop;
        double inPow = 0.0, outPow = 0.0;
        float wet[2] {};
        for (int c = 0; c < chans; ++c)
        {
            wet[c] = (float) runFilters (c, y[c], ready ? frac : 0.0);
            inPow += (double) y[c] * y[c]; outPow += (double) wet[c] * wet[c];
        }
        // level match the re-coloured signal to the shifted signal, then guard against any burst
        pIn += (inPow - pIn) * powSmooth; pOut += (outPow - pOut) * powSmooth;
        const double g = std::clamp (std::sqrt ((pIn + 1e-12) / (pOut + 1e-12)), 0.25, 2.0);
        if (amount < 1.0e-4 || ! ready) return;
        for (int c = 0; c < chans; ++c)
        {
            double w = wet[c] * g;
            const double lim = 2.0 * std::abs ((double) y[c]) + 4.0 * std::sqrt (pIn);
            w = std::clamp (w, -lim, lim);
            y[c] = (float) ((1.0 - amount) * y[c] + amount * w);
        }
    }

private:
    static constexpr int kRing = 16384;
    static constexpr double kPre = 0.9;

    double runFilters (int c, float in, double frac)
    {
        // pre-emphasis
        const double xp = in - kPre * preY[c]; preY[c] = in;
        // lattice FIR with the output envelope (whitening)
        auto& b = firState[(size_t) c];
        double f = xp, bPrev = b[0];
        b[0] = xp;
        for (int i = 1; i <= order; ++i)
        {
            const double k = kyPrev[(size_t) i - 1] + frac * (kyNext[(size_t) i - 1] - kyPrev[(size_t) i - 1]);
            const double fi = f + k * bPrev;
            const double bi = bPrev + k * f;
            bPrev = b[(size_t) i]; b[(size_t) i] = bi; f = fi;
        }
        // lattice IIR with the input envelope (re-colouring)
        auto& s = iirState[(size_t) c];
        double g = gPrev + frac * (gNext - gPrev);
        double fi = f * g;
        for (int i = order; i >= 1; --i)
        {
            const double k = kxPrev[(size_t) i - 1] + frac * (kxNext[(size_t) i - 1] - kxPrev[(size_t) i - 1]);
            fi = fi - k * s[(size_t) i - 1];
            s[(size_t) i] = s[(size_t) i - 1] + k * fi;
        }
        s[0] = fi;
        // de-emphasis
        const double outW = fi + kPre * deY[c]; deY[c] = outW;
        return outW;
    }

    bool lpc (const std::vector<float>& ring, std::vector<double>& k, double& err, double& r0, int delay)
    {
        auto& x = lpcX; auto& r = lpcR; auto& a = lpcA; auto& tmp = lpcTmp;
        const int64_t end = ringW - delay;
        for (int i = 0; i < win; ++i) x[(size_t) i] = ring[(size_t) ((end - win + i) & (kRing - 1))] * window[(size_t) i];
        for (int l = 0; l <= order; ++l)
        {
            double acc = 0.0;
            for (int i = l; i < win; ++i) acc += x[(size_t) i] * x[(size_t) (i - l)];
            r[(size_t) l] = acc * lagWin[(size_t) l];
        }
        r0 = r[0];
        if (r[0] < 1e-9) return false;
        r[0] *= 1.0001;
        std::fill (a.begin(), a.end(), 0.0);
        a[0] = 1.0; err = r[0];
        std::fill (k.begin(), k.end(), 0.0);
        for (int i = 1; i <= order; ++i)
        {
            double acc = r[(size_t) i];
            for (int j = 1; j < i; ++j) acc += a[(size_t) j] * r[(size_t) (i - j)];
            const double ki = std::clamp (-acc / err, -0.995, 0.995);
            k[(size_t) i - 1] = ki;
            tmp = a;
            for (int j = 1; j < i; ++j) a[(size_t) j] = tmp[(size_t) j] + ki * tmp[(size_t) (i - j)];
            a[(size_t) i] = ki;
            err *= (1.0 - ki * ki);
        }
        return true;
    }

    void analyse()
    {
        if (ringW < win + xDelay) return;
        auto& kx = kxTmp; auto& ky = kyTmp; double ex = 0, ey = 0, rx = 0, ry = 0;
        kxPrev = kxNext; kyPrev = kyNext; gPrev = gNext;
        if (lpc (xRing, kx, ex, rx, xDelay) && lpc (yRing, ky, ey, ry, 0))
        {
            kxNext = kx; kyNext = ky;
            gNext = std::clamp (std::sqrt ((ex / std::max (ey, 1e-12)) * (ry / std::max (rx, 1e-12))), 0.5, 2.0);
            ready = true;
        }
        else
        {
            std::fill (kxNext.begin(), kxNext.end(), 0.0); std::fill (kyNext.begin(), kyNext.end(), 0.0); gNext = 1.0;
        }
    }

    double sr = 48000.0;
    int chans = 1, order = 20, hop = 240, win = 1024, hopPos = 0;
    int64_t ringW = 0;
    std::vector<float> xRing, yRing, window;
    std::vector<double> lagWin, kxPrev, kxNext, kyPrev, kyNext, lpcX, lpcR, lpcA, lpcTmp, kxTmp, kyTmp;
    std::array<std::vector<double>, 2> firState, iirState;
    double gPrev = 1.0, gNext = 1.0, preY[2] {}, deY[2] {}, preXm = 0, preYm = 0, amount = 0.0;
    double pIn = 0.0, pOut = 0.0, powSmooth = 0.001;
    int xDelay = 0;
    bool ready = false;
};

//==============================================================================
class TuneEngine
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        chans = std::max (1, std::min (2, numChannels));
        detector.prepare (sr);
        controller.prepare (sr, detector.hopSamples());
        shifter.prepare (sr, chans);
        formant.prepare (sr, chans);
        reset();
    }

    void reset()
    {
        detector.reset(); controller.reset(); shifter.reset(); formant.reset();
        shiftNow = shiftTarget = shiftStep = 0.0;
    }

    void setSettings (const TuneSettings& s)
    {
        settings = s;
        detector.setRange (s.minHz, s.maxHz);
    }

    // channels: array of channel pointers (1 or 2), processed in place
    void process (float* const* channels, int numSamples)
    {
        const int hop = detector.hopSamples();
        float in[2] {}, out[2] {};
        for (int i = 0; i < numSamples; ++i)
        {
            for (int c = 0; c < chans; ++c) in[c] = channels[c][i];
            const float xm = chans == 2 ? 0.5f * (in[0] + in[1]) : in[0];

            if (detector.push (xm))
            {
                shiftTarget = controller.update (detector.getResult(), settings);
                shiftStep = (shiftTarget - shiftNow) / hop;
                stepsLeft = hop;
            }
            if (stepsLeft > 0) { shiftNow += shiftStep; --stepsLeft; }

            const auto& det = detector.getResult();
            const double ratio = std::exp2 (shiftNow / 12.0);
            shifter.process (in, out, ratio, det.voiced ? det.periodSamples : 0.0);

            const double fAmt = (settings.formantOn && det.voiced)
                                    ? settings.formantAmount * std::clamp (std::abs (shiftNow) / 0.35, 0.0, 1.0) : 0.0;
            formant.process (xm, out, fAmt, shifter.currentDelay());

            for (int c = 0; c < chans; ++c) channels[c][i] = out[c];
        }
    }

    const TuneMeters& getMeters() const { return controller.getMeters(); }
    double currentDelaySamples() const { return shifter.currentDelay(); }
    static int reportedLatencySamples() { return SpliceShifter::kMinDelay; }

private:
    double sr = 48000.0;
    int chans = 1, stepsLeft = 0;
    double shiftNow = 0.0, shiftTarget = 0.0, shiftStep = 0.0;
    TuneSettings settings;
    PitchDetector detector;
    CorrectionController controller;
    SpliceShifter shifter;
    FormantCorrector formant;
};

} // namespace excla
