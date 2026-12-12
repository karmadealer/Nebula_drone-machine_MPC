// Nebula - 1.62 Cosmos: a stage like Water, for space. Five layers of "space radio", tuned to the
// drone's key, mixed into the synth bus after the Water stage (before the Black Hole layers, so the
// hole darkens and slows them too).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// The sounds are the ones VLF radio receivers and radio telescopes hear, made musical:
//   * Whistlers: a lightning stroke's radio burst, dispersed by the magnetosphere into a falling tone.
//     Here a sine that starts high (a key note in G6..G7) and falls about three octaves onto a key note
//     in G3..G4 over Whistle Fall (x 0.75..1.25), fast at first and slow at the end (the dispersion curve:
//     log f = end + (start - end)(1 - x)^2, x = time / length), so the ear hears the landing note.
//   * Magnetosphere chorus ("dawn chorus"): short rising chirps in bursts, like birds. A sine from a key
//     note in C5..E6 rising 5..12 semitones onto a key note, 0.15..0.55 s (Chorus Rise: slow rises ..
//     steep chirps), in storms (density x 0.25..1.75 on an 11 s swell).
//   * Pulsar: a neutron star's clock, a click at a steady rate (Pulsar Rate; CP 1919 = the first pulsar
//     found, 1.337 s; Vela 11.2 Hz; Crab 29.9 Hz) or on the hits of an Euclidean pattern (Euc Pulsar,
//     the 1.61 rhythm grid). Each click = a 1.5 ms noise burst, ringing a band-pass tuned to a key note
//     (Pulsar Tone: a thump at C2 .. a glassy tick at C6), pulse to pulse level jitter 70..100 %.
//   * Cosmic hiss: the background, a soft band of noise (150 Hz .. 6 kHz) that breathes on a 17 s swell;
//     Cosmos Key turns part of it into three resonances (Q 45) on key notes in D5..D7 (a tuned wind).
//   * Radio static: crackle, a distant station's band of noise fading in and out (0.6 s segments), and
//     a heterodyne whistle that glides (0.4 s) between key notes in G5..C7 every 2.5 s.
// Cosmos Key (0..1): the chance that a whistler / chirp lands on key notes (else a free pitch) and the
// share of the tuned hiss. Cosmos Tone: a tilt around 900 Hz (50 % = flat), Cosmos Width: M/S width.
//
// Every random choice is a pure function of (seed, lane, chunk index): the same clock plays the same
// sky, RE-EVOLVE (a new seed) a new one; block-size independent (gains and pitches ramp linearly across
// the 32-sample chunk by absolute position; the per-sample noise generators run sample by sample).
// The level = Cosmos Level x COSMOS on (50 ms fade) x the drone's presence (0.25 s in, 1.2 s out:
// silent after the notes are released) x Mute Cosmos. Nothing runs while that is 0 (needsRun()
// false: the 1.61 output bit for bit while COSMOS is off); when it reaches 0 the stage clears itself.
// Realtime: fixed-size state only, no allocation; per sample only polynomial sines, one-poles and
// state-variable filters (exp2 once per chunk per sounding sweep, tan() only when the key changes).
#pragma once

#include "dsp/math.h"
#include "dsp/noise.h"
#include "NebulaStars.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nebula {

struct Cosmos
{
    static constexpr int kChunk = 32;
    static constexpr int kWh = 4;       // whistler voices
    static constexpr int kCh = 6;       // chorus chirp voices
    static constexpr int kSweeps = kWh + kCh;
    // Layer gains at full amount (calibrated: Cosmos Level 70 % with the defaults ~ the Water stage).
    static constexpr float kWhGain = 0.07f, kChGain = 0.032f, kPulsGain = 0.25f, kHissGain = 0.045f, kStatGain = 0.045f;

    // Settings (Nebula::readParams, audio thread, once a block).
    bool onT = false;
    float levelT = 0.7f;     // x Mute Cosmos
    float keyAmt = 0.8f, widthT = 0.7f, toneT = 0.5f;
    float whis = 0.4f, fallSec = 2.0f, chorus = 0.3f, rise = 0.5f;
    float pulsar = 0.0f, pulsarHz = 0.748f, pTone = 0.5f;
    float hiss = 0.25f, stat = 0.0f;

