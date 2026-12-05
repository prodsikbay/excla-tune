// EXCLA DOUBLER engine: a two-voice doubler in the spirit of the Waves Doubler 2.
//
// Each voice is a copy of the input with its own gain, pan, delay (0..100 ms), feedback (0..100 %, through a shared
// high-pass), octave-down switch, detune (+-100 cents) and pitch modulation (depth +-200 cents around the detune,
// rate 0.1..200 Hz). The pitch shifter is a pair of delay taps sweeping a window, spliced where the waveform lines up:
// RANGE sets the window (80 Hz = 7 ms of inherent delay, 20 Hz = 24 ms for cleaner lows and octaves). With ALIGN off
// the direct sound keeps its timing and a voice cannot sit closer than the inherent delay; with ALIGN on the direct is
// delayed to match and the plugin reports that latency, so a voice can line up with the direct at 0 ms.
//
// A low and a high shelf (gain +12..-24 dB; at -24 the shelf becomes a 12 dB/oct cut) colour the voices only.
// The direct sound has its own on/off, gain and pan, and an output gain follows everything.
// Voices run in mid / side: a mono source pans like a mono source, a stereo source keeps its width at the centre
// and narrows as it is panned out.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>

namespace excla::doubler
{
inline constexpr int kVoices = 2;

struct VoiceSettings
{
    bool on = true;
    float gainDb = 0.0f;       // <= -48 = off
    float pan = 0.0f;          // -100 (left) .. +100 (right)
    float delayMs = 10.0f;     // relative to the direct sound
    float feedback = 0.0f;     // 0..100 %
    bool octave = false;       // one octave down
    float detune = 0.0f;       // cents
    float depth = 0.0f;        // cents, around the detune
    float rateHz = 1.0f;
};

struct Settings
{
    bool directOn = true;
    float directDb = 0.0f, directPan = 0.0f;
    bool align = false;
    float fbHpHz = 16.0f;
    bool range80 = true;       // 80 Hz range (7 ms) or 20 Hz (24 ms)
    int modReset = 0;          // any change restarts every modulator together
    std::array<VoiceSettings, kVoices> voice;
    bool lowOn = true, highOn = true;
    float lowDb = 0.0f, lowHz = 101.0f, highDb = 0.0f, highHz = 1300.0f;
    float outputDb = 0.0f;     // <= -60 = -inf
    bool bypassed = false;
};

struct Tuning
{
    static constexpr float kOffDb = -47.95f;      // voice / direct gain at the bottom of the knob = off
    static constexpr float kCutDb = -23.95f;      // shelf at its floor becomes a cut filter
    static constexpr double kLatency80 = 0.007, kLatency20 = 0.024; // inherent delay (half the pitch window)
    static constexpr double kMaxDelayMs = 100.0;
};

// pan: mid goes through a constant-power law (unity at the centre), side fades as the pan moves out
inline void panGains (float pan, float& mL, float& mR, float& side)
{
    const float p = std::clamp (pan * 0.01f, -1.0f, 1.0f);
    const float a = (p + 1.0f) * 0.25f * (float) dsp::kPi;
    mL = 1.41421356f * std::cos (a);
    mR = 1.41421356f * std::sin (a);
    side = 1.0f - std::abs (p);
}

class Voice
{
public:
    void prepare (double sr, int maxDelaySamples)
    {
        sampleRate = sr;
        for (auto& d : line) d.prepare (maxDelaySamples);
        refLen = std::max (16, (int) std::lround (0.0025 * sr));
        ref.assign ((size_t) refLen, 0.0f);
        maxFade = (float) (0.010 * sr);
        reset();
    }
    void reset()
    {
        for (auto& d : line) d.reset();
        for (auto& f : fbHp) f.reset();
        off = { 0.0f, 0.0f };
        active = 0;
        fading = false;
        fadePos = 0.0f;
        lfo = 0.0;
        first = true;
    }
    void restartModulation() noexcept { lfo = 0.0; }

