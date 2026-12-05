// EXCLA DELAY engine: an analog-modelled tempo delay in the spirit of the Waves H-Delay.
//
// Two delay lines (up to 8 s) with a filtered, saturating feedback loop. MODE routes them: DUAL (left and right each
// echo themselves), PING PONG (the echoes alternate left and right), L or R (one echo line, heard on that side only).
// Every repeat passes the HIPASS / LOPASS filters, LOFI (a telephone-band, slightly driven echo) and ANALOG (1-4: more
// saturation and asymmetry, a darker tone, a little drift, hiss and, at 3 and 4, mains hum), so repeats darken and
// thicken as they fade. FEEDBACK 180 % is unity loop gain; above that the echoes grow into a saturated runaway that
// the loop's soft clipper keeps bounded. MODULATION wobbles the delay time (0.1 Hz chorus to 6 kHz FM effects).
// Small time changes glide (tape-style pitch bends); jumps (a new note value, a new preset) crossfade.
// DRY / WET keeps the dry at full level up to 50 % and the wet at full level from 50 %.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>
#include <atomic>

namespace excla::delay
{
// note values for the synced modes, shortest to longest (beats: a quarter note is 1)
struct Note { const char* name; const char* num; const char* den; char kind; double beats; };   // kind: ' ', 'T', 'D' or 'B' (bars)
inline constexpr Note kNotes[] = {
    { "1/64T", "1", "64", 'T', 1.0 / 24.0 }, { "1/64", "1", "64", ' ', 1.0 / 16.0 }, { "1/32T", "1", "32", 'T', 1.0 / 12.0 },
    { "1/64D", "1", "64", 'D', 3.0 / 32.0 }, { "1/32", "1", "32", ' ', 1.0 / 8.0 },  { "1/16T", "1", "16", 'T', 1.0 / 6.0 },
    { "1/32D", "1", "32", 'D', 3.0 / 16.0 }, { "1/16", "1", "16", ' ', 0.25 },       { "1/8T", "1", "8", 'T', 1.0 / 3.0 },
    { "1/16D", "1", "16", 'D', 0.375 },      { "1/8", "1", "8", ' ', 0.5 },          { "1/4T", "1", "4", 'T', 2.0 / 3.0 },
    { "1/8D", "1", "8", 'D', 0.75 },         { "1/4", "1", "4", ' ', 1.0 },          { "1/2T", "1", "2", 'T', 4.0 / 3.0 },
    { "1/4D", "1", "4", 'D', 1.5 },          { "1/2", "1", "2", ' ', 2.0 },          { "1/2D", "1", "2", 'D', 3.0 },
    { "1 BAR", "1", "", 'B', 4.0 },          { "2 BAR", "2", "", 'B', 8.0 } };
inline constexpr int kNumNotes = (int) (sizeof (kNotes) / sizeof (kNotes[0]));
inline constexpr int kDefaultNote = 10;   // 1/8
inline constexpr double kMaxDelayMs = 8000.0, kMinDelayMs = 1.0;

inline double noteMs (int note, double bpm) noexcept
{
    const auto& n = kNotes[std::clamp (note, 0, kNumNotes - 1)];
    return std::clamp (n.beats * 60000.0 / std::clamp (bpm, 10.0, 999.0), kMinDelayMs, kMaxDelayMs);
}
// the nearest note value to a time at a tempo (for the display in MS mode)
inline int nearestNote (double ms, double bpm) noexcept
{
    int best = 0; double bestD = 1.0e9;
    for (int i = 0; i < kNumNotes; ++i)
    {
        const double d = std::abs (std::log (noteMs (i, bpm) / std::max (0.001, ms)));
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

// FEEDBACK (0..200 %) -> loop gain: 180 % is unity, 200 % a runaway of 1.1
inline float loopGain (float fb) noexcept
{
    fb = std::clamp (fb, 0.0f, 200.0f);
    return fb <= 180.0f ? fb / 180.0f : 1.0f + (fb - 180.0f) * 0.005f;
}

struct Settings
{
    float delayMs = 250.0f;     // resolved by the processor (note and tempo, or milliseconds)
    int mode = 2;               // 0 L, 1 ping pong, 2 dual, 3 R
    float feedback = 80.0f;     // 0..200 %
    float hpHz = 60.0f, lpHz = 12000.0f;
    float depth = 0.0f;         // 0..100
    float rateHz = 1.0f;        // 0.1 .. 6000
    float mix = 30.0f;          // 0..100
    float outDb = 0.0f;
    int analog = 1;             // 0 off, 1..4
    bool lofi = false;
    bool bypassed = false;
};

struct AnalogLevel { float sat, asym, toneHz, hissDb, humDb, driftMs; };
inline constexpr AnalogLevel kAnalog[5] = {
    { 0.00f, 0.00f,     0.0f, -200.0f, -200.0f, 0.00f },   // off: clean (linear up to 0 dBFS, then a safety clip)
    { 0.70f, 0.04f, 15000.0f,  -96.0f, -200.0f, 0.00f },
    { 1.10f, 0.08f, 11000.0f,  -90.0f, -200.0f, 0.05f },
    { 1.60f, 0.12f,  8000.0f,  -84.0f,  -92.0f, 0.10f },
    { 2.30f, 0.16f,  6000.0f,  -78.0f,  -86.0f, 0.18f } };

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }

    void prepare (double sr, int numChannels)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        const int maxSamples = (int) std::ceil (kMaxDelayMs * 0.001 * sampleRate) + (int) std::ceil (0.01 * sampleRate) + 64;
        for (auto& l : line)
        {
            l.d.prepare (maxSamples);
            l.hp.reset(); l.lp.reset(); l.lofiHp.reset(); l.lofiLp.reset(); l.tone.reset(); l.dc.reset();
            l.dc.set (8.0, sampleRate);
            l.drift = l.driftTarget = 0.0f; l.driftCount = 0;
        }
        cur = next;
        timeS = target (cur);
        newS = timeS; xf = 0.0f; xfading = false;
        xfInc = (float) (1.0 / (0.045 * sampleRate));
        glide.setTime (0.08, sampleRate); glide.reset (timeS);
        coefS.setTime (0.02, sampleRate);
        auto set0 = [] (dsp::Smooth& s, float v) { s.reset (v); };
        set0 (gS, loopGain (cur.feedback));
        set0 (dryS, dryGain (cur.mix)); set0 (wetS, wetGain (cur.mix));
        set0 (outS, dsp::dbToGain (cur.outDb));
        set0 (bypS, cur.bypassed ? 1.0f : 0.0f);
        modS.reset (modAmp (cur)); modS.setTime (0.05, sampleRate);
        for (auto* s : { &gS, &dryS, &wetS, &outS, &bypS }) s->setTime (0.03, sampleRate);
        route = routing (cur.mode);
        hpNow = cur.hpHz; lpNow = cur.lpHz; rateNow = cur.rateHz;
        setFilters();
        phase = 0.0; tick = 0.0;
        humPhase = 0.0;
        hissLp.set (9000.0, sampleRate); hissLp.reset(); hissLp2.set (9000.0, sampleRate); hissLp2.reset();
        peak[0] = peak[1] = 0.0f;
    }

