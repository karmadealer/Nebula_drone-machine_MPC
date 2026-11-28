// Nebula - evolution lanes (Phase 2). Pure, deterministic functions: no state, no clocks.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// A lane value is a function of (base seed, variation seed, generation, lane, t, K) only:
//   raw = mix(slow sine orbit, smoothstep-interpolated counter-hash random, randomness)
// The random part uses a counter-based hash (one independent stream per seed and lane,
// indexed by the segment number), so jumping the clock to any t gives the same value as
// arriving there by running: this is what makes Capture/Recall and Orbit exact.
// K > 0 makes the lane periodic over K segments (Orbit).
#pragma once

#include "dsp/math.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nebula {

struct EvoLanes
{
    static constexpr int kLanes = 8;
    static constexpr uint32_t kBaseSeed = 0x4E42554Cu;   // the preset's original trajectory

    // Integer finaliser (public-domain "lowbias32" constants by Chris Wellons).
    static uint32_t mix32(uint32_t x)
    {
        x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
        return x;
    }
    // Uniform in [-1, 1) for (seed, lane, segment k).
    static float hashRnd(uint32_t seed, int lane, int64_t k)
    {
        const uint32_t h = mix32(seed ^ mix32((uint32_t)lane * 0x9E3779B9u
                                              ^ mix32((uint32_t)k ^ mix32((uint32_t)((uint64_t)k >> 32) + 0x632BE5ABu))));
        return (float)(h >> 8) * (2.0f / 16777216.0f) - 1.0f;
    }

    // Per-call settings (macros and seeds).
    uint32_t varSeed = kBaseSeed, gen = 0;
    float variation = 0.5f, varNorm = 1.0f, randomness = 0.5f;

    void setVariation(float v)
    {
        variation = v;
        varNorm = 1.0f / std::sqrt((1.0f - v) * (1.0f - v) + v * v);   // keep the spread of the blend
    }

    // Original path blended with the re-evolved one (only after a RE-EVOLVE).
    float seedRnd(int lane, int64_t k) const
    {
        const float a = hashRnd(kBaseSeed, lane, k);
        if (gen == 0 || variation <= 0.0f) return a;
        const float b = hashRnd(varSeed, lane, k);
        return mpc::dsp::clamp((a + (b - a) * variation) * varNorm, -1.0f, 1.0f);
    }

    // Raw lane value in [-1, 1].
    float raw(int l, double t, int K) const
    {
        static const double kP[kLanes] = {3.7, 5.3, 4.1, 6.7, 7.9, 4.9, 3.3, 5.9};     // sine periods (segments)
        static const double kOff[kLanes] = {0.0, 0.13, 0.37, 0.61, 0.29, 0.83, 0.47, 0.71};
        const double kf = std::floor(t);
        const int64_t k = (int64_t)kf;
        const float f = (float)(t - kf);
        const float s = f * f * (3.0f - 2.0f * f);
        int64_t k0 = k, k1 = k + 1;
        if (K > 0) { k0 = ((k0 % K) + K) % K; k1 = ((k1 % K) + K) % K; }
        const float r0 = seedRnd(l, k0), r1 = seedRnd(l, k1);
        const float rv = r0 + (r1 - r0) * s;
        double ph;
        if (K > 0) { const double cyc = std::max(1.0, std::round((double)K / kP[l])); ph = t / (double)K * cyc + kOff[l]; }
        else ph = t / kP[l] + kOff[l];
        const float sv = mpc::dsp::fastSin01((float)(ph - std::floor(ph)));
        return mpc::dsp::clamp(sv + (rv - sv) * randomness, -1.0f, 1.0f);
    }

    // Next variation seed after a RE-EVOLVE press.
    static uint32_t nextSeed(uint32_t seed, uint32_t gen)
    {
        uint32_t s = mix32(seed ^ (gen * 0x9E3779B9u) ^ 0x5BD1E995u);
        if (s == kBaseSeed) s ^= 1u;
        return s;
    }
};

} // namespace nebula
