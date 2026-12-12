// Nebula - 1.53 Black Hole: the layers it adds to the synth bus (the rest of the effect acts on values
// that already exist, see Nebula::bhApply() in NebulaControls.h).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Three small layers, rendered per 32-sample chunk after the Water stage (before the movement stage),
// all driven by the effective horizon h (0..1) that Nebula::bhTick() computes on the control grid:
//   * Redshift darkening: a 12 dB / oct low-pass on the bus (Butterworth TPT state-variable filter),
//     18 kHz * 2^(-4.2 h^2) (~1 kHz at the horizon), faded in over the first 5 % of h so it never
//     switches in or out with a step. Make-up: the energy the low-pass takes (in / out over each chunk,
//     smoothed ~0.4 s) is given back, at most +9 dB, so a bright drone keeps its level and a dark one
//     is not boosted; x (1 + 0.8 e) at the event horizon (e: smoothstep of h from 0.86 to 0.96), where the
//     frozen reverb and the wetter mix are ~5 dB quieter. Coefficients once per chunk (one tan()).
//   * Accretion disk: white noise through a band-pass (200 Hz * 2^(2 h), Q ~1.2; a one-pole low-pass at
//     2x the centre darkens the upper skirt: a whoosh, not a hiss) that orbits the
//     listener: equal-power pan from sin(angle), an interaural delay up to 0.6 ms on the far ear and a
//     one-pole low-pass while it passes behind (cos(angle) < 0). The orbit speeds up near the horizon
//     (0.04 + 0.55 h^3 rev / s). Level ~ smoothstep(h from 0.08 to 0.68) x the drone's envelope.
//   * Hawking radiation: rare high sparks, the Constellation's FM bell voice (Stars::Voice) on high
//     notes of the key, short and bright, triggered by Nebula (deterministic from the clock and seed).
//     1.58: their level follows the drone's envelope (like the disk) at half the 1.53 gain, so they sit in
//     the darkened drone instead of over it (they are added after the darkening low-pass); and a softer
//     voice: 25 ms swell instead of a 3 ms strike, a third less FM, a one-pole low-pass at 6 kHz (no glass
//     on top) and a quick tremolo (8-13 Hz, 35 %, random rate and phase per spark): a twinkle, not a clink.
//     1.59: the modulator at 2x the carrier (was 3x, the Constellation's ratio): harmonic partials, a warmer
//     celesta-like bell (chosen by ear from level-matched renders); sparkGain 0.27 -> 0.2 keeps the level.
// Gains and the orbit's pan / delays ramp linearly across the chunk by absolute position, so a split
// chunk renders the same samples (block-size independent). Nothing here runs while h is 0 and every
// layer has faded out (needsRun() false): the 1.52 path is untouched.
// Realtime: fixed-size state only (no allocation), no transcendental function per sample.
#pragma once

#include "dsp/math.h"
#include "dsp/noise.h"
#include "NebulaStars.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nebula {

struct BlackHole
{
    static constexpr int kChunk = 32;
    static constexpr int kSparks = 4;
    static constexpr int kItd = 64;            // interaural delay line (power of two, > 0.6 ms at 96 kHz / 2)
    float accGain = 0.6f;      // accretion level at full (x the drone envelope): a whoosh well under the drone
    float sparkGain = 0.2f;    // spark level at velocity 1 (1.58: 0.27, 1.53: 0.6; 1.59: the 2:1 voice level-matched), x the drone envelope

    void prepare(float sr)
    {
        sr_ = sr;
        itdMax_ = std::fmin(0.0006f * sr, (float)(kItd - 4));
        mkCoef_ = 1.0f - std::exp(-(float)kChunk / (0.4f * sr));
        sparkLpC_ = 1.0f - std::exp(-6.2831853f * std::fmin(6000.0f, 0.4f * sr) / sr);   // 1.58
        reset();
    }

