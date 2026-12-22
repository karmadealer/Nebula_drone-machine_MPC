// NebulaSimd.h - 4-lane helpers for the voice render (1.22.2, CPU; same output bit for bit).
// Original code by KD for Nebula.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Uses the compiler's generic vector types (GCC / Clang vector extensions): on arm64 and (1.82) on
// arm32 (Cortex-A17, clang only) they become NEON instructions (one 128-bit register = 4 floats),
// on the x86-64 desktop test build SSE. Any other target uses the scalar fallback, which does what
// the 1.22.1 code did. Define NEBULA_SCALAR to force the fallback anywhere (A/B tests; on arm32 it
// also gives back the 1.81 code path).
//
// Bit-exactness: every lane runs the same IEEE operations, in the same order, as the scalar code
// it replaces (add, compare, subtract, multiply; a * b + c written the same way, so a compiler
// that fuses it into one FMA instruction does so in both versions). FTZ is set around process()
// on every CPU (framework), so the scalar and vector units treat tiny values alike.

#ifndef NEBULA_SIMD_H
#define NEBULA_SIMD_H

#include <cstring>

#if !defined(NEBULA_SCALAR) && (defined(__aarch64__) || defined(__x86_64__)) && (defined(__clang__) || defined(__GNUC__))
#define NEBULA_SIMD 1
#elif !defined(NEBULA_SCALAR) && defined(__arm__) && defined(__ARM_NEON) && defined(__clang__)
#define NEBULA_SIMD 1
#else
#define NEBULA_SIMD 0
#endif

// Loops over a run of samples: "NEBULA_VEC for (...)". arm64 and x86-64 vectorise them unasked. On arm32 clang leaves float
// loops scalar unless told, because NEON there always flushes denormals to zero; so does the scalar unit while
// process() runs (FPSCR.FZ, set by the framework), so both give the same values. Empty elsewhere (NEBULA_VEC_HINTS
// with -fno-vectorize -fno-slp-vectorize on the desktop: what arm32 vectorises, to measure it; tests/README.md).
#if defined(NEBULA_VEC_HINTS) || (!defined(NEBULA_SCALAR) && defined(__arm__) && defined(__ARM_NEON) && defined(__clang__))
#define NEBULA_VEC _Pragma("clang loop vectorize(enable)")
#else
#define NEBULA_VEC
#endif

