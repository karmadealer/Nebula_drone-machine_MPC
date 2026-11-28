// 1.49 shimmer micro-bench: the ShimmerReverb of a previous version (REFHDR) against the working tree's
// (NEWHDR), sample for sample: Classic / Lush x plain / Blend / Reverse / Reverse + Blend / Swell, with Blend
// and Shim Mode switched off and on again during the 20 s (the fades), Swell re-triggered every second.
// Every case must be bit-identical; the time of each prints as % of real time (best of 3).
// Build (REFHDR = NebulaFx.h of a reference worktree, e.g. git worktree add -f <tmp>/ref 90db368):
//   zig c++ -O2 -std=c++17 -Iframework '-DREFHDR="<tmp>/ref/src/NebulaFx.h"'
//       '-DNEWHDR="<abs path>/plugins/Nebula/src/NebulaFx.h"' plugins/Nebula/tests/shimbench.cpp -o <tmp>/shimbench.exe
//   (absolute header paths; not -I. at the repository root: its VERSION file shadows <version>)
// Run: shimbench.exe   (BENCH_CPU=<n> pins it; ~1 min)
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <windows.h>
#define nebula nebula_ref
#include REFHDR
#undef nebula
#undef NEBULA_FX_H
#undef NEBULA_SIMD_H
#undef NEBULA_SIMD
#include NEWHDR

template <class R>
static double run(R& r, int lush, int ci, float blend, int mode, float* out, int N, bool swellHits)
{
    r.prepare(44100.0);
    mpc::dsp::Xorshift32 rng; rng.reseed(12345u);
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i)
    {
        if ((i & 127) == 0)
        {
            r.setLush(lush != 0, 1);
            r.setShimmerExt(ci, (i > N / 3 && i < 2 * N / 3) ? 0.0f : blend, (i > N / 2 && i < 3 * N / 4) ? 0 : mode);
            r.set(0.7f, 30.0f, 0.3f, 0.6f, 0.8f, 0.0f);
            r.beginRun(128);
            if (swellHits && (i % 44100) == 0) r.swellTrigger();
        }
        const float x = (i < N / 8 || (i % 20000) < 3000) ? 0.3f * rng.nextBipolar() : 0.0f;
        float l, rr; r.process(x, 0.9f * x, l, rr);
        out[2 * i] = l; out[2 * i + 1] = rr;
    }
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

int main()
{
    if (const char* cpu = std::getenv("BENCH_CPU")) { SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << std::atoi(cpu)); SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS); }
    const int N = 44100 * 20;
    static float a[2 * 44100 * 20], b[2 * 44100 * 20];
    struct C { const char* name; int lush, ci; float blend; int mode; } cs[] = {
        {"Classic plain", 0, 0, 0.0f, 0}, {"Classic Blend", 0, 1, 0.5f, 0}, {"Classic Reverse", 0, 0, 0.0f, 1},
        {"Classic Rev+Blend", 0, 2, 0.4f, 3}, {"Lush plain", 1, 0, 0.0f, 0}, {"Lush Blend", 1, 0, 0.5f, 0},
        {"Lush Reverse", 1, 0, 0.0f, 1}, {"Lush Rev+Blend", 1, 0, 0.35f, 3}, {"Classic Swell", 0, 3, 0.0f, 2}};
    bool ok = true;
    for (auto& c : cs)
    {
        double ta = 1e9, tb = 1e9;
        for (int rep = 0; rep < 3; ++rep)
        {
            static nebula_ref::ShimmerReverb ra; static nebula::ShimmerReverb rb;
            ta = std::min(ta, run(ra, c.lush, c.ci, c.blend, c.mode, a, N, true));
            tb = std::min(tb, run(rb, c.lush, c.ci, c.blend, c.mode, b, N, true));
        }
        const bool same = !std::memcmp(a, b, sizeof a);
        ok = ok && same;
        printf("%-18s ref %6.2f %%  new %6.2f %%  new/ref %.3f  %s\n", c.name, 100.0 * ta / 20.0, 100.0 * tb / 20.0, tb / ta, same ? "bit-identical" : "DIFFERENT");
    }
    printf("RESULT %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