    void prepare(float sr)
    {
        sr_ = sr;
        dt_ = (float)kChunk / sr;
        onStep_ = dt_ / 0.05f;
        presIn_ = 1.0f - std::exp(-dt_ / 0.25f);
        presOut_ = 1.0f - std::exp(-dt_ / 1.2f);
        lvlC_ = 1.0f - std::exp(-dt_ / 0.02f);
        hissLp_ = 1.0f - std::exp(-6.2831853f * std::fmin(6000.0f, 0.4f * sr) / sr);
        hissHp_ = 1.0f - std::exp(-6.2831853f * 150.0f / sr);
        tiltC_ = 1.0f - std::exp(-6.2831853f * 900.0f / sr);
        burstDec_ = std::exp(-1.0f / (0.0015f * sr));
        crkDec_ = 0.55f;
        svfSet(stBp_, 1800.0f, 0.7f);
        reset();
    }

    void reset()
    {
        on_ = onT ? 1.0f : 0.0f;
        pres_ = 0.0f;
        lvl_ = levelT; wid_ = widthT; tone_ = toneT;
        pl_ = pulsar; hl_ = hiss; sl_ = stat;
        g0_ = g1_ = 0.0f;
        keyGen_ = -1;
        clear();
    }

    // Control tick (32-sample grid). seed / k: the random source and the chunk index; drone: a note
    // sounds (gate or Hold); keyHz[128]: Hz of the key's notes (0 = not in the key), keyGen changes with
    // it; mul: pitch factor of new events (Black Hole redshift, a Parallel progression); euc: Euc Pulsar
    // on (the pulsar clicks only on hits), hit / hitLvl: this chunk's hit and its level (Human).
    void tick(uint32_t seed, int64_t k, bool drone, const float* keyHz, int keyGen, float mul,
              bool euc, bool hit, float hitLvl)
    {
        // Level: COSMOS fade, the drone's presence, Cosmos Level (and the mute) smoothed.
        on_ = onT ? std::fmin(1.0f, on_ + onStep_) : std::fmax(0.0f, on_ - onStep_);
        const float pt = drone ? 1.0f : 0.0f;
        pres_ += (drone ? presIn_ : presOut_) * (pt - pres_);
        if (std::fabs(pt - pres_) < 1.0e-4f) pres_ = pt;
        lvl_ += lvlC_ * (levelT - lvl_);
        if (std::fabs(levelT - lvl_) < 1.0e-5f) lvl_ = levelT;
        g0_ = g1_;
        g1_ = lvl_ * on_ * pres_;
        if (g1_ < 1.0e-6f) g1_ = 0.0f;
        if (g0_ == 0.0f && g1_ == 0.0f)
        {
            if (!clear_) clear();
            return;
        }
        clear_ = false;
        wid_ += lvlC_ * (widthT - wid_);
        tone_ += lvlC_ * (toneT - tone_);
        pl_ += lvlC_ * (pulsar - pl_); if (std::fabs(pulsar - pl_) < 1.0e-5f) pl_ = pulsar;
        hl_ += lvlC_ * (hiss - hl_);   if (std::fabs(hiss - hl_) < 1.0e-5f) hl_ = hiss;
        sl_ += lvlC_ * (stat - sl_);   if (std::fabs(stat - sl_) < 1.0e-5f) sl_ = stat;
        if (keyGen != keyGen_) { keyGen_ = keyGen; keyTones(keyHz); }
        seed_ = seed;
        auto u = [&](int lane) { return std::fmin(0.99999f, 0.5f * (EvoLanes::hashRnd(seed, lane, k) + 1.0f)); };
        const bool spawn = drone && on_ > 0.0f && onT;

        // Whistlers.
        if (spawn && whis > 0.0f && u(0) < 1.0f * std::pow(whis, 1.5f) * dt_)
        {
            const bool inKey = u(1) < keyAmt;
            float f0 = inKey ? pick(keyHz, 91, 103, u(2)) : 0.0f, f1 = inKey ? pick(keyHz, 55, 67, u(3)) : 0.0f;
            if (f0 <= 0.0f) f0 = 1500.0f * std::exp2(1.415f * u(2));
            if (f1 <= 0.0f) f1 = 150.0f * std::exp2(1.415f * u(3));
            start(false, f0 * mul, f1 * mul, fallSec * (0.75f + 0.5f * u(4)), 2.0f,
                  (0.6f + 0.4f * u(5)) * kWhGain, 0.9f * (2.0f * u(6) - 1.0f));
        }
        // Magnetosphere chorus: storms on an 11 s swell.
        if (spawn && chorus > 0.0f)
        {
            const double sw = (double)k * (double)dt_ / 11.0;
            const float b = 0.5f + 0.5f * Stars::sine((float)(sw - std::floor(sw)));
            const float rate = 9.0f * std::pow(chorus, 1.4f) * (0.25f + 1.5f * b * b);
            if (u(10) < rate * dt_)
            {
                const bool inKey = u(11) < keyAmt;
                const float up = 5.0f + 7.0f * u(13);
                float f0 = 0.0f, f1 = 0.0f;
                if (inKey)
                {
                    int n0 = 0;
                    f0 = pick(keyHz, 72, 88, u(12), &n0);
                    if (f0 > 0.0f) f1 = pick(keyHz, n0 + 5, n0 + (int)up + 1, 0.999f);
                }
                if (f0 <= 0.0f || f1 <= 0.0f) { f0 = 600.0f * std::exp2(1.585f * u(12)); f1 = f0 * std::exp2(up / 12.0f); }
                const float len = (0.55f - 0.4f * rise) * (0.7f + 0.6f * u(14));
                start(true, f0 * mul, f1 * mul, len, 1.0f + 1.5f * rise, (0.4f + 0.6f * u(15)) * kChGain,
                      0.8f * (2.0f * u(16) - 1.0f));
            }
        }
        // Sweeps: pitch and level at the chunk's start / end.
        any_ = false;
        for (auto& s : sw_)
        {
            if (!s.on) continue;
            if (s.t >= s.len) { s.on = false; continue; }
            s.inc0 = s.inc1; s.a0 = s.a1;
            s.t += dt_;
            const float x = std::fmin(1.0f, s.t / s.len);
            float lf;
            if (s.up) lf = s.l0 + (s.l1 - s.l0) * std::pow(x, s.curve);
            else { const float r = 1.0f - x; lf = s.l1 + (s.l0 - s.l1) * r * r; }
            s.inc1 = std::fmin(std::exp2(lf) / sr_, 0.45f);
            if (s.up) s.a1 = s.vel * 4.0f * x * (1.0f - x);
            else s.a1 = s.vel * std::fmin(1.0f, s.t / 0.04f) * std::pow(1.0f - x, 1.5f);
            any_ = true;
        }

        // Pulsar: the next click in this chunk (free clock or an Euclid hit). pRun_ (whether the pulsar renders
        // this chunk) is decided here from the state at the chunk's start: the same for any block split.
        fireAt_ = -1;
        pRing_ = burst_ > 0.0f || std::fabs(pBp_.s1) + std::fabs(pBp_.s2) > 1.0e-7f;
        pRun_ = pl_ > 0.0f || pRing_;
        if (pulsar > 0.0f || pRun_)
        {
            if (spawn && pulsar > 0.0f)
            {
                if (euc)
                {
                    if (hit) { fireAt_ = 0; fireAmp_ = hitLvl * (0.7f + 0.3f * u(20)); }
                    pPh_ = 0.0;
                }
                else
                {
                    const double inc = (double)pulsarHz * (double)dt_;
                    const double ph = pPh_ + inc;
                    if (ph >= 1.0)
                    {
                        const double f = (1.0 - pPh_) / inc;
                        fireAt_ = std::min(kChunk - 1, std::max(0, (int)(f * kChunk)));
                        fireAmp_ = 0.7f + 0.3f * u(20);
                        pPh_ = ph - 1.0;
                    }
                    else pPh_ = ph;
                }
                if (fireAt_ >= 0) firePan_ = 0.25f * (2.0f * u(21) - 1.0f);
            }
            // Resonator pitch from Pulsar Tone: the key note nearest C2 + 48 st x tone.
            const int want = 36 + (int)std::lround(48.0f * pTone);
            if (want != pNote_ || keyGen_ != pGen_)
            {
                pNote_ = want; pGen_ = keyGen_;
                float hz = 0.0f;
                for (int d = 0; d < 12 && hz <= 0.0f; ++d)
                {
                    if (want + d < 128 && keyHz[want + d] > 0.0f) hz = keyHz[want + d];
                    else if (want - d >= 0 && keyHz[want - d] > 0.0f) hz = keyHz[want - d];
                }
                if (hz <= 0.0f) hz = 440.0f * std::exp2((float)(want - 69) / 12.0f);
                svfSet(pBp_, std::fmin(hz, 0.4f * sr_), 12.0f + 18.0f * pTone);
            }
        }
        else pPh_ = 0.0;

        // Static: station level (0.6 s segments), heterodyne target (2.5 s segments) and glide.
        if (stat > 0.0f || sl_ > 0.0f)
        {
            const double tsec = (double)k * (double)dt_;
            const int64_t seg = (int64_t)std::floor(tsec / 0.6), seg2 = (int64_t)std::floor(tsec / 2.5);
            const float r = 0.5f * (EvoLanes::hashRnd(seed ^ 0x53544154u, 0, seg) + 1.0f);
            stEnvT_ = r * r;
            stEnv0_ = stEnv1_;
            stEnv1_ += 0.15f * (stEnvT_ - stEnv1_);
            if (seg2 != hetSeg_)
            {
                hetSeg_ = seg2;
                const float v = 0.5f * (EvoLanes::hashRnd(seed ^ 0x48455444u, 0, seg2) + 1.0f);
                float hz = v < keyAmt ? pick(keyHz, 79, 96, 0.5f * (EvoLanes::hashRnd(seed ^ 0x48455444u, 1, seg2) + 1.0f)) : 0.0f;
                if (hz <= 0.0f) hz = 800.0f * std::exp2(1.9f * (0.5f * (EvoLanes::hashRnd(seed ^ 0x48455444u, 2, seg2) + 1.0f)));
                hetT_ = std::log2(hz * mul);
                if (hetL_ <= 0.0f) hetL_ = hetT_;
                hetAmpT_ = 0.3f + 0.7f * (0.5f * (EvoLanes::hashRnd(seed ^ 0x48455444u, 3, seg2) + 1.0f));
            }
            hetL_ += (1.0f - std::exp(-dt_ / 0.4f)) * (hetT_ - hetL_);
            hetInc0_ = hetInc1_;
            hetInc1_ = std::fmin(std::exp2(hetL_) / sr_, 0.45f);
            if (hetInc0_ <= 0.0f) hetInc0_ = hetInc1_;
            hetA0_ = hetA1_;
            hetA1_ += 0.1f * (hetAmpT_ * stEnv1_ - hetA1_);
        }
        // Hiss breathing (17 s).
        {
            const double bw = (double)k * (double)dt_ / 17.0;
            breath_ = 1.0f - 0.3f * (0.5f + 0.5f * Stars::sine((float)(bw - std::floor(bw))));
        }
    }

