// Nebula - the Chaos and Walk mod sources (Nebula 1.37+, shared with Nebula FX 1.10+).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Original code by KD for Nebula.
//
//   Chaos = the x of a Lorenz attractor (sigma 10, rho 28, beta 8/3; Heun steps of h): smooth, never
//           repeating, bounded (|x| < 20 -> / 19, clamped); a state that ever leaves its bounds (or is
//           not finite) starts again from (-6, -8, 22).
//   Walk  = a random walk reflected at +-1 (steps from a hash of a counter: the counter decides every
//           future step, so CAPTURE / RECALL can replay it), smoothed by a one-pole.
// Moved out of Nebula's sourceTick() in Nebula 1.44 / Nebula FX 1.10: the same arithmetic in the same
// order (Nebula's output with these sources routed is bit for bit the 1.43 one, tests/srccaptest.cpp).
#pragma once

#include <cmath>
#include <cstdint>

namespace nebula {
namespace Sources {

inline uint32_t hash(uint32_t x)   // = Mutator::hash (Nebula)
{
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return x;
}

// steps Heun steps of size h.
inline void lorenz(double& x, double& y, double& z, double h, int steps)
{
    for (int k = 0; k < steps; ++k)
    {
        const double dx = 10.0 * (y - x), dy = x * (28.0 - z) - y, dz = x * y - (8.0 / 3.0) * z;
        const double x1 = x + h * dx, y1 = y + h * dy, z1 = z + h * dz;
        const double ex = 10.0 * (y1 - x1), ey = x1 * (28.0 - z1) - y1, ez = x1 * y1 - (8.0 / 3.0) * z1;
        x += 0.5 * h * (dx + ex); y += 0.5 * h * (dy + ey); z += 0.5 * h * (dz + ez);
    }
    if (!std::isfinite(x) || std::fabs(x) > 100.0 || std::fabs(y) > 100.0 || std::fabs(z) > 200.0)
    { x = -6.0; y = -8.0; z = 22.0; }
}

inline float chaosValue(double x)
{
    const float v = (float)x * (1.0f / 19.0f);
    return v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
}

// One walk step: size step (1.7 sqrt(rate x dt)), smoothing coefficient coef.
inline void walk(float& w, float& s, uint32_t& n, float step, float coef)
{
    const uint32_t h = hash(++n * 0x9E3779B9u ^ 0x57414C4Bu);
    const float u = (float)(h >> 8) * (1.0f / 16777216.0f) * 2.0f - 1.0f;
    w += step * u;
    if (w > 1.0f) w = 2.0f - w;
    if (w < -1.0f) w = -2.0f - w;
    s += coef * (w - s);
}

} // namespace Sources
} // namespace nebula
