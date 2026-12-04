// NebulaRhythm.h - 1.61 Rhythm: the step gate and tempo ducking on the drone bus, the shared step grid
// (Steps / Step Div / Swing / Human), Euclidean patterns and the Steps mod source.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// One grid for all the rhythm: a step is Step Div long (quarter notes of the MPC tempo), the pattern is
// Steps long (1..16). While the MPC plays, the position is the song position (the same bar = the same
// steps); stopped, it runs on at the tempo from where it was (120 BPM when the host gives none).
// Swing (MPC convention, 50 % = straight .. 75 %): in each pair of steps the second one starts at Swing
// of the pair (66 % = triplet feel). Step k of the song is pattern step k mod Steps.
// Every random decision (Step Chance, Human) is a pure function of (seed, step index): the same bar
// plays the same rhythm after a reload, whatever the block size.
//
// Step Gate (bus gain, like Pulse; before the tape, so delay and reverb ring through the gaps):
//   g = 1 - Amt (1 - L_k w(phase)), L_k = Step k's level (0 when Step Chance skips it, x (1 - 0.35 Human u)),
//   w = Soft: a 12 % swell, then a fade to 15 % by the end of the step / Hard: open for 92 % of the step;
//   one-pole smoothing (Soft 6 ms, Hard 1.5 ms), Amt glides over 20 ms. Off (Amt 0, faded) = idle.
// Duck (bus gain): the drone dips on every Duck Div and comes back: Soft (smooth, 70 % of the beat),
//   Pump (fast, 30 %), Breath (a slow sine-like swell); g = 1 - Depth (1 - r(phase)), 3 ms smoothing.
// Both run per sample only while on; otherwise the caller skips the stage (the 1.60 output bit for bit).
#pragma once

#include "NebulaEvolve.h"
#include <cmath>
#include <cstdint>

namespace nebula {

struct Rhythm
{
    static constexpr int kMaxSteps = 16;

    // Uniform [0, 1) of step k, lane l (seeded by the evolution seed: RE-EVOLVE gives a new feel).
    static float rnd(uint32_t seed, int lane, int64_t k)
    {
        const float x = 0.5f * (EvoLanes::hashRnd(seed, 500 + lane, k) + 1.0f);
        return x < 0.0f ? 0.0f : (x > 0.99999f ? 0.99999f : x);
    }
    // Euclidean pattern: `hits` spread as evenly as possible over `steps`, a hit on step 0 (Bjorklund's
    // distribution by the Bresenham rule), turned by `rot` steps. k = any step of the song.
    static bool euclid(int64_t k, int hits, int steps, int rot)
    {
        if (hits <= 0 || steps <= 0) return false;
        if (hits >= steps) return true;
        int64_t i = (k + (int64_t)rot) % steps;
        if (i < 0) i += steps;
        return ((i * hits) % steps) < hits;
    }
    // Pattern step of song step k.
    static int patStep(int64_t k, int steps)
    {
        int64_t i = k % steps;
        if (i < 0) i += steps;
        return (int)i;
    }
    // Song position p (in steps, unswung) -> swung step index k and the phase inside it (0..1).
    // o = 2 Swing - 1 (0 = straight, 0.5 = Swing 75 %).
    static void swung(double p, double o, int64_t& k, float& ph)
    {
        const double pair = std::floor(p * 0.5);
        const double t = p - 2.0 * pair;
        if (t < 1.0 + o) { k = (int64_t)(2.0 * pair); ph = (float)(t / (1.0 + o)); }
        else { k = (int64_t)(2.0 * pair) + 1; ph = (float)((t - 1.0 - o) / (1.0 - o)); }
        if (ph < 0.0f) ph = 0.0f; else if (ph > 0.99999f) ph = 0.99999f;
    }
    static float smooth01(float x) { x = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); return x * x * (3.0f - 2.0f * x); }

    // ---- settings (readParams(), audio thread) ----
    float lvl[kMaxSteps] = {};
    int steps = 16;
    double swingO = 0.0;           // 2 Swing - 1
    float chance = 1.0f, human = 0.0f;
    uint32_t seed = 0;

    // Level of song step k (Step Chance and Human applied).
    float stepLevel(int64_t k) const
    {
        float L = lvl[patStep(k, steps)];
        if (chance < 1.0f && rnd(seed, 0, k) >= chance) return 0.0f;
        if (human > 0.0f) L *= 1.0f - 0.35f * human * rnd(seed, 1, k);
        return L;
    }

