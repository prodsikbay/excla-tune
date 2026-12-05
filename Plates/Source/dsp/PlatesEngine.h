// EXCLA PLATES engine: four plate reverbs (A-D) in the spirit of the Waves / Abbey Road Reverb Plates.
//
// Input fader -> (bass cut, drive) -> pre-delay -> the plate -> treble -> dry / wet -> collapse -> output faders.
// The plate is a figure-of-eight allpass / delay tank (after Jon Dattorro's plate topology): mono in, stereo out,
// with slowly modulated allpasses so the tail stays smooth. The four plates differ in size, high-frequency damping,
// modulation, tone and in how the DAMPER (0-10) maps to decay time: A is the longest, C the shortest.
// BASS CUT (0-3) is a high-pass on the plate's input, TREBLE a high shelf on the return (both with EQ on).
// DRIVE models the driver amplifier's saturation; ANALOG adds the plates' hum and hiss (off at 0).
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>

namespace excla::plates
{
struct Settings
{
    float inDb = 0.0f;
    int plate = 0;            // 0..3 = A..D
    float damper = 4.0f;      // 0..10 (higher = longer decay)
    int bassCut = 0;          // 0..3
    float trebleDb = 0.0f;    // -20..+20
    bool eqOn = true;
    float predelayMs = 0.0f;  // 0..500
    float drive = 0.0f;       // 0..100
    float mix = 100.0f;       // 0..100 (% wet)
    float analog = 0.0f;      // 0..100
    float outLDb = 0.0f, outRDb = 0.0f;
    bool collapse = false;    // the reverb's return in mono
    bool bypassed = false;
};

struct PlateModel { double size, damp, tMin, tMax, mod, toneHz, toneDb; };
inline constexpr std::array<PlateModel, 4> kPlates { {
    { 1.00, 0.10, 1.2, 6.0, 1.0, 6000.0,  0.0 },   // A: big, bright, long
    { 0.92, 0.26, 1.0, 5.0, 0.8, 5000.0, -2.5 },   // B: warmer, darker
    { 0.80, 0.18, 0.5, 2.6, 0.6, 1500.0,  2.0 },   // C: smaller, mid-forward, short
    { 1.10, 0.05, 0.9, 4.5, 1.2, 7000.0,  1.5 },   // D: airy, brightest
} };
inline constexpr std::array<double, 4> kBassCutHz { 10.0, 150.0, 400.0, 1000.0 };

// decay time (seconds) for a plate and damper position
inline double decaySeconds (int plate, float damper) noexcept
{
    const auto& m = kPlates[(size_t) std::clamp (plate, 0, 3)];
    return m.tMin * std::pow (m.tMax / m.tMin, std::clamp ((double) damper, 0.0, 10.0) / 10.0);
}

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }

    void prepare (double sr, int numChannels)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        const double k = sampleRate / 29761.0 * 1.15;   // room for the largest plate
        for (size_t i = 0; i < 4; ++i) inAP[i].d.prepare ((int) std::ceil (kIn[i] * k) + 8);
        for (int t = 0; t < 2; ++t)
        {
            tank[(size_t) t].ap1.d.prepare ((int) std::ceil ((kAp1[t] + 40) * k) + 8);
            tank[(size_t) t].d1.prepare ((int) std::ceil (kD1[t] * k) + 8);
            tank[(size_t) t].ap2.d.prepare ((int) std::ceil (kAp2[t] * k) + 8);
            tank[(size_t) t].d2.prepare ((int) std::ceil (kD2[t] * k) + 8);
        }
        pre.prepare ((int) std::ceil (0.51 * sampleRate) + 8);
        inS.setTime (0.02, sampleRate); mixS.setTime (0.02, sampleRate); outLS.setTime (0.02, sampleRate); outRS.setTime (0.02, sampleRate);
        preS.setTime (0.08, sampleRate); colS.setTime (0.02, sampleRate); driveS.setTime (0.03, sampleRate);
        cur = next;
        configured = false;
        first = true;
        reset();
    }

    void reset()
    {
        for (auto& a : inAP) a.d.reset();
        for (auto& t : tank) { t.ap1.d.reset(); t.d1.reset(); t.ap2.d.reset(); t.d2.reset(); t.damp = 0.0f; }
        pre.reset(); bw = 0.0f; lfo = 0.0; humPh = 0.0;
        cut.reset(); for (auto& f : wetHp) f.reset(); for (auto& f : tone) f.reset(); for (auto& f : treble) f.reset();
    }

    void process (float* const* io, int n) noexcept
    {
        const bool changed = ! configured || next.plate != cur.plate || std::abs (next.damper - cur.damper) > 1.0e-4f
                             || next.bassCut != cur.bassCut || std::abs (next.trebleDb - cur.trebleDb) > 1.0e-3f || next.eqOn != cur.eqOn;
        cur = next;
        if (changed) configure();

        const float inT = cur.inDb <= -59.9f ? 0.0f : dsp::dbToGain (cur.inDb);
        auto fader = [] (float db) { return db <= -59.9f ? 0.0f : dsp::dbToGain (db); };
        const float outLT = fader (cur.outLDb), outRT = fader (cur.outRDb);
        const float mixT = std::clamp (cur.mix, 0.0f, 100.0f) * 0.01f, colT = cur.collapse ? 1.0f : 0.0f;
        const float preT = (float) (std::clamp (cur.predelayMs, 0.0f, 500.0f) * 0.001 * sampleRate);
        const float driveT = (float) std::pow (10.0, 1.2 * std::clamp (cur.drive, 0.0f, 100.0f) / 100.0);   // up to +24 dB
        const float humT = std::clamp (cur.analog, 0.0f, 100.0f) * 0.01f;
        if (first)
        {
            inS.reset (inT); mixS.reset (mixT); outLS.reset (outLT); outRS.reset (outRT); preS.reset (preT); colS.reset (colT); driveS.reset (driveT);
            first = false;
        }
        const double lfoInc = 2.0 * dsp::kPi * 0.75 / sampleRate;
        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        float pkIn = 0.0f, pkOutL = 0.0f, pkOutR = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float g = inS.next (inT), mx = mixS.next (mixT), oL = outLS.next (outLT), oR = outRS.next (outRT);
            const float pd = preS.next (preT), col = colS.next (colT), dr = driveS.next (driveT);
            const float xl = L[i] * g, xr = (R != nullptr ? R[i] : L[i]) * g;
            pkIn = std::max (pkIn, std::max (std::abs (xl), std::abs (xr)));
            if (cur.bypassed)
            {
                pre.push (0.0f);
                continue;   // the input passes untouched
            }
            // the plate's input: mono, bass cut, driver amplifier
            float x = 0.5f * (xl + xr);
            if (cutOn) x = (float) cut.hp (x);
            if (dr > 1.001f)
            {
                const float a = 0.25f * dr;
                x = std::tanh (x * dr) / dr * (a / std::tanh (a));
            }
            pre.push (x);
            x = pd < 1.0f ? x : pre.read (pd + 1.0f);
            // input bandwidth and diffusion
            bw += 0.9995f * (x - bw);
            float d = bw;
            for (size_t k = 0; k < 4; ++k) d = inAP[k].process (d, inLen[k], kInG[k]);
            // the tank (figure of eight)
            lfo += lfoInc; if (lfo > 2.0 * dsp::kPi) lfo -= 2.0 * dsp::kPi;
            const float m0 = (float) std::sin (lfo) * excursion, m1 = (float) std::cos (lfo * 0.83) * excursion;
            const float fbA = tank[1].d2.readInt (d2Len[1]) * decay, fbB = tank[0].d2.readInt (d2Len[0]) * decay;
            for (int t = 0; t < 2; ++t)
            {
                auto& tk = tank[(size_t) t];
                float v = d + (t == 0 ? fbA : fbB);
                v = tk.ap1.processMod (v, ap1Len[t] + (t == 0 ? m0 : m1), -0.7f);
                tk.d1.push (v);
                float y = tk.d1.readInt (d1Len[t]);
                tk.damp += (1.0f - damping) * (y - tk.damp);
                y = tk.damp * decay;
                y = tk.ap2.process (y, ap2Len[t], 0.5f);
                tk.d2.push (y);
            }
            // output taps
            auto A1 = [this] (int k) { return tank[0].d1.readInt (tap (k)); };
            auto A2 = [this] (int k) { return tank[0].ap2.d.readInt (tap (k)); };
            auto A3 = [this] (int k) { return tank[0].d2.readInt (tap (k)); };
            auto B1 = [this] (int k) { return tank[1].d1.readInt (tap (k)); };
            auto B2 = [this] (int k) { return tank[1].ap2.d.readInt (tap (k)); };
            auto B3 = [this] (int k) { return tank[1].d2.readInt (tap (k)); };
            float wl = 0.6f * (B1 (266) + B1 (2974) - B2 (1913) + B3 (1996) - A1 (1990) - A2 (187) - A3 (1066));
            float wr = 0.6f * (A1 (353) + A1 (3627) - A2 (1228) + A3 (2673) - B1 (2111) - B2 (335) - B3 (121));
            // the plate's own tone, its thin low end, hum and hiss, treble
            wl = (float) wetHp[0].hp (tone[0].process (wl)); wr = (float) wetHp[1].hp (tone[1].process (wr));
            if (humT > 0.0f)
            {
                humPh += 2.0 * dsp::kPi * 50.0 / sampleRate; if (humPh > 2.0 * dsp::kPi) humPh -= 2.0 * dsp::kPi;
                const float hum = (float) (std::sin (humPh) + 0.5 * std::sin (3.0 * humPh) + 0.25 * std::sin (5.0 * humPh)) * 0.00056f * humT;
                wl += hum + noiseL.next() * 0.00055f * humT;
                wr += hum + noiseR.next() * 0.00055f * humT;
            }
            if (trebleOn) { wl = treble[0].process (wl); wr = treble[1].process (wr); }
            const float mono = 0.5f * (wl + wr);
            wl += col * (mono - wl); wr += col * (mono - wr);
            float yl = (xl + mx * (wl - xl)) * oL;
            float yr = (xr + mx * (wr - xr)) * oR;
            if (R == nullptr) yl = 0.5f * (yl + yr);
            L[i] = yl; if (R != nullptr) R[i] = yr;
            pkOutL = std::max (pkOutL, std::abs (yl)); pkOutR = std::max (pkOutR, std::abs (R != nullptr ? yr : yl));
        }
        peakIn = pkIn; peakOutL = pkOutL; peakOutR = pkOutR;
    }

    float inputPeak() const noexcept { return peakIn; }
    float outputPeak (int c) const noexcept { return c == 0 ? peakOutL : peakOutR; }

