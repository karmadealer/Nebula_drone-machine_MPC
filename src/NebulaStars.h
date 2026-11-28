// Nebula - Constellation voice (Phase 6). Deterministic step decisions + a tiny FM bell voice.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Constellation plays sparse, slow notes inside Nebula (the MPC host discards plugin MIDI out,
// so the "stars" are an internal voice mixed into the drone before the FX chain).
// Every decision of a step (fire or not, which note, velocity, pan) is a pure function of
// (seed, step index k): the step clock alone decides what plays, so CAPTURE / RECALL, Orbit
// and a reloaded project reproduce the same sequence. The voice is a two-operator phase-
// modulation sine (modulator at 3x the carrier, harmonic so it stays in tune): low Tone = a
// soft sine pluck, high Tone = a glassy bell. The modulation index decays faster than the
// amplitude, so every note starts bright and fades into a pure tone.
#pragma once

#include "dsp/math.h"
#include "NebulaEvolve.h"
#include <cmath>
#include <cstdint>

namespace nebula {

struct Stars
{
    static constexpr int kPool = 6;     // voice slots (kLive sounding + stolen ones fading out)
    static constexpr int kLive = 4;     // notes that may ring at once
    static constexpr int kMaxCand = 64; // candidate notes of one step (4 octaves + 1 note max)
    static constexpr float kEnd = 1.0e-4f;   // a note ends below -80 dB

    // Random numbers of step k in [0, 1): u[0] fire, u[1], u[2] note, u[3] velocity, u[4] pan.
    static void step(uint32_t seed, int64_t k, float u[5])
    {
        for (int i = 0; i < 5; ++i)
        {
            const float r = EvoLanes::hashRnd(seed, 40 + i, k);   // [-1, 1]
            float x = 0.5f * (r + 1.0f);
            u[i] = x < 0.0f ? 0.0f : (x > 0.99999f ? 0.99999f : x);
        }
    }

    // Seed of the constellation for an evolution seed (RE-EVOLVE gives a new sky).
    static uint32_t seed(uint32_t varSeed) { return EvoLanes::mix32(varSeed ^ 0x53544152u); }

    struct Voice
    {
        bool on = false, dying = false;
        float phC = 0.0f, phM = 0.0f;       // carrier / modulator phase (cycles)
        float hz = 440.0f, inc = 0.0f;      // pitch at the trigger, current carrier increment
        float amp = 0.0f, atkStep = 0.0f, dec = 1.0f;
        int atkLeft = 0;
        float idx = 0.0f, idxDec = 1.0f;    // modulation index (cycles) and its decay
        float gL = 0.0f, gR = 0.0f;         // velocity x pan gains
    };

    // Sine of 2*pi*p, p in [0, 1) (same refined parabola as NebulaFx sin01, ~0.1 % error).
    static inline float sine(float p)
    {
        const float x = 1.0f - 2.0f * p;
        float y = 4.0f * x * (1.0f - std::fabs(x));
        return 0.225f * (y * std::fabs(y) - y) + y;
    }

    // One sample of one voice; returns the mono sample (before pan) and advances the state.
    static inline float tick(Voice& v)
    {
        float p = v.phC + v.idx * sine(v.phM);
        p -= (float)(int)p;
        if (p < 0.0f) p += 1.0f;
        const float s = sine(p) * v.amp;
        v.phC += v.inc; if (v.phC >= 1.0f) v.phC -= 1.0f;
        v.phM += 3.0f * v.inc; while (v.phM >= 1.0f) v.phM -= 1.0f;
        v.idx *= v.idxDec;
        if (v.atkLeft > 0) { v.amp += v.atkStep; --v.atkLeft; }
        else if (v.amp >= kEnd) v.amp *= v.dec;
        else
        {
            // Below -80 dB: a short linear fade to exactly zero (no step at the very end).
            v.amp -= kEnd * (1.0f / 256.0f);
            if (v.amp <= 0.0f) { v.on = false; v.dying = false; v.amp = 0.0f; }
        }
        return s;
    }
};

} // namespace nebula
