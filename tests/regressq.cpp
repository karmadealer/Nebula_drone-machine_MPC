// 1.12.2 bit-exact check across Quality modes: renders two Nebula builds and compares them
// sample by sample (memcmp), like-for-like (same block size on both sides, so a program that
// already differs between block sizes is still compared fairly).
//   Quality Eco / Normal / High (set after the program) x every factory program (0..numPrograms-1)
//   x block sizes 128 and 37: 3-note chord, 2 s on + 2 s release.
//   + the manual's worst case (8 notes x unison 7, min9 drone voices, Lush, 8 mod slots, Gravity,
//     Flyby, CONSTELL max density, every FX on) in each Quality x block 128 / 37 / 512, 6 s.
//   + Quality switched while playing (Normal -> High -> Eco -> Normal) on program 21.
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/regressq.cpp -o <tmp>/regressq.exe
// Run:   regressq.exe <reference.dll> <new.dll> [level]
//   1.51 `level`: the new build plays each program at the reference's Master (program levels may
//   differ, everything else must be bit-identical); the programs whose level differs are counted.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cmath>
#include "mpc_vst2_abi.h"
#include "progmap.h"   // 1.48: programs by their 1.47 numbers, found by name

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
typedef AEffect* (*MainFn)(audioMasterCallback);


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
    int blk;
    Inst(MainFn m, int block) : blk(block)
    {
        e = m(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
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
    void notes(const unsigned char* nn, int c, bool on, int vel)
    {
        VstMidiEvent ev[8] = {}; VstEvent* p[8];
        for (int i = 0; i < c; ++i)
        {
            ev[i].type = kVstMidiType; ev[i].byteSize = sizeof ev[i];
            ev[i].midiData[0] = (char)(on ? 0x90 : 0x80); ev[i].midiData[1] = (char)nn[i]; ev[i].midiData[2] = (char)vel;
            p[i] = (VstEvent*)&ev[i];
        }
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[8]; } evs = {c, 0, {}};
        for (int i = 0; i < c; ++i) evs.ev[i] = p[i];
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    void render(int frames, std::vector<float>& out)
    {
        float l[512], r[512]; float* o[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        for (int done = 0; done + blk <= frames; done += blk)
        {
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            e->processReplacing(e, in, o, blk);
            out.insert(out.end(), l, l + blk); out.insert(out.end(), r, r + blk);
        }
    }
};

static const float kQ[3] = {0.0f, 0.5f, 1.0f};
static const char* kQName[3] = {"Eco", "Normal", "High"};

static std::vector<float> progRun(MainFn m, int prog, int q, int blk, float master = -1.0f, float* got = nullptr)
{
    Inst in(m, blk);
    in.e->dispatcher(in.e, effSetProgram, 0, nebProg(in.e, prog), nullptr, 0);
    if (got) *got = in.e->getParameter(in.e, 0);
    if (master >= 0.0f) in.e->setParameter(in.e, 0, master);   // 1.51 level mode
    in.set("Quality", kQ[q]);
    std::vector<float> out;
    const unsigned char n[3] = {48, 55, 62};
    in.notes(n, 3, true, 100);
    in.render(44100 * 2, out);
    in.notes(n, 3, false, 100);
    in.render(44100 * 2, out);
    return out;
}

static std::vector<float> worstRun(MainFn m, int q, int blk)
{
    Inst in(m, blk);
    in.e->dispatcher(in.e, effSetProgram, 0, nebProg(in.e, 0), nullptr, 0);
    in.set("Voices", 1.0f); in.set("Unison", 1.0f);
    in.set("Drone Voices", 1.0f); in.set("Chord Level", 1.0f);
    { const int i = in.P("Rev Mode"); in.e->setParameter(in.e, i, choiceNorm(in.e, i, 1)); }   // Lush by index (1.66: Vast appended)
    in.set("Shimmer", 0.8f); in.set("Bloom", 1.0f);
    in.set("Tape Drive", 0.6f); in.set("Ensemble", 0.6f); in.set("Dly Mix", 0.4f);
    in.set("Memory", 0.6f); in.set("Dream", 0.6f);
    for (int s = 1; s <= 8; ++s)
    {
        char n[32];
        std::snprintf(n, sizeof n, "Mod%d Src", s);   { const int i = in.P(n); in.e->setParameter(in.e, i, choiceNorm(in.e, i, s % 4 + 1)); }   // 1.37: by index (the list grew; = the 1.36 choice of (s % 4 + 1) / 8)
        std::snprintf(n, sizeof n, "Mod%d Dest", s);  { const int i = in.P(n); in.e->setParameter(in.e, i, choiceNorm(in.e, i, s)); }
        std::snprintf(n, sizeof n, "Mod%d Depth", s); in.set(n, 0.85f);
    }
    in.set("Gravity", 1.0f);
    in.set("CONSTELL", 1.0f); in.set("Star Density", 1.0f); in.set("Star Level", 0.8f);
    in.set("Star Sync", 0.0f); in.set("Star Rate", 0.0f);
    in.set("Quality", kQ[q]);
    const unsigned char notes[8] = {36, 43, 48, 52, 55, 60, 64, 67};
    in.notes(notes, 8, true, 110);
    in.set("FLYBY", 1.0f);
    std::vector<float> out;
    in.render(44100 * 4, out);
    in.notes(notes, 8, false, 110);
    in.render(44100 * 2, out);
    return out;
}

static std::vector<float> switchRun(MainFn m, int blk)
{
    Inst in(m, blk);
    in.e->dispatcher(in.e, effSetProgram, 0, nebProg(in.e, 21), nullptr, 0);
    in.set("Tape Drive", 0.7f);
    std::vector<float> out;
    const unsigned char n[4] = {45, 52, 57, 64};
    in.notes(n, 4, true, 90);
    in.render(44100, out); in.set("Quality", 1.0f);
    in.render(44100, out); in.set("Quality", 0.0f);
    in.render(44100, out); in.set("Quality", 0.5f);
    in.render(44100, out);
    return out;
}

static bool same(const std::vector<float>& a, const std::vector<float>& b)
{ return a.size() == b.size() && !a.empty() && std::memcmp(a.data(), b.data(), a.size() * 4) == 0; }

int main(int argc, char** argv)
{
    if (argc < 3) { printf("usage: regressq <reference.dll> <new.dll>\n"); return 2; }
    MainFn a = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    MainFn b = (MainFn)GetProcAddress(LoadLibraryA(argv[2]), "VSTPluginMain");
    if (!a || !b) { printf("cannot load the DLLs\n"); return 2; }
    int np = 0; { Inst t(a, 128); np = t.e->numPrograms; }
    const bool level = argc > 3 && !std::strcmp(argv[3], "level");
    int bad = 0, runs = 0, lv = 0;
    for (int q = 0; q < 3; ++q)
        for (int blk : {128, 37})
            for (int p = 0; p < np; ++p)
            {
                ++runs;
                float ma = -1.0f, mb = -1.0f;
                const auto x = progRun(a, p, q, blk, -1.0f, &ma);
                const auto y = level ? progRun(b, p, q, blk, ma, &mb) : progRun(b, p, q, blk);
                if (level && q == 0 && blk == 128 && ma != mb) ++lv;
                if (!same(x, y)) { printf("DIFF %s program %d block %d\n", kQName[q], p, blk); ++bad; }
            }
    for (int q = 0; q < 3; ++q)
        for (int blk : {128, 37, 512})
        {
            ++runs;
            if (!same(worstRun(a, q, blk), worstRun(b, q, blk))) { printf("DIFF %s worst case block %d\n", kQName[q], blk); ++bad; }
        }
    for (int blk : {128, 37}) { ++runs; if (!same(switchRun(a, blk), switchRun(b, blk))) { printf("DIFF Quality switch block %d\n", blk); ++bad; } }
    if (level) printf("level mode: %d programs play at another Master (forced to the reference's)\n", lv);
    if (bad) printf("RESULT FAIL (%d of %d runs differ)\n", bad, runs);
    else printf("RESULT PASS: %d runs bit-identical (%d programs x Eco/Normal/High x blocks 128/37, worst case x 3 x 3 blocks, Quality switch)\n", runs, np);
    return bad;
}