    // One sample through the voice; ms / ss are the mid and side inputs, outM / outS the voice's mid and side.
    // The pitch shifter reads the delay line with a tap that drifts by (1 - ratio) samples per sample inside a window
    // of +-window/2 around the centre delay. Before the tap runs out of window a second tap starts at the other end,
    // at the position whose waveform best matches the playing tap, and the two crossfade, so the splice adds no
    // comb filtering or phase jump.
    void tick (float ms, float ss, bool doSide, const VoiceSettings& v, float centreSamples, float windowSamples,
               float& outM, float& outS) noexcept
    {
        if (first)
        {
            centre.reset (centreSamples);
            cents.reset (v.detune);
            depth.reset (v.depth);
            fb.reset (v.feedback * 0.01f);
            first = false;
        }
        const float c = centre.next (centreSamples);
        const float det = cents.next (v.detune), dep = depth.next (v.depth);
        const float fbGain = fb.next (std::clamp (v.feedback * 0.01f, 0.0f, 1.0f));

        const float mod = (float) std::sin (2.0 * dsp::kPi * lfo);
        lfo += (double) v.rateHz / sampleRate;
        if (lfo >= 1.0) lfo -= std::floor (lfo);

        float ratio = std::exp2 ((det + dep * mod) * (1.0f / 1200.0f));
        if (v.octave) ratio *= 0.5f;
        const float drift = 1.0f - ratio;
        const float half = 0.5f * windowSamples;
        off[0] += drift;
        off[1] += drift;

        if (! fading)
        {
            const float guard = std::abs (drift) * fadeLen (drift, windowSamples) + 2.0f;
            if ((drift > 0.0f && off[(size_t) active] > half - guard) || (drift < 0.0f && off[(size_t) active] < -half + guard))
                splice (c, drift, windowSamples);
        }
        float gNew = 0.0f;
        if (fading)
        {
            fadePos += fadeInc;
            if (fadePos >= 1.0f) { active = 1 - active; fading = false; fadePos = 0.0f; }
            else { const float sgn = std::sin (0.5f * (float) dsp::kPi * fadePos); gNew = sgn * sgn; }
        }
        // a tap never leaves the window (guards against fast changes in the middle of a crossfade)
        for (auto& o : off) o = std::clamp (o, -half, half);
        const float gOld = 1.0f - gNew;
        const float dA = c + off[(size_t) active], dB = c + off[(size_t) (1 - active)];

        auto run = [&] (int ch, float in) -> float
        {
            auto& d = line[(size_t) ch];
            float y = gOld * d.read (dA);
            if (gNew > 0.0f) y += gNew * d.read (dB);
            const float back = fbGain > 0.0f ? dsp::softClip (fbGain * fbHp[(size_t) ch].hp (y)) : 0.0f;
            d.push (in + back);
            return y;
        };
        outM = run (0, ms);
        outS = doSide ? run (1, ss) : 0.0f;
    }

    void setFeedbackHp (double hz)
    {
        for (auto& f : fbHp) f.set (hz, 0.707, sampleRate);
    }

private:
    float fadeLen (float drift, float window) const noexcept
    {
        const float a = std::abs (drift);
        return std::clamp (a > 1.0e-6f ? 0.25f * window / a : maxFade, 32.0f, maxFade);
    }