    void process (float* const* io, int n) noexcept
    {
        cur = next;
        const float tS = target (cur);
        const float gT = loopGain (cur.feedback), dryT = dryGain (cur.mix), wetT = wetGain (cur.mix), outT = dsp::dbToGain (cur.outDb);
        const float bypT = cur.bypassed ? 1.0f : 0.0f, modT = modAmp (cur);
        const Route rT = routing (cur.mode);
        const auto& an = kAnalog[std::clamp (cur.analog, 0, 4)];
        // filter cutoffs and the modulation rate glide per block
        const float a = 1.0f - std::exp (-(float) n / (0.03f * (float) sampleRate));
        hpNow *= std::pow (std::clamp (cur.hpHz, 20.0f, 20000.0f) / hpNow, a);
        lpNow *= std::pow (std::clamp (cur.lpHz, 20.0f, 20000.0f) / lpNow, a);
        rateNow *= std::pow (std::clamp (cur.rateHz, 0.1f, 6000.0f) / rateNow, a);
        setFilters();
        const double inc = rateNow / sampleRate;
        const float hiss = an.hissDb > -150.0f ? dsp::dbToGain (an.hissDb) * 1.7f : 0.0f;   // RMS of the filtered noise
        const float hum = an.humDb > -150.0f ? dsp::dbToGain (an.humDb) : 0.0f;
        const float driftAmp = an.driftMs * 0.001f * (float) sampleRate;
        const double humInc = 50.0 / sampleRate;   // mains hum, 50 Hz
        const float monoWet = cur.mode == 2 ? 0.5f : 1.0f;

        // a jump in time crossfades to a second read head; small changes glide
        if (! xfading && std::abs (tS - timeS) > 0.2f * std::max (timeS, 1.0f) + 2.0f)
        { xfading = true; xf = 0.0f; newS = tS; }

        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        float pk[2] { 0.0f, 0.0f };
        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R != nullptr ? R[i] : L[i];
            if (xfading)
            {
                newS = glide.value = newS + glide.coeff * (tS - newS);
                xf += xfInc;
                if (xf >= 1.0f) { xfading = false; xf = 0.0f; timeS = newS; }
            }
            else timeS = glide.next (tS), glide.value = timeS;
            // modulation (left and right a quarter cycle apart) and analog drift
            phase += inc; if (phase >= 1.0) phase -= 1.0;
            const float m = modS.next (modT);
            const float sL = (float) std::sin (2.0 * dsp::kPi * phase), sR = (float) std::cos (2.0 * dsp::kPi * phase);
            float y[2], e[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& l = line[(size_t) c];
                float off = m * (c == 0 ? sL : sR);
                if (driftAmp > 0.0f) off += driftAmp * driftStep (l);
                const float a0 = l.d.read (timeS + off);
                y[c] = xfading ? a0 + xf * (l.d.read (newS + off) - a0) : a0;
                e[c] = shape (l, y[c], an);
            }
            route.approach (rT, coefS.coeff);
            const float g = gS.next (gT);
            const float wL = route.aLL * inL + route.aRL * inR + g * (route.fLL * e[0] + route.fRL * e[1]);
            const float wR = route.aLR * inL + route.aRR * inR + g * (route.fLR * e[0] + route.fRR * e[1]);
            line[0].d.push (wL);
            line[1].d.push (wR);
            float wetL = line[0].dc.process (route.oLL * e[0] + route.oRL * e[1]);
            float wetR = line[1].dc.process (route.oLR * e[0] + route.oRR * e[1]);
            if (hiss > 0.0f || hum > 0.0f)
            {
                humPhase += humInc; if (humPhase >= 1.0) humPhase -= 1.0;
                const float hp = (float) (2.0 * dsp::kPi * humPhase);
                const float hm = hum * (std::sin (hp) + 0.5f * std::sin (2.0f * hp) + 0.3f * std::sin (3.0f * hp));
                wetL += hm + hiss * hissLp.lp (noise.next());
                wetR += hm + hiss * hissLp2.lp (noise2.next());
            }
            const float dg = dryS.next (dryT), wg = wetS.next (wetT), og = outS.next (outT), bp = bypS.next (bypT);
            float oL = (inL * dg + wetL * wg) * og, oR = (inR * dg + wetR * wg) * og;
            if (R == nullptr) oL = (inL * dg + monoWet * (wetL + wetR) * wg) * og;
            oL = inL + (1.0f - bp) * (oL - inL);
            oR = inR + (1.0f - bp) * (oR - inR);
            L[i] = oL; if (R != nullptr) R[i] = oR;
            pk[0] = std::max (pk[0], std::abs (oL)); pk[1] = std::max (pk[1], std::abs (R != nullptr ? oR : oL));
            // the tempo light: one tick per delay period
            tick += 1.0;
            if (tick >= (double) timeS) { tick -= std::max (1.0, (double) timeS); ticks.fetch_add (1, std::memory_order_relaxed); }
        }
        peak[0] = pk[0]; peak[1] = pk[1];
    }

    float outputPeak (int c) const noexcept { return peak[c & 1]; }
    int tickCount() const noexcept { return ticks.load (std::memory_order_relaxed); }
    double currentDelayMs() const noexcept { return (double) timeS * 1000.0 / sampleRate; }

