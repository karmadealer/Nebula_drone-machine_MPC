// Nebula / Nebula FX stress test (1.50.3, night phase A): every factory program in every Quality mode,
// block size and sample rate, with HOLD, program changes mid-note, MUTATE and random parameter jumps;
// long renders for level growth; state round trips, older versions' projects and damaged chunks.
// The plugin kind (instrument / effect) comes from the DLL.
//
// usage: stresstest <dll> <mode> [options]
//   matrix  [sr=<Hz>] [q=<0..2>] [prog=<a>-<b>]   every program x Eco / Normal / High x blocks 32 / 64 /
//           128 / 333 / 512 / variable (32..512 per call) x 44100 / 48000 Hz (sr= / q= / prog= narrow it).
//           Per case 10 s + 6 s tail:
//             0.0 s  program, Quality; Nebula: notes 48 55 60 64 (FX: drum loop input)
//             1.0 s  HOLD on (FX: input becomes a sine sweep)
//             2.5 s  notes off (held by HOLD)
//             3.0 s  MUTATE press
//             4.0 s  program change to the next program mid-note; 5.0 s back, note 67 on (FX: noise)
//             6.0 s  8 random parameter jumps over 2 s (floats, choices, switches; never Quality / HOLD /
//                    buttons), every value of the program restored at 8.0 s with a program change
//             8.0 s  HOLD off, note 67 off (FX: input silent) -> release tail to 16 s
//           Checks: finite; peak <= +6 dBFS anywhere and <= 0 dBFS outside the jump phase; |DC| per 2 s
//           window <= 0.01; gross steps (|x[n] - x[n-1]| > 0.25 and > 20 x the running RMS step) outside
//           the 50 ms after an event = FAIL; block-boundary 2nd-difference outliers (soaktest's detector) outside the jump
//           phase and the 50 ms after events:
//           per case <= 10 + 3 x expected, the whole run (blocks 333 / variable) <= 1.5 x expected + 5; no denormal;
//           CPU per sample in the last 2 s of tail <= 3 x the playing phase (and the case's last 2 s
//           below -100 dBFS or the program is reported as sustaining). Prints the worst event steps.
//   long [mins=<n>] [prog=<a>-<b>] [q=<0..2>] [sr=<Hz>]   each program with HOLD on a chord for n minutes
//           (default 3), variable blocks; level per 10 s window: finite, peak <= 0 dBFS, the loudest
//           window after 60 s <= +6 dB over the median of 20..60 s, |DC| <= 0.01, CPU flat.
//   tail [prog=<a>-<b>] [q=<0..2>] [mins=<n>]   every program x Eco / Normal / High, 44.1 kHz: chord 3 s,
//           release, up to 90 s of tail (see tailCase()): finite, no denormal output, silent CPU flat, no DC left.
//   jumps [prog=<a>-<b>] [q=<0..2>] [sr=<Hz>]   every float parameter of each program jumped to 0 / 1 and
//           glided to 0 / 1 over 0.25 s with a new value every block (a Q-Link turn), blocks 128 / 333, 48 kHz
//           (see jumpScan()): no run of block-boundary clicks. 1.50.3 regression: Rev Mix / Space (ABY Dark Matter).
//   hold30 [prog=<n>] [mins=<n>]   the heaviest program (timed, or prog=) for 30 min (mins=) with HOLD, Normal.
//   chunks [<old dll> ...]   every program: save / load into two fresh instances: chunk round trip byte for
//           byte, both render bit-identically (info: a project saved before any audio vs the program selected,
//           see chunks()); with older
//           versions' DLLs: each one's project of every program (saved after the program is selected and
//           played) loads in this version and sounds like it did in that version (max diff, bit-identical
//           count; differences listed) and its chunk round-trips; damaged chunks (every truncation of a
//           project at 64 points, 200 random byte flips, empty / random garbage) load without crash and
//           play finite, <= +6 dBFS, into a fresh and into a playing instance.
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/stresstest.cpp -o <tmp>/stresstest.exe
#include <windows.h>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"

static VstTimeInfo gTi;
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterGetTime) return (VstIntPtr)&gTi;
    return 0;
}
typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn gMain = nullptr;
static bool gSynth = false;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL  "); printf(__VA_ARGS__); printf("\n"); ++fails; } } while (0)

struct Rng
{
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ull + 1) {}
    uint32_t u() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 16); }
    double f() { return (double)u() / 4294967296.0; }
    int i(int lo, int hi) { return lo + (int)(f() * (hi - lo + 1)); }
};

static MainFn loadMain(const char* path)
{
    HMODULE h = LoadLibraryA(path);
    if (!h) { printf("cannot load %s\n", path); std::exit(2); }
    return (MainFn)GetProcAddress(h, "VSTPluginMain");
}

struct Inst
{
    AEffect* e; double sr; double ppq = 0;
    explicit Inst(double s, MainFn fn = nullptr) : sr(s)
    {
        e = (fn ? fn : gMain)(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)sr);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    void midi(unsigned char s, unsigned char d1, unsigned char d2)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)s; m.midiData[1] = (char)d1; m.midiData[2] = (char)d2;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, p, nullptr, 0); }
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr c = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        if (!p || c <= 0) return {};
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + c);
    }
    void load(std::vector<unsigned char> c)
    { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.empty() ? nullptr : c.data(), 0); }
    void process(float* iL, float* iR, float* L, float* R, int n)
    {
        std::memset(&gTi, 0, sizeof gTi);
        gTi.sampleRate = sr; gTi.tempo = 120.0; gTi.ppqPos = ppq;
        gTi.timeSigNumerator = 4; gTi.timeSigDenominator = 4;
        gTi.flags = kVstTempoValid | kVstPpqPosValid | kVstTimeSigValid | kVstTransportPlaying;
        float* in[2] = {iL, iR}; float* out[2] = {L, R};
        std::memset(L, 0, sizeof(float) * (size_t)n); std::memset(R, 0, sizeof(float) * (size_t)n);
        e->processReplacing(e, in, out, n);
        ppq += (double)n * 2.0 / sr;
    }
    // Plain render with silent / given input, fixed block size (bs < 0: random 32..512, seed rs).
    void render(int frames, std::vector<float>& L, std::vector<float>& R, int bs = 128, uint32_t rs = 1)
    {
        float l[512], r[512], z[512] = {};
        for (int done = 0; done < frames; )
        {
            int want = bs;
            if (bs < 0) { rs = rs * 1664525u + 1013904223u; want = 32 + (int)((rs >> 8) % 481u); }
            const int n = std::min(want, frames - done);
            process(z, z, l, r, n);
            L.insert(L.end(), l, l + n); R.insert(R.end(), r, r + n);
            done += n;
        }
    }
};