    // ---- Step Gate ----
    void prepare(float sr)
    {
        sr_ = sr;
        smSoft_ = 1.0f - std::exp(-1.0f / (0.006f * sr));
        smHard_ = 1.0f - std::exp(-1.0f / (0.0015f * sr));
        smDuck_ = 1.0f - std::exp(-1.0f / (0.003f * sr));
        amtStep_ = 1.0f / (0.020f * sr);
    }
    void reset() { amt_ = duck_ = 0.0f; g_ = dg_ = 1.0f; lastK_ = INT64_MIN; }

    // Once per block: q0 = position (quarter notes) at the first sample, qps = quarter notes per sample,
    // beats = Step Div, gate 0..1, hard = Step Shape Hard, duck 0..1, duckBeats, duckShape 0..2.
    // Returns false while both are idle (the caller skips the stage).
    bool begin(double q0, double qps, float beats, float gate, bool hard,
               float duck, float duckBeats, int duckShape)
    {
        gateT_ = gate < 0.0f ? 0.0f : (gate > 1.0f ? 1.0f : gate);
        duckT_ = duck < 0.0f ? 0.0f : (duck > 1.0f ? 1.0f : duck);
        gateOn_ = !(amt_ == 0.0f && gateT_ == 0.0f);
        duckOn_ = !(duck_ == 0.0f && duckT_ == 0.0f);
        if (!gateOn_) g_ = 1.0f;
        if (!duckOn_) dg_ = 1.0f;
        if (!gateOn_ && !duckOn_) return false;
        q_ = q0; qps_ = qps;
        beats_ = beats < 0.01f ? 0.01f : beats;
        hard_ = hard;
        duckBeats_ = duckBeats < 0.01f ? 0.01f : duckBeats;
        duckShape_ = duckShape < 0 ? 0 : (duckShape > 2 ? 2 : duckShape);
        return true;
    }

    // Gain of the next sample.
    inline float next()
    {
        float out = 1.0f;
        if (gateOn_)
        {
            if (amt_ != gateT_)
                amt_ = gateT_ > amt_ ? std::fmin(gateT_, amt_ + amtStep_) : std::fmax(gateT_, amt_ - amtStep_);
            int64_t k; float ph;
            swung(q_ / (double)beats_, swingO, k, ph);
            if (k != lastK_) { lastK_ = k; curL_ = stepLevel(k); }
            float w;
            if (hard_) w = ph < 0.92f ? 1.0f : 0.0f;
            else w = smooth01(ph * (1.0f / 0.12f)) * (1.0f - 0.85f * smooth01((ph - 0.12f) * (1.0f / 0.88f)));
            const float t = 1.0f - amt_ * (1.0f - curL_ * w);
            g_ += (hard_ ? smHard_ : smSoft_) * (t - g_);
            out = g_;
        }
        if (duckOn_)
        {
            if (duck_ != duckT_)
                duck_ = duckT_ > duck_ ? std::fmin(duckT_, duck_ + amtStep_) : std::fmax(duckT_, duck_ - amtStep_);
            const double c = q_ / (double)duckBeats_;
            const float p = (float)(c - std::floor(c));
            float r;
            if (duckShape_ == 1) { const float x = p < 0.3f ? p * (1.0f / 0.3f) : 1.0f; r = 1.0f - (1.0f - x) * (1.0f - x); }
            else if (duckShape_ == 2) r = smooth01(p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p);   // low on the beat, full half-way
            else r = smooth01(p * (1.0f / 0.7f));
            const float t = 1.0f - duck_ * (1.0f - r);
            dg_ += smDuck_ * (t - dg_);
            out *= dg_;
        }
        q_ += qps_;
        return out;
    }

private:
    float sr_ = 44100.0f, smSoft_ = 0.01f, smHard_ = 0.02f, smDuck_ = 0.01f, amtStep_ = 0.001f;
    float amt_ = 0.0f, gateT_ = 0.0f, g_ = 1.0f, curL_ = 1.0f;
    float duck_ = 0.0f, duckT_ = 0.0f, dg_ = 1.0f;
    bool gateOn_ = false, duckOn_ = false, hard_ = false;
    int duckShape_ = 0;
    float beats_ = 0.25f, duckBeats_ = 1.0f;
    double q_ = 0.0, qps_ = 0.0;
    int64_t lastK_ = INT64_MIN;
};

} // namespace nebula
