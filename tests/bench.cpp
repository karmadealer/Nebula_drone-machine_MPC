// 1.12.2 CPU bench: Init, programs 21 / 25 / 39 (heaviest in 1.9 / 1.12.2 / 1.12.1) and the
// manual (docs/MANUAL.md) worst case, in Eco / Normal / High. 3-note chord (worst case: 8 notes), 1 s settling, then 8 s timed at block 128,
// best of N (default 5). Prints % of one desktop core (% of real time) per instance.
// BENCH_PROGS=all (every program + worst case) or a list such as -1,0,25.
// Optional 3rd argument: a second DLL to time interleaved with the first (A/B on the same run).
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/bench.cpp -o <tmp>/bench.exe
// Run:   bench.exe <nebula.dll> [reps] [other.dll]
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cmath>
#include "mpc_vst2_abi.h"

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
typedef AEffect* (*MainFn)(audioMasterCallback);
static const int B = 128;


// 1.19: choice lists can grow (Nebula 1.19 mod destinations 11 -> 18), which moves every index's
// normalised value. choiceNorm() finds the list length from the value texts (the smallest
// normalised value that shows index 1 is 0.5 / (n - 1)) so a harness can drive any DLL by index.
static float choiceNorm(AEffect* e, int i, int k)
{
    const float keep = e->getParameter(e, i);
    char a[256] = {};
    e->setParameter(e, i, 0.0f); e->dispatcher(e, effGetParamDisplay, i, 0, a, 0);
    float lo = 0.0f, hi = 1.0f;
    for (int it = 0; it < 40; ++it)
    {
        const float m = 0.5f * (lo + hi);
        char b[256] = {};
        e->setParameter(e, i, m); e->dispatcher(e, effGetParamDisplay, i, 0, b, 0);
        if (!std::strcmp(a, b)) lo = m; else hi = m;
    }
    e->setParameter(e, i, keep);
    const int n = 1 + (int)std::lround(0.5 / (double)hi);
    return (float)k / (float)(n - 1);
}

struct Inst
{
    AEffect* e;
    explicit Inst(MainFn m)
    {
        e = m(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
        e->dispatcher(e, effSetBlockSize, 0, B, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    }
    ~Inst() { e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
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
    void note(unsigned char n, unsigned char v)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)0x90; m.midiData[1] = (char)n; m.midiData[2] = (char)v;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    double run(int frames)
    {
        float l[B], r[B]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        volatile float sink = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (int done = 0; done < frames; done += B)
        {
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            e->processReplacing(e, in, out, B);
            sink = sink + l[0];
        }
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    }
};

static const float kQ[3] = {0.0f, 0.5f, 1.0f};

static void setup(Inst& in, int kind, int q)
{
    if (kind >= 0)
    {
        in.e->dispatcher(in.e, effSetProgram, 0, kind, nullptr, 0);
        in.set("Quality", kQ[q]);
        in.note(48, 100); in.note(55, 100); in.note(64, 100);
        return;
    }
    in.e->dispatcher(in.e, effSetProgram, 0, 0, nullptr, 0);
    in.set("Voices", 1.0f); in.set("Unison", 1.0f);
    in.set("Drone Voices", 1.0f); in.set("Chord Level", 1.0f);
    { const int i = in.P("Rev Mode"); in.e->setParameter(in.e, i, choiceNorm(in.e, i, 1)); }   // Lush by index (1.66: Vast appended)
    in.set("Shimmer", 0.8f); in.set("Bloom", 1.0f);
    in.set("Tape Drive", 0.6f); in.set("Ensemble", 0.6f); in.set("Dly Mix", 0.4f);
    in.set("Memory", 0.6f); in.set("Dream", 0.6f);
    for (int s = 1; s <= 8; ++s)
    {
        char n[32];
        std::snprintf(n, sizeof n, "Mod%d Src", s);   in.set(n, (float)(s % 4 + 1) / 8.0f);
        std::snprintf(n, sizeof n, "Mod%d Dest", s);  { const int i = in.P(n); in.e->setParameter(in.e, i, choiceNorm(in.e, i, s)); }
        std::snprintf(n, sizeof n, "Mod%d Depth", s); in.set(n, 0.85f);
    }
    in.set("Gravity", 1.0f);
    in.set("CONSTELL", 1.0f); in.set("Star Density", 1.0f); in.set("Star Level", 0.8f);
    in.set("Star Sync", 0.0f); in.set("Star Rate", 0.0f);
    in.set("Quality", kQ[q]);
    const unsigned char notes[8] = {36, 43, 48, 52, 55, 60, 64, 67};
    for (unsigned char n : notes) in.note(n, 110);
    in.set("FLYBY", 1.0f);
}

static double timeIt(MainFn m, int kind, int q)
{
    Inst in(m);
    setup(in, kind, q);
    in.run(44100);
    return in.run(44100 * 8);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: bench <nebula.dll> [reps] [other.dll]\n"); return 2; }
    MainFn a = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    MainFn b = argc > 3 ? (MainFn)GetProcAddress(LoadLibraryA(argv[3]), "VSTPluginMain") : nullptr;
    const int reps = argc > 2 ? std::atoi(argv[2]) : 5;
    // 1.20.1: BENCH_CPU=<n> pins the bench to logical CPU n (hybrid desktop CPUs: a thread that
    // moves between performance and efficiency cores makes timings jump by 30 % or more).
    if (const char* cpu = std::getenv("BENCH_CPU"))
    {
        SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << std::atoi(cpu));
        SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    }
    const char* qn[3] = {"Eco", "Normal", "High"};
    // 1.20.1: BENCH_PROGS=all times every factory program + the worst case (Phase 29 table);
    // BENCH_PROGS=-1,0,25 times a list (-1 = worst case). Default: Init, 21, 25, 39, worst case.
    std::vector<int> kinds = {0, 21, 25, 39, -1};
    if (const char* env = std::getenv("BENCH_PROGS"))
    {
        kinds.clear();
        if (!std::strcmp(env, "all"))
        {
            AEffect* e = a(host);
            for (int p = 0; p < e->numPrograms; ++p) kinds.push_back(p);
            kinds.push_back(-1);
        }
        else
            for (const char* c = env; *c; )
            {
                char* end = nullptr;
                const long v = std::strtol(c, &end, 10);
                if (end == c) break;
                kinds.push_back((int)v);
                c = (*end == ',') ? end + 1 : end;
            }
    }
    printf("%-12s %-7s %9s%s\n", "case", "quality", b ? "A %" : "%", b ? "       B %    B/A" : "");
    for (size_t k = 0; k < kinds.size(); ++k)
        for (int q : {1, 0, 2})
        {
            char kn[32];
            if (kinds[k] < 0) std::snprintf(kn, sizeof kn, "Worst case");
            else if (kinds[k] == 0) std::snprintf(kn, sizeof kn, "Init");
            else std::snprintf(kn, sizeof kn, "Prog %d", kinds[k]);
            double ta = 1e9, tb = 1e9;
            for (int r = 0; r < reps; ++r)
            {
                ta = std::min(ta, timeIt(a, kinds[k], q));
                if (b) tb = std::min(tb, timeIt(b, kinds[k], q));
            }
            if (b) printf("%-12s %-7s %8.2f %%  %8.2f %%  %5.3f\n", kn, qn[q], 100.0 * ta / 8.0, 100.0 * tb / 8.0, tb / ta);
            else printf("%-12s %-7s %8.2f %%\n", kn, qn[q], 100.0 * ta / 8.0);
            fflush(stdout);
        }
    return 0;
}