struct ParamInfo { std::string name; bool sw = false, choice = false, button = false; int n = 0; };
static std::vector<ParamInfo> gParams;
static int gQuality = -1, gHold = -1, gMutate = -1;
static void scanParams(Inst& in)
{
    gParams.clear();
    for (int i = 0; i < in.e->numParams; ++i)
    {
        ParamInfo p;
        char b[256] = {}; in.e->dispatcher(in.e, effGetParamName, i, 0, b, 0); p.name = b;
        VstParameterProperties pp = {};
        in.e->dispatcher(in.e, effGetParameterProperties, i, 0, &pp, 0);
        p.sw = (pp.flags & kVstParameterIsSwitch) != 0;
        p.choice = !p.sw && (pp.flags & kVstParameterUsesIntStep) != 0;
        p.n = p.choice ? pp.maxInteger - pp.minInteger + 1 : 0;
        static const char* const kButtons[] = {"CAPTURE", "RECALL", "RE-EVOLVE", "MUTATE", "FLYBY", "RELEASE",
                                               "MUT BACK", "MUT FWD", "UNDO", "REDO"};
        for (const char* k : kButtons) p.button = p.button || p.name == k;
        if (p.name == "Quality") gQuality = i;
        if (p.name == "HOLD") gHold = i;
        if (p.name == "MUTATE") gMutate = i;
        gParams.push_back(p);
    }
}
// Parameters a random jump may move: not 0 (volume), Quality, HOLD, buttons, outputs, CPU Guard (it
// would thin the voices), anything that names a loop / record / sample action.
static bool jumpable(int i)
{
    const ParamInfo& p = gParams[(size_t)i];
    if (i == 0 || i == gQuality || i == gHold || p.button) return false;
    static const char* const kNo[] = {"Out", "CPU Guard", "Loop", "Rec", "Prog Mode", "Sample"};
    for (const char* k : kNo) if (p.name.find(k) != std::string::npos) return false;
    return true;
}

// FX input: 0 drum loop, 1 sine sweep, 2 noise, 3 silence.
struct Source
{
    int type = 0; double sr, t = 0, ph = 0; Rng r{777};
    explicit Source(double s) : sr(s) {}
    void gen(float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i, t += 1.0 / sr)
        {
            float l = 0, rr = 0;
            if (type == 0)
            {
                // Smooth input (the click checks look at the output): the kick restarts at phase 0
                // and the hat noise fades in over 1 ms.
                const double b = std::fmod(t * 2.0, 1.0), tk = b / 2.0, th = std::fmod(t * 4.0, 1.0) / 4.0;
                if (tk < 0.5 / sr) ph = 0.0;
                ph += (50.0 + 100.0 * std::exp(-tk / 0.03)) / sr; ph -= std::floor(ph);
                l = rr = 0.7f * (float)(std::exp(-tk / 0.15) * std::sin(6.283185307 * ph))
                         + 0.15f * (float)(std::min(1.0, th / 0.001) * std::exp(-th / 0.02)) * (float)(r.f() * 2 - 1);
            }
            else if (type == 1)
            {
                ph += 220.0 * std::pow(2.0, 2.0 * std::sin(t * 0.4)) / sr; ph -= std::floor(ph);
                l = 0.5f * (float)std::sin(6.283185307 * ph); rr = 0.9f * l;
            }
            else if (type == 2) { l = 0.25f * (float)(r.f() * 2 - 1); rr = 0.25f * (float)(r.f() * 2 - 1); }
            L[i] = l; R[i] = rr;
        }
    }
};

