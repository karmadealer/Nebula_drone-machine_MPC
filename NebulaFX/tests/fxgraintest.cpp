// fxgraintest.cpp - Nebula FX 1.4 Grain checks (Phase 22) on the desktop build (no MPC needed).
// Drives nebula-fx.dll through the VST2 ABI. Finds parameters by name.
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/NebulaFX/tests/fxgraintest.cpp -o <tmp>/fxgraintest.exe
// Run:   fxgraintest.exe <nebula-fx.dll> [<nebula-fx 1.3 dll>] [cpu]
//        (second DLL: its project must load Grain off and sound as with 1.3; "cpu" = CPU table only)
// Checks: identity (Grain params 40-47 after Morph, defaults, value texts, 25 programs); Grain Mix 0
// bit-neutral whatever the other Grain settings; Grain Mix 100 changes the sound at a similar
// level; 40 s at the extremes (every Pitch, Reverse 0 / 100, Size / Density min / max, Spray /
// Spread max, Eco / Normal / High, Grain Freeze on) finite and below the limiter; determinism
// (same render twice, blocks 128 / 37 / 512 / random bit-identical); Grain Freeze keeps the cloud
// playing after the input stops (and without it the cloud dies); state round trip (two fresh
// instances bit-identical, values kept); a schema-3 (1.3) project loads Grain off; program
// change applies / removes Grain, keeps Quality, starts Grain Freeze Off; Program Morph
// (continuous Grain params morph to the target, Grain Pitch stays A); CPU (heaviest 1.3 program
// per Quality: Grain off vs worst-case Grain (Size 500, Dens 40) <= 1.40x in Normal; 1.25x before 1.12.1, when the rest cost a third more).
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"
// Nebula FX 1.10: the extra state ("NFX", schema, 37 bytes of evolution state) is no longer the end of
// the chunk (schema 8 appends the mod sources): find its start from the end.
template <class V> static size_t nfxAt(const V& c)
{
    for (size_t i = c.size() >= 37 ? c.size() - 37 : 0; ; --i)
    {
        if (c[i] == 'N' && c[i + 1] == 'F' && c[i + 2] == 'X') return i;
        if (i == 0) break;
    }
    return c.size() - 37;
}

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn gMain, gRef;
static int gFail = 0;
static void check(bool ok, const char* fmt, ...)
{
    va_list a; va_start(a, fmt);
    printf(ok ? "PASS  " : "FAIL  "); vprintf(fmt, a); printf("\n");
    va_end(a);
    if (!ok) ++gFail;
}

static const int SR = 44100;
typedef std::vector<float> Buf;

