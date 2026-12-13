// Nebula - the Black Hole's control code: the horizon, COLLAPSE, its effect on the block's values, the sparks.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Out-of-line member functions of class Nebula (Nebula.cpp). Not a standalone header: Nebula.cpp includes it after
// the class definition. Its state is bh_ (BhControl, NebulaControlState.h); its layers are LayerEngine's
// (NebulaBlackHole.h).
#pragma once

// ---- 1.53 Black Hole ----------------------------------------------------------------------
// The effective horizon, once per 32-sample chunk (controlTick, after modTick: a route to Horizon
// is in mod_.frame().cur): Horizon (knob) + the mod routes, then COLLAPSE pulls it to 100 % (Fall Time,
// smoothstep) and a second press bounces it back to that value (the "white hole": out fast, settling,
// in Fall Time / 6, at least 1.5 s; a few sparks fly out). The result glides ~0.1 s, the redshift
// ~0.3 s. While it is 0 and nothing of it is left (layers silent, pitch back at 0) nothing runs and
// every value is readParams()'s own: Horizon 0 = the 1.52 sound bit for bit.
inline void Nebula::bhTick(bool advance)
{
    const float dt = (float)kChunk / sr_;
    int st = bh_.state;
    if (bh_.press)
    {
        bh_.press = false;
        if (st == BhControl::kIdle || st == BhControl::kBounce) { st = BhControl::kFall; bh_.c0 = bh_.c; bh_.p = 0.0f; }
        else
        {
            st = BhControl::kBounce; bh_.c0 = bh_.c; bh_.p = 0.0f;
            // White hole: what fell in comes out again, a burst of sparks (1.59: ceil(3 x Sparks), none at 0).
            if (advance && bh_.h > 0.3f && bh_.sparks > 0.0f)
            {
                const int64_t k = (int64_t)(clock_ / (uint64_t)kChunk);
                const int nb = bh_.sparks >= 1.0f ? 3 : std::min(3, (int)std::ceil(3.0f * bh_.sparks - 1.0e-4f));
                const float lv = 0.8f + 0.2f * bh_.sparks;
                for (int j = 0; j < nb; ++j) bhSpark(k * 4 + j, 0.75f - 0.15f * (float)j, lv);
            }
        }
    }
    if (advance)
    {
        if (st == BhControl::kFall)
        {
            bh_.p += dt / bh_.fall;
            if (bh_.p >= 1.0f) { bh_.p = 1.0f; st = BhControl::kInside; }
            const float e = bh_.p * bh_.p * (3.0f - 2.0f * bh_.p);
            bh_.c = bh_.c0 + (1.0f - bh_.c0) * e;
        }
        else if (st == BhControl::kBounce)
        {
            bh_.p += dt / std::max(1.5f, bh_.fall / 6.0f);
            if (bh_.p >= 1.0f) { bh_.p = 1.0f; st = BhControl::kIdle; }
            const float q = 1.0f - bh_.p;
            bh_.c = bh_.c0 * q * q;
        }
        else if (st == BhControl::kInside) bh_.c = 1.0f;
        else bh_.c = 0.0f;
    }
    else if (st == BhControl::kIdle) bh_.c = 0.0f;
    if (st != bh_.state)
    {
        bh_.state = st;
        bh_.stateSnap.store(st, std::memory_order_relaxed);
        if (advance) requestDisplayUpdate();   // the COLLAPSE text changed (Falling / Inside / Bounce / Fall in)
    }
    const float base = clamp(bh_.knob + mod_.frame().cur[Move::kHorizon], 0.0f, 1.0f);
    const float t = base + (1.0f - base) * bh_.c;
    if (advance)
    {
        bh_.h += bh_.coef * (t - bh_.h);
        if (std::fabs(t - bh_.h) < 1.0e-5f) bh_.h = t;
    }
    else bh_.h = t;
    const float h = bh_.h;
    const float rs = h * h * (3.0f - 2.0f * h);
    const float centsT = h > 0.0f ? bh_.red * 100.0f * rs : 0.0f;
    if (bh_.cents != centsT)
    {
        bh_.cents = advance ? bh_.cents + bh_.centsCoef * (centsT - bh_.cents) : centsT;
        if (std::fabs(centsT - bh_.cents) < 0.01f) bh_.cents = centsT;
    }
    layers_.strings().shiftT = bh_.cents;   // the strings glide with it (latched on their 128 grid)
    if (h == 0.0f && bh_.cents == 0.0f && st == BhControl::kIdle && !layers_.blackHole().needsRun())
    {
        if (bh_.on) { bhApply(); bh_.on = false; bh_.spec = false; }   // h = 0: every value back to its base, exactly
        return;
    }
    bh_.on = true;
    bhApply();
    // Hawking radiation: rare sparks, each chunk a pure function of (seed, chunk index). 1.59 Sparks a:
    // from h = 0.35 + 0.5 (1 - a) on, up to 2.5 a^1.32 per second at the horizon (a = 1: from 35 %, 2.5 / s,
    // the 1.53..1.58 density bit for bit; 0.5: from 60 %, 1 / s), level x (0.8 + 0.2 a); a = 0: none.
    const float sa = bh_.sparks;
    const float sTh = sa >= 1.0f ? 0.35f : 0.35f + 0.5f * (1.0f - sa);
    if (advance && sa > 0.0f && h > sTh)
    {
        const float x = sa >= 1.0f ? (h - 0.35f) / 0.65f : (h - sTh) / (1.0f - sTh);
        const float rate = sa >= 1.0f ? 2.5f : 2.5f * std::pow(sa, 1.3219281f);
        const float p = rate * x * x * dt;
        const int64_t k = (int64_t)(clock_ / (uint64_t)kChunk);
        const uint32_t seed = Stars::seed(mod_.frame().evo.varSeed) ^ 0x4841574Bu;   // "HAWK"
        if (rhythm_.eucSparks != 0)
        {
            // 1.61 Euc Sparks: a spark may fly only on a hit of the Euclidean pattern, the nearer the
            // horizon the likelier (30 % at the threshold .. 100 % at the horizon), Human on its level.
            if (rhythm_.fire && Rhythm::euclid(rhythm_.k, rhythm_.eucSparks, rhythm_.grid.steps, rhythm_.eucRot))
            {
                const int64_t kk = rhythm_.k + (int64_t(1) << 41);
                if (0.5f * (EvoLanes::hashRnd(seed, 0, kk) + 1.0f) < 0.3f + 0.7f * x)
                    bhSpark(kk * 4 + 3, 0.5f + 0.5f * (0.5f * (EvoLanes::hashRnd(seed, 1, kk) + 1.0f)), (0.8f + 0.2f * sa) * rhythm_.fireLvl);
            }
        }
        else if (0.5f * (EvoLanes::hashRnd(seed, 0, k) + 1.0f) < p)
            bhSpark(k * 4 + 3, 0.5f + 0.5f * (0.5f * (EvoLanes::hashRnd(seed, 1, k) + 1.0f)), 0.8f + 0.2f * sa);
    }
    layers_.blackHole().tick(h, vox_.synth().drone(), vox_.prog().lay() != 0.0f ? bh_.cents + vox_.prog().lay() : bh_.cents);   // 1.56
}

