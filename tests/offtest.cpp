// 1.22.2 CPU harness: (A) Colour / Grain / Strings switched off cost nothing per sample,
// (B) tails that die away (reverb, Classic / Spectral freeze, resonators, strings, grain) keep the
// CPU flat and produce no subnormal numbers, with and without the framework's flush-to-zero.
// Compiles Nebula.cpp into this program (private members opened for inspection) and drives it
// through the VST2 ABI like the MPC (processReplacing: FTZ / DAZ set by the framework). Section B
// renders each tail a second time calling Nebula::process() directly with FTZ / DAZ cleared,
// to show where the code depends on the framework's flush (x86: a subnormal costs ~100 cycles).
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/offtest.cpp -o <tmp>/offtest.exe
// Run:   offtest.exe [a|b]     (BENCH_CPU=<n> pins it to one logical CPU; ~2 min)
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "mpc_vst2_abi.h"
#define private public
#define protected public
#include "Nebula.cpp"
#undef private
#undef protected

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }

static const double SR = 44100.0;
static const int B = 128;
static int fails = 0;
#define CHECK(c, ...) do { printf((c) ? "PASS  " : "FAIL  "); printf(__VA_ARGS__); printf("\n"); if (!(c)) ++fails; } while (0)

static bool subnormal(float x) { return x != 0.0f && std::fabs(x) < 1.17549435e-38f; }

struct Inst
{
    AEffect* e;
    Nebula* n;
    explicit Inst()
    {
        e = VSTPluginMain(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)SR);
        e->dispatcher(e, effSetBlockSize, 0, B, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
        n = static_cast<Nebula*>(static_cast<mpc::Plugin*>(e->object));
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
    void set(const char* name, float v) { e->setParameter(e, P(name), v); }
    void midi(unsigned char s, unsigned char d1, unsigned char d2)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)s; m.midiData[1] = (char)d1; m.midiData[2] = (char)d2;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    void chordOn() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 64, 100); }
    void chordOff() { midi(0x80, 48, 0); midi(0x80, 55, 0); midi(0x80, 64, 0); }
    // Like the MPC: processReplacing (the framework sets FTZ / DAZ around process()).
    // Returns seconds spent; peak / subnormal count of the output accumulate.
    double render(int frames, float* peak = nullptr, int* subs = nullptr)
    {
        float l[B], r[B]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        double t = 0.0;
        for (int done = 0; done < frames; done += B)
        {
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            const auto t0 = std::chrono::steady_clock::now();
            e->processReplacing(e, in, out, B);
            t += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            for (int i = 0; i < B; ++i)
            {
                if (peak) *peak = std::max(*peak, std::max(std::fabs(l[i]), std::fabs(r[i])));
                if (subs) *subs += (int)subnormal(l[i]) + (int)subnormal(r[i]);
            }
        }
        return t;
    }
    // Nebula::process() called directly with FTZ / DAZ cleared (no MIDI: tails only).
    double renderNoFtz(int frames, float* peak, int* subs)
    {
        float l[B], r[B]; float* out[2] = {l, r};
        mpc::ProcessContext ctx;
        ctx.outputs = out; ctx.numOutputs = 2; ctx.numFrames = B; ctx.sampleRate = SR;
        uint32_t csr; __asm__ __volatile__("stmxcsr %0" : "=m"(csr));
        const uint32_t off = csr & ~0x8040u;
        __asm__ __volatile__("ldmxcsr %0" : : "m"(off));
        double t = 0.0;
        for (int done = 0; done < frames; done += B)
        {
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            const auto t0 = std::chrono::steady_clock::now();
            n->process(ctx);
            t += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            for (int i = 0; i < B; ++i)
            {
                *peak = std::max(*peak, std::max(std::fabs(l[i]), std::fabs(r[i])));
                *subs += (int)subnormal(l[i]) + (int)subnormal(r[i]);
            }
        }
        __asm__ __volatile__("ldmxcsr %0" : : "m"(csr));
        return t;
    }
};

static const int kSec = (int)SR / B * B;   // one second in whole blocks

// ---------------------------------------------------------------------------------------------
// A: a stage switched on, then off, costs what it cost before it was ever on.
struct Stage { const char* name; const char* p1; const char* p2; int which; };