// ---------------------------------------------------------------- analysis
static const double kClickAbs = 0.005;
static bool gVerbose = false;
struct Stats
{
    bool finite = true; double peakAll = 0, peakPlay = 0, dcMax = 0, cpuPlay = 0, cpuTail = 0, endDb = -300;
    int64_t nPlay = 0, nTail = 0, bOut = 0, bSamples = 0, out = 0, samples = 0, gross = 0, denorm = 0;
    double grossAt = -1, worstEvStep = 0; std::string worstEv;
};
struct Analyzer
{
    double sr; Stats* s;
    double d2avg[2] = {1e-6, 1e-6}, d1avg[2] = {1e-6, 1e-6};
    float p1[2] = {0, 0}, p2[2] = {0, 0}; bool primed = false;
    int64_t pos = 0; double wSum[2] = {0, 0}; int64_t wN = 0, win;
    double endSq = 0; int64_t endN = 0, endFrom = INT64_MAX;
    Analyzer(double r, Stats* st) : sr(r), s(st), win((int64_t)(2.0 * r)) {}
    // ev: samples left of the 50 ms after an event (> 0 = inside); jump: in the random-jump phase.
    void block(const float* L, const float* R, int n, bool evBlock, int64_t evLeft, bool jump, const char* evName)
    {
        const float* ch[2] = {L, R};
        for (int i = 0; i < n; ++i, ++pos)
        {
            const bool inEv = evLeft - i > 0;
            for (int c = 0; c < 2; ++c)
            {
                const float x = ch[c][i];
                if (!std::isfinite(x)) { s->finite = false; continue; }
                if (x != 0.0f && std::fabs(x) < FLT_MIN) s->denorm++;
                const double ax = std::fabs(x);
                s->peakAll = std::max(s->peakAll, ax);
                if (!jump) s->peakPlay = std::max(s->peakPlay, ax);
                if (primed)
                {
                    const double d1 = (double)x - p1[c], d2 = d1 - ((double)p1[c] - p2[c]);
                    const bool outl = std::fabs(d2) > 10.0 * std::sqrt(d2avg[c]) && std::fabs(d2) > kClickAbs;
                    if (i < 2) { if (!evBlock && !inEv && !jump) { s->bOut += outl; s->bSamples++;
                        if (outl && gVerbose) printf("   boundary outlier %.4f s ch %d d2 %+.4f rms %.5f\n", (double)pos / sr, c, d2, std::sqrt(d2avg[c])); } }
                    else if (!inEv && !jump) { s->out += outl; s->samples++; }
                    const bool big = std::fabs(d1) > 0.25 && std::fabs(d1) > 20.0 * std::sqrt(d1avg[c]);
                    if (big && !inEv) { if (s->gross++ == 0) s->grossAt = (double)pos / sr; }
                    if (inEv && std::fabs(d1) / std::sqrt(d1avg[c] + 1e-12) > s->worstEvStep && std::fabs(d1) > 0.05)
                    { s->worstEvStep = std::fabs(d1) / std::sqrt(d1avg[c] + 1e-12); s->worstEv = evName ? evName : "?"; }
                    d2avg[c] += (d2 * d2 - d2avg[c]) * (1.0 / 512.0);
                    d1avg[c] += (d1 * d1 - d1avg[c]) * (1.0 / 512.0);
                }
                p2[c] = p1[c]; p1[c] = x;
                wSum[c] += x;
            }
            primed = true;
            if (pos >= endFrom) { endSq += (double)L[i] * L[i] + (double)R[i] * R[i]; endN++; }
            if (++wN >= win)
            {
                for (int c = 0; c < 2; ++c) s->dcMax = std::max(s->dcMax, std::fabs(wSum[c] / (double)wN));
                wSum[0] = wSum[1] = 0; wN = 0;
            }
        }
    }
};

static const char* kQn[3] = {"Eco", "Normal", "High"};
static const int kBlocks[6] = {32, 64, 128, 333, 512, -1};
static double gExpect = 0; static int64_t gBOut = 0, gBSamp = 0;

static double now() { LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart / (double)f.QuadPart; }

