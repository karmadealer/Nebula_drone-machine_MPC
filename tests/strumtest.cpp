// 1.27 Strum harness: Strum / Strum Mode / Strum Div / Strum Ring (slow arpeggio of the chord tones).
// Drives nebula.dll through the VST2 ABI with a host transport; finds parameters by name.
// Usage: strumtest <nebula.dll> [<1.26 reference nebula_126.dll>]
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/strumtest.cpp
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"
#include "progmap.h"   // 1.48: programs by their 1.47 numbers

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


// Goertzel power (dB) of L + R at hz over [from, from + n).
static double tone(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t n, double hz)
{
    const double w = 2.0 * 3.14159265358979 * hz / SR, k = 2.0 * std::cos(w);
    double s1 = 0, s2 = 0;
    for (size_t i = 0; i < n && from + i < L.size(); ++i)
    {
        // Hann window: the neighbouring tones (a third apart) do not leak in.
        const double win = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979 * (double)i / (double)(n - 1));
        const double s0 = win * 0.5 * ((double)L[from + i] + R[from + i]) + k * s1 - s2;
        s2 = s1; s1 = s0;
    }
    const double p = s1 * s1 + s2 * s2 - k * s1 * s2;
    return 10.0 * std::log10(p + 1e-30);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: strumtest <nebula.dll> [<1.26 nebula_126.dll>]\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");
    if (argc > 2)
    {
        HMODULE hr = LoadLibraryA(argv[2]);
        if (!hr) { printf("cannot load %s\n", argv[2]); return 2; }
        g_ref = (MainFn)GetProcAddress(hr, "VSTPluginMain");
    }
    const int iAmt = P("Strum"), iMode = P("Strum Mode"), iDiv = P("Strum Div"), iRing = P("Strum Ring");
    const int iPW = P("Pulse Width"), iRev = P("Rev Mix"), iDly = P("Dly Mix"), iVox = P("Drone Voices");
    const int iO1 = P("Osc1 Level"), iO2 = P("Osc2 Level"), iSub = P("Sub Level"), iNoise = P("Noise Level");
    const int iScale = P("Scale"), iTun = P("Tuning"), iVoicing = P("Voicing"), iCOct = P("Chord Oct");
    const int iDrift = P("Harm Drift"), iEvoD = P("Evo Depth"), iChLvl = P("Chord Level");
    const float nQuarter = 10.0f / 16.0f;
    auto modeN = [](int m) { return (float)m / 3.0f; };
    auto ringN = [](float pc) { return (pc - 10.0f) / 790.0f; };
    // Chord tones only (maj7 on C3: E3, G3, B3), no FX, no evolution, Equal tuning, scale Free.
    const double hz[3] = {164.8138, 195.9977, 246.9417};
    auto tonesOnly = [&](Inst& in, bool drone)
    {
        in.prog(0);
        in.set(iRev, 0.0f); in.set(iDly, 0.0f); in.set(iEvoD, 0.0f); in.set(iDrift, 0.0f);
        in.set(iScale, 0.0f); in.set(iTun, 0.0f); in.set(iVoicing, 0.0f); in.set(iCOct, 0.5f);
        in.set(iVox, 10.0f / 12.0f); in.set(iChLvl, 1.0f);
        if (!drone) { in.set(iO1, 0.0f); in.set(iO2, 0.0f); in.set(iSub, 0.0f); in.set(iNoise, 0.0f); }
    };

    // (1) Layout, defaults, texts.
    {
        Inst a;
        CHECK(iAmt == iPW + 1 && iMode == iPW + 2 && iDiv == iPW + 3 && iRing == iPW + 4,
              "Strum / Strum Mode / Strum Div / Strum Ring appended after Pulse Width");
        const std::string t0 = a.text(iAmt), t1 = a.text(iMode), t2 = a.text(iDiv), t3 = a.text(iRing);
        printf("      defaults: %s, %s, %s, %s\n", t0.c_str(), t1.c_str(), t2.c_str(), t3.c_str());
        CHECK(a.get(iAmt) == 0.0f && t1 == "Up" && t2 == "1/4" && t3.find("200") != std::string::npos,
              "defaults Strum 0 %, Up, 1/4, 200 %");
        Inst b; tonesOnly(b, false);
        CHECK(b.text(iVox) == "maj7" && b.text(iScale) == "Free" && b.text(iTun) == "Equal", "test setup: maj7, scale Free, Equal");
    }

    // (2) Strum 0 = 1.26, bit for bit: stopped and playing, chords, settings moved while 0.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 6, 14, 27, 44, 58})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.set(iVox, 8.0f / 12.0f); r.set(iVox, 8.0f / 12.0f);
                a.playing = r.playing = play != 0; a.ppq = r.ppq = 1.1; a.bpm = r.bpm = 104.0;
                if (p == 14) { a.set(iMode, modeN(3)); a.set(iDiv, 4.0f / 16.0f); a.set(iRing, ringN(30.0f)); }
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 3, L0, R0); r.render(44100 * 3, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "Strum 0: %d renders x 3 s bit-identical to 1.26", runs);
        CHECK(same, msg);
    }
    else printf("SKIP  1.26 comparison (no reference DLL)\n");

    // (3) Order: Strum 100 %, 1/4 at 120 BPM while playing, Ring 50 %: in each step the loudest
    //     chord tone follows Up (E G B E G B ...), Down (B G E ...), Up/Down (E G B G E G ...),
    //     and stands >= 20 dB above the other two late in the step.
    const char* modes[4] = {"Up", "Down", "Up/Down", "Random"};
    for (int m = 0; m < 4; ++m)
    {
        Inst a; tonesOnly(a, false);
        a.set(iAmt, 1.0f); a.set(iMode, modeN(m)); a.set(iDiv, nQuarter); a.set(iRing, ringN(50.0f));
        a.playing = true; a.ppq = 0.0; a.bpm = 120.0;
        a.midi(0x90, 48, 100);
        std::vector<float> L, R;
        a.render(44100 * 8, L, R);
        const size_t step = 22050;
        std::string seq; double worstSep = 1e9; int used[3] = {0, 0, 0};
        bool ok = true;
        for (int s = 4; s < 15; ++s)
        {
            double e[3];
            for (int t = 0; t < 3; ++t) e[t] = tone(L, R, (size_t)s * step + 1500, 8192, hz[t]);
            const int best = (int)(std::max_element(e, e + 3) - e);
            double other = -1e9;
            for (int t = 0; t < 3; ++t) if (t != best) other = std::max(other, e[t]);
            worstSep = std::min(worstSep, e[best] - other);
            seq += "EGB"[best]; ++used[best];
            int expect = -1;
            if (m == 0) expect = s % 3;
            else if (m == 1) expect = 2 - s % 3;
            else if (m == 2) { const int p = s % 4; expect = p < 3 ? p : 1; }
            if (expect >= 0 && best != expect) ok = false;
        }
        if (m == 3) ok = used[0] > 0 && used[1] > 0 && used[2] > 0;
        printf("      %-7s steps 4..14: %s (loudest tone >= %.1f dB above the others)\n", modes[m], seq.c_str(), worstSep);
        char msg[128]; std::snprintf(msg, sizeof msg, "Strum %s: the right tone in every step, >= 20 dB above the others", modes[m]);
        CHECK(ok && worstSep >= 20.0, msg);
    }

    // (4) The drone keeps sounding underneath: the played note's fundamental (Osc 1 / 2) has the
    //     same level with Strum 100 % as with Strum 0, while the chord tones move.
    {
        Inst a, u; tonesOnly(a, true); tonesOnly(u, true);
        a.set(iAmt, 1.0f); a.set(iDiv, nQuarter); a.set(iRing, ringN(50.0f));
        a.playing = u.playing = true;
        a.midi(0x90, 48, 100); u.midi(0x90, 48, 100);
        std::vector<float> L, R, UL, UR;
        a.render(44100 * 6, L, R); u.render(44100 * 6, UL, UR);
        double d = 0;
        for (int s = 4; s < 11; ++s)
            d = std::max(d, std::fabs(tone(L, R, (size_t)s * 22050 + 1500, 8192, 130.8128) - tone(UL, UR, (size_t)s * 22050 + 1500, 8192, 130.8128)));
        printf("      root (130.8 Hz) level difference Strum 100 %% vs 0: %.2f dB max\n", d);
        CHECK(d < 0.5, "the drone's own note is untouched by Strum");
    }

    // (5) Stopped: free-running at the host tempo (100 BPM, 1/4): 10 steps in 6 s (Up: the
    //     loudest tone changes at every step).
    {
        Inst a; tonesOnly(a, false);
        a.set(iAmt, 1.0f); a.set(iDiv, nQuarter); a.set(iRing, ringN(50.0f));
        a.bpm = 100.0; a.playing = false;
        a.midi(0x90, 48, 100);
        std::vector<float> L, R;
        a.render(44100 * 8, L, R);
        int changes = 0, last = -1;
        for (size_t x = 44100; x + 2048 < 44100 * 7; x += 1024)
        {
            double e[3];
            for (int t = 0; t < 3; ++t) e[t] = tone(L, R, x, 2048, hz[t]);
            const int best = (int)(std::max_element(e, e + 3) - e);
            if (last >= 0 && best != last) ++changes;
            last = best;
        }
        printf("      stopped at 100 BPM: %d tone changes in 6 s (expected 10)\n", changes);
        CHECK(std::abs(changes - 10) <= 1, "stopped: Strum steps free-run at the host tempo");
    }

    // (6) No click: Strum 100 % (Ring 30 %) against the same render without Strum, and Strum
    //     jumping 0 -> 100 % -> 0 while playing.
    {
        Inst a, u; tonesOnly(a, true); tonesOnly(u, true);
        a.set(iAmt, 1.0f); a.set(iDiv, 4.0f / 16.0f); a.set(iRing, ringN(30.0f));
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
        printf("      largest step: strummed %.4f, at Strum jumps %.4f, without Strum %.4f\n", g, jj, ref);
        CHECK(g <= ref * 1.1f && jj <= ref * 1.1f, "no click at strum steps or when Strum jumps");
    }

    // (7) Programs set it (factory: 0); a project keeps it; a 1.26 project loads with Strum 0.
    {
        Inst a; a.set(iAmt, 0.6f); a.set(iMode, modeN(2)); a.set(iRing, ringN(100.0f));
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(std::fabs(b.get(iAmt) - 0.6f) < 1e-4f && b.text(iMode) == "Up/Down" && std::fabs(b.get(iRing) - ringN(100.0f)) < 1e-4f,
              "a project keeps the Strum settings");
        b.prog(nebProg(b.e, 8));   // 1.48: DRM Glass Nebula by its 1.47 number
        CHECK(b.get(iAmt) == 0.0f && b.text(iMode) == "Up" && b.text(iDiv) == "1/4", "a program change sets the program's Strum (factory: 0, Up, 1/4)");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(4); r.run(B);
            auto rc = r.chunk();
            Inst x; x.set(iAmt, 1.0f); x.set(iMode, modeN(3));
            x.load(rc); x.run(B);
            CHECK(x.get(iAmt) == 0.0f && x.text(iMode) == "Up", "1.26 project: Strum 0, Up");
        }
    }

    // (8) CPU (desktop, rough): Strum 100 % vs 0 on program 0 with a chord.
    {
        double t[2];
        for (int on = 0; on < 2; ++on)
        {
            Inst a; a.prog(0); a.set(iVox, 9.0f / 12.0f); a.set(iAmt, (float)on); a.chord(); a.run(44100);
            LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
            for (int k = 0; k < 4; ++k) a.run(44100 * 5);
            QueryPerformanceCounter(&t1);
            t[on] = (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
        }
        printf("      CPU: Strum 0 %.3f s, Strum 100 %% %.3f s for 20 s of audio (ratio %.3f)\n", t[0], t[1], t[1] / t[0]);
    }

    printf("RESULT %s", fails ? "FAIL" : "PASS");
    if (fails) printf(" (%d)", fails);
    printf("\n");
    return fails ? 1 : 0;
}
