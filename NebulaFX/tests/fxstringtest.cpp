// Nebula FX 1.7 Strings harness (Phase 27): Nebula 1.18's sympathetic strings in the FX chain.
// Compiles NebulaFX.cpp in (private members opened) to read / solo the strings of the stage.
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src -Iplugins/Nebula/NebulaFX/src plugins/Nebula/NebulaFX/tests/fxstringtest.cpp -o <tmp>/fxstringtest.exe
// Run:   fxstringtest.exe [<nebula-fx 1.6 dll> new=<nebula-fx 1.7 dll>] [cpu]
//        (1.6 DLL: its project must load Strings off into the 1.7 DLL and sound as with 1.6, DLL vs DLL
//        because this exe's own compile of NebulaFX.cpp may round differently; cpu = CPU table only)
// Checks: identity (Root, Scale, Str Mix .. Str Detune at 50-57 after Evo Grain, defaults, value
// texts, 31 programs, Morph Target 31 choices); Str Mix 0 bit-neutral whatever the other Strings /
// Root / Scale settings; tuning (every string of three Root / Scale / Range sets, soloed, rings
// within 0.5 ct of its scale note in Equal temperament, notes from the root in octave 3, all in the
// scale); Str Mix 100 / 50 changes the sound at a similar level; the strings ring on after the
// input stops; 40 s at the extremes finite and below the limiter (Eco / Normal / High); determinism
// (blocks 128 / 37 / 512 / random bit-identical, also while morphing); no clicks at Str Mix /
// Root / Scale / Range jumps; state round trip; a schema-6 (1.6) chunk and a real 1.6 project load
// Strings off; programs 28-30 on, 0-27 off, a program change keeps Root / Scale / Quality; Morph
// (continuous Str params morph, Str Range / Root / Scale stay A); CPU (heaviest 1.6 program 20,
// worst-case strings <= +20 % in Normal).
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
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
#define private public
#define protected public
#include "NebulaFX.cpp"
#undef private
#undef protected

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn gRef = nullptr, gNew = nullptr;
static int fails = 0;
static void check(bool ok, const char* fmt, ...)
{
    va_list a; va_start(a, fmt);
    printf(ok ? "PASS  " : "FAIL  "); vprintf(fmt, a); printf("\n");
    va_end(a);
    if (!ok) ++fails;
}
typedef std::vector<float> Buf;
static const int SR = 44100;
typedef NebulaFX P;

