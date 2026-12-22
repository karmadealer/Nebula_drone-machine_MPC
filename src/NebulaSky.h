// Nebula - 1.64 Endless and Satellite: two tuned layers over the drone (plan 2026-12-03, phase 3b).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
//   * Endless (Shepard-Risset): eight components an octave apart (the key's root from C1..B1 up to
//     ~8 kHz), each with a fifth above it (a third as loud), gliding together by one octave every Endless
//     Time seconds (Rise or Fall). Their loudness is a bell over the eight octaves, sin^2(pi x / 8)
//     (x = the component's place, 0..8): the top one fades out while a new one fades in at the bottom, so
//     the ear hears a rise (or fall) that never ends. When the place passes a whole octave the components
//     move up (down) one slot, their phases with them, and the new one starts at loudness 0: no click.
//     Endless Mode Glide = the continuous Risset glissando; Scale = a Shepard scale: the position holds on
//     each note of the key (the scale's notes in the root's octave, tuned like the drone) for most of a
//     step and glides to the next one in the last quarter: an endless rising (falling) scale in the key.
//   * Satellite: a slow melodic line, a single soft voice (sine + a little 2nd / 3rd harmonic, vibrato that
//     grows over each note, slow pan drift) walking the key's notes over Sat Range octaves from D4: a new
//     note every Sat Pace seconds (on the absolute clock), mostly a step or two up / down the scale, now
//     and then a leap, one note in seven a rest. Sat Glide = how much of a note the pitch glides to the
//     next (0 = steps, a 15 ms move).
// Level of each = its amount x the drone's presence (0.25 s in, 1.2 s out: silent after the release, like
// Cosmos); nothing runs while both are 0 and silent (needsRun() false: the 1.63 output bit for bit). Every
// choice is a pure function of (seed, lane, note index); gains and phase increments ramp linearly across
// the 32-sample chunk by absolute position, so the output does not depend on the block size.
// Realtime: fixed-size state, no allocation; per sample only polynomial sines (exp2 once per chunk).
#pragma once

#include "NebulaStars.h"
#include "NebulaEvolve.h"
#include "NebulaSimd.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nebula {

struct Sky
{
    static constexpr int kChunk = 32;
    static constexpr int kOct = 8;                 // Endless components (octaves)
    static constexpr float kEndGain = 0.0125f;     // Endless at 100 % (calibrated: ~ the Water stage + 4 dB)
    static constexpr float kSatGain = 0.036f;      // Satellite at 100 % (~ the Water stage + 6 dB: a line you hear)
    static constexpr float kFifth = 1.4983071f;    // 2^(7/12)

    // Settings (Nebula::readParams, audio thread, once a block).
    float endT = 0.0f, endSec = 20.0f;
    bool endFall = false, endScale = false;
    float satT = 0.0f, satPace = 6.0f, satGlide = 0.4f;
    int satRange = 2;

    void prepare(float sr)
    {
        sr_ = sr;
        dt_ = (float)kChunk / sr;
        presIn_ = 1.0f - std::exp(-dt_ / 0.25f);
        presOut_ = 1.0f - std::exp(-dt_ / 1.2f);
        lvlC_ = 1.0f - std::exp(-dt_ / 0.05f);
        ampC_ = 1.0f - std::exp(-dt_ / 0.3f);
        reset();
    }

    void reset()
    {
        pres_ = 0.0f;
        eL_ = endT; sL_ = satT;
        eg0_ = eg1_ = sg0_ = sg1_ = 0.0f;
        keyGen_ = -1;
        clear();
    }

    bool needsRun() const { return eg0_ > 0.0f || eg1_ > 0.0f || sg0_ > 0.0f || sg1_ > 0.0f; }

