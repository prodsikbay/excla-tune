// EXCLA TAPE engine: a 1960s four-track tape machine with three tape formulas and a tape echo, in the spirit of the
// Waves / Abbey Road J37.
//
// Record:    INPUT gain -> record pre-emphasis -> tape saturation (4x oversampled) -> de-emphasis. FORMULA sets how
//            early the tape saturates and how much top end it keeps (815 cleanest and flattest, 888 grainiest and
//            darkest); SPEED (15 / 7.5 ips) moves the head bump and the top-end limit; BIAS over NOM gives a duller
//            sound with less distortion. SAT drives the tape harder at a matched level.
// Playback:  wow (slow drift) and flutter (fast, with a little level wobble) from a modulated delay; DEPTH -50 is off,
//            0 the machine's reference amount, +50 sixteen times it; RATE scales the speed 0.25x .. 4x. Then the
//            repro head: head bump and low-end roll-off, high-frequency loss, tape hiss (NOISE, off by default).
//            TRACKS 2 and 3 are modelled a little differently; 2+3 puts one on each side, a slightly wider image.
// Echo:      tape delay from the playback (1 .. 2000 ms): SLAP (one repeat, LEVEL -40 .. 0 dB) or FDBK (LEVEL sets the
//            feedback), HP / LP on the echo, INSERT (tape + echo) or SEND / RETURN (echo only).
// OUTPUT gain after the tape, before the echo. Latency: the oversampler plus the wow / flutter centre delay, reported.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>

