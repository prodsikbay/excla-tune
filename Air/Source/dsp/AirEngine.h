// EXCLA AIR engine: a dynamic high frequency processor in the spirit of Slate Digital's Fresh Air.
//
// Two bands are added in parallel to the untouched signal. MID AIR adds a wide presence band (around 5 kHz) and
// HIGH AIR adds the top (a high shelf from about 9 kHz). Each band is "excited" twice over:
//   - dynamically: the added band runs through a 3:1 soft-knee compressor whose threshold sits above where a normal
//     mix's highs live, so a whole mix gets nearly the full lift (up to +10 dB of presence for MID AIR, +12 dB of air
//     for HIGH AIR) and only loud, already harsh highs (sibilance, cymbal hits, distorted peaks) are lifted less.
//     That is what keeps the top smooth however far the knobs go.
//   - harmonically: a band below each one is squared (a pure second harmonic, normalised by its own peak level so the
//     harmonics follow the signal's level) and the octave above is added with the band. The squarer's input is
//     band-limited under a quarter of the sample rate first, so the new harmonics stay under Nyquist (no aliasing).
// The two detectors are shared by both channels so the stereo image stays put. TRIM (-12..+12 dB) sets the output,
// to level-match after the lift. No latency; the bypass is a true bypass after a short crossfade.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace excla::air
{
struct Settings
{
    float mid = 35.0f;      // MID AIR: 0..100
    float high = 35.0f;     // HIGH AIR: 0..100
    float trimDb = 0.0f;    // -12..+12
    bool bypassed = false;
};

// how each band's added signal behaves
struct BandShape
{
    float thresholdDb;   // the compressor on the added band starts here (band level, dBFS)
    float ratio;
    float kneeDb;
    float maxGain;       // the added band's level at 100 (linear: 2.2 = +10 dB, 3.0 = +12 dB in the band)
                         // MID AIR's band is a wide band-pass (a bell when added); HIGH AIR's is the difference
                         // between a +12 dB high shelf and the input, scaled to unity, so any share of it is still a
                         // smooth shelf (no dip under the corner)
    float harmonics;     // the squared band's level against the band's own (the octave above)
};
inline constexpr BandShape kMid  { -14.0f, 3.0f, 12.0f, 2.2f, 0.3f };
inline constexpr BandShape kHigh { -18.0f, 3.0f, 12.0f, 3.0f, 0.2f };

// the gain the added band gets at a band level (dBFS): 1 below the threshold, falling 2/3 dB per dB above it
inline float dynamicGain (const BandShape& b, float levelDb) noexcept
{
    const float over = levelDb - b.thresholdDb, w = b.kneeDb;
    float red;
    if (over <= -0.5f * w) red = 0.0f;
    else if (over < 0.5f * w) { const float u = over + 0.5f * w; red = u * u / (2.0f * w); }
    else red = over;
    return dsp::dbToGain (-red * (1.0f - 1.0f / b.ratio));
}

// the knob (0..100) to the added band's level
inline float amountFor (float knob, float maxGain) noexcept
{
    const float a = std::clamp (knob, 0.0f, 100.0f) * 0.01f;
    return a <= 0.0f ? 0.0f : maxGain * a;
}

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }
    int latency() const noexcept { return 0; }

    void prepare (double sr, int numChannels)
    {
        fs = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        const double top = 0.45 * fs;
        auto f = [top] (double hz) { return std::min (hz, top); };
        // 8th order Butterworth (four sections) and 4th order (two sections)
        static constexpr double q8[] = { 0.50980, 0.60134, 0.89998, 2.56292 };
        static constexpr double q4[] = { 0.54120, 1.30656 };
        const double srcTop = std::min (0.2 * fs, 10000.0);   // under fs / 4: the squarer's output stays under Nyquist
        for (auto& c : ch)
        {
            c.midBand.set (f (5000.0), 0.7, fs);
            c.highBand.set (dsp::SVFEq::Type::HighShelf, f (9000.0), 0.7071, dsp::gainToDb (1.0f + kHigh.maxGain), fs);
            c.midSrcBp.set (f (2400.0), 0.8, fs);
            c.midSrcLp.set (std::min (5000.0, srcTop), 0.7071, fs);
            c.midHarmHp.set (f (3600.0), 0.7071, fs);
            c.highSrcHp.set (f (4000.0), 0.7071, fs);
            for (int k = 0; k < 4; ++k) c.highSrcLp[(size_t) k].set (srcTop, q8[k], fs);
            for (int k = 0; k < 2; ++k) c.highHarmHp[(size_t) k].set (f (9000.0), q4[k], fs);
        }
        envRel = (float) std::exp (-1.0 / (0.025 * fs));
        detAtt = (float) (1.0 - std::exp (-1.0 / (0.0015 * fs)));
        detRel = (float) (1.0 - std::exp (-1.0 / (0.060 * fs)));
        rmsCoef = (float) (1.0 - std::exp (-1.0 / (0.300 * fs)));
        cur = next;
        kMidS.setTime (0.03, fs); kHighS.setTime (0.03, fs); trimS.setTime (0.03, fs); wetS.setTime (0.02, fs);
        reset();
    }

    void reset()
    {
        for (auto& c : ch)
        {
            c.midBand.reset(); c.highBand.reset(); c.midSrcBp.reset(); c.midSrcLp.reset(); c.midHarmHp.reset(); c.highSrcHp.reset();
            for (auto& s : c.highSrcLp) s.reset();
            for (auto& s : c.highHarmHp) s.reset();
            c.envM = c.envH = 0.0f;
        }
        levM = levH = 0.0f; rms = 0.0f;
        cur = next;
        kMidS.reset (amountFor (cur.mid, kMid.maxGain));
        kHighS.reset (amountFor (cur.high, kHigh.maxGain));
        trimS.reset (dsp::dbToGain (cur.trimDb));
        wetS.reset (cur.bypassed ? 0.0f : 1.0f);
        outPeak.store (0.0f); outRms.store (0.0f);
        boostMid.store (0.0f); boostHigh.store (0.0f);
    }

    // ptr[1] may be null (mono)
    void process (float* const* ptr, int n) noexcept
    {
        cur = next;
        const float tkM = amountFor (cur.mid, kMid.maxGain), tkH = amountFor (cur.high, kHigh.maxGain);
        const float tTrim = dsp::dbToGain (std::clamp (cur.trimDb, -12.0f, 12.0f)), tWet = cur.bypassed ? 0.0f : 1.0f;
        const int nc = (ptr[1] != nullptr && channels > 1) ? 2 : 1;
        float pk = 0.0f, lastGM = 1.0f, lastGH = 1.0f;
        for (int i = 0; i < n; ++i)
        {
            const float kM = step (kMidS, tkM), kH = step (kHighS, tkH), trim = step (trimS, tTrim), wet = step (wetS, tWet);
            float mb[2] {}, hb[2] {}, hm[2] {}, hh[2] {}, x[2] {};
            float powM = 0.0f, powH = 0.0f;
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                const float in = ptr[c][i];
                x[c] = in;
                mb[c] = C.midBand.bpNorm (in);
                hb[c] = (C.highBand.process (in) - in) * (1.0f / kHigh.maxGain);
                // the second harmonic of the band under each one: src^2 / its peak is at most |src| and follows its level
                const float ms = C.midSrcLp.lp (C.midSrcBp.bpNorm (in));
                C.envM = std::max (std::abs (ms), C.envM * envRel);
                hm[c] = C.midHarmHp.hp (C.envM > 1.0e-9f ? ms * ms / C.envM : 0.0f);
                float hs = C.highSrcHp.hp (in);
                for (auto& s : C.highSrcLp) hs = s.lp (hs);
                C.envH = std::max (std::abs (hs), C.envH * envRel);
                float h2 = C.envH > 1.0e-9f ? hs * hs / C.envH : 0.0f;
                for (auto& s : C.highHarmHp) h2 = s.hp (h2);
                hh[c] = h2;
                powM = std::max (powM, mb[c] * mb[c]);
                powH = std::max (powH, hb[c] * hb[c]);
            }
            // the shared detectors (on the band's power) and the gains they give
            levM += (powM > levM ? detAtt : detRel) * (powM - levM);
            levH += (powH > levH ? detAtt : detRel) * (powH - levH);
            const float gM = dynamicGain (kMid, 10.0f * std::log10 (levM + 1.0e-20f));
            const float gH = dynamicGain (kHigh, 10.0f * std::log10 (levH + 1.0e-20f));
            lastGM = gM; lastGH = gH;
            const float aM = wet * kM * gM, aH = wet * kH * gH;
            const float g = 1.0f + wet * (trim - 1.0f);
            float pw = 0.0f;
            for (int c = 0; c < nc; ++c)
            {
                const float y = (x[c] + aM * (mb[c] + kMid.harmonics * hm[c]) + aH * (hb[c] + kHigh.harmonics * hh[c])) * g;
                ptr[c][i] = y;
                pk = std::max (pk, std::abs (y));
                pw = std::max (pw, y * y);
            }
            rms += rmsCoef * (pw - rms);
        }
        if (! (rms >= 0.0f && rms < 1.0e12f)) rms = 0.0f;   // never carry a NaN forward
        storeMax (outPeak, pk);
        outRms.store (rms);
        // the lift each band gives quiet-to-present material right now, at the band's centre (dB)
        boostMid.store (dsp::gainToDb (1.0f + kMidS.value * wetS.value * lastGM, -60.0f));
        boostHigh.store (dsp::gainToDb (1.0f + kHighS.value * wetS.value * lastGH, -60.0f));
    }

    // meters (written by process, read by the interface)
    std::atomic<float> outPeak { 0.0f }, outRms { 0.0f }, boostMid { 0.0f }, boostHigh { 0.0f };

private:
    // a smoother that lands exactly on its target (so 0 adds exactly nothing and bypass is exact)
    static float step (dsp::Smooth& s, float target) noexcept
    {
        const float v = s.next (target);
        if (std::abs (v - target) < 1.0e-6f) s.value = target;
        return s.value;
    }
    static void storeMax (std::atomic<float>& a, float v) noexcept
    {
        float prev = a.load();
        while (v > prev && ! a.compare_exchange_weak (prev, v)) {}
    }

    struct Channel
    {
        dsp::SVF midBand, midSrcBp, midSrcLp, midHarmHp, highSrcHp;
        dsp::SVFEq highBand;
        std::array<dsp::SVF, 4> highSrcLp;
        std::array<dsp::SVF, 2> highHarmHp;
        float envM = 0.0f, envH = 0.0f;
    };

    Settings next, cur;
    double fs = 48000.0;
    int channels = 2;
    std::array<Channel, 2> ch;
    float envRel = 0.999f, detAtt = 0.01f, detRel = 0.001f, rmsCoef = 0.0001f;
    float levM = 0.0f, levH = 0.0f, rms = 0.0f;
    dsp::Smooth kMidS, kHighS, trimS, wetS;
};
} // namespace excla::air