    bool needsRun() const { return g0_ > 0.0f || g1_ > 0.0f; }

    // The chunk piece [from, from + n) at position phase inside its 32-sample chunk.
    void render(float* outL, float* outR, int from, int n, int phase)
    {
        const bool stereo = outR != outL;
        float bL[kChunk], bR[kChunk];
        for (int i = 0; i < n; ++i) bL[i] = bR[i] = 0.0f;
        constexpr float inv = 1.0f / (float)kChunk;
        // Sweeps (whistlers, chorus chirps).
        if (any_)
            for (auto& s : sw_)
            {
                if (!s.on) continue;
                const float di = (s.inc1 - s.inc0) * inv, da = (s.a1 - s.a0) * inv;
                float ph = s.ph;
                for (int i = 0; i < n; ++i)
                {
                    const float t = (float)(phase + 1 + i);
                    ph += s.inc0 + di * t;
                    if (ph >= 1.0f) ph -= 1.0f;
                    const float y = Stars::sine(ph) * (s.a0 + da * t);
                    bL[i] += y * s.gL; bR[i] += y * s.gR;
                }
                s.ph = ph;
            }
        // Pulsar clicks through the tuned band-pass.
        if (pRun_ || fireAt_ >= 0)
        {
            float e = burst_, s1 = pBp_.s1, s2 = pBp_.s2;
            const float click = 0.15f + 0.5f * pTone, lv = pl_ * kPulsGain;
            for (int i = 0; i < n; ++i)
            {
                if (phase + i == fireAt_) { e = fireAmp_; pPan_ = firePan_; }
                const float x = e * rng_.nextBipolar();
                e *= burstDec_;
                if (e < 1.0e-6f) e = 0.0f;   // per sample: the same for any block split
                const float v3 = x - s2;
                const float v1 = pBp_.a1 * s1 + pBp_.a2 * v3;
                const float v2 = s2 + pBp_.a2 * s1 + pBp_.a3 * v3;
                s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2;
                const float y = (v1 * 3.0f + x * click) * lv;
                bL[i] += y * (1.0f - pPan_); bR[i] += y * (1.0f + pPan_);
            }
            burst_ = e;
            pBp_.s1 = mpc::dsp::flushDenormal(s1); pBp_.s2 = mpc::dsp::flushDenormal(s2);
        }
        // Cosmic hiss: broad band + three tuned resonances.
        if (hl_ > 0.0f)
        {
            const float lv = hl_ * kHissGain * breath_, ka = keyAmt;
            const float broad = 1.0f - 0.9f * ka, tuned = 12.0f * ka;
            for (int i = 0; i < n; ++i)
            {
                const float nl = hRng_.nextBipolar(), nr = hRng_.nextBipolar();
                hLpL_ += hissLp_ * (nl - hLpL_); hLpR_ += hissLp_ * (nr - hLpR_);
                hHpL_ += hissHp_ * (hLpL_ - hHpL_); hHpR_ += hissHp_ * (hLpR_ - hHpR_);
                float r0 = 0.0f, r1 = 0.0f, r2 = 0.0f;
                if (tuned > 0.0f) { r0 = svfBp(hRes_[0], nl); r1 = svfBp(hRes_[1], nr); r2 = svfBp(hRes_[2], 0.5f * (nl + nr)); }
                bL[i] += ((hLpL_ - hHpL_) * broad + (r0 * 0.8f + r2 * 0.6f + r1 * 0.25f) * tuned) * lv;
                bR[i] += ((hLpR_ - hHpR_) * broad + (r1 * 0.8f + r2 * 0.6f + r0 * 0.25f) * tuned) * lv;
            }
            hLpL_ = mpc::dsp::flushDenormal(hLpL_); hLpR_ = mpc::dsp::flushDenormal(hLpR_); hHpL_ = mpc::dsp::flushDenormal(hHpL_); hHpR_ = mpc::dsp::flushDenormal(hHpR_);
            for (auto& r : hRes_) { r.s1 = mpc::dsp::flushDenormal(r.s1); r.s2 = mpc::dsp::flushDenormal(r.s2); }
        }
        // Radio static: crackle, a fading station, the heterodyne whistle.
        if (sl_ > 0.0f)
        {
            const float lv = sl_ * kStatGain;
            const uint32_t thr = (uint32_t)(std::fmin(1.0f, 40.0f * sl_ / sr_) * 4294967295.0f);
            const float de = (stEnv1_ - stEnv0_) * inv, dhi = (hetInc1_ - hetInc0_) * inv, dha = (hetA1_ - hetA0_) * inv;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(phase + 1 + i);
                if (cRng_.next() < thr)
                {
                    const float a = 0.25f + 0.75f * cRng_.nextFloat(), p = cRng_.nextFloat();
                    const float sg = (cRng_.next() & 1u) ? 1.0f : -1.0f;
                    crL_ += sg * a * (1.0f - 0.6f * p); crR_ += sg * a * (0.4f + 0.6f * p);
                }
                const float st = svfBp(stBp_, cRng_.nextBipolar()) * (stEnv0_ + de * t);
                hetPh_ += hetInc0_ + dhi * t;
                if (hetPh_ >= 1.0f) hetPh_ -= 1.0f;
                const float het = Stars::sine(hetPh_) * (hetA0_ + dha * t) * 0.35f;
                bL[i] += (crL_ * 0.5f + st * 1.4f + het) * lv;
                bR[i] += (crR_ * 0.5f + st * 1.4f + het) * lv;
                crL_ *= crkDec_; crR_ *= crkDec_;
            }
            stBp_.s1 = mpc::dsp::flushDenormal(stBp_.s1); stBp_.s2 = mpc::dsp::flushDenormal(stBp_.s2);
        }
        // Tone tilt (900 Hz pivot, 50 % = flat), width, level; into the bus.
        const float tl = 2.0f * tone_, w = wid_;
        const float dg = (g1_ - g0_) * inv;
        float zl = tlL_, zr = tlR_;
        for (int i = 0; i < n; ++i)
        {
            zl += tiltC_ * (bL[i] - zl); zr += tiltC_ * (bR[i] - zr);
            const float l = zl + (bL[i] - zl) * tl, r = zr + (bR[i] - zr) * tl;
            const float g = g0_ + dg * (float)(phase + 1 + i);
            const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * w;
            if (stereo) { outL[from + i] += (m + sd) * g; outR[from + i] += (m - sd) * g; }
            else outL[from + i] += m * g;
        }
        tlL_ = mpc::dsp::flushDenormal(zl); tlR_ = mpc::dsp::flushDenormal(zr);
    }