namespace excla::tape
{
struct Settings
{
    int formula = 2;           // 0 = 888, 1 = 811, 2 = 815
    int speed = 1;             // 0 = 7.5 ips, 1 = 15 ips
    int bias = 0;              // 0 = NOM, 1 = +3, 2 = +5
    int tracks = 0;            // 0 = track 2, 1 = track 3, 2 = 2 + 3 (left / right)
    float inDb = 0.0f, outDb = 0.0f;
    float wowRate = 0.0f, wowDepth = 0.0f, flutRate = 0.0f, flutDepth = 0.0f;   // -50 .. +50 (depth -50 = off)
    float noiseDb = -25.0f;    // -24 .. +24 dB around the tape's own hiss; -25 = off
    float sat = 0.0f;          // 0 .. 30
    int dType = 0;             // 0 = slap, 1 = feedback
    int dMode = 0;             // 0 = insert, 1 = send / return
    float dTimeMs = 184.0f;
    float dLevel = 0.0f;       // 0 .. 100 (0 = off)
    float hpHz = 16.0f, lpHz = 21000.0f;   // echo filters (16 Hz / 21 kHz = off)
    bool bypassed = false;
};

struct Tuning
{
    static constexpr double kBaseDrive = 2.85;       // 815 / 15 ips / NOM: about 3 % third harmonic at -10 dBFS (0 VU = -18 dBFS)
    static constexpr double kWowDev = 0.0006;        // reference speed deviation (0.06 %)
    static constexpr double kFlutDev = 0.00025;      // (0.025 %)
    static constexpr double kWowHz = 0.55, kFlutHz = 7.5;
    static constexpr double kModMs = 6.0;            // most the wow / flutter delay may swing (each way)
    static constexpr double kHissDb = -70.0;         // reference hiss (RMS) at NOISE 0
    static constexpr float kBias = 0.05f;            // a touch of asymmetry: a little second harmonic
};

inline float slapGainFor (float level) noexcept { return level <= 0.05f ? 0.0f : dsp::dbToGain (-40.0f + 0.4f * level); }
inline float feedbackFor (float level) noexcept { return 0.92f * std::clamp (level, 0.0f, 100.0f) * 0.01f; }
inline double depthFactor (float d) noexcept { return d <= -49.5f ? 0.0 : std::pow (2.0, d / 12.5); }
inline double rateFactor (float r) noexcept { return std::pow (2.0, r / 25.0); }

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }

    // latency in samples at the prepared rate: oversampler + wow / flutter centre delay
    int latency() const noexcept { return osLatency + centre; }

    void prepare (double sr, int numChannels)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        centre = (int) std::ceil ((Tuning::kModMs + 0.5) * 0.001 * sampleRate) + 3;
        maxMod = (float) centre - 3.0f;
        for (auto& v : voice)
        {
            v.os.prepare();
            v.wow.prepare (2 * centre + 8);
            v.raw.prepare (centre + 64);
            v.echo.prepare ((int) std::ceil (2.05 * sampleRate) + 8);
        }
        osLatency = voice[0].os.latency();
        inS.setTime (0.03, sampleRate); outS.setTime (0.03, sampleRate); driveS.setTime (0.05, sampleRate); makeS.setTime (0.05, sampleRate);
        timeS.setTime (0.25, sampleRate); wetS.setTime (0.03, sampleRate); fbS.setTime (0.03, sampleRate);
        sendS.setTime (0.03, sampleRate);
        cur = next;
        configured = false;
        first = true;
        reset();
    }

    void reset()
    {
        for (auto& v : voice)
        {
            v.os.reset(); v.wow.reset(); v.raw.reset(); v.echo.reset();
            v.pre.reset(); v.de.reset(); v.bump.reset(); v.lowCut.reset(); v.hf.reset(); v.hf2.reset(); v.biasShelf.reset();
            v.hiss.reset(); v.ehp.reset(); v.elp.reset(); v.dc.reset();
        }
        wowPh = flutPh = driftPh = 0.0; d0 = d1 = 0.0f;
    }

    void process (float* const* io, int n) noexcept
    {
        const bool changed = ! configured || next.formula != cur.formula || next.speed != cur.speed || next.bias != cur.bias
                             || next.tracks != cur.tracks || std::abs (next.hpHz - cur.hpHz) > 0.01f || std::abs (next.lpHz - cur.lpHz) > 0.1f;
        cur = next;
        if (changed) configure();

        const float inT = dsp::dbToGain (cur.inDb), outT = dsp::dbToGain (cur.outDb);
        const float driveT = (float) (drive * std::pow (10.0, (0.6 * std::clamp (cur.sat, 0.0f, 30.0f)) / 20.0));
        // SAT keeps a 0 VU signal at the same level: make up what the extra drive squashes
        auto squash = [] (double d) { const double a = 0.1259 * 0.8 * d; return a / std::tanh (a); };
        const float makeT = (float) (squash (driveT) / squash (drive));
        const double wowF = depthFactor (cur.wowDepth), flutF = depthFactor (cur.flutDepth);
        const double fw = Tuning::kWowHz * rateFactor (cur.wowRate), ff = Tuning::kFlutHz * rateFactor (cur.flutRate);
        const double wowAmp = std::min ((double) maxMod, Tuning::kWowDev * wowF / (2.0 * dsp::kPi * fw) * sampleRate);
        const double flutAmp = std::min ((double) maxMod * 0.5, Tuning::kFlutDev * flutF / (2.0 * dsp::kPi * ff) * sampleRate);
        const float flutAm = (float) std::min (0.2, 0.012 * flutF);
        const float timeT = (float) (std::clamp (cur.dTimeMs, 1.0f, 2000.0f) * 0.001 * sampleRate);
        const bool fdbk = cur.dType == 1;
        const float wetT = fdbk ? feedbackFor (cur.dLevel) : slapGainFor (cur.dLevel);
        const float fbT = fdbk ? feedbackFor (cur.dLevel) : 0.0f;
        const float sendT = cur.dMode == 1 ? 0.0f : 1.0f;
        const float hissT = cur.noiseDb <= -24.5f ? 0.0f : (float) std::pow (10.0, (Tuning::kHissDb + hissOffset + cur.noiseDb) / 20.0) * 1.732f;
        if (first)
        {
            inS.reset (inT); outS.reset (outT); driveS.reset (driveT); makeS.reset (makeT); timeS.reset (timeT); wetS.reset (wetT); fbS.reset (fbT); sendS.reset (sendT);
            first = false;
        }

        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        double inSum = 0.0, outSum = 0.0;
        const int nch = channels;
        for (int i = 0; i < n; ++i)
        {
            const float gIn = inS.next (inT), gOut = outS.next (outT), dr = driveS.next (driveT), mk = makeS.next (makeT);
            const float dt = timeS.next (timeT), wet = wetS.next (wetT), fb = fbS.next (fbT), send = sendS.next (sendT);
            // the tape's motion is shared by both tracks
            wowPh += fw / sampleRate; wowPh -= std::floor (wowPh);
            flutPh += ff / sampleRate; flutPh -= std::floor (flutPh);
            // a slow random drift on top of the wow (smoothly interpolated, so it never steps)
            driftPh += 0.7 * fw / sampleRate;
            if (driftPh >= 1.0) { driftPh -= 1.0; d0 = d1; d1 = noise.next(); }
            const double drift = d0 + (d1 - d0) * (0.5 - 0.5 * std::cos (dsp::kPi * driftPh));
            const double wowU = 0.75 * std::sin (2.0 * dsp::kPi * wowPh) + 0.25 * drift;
            const double flutU = std::sin (2.0 * dsp::kPi * flutPh) + 0.3 * std::sin (4.0 * dsp::kPi * flutPh + 0.7);
            const float mod = (float) std::clamp (wowAmp * wowU + flutAmp * flutU / 1.3, (double) -maxMod, (double) maxMod);
            const float am = 1.0f + flutAm * (float) (flutU / 1.3) * 0.5f;

            for (int c = 0; c < nch; ++c)
            {
                float* io1 = c == 0 ? L : R;
                auto& v = voice[(size_t) c];
                const float x = io1[i];
                const float delayedIn = v.raw.readInt (latency());
                v.raw.push (x);
                if (cur.bypassed)
                {
                    float up[4]; v.os.up (0.0f, up); v.os.down (up);
                    v.wow.push (0.0f); v.echo.push (0.0f);
                    io1[i] = delayedIn;
                    continue;
                }
                const float xin = x * gIn;
                inSum += (double) xin * xin;
                // record: pre-emphasis, tape, de-emphasis at 4x
                float up[4];
                v.os.up (xin, up);
                for (auto& s : up)
                {
                    const float e = v.pre.process (s);
                    const float t = (std::tanh (e * dr + Tuning::kBias) - biasOff) * curveNorm / dr;
                    s = v.de.process (t);
                }
                float tape = v.dc.process (v.os.down (up));
                // playback: wow and flutter, then the repro head
                v.wow.push (tape);
                tape = v.wow.read ((float) centre + mod + v.azimuth) * am;
                if (hissT > 0.0f) tape += hissT * v.hiss.process (v.noise.next());
                tape = v.bump.process (tape);
                tape = (float) v.lowCut.hp (tape);
                if (v.hfOn) tape = v.hf2.lp ((float) v.hf.lp (tape));
                tape = v.biasShelf.process (tape);
                tape *= gOut * mk;
                // tape echo from the playback
                const float rd = v.echo.read (dt);
                float e = rd;
                if (ehpOn) e = (float) v.ehp.hp (e);
                if (elpOn) e = (float) v.elp.lp (e);
                v.echo.push (tape + fb * dsp::softClip (e * 0.8f) * 1.25f);
                const float y = send * tape + wet * e;
                outSum += (double) y * y;
                io1[i] = y;
            }
        }
        const double denom = (double) std::max (1, n * nch);
        inRms = (float) std::sqrt (inSum / denom);
        outRms = (float) std::sqrt (outSum / denom);
    }

    float inputRms() const noexcept { return inRms; }
    float outputRms() const noexcept { return outRms; }