static bool runs(Nebula* n, int which)
{
    return which == 0 ? n->layers_.colour().needsRun() : which == 1 ? n->layers_.grain().needsRun() : n->layers_.strings().needsRun();
}

static void sectionA()
{
    printf("\n== A: Colour / Grain / Strings off = no work per sample\n");
    const Stage st[3] = {{"Colour", "Formant Mix", "Reso Mix", 0}, {"Grain", "Grain Mix", nullptr, 1}, {"Strings", "Str Mix", nullptr, 2}};
    for (const Stage& s : st)
    {
        // Init never touched vs Init with the stage on for 4 s and off again (long decays).
        double tOff = 1e9, tNever = 1e9, tOn = 1e9;
        double offAfter = -1.0;
        bool neverRan = true;
        for (int rep = 0; rep < 5; ++rep)
        {
            Inst a, b, c;
            for (Inst* x : {&a, &b, &c}) { x->e->dispatcher(x->e, effSetProgram, 0, 0, nullptr, 0); x->set("HOLD", 0.0f); x->chordOn(); }
            if (s.which == 0) { a.set("Reso Decay", 1.0f); c.set("Reso Decay", 1.0f); }
            if (s.which == 2) { a.set("Str Decay", 1.0f); c.set("Str Decay", 1.0f); }
            a.set(s.p1, 1.0f); if (s.p2) a.set(s.p2, 1.0f);
            c.set(s.p1, 1.0f); if (s.p2) c.set(s.p2, 1.0f);
            a.render(4 * kSec); b.render(4 * kSec); c.render(4 * kSec);
            a.set(s.p1, 0.0f); if (s.p2) a.set(s.p2, 0.0f);
            int blocks = 0;
            while (runs(a.n, s.which) && blocks < 10 * kSec / B) { a.render(B); ++blocks; }
            if (rep == 0) offAfter = (double)blocks * B / SR;
            const int rest = 4 * kSec - blocks * B;
            a.render(rest); b.render(4 * kSec); c.render(4 * kSec);
            neverRan = neverRan && !runs(b.n, s.which);
            // 8 s timed, interleaved by second so machine noise hits all three alike.
            double ta = 0.0, tb = 0.0, tc = 0.0;
            for (int k = 0; k < 8; ++k) { ta += a.render(kSec); tb += b.render(kSec); tc += c.render(kSec); }
            tOff = std::min(tOff, ta); tNever = std::min(tNever, tb); tOn = std::min(tOn, tc);
            if (runs(a.n, s.which)) { CHECK(false, "%s still runs after the timed 8 s", s.name); break; }
        }
        CHECK(offAfter >= 0.0 && offAfter < 0.5, "%s stops running %.3f s after its mix goes to 0 (mix ramp)", s.name, offAfter);
        CHECK(neverRan, "%s never runs at mix 0", s.name);
        printf("      CPU (%% of real time, best of 5, 8 s): never on %.3f %%, on %.3f %%, on then off %.3f %% (off / never = %.3f)\n",
               100.0 * tNever / 8.0, 100.0 * tOn / 8.0, 100.0 * tOff / 8.0, tOff / tNever);
        CHECK(tOff / tNever < 1.04, "%s switched off costs what it cost before it was on (ratio %.3f < 1.04)", s.name, tOff / tNever);
    }
}

// ---------------------------------------------------------------------------------------------
// B: dying tails.
struct Tail { const char* name; int prog; void (*setup)(Inst&); void (*atRelease)(Inst&); };

static void tailCase(const Tail& tc, bool ftz, double& firstCpu, double& lastCpu, double& maxCpu, int& subs, float& endPeak, double& silentAt)
{
    Inst in;
    in.e->dispatcher(in.e, effSetProgram, 0, tc.prog, nullptr, 0);
    in.set("HOLD", 0.0f);
    if (tc.setup) tc.setup(in);
    in.chordOn();
    in.render(3 * kSec);
    in.chordOff();
    if (tc.atRelease) tc.atRelease(in);
    const int secs = 150;
    std::vector<double> cpu;
    subs = 0; silentAt = -1.0;
    for (int s = 0; s < secs; ++s)
    {
        float pk = 0.0f;
        const double t = ftz ? in.render(kSec, &pk, &subs) : in.renderNoFtz(kSec, &pk, &subs);
        cpu.push_back(t);
        if (pk == 0.0f && silentAt < 0.0) silentAt = s;
        if (pk != 0.0f) silentAt = -1.0;
        endPeak = pk;
    }
    // Windows of 10 s (median of their 1 s values): the first after release, the last, the maximum.
    auto win = [&](int a) { std::vector<double> v(cpu.begin() + a, cpu.begin() + a + 10); std::sort(v.begin(), v.end()); return v[5]; };
    firstCpu = win(10); lastCpu = win(secs - 10);
    maxCpu = 0.0;
    for (int a = 10; a + 10 <= secs; a += 10) maxCpu = std::max(maxCpu, win(a));
}

