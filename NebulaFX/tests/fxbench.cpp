// fxbench.cpp - Nebula FX CPU bench (Phase 17): every factory program and an all-max worst case
// (Lush, Shimmer / Bloom / Ens / Dly / Wow / Drive 100) in Eco / Normal / High. Input: 220 Hz
// sine + noise bursts (as fxregress). 1 s settling, then 8 s timed at block 128, best of N
// (default 5). Prints % of one desktop core (% of real time) per instance; Live III A55 core
// ~ x15-25. With a second DLL it times both interleaved (same run) and prints B / A.
//   zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/NebulaFX/tests/fxbench.cpp -o <tmp>/fxbench.exe
//   fxbench.exe <nebulafx.dll> [reps] [other.dll]       (the two DLLs need different file names)
// Environment FXBENCH_PROGS=-1,0,20 limits the run to those programs (-1 = worst case).
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "mpc_vst2_abi.h"

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
typedef AEffect* (*MainFn)(audioMasterCallback);
static const int B = 128, SR = 44100;
static std::vector<float> gInL, gInR;   // 9 s of input

struct Inst
{
    AEffect* e;
    explicit Inst(MainFn m)
    {
        e = m(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)SR);
        e->dispatcher(e, effSetBlockSize, 0, B, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    int P(const char* name)
    {
        for (int i = 0; i < e->numParams; ++i)
        {
            char buf[256] = {};
            e->dispatcher(e, effGetParamName, i, 0, buf, 0);
            if (!std::strcmp(buf, name)) return i;
        }
        printf("parameter %s not found\n", name); std::exit(2);
    }
    void set(const char* n, float v) { e->setParameter(e, P(n), v); }
    // Processes frames [from, from + count) of the input; returns seconds.
    double run(int from, int count)
    {
        static float l[B], r[B];
        float* io[2] = {l, r};
        volatile float sink = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (int p = from; p < from + count; p += B)
        {
            std::memcpy(l, gInL.data() + p, sizeof l); std::memcpy(r, gInR.data() + p, sizeof r);
            e->processReplacing(e, io, io, B);
            sink = sink + l[0];
        }
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    }
};

static const float kQ[3] = {0.0f, 0.5f, 1.0f};

static double timeIt(MainFn m, int prog, int q)
{
    Inst in(m);
    if (prog >= 0) in.e->dispatcher(in.e, effSetProgram, 0, prog, nullptr, 0);
    else
    {
        in.e->dispatcher(in.e, effSetProgram, 0, 0, nullptr, 0);
        in.set("Rev Mode", 1.0f); in.set("Shimmer", 1.0f); in.set("Bloom", 1.0f); in.set("Size", 1.0f);
        in.set("Ens Mix", 1.0f); in.set("Dly Mix", 1.0f); in.set("Wow", 1.0f); in.set("Tape Drive", 1.0f);
        in.set("Evo Depth", 1.0f);
    }
    in.set("Quality", kQ[q]);
    in.run(0, SR);
    return in.run(SR, 8 * SR);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: fxbench <nebulafx.dll> [reps] [other.dll]\n"); return 2; }
    MainFn a = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    MainFn b = argc > 3 ? (MainFn)GetProcAddress(LoadLibraryA(argv[3]), "VSTPluginMain") : nullptr;
    if (!a || (argc > 3 && !b)) { printf("cannot load the DLLs\n"); return 2; }
    const int reps = argc > 2 ? std::atoi(argv[2]) : 5;
    // FX 1.7.1: BENCH_CPU=<n> pins to logical CPU n (hybrid desktop CPUs: moving between performance
    // and efficiency cores makes timings jump).
    if (const char* cpu = std::getenv("BENCH_CPU"))
    {
        SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << std::atoi(cpu));
        SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    }

    const int n = 9 * SR + B;
    gInL.resize((size_t)n); gInR.resize((size_t)n);
    uint32_t s = 4242;
    for (int i = 0; i < n; ++i)
    {
        s = s * 1664525u + 1013904223u; const float x = (float)(s >> 8) * (2.0f / 16777216.0f) - 1.0f;
        s = s * 1664525u + 1013904223u; const float y = (float)(s >> 8) * (2.0f / 16777216.0f) - 1.0f;
        const bool burst = (i % (2 * SR)) < SR / 2;
        const float sine = 0.25f * std::sin(6.2831853f * 220.0f * (float)i / SR);
        gInL[(size_t)i] = sine + (burst ? 0.3f * x : 0.0f);
        gInR[(size_t)i] = 0.9f * sine + (burst ? 0.3f * y : 0.0f);
    }

    AEffect* probe = a(host);
    const int progs = probe->numPrograms;
    std::vector<std::vector<char>> names((size_t)progs, std::vector<char>(64, 0));
    probe->dispatcher(probe, effOpen, 0, 0, nullptr, 0);
    for (int p = 0; p < progs; ++p)
    {
        probe->dispatcher(probe, effSetProgram, 0, p, nullptr, 0);
        probe->dispatcher(probe, effGetProgramName, 0, 0, names[(size_t)p].data(), 0);
    }
    probe->dispatcher(probe, effClose, 0, 0, nullptr, 0);

    const char* qn[3] = {"Eco", "Normal", "High"};
    double sumA[3] = {}, sumB[3] = {}, maxA[3] = {}, maxB[3] = {};
    int counted = 0;
    printf("%-24s", "program");
    for (int q = 0; q < 3; ++q) printf(b ? " %6s A   B   B/A " : " %8s", qn[q]);
    printf("\n");
    const char* only = std::getenv("FXBENCH_PROGS");
    for (int p = -1; p < progs; ++p)
    {
        if (only)
        {
            bool want = false;
            for (const char* c = only; *c; )
            {
                char* end; const long v = std::strtol(c, &end, 10);
                if (end == c) break;
                if (v == p) want = true;
                c = *end ? end + 1 : end;
            }
            if (!want) continue;
        }
        printf("%-24s", p < 0 ? "Worst case (all max)" : names[(size_t)p].data());
        if (p >= 0) ++counted;
        for (int q = 0; q < 3; ++q)
        {
            double ta = 1e9, tb = 1e9;
            for (int r = 0; r < reps; ++r)
            {
                ta = std::min(ta, timeIt(a, p, q));
                if (b) tb = std::min(tb, timeIt(b, p, q));
            }
            const double pa = 100.0 * ta / 8.0, pb = 100.0 * tb / 8.0;
            if (p >= 0) { sumA[q] += pa; sumB[q] += pb; maxA[q] = std::max(maxA[q], pa); maxB[q] = std::max(maxB[q], pb); }
            if (b) printf("  %5.2f %5.2f %5.3f", pa, pb, pb / pa);
            else printf(" %7.2f%%", pa);
            fflush(stdout);
        }
        printf("\n");
    }
    if (counted == 0) return 0;
    printf("%-24s", "mean of programs");
    for (int q = 0; q < 3; ++q) { if (b) printf("  %5.2f %5.2f %5.3f", sumA[q] / counted, sumB[q] / counted, sumB[q] / sumA[q]); else printf(" %7.2f%%", sumA[q] / counted); }
    printf("\n%-24s", "max of programs");
    for (int q = 0; q < 3; ++q) { if (b) printf("  %5.2f %5.2f %5.3f", maxA[q], maxB[q], maxB[q] / maxA[q]); else printf(" %7.2f%%", maxA[q]); }
    printf("\n");
    return 0;
}
