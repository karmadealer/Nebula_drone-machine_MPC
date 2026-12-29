// soaktest.cpp - Phase 18 endurance (soak) test for Nebula and Nebula FX (one harness, both plugins).
// Loads the DLL like the other harnesses; the mode (instrument / effect) comes from the DLL itself.
//   zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/soaktest.cpp -o <tmp>/soaktest.exe
//   soaktest.exe <nebula.dll | nebula-fx.dll> [quick|full] [sr=<Hz>] [prog=<n>] [q=<0..2>]
// full : 5 programs (Nebula >= 1.15 / FX >= 1.4: 6, + a Grain program) x Quality Eco / Normal / High x
//        44100 / 48000 / 96000 Hz, 10 min each + 2 min tail.
// quick: 3 cases (Init Eco 44.1k, heavy Normal 48k, heavy High 96k; Nebula >= 1.15 / FX >= 1.4: + Grain
//        Normal 44.1k), 5 min each + 1 min tail.
// Nebula >= 1.16 / FX >= 1.5: + Spectral Freeze cases (S after the program number: Freeze Mode
//        Spectral in the base, Freeze toggled every 6-20 s during the chaos): full + program 21 (FX 6)
//        x Eco / Normal / High x 3 rates (63 cases per plugin), quick + Init Normal 44.1k (5).
// Nebula >= 1.18: + Strings cases (program 45 SYM Glass Harp: 3 octaves of sympathetic strings on,
//        the chaos ramps / switches the Str params like every other): full + 45 x Eco / Normal / High
//        x 3 rates (72 cases), quick + 45 Normal 44.1k (6).
// Nebula >= 1.20: + Texture cases (program 50 TEX Choir Veil: a WAV texture from Content/Textures on every
//        voice; Texture / Tex params switched and ramped by the chaos): full + 50 x Eco / Normal / High x
//        3 rates (81 cases), quick + 50 Normal 44.1k (7). The DLL must find Content/ (build/native does).
// FX >= 1.7: + Strings cases (program 30 SYNTH Sympathy, 3 octaves; Root / Scale / Str params are
//        switched by the chaos too): full + 30 x Eco / Normal / High x 3 rates (72), quick + 30 Normal 44.1k (6).
// sr= / prog= / q= keep only the matching cases (to split a full run over several processes).
//
// One case (simulated time, not wall clock; random block sizes 32..512, 120 BPM 4/4 transport):
//   0..60 s        base program, Quality q, transport playing; Nebula: drone C2+G2 held + a
//                  note every 2-6 s; FX: drum loop input. Loudness reference = 20..60 s.
//   60 s..T-120 s  chaos: tempo changes (60-180 BPM), transport start / stop / locate, program
//                  changes (any program), toggles of every switch (Freeze, Orbit, syncs, CAPTURE,
//                  RECALL, RE-EVOLVE, MUTATE, FLYBY, HOLD ...), choice switches (Rev Mode,
//                  divisions, waves ...; never Quality), slow random ramps of every float
//                  parameter (except param 0 and the Out L / Out R meters) over its whole range;
//                  Nebula: pressure + CC1 ramps; FX: input drum loop / noise / sine / silence.
//                  At T/2: state check (below).
//   T-120 s..T     base restored (program re-selected, one block later every non-button
//                  parameter back to its start value, 120 BPM playing, drone re-struck / drum loop). Loudness = last 50 s.
//   T..T+tail      Nebula: all notes off; FX: silent input. CPU must stay flat (denormals).
// Checks per case (any failure -> FAIL):
//   finite      no NaN / Inf anywhere;
//   peak        no sample above +6 dBFS (|x| > 1.995);
//   dc          |mean| of every 10 s window of L and R <= 0.01 (-40 dBFS);
//   clicks      second-difference outliers (|d2| > 10 x running RMS of d2 and > 0.005) at the
//               first two samples of a block, blocks with a discrete event excluded, must not be
//               more frequent than elsewhere: per case <= 10 + 3 x expected share (gross steps),
//               and over all cases of the run <= 1.5 x expected (outliers cluster in resonant /
//               modulated passages, so small per-case counts are not Poisson; Phase 18 calibration);
//   loudness    last vs first window within -12..+6 dB and last window above -60 dBFS;
//   cpu         % of real time per 10 s window: no two consecutive windows > 3 x the median of
//               the run, tail windows <= 3 x the median of the final phase (denormal check);
//   state       at T/2 the state chunk is saved and loaded into two fresh instances (a project
//               reopened twice): the saved chunk round-trips byte for byte, both render 20 s
//               bit-identically and end with identical chunks. The running instance loads it too
//               (a preset recalled while playing: by design no hard reset, tails keep ringing, so
//               it is only covered by the finite / peak / click checks).
// The framework sets FTZ / DAZ (FZ on ARM) around process(); the CPU check guards that path.
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <xmmintrin.h>
#include "mpc_vst2_abi.h"