static void sectionB()
{
    printf("\n== B: dying tails (3 s chord, release, 150 s; CPU = median of 1 s windows per 10 s, %% of real time)\n");
    const Tail tails[] = {
        {"Init reverb", 0, nullptr, nullptr},
        {"Rev Size / Mix 100, Shimmer", 0, [](Inst& i) { i.set("Rev Size", 1.0f); i.set("Rev Mix", 1.0f); i.set("Shimmer", 0.8f); }, nullptr},
        {"Lush reverb", 0, [](Inst& i) { i.set("Rev Mode", 0.5f);   /* Lush (1.66) */ i.set("Rev Size", 1.0f); }, nullptr},
        {"Freeze Classic, released", 0, [](Inst& i) { i.set("Rev Mix", 1.0f); i.set("Freeze", 1.0f); }, [](Inst& i) { i.render(5 * kSec); i.set("Freeze", 0.0f); }},
        {"Freeze Spectral, released", 0, [](Inst& i) { i.set("Freeze Mode", 1.0f); i.set("Rev Mix", 1.0f); i.set("Freeze", 1.0f); }, [](Inst& i) { i.render(5 * kSec); i.set("Freeze", 0.0f); }},
        {"Colour Reso 12 s + Formant", 0, [](Inst& i) { i.set("Reso Mix", 1.0f); i.set("Reso Decay", 1.0f); i.set("Formant Mix", 1.0f); }, nullptr},
        {"Strings 30 s", 0, [](Inst& i) { i.set("Str Mix", 1.0f); i.set("Str Decay", 1.0f); }, nullptr},
        {"Grain Mix 100", 0, [](Inst& i) { i.set("Grain Mix", 1.0f); }, nullptr},
        {"Delay fb, Ensemble, Tape", 0, [](Inst& i) { i.set("Dly Mix", 0.6f); i.set("Dly Feedbk", 0.9f); i.set("Ensemble", 0.8f); i.set("Tape Drive", 0.6f); }, nullptr},
        {"Prog 25 (heaviest)", 25, nullptr, nullptr},
        {"Prog 45 SYM Glass Harp", 45, nullptr, nullptr},
    };
    printf("%-30s %-6s %8s %8s %8s %8s %10s %9s\n", "case", "FTZ", "10-20 s", "140-150", "max win", "max/first", "subnormal", "silent at");
    for (const Tail& t : tails)
        for (int ftz = 1; ftz >= 0; --ftz)
        {
            double f, l, m, sil; int subs; float pk;
            tailCase(t, ftz != 0, f, l, m, subs, pk, sil);
            printf("%-30s %-6s %7.3f%% %7.3f%% %7.3f%% %8.2f %10d %8.0fs%s\n", t.name, ftz ? "on" : "OFF",
                   100.0 * f * SR / kSec, 100.0 * l * SR / kSec, 100.0 * m * SR / kSec, m / f, subs, sil,
                   sil < 0.0 ? " (still sounding)" : "");
            fflush(stdout);
            if (ftz) CHECK(m / f < 1.5 && subs == 0, "%s: FTZ on (the MPC case): CPU flat (max 10 s window / first %.2f < 1.5), no subnormal output", t.name, m / f);
        }
}

int main(int argc, char** argv)
{
    if (const char* cpu = std::getenv("BENCH_CPU"))
    {
        SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << std::atoi(cpu));
        SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    }
    const char* only = argc > 1 ? argv[1] : "";
    if (!std::strcmp(only, "") || !std::strcmp(only, "a")) sectionA();
    if (!std::strcmp(only, "") || !std::strcmp(only, "b")) sectionB();
    printf("\nRESULT %s (%d failure%s)\n", fails ? "FAIL" : "PASS", fails, fails == 1 ? "" : "s");
    return fails ? 1 : 0;
}
