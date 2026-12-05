// EXCLA CHANNEL engine: a console channel strip in the spirit of the SSL 4000 E channel (as the Waves SSL EV2 Channel
// presents it).
//
// Input:     polarity, -20 dB pad, LINE trim (+-20 dB); ANALOG adds the preamp's saturation, driven by MIC (0..50,
//            up to 15 dB of drive, level-compensated).
// Filters:   18 dB/oct highpass (16..350 Hz) and 12 dB/oct lowpass (12..3.5 kHz), each with an OUT position.
// EQ:        four bands, +-15 dB: LF shelf (or bell) 30..450 Hz, LMF bell 0.2..2.5 kHz, HMF bell 0.6..7 kHz,
//            HF shelf (or bell) 1.5..16 kHz; mid bands have a narrow / wide Q. EQ TYPE E (brown) keeps a constant Q;
//            G (black) narrows the bells as the gain rises and gives the shelves a little overshoot.
// Dynamics:  compressor (ratio 1..20, threshold +10..-20, release 0.1..4 s, fast attack, soft knee, automatic make-up)
//            and expander / gate (range 0..40 dB, threshold -30..+5, release, fast attack), linked across channels.
// Routing:   dynamics before the EQ (filters with the EQ); SPLIT moves the filters ahead of the dynamics; DYN TO CH OUT
//            moves the dynamics after the EQ; EQ TO DYN S.C puts the EQ in the dynamics side chain instead.
// Output:    fader -inf..+12 dB. Everything glides, so automation and switching are click-free.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>

