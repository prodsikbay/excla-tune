// EXCLA EXCITER engine: a vintage aural exciter in the spirit of the Waves Aphex Vintage Aural Exciter.
//
// Signal flow (per channel):
//   input gain -> "tube" main path (a touch of 2nd harmonic, DC blocked)
//              -> sidechain: 3rd-order highpass at 3 kHz -> harmonics generator (2nd + 3rd harmonics that track the
//                 sidechain level) -> 2 kHz highpass;  plus the linear highpassed signal
//   MODE  BP   : the main path only (the hardware's bypass, colour included)
//         MIX1 : main + AX MIX x (in-phase 2nd-order highpass + harmonics): a smooth lift of presence and air
//         MIX2 : main - AX MIX x (3rd-order highpass) + harmonics: the original's phase-cancelling mix, subtle at low
//                settings, a dip in the top end in the middle (about 4.5 to 7.2) and a strong, edgy lift above
//         AX   : the processed (AX) signal alone, for an aux send / return
//   -> analog noise (hiss + 50/60 Hz hum, OFF .. ORIG level) -> output gain
// Every setting change is smoothed; the power switch crossfades to the untouched input.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>

namespace excla::exciter
{
enum class Mode { BP = 0, Mix1, Mix2, AX };

struct Settings
{
    Mode mode = Mode::Mix1;
    float axMix = 6.0f;        // 0 .. 10
    float inputDb = 0.0f, outputDb = 0.0f;
    int analog = 0;            // 0 off, 1 = 50 Hz mains, 2 = 60 Hz mains
    float noise = 0.75f;       // 0 (OFF) .. 1 (ORIG)
    bool bypassed = false;
};

struct Tuning
{
    static constexpr double kSideHz = 3000.0;    // sidechain highpass
    static constexpr double kHarmHpHz = 2000.0;  // after the harmonics generator
    static constexpr float kTube = 0.025f;       // 2nd harmonic of the main path
    static constexpr float kHarm = 0.35f;        // harmonics level relative to the sidechain
    static constexpr float kHissOrig = 1.0e-4f;  // white-noise peak at ORIG (about -80 dBFS RMS after the filter)
    static constexpr float kHumOrig = 6.0e-5f;   // hum peak at ORIG (about -84 dBFS)
    static constexpr float kNoiseRangeDb = 36.0f;

