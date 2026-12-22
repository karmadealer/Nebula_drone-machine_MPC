// 1.49 shimmer micro-bench: the ShimmerReverb of a previous version (REFHDR) against the working tree's
// (NEWHDR), sample for sample: Classic / Lush x plain / Blend / Reverse / Reverse + Blend / Swell, with Blend
// and Shim Mode switched off and on again during the 20 s (the fades), Swell re-triggered every second.
// 1.82 (the reverb works on runs): also Vast, Lush in and out, Freeze, Rev Size and Pre-delay on the move, Pre-delay
// 0 and runs of changing length; the reference may be a per-sample reverb (process()) or a run one (run()).
// Every case must be bit-identical; the time of each prints as % of real time (best of 3).
// Build (REFHDR = the reverb's header in a reference worktree, e.g. git worktree add -f <tmp>/ref 1bf45cd:
// NebulaFx.h up to 1.81, NebulaReverb.h since 1.82):
//   zig c++ -O2 -std=c++17 -Iframework '-DREFHDR="<tmp>/ref/src/NebulaFx.h"'
//       '-DNEWHDR="<abs path>/plugins/Nebula/src/NebulaReverb.h"' plugins/Nebula/tests/shimbench.cpp -o <tmp>/shimbench.exe
//   (absolute header paths; not -I. at the repository root: its VERSION file shadows <version>)
// Run: shimbench.exe   (BENCH_CPU=<n> pins it; ~1 min)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <windows.h>
#define nebula nebula_ref
#include REFHDR
#undef nebula
#undef NEBULA_FX_H
#undef NEBULA_REVERB_H
#undef NEBULA_SIMD_H
#undef NEBULA_SIMD
#include NEWHDR

struct C { const char* name; int lush, ci; float blend; int mode; int kind; };
enum Kind { kPlain = 0, kVast, kVastEco, kSwitch, kFreeze, kMove, kPre0, kOdd };   // what else happens (C::kind)

// n samples with no settings in between: the per-sample reverb of 1.20.1 .. 1.81, or the runs of 1.82.
template <class R>
static auto wet(R& r, const float* x, const float* y, float* l, float* rr, int n, int) -> decltype(r.run(x, y, l, rr, n)) { r.run(x, y, l, rr, n); }
template <class R>
static void wet(R& r, const float* x, const float* y, float* l, float* rr, int n, long)
{
    r.beginRun(n);
    for (int k = 0; k < n; ++k) r.process(x[k], y[k], l[k], rr[k]);
}

template <class R>
static double run(R& r, const C& c, const float* in, float* out, int N)
{
    r.prepare(44100.0, c.kind == kVast || c.kind == kVastEco || c.kind == kSwitch);
    static float y[128], l[128], rr[128];
    uint32_t len = 1;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; )
    {
        if ((i & 127) == 0)
        {
            const float t = (float)i / (float)N;
            const int part = (int)(t * 10.0f);
            const bool lush = c.kind == kSwitch ? (part & 1) != 0 : c.lush != 0;
            r.setLush(lush, c.kind == kSwitch ? part % 4 : 1);
            if (c.kind == kVast || c.kind == kVastEco) r.setVast(part != 5);
            if (c.kind == kSwitch) r.setVast(part % 3 == 1);
            r.setShimmerExt(c.ci, (i > N / 3 && i < 2 * N / 3) ? 0.0f : c.blend, (i > N / 2 && i < 3 * N / 4) ? 0 : c.mode);
            const float w = 0.5f + 0.5f * std::sin(t * 60.0f);
            const float size = c.kind == kMove ? w : (c.kind == kPre0 ? 0.0f : 0.7f), pre = c.kind == kPre0 ? 0.0f : (c.kind == kMove ? 200.0f * w : 30.0f);
            r.set(size, pre, 0.3f, c.kind == kPre0 ? 0.0f : 0.6f, 0.8f, c.kind == kFreeze && part >= 3 && part < 7 ? 1.0f : 0.0f);
            if ((i % 44100) == 0) r.swellTrigger();
        }
        int n = 128 - (i & 127);
        if (c.kind == kOdd) { len = len * 1103515245u + 12345u; n = std::min(n, 1 + (int)((len >> 16) % 90u)); }
        n = std::min(n, N - i);
        for (int k = 0; k < n; ++k) y[k] = 0.9f * in[i + k];
        wet(r, in + i, y, l, rr, n, 0);
        for (int k = 0; k < n; ++k) { out[2 * (i + k)] = l[k]; out[2 * (i + k) + 1] = rr[k]; }
        i += n;
    }
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