    // Control tick (32-sample grid). seed / k: the random source and the chunk index; drone: a note sounds
    // (gate or Hold); keyHz[128]: Hz of the key's notes (0 = not in the key), keyGen changes with it;
    // rootPc: the key's root (0..11); mul: pitch factor (Black Hole redshift, a Parallel progression).
    void tick(uint32_t seed, int64_t k, bool drone, const float* keyHz, int keyGen, int rootPc, float mul)
    {
        const float pt = drone ? 1.0f : 0.0f;
        pres_ += (drone ? presIn_ : presOut_) * (pt - pres_);
        if (std::fabs(pt - pres_) < 1.0e-4f) pres_ = pt;
        eL_ += lvlC_ * (endT - eL_); if (std::fabs(endT - eL_) < 1.0e-5f) eL_ = endT;
        sL_ += lvlC_ * (satT - sL_); if (std::fabs(satT - sL_) < 1.0e-5f) sL_ = satT;
        eg0_ = eg1_; sg0_ = sg1_;
        eg1_ = eL_ * pres_; if (eg1_ < 1.0e-6f) eg1_ = 0.0f;
        sg1_ = sL_ * pres_; if (sg1_ < 1.0e-6f) sg1_ = 0.0f;
        if (!needsRun())
        {
            if (!clear_) clear();
            return;
        }
        clear_ = false;
        if (keyGen != keyGen_ || rootPc != rootPc_) { keyGen_ = keyGen; rootPc_ = rootPc; keyChanged(keyHz); }
        if (eg0_ > 0.0f || eg1_ > 0.0f) endTick(mul);
        else endRun_ = false;
        if (sg0_ > 0.0f || sg1_ > 0.0f) satTick(seed, k, keyHz, mul);
        else satRun_ = false;
    }

    // The chunk piece [from, from + n) at position phase inside its 32-sample chunk.
    void render(float* outL, float* outR, int from, int n, int phase)
    {
        const bool stereo = outR != outL;
        constexpr float inv = 1.0f / (float)kChunk;
        float bL[kChunk], bR[kChunk];
        for (int i = 0; i < n; ++i) bL[i] = bR[i] = 0.0f;
        if (endRun_)
        {
            // Sample-outer, component-inner over flat arrays: the 16 components vectorise (SSE / NEON).
            // The layer gain is folded into each component's amplitude ramp (both are linear across the chunk).
            constexpr int C = 2 * kOct;
            // Ramps by absolute position in the chunk (t), as the other stages: any block split gives the same output.
            float ph[C], i0[C], di[C], a0[C], da[C], gl[C], gr[C];
            for (int c = 0; c < C; ++c)
            {
                const Comp& o = comp_[c];
                const float s0 = o.a0 * eg0_, s1 = o.a1 * eg1_;
                ph[c] = o.ph; i0[c] = o.inc0; di[c] = (o.inc1 - o.inc0) * inv; a0[c] = s0; da[c] = (s1 - s0) * inv;
                gl[c] = o.gL; gr[c] = o.gR;
            }
#if NEBULA_SIMD
            // Four registers of four components (NEON on the MPC, SSE on the desktop build).
            constexpr int G = C / 4;
            F4 vph[G], vi0[G], vdi[G], va0[G], vda[G], vgl[G], vgr[G];
            for (int g = 0; g < G; ++g)
            {
                vph[g] = f4load(ph + 4 * g); vi0[g] = f4load(i0 + 4 * g); vdi[g] = f4load(di + 4 * g);
                va0[g] = f4load(a0 + 4 * g); vda[g] = f4load(da + 4 * g); vgl[g] = f4load(gl + 4 * g); vgr[g] = f4load(gr + 4 * g);
            }
            for (int i = 0; i < n; ++i)
            {
                const F4 t = f4splat((float)(phase + 1 + i));
                F4 l = f4splat(0.0f), r = f4splat(0.0f);
                for (int g = 0; g < G; ++g)
                {
                    F4 p = vph[g] + vi0[g] + vdi[g] * t;
                    p = p >= 1.0f ? p - 1.0f : p;
                    vph[g] = p;
                    const F4 y = f4sin01(p) * (va0[g] + vda[g] * t);
                    l += y * vgl[g]; r += y * vgr[g];
                }
                bL[i] += (l[0] + l[1]) + (l[2] + l[3]);
                bR[i] += (r[0] + r[1]) + (r[2] + r[3]);
            }
            for (int g = 0; g < G; ++g) f4store(ph + 4 * g, vph[g]);
#else
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(phase + 1 + i);
                float l[4] = {}, r[4] = {};   // summed as the vector code sums its lanes: the same bits
                for (int c = 0; c < C; ++c)
                {
                    float p = ph[c] + i0[c] + di[c] * t;
                    p -= p >= 1.0f ? 1.0f : 0.0f;
                    ph[c] = p;
                    const float y = Stars::sine(p) * (a0[c] + da[c] * t);
                    l[c & 3] += y * gl[c]; r[c & 3] += y * gr[c];
                }
                bL[i] += (l[0] + l[1]) + (l[2] + l[3]);
                bR[i] += (r[0] + r[1]) + (r[2] + r[3]);
            }
#endif
            for (int c = 0; c < C; ++c) comp_[c].ph = ph[c];
        }
        if (satRun_)
        {
            const float dg = (sg1_ - sg0_) * inv, di = (sInc1_ - sInc0_) * inv, da = (sA1_ - sA0_) * inv;
            const float dp = (sPan1_ - sPan0_) * inv;
            float ph = sPh_;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(phase + 1 + i);
                ph += sInc0_ + di * t;
                if (ph >= 1.0f) ph -= 1.0f;
                float p2 = 2.0f * ph; p2 -= std::floor(p2);
                float p3 = 3.0f * ph; p3 -= std::floor(p3);
                const float y = (Stars::sine(ph) + 0.18f * Stars::sine(p2) + 0.07f * Stars::sine(p3))
                              * (sA0_ + da * t) * (sg0_ + dg * t) * kSatGain;
                const float pan = sPan0_ + dp * t;
                bL[i] += y * (1.0f - pan); bR[i] += y * (1.0f + pan);
            }
            sPh_ = ph;
        }
        if (stereo) NEBULA_VEC for (int i = 0; i < n; ++i) { outL[from + i] += bL[i]; outR[from + i] += bR[i]; }
        else NEBULA_VEC for (int i = 0; i < n; ++i) outL[from + i] += 0.5f * (bL[i] + bR[i]);
    }

    // For the tests: the Endless position (0..1 of an octave) and the Satellite's note (MIDI, -1 = none).
    float endPos() const { return pe_; }
    int satNote() const { return sNote_; }