// The effect at horizon h on the values readParams() read (bh_.base): multiplications by 1 and
// additions of 0 at h = 0, so the last call on the way out leaves every value exactly as read.
//   Time dilation: filter LFO, evolution clock, mod LFOs, Gravity, Vox LFO, Drift, Wow / flutter and the
//     free star clock run at 1 - 0.96 h^2 of their speed (4 % at the horizon); the echo time grows x (1 + h^2).
//   Redshift: darker voice filter (-2 oct x h^2), Air -6 dB x h^2, more reverb damping; the pitch
//     (bh_.cents, every voice, chord tone, sub, star, water note, string, resonator) and the bus low-pass
//     are in bhTick() / NebulaBlackHole.h.
//   Spaghettification: unison Detune x (1 + 3 h^2), Spread + 0.6 h^2; a running Grain cloud sprays and spreads.
//   Event horizon: from 90 % (until it falls under 85 %) the reverb is held by the Spectral Freeze and the
//     mix leans wet (+ up to 30 % of the way, smoothstep 0.86 .. 0.96; the bus gets x (1 + 0.8 e) for the quieter freeze).
inline void Nebula::bhApply()
{
    const BhControl::Base& b = bh_.base;
    const float h = bh_.h, h2 = h * h;
    const float tf = 1.0f - 0.96f * h2;
    bh_.tf = tf;
    lfoInc_ = b.lfoInc * tf;
    mod_.dilate(b.mod, tf);   // the evolution clock, the mod LFOs, Gravity, the Vox LFO
    stars_.sec = b.starSec / (double)tf;
    vc_.driftCoef = bh_.driftCoef0 * tf;
    fxc_.dlyTarget = std::min(b.dly * (1.0f + h2), 1.98f * sr_);
    if (h == 0.0f) fxc_.dlyTarget = b.dly;
    cutLogBase_ = clamp(b.cutLog - 2.0f * h2, 5.3f, 14.2f);
    if (h == 0.0f) cutLogBase_ = b.cutLog;
    fxc_.airDb = b.air - 6.0f * h2;
    fxc_.revDamp = clamp(b.revDamp + 0.4f * h2, 0.0f, 1.0f);
    if (h == 0.0f) fxc_.revDamp = b.revDamp;
    vc_.det = std::min(b.det * (1.0f + 3.0f * h2), std::max(b.det, 90.0f));
    vc_.spr = clamp(b.spr + 0.6f * h2, 0.0f, 1.0f);
    if (h == 0.0f) vc_.spr = b.spr;
    layers_.grain().spreadT = h > 0.0f ? clamp(b.grainSpread + 0.5f * h, 0.0f, 1.0f) : b.grainSpread;   // latched only while it runs
    layers_.grain().sprayT = h > 0.0f ? clamp(b.grainSpray + 0.3f * h, 0.0f, 1.0f) : b.grainSpray;
    if (h >= 0.9f) bh_.spec = true;
    else if (h < 0.85f) bh_.spec = false;
    fxc_.specOn = b.spec || bh_.spec;
    float e = (h - 0.86f) / 0.1f;
    e = e <= 0.0f ? 0.0f : (e >= 1.0f ? 1.0f : e * e * (3.0f - 2.0f * e));
    fxc_.revMix = e > 0.0f ? clamp(b.revMix + (1.0f - b.revMix) * 0.3f * e, 0.0f, 1.0f) : b.revMix;
}