// One matrix case. Returns true when it passed.
static bool runCase(int prog, int q, double sr, int bs, bool verbose)
{
    Inst A(sr);
    const int np = A.e->numParams, nprog = A.e->numPrograms;
    Rng rng(prog * 1009 + q * 101 + (uint64_t)sr + (uint64_t)(bs + 7) * 7919);
    Stats st; Analyzer an(sr, &st);
    Source src(sr);
    auto S = [&](double t) { return (int64_t)(t * sr); };
    A.prog(prog); A.set(gQuality, q * 0.5f);
    std::vector<float> base((size_t)np);
    for (int i = 0; i < np; ++i) base[(size_t)i] = A.get(i);

    struct Ev { int64_t at; int kind; };
    // kinds: 0 notes on, 1 HOLD on, 2 notes off, 3 MUTATE, 4 prog next, 5 prog back + note, 6 jump, 7 restore, 8 release
    std::vector<Ev> evs = {{0, 0}, {S(1.0), 1}, {S(2.5), 2}, {S(3.0), 3}, {S(4.0), 4}, {S(5.0), 5}};
    for (int k = 0; k < 8; ++k) evs.push_back({S(6.0 + 0.25 * k + 0.2 * rng.f()), 6});
    evs.push_back({S(8.0), 7}); evs.push_back({S(8.0) + 64, 8});
    std::sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.at < b.at; });
    static const char* kEn[9] = {"notes on", "HOLD on", "notes off", "MUTATE", "prog next", "prog back", "jump", "restore", "release"};

    const int64_t N = S(16.0), tailFrom = S(14.0), playTo = S(2.5);
    an.endFrom = tailFrom;
    float iL[512], iR[512], L[512], R[512];
    int64_t pos = 0; size_t ei = 0; int64_t evLeft = 0; const char* evName = nullptr;
    uint32_t rs = (uint32_t)(prog * 77 + q * 13 + (int)sr);
    std::string jumps;
    while (pos < N)
    {
        bool evBlock = false;
        while (ei < evs.size() && evs[ei].at <= pos)
        {
            const int k = evs[ei].kind; evBlock = true; evLeft = S(0.05); evName = kEn[k];
            switch (k)
            {
            case 0: if (gSynth) for (int n : {48, 55, 60, 64}) A.midi(0x90, (unsigned char)n, 100); src.type = 0; break;
            case 1: if (gHold >= 0) A.set(gHold, 1.0f); src.type = 1; break;
            case 2: if (gSynth) for (int n : {48, 55, 60, 64}) A.midi(0x80, (unsigned char)n, 0); break;
            case 3: if (gMutate >= 0) A.set(gMutate, A.get(gMutate) >= 0.5f ? 0.0f : 1.0f); break;
            case 4: A.prog((prog + 1) % nprog); break;
            case 5: A.prog(prog); if (gSynth) A.midi(0x90, 67, 110); src.type = 2; break;
            case 6:
            {
                int p = 0; for (int t = 0; t < 100 && !jumpable(p); ++t) p = rng.i(1, np - 1);
                if (!jumpable(p)) break;
                const ParamInfo& pi = gParams[(size_t)p];
                float v = (float)rng.f();
                if (pi.sw) v = v < 0.5f ? 0.0f : 1.0f;
                if (pi.choice && pi.n > 1) v = (float)rng.i(0, pi.n - 1) / (float)(pi.n - 1);
                A.set(p, v);
                if (verbose) { char b[96]; snprintf(b, sizeof b, " %s=%.2f", pi.name.c_str(), v); jumps += b; }
                break;
            }
            case 7:
                A.prog(prog);
                for (int i = 0; i < np; ++i)
                    if (!gParams[(size_t)i].button && i != gHold && A.get(i) != base[(size_t)i]) A.set(i, base[(size_t)i]);
                break;
            case 8: if (gHold >= 0) A.set(gHold, 0.0f); if (gSynth) A.midi(0x80, 67, 0); src.type = 3; break;
            }
            ++ei;
        }
        int n = bs;
        if (bs < 0) { rs = rs * 1664525u + 1013904223u; n = 32 + (int)((rs >> 8) % 481u); }
        n = (int)std::min<int64_t>(n, N - pos);
        if (ei < evs.size()) n = (int)std::max<int64_t>(1, std::min<int64_t>(n, evs[ei].at - pos));
        src.gen(iL, iR, n);
        const double t0 = now();
        A.process(iL, iR, L, R, n);
        const double dt = now() - t0;
        if (pos < playTo) { st.cpuPlay += dt; st.nPlay += n; }
        if (pos >= tailFrom) { st.cpuTail += dt; st.nTail += n; }
        const bool jump = pos >= S(6.0) && pos < S(8.0) + S(0.5);
        an.block(L, R, n, evBlock, evLeft, jump, evName);
        evLeft -= n;
        pos += n;
    }
    st.endDb = an.endN ? 10.0 * std::log10(an.endSq / (2.0 * an.endN) + 1e-30) : -300;
    const double expect = st.samples ? (double)st.out / st.samples * st.bSamples : 0;
    // Run total: blocks 333 / variable only. Their boundaries are off the plugins' 32 / 128-sample control grids,
    // where some programs start their own events (WTR Shoreline's fizz at blocks 32 / 64 / 128: block-size
    // independent, bit for bit, so not a block click); at those sizes only the per-case limit applies.
    if (bs == 333 || bs < 0) { gExpect += expect; gBOut += st.bOut; gBSamp += st.bSamples; }
    const double cpuRatio = (st.nTail && st.nPlay && st.cpuPlay > 0) ? (st.cpuTail / st.nTail) / (st.cpuPlay / st.nPlay) : 0;

    std::string why;
    if (!st.finite) why += " NaN/Inf";
    if (st.peakAll > 2.0) why += " peak>+6dB";
    if (st.peakPlay > 1.0) why += " peak>0dB";
    if (st.dcMax > 0.01) why += " DC";
    if (st.gross) why += " step";
    if (st.denorm) why += " denormal";
    if (st.bOut > 10 + 3 * expect) why += " clicks";
    if (cpuRatio > 3.0 && st.endDb < -100) why += " tailCPU";
    const bool ok = why.empty();
    if (!ok || verbose)
        printf("%s %2d %-24s %-6s %5.0f bs %4d  peak %+5.1f/%+5.1f dB  dc %.4f  bnd %lld/%.1f  gross %lld@%.2f  "
               "evStep %.0fx(%s)  tail %.0f dB cpu x%.2f%s%s\n",
               ok ? "ok  " : "FAIL", prog, "", kQn[q], sr, bs,
               20 * std::log10(st.peakPlay + 1e-12), 20 * std::log10(st.peakAll + 1e-12), st.dcMax,
               (long long)st.bOut, expect, (long long)st.gross, st.grossAt, st.worstEvStep, st.worstEv.c_str(),
               st.endDb, cpuRatio, why.c_str(), jumps.c_str());
    if (!ok) ++fails;
    else if (!verbose && st.bOut >= 3 && st.bOut > 2.0 * expect)   // contributors to the run total
        printf("note %2d %-6s %5.0f bs %4d  %lld boundary outliers, expected %.1f\n", prog, kQn[q], sr, bs, (long long)st.bOut, expect);
    // One line per (program, q, sr) for the sustain / event-step tables (block 128 only).
    if (bs == 128 && !verbose)
        printf("info %2d %-6s %5.0f  peakPlay %+5.1f dB  evStep %5.0fx (%s)  tailEnd %6.1f dB%s\n", prog, kQn[q], sr,
               20 * std::log10(st.peakPlay + 1e-12), st.worstEvStep, st.worstEv.c_str(), st.endDb,
               st.endDb > -100 ? "  (sustains)" : "");
    return ok;
}

