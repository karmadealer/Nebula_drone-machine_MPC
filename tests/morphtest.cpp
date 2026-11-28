// morphtest.cpp - Phase 20 Program Morph checks for Nebula 1.14 and Nebula FX 1.3 (one harness,
// both plugins; the mode comes from the DLL, parameters are found by name).
//   zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/morphtest.cpp -o <tmp>/morphtest.exe
//   morphtest.exe <nebula.dll | nebula-fx.dll> [<reference.dll of the previous version>]
// Sections:
//   1 identity   Morph Target (choice = the factory program names) and Morph (0..100 %, default 0)
//                are 164 / 165 (Nebula) / 38 / 39 (FX), Grain follows; a program change keeps both.
//   2 neutral    Morph 0: any Morph Target renders bit-identically to the default target.
//   3 equal      Morph 100 % = selecting the target program (with A's discrete settings, which
//                Morph keeps; routed depths whose route differs are 0): bit-identical expected,
//                pass within 1e-5 of full scale; several program pairs and Quality modes.
//   4 clicks     Morph jumps (a fast Q-Link turn: random value every 0.4-3 s, sometimes 0 / 100)
//                and Morph Target changes while morphing, random blocks 32..512: block-boundary
//                second-difference outliers (soaktest's detector) per case <= 10 + 3 x the
//                expected share, and over all cases <= 1.5 x expected + 5.
//   5 blocks     block-size independence: Morph constant at 60 % - output with blocks 128 vs 37
//                vs 512 differs no more than the two programs alone differ (FX: bit-identical);
//                a Morph sweep sent at multiples of 512 samples with blocks 128 / 64 / 512
//                (FX: bit-identical; Nebula reads every parameter once per block, so its waveforms
//                drift apart during a glide: its RMS envelope must agree within 1 dB or within
//                1.5 x the spread of the same sweep made by hand on the same knobs).
//   6 state      Morph / Target saved with the project: chunk -> two fresh instances (state loaded
//                before resume, as the MPC opens a project) render bit-identically to each other
//                (and differently from the same project at Morph 0), the chunk round-trips byte
//                for byte; with a reference DLL,
//                its chunk (older version) loads Morph 0 into an instance that had Morph 50.
//   7 cpu        the engine's own cost: Morph 50 % vs the same mid-point settings dialled in by
//                hand at Morph 0, heavy program (desktop, % real time, ratio <= 1.10).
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
#include "progmap.h"   // 1.48: programs by their 1.47 numbers

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    return 0;   // no transport: free-running (120 BPM fallback)
}
typedef AEffect* (*MainFn)(audioMasterCallback);
static bool gSynth = false;
static int gFails = 0;
static const double kSr = 44100.0;

static void check(bool ok, const char* what, const char* detail = "")
{
    printf("  [%s] %s %s\n", ok ? "PASS" : "FAIL", what, detail);
    if (!ok) ++gFails;
}

struct Rng
{
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ull + 1) {}
    uint32_t u() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 16); }
    double f() { return (double)u() / 4294967296.0; }
    int i(int lo, int hi) { return lo + (int)(f() * (hi - lo + 1)); }
};

