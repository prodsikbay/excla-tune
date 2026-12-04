// EXCLA 2A — opto leveling amplifier engine (modelled on the Teletronix LA-2A as the Waves CLA-2A presents it).
// Pure C++17, no framework dependencies, so it can be tested offline.
//
// Signal flow (as the hardware):
//   input transformer (gentle low-frequency saturation)
//     -> T4 optical attenuator (the gain reduction)
//     -> 12AX7 voltage amplifier (mostly 2nd-harmonic colour)
//     -> Gain (make-up) -> 12BH7 output stage + output transformer (soft, mostly odd-harmonic saturation)
//     -> Analog hum and noise (50 or 60 Hz mains)                 -> Mix with the dry signal -> Trim
//
// Sidechain: input -> HiFreq emphasis (R37: up to +17 dB shelf above 1 kHz; 100 = flat)
//            -> stereo-linked level -> Peak Reduction (sidechain gain) -> soft-knee curve (Compress ~3:1, Limit ~100:1)
//            -> T4 cell: 10 ms average attack, two-stage release (about half in ~60 ms, the rest over 1 to 15 seconds,
//               longer the harder and longer it has been working) and the cell's "memory" of recent compression.
// Calibration: -18 dBFS (sine) reads 0 VU, as the CLA-2A. Gain 32.28 is unity, as the CLA-2A.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace excla::twoa
{

inline constexpr double kPi = 3.14159265358979323846;

struct Settings
{
    float gain          = 40.0f;  // 0 .. 100 (32.28 = unity)
    float peakReduction = 46.0f;  // 0 .. 100
    bool  limit         = false;  // Compress (about 3:1) or Limit (about 100:1)
    float hiFreq        = 50.0f;  // 0 .. 100, 100 = flat sidechain
    int   analog        = 2;      // 0 off, 1 = 50 Hz, 2 = 60 Hz
    float mix           = 1.0f;   // 0 .. 1
    float trimDb        = 0.0f;   // -18 .. +18
    bool  bypassed      = false;
};

//==============================================================================
// Knob scales. Both pots are audio taper, like the hardware's.
struct Scales
{
    static constexpr double kGainTaper = 2.875, kUnityKnob = 32.28;
    static constexpr double kPrTaper = 2.0, kPrFloorDb = -40.0;

    static double taper (double x, double a) { return (std::pow (10.0, a * x) - 1.0) / (std::pow (10.0, a) - 1.0); }

    // Gain knob -> make-up gain in dB (0 = silence, 32.28 = unity, 100 = about +40 dB)
    static double gainDb (double knob)
    {
        const double t = taper (std::clamp (knob, 0.0, 100.0) / 100.0, kGainTaper);
        if (t <= 1.0e-9) return -200.0;
        return 20.0 * std::log10 (t / taper (kUnityKnob / 100.0, kGainTaper));
    }
    static double gainKnobForDb (double db)
    {
        if (db <= -120.0) return 0.0;
        const double t = std::pow (10.0, db / 20.0) * taper (kUnityKnob / 100.0, kGainTaper);
        const double x = std::log10 (t * (std::pow (10.0, kGainTaper) - 1.0) + 1.0) / kGainTaper;
        return std::clamp (x * 100.0, 0.0, 100.0);
    }

    // Peak Reduction knob -> sidechain threshold (dBFS sine level where the knee is centred).
    // 0 = no compression; around 30-50 is the usual range on program at -18 dBFS average.
    static double thresholdDb (double pr)
    {
        const double t = taper (std::clamp (pr, 0.0, 100.0) / 100.0, kPrTaper);
        if (t <= 1.0e-9) return 1000.0;
        return kPrFloorDb - 20.0 * std::log10 (t);
    }

    // HiFreq knob -> sidechain shelf boost in dB (100 = flat, 0 = +17 dB at the top, like R37)
    static double hiFreqBoostDb (double hf) { return 17.0 * (1.0 - std::clamp (hf, 0.0, 100.0) / 100.0); }

    // the static curve: gain reduction (dB) for a steady sidechain level (dBFS)
    static double staticGainReduction (double levelDb, double thresholdDb, bool limit)
    {
        const double knee = limit ? 8.0 : 14.0;
        const double slope = limit ? 0.99 : 1.0 - 1.0 / 3.0;
        const double over = levelDb - thresholdDb;
        double gr;
        if (over <= -knee * 0.5) gr = 0.0;
        else if (over >= knee * 0.5) gr = slope * over;
        else gr = slope * (over + knee * 0.5) * (over + knee * 0.5) / (2.0 * knee);
        return std::min (gr, kMaxReduction);
    }

    // used by Auto Makeup: the loudness typical program (about -18 dBFS average, peaks around -6) loses at this setting
    static double makeupEstimateDb (double pr, bool limit)
    {
        return staticGainReduction (-11.0, thresholdDb (pr), limit);
    }

    static constexpr double kMaxReduction = 40.0; // the T4 cell's range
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
    // first-order shelf: zero at fz, pole at fp (bilinear, pre-warped); gain 1 at DC
    void setFirstOrderShelf (double fz, double fp, double sr) noexcept
    {
        const double wz = std::tan (kPi * std::min (fz, 0.45 * sr) / sr), wp = std::tan (kPi * std::min (fp, 0.49 * sr) / sr);
        // H(s) = (1 + s/wz) / (1 + s/wp), s -> (1 - z^-1)/(1 + z^-1)
        const double kz = 1.0 / wz, kp = 1.0 / wp;
        set (1.0 + kz, 1.0 - kz, 0.0, 1.0 + kp, 1.0 - kp, 0.0);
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
        envAtt = coef (0.002);
        envRel = coef (0.040);
        smooth = coef (0.010);
        fastRel = coef (0.030);
        slowCharge = coef (0.35);
        memCharge = coef (3.0);
        memDecay = coef (10.0);
        xfmrLp = coef (1.0 / (2.0 * kPi * 160.0));
        for (auto& h : hp) h.setHighpass (2.0 * kPi * 8.0 / sr, 0.6);
        designShelf();
        reset();
    }

    void reset()
    {
        for (auto& s : shelf) s.reset();
        for (auto& h : hp) h.reset();
        lowState = { 0.0, 0.0 };
        env = fast = slow = memory = 0.0;
        gainLin = gainTarget();
        trimLin = std::pow (10.0, settings.trimDb / 20.0);
        mixNow = settings.mix;
        wetMix = settings.bypassed ? 0.0 : 1.0;
        humPhase = 0.0;
        grPeak = 0.0f; inPeak = outPeak = 0.0f;
        inSum = outSum = 0.0; sumCount = 0;
    }

    void setSettings (const Settings& s)
    {
        const bool shelfChanged = std::abs (s.hiFreq - settings.hiFreq) > 1.0e-4f;
        settings = s;
        settings.mix = std::clamp (s.mix, 0.0f, 1.0f);
        if (shelfChanged) designShelf();
    }

    // channels: 1 or 2 pointers, processed in place
    void process (float* const* channels, int numSamples) noexcept
    {
        const double thr = Scales::thresholdDb (settings.peakReduction);
        const double gTarget = gainTarget();
        const double tTarget = std::pow (10.0, settings.trimDb / 20.0);
        const double wetTarget = settings.bypassed ? 0.0 : 1.0;
        const double humHz = settings.analog == 1 ? 50.0 : 60.0;
        const double humInc = 2.0 * kPi * humHz / sr;

        for (int i = 0; i < numSamples; ++i)
        {
            double x[2] {}, level = 0.0;
            for (int c = 0; c < chans; ++c)
            {
                x[c] = channels[c][i];
                inPeak = std::max (inPeak, (float) std::abs (x[c]));
                inSum += std::abs (x[c]);
                // the sidechain listens to the input through the HiFreq emphasis (stereo-linked)
                level = std::max (level, std::abs (shelf[(size_t) c].process (x[c])));
            }

            // the electroluminescent panel follows the drive closely; the photocell is what is slow
            env += (level - env) * (level > env ? envAtt : envRel);
            const double target = Scales::staticGainReduction (20.0 * std::log10 (env + 1.0e-9), thr, settings.limit);
            updateCell (target);
            const double gr = fast + slow;
            grPeak = std::max (grPeak, (float) gr);
            const double g = gr > 1.0e-6 ? std::pow (10.0, -gr / 20.0) : 1.0;

            gainLin += (gTarget - gainLin) * smooth;
            trimLin += (tTarget - trimLin) * smooth;
            mixNow  += (settings.mix - mixNow) * smooth;
            wetMix  += (wetTarget - wetMix) * smooth;
            if (std::abs (wetMix - wetTarget) < 1.0e-5) wetMix = wetTarget;

            // analog hum (mains fundamental plus the power supply's harmonics) and noise
            double hum = 0.0;
            const bool analog = settings.analog != 0;
            if (analog)
            {
                humPhase += humInc;
                if (humPhase > 2.0 * kPi) humPhase -= 2.0 * kPi;
                hum = 3.2e-5 * std::sin (humPhase) + 5.0e-5 * std::sin (2.0 * humPhase + 0.6)
                    + 1.6e-5 * std::sin (3.0 * humPhase + 1.1) + 0.8e-5 * std::sin (5.0 * humPhase + 2.0);
            }

            for (int c = 0; c < chans; ++c)
            {
                const size_t k = (size_t) c;
                // input transformer: the low end saturates a little first
                lowState[k] += (x[c] - lowState[k]) * xfmrLp;
                double y = x[c] - 0.04 * lowState[k] * lowState[k] * lowState[k];
                // T4 attenuator
                y *= g;
                // 12AX7 stage: gentle even-order colour; the high-pass removes the DC it creates (and the transformer's LF limit)
                y = y + 0.02 * y * y;
                y = hp[k].process (y);
                // make-up gain into the output stage and transformer
                y *= gainLin;
                y = kOutClip * std::tanh (y / kOutClip);
                if (analog) y += hum + 1.2e-5 * noise();
                const double out = (x[c] + mixNow * (y - x[c])) * trimLin;
                const double fin = wetMix >= 1.0 ? out : wetMix <= 0.0 ? x[c] : x[c] + wetMix * (out - x[c]);
                channels[c][i] = (float) fin;
                outPeak = std::max (outPeak, (float) std::abs (fin));
                outSum += std::abs (fin);
            }
            ++sumCount;
        }
    }

    // metering (read and cleared by the caller, e.g. once per UI frame)
    float takeGainReductionPeak() noexcept { const float v = grPeak; grPeak = (float) (fast + slow); return v; }
    float takeInputPeak() noexcept { const float v = inPeak; inPeak = 0.0f; return v; }
    float takeOutputPeak() noexcept { const float v = outPeak; outPeak = 0.0f; return v; }
    // average-rectified levels since the last call, per channel-sample (for the VU meter)
    void takeAverages (double& inAvg, double& outAvg) noexcept
    {
        const double n = (double) std::max<int64_t> (1, sumCount * chans);
        inAvg = inSum / n; outAvg = outSum / n;
        inSum = outSum = 0.0; sumCount = 0;
    }
    double currentGainReduction() const noexcept { return fast + slow; }
    static constexpr int latencySamples() { return 0; }

    // VU: 0 VU = a -18 dBFS sine (average-rectified, read as RMS like a real VU)
    static double vuFromAverage (double avgRect)
    {
        return 20.0 * std::log10 (avgRect * 1.11072 / (0.125893 * 0.70711) + 1.0e-12);
    }

private:
    static constexpr double kOutClip = 2.8; // output stage: about 1% THD at 0 dBFS, softly limiting above

    double coef (double seconds) const { return 1.0 / (seconds * sr + 0.5); }
    double gainTarget() const
    {
        const double db = Scales::gainDb (settings.gain);
        return db <= -150.0 ? 0.0 : std::pow (10.0, db / 20.0);
    }

    // T4 cell: a fast part (attack ~10 ms, release ~30 ms) plus a slow part that charges up to about 45% of the
    // reduction while the cell keeps working and lets go over seconds. The cell also remembers how long and how hard
    // it has been working (memory, 0..1): the longer and deeper, the slower the last part of the release.
    void updateCell (double target) noexcept
    {
        constexpr double share = 0.45;
        const double total = fast + slow;
        if (total > 1.0) memory += (std::min (1.0, total / 20.0) - memory) * memCharge;
        else memory -= memory * memDecay;
        const double sTarget = share * target;
        if (sTarget > slow) slow += (sTarget - slow) * slowCharge;
        else slow += (sTarget - slow) * coef (0.35 + 0.12 * slow + 2.0 * memory);
        const double fTarget = std::max (0.0, target - slow);
        if (fTarget > fast)
        {
            const double overshoot = std::max (0.0, target - total);
            fast += (fTarget - fast) * coef (0.010 / (1.0 + overshoot / 20.0));
        }
        else fast += (fTarget - fast) * fastRel;
        if (fast < 1.0e-7) fast = 0.0;
        if (slow < 1.0e-7) slow = 0.0;
        if (fast + slow > Scales::kMaxReduction) fast = std::max (0.0, Scales::kMaxReduction - slow);
    }

    void designShelf()
    {
        const double boost = Scales::hiFreqBoostDb (settings.hiFreq);
        for (auto& s : shelf)
        {
            if (boost < 0.01) { s.b0 = 1; s.b1 = s.b2 = s.a1 = s.a2 = 0; }
            else s.setFirstOrderShelf (1000.0, 1000.0 * std::pow (10.0, boost / 20.0), sr);
        }
    }

    double noise() noexcept
    {
        rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
        return ((double) (rng >> 11) * (1.0 / 9007199254740992.0)) * 2.0 - 1.0;
    }

    Settings settings;
    double sr = 48000.0;
    int chans = 2;
    std::array<Biquad, 2> shelf, hp;
    std::array<double, 2> lowState { 0.0, 0.0 };
    double envAtt = 0.01, envRel = 0.001, smooth = 0.002, fastRel = 0.001, slowCharge = 0.0001, xfmrLp = 0.02;
    double memCharge = 1.0e-5, memDecay = 1.0e-6;
    double env = 0.0, fast = 0.0, slow = 0.0, memory = 0.0;
    double gainLin = 1.0, trimLin = 1.0, mixNow = 1.0, wetMix = 1.0, humPhase = 0.0;
    uint64_t rng = 0x9E3779B97F4A7C15ull;
    float grPeak = 0.0f, inPeak = 0.0f, outPeak = 0.0f;
    double inSum = 0.0, outSum = 0.0;
    int64_t sumCount = 0;
};

} // namespace excla::twoa
