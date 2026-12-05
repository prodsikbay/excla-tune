// EXCLA SATURATOR engine: console saturation in the spirit of the Waves Abbey Road Saturator (an EMI TG12321-style
// compander feeding a TG or REDD console stage).
//
// Flow:      input gain -> PRE EQ -> COMPANDER -> SATURATOR (4x oversampled) -> MIX with the clean input -> POST EQ
//            -> output gain -> output limiter (-0.9 dBFS).
// Routing:   ST processes left and right; M/S processes mid and side separately; MONO saturates only the mid (mono)
//            part and lets the sides through clean.
// EQ:        one band each (low shelf, bell or high shelf), gain +-36 dB, 18 Hz..18 kHz, Q 0.5..10.
// Compander: the encode half of a compander, as Abbey Road used it: a filtered band (above or below the X-OVER
//            frequency) is compressed by RATIO and added back, so quiet detail in that band is lifted (up to +10 dB)
//            before it reaches the saturator. Lower ratios lean the band lower, higher ratios higher. BLEND sets how
//            much of it is used.
// Saturator: TG (solid state, rounder and warmer: the lows drive harder) or REDD (valve, edgier: asymmetric, the highs
//            drive harder), or OFF. DRIVE 0..50 adds harmonics with clean headroom; 50..100 pushes from gentle clipping
//            to full crunch. Level is held roughly steady as DRIVE rises.
// Latency:   26 samples (the oversampler), constant in every mode.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>