namespace excla::channel
{
struct Settings
{
    float lineDb = 0.0f, mic = 25.0f;
    bool analog = true, pad = false, phase = false;
    float hpfHz = 10.0f, lpfHz = 22000.0f;      // <= 15 Hz / >= 20 kHz = OUT
    bool split = false;
    bool typeG = false, eqIn = true;
    float hfDb = 0, hfHz = 8000, lmfDb = 0, lmfHz = 1000, hmfDb = 0, hmfHz = 3000, lfDb = 0, lfHz = 200;
    bool hfBell = false, lfBell = false, hmfNarrow = false, lmfNarrow = false;
    bool eqToSidechain = false, dynToOut = false;
    float ratio = 4.0f, compThreshDb = 10.0f, compReleaseS = 0.4f; bool compFast = false;
    float gateRangeDb = 0.0f, gateThreshDb = -30.0f, gateReleaseS = 0.4f; bool gateFast = false, gateMode = false;
    float outputDb = 0.0f;                     // <= -60 = -inf
    bool bypassed = false;
};

struct Tuning
{
    static constexpr float kThreshOffsetDb = -10.0f;    // knob 0 dB = -10 dBFS
    static constexpr float kKneeDb = 4.0f;
    static constexpr float kMakeup = 0.5f;               // share of the static reduction at 0 dBFS given back
    static constexpr float kMaxDriveDb = 15.0f;          // MIC 50 (the drive follows MIC^1.5)
    static constexpr double kBellQ = 0.8;
    static constexpr double kNarrowQ = 2.0, kWideQ = 0.7;
    static double gQ (double baseQ, double gainDb) { return baseQ * (1.0 + 1.2 * std::abs (gainDb) / 15.0); }
};

inline float preamp (float x) noexcept   // smooth, slightly asymmetric
{
    const float u = x + 0.03f * x * x;
    return u / std::sqrt (1.0f + 0.1f * u * u);
}

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { set = s; }

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        for (auto* s : allSmoothers()) s->setTime (0.02, sr);
        for (auto& ch : st) ch.reset();
        for (auto& d : dcs) { d.set (2.0, sr); d.reset(); }
        compEnv = 0.0f; compGr = gateGr = 0.0f; gateOpen = false;
        snap();
        update();
    }

    void process (float* const* ptrs, int n) noexcept
    {
        const Targets t = targets();
        const float compAtt = dsp::onePoleCoeff (set.compFast ? 0.0005 : 0.005, sr);
        const float compRel = dsp::onePoleCoeff (std::max (0.05f, set.compReleaseS), sr);
        const float gateAtt = dsp::onePoleCoeff (set.gateFast ? 0.0001 : 0.0015, sr);
        const float gateRel = dsp::onePoleCoeff (std::max (0.05f, set.gateReleaseS), sr);
        const float detRel = dsp::onePoleCoeff (0.01, sr);
        const bool compOn = set.compThreshDb < 9.95f && set.ratio > 1.01f;
        const bool gateOn = set.gateRangeDb > 0.05f;
        const float compThr = set.compThreshDb + Tuning::kThreshOffsetDb, gateThr = set.gateThreshDb + Tuning::kThreshOffsetDb;
        const float slope = 1.0f - 1.0f / std::max (1.0f, set.ratio);
        const float makeupDb = compOn ? Tuning::kMakeup * std::max (0.0f, -compThr) * slope : 0.0f;
        double inAcc[2] {}, outAcc[2] {}; float inPk[2] {}, outPk[2] {};
        float grMax = 0.0f;

        for (int start = 0; start < n; start += kSub)
        {
            const int len = std::min (kSub, n - start);
            const float k = 1.0f - std::pow (1.0f - sHf.coeff, (float) len);
            auto glide = [k] (dsp::Smooth& s, float target) { s.value += k * (target - s.value); };
            glide (sHf, t.hf); glide (sHfF, t.hfF); glide (sHmf, t.hmf); glide (sHmfF, t.hmfF); glide (sHmfQ, t.hmfQ);
            glide (sLmf, t.lmf); glide (sLmfF, t.lmfF); glide (sLmfQ, t.lmfQ); glide (sLf, t.lf); glide (sLfF, t.lfF);
            glide (sHpf, t.hpf); glide (sLpf, t.lpf);
            update();
            for (int i = start; i < start + len; ++i)
            {
                const float inG = sIn.next (t.in), drive = sDrive.next (t.drive), an = sAnalog.next (t.analog);
                const float hpOn = sHpfOn.next (t.hpfOn), lpOn = sLpfOn.next (t.lpfOn), eqMix = sEq.next (t.eq);
                const float outG = sOut.next (t.out), wet = sWet.next (t.wet), makeup = sMakeup.next (dsp::dbToGain (makeupDb));
                float x[2] {}, dry[2] {};
                for (int c = 0; c < channels; ++c)
                {
                    dry[c] = ptrs[c][i];
                    float v = dry[c] * inG;
                    inAcc[c] += std::abs (v); inPk[c] = std::max (inPk[c], std::abs (v));
                    // preamp
                    const float sat = dcs[(size_t) c].process (preamp (v * drive) / drive);
                    v += an * (sat - v);
                    x[c] = v;
                }
                // per-channel processing stages
                auto filters = [&] (int c, float v)
                {
                    auto& ch = st[(size_t) c];
                    const float h = ch.hpf2.hp (ch.hpf1.hp (v));
                    v += hpOn * (h - v);
                    const float l = ch.lpf.lp (v);
                    return v + lpOn * (l - v);
                };
                auto eq = [&] (int c, float v)
                {
                    auto& ch = st[(size_t) c];
                    const float e = ch.hf.process (ch.hmf.process (ch.lmf.process (ch.lf.process (v))));
                    return v + eqMix * (e - v);
                };
                auto scEq = [&] (int c, float v)
                {
                    auto& ch = st[(size_t) c];
                    return ch.schf.process (ch.schmf.process (ch.sclmf.process (ch.sclf.process (v))));
                };

                for (int c = 0; c < channels; ++c)
                    if (set.split) x[c] = filters (c, x[c]);
                // before the dynamics (unless they go to the channel output)
                if (set.dynToOut)
                    for (int c = 0; c < channels; ++c)
                    {
                        if (! set.split) x[c] = filters (c, x[c]);
                        if (! set.eqToSidechain) x[c] = eq (c, x[c]);
                    }

                // dynamics: linked detector (peak), optionally through the EQ
                float det = 0.0f;
                for (int c = 0; c < channels; ++c)
                {
                    const float s = set.eqToSidechain ? scEq (c, x[c]) : x[c];
                    det = std::max (det, std::abs (s));
                }
                float grDb = 0.0f;
                if (compOn || gateOn)
                {
                    compEnv = det > compEnv ? det : compEnv + detRel * (det - compEnv);
                    const float lvl = dsp::gainToDb (compEnv, -120.0f);
                    if (compOn)
                    {
                        const float over = lvl - compThr, kh = Tuning::kKneeDb * 0.5f;
                        const float target = over <= -kh ? 0.0f : over >= kh ? over * slope : slope * (over + kh) * (over + kh) / (2.0f * Tuning::kKneeDb);
                        compGr += (target > compGr ? compAtt : compRel) * (target - compGr);
                    }
                    else compGr += compRel * (0.0f - compGr);
                    if (gateOn)
                    {
                        float target;
                        if (set.gateMode)
                        {
                            if (lvl > gateThr) gateOpen = true; else if (lvl < gateThr - 4.0f) gateOpen = false;
                            target = gateOpen ? 0.0f : set.gateRangeDb;
                        }
                        else target = std::min (set.gateRangeDb, std::max (0.0f, (gateThr - lvl) * 1.0f)); // 1:2 expansion
                        gateGr += (target < gateGr ? gateAtt : gateRel) * (target - gateGr);
                    }
                    else gateGr += gateRel * (0.0f - gateGr);
                    grDb = compGr + gateGr;
                }
                else { compGr = gateGr = 0.0f; }
                grMax = std::max (grMax, grDb);
                const float dynG = dsp::dbToGain (-grDb) * makeup;

                for (int c = 0; c < channels; ++c)
                {
                    float v = x[c] * dynG;
                    if (! set.dynToOut)
                    {
                        if (! set.split) v = filters (c, v);
                        if (! set.eqToSidechain) v = eq (c, v);
                    }
                    v *= outG;
                    v = dry[c] + wet * (v - dry[c]);
                    outAcc[c] += std::abs (v); outPk[c] = std::max (outPk[c], std::abs (v));
                    ptrs[c][i] = v;
                }
            }
        }
        for (int c = 0; c < 2; ++c)
        {
            const int cc = std::min (c, channels - 1);
            peakIn[c] = inPk[cc]; peakOut[c] = outPk[cc];
        }
        lastGr = grMax;
    }

    float inputPeak (int c) const noexcept { return peakIn[c & 1]; }
    float outputPeak (int c) const noexcept { return peakOut[c & 1]; }
    float gainReductionDb() const noexcept { return lastGr; }