    void reset()
    {
        lp1_[0] = lp1_[1] = lp2_[0] = lp2_[1] = 0.0f;
        bp1_ = bp2_ = 0.0f;
        rearL_ = rearR_ = 0.0f;
        for (float& x : itd_) x = 0.0f;
        w_ = 0;
        ang_ = 0.0;
        mix0_ = mix1_ = acc0_ = acc1_ = 0.0f; mk0_ = mk1_ = 1.0f;
        sp0_ = sp1_ = 0.0f;
        eIn_ = eOut_ = pIn_ = pOut_ = 0.0f;
        alp_ = 0.0f;
        for (auto& s : sparks_) s = Stars::Voice();
        sparksOn_ = false;
        for (int i = 0; i < kSparks; ++i) sparkLp_[i] = trPh_[i] = trInc_[i] = 0.0f;   // 1.58
        sparkRng_.reseed(0x5457494Eu);   // "TWIN"
        rng_.reseed(0x424C4B48u);   // "BLKH"
        coefSet_ = false;
    }

    // Control tick (32-sample grid). h = effective horizon, env = the drone's envelope sum (0..1),
    // cents = redshift (for the ringing sparks), advance = false in a reset (no glide).
    void tick(float h, float env, float cents)
    {
        // Darkening: wet amount and cutoff.
        mix0_ = mix1_; mk0_ = mk1_;
        mix1_ = h <= 0.0f ? 0.0f : std::fmin(1.0f, h * 20.0f);
        // Make-up: what the low-pass took from the bus over the last chunk (energy in / out, smoothed
        // ~0.4 s) is given back, at most +9 dB, in proportion to the wet amount (1 at mix 0).
        pIn_ += mkCoef_ * (eIn_ - pIn_); pOut_ += mkCoef_ * (eOut_ - pOut_);
        eIn_ = eOut_ = 0.0f;
        {
            const float g = std::fmin(2.8f, std::fmax(1.0f, std::sqrt((pIn_ + 1.0e-12f) / (pOut_ + 1.0e-12f))));
            // + the event horizon (h 0.86 .. 0.96): the frozen reverb and the wetter mix are ~5 dB quieter.
            float e = (h - 0.86f) * 10.0f;
            e = e <= 0.0f ? 0.0f : (e >= 1.0f ? 1.0f : e * e * (3.0f - 2.0f * e));
            mk1_ = (1.0f + (g - 1.0f) * mix1_) * (1.0f + 0.8f * e);
        }
        if (mix1_ > 0.0f || mix0_ > 0.0f)
        {
            const float fc = std::fmin(18000.0f * std::exp2(-4.2f * h * h), 0.45f * sr_);
            if (!coefSet_ || fc != lpFc_)
            {
                coefSet_ = true; lpFc_ = fc;
                const float g = std::tan(3.14159265f * fc / sr_), k = 1.41421356f;
                la1_ = 1.0f / (1.0f + g * (g + k)); la2_ = g * la1_; la3_ = g * la2_;
            }
        }
        else { lp1_[0] = lp1_[1] = lp2_[0] = lp2_[1] = 0.0f; coefSet_ = false; pIn_ = pOut_ = eIn_ = eOut_ = 0.0f; mk1_ = 1.0f; }
        // Accretion disk.
        float u = (h - 0.08f) / 0.6f;
        u = u <= 0.0f ? 0.0f : (u >= 1.0f ? 1.0f : u);
        acc0_ = acc1_;
        acc1_ = accGain * u * u * (3.0f - 2.0f * u) * env;
        if (acc1_ < 1.0e-6f) acc1_ = 0.0f;
        if (acc1_ > 0.0f || acc0_ > 0.0f)
        {
            const float fb = std::fmin(200.0f * std::exp2(2.0f * h), 0.2f * sr_);
            const float g = std::tan(3.14159265f * fb / sr_), k = 0.85f;
            ba1_ = 1.0f / (1.0f + g * (g + k)); ba2_ = g * ba1_; ba3_ = g * ba2_; bk_ = k;
            alc_ = 1.0f - std::exp(-6.2831853f * std::fmin(2.0f * fb, 0.45f * sr_) / sr_);   // darker skirt above the band
            // The orbit: angle at the start / end of the chunk.
            const double rev = 0.04 + 0.55 * (double)(h * h * h);
            const double a0 = ang_;
            ang_ += 6.283185307179586 * rev * (double)kChunk / (double)sr_;
            if (ang_ >= 6.283185307179586) ang_ -= 6.283185307179586;
            orbit(a0, pan0_);
            orbit(ang_, pan1_);
        }
        else { bp1_ = bp2_ = 0.0f; rearL_ = rearR_ = 0.0f; alp_ = 0.0f; }
        // Ringing sparks follow the redshift and (1.58) the drone's envelope.
        sp0_ = sp1_;
        sp1_ = env;
        if (sparksOn_)
        {
            const float mul = (cents != 0.0f ? std::exp2(cents / 1200.0f) : 1.0f) / sr_;
            for (auto& s : sparks_) if (s.on) s.inc = std::fmin(s.hz * mul, 0.12f);
        }
    }

