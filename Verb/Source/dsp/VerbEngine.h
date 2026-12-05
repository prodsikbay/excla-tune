// EXCLA VERB engine: an algorithmic reverb with 22 modes and 3 colours, in the spirit of the Valhalla VintageVerb.
//
// Signal path (stereo in, stereo out):
//   pre-delay -> COLOR band limit (1970s: 10 kHz) -> the mode's tone -> EARLY diffusion (four allpasses a side)
//   -> ATTACK smear (a tapped delay that spreads the onset) -> an 8-line feedback delay network (and the smeared,
//   diffused input itself, so the reverb starts right at the pre-delay)
//   -> early reflections (modes that have them) -> converter grit (dirty modes) -> COLOR band limit -> HIGH / LOW CUT
//   -> MIX.
// The network: eight delay lines (lengths by mode, scaled by SIZE) with a Householder matrix. Every line has an
// allpass (LATE diffusion), a two-band decay (BASS MULT times DECAY below BASS FREQ), a high shelf cut each pass
// (HIGH SHELF dB above HIGH FREQ) and modulation of its length (MOD RATE / DEPTH): chorus, random, chaotic (with tape
// saturation) or ensemble, depending on the mode. The 1970s and 1980s colours add noisy modulation. NONLIN is a
// gated / reverse tapped delay instead of the network (ATTACK morphs gated -> decaying -> reverse).
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace excla::verb
{
inline constexpr int kLines = 8;

struct Settings
{
    float mix = 100.0f;           // %
    float predelayMs = 20.0f;     // 0..500
    float decayS = 4.0f;          // 0.2..70
    float highFreq = 6000.0f;     // 200..20000 Hz
    float highShelfDb = -24.0f;   // -24..0
    float bassFreq = 300.0f;      // 100..10000 Hz
    float bassMult = 1.5f;        // 0.25..4
    float size = 100.0f;          // %
    float attack = 50.0f;         // %
    float earlyDiff = 100.0f;     // %
    float lateDiff = 100.0f;      // %
    float modRate = 2.53f;        // 0.01..10 Hz
    float modDepth = 38.0f;       // %
    float highCut = 8000.0f;      // 200..20000 Hz
    float lowCut = 10.0f;         // 10..2000 Hz
    int mode = 0;
    int color = 0;                // 0 1970s, 1 1980s, 2 Now
    bool bypassed = false;
};

namespace lines
{
    inline constexpr float hall[kLines]      { 43.1f, 51.7f, 59.3f, 67.9f, 73.1f, 81.7f, 89.3f, 97.9f };
    inline constexpr float plate[kLines]     { 14.3f, 18.7f, 22.1f, 26.9f, 31.3f, 35.9f, 39.7f, 44.3f };
    inline constexpr float room[kLines]      { 11.3f, 13.9f, 17.1f, 19.7f, 23.3f, 26.1f, 29.9f, 33.7f };
    inline constexpr float chamber[kLines]   { 19.1f, 23.7f, 27.3f, 31.9f, 36.1f, 40.3f, 45.7f, 49.1f };
    inline constexpr float space[kLines]     { 61.3f, 71.9f, 83.1f, 93.7f, 103.3f, 113.9f, 127.1f, 137.3f };
    inline constexpr float cathedral[kLines] { 79.3f, 91.1f, 103.7f, 117.3f, 131.9f, 143.1f, 157.7f, 171.3f };
    inline constexpr float neutral[kLines]   { 29.3f, 34.1f, 38.9f, 44.3f, 49.7f, 53.9f, 59.1f, 64.7f };
}

enum ModType { Chorus, Random, Chaotic, Ensemble };
enum ErType { NoEr, RoomEr, AmbienceEr, DiscreteEr };

struct Mode
{
    const char* name;
    const char* desc;      // what it is, for the description box
    const float* lines;    // line lengths at SIZE 100 % (ms)
    float lineScale;
    float diffScale;       // input diffuser lengths (x the base set)
    float earlyG;          // input diffuser gain at EARLY 100 %
    float loopApMs;        // the in-loop allpass
    float lateG;           // in-loop allpass gain at LATE 100 %
    float modMs;           // excursion at DEPTH 100 % (ms)
    int modType;
    int erType;
    float erLevel;
    float attackMs;        // longest onset smear (ATTACK 100 %)
    float toneDb;          // a high shelf at 4 kHz on the way in: + bright, - dark
    int bits;              // converter grit (0 = none)
    float drive;           // in-loop saturation (0 = none)
    bool nonlin;
};

inline constexpr int kNumModes = 22;
inline const Mode kModes[kNumModes] = {
    { "Concert Hall", "slow attack, low initial echo density, chorused modulation, dark tone",          lines::hall, 1.0f, 1.4f, 0.62f, 9.0f, 0.45f, 0.9f, Chorus, NoEr, 0.0f, 140.0f, -1.0f, 0, 0.0f, false },
    { "Bright Hall", "a Concert Hall with a brighter start and deeper chorus",                          lines::hall, 1.0f, 1.2f, 0.70f, 8.0f, 0.50f, 1.4f, Chorus, NoEr, 0.0f, 80.0f, 3.0f, 0, 0.0f, false },
    { "Plate", "bright, dense and diffuse from the first moment, chorused",                             lines::plate, 1.0f, 0.7f, 0.75f, 4.7f, 0.60f, 0.6f, Chorus, NoEr, 0.0f, 30.0f, 2.0f, 0, 0.0f, false },
    { "Room", "medium diffusion with early reflections, darker tone, chorused",                         lines::room, 1.0f, 0.6f, 0.60f, 3.1f, 0.50f, 0.5f, Chorus, RoomEr, 0.5f, 40.0f, -2.0f, 0, 0.0f, false },
    { "Chamber", "dense and transparent, less coloured than a plate or a room",                         lines::chamber, 1.0f, 0.9f, 0.72f, 5.3f, 0.62f, 0.35f, Chorus, RoomEr, 0.3f, 50.0f, 0.0f, 0, 0.0f, false },
    { "Random Space", "deep and wide, slow attack, randomly wandering delays instead of chorus",         lines::space, 1.0f, 1.6f, 0.65f, 11.0f, 0.55f, 1.6f, Random, NoEr, 0.0f, 250.0f, -1.0f, 0, 0.0f, false },
    { "Chorus Space", "deep and wide like Random Space, with chorused modulation",                      lines::space, 1.0f, 1.6f, 0.65f, 11.0f, 0.55f, 1.4f, Chorus, NoEr, 0.0f, 250.0f, -1.0f, 0, 0.0f, false },
    { "Ambience", "random early reflections and a short tail; ATTACK balances the two",                 lines::room, 0.8f, 0.6f, 0.60f, 3.1f, 0.50f, 0.4f, Random, AmbienceEr, 1.0f, 0.0f, 0.0f, 0, 0.0f, false },
    { "Sanctuary", "an early German digital sound: discrete echoes and converter grit",                 lines::cathedral, 0.7f, 1.0f, 0.50f, 7.0f, 0.40f, 0.5f, Chorus, DiscreteEr, 0.6f, 60.0f, -2.0f, 12, 0.0f, false },
    { "Dirty Hall", "a lush, gritty Concert Hall with early converter artefacts",                       lines::hall, 1.0f, 1.4f, 0.62f, 9.0f, 0.45f, 1.2f, Chorus, NoEr, 0.0f, 120.0f, -1.0f, 12, 0.0f, false },
    { "Dirty Plate", "the Dirty Hall grit on a dense plate, with a metallic sheen",                     lines::plate, 1.0f, 0.7f, 0.75f, 4.7f, 0.65f, 0.5f, Chorus, NoEr, 0.0f, 30.0f, 3.0f, 12, 0.0f, false },
    { "Smooth Plate", "smooth, transparent and long, gently wandering",                                 lines::plate, 1.15f, 0.8f, 0.75f, 5.3f, 0.68f, 0.45f, Random, NoEr, 0.0f, 30.0f, 0.0f, 0, 0.0f, false },
    { "Smooth Room", "a smooth, transparent room in the Smooth Plate style",                            lines::room, 1.0f, 0.6f, 0.70f, 3.3f, 0.65f, 0.35f, Random, RoomEr, 0.3f, 30.0f, 0.0f, 0, 0.0f, false },
    { "Smooth Random", "a transparent random room / hall with a tight attack and a smooth decay",        lines::space, 0.6f, 1.0f, 0.70f, 7.0f, 0.65f, 0.6f, Random, NoEr, 0.0f, 20.0f, 0.0f, 0, 0.0f, false },
    { "Nonlin", "gated and reverse reverbs: ATTACK morphs gated, decaying and reverse",                  lines::room, 1.0f, 0.8f, 0.70f, 3.1f, 0.50f, 0.0f, Chorus, NoEr, 0.0f, 0.0f, 0.0f, 0, 0.0f, true },
    { "Chaotic Hall", "a Concert Hall with tape-echo wow and saturation",                               lines::hall, 1.0f, 1.4f, 0.62f, 9.0f, 0.50f, 1.8f, Chaotic, NoEr, 0.0f, 120.0f, -1.0f, 0, 1.5f, false },
    { "Chaotic Chamber", "smooth chaotic modulation and tape saturation: depth without colour",          lines::chamber, 1.0f, 0.9f, 0.72f, 5.3f, 0.62f, 1.0f, Chaotic, NoEr, 0.0f, 50.0f, 0.0f, 0, 1.2f, false },
    { "Chaotic Neutral", "chaotic modulation on a colourless network: the input plus reverb",           lines::neutral, 1.0f, 1.0f, 0.70f, 6.0f, 0.65f, 1.2f, Chaotic, NoEr, 0.0f, 60.0f, 0.0f, 0, 0.0f, false },
    { "Cathedral", "long, clear decays with ensemble modulation",                                       lines::cathedral, 1.0f, 1.6f, 0.68f, 12.0f, 0.62f, 1.0f, Ensemble, NoEr, 0.0f, 180.0f, 0.0f, 0, 0.0f, false },
    { "Palace", "an open, spacious room simulator with early reflections",                              lines::room, 2.2f, 1.2f, 0.65f, 6.0f, 0.55f, 0.6f, Chorus, RoomEr, 0.4f, 60.0f, 1.0f, 0, 0.0f, false },
    { "Chamber1979", "a colourful late-70s chamber with modern modulation and decay",                   lines::chamber, 1.1f, 1.0f, 0.65f, 5.3f, 0.50f, 0.8f, Chorus, RoomEr, 0.25f, 60.0f, -1.5f, 0, 0.0f, false },
    { "Hall1984", "a smoother Concert Hall with less metallic decay and a vintage tone",                 lines::hall, 1.05f, 1.4f, 0.66f, 9.0f, 0.65f, 0.7f, Chorus, NoEr, 0.0f, 120.0f, -1.5f, 0, 0.0f, false },
};

struct Color { const char* name; const char* desc; float bandHz; float jitter; float toneDb; };
inline constexpr int kNumColors = 3;
inline constexpr Color kColors[kNumColors] = {
    { "1970s", "downsampled (10 kHz bandwidth), dark, noisier modulation", 10000.0f, 0.35f, -1.5f },
    { "1980s", "full bandwidth, brighter, noisy modulation with different artefacts", 0.0f, 0.25f, 1.5f },
    { "Now", "full bandwidth, clean and colourless modulation", 0.0f, 0.0f, 0.0f },
};

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }
    int latency() const noexcept { return 0; }

    void prepare (double sr, int numChannels)
    {
        fs = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        const auto ms = [this] (double m) { return (int) std::ceil (m * 0.001 * fs) + 16; };
        for (auto& p : pre) p.prepare (ms (500.0 + 80.0));          // pre-delay, and the early reflections after it
        for (auto& c : diff) for (auto& a : c) a.d.prepare (ms (14.0));
        for (auto& s : smear) s.prepare (ms (300.0));
        for (auto& n : nl) n.prepare (ms (1100.0));
        for (int i = 0; i < kLines; ++i) { line[(size_t) i].prepare (ms (171.3 * 1.15 + 6.0)); loopAp[(size_t) i].d.prepare (ms (16.0)); }
        noise = dsp::Noise (0x51ed27u);
        cur = next;
        sizeF = sizeFactor (cur.size);
        mixS.setTime (0.02, fs); preS.setTime (0.06, fs); runS.setTime (0.012, fs);
        reset();
    }

    void reset()
    {
        for (auto& p : pre) p.reset();
        for (auto& c : diff) for (auto& a : c) a.d.reset();
        for (auto& s : smear) s.reset();
        for (auto& n : nl) n.reset();
        for (int i = 0; i < kLines; ++i)
        {
            line[(size_t) i].reset(); loopAp[(size_t) i].d.reset();
            bassLp[(size_t) i] = hfLp[(size_t) i] = 0.0f;
            lfoPrev[(size_t) i] = lfoNext[(size_t) i] = 0.0f; rndFrom[(size_t) i] = rndTo[(size_t) i] = 0.0f; rndT[(size_t) i] = 1.0f;
            slowFrom[(size_t) i] = slowTo[(size_t) i] = 0.0f; slowT[(size_t) i] = 1.0f; jit[(size_t) i] = 0.0f;
        }
        for (auto& f : bandIn) for (auto& s : f) s.reset();
        for (auto& f : bandOut) for (auto& s : f) s.reset();
        for (auto& t : tone) t.reset();
        for (auto& f : hiCut) f.reset();
        for (auto& f : loCut) f.reset();
        phase = 0.0;
        cur = next;
        activeMode = std::clamp (cur.mode, 0, kNumModes - 1);
        activeColor = std::clamp (cur.color, 0, kNumColors - 1);
        sizeF = sizeFactor (cur.size);
        mixS.reset (cur.bypassed ? 0.0f : cur.mix * 0.01f);
        preS.reset (preSamples (cur.predelayMs));
        runS.reset (1.0f);
        lastFilterKey = -1.0f;
        updateBlock();
    }

    // ptr[1] may be null (mono in and out)
    void process (float* const* ptr, int n) noexcept
    {
        cur = next;
        const int nc = (ptr[1] != nullptr && channels > 1) ? 2 : 1;
        int done = 0;
        while (done < n)
        {
            const int m = std::min (kSub, n - done);
            // a mode or colour change: fade the reverb out, switch, fade back in
            const bool switching = std::clamp (cur.mode, 0, kNumModes - 1) != activeMode || std::clamp (cur.color, 0, kNumColors - 1) != activeColor;
            if (switching && runS.value < 0.002f)
            {
                activeMode = std::clamp (cur.mode, 0, kNumModes - 1);
                activeColor = std::clamp (cur.color, 0, kNumColors - 1);
                lastFilterKey = -1.0f;
            }
            updateBlock();
            const float runTarget = switching ? 0.0f : 1.0f;
            const float mixTarget = cur.bypassed ? 0.0f : std::clamp (cur.mix, 0.0f, 100.0f) * 0.01f;
            const float preTarget = preSamples (cur.predelayMs);
            for (int k = 0; k < m; ++k)
            {
                const int i = done + k;
                const float frac = (float) (k + 1) / (float) m;
                const float run = step (runS, runTarget), mix = step (mixS, mixTarget), pd = preS.next (preTarget);
                const float inL = ptr[0][i], inR = nc > 1 ? ptr[1][i] : inL;
                float wL = 0.0f, wR = 0.0f;
                tick (inL, inR, pd, frac, wL, wR);
                wL *= run; wR *= run;
                ptr[0][i] = inL + mix * (wL - inL);
                if (nc > 1) ptr[1][i] = inR + mix * (wR - inR);
            }
            done += m;
        }
    }