namespace excla::saturator
{
struct Settings
{
    float inputDb = 0.0f, outputDb = 0.0f;
    int routing = 2;                       // 0 MONO (mid only), 1 M/S, 2 ST
    bool preOn = true;  int preType = 1;  float preDb = 0.0f, preHz = 600.0f, preQ = 2.0f;   // type: 0 low shelf, 1 bell, 2 high shelf
    bool postOn = true; int postType = 1; float postDb = 0.0f, postHz = 600.0f, postQ = 2.0f;
    bool compOn = true; float ratio = 2.5f; bool xoverHigh = true; int xover = 2;            // 80, 160, 380, 750, 1.5k, 3k
    int mode = 0;                          // 0 TG, 1 REDD, 2 OFF
    float drive = 50.0f, blend = 70.0f, mix = 80.0f;
    bool bypassed = false;
};

struct Tuning
{
    static constexpr float kXover[6] = { 80.0f, 160.0f, 380.0f, 750.0f, 1500.0f, 3000.0f };
    static constexpr float kCompThresh = 0.0316f;   // -30 dBFS: the band is lifted below this
    static constexpr float kCompMaxGain = 2.16f;    // band added at up to +10 dB in total
    static constexpr float kStageScale = 2.0f;      // -6 dBFS reaches the knee of the curve at DRIVE 50
    static constexpr float kCeiling = 0.9016f;      // -0.9 dBFS output limiter
    static constexpr float kRefLevel = 0.125f;      // -18 dBFS: the level the DRIVE compensation holds
};

// The two console curves (u at the 4x rate), each a biased sigmoid with slope 1 at rest, and their antiderivatives
// for first-order antiderivative anti-aliasing.
//   TG:   algebraic sigmoid x / sqrt (1 + x^2): a soft, round knee, mostly odd harmonics with a little even
//   REDD: tanh with more bias: one side compresses earlier (strong 2nd harmonic), then an asymmetric clip
struct Curve
{
    float bias, g0, slope;   // g (bias) and g' (bias)
    bool tanhShape;
    float g (float x) const noexcept { return tanhShape ? std::tanh (x) : x / std::sqrt (1.0f + x * x); }
    float G (float x) const noexcept   // antiderivative of g
    {
        if (! tanhShape) return std::sqrt (1.0f + x * x);
        const float a = std::abs (x);
        return a + std::log1p (std::exp (-2.0f * a)) - 0.69314718f;   // log cosh, without overflow
    }
    float operator() (float u) const noexcept { return (g (u + bias) - g0) / slope; }
    // band-limited step from the previous input to this one
    float adaa (float u, float uPrev) const noexcept
    {
        const float d = u - uPrev;
        if (std::abs (d) < 1.0e-4f) return (*this) (0.5f * (u + uPrev));
        return ((G (u + bias) - G (uPrev + bias)) / d - g0) / slope;
    }
};
inline Curve curveTG()   { const float b = 0.08f; return { b, b / std::sqrt (1.0f + b * b), 1.0f / std::pow (1.0f + b * b, 1.5f), false }; }
inline Curve curveREDD() { const float b = 0.35f, t = std::tanh (b); return { b, t, 1.0f - t * t, true }; }

// the static gain a curve gives a sine of amplitude a (for the level compensation)
inline float curveGain (const Curve& c, float a) noexcept
{
    float s = 0.0f;
    for (int k = 0; k < 16; ++k)
    {
        const float x = a * std::sin (2.0f * 3.14159265f * ((float) k + 0.5f) / 16.0f);
        s += std::abs (c (x));
    }
    float r = 0.0f;
    for (int k = 0; k < 16; ++k) r += std::abs (a * std::sin (2.0f * 3.14159265f * ((float) k + 0.5f) / 16.0f));
    return r > 0.0f ? s / r : 1.0f;
}

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }
    static constexpr int latency() noexcept { return 26; }

    void prepare (double sr, int numChannels)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        for (auto& c : ch)
        {
            c.os.prepare();
            c.dry.prepare (64);
            c.env.set (0.001, 0.05, sampleRate);
            c.dc.set (5.0, sampleRate);
            c.reset();
        }
        for (auto& d : rawIn) d.prepare (64);
        for (auto* s : { &inGain, &outGain, &preGain, &postComp, &mixS, &blendS })
            s->setTime (0.02, sampleRate);
        limRelease = dsp::onePoleCoeff (0.05, sampleRate);
        cur = next;
        updateFilters (true);
        first = true;
        limGain = 1.0f;
    }

    void reset()
    {
        for (auto& c : ch) c.reset();
        for (auto& d : rawIn) d.reset();
        limGain = 1.0f;
    }

    void process (float* const* io, int n) noexcept
    {
        cur = next;
        updateFilters (false);
        const float inT = dsp::dbToGain (cur.inputDb), outT = dsp::dbToGain (cur.outputDb);
        // drive: -6..0 dB into the stage up to 50, then 0..+24 dB; level compensation keeps the loudness near steady
        const float d = std::clamp (cur.drive, 0.0f, 100.0f);
        const float stageDb = d <= 50.0f ? -6.0f + 6.0f * d / 50.0f : 24.0f * (d - 50.0f) / 50.0f;
        const float g = dsp::dbToGain (stageDb);
        const float preT = g * Tuning::kStageScale;
        // a -18 dBFS signal keeps its level at any DRIVE (louder signals are squeezed, as a console would)
        curve = cur.mode == 1 ? curveREDD() : curveTG();
        const float postT = 1.0f / (preT * (cur.mode == 2 ? 1.0f : curveGain (curve, Tuning::kRefLevel * preT)));
        const float mixT = std::clamp (cur.mix * 0.01f, 0.0f, 1.0f);
        const float blendT = cur.compOn ? std::clamp (cur.blend * 0.01f, 0.0f, 1.0f) : 0.0f;
        if (first)
        {
            inGain.reset (inT); outGain.reset (outT); preGain.reset (preT); postComp.reset (postT); mixS.reset (mixT); blendS.reset (blendT);
            first = false;
        }
        const float expo = 1.0f - 1.0f / std::clamp (cur.ratio, 1.0f, 4.0f);
        const int routing = channels > 1 ? cur.routing : 2;
        const bool sat = cur.mode != 2;
        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        double inSum = 0.0, outSum = 0.0;
        float inPk = 0.0f, limMin = 1.0f;

        for (int i = 0; i < n; ++i)
        {
            // the untouched input, delayed by the latency, for bypass
            const float ra = rawIn[0].readInt (latency()), rb = rawIn[1].readInt (latency());
            rawIn[0].push (L[i]); rawIn[1].push (R != nullptr ? R[i] : 0.0f);
            const float gi = inGain.next (inT);
            float a = L[i] * gi, b = R != nullptr ? R[i] * gi : 0.0f;
            inPk = std::max (inPk, std::max (std::abs (a), std::abs (b)));
            inSum += std::abs (a) + std::abs (b);
            const float gp = preGain.next (preT), gq = postComp.next (postT), mx = mixS.next (mixT), bl = blendS.next (blendT);

            if (cur.bypassed)
            {
                L[i] = ra; if (R != nullptr) R[i] = rb;
                continue;
            }

            // routing: two lanes (L/R, or M/S); MONO keeps the side lane clean
            float x0 = a, x1 = b;
            if (routing != 2) { x0 = 0.5f * (a + b); x1 = 0.5f * (a - b); }
            const bool lane1Clean = routing == 0;
            float y0 = lane (0, x0, false, sat, gp, gq, mx, bl, expo);
            float y1 = channels > 1 ? lane (1, x1, lane1Clean, sat, gp, gq, mx, bl, expo) : 0.0f;
            float oa = y0, ob = y1;
            if (routing != 2) { oa = y0 + y1; ob = y0 - y1; }

            const float go = outGain.next (outT);
            oa *= go; ob *= go;
            // output limiter: instant attack, 50 ms release
            const float pk = std::max (std::abs (oa), std::abs (ob));
            limGain += limRelease * (1.0f - limGain);
            if (pk * limGain > Tuning::kCeiling) limGain = Tuning::kCeiling / pk;
            oa *= limGain; ob *= limGain;
            limMin = std::min (limMin, limGain);
            L[i] = oa;
            if (R != nullptr) R[i] = ob;
            outSum += std::abs (oa) + std::abs (ob);
        }
        const double div = (double) std::max (1, n * channels);
        lastIn = (float) (inSum / div);
        lastOut = (float) (outSum / div);
        lastInPeak = inPk;
        lastLimit = limMin;
    }

    float averageIn() const noexcept { return lastIn; }     // average rectified (for a VU meter)
    float averageOut() const noexcept { return lastOut; }
    float inputPeak() const noexcept { return lastInPeak; }
    float limiterGain() const noexcept { return lastLimit; } // lowest limiter gain in the last block