    // A Hawking spark: hz, velocity 0..1, pan -1..1, length (s, -60 dB), cents = current redshift,
    // lv = level factor (1.59: from the Sparks amount; 1 = the 1.58 level).
    void spark(float hz, float vel, float pan, float lenS, float cents, float lv = 1.0f)
    {
        int slot = -1;
        float qa = 1.0e9f;
        for (int i = 0; i < kSparks; ++i)
        {
            if (!sparks_[i].on) { slot = i; break; }
            if (sparks_[i].amp < qa) { qa = sparks_[i].amp; slot = i; }
        }
        if (slot < 0) return;
        Stars::Voice& v = sparks_[slot];
        const bool stolen = v.on;
        v = Stars::Voice();
        v.on = true;
        v.hz = hz;
        v.inc = std::fmin(hz * (cents != 0.0f ? std::exp2(cents / 1200.0f) : 1.0f) / sr_, 0.12f);
        v.gL = vel * std::sqrt(0.5f * (1.0f - pan)) * sparkGain * lv;
        v.gR = vel * std::sqrt(0.5f * (1.0f + pan)) * sparkGain * lv;
        v.atkLeft = std::max(1, (int)((stolen ? 0.030f : 0.025f) * sr_));   // 1.58: a soft swell (was 3 ms)
        v.atkStep = 1.0f / (float)v.atkLeft;
        v.dec = std::exp(-6.9078f / (lenS * sr_));
        v.idx = 0.36f * (0.6f + 0.4f * vel);                     // 1.58: a third less FM than 1.53 (0.55), less metal
        v.idxDec = std::exp(-2.3026f / (std::fmax(0.03f, 0.25f * lenS) * sr_));
        sparkLp_[slot] = 0.0f;   // 1.58: the twinkle (tremolo rate 8-13 Hz, random phase)
        trPh_[slot] = sparkRng_.nextFloat();
        trInc_[slot] = (8.0f + 5.0f * sparkRng_.nextFloat()) / sr_;
        sparksOn_ = true;
    }

    bool needsRun() const { return mix0_ > 0.0f || mix1_ > 0.0f || acc0_ > 0.0f || acc1_ > 0.0f || sparksOn_; }

