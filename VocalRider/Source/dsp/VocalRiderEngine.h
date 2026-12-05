// EXCLA VOCAL RIDER engine: an automatic vocal gain rider in the spirit of the Waves Vocal Rider.
//
// The vocal's level is measured (high passed at 60 Hz, RMS: 20 ms with FAST, 80 ms with SLOW). While a phrase is
// sung (a quicker reading, 8 / 20 ms, is above the activity threshold: TARGET - 24 dB moved down by VOCAL SENSITIVITY,
// with 3 dB of hysteresis and a 150 ms hold) the rider moves the gain so the vocal sits at the TARGET, never further than RANGE
// MIN / MAX; between phrases it glides to the IDLE position. FAST moves in about 40 ms, SLOW in about 200 ms.
// MUSIC SENSITIVITY: with the instrumental on the sidechain, a louder backing raises the target (by half of how far the
// music sits above TARGET - 6 dB, moved down by the sensitivity, up to 12 dB), so the vocal stays on top in big parts.
// AUTOMATION: OFF and WRITE ride by themselves (WRITE also sends the moves to the host, from the interface); READ plays
// the host's automation of the RIDER fader instead; dragging the fader overrides the ride while held. OUTPUT trims.
#pragma once

#include "../../../Shared/ExclaDSP.h"
#include <array>
#include <atomic>

namespace excla::vocalrider
{
struct Settings
{
    float target = -21.0f;       // dBFS
    float vocalSens = 0.0f;      // -12..12 dB
    float musicSens = 0.0f;      // -12..12 dB
    bool fast = false;
    float rangeMin = -6.0f, rangeMax = 6.0f;   // dB
    float idle = 0.0f;           // dB
    int mode = 0;                // 0 off, 1 write, 2 read
    float rider = 0.0f;          // the RIDER parameter (dB): applied in READ mode and while the fader is held
    bool held = false;
    float outDb = 0.0f;
    bool bypassed = false;
};

class Engine
{
public:
    void setSettings (const Settings& s) noexcept { next = s; }

    void prepare (double sr, int numChannels)
    {
        sampleRate = sr > 0.0 ? sr : 48000.0;
        channels = std::clamp (numChannels, 1, 2);
        hp.set (60.0, sampleRate); hpMusic.set (60.0, sampleRate);
        hp.reset(); hpMusic.reset();
        vPow = 0.0; aPow = 0.0; mPow = 0.0;
        cur = next;
        ride = std::clamp (cur.idle, std::min (cur.rangeMin, cur.rangeMax), std::max (cur.rangeMin, cur.rangeMax));
        applied = ride;
        active = false; holdLeft = 0;
        appliedS.setTime (0.005, sampleRate); appliedS.reset (dsp::dbToGain (applied));
        outS.setTime (0.02, sampleRate); outS.reset (dsp::dbToGain (cur.outDb));
        musicAdapt = 0.0f;
        vocalDb.store (-100.0f); musicDb.store (-100.0f); rideDb.store (applied); activity.store (false); musicInfluence.store (0.0f);
        outPeak.store (0.0f);
    }