private:
    struct Sweep
    {
        bool on = false, up = false;
        float ph = 0.0f, l0 = 0.0f, l1 = 0.0f, t = 0.0f, len = 1.0f, curve = 1.0f, vel = 0.0f;
        float inc0 = 0.0f, inc1 = 0.0f, a0 = 0.0f, a1 = 0.0f, gL = 0.0f, gR = 0.0f;
    };
    struct Svf { float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.0f, s1 = 0.0f, s2 = 0.0f; };

    void svfSet(Svf& f, float hz, float q) const
    {
        const float g = std::tan(3.14159265f * std::fmin(hz, 0.45f * sr_) / sr_);
        f.k = 1.0f / q;
        f.a1 = 1.0f / (1.0f + g * (g + f.k)); f.a2 = g * f.a1; f.a3 = g * f.a2;
    }
    static inline float svfBp(Svf& f, float x)
    {
        const float v3 = x - f.s2;
        const float v1 = f.a1 * f.s1 + f.a2 * v3;
        const float v2 = f.s2 + f.a2 * f.s1 + f.a3 * v3;
        f.s1 = 2.0f * v1 - f.s1; f.s2 = 2.0f * v2 - f.s2;
        return v1 * f.k;   // unity gain at the centre
    }

    // A key note in [lo, hi] (MIDI), the u-th of them; 0 = none. *note = its number.
    static float pick(const float* keyHz, int lo, int hi, float u, int* note = nullptr)
    {
        lo = std::max(0, lo); hi = std::min(127, hi);
        int c[24], nc = 0;
        for (int m = lo; m <= hi && nc < 24; ++m) if (keyHz[m] > 0.0f) c[nc++] = m;
        if (nc == 0) return 0.0f;
        const int m = c[std::min(nc - 1, (int)(u * (float)nc))];
        if (note) *note = m;
        return keyHz[m];
    }

    // A sweep in a free slot (whistlers 0..kWh-1, chirps kWh..), else the quietest of its kind.
    void start(bool up, float f0, float f1, float len, float curve, float vel, float pan)
    {
        const int a = up ? kWh : 0, b = up ? kSweeps : kWh;
        int slot = -1;
        float qa = 1.0e9f;
        for (int i = a; i < b; ++i)
        {
            if (!sw_[i].on) { slot = i; break; }
            if (sw_[i].a1 < qa) { qa = sw_[i].a1; slot = i; }
        }
        if (slot < 0 || (sw_[slot].on && qa > 0.05f * vel)) return;   // never cut a loud one
        Sweep& s = sw_[slot];
        s = Sweep();
        s.on = true; s.up = up;
        s.l0 = std::log2(std::fmax(20.0f, f0)); s.l1 = std::log2(std::fmax(20.0f, f1));
        s.len = std::fmax(0.05f, len); s.curve = curve; s.vel = vel;
        s.inc1 = std::fmin(f0 / sr_, 0.45f);
        s.gL = std::sqrt(0.5f * (1.0f - pan)) * 1.41421356f;
        s.gR = std::sqrt(0.5f * (1.0f + pan)) * 1.41421356f;
    }

    // The hiss resonances: three key notes spread over D5..D7.
    void keyTones(const float* keyHz)
    {
        int c[24], nc = 0;
        for (int m = 74; m <= 98 && nc < 24; ++m) if (keyHz[m] > 0.0f) c[nc++] = m;
        float hz[3] = {587.33f, 880.0f, 1318.5f};
        if (nc > 0) { hz[0] = keyHz[c[0]]; hz[1] = keyHz[c[nc / 2]]; hz[2] = keyHz[c[nc - 1]]; }
        for (int i = 0; i < 3; ++i) svfSet(hRes_[i], hz[i], 45.0f);
        pGen_ = -2;   // the pulsar resonator follows the key too
    }

    void clear()
    {
        clear_ = true;
        for (auto& s : sw_) s = Sweep();
        any_ = false;
        pBp_.s1 = pBp_.s2 = 0.0f; burst_ = 0.0f; pRing_ = pRun_ = false; pPh_ = 0.0; fireAt_ = -1; pPan_ = 0.0f;
        for (auto& r : hRes_) r.s1 = r.s2 = 0.0f;
        hLpL_ = hLpR_ = hHpL_ = hHpR_ = 0.0f;
        stBp_.s1 = stBp_.s2 = 0.0f; crL_ = crR_ = 0.0f;
        stEnv0_ = stEnv1_ = stEnvT_ = 0.0f;
        hetSeg_ = INT64_MIN; hetL_ = 0.0f; hetT_ = 0.0f; hetPh_ = 0.0f; hetInc0_ = hetInc1_ = 0.0f;
        hetA0_ = hetA1_ = hetAmpT_ = 0.0f;
        tlL_ = tlR_ = 0.0f;
        rng_.reseed(0x50554C53u);    // "PULS"
        hRng_.reseed(0x48495353u);   // "HISS"
        cRng_.reseed(0x53544154u);   // "STAT"
    }

    float sr_ = 48000.0f, dt_ = 32.0f / 48000.0f;
    float onStep_ = 0.0f, presIn_ = 0.1f, presOut_ = 0.02f, lvlC_ = 0.03f;
    float on_ = 0.0f, pres_ = 0.0f, lvl_ = 0.7f, wid_ = 0.7f, tone_ = 0.5f, pl_ = 0.0f, hl_ = 0.0f, sl_ = 0.0f;
    float g0_ = 0.0f, g1_ = 0.0f;
    bool clear_ = true, any_ = false;
    int keyGen_ = -1;
    uint32_t seed_ = 0;
    Sweep sw_[kSweeps];
    // pulsar
    Svf pBp_;
    double pPh_ = 0.0;
    int fireAt_ = -1, pNote_ = -1, pGen_ = -1;
    float fireAmp_ = 1.0f, firePan_ = 0.0f, pPan_ = 0.0f, burst_ = 0.0f, burstDec_ = 0.99f;
    bool pRing_ = false, pRun_ = false;
    mpc::dsp::Xorshift32 rng_{0x50554C53u};
    // hiss
    Svf hRes_[3];
    float hissLp_ = 0.5f, hissHp_ = 0.02f, hLpL_ = 0.0f, hLpR_ = 0.0f, hHpL_ = 0.0f, hHpR_ = 0.0f, breath_ = 1.0f;
    mpc::dsp::Xorshift32 hRng_{0x48495353u};
    // static
    Svf stBp_;
    float crL_ = 0.0f, crR_ = 0.0f, crkDec_ = 0.55f;
    float stEnv0_ = 0.0f, stEnv1_ = 0.0f, stEnvT_ = 0.0f;
    int64_t hetSeg_ = INT64_MIN;
    float hetL_ = 0.0f, hetT_ = 0.0f, hetPh_ = 0.0f, hetInc0_ = 0.0f, hetInc1_ = 0.0f, hetA0_ = 0.0f, hetA1_ = 0.0f, hetAmpT_ = 0.0f;
    mpc::dsp::Xorshift32 cRng_{0x53544154u};
    // tone tilt
    float tiltC_ = 0.1f, tlL_ = 0.0f, tlR_ = 0.0f;
};

} // namespace nebula