namespace nebula {

#if NEBULA_SIMD
typedef float F4 __attribute__((vector_size(16)));

inline F4 f4load(const float* p) { F4 v; std::memcpy(&v, p, sizeof v); return v; }
inline void f4store(float* p, F4 v) { std::memcpy(p, &v, sizeof v); }
inline F4 f4splat(float x) { return F4{x, x, x, x}; }

// a[j] = rows of a 4 x 4 block (row = sample, lane = oscillator) -> a[j] = lane j over the 4 samples.
inline void f4transpose(F4& a0, F4& a1, F4& a2, F4& a3)
{
    const F4 t0 = __builtin_shufflevector(a0, a1, 0, 4, 1, 5);   // a0.0 a1.0 a0.1 a1.1
    const F4 t1 = __builtin_shufflevector(a2, a3, 0, 4, 1, 5);   // a2.0 a3.0 a2.1 a3.1
    const F4 t2 = __builtin_shufflevector(a0, a1, 2, 6, 3, 7);   // a0.2 a1.2 a0.3 a1.3
    const F4 t3 = __builtin_shufflevector(a2, a3, 2, 6, 3, 7);   // a2.2 a3.2 a2.3 a3.3
    a0 = __builtin_shufflevector(t0, t1, 0, 1, 4, 5);
    a1 = __builtin_shufflevector(t0, t1, 2, 3, 6, 7);
    a2 = __builtin_shufflevector(t2, t3, 0, 1, 4, 5);
    a3 = __builtin_shufflevector(t2, t3, 2, 3, 6, 7);
}

// 1.49: |x| per lane (clears the sign bit, as fabs does).
typedef int I4 __attribute__((vector_size(16)));
inline F4 f4abs(F4 x) { return (F4)((I4)x & 0x7FFFFFFF); }

// 1.49: sin01() (NebulaFx.h) per lane: the same operations in the same order.
inline F4 f4sin01(F4 p)
{
    p = p >= 1.0f ? p - 1.0f : p;
    const F4 x = 1.0f - 2.0f * p;
    F4 y = 4.0f * x * (1.0f - f4abs(x));
    y = 0.225f * (y * f4abs(y) - y) + y;
    return y;
}

// 1.65: par01() (NebulaFx.h, Sub Shape Parabola) per lane: f4sin01() without its refinement step.
inline F4 f4par01(F4 p)
{
    p = p >= 1.0f ? p - 1.0f : p;
    const F4 x = 1.0f - 2.0f * p;
    return 4.0f * x * (1.0f - f4abs(x));
}

// One step of a phase accumulator in [0, 1): p += d; if (p >= 1) p -= 1 (per lane).
inline F4 f4phaseStep(F4 p, F4 d)
{
    p = p + d;
    return p >= 1.0f ? p - 1.0f : p;
}
#endif

constexpr int kPhaseRunMax = 32;   // the most samples phaseRun() takes at once
#if NEBULA_SIMD
// G vector registers (4 * G oscillators) side by side: G independent add -> compare -> subtract
// chains, so the core overlaps them (one chain alone waits on its own latency every step).
// Lanes beyond m write to a pad row (n <= kPhaseRunMax).
template <int G>
inline void phaseRunG(float* const* ph, const float* inc, float* const* out, int m, int n)
{
    alignas(16) float pp[4 * G], dd[4 * G];
    float pad[kPhaseRunMax];
    float* o[4 * G];
    for (int j = 0; j < 4 * G; ++j)
    {
        const bool on = j < m;
        pp[j] = on ? *ph[j] : 0.0f; dd[j] = on ? inc[j] : 0.0f; o[j] = on ? out[j] : pad;
    }
    F4 p[G], d[G];
    for (int g = 0; g < G; ++g) { p[g] = f4load(pp + 4 * g); d[g] = f4load(dd + 4 * g); }
    int i = 0;
    for (; i + 4 <= n; i += 4)
    {
        F4 s[G][4];
        for (int k = 0; k < 4; ++k)
            for (int g = 0; g < G; ++g) { s[g][k] = p[g]; p[g] = f4phaseStep(p[g], d[g]); }
        for (int g = 0; g < G; ++g)
        {
            f4transpose(s[g][0], s[g][1], s[g][2], s[g][3]);
            for (int k = 0; k < 4; ++k) f4store(o[4 * g + k] + i, s[g][k]);
        }
    }
    for (; i < n; ++i)
    {
        for (int g = 0; g < G; ++g) f4store(pp + 4 * g, p[g]);
        for (int j = 0; j < m; ++j) o[j][i] = pp[j];
        for (int g = 0; g < G; ++g) p[g] = f4phaseStep(p[g], d[g]);
    }
    for (int g = 0; g < G; ++g) f4store(pp + 4 * g, p[g]);
    for (int j = 0; j < m; ++j) *ph[j] = pp[j];
}
#endif

// Phase accumulators of m oscillators side by side, n samples: out[j][i] = phase of oscillator j
// before step i (the value the shape reads), then *ph[j] advances. Exactly the sequence of
//     for (i) { out[j][i] = p; p += d; if (p >= 1.0f) p -= 1.0f; }
// per oscillator (the 1.12.2 / 1.20.1 scalar loops). n <= kPhaseRunMax. Only used where NEBULA_SIMD is set; the
// scalar targets keep their own interleaved loops.
inline void phaseRun(float* const* ph, const float* inc, float* const* out, int m, int n)
{
#if NEBULA_SIMD
    int j = 0;
    for (; m - j > 12; j += 16) phaseRunG<4>(ph + j, inc + j, out + j, m - j < 16 ? m - j : 16, n);
    if (m - j > 8) phaseRunG<3>(ph + j, inc + j, out + j, m - j, n);
    else if (m - j > 4) phaseRunG<2>(ph + j, inc + j, out + j, m - j, n);
    else if (m - j > 0) phaseRunG<1>(ph + j, inc + j, out + j, m - j, n);
#else
    for (int j = 0; j < m; ++j)
    {
        float p = *ph[j];
        const float d = inc[j];
        float* const t = out[j];
        for (int i = 0; i < n; ++i) { t[i] = p; p += d; if (p >= 1.0f) p -= 1.0f; }
        *ph[j] = p;
    }
#endif
}

} // namespace nebula

#endif