static VstTimeInfo gTi;
static bool gTransport = true;
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterGetTime && gTransport) return (VstIntPtr)&gTi;
    return 0;
}
typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn gMain = nullptr;
static bool gSynth = false;

struct Rng
{
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ull + 1) {}
    uint32_t u() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 16); }
    double f() { return (double)u() / 4294967296.0; }                // [0, 1)
    int i(int lo, int hi) { return lo + (int)(f() * (hi - lo + 1)); } // [lo, hi]
};

struct Inst
{
    AEffect* e;
    explicit Inst(double sr)
    {
        e = gMain(host);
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
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + c);
    }
    void load(std::vector<unsigned char> c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

// Parameter classes, from effGetParamName / effGetParameterProperties.
struct ParamInfo { std::string name; bool sw = false, choice = false, button = false; int n = 0; };
static std::vector<ParamInfo> gParams;
static int gQuality = -1, gFrzMode = -1, gFreezeP = -1;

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
        static const char* const kButtons[] = {"CAPTURE", "RECALL", "RE-EVOLVE", "MUTATE", "FLYBY", "RELEASE"};
        for (const char* k : kButtons) p.button = p.button || p.name == k;
        if (p.name == "Quality") gQuality = i;
        if (p.name == "Freeze Mode") gFrzMode = i;
        if (p.name == "Freeze") gFreezeP = i;
        gParams.push_back(p);
    }
}
static bool automatable(int i)
{
    const ParamInfo& p = gParams[(size_t)i];
    return i != 0 && !p.sw && !p.choice && p.name != "Out L" && p.name != "Out R";
}

// FX input: drum loop at the current tempo, noise, slow sine sweep, silence.
struct Source
{
    int type = 0;
    double sr, beat = 0.0, ph = 0.0, tK = 1e9, tS = 1e9, tH = 1e9, sweep = 0.0;
    float hpPrev = 0.0f;
    Rng r{777};
    explicit Source(double s) : sr(s) {}
    void gen(float* L, float* R, int n, double bpm)
    {
        for (int i = 0; i < n; ++i)
        {
            float l = 0.0f, rr = 0.0f;
            const float a = (float)(r.f() * 2.0 - 1.0), b = (float)(r.f() * 2.0 - 1.0);
            if (type == 0)
            {
                const double prev = beat;
                beat += bpm / 60.0 / sr;
                if (std::floor(beat) != std::floor(prev)) { tK = 0.0; if (((int)std::floor(beat)) & 1) tS = 0.0; }
                if (std::floor(beat * 2.0) != std::floor(prev * 2.0)) tH = 0.0;
                const double fk = 50.0 + 100.0 * std::exp(-tK / 0.03);
                ph += fk / sr; if (ph > 1.0) ph -= 1.0;
                const float kick = 0.8f * (float)(std::exp(-tK / 0.15) * std::sin(6.283185307 * ph));
                const float snare = (float)std::exp(-tS / 0.1) * (0.35f * a + 0.15f * (float)std::sin(6.283185307 * 180.0 * tS));
                const float hpn = a - hpPrev; hpPrev = a;
                const float hat = 0.12f * (float)std::exp(-tH / 0.02) * hpn;
                tK += 1.0 / sr; tS += 1.0 / sr; tH += 1.0 / sr;
                l = kick + snare + hat; rr = kick + 0.9f * snare + hat * 0.8f;
            }
            else if (type == 1) { l = 0.3f * a; rr = 0.3f * b; }
            else if (type == 2)
            {
                sweep += 1.0 / sr;
                const double f = 220.0 * std::pow(2.0, 2.0 * std::sin(sweep * 0.05));
                ph += f / sr; if (ph > 1.0) ph -= 1.0;
                l = 0.5f * (float)std::sin(6.283185307 * ph); rr = 0.9f * l;
            }
            L[i] = l; R[i] = rr;
        }
    }
};

