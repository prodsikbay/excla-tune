// EXCLA EQP1A engine: a passive program equalizer in the spirit of the Pultec EQP-1A (as the Waves PuigTec EQP-1A
// presents it), followed by its tube make-up stage.
//
// Low band (20 / 30 / 60 / 100 Hz): BOOST is a resonant 2nd-order shelf and ATTEN a gentle 1st-order shelf that
//   reaches higher up, so using both at once gives the famous Pultec curve: more weight at the selected frequency
//   with a dip just above it (about +3 dB at 60 Hz and -4 dB at 200 Hz with both at 10).
// High band: BOOST is a bell at 3 / 4 / 5 / 8 / 10 / 12 / 16 kHz whose BANDWIDTH runs from sharp (0) to broad (10);
//   ATTEN is a shelf at 5 / 10 / 20 kHz (ATTEN SEL).
// Every knob runs 0..10: low boost up to +13.5 dB, low atten -17.5 dB, high boost +16 dB, high atten -16 dB.
// The passive network adds a touch of top (about +0.8 dB) like the original; IN switches the network out but keeps the
// tube stage (a little 2nd and 3rd harmonic) and the analog noise floor (MAINS: off, or 50 / 60 Hz hum with hiss).
// All filters are modulation-stable state-variable designs whose settings glide, so moving anything is click-free.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>

namespace excla::eqp1a
{
inline constexpr float kLowFreqs[]  = { 20.0f, 30.0f, 60.0f, 100.0f };
inline constexpr float kHighFreqs[] = { 3000.0f, 4000.0f, 5000.0f, 8000.0f, 10000.0f, 12000.0f, 16000.0f };
inline constexpr float kAttenSel[]  = { 5000.0f, 10000.0f, 20000.0f };

struct Settings
{
    float lowBoost = 0.0f, lowAtten = 0.0f;   // 0..10
    int lowFreq = 1;                          // index into kLowFreqs
    float highBoost = 0.0f, bandwidth = 5.0f; // 0..10
    int highFreq = 3;                         // index into kHighFreqs
    float highAtten = 0.0f;                   // 0..10
    int attenSel = 2;                         // index into kAttenSel
    bool eqIn = true;
    int mains = 0;                            // 0 off, 1 = 50 Hz, 2 = 60 Hz
    float gainDb = 0.0f;
    bool bypassed = false;
};

struct Curves
{
    static constexpr float kLowBoostPerStep = 1.35f, kLowAttenPerStep = 1.75f;
    static constexpr float kHighBoostPerStep = 1.6f, kHighAttenPerStep = 1.6f;
    static constexpr double kBoostCorner = 2.0, kBoostQ = 1.0;   // x the selected low frequency
    static constexpr double kAttenCentre = 1.4;                  // x the selected low frequency (1st-order shelf centre)
    static constexpr double kHighShelfQ = 0.55;
    static constexpr double kNetworkTopHz = 12000.0, kNetworkTopDb = 0.8;
    static double bellQ (double bandwidth) { return 2.5 * std::pow (0.45 / 2.5, std::clamp (bandwidth, 0.0, 10.0) / 10.0); }
};

// first-order low shelf: gain g below, unity above, transition centred (geometrically) on fc
struct LowShelf1
{
    dsp::OnePole lp; float k = 0.0f;
    void set (double fc, double gainDb, double sr)
    {
        const double g = std::pow (10.0, gainDb / 20.0);
        lp.set (fc / std::sqrt (g), sr);
        k = (float) (g - 1.0);
    }
    float process (float x) noexcept { return x + k * lp.lp (x); }
};

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { set = s; }

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        for (auto* s : { &sLowBoost, &sLowAtten, &sLowFreq, &sHighBoost, &sQ, &sHighFreq, &sHighAtten, &sAttenFreq, &sEq, &sGain, &sWet, &sNoise })
            s->setTime (0.02, sr);
        for (auto& ch : st)
        {
            ch.reset();
            ch.dc.set (2.0, sr);
            ch.hissLp.set (12000.0, sr);
        }
        noiseL = dsp::Noise (0x2468ace1u);
        noiseR = dsp::Noise (0x13579bdfu);
        humPhase = 0.0;
        snap();
        updateFilters();
    }

    void reset() { for (auto& ch : st) ch.reset(); humPhase = 0.0; snap(); updateFilters(); }

    void process (float* const* ptrs, int n) noexcept
    {
        const Targets t = targets();
        const double humInc = 2.0 * dsp::kPi * (set.mains == 1 ? 50.0 : 60.0) / sr;
        double outAcc = 0.0;
        for (int start = 0; start < n; start += kSub)
        {
            const int len = std::min (kSub, n - start);
            // parameters glide per sub-block (log frequencies, dB gains)
            const float k = 1.0f - std::pow (1.0f - sLowBoost.coeff, (float) len);
            auto glide = [k] (dsp::Smooth& s, float target) { s.value += k * (target - s.value); };
            glide (sLowBoost, t.lowBoost); glide (sLowAtten, t.lowAtten); glide (sLowFreq, t.lowFreq);
            glide (sHighBoost, t.highBoost); glide (sQ, t.q); glide (sHighFreq, t.highFreq);
            glide (sHighAtten, t.highAtten); glide (sAttenFreq, t.attenFreq);
            updateFilters();
            for (int i = start; i < start + len; ++i)
            {
                const float eq = sEq.next (t.eq), gain = sGain.next (t.gain), wet = sWet.next (t.wet), nz = sNoise.next (t.noise);
                float hum = 0.0f;
                if (nz > 1.0e-7f)
                {
                    humPhase += humInc;
                    if (humPhase > 2.0 * dsp::kPi) humPhase -= 2.0 * dsp::kPi;
                    hum = (float) (std::sin (humPhase) + 0.5 * std::sin (2.0 * humPhase) + 0.3 * std::sin (3.0 * humPhase)) * kHum;
                }
                for (int c = 0; c < channels; ++c)
                {
                    float* d = ptrs[c];
                    if (d == nullptr) continue;
                    auto& ch = st[(size_t) c];
                    const float dry = d[i];
                    // passive network (IN crossfades it in and out)
                    float y = ch.lowBoost.process (dry);
                    y = ch.lowAtten.process (y);
                    y = ch.highBoost.process (y);
                    y = ch.highAtten.process (y);
                    y = ch.network.process (y);
                    y = dry + eq * (y - dry);
                    // tube make-up stage
                    y = ch.dc.process (y + kTube2 * y * y - kTube3 * y * y * y);
                    if (nz > 1.0e-7f) y += nz * (ch.hissLp.lp ((c == 0 ? noiseL : noiseR).next()) * kHiss + hum);
                    y *= gain;
                    y = dry + wet * (y - dry);
                    outAcc += std::abs (y);
                    d[i] = y;
                }
            }
        }
        lastOut = outAcc / (double) std::max (1, n * channels);
    }

    double levelOut() const noexcept { return lastOut; }

