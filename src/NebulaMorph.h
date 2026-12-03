// NebulaMorph.h - Program Morph (Nebula 1.14, Nebula FX 1.3; shared, header only).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// A = the instance's current parameter values (what the MPC shows; Morph never writes them).
// B = the factory program chosen by Morph Target. The audio engine reads every continuous
// parameter as A + (B - A) x m, m = the Morph amount, in the parameter's natural domain: the
// host's normalised 0..1 value, which is linear in the plain value for linear parameters and
// in its logarithm for log parameters (Cutoff, times, rates: log space; no skewed parameters). Discrete parameters (switches, choices, integers, buttons) are not
// morphed: they stay A. A "routed depth" (a mod-matrix / Express depth whose source /
// destination are discrete) morphs towards B's depth only when A and B use the same route;
// otherwise it fades towards 0 (B's route is not there, A's own route fades out).
//
// Smoothness (all on the absolute control grid, so it does not depend on the block size):
//   m glides linearly towards the Morph parameter, 0 -> 100 % in kGlideSec;
//   a new Morph Target while m > 0 crossfades B from the old program's values to the new one's
//   in kXfadeSec (with m == 0 the target is simply taken over: nothing to hear).
// Exactness: m == 0 -> callers read get() itself (bit-exact with the plugin before 1.14);
// m == 1 with no crossfade running -> exactly B's value as a program change would set it
// (the plain value after the host's normalised round trip).
//
// Real time: init() / setValue() allocate or run in the constructor only; everything else is
// allocation free. A morphed value costs one toPlain() (as get() itself), once per block / tick.
#ifndef NEBULA_MORPH_H
#define NEBULA_MORPH_H

#include "mpc_plugin.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace nebula {

class ProgramMorph
{
public:
    enum Kind : uint8_t { kFixed = 0, kMorphed };
    static constexpr float kGlideSec = 0.5f;   // Morph 0 -> 100 %
    static constexpr float kXfadeSec = 0.5f;   // Morph Target change while morphing

    // ---- setup (constructor) ------------------------------------------------------------
    void init(const mpc::Plugin& p, int numParams, int numProgs)
    {
        nP_ = numParams; nProg_ = numProgs;
        kind_.assign((size_t)nP_, kFixed);
        r0_.assign((size_t)nP_, -1); r1_.assign((size_t)nP_, -1);
        plain_.assign((size_t)(nP_ * nProg_), 0.0f);
        norm_.assign((size_t)(nP_ * nProg_), 0.0f);
        from_.assign((size_t)nP_, 0.0f);
        zero_.assign((size_t)nP_, 0.0f);
        for (int g = 0; g < nProg_; ++g)
            for (int i = 0; i < nP_; ++i) setValue(p, g, i, p.param(i).def);
    }
    // Continuous parameter i is morphed.
    void morphParam(int i) { kind_[(size_t)i] = kMorphed; }
    // Depth parameter i is routed by the discrete parameters r0 (and r1, -1 = none); without
    // a shared route it morphs towards a depth of 0.
    void route(const mpc::Plugin& p, int i, int r0, int r1)
    {
        r0_[(size_t)i] = r0; r1_[(size_t)i] = r1;
        zero_[(size_t)i] = p.param(i).toNormalised(0.0f);
    }
    // Program g's value of parameter i (plain); stored as the host would hand it back.
    void setValue(const mpc::Plugin& p, int g, int i, float plain)
    {
        const mpc::Param& q = p.param(i);
        const float n = q.toNormalised(plain);
        norm_[(size_t)(g * nP_ + i)] = n;
        plain_[(size_t)(g * nP_ + i)] = q.toPlain(n);
    }
    int numPrograms() const { return nProg_; }
    // 1.60: program g's normalised value of parameter i (the set list glides to it).
    float progNorm(int g, int i) const { return norm_[(size_t)(g * nP_ + i)]; }