struct Window { double sumSq = 0, sumL = 0, sumR = 0, cpu = 0; int64_t n = 0; };

struct Case { int prog, q; double sr; bool spec = false; };   // spec: Freeze Mode Spectral (1.16 / FX 1.5)

struct Result
{
    bool finite = true, statePass = true; double peak = 0, dc = 0, firstDb = -200, lastDb = -200;
    int64_t bOut = 0, bSamples = 0, out = 0, samples = 0, evOut = 0;
    double cpuMed = 0, cpuMax = 0, tailRatio = 0, expect = 0; bool cpuSpike = false;
    std::string why;
};

static const double kClickAbs = 0.005;   // -46 dBFS
struct Analyzer
{
    double d2avg[2] = {1e-6, 1e-6};
    float p1[2] = {0, 0}, p2[2] = {0, 0};
    bool primed = false;
    double winLen; int64_t winPos = 0;
    std::vector<Window> wins;
    Result* res;
    int verbose = 0;
    int64_t winIdx() const { return (int64_t)wins.size() - 1; }
    Analyzer(double sr, Result* r) : winLen(10.0 * sr), res(r) { wins.emplace_back(); }
    void block(const float* L, const float* R, int n, bool event, double cpuSec)
    {
        const float* ch[2] = {L, R};
        wins.back().cpu += cpuSec;
        for (int i = 0; i < n; ++i)
        {
            Window& w = wins.back();
            for (int c = 0; c < 2; ++c)
            {
                const float x = ch[c][i];
                if (!std::isfinite(x)) { res->finite = false; continue; }
                res->peak = std::max(res->peak, (double)std::fabs(x));
                if (primed)
                {
                    const double d2 = (double)x - 2.0 * p1[c] + p2[c];
                    const bool outl = std::fabs(d2) > 10.0 * std::sqrt(d2avg[c]) && std::fabs(d2) > kClickAbs;
                    if (i < 2) { if (event) res->evOut += outl; else { res->bOut += outl; res->bSamples++; } }
                    else { res->out += outl; res->samples++; }
                    if (outl && verbose && i < 2 && !event)   // verbose: where the boundary outliers are
                        printf("   boundary outlier t %.4f s ch %d i %d/%d d2 %+.4f rms %.5f x %+.4f\n",
                               (double)(winIdx() * (int64_t)winLen + winPos) / (winLen / 10.0), c, i, n, d2, std::sqrt(d2avg[c]), x);
                    d2avg[c] += (d2 * d2 - d2avg[c]) * (1.0 / 512.0);
                }
                p2[c] = p1[c]; p1[c] = x;
            }
            primed = true;
            w.sumSq += (double)L[i] * L[i] + (double)R[i] * R[i];
            w.sumL += L[i]; w.sumR += R[i]; w.n++;
            if (++winPos >= (int64_t)winLen) { winPos = 0; wins.emplace_back(); }
        }
    }
};

static double dbOf(const std::vector<Window>& w, size_t a, size_t b)
{
    double s = 0; int64_t n = 0;
    for (size_t i = a; i < b && i < w.size(); ++i) { s += w[i].sumSq; n += w[i].n; }
    return n ? 10.0 * std::log10(s / (2.0 * n) + 1e-30) : -300.0;
}

static const char* kQn[3] = {"Eco", "Normal", "High"};