    // MIX1: in-phase amount for an AX MIX setting
    static float mix1Linear (float m) noexcept { return 0.07f * m; }
    static float mix1Harm (float m) noexcept { return 0.07f * m * kHarm; }
    // MIX2: amount of the (inverted) 3rd-order highpass path: subtle -> dip -> strong
    static float mix2Linear (float m) noexcept
    {
        static constexpr float xs[] = { 0.0f, 4.5f, 5.85f, 7.2f, 10.0f };
        static constexpr float ys[] = { 0.0f, 0.3f, 1.0f, 2.0f, 3.5f };
        m = std::clamp (m, 0.0f, 10.0f);
        for (int i = 1; i < 5; ++i)
            if (m <= xs[i]) return ys[i - 1] + (ys[i] - ys[i - 1]) * (m - xs[i - 1]) / (xs[i] - xs[i - 1]);
        return ys[4];
    }
    static float mix2Harm (float m) noexcept { return 0.03f * m; }
    static float noiseGain (float n) noexcept { return n <= 0.001f ? 0.0f : dsp::dbToGain (-kNoiseRangeDb * (1.0f - n)); }
};

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { set = s; }

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        for (int c = 0; c < 2; ++c)
        {
            auto& ch = st[(size_t) c];
            ch.side1.set (Tuning::kSideHz, sr);
            ch.side2.set (Tuning::kSideHz, 1.0, sr);         // 1st + Q 1 = 3rd-order Butterworth
            ch.lin2.set (Tuning::kSideHz, 0.70710678, sr);   // 2nd-order Butterworth
            ch.harmHp.set (Tuning::kHarmHpHz, 0.70710678, sr);
            ch.dc.set (8.0, sr);
            ch.env.set (0.0003, 0.030, sr);
            ch.hissLp.set (11000.0, sr);
            ch.reset();
        }
        noiseL = dsp::Noise (0x1234567u);
        noiseR = dsp::Noise (0x89abcdefu);
        for (auto* s : { &gIn, &gOut, &cMain, &cLin2, &cLin3, &cHarm, &cNoise, &cWet })
            s->setTime (0.015, sr);
        humPhase = 0.0;
        snapSmoothers();
    }

    void reset()
    {
        for (auto& ch : st) ch.reset();
        humPhase = 0.0;
        snapSmoothers();
    }

    // process in place; ptrs[1] may be null for mono
    void process (float* const* ptrs, int n) noexcept
    {
        const Targets t = targets();
        const double humInc = 2.0 * dsp::kPi * (set.analog == 1 ? 50.0 : 60.0) / sr;
        double inAcc = 0.0, outAcc = 0.0, axAcc = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const float gi = gIn.next (t.in), go = gOut.next (t.out);
            const float main = cMain.next (t.main), lin2 = cLin2.next (t.lin2), lin3 = cLin3.next (t.lin3), harm = cHarm.next (t.harm);
            const float nz = cNoise.next (t.noise), wet = cWet.next (t.wet);
            float hum = 0.0f;
            if (nz > 1.0e-7f)
            {
                humPhase += humInc;
                if (humPhase > 2.0 * dsp::kPi) humPhase -= 2.0 * dsp::kPi;
                hum = (float) (std::sin (humPhase) + 0.45 * std::sin (2.0 * humPhase) + 0.25 * std::sin (3.0 * humPhase)) * Tuning::kHumOrig;
            }
            for (int c = 0; c < channels; ++c)
            {
                float* d = ptrs[c];
                if (d == nullptr) continue;
                auto& ch = st[(size_t) c];
                const float dry = d[i];
                const float x = dry * gi;
                inAcc += std::abs (x);

                // main path: a gentle "tube" stage
                const float m = ch.dc.process (x + Tuning::kTube * x * x);

                // sidechain
                const float s = ch.side2.hp (ch.side1.hp (x));      // 3rd-order highpass
                const float e = ch.env.process (s);
                const float u = e > 1.0e-9f ? std::clamp (s / e, -1.0f, 1.0f) : 0.0f;
                const float h = ch.harmHp.hp (e * (0.55f * (2.0f * u * u - 1.0f) + 0.45f * (4.0f * u * u * u - 3.0f * u)));
                const float l2 = ch.lin2.hp (x);
                const float ax = lin2 * l2 - lin3 * s + harm * h;   // the AX (processed) signal
                axAcc += std::abs (ax);

                float y = main * m + ax;
                if (nz > 1.0e-7f)
                {
                    const float w = (c == 0 ? noiseL : noiseR).next();
                    y += nz * (ch.hissLp.lp (w) * Tuning::kHissOrig * 1.7f + hum);
                }
                y *= go;
                y = dry + wet * (y - dry);          // power switch crossfade
                outAcc += std::abs (y);
                d[i] = y;
            }
        }
        const double norm = 1.0 / (double) std::max (1, n * channels);
        lastIn = inAcc * norm; lastOut = outAcc * norm; lastAx = axAcc * norm;
    }

    // average rectified levels of the last block (for the VU meter)
    double levelIn() const noexcept { return lastIn; }
    double levelOut() const noexcept { return lastOut; }
    double levelAx() const noexcept { return lastAx; }

private:
    struct Targets { float in, out, main, lin2, lin3, harm, noise, wet; };
    Targets targets() const noexcept
    {
        Targets t {};
        t.in = dsp::dbToGain (set.inputDb);
        t.out = dsp::dbToGain (set.outputDb);
        const float m = std::clamp (set.axMix, 0.0f, 10.0f);
        t.main = set.mode == Mode::AX ? 0.0f : 1.0f;
        switch (set.mode)
        {
            case Mode::BP:   t.lin2 = 0; t.lin3 = 0; t.harm = 0; break;
            case Mode::Mix1: t.lin2 = Tuning::mix1Linear (m); t.lin3 = 0; t.harm = Tuning::mix1Harm (m); break;
            case Mode::Mix2: t.lin2 = 0; t.lin3 = Tuning::mix2Linear (m); t.harm = Tuning::mix2Harm (m); break;
            case Mode::AX:   t.lin2 = 1.0f; t.lin3 = 0; t.harm = Tuning::kHarm; break;
        }
        t.noise = set.analog == 0 ? 0.0f : Tuning::noiseGain (set.noise);
        t.wet = set.bypassed ? 0.0f : 1.0f;
        return t;
    }
    void snapSmoothers()
    {
        const Targets t = targets();
        gIn.reset (t.in); gOut.reset (t.out); cMain.reset (t.main); cLin2.reset (t.lin2); cLin3.reset (t.lin3);
        cHarm.reset (t.harm); cNoise.reset (t.noise); cWet.reset (t.wet);
    }

    struct Channel
    {
        dsp::OnePole side1, hissLp;
        dsp::SVF side2, lin2, harmHp;
        dsp::DCBlock dc;
        dsp::Envelope env;
        void reset() { side1.reset(); hissLp.reset(); side2.reset(); lin2.reset(); harmHp.reset(); dc.reset(); env.reset(); }
    };

    Settings set;
    double sr = 48000.0;
    int channels = 2;
    std::array<Channel, 2> st;
    dsp::Noise noiseL, noiseR;
    dsp::Smooth gIn, gOut, cMain, cLin2, cLin3, cHarm, cNoise, cWet;
    double humPhase = 0.0;
    double lastIn = 0.0, lastOut = 0.0, lastAx = 0.0;
};
} // namespace excla::exciter
