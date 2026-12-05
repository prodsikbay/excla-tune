// EXCLA MV2 engine: low level and high level compression in series, in the spirit of the Waves MV2.
//
// LOW LEVEL (0..48) is upward compression: material below its threshold is raised, louder material is left alone.
// One fader sets both the threshold (LOW - 48 dBFS: higher fader, higher threshold) and the most it may add (LOW dB);
// below the threshold the boost grows 0.6 dB for every dB the signal sits under it, with a 6 dB knee. Very quiet
// material (below -70 dBFS: hiss between takes, digital silence) is left alone so the floor is not pulled up.
// HIGH LEVEL (0..-48 dBFS) is the threshold of a 4:1 soft-knee compressor with automatic makeup gain, so a peak at
// 0 dBFS still comes out at 0 dBFS and everything under it comes up. OUTPUT trims the result (0..-48 dB).
// The detectors look 2 ms ahead (the reported latency), so the boost has dropped before a loud note arrives. Left and
// right share one gain. The meters: the boost (0..48 dB), the cut (0..48 dB), their maxima, and the output level.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>
#include <atomic>

namespace excla::mv2
{
struct Settings
{
    float low = 0.0f;    // 0..48: upward compression
    float high = 0.0f;   // 0..-48 dBFS: compression threshold (with makeup)
    float out = 0.0f;    // 0..-48 dB
    bool bypassed = false;
};

inline constexpr float kRatio = 4.0f, kHighKnee = 8.0f, kLowSlope = 0.6f, kLowKnee = 6.0f;

// the boost the low level stage adds at a (peak) level in dBFS
inline float lowBoostDb (float low, float levelDb) noexcept
{
    low = std::clamp (low, 0.0f, 48.0f);
    if (low <= 0.0f) return 0.0f;
    const float under = (low - 48.0f) - levelDb;   // dB below the threshold
    float b;
    if (under <= -0.5f * kLowKnee) b = 0.0f;
    else if (under < 0.5f * kLowKnee) { const float u = under + 0.5f * kLowKnee; b = kLowSlope * u * u / (2.0f * kLowKnee); }
    else b = kLowSlope * under;
    b = std::min (b, low);
    // leave the very quiet floor alone (fades out from -70 to -80 dBFS)
    return b * std::clamp ((levelDb + 80.0f) / 10.0f, 0.0f, 1.0f);
}

// the cut the high level stage makes at a (peak) level in dBFS
inline float highCutDb (float high, float levelDb) noexcept
{
    high = std::clamp (high, -48.0f, 0.0f);
    if (high >= 0.0f) return 0.0f;   // 0 is off
    const float knee = std::min (kHighKnee, -2.0f * high);   // narrows to nothing at 0 dBFS, so 0 is off
    const float over = levelDb - high;
    if (over <= -0.5f * knee) return 0.0f;
    if (over < 0.5f * knee) { const float u = over + 0.5f * knee; return (1.0f - 1.0f / kRatio) * u * u / (2.0f * knee); }
    return (1.0f - 1.0f / kRatio) * over;
}

// automatic makeup: what the compressor takes from a peak at 0 dBFS
inline float makeupDb (float high) noexcept { return highCutDb (high, 0.0f); }

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }
    int latency() const noexcept { return look; }

    void prepare (double sr, int numChannels)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        look = std::max (1, (int) std::lround (0.002 * sampleRate));
        for (auto& d : delay) d.prepare (look + 8);
        auto coef = [this] (double sec) { return (float) (1.0 - std::exp (-1.0 / (sec * sampleRate))); };
        envRel = (float) std::exp (-1.0 / (0.12 * sampleRate));
        lowDown = coef (0.0005); lowUp = coef (0.15);       // the boost drops at once, comes back slowly
        highAtt = coef (0.00035); highRel = coef (0.12);
        env = 0.0f; boost = 0.0f; cut = 0.0f;
        cur = next;
        outS.setTime (0.03, sampleRate); outS.reset (dsp::dbToGain (cur.out));
        makeS.setTime (0.05, sampleRate); makeS.reset (dsp::dbToGain (makeupDb (cur.high)));
        boostNow.store (0.0f); cutNow.store (0.0f); outPeak.store (0.0f);
        clearMaxima();
    }

    void process (float* const* io, int n) noexcept
    {
        cur = next;
        if (resetMax.exchange (false)) { maxBoost = 0.0f; maxCut = 0.0f; maxOut = 0.0f; }
        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        const float outT = dsp::dbToGain (std::clamp (cur.out, -48.0f, 0.0f)), makeT = dsp::dbToGain (makeupDb (cur.high));
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x0 = L[i], x1 = R != nullptr ? R[i] : x0;
            // the detector hears the signal 2 ms before the gain is applied to it
            const float a = std::max (std::abs (x0), channels > 1 ? std::abs (x1) : 0.0f);
            env = a > env ? a : env * envRel;
            const float lev = 20.0f * std::log10 (env + 1.0e-12f);
            const float bT = lowBoostDb (cur.low, lev);
            boost += (bT < boost ? lowDown : lowUp) * (bT - boost);
            // the compressor hears the boosted level; while the boost is falling it hears where it is falling to
            const float cT = highCutDb (cur.high, lev + std::min (boost, bT));
            cut += (cT > cut ? highAtt : highRel) * (cT - cut);
            const float d0 = delay[0].readInt (look), d1 = delay[1].readInt (look);
            delay[0].push (x0); delay[1].push (x1);
            float y0, y1;
            if (cur.bypassed) { y0 = d0; y1 = d1; }
            else
            {
                const float g = dsp::dbToGain (boost - cut) * makeS.next (makeT) * outS.next (outT);
                y0 = d0 * g; y1 = d1 * g;
            }
            L[i] = y0; if (R != nullptr) R[i] = channels > 1 ? y1 : y0;
            pk = std::max (pk, std::max (std::abs (y0), channels > 1 ? std::abs (y1) : 0.0f));
        }
        const float b = cur.bypassed ? 0.0f : boost, c = cur.bypassed ? 0.0f : cut;
        boostNow.store (b); cutNow.store (c);
        maxBoost = std::max (maxBoost, b); maxCut = std::max (maxCut, c); maxOut = std::max (maxOut, pk);
        maxBoostShown.store (maxBoost); maxCutShown.store (maxCut); maxOutShown.store (maxOut);
        outPeak.store (pk);
    }

    void clearMaxima() noexcept { resetMax.store (true); maxBoostShown.store (0.0f); maxCutShown.store (0.0f); maxOutShown.store (0.0f); }

    // for the meters (written on the audio thread, read by the interface)
    std::atomic<float> boostNow { 0.0f }, cutNow { 0.0f }, outPeak { 0.0f };
    std::atomic<float> maxBoostShown { 0.0f }, maxCutShown { 0.0f }, maxOutShown { 0.0f };

private:
    Settings next, cur;
    double sampleRate = 48000.0;
    int channels = 2, look = 96;
    std::array<dsp::DelayLine, 2> delay;
    float env = 0.0f, boost = 0.0f, cut = 0.0f, envRel = 0.9998f, lowDown = 0.01f, lowUp = 0.0001f, highAtt = 0.01f, highRel = 0.0002f;
    float maxBoost = 0.0f, maxCut = 0.0f, maxOut = 0.0f;
    std::atomic<bool> resetMax { false };
    dsp::Smooth outS, makeS;
};
} // namespace excla::mv2