private:
    struct Line
    {
        dsp::DelayLine d;
        dsp::SVF hp, lp, lofiHp, lofiLp;
        dsp::OnePole tone;
        dsp::DCBlock dc;
        float drift = 0.0f, driftTarget = 0.0f;
        int driftCount = 0;
    };
    struct Route
    {
        float aLL = 0, aRL = 0, aLR = 0, aRR = 0, fLL = 0, fRL = 0, fLR = 0, fRR = 0, oLL = 0, oRL = 0, oLR = 0, oRR = 0;
        void approach (const Route& t, float k) noexcept
        {
            float* d = &aLL; const float* s = &t.aLL;
            for (int i = 0; i < 12; ++i) d[i] += k * (s[i] - d[i]);
        }
    };
    static Route routing (int mode) noexcept
    {
        Route r;
        switch (mode)
        {
            case 0:  r.aLL = r.aRL = 0.5f; r.fLL = 1.0f; r.oLL = 1.0f; break;                       // L
            case 1:  r.aLL = r.aRL = 0.5f; r.fRL = 1.0f; r.fLR = 1.0f; r.oLL = r.oRR = 1.0f; break; // ping pong
            case 3:  r.aLL = r.aRL = 0.5f; r.fLL = 1.0f; r.oLR = 1.0f; break;                       // R
            default: r.aLL = r.aRR = 1.0f; r.fLL = r.fRR = 1.0f; r.oLL = r.oRR = 1.0f; break;       // dual
        }
        return r;
    }

    float target (const Settings& s) const noexcept
    {
        return (float) (std::clamp ((double) s.delayMs, kMinDelayMs, kMaxDelayMs) * 0.001 * sampleRate);
    }
    static float dryGain (float mix) noexcept { return std::min (1.0f, 2.0f * (1.0f - std::clamp (mix, 0.0f, 100.0f) * 0.01f)); }
    static float wetGain (float mix) noexcept { return std::min (1.0f, 2.0f * std::clamp (mix, 0.0f, 100.0f) * 0.01f); }
    // modulation swing in samples: 3 ms at slow rates, narrowing above 4 Hz so fast rates stay musical (FM)
    float modAmp (const Settings& s) const noexcept
    {
        const float r = std::clamp (s.rateHz, 0.1f, 6000.0f);
        const float ms = 3.0f * (r <= 4.0f ? 1.0f : std::sqrt (4.0f / r));
        return std::clamp (s.depth, 0.0f, 100.0f) * 0.01f * ms * 0.001f * (float) sampleRate;
    }

    void setFilters() noexcept
    {
        const auto& an = kAnalog[std::clamp (cur.analog, 0, 4)];
        for (auto& l : line)
        {
            l.hp.set (hpNow, 0.707, sampleRate);
            l.lp.set (lpNow, 0.707, sampleRate);
            l.lofiHp.set (320.0, 0.707, sampleRate);
            l.lofiLp.set (3300.0, 0.9, sampleRate);
            l.tone.set (an.toneHz > 0.0f ? an.toneHz : 20000.0, sampleRate);
        }
    }

    // a repeat's colour: filters, lofi, analog tone, then the loop's soft clipper (with analog asymmetry)
    float shape (Line& l, float x, const AnalogLevel& an) noexcept
    {
        if (hpNow > 20.5f) x = l.hp.hp (x);
        if (lpNow < 19900.0f) x = l.lp.lp (x);
        if (cur.lofi) x = 0.5f * dsp::softClip (2.0f * l.lofiLp.lp (l.lofiHp.hp (x)));
        if (an.toneHz > 0.0f) x = l.tone.lp (x);
        if (an.sat <= 0.0f) return safety (x);
        return dsp::softClip (an.sat * (x + an.asym * x * x)) / an.sat;
    }
    // linear up to 0 dBFS, then a soft ceiling at 1.5 (keeps runaway feedback bounded)
    static float safety (float x) noexcept
    {
        const float a = std::abs (x);
        return a <= 1.0f ? x : std::copysign (1.0f + 0.5f * dsp::softClip ((a - 1.0f) * 2.0f), x);
    }

    // slow random wander for ANALOG: a new target every 0.2-0.5 s, glided to
    float driftStep (Line& l) noexcept
    {
        if (--l.driftCount <= 0)
        {
            l.driftTarget = noise.next();
            l.driftCount = (int) ((0.35 + 0.15 * noise.next()) * sampleRate);
        }
        l.drift += driftCoeff() * (l.driftTarget - l.drift);
        return l.drift;
    }
    float driftCoeff() const noexcept { return (float) (1.0 / (0.25 * sampleRate)); }

    Settings next, cur;
    double sampleRate = 48000.0, phase = 0.0, tick = 0.0, humPhase = 0.0;
    int channels = 2;
    std::array<Line, 2> line;
    Route route;
    float timeS = 12000.0f, newS = 12000.0f, xf = 0.0f, xfInc = 0.0005f;
    bool xfading = false;
    float hpNow = 60.0f, lpNow = 12000.0f, rateNow = 1.0f;
    dsp::Smooth glide, coefS, gS, dryS, wetS, outS, bypS, modS;
    dsp::Noise noise { 7 }, noise2 { 19 };
    dsp::OnePole hissLp, hissLp2;
    float peak[2] { 0.0f, 0.0f };
    std::atomic<int> ticks { 0 };
};
} // namespace excla::delay