    // The chunk piece [from, from + n) at position phase inside its 32-sample chunk.
    void render(float* L, float* R, int from, int n, int phase)
    {
        const bool stereo = R != L;
        // Darkening low-pass, dry -> wet by the ramped mix.
        if (mix0_ > 0.0f || mix1_ > 0.0f)
        {
            const float dm = (mix1_ - mix0_) * (1.0f / kChunk), dk = (mk1_ - mk0_) * (1.0f / kChunk);
            float ei = 0.0f, eo = 0.0f;
            for (int c = 0; c < (stereo ? 2 : 1); ++c)
            {
                float* x = (c == 0 ? L : R) + from;
                float s1 = lp1_[c], s2 = lp2_[c];
                for (int i = 0; i < n; ++i)
                {
                    const float v3 = x[i] - s2;
                    const float v1 = la1_ * s1 + la2_ * v3;
                    const float v2 = s2 + la2_ * s1 + la3_ * v3;
                    s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2;
                    const float t = (float)(phase + 1 + i);
                    const float m = mix0_ + dm * t;
                    const float y = x[i] + m * (v2 - x[i]);
                    ei += x[i] * x[i]; eo += y * y;
                    x[i] = y * (mk0_ + dk * t);
                }
                lp1_[c] = mpc::dsp::flushDenormal(s1); lp2_[c] = mpc::dsp::flushDenormal(s2);
            }
            eIn_ += ei; eOut_ += eo;
        }
        // Accretion disk: band-passed noise, orbiting (pan, interaural delay, rear low-pass).
        if (acc0_ > 0.0f || acc1_ > 0.0f)
        {
            const float da = (acc1_ - acc0_) * (1.0f / kChunk);
            float b1 = bp1_, b2 = bp2_, rl = rearL_, rr = rearR_, al = alp_;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(phase + 1 + i) * (1.0f / kChunk);
                const float v3 = rng_.nextBipolar() - b2;
                const float v1 = ba1_ * b1 + ba2_ * v3;
                const float v2 = b2 + ba2_ * b1 + ba3_ * v3;
                b1 = 2.0f * v1 - b1; b2 = 2.0f * v2 - b2;
                al += alc_ * (bk_ * v1 - al);
                const float s = al * (acc0_ + da * (float)(phase + 1 + i));
                itd_[w_ & (kItd - 1)] = s;
                const float gl = pan0_.gl + (pan1_.gl - pan0_.gl) * t, gr = pan0_.gr + (pan1_.gr - pan0_.gr) * t;
                const float dl = pan0_.dl + (pan1_.dl - pan0_.dl) * t, dr = pan0_.dr + (pan1_.dr - pan0_.dr) * t;
                const float rc = pan0_.rc + (pan1_.rc - pan0_.rc) * t;
                float yl = readItd(dl) * gl, yr = readItd(dr) * gr;
                rl += rc * (yl - rl); rr += rc * (yr - rr);
                ++w_;
                L[from + i] += rl;
                if (stereo) R[from + i] += rr;
            }
            alp_ = mpc::dsp::flushDenormal(al);
            bp1_ = mpc::dsp::flushDenormal(b1); bp2_ = mpc::dsp::flushDenormal(b2); rearL_ = mpc::dsp::flushDenormal(rl); rearR_ = mpc::dsp::flushDenormal(rr);
        }
        // Hawking sparks.
        if (sparksOn_)
        {
            bool any = false;
            const float spStep = (sp1_ - sp0_) * (1.0f / kChunk);
            for (int vi = 0; vi < kSparks; ++vi)
            {
                auto& v = sparks_[vi];
                if (!v.on) continue;
                Stars::Voice sv = v;
                float lp = sparkLp_[vi], tp = trPh_[vi];
                const float ti = trInc_[vi];
                for (int i = 0; i < n; ++i)
                {
                    lp += sparkLpC_ * (tick21(sv) - lp);   // 1.58: soft top; 1.59: harmonic 2:1 FM
                    const float tr = 1.0f - 0.35f * (0.5f + 0.5f * Stars::sine(tp));   // 1.58: twinkle
                    tp += ti; if (tp >= 1.0f) tp -= 1.0f;
                    const float s = lp * tr * (sp0_ + spStep * (float)(phase + 1 + i));
                    L[from + i] += s * sv.gL;
                    if (stereo) R[from + i] += s * sv.gR;
                    if (!sv.on) break;
                }
                v = sv;
                sparkLp_[vi] = mpc::dsp::flushDenormal(lp); trPh_[vi] = tp;
                any = any || v.on;
            }
            sparksOn_ = any;
        }
    }