    // io: the vocal (processed in place); sc: the instrumental sidechain (null when there is none)
    void process (float* const* io, int n, const float* const* sc, int scChannels) noexcept
    {
        cur = next;
        float* L = io[0];
        float* R = channels > 1 ? io[1] : nullptr;
        const bool fast = cur.fast;
        const double fs = sampleRate;
        const float aDet = (float) (1.0 - std::exp (-1.0 / ((fast ? 0.020 : 0.080) * fs)));
        const float aAct = (float) (1.0 - std::exp (-1.0 / ((fast ? 0.008 : 0.020) * fs)));
        const float aMus = (float) (1.0 - std::exp (-1.0 / (0.3 * fs)));
        const float aRide = (float) (1.0 - std::exp (-1.0 / ((fast ? 0.04 : 0.20) * fs)));
        const float aIdle = (float) (1.0 - std::exp (-1.0 / (0.35 * fs)));
        const float aAdapt = (float) (1.0 - std::exp (-1.0 / (0.5 * fs)));
        const float lo = std::min (cur.rangeMin, cur.rangeMax), hi = std::max (cur.rangeMin, cur.rangeMax);
        const float outT = dsp::dbToGain (std::clamp (cur.outDb, -12.0f, 12.0f));
        const int holdLen = (int) (0.15 * fs);
        const bool haveMusic = sc != nullptr && scChannels > 0;
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x0 = L[i], x1 = R != nullptr ? R[i] : x0;
            // the vocal's level
            const float v = hp.hp (channels > 1 ? 0.5f * (x0 + x1) : x0);
            vPow += aDet * ((double) v * v - vPow);
            aPow += aAct * ((double) v * v - aPow);
            const float lv = 10.0f * (float) std::log10 (vPow * 2.0 + 1.0e-12);   // a sine's RMS reads as its peak level
            const float la = 10.0f * (float) std::log10 (aPow * 2.0 + 1.0e-12);
            // the music's level (sidechain), and how far it lifts the target
            float adaptT = 0.0f;
            if (haveMusic)
            {
                const float m = hpMusic.hp (scChannels > 1 ? 0.5f * (sc[0][i] + sc[1][i]) : sc[0][i]);
                mPow += aMus * ((double) m * m - mPow);
                const float lm = 10.0f * (float) std::log10 (mPow * 2.0 + 1.0e-12);
                adaptT = std::clamp (0.5f * (lm - (cur.target - 6.0f) + cur.musicSens), 0.0f, 12.0f);
            }
            musicAdapt += aAdapt * (adaptT - musicAdapt);
            const float targetNow = cur.target + musicAdapt;
            // is a phrase being sung?
            const float thr = cur.target - 24.0f - cur.vocalSens;
            if (la > thr) { active = true; holdLeft = holdLen; }
            else if (la < thr - 3.0f) { if (holdLeft > 0) --holdLeft; else active = false; }
            // the ride
            if (active) ride += aRide * (std::clamp (targetNow - lv, lo, hi) - ride);
            else ride += aIdle * (std::clamp (cur.idle, lo, hi) - ride);
            applied = (cur.mode == 2 || cur.held) ? std::clamp (cur.rider, -12.0f, 12.0f) : ride;
            float y0 = x0, y1 = x1;
            if (! cur.bypassed)
            {
                const float g = appliedS.next (dsp::dbToGain (applied)) * outS.next (outT);
                y0 *= g; y1 *= g;
            }
            L[i] = y0; if (R != nullptr) R[i] = channels > 1 ? y1 : y0;
            pk = std::max (pk, std::max (std::abs (y0), channels > 1 ? std::abs (y1) : 0.0f));
            lastVocal = lv;
            lastMusic = haveMusic ? 10.0f * (float) std::log10 (mPow * 2.0 + 1.0e-12) : -100.0f;
        }
        if (! haveMusic) mPow = 0.0;
        vocalDb.store (lastVocal); musicDb.store (lastMusic);
        rideDb.store (applied); autoRideDb.store (ride);
        activity.store (active);
        musicInfluence.store (std::clamp (musicAdapt / 12.0f, 0.0f, 1.0f));
        outPeak.store (pk);
    }

    // for the interface (written on the audio thread)
    std::atomic<float> vocalDb { -100.0f }, musicDb { -100.0f }, rideDb { 0.0f }, autoRideDb { 0.0f }, musicInfluence { 0.0f }, outPeak { 0.0f };
    std::atomic<bool> activity { false };

private:
    Settings next, cur;
    double sampleRate = 48000.0, vPow = 0.0, aPow = 0.0, mPow = 0.0;
    int channels = 2, holdLeft = 0;
    bool active = false;
    float ride = 0.0f, applied = 0.0f, musicAdapt = 0.0f, lastVocal = -100.0f, lastMusic = -100.0f;
    dsp::OnePole hp, hpMusic;
    dsp::Smooth appliedS, outS;
};
} // namespace excla::vocalrider