// ---------------------------------------------------------------- long renders
static void longRender(int prog, int q, double sr, double mins, bool print10)
{
    Inst A(sr);
    A.prog(prog); A.set(gQuality, q * 0.5f);
    if (gSynth) { if (gHold >= 0) A.set(gHold, 1.0f); for (int n : {36, 48, 55, 60, 64, 71}) A.midi(0x90, (unsigned char)n, 100); }
    Source src(sr); src.type = 0;
    const int64_t N = (int64_t)(mins * 60.0 * sr), W = (int64_t)(10.0 * sr);
    std::vector<double> wDb, wPk, wCpu, wDc;
    double sq = 0, sum[2] = {0, 0}, pk = 0, cpu = 0; int64_t wn = 0; bool fin = true; int64_t den = 0;
    float iL[512], iR[512], L[512], R[512];
    uint32_t rs = 99u + (uint32_t)prog;
    for (int64_t pos = 0; pos < N; )
    {
        rs = rs * 1664525u + 1013904223u;
        const int n = (int)std::min<int64_t>(32 + (int)((rs >> 8) % 481u), N - pos);
        src.gen(iL, iR, n);
        const double t0 = now(); A.process(iL, iR, L, R, n); cpu += now() - t0;
        for (int i = 0; i < n; ++i)
        {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { fin = false; continue; }
            if ((L[i] != 0 && std::fabs(L[i]) < FLT_MIN) || (R[i] != 0 && std::fabs(R[i]) < FLT_MIN)) den++;
            sq += (double)L[i] * L[i] + (double)R[i] * R[i]; sum[0] += L[i]; sum[1] += R[i];
            pk = std::max(pk, (double)std::max(std::fabs(L[i]), std::fabs(R[i])));
            if (++wn == W)
            {
                wDb.push_back(10 * std::log10(sq / (2.0 * wn) + 1e-30)); wPk.push_back(pk);
                wCpu.push_back(cpu / 10.0 * 100.0); wDc.push_back(std::max(std::fabs(sum[0]), std::fabs(sum[1])) / wn);
                sq = sum[0] = sum[1] = pk = cpu = 0; wn = 0;
            }
        }
        pos += n;
    }
    std::vector<double> ref(wDb.begin() + std::min<size_t>(2, wDb.size()), wDb.begin() + std::min<size_t>(6, wDb.size()));
    std::sort(ref.begin(), ref.end());
    const double med = ref.empty() ? -300 : ref[ref.size() / 2];
    double maxAfter = -300, peakMax = 0, dcMax = 0; size_t maxAt = 0;
    for (size_t w = 0; w < wDb.size(); ++w)
    {
        if (w >= 6 && wDb[w] > maxAfter) { maxAfter = wDb[w]; maxAt = w; }
        peakMax = std::max(peakMax, wPk[w]); dcMax = std::max(dcMax, wDc[w]);
    }
    std::vector<double> c = wCpu; std::sort(c.begin(), c.end());
    const double cMed = c.empty() ? 0 : c[c.size() / 2], cMax = c.empty() ? 0 : c.back();
    std::string why;
    if (!fin) why += " NaN/Inf";
    if (den) why += " denormal";
    if (peakMax > 1.0) why += " peak>0dB";
    if (maxAfter > med + 6.0) why += " growth";
    if (dcMax > 0.01) why += " DC";
    if (cMax > 3.0 * cMed + 0.5) why += " cpu";
    printf("%s long %2d %-6s %5.0f %4.0f min  ref %6.1f dB  max after 60 s %6.1f dB @%3zu s  last %6.1f dB  peak %+5.1f dB  "
           "dc %.4f  cpu med %.2f%% max %.2f%%%s\n", why.empty() ? "ok  " : "FAIL", prog, kQn[q], sr, mins, med,
           maxAfter, maxAt * 10, wDb.empty() ? -300 : wDb.back(), 20 * std::log10(peakMax + 1e-12), dcMax, cMed, cMax, why.c_str());
    if (print10)
        for (size_t w = 0; w < wDb.size(); w += 6)
            printf("     %4zu s  %6.1f dB  peak %+5.1f dB  cpu %.2f%%\n", w * 10, wDb[w], 20 * std::log10(wPk[w] + 1e-12), wCpu[w]);
    if (!why.empty()) ++fails;
}

// ---------------------------------------------------------------- tails
// Chord 3 s (FX: drum loop), release (FX: silence), up to `secs` s of tail in random blocks. Per 1 s
// window: level, |DC|, CPU per sample. Checks: finite, no denormal output, once the tail is below
// -100 dBFS no 1 s window costs more than 3 x the CPU per sample of the playing seconds (a denormal storm
// shows as slow silent windows; 10 silent seconds are measured), the last window's |DC| <= 1e-4 (a DC
// offset that stays after the sound has gone); a tail that never reaches -100 dBFS is printed ">".
static void tailCase(int prog, int q, double secs)
{
    const double sr = 44100.0;
    Inst A(sr); A.prog(prog); A.set(gQuality, q * 0.5f);
    if (gSynth) for (int n : {36, 48, 55, 60, 64, 71}) A.midi(0x90, (unsigned char)n, 110);
    Source src(sr); src.type = 0;
    const int64_t W = (int64_t)sr, N = (int64_t)((3.0 + secs) * sr), relAt = (int64_t)(3.0 * sr);
    float iL[512], iR[512], L[512], R[512];
    std::vector<double> wDb, wCpu, wDc; double sq = 0, sm[2] = {0, 0}, cpu = 0; int64_t wn = 0, den = 0; bool fin = true;
    uint32_t rs = 5u + (uint32_t)prog * 3u + (uint32_t)q;
    int64_t silentAt = -1;
    for (int64_t pos = 0; pos < N; )
    {
        if (pos == relAt) { if (gSynth) for (int n : {36, 48, 55, 60, 64, 71}) A.midi(0x80, (unsigned char)n, 0); src.type = 3; }
        rs = rs * 1664525u + 1013904223u;
        int n = (int)std::min<int64_t>(32 + (int)((rs >> 8) % 481u), N - pos);
        if (pos < relAt) n = (int)std::min<int64_t>(n, relAt - pos);
        src.gen(iL, iR, n);
        const double t0 = now(); A.process(iL, iR, L, R, n); cpu += now() - t0;
        for (int i = 0; i < n; ++i)
        {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { fin = false; continue; }
            if ((L[i] != 0 && std::fabs(L[i]) < FLT_MIN) || (R[i] != 0 && std::fabs(R[i]) < FLT_MIN)) den++;
            sq += (double)L[i] * L[i] + (double)R[i] * R[i]; sm[0] += L[i]; sm[1] += R[i];
            if (++wn == W)
            {
                wDb.push_back(10 * std::log10(sq / (2.0 * wn) + 1e-30)); wCpu.push_back(cpu / (double)wn);
                wDc.push_back(std::max(std::fabs(sm[0]), std::fabs(sm[1])) / (double)wn);
                if (silentAt < 0 && wDb.size() > 3 && wDb.back() < -100) silentAt = (int64_t)wDb.size() - 1;
                sq = sm[0] = sm[1] = cpu = 0; wn = 0;
            }
        }
        pos += n;
        if (silentAt >= 0 && (int64_t)wDb.size() >= silentAt + 10) break;   // 10 s of silence measured
    }
    const double cpuPlay = (wCpu[0] + wCpu[1] + wCpu[2]) / 3.0;
    double cpuSil = 0; int nsil = 0;
    if (silentAt >= 0) for (size_t w = (size_t)silentAt; w < wCpu.size(); ++w) { cpuSil = std::max(cpuSil, wCpu[w]); ++nsil; }
    std::string why;
    if (!fin) why += " NaN/Inf";
    if (den) why += " denormal";
    if (silentAt >= 0 && cpuSil > 3.0 * cpuPlay) why += " silentCPU";
    if (!wDc.empty() && wDc.back() > 1e-4) why += " DC";
    printf("%s tail %3d %-6s  silent (-100 dB) %s%3lld s  cpu play %.3f us/smp, silent max %.3f us/smp (x%.2f)  last %6.1f dB dc %.1e%s\n",
           why.empty() ? "ok  " : "FAIL", prog, kQn[q], silentAt < 0 ? ">" : " ", (long long)(silentAt < 0 ? (int64_t)secs : silentAt - 3),
           cpuPlay * 1e6, cpuSil * 1e6, cpuPlay > 0 ? cpuSil / cpuPlay : 0, wDb.back(), wDc.back(), why.c_str());
    if (!why.empty()) ++fails;
}