    // ---- audio thread ----------------------------------------------------------------------
    void prepare(float sr, int tick)
    {
        tick_ = tick;
        step_ = (float)tick / (kGlideSec * sr);
        xfStep_ = (float)tick / (kXfadeSec * sr);
    }
    // Hard reset: no glide (a project opens at its saved Morph).
    void snap(float amount, int target, uint64_t clock)
    {
        cur_ = clamp(amount, 0.0f, 1.0f);
        tgt_ = clamp(target, 0, nProg_ - 1);
        xf_ = 1.0f;
        amt_ = cur_;
        last_ = clock / (uint64_t)tick_;
    }
    // Before the parameters are read (clock = the first sample about to be rendered): the
    // control ticks passed since the last call ran with the previous setting; a tick exactly
    // at `clock` runs with the new one (amount 0..1, target program). So a change takes effect
    // at the same tick whatever the host's block size.
    void advance(const mpc::Plugin& p, float amount, int target, uint64_t clock)
    {
        const uint64_t now = clock / (uint64_t)tick_;
        const bool onTick = (clock % (uint64_t)tick_) == 0;
        const uint64_t pend = now - last_;   // ticks not applied yet (incl. the one at clock)
        last_ = now;
        const bool tickNow = onTick && pend > 0;
        step((float)(tickNow ? pend - 1 : pend));
        amt_ = clamp(amount, 0.0f, 1.0f);
        target = clamp(target, 0, nProg_ - 1);
        if (target != tgt_)
        {
            if (cur_ > 0.0f)
            {
                for (int i = 0; i < nP_; ++i) if (kind_[(size_t)i] != kFixed) from_[(size_t)i] = bNorm(p, i);
                xf_ = 0.0f;
            }
            tgt_ = target;
        }
        if (tickNow) step(1.0f);
    }
    bool active() const { return cur_ > 0.0f; }
    // True while the next advance() may change something audible: the amount gliding, a
    // target change to take over while morphing, a crossfade running.
    bool moving(float amount, int target) const
    {
        amount = clamp(amount, 0.0f, 1.0f);
        target = clamp(target, 0, nProg_ - 1);
        return cur_ != amount || (cur_ > 0.0f && (target != tgt_ || xf_ < 1.0f));
    }
    float amount() const { return cur_; }
    int target() const { return tgt_; }

    // The morphed value of parameter i (call only while active(); fixed parameters return A).
    float value(const mpc::Plugin& p, int i) const
    {
        if (kind_[(size_t)i] == kFixed) return p.get(i);
        const mpc::Param& q = p.param(i);
        if (cur_ >= 1.0f && xf_ >= 1.0f)
            return sameRoute(p, tgt_, i) ? plain_[(size_t)(tgt_ * nP_ + i)] : q.toPlain(zero_[(size_t)i]);
        const float a = p.getNormalised(i), b = bNorm(p, i);
        return q.toPlain(a + (b - a) * cur_);
    }

private:
    static float clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
    static int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

    // `ticks` control ticks towards the current setting (amt_; the crossfade runs on).
    void step(float ticks)
    {
        if (ticks <= 0.0f) return;
        if (xf_ < 1.0f) xf_ = std::min(1.0f, xf_ + ticks * xfStep_);
        if (cur_ < amt_) cur_ = std::min(amt_, cur_ + ticks * step_);
        else if (cur_ > amt_) cur_ = std::max(amt_, cur_ - ticks * step_);
        if (cur_ == 0.0f) xf_ = 1.0f;
    }

    bool sameRoute(const mpc::Plugin& p, int g, int i) const
    {
        const int r0 = r0_[(size_t)i], r1 = r1_[(size_t)i];
        if (r0 >= 0 && p.getInt(r0) != (int)std::lround(plain_[(size_t)(g * nP_ + r0)])) return false;
        if (r1 >= 0 && p.getInt(r1) != (int)std::lround(plain_[(size_t)(g * nP_ + r1)])) return false;
        return true;
    }
    // B (normalised) for the current target (and the crossfade from the previous one).
    float bNorm(const mpc::Plugin& p, int i) const
    {
        const float to = sameRoute(p, tgt_, i) ? norm_[(size_t)(tgt_ * nP_ + i)] : zero_[(size_t)i];
        return xf_ >= 1.0f ? to : from_[(size_t)i] + (to - from_[(size_t)i]) * xf_;
    }

    int nP_ = 0, nProg_ = 1, tick_ = 128;
    std::vector<uint8_t> kind_;
    std::vector<int> r0_, r1_;
    std::vector<float> plain_, norm_, from_, zero_;
    float cur_ = 0.0f, amt_ = 0.0f, xf_ = 1.0f, step_ = 0.0f, xfStep_ = 0.0f;
    int tgt_ = 0;
    uint64_t last_ = 0;
};

} // namespace nebula

#endif