// One Hawking spark (k = its random index): a high note of the key (the scale, or the drone's pitch
// classes with Scale Free), C6 .. B7, short (0.25 .. 0.9 s) and glassy, anywhere in the stereo field.
inline void Nebula::bhSpark(int64_t k, float vel, float lv)
{
    const uint32_t seed = Stars::seed(mod_.frame().evo.varSeed) ^ 0x5350524Bu;   // "SPRK"
    auto u = [&](int lane) { return clamp(0.5f * (EvoLanes::hashRnd(seed, lane, k) + 1.0f), 0.0f, 0.99999f); };
    uint16_t mask = 0;
    if (music_.scaleMask != 0)
    {
        for (int p = 0; p < 12; ++p)
            if (Harmony::inScale(music_.scaleMask, music_.root, p)) mask |= (uint16_t)(1u << p);
    }
    else
    {
        for (const auto& v : vox_)
            if (v.env.isActive() && v.note >= 0) mask |= (uint16_t)(1u << Harmony::pc(progPc(v.note)));
        if (mask == 0) mask = (uint16_t)(1u << music_.root);
    }
    int cand[24], nc = 0;
    for (int n = 84; n < 108; ++n) if ((mask >> Harmony::pc(n)) & 1u) cand[nc++] = n;
    if (nc == 0) return;
    const int note = cand[std::min(nc - 1, (int)(u(2) * (float)nc))];
    const float cents = music_.tuning != 0 ? music_.centerCents + Harmony::justDev(note - music_.centerPc) : 0.0f;
    const float hz = 440.0f * std::exp2(((float)(note - 69) * 100.0f + cents) / 1200.0f);
    layers_.blackHole().spark(hz, clamp(vel, 0.0f, 1.0f), 2.0f * u(3) - 1.0f, 0.25f + 0.65f * u(4),
              vox_.prog().lay() != 0.0f ? bh_.cents + vox_.prog().lay() : bh_.cents, lv);   // 1.56: + a Parallel progression; 1.59: level
}
