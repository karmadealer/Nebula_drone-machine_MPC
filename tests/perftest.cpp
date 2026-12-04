// 1.49 performance phase: the new code paths against the 1.48 DLL, bit for bit, plus the CPU Guard's
// parameter rules and the CPU of the paths 1.49 made cheaper.
//   (1) High with Tape Drive jumps (ramped blocks run TapeHi per sample, the others 128 at a time),
//       Pulse in front of the tape, random block sizes, stereo and mono output (R == L).
//   (2) the multimode filter side by side: FLT Init at 8 voices x Unison 7, Flt Mode LP / BP / HP /
//       Notch / Comb (the comb runs per voice: the run switches paths), Flt2 Mode, Route, Flt FM moved
//       while playing (crossfades), random blocks, stereo and mono.
//   (3) the shimmer: SHM Init with Rev Mode Classic / Lush, Shim Mode Normal / Reverse / Swell / Both,
//       Shim Blend, Shim Intvl moved while playing, Normal / High, random blocks.
//   (4) CPU Guard On but never over its budget (the manual's worst case, Guard 25 %): = 1.48.
//   (5) CPU Guard: id 290 (1.62: later parameters follow it), Off by default, choice and value texts, kept on a program change,
//       a 1.48 project loads with Guard Off and sounds as in 1.48, a 1.49 project keeps it.
//   (6) CPU new / 1.48 of FLT Init (U7 x 8), SHM Undertow, Start Here High, worst case High (best of 5,
//       interleaved; BENCH_CPU=<n> pins the run): printed, and no case may be slower than 1.04 x.
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/perftest.cpp -o <tmp>/perftest.exe
// Run:   perftest.exe <new nebula.dll> <1.48 reference dll>   (~1 min)
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
typedef AEffect* (*MainFn)(audioMasterCallback);
static const int BMAX = 512;
static int fails = 0;
#define CHECK(c, ...) do { printf((c) ? "PASS  " : "FAIL  "); printf(__VA_ARGS__); printf("\n"); if (!(c)) ++fails; } while (0)

struct Rng { uint32_t s; explicit Rng(uint32_t x) : s(x) {} uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; } };