int main()
{
    if (const char* cpu = std::getenv("BENCH_CPU")) { SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << std::atoi(cpu)); SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS); }
    const int N = 44100 * 20;
    static float in[44100 * 20], a[2 * 44100 * 20], b[2 * 44100 * 20];
#if defined(__x86_64__)
    __builtin_ia32_ldmxcsr(__builtin_ia32_stmxcsr() | 0x8040);   // flush denormals, as the framework does around process()
#endif
    mpc::dsp::Xorshift32 rng; rng.reseed(12345u);
    for (int i = 0; i < N; ++i) in[i] = (i < N / 8 || (i % 20000) < 3000) ? 0.3f * rng.nextBipolar() : 0.0f;
    const C cs[] = {
        {"Classic plain", 0, 0, 0.0f, 0, kPlain}, {"Classic Blend", 0, 1, 0.5f, 0, kPlain}, {"Classic Reverse", 0, 0, 0.0f, 1, kPlain},
        {"Classic Rev+Blend", 0, 2, 0.4f, 3, kPlain}, {"Lush plain", 1, 0, 0.0f, 0, kPlain}, {"Lush Blend", 1, 0, 0.5f, 0, kPlain},
        {"Lush Reverse", 1, 0, 0.0f, 1, kPlain}, {"Lush Rev+Blend", 1, 0, 0.35f, 3, kPlain}, {"Classic Swell", 0, 3, 0.0f, 2, kPlain},
        {"Lush Swell", 1, 0, 0.3f, 2, kPlain}, {"Vast", 1, 0, 0.0f, 0, kVast}, {"Vast Eco", 0, 0, 0.0f, 0, kVastEco},
        {"Modes switched", 0, 0, 0.3f, 1, kSwitch}, {"Lush Freeze", 1, 0, 0.0f, 0, kFreeze}, {"Classic Freeze", 0, 0, 0.0f, 0, kFreeze},
        {"Lush on the move", 1, 0, 0.0f, 0, kMove}, {"Classic on the move", 0, 0, 0.0f, 0, kMove}, {"Lush Pre 0 Size 0", 1, 0, 0.0f, 0, kPre0},
        {"Classic Pre 0", 0, 0, 0.0f, 0, kPre0}, {"Lush odd runs", 1, 0, 0.4f, 3, kOdd}, {"Classic odd runs", 0, 0, 0.4f, 1, kOdd}};
    bool ok = true;
    for (auto& c : cs)
    {
        double ta = 1e9, tb = 1e9;
        for (int rep = 0; rep < 3; ++rep)
        {
            static nebula_ref::ShimmerReverb ra; static nebula::ShimmerReverb rb;
            if (rep == 0) { ra = nebula_ref::ShimmerReverb(); rb = nebula::ShimmerReverb(); }
            ta = std::min(ta, run(ra, c, in, a, N));
            tb = std::min(tb, run(rb, c, in, b, N));
        }
        int at = -1;
        for (int i = 0; i < 2 * N && at < 0; ++i) if (std::memcmp(a + i, b + i, sizeof(float))) at = i;
        ok = ok && at < 0;
        printf("%-20s ref %6.3f %%  new %6.3f %%  new/ref %.3f  %s", c.name, 100.0 * ta / 20.0, 100.0 * tb / 20.0, tb / ta, at < 0 ? "bit-identical\n" : "DIFFERENT");
        if (at >= 0) printf(" from sample %d (%g / %g)\n", at / 2, a[at], b[at]);
    }
    printf("RESULT %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