private:
    struct AP
    {
        dsp::DelayLine d;
        float process (float x, int len, float g) noexcept
        {
            const float vd = d.readInt (len);
            const float w = x - g * vd;
            d.push (w);
            return vd + g * w;
        }
        float processMod (float x, float len, float g) noexcept
        {
            const float vd = d.read (len);
            const float w = x - g * vd;
            d.push (w);
            return vd + g * w;
        }
    };
    struct Tank { AP ap1, ap2; dsp::DelayLine d1, d2; float damp = 0.0f; };

    static constexpr double kIn[4] = { 142.0, 107.0, 379.0, 277.0 };
    static constexpr float kInG[4] = { 0.75f, 0.75f, 0.625f, 0.625f };
    static constexpr double kAp1[2] = { 672.0, 908.0 }, kD1[2] = { 4453.0, 4217.0 }, kAp2[2] = { 1800.0, 2656.0 }, kD2[2] = { 3720.0, 3163.0 };

    int tap (int k) const noexcept { return std::max (1, (int) std::lround (k * scale)); }

    void configure() noexcept
    {
        configured = true;
        const auto& m = kPlates[(size_t) std::clamp (cur.plate, 0, 3)];
        scale = sampleRate / 29761.0 * m.size;
        for (size_t k = 0; k < 4; ++k) inLen[k] = std::max (1, (int) std::lround (kIn[k] * scale));
        double loop = 0.0;
        for (int t = 0; t < 2; ++t)
        {
            ap1Len[t] = (float) (kAp1[t] * scale);
            d1Len[t] = std::max (1, (int) std::lround (kD1[t] * scale));
            ap2Len[t] = std::max (1, (int) std::lround (kAp2[t] * scale));
            d2Len[t] = std::max (1, (int) std::lround (kD2[t] * scale));
            loop += ap1Len[t] + d1Len[t] + ap2Len[t] + d2Len[t];
        }
        const double perMult = loop / 4.0 / sampleRate;   // four decay multiplications per trip round the figure of eight
        decay = (float) std::min (0.9995, std::pow (10.0, -3.0 * perMult / decaySeconds (cur.plate, cur.damper)));
        damping = (float) m.damp;
        excursion = (float) (12.0 * m.mod * sampleRate / 29761.0);
        cutOn = cur.eqOn && cur.bassCut > 0;
        cut.set (kBassCutHz[(size_t) std::clamp (cur.bassCut, 0, 3)], 0.7071, sampleRate);
        trebleOn = cur.eqOn && std::abs (cur.trebleDb) > 0.01f;
        for (int c = 0; c < 2; ++c)
        {
            wetHp[c].set (55.0, 0.7071, sampleRate);
            tone[c].set (m.toneHz < 3000.0 ? dsp::SVFEq::Type::Bell : dsp::SVFEq::Type::HighShelf, m.toneHz, 0.8, m.toneDb, sampleRate);
            treble[c].set (dsp::SVFEq::Type::HighShelf, 6000.0, 0.7, std::clamp (cur.trebleDb, -20.0f, 20.0f), sampleRate);
        }
    }

    Settings next, cur;
    double sampleRate = 48000.0, scale = 1.6, lfo = 0.0, humPh = 0.0;
    int channels = 2;
    bool configured = false, first = true, cutOn = false, trebleOn = false;
    std::array<AP, 4> inAP;
    std::array<int, 4> inLen {};
    std::array<Tank, 2> tank;
    float ap1Len[2] {}, decay = 0.5f, damping = 0.1f, excursion = 16.0f, bw = 0.0f;
    int d1Len[2] {}, ap2Len[2] {}, d2Len[2] {};
    dsp::DelayLine pre;
    dsp::SVF cut, wetHp[2];
    dsp::SVFEq tone[2], treble[2];
    dsp::Noise noiseL { 0x2468u }, noiseR { 0x1357u };
    dsp::Smooth inS, mixS, outLS, outRS, preS, colS, driveS;
    float peakIn = 0.0f, peakOutL = 0.0f, peakOutR = 0.0f;
};
} // namespace excla::plates