private:
    struct Chan
    {
        dsp::Oversampler4 os;
        dsp::DelayLine dry;                 // the clean input, delayed to meet the oversampled path
        dsp::SVFEq pre, post, emphIn, emphOut;
        dsp::SVF bandFilter;
        dsp::Envelope env;
        dsp::DCBlock dc;
        float prevU = 0.0f;
        void reset()
        {
            os.reset(); dry.reset(); pre.reset(); post.reset(); emphIn.reset(); emphOut.reset();
            bandFilter.reset(); env.reset(); dc.reset(); prevU = 0.0f;
        }
    };

    // one lane: pre EQ, compander, saturator, mix, post EQ
    float lane (int k, float x, bool clean, bool sat, float gp, float gq, float mx, float bl, float expo) noexcept
    {
        auto& c = ch[(size_t) k];
        const float dryNow = c.dry.readInt (latency());
        c.dry.push (x);
        if (clean)
        {
            // MONO routing: the side lane only waits for the processed mid
            return dryNow;
        }
        float v = x;
        if (cur.preOn) v = c.pre.process (v);
        // compander: lift the quiet detail of the band
        if (bl > 1.0e-4f)
        {
            const float band = cur.xoverHigh ? c.bandFilter.hp (v) : c.bandFilter.lp (v);
            const float e = std::max (c.env.process (band), 1.0e-6f);
            const float gain = std::min (Tuning::kCompMaxGain, std::pow (Tuning::kCompThresh / e, expo));
            v += bl * gain * band;
        }
        else c.env.process (0.0f);
        // saturator (always through the oversampler so the latency never changes)
        float wet;
        if (sat)
        {
            const float e = c.emphIn.process (v) * gp;
            float up[4];
            c.os.up (e, up);
            for (auto& u : up) { const float y = curve.adaa (u, c.prevU); c.prevU = u; u = y; }
            wet = c.emphOut.process (c.dc.process (c.os.down (up))) * gq;
        }
        else
        {
            float up[4];
            c.os.up (v, up);
            wet = c.os.down (up);
        }
        float y = dryNow + mx * (wet - dryNow);
        if (cur.postOn) y = c.post.process (y);
        return y;
    }

    void updateFilters (bool force)
    {
        auto differs = [] (float a, float b) { return std::abs (a - b) > 1.0e-6f; };
        const std::array<float, 14> now { (float) cur.preType, cur.preDb, cur.preHz, cur.preQ, (float) cur.postType, cur.postDb, cur.postHz,
                                          cur.postQ, cur.ratio, (float) cur.xoverHigh, (float) cur.xover, (float) cur.mode, 0.0f, 0.0f };
        bool changed = force;
        for (size_t i = 0; i < now.size(); ++i) changed = changed || differs (now[i], last[i]);
        if (! changed) return;
        last = now;
        auto type = [] (int t) { return t == 0 ? dsp::SVFEq::Type::LowShelf : t == 2 ? dsp::SVFEq::Type::HighShelf : dsp::SVFEq::Type::Bell; };
        const double ny = 0.45 * sampleRate;
        // compander band: the X-OVER frequency, leaned down at low ratios and up at high ones
        const double fx = Tuning::kXover[std::clamp (cur.xover, 0, 5)] * std::pow (2.0, (cur.ratio - 2.5) * 0.5);
        for (auto& c : ch)
        {
            c.pre.set (type (cur.preType), std::min ((double) cur.preHz, ny), cur.preType == 1 ? cur.preQ : 0.5 + 0.1 * cur.preQ, cur.preDb, sampleRate);
            c.post.set (type (cur.postType), std::min ((double) cur.postHz, ny), cur.postType == 1 ? cur.postQ : 0.5 + 0.1 * cur.postQ, cur.postDb, sampleRate);
            c.bandFilter.set (std::min (fx, ny), 0.707, sampleRate);
            // console voicing: TG drives the lows harder (warm), REDD the highs (edge); undone after the curve
            if (cur.mode == 1)
            {
                c.emphIn.set (dsp::SVFEq::Type::HighShelf, 3000.0, 0.6, 4.0, sampleRate);
                c.emphOut.set (dsp::SVFEq::Type::HighShelf, 3000.0, 0.6, -4.0, sampleRate);
            }
            else
            {
                c.emphIn.set (dsp::SVFEq::Type::LowShelf, 200.0, 0.6, 3.0, sampleRate);
                c.emphOut.set (dsp::SVFEq::Type::LowShelf, 200.0, 0.6, -3.0, sampleRate);
            }
        }
    }

    Settings next, cur;
    double sampleRate = 48000.0;
    int channels = 2;
    bool first = true;
    std::array<Chan, 2> ch;
    std::array<dsp::DelayLine, 2> rawIn;
    dsp::Smooth inGain, outGain, preGain, postComp, mixS, blendS;
    Curve curve = curveTG();
    float limGain = 1.0f, limRelease = 0.001f;
    std::array<float, 14> last {};
    float lastIn = 0.0f, lastOut = 0.0f, lastInPeak = 0.0f, lastLimit = 1.0f;
};
} // namespace excla::saturator