private:
    static constexpr int kSub = 32;

    struct AP   // Schroeder allpass on a delay line (fractional length)
    {
        dsp::DelayLine d;
        float process (float x, float len, float g) noexcept
        {
            const float z = d.read (len);
            const float w = x + g * z;
            d.push (w);
            return z - g * w;
        }
    };

    static float step (dsp::Smooth& s, float target) noexcept
    {
        s.next (target);
        if (std::abs (s.value - target) < 1.0e-6f) s.value = target;
        return s.value;
    }
    float sizeFactor (float size) const noexcept { return 0.22f + 0.78f * std::clamp (size, 0.0f, 100.0f) * 0.01f; }
    float preSamples (float msv) const noexcept { return 2.0f + std::clamp (msv, 0.0f, 500.0f) * 0.001f * (float) fs; }
    static float tptG (double hz, double sr) noexcept
    {
        const double g = std::tan (dsp::kPi * std::clamp (hz, 5.0, sr * 0.45) / sr);
        return (float) (g / (1.0 + g));
    }

    // the per-block settings (every 32 samples)
    void updateBlock() noexcept
    {
        const Mode& md = kModes[activeMode];
        const Color& co = kColors[activeColor];
        const float fsF = (float) fs;
        // SIZE glides (about 0.25 s) so moving it doesn't zip
        sizeF += (sizeFactor (cur.size) - sizeF) * (1.0f - std::exp (-(float) kSub / (0.25f * fsF)));
        const float decay = std::clamp (cur.decayS, 0.2f, 70.0f), bm = std::clamp (cur.bassMult, 0.25f, 4.0f);
        lateG = md.lateG * std::clamp (cur.lateDiff, 0.0f, 100.0f) * 0.01f;
        earlyG = md.earlyG * std::clamp (cur.earlyDiff, 0.0f, 100.0f) * 0.01f;
        for (int i = 0; i < kLines; ++i)
        {
            const auto u = (size_t) i;
            len[u] = md.lines[i] * md.lineScale * sizeF * 0.001f * fsF;
            apLen[u] = md.loopApMs * (0.8f + 0.4f * (float) ((i * 5) % 8) / 7.0f) * (0.5f + 0.5f * sizeF) * 0.001f * fsF;
            const float loop = len[u] + apLen[u];
            gMid[u] = std::pow (10.0f, -3.0f * loop / (fsF * decay));
            gLow[u] = std::pow (10.0f, -3.0f * loop / (fsF * decay * bm));
        }
        gBass = tptG (std::clamp (cur.bassFreq, 100.0f, 10000.0f), fs);
        gHf = tptG (std::clamp (cur.highFreq, 200.0f, 20000.0f), fs);
        shelf = dsp::dbToGain (std::clamp (cur.highShelfDb, -24.0f, 0.0f));
        modSamples = md.modMs * std::clamp (cur.modDepth, 0.0f, 100.0f) * 0.01f * 0.001f * fsF;
        // the input diffusers: base lengths (ms), the right side slightly longer
        static constexpr float base[4] = { 1.31f, 2.13f, 3.91f, 5.73f };
        for (int c = 0; c < 2; ++c)
            for (int a = 0; a < 4; ++a)
                diffLen[(size_t) c][(size_t) a] = std::max (2.0f, base[a] * md.diffScale * (c == 0 ? 1.0f : 1.083f) * (0.6f + 0.4f * sizeF) * 0.001f * fsF);
        // ATTACK: six taps spread over the onset, weighted later as ATTACK rises; Ambience uses it as the balance
        const float att = std::clamp (cur.attack, 0.0f, 100.0f) * 0.01f;
        const float spread = md.attackMs * att * (0.5f + 0.5f * sizeF) * 0.001f * fsF;
        float sum = 0.0f, sq = 0.0f;
        for (int k = 0; k < kSmear; ++k)
        {
            const float x = (float) k / (float) (kSmear - 1);
            smearT[(size_t) k] = 1.0f + spread * x;
            smearW[(size_t) k] = std::pow (0.15f + x, 3.0f * att) * (k == 0 ? 1.0f + 4.0f * (1.0f - att) : 1.0f);
            sum += smearW[(size_t) k]; sq += smearW[(size_t) k] * smearW[(size_t) k];
        }
        // energy-preserving when the taps are spread, amplitude-preserving when they meet
        const float norm = spread > 8.0f ? 1.0f / std::sqrt (sq) : 1.0f / sum;
        for (auto& w : smearW) w *= norm;
        tailGain = md.erType == AmbienceEr ? 0.25f + 0.75f * att : 1.0f;
        erGain = md.erType == AmbienceEr ? md.erLevel * (1.0f - 0.85f * att) : md.erLevel * (1.0f - 0.5f * att);
        // early reflection patterns (ms at SIZE 100 %)
        static constexpr float roomEr[12] = { 3.1f, 5.3f, 7.9f, 10.7f, 13.1f, 16.3f, 19.9f, 23.3f, 27.1f, 31.7f, 36.1f, 41.3f };
        static constexpr float ambEr[12] = { 2.3f, 4.1f, 6.7f, 9.9f, 14.2f, 18.8f, 24.5f, 30.1f, 37.7f, 44.9f, 53.3f, 61.7f };
        static constexpr float discEr[12] = { 7.1f, 15.3f, 23.9f, 31.7f, 43.1f, 52.9f, 61.3f, 72.7f, 0.0f, 0.0f, 0.0f, 0.0f };
        const float* er = md.erType == AmbienceEr ? ambEr : (md.erType == DiscreteEr ? discEr : roomEr);
        for (int k = 0; k < 12; ++k)
        {
            erT[(size_t) k] = er[k] * sizeF * 0.001f * fsF;
            erW[(size_t) k] = er[k] > 0.0f ? std::pow (md.erType == DiscreteEr ? 0.82f : 0.88f, (float) k) * 0.45f : 0.0f;
        }
        // NONLIN: 32 taps over a length set by DECAY and SIZE; ATTACK morphs gated -> decaying -> reverse
        if (md.nonlin)
        {
            const float T = std::clamp (0.08f + 0.25f * decay, 0.08f, 1.0f) * (0.4f + 0.6f * sizeF) * fsF;
            float s2 = 0.0f;
            for (int k = 0; k < kNl; ++k)
            {
                const float x = ((float) k + 0.5f) / (float) kNl;
                const float jitterL = 0.3f * std::sin (12.9898f * (float) (k + 1)), jitterR = 0.3f * std::sin (78.233f * (float) (k + 1));
                nlT[0][(size_t) k] = std::max (2.0f, T * (x + jitterL / (float) kNl));
                nlT[1][(size_t) k] = std::max (2.0f, T * (x + jitterR / (float) kNl));
                const float gated = 1.0f, decaying = std::exp (-3.0f * x), reverse = std::pow (x, 1.5f);
                const float w = att < 0.5f ? gated + (decaying - gated) * (att * 2.0f) : decaying + (reverse - decaying) * ((att - 0.5f) * 2.0f);
                nlW[(size_t) k] = w * ((k * 7) % 3 == 1 ? -1.0f : 1.0f);
                s2 += w * w;
            }
            for (auto& w : nlW) w *= 0.9f / std::sqrt (std::max (s2, 1.0e-6f));
        }
        // the filters (only when something moved)
        const float key = std::clamp (cur.highCut, 200.0f, 20000.0f) + 7.0f * std::clamp (cur.lowCut, 10.0f, 2000.0f) + 1.0e5f * (float) activeMode + 3.0e6f * (float) activeColor;
        if (std::abs (key - lastFilterKey) > 1.0e-3f)
        {
            lastFilterKey = key;
            const double top = 0.45 * fs;
            for (int c = 0; c < 2; ++c)
            {
                hiCut[(size_t) c].set (std::min ((double) std::clamp (cur.highCut, 200.0f, 20000.0f), top), 0.7071, fs);
                loCut[(size_t) c].set (std::clamp (cur.lowCut, 10.0f, 2000.0f), 0.7071, fs);
                tone[(size_t) c].set (dsp::SVFEq::Type::HighShelf, std::min (4000.0, top), 0.7071, md.toneDb + co.toneDb, fs);
                const double band = co.bandHz > 0.0f ? std::min ((double) co.bandHz, top) : top;
                // an 8th order Butterworth at the colour's bandwidth, before and after (the steep filters of a
                // downsampled converter)
                static constexpr double q8[] = { 0.50980, 0.60134, 0.89998, 2.56292 };
                for (int k = 0; k < 4; ++k) { bandIn[(size_t) c][(size_t) k].set (band, q8[k], fs); bandOut[(size_t) c][(size_t) k].set (band, q8[k], fs); }
            }
            limitBand = co.bandHz > 0.0f;
        }
        // modulation: the next LFO values (interpolated across the block)
        const float rate = std::clamp (cur.modRate, 0.01f, 10.0f);
        const double dt = (double) kSub / fs;
        phase += rate * dt; phase -= std::floor (phase);
        const float twoPi = 2.0f * (float) dsp::kPi;
        for (int i = 0; i < kLines; ++i)
        {
            const auto u = (size_t) i;
            lfoPrev[u] = lfoNext[u];
            float v = 0.0f;
            const float ph = (float) phase + (float) i / (float) kLines;
            if (md.modType == Chorus) v = std::sin (twoPi * ph);
            else if (md.modType == Ensemble) v = 0.6f * std::sin (twoPi * ph) + 0.4f * std::sin (twoPi * (1.37f * (float) phase + (float) i * 0.2f));
            else
            {
                // random: a new target every period, raised-cosine glides between them
                rndT[u] += rate * (float) dt;
                if (rndT[u] >= 1.0f) { rndT[u] -= std::floor (rndT[u]); rndFrom[u] = rndTo[u]; rndTo[u] = noise.next(); }
                v = rndFrom[u] + (rndTo[u] - rndFrom[u]) * (0.5f - 0.5f * std::cos ((float) dsp::kPi * rndT[u]));
                if (md.modType == Chaotic)
                {
                    slowT[u] += 0.11f * rate * (float) dt + 0.02f * (float) dt;
                    if (slowT[u] >= 1.0f) { slowT[u] -= std::floor (slowT[u]); slowFrom[u] = slowTo[u]; slowTo[u] = noise.next(); }
                    v = 0.6f * v + 0.8f * (slowFrom[u] + (slowTo[u] - slowFrom[u]) * (0.5f - 0.5f * std::cos ((float) dsp::kPi * slowT[u])));
                }
            }
            // the vintage colours add noisy modulation
            jit[u] += 0.25f * (noise.next() - jit[u]);
            lfoNext[u] = v + co.jitter * jit[u];
        }
    }

    // one stereo sample through the reverb
    void tick (float inL, float inR, float pd, float frac, float& outL, float& outR) noexcept
    {
        const Mode& md = kModes[activeMode];
        // pre-delay (the early reflections read the same line further back)
        pre[0].push (inL); pre[1].push (inR);
        float x[2] = { pre[0].read (pd), pre[1].read (pd) };
        float er[2] = { 0.0f, 0.0f };
        if (md.erType != NoEr && erGain > 0.0f)
            for (int k = 0; k < 12; ++k)
                if (erW[(size_t) k] > 0.0f)
                {
                    const float t = pd + erT[(size_t) k];
                    const float a = pre[0].read (t), b = pre[1].read (t + 0.37f * erT[(size_t) k] * 0.1f);
                    const float sgn = (k & 1) ? -1.0f : 1.0f;
                    er[0] += erW[(size_t) k] * (k % 3 == 2 ? b : a) * sgn;
                    er[1] += erW[(size_t) k] * (k % 3 == 1 ? a : b) * (k % 4 == 3 ? -sgn : sgn);
                }
        float s[2];
        for (int c = 0; c < 2; ++c)
        {
            float v = x[c];
            if (limitBand) for (auto& f : bandIn[(size_t) c]) v = f.lp (v);
            v = tone[(size_t) c].process (v);
            for (int a = 0; a < 4; ++a) v = diff[(size_t) c][(size_t) a].process (v, diffLen[(size_t) c][(size_t) a], (a & 1) ? -earlyG : earlyG);
            // ATTACK smear
            smear[(size_t) c].push (v);
            float sm = 0.0f;
            for (int k = 0; k < kSmear; ++k) sm += smearW[(size_t) k] * smear[(size_t) c].read (smearT[(size_t) k]);
            s[c] = sm;
        }
        float wet[2] = { 0.0f, 0.0f };
        if (md.nonlin)
        {
            for (int c = 0; c < 2; ++c)
            {
                nl[(size_t) c].push (s[c]);
                float acc = 0.0f;
                for (int k = 0; k < kNl; ++k) acc += nlW[(size_t) k] * nl[(size_t) c].read (nlT[(size_t) c][(size_t) k]);
                wet[c] = acc * 2.2f;
            }
        }
        else
        {
            // the network: read every line (modulated), allpass, decay, damping
            std::array<float, kLines> z;
            float sum = 0.0f;
            for (int i = 0; i < kLines; ++i)
            {
                const auto u = (size_t) i;
                const float lfo = lfoPrev[u] + (lfoNext[u] - lfoPrev[u]) * frac;
                const float y = line[u].read (std::max (4.0f, len[u] + modSamples * lfo));
                float v = loopAp[u].process (y, std::max (2.0f, apLen[u]), (i & 1) ? -lateG : lateG);
                // two-band decay: below BASS FREQ the decay is BASS MULT times DECAY
                const float bv = (v - bassLp[u]) * gBass; const float low = bv + bassLp[u]; bassLp[u] = low + bv;
                v = gLow[u] * low + gMid[u] * (v - low);
                // the high shelf cut each pass
                const float hv = (v - hfLp[u]) * gHf; const float lo = hv + hfLp[u]; hfLp[u] = lo + hv;
                v = lo + shelf * (v - lo);
                if (md.drive > 0.0f) v = std::tanh (v * md.drive) / md.drive;
                z[u] = v;
                sum += v;
                const float sgn = (i & 2) ? -1.0f : 1.0f;
                wet[0] += (i < 4 ? 1.0f : -1.0f) * y;
                wet[1] += sgn * ((i & 1) ? -1.0f : 1.0f) * y;
            }
            // Householder feedback plus the input (left and right into different line patterns)
            const float h = sum * (2.0f / (float) kLines);
            static constexpr float pL[kLines] = { 1, 1, -1, -1, 1, 1, -1, -1 }, pR[kLines] = { 1, -1, -1, 1, 1, -1, -1, 1 };
            for (int i = 0; i < kLines; ++i)
                line[(size_t) i].push (z[(size_t) i] - h + 0.5f * (pL[i] * s[0] + pR[i] * s[1]));
            // the diffused input itself starts the reverb right at the pre-delay (the network's echoes follow)
            wet[0] = (0.42f * wet[0] + 0.3f * s[0]) * tailGain; wet[1] = (0.42f * wet[1] + 0.3f * s[1]) * tailGain;
        }
        for (int c = 0; c < 2; ++c)
        {
            float v = wet[c] + erGain * er[c];
            if (md.bits > 0) { const float q = (float) (1 << (md.bits - 1)); v = std::round (v * q) / q; }
            if (limitBand) for (auto& f : bandOut[(size_t) c]) v = f.lp (v);
            v = loCut[(size_t) c].hp (hiCut[(size_t) c].lp (v));
            wet[c] = v;
        }
        // flush tiny values (no denormals in the feedback)
        if (++flushCount >= 4096)
        {
            flushCount = 0;
            for (auto& f : bassLp) if (std::abs (f) < 1.0e-20f) f = 0.0f;
            for (auto& f : hfLp) if (std::abs (f) < 1.0e-20f) f = 0.0f;
        }
        outL = wet[0]; outR = wet[1];
    }

    static constexpr int kSmear = 6, kNl = 32;
    Settings next, cur;
    double fs = 48000.0;
    int channels = 2;
    int activeMode = 0, activeColor = 0;
    float sizeF = 1.0f;
    std::array<dsp::DelayLine, 2> pre, smear, nl;
    std::array<std::array<AP, 4>, 2> diff;
    std::array<std::array<float, 4>, 2> diffLen {};
    std::array<dsp::DelayLine, kLines> line;
    std::array<AP, kLines> loopAp;
    std::array<float, kLines> len {}, apLen {}, gMid {}, gLow {}, bassLp {}, hfLp {};
    std::array<float, kLines> lfoPrev {}, lfoNext {}, rndFrom {}, rndTo {}, rndT {}, slowFrom {}, slowTo {}, slowT {}, jit {};
    std::array<float, kSmear> smearT {}, smearW {};
    std::array<float, 12> erT {}, erW {};
    std::array<std::array<float, kNl>, 2> nlT {};
    std::array<float, kNl> nlW {};
    std::array<std::array<dsp::SVF, 4>, 2> bandIn, bandOut;
    std::array<dsp::SVFEq, 2> tone;
    std::array<dsp::SVF, 2> hiCut, loCut;
    float lateG = 0.0f, earlyG = 0.0f, gBass = 0.0f, gHf = 0.0f, shelf = 1.0f, modSamples = 0.0f, tailGain = 1.0f, erGain = 0.0f;
    float lastFilterKey = -1.0f;
    bool limitBand = false;
    double phase = 0.0;
    int flushCount = 0;
    dsp::Noise noise;
    dsp::Smooth mixS, preS, runS;
};
} // namespace excla::verb
