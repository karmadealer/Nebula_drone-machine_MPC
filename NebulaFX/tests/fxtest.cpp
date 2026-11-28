// fxtest.cpp - Nebula FX 1.2 checks (Evo Sync: see fxsynctest.cpp) on the desktop build (no MPC needed). Windows, VST2 ABI.
//   zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/NebulaFX/tests/fxtest.cpp -o <tmp>/fxtest.exe
//   fxtest.exe plugins/Nebula/NebulaFX/build/native/nebula-fx.dll [levels]   (levels = section 7 only)
// Finds parameters by name. Prints RESULT PASS / FAIL.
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
static MainFn gMain;
static int gFail = 0;
static void check(bool ok, const char* fmt, ...)
{
    va_list a; va_start(a, fmt);
    printf(ok ? "PASS  " : "FAIL  "); vprintf(fmt, a); printf("\n");
    va_end(a);
    if (!ok) ++gFail;
}

struct Fx
{
    AEffect* e = nullptr;
    Fx(int prog = 0)
    {
        e = gMain(host);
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
    // Normalised write for a choice / bool (n options) or a float in [lo, hi].
    void setN(const char* name, float norm) { e->setParameter(e, idx(name), norm); }
    void setV(const char* name, float v, float lo, float hi) { setN(name, (v - lo) / (hi - lo)); }
    void setC(const char* name, int c, int n) { setN(name, n > 1 ? (float)c / (float)(n - 1) : 0.0f); }
    void run(const float* inL, const float* inR, float* outL, float* outR, int frames, int block = 128)
    {
        static float bl[512], br[512];
        for (int p = 0; p < frames; p += block)
        {
            const int n = frames - p < block ? frames - p : block;
            std::memcpy(bl, inL + p, n * 4); std::memcpy(br, inR + p, n * 4);
            float* io[2] = {bl, br};
            e->processReplacing(e, io, io, n);   // in place, like the MPC
            std::memcpy(outL + p, bl, n * 4); std::memcpy(outR + p, br, n * 4);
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
static int kProgs = 21;   // 8 (1.0) + 13 (1.1 sound bank); 1.4: + 4 Grain programs (read from the DLL, >= 21)

// Max second difference (click detector) in [a, b).
static float d2(const std::vector<float>& x, int a, int b)
{
    float m = 0; for (int i = a + 2; i < b; ++i) m = std::max(m, std::fabs(x[i] - 2 * x[i - 1] + x[i - 2])); return m;
}

static void maxSettings(Fx& f, int mode, int interval, int quality, float outDb)
{
    f.setV("Input", 12, -24, 12); f.setV("Output", outDb, -24, 6);
    f.setN("Dry/Wet", 1); f.setN("Rev Mix", 1); f.setN("Size", 1); f.setN("Shimmer", 1); f.setN("Bloom", 1);
    f.setN("Dly Mix", 1); f.setN("Dly Fdbk", 1); f.setN("Ens Mix", 1); f.setN("Ens Depth", 1); f.setN("Tape Drive", 1);
    f.setN("Evo Depth", 1); f.setN("Evo Speed", 1); f.setN("Air", 1); f.setN("Wow", 1); f.setN("Width", 1);
    f.setN("Rev Damp", 0); f.setN("Dly Tone", 1); f.setN("Low Cut", 0);
    f.setC("Rev Mode", mode, 2); f.setC("Shim Intvl", interval, 4); f.setC("Quality", quality, 3);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: fxtest nebula-fx.dll\n"); return 2; }
    gMain = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    if (!gMain) { printf("cannot load %s\n", argv[1]); return 2; }
    { Fx p; kProgs = p.e->numPrograms; }
    if (argc > 2 && std::strcmp(argv[2], "levels") == 0) goto levels;   // only section 7 (tuning)

    {   // Identity.
        Fx f;
        check(f.e->numParams >= 38 && kProgs >= 21, ">= 38 params (1.3: 40, 1.4: 48), >= 21 programs (%d, %d)", f.e->numParams, f.e->numPrograms);
        check(f.e->uniqueID == (('K' << 24) | ('A' << 16) | ('E' << 8) | '4') && !(f.e->flags & effFlagsIsSynth),
              "uid KAE4, effect");
        check(f.idx("Output") == 0 && f.idx("Quality") == 35 && f.idx("Evo Sync") == 36 && f.idx("Evo Div") == 37,
              "Output = param 0, Quality = 35, Evo Sync / Evo Div = 36 / 37 (1.2, appended)");
    }

    // 1. 60 s at max feedback / shimmer / bloom with noise, Freeze on at 20 s (input keeps
    //    coming, frozen = no new input) and off at 45 s. Output -24 dB = runaway check below the
    //    limiter; Output 0 dB = clipping check.
    {
        std::vector<float> nl, nr; makeNoise(nl, nr, 60 * SR, 0.5f);
        struct Case { int mode, iv, q; const char* name; } cases[] = {
            {0, 0, 1, "Classic"}, {1, 0, 1, "Lush +12"}, {1, 1, 1, "Lush +7"}, {1, 2, 1, "Lush +19"},
            {1, 3, 1, "Lush -12"}, {1, 0, 2, "Lush High"}, {1, 0, 0, "Eco"}};
        for (const Case& c : cases)
            for (float outDb : {-24.0f, 0.0f})
            {
                Fx f; maxSettings(f, c.mode, c.iv, c.q, outDb);
                std::vector<float> l(nl.size()), r(nl.size());
                f.run(nl.data(), nr.data(), l.data(), r.data(), 20 * SR);
                f.setN("Freeze", 1);
                f.run(nl.data() + 20 * SR, nr.data() + 20 * SR, l.data() + 20 * SR, r.data() + 20 * SR, 25 * SR);
                f.setN("Freeze", 0);
                f.run(nl.data() + 45 * SR, nr.data() + 45 * SR, l.data() + 45 * SR, r.data() + 45 * SR, 15 * SR);
                const bool fin = finite(l) && finite(r);
                const float pk = std::max(peak(l, 0, 60 * SR), peak(r, 0, 60 * SR));
                const double a = rms(l, 10 * SR, 20 * SR), fz1 = rms(l, 25 * SR, 30 * SR), fz2 = rms(l, 40 * SR, 45 * SR);
                const double b = rms(l, 50 * SR, 60 * SR);
                if (outDb < 0)
                    check(fin && pk < 0.84f && db(b) < db(a) + 1.5 && db(fz2) < db(fz1) + 1.0 && db(fz1) > db(a) - 12.0,
                          "60 s max %-9s Out -24: finite, peak %.3f (< limiter), RMS 10-20 s %.1f / 50-60 s %.1f dB, frozen 25-30 s %.1f / 40-45 s %.1f dB",
                          c.name, pk, db(a), db(b), db(fz1), db(fz2));
                else
                    check(fin && pk <= 1.0f, "60 s max %-9s Out 0:   finite, peak %.3f (<= 1.0, limiter + safety clip)", c.name, pk);
            }
    }

    // 2. Silence in -> silence out after the tail (default and largest size, after Freeze off).
    for (int variant = 0; variant < 3; ++variant)
    {
        Fx f;
        if (variant >= 1) { f.setN("Size", 1); f.setN("Shimmer", 1); f.setN("Dly Fdbk", 1); }
        std::vector<float> nl, nr; makeNoise(nl, nr, 3 * SR, 0.5f);
        std::vector<float> zl(90 * SR, 0.0f), zr(90 * SR, 0.0f), l(93 * SR), r(93 * SR);
        f.run(nl.data(), nr.data(), l.data(), r.data(), 3 * SR);
        if (variant == 2) { f.setN("Freeze", 1); f.run(zl.data(), zr.data(), l.data() + 3 * SR, r.data() + 3 * SR, 10 * SR); f.setN("Freeze", 0); }
        const int start = variant == 2 ? 13 * SR : 3 * SR;
        f.run(zl.data(), zr.data(), l.data() + start, r.data() + start, 93 * SR - start);
        const float pk = std::max(peak(l, 92 * SR, 93 * SR), peak(r, 92 * SR, 93 * SR));
        const float frozen = variant == 2 ? peak(l, 12 * SR, 13 * SR) : 0.0f;
        static const char* nm[3] = {"Init", "Size/Shimmer/Fdbk max", "after 10 s Freeze"};
        check(pk < 1e-4f && (variant != 2 || frozen > 0.01f), "silence out after the tail (%s): last second peak %.1f dBFS%s",
              nm[variant], db(pk), variant == 2 ? " (Freeze held the tail)" : "");
    }

    // 3. Dry/Wet 0 %: bit-transparent below the limiter threshold.
    {
        Fx f; f.setN("Dry/Wet", 0); f.setN("Evo Depth", 1);
        std::vector<float> nl, nr; makeNoise(nl, nr, 5 * SR, 0.25f);
        std::vector<float> l(nl.size()), r(nl.size());
        f.run(nl.data(), nr.data(), l.data(), r.data(), (int)nl.size(), 37);
        const size_t o = SR, m = (nl.size() - o) * 4;   // after the 30 ms glide from the default 50 %
        check(std::memcmp(l.data() + o, nl.data() + o, m) == 0 && std::memcmp(r.data() + o, nr.data() + o, m) == 0,
              "Dry/Wet 0 %%: output bit-identical to the input after the knob glide (block 37, Evo Depth 100)");
    }

    // 4. Block-size independence (all programs, 8 s noise, blocks 128 vs 37).
    {
        std::vector<float> nl, nr; makeNoise(nl, nr, 8 * SR, 0.3f);
        int bad = 0;
        for (int p = 0; p < kProgs; ++p)
        {
            std::vector<float> a(nl.size()), b(nl.size()), c(nl.size()), d(nl.size());
            { Fx f(p); f.setN("Evo Speed", 1); f.setN("Evo Depth", 1); f.run(nl.data(), nr.data(), a.data(), b.data(), (int)nl.size(), 128); }
            { Fx f(p); f.setN("Evo Speed", 1); f.setN("Evo Depth", 1); f.run(nl.data(), nr.data(), c.data(), d.data(), (int)nl.size(), 37); }
            if (std::memcmp(a.data(), c.data(), a.size() * 4) || std::memcmp(b.data(), d.data(), b.size() * 4)) { printf("      program %d differs\n", p); ++bad; }
        }
        check(bad == 0, "block size 128 vs 37 bit-identical on all programs (Evo Depth / Speed 100)");
    }

    // 5. No clicks on Freeze on / off, Rev Mode, Quality switches, RECALL / RE-EVOLVE (220 Hz sine).
    {
        const int n = 12 * SR;
        std::vector<float> sl(n), sr(n);
        for (int i = 0; i < n; ++i) sl[i] = sr[i] = 0.3f * (float)std::sin(2.0 * 3.14159265358979 * 220.0 * i / SR);
        struct Sw { const char* name; int c, nOpt; int from; } sw[] = {
            {"Freeze", 1, 2, 0}, {"Freeze", 0, 2, 1}, {"Rev Mode", 0, 2, 1}, {"Rev Mode", 1, 2, 0},
            {"Quality", 2, 3, 1}, {"Quality", 1, 3, 2}, {"Quality", 0, 3, 1}, {"Shim Intvl", 3, 4, 0},
            {"RE-EVOLVE", 1, 2, 0}, {"CAPTURE", 1, 2, 0}};
        for (const Sw& s : sw)
        {
            Fx f; f.setN("Evo Depth", 1); f.setN("Shimmer", 0.6f);
            f.setC(s.name, s.from, s.nOpt);
            if (std::strcmp(s.name, "CAPTURE") == 0) f.setN("Evo Speed", 1);
            std::vector<float> l(n), r(n);
            f.run(sl.data(), sr.data(), l.data(), r.data(), 6 * SR);
            f.setC(s.name, s.c, s.nOpt);
            if (std::strcmp(s.name, "CAPTURE") == 0) { f.run(sl.data(), sr.data(), l.data() + 6 * SR, r.data() + 6 * SR, 3 * SR); f.setN("RECALL", 1); }
            const int at = std::strcmp(s.name, "CAPTURE") == 0 ? 9 * SR : 6 * SR;
            f.run(sl.data() + 6 * SR, sr.data() + 6 * SR, l.data() + 6 * SR + (at - 6 * SR), r.data() + 6 * SR + (at - 6 * SR), n - at);
            const float before = d2(l, at - SR, at), after = d2(l, at, at + SR / 2);
            check(after <= 1.5f * before + 1e-3f, "no click: %-10s -> %d%s (max 2nd diff %.4f before, %.4f after)",
                  s.name, s.c, std::strcmp(s.name, "CAPTURE") == 0 ? " then RECALL 3 s later" : "", before, after);
        }
    }

    // 6. State: evolution position saved; a loaded chunk re-saves identically before and after reset.
    {
        std::vector<float> nl, nr; makeNoise(nl, nr, 10 * SR, 0.2f);
        std::vector<float> l(nl.size()), r(nl.size());
        Fx a; a.setN("Evo Speed", 1);
        a.run(nl.data(), nr.data(), l.data(), r.data(), 4 * SR);
        a.setN("CAPTURE", 1);
        a.run(nl.data(), nr.data(), l.data(), r.data(), 3 * SR);
        a.setN("RE-EVOLVE", 1);
        a.run(nl.data(), nr.data(), l.data(), r.data(), 128);
        const auto ca = a.chunk();
        Fx b; b.load(ca);
        const auto cb = b.chunk();
        check(ca == cb, "state: chunk with evolution state (%zu bytes) re-saved identically after load", ca.size());
        // Evolution state is in the chunk: gen = 1, captured valid.
        const uint8_t* x = ca.data() + nfxAt(ca);
        check(x[0] == 'N' && x[1] == 'F' && x[2] == 'X' && x[3] >= 2 && x[16] == 1 && x[20] == 1,
              "state: extra state NFX schema >= 2 (1.2; 1.3: 3), generation 1 after RE-EVOLVE, capture stored");
        // Same evolution after load: render both 3 s from silence-filled buffers (outputs differ by the
        // old tails, so compare the generation / time through re-save after processing).
        b.run(nl.data(), nr.data(), l.data(), r.data(), 128);
        a.run(nl.data(), nr.data(), l.data(), r.data(), 128);
        const auto ca2 = a.chunk(), cb2 = b.chunk();
        check(std::memcmp(ca2.data() + nfxAt(ca2), cb2.data() + nfxAt(cb2), 37) == 0,
              "state: loaded instance continues the same evolution clock (bit-identical extra state)");
        // A program change / load is not a press.
        Fx c; c.setN("RE-EVOLVE", 1); c.run(nl.data(), nr.data(), l.data(), r.data(), 256);
        auto cc = c.chunk();
        Fx d; d.load(cc); d.run(nl.data(), nr.data(), l.data(), r.data(), 256);
        d.e->dispatcher(d.e, effSetProgram, 0, 3, nullptr, 0); d.run(nl.data(), nr.data(), l.data(), r.data(), 256);
        const auto cd = d.chunk();
        const uint8_t* y = cd.data() + nfxAt(cd);
        check(y[16] == 1, "state: loading a chunk with RE-EVOLVE on and a program change are not presses (gen %u, expected 1)", (unsigned)y[16]);
    }

levels:
    // 7. Program levels and CPU, every program, three signals (20 s each, RMS 5-20 s):
    //    pink-ish noise 0.25, a synthetic drum loop (kick / snare / hats, 120 BPM) and a 220 Hz
    //    sine 0.25. Programs 0-7 (1.0) keep their 3 dB check on noise; programs 8.. (1.1) must be
    //    within 1.5 dB of program 0 on every signal. Also: every program sets Freeze Off, MASTER
    //    programs keep Dry/Wet <= 25 %, and a program change keeps Quality.
    {
        const int N = 20 * SR;
        std::vector<float> sig[3][2];
        makeNoise(sig[0][0], sig[0][1], N, 0.25f);
        {
            std::vector<float>& nl = sig[0][0]; std::vector<float>& nr = sig[0][1];
            float b0 = 0, b1 = 0;   // pinkish: two one-pole low-passes mixed
            for (int i = 0; i < N; ++i) { b0 = 0.97f * b0 + 0.03f * nl[i]; b1 = 0.6f * b1 + 0.4f * nl[i]; nl[i] = 2.0f * b0 + 0.5f * b1; nr[i] = nl[i] * 0.9f + 0.1f * nr[i]; }
        }
        {   // Drum loop: 16th grid at 120 BPM; kick on 1/3 (and the "and" of 3), snare on 2/4, hats on 8ths.
            std::vector<float>& l = sig[1][0]; std::vector<float>& r = sig[1][1];
            l.assign(N, 0.0f); r.assign(N, 0.0f);
            const int step = SR / 8;   // a 16th at 120 BPM
            float hp = 0, prev = 0;
            for (int s16 = 0; s16 * step < N; ++s16)
            {
                const int k = s16 % 16, t0 = s16 * step;
                const bool kick = k == 0 || k == 8 || k == 10, snare = k == 4 || k == 12, hat = (k % 2) == 0;
                double ph = 0;
                for (int i = 0; i < step && t0 + i < N; ++i)
                {
                    const float t = (float)i / SR;
                    float v = 0;
                    if (kick) { ph += 2.0 * 3.14159265 * (50.0 + 90.0 * std::exp(-t * 30.0)) / SR; v += 0.7f * std::exp(-t * 9.0f) * (float)std::sin(ph); }
                    const float n = noise();
                    if (snare) v += std::exp(-t * 18.0f) * (0.35f * n + 0.25f * (float)std::sin(2.0 * 3.14159265 * 185.0 * t));
                    hp = 0.5f * (hp + n - prev); prev = n;   // crude high-pass for the hats
                    if (hat) v += 0.25f * std::exp(-t * 60.0f) * hp;
                    l[t0 + i] = v; r[t0 + i] = v;
                }
            }
        }
        sig[2][0].resize(N); sig[2][1].resize(N);
        for (int i = 0; i < N; ++i) sig[2][0][i] = sig[2][1][i] = 0.25f * (float)std::sin(2.0 * 3.14159265 * 220.0 * i / SR);
        const char* sigName[3] = {"noise", "drums", "sine"};
        double inRms[3];
        for (int s = 0; s < 3; ++s) inRms[s] = rms(sig[s][0], 5 * SR, N);

        printf("INFO  program | dB vs input: noise drums sine | dB vs prog 0: noise drums sine | peak | CPU %% (desktop, block 128, noise)\n");
        double ref[3] = {0, 0, 0};
        for (int p = 0; p < kProgs + 2; ++p)
        {
            const bool worst = p >= kProgs;
            double lv[3], pk = 0, cpu = 0; bool fin = true;
            char nm[64] = {};
            for (int s = 0; s < 3; ++s)
            {
                Fx f(worst ? 0 : p);
                if (p == kProgs)     { maxSettings(f, 1, 0, 2, 0); f.setV("Input", 0, -24, 12); }   // worst: Lush + High + all on
                if (p == kProgs + 1) { maxSettings(f, 1, 0, 0, 0); f.setV("Input", 0, -24, 12); }   // same in Eco
                if (s == 0 && !worst)
                {
                    f.e->dispatcher(f.e, effGetProgramName, 0, 0, nm, 0);
                    check(f.e->getParameter(f.e, f.idx("Freeze")) < 0.5f, "program %d (%s) sets Freeze Off", p, nm);
                    if (std::strncmp(nm, "MASTER", 6) == 0)
                        check(f.e->getParameter(f.e, f.idx("Dry/Wet")) <= 0.25f + 1e-6f, "program %d (%s) Dry/Wet <= 25 %%", p, nm);
                }
                std::vector<float> l(N), r(N);
                const auto t0 = std::chrono::steady_clock::now();
                f.run(sig[s][0].data(), sig[s][1].data(), l.data(), r.data(), N);
                if (s == 0) cpu = 100.0 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 20.0;
                lv[s] = db(std::sqrt(0.5 * (rms(l, 5 * SR, N) * rms(l, 5 * SR, N) + rms(r, 5 * SR, N) * rms(r, 5 * SR, N))) / inRms[s]);
                pk = std::max(pk, (double)std::max(peak(l, 0, N), peak(r, 0, N)));
                fin = fin && finite(l) && finite(r);
            }
            if (p == 0) for (int s = 0; s < 3; ++s) ref[s] = lv[s];
            printf("INFO  %2d %-20s %+5.1f %+5.1f %+5.1f | %+5.1f %+5.1f %+5.1f | %.2f | %.2f %%\n", p,
                   p == kProgs ? "worst (Lush High)" : (p == kProgs + 1 ? "worst (Eco)" : nm),
                   lv[0], lv[1], lv[2], lv[0] - ref[0], lv[1] - ref[1], lv[2] - ref[2], pk, cpu);
            if (worst) { check(fin && pk <= 1.0, "%s finite, peak <= 1", p == kProgs ? "worst (Lush High)" : "worst (Eco)"); continue; }
            if (p < 8) check(fin && std::fabs(lv[0] - ref[0]) <= 3.0, "program %d level within 3 dB of program 0 on noise (%+.1f dB)", p, lv[0] - ref[0]);
            else
                for (int s = 0; s < 3; ++s)
                    check(fin && pk <= 1.0 && std::fabs(lv[s] - ref[s]) <= 1.5, "program %d level within 1.5 dB of program 0 on %s (%+.1f dB)", p, sigName[s], lv[s] - ref[s]);
        }
    }

    {   // A program change keeps Quality (programs stop before CAPTURE / RECALL / RE-EVOLVE / Quality).
        Fx f; f.setC("Quality", 2, 3);
        int bad = 0;
        for (int p = 0; p < kProgs; ++p) { f.e->dispatcher(f.e, effSetProgram, 0, p, nullptr, 0); if (f.e->getParameter(f.e, f.idx("Quality")) < 0.99f) ++bad; }
        check(bad == 0, "every program change keeps Quality High");
    }

    printf(gFail ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", gFail);
    return gFail ? 1 : 0;
}