// ---------------------------------------------------------------- parameter jumps
// Every float parameter jumped (program value -> 0, then -> 1) at a block start while a chord plays
// (FX: sine sweep input): block-boundary 2nd-difference outliers in the 0.4 s after each jump (the jump's
// own block excluded) against the share expected from the rest of those samples. A parameter smoothed
// per block shows as a run of boundary outliers (1.13.2's Dly Mix finding). Fails a parameter with more
// than 4 + 3 x expected outliers after a jump.
static void jumpScan(int prog, int q, double sr, int bs)
{
    Inst probe(sr); const int np = probe.e->numParams;
    int bad = 0;
    for (int p = 1; p < np; ++p)
    {
        const ParamInfo& pi = gParams[(size_t)p];
        if (!jumpable(p) || pi.sw || pi.choice) continue;
        for (int mode = 0; mode < 4; ++mode)
        {
            const float to = (mode & 1) ? 1.0f : 0.0f;
            const bool glide = mode >= 2;   // a Q-Link turn: a new value every block over 0.25 s
            Inst A(sr); A.prog(prog); A.set(gQuality, q * 0.5f);
            if (gSynth) for (int n : {48, 55, 60, 64}) A.midi(0x90, (unsigned char)n, 100);
            Source src(sr); src.type = 1;
            Stats st; Analyzer an(sr, &st);
            float iL[512], iR[512], L[512], R[512];
            const int64_t jumpAt = ((int64_t)(1.5 * sr) / bs) * bs, N = jumpAt + (int64_t)(0.4 * sr);
            float from = 0.0f;
            const int64_t glideLen = (int64_t)(0.25 * sr);
            for (int64_t pos = 0; pos < N; pos += bs)
            {
                const bool ev = pos == jumpAt;
                if (ev) from = A.get(p);
                if (ev && !glide) A.set(p, to);
                if (glide && pos >= jumpAt && pos - jumpAt < glideLen + bs)
                    A.set(p, from + (to - from) * (float)std::min(1.0, (double)(pos - jumpAt + bs) / (double)glideLen));
                src.gen(iL, iR, bs); A.process(iL, iR, L, R, bs);
                if (pos < jumpAt) { Stats tmp; Analyzer* pa = &an; pa->s = &tmp; pa->block(L, R, bs, false, 0, false, nullptr); pa->s = &st; }
                else an.block(L, R, bs, ev, 0, false, nullptr);
            }
            const double expect = st.samples ? (double)st.out / st.samples * st.bSamples : 0;
            if (st.bOut > 4 + 3 * expect || !st.finite)
            {
                ++bad;
                printf("FAIL jump %2d %-6s %5.0f bs %3d  %-14s %s -> %.0f: %lld boundary outliers in 0.4 s (expected %.1f)%s\n",
                       prog, kQn[q], sr, bs, pi.name.c_str(), glide ? "glide" : "jump ", to, (long long)st.bOut, expect, st.finite ? "" : " NaN");
            }
        }
    }
    printf("%s jumps %2d %-6s %5.0f bs %3d: %d parameter jumps with block-boundary clicks\n", bad ? "FAIL" : "ok  ", prog, kQn[q], sr, bs, bad);
    if (bad) ++fails;
}

// ---------------------------------------------------------------- state
static bool same(const std::vector<float>& a, const std::vector<float>& b)
{ return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0; }
static double maxDiff(const std::vector<float>& a, const std::vector<float>& b)
{ double m = 0; for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) m = std::max(m, (double)std::fabs(a[i] - b[i])); return m; }
static double peakOf(const std::vector<float>& a) { double m = 0; for (float x : a) m = std::max(m, (double)std::fabs(x)); return m; }
static bool finiteAll(const std::vector<float>& a) { for (float x : a) if (!std::isfinite(x)) return false; return true; }

// Play a chord (instrument) for `sec` s then render.
static void playChord(Inst& in, double sec, std::vector<float>& L, std::vector<float>& R)
{
    if (gSynth) for (int n : {48, 55, 64}) in.midi(0x90, (unsigned char)n, 100);
    if (gSynth) in.render((int)(sec * in.sr), L, R, 128);
    else
    {
        Source src(in.sr); src.type = 0;
        float iL[128], iR[128], l[128], r[128];
        for (int d = 0; d < (int)(sec * in.sr); d += 128)
        { src.gen(iL, iR, 128); in.process(iL, iR, l, r, 128); L.insert(L.end(), l, l + 128); R.insert(R.end(), r, r + 128); }
    }
}

