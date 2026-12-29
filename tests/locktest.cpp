// 1.24 MUTATE locks harness: Lock Osc / Lock Filter / Lock FX / Lock Mod.
// Drives nebula.dll through the VST2 ABI; finds parameters by name.
// Usage: locktest <nebula.dll> [<1.23 reference nebula_123.dll>]
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/locktest.cpp
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{ return op == audioMasterVersion ? 2400 : 0; }

typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn g_main, g_ref;
static const int B = 128;
static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

struct Inst
{
    AEffect* e;
    explicit Inst(MainFn fn = nullptr)
    {
        e = (fn ? fn : g_main)(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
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
    void render(int frames, std::vector<float>& L, std::vector<float>& R)
    {
        float l[512], r[512]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        for (int done = 0; done < frames; )
        {
            const int n = std::min(B, frames - done);
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            e->processReplacing(e, in, out, n);
            L.insert(L.end(), l, l + n); R.insert(R.end(), r, r + n);
            done += n;
        }
    }
    void run(int frames) { std::vector<float> L, R; render(frames, L, R); }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, p, nullptr, 0); }
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
    void chord() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 64, 100); }
    // Value texts follow the history once a block has run (as on the MPC, which keeps processing).
    std::string text(int i) { run(B); char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    std::vector<float> params() { std::vector<float> v; for (int i = 0; i < e->numParams; ++i) v.push_back(get(i)); return v; }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + n);
    }
    void load(std::vector<unsigned char>& c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
    void toggle(int i) { set(i, get(i) >= 0.5f ? 0.0f : 1.0f); }
};

static int P(const char* name)
{
    static Inst* in = nullptr;
    if (!in) in = new Inst;
    for (int i = 0; i < in->e->numParams; ++i)
    {
        char buf[256] = {};
        in->e->dispatcher(in->e, effGetParamName, i, 0, buf, 0);
        if (!std::strcmp(buf, name)) return i;
    }
    printf("parameter %s not found\n", name);
    std::exit(2);
}

static int iMut, iBack, iFwd, iLock[4];
static bool isButtonOrLock(int i)
{
    return i == iMut || i == iBack || i == iFwd || i == iLock[0] || i == iLock[1] || i == iLock[2] || i == iLock[3];
}

// The families, by parameter name (Mutate Harm adds the harmony set, which no lock keeps).
static std::vector<int> family(int f)
{
    static const char* osc[] = {"Osc1 Wave", "Osc1 Morph", "Osc1 Level", "Osc2 Wave", "Osc2 Morph", "Osc2 Level",
                                "Osc2 Oct", "Osc2 Semi", "Osc2 Fine", "Detune", "Spread", "Sub Level",
                                "Noise Level", "Noise Tone", "Drone Voices", "Chord Level",
                                "Tex Mix", "Tex Scan", "Tex Pos", "Tex Tone",   // 1.36: + Texture
                                "Cross FM", "XFM Tone", "XFM Mode", "Sub1 Level", "Sub1 Div", "Sub2 Level", "Sub2 Div",
                                nullptr};   // 1.55: + Cross FM, subharmonics
    static const char* flt[] = {"Air", "Cutoff", "Resonance", "LFO Rate", "LFO Depth", "Vowel", "Vowel Move",
                                "Fmt Shift", "Formant Mix", "Reso Mix", "Reso Decay", "Reso Bright",
                                "Flt Mode", "Flt2 Mode", "Flt2 Offset", "Flt2 Reso", "Flt Route", "Flt FM",
                                nullptr};   // 1.55: + multimode filter
    static const char* fx[] = {"Tape Drive", "Ensemble", "Ens Depth", "Dly Feedbk", "Dly Tone", "Dly Mix",
                               "Rev Size", "Damping", "Bloom", "Shimmer", "Rev Mix",
                               "Drop Density", "Scene Amt", "Water Depth", "Water Width", "Drop Notes", "Mono Freq",
                               "Shim Blend", "Shim Mode",
                               nullptr};   // 1.36: + Water, Mono Freq; 1.55: + Shim Blend / Mode
    static const char* harm[] = {"Root", "Scale", "Tuning", "Voicing", "Chord Oct", "Harm Drift", nullptr};
    std::vector<int> v;
    if (f == 3)
    {
        for (int l = 1; l <= 4; ++l)
        {
            v.push_back(P(("LFO" + std::to_string(l) + " Shape").c_str()));
            v.push_back(P(("LFO" + std::to_string(l) + " Rate").c_str()));
        }
        for (int m = 1; m <= 8; ++m)
            for (const char* s : {" Src", " Dest", " Depth"}) v.push_back(P(("Mod" + std::to_string(m) + s).c_str()));
        for (const char* s : {"Pulse", "Pulse Shape", "Pulse Width", "Strum", "Strum Mode", "Strum Ring"}) v.push_back(P(s));   // 1.36
        for (const char* s : {"Atk Curve", "Rel Curve", "Amp Sustain", "Amp Decay"}) v.push_back(P(s));   // 1.55: envelope
        return v;
    }
    const char** t = f == 0 ? osc : f == 1 ? flt : f == 2 ? fx : harm;
    for (; *t; ++t) v.push_back(P(*t));
    return v;
}