struct Inst
{
    AEffect* e;
    explicit Inst(MainFn m)
    {
        e = m(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
        e->dispatcher(e, effSetBlockSize, 0, BMAX, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    int P(const char* name, bool must = true)
    {
        for (int i = 0; i < e->numParams; ++i)
        {
            char buf[256] = {};
            e->dispatcher(e, effGetParamName, i, 0, buf, 0);
            if (!std::strcmp(buf, name)) return i;
        }
        if (must) { printf("parameter %s not found\n", name); std::exit(2); }
        return -1;
    }
    int prog(const char* name)
    {
        for (int p = 0; p < e->numPrograms; ++p)
        {
            char b[256] = {};
            e->dispatcher(e, effGetProgramNameIndexed, p, 0, b, 0);
            if (!std::strcmp(b, name)) return p;
        }
        printf("program %s not found\n", name); std::exit(2);
    }
    void program(const char* name) { e->dispatcher(e, effSetProgram, 0, prog(name), nullptr, 0); }
    void set(const char* n, float v) { e->setParameter(e, P(n), v); }
    // Choice index -> normalised value (the list length found from the value texts, as bench.cpp).
    float choiceNorm(int i, int k)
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
    void choice(const char* n, int k) { const int i = P(n); e->setParameter(e, i, choiceNorm(i, k)); }
    std::string display(int i) { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    void note(int n, int v)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)(v > 0 ? 0x90 : 0x80); m.midiData[1] = (char)n; m.midiData[2] = (char)v;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    // n frames in blocks of `blk` (or random 1..512 when blk = 0), appended to out (L, R interleaved).
    void render(std::vector<float>& out, int frames, int blk, Rng& rng, bool mono)
    {
        float l[BMAX], r[BMAX];
        for (int done = 0; done < frames; )
        {
            int b = blk > 0 ? blk : 1 + (int)(rng.next() % BMAX);
            if (b > frames - done) b = frames - done;
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            float* o[2] = {l, mono ? l : r}; float* in[2] = {nullptr, nullptr};
            e->processReplacing(e, in, o, b);
            for (int i = 0; i < b; ++i) { out.push_back(l[i]); out.push_back(mono ? l[i] : r[i]); }
            done += b;
        }
    }
};

// A scenario: setup(), then `steps` events (event k at k x stepFrames), random blocks between them.
typedef void (*SetupFn)(Inst&);
typedef void (*StepFn)(Inst&, int k);

static std::vector<float> run(MainFn m, SetupFn setup, StepFn step, int steps, int stepFrames, bool mono, uint32_t seed)
{
    Inst in(m);
    setup(in);
    Rng rng(seed);
    std::vector<float> out;
    out.reserve((size_t)steps * (size_t)stepFrames * 2);
    for (int k = 0; k < steps; ++k)
    {
        if (step) step(in, k);
        in.render(out, stepFrames, 0, rng, mono);
    }
    return out;
}

static void compare(const char* what, MainFn a, MainFn b, SetupFn setup, StepFn step, int steps, int stepFrames, bool mono)
{
    const std::vector<float> x = run(a, setup, step, steps, stepFrames, mono, 0x1234567u);
    const std::vector<float> y = run(b, setup, step, steps, stepFrames, mono, 0x1234567u);
    size_t diff = 0; double peak = 0.0;
    for (size_t i = 0; i < x.size() && i < y.size(); ++i)
    {
        uint32_t u, v; std::memcpy(&u, &x[i], 4); std::memcpy(&v, &y[i], 4);
        if (u != v) ++diff;
        peak = std::max(peak, (double)std::fabs(x[i]));
    }
    CHECK(x.size() == y.size() && diff == 0 && peak > 1.0e-3, "%-44s %s (%zu samples differ, peak %.3f)", what, mono ? "mono  " : "stereo", diff, peak);
}

static const int kChord8[8] = {36, 43, 48, 52, 55, 60, 64, 67};

// (1) High + Drive jumps + Pulse
static void setupHigh(Inst& in)
{
    in.program("Start Here");
    in.choice("Quality", 2);
    in.set("Pulse", 0.6f); in.choice("Pulse Shape", 1);
    for (int i = 0; i < 4; ++i) in.note(kChord8[i + 2], 100);
}
static void stepHigh(Inst& in, int k)
{
    static const float d[6] = {0.15f, 0.8f, 0.1f, 1.0f, 0.12f, 0.5f};   // jumps > 0.05: ramped blocks
    in.set("Tape Drive", d[k % 6]);
    if (k == 9) in.choice("Quality", 1);    // out of High (crossfade) and back
    if (k == 12) in.choice("Quality", 2);
}
// (2) multimode filter
static void setupFlt(Inst& in)
{
    in.program("FLT Init");
    in.set("Voices", 1.0f); in.set("Unison", 1.0f);
    for (int n : kChord8) in.note(n, 105);
}
static void stepFlt(Inst& in, int k)
{
    static const int m1[10] = {1, 2, 3, 0, 4, 1, 3, 2, 4, 0};   // 4 = Comb (per voice)
    in.choice("Flt Mode", m1[k % 10]);
    in.choice("Flt2 Mode", (k * 3) % 5);
    in.choice("Flt Route", (k / 2) % 2);
    in.set("Flt FM", (k % 3) * 0.4f);
    in.set("Cutoff", 0.3f + 0.05f * (float)(k % 7));
    if (k == 7) in.note(kChord8[0], 0);   // a voice releases mid-run
}
// (3) shimmer
static void setupShm(Inst& in)
{
    in.program("SHM Init");
    in.set("Shimmer", 0.8f);
    for (int i = 0; i < 3; ++i) in.note(kChord8[i + 2], 100);
}
static void stepShm(Inst& in, int k)
{
    in.choice("Shim Mode", k % 4);
    in.set("Shim Blend", (float)((k / 2) % 3) * 0.5f);
    in.choice("Rev Mode", (k / 4) % 2);
    in.choice("Shim Intvl", (k / 3) % 4);
    in.choice("Quality", (k / 5) % 2 ? 2 : 1);
    if (k % 6 == 5) { in.note(kChord8[5], 90); }   // Swell re-triggers
}
// (4) worst case with the guard On (25 %)
static bool g_guard = false;
static void setupWorst(Inst& in)
{
    in.program("Start Here");
    in.set("Voices", 1.0f); in.set("Unison", 1.0f);
    in.set("Drone Voices", 1.0f); in.set("Chord Level", 1.0f);
    in.choice("Rev Mode", 1);   // Lush by index (1.66: Vast appended)
    in.set("Shimmer", 0.8f); in.set("Bloom", 1.0f);
    in.set("Tape Drive", 0.6f); in.set("Ensemble", 0.6f); in.set("Dly Mix", 0.4f);
    in.set("Memory", 0.6f); in.set("Dream", 0.6f);
    in.set("Gravity", 1.0f); in.set("CONSTELL", 1.0f); in.set("Star Density", 1.0f); in.set("Star Level", 0.8f);
    in.choice("Quality", 2);
    if (g_guard && in.P("CPU Guard", false) >= 0) in.choice("CPU Guard", 3);   // the 1.48 DLL has no guard
    for (int n : kChord8) in.note(n, 110);
    in.set("FLYBY", 1.0f);
}

static double timeCase(MainFn m, SetupFn setup)
{
    Inst in(m);
    setup(in);
    Rng rng(7);
    std::vector<float> out; out.reserve(44100 * 2 * 9);
    in.render(out, 44100, 128, rng, false);
    out.clear();
    const auto t0 = std::chrono::steady_clock::now();
    in.render(out, 44100 * 8, 128, rng, false);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}
static void setupUndertow(Inst& in) { in.program("SHM Undertow"); for (int i = 0; i < 3; ++i) in.note(kChord8[i + 2], 100); }
static void setupStartHigh(Inst& in) { in.program("Start Here"); in.choice("Quality", 2); for (int i = 0; i < 3; ++i) in.note(kChord8[i + 2], 100); }

int main(int argc, char** argv)
{
    if (argc < 3) { printf("usage: perftest <new nebula.dll> <1.48 reference dll>\n"); return 2; }
    MainFn nw = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    MainFn rf = (MainFn)GetProcAddress(LoadLibraryA(argv[2]), "VSTPluginMain");
    if (!nw || !rf) { printf("cannot load the DLLs\n"); return 2; }
    if (const char* cpu = std::getenv("BENCH_CPU"))
    {
        SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << std::atoi(cpu));
        SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    }

    printf("-- (1)-(3) new paths = 1.48 bit for bit\n");
    for (bool mono : {false, true})
    {
        compare("High, Drive jumps, Pulse", nw, rf, setupHigh, stepHigh, 16, 16000, mono);
        compare("multimode filter (8 voices x U7, comb too)", nw, rf, setupFlt, stepFlt, 24, 11025, mono);
    }
    compare("shimmer Classic / Lush x modes x Blend", nw, rf, setupShm, stepShm, 24, 22050, false);

    printf("-- (4) CPU Guard On, never over budget\n");
    g_guard = true;
    {
        Inst probe(nw);
        const int g = probe.P("CPU Guard");
        compare("worst case High, CPU Guard 25 %", nw, rf, setupWorst, nullptr, 8, 22050, false);
        // after that run the guard has not thinned: the value text is the idle one
        setupWorst(probe);
        std::vector<float> o; Rng rng(3);
        probe.render(o, 44100 * 3, 128, rng, false);
        CHECK(probe.display(g) == "25 %: thins early", "value text after 3 s of the worst case: \"%s\" (not thinning)", probe.display(g).c_str());
    }
    g_guard = false;

    printf("-- (5) CPU Guard parameter\n");
    {
        Inst a(nw);
        const int g = a.P("CPU Guard");
        CHECK(g == 290, "CPU Guard keeps its id 290 (appended in 1.49; later parameters follow it) (%d of %d)", g, a.e->numParams);
        CHECK(a.e->getParameter(a.e, g) == 0.0f && a.display(g) == "Off: never thins", "default Off (\"%s\")", a.display(g).c_str());
        const char* want[4] = {"Off: never thins", "60 %: thins late", "40 %: thins", "25 %: thins early"};
        bool ok = true;
        for (int k = 0; k < 4; ++k) { a.e->setParameter(a.e, g, (float)k / 3.0f); ok = ok && a.display(g) == want[k]; }
        CHECK(ok, "value texts Off / 60 %% / 40 %% / 25 %% (\"%s\")", a.display(g).c_str());
        a.e->setParameter(a.e, g, 1.0f / 3.0f);
        a.program("FLT Comb Cathedral");
        CHECK(a.display(g) == "60 %: thins late", "a program change keeps it (\"%s\")", a.display(g).c_str());
        // a 1.49 project keeps it
        void* chunk = nullptr;
        const VstIntPtr len = a.e->dispatcher(a.e, effGetChunk, 0, 0, &chunk, 0);
        std::vector<uint8_t> c149((uint8_t*)chunk, (uint8_t*)chunk + len);
        Inst b(nw);
        b.e->dispatcher(b.e, effSetChunk, 0, (VstIntPtr)c149.size(), c149.data(), 0);
        CHECK(b.display(g) == "60 %: thins late", "a 1.49 project keeps it (\"%s\")", b.display(g).c_str());
    }
    {
        // a 1.48 project (program, moved knobs, held chord) into an instance that had Guard 40 %
        Inst r(rf);
        r.program("SHM Undertow"); r.set("Cutoff", 0.4f); r.set("Tape Drive", 0.5f);
        void* chunk = nullptr;
        const VstIntPtr len = r.e->dispatcher(r.e, effGetChunk, 0, 0, &chunk, 0);
        std::vector<uint8_t> c148((uint8_t*)chunk, (uint8_t*)chunk + len);
        Inst n(nw), r2(rf);
        const int g = n.P("CPU Guard");
        n.choice("CPU Guard", 2);
        n.e->dispatcher(n.e, effSetChunk, 0, (VstIntPtr)c148.size(), c148.data(), 0);
        r2.e->dispatcher(r2.e, effSetChunk, 0, (VstIntPtr)c148.size(), c148.data(), 0);
        for (Inst* p : {&n, &r2}) for (int i = 0; i < 3; ++i) p->note(kChord8[i + 2], 100);
        std::vector<float> x, y; Rng q1(5), q2(5);
        n.render(x, 44100 * 4, 0, q1, false); r2.render(y, 44100 * 4, 0, q2, false);
        // (the loaded state is applied by the audio thread, so this is read after the render)
        CHECK(n.e->getParameter(n.e, g) == 0.0f, "a 1.48 project loads with CPU Guard Off (\"%s\")", n.display(g).c_str());
        CHECK(x == y, "... and sounds as in 1.48 (4 s, random blocks)");
    }

    printf("-- (6) CPU new / 1.48 (best of 5, interleaved)\n");
    struct C { const char* name; SetupFn s; } cs[] = {{"FLT Init U7 x 8", setupFlt}, {"SHM Undertow", setupUndertow},
                                                      {"Start Here High", setupStartHigh}, {"worst case High", setupWorst}};
    for (auto& c : cs)
    {
        double ta = 1e9, tb = 1e9;
        for (int r = 0; r < 5; ++r) { tb = std::min(tb, timeCase(rf, c.s)); ta = std::min(ta, timeCase(nw, c.s)); }
        const double ratio = ta / tb;
        CHECK(ratio < 1.04, "%-18s 1.48 %5.2f %%  1.49 %5.2f %%  x%.3f", c.name, 100.0 * tb / 8.0, 100.0 * ta / 8.0, ratio);
    }
    printf("RESULT %s (%d failed)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
