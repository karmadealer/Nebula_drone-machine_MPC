// 1.23 MUTATE history harness: MUT BACK / MUT FWD (undo / redo of the last 8 mutations).
// Drives nebula.dll through the VST2 ABI; finds parameters by name.
// Usage: undotest <nebula.dll> [<1.22 reference nebula_ref.dll>]
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/undotest.cpp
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

static float maxStep(const std::vector<float>& a, size_t from, size_t to)
{ float m = 0; for (size_t i = from + 1; i < to && i < a.size(); ++i) m = std::max(m, std::fabs(a[i] - a[i - 1])); return m; }

// Parameters equal except the three buttons (whose On / Off look means nothing) and, from 418 on, the 1.73 SOUNDS
// page (what it shows follows the program at the next block).
static int iMut, iBack, iFwd;
static bool sameSound(const std::vector<float>& a, const std::vector<float>& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size() && i < 418; ++i)
        if ((int)i != iMut && (int)i != iBack && (int)i != iFwd && a[i] != b[i]) return false;
    return true;
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: undotest <nebula.dll> [<1.22 nebula_ref.dll>]\n"); return 2; }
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
    const int iAmt = P("Mutate Amt"), iHarm = P("Mutate Harm"), iAtk = P("Amp Attack"), iCap = P("CAPTURE");
    const int iWW = P("Water Width");
    auto press = [&](Inst& in) { in.toggle(iMut); };
    auto back = [&](Inst& in) { in.toggle(iBack); };
    auto fwd = [&](Inst& in) { in.toggle(iFwd); };

    // (1) Layout, defaults, texts.
    {
        Inst in;
        CHECK(iBack == iWW + 1 && iFwd == iWW + 2, "MUT BACK / MUT FWD appended after Water Width");
        CHECK(in.get(iBack) == 0.0f && in.get(iFwd) == 0.0f, "defaults Off");
        CHECK(in.text(iBack) == "None" && in.text(iFwd) == "None" && in.text(iCap) == "Tap", "value texts None while the history is empty, CAPTURE Tap (1.83)");
    }

    // (2) Empty history: BACK / FWD change nothing; a press of MUTATE at Amt 0 adds no step.
    {
        Inst in; in.prog(2);
        const auto p0 = in.params();
        back(in); fwd(in); back(in);
        CHECK(sameSound(in.params(), p0), "empty history: BACK / FWD change no parameter");
        in.set(iAmt, 0.0f); press(in);
        CHECK(in.text(iBack) == "None", "MUTATE at Amt 0 (nothing changed) adds no step");
    }

    // (3) Undo / redo walk: 3 presses, BACK x4, FWD x4 land exactly on the stored parameter sets.
    {
        Inst in; in.prog(0); in.set(iAmt, 1.0f);
        std::vector<std::vector<float>> st{in.params()};
        for (int k = 0; k < 3; ++k) { press(in); st.push_back(in.params()); }
        CHECK(in.text(iBack) == "3 steps" && in.text(iFwd) == "None", "after 3 presses: BACK 3 steps, FWD None");
        bool ok = true;
        for (int k = 2; k >= 0; --k) { back(in); ok = ok && sameSound(in.params(), st[(size_t)k]); }
        back(in); ok = ok && sameSound(in.params(), st[0]);
        CHECK(ok, "BACK x3 returns to each earlier parameter set exactly, a 4th BACK does nothing");
        CHECK(in.text(iBack) == "None" && in.text(iFwd) == "3 steps", "at the start: BACK None, FWD 3 steps");
        for (int k = 1; k <= 3; ++k) { fwd(in); ok = ok && sameSound(in.params(), st[(size_t)k]); }
        fwd(in); ok = ok && sameSound(in.params(), st[3]);
        CHECK(ok, "FWD x3 redoes each step exactly, a 4th FWD does nothing");
    }

    // (4) MUTATE after BACK drops the redo steps and continues the press counter (deterministic).
    {
        auto seq = [&](Inst& in) {
            in.prog(4); in.set(iAmt, 0.8f);
            press(in); press(in); press(in);
            back(in); back(in);
            press(in);
        };
        Inst a; seq(a);
        CHECK(a.text(iFwd) == "None" && a.text(iBack) == "2 steps", "MUTATE after BACK x2: redo dropped, BACK 2 steps");
        Inst b; b.prog(4); b.set(iAmt, 0.8f); press(b); press(b); press(b);
        const auto p3 = b.params();
        CHECK(!sameSound(a.params(), p3), "the new press is a new variation (not the undone one)");
        Inst c; seq(c);
        CHECK(sameSound(a.params(), c.params()), "same presses (incl. BACK) in a fresh instance = same parameters");
        back(a);
        Inst d; d.prog(4); d.set(iAmt, 0.8f); press(d);
        CHECK(sameSound(a.params(), d.params()), "BACK after the new press returns to the step before it");
    }

    // (5) History of 8: 10 presses, BACK x9 stops at the parameters after press 2.
    {
        Inst in; in.prog(1); in.set(iAmt, 0.6f);
        std::vector<std::vector<float>> st{in.params()};
        for (int k = 0; k < 10; ++k) { press(in); st.push_back(in.params()); }
        CHECK(in.text(iBack) == "8 steps", "10 presses: 8 steps kept");
        for (int k = 0; k < 9; ++k) back(in);
        CHECK(sameSound(in.params(), st[2]), "BACK x9 stops at the oldest kept step (after press 2)");
    }

    // (6) Edits to a parameter MUTATE never touches survive BACK / FWD; a mutated one returns.
    {
        Inst in; in.prog(0); in.set(iAmt, 1.0f);
        const auto p0 = in.params();
        press(in);
        in.set(iAtk, 0.123f);
        back(in);
        auto p = in.params();
        const float atk = p[(size_t)iAtk]; p[(size_t)iAtk] = p0[(size_t)iAtk];
        CHECK(atk == 0.123f && sameSound(p, p0), "BACK restores the mutated parameters and keeps a later Amp Attack edit");
    }

    // (7) Project round trip: the history and its position come back; BACK / FWD and the next
    //     MUTATE give the same parameters as in the original instance. Loading is never a press.
    {
        Inst a; a.prog(3); a.set(iAmt, 0.9f); a.set(iHarm, 1.0f);
        std::vector<std::vector<float>> st{a.params()};
        for (int k = 0; k < 4; ++k) { press(a); st.push_back(a.params()); }
        back(a);                                       // at step 3, one redo step
        a.run(B * 4);
        auto c = a.chunk();
        const auto pa = a.params();
        Inst b; b.prog(7); b.set(iAmt, 1.0f); press(b); press(b);   // another history
        b.toggle(iBack); b.toggle(iFwd);               // and other button states
        b.load(c); b.run(B * 4);
        CHECK(sameSound(b.params(), pa), "project load: parameters as saved (MUT BACK / FWD values are not presses)");
        CHECK(b.text(iBack) == "3 steps" && b.text(iFwd) == "1 step", "project load: history position restored (3 back, 1 fwd)");
        back(b);
        CHECK(sameSound(b.params(), st[2]), "after reload: BACK -> the parameters after press 2");
        fwd(b); fwd(b);
        CHECK(sameSound(b.params(), st[4]), "after reload: FWD x2 -> the parameters after press 4");
        back(a); fwd(a); fwd(a);
        a.set(iAmt, 0.5f); b.set(iAmt, 0.5f); a.set(iHarm, 0.0f); b.set(iHarm, 0.0f);
        press(a); press(b);
        CHECK(sameSound(a.params(), b.params()), "after reload: the next MUTATE = the original instance's next MUTATE");
        // Saving right after the load returns the same bytes; a chunk whose buttons are On loads
        // without any press.
        Inst e; e.load(c);
        CHECK(e.chunk() == c, "a save right after a load returns the loaded chunk");
        Inst f; f.prog(0); f.set(iAmt, 1.0f); press(f); f.toggle(iBack); f.toggle(iFwd); f.toggle(iBack);
        f.run(B * 2);
        auto cf = f.chunk(); const auto pf = f.params();
        Inst g; g.load(cf); g.run(B * 2);
        CHECK(sameSound(g.params(), pf) && g.get(iBack) == f.get(iBack) && g.get(iFwd) == f.get(iFwd),
              "a project saved with MUT BACK / FWD on loads with the same parameters (no press)");
    }

    // (8) A program change clears the history.
    {
        Inst in; in.prog(0); in.set(iAmt, 1.0f); press(in); press(in);
        in.prog(5);
        const auto p5 = in.params();
        back(in); fwd(in);
        CHECK(sameSound(in.params(), p5) && in.text(iBack).find("step") == std::string::npos, "program change: history cleared, BACK / FWD do nothing");
    }

    // (9) CAPTURE before mutating, BACK to that point: the capture is Exact again.
    {
        Inst in; in.prog(0); in.set(iAmt, 1.0f); in.chord(); in.run(44100);
        in.toggle(iCap); in.run(B * 4);
        const std::string t0 = in.text(iCap);
        press(in); press(in); in.run(B * 4);
        const std::string t1 = in.text(iCap);
        back(in); back(in); in.run(B * 4);
        const std::string t2 = in.text(iCap);
        printf("      CAPTURE status: %s -> after 2 presses %s -> after BACK x2 %s\n", t0.c_str(), t1.c_str(), t2.c_str());
        CHECK(t0 == "Exact" && t1 == "Approx" && t2 == "Exact", "BACK to the captured parameters makes the capture Exact again");
    }

    // (10) No click at BACK / FWD while a chord plays (same rule as muttest at a MUTATE press).
    {
        Inst in; in.prog(0); in.set(iAmt, 1.0f); in.chord();
        std::vector<float> L, R; in.render(44100 * 6, L, R);
        bool clicks = false; float worst = 0;
        for (int k = 0; k < 24; ++k)
        {
            const size_t t = L.size();
            if (k % 3 == 2) back(in); else press(in);
            if (k % 6 == 5) fwd(in);
            in.render(44100 * 4, L, R);
            const float before = maxStep(L, t - 22050, t), after = maxStep(L, t + 88200, t + 176400);
            const float at = maxStep(L, t, t + 441);
            worst = std::max(worst, at / std::max(1e-6f, std::max(before, after)));
            if (at > 2.0f * std::max(before, after) + 1e-4f) clicks = true;
        }
        printf("      worst step ratio at a press: %.2f\n", worst);
        CHECK(!clicks, "no click at MUTATE / BACK / FWD presses while playing");
    }

    // (11) A 1.22 project (reference DLL) loads with an empty history and its own parameters.
    if (g_ref)
    {
        Inst r(g_ref); r.prog(6); r.set(iAmt, 1.0f); press(r); press(r); r.run(B * 2);
        auto c = r.chunk();
        std::vector<float> pr = r.params();
        Inst b; b.prog(0); b.set(iAmt, 1.0f); press(b);
        b.load(c); b.run(B * 2);
        auto pb = b.params(); pb.resize(pr.size());
        CHECK(sameSound(pb, pr) && b.text(iBack) == "None" && b.text(iFwd) == "None",
              "1.22 project: same parameters, empty history");
        // Its counter continues: the next press equals the 1.22 instance's next press.
        press(r); press(b);
        pb = b.params(); pb.resize(pr.size());
        CHECK(sameSound(pb, r.params()), "1.22 project: the next MUTATE = 1.22's next MUTATE");
    }
    else printf("      (no reference DLL: 1.22 project check skipped)\n");

    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails ? 1 : 0;
}