private:
    struct Comp { float ph = 0.0f, inc0 = 0.0f, inc1 = 0.0f, a0 = 0.0f, a1 = 0.0f, gL = 0.7f, gR = 0.7f; };

    // The key changed: the root's Hz (C1..B1) and the scale steps in its octave (fractions of an octave).
    void keyChanged(const float* keyHz)
    {
        const int r = 24 + (rootPc_ % 12 + 12) % 12;
        baseHz_ = keyHz[r] > 0.0f ? keyHz[r] : 440.0f * std::exp2((float)(r - 69) / 12.0f);
        nOff_ = 0;
        for (int m = r; m < r + 12 && nOff_ < 12; ++m)
            if (keyHz[m] > 0.0f) off_[nOff_++] = std::log2(keyHz[m] / baseHz_);
        if (nOff_ == 0 || off_[0] > 0.02f)   // the root is not in the key (Scale Free, other notes): chromatic steps
        {
            nOff_ = 12;
            for (int m = 0; m < 12; ++m) off_[m] = (float)m / 12.0f;
        }
        off_[nOff_] = 1.0f;
        // Satellite: the key notes from D4 over three octaves (Sat Range takes the first 1..3 of them).
        nSat_ = 0;
        for (int m = 62; m <= 62 + 36 && nSat_ < kMaxSat; ++m) if (keyHz[m] > 0.0f) satNotes_[nSat_++] = m;
        if (nSat_ == 0) for (int m = 62; m <= 98 && nSat_ < kMaxSat; m += 2) satNotes_[nSat_++] = m;
    }

    float endPlace(double q) const
    {
        if (!endScale) return (float)q;
        const double dq = q * (double)nOff_;
        const int d = std::min(nOff_ - 1, std::max(0, (int)dq));
        float f = (float)(dq - (double)d);
        f = std::fmin(1.0f, std::fmax(0.0f, (f - 0.75f) * 4.0f));
        f = f * f * (3.0f - 2.0f * f);
        return off_[d] + (off_[d + 1] - off_[d]) * f;
    }

    void endTick(float mul)
    {
        const double step = (double)dt_ / (double)std::fmax(1.0f, endSec);
        double q = q_ + (endFall ? -step : step);
        if (q >= 1.0)
        {
            q -= 1.0;   // one octave up: every component moves up a slot (phase and pan with it), a new one fades in at the bottom
            for (int b = 0; b < 2; ++b)
            {
                Comp* o = comp_ + b * kOct;
                const float tl = o[kOct - 1].gL, tr = o[kOct - 1].gR;
                for (int c = kOct - 1; c > 0; --c) { o[c].ph = o[c - 1].ph; o[c].gL = o[c - 1].gL; o[c].gR = o[c - 1].gR; }
                o[0].ph = 0.0f; o[0].gL = tl; o[0].gR = tr;
            }
            shift(true);
        }
        else if (q < 0.0)
        {
            q += 1.0;   // one octave down
            for (int b = 0; b < 2; ++b)
            {
                Comp* o = comp_ + b * kOct;
                const float bl = o[0].gL, br = o[0].gR;
                for (int c = 0; c < kOct - 1; ++c) { o[c].ph = o[c + 1].ph; o[c].gL = o[c + 1].gL; o[c].gR = o[c + 1].gR; }
                o[kOct - 1].ph = 0.0f; o[kOct - 1].gL = bl; o[kOct - 1].gR = br;
            }
            shift(false);
        }
        q_ = q;
        pe_ = endPlace(q);
        const float base = baseHz_ * mul;
        const float nyq = 0.45f;
        for (int j = 0; j < kOct; ++j)
        {
            const float x = (float)j + pe_;
            const float s = std::sin(3.14159265f * x / (float)kOct);
            float a = s * s;
            if (x <= 0.0f || x >= (float)kOct) a = 0.0f;
            const float hz = base * std::exp2(x);
            Comp& r = comp_[j];
            Comp& f = comp_[kOct + j];
            r.inc0 = r.inc1; f.inc0 = f.inc1; r.a0 = r.a1; f.a0 = f.a1;
            r.inc1 = hz / sr_; f.inc1 = hz * kFifth / sr_;
            r.a1 = r.inc1 < nyq ? a * kEndGain : 0.0f;
            f.a1 = f.inc1 < nyq ? a * kEndGain * 0.33f : 0.0f;
            if (!endRun_) { r.inc0 = r.inc1; f.inc0 = f.inc1; r.a0 = r.a1; f.a0 = f.a1; }
            r.inc1 = std::fmin(r.inc1, nyq); f.inc1 = std::fmin(f.inc1, nyq);
        }
        endRun_ = true;
    }

    // After an octave wrap the ramps' start values follow their components (no jump across the wrap).
    void shift(bool up)
    {
        if (up)
            for (int c = kOct - 1; c > 0; --c)
            {
                comp_[c].inc1 = comp_[c - 1].inc1; comp_[c].a1 = comp_[c - 1].a1;
                comp_[kOct + c].inc1 = comp_[kOct + c - 1].inc1; comp_[kOct + c].a1 = comp_[kOct + c - 1].a1;
            }
        else
            for (int c = 0; c < kOct - 1; ++c)
            {
                comp_[c].inc1 = comp_[c + 1].inc1; comp_[c].a1 = comp_[c + 1].a1;
                comp_[kOct + c].inc1 = comp_[kOct + c + 1].inc1; comp_[kOct + c].a1 = comp_[kOct + c + 1].a1;
            }
        const int e = up ? 0 : kOct - 1;
        comp_[e].a1 = comp_[kOct + e].a1 = 0.0f;
        comp_[e].inc1 = comp_[e == 0 ? 1 : e - 1].inc1 * (up ? 0.5f : 2.0f);
        comp_[kOct + e].inc1 = comp_[e].inc1 * kFifth;
    }

    void satTick(uint32_t seed, int64_t k, const float* keyHz, float mul)
    {
        auto u = [&](int lane, int64_t j) { return std::fmin(0.99999f, 0.5f * (EvoLanes::hashRnd(seed ^ 0x53415430u, lane, j) + 1.0f)); };
        const double t = (double)k * (double)dt_;
        const int64_t j = (int64_t)std::floor(t / (double)std::fmax(1.0f, satPace));
        const int span = std::max(1, std::min(nSat_, (nSat_ * std::min(3, std::max(1, satRange)) + 2) / 3));
        if (j != sJ_ || sIdx_ >= span)
        {
            const bool first = sJ_ == INT64_MIN || !satRun_;
            sJ_ = j;
            int idx = sIdx_;
            if (first || idx < 0) idx = (int)(u(0, j) * (float)span);
            else
            {
                const float r = u(1, j);
                int st = r < 0.2f ? -1 : r < 0.4f ? 1 : r < 0.55f ? -2 : r < 0.7f ? 2 : r < 0.8f ? 0 : r < 0.9f ? -4 : 4;
                idx += st;
                if (idx < 0) idx = -idx;
                if (idx >= span) idx = 2 * (span - 1) - idx;
                idx = std::min(span - 1, std::max(0, idx));
            }
            sIdx_ = idx;
            sNote_ = satNotes_[idx];
            sRest_ = !first && u(2, j) < 1.0f / 7.0f;
            sAge_ = 0.0f;
            const float hz = keyHz[sNote_] > 0.0f ? keyHz[sNote_] : 440.0f * std::exp2((float)(sNote_ - 69) / 12.0f);
            sLT_ = std::log2(hz * mul);
            if (first) sL_lp_ = sLT_;
            const float g = std::fmax(0.015f, satGlide * satPace);
            sGlC_ = 1.0f - std::exp(-dt_ / (g / 3.0f));   // ~95 % of the way in Sat Glide of a note
        }
        sL_lp_ += sGlC_ * (sLT_ - sL_lp_);
        sAge_ += dt_;
        vibPh_ += 4.8f * dt_; vibPh_ -= std::floor(vibPh_);
        const float vib = std::fmin(1.0f, sAge_) * 8.0f / 1200.0f * Stars::sine(vibPh_);
        sInc0_ = sInc1_;
        sInc1_ = std::fmin(std::exp2(sL_lp_ + vib) / sr_, 0.45f);
        sAmp_ += ampC_ * ((sRest_ ? 0.0f : 1.0f) - sAmp_);
        sA0_ = sA1_; sA1_ = sAmp_;
        panPh_ += dt_ / 23.0f; panPh_ -= std::floor(panPh_);
        sPan0_ = sPan1_; sPan1_ = 0.4f * Stars::sine(panPh_);
        if (!satRun_) { sInc0_ = sInc1_; sA0_ = sA1_; sPan0_ = sPan1_; }
        satRun_ = true;
    }

    void clear()
    {
        clear_ = true;
        for (int c = 0; c < 2 * kOct; ++c)
        {
            comp_[c] = Comp();
            const float pan = (c < kOct ? 1.0f : -1.0f) * ((c & 1) ? 0.3f : -0.3f);
            comp_[c].gL = 1.0f - pan; comp_[c].gR = 1.0f + pan;
        }
        q_ = 0.0; pe_ = 0.0f; endRun_ = false;
        sJ_ = INT64_MIN; sIdx_ = -1; sNote_ = -1; sRest_ = false; sAge_ = 0.0f;
        sLT_ = sL_lp_ = 0.0f; sGlC_ = 1.0f; sPh_ = 0.0f; sInc0_ = sInc1_ = 0.0f; sA0_ = sA1_ = sAmp_ = 0.0f;
        vibPh_ = 0.0f; panPh_ = 0.0f; sPan0_ = sPan1_ = 0.0f; satRun_ = false;
    }

    static constexpr int kMaxSat = 40;
    float sr_ = 48000.0f, dt_ = 32.0f / 48000.0f;
    float presIn_ = 0.1f, presOut_ = 0.02f, lvlC_ = 0.1f, ampC_ = 0.1f;
    float pres_ = 0.0f, eL_ = 0.0f, sL_ = 0.0f;
    float eg0_ = 0.0f, eg1_ = 0.0f, sg0_ = 0.0f, sg1_ = 0.0f;
    bool clear_ = true;
    int keyGen_ = -1, rootPc_ = -1;
    // Endless
    Comp comp_[2 * kOct];
    double q_ = 0.0;
    float pe_ = 0.0f, baseHz_ = 32.7f;
    float off_[13] = {};
    int nOff_ = 0;
    bool endRun_ = false;
    // Satellite
    int satNotes_[kMaxSat] = {};
    int nSat_ = 0;
    int64_t sJ_ = INT64_MIN;
    int sIdx_ = -1, sNote_ = -1;
    bool sRest_ = false, satRun_ = false;
    float sAge_ = 0.0f, sLT_ = 0.0f, sL_lp_ = 0.0f, sGlC_ = 1.0f;
    float sPh_ = 0.0f, sInc0_ = 0.0f, sInc1_ = 0.0f, sA0_ = 0.0f, sA1_ = 0.0f, sAmp_ = 0.0f;
    float vibPh_ = 0.0f, panPh_ = 0.0f, sPan0_ = 0.0f, sPan1_ = 0.0f;
};

} // namespace nebula