struct Fx
{
    AEffect* e = nullptr;
    explicit Fx(int prog = 0, MainFn m = nullptr)
    {
        e = (m ? m : gMain)(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        if (prog) e->dispatcher(e, effSetProgram, 0, prog, nullptr, 0);
    }
    ~Fx() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    int idx(const char* name)
    {
        for (int i = 0; i < e->numParams; ++i)
        {
            char b[64] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0);
            if (std::strcmp(b, name) == 0) return i;
        }
        printf("FAIL  no parameter '%s'\n", name); ++gFail; return 0;
    }
    float getN(const char* name) { return e->getParameter(e, idx(name)); }
    void setN(const char* name, float norm) { e->setParameter(e, idx(name), norm); }
    void setV(const char* name, float v, float lo, float hi) { setN(name, (v - lo) / (hi - lo)); }
    void setLog(const char* name, float v, float lo, float hi) { setN(name, std::log(v / lo) / std::log(hi / lo)); }
    void setC(const char* name, int c, int n) { setN(name, n > 1 ? (float)c / (float)(n - 1) : 0.0f); }
    std::string text(const char* name)
    {
        char b[64] = {}; e->dispatcher(e, effGetParamDisplay, idx(name), 0, b, 0); return b;
    }
    // block > 0: fixed size; block 0: random 32..512 (fixed seed).
    void run(const Buf& inL, const Buf& inR, Buf& outL, Buf& outR, int a, int b, int block = 128)
    {
        static float bl[512], br[512];
        uint32_t s = 777;
        for (int p = a; p < b; )
        {
            int n = block;
            if (block == 0) { s = s * 1664525u + 1013904223u; n = 32 + (int)((s >> 8) % 481u); }
            n = std::min(n, b - p);
            std::memcpy(bl, inL.data() + p, (size_t)n * 4); std::memcpy(br, inR.data() + p, (size_t)n * 4);
            float* io[2] = {bl, br};
            e->processReplacing(e, io, io, n);
            std::memcpy(outL.data() + p, bl, (size_t)n * 4); std::memcpy(outR.data() + p, br, (size_t)n * 4);
            p += n;
        }
    }
    std::vector<uint8_t> chunk()
    {
        void* p = nullptr;
        const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<uint8_t>((uint8_t*)p, (uint8_t*)p + n);
    }
    void load(std::vector<uint8_t> c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

static uint32_t rngS = 12345;
static float noise() { rngS = rngS * 1664525u + 1013904223u; return (float)(rngS >> 8) * (2.0f / 16777216.0f) - 1.0f; }
// Test signal: a synthetic phrase (sine notes + noise bursts), stereo, amplitude ~0.25.
static void makeSig(Buf& l, Buf& r, int n)
{
    l.assign((size_t)n, 0.0f); r.assign((size_t)n, 0.0f);
    static const float f[6] = {220.0f, 277.2f, 329.6f, 440.0f, 196.0f, 246.9f};
    const int note = SR / 2;
    for (int i = 0; i < n; ++i)
    {
        const int k = i / note, t = i % note;
        const float env = std::exp(-(float)t / (0.25f * SR));
        const float v = 0.25f * env * (float)std::sin(2.0 * 3.14159265 * f[k % 6] * (double)i / SR) + 0.05f * env * noise();
        l[(size_t)i] = v; r[(size_t)i] = 0.9f * v + 0.02f * noise();
    }
}
static double rms(const Buf& x, int a, int b)
{
    double s = 0; for (int i = a; i < b; ++i) s += (double)x[(size_t)i] * x[(size_t)i];
    return std::sqrt(s / (double)(b - a > 0 ? b - a : 1));
}
static float peak(const Buf& x, int a, int b)
{
    float p = 0; for (int i = a; i < b; ++i) { const float v = std::fabs(x[(size_t)i]); if (!(v <= p)) p = v; } return p;
}
static bool finite(const Buf& x) { for (float v : x) if (!std::isfinite(v)) return false; return true; }
static double db(double x) { return 20.0 * std::log10(x > 1e-12 ? x : 1e-12); }
static bool same(const Buf& a, const Buf& b) { return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * 4) == 0; }

// Render n samples of the signal through an instance (prepared by f).
template <class F> static void render(F setup, const Buf& inL, const Buf& inR, Buf& l, Buf& r, int n, int block = 128, int prog = 0)
{
    Fx x(prog); setup(x);
    l.assign((size_t)n, 0.0f); r.assign((size_t)n, 0.0f);
    x.run(inL, inR, l, r, 0, n, block);
}

static void grainOn(Fx& f, float mix, float size, float dens, int pitch, float spray, float sprd, float rev, bool frz)
{
    f.setV("Grain Mix", mix, 0, 100); f.setLog("Grain Size", size, 20, 500); f.setLog("Grain Dens", dens, 1, 40);
    f.setC("Grain Pitch", pitch, 5); f.setV("Grain Spray", spray, 0, 100); f.setV("Grain Spread", sprd, 0, 100);
    f.setV("Reverse", rev, 0, 100); f.setN("Grain Freeze", frz ? 1.0f : 0.0f);
}

static double cpuOf(int prog, int q, bool grain, double sec, const Buf& inL, const Buf& inR)
{
    Fx f(prog); f.setC("Quality", q, 3);
    if (grain) grainOn(f, 60, 500, 40, 4, 50, 80, 30, false);
    const int n = (int)(sec * SR);
    Buf l((size_t)n), r((size_t)n);
    f.run(inL, inR, l, r, 0, SR, 128);   // warm-up 1 s (fills the ring)
    const auto t0 = std::chrono::steady_clock::now();
    f.run(inL, inR, l, r, 0, n, 128);
    return 100.0 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / sec;
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: fxgraintest nebula-fx.dll [nebula-fx-1.3.dll] [cpu]\n"); return 2; }
    gMain = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    if (!gMain) { printf("cannot load %s\n", argv[1]); return 2; }
    bool cpuOnly = false;
    for (int a = 2; a < argc; ++a)
    {
        if (std::strcmp(argv[a], "cpu") == 0) cpuOnly = true;
        else gRef = (MainFn)GetProcAddress(LoadLibraryA(argv[a]), "VSTPluginMain");
    }
    const int N = 40 * SR;
    Buf inL, inR; makeSig(inL, inR, N);
    if (cpuOnly) goto cpu;

    {   // 1. Identity.
        Fx f;
        check(f.e->numParams >= 48 && f.e->numPrograms >= 25, ">= 48 params (1.5: Freeze Mode follows), >= 25 programs (1.6: 28) (%d, %d)", f.e->numParams, f.e->numPrograms);
        check(f.idx("Morph Target") == 38 && f.idx("Morph") == 39, "Morph Target / Morph stay at 38 / 39");
        const char* nm[8] = {"Grain Mix", "Grain Size", "Grain Dens", "Grain Pitch", "Grain Spray", "Grain Spread", "Reverse", "Grain Freeze"};
        bool at = true; for (int k = 0; k < 8; ++k) at = at && f.idx(nm[k]) == 40 + k;
        check(at, "Grain params at 40-47 (Mix, Size, Dens, Pitch, Spray, Spread, Reverse, Freeze)");
        check((f.text("Grain Mix") == "0" || f.text("Grain Mix") == "Off") && f.getN("Grain Mix") == 0.0f,   // 1.9: talking value "Off"
              "Grain Mix default 0 (%s)", f.text("Grain Mix").c_str());
        printf("INFO  defaults: Size %s, Dens %s, Pitch %s, Spray %s, Spread %s, Reverse %s, Freeze %s\n", f.text("Grain Size").c_str(),
               f.text("Grain Dens").c_str(), f.text("Grain Pitch").c_str(), f.text("Grain Spray").c_str(), f.text("Grain Spread").c_str(),
               f.text("Reverse").c_str(), f.text("Grain Freeze").c_str());
        check(f.getN("Grain Freeze") < 0.5f && f.getN("Grain Pitch") < 0.01f, "Grain Freeze Off, Pitch 0 st by default");
    }

    {   // 2. Grain Mix 0 is bit-neutral whatever the other Grain settings (programs 0 and 15, Normal / High).
        const int n = 10 * SR;
        int bad = 0;
        for (int p : {0, 15})
            for (int q : {1, 2})
            {
                Buf a, b, c, d;
                render([&](Fx& f) { f.setC("Quality", q, 3); }, inL, inR, a, b, n, 128, p);
                render([&](Fx& f) { f.setC("Quality", q, 3); grainOn(f, 0, 500, 40, 4, 100, 100, 100, true); }, inL, inR, c, d, n, 128, p);
                if (!same(a, c) || !same(b, d)) ++bad;
            }
        check(bad == 0, "Grain Mix 0 bit-neutral with every other Grain setting at max (2 programs x Normal / High)");
    }

    {   // 3. Grain Mix 100 / 50 changes the sound at a similar level (Dry/Wet 100, RMS 5-10 s).
        const int n = 10 * SR;
        Buf a, b, c, d, e, g;
        render([&](Fx& f) { f.setN("Dry/Wet", 1); }, inL, inR, a, b, n);
        render([&](Fx& f) { f.setN("Dry/Wet", 1); grainOn(f, 100, 120, 12, 0, 20, 60, 0, false); }, inL, inR, c, d, n);
        render([&](Fx& f) { f.setN("Dry/Wet", 1); grainOn(f, 50, 120, 12, 0, 20, 60, 0, false); }, inL, inR, e, g, n);
        const double r0 = db(rms(a, 5 * SR, n)), r1 = db(rms(c, 5 * SR, n)), r2 = db(rms(e, 5 * SR, n));
        check(!same(a, c) && std::fabs(r1 - r0) <= 3.0 && std::fabs(r2 - r0) <= 3.0,
              "Grain Mix 100 / 50 changes the sound, level within 3 dB of Grain off (%+.1f / %+.1f dB)", r1 - r0, r2 - r0);
    }

    {   // 4. Extremes: 40 s finite, below the limiter / safety clip, not silent.
        struct Case { const char* n; float size, dens; int pitch; float spray, sprd, rev; int q; bool frz; };
        const Case cs[] = {
            {"Pitch 0 / Normal", 120, 12, 0, 20, 60, 0, 1, false}, {"Pitch +12", 120, 12, 1, 20, 60, 0, 1, false},
            {"Pitch +7", 120, 12, 2, 20, 60, 0, 1, false}, {"Pitch -12", 120, 12, 3, 20, 60, 0, 1, false},
            {"Random / Reverse 100", 120, 12, 4, 100, 100, 100, 1, false}, {"Size 20 Dens 40", 20, 40, 4, 100, 100, 50, 1, false},
            {"Size 500 Dens 40", 500, 40, 4, 100, 100, 50, 1, false}, {"Size 500 Dens 1", 500, 1, 0, 0, 0, 0, 1, false},
            {"Size 20 Dens 1", 20, 1, 1, 100, 100, 100, 1, false}, {"max Eco", 500, 40, 4, 100, 100, 50, 0, false},
            {"max High", 500, 40, 4, 100, 100, 50, 2, false}};
        for (const Case& c : cs)
        {
            Buf l, r;
            render([&](Fx& f) {
                f.setC("Quality", c.q, 3); f.setN("Dry/Wet", 1); f.setV("Input", 12, -24, 12);
                f.setN("Rev Mix", 1); f.setN("Size", 1); f.setN("Shimmer", 1); f.setN("Dly Mix", 1); f.setN("Dly Fdbk", 1);
                grainOn(f, 100, c.size, c.dens, c.pitch, c.spray, c.sprd, c.rev, c.frz);
            }, inL, inR, l, r, N);
            const float pk = std::max(peak(l, 0, N), peak(r, 0, N));
            const double lv = db(rms(l, 20 * SR, N));
            check(finite(l) && finite(r) && pk <= 1.0f && lv > -60.0, "40 s %-22s finite, peak %.3f <= 1, RMS 20-40 s %.1f dBFS", c.n, pk, lv);
        }
        // Freeze switched on at 5 s (input keeps coming): still finite and alive.
        Fx f; f.setN("Dry/Wet", 1); grainOn(f, 100, 500, 40, 4, 100, 100, 50, false);
        Buf l((size_t)N), r((size_t)N);
        f.run(inL, inR, l, r, 0, 5 * SR); f.setN("Grain Freeze", 1); f.run(inL, inR, l, r, 5 * SR, N);
        check(finite(l) && finite(r) && db(rms(l, 30 * SR, N)) > -60.0, "Grain Freeze on at 5 s with max settings: finite, cloud alive (%.1f dBFS)", db(rms(l, 30 * SR, N)));
    }

    {   // 5. Determinism: same render twice; blocks 128 / 37 / 512 / random bit-identical.
        const int n = 12 * SR;
        auto setup = [](Fx& f) { f.setN("Dry/Wet", 1); grainOn(f, 70, 180, 20, 4, 60, 90, 40, false); };
        Buf a, b, c, d;
        render(setup, inL, inR, a, b, n, 128, 22);
        render(setup, inL, inR, c, d, n, 128, 22);
        check(same(a, c) && same(b, d), "same render twice bit-identical (program 22 + Grain)");
        int bad = 0;
        for (int bs : {37, 512, 0})
        {
            Buf e, g; render(setup, inL, inR, e, g, n, bs, 22);
            if (!same(a, e) || !same(b, g)) { ++bad; printf("INFO  block %d differs\n", bs); }
        }
        check(bad == 0, "blocks 128 / 37 / 512 / random 32-512 bit-identical");
        // With Morph moving towards a Grain program (Grain params re-read per tick).
        auto mset = [](Fx& f) { f.setN("Morph Target", 23.0f / (float)(f.e->numPrograms - 1)); f.setV("Morph", 60, 0, 100); };
        Buf m1, m2, m3, m4;
        render(mset, inL, inR, m1, m2, n, 128);
        render(mset, inL, inR, m3, m4, n, 0);
        check(same(m1, m3) && same(m2, m4), "Morph 60 %% towards program 23: blocks 128 / random bit-identical");
    }

    {   // 6. Grain Freeze holds the cloud after the input stops; without it the cloud dies.
        //    Reverb / delay / ensemble off so the tail is only grains.
        const int n = 26 * SR;
        Buf sl((size_t)n, 0.0f), sr((size_t)n, 0.0f);
        std::copy(inL.begin(), inL.begin() + 5 * SR, sl.begin()); std::copy(inR.begin(), inR.begin() + 5 * SR, sr.begin());
        double lv[2];
        for (int fz = 0; fz < 2; ++fz)
        {
            Fx f; f.setN("Dry/Wet", 1); f.setN("Rev Mix", 0); f.setN("Dly Mix", 0); f.setN("Ens Mix", 0);
            grainOn(f, 100, 200, 15, 0, 40, 60, 20, false);
            Buf l((size_t)n), r((size_t)n);
            f.run(sl, sr, l, r, 0, 4 * SR);
            if (fz) f.setN("Grain Freeze", 1);
            f.run(sl, sr, l, r, 4 * SR, n);
            lv[fz] = db(rms(l, 21 * SR, n));
        }
        check(lv[1] > -40.0 && lv[0] < -90.0, "Grain Freeze keeps the cloud 16-21 s after the input ends (%.1f dBFS); without it silence (%.1f dBFS)", lv[1], lv[0]);
    }

    {   // 7. State round trip.
        Fx a(22); grainOn(a, 65, 250, 9, 2, 35, 70, 45, false); a.setC("Quality", 2, 3);
        Buf l((size_t)(2 * SR)), r((size_t)(2 * SR));
        a.run(inL, inR, l, r, 0, 2 * SR);
        const auto c = a.chunk();
        Fx b, d; b.load(c); d.load(c);
        check(std::fabs(b.getN("Grain Mix") - a.getN("Grain Mix")) < 1e-6f && std::fabs(b.getN("Grain Size") - a.getN("Grain Size")) < 1e-6f &&
              std::fabs(b.getN("Grain Pitch") - a.getN("Grain Pitch")) < 1e-6f && std::fabs(b.getN("Reverse") - a.getN("Reverse")) < 1e-6f,
              "state: Grain values round-trip");
        check(b.chunk() == c, "state: chunk round-trips byte for byte (schema %u)", (unsigned)c[nfxAt(c) + 3]);
        Buf l1((size_t)(8 * SR)), r1((size_t)(8 * SR)), l2((size_t)(8 * SR)), r2((size_t)(8 * SR));
        b.run(inL, inR, l1, r1, 0, 8 * SR); d.run(inL, inR, l2, r2, 0, 8 * SR);
        check(same(l1, l2) && same(r1, r2) && rms(l1, SR, 8 * SR) > 1e-4, "state: two fresh instances render bit-identically");
    }

    {   // 8. Older projects load Grain off.
        Fx a; a.setV("Rev Mix", 40, 0, 100);
        auto c = a.chunk();
        c[nfxAt(c) + 3] = 3;   // schema 3 = 1.3 (before Grain)
        Fx b; grainOn(b, 50, 300, 20, 1, 50, 50, 50, true);
        b.load(c);
        check(b.getN("Grain Mix") == 0.0f && b.getN("Grain Freeze") < 0.5f && b.getN("Grain Pitch") == 0.0f,
              "a schema-3 chunk loads Grain off (Mix 0, Pitch 0 st, Freeze Off)");
        if (gRef)
        {
            Fx r(0, gRef); r.e->dispatcher(r.e, effSetProgram, 0, 6, nullptr, 0);
            r.setV("Dry/Wet", 80, 0, 100);
            const auto rc = r.chunk();
            Fx x; grainOn(x, 70, 300, 20, 1, 50, 50, 50, true);
            x.load(rc);
            Fx y(0, gRef); y.load(rc);
            const int n = 10 * SR;
            Buf l1((size_t)n), r1((size_t)n), l2((size_t)n), r2((size_t)n);
            x.e->dispatcher(x.e, effMainsChanged, 0, 0, nullptr, 0); x.e->dispatcher(x.e, effSetSampleRate, 0, 0, nullptr, 44100.0f); x.e->dispatcher(x.e, effMainsChanged, 0, 1, nullptr, 0);
            y.e->dispatcher(y.e, effMainsChanged, 0, 0, nullptr, 0); y.e->dispatcher(y.e, effSetSampleRate, 0, 0, nullptr, 44100.0f); y.e->dispatcher(y.e, effMainsChanged, 0, 1, nullptr, 0);
            x.run(inL, inR, l1, r1, 0, n); y.run(inL, inR, l2, r2, 0, n);
            check(x.getN("Grain Mix") == 0.0f && same(l1, l2) && same(r1, r2),
                  "a 1.3.0 project (real 1.3 DLL) loads Grain off into an instance that had Grain on and sounds as with 1.3");
        }
        else printf("INFO  no 1.3 DLL given: real-project check skipped\n");
    }

    {   // 9. Program change applies / removes Grain, keeps Quality, Freeze Off.
        Fx f; f.setC("Quality", 2, 3); f.setN("Grain Freeze", 1);
        int on = 0, off = 0, frz = 0, q = 0;
        for (int p = 0; p < f.e->numPrograms; ++p)
        {
            f.e->dispatcher(f.e, effSetProgram, 0, p, nullptr, 0);
            const bool g = f.getN("Grain Mix") > 0.0f;
            if (p >= 21 && p < 28) on += g ? 1 : 0; else off += g ? 0 : 1;   // 1.7: 28.. = Strings programs (Grain off)
            frz += f.getN("Grain Freeze") < 0.5f ? 1 : 0;
            q += f.getN("Quality") > 0.99f ? 1 : 0;
            if (p == 0) { f.setV("Grain Mix", 80, 0, 100); f.setN("Grain Freeze", 1); }   // a later program must clear these
        }
        const int np = f.e->numPrograms;
        const int ng = std::min(np, 28) - 21;
        check(on == ng && off == np - ng, "programs 21-%d set Grain on, the others (0-20, 28..) Grain off (%d / %d)", 20 + ng, on, off);
        check(frz == np && q == np, "every program starts Grain Freeze Off and keeps Quality High");
        // A single Q-Link write of Evo Freeze is not a program change (no Grain write).
        f.e->dispatcher(f.e, effSetProgram, 0, 0, nullptr, 0);
        f.setV("Grain Mix", 33, 0, 100); f.setN("Evo Freeze", 1);
        check(std::fabs(f.getN("Grain Mix") - 0.33f) < 1e-4f, "touching Evo Freeze alone keeps the Grain settings");
    }

    {   // 10. Morph: continuous Grain params morph; Grain Pitch stays A.
        const int n = 8 * SR;
        Buf t1, t2, m1, m2, p1, p2;
        // Every render starts with a hard restart (a project opened at its settings: no ramps).
        auto restart = [](Fx& f) {
            f.e->dispatcher(f.e, effMainsChanged, 0, 0, nullptr, 0); f.e->dispatcher(f.e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
            f.e->dispatcher(f.e, effMainsChanged, 0, 1, nullptr, 0);
        };
        auto tgt = [&](Fx& f) { restart(f); };
        render(tgt, inL, inR, t1, t2, n, 128, 23);   // program 23 itself
        // A = program 23 with Grain Mix / Spray / Size changed; Morph 100 % -> program 23.
        auto a1 = [](Fx& f) {
            f.setV("Grain Mix", 0, 0, 100); f.setV("Grain Spray", 10, 0, 100); f.setLog("Grain Size", 80, 20, 500);
            f.setN("Morph Target", 23.0f / (float)(f.e->numPrograms - 1)); f.setN("Morph", 1);
            f.e->dispatcher(f.e, effMainsChanged, 0, 0, nullptr, 0); f.e->dispatcher(f.e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
            f.e->dispatcher(f.e, effMainsChanged, 0, 1, nullptr, 0);   // hard restart: Morph without glide
        };
        render(a1, inL, inR, m1, m2, n, 128, 23);
        check(same(t1, m1) && same(t2, m2), "Morph 100 %% from program 23 with Grain Mix / Spray / Size changed = program 23 (bit-identical)");
        auto a2 = [&](Fx& f) { f.setC("Grain Pitch", 1, 5); a1(f); };
        auto a3 = [&](Fx& f) { f.setC("Grain Pitch", 1, 5); restart(f); };
        Buf q1, q2;
        render(a2, inL, inR, m1, m2, n, 128, 23);
        render(a3, inL, inR, q1, q2, n, 128, 23);
        check(!same(t1, m1) && same(q1, m1), "Grain Pitch is not morphed (stays A: +12 st)");
        auto h = [](Fx& f) { f.setN("Morph Target", 23.0f / (float)(f.e->numPrograms - 1)); f.setV("Morph", 50, 0, 100); };
        render(h, inL, inR, p1, p2, n, 128, 0);
        Buf z1, z2; render([](Fx&) {}, inL, inR, z1, z2, n, 128, 0);
        check(!same(p1, z1), "Morph 50 %% towards program 23 moves the sound");
    }

cpu:
    {   // 11. CPU: heaviest 1.3 program per Quality, Grain off vs worst-case Grain on (desktop %, best of 5).
        const char* qn[3] = {"Eco", "Normal", "High"};
        int heavy = 0; double hc = 0;
        // Heaviest 1.3 program = 20 FX Evolving Drift (fxbench table, Phase 17): a timed search
        // here picks by noise (the 1.3 programs are all within ~0.1 % on the desktop).
        (void)hc; heavy = 20;
        printf("INFO  CPU (desktop %% of real time, block 128, best of 5 interleaved), heaviest 1.3 program = %d\n", heavy);
        printf("INFO  Quality | Grain off | worst-case Grain on (Size 500, Dens 40, Random) | ratio\n");
        double ratioN = 0, addEco = 0, addN = 0;
        for (int q = 0; q < 3; ++q)
        {
            double b = 1e9, o = 1e9;
            for (int k = 0; k < 5; ++k) { b = std::min(b, cpuOf(heavy, q, false, 6.0, inL, inR)); o = std::min(o, cpuOf(heavy, q, true, 6.0, inL, inR)); }
            printf("INFO  %-6s | %.3f | %.3f | x%.3f\n", qn[q], b, o, o / b);
            if (q == 1) { ratioN = o / b; addN = o - b; }
            if (q == 0) addEco = o - b;
        }
        check(ratioN <= 1.40, "worst-case Grain adds <= 40 %% to the heaviest program in Normal (x%.3f)", ratioN);
        check(addEco <= addN * 1.1, "Grain in Eco (12 grains) costs no more than in Normal (+%.3f vs +%.3f)", addEco, addN);
        printf("INFO  new programs, Normal: ");
        for (int p = 21; p < 25; ++p) { double c = 1e9; for (int k = 0; k < 3; ++k) c = std::min(c, cpuOf(p, 1, false, 4.0, inL, inR)); printf("%d %.3f  ", p, c); }
        printf("\n");
    }

    printf(gFail ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", gFail);
    return gFail ? 1 : 0;
}