    // start the idle tap at the far end of the window, where its waveform lines up best with the playing tap
    void splice (float c, float drift, float window) noexcept
    {
        const int other = 1 - active;
        const float half = 0.5f * window;
        const float span = std::max (1.0f, 0.4f * window);
        const float lo = drift > 0.0f ? -half + 1.0f : half - 1.0f - span;
        const auto& d = line[0];
        const int now = (int) std::lround (c + off[(size_t) active]);
        for (int j = 0; j < refLen; ++j) ref[(size_t) j] = d.readInt (now + j);
        float refE = 0.0f;
        for (float r : ref) refE += r * r;

        const int base = (int) std::lround (c + lo);
        const int count = (int) span;
        float best = -2.0f;
        int bestK = drift > 0.0f ? 0 : count;   // silence: start right at the edge
        if (refE > 1.0e-12f)
        {
            float e = 0.0f;
            for (int j = 0; j < refLen; ++j) { const float x = d.readInt (base + j); e += x * x; }
            for (int k = 0; k <= count; ++k)
            {
                float dot = 0.0f;
                for (int j = 0; j < refLen; ++j) dot += ref[(size_t) j] * d.readInt (base + k + j);
                const float score = dot / std::sqrt (e * refE + 1.0e-20f);
                if (score > best) { best = score; bestK = k; }
                const float xo = d.readInt (base + k), xn = d.readInt (base + k + refLen);
                e = std::max (0.0f, e - xo * xo + xn * xn);
            }
        }
        // keep the playing tap's fractional position so the two stay sample-aligned
        off[(size_t) other] = off[(size_t) active] + (float) (base + bestK - now);
        fadeInc = 1.0f / fadeLen (drift, window);
        fading = true;
        fadePos = 0.0f;
    }

    double sampleRate = 48000.0;
    std::array<dsp::DelayLine, 2> line;
    std::array<dsp::SVF, 2> fbHp;
    dsp::Smooth centre, cents, depth, fb;
    std::array<float, 2> off { 0.0f, 0.0f };
    int active = 0;
    bool fading = false;
    float fadePos = 0.0f, fadeInc = 0.01f, maxFade = 480.0f;
    std::vector<float> ref;
    int refLen = 120;
    double lfo = 0.0;
    bool first = true;

