// Nebula - LiveGlide: the glide of the LiveEngine (NebulaLive.h). A scene, a set-list favourite, a journey leg and a
// seamless program change all move the sound with it.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Every parameter of the given set goes from where it is to the target over a time, on a curve. Continuous
// parameters move in the host's normalised domain (log parameters in their logarithm, like Morph); discrete ones
// (waves, choices, switches) change at the half-way point; a mod / Express / macro depth whose route changes goes to
// 0 first, the route switches at half-way, then the depth grows to the target (a V: never a route's full depth on
// the wrong destination). step() runs on the absolute 128-sample grid. Writes are "quiet" (the port's store()).
// Touching a gliding parameter takes it over (it leaves the glide).
//
// The port is the LiveEngine's (see NebulaLive.h): norm(i), isFloat(i), normOf(i, plain), store(i, norm), texChosen(),
// sr(), exDrop(), redraw(). Includes no engine (NebulaParamIds comes first, from NebulaParams.h).
#pragma once

#include <algorithm>
#include <cstdint>
#include "dsp/math.h"
#include "NebulaMove.h"

class LiveGlide : private NebulaParamIds
{
public:
    // The routed depths: mod slots (source, destination), Express (destination), macros (destination).
    void init();
    // A new glide from the values now to `to` (normalised, indexed by parameter) for the parameters with
    // set[i] != 0, over `sec` seconds on curve `curve`, starting at grid sample `start`. sec <= 0: the targets
    // are written at once (Jump). Audio thread (or reset(), audio stopped).
    template <class P> void start(P& p, const float* to, const uint8_t* set, float sec, int curve, uint64_t start);
    // The glide's values at grid sample gc (on or after the start), written where they changed.
    template <class P> void step(P& p, uint64_t gc);

    bool active() const { return active_; }
    void stop() { active_ = false; n_ = 0; }
    // A glide with nothing to move that still takes its time (a journey leg between equal scenes).
    void wait(uint64_t gc, double len) { active_ = true; n_ = 0; start_ = gc; len_ = len; }
    void setHold(float f) { holdF_ = f; }   // curve Hold: the share of the time it moves (at the end)
    float progress() const { return p_; }   // 0..1
    double length() const { return len_; } // samples

private:
    float curve(int c, float p) const;

    int16_t rt0_[kNumParams] = {}, rt1_[kNumParams] = {};   // a routed depth's route parameters (-1 = none)
    float from_[kNumParams] = {}, to_[kNumParams] = {}, last_[kNumParams] = {};
    uint8_t kind_[kNumParams] = {};    // 0 = left the glide, 1 continuous, 2 discrete (half-way), 3 V depth
    int16_t idx_[kNumParams] = {};
    int n_ = 0, curve_ = 1;
    bool active_ = false;
    uint64_t start_ = 0;
    double len_ = 1.0;
    float p_ = 0.0f, holdF_ = 0.2f;
};

inline void LiveGlide::init()
{
    for (int i = 0; i < kNumParams; ++i) rt0_[i] = rt1_[i] = -1;
    for (int s = 0; s < nebula::Move::kSlots; ++s) { rt0_[kM1Src + 3 * s + 2] = (int16_t)(kM1Src + 3 * s); rt1_[kM1Src + 3 * s + 2] = (int16_t)(kM1Src + 3 * s + 1); }
    for (int r = 0; r < 4; ++r) rt0_[kPrsDst1 + 2 * r + 1] = (int16_t)(kPrsDst1 + 2 * r);
    for (int k = 0; k < 12; ++k) rt0_[kMac1DstA + 2 * k + 1] = (int16_t)(kMac1DstA + 2 * k);
}

inline float LiveGlide::curve(int c, float p) const
{
    p = mpc::dsp::clamp(p, 0.0f, 1.0f);
    switch (c)
    {
        case 0: return p;                                  // Linear
        case 2: return p * p;                              // Slow In
        case 3: return 1.0f - (1.0f - p) * (1.0f - p);     // Slow Out
        case 4:                                            // Hold: still, then a smooth move at the end
        {
            const float f = holdF_, a = 1.0f - f;
            if (p <= a) return 0.0f;
            const float q = (p - a) / f;
            return q * q * (3.0f - 2.0f * q);
        }
        default: return p * p * (3.0f - 2.0f * p);         // Smooth
    }
}

template <class P> inline void LiveGlide::start(P& p, const float* to, const uint8_t* set, float sec, int curve, uint64_t start)
{
    p.exDrop();   // the example slots become the new sound's
    n_ = 0;
    for (int i = 0; i < kNumParams; ++i)
    {
        if (!set[i]) continue;
        const float from = p.norm(i), t = to[i];
        uint8_t kind = p.isFloat(i) ? 1 : 2;
        bool routeMoves = false;
        if (rt0_[i] >= 0)
        {
            const int a = rt0_[i], b = rt1_[i];
            routeMoves = (set[a] && p.norm(a) != to[a]) || (b >= 0 && set[b] && p.norm(b) != to[b]);
            if (routeMoves) kind = 3;
        }
        if (from == t && !routeMoves) continue;
        from_[i] = from; to_[i] = t; last_[i] = from; kind_[i] = kind;
        idx_[n_++] = (int16_t)i;
    }
    curve_ = mpc::dsp::clamp(curve, 0, 4);
    if (sec <= 0.0f || n_ == 0)
    {
        for (int k = 0; k < n_; ++k)
        {
            const int i = idx_[k];
            p.store(i, to_[i]);
            if (i == kTexSlot) p.texChosen();
        }
        n_ = 0; active_ = false;
        p.redraw();
        return;
    }
    start_ = start;
    len_ = (double)sec * (double)p.sr();
    active_ = true;
    p_ = 0.0f;
}

template <class P> inline void LiveGlide::step(P& p, uint64_t gc)
{
    const double q = gc <= start_ ? 0.0 : (double)(gc - start_) / len_;
    const bool end = q >= 1.0;
    const float s = end ? 1.0f : curve(curve_, (float)q);
    p_ = (float)std::min(1.0, q);
    for (int k = 0; k < n_; ++k)
    {
        const int i = idx_[k];
        if (kind_[i] == 0) continue;
        const float cur = p.norm(i);
        if (cur != last_[i]) { kind_[i] = 0; continue; }   // taken over by a knob / Q-Link / MUTATE
        float n;
        if (end) n = to_[i];
        else if (kind_[i] == 1) n = from_[i] + (to_[i] - from_[i]) * s;
        else if (kind_[i] == 2) n = s >= 0.5f ? to_[i] : from_[i];
        else
        {   // V: the depth to 0, the route switches half-way, then the depth to the target
            const float z = p.normOf(i, 0.0f);
            n = s < 0.5f ? from_[i] + (z - from_[i]) * (2.0f * s) : z + (to_[i] - z) * (2.0f * s - 1.0f);
        }
        if (n != cur)
        {
            p.store(i, n);
            last_[i] = n;
            if (i == kTexSlot) p.texChosen();
        }
    }
    if (end) { active_ = false; n_ = 0; p.redraw(); }
}