struct Inst
{
    AEffect* e;
    Inst(MainFn m, bool resume = true)
    {
        e = m(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)kSr);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        if (resume) start();
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    void start() { e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0); e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0); }
    // A hard restart (prepare + reset): what the MPC does when a project opens.
    // (The framework prepares again only after a sample-rate / block-size call.)
    void restart()
    {
        e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)kSr);
        start();
    }
    void midi(unsigned char s, unsigned char d1, unsigned char d2)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)s; m.midiData[1] = (char)d1; m.midiData[2] = (char)d2;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, nebProg(e, p), nullptr, 0); }   // 1.48: 1.47 numbers (progmap.h)
    int curProg() { return (int)e->dispatcher(e, effGetProgram, 0, 0, nullptr, 0); }
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
    std::string display(int i) { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr c = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + c);
    }
    void load(std::vector<unsigned char> c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

// ---- parameters (by name) ---------------------------------------------------------------
struct PInfo { std::string name; bool discrete = false; int n = 0; };
static std::vector<PInfo> gP;
static int gMorph = -1, gTgt = -1, gQuality = -1, gNumProg = 0;
static int find(const char* n) { for (size_t i = 0; i < gP.size(); ++i) if (gP[i].name == n) return (int)i; return -1; }
static void scan(Inst& in)
{
    gP.clear();
    for (int i = 0; i < in.e->numParams; ++i)
    {
        PInfo p; char b[256] = {};
        in.e->dispatcher(in.e, effGetParamName, i, 0, b, 0); p.name = b;
        VstParameterProperties pp = {};
        in.e->dispatcher(in.e, effGetParameterProperties, i, 0, &pp, 0);
        const bool sw = (pp.flags & kVstParameterIsSwitch) != 0, step = (pp.flags & kVstParameterUsesIntStep) != 0;
        p.discrete = sw || step;
        p.n = sw ? 2 : (step ? pp.maxInteger - pp.minInteger + 1 : 0);
        gP.push_back(p);
    }
    gMorph = find("Morph"); gTgt = find("Morph Target"); gQuality = find("Quality");
    gNumProg = in.e->numPrograms;
}
static float choiceNorm(int i, int v) { return gP[(size_t)i].n > 1 ? (float)v / (float)(gP[(size_t)i].n - 1) : 0.0f; }
static float morphNorm(double pct) { return (float)(pct / 100.0); }
static const char* kButtons[] = {"CAPTURE", "RECALL", "RE-EVOLVE", "MUTATE", "FLYBY", "RELEASE"};
static bool isButton(int i) { for (const char* b : kButtons) if (gP[(size_t)i].name == b) return true; return false; }

// Routed depths (Nebula): depth parameter -> its route (source / destination) parameters.
struct Route { int amt, r0, r1; };
static std::vector<Route> gRoutes;
static void scanRoutes()
{
    gRoutes.clear();
    char a[64], b[64], c[64];
    for (int s = 1; s <= 8; ++s)
    {
        snprintf(a, sizeof a, "Mod%d Depth", s); snprintf(b, sizeof b, "Mod%d Src", s); snprintf(c, sizeof c, "Mod%d Dest", s);
        if (find(a) >= 0) gRoutes.push_back({find(a), find(b), find(c)});
    }
    for (int r = 1; r <= 2; ++r)
    {
        snprintf(a, sizeof a, "Press Amt %d", r); snprintf(b, sizeof b, "Press Dest %d", r);
        if (find(a) >= 0) gRoutes.push_back({find(a), find(b), -1});
        snprintf(a, sizeof a, "Wheel Amt %d", r); snprintf(b, sizeof b, "Wheel Dest %d", r);
        if (find(a) >= 0) gRoutes.push_back({find(a), find(b), -1});
    }
}

// ---- signals ------------------------------------------------------------------------------
// FX input: a synthetic drum loop (120 BPM) + a little noise, deterministic.
struct Source
{
    double beat = 0.0, ph = 0.0, tK = 1e9, tS = 1e9;
    Rng r{4242};
    void gen(float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float a = (float)(r.f() * 2.0 - 1.0);
            const double prev = beat;
            beat += 2.0 / kSr;
            if (std::floor(beat) != std::floor(prev)) { tK = 0.0; if (((int)std::floor(beat)) & 1) tS = 0.0; }
            ph += (50.0 + 100.0 * std::exp(-tK / 0.03)) / kSr; if (ph > 1.0) ph -= 1.0;
            const float kick = 0.7f * (float)(std::exp(-tK / 0.15) * std::sin(6.283185307 * ph));
            const float snare = (float)std::exp(-tS / 0.1) * 0.3f * a;
            tK += 1.0 / kSr; tS += 1.0 / kSr;
            L[i] = kick + snare + 0.02f * a; R[i] = kick + 0.9f * snare - 0.02f * a;
        }
    }
};

static void notesOn(Inst& in) { if (gSynth) { in.midi(0x90, 36, 90); in.midi(0x90, 48, 100); in.midi(0x90, 52, 90); in.midi(0x90, 55, 95); } }

