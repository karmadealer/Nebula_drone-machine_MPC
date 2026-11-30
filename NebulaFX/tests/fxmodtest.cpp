// fxmodtest.cpp - Nebula FX 1.10: shimmer voices (Shim Blend / Shim Mode, Swell on input onsets), the
// mod sources (Chaos / Walk / Follow) in 4 slots, 4 macros x 3 routes, the wet Pan and the binaural space.
//   zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/NebulaFX/tests/fxmodtest.cpp -o <tmp>/fxmodtest.exe
//   fxmodtest.exe <nebula-fx.dll> [<1.9 reference dll> | -]
// Finds parameters by name. Prints RESULT PASS / FAIL. ~40 s.
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn gMain;
static int gFail = 0;
static void check(bool ok, const char* fmt, ...)
{
    va_list a; va_start(a, fmt);
    printf(ok ? "PASS  " : "FAIL  "); vprintf(fmt, a); printf("\n");
    va_end(a);
    if (!ok) ++gFail;
}

static MainFn gRef;

struct Fx
{
    AEffect* e = nullptr;
    explicit Fx(int prog = 0, MainFn fn = nullptr)
    {
        e = (fn ? fn : gMain)(host);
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
    std::string name(int i) { char b[64] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0); return b; }
    std::string text(const char* n) { char b[64] = {}; e->dispatcher(e, effGetParamDisplay, idx(n), 0, b, 0); return b; }
    void setN(const char* n, float norm) { e->setParameter(e, idx(n), norm); }
    void setV(const char* n, float v, float lo, float hi) { setN(n, (v - lo) / (hi - lo)); }
    void setL(const char* n, float v, float lo, float hi) { setN(n, std::log(v / lo) / std::log(hi / lo)); }   // log parameters
    void setC(const char* n, int c, int k) { setN(n, k > 1 ? (float)c / (float)(k - 1) : 0.0f); }
    // block < 0: random block sizes 32..512 (fixed seed).
    void run(const std::vector<float>& inL, const std::vector<float>& inR, std::vector<float>& outL, std::vector<float>& outR,
             int from, int frames, int block = 128)
    {
        static float bl[512], br[512];
        uint32_t rs = 777u;
        outL.resize((size_t)(from + frames)); outR.resize((size_t)(from + frames));
        for (int p = from; p < from + frames; )
        {
            int want = block;
            if (block < 0) { rs = rs * 1664525u + 1013904223u; want = 32 + (int)((rs >> 8) % 481u); }
            const int n = std::min(want, from + frames - p);
            std::memcpy(bl, inL.data() + p, n * 4); std::memcpy(br, inR.data() + p, n * 4);
            float* io[2] = {bl, br};
            e->processReplacing(e, io, io, n);
            std::memcpy(outL.data() + p, bl, n * 4); std::memcpy(outR.data() + p, br, n * 4);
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
static void makeNoise(std::vector<float>& l, std::vector<float>& r, int n, float amp)
{
    l.resize(n); r.resize(n);
    for (int i = 0; i < n; ++i) { l[i] = amp * noise(); r[i] = amp * noise(); }
}
static double rms(const std::vector<float>& x, int a, int b)
{
    double s = 0; for (int i = a; i < b; ++i) s += (double)x[i] * x[i];
    return std::sqrt(s / (double)(b - a > 0 ? b - a : 1));
}
static float peak(const std::vector<float>& x, int a, int b)
{
    float p = 0; for (int i = a; i < b; ++i) { const float v = std::fabs(x[i]); if (!(v <= p)) p = v; } return p;
}
static bool finite(const std::vector<float>& x) { for (float v : x) if (!std::isfinite(v)) return false; return true; }
static double db(double x) { return 20.0 * std::log10(x > 1e-12 ? x : 1e-12); }
static const int SR = 44100;
// Max second difference (click detector) in [a, b).
static float d2(const std::vector<float>& x, int a, int b)
{
    float m = 0; for (int i = a + 2; i < b; ++i) m = std::max(m, std::fabs(x[i] - 2 * x[i - 1] + x[i - 2])); return m;
}

static int progByName(const char* n)
{
    Fx f;
    for (int p = 0; p < f.e->numPrograms; ++p)
    {
        char b[64] = {}; f.e->dispatcher(f.e, effGetProgramNameIndexed, p, 0, b, 0);
        if (!std::strcmp(b, n)) return p;
    }
    printf("FAIL  no program '%s'\n", n); ++gFail; return 0;
}

// Goertzel power (dB) of (L + R) / 2 between lo and hi Hz over [from, from + n), Hann window.
static double band(const std::vector<float>& L, const std::vector<float>& R, int from, int n, double lo, double hi)
{
    const double df = (double)SR / n;
    double e = 0;
    for (double f = std::ceil(lo / df) * df; f <= hi; f += df)
    {
        const double w = 2.0 * 3.14159265358979 * f / SR, k = 2.0 * std::cos(w);
        double s1 = 0, s2 = 0;
        for (int i = 0; i < n; ++i)
        {
            const double win = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979 * i / (n - 1));
            const double s0 = win * 0.5 * ((double)L[from + i] + R[from + i]) + k * s1 - s2;
            s2 = s1; s1 = s0;
        }
        e += s1 * s1 + s2 * s2 - k * s1 * s2;
    }
    return 10.0 * std::log10(e + 1e-30);
}

// Short-time balance (L - R) / (L + R) of the energies in 0.1 s windows from `from`.
static std::vector<double> balance(const std::vector<float>& L, const std::vector<float>& R, int from)
{
    std::vector<double> t;
    for (int i = from; i + 4410 <= (int)L.size(); i += 4410)
    {
        double l = 0, r = 0;
        for (int k = i; k < i + 4410; ++k) { l += (double)L[k] * L[k]; r += (double)R[k] * R[k]; }
        t.push_back((l - r) / (l + r + 1e-20));
    }
    return t;
}

// A "dry" wet path: no reverb, delay, ensemble, tape, evolution: the wet is the input (for pan checks).
static void dryWet(Fx& f)
{
    f.setN("Dry/Wet", 1.0f); f.setN("Rev Mix", 0.0f); f.setN("Dly Mix", 0.0f); f.setN("Ens Mix", 0.0f);
    f.setN("Tape Drive", 0.0f); f.setN("Evo Depth", 0.0f); f.setN("Air", 0.0f); f.setV("Low Cut", 20, 20, 500);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: fxmodtest <nebula-fx.dll> [<1.9 reference dll> | -]\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    gMain = (MainFn)GetProcAddress(h, "VSTPluginMain");
    if (argc > 2 && std::strcmp(argv[2], "-"))
    {
        HMODULE r = LoadLibraryA(argv[2]);
        if (!r) { printf("cannot load %s\n", argv[2]); return 2; }
        gRef = (MainFn)GetProcAddress(r, "VSTPluginMain");
    }
    const int N = 12 * SR;
    std::vector<float> nzL, nzR; makeNoise(nzL, nzR, 70 * SR, 0.2f);

    // (1) Parameters: 48 appended after Str Detune, defaults off; the Knob FX parameters unchanged.
    {
        Fx f;
        const int first = f.idx("Str Detune") + 1;
        const char* want[] = {"Shim Blend", "Shim Mode", "Macro 1", "Macro 2", "Macro 3", "Macro 4"};
        bool ok = f.e->numParams == first + 48;
        for (int k = 0; k < 6; ++k) ok = ok && f.name(first + k) == want[k];
        ok = ok && f.name(first + 6) == "Mac1 Dest A" && f.name(first + 29) == "Mac4 Amt C" && f.name(first + 30) == "Chaos Rate"
                && f.name(first + 33) == "Follow Gain" && f.name(first + 34) == "Mod1 Src" && f.name(first + 45) == "Mod4 Depth"
                && f.name(first + 46) == "Binaural" && f.name(first + 47) == "3D Depth";
        check(ok, "48 parameters appended after Str Detune (Shim Blend ... 3D Depth), %d in all", f.e->numParams);
        check(f.text("Shim Blend") == "Off" && f.text("Shim Mode") == "Normal" && f.text("Binaural") == "Off"
              && f.text("Mod1 Src") == "Off" && f.text("Mac1 Dest A") == "Off", "defaults: Off / Normal / Off");
        check(f.name(1) == "Dry/Wet" && f.name(4) == "Size" && f.name(5) == "Shimmer" && f.name(8) == "Dly Mix"
              && f.name(12) == "Evo Depth" && f.name(11) == "Tape Drive", "Knob FX parameters 1 / 4 / 5 / 8 / 12 / 11 unchanged");
        f.setC("Mod1 Dest", 13, 23);
        check(f.text("Mod1 Dest") == "Pan", "destination 13 = Pan (23 destinations)");
    }

    // (2) 1.9 reference: settings moved while nothing is routed = bit for bit; a 1.9 project with
    // Classic + Shim Intvl +7 loads +12 (Classic ignored it then) and sounds the same.
    if (gRef)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 4, 21, 28})
        {
            Fx a(p), r(p, gRef);
            a.setN("Chaos Rate", 0.9f); a.setN("Walk Rate", 0.1f); a.setN("Follow Time", 0.2f); a.setN("Follow Gain", 0.8f);
            a.setN("3D Depth", 0.2f); a.setC("Mod1 Src", 1, 4); a.setC("Mod1 Dest", 1, 23);   // depth 0
            a.setC("Mac1 Dest A", 1, 23); a.setV("Mac1 Amt A", 50, -100, 100);                  // Macro 1 at 0
            std::vector<float> L0, R0, L1, R1;
            a.run(nzL, nzR, L0, R0, 0, 6 * SR); r.run(nzL, nzR, L1, R1, 0, 6 * SR);
            if (L0 != L1 || R0 != R1) { same = false; printf("      program %d differs\n", p); }
            ++runs;
        }
        check(same, "nothing routed (rates, depth 0 slots, Macro 0 routes): %d programs x 6 s bit-identical to 1.9", runs);
        Fx r(4, gRef); r.setC("Shim Intvl", 1, 4);   // Tape Memory = Classic
        std::vector<float> L0, R0, L1, R1;
        r.run(nzL, nzR, L0, R0, 0, SR);
        auto c = r.chunk();
        Fx a; a.load(c); Fx q(0, gRef); q.load(c);
        a.run(nzL, nzR, L0, R0, 0, 4 * SR); q.run(nzL, nzR, L1, R1, 0, 4 * SR);
        // Every instance opens in the default Rev Mode (Lush) and crossfades to the project's Classic in
        // ~0.1 s; 1.9 ran that Lush moment at the project's +7, 1.10 at +12: a trace of it stays in the
        // tail. Required: the same Shim Intvl text and the difference under -80 dBFS (measured -84).
        float md = 0; for (int i = 0; i < 4 * SR; ++i) md = std::max(md, std::max(std::fabs(L0[i] - L1[i]), std::fabs(R0[i] - R1[i])));
        printf("      1.9 project: Shim Intvl '%s', max difference from 1.9 %.1f dBFS (the opening Lush crossfade)\n", a.text("Shim Intvl").c_str(), db(md));
        check(a.text("Shim Intvl") == "+12 st" && db(md) < -80.0, "a 1.9 project with Classic + Shim Intvl +7 loads +12 and sounds as in 1.9 (< -80 dBFS)");
    }

    // (3) Shimmer voices on a 440 Hz sine (wet only, Shimmer 100 %).
    std::vector<float> sL(N), sR(N);
    for (int i = 0; i < N; ++i) sL[i] = sR[i] = 0.2f * (float)std::sin(2.0 * 3.14159265 * 440.0 * i / SR);
    auto shim = [&](int mode, int interval, float blend, int smode, std::vector<float>& L, std::vector<float>& R)
    {
        Fx f; f.setN("Dry/Wet", 1.0f); f.setN("Rev Mix", 1.0f); f.setN("Shimmer", 1.0f); f.setN("Size", 0.8f);
        f.setN("Dly Mix", 0.0f); f.setN("Evo Depth", 0.0f);
        f.setC("Rev Mode", mode, 2); f.setC("Shim Intvl", interval, 4); f.setN("Shim Blend", blend); f.setC("Shim Mode", smode, 4);
        f.run(sL, sR, L, R, 0, N);
    };
    {
        std::vector<float> L0, R0, L1, R1;
        shim(1, 0, 0.0f, 0, L0, R0); shim(1, 0, 1.0f, 0, L1, R1);
        const double b0 = band(L0, R0, 6 * SR, 8192, 1285, 1355), b1 = band(L1, R1, 6 * SR, 8192, 1285, 1355);
        printf("      Lush: the fifth above the octave (1320 Hz) Blend 0 %.1f dB, Blend 100 %.1f dB\n", b0, b1);
        check(b1 > b0 + 10.0, "Shim Blend adds the fifth above the shimmer interval");
        shim(0, 0, 0.0f, 0, L0, R0); shim(0, 1, 0.0f, 0, L1, R1);
        const double c0 = band(L0, R0, 6 * SR, 8192, 625, 695), c1 = band(L1, R1, 6 * SR, 8192, 625, 695);
        printf("      Classic: 660 Hz band with Shim Intvl +12 %.1f dB, +7 %.1f dB\n", c0, c1);
        check(c1 > c0 + 10.0, "Classic now plays Shim Intvl (+7 = a fifth up)");
        shim(1, 0, 0.0f, 1, L1, R1);
        double d = 0; for (int i = 6 * SR; i < N; ++i) d += std::fabs(L0[i] - L1[i]);
        const double lr = db(rms(L1, 6 * SR, N) / (rms(L0, 6 * SR, N) + 1e-12));
        shim(1, 0, 0.0f, 0, L0, R0);
        const double lv = db(rms(L1, 6 * SR, N) / (rms(L0, 6 * SR, N) + 1e-12));
        printf("      Reverse vs Normal (Lush): level %+.1f dB\n", lv);
        check(std::fabs(lv) < 6.0 && lr == lr, "Shim Mode Reverse plays (level within 6 dB of Normal)");
    }
    {   // Swell: a quiet pad and a loud burst at 4 s; the space ducks right after the burst and blooms back.
        std::vector<float> bL(N), bR(N);
        for (int i = 0; i < N; ++i)
        {
            const float pad = 0.02f * (float)std::sin(2.0 * 3.14159265 * 220.0 * i / SR);
            const float burst = (i >= 4 * SR && i < 4 * SR + SR / 10) ? 0.5f * nzL[i] : 0.0f;
            bL[i] = bR[i] = pad + burst;
        }
        double e[2];
        for (int k = 0; k < 2; ++k)
        {
            Fx f; f.setN("Dry/Wet", 1.0f); f.setN("Rev Mix", 1.0f); f.setN("Shimmer", 0.6f); f.setN("Evo Depth", 0.0f);
            f.setN("Dly Mix", 0.0f); f.setC("Shim Mode", k ? 2 : 0, 4);
            std::vector<float> L, R; f.run(bL, bR, L, R, 0, N);
            e[k] = db(rms(L, 4 * SR + SR / 7, 4 * SR + SR * 4 / 10));
        }
        printf("      Swell: 140-400 ms after an input burst %.1f dB (Normal %.1f dB)\n", e[1], e[0]);
        check(e[1] < e[0] - 6.0, "Shim Mode Swell ducks the space at an input onset (an effect gets no notes)");
    }

    // (4) Mod sources, macros, Pan (wet = the input).
    {
        Fx f; dryWet(f); f.setC("Mod1 Src", 1, 4); f.setC("Mod1 Dest", 13, 23); f.setN("Mod1 Depth", 1.0f);
        f.setL("Chaos Rate", 1.0f, 0.01f, 5.0f);
        std::vector<float> L, R; f.run(nzL, nzR, L, R, 0, N);
        auto t = balance(L, R, 2 * SR);
        double lo = 1e9, hi = -1e9; for (double x : t) { lo = std::min(lo, x); hi = std::max(hi, x); }
        printf("      Chaos -> Pan: balance from %.2f to %.2f\n", lo, hi);
        check(hi - lo > 0.3 && finite(L), "Chaos -> Pan moves the wet signal across the stereo field");
    }
    {
        double r[2];
        for (int k = 0; k < 2; ++k)
        {
            Fx f; dryWet(f); f.setC("Mod1 Src", 3, 4); f.setC("Mod1 Dest", 13, 23); f.setN("Mod1 Depth", 1.0f);
            std::vector<float> iL(nzL.begin(), nzL.begin() + 4 * SR), iR(nzR.begin(), nzR.begin() + 4 * SR);
            for (auto& x : iL) x *= k ? 2.5f : 0.003f;   // about -15 / -60 dBFS
            for (auto& x : iR) x *= k ? 2.5f : 0.003f;
            std::vector<float> L, R; f.run(iL, iR, L, R, 0, 4 * SR);
            r[k] = db(rms(R, 2 * SR, 4 * SR) / (rms(L, 2 * SR, 4 * SR) + 1e-12));
        }
        printf("      Follow -> Pan: right over left %.1f dB for a quiet input, %.1f dB for a loud one\n", r[0], r[1]);
        check(r[1] > 3.0 && r[0] < 1.0, "Follow follows the input level");
    }
    {
        std::vector<float> L0, R0, L1, R1, L2, R2;
        { Fx f; dryWet(f); f.run(nzL, nzR, L0, R0, 0, 3 * SR); }
        { Fx f; dryWet(f); f.setC("Mac1 Dest A", 13, 23); f.setN("Mac1 Amt A", 1.0f); f.run(nzL, nzR, L1, R1, 0, 3 * SR); }
        { Fx f; dryWet(f); f.setC("Mac1 Dest A", 13, 23); f.setN("Mac1 Amt A", 1.0f); f.setN("Macro 1", 0.5f); f.run(nzL, nzR, L2, R2, 0, 3 * SR); }
        const double r = db(rms(R2, SR, 3 * SR) / (rms(L2, SR, 3 * SR) + 1e-12));
        printf("      Macro 1 -> Pan: Macro 50 %% gives right over left %.1f dB\n", r);
        check(L0 == L1 && R0 == R1, "a macro at 0 is bit for bit no route");
        check(r > 3.0 && r < 6.5, "Macro 50 %% x Amt 100 %% = Pan +0.5 (equal-power balance)");
        Fx a; a.setN("Dry/Wet", 0.0f); Fx b; b.setN("Dry/Wet", 0.0f); b.setC("Mac2 Dest A", 14, 23); b.setN("Mac2 Amt A", 1.0f); b.setN("Macro 2", 1.0f);
        Fx c; c.setC("Mac3 Dest A", 16, 23); c.setN("Mac3 Amt A", 1.0f); c.setN("Macro 3", 0.8f); Fx g;
        std::vector<float> A, AR, Bv, BR, C, CR, G, GR;
        a.run(nzL, nzR, A, AR, 0, 3 * SR); b.run(nzL, nzR, Bv, BR, 0, 3 * SR); c.run(nzL, nzR, C, CR, 0, 3 * SR); g.run(nzL, nzR, G, GR, 0, 3 * SR);
        double db_ = 0, dc = 0; for (int i = SR; i < 3 * SR; ++i) { db_ += std::fabs(A[i] - Bv[i]); dc += std::fabs(C[i] - G[i]); }
        check(db_ / (2 * SR) > 1e-3 && dc / (2 * SR) > 1e-3, "a macro opens Dry/Wet from 0 and the Grain cloud from Grain Mix 0");
        // A 0 -> 100 % macro jump on Size and Rev Mix clicks no more than the same jump on the knobs
        // (sine, largest second difference; a Size jump moves the reverb lines either way).
        float at[2];
        for (int j = 0; j < 2; ++j)
        {
            Fx k; k.setN("Dry/Wet", 1.0f);
            if (j == 0) { k.setC("Mac4 Dest A", 1, 23); k.setN("Mac4 Amt A", 1.0f); k.setC("Mac4 Dest B", 4, 23); k.setN("Mac4 Amt B", 1.0f); }
            std::vector<float> KL, KR; k.run(sL, sR, KL, KR, 0, 3 * SR);
            if (j == 0) k.setN("Macro 4", 1.0f); else { k.setN("Size", 1.0f); k.setN("Rev Mix", 1.0f); }
            k.run(sL, sR, KL, KR, 3 * SR, SR);
            at[j] = d2(KL, 3 * SR, 3 * SR + SR / 2);
        }
        printf("      jump to 100 %% Size / Rev Mix: largest 2nd difference by a macro %.4f, by the knobs %.4f\n", at[0], at[1]);
        check(at[0] < 1.5f * at[1] + 1e-3f, "a macro jump clicks no more than the same knob jump");
    }

    // (5) Binaural: Pan +1 (a macro) = 90 degrees right: the left ear 20-34 samples later; centred = Off.
    {
        Fx f; dryWet(f); f.setN("Binaural", 1.0f); f.setN("3D Depth", 1.0f); f.setC("Mac1 Dest A", 13, 23); f.setN("Mac1 Amt A", 1.0f); f.setN("Macro 1", 1.0f);
        std::vector<float> mL(nzL), L, R;   // mono noise: one source
        f.run(mL, mL, L, R, 0, 3 * SR);
        int best = 0; double bv = -1e30;
        for (int lag = -60; lag <= 60; ++lag)
        {
            double s = 0; for (int i = 2 * SR; i < 3 * SR - 64; ++i) s += (double)L[i + (lag > 0 ? lag : 0)] * R[i + (lag < 0 ? -lag : 0)];
            if (s > bv) { bv = s; best = lag; }
        }
        const double hiL = band(L, L, 2 * SR, 4096, 6000, 12000), hiR = band(R, R, 2 * SR, 4096, 6000, 12000);
        printf("      Binaural, Pan +1: left ear %d samples later, its highs %.1f dB below the right's\n", best, hiR - hiL);
        check(best >= 20 && best <= 34 && hiR - hiL > 6.0, "Binaural: a source on the right reaches the left ear later and darker");
        Fx a; dryWet(a); a.setN("Binaural", 1.0f); Fx b; dryWet(b);
        std::vector<float> L0, R0, L1, R1; a.run(nzL, nzR, L0, R0, 0, 2 * SR); b.run(nzL, nzR, L1, R1, 0, 2 * SR);
        float md = 0; for (int i = 0; i < 2 * SR; ++i) md = std::max(md, std::max(std::fabs(L0[i] - L1[i]), std::fabs(R0[i] - R1[i])));
        printf("      Binaural On centred vs Off: max difference %.2g\n", md);
        check(md < 1e-4f, "Binaural On, centred = Off (float rounding)");
    }

    // (6) Block sizes: everything on, bit for bit.
    {
        std::vector<float> ref; float md = 0.0f;
        for (int bs : {128, 37, 512, -1})
        {
            Fx f(progByName("FX Chaos Orbit")); f.setC("Shim Mode", 3, 4); f.setN("Shim Blend", 0.5f);
            f.setC("Mac1 Dest A", 16, 23); f.setN("Mac1 Amt A", 1.0f); f.setN("Macro 1", 0.6f);
            f.setC("Mod4 Src", 3, 4); f.setC("Mod4 Dest", 4, 23); f.setN("Mod4 Depth", 0.2f);
            std::vector<float> L, R; f.run(nzL, nzR, L, R, 0, 8 * SR, bs);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); ++i) md = std::max(md, std::fabs(L[i] - ref[i]));
        }
        printf("      blocks 128 / 37 / 512 / random: max difference %.3g\n", md);
        check(md == 0.0f, "blocks 128 / 37 / 512 / random bit-identical (sources, macros, Swell, Binaural)");
    }

    // (7) Project and CAPTURE / RECALL: the settings come back; RECALL replays Chaos (pan trace).
    {
        Fx a(progByName("FX Chaos Orbit")); a.setN("Macro 2", 0.3f);
        std::vector<float> L, R; a.run(nzL, nzR, L, R, 0, SR);
        auto c = a.chunk();
        Fx b; b.load(c);
        check(b.text("Mod1 Src") == "Chaos" && b.text("Mod1 Dest") == "Pan" && b.text("Binaural") != "Off" && b.text("Macro 2") == "30 %",
              "a project keeps routes, macros and Binaural");
        // Mono noise: the balance is then a function of the pan alone (not of the noise in the window).
        Fx f; dryWet(f); f.setC("Mod1 Src", 1, 4); f.setC("Mod1 Dest", 13, 23); f.setN("Mod1 Depth", 1.0f); f.setL("Chaos Rate", 1.0f, 0.01f, 5.0f);
        std::vector<float> L0, R0;
        f.run(nzL, nzL, L0, R0, 0, 3 * SR);
        f.setN("CAPTURE", 1.0f);
        f.run(nzL, nzL, L0, R0, 3 * SR, 8 * SR);
        f.setN("RECALL", 1.0f);
        std::vector<float> L1, R1;
        f.run(nzL, nzL, L1, R1, 11 * SR, 8 * SR);
        std::vector<float> a0(L0.begin() + 3 * SR, L0.end()), b0(R0.begin() + 3 * SR, R0.end());
        std::vector<float> a1(L1.begin() + 11 * SR, L1.end()), b1(R1.begin() + 11 * SR, R1.end());
        auto t0 = balance(a0, b0, SR), t1 = balance(a1, b1, SR);
        double d = 0, lo = 1e9, hi = -1e9;
        for (size_t i = 0; i < t0.size() && i < t1.size(); ++i) { d = std::max(d, std::fabs(t0[i] - t1[i])); lo = std::min(lo, t0[i]); hi = std::max(hi, t0[i]); }
        printf("      RECALL: the Chaos pan replays within %.4f (swing %.2f)\n", d, hi - lo);
        check(hi - lo > 0.3 && d < 0.02 * (hi - lo), "RECALL replays the Chaos source (as Nebula 1.44)");
    }

    // (8) Extremes: 60 s, every route at +-100 %, fastest sources, macros at 100 %, Blend 100, Both, Binaural.
    {
        Fx f; f.setV("Input", 12, -24, 12); f.setN("Dry/Wet", 1.0f); f.setN("Shim Blend", 1.0f); f.setC("Shim Mode", 3, 4);
        f.setN("Binaural", 1.0f); f.setN("Chaos Rate", 1.0f); f.setN("Walk Rate", 1.0f); f.setN("Follow Time", 0.0f);
        const int dests[4] = {2, 7, 13, 1};
        for (int s = 0; s < 4; ++s)
        {
            char n[32];
            std::snprintf(n, sizeof n, "Mod%d Src", s + 1); f.setC(n, 1 + s % 3, 4);
            std::snprintf(n, sizeof n, "Mod%d Dest", s + 1); f.setC(n, dests[s], 23);
            std::snprintf(n, sizeof n, "Mod%d Depth", s + 1); f.setN(n, (s & 1) ? 0.0f : 1.0f);
        }
        for (int m = 1; m <= 4; ++m)
        {
            char n[32];
            std::snprintf(n, sizeof n, "Macro %d", m); f.setN(n, 1.0f);
            std::snprintf(n, sizeof n, "Mac%d Dest A", m); f.setC(n, 4 + 4 * m, 23);
            std::snprintf(n, sizeof n, "Mac%d Amt A", m); f.setN(n, 1.0f);
            std::snprintf(n, sizeof n, "Mac%d Dest B", m); f.setC(n, 15 + m, 23);
            std::snprintf(n, sizeof n, "Mac%d Amt B", m); f.setN(n, 1.0f);
        }
        std::vector<float> L, R; f.run(nzL, nzR, L, R, 0, 60 * SR);
        printf("      60 s at the extremes: peak %.3f\n", std::max(peak(L, 0, 60 * SR), peak(R, 0, 60 * SR)));
        check(finite(L) && finite(R) && peak(L, 0, 60 * SR) <= 1.0f && peak(R, 0, 60 * SR) <= 1.0f, "extremes: finite, never above 0 dBFS");
    }

    // (9) CPU: program 0 with 4 routes + 4 macros + Binaural vs program 0 (best of 3, 20 s).
    {
        double t[2] = {1e9, 1e9};
        for (int rep = 0; rep < 3; ++rep)
            for (int k = 0; k < 2; ++k)
            {
                Fx f;
                if (k)
                {
                    f.setN("Binaural", 1.0f);
                    for (int s = 1; s <= 4; ++s)
                    {
                        char n[32];
                        std::snprintf(n, sizeof n, "Mod%d Src", s); f.setC(n, 1 + s % 3, 4);
                        std::snprintf(n, sizeof n, "Mod%d Dest", s); f.setC(n, s == 1 ? 13 : s, 23);
                        std::snprintf(n, sizeof n, "Mod%d Depth", s); f.setN(n, 0.7f);
                        std::snprintf(n, sizeof n, "Macro %d", s); f.setN(n, 0.5f);
                        std::snprintf(n, sizeof n, "Mac%d Dest A", s); f.setC(n, 5 + s, 23);
                        std::snprintf(n, sizeof n, "Mac%d Amt A", s); f.setN(n, 0.8f);
                    }
                }
                std::vector<float> L, R;
                const auto t0 = std::chrono::steady_clock::now();
                f.run(nzL, nzR, L, R, 0, 20 * SR);
                t[k] = std::min(t[k], std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
        printf("      CPU 20 s: program 0 %.3f s, + 4 routes, 4 macros, Binaural %.3f s (x%.3f)\n", t[0], t[1], t[1] / t[0]);
        check(t[1] / t[0] < 1.15, "routes, macros and Binaural cost < 15 %% of the effect");
    }

    printf(gFail ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", gFail);
    return gFail ? 1 : 0;
}
