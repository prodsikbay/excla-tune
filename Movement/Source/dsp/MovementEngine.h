// EXCLA MOVEMENT engine: one LFO driving four linked modulators, in the spirit of the Waves MondoMod.
//
// LFO:       sine, triangle, saw up, saw down or square, at HZ x the multiplier (0.01 Hz up to audio rate with x100),
//            or locked to the host tempo (SYNC: the multiplier is cycles per beat, phase-locked to the song position).
// AM:        tremolo; DEPTH 50 % halves the gain at the LFO's low point, 100 % reaches silence. PHASE (0/90/180/270)
//            sets where in the LFO cycle it peaks.
// FM:        vibrato through a modulated delay; DEPTH 100 % is about a semitone each way (less below 0.4 Hz, where the
//            delay sweep is capped). PHASE as for AM.
// ROTATION:  the sound moves around the listener: CENTER (-180..180 degrees, 0 = front) and RANGE (0..360 degrees of
//            sweep). It is the LFO's reference (phase 0). Behind the listener (beyond +-90) the sound is a little quieter
//            and darker.
// PAN:       auto-pan, left to right and back: DEPTH 100 % swings hard left to hard right, 50 % half way. PHASE as for AM.
//            It adds to the rotation's left / right position (an equal-power pan of the mid; a stereo source keeps its
//            width in the middle and narrows as it reaches a side).
// Output:    GAIN +-12 dB and MIX (dry / modulated).
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>