static void chunks(int argc, char** argv)
{
    const double sr = 44100.0;
    int nprog; { Inst t(sr); nprog = t.e->numPrograms; }
    // 1. Round trip for every program.
    int rtBad = 0, selDiff = 0; double selWorst = -300;
    for (int p = 0; p < nprog; ++p)
    {
        Inst A(sr); A.prog(p); std::vector<float> L, R; A.render((int)(0.5 * sr), L, R);
        const std::vector<unsigned char> c = A.chunk();
        Inst B(sr), C(sr), D(sr); B.load(c); C.load(c); D.prog(p);
        std::vector<float> bl, br, cl, cr, dl, dr;
        playChord(B, 4.0, bl, br); playChord(C, 4.0, cl, cr); playChord(D, 4.0, dl, dr);
        const bool rt = B.chunk() == C.chunk(), bit = same(bl, cl) && same(br, cr);
        Inst E(sr); E.load(c); const bool rt0 = E.chunk() == c;
        if (!rt || !bit || !rt0 || !finiteAll(bl)) { ++rtBad; printf("FAIL  program %d: round trip (chunk %d, reload %d, render %d)\n", p, rt0, rt, bit); }
        // Info only: a project saved right after the program select, before any audio, against the program
        // selected. Not a pass / fail property: a project restores the running state of the evolution and of
        // the free-running generators (movement LFOs, Gravity / Flyby, rain, waves, ARP / Pulse random) and
        // snaps the knobs, while a program select restarts them and glides the knobs (Nebula FX ~50 ms). Saved
        // before any process() the project holds the generators' constructor state, not yet published (on the
        // MPC the audio always runs first). Measured 1.50.2 = 1.50.3: Nebula 128 programs within -40 dB, 20
        // (MOV, WTR, ARP Rain, PLS Ice Stutter, TEX Scan Drift, STR Night Bells, ABY Sonar Pulse) up to +4 dB;
        // after one block of audio almost every evolving program differs by ~-35 dB (evolution 128 samples on).
        std::vector<unsigned char> c0; { Inst A0(sr); A0.prog(p); c0 = A0.chunk(); }
        Inst G(sr); G.load(c0); std::vector<float> gl, gr; playChord(G, 4.0, gl, gr);
        double e = 0, sg = 0;
        for (size_t i = 0; i < gl.size() && i < dl.size(); ++i)
        { e += (double)(gl[i] - dl[i]) * (gl[i] - dl[i]) + (double)(gr[i] - dr[i]) * (gr[i] - dr[i]); sg += (double)dl[i] * dl[i] + (double)dr[i] * dr[i]; }
        const double sd = 10.0 * std::log10((e + 1e-30) / (sg + 1e-30));
        selWorst = std::max(selWorst, sd);
        if (!finiteAll(gl) || !finiteAll(gr)) { ++rtBad; printf("FAIL  program %d: fresh project not finite\n", p); }
        if (sd > -40.0) { ++selDiff; printf("info  program %d: fresh project vs program select differ by %.1f dB\n", p, sd); }
    }
    printf("%s  state round trip, %d programs (%d bad); info: project saved before audio vs program select: %d "
           "differ by more than -40 dB (worst %.1f dB vs signal)\n", rtBad ? "FAIL" : "PASS", nprog, rtBad, selDiff, selWorst);
    if (rtBad) ++fails;

    // 2. Older versions' projects.
    for (int a = 3; a < argc; ++a)
    {
        MainFn old = loadMain(argv[a]);
        int onp; { Inst t(sr, old); onp = t.e->numPrograms; }
        int identical = 0, bad = 0; double worst = 0;
        for (int p = 0; p < onp; ++p)
        {
            std::vector<unsigned char> c;
            { Inst O(sr, old); O.prog(p); std::vector<float> L, R; O.render((int)(0.5 * sr), L, R); c = O.chunk(); }
            Inst O(sr, old), N(sr); O.load(c); N.load(c);
            std::vector<float> ol, orr, nl, nr;
            playChord(O, 6.0, ol, orr); playChord(N, 6.0, nl, nr);
            const double d = std::max(maxDiff(ol, nl), maxDiff(orr, nr)), pk = std::max(peakOf(ol), peakOf(orr));
            const std::vector<unsigned char> nc = N.chunk();
            Inst N2(sr); N2.load(nc); const bool rt = N2.chunk() == nc;
            const bool fin = finiteAll(nl) && finiteAll(nr);
            if (d == 0) ++identical;
            else
            {
                double e = 0, s = 0; for (size_t i = 0; i < ol.size(); ++i) { e += (ol[i] - nl[i]) * (double)(ol[i] - nl[i]); s += (double)ol[i] * ol[i]; }
                char nm[64] = {}; O.e->dispatcher(O.e, effGetProgramNameIndexed, p, 0, nm, 0);
                printf("info  %s program %2d %-24s differs: max %.2e (peak %.3f), diff %.1f dB vs signal\n",
                       argv[a], p, nm, d, pk, 10 * std::log10((e + 1e-30) / (s + 1e-30)));
            }
            worst = std::max(worst, d);
            if (!rt || !fin) { ++bad; printf("FAIL  %s program %d: finite %d, round trip in this version %d\n", argv[a], p, fin, rt); }
        }
        printf("%s  projects of %s: %d programs, %d bit-identical in this version, worst diff %.2e\n",
               bad ? "FAIL" : "PASS", argv[a], onp, identical, worst);
        if (bad) ++fails;
    }

    // 3. Damaged chunks.
    {
        std::vector<unsigned char> good;
        { Inst A(sr); A.prog(std::min(21, nprog - 1)); std::vector<float> L, R; A.render(4410, L, R); good = A.chunk(); }
        Rng rng(4242);
        int bad = 0, cases = 0;
        Inst P(sr); if (gSynth) { if (gHold >= 0) P.set(gHold, 1.0f); P.midi(0x90, 48, 100); P.midi(0x90, 60, 100); }
        auto tryChunk = [&](const std::vector<unsigned char>& c, const char* what, int k) {
            ++cases;
            Inst F(sr); F.load(c); std::vector<float> L, R; playChord(F, 1.0, L, R);
            P.load(c); std::vector<float> pl, pr; P.render((int)(0.3 * sr), pl, pr, -1, (uint32_t)k);
            const bool ok = finiteAll(L) && finiteAll(R) && finiteAll(pl) && finiteAll(pr) &&
                            std::max(peakOf(L), peakOf(R)) <= 2.0 && std::max(peakOf(pl), peakOf(pr)) <= 2.0;
            if (!ok) { ++bad; if (bad <= 10) printf("FAIL  damaged chunk %s %d: finite / peak %.2f %.2f\n", what, k, std::max(peakOf(L), peakOf(R)), std::max(peakOf(pl), peakOf(pr))); }
        };
        for (int k = 0; k < 64; ++k) tryChunk(std::vector<unsigned char>(good.begin(), good.begin() + (long)(good.size() * k / 64)), "truncated", k);
        for (int k = 0; k < 200; ++k)
        {
            std::vector<unsigned char> c = good;
            const int flips = 1 + rng.i(0, 7);
            for (int f = 0; f < flips; ++f) c[(size_t)rng.i(0, (int)c.size() - 1)] ^= (unsigned char)(1u << rng.i(0, 7));
            tryChunk(c, "flipped", k);
        }
        for (int k = 0; k < 20; ++k)
        {
            std::vector<unsigned char> c((size_t)rng.i(0, 4096));
            for (auto& b : c) b = (unsigned char)rng.u();
            if (k < 10 && c.size() >= 8) std::memcpy(c.data(), good.data(), 8);   // a valid-looking header
            tryChunk(c, "garbage", k);
        }
        printf("%s  damaged chunks: %d cases (truncations, bit flips, garbage), %d bad\n", bad ? "FAIL" : "PASS", cases, bad);
        if (bad) ++fails;
    }
}