private:
    static constexpr int kSub = 16;

    struct Targets { float in, drive, analog, hpf, lpf, hpfOn, lpfOn, eq, hf, hfF, hmf, hmfF, hmfQ, lmf, lmfF, lmfQ, lf, lfF, out, wet; };
    Targets targets() const noexcept
    {
        Targets t {};
        t.in = dsp::dbToGain (set.lineDb) * (set.pad ? 0.1f : 1.0f) * (set.phase ? -1.0f : 1.0f);
        t.drive = dsp::dbToGain (Tuning::kMaxDriveDb * std::pow (std::clamp (set.mic, 0.0f, 50.0f) / 50.0f, 1.5f));
        t.analog = set.analog ? 1.0f : 0.0f;
        t.hpfOn = set.hpfHz > 15.0f ? 1.0f : 0.0f;
        t.lpfOn = set.lpfHz < 20000.0f ? 1.0f : 0.0f;
        t.hpf = std::log (std::clamp (set.hpfHz, 16.0f, 350.0f));
        t.lpf = std::log (std::clamp (set.lpfHz, 3500.0f, 20000.0f));
        t.eq = set.eqIn ? 1.0f : 0.0f;
        t.hf = set.hfDb; t.hfF = std::log (set.hfHz);
        t.hmf = set.hmfDb; t.hmfF = std::log (set.hmfHz); t.hmfQ = (float) (set.hmfNarrow ? Tuning::kNarrowQ : Tuning::kWideQ);
        t.lmf = set.lmfDb; t.lmfF = std::log (set.lmfHz); t.lmfQ = (float) (set.lmfNarrow ? Tuning::kNarrowQ : Tuning::kWideQ);
        t.lf = set.lfDb; t.lfF = std::log (set.lfHz);
        t.out = set.outputDb <= -59.9f ? 0.0f : dsp::dbToGain (set.outputDb);
        t.wet = set.bypassed ? 0.0f : 1.0f;
        return t;
    }
    std::array<dsp::Smooth*, 21> allSmoothers()
    {
        return { &sIn, &sDrive, &sAnalog, &sHpfOn, &sLpfOn, &sEq, &sOut, &sWet, &sMakeup, &sHf, &sHfF, &sHmf, &sHmfF, &sHmfQ,
                 &sLmf, &sLmfF, &sLmfQ, &sLf, &sLfF, &sHpf, &sLpf };
    }
    void snap()
    {
        const Targets t = targets();
        sIn.reset (t.in); sDrive.reset (t.drive); sAnalog.reset (t.analog); sHpfOn.reset (t.hpfOn); sLpfOn.reset (t.lpfOn);
        sEq.reset (t.eq); sOut.reset (t.out); sWet.reset (t.wet); sMakeup.reset (1.0f);
        sHf.reset (t.hf); sHfF.reset (t.hfF); sHmf.reset (t.hmf); sHmfF.reset (t.hmfF); sHmfQ.reset (t.hmfQ);
        sLmf.reset (t.lmf); sLmfF.reset (t.lmfF); sLmfQ.reset (t.lmfQ); sLf.reset (t.lf); sLfF.reset (t.lfF);
        sHpf.reset (t.hpf); sLpf.reset (t.lpf);
    }
    void update()
    {
        using T = dsp::SVFEq::Type;
        const bool g = set.typeG;
        const double hfHz = std::exp ((double) sHfF.value), hmfHz = std::exp ((double) sHmfF.value);
        const double lmfHz = std::exp ((double) sLmfF.value), lfHz = std::exp ((double) sLfF.value);
        const double shelfQ = g ? 1.0 : 0.7071;
        auto bellQ = [g] (double q, double gain) { return g ? Tuning::gQ (q, gain) : q; };
        for (auto& ch : st)
        {
            ch.hf.set (set.hfBell ? T::Bell : T::HighShelf, hfHz, set.hfBell ? bellQ (Tuning::kBellQ, sHf.value) : shelfQ, sHf.value, sr);
            ch.hmf.set (T::Bell, hmfHz, bellQ (sHmfQ.value, sHmf.value), sHmf.value, sr);
            ch.lmf.set (T::Bell, lmfHz, bellQ (sLmfQ.value, sLmf.value), sLmf.value, sr);
            ch.lf.set (set.lfBell ? T::Bell : T::LowShelf, lfHz, set.lfBell ? bellQ (Tuning::kBellQ, sLf.value) : shelfQ, sLf.value, sr);
            if (set.eqToSidechain)
            {
                // the side-chain EQ takes the same coefficients but keeps its own filter state
                auto copy = [] (dsp::SVFEq& d, const dsp::SVFEq& s) { const double a = d.ic1, b = d.ic2; d = s; d.ic1 = a; d.ic2 = b; };
                copy (ch.schf, ch.hf); copy (ch.schmf, ch.hmf); copy (ch.sclmf, ch.lmf); copy (ch.sclf, ch.lf);
            }
            ch.hpf1.set (std::exp ((double) sHpf.value), sr);
            ch.hpf2.set (std::exp ((double) sHpf.value), 1.0, sr);
            ch.lpf.set (std::exp ((double) sLpf.value), 0.70710678, sr);
        }
    }

    struct Channel
    {
        dsp::SVFEq hf, hmf, lmf, lf, schf, schmf, sclmf, sclf;
        dsp::OnePole hpf1;
        dsp::SVF hpf2, lpf;
        void reset() { for (auto* f : { &hf, &hmf, &lmf, &lf, &schf, &schmf, &sclmf, &sclf }) f->reset(); hpf1.reset(); hpf2.reset(); lpf.reset(); }
    };

    Settings set;
    double sr = 48000.0;
    int channels = 2;
    std::array<Channel, 2> st;
    std::array<dsp::DCBlock, 2> dcs;
    dsp::Smooth sIn, sDrive, sAnalog, sHpfOn, sLpfOn, sEq, sOut, sWet, sMakeup, sHf, sHfF, sHmf, sHmfF, sHmfQ, sLmf, sLmfF, sLmfQ, sLf, sLfF, sHpf, sLpf;
    float compEnv = 0.0f, compGr = 0.0f, gateGr = 0.0f;
    bool gateOpen = false;
    float peakIn[2] {}, peakOut[2] {}, lastGr = 0.0f;
};
} // namespace excla::channel