static Result runCase(const Case& cs, double T, double tail, bool verbose)
{
    Result res;
    const double sr = cs.sr;
    Inst A(sr);
    if (gParams.empty()) scanParams(A);
    const int np = A.e->numParams, nprog = A.e->numPrograms;
    Rng rng(1000 + cs.prog * 31 + cs.q * 7 + (uint64_t)sr + (cs.spec ? 13 : 0));
    Analyzer an(sr, &res);
    an.verbose = verbose ? 1 : 0;
    Source src(sr);
    double bpm = 120.0, ppq = 0.0; bool playing = true;

    A.prog(cs.prog);
    A.set(gQuality, cs.q * 0.5f);
    if (cs.spec) A.set(gFrzMode, 1.0f);   // Spectral case: part of the base (restored at the end)
    std::vector<float> baseVals((size_t)np);
    for (int i = 0; i < np; ++i) baseVals[(size_t)i] = A.get(i);

    const unsigned char drone[2] = {36, 43};
    auto strikeDrone = [&](Inst& in) { for (unsigned char d : drone) in.midi(0x90, d, 90); };
    if (gSynth) strikeDrone(A);

    // Ramps: up to 6 float parameters moving to random targets.
    struct Ramp { int p = -1; double from = 0, to = 0, t = 0, len = 1; };
    Ramp ramps[6];
    double pressure = 0, pressTo = 0, cc1 = 0, cc1To = 0;
    int curNote = -1; double noteOff = 0;

    const int64_t N = (int64_t)(T * sr), Ntail = (int64_t)(tail * sr);
    const int64_t chaosA = (int64_t)(60 * sr), chaosB = N - (int64_t)(120 * sr), stateAt = N / 2;
    const int64_t cmpLen = (int64_t)(20 * sr);
    auto at = [&](double s) { return (int64_t)(s * sr); };
    int64_t nTempo = chaosA + at(10), nTrans = chaosA + at(20), nProg = chaosA + at(30), nSw = chaosA + at(5),
            nCh = chaosA + at(15), nRamp = chaosA, nNote = at(2), nInput = chaosA + at(25), nExpr = chaosA,
            nFrz = chaosA + at(8);
    int baseRestored = 0; bool stateDone = false;
    int64_t pos = 0;
    std::vector<float> L(512), R(512), L2(512), R2(512);
    LARGE_INTEGER qf; QueryPerformanceFrequency(&qf);
    Inst* B = nullptr; Inst* C = nullptr; int64_t cmpEnd = -1;

    while (pos < N + Ntail)
    {
        const int k = (int)std::min<int64_t>(rng.i(32, 512), N + Ntail - pos);
        bool event = false;
        const bool chaos = pos >= chaosA && pos < chaosB && cmpEnd < 0;

        if (chaos)
        {
            if (pos >= nTempo) { bpm = 60.0 + rng.f() * 120.0; nTempo = pos + at(15 + rng.f() * 30); event = true; }
            if (pos >= nTrans)
            {
                playing = !playing;
                if (playing && rng.f() < 0.5) ppq = std::floor(rng.f() * 64.0);   // locate to a beat
                nTrans = pos + at(playing ? 20 + rng.f() * 40 : 5 + rng.f() * 15); event = true;
            }
            if (pos >= nProg)
            {
                A.prog(rng.i(0, nprog - 1));
                for (Ramp& r : ramps) r.p = -1;
                nProg = pos + at(40 + rng.f() * 40); event = true;
            }
            // Spectral case: Freeze toggled every 6-20 s on top of the random switches, so the
            // spectral capture / hold / release (and re-capture in its tail) runs throughout.
            if (cs.spec && pos >= nFrz)
            {
                A.set(gFreezeP, A.get(gFreezeP) > 0.5f ? 0.0f : 1.0f);
                nFrz = pos + at(6 + rng.f() * 14); event = true;
            }
            if (pos >= nSw)
            {
                std::vector<int> sws;
                for (int i = 0; i < np; ++i) if (gParams[(size_t)i].sw) sws.push_back(i);
                const int p = sws[(size_t)rng.i(0, (int)sws.size() - 1)];
                A.set(p, A.get(p) > 0.5f ? 0.0f : 1.0f);
                nSw = pos + at(4 + rng.f() * 12); event = true;
            }
            if (pos >= nCh)
            {
                std::vector<int> cs2;
                for (int i = 0; i < np; ++i) if (gParams[(size_t)i].choice && i != gQuality) cs2.push_back(i);
                const int p = cs2[(size_t)rng.i(0, (int)cs2.size() - 1)];
                const int n = std::max(2, gParams[(size_t)p].n);
                A.set(p, (float)rng.i(0, n - 1) / (float)(n - 1));
                nCh = pos + at(10 + rng.f() * 30); event = true;
            }
            if (pos >= nRamp)
            {
                for (Ramp& r : ramps)
                    if (r.p < 0 || r.t >= r.len)
                    {
                        int p; do p = rng.i(1, np - 1); while (!automatable(p));
                        r.p = p; r.from = A.get(p); r.to = rng.f(); r.t = 0; r.len = at(8 + rng.f() * 25);
                        if (verbose) printf("   ramp t %.1f s %s %.3f -> %.3f over %.1f s\n", pos / sr, gParams[(size_t)p].name.c_str(), r.from, r.to, r.len / sr);
                    }
                nRamp = pos + at(1);
            }
            for (Ramp& r : ramps)
                if (r.p >= 0 && r.t < r.len)
                {
                    r.t += k;
                    A.set(r.p, (float)(r.from + (r.to - r.from) * std::min(1.0, r.t / r.len)));
                }
            if (gSynth)
            {
                if (pos >= nExpr) { pressTo = rng.f() < 0.5 ? 0.0 : rng.f(); cc1To = rng.f() < 0.5 ? 0.0 : rng.f(); nExpr = pos + at(5 + rng.f() * 10); }
                pressure += (pressTo - pressure) * 0.01; cc1 += (cc1To - cc1) * 0.01;
                A.midi(0xD0, (unsigned char)(pressure * 127.0), 0);
                A.midi(0xB0, 1, (unsigned char)(cc1 * 127.0));
            }
            else if (pos >= nInput) { src.type = rng.i(0, 3); nInput = pos + at(20 + rng.f() * 30); event = true; }
        }

        // Base restored for the final phase: the program in one block, the values in the next
        // (a program change is applied by the audio thread and keeps HOLD / Hold Mode).
        if (baseRestored == 1)
        {
            baseRestored = 2; event = true;
            for (int i = 0; i < np; ++i)
                if (!gParams[(size_t)i].button && i != gQuality && A.get(i) != baseVals[(size_t)i]) A.set(i, baseVals[(size_t)i]);
            if (gSynth)
            {
                A.midi(0xD0, 0, 0); A.midi(0xB0, 1, 0);
                for (unsigned char d : drone) A.midi(0x80, d, 0);
                strikeDrone(A);
            }
        }
        if (pos >= chaosB && baseRestored == 0)
        {
            baseRestored = 1; event = true;
            bpm = 120.0; playing = true; src.type = 0;
            A.prog(cs.prog);
        }
        // Tail: everything off.
        if (pos >= N && pos - k < N)
        {
            event = true;
            if (gSynth) { A.midi(0xB0, 123, 0); for (unsigned char d : drone) A.midi(0x80, d, 0); if (curNote >= 0) A.midi(0x80, (unsigned char)curNote, 0); curNote = -1; }
            else src.type = 3;
        }
        // Periodic notes (Nebula), until the tail.
        if (gSynth && pos < N && cmpEnd < 0)
        {
            if (curNote >= 0 && pos >= noteOff) { A.midi(0x80, (unsigned char)curNote, 0); curNote = -1; event = true; }
            if (pos >= nNote)
            {
                if (curNote >= 0) A.midi(0x80, (unsigned char)curNote, 0);
                curNote = rng.i(48, 72); A.midi(0x90, (unsigned char)curNote, (unsigned char)rng.i(50, 120));
                noteOff = pos + at(0.5 + rng.f() * 2.5); nNote = pos + at(2 + rng.f() * 4); event = true;
            }
        }

        // State check: save, load into the running instance and into a fresh one, compare 20 s.
        if (pos >= stateAt && !stateDone)
        {
            stateDone = true; event = true;
            std::vector<unsigned char> c = A.chunk();
            B = new Inst(sr); C = new Inst(sr);
            B->load(c); C->load(c); A.load(c);
            // 1.82.1: with DUO's BED in it, the project is the same from the second save on (as in stateregress): saved
            // while SET AS BED works, it opens with that finished (BED Sound names the new BED).
            std::vector<unsigned char> want = c;
            const unsigned char duo[4] = {'N', 'D', 'U', 'O'};
            if (std::search(c.begin(), c.end(), duo, duo + 4) != c.end()) { want = B->chunk(); Inst D(sr); D.load(want); if (D.chunk() != want) want.clear(); }
            if (B->chunk() != want) { res.statePass = false; res.why += "state: chunk does not round-trip; "; }
            if (gSynth) { curNote = -1; A.midi(0xB0, 123, 0); strikeDrone(A); strikeDrone(*B); strikeDrone(*C); }
            cmpEnd = pos + cmpLen;
        }

        std::memset(&gTi, 0, sizeof gTi);
        gTi.sampleRate = sr; gTi.tempo = bpm; gTi.ppqPos = ppq;
        gTi.timeSigNumerator = 4; gTi.timeSigDenominator = 4;
        gTi.flags = kVstTempoValid | kVstPpqPosValid | kVstTimeSigValid | (playing ? kVstTransportPlaying : 0);

        if (gSynth) { std::memset(L.data(), 0, 4 * k); std::memset(R.data(), 0, 4 * k); }
        else src.gen(L.data(), R.data(), k, bpm);
        std::vector<float> L3, R3;
        if (B) { std::memcpy(L2.data(), L.data(), 4 * k); std::memcpy(R2.data(), R.data(), 4 * k); L3 = L2; R3 = R2; }
        float* io[2] = {L.data(), R.data()};
        LARGE_INTEGER t0, t1; QueryPerformanceCounter(&t0);
        A.e->processReplacing(A.e, io, io, k);
        QueryPerformanceCounter(&t1);
        an.block(L.data(), R.data(), k, event, (double)(t1.QuadPart - t0.QuadPart) / qf.QuadPart);
        if (B)
        {
            float* io2[2] = {L2.data(), R2.data()};
            float* io3[2] = {L3.data(), R3.data()};
            B->e->processReplacing(B->e, io2, io2, k);
            C->e->processReplacing(C->e, io3, io3, k);
            if (res.statePass && (std::memcmp(L3.data(), L2.data(), 4 * k) || std::memcmp(R3.data(), R2.data(), 4 * k)))
            { res.statePass = false; res.why += "state: reloaded output differs; "; }
            if (pos + k >= cmpEnd)
            {
                if (C->chunk() != B->chunk()) { res.statePass = false; res.why += "state: chunks differ after 20 s; "; }
                delete B; delete C; B = C = nullptr; cmpEnd = -1;
            }
        }
        if (playing) ppq += (double)k * bpm / 60.0 / sr;
        pos += k;
    }

    // ---- evaluation ----
    std::vector<Window>& w = an.wins;
    if (w.back().n < (int64_t)an.winLen / 2) w.pop_back();
    for (const Window& x : w)
        res.dc = std::max(res.dc, std::max(std::fabs(x.sumL / x.n), std::fabs(x.sumR / x.n)));
    const size_t nMain = (size_t)(N / an.winLen), nTail = w.size() - nMain;
    res.firstDb = dbOf(w, 2, 6);
    res.lastDb = dbOf(w, nMain - 5, nMain);
    auto cpuOf = [&](size_t i) { return w[i].cpu / (w[i].n / sr); };
    std::vector<double> c;
    for (size_t i = 1; i < nMain; ++i) c.push_back(cpuOf(i));
    std::vector<double> cs2 = c; std::nth_element(cs2.begin(), cs2.begin() + cs2.size() / 2, cs2.end());
    res.cpuMed = cs2[cs2.size() / 2];
    for (size_t i = 0; i < c.size(); ++i)
    {
        res.cpuMax = std::max(res.cpuMax, c[i]);
        if (i > 0 && c[i] > 3.0 * res.cpuMed && c[i - 1] > 3.0 * res.cpuMed) res.cpuSpike = true;
    }
    std::vector<double> fin;
    for (size_t i = nMain - 6; i < nMain; ++i) fin.push_back(cpuOf(i));
    std::sort(fin.begin(), fin.end());
    const double finMed = fin[fin.size() / 2];
    int over = 0;
    for (size_t i = nMain; i < w.size(); ++i)
    {
        const double r = cpuOf(i) / finMed;
        res.tailRatio = std::max(res.tailRatio, r);
        over = r > 3.0 ? over + 1 : 0;
        if (over >= 2) res.cpuSpike = true;
    }

    const double share = (double)res.bSamples / std::max<int64_t>(1, res.bSamples + res.samples);
    const double expect = (double)(res.out + res.bOut) * share;
    if (!res.finite) res.why += "NaN/Inf; ";
    if (res.peak > 1.995) res.why += "peak > +6 dBFS; ";
    if (res.dc > 0.01) res.why += "DC; ";
    res.expect = expect;
    if ((double)res.bOut > 10.0 + 3.0 * expect) res.why += "clicks at block boundaries; ";
    if (res.lastDb - res.firstDb < -12.0 || res.lastDb - res.firstDb > 6.0 || res.lastDb < -60.0) res.why += "loudness drift; ";
    if (res.cpuSpike) res.why += "CPU not flat; ";
    char pn[16]; snprintf(pn, sizeof pn, "%d%s", cs.prog, cs.spec ? "S" : "");
    printf("%-4s %-6s %6.0f  %7.2f %8.4f %7.1f %7.1f %5lld/%-6.1f %4lld %6.2f %6.2f %5.2f  %-4s  %s %s\n",
           pn, kQn[cs.q], sr, 20.0 * std::log10(res.peak + 1e-30), res.dc, res.firstDb, res.lastDb,
           (long long)res.bOut, expect, (long long)res.evOut, 100.0 * res.cpuMed, 100.0 * res.cpuMax, res.tailRatio,
           res.statePass ? "ok" : "DIFF", res.why.empty() ? "PASS" : "FAIL", res.why.c_str());
    if (verbose)
        for (size_t i = 0; i < w.size(); ++i)
            printf("   win %3zu  %7.1f dB  dc %+.5f %+.5f  cpu %.3f %%\n", i, dbOf(w, i, i + 1), w[i].sumL / w[i].n, w[i].sumR / w[i].n, 100.0 * cpuOf(i));
    fflush(stdout);
    return res;
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: soaktest <dll> [quick|full] [sr=<Hz>] [prog=<n>] [q=<0..2>] [verbose]\n"); return 2; }
    gMain = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    if (!gMain) { printf("cannot load %s\n", argv[1]); return 2; }
    bool full = false, verbose = false; double fSr = 0; int fProg = -1, fQ = -1;
    for (int a = 2; a < argc; ++a)
    {
        if (!std::strcmp(argv[a], "full")) full = true;
        else if (!std::strcmp(argv[a], "verbose")) verbose = true;
        else if (!std::strncmp(argv[a], "sr=", 3)) fSr = std::atof(argv[a] + 3);
        else if (!std::strncmp(argv[a], "prog=", 5)) fProg = std::atoi(argv[a] + 5);
        else if (!std::strncmp(argv[a], "q=", 2)) fQ = std::atoi(argv[a] + 2);
    }
    int probeProgs = 0;
    {
        Inst probe(44100.0);
        gSynth = (probe.e->flags & effFlagsIsSynth) != 0;
        probeProgs = probe.e->numPrograms;
        scanParams(probe);
        char name[256] = {}; probe.e->dispatcher(probe.e, effGetEffectName, 0, 0, name, 0);
        int nAuto = 0, nSw = 0, nCh = 0;
        for (int i = 0; i < probe.e->numParams; ++i) { nAuto += automatable(i); nSw += gParams[(size_t)i].sw; nCh += gParams[(size_t)i].choice; }
        printf("%s %d: %d params (%d automated floats, %d switches, %d choices), %d programs, %s mode, MXCSR %04x\n",
               name, (int)probe.e->dispatcher(probe.e, effGetVendorVersion, 0, 0, nullptr, 0), probe.e->numParams,
               nAuto, nSw, nCh, probe.e->numPrograms, full ? "full" : "quick", _mm_getcsr());
        if (gQuality < 0) { printf("no Quality parameter\n"); return 2; }
    }
    // Heavy and typical programs. Nebula: Init, 21 (heaviest 1.9), 25 (1.12.2), 31 ABY Sunken Choir,
    // 39 EXP Pressure Glow; 1.15 (Phase 21): + 43 GRN Glitter Rain (Grain cloud on, random pitch)
    // when the DLL has it. FX: Init, 6 Fifth Cathedral, 9 DRUMS Tape Crush, 15 SYNTH Dub Delay,
    // 20 FX Evolving Drift; FX 1.4 (Phase 22): + 21 DRUMS Grain Scatter (Grain cloud on) when the DLL has it.
    const int progsN[6] = {0, 21, 25, 31, 39, 43}, progsF[6] = {0, 6, 9, 15, 20, 21};
    const int* progs = gSynth ? progsN : progsF;
    const int nProgs = (gSynth && probeProgs > 43) || (!gSynth && probeProgs > 21) ? 6 : 5;
    std::vector<Case> cases;
    if (full)
    {
        for (double sr : {44100.0, 48000.0, 96000.0})
            for (int p = 0; p < nProgs; ++p)
                for (int q = 0; q < 3; ++q) cases.push_back({progs[p], q, sr});
        // Nebula 1.16 / FX 1.5: + Spectral Freeze cases (program 1 of the list: Nebula 21, FX 6).
        if (gFrzMode >= 0)
            for (double sr : {44100.0, 48000.0, 96000.0})
                for (int q = 0; q < 3; ++q) cases.push_back({progs[1], q, sr, true});
        // Nebula 1.18: + Strings cases (45 SYM Glass Harp) when the DLL has them.
        if (gSynth && probeProgs > 45)
            for (double sr : {44100.0, 48000.0, 96000.0})
                for (int q = 0; q < 3; ++q) cases.push_back({45, q, sr});
        // Nebula 1.20: + Texture cases (50 TEX Choir Veil: the Choir WAV on every voice) when the DLL has them.
        if (gSynth && probeProgs > 50)
            for (double sr : {44100.0, 48000.0, 96000.0})
                for (int q = 0; q < 3; ++q) cases.push_back({50, q, sr});
        // FX 1.7: + Strings cases (30 SYNTH Sympathy, 3 Oct) when the DLL has them.
        if (!gSynth && probeProgs > 30)
            for (double sr : {44100.0, 48000.0, 96000.0})
                for (int q = 0; q < 3; ++q) cases.push_back({30, q, sr});
    }
    else
    {
        cases = {{0, 0, 44100.0}, {progs[1], 1, 48000.0}, {progs[4], 2, 96000.0}};
        if (nProgs > 5) cases.push_back({progs[5], 1, 44100.0});   // Grain case
        if (gFrzMode >= 0) cases.push_back({0, 1, 44100.0, true});   // Spectral Freeze case
        if (gSynth && probeProgs > 45) cases.push_back({45, 1, 44100.0});   // Strings case (1.18)
        if (gSynth && probeProgs > 50) cases.push_back({50, 1, 44100.0});   // Texture case (1.20)
        if (!gSynth && probeProgs > 30) cases.push_back({30, 1, 44100.0});  // Strings case (FX 1.7)
    }
    // Click detector self-test: a -26 dBFS 110 Hz sine in random blocks; a 0.01 step (-40 dBFS)
    // at the start of 10 blocks must be found there, the clean signal must give none.
    {
        Result clean, stepped; Analyzer a1(44100.0, &clean), a2(44100.0, &stepped);
        Rng r(5); std::vector<float> l(512), l2(512); double ph = 0; float off = 0; int b = 0;
        for (int64_t p = 0; p < 3 * 44100; ++b)
        {
            const int k = r.i(32, 512);
            if (b % 20 == 10) off += 0.01f;
            for (int i = 0; i < k; ++i) { l[i] = 0.05f * (float)std::sin(ph); ph += 6.283185307 * 110.0 / 44100.0; l2[i] = l[i] + off; }
            a1.block(l.data(), l.data(), k, false, 0.0); a2.block(l2.data(), l2.data(), k, false, 0.0);
            p += k;
        }
        const bool ok = clean.bOut + clean.out == 0 && stepped.bOut >= 16 && stepped.out == 0;
        printf("click detector self-test: clean %lld, a step every 20th block -> %lld at boundaries (2 channels), %lld elsewhere: %s\n",
               (long long)(clean.bOut + clean.out), (long long)stepped.bOut, (long long)stepped.out, ok ? "ok" : "FAIL");
        if (!ok) { printf("RESULT FAIL\n"); return 1; }
    }
    const double T = full ? 600.0 : 300.0, tail = full ? 120.0 : 60.0;
    printf("prog Q          sr  peakdB    maxDC  firstdB  lastdB  bnd/expect  ev  cpu%%med  max%%  tail  state result\n");
    int fails = 0, run = 0; int64_t sumB = 0; double sumE = 0.0;
    for (const Case& c : cases)
    {
        if ((fSr > 0 && c.sr != fSr) || (fProg >= 0 && c.prog != fProg) || (fQ >= 0 && c.q != fQ)) continue;
        ++run;
        const Result r = runCase(c, T, tail, verbose);
        if (!r.why.empty()) ++fails;
        sumB += r.bOut; sumE += r.expect;
    }
    const bool aggOk = sumE < 20.0 || (double)sumB <= 1.5 * sumE;
    printf("block-boundary outliers over all cases: %lld vs %.1f expected (ratio %.2f, limit 1.5): %s\n",
           (long long)sumB, sumE, sumE > 0 ? sumB / sumE : 0.0, aggOk ? "ok" : "FAIL");
    if (!aggOk) ++fails;
    printf("%d cases, %d fail\nRESULT %s\n", run, fails, fails || !run ? "FAIL" : "PASS");
    return fails || !run ? 1 : 0;
}
