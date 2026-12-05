// EXCLA FLANGER engine: a tape-style flanger in the spirit of the Waves MetaFlanger.
//
// The wet signal is the input through a short delay that an LFO sweeps (sine or triangle, 0.01-10 Hz or synced to the
// host). DELAY is the longest delay of the sweep and DEPTH how far the sweep reaches towards zero. TAPE emulates two
// tape machines: the dry signal is delayed by DELAY too and the wet sweeps through it (to twice DELAY and back), so
// the two cross at zero delay - with the mix phase inverted they cancel there: the classic through-zero "jet".
// FEEDBACK (with its own phase switch) sends the wet back into the delay for resonance. The FILTER (low or high pass)
// shapes the flanged signal and its feedback. STEREO offsets the right LFO by up to 180 degrees; STOP freezes the
// sweep. MIX 50 is equal dry and wet (the deepest notches). GAIN is the output level.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>
#include <atomic>

namespace excla::flanger
{
struct Settings
{
    float mix = 50.0f;           // 0..100
    bool mixInvert = false;
    float feedback = 50.0f;      // 0..100
    bool fbInvert = false;
    bool filterOn = false;
    int filterType = 1;          // 0 low pass, 1 high pass
    float filterHz = 1000.0f;
    float delayMs = 2.2f;        // 0.1..20
    float rateHz = 0.2f;         // the sweep rate (the processor turns synced note values into Hz)
    double phaseAt = -1.0;       // >= 0: the sweep phase (cycles) at the start of this block, from the host's position
    float depth = 100.0f;        // 0..100
    bool tape = true;
    int wave = 0;                // 0 sine, 1 triangle
    bool stop = false;
    float stereoDeg = 0.0f;      // 0..180
    float gainDb = 0.0f;
    bool bypassed = false;
};

// the sweep's shape: 0..1 (0 = the longest delay)
inline float lfoShape (int wave, double phase) noexcept
{
    const double p = phase - std::floor (phase);
    if (wave == 1) return (float) (1.0 - std::abs (2.0 * p - 1.0));
    return (float) (0.5 - 0.5 * std::cos (2.0 * dsp::kPi * p));
}

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }

    void prepare (double sr, int numChannels)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        const int maxS = (int) std::ceil (0.045 * sampleRate) + 16;   // twice 20 ms (tape) plus room
        for (auto& c : ch)
        {
            c.wet.prepare (maxS); c.dry.prepare (maxS);
            c.filt.reset(); c.dc.reset(); c.dc.set (5.0, sampleRate);
        }
        cur = next;
        delayS.setTime (0.06, sampleRate); delayS.reset (cur.delayMs);
        depthS.setTime (0.03, sampleRate); depthS.reset (cur.depth * 0.01f);
        for (auto* s : { &mixDryS, &mixWetS, &fbS, &gainS, &bypS, &tapeS }) s->setTime (0.03, sampleRate);
        mixDryS.reset (dryGain (cur)); mixWetS.reset (wetGain (cur)); fbS.reset (fbGain (cur));
        gainS.reset (dsp::dbToGain (cur.gainDb)); bypS.reset (cur.bypassed ? 1.0f : 0.0f); tapeS.reset (cur.tape ? 1.0f : 0.0f);
        filterHzNow = cur.filterHz;
        setFilter();
        phase = 0.0;
        peak[0] = peak[1] = 0.0f;
        lfoNow[0].store (lfoShape (cur.wave, 0.0)); lfoNow[1].store (lfoShape (cur.wave, cur.stereoDeg / 360.0));
    }

    void process (float* const* io, int n) noexcept
    {
        cur = next;
        if (cur.phaseAt >= 0.0 && ! cur.stop) phase = cur.phaseAt - std::floor (cur.phaseAt);
        const double inc = cur.stop ? 0.0 : std::clamp ((double) cur.rateHz, 0.001, 50.0) / sampleRate;
        const double off = std::clamp ((double) cur.stereoDeg, 0.0, 180.0) / 360.0;
        const float a = 1.0f - std::exp (-(float) n / (0.03f * (float) sampleRate));
        filterHzNow *= std::pow (std::clamp (cur.filterHz, 20.0f, 20000.0f) / filterHzNow, a);
        setFilter();
        const float dT = std::clamp (cur.delayMs, 0.1f, 20.0f), depT = std::clamp (cur.depth, 0.0f, 100.0f) * 0.01f;
        const float dryT = dryGain (cur), wetT = wetGain (cur), fbT = fbGain (cur), gT = dsp::dbToGain (cur.gainDb);
        const float bypT = cur.bypassed ? 1.0f : 0.0f, tapeT = cur.tape ? 1.0f : 0.0f;
        const float msToS = (float) (sampleRate * 0.001), minS = 2.0f;
        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        float pk[2] { 0.0f, 0.0f };
        for (int i = 0; i < n; ++i)
        {
            const float D = delayS.next (dT) * msToS, dep = depthS.next (depT), tp = tapeS.next (tapeT);
            const float fb = fbS.next (fbT), dg = mixDryS.next (dryT), wg = mixWetS.next (wetT), og = gainS.next (gT), bp = bypS.next (bypT);
            const float in[2] = { L[i], R != nullptr ? R[i] : L[i] };
            float out[2] { 0.0f, 0.0f };
            for (int c = 0; c < channels; ++c)
            {
                auto& s = ch[(size_t) c];
                const float u = lfoShape (cur.wave, phase + (c == 1 ? off : 0.0));
                // normal: from DELAY down towards zero; tape: through DELAY, from twice DELAY to zero
                const float dNorm = minS + (D - minS) * (1.0f - dep * u);
                const float dTape = D * (1.0f + dep * (1.0f - 2.0f * u));
                const float d = std::max (minS, dNorm + tp * (dTape - dNorm));
                const float y = s.wet.read (d);
                const float e = cur.filterOn ? (cur.filterType == 0 ? s.filt.lp (y) : s.filt.hp (y)) : y;
                s.wet.push (safety (in[c] + fb * e));
                // the dry: straight, or (tape) through the second machine at DELAY
                const float dl = s.dry.read (std::max (minS, D));
                s.dry.push (in[c]);
                const float dry = in[c] + tp * (dl - in[c]);
                const float o = (dg * dry + wg * s.dc.process (e)) * og;
                out[c] = in[c] + (1.0f - bp) * (o - in[c]);
            }
            if (channels == 1) out[1] = out[0];
            L[i] = out[0]; if (R != nullptr) R[i] = out[1];
            pk[0] = std::max (pk[0], std::abs (out[0])); pk[1] = std::max (pk[1], std::abs (out[1]));
            phase += inc; if (phase >= 1.0) phase -= 1.0;
        }
        peak[0] = pk[0]; peak[1] = pk[1];
        lfoNow[0].store (lfoShape (cur.wave, phase)); lfoNow[1].store (lfoShape (cur.wave, phase + off));
        phaseNow.store ((float) phase);
    }

    float outputPeak (int c) const noexcept { return peak[c & 1]; }
    std::array<std::atomic<float>, 2> lfoNow;   // the sweep position (0..1) now, for the display
    std::atomic<float> phaseNow { 0.0f };       // the sweep phase (cycles) now