// Render `seconds`; blocks of `blk` (or random 32..512 if blk == 0); onBlock(t) before each block.
template <class F>
static std::vector<float> render(Inst& in, double seconds, int blk, uint64_t seed, F onBlock, std::vector<int>* starts = nullptr)
{
    const int64_t total = (int64_t)(seconds * kSr);
    std::vector<float> out((size_t)(2 * total));
    std::vector<float> iL(512), iR(512), oL(512), oR(512);
    Source src; Rng r(seed);
    notesOn(in);
    int64_t pos = 0;
    while (pos < total)
    {
        int n = blk > 0 ? blk : r.i(32, 512);
        n = (int)std::min<int64_t>(n, total - pos);
        onBlock(pos);
        if (starts) starts->push_back((int)pos);
        src.gen(iL.data(), iR.data(), n);
        float* ins[2] = {iL.data(), iR.data()};
        float* outs[2] = {oL.data(), oR.data()};
        in.e->processReplacing(in.e, ins, outs, n);
        for (int i = 0; i < n; ++i) { out[(size_t)(2 * (pos + i))] = oL[(size_t)i]; out[(size_t)(2 * (pos + i) + 1)] = oR[(size_t)i]; }
        pos += n;
    }
    return out;
}
static std::vector<float> render(Inst& in, double seconds, int blk = 128) { return render(in, seconds, blk, 1, [](int64_t) {}); }

static double maxDiff(const std::vector<float>& a, const std::vector<float>& b)
{
    double m = 0.0;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) m = std::max(m, (double)std::fabs(a[i] - b[i]));
    return m;
}
static double firstDiff(const std::vector<float>& a, const std::vector<float>& b)
{
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) if (a[i] != b[i]) return (double)(i / 2) / kSr;
    return -1.0;
}
static double peak(const std::vector<float>& a) { double m = 0.0; for (float x : a) m = std::max(m, (double)std::fabs(x)); return m; }
static bool finiteAll(const std::vector<float>& a) { for (float x : a) if (!std::isfinite(x)) return false; return true; }
static double db(double x) { return 20.0 * std::log10(x + 1e-30); }
// Largest level difference (dB) between two renders over 50 ms RMS windows above -60 dBFS.
static double envDiff(const std::vector<float>& a, const std::vector<float>& b)
{
    const size_t w = (size_t)(0.05 * kSr) * 2;
    double m = 0.0;
    for (size_t o = 0; o + w <= a.size() && o + w <= b.size(); o += w)
    {
        double sa = 0.0, sb = 0.0;
        for (size_t i = o; i < o + w; ++i) { sa += (double)a[i] * a[i]; sb += (double)b[i] * b[i]; }
        const double ra = std::sqrt(sa / (double)w), rb = std::sqrt(sb / (double)w);
        if (ra > 1e-3 || rb > 1e-3) m = std::max(m, std::fabs(db(ra) - db(rb)));
    }
    return m;
}

// Configure an instance: program, Quality, Morph Target, Morph %; then a hard restart.
static void setup(Inst& in, int prog, int q, int tgt, double morphPct)
{
    in.prog(prog);
    if (gQuality >= 0) in.set(gQuality, choiceNorm(gQuality, q));
    in.set(gTgt, choiceNorm(gTgt, nebProg(in.e, tgt)));   // 1.48: 1.47 numbers
    in.set(gMorph, morphNorm(morphPct));
    in.restart();
}

// ---- 3: Morph 100 % == the target program --------------------------------------------------
static void equalCase(MainFn m, int a, int b, int q)
{
    Inst x(m), y(m);
    setup(x, a, q, b, 100.0);
    // y = program B with A's discrete settings (Morph keeps them) and Morph 0.
    y.prog(b);
    std::vector<float> yv((size_t)y.e->numParams);
    for (int i = 0; i < y.e->numParams; ++i) yv[(size_t)i] = y.get(i);
    for (const Route& r : gRoutes)
    {
        bool same = x.get(r.r0) == yv[(size_t)r.r0] && (r.r1 < 0 || x.get(r.r1) == yv[(size_t)r.r1]);
        if (!same) y.set(r.amt, 0.5f);   // depth 0 % (normalised 0.5 of -100..100)
    }
    for (int i = 0; i < y.e->numParams; ++i)
        if (gP[(size_t)i].discrete && i != gTgt && i != gQuality && !isButton(i)) y.set(i, x.get(i));
    if (gQuality >= 0) y.set(gQuality, choiceNorm(gQuality, q));
    y.set(gMorph, 0.0f);
    y.restart();
    const std::vector<float> ox = render(x, 4.0), oy = render(y, 4.0);
    const double d = maxDiff(ox, oy), p = peak(oy);
    char buf[160];
    snprintf(buf, sizeof buf, "prog %d -> %d q%d: max diff %.3g (%s), peak %.3f", a, b, q, d, d == 0.0 ? "bit-identical" : "float", p);
    check(d <= 1e-5 && p > 1e-3 && finiteAll(ox), "Morph 100 % = target", buf);
}

