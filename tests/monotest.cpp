// 1.25 Mono Bass harness: Mono Bass / Mono Freq (lows of the master in mono).
// Drives nebula.dll through the VST2 ABI; finds parameters by name.
// Usage: monotest <nebula.dll> [<1.24 reference nebula_124.dll>]
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/monotest.cpp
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

// 4th-order Butterworth-ish low-pass / high-pass (two biquads) for the measurements.
struct BQ
{
    double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
    BQ(bool hp, double fc, double sr = 44100.0)
    {
        const double w = 2 * 3.14159265358979 * fc / sr, c = std::cos(w), al = std::sin(w) / (2 * 0.7071);
        const double a0 = 1 + al;
        if (hp) { b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; }
        else { b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; }
        a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
    double run(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};
// RMS (dB) of the side signal through an 8th-order low- or high-pass at fc, after a skip.
static double sideDb(const std::vector<float>& L, const std::vector<float>& R, bool hp, double fc, size_t skip)
{
    BQ a(hp, fc), b(hp, fc), c(hp, fc), d(hp, fc);
    double e = 0; size_t n = 0;
    for (size_t i = 0; i < L.size(); ++i)
    {
        const double y = d.run(c.run(b.run(a.run(0.5 * ((double)L[i] - (double)R[i])))));
        if (i >= skip) { e += y * y; ++n; }
    }
    return 10.0 * std::log10(e / (double)std::max<size_t>(1, n) + 1e-30);
}
static float maxStep(const std::vector<float>& a, size_t from, size_t to)
{ float m = 0; for (size_t i = from + 1; i < to && i < a.size(); ++i) m = std::max(m, std::fabs(a[i] - a[i - 1])); return m; }

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: monotest <nebula.dll> [<1.24 nebula_124.dll>]\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");
    if (argc > 2)
    {
        HMODULE hr = LoadLibraryA(argv[2]);
        if (!hr) { printf("cannot load %s\n", argv[2]); return 2; }
        g_ref = (MainFn)GetProcAddress(hr, "VSTPluginMain");
    }
    const int iMono = P("Mono Bass"), iFreq = P("Mono Freq"), iLockMod = P("Lock Mod"), iSpread = P("Spread");
    auto lowChord = [](Inst& in) { in.midi(0x90, 36, 100); in.midi(0x90, 43, 100); in.midi(0x90, 48, 100); };
    // Mono Freq normalised value for a frequency (log 40..400 Hz).
    auto fnorm = [](float hz) { return (float)(std::log(hz / 40.0) / std::log(10.0)); };

    // (1) Layout, defaults, texts.
    {
        Inst a;
        CHECK(iMono == iLockMod + 1 && iFreq == iLockMod + 2, "Mono Bass / Mono Freq appended after Lock Mod");
        CHECK(a.get(iMono) == 0.0f && a.text(iMono) == "Off", "Mono Bass default Off");
        a.set(iFreq, fnorm(120.0f));
        const std::string t = a.text(iFreq);
        printf("      Mono Freq default text: %s\n", t.c_str());
        Inst b;
        CHECK(std::fabs(b.get(iFreq) - fnorm(120.0f)) < 1e-4f && t.find("120") != std::string::npos, "Mono Freq default 120 Hz");
    }

    // (2) Off = 1.24, bit for bit (several programs; Mono Freq moved while Off changes nothing).
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 3, 9, 21, 40, 52, 58})
        {
            Inst a, r(g_ref);
            a.prog(p); r.prog(p);
            if (p == 9) a.set(iFreq, fnorm(300.0f));
            lowChord(a); lowChord(r);
            std::vector<float> L0, R0, L1, R1;
            a.render(44100 * 3, L0, R0); r.render(44100 * 3, L1, R1);
            if (L0 != L1 || R0 != R1) { same = false; printf("      program %d differs\n", p); }
            ++runs;
        }
        char msg[128]; std::snprintf(msg, sizeof msg, "Mono Bass Off: %d programs x 3 s bit-identical to 1.24", runs);
        CHECK(same, msg);
    }
    else printf("SKIP  1.24 comparison (no reference DLL)\n");

    // (3) On: the side below Mono Freq is gone, the side well above it and the mid are kept.
    for (float fc : {80.0f, 120.0f, 250.0f})
    {
        std::vector<float> L0, R0, L1, R1;
        Inst a, b; a.prog(0); b.prog(0);
        a.set(iSpread, 1.0f); b.set(iSpread, 1.0f);
        b.set(iMono, 1.0f); b.set(iFreq, fnorm(fc));
        a.run(B); b.run(B);
        lowChord(a); lowChord(b);
        a.render(44100 * 4, L0, R0); b.render(44100 * 4, L1, R1);
        const size_t sk = 44100;
        const double lo0 = sideDb(L0, R0, false, fc * 0.5, sk), lo1 = sideDb(L1, R1, false, fc * 0.5, sk);
        const double hi0 = sideDb(L0, R0, true, fc * 4.0, sk), hi1 = sideDb(L1, R1, true, fc * 4.0, sk);
        // The mid is untouched by the stage; only the output limiter (which sees both channels)
        // can move it a little: difference relative to the mid itself.
        double de = 0, me = 0;
        for (size_t i = sk; i < L0.size(); ++i)
        {
            const double m0 = 0.5 * ((double)L0[i] + R0[i]), m1 = 0.5 * ((double)L1[i] + R1[i]);
            de += (m0 - m1) * (m0 - m1); me += m0 * m0;
        }
        const double mdb = 10.0 * std::log10(de / (me + 1e-30) + 1e-30);
        printf("      Mono Freq %3.0f Hz: side below %.0f Hz %.1f -> %.1f dB, side above %.0f Hz %.1f -> %.1f dB, mid change %.1f dB\n",
               fc, fc * 0.5, lo0, lo1, fc * 4.0, hi0, hi1, mdb);
        char msg[160];
        std::snprintf(msg, sizeof msg, "Mono Freq %.0f Hz: side below fc/2 down >= 20 dB, above 4 fc within 0.5 dB, mid kept (< -40 dB change)", fc);
        CHECK(lo0 - lo1 >= 20.0 && std::fabs(hi0 - hi1) <= 0.5 && mdb < -40.0 && lo0 > -100.0, msg);
    }

    // (4) No click: Mono Bass toggled On / Off and Mono Freq jumps while playing. Each event's
    //     largest sample step (both channels, 4096 samples) against the largest step of the
    //     same render without events (same program, same notes).
    {
        Inst a, u;
        for (Inst* x : {&a, &u}) { x->prog(0); x->set(iSpread, 1.0f); lowChord(*x); }
        std::vector<float> L, R, UL, UR;
        a.render(44100 * 2, L, R); u.render(44100 * 2, UL, UR);
        size_t at[4];
        const char* what[4] = {"On", "400 Hz", "40 Hz", "Off"};
        at[0] = L.size(); a.set(iMono, 1.0f); a.render(22050, L, R); u.render(22050, UL, UR);
        at[1] = L.size(); a.set(iFreq, fnorm(400.0f)); a.render(22050, L, R); u.render(22050, UL, UR);
        at[2] = L.size(); a.set(iFreq, fnorm(40.0f)); a.render(22050, L, R); u.render(22050, UL, UR);
        at[3] = L.size(); a.set(iMono, 0.0f); a.render(22050, L, R); u.render(22050, UL, UR);
        const float ref = std::max(maxStep(UL, 0, UL.size()), maxStep(UR, 0, UR.size()));
        float worst = 0;
        for (int k = 0; k < 4; ++k)
        {
            const float w = std::max(maxStep(L, at[k] - 1, at[k] + 4096), maxStep(R, at[k] - 1, at[k] + 4096));
            const float wu = std::max(maxStep(UL, at[k] - 1, at[k] + 4096), maxStep(UR, at[k] - 1, at[k] + 4096));
            printf("      step after %-6s %.4f (same window without the event %.4f)\n", what[k], w, wu);
            worst = std::max(worst, w);
        }
        printf("      worst step at a toggle / jump: %.4f (largest step without events: %.4f, ratio %.2f)\n", worst, ref, worst / ref);
        CHECK(worst <= ref * 1.1f, "no click when Mono Bass toggles or Mono Freq jumps while playing");
    }

    // (5) Programs set it (every factory program: Off, 120 Hz); a project keeps it; a 1.24 project loads Off.
    {
        Inst a; a.set(iMono, 1.0f); a.set(iFreq, fnorm(200.0f));
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(b.get(iMono) == 1.0f && std::fabs(b.get(iFreq) - fnorm(200.0f)) < 1e-4f, "a project keeps Mono Bass / Mono Freq");
        b.prog(6);
        CHECK(b.get(iMono) == 0.0f && std::fabs(b.get(iFreq) - fnorm(120.0f)) < 1e-4f, "a program change sets the program's Mono Bass (factory: Off, 120 Hz)");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(4); r.run(B);
            auto rc = r.chunk();
            Inst x; x.set(iMono, 1.0f); x.set(iFreq, fnorm(300.0f));
            x.load(rc); x.run(B);
            CHECK(x.get(iMono) == 0.0f && std::fabs(x.get(iFreq) - fnorm(120.0f)) < 1e-4f, "1.24 project: Mono Bass Off, 120 Hz");
        }
    }

    // (6) CPU of the stage (desktop, rough): On vs Off on program 0.
    {
        double t[2];
        for (int on = 0; on < 2; ++on)
        {
            Inst a; a.prog(0); a.set(iMono, (float)on); lowChord(a); a.run(44100);
            LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
            for (int k = 0; k < 4; ++k) a.run(44100 * 5);
            QueryPerformanceCounter(&t1);
            t[on] = (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
        }
        printf("      CPU: Off %.3f s, On %.3f s for 20 s of audio (ratio %.3f)\n", t[0], t[1], t[1] / t[0]);
    }

    printf("RESULT %s", fails ? "FAIL" : "PASS");
    if (fails) printf(" (%d)", fails);
    printf("\n");
    return fails ? 1 : 0;
}