static bool in(const std::vector<int>& v, int i) { return std::find(v.begin(), v.end(), i) != v.end(); }

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: locktest <nebula.dll> [<1.23 nebula_123.dll>]\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");
    if (argc > 2)
    {
        HMODULE hr = LoadLibraryA(argv[2]);
        if (!hr) { printf("cannot load %s\n", argv[2]); return 2; }
        g_ref = (MainFn)GetProcAddress(hr, "VSTPluginMain");
    }
    iMut = P("MUTATE"); iBack = P("MUT BACK"); iFwd = P("MUT FWD");
    const char* lockNames[4] = {"Lock Osc", "Lock Filter", "Lock FX", "Lock Mod"};
    for (int k = 0; k < 4; ++k) iLock[k] = P(lockNames[k]);
    const int iAmt = P("Mutate Amt"), iHarm = P("Mutate Harm"), iCap = P("CAPTURE");
    std::vector<int> fam[5];
    for (int f = 0; f < 5; ++f) fam[f] = family(f);

    // (1) Layout, defaults, texts.
    {
        Inst a;
        CHECK(iLock[0] == iFwd + 1 && iLock[1] == iFwd + 2 && iLock[2] == iFwd + 3 && iLock[3] == iFwd + 4
              && a.e->numParams >= iFwd + 5, "Lock Osc / Filter / FX / Mod appended after MUT FWD");
        bool ok = true;
        for (int k = 0; k < 4; ++k) ok = ok && a.get(iLock[k]) == 0.0f && a.text(iLock[k]) == "Off";
        a.set(iLock[0], 1.0f);
        CHECK(ok && a.text(iLock[0]) == "On", "defaults Off, value texts Off / On");
    }

    const int progs[] = {0, 2, 7, 15, 31, 47, 58};
    const float amts[] = {1.0f, 0.4f};
    const int presses = 12;

    // (2) Every lock Off = 1.23: the same presses give the same parameters, bit for bit.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : progs) for (float am : amts) for (int hm = 0; hm < 2; ++hm)
        {
            Inst a, r(g_ref);
            a.prog(p); r.prog(p);
            a.set(iAmt, am); r.set(iAmt, am); a.set(iHarm, (float)hm); r.set(iHarm, (float)hm);
            for (int k = 0; k < presses; ++k)
            {
                a.toggle(iMut); r.toggle(iMut);
                for (int i = 0; i < r.e->numParams; ++i)
                    if (!isButtonOrLock(i) && a.get(i) != r.get(i)) same = false;
            }
            ++runs;
        }
        char msg[160]; std::snprintf(msg, sizeof msg, "locks Off: %d runs x %d presses give the 1.23 parameters bit for bit", runs, presses);
        CHECK(same, msg);
    }
    else printf("SKIP  1.23 comparison (no reference DLL)\n");

    // (3) Unlocked presses only touch the four families (+ harmony with Mutate Harm).
    {
        bool ok = true;
        for (int p : progs) for (int hm = 0; hm < 2; ++hm)
        {
            Inst a; a.prog(p); a.set(iAmt, 1.0f); a.set(iHarm, (float)hm);
            const auto p0 = a.params();
            for (int k = 0; k < presses; ++k) a.toggle(iMut);
            for (int i = 0; i < a.e->numParams; ++i)
                if (!isButtonOrLock(i) && a.get(i) != p0[i] && i != iAmt && i != iHarm)
                {
                    bool known = in(fam[0], i) || in(fam[1], i) || in(fam[2], i) || in(fam[3], i) || (hm && in(fam[4], i));
                    if (!known) { char b[64] = {}; a.e->dispatcher(a.e, effGetParamName, i, 0, b, 0); printf("      outside the families: %s\n", b); ok = false; }
                }
        }
        CHECK(ok, "MUTATE writes only Osc / Filter / FX / Mod parameters (and the harmony with Mutate Harm)");
    }

    // (4) Each lock alone (and all four): the locked family keeps its values at every press; every
    //     other parameter gets exactly what the unlocked instance gets.
    for (int mask : {1, 2, 4, 8, 5, 15})
    {
        bool kept = true, others = true, changedSome = false;
        for (int p : progs) for (int hm = 0; hm < 2; ++hm)
        {
            Inst a, u;
            a.prog(p); u.prog(p);
            for (Inst* x : {&a, &u}) { x->set(iAmt, 1.0f); x->set(iHarm, (float)hm); }
            for (int k = 0; k < 4; ++k) if (mask & (1 << k)) a.set(iLock[k], 1.0f);
            const auto p0 = a.params();
            for (int k = 0; k < presses; ++k)
            {
                a.toggle(iMut); u.toggle(iMut);
                for (int i = 0; i < a.e->numParams; ++i)
                {
                    if (isButtonOrLock(i)) continue;
                    bool locked = false;
                    for (int f = 0; f < 4; ++f) if ((mask & (1 << f)) && in(fam[f], i)) locked = true;
                    if (locked) { if (a.get(i) != p0[i]) kept = false; }
                    else
                    {
                        if (a.get(i) != u.get(i)) others = false;
                        if (a.get(i) != p0[i]) changedSome = true;
                    }
                }
            }
        }
        char msg[200];
        std::snprintf(msg, sizeof msg, "locks %s%s%s%s: locked families unchanged, the others as unlocked",
                      mask & 1 ? "Osc " : "", mask & 2 ? "Filter " : "", mask & 4 ? "FX " : "", mask & 8 ? "Mod " : "");
        CHECK(kept && others && (mask == 15 ? true : changedSome), msg);
    }

    // (5) All four locked, Mutate Harm Off: a press changes nothing and adds no history step;
    //     with Mutate Harm On only the harmony moves.
    {
        Inst a; a.prog(2); a.set(iAmt, 1.0f);
        for (int k = 0; k < 4; ++k) a.set(iLock[k], 1.0f);
        const auto p0 = a.params();
        for (int k = 0; k < 6; ++k) a.toggle(iMut);
        bool same = true;
        for (int i = 0; i < a.e->numParams; ++i) if (!isButtonOrLock(i) && a.get(i) != p0[i]) same = false;
        CHECK(same && a.text(iBack) == "None", "all locked, Harm Off: MUTATE changes nothing, no history step");
        a.set(iHarm, 1.0f);
        const auto p1 = a.params();
        for (int k = 0; k < 6; ++k) a.toggle(iMut);
        bool onlyHarm = true, moved = false;
        for (int i = 0; i < a.e->numParams; ++i)
            if (!isButtonOrLock(i) && a.get(i) != p1[i]) { if (in(fam[4], i)) moved = true; else onlyHarm = false; }
        CHECK(onlyHarm && moved, "all locked, Harm On: only Root / Scale / Tuning / Voicing / Chord Oct / Harm Drift move");
    }

    // (6) BACK / FWD with locks: undo restores exactly; locks are not part of a step.
    {
        Inst a; a.prog(7); a.set(iAmt, 1.0f); a.set(iLock[1], 1.0f);
        const auto p0 = a.params();
        a.toggle(iMut); const auto p1 = a.params();
        a.set(iLock[1], 0.0f); a.set(iLock[2], 1.0f);
        a.toggle(iBack);
        bool back0 = true;
        for (int i = 0; i < a.e->numParams; ++i) if (!isButtonOrLock(i) && a.get(i) != p0[i]) back0 = false;
        a.toggle(iFwd);
        bool fwd1 = true;
        for (int i = 0; i < a.e->numParams; ++i) if (!isButtonOrLock(i) && a.get(i) != p1[i]) fwd1 = false;
        CHECK(back0 && fwd1 && a.get(iLock[1]) == 0.0f && a.get(iLock[2]) == 1.0f, "BACK / FWD after a locked press restore exactly and leave the locks as set");
    }

    // (7) Locks are settings: a program change keeps them, a project keeps them, CAPTURE ignores them,
    //     and they do not change the sound.
    {
        Inst a; a.set(iLock[0], 1.0f); a.set(iLock[3], 1.0f);
        a.prog(5);
        CHECK(a.get(iLock[0]) == 1.0f && a.get(iLock[3]) == 1.0f && a.get(iLock[1]) == 0.0f, "a program change keeps the locks");
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(b.get(iLock[0]) == 1.0f && b.get(iLock[3]) == 1.0f && b.get(iLock[1]) == 0.0f && b.get(iLock[2]) == 0.0f, "a project keeps the locks");

        Inst k; k.prog(0); k.chord(); k.run(44100);
        k.toggle(iCap); k.run(B * 4);
        for (int q = 0; q < 4; ++q) k.set(iLock[q], 1.0f);
        k.run(B * 4);
        CHECK(k.text(iCap) == "Exact", "CAPTURE stays Exact when locks change");

        std::vector<float> L0, R0, L1, R1;
        Inst s0, s1; s0.prog(3); s1.prog(3);
        for (int q = 0; q < 4; ++q) s1.set(iLock[q], 1.0f);
        s0.chord(); s1.chord();
        s0.render(44100 * 2, L0, R0); s1.render(44100 * 2, L1, R1);
        CHECK(L0 == L1 && R0 == R1, "locks On / Off: the same sound bit for bit");
    }

    // (8) A 1.23 project loaded over an instance with locks On: every lock Off.
    if (g_ref)
    {
        Inst r(g_ref); r.prog(4); r.run(B);
        auto c = r.chunk();
        Inst a; for (int q = 0; q < 4; ++q) a.set(iLock[q], 1.0f);
        a.load(c); a.run(B);
        bool off = true;
        for (int q = 0; q < 4; ++q) off = off && a.get(iLock[q]) == 0.0f;
        bool same = true;
        for (int i = 0; i < r.e->numParams; ++i) if (!isButtonOrLock(i) && a.get(i) != r.get(i)) same = false;
        CHECK(off && same, "1.23 project: same parameters, every lock Off");
    }

    printf("RESULT %s", fails ? "FAIL" : "PASS");
    if (fails) printf(" (%d)", fails);
    printf("\n");
    return fails ? 1 : 0;
}