private:
    struct Voice
    {
        dsp::Oversampler4 os;
        dsp::SVFEq pre, de, bump, biasShelf, hiss;
        dsp::SVF lowCut, hf, hf2, ehp, elp;
        dsp::DCBlock dc;
        dsp::DelayLine wow, raw, echo;
        dsp::Noise noise;
        float azimuth = 0.0f;
        bool hfOn = true;
    };

    void configure() noexcept
    {
        configured = true;
        const bool slow = cur.speed == 0;
        const int f = std::clamp (cur.formula, 0, 2), b = std::clamp (cur.bias, 0, 2);
        // how early each formula saturates (dB of extra drive) and its top end
        const double formulaDrive[] = { 4.0, 2.0, 0.0 }, biasDrive[] = { 0.0, -1.0, -2.0 };
        drive = Tuning::kBaseDrive * std::pow (10.0, (formulaDrive[f] + biasDrive[b] + (slow ? 1.5 : 0.0)) / 20.0);
        biasOff = std::tanh (Tuning::kBias);
        curveNorm = 1.0f / (1.0f - biasOff * biasOff);
        const double preDb[] = { 11.0, 9.0, 8.0 };
        const double emph = preDb[f] + (slow ? 2.0 : 0.0), fe = slow ? 2300.0 : 3200.0;
        const double hfHz15[] = { 12000.0, 17000.0, 23000.0 };
        const double hissOff[] = { 6.0, 3.0, 0.0 };
        hissOffset = hissOff[f] + (slow ? 3.0 : 0.0) - 0.5 * b;
        const double osr = sampleRate * 4.0;
        for (int c = 0; c < 2; ++c)
        {
            auto& v = voice[(size_t) c];
            const bool three = cur.tracks == 1 || (cur.tracks == 2 && c == 1 && channels == 2);
            v.azimuth = three ? 0.25f : 0.0f;
            v.pre.set (dsp::SVFEq::Type::HighShelf, fe, 0.6, emph, osr);
            v.de.set (dsp::SVFEq::Type::HighShelf, fe, 0.6, -emph, osr);
            const double fb = (slow ? 32.0 : 55.0) * (three ? 1.07 : 1.0);
            v.bump.set (dsp::SVFEq::Type::Bell, fb, 1.4, (slow ? 2.2 : 1.6) + (three ? 0.4 : 0.0), sampleRate);
            v.lowCut.set (fb * 0.42, 0.7, sampleRate);
            const double fh = hfHz15[f] * (slow ? 0.55 : 1.0) * (three ? 0.95 : 1.0);
            v.hfOn = fh < sampleRate * 0.45;
            v.hf.set (std::min (fh, sampleRate * 0.45), 0.54, sampleRate);
            v.hf2.set (std::min (fh * 1.15, sampleRate * 0.45), 1.3, sampleRate);
            const double biasDb[] = { 0.0, -1.5, -3.0 };
            v.biasShelf.set (dsp::SVFEq::Type::HighShelf, b == 2 ? 8000.0 : 9000.0, 0.7, biasDb[b], sampleRate);
            v.hiss.set (dsp::SVFEq::Type::HighShelf, 5000.0, 0.7, 6.0, sampleRate);
            v.noise = dsp::Noise (c == 0 ? 0x1234567u : 0x7654321u);
            v.dc.set (8.0, sampleRate);
            ehpOn = cur.hpHz > 16.5f;
            elpOn = cur.lpHz < 20900.0f;
            v.ehp.set (std::max (16.0f, cur.hpHz), 0.6, sampleRate);
            v.elp.set (std::min ((double) cur.lpHz, sampleRate * 0.45), 0.6, sampleRate);
        }
    }

    Settings next, cur;
    double sampleRate = 48000.0, drive = Tuning::kBaseDrive, hissOffset = 0.0, wowPh = 0.0, flutPh = 0.0;
    float biasOff = 0.0f, curveNorm = 1.0f, maxMod = 100.0f, inRms = 0.0f, outRms = 0.0f;
    int channels = 2, centre = 300, osLatency = 26;
    bool configured = false, first = true, ehpOn = false, elpOn = false;
    std::array<Voice, 2> voice;
    dsp::Smooth inS, outS, driveS, makeS, timeS, wetS, fbS, sendS;
    double driftPh = 0.0;
    float d0 = 0.0f, d1 = 0.0f;
    dsp::Noise noise { 0xbeefu };
};
} // namespace excla::tape