namespace excla::movement
{
inline constexpr std::array<float, 18> kFactors { 0.25f, 1.0f / 3.0f, 0.5f, 2.0f / 3.0f, 1.0f, 1.25f, 4.0f / 3.0f, 2.0f, 8.0f / 3.0f,
                                                  3.0f, 4.0f, 16.0f / 3.0f, 6.0f, 8.0f, 10.0f, 32.0f / 3.0f, 16.0f, 100.0f };

struct Settings
{
    bool sync = false;
    float hz = 0.2f;
    int factor = 4;           // index into kFactors (x1)
    int wave = 0;             // 0 sine, 1 triangle, 2 saw up, 3 saw down, 4 square
    bool amOn = true;  float amDepth = 50.0f; int amPhase = 3;   // phase index: 0, 90, 180, 270 degrees
    bool fmOn = true;  float fmDepth = 50.0f; int fmPhase = 2;
    bool rotOn = true; float center = 0.0f, range = 90.0f;
    bool panOn = true; float panDepth = 70.0f; int panPhase = 0;
    float gainDb = 0.0f, mix = 100.0f;
    bool bypassed = false;
    // host transport (filled by the processor)
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
};

struct Tuning
{
    static constexpr double kMaxSweepMs = 25.0;    // FM delay sweep cap (each way)
    static constexpr double kSemitone = 0.0594631; // 2^(1/12) - 1
};

// one LFO cycle, t in [0, 1): every shape starts at 0 and rises
inline float waveAt (int shape, double t) noexcept
{
    t -= std::floor (t);
    switch (shape)
    {
        case 1:  return (float) (1.0 - 4.0 * std::abs (t + 0.25 - std::floor (t + 0.25) - 0.5));
        case 2:  { const double u = t + 0.5; return (float) (2.0 * (u - std::floor (u)) - 1.0); }
        case 3:  { const double u = t + 0.5; return (float) (1.0 - 2.0 * (u - std::floor (u))); }
        case 4:  return (float) (std::tanh (8.0 * std::sin (2.0 * dsp::kPi * t)) / std::tanh (8.0));
        default: return (float) std::sin (2.0 * dsp::kPi * t);
    }
}

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }

    void prepare (double sr, int numChannels, bool stereoInput)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        stereoIn = stereoInput && channels == 2;
        const int maxDelay = (int) std::ceil ((2.0 * Tuning::kMaxSweepMs + 2.0) * 0.001 * sampleRate) + 8;
        for (auto& d : delay) d.prepare (maxDelay);
        for (auto* s : { &amS, &panL, &panR, &sideS, &rearS })
            s->setTime (0.001, sampleRate);
        fmS.setTime (0.002, sampleRate);
        centreS.setTime (0.3, sampleRate);
        gainS.setTime (0.02, sampleRate);
        mixS.setTime (0.02, sampleRate);
        for (auto& f : rearLp) f.set (3500.0, sampleRate);
        cur = next;
        phase = 0.0;
        first = true;
        reset();
    }

    void reset()
    {
        for (auto& d : delay) d.reset();
        for (auto& f : rearLp) f.reset();
    }

    // LFO rate in Hz for the current settings
    double rateHz() const noexcept
    {
        const double base = cur.sync ? std::max (1.0, cur.bpm) / 60.0 : (double) std::clamp (cur.hz, 0.01f, 60.0f);
        return base * kFactors[(size_t) std::clamp (cur.factor, 0, (int) kFactors.size() - 1)];
    }

    void process (float* const* io, int n) noexcept
    {
        cur = next;
        const double rate = rateHz();
        const double inc = rate / sampleRate;
        if (cur.sync && cur.playing)
        {
            // locked to the song position: x cycles per beat
            const double cyc = cur.ppq * kFactors[(size_t) std::clamp (cur.factor, 0, (int) kFactors.size() - 1)];
            phase = cyc - std::floor (cyc);
        }
        // FM: sweep for a semitone each way at 100 %, capped for slow rates
        const double sweep100 = std::min (Tuning::kMaxSweepMs * 0.001, Tuning::kSemitone / (2.0 * dsp::kPi * rate)) * sampleRate;
        const float sweep = cur.fmOn ? (float) (sweep100 * std::clamp (cur.fmDepth, 0.0f, 100.0f) * 0.01f) : 0.0f;
        const float centreT = (float) (sweep100 + 0.0005 * sampleRate) + 2.0f;
        const float amD = cur.amOn ? std::clamp (cur.amDepth, 0.0f, 100.0f) * 0.01f : 0.0f;
        const double amOff = 0.25 * cur.amPhase, fmOff = 0.25 * cur.fmPhase, panOff = 0.25 * cur.panPhase;
        const float panD = cur.panOn ? std::clamp (cur.panDepth, 0.0f, 100.0f) * 0.01f : 0.0f;
        const float gainT = dsp::dbToGain (cur.gainDb), mixT = std::clamp (cur.mix * 0.01f, 0.0f, 1.0f);
        if (first)
        {
            centreS.reset (centreT); gainS.reset (gainT); mixS.reset (mixT);
            amS.reset (1.0f); fmS.reset (0.0f); panL.reset (1.0f); panR.reset (1.0f); sideS.reset (1.0f); rearS.reset (0.0f);
            first = false;
        }
        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        float lastAngle = 0.0f, lastAm = 1.0f, lastPos = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R != nullptr ? R[i] : inL;
            if (cur.bypassed)
            {
                for (auto& d : delay) d.push (0.0f);
                phase += inc; phase -= std::floor (phase);
                continue;
            }
            // modulators
            const float amU = waveAt (cur.wave, phase + amOff), fmU = waveAt (cur.wave, phase + fmOff), rotU = waveAt (cur.wave, phase);
            const float panU = panD > 0.0f ? waveAt (cur.wave, phase + panOff) : 0.0f;
            phase += inc; phase -= std::floor (phase);
            const float am = amS.next (1.0f - amD * (1.0f - amU) * 0.5f);
            const float c = centreS.next (centreT);
            const float d = c + fmS.next (sweep * fmU);
            float angle = 0.0f, pl = 1.0f, pr = 1.0f, side = 1.0f, rear = 0.0f, pos = 0.0f;
            if (cur.rotOn || panD > 0.0f)
            {
                if (cur.rotOn)
                {
                    angle = cur.center + 0.5f * cur.range * rotU;
                    const float rad = angle * (float) dsp::kPi / 180.0f;
                    pos = std::sin (rad);
                    rear = std::max (0.0f, -std::cos (rad));
                }
                // PAN adds its swing to the rotation's left / right position
                pos = std::clamp (pos + panD * panU, -1.0f, 1.0f);
                const float a = (pos + 1.0f) * 0.25f * (float) dsp::kPi;
                pl = 1.41421356f * std::cos (a);
                pr = 1.41421356f * std::sin (a);
                side = 1.0f - std::abs (pos);
            }
            pl = panL.next (pl); pr = panR.next (pr); side = sideS.next (side); rear = rearS.next (rear);

            // FM (both lanes through the same modulated delay), then AM, then rotation in mid / side
            const float m = 0.5f * (inL + inR), s = stereoIn ? 0.5f * (inL - inR) : 0.0f;
            float wm = delay[0].read (d), ws = stereoIn ? delay[1].read (d) : 0.0f;
            delay[0].push (m);
            if (stereoIn) delay[1].push (s);
            wm *= am; ws *= am;
            // behind the listener: a little quieter and darker
            if (rear > 1.0e-4f)
            {
                wm = (wm - 0.6f * rear * (wm - rearLp[0].lp (wm))) * (1.0f - 0.25f * rear);
                ws = (ws - 0.6f * rear * (ws - rearLp[1].lp (ws))) * (1.0f - 0.25f * rear);
            }
            else { rearLp[0].lp (wm); rearLp[1].lp (ws); }
            float oL = pl * wm + side * ws, oR = pr * wm - side * ws;
            if (channels == 1) oL = 0.5f * (oL + oR);

            const float mx = mixS.next (mixT), g = gainS.next (gainT);
            L[i] = g * (inL + mx * (oL - inL));
            if (R != nullptr) R[i] = g * (inR + mx * (oR - inR));
            lastAngle = angle; lastAm = am; lastPos = pos;
        }
        shownAngle = lastAngle;
        shownAm = lastAm;
        shownPan = lastPos;
        shownPhase = (float) phase;
    }

    float rotationAngle() const noexcept { return shownAngle; }   // degrees, for the display
    float amGain() const noexcept { return shownAm; }
    float lfoPhase() const noexcept { return shownPhase; }
    float panPosition() const noexcept { return shownPan; }       // -1 left .. +1 right, for the display

private:
    Settings next, cur;
    double sampleRate = 48000.0, phase = 0.0;
    int channels = 2;
    bool stereoIn = true, first = true;
    std::array<dsp::DelayLine, 2> delay;
    std::array<dsp::OnePole, 2> rearLp;
    dsp::Smooth amS, fmS, centreS, panL, panR, sideS, rearS, gainS, mixS;
    float shownAngle = 0.0f, shownAm = 1.0f, shownPhase = 0.0f, shownPan = 0.0f;
};
} // namespace excla::movement