private:
    struct Chan { dsp::DelayLine wet, dry; dsp::SVF filt; dsp::DCBlock dc; };
    static float dryGain (const Settings& s) noexcept { return 1.0f - std::clamp (s.mix, 0.0f, 100.0f) * 0.01f; }
    static float wetGain (const Settings& s) noexcept { return std::clamp (s.mix, 0.0f, 100.0f) * 0.01f * (s.mixInvert ? -1.0f : 1.0f); }
    static float fbGain (const Settings& s) noexcept { return std::clamp (s.feedback, 0.0f, 100.0f) * 0.0097f * (s.fbInvert ? -1.0f : 1.0f); }
    // linear up to 0 dBFS, then a soft ceiling at 1.5 (keeps strong feedback bounded)
    static float safety (float x) noexcept
    {
        const float a = std::abs (x);
        return a <= 1.0f ? x : std::copysign (1.0f + 0.5f * dsp::softClip ((a - 1.0f) * 2.0f), x);
    }
    void setFilter() noexcept { for (auto& c : ch) c.filt.set (filterHzNow, 0.707, sampleRate); }

    Settings next, cur;
    double sampleRate = 48000.0, phase = 0.0;
    int channels = 2;
    std::array<Chan, 2> ch;
    float filterHzNow = 1000.0f;
    dsp::Smooth delayS, depthS, mixDryS, mixWetS, fbS, gainS, bypS, tapeS;
    float peak[2] { 0.0f, 0.0f };
};
} // namespace excla::flanger