    friend class Engine;
};

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }

    void prepare (double sr, int numChannels, bool stereoInput)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        stereoIn = stereoInput && channels == 2;
        const int maxDelay = (int) std::ceil ((Tuning::kMaxDelayMs * 0.001 + 2.0 * Tuning::kLatency20) * sampleRate) + 16;
        for (auto& v : voices) { v.prepare (sampleRate, maxDelay); }
        directLine.prepare ((int) std::ceil (Tuning::kLatency20 * sampleRate) + 8);
        directLineR.prepare ((int) std::ceil (Tuning::kLatency20 * sampleRate) + 8);
        for (auto* s : { &dGain, &dPanL, &dPanR, &dSide, &outGain })
            s->setTime (0.02, sampleRate);
        for (auto& vs : vGain) for (auto& s : vs) s.setTime (0.02, sampleRate);
        for (auto& v : voices)
        {
            v.centre.setTime (0.08, sampleRate);
            v.cents.setTime (0.03, sampleRate);
            v.depth.setTime (0.03, sampleRate);
            v.fb.setTime (0.03, sampleRate);
        }
        cur = next;
        lastHp = -1.0f;
        lastEq = {};
        lastReset = cur.modReset;
        for (auto& f : eqLow) f.reset();
        for (auto& f : eqHigh) f.reset();
        for (auto& f : cutLow) f.reset();
        for (auto& f : cutHigh) f.reset();
        updateFilters (true);
        initSmoothers = true;
    }

    void reset()
    {
        for (auto& v : voices) v.reset();
        directLine.reset();
        directLineR.reset();
        for (auto& f : eqLow) f.reset();
        for (auto& f : eqHigh) f.reset();
        for (auto& f : cutLow) f.reset();
        for (auto& f : cutHigh) f.reset();
    }

    // samples of latency the host should compensate (ALIGN on)
    int latencySamples() const noexcept { return next.align ? latencyFor (next.range80) : 0; }
    int latencyFor (bool range80) const noexcept
    {
        return (int) std::lround ((range80 ? Tuning::kLatency80 : Tuning::kLatency20) * sampleRate);
    }

    // effective relative delay (ms) the engine uses for a set delay
    static float effectiveDelayMs (float setMs, bool align, bool range80) noexcept
    {
        const float inherent = (float) ((range80 ? Tuning::kLatency80 : Tuning::kLatency20) * 1000.0);
        return align ? setMs : std::max (setMs, inherent);
    }

    void process (float* const* io, int n) noexcept
    {
        cur = next;
        if (cur.modReset != lastReset) { lastReset = cur.modReset; for (auto& v : voices) v.restartModulation(); }
        updateFilters (false);

        const int L = latencyFor (cur.range80);
        const float window = (float) std::max (8, 2 * L - 6);   // taps stay at least 3 samples ahead of the centre
        const bool align = cur.align;

        float dl, dr, dside;
        panGains (cur.directPan, dl, dr, dside);
        const float dTarget = cur.directOn && cur.directDb > Tuning::kOffDb ? dsp::dbToGain (cur.directDb) : 0.0f;
        const float oTarget = cur.outputDb > -59.9f ? dsp::dbToGain (cur.outputDb) : 0.0f;
        std::array<std::array<float, 4>, kVoices> vt {};   // mid L, mid R, side, gain
        std::array<float, kVoices> centreS {};
        for (int k = 0; k < kVoices; ++k)
        {
            const auto& v = cur.voice[(size_t) k];
            panGains (v.pan, vt[(size_t) k][0], vt[(size_t) k][1], vt[(size_t) k][2]);
            vt[(size_t) k][3] = v.on && v.gainDb > Tuning::kOffDb ? dsp::dbToGain (v.gainDb) : 0.0f;
            const float rel = std::clamp (v.delayMs, 0.0f, (float) Tuning::kMaxDelayMs) * 0.001f * (float) sampleRate;
            // centre of the sweep: aligned voices sit "rel" after the delayed direct; otherwise no closer than L
            centreS[(size_t) k] = align ? (float) L + rel : std::max ((float) L, rel);
            centreS[(size_t) k] = std::max (centreS[(size_t) k], 0.5f * window + 3.0f);
        }
        if (initSmoothers)
        {
            dGain.reset (dTarget); dPanL.reset (dl); dPanR.reset (dr); dSide.reset (dside); outGain.reset (oTarget);
            for (int k = 0; k < kVoices; ++k)
                for (int j = 0; j < 4; ++j) vGain[(size_t) k][(size_t) j].reset (vt[(size_t) k][(size_t) j]);
            initSmoothers = false;
        }

        float* l = io[0];
        float* r = channels > 1 ? io[1] : nullptr;
        double sumAbs = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const float inL = l[i], inR = r != nullptr ? r[i] : inL;
            const float m = 0.5f * (inL + inR), s = stereoIn ? 0.5f * (inL - inR) : 0.0f;

            // direct (delayed by the latency when aligned)
            float dirL = inL, dirR = inR;
            if (align && L > 0)
            {
                dirL = directLine.readInt (L);
                dirR = stereoIn ? directLineR.readInt (L) : dirL;
                directLine.push (inL);
                if (stereoIn) directLineR.push (inR);
            }
            if (cur.bypassed)
            {
                // keep the voices' lines filled so switching back in is smooth
                for (int k = 0; k < kVoices; ++k)
                {
                    float a, b;
                    VoiceSettings quiet = cur.voice[(size_t) k];
                    quiet.feedback = 0.0f;
                    voices[(size_t) k].tick (m, s, stereoIn, quiet, centreS[(size_t) k], window, a, b);
                }
                l[i] = dirL;
                if (r != nullptr) r[i] = dirR;
                continue;
            }

            const float dg = dGain.next (dTarget), pl = dPanL.next (dl), pr = dPanR.next (dr), ps = dSide.next (dside);
            const float dm = 0.5f * (dirL + dirR), dsd = 0.5f * (dirL - dirR);
            float oL = dg * (pl * dm + ps * dsd);
            float oR = dg * (pr * dm - ps * dsd);

            // voices
            float wL = 0.0f, wR = 0.0f;
            for (int k = 0; k < kVoices; ++k)
            {
                auto& g = vGain[(size_t) k];
                const float gml = g[0].next (vt[(size_t) k][0]), gmr = g[1].next (vt[(size_t) k][1]);
                const float gs = g[2].next (vt[(size_t) k][2]), gv = g[3].next (vt[(size_t) k][3]);
                float ym, ys;
                voices[(size_t) k].tick (m, s, stereoIn, cur.voice[(size_t) k], centreS[(size_t) k], window, ym, ys);
                wL += gv * (gml * ym + gs * ys);
                wR += gv * (gmr * ym - gs * ys);
            }
            // voice EQ, then the mix
            const float og = outGain.next (oTarget);
            if (channels > 1)
            {
                l[i] = og * (oL + eqChain (0, wL));
                r[i] = og * (oR + eqChain (1, wR));
            }
            else l[i] = og * 0.5f * (oL + oR + eqChain (0, wL + wR));
            sumAbs += std::abs (l[i]) + (channels > 1 ? std::abs (r[i]) : 0.0f);
        }
        lastLevel = n > 0 ? (float) (sumAbs / (double) (n * channels)) : 0.0f;
    }

    float averageOut() const noexcept { return lastLevel; }