// ---- 4: clicks --------------------------------------------------------------------------------
struct Clicks { int64_t bOut = 0, bN = 0, out = 0, n = 0; double expect() const { return n ? (double)out * (double)bN / (double)n : 0.0; } };
static Clicks countClicks(const std::vector<float>& o, const std::vector<int>& starts)
{
    Clicks c;
    std::vector<char> isStart(o.size() / 2 + 2, 0);
    for (int s : starts) { isStart[(size_t)s] = 1; isStart[(size_t)s + 1] = 1; }
    for (int ch = 0; ch < 2; ++ch)
    {
        double avg = 1e-6;
        for (size_t t = 2; t < o.size() / 2; ++t)
        {
            const double x = o[2 * t + ch], p1 = o[2 * (t - 1) + ch], p2 = o[2 * (t - 2) + ch];
            const double d2 = x - 2.0 * p1 + p2;
            const bool outl = std::fabs(d2) > 10.0 * std::sqrt(avg) && std::fabs(d2) > 0.005;
            if (t > 4410)
            {
                if (isStart[t]) { c.bOut += outl; c.bN++; } else { c.out += outl; c.n++; }
            }
            avg += (d2 * d2 - avg) * (1.0 / 512.0);
        }
    }
    return c;
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: morphtest <nebula.dll | nebula-fx.dll> [reference.dll]\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    MainFn m = h ? (MainFn)GetProcAddress(h, "VSTPluginMain") : nullptr;
    if (!m) { printf("cannot load %s\n", argv[1]); return 2; }
    {
        Inst in(m);
        gSynth = (in.e->flags & effFlagsIsSynth) != 0;
        scan(in);
    }
    scanRoutes();
    printf("morphtest: %s (%s), %zu params, %d programs\n", argv[1], gSynth ? "Nebula" : "Nebula FX", gP.size(), gNumProg);

    // 1 identity
    printf("1 identity\n");
    {
        const int np = (int)gP.size();
        // Nebula 1.15 appended the Grain params (166-173) after them; FX 1.4 too (40-47).
        check(gSynth ? (gTgt == 164 && gMorph == 165 && np >= 166) : (gTgt == 38 && gMorph == 39 && np >= 40),
              "Morph Target / Morph at 164 / 165 (Nebula) / 38 / 39 (FX); Grain follows");
        check(gTgt >= 0 && gP[(size_t)gTgt].discrete && gP[(size_t)gTgt].n == gNumProg, "Morph Target = one choice per program");
        Inst in(m);
        check(in.get(gMorph) == 0.0f, "Morph default 0 %", in.display(gMorph).c_str());
        bool names = true;
        for (int g = 0; g < gNumProg; ++g)
        {
            char pn[256] = {};
            in.e->dispatcher(in.e, effGetProgramNameIndexed, g, 0, pn, 0);
            in.set(gTgt, choiceNorm(gTgt, g));
            if (in.display(gTgt) != pn) { names = false; printf("    target %d shows '%s', program '%s'\n", g, in.display(gTgt).c_str(), pn); }
        }
        check(names, "Morph Target choices = program names");
        in.set(gTgt, choiceNorm(gTgt, 3)); in.set(gMorph, morphNorm(40.0));
        const float t0 = in.get(gTgt), m0 = in.get(gMorph);
        in.prog(gNumProg - 1); render(in, 0.1); in.prog(1); render(in, 0.1);
        check(in.get(gTgt) == t0 && in.get(gMorph) == m0, "program change keeps Morph and Morph Target");
    }

    // 2 neutral
    printf("2 neutral (Morph 0)\n");
    {
        const int progs[3] = {0, gNumProg / 2, gNumProg - 1};
        for (int p : progs)
        {
            Inst a(m), b(m);
            setup(a, p, 1, 0, 0.0);
            setup(b, p, 1, gNumProg - 1 - (p % 3), 0.0);
            const double d = maxDiff(render(a, 3.0), render(b, 3.0));
            char buf[96]; snprintf(buf, sizeof buf, "prog %d: diff %.3g", p, d);
            check(d == 0.0, "Morph 0 ignores Morph Target", buf);
        }
    }

    // 3 equal
    printf("3 Morph 100 %% = target program\n");
    if (gSynth)
    {
        const int pairs[][3] = {{0, 21, 1}, {21, 0, 1}, {2, 25, 1}, {25, 39, 1}, {31, 33, 1}, {10, 36, 1},
                                {0, 27, 2}, {39, 1, 0}, {28, 5, 1}};
        for (const auto& pr : pairs) if (pr[0] < gNumProg && pr[1] < gNumProg) equalCase(m, pr[0], pr[1], pr[2]);
    }
    else
    {
        const int pairs[][3] = {{0, 9, 1}, {9, 0, 1}, {4, 19, 1}, {15, 20, 1}, {20, 8, 2}, {6, 4, 0}, {12, 16, 1}};
        for (const auto& pr : pairs) if (pr[0] < gNumProg && pr[1] < gNumProg) equalCase(m, pr[0], pr[1], pr[2]);
    }

    // 4 clicks
    printf("4 clicks (Morph jumps, target changes, random blocks)\n");
    {
        const int cases[][2] = {{0, gSynth ? 21 : 9}, {gSynth ? 25 : 20, gSynth ? 31 : 4}, {gSynth ? 39 : 15, 0}, {gSynth ? 10 : 6, gSynth ? 36 : 19}};
        double sumB = 0, sumE = 0;
        for (int ci = 0; ci < 4; ++ci)
        {
            const int a = cases[ci][0], b = cases[ci][1];
            Inst in(m);
            setup(in, a, 1, b, 0.0);
            Rng r(100 + ci);
            double next = 1.0; int jumps = 0, tchg = 0;
            std::vector<int> starts;
            const std::vector<float> o = render(in, 40.0, 0, 7 + ci, [&](int64_t pos)
            {
                const double t = (double)pos / kSr;
                if (t < next) return;
                next = t + 0.4 + 2.6 * r.f();
                const double u = r.f();
                if (u < 0.15) { in.set(gTgt, choiceNorm(gTgt, r.i(0, gNumProg - 1))); ++tchg; }
                const double v = u < 0.3 ? 0.0 : (u < 0.45 ? 100.0 : 100.0 * r.f());
                in.set(gMorph, morphNorm(v)); ++jumps;
            }, &starts);
            const Clicks c = countClicks(o, starts);
            const double e = c.expect();
            sumB += (double)c.bOut; sumE += e;
            char buf[200];
            snprintf(buf, sizeof buf, "prog %d -> %d: %d Morph jumps, %d target changes; boundary outliers %lld vs %.1f expected, peak %.2f",
                     a, b, jumps, tchg, (long long)c.bOut, e, peak(o));
            check(finiteAll(o) && (double)c.bOut <= 10.0 + 3.0 * e && peak(o) <= 1.0, "no clicks", buf);
        }
        char buf[96]; snprintf(buf, sizeof buf, "all cases: %.0f vs %.1f expected", sumB, sumE);
        check(sumB <= 1.5 * sumE + 5.0, "boundary outliers over all cases", buf);
    }

    // 5 blocks
    printf("5 block-size independence\n");
    {
        const int a = gSynth ? 0 : 0, b = gSynth ? 3 : 9;
        auto run = [&](int tgt, double pct, int blk)
        {
            Inst in(m); setup(in, a, 1, tgt, pct);
            if (pct >= 100.0) { in.prog(b); in.set(gMorph, 0.0f); in.restart(); }   // = B alone
            return render(in, 6.0, blk);
        };
        const double dA = maxDiff(run(b, 0.0, 128), run(b, 0.0, 37));
        const double dB = maxDiff(run(b, 100.0, 128), run(b, 100.0, 37));
        const std::vector<float> m128 = run(b, 60.0, 128);
        const double d37 = maxDiff(m128, run(b, 60.0, 37)), d512 = maxDiff(m128, run(b, 60.0, 512));
        char buf[256];
        snprintf(buf, sizeof buf, "Morph 60 %%: 128 vs 37 %.3g, vs 512 %.3g (A alone %.3g, B alone %.3g)", d37, d512, dA, dB);
        check(d37 <= std::max(dA, dB) + 1e-6 && d512 <= std::max(dA, dB) + 1e-6 && (gSynth || (d37 == 0.0 && d512 == 0.0)), "constant Morph", buf);
        // Sweep sent at multiples of 512 samples.
        auto sweep = [&](int blk)
        {
            Inst in(m); setup(in, a, 1, b, 0.0);
            Rng r(55);
            return render(in, 8.0, blk, 1, [&](int64_t pos)
            {
                if (pos % 512 == 0 && (pos / 512) % 40 == 7) in.set(gMorph, morphNorm(100.0 * r.f()));
                if (pos == 512 * 300) in.set(gTgt, choiceNorm(gTgt, gSynth ? 25 : 20));
            });
        };
        const std::vector<float> s128 = sweep(128), s64v = sweep(64), s512v = sweep(512);
        const double s64 = maxDiff(s128, s64v), s512 = maxDiff(s128, s512v), pk = peak(s128);
        snprintf(buf, sizeof buf, "Morph sweep: 128 vs 64 %.3g, vs 512 %.3g (%.1f / %.1f dB re peak %.2f; first difference %.4f / %.4f s)",
                 s64, s512, db(s64 / pk), db(s512 / pk), pk, firstDiff(s128, s64v), firstDiff(s128, s512v));
        if (!gSynth) check(s64 == 0.0 && s512 == 0.0, "Morph sweep", buf);
        else
        {
            // Nebula reads its parameters once per block (every knob, not only Morph) and smooths
            // its macros per block, so during a glide the waveforms drift apart (pitch-like
            // parameters shift phases and beating). The sound must not drift more than when the
            // same knobs are turned by hand: RMS envelope (50 ms windows above -60 dBFS) within
            // 1 dB or within 1.5 x the spread of a "manual morph" (every continuous parameter
            // set to the same point between the two programs, normalised, at the same times).
            printf("    %s (waveforms: informative)\n", buf);
            const double e64 = envDiff(s128, s64v), e512 = envDiff(s128, s512v);
            std::vector<float> nA, nB;
            { Inst t(m); t.prog(a); for (int i = 0; i < t.e->numParams; ++i) nA.push_back(t.get(i));
              t.prog(b); for (int i = 0; i < t.e->numParams; ++i) nB.push_back(t.get(i)); }
            auto knobs = [&](int blk)
            {
                Inst in(m); setup(in, a, 1, b, 0.0);
                Rng r(55);
                return render(in, 8.0, blk, 1, [&](int64_t pos)
                {
                    if (pos % 512 == 0 && (pos / 512) % 40 == 7)
                    {
                        const float v = (float)r.f();
                        for (int i = 1; i < (int)gP.size(); ++i)
                            if (!gP[(size_t)i].discrete && i != gMorph && nA[(size_t)i] != nB[(size_t)i])
                                in.set(i, nA[(size_t)i] + (nB[(size_t)i] - nA[(size_t)i]) * v);
                    }
                });
            };
            const std::vector<float> k128 = knobs(128);
            const double kb = std::max(envDiff(k128, knobs(64)), envDiff(k128, knobs(512)));
            snprintf(buf, sizeof buf, "RMS envelope 128 vs 64 %.2f dB, vs 512 %.2f dB (manual morph: %.2f dB)", e64, e512, kb);
            check(std::max(e64, e512) <= std::max(1.0, 1.5 * kb), "Morph sweep", buf);
        }
    }

    // 6 state
    printf("6 state\n");
    {
        Inst x(m);
        setup(x, gSynth ? 7 : 5, 1, gSynth ? 21 : 12, 37.0);
        render(x, 1.0);
        const std::vector<unsigned char> c = x.chunk();
        Inst z1(m, false), z2(m, false);
        z1.load(c); z1.start(); z2.load(c); z2.start();
        check(z1.get(gMorph) == x.get(gMorph) && z1.get(gTgt) == x.get(gTgt), "Morph / Morph Target restored",
              (z1.display(gMorph) + " / " + z1.display(gTgt)).c_str());
        check(z1.chunk() == c, "chunk round-trips byte for byte");
        // z3: the same project with Morph put back to 0 after loading: must sound different.
        Inst z3(m, false); z3.load(c); z3.set(gMorph, 0.0f); z3.start();
        const std::vector<float> o1 = render(z1, 5.0), o2 = render(z2, 5.0), o3 = render(z3, 5.0);
        char buf[120]; snprintf(buf, sizeof buf, "z1 vs z2 %.3g; vs the same project at Morph 0 %.3g", maxDiff(o1, o2), maxDiff(o1, o3));
        check(maxDiff(o1, o2) == 0.0 && maxDiff(o1, o3) > 1e-3, "reloaded project renders identically, morphed", buf);
        if (argc > 2)
        {
            HMODULE hr = LoadLibraryA(argv[2]);
            MainFn mr = hr ? (MainFn)GetProcAddress(hr, "VSTPluginMain") : nullptr;
            if (!mr) check(false, "reference DLL loads", argv[2]);
            else
            {
                std::vector<unsigned char> old;
                { Inst r(mr); r.prog(gSynth ? 7 : 5); render(r, 0.5); old = r.chunk(); }
                Inst y(m);
                y.set(gTgt, choiceNorm(gTgt, 4)); y.set(gMorph, morphNorm(50.0));
                y.load(old); render(y, 0.2);
                Inst w(m, false); w.load(old); w.start();
                snprintf(buf, sizeof buf, "running instance Morph %s, fresh instance Morph %s", y.display(gMorph).c_str(), w.display(gMorph).c_str());
                check(y.get(gMorph) == 0.0f && w.get(gMorph) == 0.0f && y.get(gTgt) == 0.0f, "older project loads Morph 0", buf);
                // and sounds as with the reference build
                Inst r2(mr, false); r2.load(old); r2.start();
                const double d = maxDiff(render(w, 3.0), render(r2, 3.0));
                snprintf(buf, sizeof buf, "diff %.3g", d);
                check(d == 0.0, "older project sounds as with the previous version", buf);
            }
        }
    }

    // 7 cpu
    printf("7 cpu\n");
    {
        // The engine's own cost: Morph 50 % vs the same mid-point dialled in by hand at Morph 0
        // (every continuous parameter halfway, normalised; a morphed sound may legitimately
        // cost more or less than A, e.g. when B turns on Colour).
        const int p = gSynth ? 21 : 20, b = gSynth ? 39 : 9;
        std::vector<float> nA, nB;
        { Inst t(m); t.prog(p); for (int i = 0; i < t.e->numParams; ++i) nA.push_back(t.get(i));
          t.prog(b); for (int i = 0; i < t.e->numParams; ++i) nB.push_back(t.get(i)); }
        auto timeIt = [&](bool morph)
        {
            double best = 1e9;
            for (int rep = 0; rep < 5; ++rep)
            {
                Inst in(m); setup(in, p, 1, b, morph ? 50.0 : 0.0);
                if (!morph)
                {
                    for (int i = 1; i < (int)gP.size(); ++i)
                        if (!gP[(size_t)i].discrete && i != gMorph) in.set(i, 0.5f * (nA[(size_t)i] + nB[(size_t)i]));
                    in.restart();
                }
                const auto t0 = std::chrono::steady_clock::now();
                render(in, 8.0);
                best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
            return 100.0 * best / 8.0;
        };
        const double c0 = timeIt(false), c50 = timeIt(true), c0b = timeIt(false);
        const double base = std::min(c0, c0b);
        char buf[160]; snprintf(buf, sizeof buf, "prog %d -> %d: same settings by hand %.2f %%, Morph 50 %% %.2f %% (x%.3f, desktop, render incl. harness)", p, b, base, c50, c50 / base);
        check(c50 / base <= 1.10, "Morph engine CPU", buf);
    }

    printf("RESULT %s (%d failures)\n", gFails ? "FAIL" : "PASS", gFails);
    return gFails ? 1 : 0;
}