struct Inst
{
    AEffect* e;
    NebulaFX* fx = nullptr;
    explicit Inst(int prog = 0, MainFn m = nullptr, float sr = 44100.0f)
    {
        e = m ? m(host) : VSTPluginMain(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, sr);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        if (!m) fx = static_cast<NebulaFX*>(static_cast<mpc::Plugin*>(e->object));
        if (prog) e->dispatcher(e, effSetProgram, 0, prog, nullptr, 0);
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    void set(int i, float plain) { fx->set(i, plain); }
    float get(int i) { return fx->get(i); }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, p, nullptr, 0); }
    void restart(float sr = 44100.0f)
    {
        e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, sr);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    }
    std::string text(int i) { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    std::string name(int i) { char b[256] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0); return b; }
    // block > 0: fixed size; block 0: random 32..512 (fixed seed).
    void run(const Buf& inL, const Buf& inR, Buf& outL, Buf& outR, int a, int b, int block = 128)
    {
        static float bl[512], br[512];
        uint32_t s = 777;
        if ((int)outL.size() < b) { outL.resize((size_t)b); outR.resize((size_t)b); }
        for (int p = a; p < b; )
        {
            int n = block;
            if (block == 0) { s = s * 1664525u + 1013904223u; n = 32 + (int)((s >> 8) % 481u); }
            n = std::min(n, b - p);
            for (int i = 0; i < n; ++i) { bl[i] = p + i < (int)inL.size() ? inL[(size_t)(p + i)] : 0.0f; br[i] = p + i < (int)inR.size() ? inR[(size_t)(p + i)] : 0.0f; }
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
// Test signal: a synthetic phrase (sine notes + noise bursts), stereo, amplitude ~0.25 (as fxgraintest).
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

// |DTFT| of x[from, from+n) at f (Hann window), and the strongest peak within +-range ct of f0.
static double dtft(const Buf& x, size_t from, size_t n, double f, double sr)
{
    const double kPi = 3.14159265358979323846;
    double re = 0, im = 0;
    const double w = 2.0 * kPi * f / sr, wh = 2.0 * kPi / (double)n;
    const double cw = std::cos(w), sw = std::sin(w), ch = std::cos(wh), sh = std::sin(wh);
    double pr = 1, pi = 0, hr = 1, hi = 0;
    for (size_t i = 0; i < n && from + i < x.size(); ++i)
    {
        const double h = 0.5 - 0.5 * hr;
        re += h * x[from + i] * pr; im -= h * x[from + i] * pi;
        const double npr = pr * cw - pi * sw; pi = pr * sw + pi * cw; pr = npr;
        const double nhr = hr * ch - hi * sh; hi = hr * sh + hi * ch; hr = nhr;
        if ((i & 1023) == 1023)
        {
            pr = std::cos(w * (double)(i + 1)); pi = std::sin(w * (double)(i + 1));
            hr = std::cos(wh * (double)(i + 1)); hi = std::sin(wh * (double)(i + 1));
        }
    }
    return std::sqrt(re * re + im * im);
}
static double peakHz(const Buf& x, size_t from, size_t n, double f0, double sr, double range = 30.0)
{
    double best = 0, bc = 0;
    for (double c = -range; c <= range; c += 1.0)
    {
        const double v = dtft(x, from, n, f0 * std::exp2(c / 1200.0), sr);
        if (v > best) { best = v; bc = c; }
    }
    double a = bc - 1.0, b = bc + 1.0;
    const double g = 0.6180339887;
    for (int it = 0; it < 30; ++it)
    {
        const double c1 = b - g * (b - a), c2 = a + g * (b - a);
        if (dtft(x, from, n, f0 * std::exp2(c1 / 1200.0), sr) > dtft(x, from, n, f0 * std::exp2(c2 / 1200.0), sr)) b = c2; else a = c1;
    }
    return f0 * std::exp2(0.5 * (a + b) / 1200.0);
}

struct Clicks { long long at = 0, total = 0, n = 0, nAt = 0; double expect() const { return n ? (double)total * nAt / n : 0; } };
static Clicks clicks(const Buf& x, const std::vector<size_t>& starts)
{
    Clicks c;
    std::vector<char> mark(x.size(), 0);
    for (size_t s : starts) for (size_t k = s; k < s + 2 && k < x.size(); ++k) mark[k] = 1;
    double run = 1e-6;
    for (size_t i = 2; i < x.size(); ++i)
    {
        const double d2 = std::fabs((double)x[i] - 2.0 * x[i - 1] + x[i - 2]);
        const bool out = d2 > 10.0 * run && d2 > 0.005;
        run += (d2 - run) * 0.001;
        ++c.n; if (mark[i]) ++c.nAt;
        if (out) { ++c.total; if (mark[i]) ++c.at; }
    }
    return c;
}

// Worst-case strings: Mix 100, Decay 30 s, Bright 100, Spread 100, 3 Oct, Detune 100.
static void strMax(Inst& f)
{
    f.set(P::kStrMix, 100); f.set(P::kStrDecay, 30); f.set(P::kStrBright, 100); f.set(P::kStrSpread, 100);
    f.set(P::kStrRange, 2); f.set(P::kStrDetune, 100);
}
static void strOn(Inst& f, float mix, float decay, float bright, int range, float detune)
{
    f.set(P::kStrMix, mix); f.set(P::kStrDecay, decay); f.set(P::kStrBright, bright); f.set(P::kStrRange, (float)range);
    f.set(P::kStrDetune, detune);
}

static double cpuOf(int prog, int q, bool str, double sec, const Buf& inL, const Buf& inR)
{
    Inst f(prog); f.set(P::kQuality, (float)q);
    if (str) strMax(f);
    const int n = (int)(sec * SR);
    Buf l((size_t)n), r((size_t)n);
    f.run(inL, inR, l, r, 0, SR, 128);   // warm-up 1 s
    const auto t0 = std::chrono::steady_clock::now();
    f.run(inL, inR, l, r, 0, n, 128);
    return 100.0 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / sec;
}

int main(int argc, char** argv)
{
    bool cpuOnly = false;
    for (int a = 1; a < argc; ++a)
    {
        if (std::strcmp(argv[a], "cpu") == 0) cpuOnly = true;
        else if (std::strncmp(argv[a], "new=", 4) == 0) gNew = (MainFn)GetProcAddress(LoadLibraryA(argv[a] + 4), "VSTPluginMain");
        else gRef = (MainFn)GetProcAddress(LoadLibraryA(argv[a]), "VSTPluginMain");
    }
    const int N = 40 * SR;
    Buf inL, inR; makeSig(inL, inR, N);
    if (cpuOnly) goto cpu;

    {   // 1. Identity.
        Inst f;
        check(f.e->numParams >= 58 && f.e->numPrograms >= 31, ">= 58 params, >= 31 programs (%d, %d; 1.10: 106, 35)", f.e->numParams, f.e->numPrograms);
        check(f.name(49) == "Evo Grain", "Evo Grain stays at 49");
        const char* nm[8] = {"Root", "Scale", "Str Mix", "Str Decay", "Str Bright", "Str Spread", "Str Range", "Str Detune"};
        bool at = true; for (int k = 0; k < 8; ++k) at = at && f.name(50 + k) == nm[k];
        check(at, "Root, Scale, Str Mix, Decay, Bright, Spread, Range, Detune at 50-57");
        printf("INFO  defaults: Root %s, Scale %s, Mix %s, Decay %s, Bright %s, Spread %s, Range %s, Detune %s\n",
               f.text(50).c_str(), f.text(51).c_str(), f.text(52).c_str(), f.text(53).c_str(), f.text(54).c_str(),
               f.text(55).c_str(), f.text(56).c_str(), f.text(57).c_str());
        check(f.get(P::kStrMix) == 0.0f && f.text(50) == "C" && f.text(51) == "Free" && f.text(56) == "2 Oct",
              "defaults: Str Mix 0 (off), Root C, Scale Free, Str Range 2 Oct (as Nebula)");
        check((int)f.fx->param(P::kMorphTgt).choices.size() == f.e->numPrograms, "Morph Target lists every program");
        f.set(P::kRoot, 11); f.set(P::kScale, 5);
        check(f.text(50) == "B" && f.text(51) == "Min Pent", "Root / Scale value texts (%s / %s)", f.text(50).c_str(), f.text(51).c_str());
    }

    {   // 2. Str Mix 0 is bit-neutral whatever the other Strings / Root / Scale settings.
        const int n = 10 * SR;
        int bad = 0;
        for (int p : {0, 15, 20})
            for (int q : {1, 2})
            {
                Buf a, b, c, d;
                { Inst f(p); f.set(P::kQuality, (float)q); f.run(inL, inR, a, b, 0, n); }
                { Inst f(p); f.set(P::kQuality, (float)q); strMax(f); f.set(P::kStrMix, 0); f.set(P::kRoot, 7); f.set(P::kScale, 3); f.run(inL, inR, c, d, 0, n); }
                if (!same(a, c) || !same(b, d)) ++bad;
            }
        check(bad == 0, "Str Mix 0 bit-neutral with every other Strings setting at max, Root / Scale changed (3 programs x Normal / High)");
    }

    {   // 3. Tuning: each string soloed (the others get no input), neutral chain, Decay 30 s, Bright 0.
        struct Set { int root, scale, range, q; const char* n; };
        const Set sets[] = {{9, 0, 0, 1, "A Free 1 Oct"}, {2, 1, 1, 1, "D Minor 2 Oct"}, {6, 5, 2, 2, "F# Min Pent 3 Oct High"}};
        int total = 0, badPitch = 0, badNote = 0; double worst = 0;
        for (const Set& st : sets)
        {
            const uint16_t mask = st.scale == 0 ? (uint16_t)((1 << 0) | (1 << 2) | (1 << 5) | (1 << 7)) : nebula::Harmony::scaleMask(st.scale);
            int nStr = 0;
            for (int k = 0; k < 16; ++k)
            {
                Inst f;
                f.set(P::kDryWet, 100); f.set(P::kRevMix, 0); f.set(P::kDlyMix, 0); f.set(P::kEnsMix, 0); f.set(P::kDrive, 0);
                f.set(P::kWow, 0); f.set(P::kAir, 0); f.set(P::kLowCut, 20); f.set(P::kEvoDepth, 0); f.set(P::kQuality, (float)st.q);
                f.set(P::kRoot, (float)st.root); f.set(P::kScale, (float)st.scale);
                strOn(f, 100, 30, 0, st.range, 0);
                f.restart();
                f.fx->strings_.solo = k;
                nStr = f.fx->strings_.strings();
                if (k >= nStr) break;
                const int n = 3 * SR;
                Buf il((size_t)n, 0.0f), ir((size_t)n, 0.0f), l, r;
                for (int i = 0; i < SR / 5; ++i) { il[(size_t)i] = 0.3f * noise(); ir[(size_t)i] = il[(size_t)i]; }
                f.run(il, ir, l, r, 0, n);
                const float cents = f.fx->strings_.stringCents(k);
                const int note = (int)std::lround(cents / 100.0f);
                const bool inScale = std::fabs(cents - 100.0f * (float)note) < 1e-3f && note >= 48 + st.root &&
                                     note <= 48 + st.root + 12 * (st.range + 1) && ((mask >> ((note - st.root + 120) % 12)) & 1);
                Buf m((size_t)n); for (int i = 0; i < n; ++i) m[(size_t)i] = 0.5f * (l[(size_t)i] + r[(size_t)i]);
                const double hz = 440.0 * std::exp2((cents - 6900.0) / 1200.0);
                const double got = peakHz(m, SR / 2, 2 * SR, hz, SR);
                const double dev = 1200.0 * std::log2(got / hz);
                worst = std::max(worst, std::fabs(dev));
                ++total; if (std::fabs(dev) > 0.5) ++badPitch; if (!inScale) ++badNote;
            }
            printf("INFO  %s: %d strings\n", st.n, nStr);
        }
        check(total >= 30 && badNote == 0, "%d strings: every note in its Root / Scale, from the root in octave 3, Equal temperament", total);
        check(badPitch == 0, "every string rings within 0.5 ct of its note (worst %.3f ct)", worst);
    }

    {   // 4. Str Mix 100 / 50 changes the sound at a similar level (Dry/Wet 100, RMS 5-10 s).
        const int n = 10 * SR;
        Buf a, b, c, d, e, g;
        { Inst f; f.set(P::kDryWet, 100); f.run(inL, inR, a, b, 0, n); }
        { Inst f; f.set(P::kDryWet, 100); strOn(f, 100, 8, 50, 1, 15); f.run(inL, inR, c, d, 0, n); }
        { Inst f; f.set(P::kDryWet, 100); strOn(f, 50, 8, 50, 1, 15); f.run(inL, inR, e, g, 0, n); }
        const double r0 = db(rms(a, 5 * SR, n)), r1 = db(rms(c, 5 * SR, n)), r2 = db(rms(e, 5 * SR, n));
        check(!same(a, c) && std::fabs(r1 - r0) <= 3.0 && std::fabs(r2 - r0) <= 3.0,
              "Str Mix 100 / 50 changes the sound, level within 3 dB of Strings off (%+.1f / %+.1f dB)", r1 - r0, r2 - r0);
    }

    {   // 5. The strings ring on after the input stops (reverb / delay off so the tail is only strings).
        const int n = 8 * SR;
        Buf sl((size_t)n, 0.0f), sr((size_t)n, 0.0f);
        std::copy(inL.begin(), inL.begin() + 3 * SR, sl.begin()); std::copy(inR.begin(), inR.begin() + 3 * SR, sr.begin());
        double lv[2];
        for (int on = 0; on < 2; ++on)
        {
            Inst f; f.set(P::kDryWet, 100); f.set(P::kRevMix, 0); f.set(P::kDlyMix, 0); f.set(P::kEnsMix, 0);
            if (on) strOn(f, 80, 8, 50, 1, 15);
            Buf l, r; f.run(sl, sr, l, r, 0, n);
            lv[on] = db(rms(l, 4 * SR, 6 * SR));
        }
        check(lv[1] > -45.0 && lv[1] > lv[0] + 30.0, "strings ring 1-3 s after the input ends (%.1f dBFS vs %.1f without)", lv[1], lv[0]);
    }

    {   // 6. Extremes: 40 s finite, below the limiter / safety clip, not silent.
        for (int q = 0; q < 3; ++q)
            for (int sc : {0, 4})
            {
                Inst f; f.set(P::kQuality, (float)q); f.set(P::kDryWet, 100); f.set(P::kInput, 12);
                f.set(P::kRevMix, 100); f.set(P::kSize, 100); f.set(P::kShimmer, 100); f.set(P::kDlyMix, 100); f.set(P::kDlyFb, 95);
                f.set(P::kGrainMix, 100); strMax(f); f.set(P::kScale, (float)sc); f.set(P::kRoot, 4);
                Buf l, r; f.run(inL, inR, l, r, 0, N);
                const float pk = std::max(peak(l, 0, N), peak(r, 0, N));
                const double lv = db(rms(l, 20 * SR, N));
                check(finite(l) && finite(r) && pk <= 1.0f && lv > -60.0, "40 s all max + Strings max, Q %d, Scale %d: finite, peak %.3f <= 1, RMS 20-40 s %.1f dBFS", q, sc, pk, lv);
            }
        // Strings alone at max, no reverb: hot input at Decay 30 s.
        Inst f; f.set(P::kDryWet, 100); f.set(P::kInput, 12); f.set(P::kRevMix, 0); strMax(f);
        Buf l, r; f.run(inL, inR, l, r, 0, N);
        check(finite(l) && finite(r) && std::max(peak(l, 0, N), peak(r, 0, N)) <= 1.0f, "40 s Strings max alone (Input +12): finite, peak %.3f", std::max(peak(l, 0, N), peak(r, 0, N)));
    }

    {   // 7. Determinism: same render twice; blocks 128 / 37 / 512 / random bit-identical.
        const int n = 12 * SR;
        Buf a, b, c, d;
        { Inst f(29); f.set(P::kRoot, 2); f.run(inL, inR, a, b, 0, n); }
        { Inst f(29); f.set(P::kRoot, 2); f.run(inL, inR, c, d, 0, n); }
        check(same(a, c) && same(b, d) && rms(a, SR, n) > 1e-4, "same render twice bit-identical (program 29)");
        int bad = 0;
        for (int p : {28, 29, 30})
        {
            Buf r1, r2; { Inst f(p); f.run(inL, inR, r1, r2, 0, n, 128); }
            for (int bs : {37, 512, 0})
            {
                Buf e, g; Inst f(p); f.run(inL, inR, e, g, 0, n, bs);
                if (!same(r1, e) || !same(r2, g)) { ++bad; printf("INFO  program %d block %d differs\n", p, bs); }
            }
        }
        check(bad == 0, "programs 28-30: blocks 128 / 37 / 512 / random 32-512 bit-identical");
        Buf m1, m2, m3, m4;
        { Inst f; f.set(P::kMorphTgt, 30); f.set(P::kMorph, 60); f.run(inL, inR, m1, m2, 0, n, 128); }
        { Inst f; f.set(P::kMorphTgt, 30); f.set(P::kMorph, 60); f.run(inL, inR, m3, m4, 0, n, 0); }
        check(same(m1, m3) && same(m2, m4), "Morph 60 %% towards program 30: blocks 128 / random bit-identical");
    }

    {   // 8. No clicks at Str Mix 0 <-> 100, Root, Scale, Range jumps at random block starts (signal playing).
        Inst f; f.set(P::kRevMix, 0); f.set(P::kDlyMix, 0); f.set(P::kDryWet, 100); strOn(f, 100, 8, 50, 1, 15);
        Buf L, R; std::vector<size_t> starts;
        unsigned s = 3; int ev = 0;
        size_t pos = 0, next = 44100;
        static float l[512], r[512];
        while (pos < (size_t)N)
        {
            s = s * 1664525u + 1013904223u;
            const int n = std::min(32 + (int)((s >> 8) % 481u), N - (int)pos);
            if (pos >= next)
            {
                s = s * 1664525u + 1013904223u;
                const unsigned w = (s >> 9) % 4;
                if (w == 0) f.set(P::kScale, (float)((s >> 12) % 6));
                else if (w == 1) f.set(P::kStrRange, (float)((s >> 12) % 3));
                else if (w == 2) f.set(P::kRoot, (float)((s >> 12) % 12));
                else f.set(P::kStrMix, f.get(P::kStrMix) > 50 ? 0.0f : 100.0f);
                starts.push_back(pos); ++ev;
                next = pos + 22050 + (s >> 12) % 44100u;
            }
            for (int i = 0; i < n; ++i) { l[i] = inL[pos + (size_t)i]; r[i] = inR[pos + (size_t)i]; }
            float* io[2] = {l, r};
            f.e->processReplacing(f.e, io, io, n);
            L.insert(L.end(), l, l + n); R.insert(R.end(), r, r + n);
            pos += (size_t)n;
        }
        const Clicks cl = clicks(L, starts), cr = clicks(R, starts);
        const double e = cl.expect() + cr.expect();
        check(cl.at + cr.at <= 1.0 + 3.0 * e, "%d Mix / Root / Scale / Range jumps: %lld outliers at the jumps vs %.2f expected (%lld in all)", ev, cl.at + cr.at, e, cl.total + cr.total);
    }

    {   // 9. State round trip; older projects load Strings off.
        Inst a(29); a.set(P::kStrMix, 35); a.set(P::kStrDecay, 17); a.set(P::kRoot, 5); a.set(P::kScale, 2); a.set(P::kStrRange, 2);
        a.set(P::kQuality, 2);
        Buf l, r; a.run(inL, inR, l, r, 0, 2 * SR);
        const auto c = a.chunk();
        Inst b, d; b.load(c); d.load(c);
        bool vals = true; for (int i = P::kRoot; i <= P::kStrDetune; ++i) vals = vals && std::fabs(b.get(i) - a.get(i)) < 1e-4f;
        check(vals, "state: Root / Scale / Str values round-trip");
        check(b.chunk() == c && c[nfxAt(c) + 3] >= 7, "state: chunk round-trips byte for byte (schema %u)", (unsigned)c[nfxAt(c) + 3]);
        Buf l1, r1, l2, r2;
        b.run(inL, inR, l1, r1, 0, 8 * SR); d.run(inL, inR, l2, r2, 0, 8 * SR);
        check(same(l1, l2) && same(r1, r2) && rms(l1, SR, 8 * SR) > 1e-4, "state: two fresh instances render bit-identically");

        Inst o; o.set(P::kRevMix, 40);
        auto oc = o.chunk(); oc[nfxAt(oc) + 3] = 6;   // schema 6 = 1.6 (before Strings)
        Inst x; strMax(x); x.set(P::kRoot, 3); x.set(P::kScale, 4);
        x.load(oc);
        check(x.get(P::kStrMix) == 0.0f && x.get(P::kRoot) == 0.0f && x.get(P::kScale) == 0.0f && x.get(P::kStrRange) == 1.0f,
              "a schema-6 chunk loads Strings off (Str Mix 0, Root C, Scale Free, Range 2 Oct)");
        if (gRef && gNew)
        {
            Inst rf(0, gRef); rf.prog(6);
            rf.e->setParameter(rf.e, P::kDryWet, 0.8f);
            const auto rc = rf.chunk();
            Inst y(0, gNew);
            for (int i : {(int)P::kStrMix, (int)P::kStrDecay, (int)P::kStrRange, (int)P::kStrDetune}) y.e->setParameter(y.e, i, 1.0f);
            y.e->setParameter(y.e, P::kRoot, 3.0f / 11.0f);
            y.load(rc);
            Inst z(0, gRef); z.load(rc);
            y.restart(); z.restart();
            const int n = 10 * SR;
            Buf a1, a2, b1, b2;
            y.run(inL, inR, a1, a2, 0, n); z.run(inL, inR, b1, b2, 0, n);
            check(y.e->getParameter(y.e, P::kStrMix) == 0.0f && y.e->getParameter(y.e, P::kRoot) == 0.0f && same(a1, b1) && same(a2, b2),
                  "a 1.6.0 project (real 1.6 DLL) loads Strings off into an instance that had them on and sounds as with 1.6");
        }
        else printf("INFO  no 1.6 DLL / new= DLL given: real-project check skipped\n");
    }

    {   // 10. Programs: 28-30 on, 0-27 off; a program change keeps Root / Scale / Quality.
        Inst f; f.set(P::kQuality, 2); f.set(P::kRoot, 9); f.set(P::kScale, 1);
        int on = 0, off = 0, keep = 0;
        for (int p = 0; p < f.e->numPrograms; ++p)
        {
            f.prog(p);
            const bool s = f.get(P::kStrMix) > 0.0f;
            if (p >= 28) on += s ? 1 : 0; else off += s ? 0 : 1;
            keep += f.get(P::kRoot) == 9.0f && f.get(P::kScale) == 1.0f && f.get(P::kQuality) == 2.0f ? 1 : 0;
            if (p == 0) f.set(P::kStrMix, 80);   // a later program must clear it
        }
        check(on == 3 && off == 28, "programs 28-30 set Strings on, programs 0-27 set them off (%d / %d)", on, off);
        check(keep == f.e->numPrograms, "every program change keeps Root A / Scale Minor / Quality High");
        f.prog(0); f.set(P::kStrMix, 33); f.set(P::kEvoFreeze, 1);
        check(f.get(P::kStrMix) == 33.0f, "touching Evo Freeze alone keeps the Strings settings");
        char nm[64] = {};
        for (int p = 28; p < 31; ++p) { f.e->dispatcher(f.e, effSetProgram, 0, p, nullptr, 0); f.e->dispatcher(f.e, effGetProgramName, 0, 0, nm, 0); printf("INFO  program %d: %s\n", p, nm); }
    }

    {   // 11. Morph: continuous Str params morph; Str Range / Root / Scale stay A.
        const int n = 8 * SR;
        Buf t1, t2, m1, m2;
        { Inst f(29); f.restart(); f.run(inL, inR, t1, t2, 0, n); }
        { Inst f(29); f.set(P::kStrMix, 0); f.set(P::kStrDecay, 2); f.set(P::kStrBright, 10); f.set(P::kStrSpread, 0); f.set(P::kStrDetune, 90);
          f.set(P::kMorphTgt, 29); f.set(P::kMorph, 100); f.restart(); f.run(inL, inR, m1, m2, 0, n); }
        check(same(t1, m1) && same(t2, m2), "Morph 100 %% from program 29 with Str Mix / Decay / Bright / Spread / Detune changed = program 29 (bit-identical)");
        Buf q1, q2, q3, q4;
        { Inst f(29); f.set(P::kStrRange, 2); f.set(P::kRoot, 4); f.set(P::kMorphTgt, 29); f.set(P::kMorph, 100); f.restart(); f.run(inL, inR, q1, q2, 0, n); }
        { Inst f(29); f.set(P::kStrRange, 2); f.set(P::kRoot, 4); f.restart(); f.run(inL, inR, q3, q4, 0, n); }
        check(!same(t1, q1) && same(q1, q3), "Str Range / Root are not morphed (stay A)");
        Buf z1, z2, p1, p2;
        { Inst f; f.run(inL, inR, z1, z2, 0, n); }
        { Inst f; f.set(P::kMorphTgt, 30); f.set(P::kMorph, 50); f.run(inL, inR, p1, p2, 0, n); }
        check(!same(z1, p1), "Morph 50 %% towards program 30 moves the sound");
    }

cpu:
    {   // 12. CPU: heaviest 1.6 program (20) per Quality, Strings off vs worst-case strings.
        const char* qn[3] = {"Eco", "Normal", "High"};
        const int heavy = 20;
        printf("INFO  CPU (desktop %% of real time, block 128, best of 5), program %d\n", heavy);
        printf("INFO  Quality | Strings off | worst-case Strings (Mix 100, Decay 30, 3 Oct, Detune 100) | ratio\n");
        double ratioN = 0;
        for (int q = 0; q < 3; ++q)
        {
            double b = 1e9, o = 1e9;
            for (int k = 0; k < 5; ++k) { b = std::min(b, cpuOf(heavy, q, false, 6.0, inL, inR)); o = std::min(o, cpuOf(heavy, q, true, 6.0, inL, inR)); }
            printf("INFO  %-6s | %.3f | %.3f | x%.3f\n", qn[q], b, o, o / b);
            if (q == 1) ratioN = o / b;
        }
        check(ratioN <= 1.20, "worst-case Strings add <= 20 %% to the heaviest program in Normal (x%.3f)", ratioN);
        printf("INFO  new programs, Normal: ");
        for (int p = 28; p < 31; ++p) { double c = 1e9; for (int k = 0; k < 3; ++k) c = std::min(c, cpuOf(p, 1, false, 4.0, inL, inR)); printf("%d %.3f  ", p, c); }
        { double c = 1e9; for (int k = 0; k < 3; ++k) c = std::min(c, cpuOf(0, 1, false, 4.0, inL, inR)); printf("(Init %.3f)", c); }
        printf("\n");
    }

    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails ? 1 : 0;
}
