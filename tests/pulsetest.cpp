// 1.26 Pulse harness: Pulse / Pulse Div / Pulse Shape / Pulse Width (tempo-synced gate).
// Drives nebula.dll through the VST2 ABI with a host transport; finds parameters by name.
// Usage: pulsetest <nebula.dll> [<1.25 reference nebula_125.dll>]
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/pulsetest.cpp
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"

static VstTimeInfo g_ti;
static bool g_transport = true;
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterGetTime && g_transport) return (VstIntPtr)&g_ti;
    return 0;
}

typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn g_main, g_ref;
static const int B = 128;
static const double SR = 44100.0;
static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

struct Inst
{
    AEffect* e;
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    explicit Inst(MainFn fn = nullptr)
    {
        e = (fn ? fn : g_main)(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)SR);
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
    void chord() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 64, 100); }
    void render(int frames, std::vector<float>& L, std::vector<float>& R, int bs = B)
    {
        float l[512], r[512]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        for (int done = 0; done < frames; )
        {
            const int n = std::min(bs, frames - done);
            std::memset(&g_ti, 0, sizeof g_ti);
            g_ti.sampleRate = SR; g_ti.tempo = bpm; g_ti.ppqPos = ppq;
            g_ti.timeSigNumerator = 4; g_ti.timeSigDenominator = 4;
            g_ti.flags = kVstTempoValid | kVstPpqPosValid | kVstTimeSigValid | (playing ? kVstTransportPlaying : 0);
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            e->processReplacing(e, in, out, n);
            L.insert(L.end(), l, l + n); R.insert(R.end(), r, r + n);
            if (playing) ppq += (double)n * bpm / 60.0 / SR;
            done += n;
        }
    }
    void run(int frames) { std::vector<float> L, R; render(frames, L, R); }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, p, nullptr, 0); }
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
    std::string text(int i) { run(B); char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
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

static float maxStep(const std::vector<float>& a, size_t from, size_t to)
{ float m = 0; for (size_t i = from + 1; i < to && i < a.size(); ++i) m = std::max(m, std::fabs(a[i] - a[i - 1])); return m; }

// Energy (dB) of both channels in [from, to).
static double eDb(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t to)
{
    double e = 0; size_t n = 0;
    for (size_t i = from; i < to && i < L.size(); ++i) { e += (double)L[i] * L[i] + (double)R[i] * R[i]; ++n; }
    return 10.0 * std::log10(e / (double)std::max<size_t>(1, n) + 1e-30);
}

// Gate check over whole steps of `stepSmp` samples whose song position starts at phase0 (0..1
// of a step at sample 0): energy in the middle of the open part vs the middle of the closed part.
static void gateDepth(const std::vector<float>& L, const std::vector<float>& R, double stepSmp, double phase0,
                      size_t skip, double& open, double& closed)
{
    double eo = 0, ec = 0; int no = 0, nc = 0;
    double start = -phase0 * stepSmp;
    while (start < (double)skip) start += stepSmp;
    for (; start + stepSmp < (double)L.size(); start += stepSmp)
    {
        eo += std::pow(10.0, eDb(L, R, (size_t)(start + 0.1 * stepSmp), (size_t)(start + 0.4 * stepSmp)) / 10.0); ++no;
        ec += std::pow(10.0, eDb(L, R, (size_t)(start + 0.6 * stepSmp), (size_t)(start + 0.9 * stepSmp)) / 10.0); ++nc;
    }
    open = 10.0 * std::log10(eo / std::max(1, no) + 1e-30);
    closed = 10.0 * std::log10(ec / std::max(1, nc) + 1e-30);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: pulsetest <nebula.dll> [<1.25 nebula_125.dll>]\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");
    if (argc > 2)
    {
        HMODULE hr = LoadLibraryA(argv[2]);
        if (!hr) { printf("cannot load %s\n", argv[2]); return 2; }
        g_ref = (MainFn)GetProcAddress(hr, "VSTPluginMain");
    }
    const int iAmt = P("Pulse"), iDiv = P("Pulse Div"), iShape = P("Pulse Shape"), iWidth = P("Pulse Width");
    const int iMonoF = P("Mono Freq"), iRev = P("Rev Mix"), iDly = P("Dly Mix");
    const float nDivQuarter = 10.0f / 16.0f, nDivEighth = 7.0f / 16.0f;   // choice index / (count - 1)
    auto shapeN = [](int s) { return (float)s / 3.0f; };
    auto widthN = [](float pc) { return (pc - 5.0f) / 90.0f; };
    // A dry setup: no delay / reverb, so the gate is measured on the drone itself.
    auto dry = [&](Inst& in) { in.prog(0); in.set(iRev, 0.0f); in.set(iDly, 0.0f); };

    // (1) Layout, defaults, texts.
    {
        Inst a;
        CHECK(iAmt == iMonoF + 1 && iDiv == iMonoF + 2 && iShape == iMonoF + 3 && iWidth == iMonoF + 4,
              "Pulse / Pulse Div / Pulse Shape / Pulse Width appended after Mono Freq");
        const std::string t0 = a.text(iAmt), t1 = a.text(iDiv), t2 = a.text(iShape), t3 = a.text(iWidth);
        printf("      defaults: %s, %s, %s, %s\n", t0.c_str(), t1.c_str(), t2.c_str(), t3.c_str());
        CHECK(a.get(iAmt) == 0.0f && t1 == "1/8" && t2 == "Sine" && t3.find("50") != std::string::npos,
              "defaults Pulse 0 %, 1/8, Sine, 50 %");
    }

    // (2) Pulse 0 = 1.25, bit for bit: stopped and playing, Div / Shape / Width moved while 0.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 5, 12, 33, 58})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.playing = r.playing = play != 0; a.ppq = r.ppq = 2.37; a.bpm = r.bpm = 97.0;
                if (p == 12) { a.set(iDiv, nDivQuarter); a.set(iShape, shapeN(2)); a.set(iWidth, widthN(20.0f)); }
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 3, L0, R0); r.render(44100 * 3, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "Pulse 0: %d renders x 3 s bit-identical to 1.25", runs);
        CHECK(same, msg);
    }
    else printf("SKIP  1.25 comparison (no reference DLL)\n");

    // (3) Locked to the song position while playing: Gate 1/4, 50 %, at 120 BPM from ppq 0 and at
    //     97 BPM from ppq 3.3 (a quarter of a beat into a step): open in the first half of each beat.
    for (int k = 0; k < 2; ++k)
    {
        Inst a; dry(a);
        a.set(iAmt, 1.0f); a.set(iDiv, nDivQuarter); a.set(iShape, shapeN(1)); a.set(iWidth, widthN(50.0f));
        a.playing = true; a.bpm = k ? 97.0 : 120.0; a.ppq = k ? 3.3 : 0.0;
        a.chord();
        std::vector<float> L, R;
        a.render(44100 * 6, L, R);
        const double stepSmp = 60.0 / a.bpm * SR;
        double o, c;
        gateDepth(L, R, stepSmp, k ? 0.3 : 0.0, 44100, o, c);
        double o2, c2;   // the same render read half a step off: open and closed swap
        gateDepth(L, R, stepSmp, k ? 0.8 : 0.5, 44100, o2, c2);
        printf("      %.0f BPM from ppq %.1f: open %.1f dB, closed %.1f dB (half a step off: %.1f / %.1f)\n",
               a.bpm, k ? 3.3 : 0.0, o, c, o2, c2);
        char msg[160];
        std::snprintf(msg, sizeof msg, "playing at %.0f BPM: the gate opens on the beat (closed part >= 40 dB down)", a.bpm);
        CHECK(o - c >= 40.0 && c2 - o2 >= 40.0, msg);
    }

    // (4) Stopped: free-running at the MPC tempo (100 BPM), and at 120 BPM with no host tempo:
    //     the number of openings in 6 s is the number of steps.
    for (int k = 0; k < 2; ++k)
    {
        g_transport = k == 0;
        Inst a; dry(a);
        a.set(iAmt, 1.0f); a.set(iDiv, nDivQuarter); a.set(iShape, shapeN(1)); a.set(iWidth, widthN(50.0f));
        a.bpm = 100.0; a.playing = false;
        a.chord();
        std::vector<float> L, R;
        a.render(44100 * 7, L, R);
        // Count closed -> open transitions of a 5 ms envelope after the first second.
        int opens = 0; bool isOpen = true;
        double peak = -300;
        for (size_t s = 44100; s + 220 < L.size(); s += 220) peak = std::max(peak, eDb(L, R, s, s + 220));
        for (size_t s = 44100; s + 220 < L.size(); s += 220)
        {
            const double e = eDb(L, R, s, s + 220);
            if (isOpen && e < peak - 30.0) isOpen = false;
            else if (!isOpen && e > peak - 10.0) { isOpen = true; ++opens; }
        }
        const int expect = k == 0 ? 10 : 12;   // 6 s at 100 BPM / 120 BPM, one step per beat
        printf("      stopped, %s: %d openings in 6 s (expected %d)\n", k == 0 ? "host tempo 100 BPM" : "no host tempo (120 BPM)", opens, expect);
        char msg[128]; std::snprintf(msg, sizeof msg, "stopped: free-running at %s", k == 0 ? "the host tempo" : "120 BPM without a host tempo");
        CHECK(std::abs(opens - expect) <= 1, msg);
        g_transport = true;
    }

    // (5) Depth and shapes: Amt 50 % Gate = closed part about -6 dB; every shape at 100 % moves
    //     the level by at least 20 dB within a step.
    {
        Inst a; dry(a);
        a.set(iAmt, 0.5f); a.set(iDiv, nDivQuarter); a.set(iShape, shapeN(1)); a.set(iWidth, widthN(50.0f));
        a.playing = true; a.chord();
        std::vector<float> L, R;
        a.render(44100 * 5, L, R);
        double o, c; gateDepth(L, R, 22050.0, 0.0, 44100, o, c);
        printf("      Gate at 50 %%: closed part %.1f dB below the open part\n", o - c);
        CHECK(o - c > 5.0 && o - c < 7.0, "Pulse 50 %: the closed part is about 6 dB down");
        const char* names[4] = {"Sine", "Gate", "Pluck", "Pump"};
        bool ok = true;
        for (int s = 0; s < 4; ++s)
        {
            Inst b; dry(b);
            b.set(iAmt, 1.0f); b.set(iDiv, nDivQuarter); b.set(iShape, shapeN(s)); b.set(iWidth, widthN(50.0f));
            b.playing = true; b.chord();
            std::vector<float> BL, BR;
            b.render(44100 * 4, BL, BR);
            double lo = 300, hi = -300;
            for (size_t x = 44100; x + 441 < BL.size(); x += 441) { const double e = eDb(BL, BR, x, x + 441); lo = std::min(lo, e); hi = std::max(hi, e); }
            printf("      %-5s at 100 %%: level range %.1f dB\n", names[s], hi - lo);
            ok = ok && hi - lo >= 20.0;
        }
        CHECK(ok, "every shape at 100 % moves the level by >= 20 dB");
    }

    // (6) No click: Gate 1/16 at 100 % against the same render without Pulse, and Pulse jumping
    //     0 -> 100 % -> 0 while playing.
    {
        Inst a, u; dry(a); dry(u);
        a.set(iAmt, 1.0f); a.set(iDiv, 4.0f / 16.0f); a.set(iShape, shapeN(1)); a.set(iWidth, widthN(50.0f));
        a.playing = u.playing = true;
        a.chord(); u.chord();
        std::vector<float> L, R, UL, UR;
        a.render(44100 * 2, L, R); u.render(44100 * 2, UL, UR);
        const size_t j0 = L.size();
        a.set(iAmt, 0.0f); a.render(22050, L, R); u.render(22050, UL, UR);
        const size_t j1 = L.size();
        a.set(iAmt, 1.0f); a.render(22050, L, R); u.render(22050, UL, UR);
        const float ref = std::max(maxStep(UL, 44100, UL.size()), maxStep(UR, 44100, UR.size()));
        const float g = std::max(maxStep(L, 44100, L.size()), maxStep(R, 44100, R.size()));
        const float jj = std::max(std::max(maxStep(L, j0 - 1, j0 + 4096), maxStep(R, j0 - 1, j0 + 4096)),
                                  std::max(maxStep(L, j1 - 1, j1 + 4096), maxStep(R, j1 - 1, j1 + 4096)));
        printf("      largest step: gated %.4f, at Pulse jumps %.4f, without Pulse %.4f\n", g, jj, ref);
        CHECK(g <= ref * 1.1f && jj <= ref * 1.1f, "no click at the gate edges or when Pulse jumps");
    }

    // (7) Programs set it (factory: 0); a project keeps it; a 1.25 project loads with Pulse 0.
    {
        Inst a; a.set(iAmt, 0.7f); a.set(iDiv, nDivEighth); a.set(iShape, shapeN(3)); a.set(iWidth, widthN(30.0f));
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(std::fabs(b.get(iAmt) - 0.7f) < 1e-4f && std::fabs(b.get(iShape) - shapeN(3)) < 1e-4f
              && std::fabs(b.get(iWidth) - widthN(30.0f)) < 1e-4f, "a project keeps the Pulse settings");
        b.prog(8);
        CHECK(b.get(iAmt) == 0.0f && b.text(iDiv) == "1/8" && b.text(iShape) == "Sine", "a program change sets the program's Pulse (factory: 0, 1/8, Sine)");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(4); r.run(B);
            auto rc = r.chunk();
            Inst x; x.set(iAmt, 1.0f); x.set(iShape, shapeN(2));
            x.load(rc); x.run(B);
            CHECK(x.get(iAmt) == 0.0f && x.text(iShape) == "Sine", "1.25 project: Pulse 0, Sine");
        }
    }

    // (8) CPU of the stage (desktop, rough): Pulse 100 % vs 0 on program 0.
    {
        double t[2];
        for (int on = 0; on < 2; ++on)
        {
            Inst a; a.prog(0); a.set(iAmt, (float)on); a.chord(); a.run(44100);
            LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
            for (int k = 0; k < 4; ++k) a.run(44100 * 5);
            QueryPerformanceCounter(&t1);
            t[on] = (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
        }
        printf("      CPU: Pulse 0 %.3f s, Pulse 100 %% %.3f s for 20 s of audio (ratio %.3f)\n", t[0], t[1], t[1] / t[0]);
    }

    printf("RESULT %s", fails ? "FAIL" : "PASS");
    if (fails) printf(" (%d)", fails);
    printf("\n");
    return fails ? 1 : 0;
}
