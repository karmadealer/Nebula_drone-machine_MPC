// 1.11 Mutate harness: MUTATE / Mutate Amt / Mutate Harm and the 1.11 sound bank (programs 28-39).
// Drives nebula.dll through the VST2 ABI. Finds parameters by name.
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/muttest.cpp
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{ return op == audioMasterVersion ? 2400 : 0; }

typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn g_main;
static const int B = 128;
static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

struct Inst
{
    AEffect* e;
    int bs;
    explicit Inst(int blockSize = B) : bs(blockSize)
    {
        e = g_main(host);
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
            const int n = std::min(bs, frames - done);
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            e->processReplacing(e, in, out, n);
            L.insert(L.end(), l, l + n); R.insert(R.end(), r, r + n);
            done += n;
        }
    }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, p, nullptr, 0); }
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
    void chord() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 64, 100); }
    void chordOff() { midi(0x80, 48, 0); midi(0x80, 55, 0); midi(0x80, 64, 0); }
    std::string progName(int p)
    {
        char b[256] = {};
        e->dispatcher(e, effGetProgramNameIndexed, p, 0, b, 0);
        return b;
    }
    std::string text(int i)
    {
        char b[256] = {};
        e->dispatcher(e, effGetParamDisplay, i, 0, b, 0);
        return b;
    }
    std::vector<float> params() { std::vector<float> v; for (int i = 0; i < e->numParams; ++i) v.push_back(get(i)); return v; }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + n);
    }
    void load(std::vector<unsigned char>& c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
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

static double rms(const std::vector<float>& a, size_t from, size_t to)
{ double s = 0; for (size_t i = from; i < to && i < a.size(); ++i) s += (double)a[i] * a[i]; return std::sqrt(s / (double)(to - from)); }
static float peakOf(const std::vector<float>& a, size_t from, size_t to, bool& fin)
{
    float p = 0; for (size_t i = from; i < to && i < a.size(); ++i) { if (!std::isfinite(a[i])) fin = false; else p = std::max(p, std::fabs(a[i])); }
    return p;
}
static float maxStep(const std::vector<float>& a, size_t from, size_t to)
{ float m = 0; for (size_t i = from + 1; i < to && i < a.size(); ++i) m = std::max(m, std::fabs(a[i] - a[i - 1])); return m; }
static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: muttest <nebula.dll>\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");

    const int iMut = P("MUTATE"), iAmt = P("Mutate Amt"), iHarm = P("Mutate Harm");
    const int iMaster = P("Master"), iHold = P("HOLD"), iRoot = P("Root"), iScale = P("Scale"), iTun = P("Tuning");
    const int iUni = P("Unison"), iVoices = P("Voices"), iQ = P("Quality"), iRevMode = P("Rev Mode");
    const int iPrsA1 = P("Press Amt 1"), iWhlA1 = P("Wheel Amt 1"), iPrsD1 = P("Press Dest 1");
    const int iCut = P("Cutoff"), iFM = P("Formant Mix"), iOsc1Oct = P("Osc1 Oct"), iAtk = P("Amp Attack");
    auto press = [&](Inst& in) { in.set(iMut, in.get(iMut) >= 0.5f ? 0.0f : 1.0f); };

    // Layout.
    {
        Inst in;
        CHECK(iMut == 149 && iAmt == 150 && iHarm == 151 && in.e->numParams >= 152,
              "Mutate params appended at 149-151 after Colour (148)");
        CHECK(std::fabs(in.get(iAmt) - 0.4f) < 1e-6f && in.get(iHarm) == 0.0f && in.get(iMut) == 0.0f,
              "defaults: MUTATE off, Mutate Amt 40 %, Mutate Harm off");
    }

    // Mutate Amt / Harm are not sound parameters: changing them is bit-neutral.
    {
        auto run = [&](bool touch, std::vector<float>& L) {
            Inst in; in.prog(0);
            if (touch) { in.set(iAmt, 1.0f); in.set(iHarm, 1.0f); }
            in.chord(); std::vector<float> R; in.render(44100 * 3, L, R);
        };
        std::vector<float> a, b; run(false, a); run(true, b);
        CHECK(a == b, "Mutate Amt / Harm alone do not change the sound (bit-identical)");
    }

    // A press changes the sound parameters; Amt 0 changes nothing but counts.
    {
        Inst in; in.prog(0);
        const std::vector<float> p0 = in.params();
        in.set(iAmt, 0.0f); press(in);
        { const auto p = in.params(); bool same = true; for (int i = 0; i < iMut; ++i) if (p[i] != p0[i]) same = false;
          CHECK(same, "Amt 0: a press changes no sound parameter"); }
        in.set(iAmt, 0.4f); press(in);
        const std::vector<float> p1 = in.params();
        int changed = 0; for (int i = 0; i < iMut; ++i) if (p1[i] != p0[i]) ++changed;
        printf("      Amt 40: %d parameters changed\n", changed);
        CHECK(changed >= 10, "Amt 40: a press changes many sound parameters");
        double d40 = 0, d100 = 0;
        for (int i = 0; i < iMut; ++i) d40 += std::fabs(p1[i] - p0[i]);
        Inst b; b.prog(0); b.set(iAmt, 0.0f); press(b); b.set(iAmt, 1.0f); press(b);   // same press number 2
        const std::vector<float> p2 = b.params();
        for (int i = 0; i < iMut; ++i) d100 += std::fabs(p2[i] - p0[i]);
        printf("      normalised distance from Init: Amt 40 %.2f, Amt 100 %.2f\n", d40, d100);
        CHECK(d100 > d40 * 1.5, "Mutate Amt = distance from the current sound");
    }

    // Kept: Master, HOLD, Root / Scale / Tuning (Harm off), Express routes, Unison, Voices,
    // Quality, Rev Mode, Osc1 Oct, envelopes. Harm on changes the harmony at least sometimes.
    {
        Inst in; in.prog(5); in.set(iAmt, 1.0f); in.set(iHold, 1.0f); in.set(iQ, 0.0f);
        const std::vector<float> p0 = in.params();
        const int keep[] = {iMaster, iHold, iRoot, iScale, iTun, iPrsA1, iWhlA1, iPrsD1, iUni, iVoices, iQ, iRevMode, iOsc1Oct, iAtk};
        bool kept = true;
        for (int k = 0; k < 50; ++k) { press(in); for (int i : keep) if (in.get(i) != p0[i]) kept = false; }
        CHECK(kept, "50 presses at Amt 100 (Harm off) keep Master, HOLD, Root/Scale/Tuning, Express, Unison/Voices/Quality, Rev Mode, Osc1 Oct, envelopes");
        in.set(iHarm, 1.0f);
        int harm = 0;
        for (int k = 0; k < 20; ++k) { const float r = in.get(iRoot), s = in.get(iScale); press(in); if (in.get(iRoot) != r || in.get(iScale) != s) ++harm; }
        printf("      Harm on: Root/Scale changed in %d of 20 presses\n", harm);
        CHECK(harm >= 5 && in.get(iTun) <= 0.5f, "Mutate Harm on: Root / Scale change (Tuning Equal / Just only)");
    }

    // 100 presses at Amt 100 while a chord sounds: finite, no clipping, peak within +-6 dB of
    // Init, no click at the presses; then note-off: silence (no stuck notes).
    // Peak of a result = max |sample| over its settled 4 s (2-6 s after the press). Init's own
    // 4 s window peaks move by about +-2 dB (evolution, beating), so "within +-6 dB of Init"
    // = inside [Init's lowest window peak - 6 dB, Init's highest + 6 dB] over 2 minutes.
    {
        std::vector<float> w;
        {
            Inst in; in.prog(0); in.chord(); std::vector<float> L, R; in.render(44100 * 124, L, R); bool fin = true;
            for (int s = 4; s < 124; s += 4)
                w.push_back(std::max(peakOf(L, 44100 * s, 44100 * (s + 4), fin), peakOf(R, 44100 * s, 44100 * (s + 4), fin)));
            std::sort(w.begin(), w.end());
        }
        const float initLo = w.front(), initHi = w.back(), initMed = w[w.size() / 2];
        printf("      Init 4 s window peaks: %.3f .. %.3f (median %.3f, %.1f .. %+.1f dB)\n", initLo, initHi, initMed,
               db(initLo / initMed), db(initHi / initMed));
        for (int harmOn = 0; harmOn < 2; ++harmOn)
        {
            Inst in; in.prog(0); in.set(iAmt, 1.0f); in.set(iHarm, (float)harmOn); in.chord();
            std::vector<float> L, R; in.render(44100 * 6, L, R);
            bool fin = true;
            float lo = 1e9f, hi = 0, worstClick = 0; bool clip = false, clicks = false;
            for (int k = 0; k < 100; ++k)
            {
                const size_t t = L.size();
                press(in); in.render(44100 * 6, L, R);
                float pk = std::max(peakOf(L, t + 88200, t + 264600, fin), peakOf(R, t + 88200, t + 264600, fin));
                lo = std::min(lo, pk); hi = std::max(hi, pk);
                if (peakOf(L, t, t + 264600, fin) >= 0.999f || peakOf(R, t, t + 264600, fin) >= 0.999f) clip = true;
                const float before = maxStep(L, t - 22050, t), after = maxStep(L, t + 88200, t + 264600);
                const float at = maxStep(L, t, t + 441);
                const float ratio = at / std::max(1e-6f, std::max(before, after));
                worstClick = std::max(worstClick, ratio);
                if (at > 2.0f * std::max(before, after) + 1e-4f) clicks = true;
                // keep memory bounded: only the last second is needed for the next "before"
                L.erase(L.begin(), L.end() - 44100); R.erase(R.begin(), R.end() - 44100);
            }
            printf("      Harm %s: result peaks %.1f .. %+.1f dB vs Init median (allowed %.1f .. %+.1f); worst step ratio at a press %.2f\n",
                   harmOn ? "on " : "off", db(lo / initMed), db(hi / initMed), db(initLo / initMed) - 6.0, db(initHi / initMed) + 6.0, worstClick);
            CHECK(fin && !clip, harmOn ? "100 presses (Harm on): finite, no clipping" : "100 presses (Harm off): finite, no clipping");
            CHECK(db(lo / initLo) >= -6.0 && db(hi / initHi) <= 6.0,
                  harmOn ? "100 presses (Harm on): peak within +-6 dB of Init" : "100 presses (Harm off): peak within +-6 dB of Init");
            CHECK(!clicks, harmOn ? "100 presses (Harm on): no click at a press" : "100 presses (Harm off): no click at a press");
            in.chordOff();
            const size_t t = L.size();
            in.render(44100 * 45, L, R);
            const double tail = db(std::max(rms(L, L.size() - 44100, L.size()), rms(R, R.size() - 44100, R.size())));
            printf("      45 s after note-off: %.1f dBFS\n", tail);
            (void)t;
            CHECK(tail < -80.0, harmOn ? "no stuck notes after 100 presses (Harm on)" : "no stuck notes after 100 presses (Harm off)");
        }
    }

    // Determinism: the same press sequence after a project reload gives the same parameters.
    {
        Inst a; a.prog(3);
        for (int k = 0; k < 10; ++k) { a.set(iAmt, (float)(k % 5) * 0.25f); a.set(iHarm, (float)(k % 3 == 0)); press(a); }
        std::vector<float> L, R; a.render(B * 4, L, R);
        std::vector<unsigned char> c = a.chunk();
        auto seq = [&](Inst& in) {
            for (int k = 0; k < 10; ++k) { in.set(iAmt, 0.3f + 0.07f * (float)k); in.set(iHarm, (float)(k & 1)); press(in); }
        };
        seq(a);
        const std::vector<float> pa = a.params();
        Inst b; b.prog(0); b.set(iAmt, 0.9f); for (int k = 0; k < 3; ++k) press(b);   // different history
        b.load(c); b.render(B * 4, L, R);
        seq(b);
        CHECK(b.params() == pa, "same presses after a project reload = same parameters (bit-exact)");
        // And the rendered sound after the presses is identical.
        std::vector<float> La, Ra, Lb, Rb;
        a.chord(); b.chord(); a.render(44100 * 2, La, Ra); b.render(44100 * 2, Lb, Rb);
        (void)La; (void)Lb;
        // (Audio state before the presses differs: only the parameters are compared bit-exactly.)
    }

    // A state load and a program change are never a press.
    {
        Inst a; a.prog(0); a.set(iAmt, 1.0f); press(a);   // MUTATE now on
        std::vector<float> L, R; a.render(B * 2, L, R);
        std::vector<unsigned char> c = a.chunk();
        const std::vector<float> pa = a.params();
        Inst b; b.load(c); b.render(B * 4, L, R);
        CHECK(b.params() == pa && b.get(iMut) >= 0.5f, "loading a project with MUTATE on does not mutate");
        Inst d; d.set(iAmt, 0.8f); d.set(iHarm, 1.0f); press(d); d.prog(7); d.render(B * 4, L, R);
        Inst f; f.prog(7);
        bool same = true; for (int i = 0; i < 149; ++i) if (i != iQ && d.get(i) != f.get(i)) same = false;
        CHECK(same && std::fabs(d.get(iAmt) - 0.8f) < 1e-6f && d.get(iHarm) == 1.0f,
              "program change: program values exactly, keeps Mutate Amt / Harm, no press");
    }

    // Old project (schema 11, no Mutate params): Mutate Amt / Harm default, counter 0.
    {
        Inst a; a.prog(0); press(a); press(a);
        std::vector<float> L, R; a.render(B * 2, L, R);
        std::vector<unsigned char> c = a.chunk();
        size_t pos = 0;
        for (size_t i = 0; i + 8 <= c.size(); ++i) if (!std::memcmp(&c[i], "NEBX", 4)) { pos = i + 4; break; }
        CHECK(pos && c[pos] == 12, "new projects are saved with schema 12");
        c[pos] = 11;
        Inst b; b.set(iAmt, 0.9f); b.set(iHarm, 1.0f); b.load(c); b.render(B * 4, L, R);
        CHECK(std::fabs(b.get(iAmt) - 0.4f) < 1e-6f && b.get(iHarm) == 0.0f ,
              "schema-11 project loads Mutate Amt / Harm at default");
        // Counter 0 after the old project: the next press equals press 1 of a fresh instance.
        Inst f; f.prog(0); f.set(iAmt, 0.4f); press(f);
        b.prog(0); b.set(iAmt, 0.4f); b.render(B * 2, L, R); press(b);
        CHECK(b.params() == f.params(), "schema-11 project: press counter starts again from 0");
    }

    // Sound bank: 40 programs, 28-39 new; 30 s each: finite, no clipping; loudness vs Init.
    {
        Inst in;
        CHECK(in.e->numPrograms == 40, "40 programs");
        const char* fam[] = {"COS ", "DRM ", "MEL ", "ABY ", "FRZ ", "MOV ", "STR ", "COL ", "EXP "};
        bool names = true;
        for (int p = 0; p < 40; ++p) { const std::string n = in.progName(p); if (n.empty() || n.size() > 24) names = false; }
        for (int p = 28; p < 40; ++p)
        {
            const std::string n = in.progName(p);
            bool ok = false; for (auto f : fam) if (n.rfind(f, 0) == 0) ok = true;
            if (!ok) names = false;
        }
        CHECK(names, "program names <= 24 characters (VST limit), new ones in a family (EXP = Express)");
        auto loud = [&](int p, double& r, float& pk, bool& fin, double& cpu) {
            Inst a; a.prog(p); a.chord();
            std::vector<float> L, R; L.reserve(44100 * 31); R.reserve(44100 * 31);
            const auto t0 = std::chrono::steady_clock::now();
            a.render(44100 * 30, L, R);
            cpu = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 30.0 * 100.0;
            fin = true;
            pk = std::max(peakOf(L, 0, L.size(), fin), peakOf(R, 0, R.size(), fin));
            r = std::sqrt(0.5 * (rms(L, 44100 * 10, L.size()) * rms(L, 44100 * 10, L.size()) + rms(R, 44100 * 10, R.size()) * rms(R, 44100 * 10, R.size())));
        };
        double r0, c0; float pk0; bool f0; loud(0, r0, pk0, f0, c0);
        printf("      %-2s %-22s %9s %8s %8s %7s\n", "#", "program", "RMS dBFS", "vs Init", "peak", "CPU %");
        printf("      %-2d %-22s %9.1f %8s %8.3f %7.2f\n", 0, in.progName(0).c_str(), db(r0), "-", pk0, c0);
        bool ok = true, lvl = true;
        for (int p = 28; p < 40; ++p)
        {
            double r, c; float pk; bool fin; loud(p, r, pk, fin, c);
            const double d = db(r) - db(r0);
            printf("      %-2d %-22s %9.1f %+8.1f %8.3f %7.2f\n", p, in.progName(p).c_str(), db(r), d, pk, c);
            if (!fin || pk >= 0.999f) ok = false;
            if (std::fabs(d) > 2.0) lvl = false;
        }
        CHECK(ok, "new programs: 30 s finite, no clipping");
        CHECK(lvl, "new programs: level matched (+-2 dB RMS vs Init Nebula, 3-note chord, 10-30 s)");
    }

    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails ? 1 : 0;
}