private:
    // 1.59: the Constellation's FM voice (Stars::tick) with the modulator at 2x the carrier instead of 3x:
    // harmonic partials (f, 3f, 5f...), a warmer celesta-like bell instead of the 3:1 glassy clang.
    static inline float tick21(Stars::Voice& v)
    {
        float p = v.phC + v.idx * Stars::sine(v.phM);
        p -= (float)(int)p;
        if (p < 0.0f) p += 1.0f;
        const float s = Stars::sine(p) * v.amp;
        v.phC += v.inc; if (v.phC >= 1.0f) v.phC -= 1.0f;
        v.phM += 2.0f * v.inc; while (v.phM >= 1.0f) v.phM -= 1.0f;
        v.idx *= v.idxDec;
        if (v.atkLeft > 0) { v.amp += v.atkStep; --v.atkLeft; }
        else if (v.amp >= Stars::kEnd) v.amp *= v.dec;
        else
        {
            v.amp -= Stars::kEnd * (1.0f / 256.0f);
            if (v.amp <= 0.0f) { v.on = false; v.dying = false; v.amp = 0.0f; }
        }
        return s;
    }

    struct Orbit { float gl = 0.7071f, gr = 0.7071f, dl = 1.0f, dr = 1.0f, rc = 1.0f; };

    // Pan, ear delays and rear low-pass coefficient for an orbit angle (0 = in front, pi/2 = right).
    void orbit(double a, Orbit& o) const
    {
        const float s = (float)std::sin(a), c = (float)std::cos(a);
        const float p = 0.85f * s;
        o.gl = std::sqrt(0.5f * (1.0f - p)); o.gr = std::sqrt(0.5f * (1.0f + p));
        const float d = itdMax_ * std::fabs(s);
        o.dl = 1.0f + (s > 0.0f ? d : 0.0f);   // source on the right: the left ear hears it later
        o.dr = 1.0f + (s < 0.0f ? d : 0.0f);
        // Behind: a one-pole low-pass from open (in front) down to ~2.5 kHz straight behind.
        const float back = c < 0.0f ? -c : 0.0f;
        const float fc = 20000.0f * std::exp2(-3.0f * back);
        o.rc = std::fmin(1.0f, 1.0f - std::exp(-6.2831853f * fc / sr_));
    }

    float readItd(float d) const
    {
        const float pos = (float)w_ - d;
        const int i0 = (int)std::floor(pos);
        const float f = pos - (float)i0;
        const float a = itd_[i0 & (kItd - 1)], b = itd_[(i0 + 1) & (kItd - 1)];
        return a + f * (b - a);
    }

    float sr_ = 48000.0f, itdMax_ = 28.0f;
    // darkening
    float mk0_ = 1.0f, mk1_ = 1.0f, mkCoef_ = 0.08f, eIn_ = 0.0f, eOut_ = 0.0f, pIn_ = 0.0f, pOut_ = 0.0f;
    float mix0_ = 0.0f, mix1_ = 0.0f, lpFc_ = 0.0f, la1_ = 1.0f, la2_ = 0.0f, la3_ = 0.0f;
    float lp1_[2] = {0, 0}, lp2_[2] = {0, 0};
    bool coefSet_ = false;
    // accretion
    float acc0_ = 0.0f, acc1_ = 0.0f, ba1_ = 1.0f, ba2_ = 0.0f, ba3_ = 0.0f, bk_ = 1.0f, bp1_ = 0.0f, bp2_ = 0.0f;
    float rearL_ = 0.0f, rearR_ = 0.0f, alp_ = 0.0f, alc_ = 1.0f;
    double ang_ = 0.0;
    Orbit pan0_, pan1_;
    float itd_[kItd] = {};
    uint32_t w_ = 0;
    mpc::dsp::Xorshift32 rng_;
    // sparks
    Stars::Voice sparks_[kSparks];
    bool sparksOn_ = false;
    float sp0_ = 0.0f, sp1_ = 0.0f;
    // 1.58: per-spark low-pass state and tremolo (phase / increment, cycles), their random source
    float sparkLpC_ = 1.0f, sparkLp_[kSparks] = {}, trPh_[kSparks] = {}, trInc_[kSparks] = {};
    mpc::dsp::Xorshift32 sparkRng_{0x5457494Eu};   // 1.58: spark level (the drone envelope) at the chunk's start / end
};

} // namespace nebula