private:
    static constexpr int kSub = 16;
    static constexpr float kTube2 = 0.012f, kTube3 = 0.006f;
    static constexpr float kHum = 4.0e-5f, kHiss = 5.0e-5f;

    struct Targets { float lowBoost, lowAtten, lowFreq, highBoost, q, highFreq, highAtten, attenFreq, eq, gain, wet, noise; };
    Targets targets() const noexcept
    {
        Targets t {};
        t.lowBoost = Curves::kLowBoostPerStep * std::clamp (set.lowBoost, 0.0f, 10.0f);
        t.lowAtten = -Curves::kLowAttenPerStep * std::clamp (set.lowAtten, 0.0f, 10.0f);
        t.lowFreq = std::log (kLowFreqs[std::clamp (set.lowFreq, 0, 3)]);
        t.highBoost = Curves::kHighBoostPerStep * std::clamp (set.highBoost, 0.0f, 10.0f);
        t.q = std::log ((float) Curves::bellQ (set.bandwidth));
        t.highFreq = std::log (kHighFreqs[std::clamp (set.highFreq, 0, 6)]);
        t.highAtten = -Curves::kHighAttenPerStep * std::clamp (set.highAtten, 0.0f, 10.0f);
        t.attenFreq = std::log (kAttenSel[std::clamp (set.attenSel, 0, 2)]);
        t.eq = set.eqIn ? 1.0f : 0.0f;
        t.gain = dsp::dbToGain (set.gainDb);
        t.wet = set.bypassed ? 0.0f : 1.0f;
        t.noise = set.mains == 0 ? 0.0f : 1.0f;
        return t;
    }
    void snap()
    {
        const Targets t = targets();
        sLowBoost.reset (t.lowBoost); sLowAtten.reset (t.lowAtten); sLowFreq.reset (t.lowFreq);
        sHighBoost.reset (t.highBoost); sQ.reset (t.q); sHighFreq.reset (t.highFreq);
        sHighAtten.reset (t.highAtten); sAttenFreq.reset (t.attenFreq);
        sEq.reset (t.eq); sGain.reset (t.gain); sWet.reset (t.wet); sNoise.reset (t.noise);
    }
    void updateFilters()
    {
        const double fLo = std::exp ((double) sLowFreq.value), fHi = std::exp ((double) sHighFreq.value), fAt = std::exp ((double) sAttenFreq.value);
        for (auto& ch : st)
        {
            ch.lowBoost.set (dsp::SVFEq::Type::LowShelf, fLo * Curves::kBoostCorner, Curves::kBoostQ, sLowBoost.value, sr);
            ch.lowAtten.set (fLo * Curves::kAttenCentre, sLowAtten.value, sr);
            ch.highBoost.set (dsp::SVFEq::Type::Bell, fHi, std::exp ((double) sQ.value), sHighBoost.value, sr);
            ch.highAtten.set (dsp::SVFEq::Type::HighShelf, fAt, Curves::kHighShelfQ, sHighAtten.value, sr);
            ch.network.set (dsp::SVFEq::Type::HighShelf, Curves::kNetworkTopHz, 0.5, Curves::kNetworkTopDb, sr);
        }
    }

    struct Channel
    {
        dsp::SVFEq lowBoost, highBoost, highAtten, network;
        LowShelf1 lowAtten;
        dsp::DCBlock dc;
        dsp::OnePole hissLp;
        void reset() { lowBoost.reset(); highBoost.reset(); highAtten.reset(); network.reset(); lowAtten.lp.reset(); dc.reset(); hissLp.reset(); }
    };

    Settings set;
    double sr = 48000.0;
    int channels = 2;
    std::array<Channel, 2> st;
    dsp::Smooth sLowBoost, sLowAtten, sLowFreq, sHighBoost, sQ, sHighFreq, sHighAtten, sAttenFreq, sEq, sGain, sWet, sNoise;
    dsp::Noise noiseL, noiseR;
    double humPhase = 0.0;
    double lastOut = 0.0;
};
} // namespace excla::eqp1a