int main(int argc, char** argv)
{
    if (argc < 3) { printf("usage: stresstest <dll> matrix|long|hold30|chunks [options]\n"); return 2; }
    setvbuf(stdout, nullptr, _IONBF, 0);   // long runs: every line reaches the log at once
    gMain = loadMain(argv[1]);
    const std::string mode = argv[2];
    double srOnly = 0, mins = -1; int qOnly = -1, pA = -1, pB = -1; bool verbose = false;
    for (int a = 3; a < argc; ++a)
    {
        const std::string s = argv[a];
        if (s.rfind("sr=", 0) == 0) srOnly = atof(s.c_str() + 3);
        else if (s.rfind("q=", 0) == 0) qOnly = atoi(s.c_str() + 2);
        else if (s.rfind("mins=", 0) == 0) mins = atof(s.c_str() + 5);
        else if (s.rfind("prog=", 0) == 0) { pA = atoi(s.c_str() + 5); const char* d = strchr(s.c_str() + 5, '-'); pB = d ? atoi(d + 1) : pA; }
        else if (s == "verbose") verbose = gVerbose = true;
    }
    int nprog;
    {
        Inst t(44100.0); scanParams(t); nprog = t.e->numPrograms;
        gSynth = (t.e->flags & effFlagsIsSynth) != 0;
    }
    if (gQuality < 0) { printf("no Quality parameter\n"); return 2; }
    if (pA < 0) { pA = 0; pB = nprog - 1; }
    pB = std::min(pB, nprog - 1);
    printf("stresstest %s: %s, %d params, %d programs, HOLD %d, MUTATE %d\n", argv[1], gSynth ? "instrument" : "effect",
           (int)gParams.size(), nprog, gHold, gMutate);
    const double t0 = now();
    if (mode == "matrix")
    {
        int cases = 0;
        for (double sr : {44100.0, 48000.0})
        {
            if (srOnly > 0 && sr != srOnly) continue;
            for (int p = pA; p <= pB; ++p)
                for (int q = 0; q < 3; ++q)
                {
                    if (qOnly >= 0 && q != qOnly) continue;
                    for (int bs : kBlocks) { runCase(p, q, sr, bs, verbose); ++cases; }
                }
        }
        const bool clk = gBOut <= 1.5 * gExpect + 5;
        printf("%s  block-boundary outliers over the run: %lld, expected %.1f (%lld boundary samples)\n",
               clk ? "PASS" : "FAIL", (long long)gBOut, gExpect, (long long)gBSamp);
        if (!clk) ++fails;
        printf("%d cases\n", cases);
    }
    else if (mode == "long")
    {
        for (int p = pA; p <= pB; ++p) longRender(p, qOnly < 0 ? 1 : qOnly, srOnly > 0 ? srOnly : 44100.0, mins > 0 ? mins : 3.0, verbose);
    }
    else if (mode == "hold30")
    {
        int heavy = pA == pB ? pA : -1;
        if (heavy < 0)
        {
            double worst = 0;
            for (int p = 0; p < nprog; ++p)
            {
                Inst A(44100.0); A.prog(p);
                if (gSynth) { if (gHold >= 0) A.set(gHold, 1.0f); for (int n : {36, 48, 55, 60, 64, 71}) A.midi(0x90, (unsigned char)n, 100); }
                std::vector<float> L, R; A.render(44100, L, R);
                L.clear(); R.clear();
                const double a = now(); A.render(3 * 44100, L, R); const double t = now() - a;
                if (t > worst) { worst = t; heavy = p; }
            }
            printf("heaviest program: %d (%.2f %% of real time)\n", heavy, worst / 3.0 * 100.0);
        }
        longRender(heavy, qOnly < 0 ? 1 : qOnly, 44100.0, mins > 0 ? mins : 30.0, true);
    }
    else if (mode == "tail")
    {
        for (int p = pA; p <= pB; ++p)
            for (int q = 0; q < 3; ++q) if (qOnly < 0 || q == qOnly) tailCase(p, q, mins > 0 ? mins * 60.0 : 90.0);
    }
    else if (mode == "jumps")
    {
        for (int p = pA; p <= pB; ++p)
            for (int q = 0; q < 3; ++q)
                if (qOnly < 0 || q == qOnly)
                    for (int bs : {128, 333}) jumpScan(p, q, srOnly > 0 ? srOnly : 48000.0, bs);
    }
    else if (mode == "chunks") chunks(argc, argv);
    else { printf("unknown mode %s\n", mode.c_str()); return 2; }
    printf("time %.0f s\nRESULT %s", now() - t0, fails ? "FAIL" : "PASS");
    if (fails) printf(" (%d)", fails);
    printf("\n");
    return fails ? 1 : 0;
}