private:
    float eqChain (int ch, float x) noexcept
    {
        if (cur.lowOn) x = lowCut ? cutLow[(size_t) ch].hp (x) : eqLow[(size_t) ch].process (x);
        if (cur.highOn) x = highCut ? cutHigh[(size_t) ch].lp (x) : eqHigh[(size_t) ch].process (x);
        return x;
    }

    void updateFilters (bool force)
    {
        auto differs = [] (float a, float b) { return std::abs (a - b) > 1.0e-6f; };
        if (force || differs (cur.fbHpHz, lastHp))
        {
            lastHp = cur.fbHpHz;
            for (auto& v : voices) v.setFeedbackHp (std::clamp ((double) cur.fbHpHz, 10.0, 0.45 * sampleRate));
        }
        const std::array<float, 4> eq { cur.lowDb, cur.lowHz, cur.highDb, cur.highHz };
        bool eqChanged = force;
        for (size_t i = 0; i < eq.size(); ++i) eqChanged = eqChanged || differs (eq[i], lastEq[i]);
        if (eqChanged)
        {
            lastEq = eq;
            lowCut = cur.lowDb <= Tuning::kCutDb;
            highCut = cur.highDb <= Tuning::kCutDb;
            const double hiHz = std::min ((double) cur.highHz, 0.45 * sampleRate);
            for (auto& f : eqLow) f.set (dsp::SVFEq::Type::LowShelf, cur.lowHz, 0.707, cur.lowDb, sampleRate);
            for (auto& f : eqHigh) f.set (dsp::SVFEq::Type::HighShelf, hiHz, 0.707, cur.highDb, sampleRate);
            for (auto& f : cutLow) f.set (cur.lowHz, 0.707, sampleRate);
            for (auto& f : cutHigh) f.set (hiHz, 0.707, sampleRate);
        }
    }

    Settings next, cur;
    double sampleRate = 48000.0;
    int channels = 2;
    bool stereoIn = true, initSmoothers = true;
    std::array<Voice, kVoices> voices;
    dsp::DelayLine directLine, directLineR;
    dsp::Smooth dGain, dPanL, dPanR, dSide, outGain;
    std::array<std::array<dsp::Smooth, 4>, kVoices> vGain;
    std::array<dsp::SVFEq, 2> eqLow, eqHigh;
    std::array<dsp::SVF, 2> cutLow, cutHigh;
    bool lowCut = false, highCut = false;
    float lastHp = -1.0f;
    std::array<float, 4> lastEq {};
    int lastReset = 0;
    float lastLevel = 0.0f;
};
} // namespace excla::doubler
