// 1.18 Strings harness (Phase 25): the sympathetic strings stage and the SYM programs (44-46).
// Two parts: (A) the stage itself (NebulaStrings.h compiled in): tuning of every string within 2 ct
// of its scale note (Equal / Just / Cosmic, several scales, 44.1 / 96 kHz), the bank layout, T60
// within +-20 % of Str Decay, finite under extreme input; (B) nebula.dll through the VST2 ABI
// (parameters by name): identity, Str Mix 0 bit-neutral, on / level, extremes 60 s, determinism
// across block sizes, clicks at Mix jumps, state round trip and schema-16 projects (Strings off),
// programs / Quality, Program Morph (continuous params morph, Str Range stays A), the difference
// from the Colour Reso, CPU (worst-case strings on the heaviest program <= +20 % in Normal) and the
// SYM level table (+-1.5 dB vs Init).
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/stringtest.cpp -o <tmp>/stringtest.exe
// Run:   stringtest.exe <nebula.dll> [levels|stage]
#include <cctype>
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"
#include "progmap.h"   // 1.48: programs by their 1.47 numbers
#include "NebulaStrings.h"

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{ return op == audioMasterVersion ? 2400 : 0; }

typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn g_main;
static int fails = 0;
#define CHECK(c, msg, ...) do { char _b[400]; snprintf(_b, sizeof _b, msg, ##__VA_ARGS__); \
    if (c) printf("PASS  %s\n", _b); else { printf("FAIL  %s\n", _b); ++fails; } } while (0)

typedef std::vector<float> Buf;

struct Inst
{
    AEffect* e;
    int bs;
    explicit Inst(int blockSize = 128, float sr = 44100.0f) : bs(blockSize)
    {
        e = g_main(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, sr);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
    }
    void restart()
    {
        e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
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
    void render(int frames, Buf& L, Buf& R, int (*blk)() = nullptr)
    {
        float l[512], r[512]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        for (int done = 0; done < frames; )
        {
            const int n = std::min(blk ? blk() : bs, frames - done);
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            e->processReplacing(e, in, out, n);
            L.insert(L.end(), l, l + n); R.insert(R.end(), r, r + n);
            done += n;
        }
    }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, nebProg(e, p), nullptr, 0); }   // 1.48: 1.47 numbers (progmap.h)
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
    void chord() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 64, 100); }
    void chordOff() { midi(0x80, 48, 0); midi(0x80, 55, 0); midi(0x80, 64, 0); }
    std::string progName(int p) { char b[256] = {}; e->dispatcher(e, effGetProgramNameIndexed, nebProg(e, p), 0, b, 0); return b; }
    std::string text(int i) { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    std::string name(int i) { char b[256] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0); return b; }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + n);
    }
    void load(std::vector<unsigned char>& c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

static Inst* gProbe = nullptr;
static int P(const char* name)
{
    for (int i = 0; i < gProbe->e->numParams; ++i) if (gProbe->name(i) == name) return i;
    printf("parameter %s not found\n", name);
    std::exit(2);
}

static float lin(float v, float lo, float hi) { return (v - lo) / (hi - lo); }
static float lg(float v, float lo, float hi) { return std::log(v / lo) / std::log(hi / lo); }
static float choice(int v, int n) { return (float)v / (float)(n - 1); }

static int iMix, iDecay, iBright, iSpread, iRange, iDetune, iQ, iMorph, iTgt, iRevMix, iDlyMix, iRel, iFrzMode;
static int iResoMix, iResoDecay, iRoot, iScale, iTuning;
static float nDecay(float s) { return lg(s, 1.0f, 30.0f); }

static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }
static double rms(const Buf& a, size_t from, size_t to)
{ double s = 0; to = std::min(to, a.size()); for (size_t i = from; i < to; ++i) s += (double)a[i] * a[i]; return to > from ? std::sqrt(s / (double)(to - from)) : 0.0; }
static double rms2(const Buf& L, const Buf& R, size_t from, size_t to)
{ const double l = rms(L, from, to), r = rms(R, from, to); return std::sqrt(0.5 * (l * l + r * r)); }
static float peakOf(const Buf& a, bool& fin)
{ float p = 0; for (float x : a) { if (!std::isfinite(x)) fin = false; else p = std::max(p, std::fabs(x)); } return p; }
static double maxDiff(const Buf& a, const Buf& b)
{ if (a.size() != b.size()) return 1e9; double d = 0; for (size_t i = 0; i < a.size(); ++i) d = std::max(d, (double)std::fabs(a[i] - b[i])); return d; }

static unsigned gRng = 1;
static int rndBlk() { gRng = gRng * 1664525u + 1013904223u; return 32 + (int)((gRng >> 8) % 481u); }

// |DTFT| of x[from, from+n) at f (Hann window).
static double dtft(const Buf& x, size_t from, size_t n, double f, double sr)
{
    // Phasor recurrences (renormalised every 1024 samples) instead of cos / sin per sample.
    const double kPi = 3.14159265358979323846;
    double re = 0, im = 0;
    const double w = 2.0 * kPi * f / sr, wh = 2.0 * kPi / (double)n;
    const double cw = std::cos(w), sw = std::sin(w), ch = std::cos(wh), sh = std::sin(wh);
    double pr = 1, pi = 0, hr = 1, hi = 0;
    for (size_t i = 0; i < n && from + i < x.size(); ++i)
    {
        const double h = 0.5 - 0.5 * hr;
        re += h * x[from + i] * pr;
        im -= h * x[from + i] * pi;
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

// Frequency of the strongest peak within +-range ct of f0 (coarse 1 ct grid, then golden-section).
static double peakHz(const Buf& x, size_t from, size_t n, double f0, double sr, double range = 40.0)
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

// ---------------------------------------------------------------- (A) the stage itself ----------
struct Bank
{
    nebula::SympStrings s;
    float sr;
    uint64_t clock = 0;
    explicit Bank(float rate) : sr(rate) { s.prepare(rate); s.reset(); }
    // Renders n samples of input x (mono, both channels); returns the output (L).
    void run(const float* x, int n, Buf& outL, Buf& outR)
    {
        float l[128], r[128];
        for (int o = 0; o < n; )
        {
            const int m = std::min(128, n - o);
            for (int i = 0; i < m; ++i) l[i] = r[i] = x ? x[o + i] : 0.0f;
            s.process(l, r, m, clock);
            clock += (uint64_t)m;
            outL.insert(outL.end(), l, l + m); outR.insert(outR.end(), r, r + m);
            o += m;
        }
    }
};

// Expected notes of the bank (independent of the stage code, from the spec): scale notes from the
// root in octave 3 over `oct` octaves + the root on top; the most consonant ones if too many.
static std::vector<int> expectedNotes(int root, uint16_t mask, int oct, int count)
{
    if (mask == 0) mask = (1 << 0) | (1 << 2) | (1 << 5) | (1 << 7);
    std::vector<std::pair<int, int>> c;   // (rank, note)
    for (int o = 0; o < oct; ++o)
        for (int s = 0; s < 12; ++s)
            if ((mask >> s) & 1) c.push_back({nebula::Harmony::dissonance(s) * 4 + o, 48 + root + 12 * o + s});
    c.push_back({oct, 48 + root + 12 * oct});
    std::stable_sort(c.begin(), c.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first < b.first; });
    std::vector<int> n;
    for (int i = 0; i < (int)c.size() && i < count; ++i) n.push_back(c[(size_t)i].second);
    std::sort(n.begin(), n.end());
    return n;
}

static void stageTests()
{
    printf("-- (A) stage: NebulaStrings.h --\n");
    // A1 layout + tuning: each string alone (solo), noise burst, peak of the ringing tail.
    {
        struct Case { const char* what; int root, scale, tuning, planet, range, count; float sr; float shift = 0.0f; };
        const Case cs[] = {
            {"C Free Equal 2 oct", 0, 0, 0, 0, 1, 12, 44100.0f},
            {"D natural minor Equal 3 oct", 2, 1, 0, 0, 2, 16, 44100.0f},
            {"A Dorian Just 2 oct", 9, 2, 1, 0, 1, 12, 44100.0f},
            {"E Lydian Just 3 oct (High)", 4, 4, 1, 0, 2, 16, 44100.0f},
            {"G min pent Cosmic (Earth Yr) 2 oct", 7, 5, 2, 0, 1, 12, 44100.0f},
            {"F Phrygian Cosmic (Saturn) 1 oct", 5, 3, 2, 8, 0, 6, 44100.0f},
            {"C Lydian Just 3 oct @ 96 kHz", 0, 4, 1, 0, 2, 16, 96000.0f},
            {"B minor Equal 3 oct @ 48 kHz", 11, 1, 0, 0, 2, 12, 48000.0f},
            {"C Free, redshift -12 st (1.82)", 0, 0, 0, 0, 0, 12, 44100.0f, -1200.0f},
            {"C Free, -17 st @ 48 kHz (1.82)", 0, 0, 0, 0, 0, 12, 48000.0f, -1700.0f},
        };
        double worst = 0; bool layoutOk = true; int nStr = 0;
        for (const Case& c : cs)
        {
            int cpc = c.root; float ccent = 0.0f;
            if (c.tuning == 2) nebula::Harmony::planet(c.planet, cpc, ccent);
            const uint16_t mask = nebula::Harmony::scaleMask(c.scale);
            const std::vector<int> exp = expectedNotes(c.root, mask, c.range + 1, c.count);
            double cw = 0;
            Bank probe(c.sr);
            probe.s.mixT = 1.0f; probe.s.decayT = 8.0f; probe.s.brightT = 0.5f; probe.s.detuneT = 0.0f;
            probe.s.rangeT = c.range; probe.s.countT = c.count; probe.s.rootT = c.root; probe.s.maskT = mask;
            probe.s.tuningT = c.tuning; probe.s.centerPcT = cpc; probe.s.centerCentsT = ccent; probe.s.shiftT = c.shift;
            { Buf a, b; probe.run(nullptr, 256, a, b); }
            if (probe.s.strings() != (int)exp.size()) layoutOk = false;
            for (int k = 0; k < probe.s.strings() && k < (int)exp.size(); ++k)
            {
                const float just = c.tuning ? ccent + nebula::Harmony::justDev(exp[(size_t)k] - cpc) : 0.0f;
                const double want = 440.0 * std::exp2(((double)exp[(size_t)k] - 69.0) / 12.0 + (just + c.shift) / 1200.0);
                if (std::fabs(probe.s.stringHz(k) - want) > want * 1e-5) layoutOk = false;
                Bank b(c.sr);
                b.s = probe.s; b.s.reset(); b.s.solo = k; b.clock = 0;
                std::vector<float> burst((size_t)(0.2f * c.sr));
                unsigned r = 12345u + (unsigned)k;
                for (float& v : burst) { r = r * 1664525u + 1013904223u; v = 0.3f * ((float)(r >> 8) / 8388608.0f - 1.0f); }
                Buf L, R;
                b.run(burst.data(), (int)burst.size(), L, R);
                b.run(nullptr, (int)(1.5f * c.sr), L, R);
                const double f = peakHz(L, burst.size() + (size_t)(0.2f * c.sr), (size_t)c.sr, want, c.sr);
                const double ct = 1200.0 * std::log2(f / want);
                cw = std::max(cw, std::fabs(ct));
                ++nStr;
            }
            printf("      %-36s %2d strings (%d-%d), worst %.2f ct\n", c.what, probe.s.strings(), exp.front(), exp.back(), cw);
            worst = std::max(worst, cw);
        }
        CHECK(layoutOk, "bank layout = scale notes from the root in octave 3 over Str Range (+ root on top), most consonant first, Just / Cosmic cents as the drone");
        CHECK(worst <= 2.0, "%d strings ring within 2 ct of their scale note (worst %.2f ct; Equal / Just / Cosmic, 44.1 / 48 / 96 kHz)", nStr, worst);
    }
    // A1b stiffness (printed): partials of a C3 and a C5 string vs exact multiples (dispersion allpass).
    {
        for (int k : {0, 8})
        {
            Bank b(44100.0f);
            b.s.mixT = 1.0f; b.s.decayT = 8.0f; b.s.brightT = 1.0f; b.s.detuneT = 0.0f; b.s.rangeT = 1;
            b.s.countT = 12; b.s.maskT = 0; b.s.solo = k;
            std::vector<float> burst(8820);
            unsigned r = 4242u;
            for (float& v : burst) { r = r * 1664525u + 1013904223u; v = 0.3f * ((float)(r >> 8) / 8388608.0f - 1.0f); }
            Buf L, R; b.run(burst.data(), (int)burst.size(), L, R); b.run(nullptr, 44100, L, R);
            const double f0 = b.s.stringHz(k);
            printf("      stiffness, string at %.1f Hz: partial 2 / 4 / 8 at", f0);
            for (int h : {2, 4, 8})
                printf(" %+.1f", 1200.0 * std::log2(peakHz(L, burst.size() + 2205, 22050, h * f0, 44100.0, 80.0) / (h * f0)));
            printf(" ct vs exact multiples\n");
        }
    }
    // A2 decay: T60 at the string's pitch within +-20 % of Str Decay.
    {
        bool ok = true;
        for (float dec : {2.0f, 8.0f, 20.0f})
            for (int k : {0, 5, 10})
            {
                Bank b(44100.0f);
                b.s.mixT = 1.0f; b.s.decayT = dec; b.s.brightT = 0.5f; b.s.detuneT = 0.0f; b.s.rangeT = 2;
                b.s.countT = 16; b.s.maskT = nebula::Harmony::scaleMask(1); b.s.solo = k;
                std::vector<float> burst(8820);
                unsigned r = 999u;
                for (float& v : burst) { r = r * 1664525u + 1013904223u; v = 0.3f * ((float)(r >> 8) / 8388608.0f - 1.0f); }
                Buf L, R;
                b.run(burst.data(), (int)burst.size(), L, R);
                const int tail = (int)(44100.0f * std::min(25.0f, dec * 0.9f));
                b.run(nullptr, tail, L, R);
                const double f0 = b.s.stringHz(k);
                // Level at f0 in 100 ms frames; fit dB vs time between -5 and -45 dB below the start.
                std::vector<double> t, v;
                const size_t fr = 4410;
                const double first = db(dtft(L, burst.size() + 4410, fr, f0, 44100.0));
                for (size_t p = burst.size() + 4410; p + fr <= L.size(); p += fr)
                {
                    const double lv = db(dtft(L, p, fr, f0, 44100.0));
                    if (lv < first - 5.0 && lv > first - 45.0) { t.push_back((double)p / 44100.0); v.push_back(lv); }
                }
                double st = 0, sv = 0, stt = 0, stv = 0; const double n = (double)t.size();
                for (size_t i = 0; i < t.size(); ++i) { st += t[i]; sv += v[i]; stt += t[i] * t[i]; stv += t[i] * v[i]; }
                const double slope = n > 2 ? (n * stv - st * sv) / (n * stt - st * st) : 0.0;
                const double t60 = slope < 0 ? -60.0 / slope : 1e9;
                const bool good = std::fabs(t60 / dec - 1.0) <= 0.2;
                printf("      Str Decay %4.1f s, string %2d (%6.1f Hz): T60 %.2f s (%+.0f %%)\n", dec, k, f0, t60, 100.0 * (t60 / dec - 1.0));
                ok = ok && good;
            }
        CHECK(ok, "T60 at the string's pitch within +-20 %% of Str Decay (2 / 8 / 20 s, low / mid / high strings, Bright 50)");
    }
    // A3 extreme input: 60 s of full-scale noise + a held 0 dBFS square at every setting extreme.
    {
        bool fin = true; float pk = 0;
        for (int q = 0; q < 3; ++q)
        {
            Bank b(44100.0f);
            b.s.mixT = 1.0f; b.s.decayT = 30.0f; b.s.brightT = q == 1 ? 0.0f : 1.0f; b.s.detuneT = 1.0f; b.s.spreadT = 1.0f;
            b.s.rangeT = 2; b.s.countT = q == 2 ? 16 : 12; b.s.maskT = nebula::Harmony::scaleMask(q == 0 ? 0 : 1);
            std::vector<float> x(44100 * 60);
            unsigned r = 77u;
            for (size_t i = 0; i < x.size(); ++i)
            {
                r = r * 1664525u + 1013904223u;
                x[i] = 0.5f * ((float)(r >> 8) / 8388608.0f - 1.0f) + 0.5f * (((i / 168) & 1) ? 1.0f : -1.0f);   // + 131 Hz square
            }
            Buf L, R; b.run(x.data(), (int)x.size(), L, R);
            pk = std::max(pk, std::max(peakOf(L, fin), peakOf(R, fin)));
        }
        CHECK(fin && pk < 3.5f, "60 s full-scale noise + square at Decay 30 s, Bright 0 / 100, 12 / 16 strings: finite, wet bounded by the soft clip (peak %.2f incl. dry)", pk);
    }
}

// ---------------------------------------------------------------- (B) the plugin ----------------
static double cpuOf(int prog, int q, bool str, double sec)
{
    Inst in; in.prog(prog); in.set(iQ, choice(q, 3));
    if (str) { in.set(iMix, 1.0f); in.set(iDecay, 1.0f); in.set(iRange, 1.0f); in.set(iDetune, 1.0f); }
    in.chord();
    Buf L, R; L.reserve((size_t)(44100 * sec) + 512); R.reserve((size_t)(44100 * sec) + 512);
    in.render(44100, L, R);
    L.clear(); R.clear();
    const auto t0 = std::chrono::steady_clock::now();
    in.render((int)(44100 * sec), L, R);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / sec * 100.0;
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

// Log-spectral distance (dB) of two signals over 80 Hz - 8 kHz, 1/12-octave bands.
static double lsd(const Buf& a, const Buf& b, size_t from, size_t n)
{
    double s = 0; int k = 0;
    for (double f = 80.0; f < 8000.0; f *= std::exp2(1.0 / 12.0), ++k)
    {
        const double x = db(dtft(a, from, n, f, 44100.0)), y = db(dtft(b, from, n, f, 44100.0));
        s += (x - y) * (x - y);
    }
    return std::sqrt(s / k);
}
static double corrLR(const Buf& L, const Buf& R, size_t from)
{
    double lr = 0, ll = 0, rr = 0;
    for (size_t i = from; i < L.size(); ++i) { lr += (double)L[i] * R[i]; ll += (double)L[i] * L[i]; rr += (double)R[i] * R[i]; }
    return lr / std::sqrt(ll * rr + 1e-30);
}
// Time (s after `from`) until the 100 ms RMS falls 40 dB below its level at `from`.
static double ringTime(const Buf& L, const Buf& R, size_t from)
{
    const double r0 = rms2(L, R, from, from + 4410);
    for (size_t p = from; p + 4410 <= L.size(); p += 4410)
        if (db(rms2(L, R, p, p + 4410)) < db(r0) - 40.0) return (double)(p - from) / 44100.0;
    return (double)(L.size() - from) / 44100.0;
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: stringtest <nebula.dll> [levels|stage]\n"); return 2; }
    const bool levelsOnly = argc > 2 && !std::strcmp(argv[2], "levels");
    const bool stageOnly = argc > 2 && !std::strcmp(argv[2], "stage");
    if (!levelsOnly) stageTests();
    if (stageOnly) { printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails); return fails ? 1 : 0; }

    HMODULE h = LoadLibraryA(argv[1]);
    g_main = h ? (MainFn)GetProcAddress(h, "VSTPluginMain") : nullptr;
    if (!g_main) { printf("cannot load %s\n", argv[1]); return 2; }
    gProbe = new Inst;
    iMix = P("Str Mix"); iDecay = P("Str Decay"); iBright = P("Str Bright"); iSpread = P("Str Spread");
    iRange = P("Str Range"); iDetune = P("Str Detune"); iQ = P("Quality"); iMorph = P("Morph");
    iTgt = P("Morph Target"); iRevMix = P("Rev Mix"); iDlyMix = P("Dly Mix"); iRel = P("Amp Release");
    iFrzMode = P("Freeze Mode"); iResoMix = P("Reso Mix"); iResoDecay = P("Reso Decay");
    iRoot = P("Root"); iScale = P("Scale"); iTuning = P("Tuning");
    const int np = gProbe->e->numPrograms;
    printf("-- (B) plugin: %s, %d params, %d programs --\n", argv[1], gProbe->e->numParams, np);

    if (!levelsOnly)
    {
    // B1 identity
    {
        Inst in;
        CHECK(iMix == 175 && iDecay == 176 && iBright == 177 && iSpread == 178 && iRange == 179 && iDetune == 180
              && iFrzMode == 174 && in.e->numParams >= 181,
              "Strings params appended at 175-180 after Freeze Mode (174), %d params", in.e->numParams);
        // 1.46: talking values (1.21 units, 1.30 Mix "Off"): the number before the unit is what is checked.
        auto num = [](const std::string& t, const char* n) { const size_t k = std::strlen(n); return t.compare(0, k, n) == 0 && (t.size() == k || t[k] == ' '); };
        auto bare = [](const std::string& t) { const size_t s = t.find(' '); return (!t.empty() && std::isalpha((unsigned char)t[0]) && s != std::string::npos && s + 1 < t.size() && (std::isdigit((unsigned char)t[s + 1]) || t[s + 1] == '+' || t[s + 1] == '-')) ? t.substr(s + 1) : t; };   // 1.50: "Warm 2.2 kHz" -> "2.2 kHz"
        CHECK(in.get(iMix) == 0.0f && (in.text(iMix) == "0" || in.text(iMix) == "Off") && bare(in.text(iDecay)).rfind("8.0", 0) == 0 /* 1.21: "8.0 s" */
              && num(bare(in.text(iBright)), "50") && num(bare(in.text(iSpread)), "70") && in.text(iRange) == "2 Oct" && num(bare(in.text(iDetune)), "15"),
              "defaults Mix %s, Decay %s, Bright %s, Spread %s, Range %s, Detune %s", in.text(iMix).c_str(),
              in.text(iDecay).c_str(), in.text(iBright).c_str(), in.text(iSpread).c_str(), in.text(iRange).c_str(), in.text(iDetune).c_str());
        bool names = np >= 47;
        for (int p = 44; p < 47 && p < np; ++p) { const std::string n = in.progName(p); names = names && n.rfind("SYM ", 0) == 0 && n.size() <= 24; }
        CHECK(names, "programs 44-46 = SYM family, names <= 24 characters (%d programs)", np);
        in.set(iTgt, choice(nebProg(in.e, 46), np));
        CHECK(in.text(iTgt) == in.progName(46), "Morph Target lists the SYM programs (%s)", in.text(iTgt).c_str());
    }

    // B2 Str Mix 0 is bit-neutral whatever the other Strings settings
    {
        Inst a, b;
        b.set(iDecay, 1.0f); b.set(iBright, 0.0f); b.set(iSpread, 0.0f); b.set(iRange, 1.0f); b.set(iDetune, 1.0f);
        a.chord(); b.chord();
        Buf La, Ra, Lb, Rb; a.render(44100 * 6, La, Ra); b.render(44100 * 6, Lb, Rb);
        CHECK(maxDiff(La, Lb) == 0.0 && maxDiff(Ra, Rb) == 0.0, "Str Mix 0: output bit-identical whatever the other Strings settings");
    }

    // B3 on: changes the sound, similar level
    {
        Inst a, b, c;
        for (Inst* x : {&a, &b, &c}) x->set(iRevMix, 0.0f);
        b.set(iMix, 1.0f); c.set(iMix, 0.5f);
        a.chord(); b.chord(); c.chord();
        Buf La, Ra, Lb, Rb, Lc, Rc; a.render(44100 * 12, La, Ra); b.render(44100 * 12, Lb, Rb); c.render(44100 * 12, Lc, Rc);
        const double r0 = rms2(La, Ra, 44100 * 6, La.size()), r1 = rms2(Lb, Rb, 44100 * 6, Lb.size()), r2 = rms2(Lc, Rc, 44100 * 6, Lc.size());
        CHECK(maxDiff(La, Lb) > 1e-3, "Str Mix 100 changes the sound");
        CHECK(std::fabs(db(r1) - db(r0)) <= 3.0 && std::fabs(db(r2) - db(r0)) <= 3.0,
              "Str Mix 100 / 50 (defaults) level %+.1f / %+.1f dB vs dry %.1f dBFS (Rev Mix 0, within 3 dB)", db(r1) - db(r0), db(r2) - db(r0), db(r0));
    }

    // B4 extremes: finite, unclipped (60 s each)
    {
        struct Ext { const char* what; float dec, bright, det; int range, q, prog; };
        const Ext ex[] = {{"Decay 30, Bright 100, 3 oct, Normal", 1, 1, 1, 2, 1, 21}, {"Decay 30, Bright 0, 3 oct, High", 1, 0, 1, 2, 2, 21},
                          {"Decay 30, Bright 100, 1 oct, Eco", 1, 1, 0, 0, 0, 21}, {"Decay 1, Bright 100, 3 oct, High", 0, 1, 1, 2, 2, 25},
                          {"Decay 30, Bright 100, 3 oct, prog 39", 1, 1, 0.5f, 2, 1, 39}};
        bool ok = true; double worstPk = 0;
        for (const Ext& x : ex)
        {
            Inst in; in.prog(x.prog); in.set(iQ, choice(x.q, 3));
            in.set(iMix, 1.0f); in.set(iDecay, x.dec); in.set(iBright, x.bright); in.set(iDetune, x.det); in.set(iRange, choice(x.range, 3));
            in.midi(0x90, 36, 127); in.chord(); in.midi(0x90, 72, 127);
            Buf L, R; in.render(44100 * 60, L, R);
            bool fin = true; const float pk = std::max(peakOf(L, fin), peakOf(R, fin));
            printf("      %-40s peak %.3f\n", x.what, pk);
            worstPk = std::max(worstPk, (double)pk);
            if (!fin || pk >= 0.999f) ok = false;
        }
        CHECK(ok, "extremes (5 notes vel 127, 60 s): finite, peak %.3f < 0.999", worstPk);
    }

    // B5 determinism and block-size independence
    {
        auto run = [](int bs, bool rnd) {
            Inst in(bs); gRng = 7;
            in.set(iMix, 0.7f); in.set(iDecay, nDecay(15.0f)); in.set(iRange, 1.0f); in.set(iDetune, 0.4f);
            in.set(iTuning, choice(1, 3));
            in.chord();
            Buf L, R; in.render(44100 * 8, L, R, rnd ? rndBlk : nullptr);
            L.insert(L.end(), R.begin(), R.end());
            return L;
        };
        const Buf a = run(128, false), b = run(128, false), c = run(37, false), d = run(512, false), e = run(128, true);
        CHECK(maxDiff(a, b) == 0.0, "same settings twice: bit-identical");
        CHECK(maxDiff(a, c) == 0.0 && maxDiff(a, d) == 0.0 && maxDiff(a, e) == 0.0,
              "blocks 128 / 37 / 512 / random: bit-identical (diff %.3g / %.3g / %.3g)", maxDiff(a, c), maxDiff(a, d), maxDiff(a, e));
    }

    // B6 clicks: Str Mix jumps 0 <-> 100, Root / Scale changes (restrung strings) at random block starts
    {
        Inst in; in.set(iRevMix, 0.0f);
        in.chord();
        Buf L, R; std::vector<size_t> starts;
        unsigned s = 3; int ev = 0;
        float l[512], r[512]; float* out[2] = {l, r}; float* inb[2] = {nullptr, nullptr};
        size_t pos = 0, next = 44100;
        while (pos < (size_t)44100 * 40)
        {
            s = s * 1664525u + 1013904223u;
            const int n = 32 + (int)((s >> 8) % 481u);
            if (pos >= next)
            {
                s = s * 1664525u + 1013904223u;
                const unsigned w = (s >> 9) % 4;
                if (w == 0) in.set(iScale, choice((int)((s >> 12) % 6), 6));
                else if (w == 1) in.set(iRange, choice((int)((s >> 12) % 3), 3));
                else in.set(iMix, in.get(iMix) > 0.5f ? 0.0f : 1.0f);
                starts.push_back(pos); ++ev;
                next = pos + 22050 + (s >> 12) % 44100u;
            }
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            in.e->processReplacing(in.e, inb, out, n);
            L.insert(L.end(), l, l + n); R.insert(R.end(), r, r + n);
            pos += (size_t)n;
        }
        const Clicks cl = clicks(L, starts), cr = clicks(R, starts);
        const double e = cl.expect() + cr.expect();
        CHECK(cl.at + cr.at <= 1.0 + 3.0 * e, "%d Mix / Scale / Range jumps: %lld outliers at the jumps vs %.2f expected", ev, cl.at + cr.at, e);
    }

    // B7 state round trip; schema-16 projects load Strings off
    {
        Inst a; a.prog(2);
        a.set(iMix, 0.4f); a.set(iDecay, nDecay(20.0f)); a.set(iBright, 0.3f); a.set(iSpread, 0.9f);
        a.set(iRange, 1.0f); a.set(iDetune, 0.6f);
        a.chord();
        Buf L, R; a.render(44100, L, R);
        std::vector<unsigned char> c = a.chunk();
        Inst b, d; b.load(c); d.load(c);
        bool same = true;
        for (int i : {iMix, iDecay, iBright, iSpread, iRange, iDetune}) same = same && b.get(i) == a.get(i);
        CHECK(same, "project round trip keeps every Strings parameter");
        b.chord(); d.chord();
        Buf Lb, Rb, Ld, Rd; b.render(44100 * 4, Lb, Rb); d.render(44100 * 4, Ld, Rd);
        CHECK(maxDiff(Lb, Ld) == 0.0 && b.chunk() == d.chunk() && rms(Lb, 0, Lb.size()) > 1e-4,
              "a project opened twice renders bit-identically and saves the same chunk");
        size_t pos = 0;
        for (size_t i = 0; i + 8 <= c.size(); ++i) if (!std::memcmp(&c[i], "NEBX", 4)) { pos = i + 4; break; }
        CHECK(pos && c[pos] >= 17, "new projects are saved with schema >= 17 (%d)", pos ? c[pos] : -1);
        c[pos] = 16;
        Inst o; o.set(iMix, 0.7f); o.set(iRange, 0.0f); o.load(c);
        Buf Lo, Ro; o.render(512, Lo, Ro);
        bool off = true;
        for (int i : {iMix, iDecay, iBright, iSpread, iRange, iDetune}) off = off && o.get(i) == gProbe->get(i);
        CHECK(off, "schema-16 project loads Strings off (every Strings param at default)");
    }

    // B8 programs apply / remove Strings, keep Quality
    {
        Inst in; in.set(iQ, choice(2, 3));
        in.prog(44);
        const float m44 = in.get(iMix);
        in.set(iMix, 0.9f);
        in.prog(45);
        const bool p45 = in.get(iRange) == choice(2, 3) && in.get(iMix) > 0.0f;
        in.prog(0);
        CHECK(m44 > 0.0f && p45 && in.get(iMix) == 0.0f && in.get(iRange) == choice(1, 3) && in.get(iQ) == choice(2, 3),
              "program change sets the program's Strings (SYM on, Init off) and keeps Quality");
    }

    // B9 Program Morph: continuous Strings params morph, Str Range stays A
    {
        auto render = [](Inst& in) { in.chord(); Buf L, R; in.render(44100 * 6, L, R); L.insert(L.end(), R.begin(), R.end()); return L; };
        Inst ref; ref.prog(44); ref.restart(); const Buf r44 = render(ref);
        Inst a; a.prog(44); a.set(iMix, 0.0f); a.set(iDecay, nDecay(2.0f)); a.set(iBright, 0.0f);
        a.set(iTgt, choice(nebProg(a.e, 44), np)); a.set(iMorph, 1.0f); a.restart();
        const Buf m = render(a);
        CHECK(maxDiff(m, r44) <= 1e-5, "Morph 100 %% towards SYM Taraf Dawn from it with Str Mix / Decay / Bright changed = the program (%.3g)", maxDiff(m, r44));
        Inst b; b.prog(45); b.set(iRange, 0.0f); b.restart(); const Buf bA = render(b);
        Inst c; c.prog(45); c.set(iRange, 0.0f); c.set(iTgt, choice(nebProg(c.e, 45), np)); c.set(iMorph, 1.0f); c.restart();
        const Buf cm = render(c);
        Inst d; d.prog(45); d.restart(); const Buf d45 = render(d);
        CHECK(maxDiff(cm, bA) <= 1e-5 && maxDiff(cm, d45) > 1e-3, "Str Range is not morphed (Morph 100 %% = A with its own Range)");
        Inst e; e.set(iTgt, choice(nebProg(e.e, 46), np)); e.set(iMorph, 0.5f); const Buf em = render(e);
        Inst f; const Buf f0 = render(f);
        CHECK(maxDiff(em, f0) > 1e-3, "Morph 50 %% Init -> SYM Dusk Strings moves the sound (Str Mix morphs)");
    }

    // B10 not the Colour Reso: same drone (Init chord, Rev / Dly off), Reso Mix 100 vs Str Mix 100.
    {
        auto run = [](int which, float decay, Buf& L, Buf& R) {
            Inst in; in.set(iRevMix, 0.0f); in.set(iDlyMix, 0.0f); in.set(iRel, lg(300.0f, 10.0f, 30000.0f));
            if (which == 1) { in.set(iResoMix, 1.0f); in.set(iResoDecay, lg(decay, 0.2f, 12.0f)); }
            if (which == 2) { in.set(iMix, 1.0f); in.set(iDecay, nDecay(decay)); }
            in.chord(); in.render(44100 * 8, L, R); in.chordOff(); in.render(44100 * 14, L, R);
        };
        Buf L0, R0, Lc, Rc, Ls, Rs, Lc8, Rc8, Ls8, Rs8;
        run(0, 0, L0, R0); run(1, 3.0f, Lc, Rc); run(2, 8.0f, Ls, Rs); run(1, 8.0f, Lc8, Rc8); run(2, 8.0f, Ls8, Rs8);
        const size_t off = 44100 * 8 + 4410;
        const double tDry = ringTime(L0, R0, off), tC = ringTime(Lc, Rc, off), tS = ringTime(Ls, Rs, off), tC8 = ringTime(Lc8, Rc8, off);
        const double cC = corrLR(Lc, Rc, 44100 * 4), cS = corrLR(Ls, Rs, 44100 * 4), c0 = corrLR(L0, R0, 44100 * 4);
        // Tails at the same Decay (8 s; only the resonators ring there): share of the energy on notes
        // that are NOT played (pitch classes other than C / E / G, semitone centres C2-C7), and the
        // log-spectral distance of the two tails.
        const size_t from = off + 13230, n = 44100 * 3 / 2;
        auto unplayed = [&](const Buf& L, const Buf& R) {
            double on = 0, offE = 0;
            for (int m = 36; m <= 96; ++m)
            {
                const double f = 440.0 * std::exp2((m - 69) / 12.0);
                const double e = std::pow(dtft(L, from, n, f, 44100.0), 2) + std::pow(dtft(R, from, n, f, 44100.0), 2);
                const int pc = m % 12;
                if (pc == 0 || pc == 4 || pc == 7) on += e; else offE += e;
            }
            return offE / (on + offE + 1e-30);
        };
        const double uC = unplayed(Lc8, Rc8), uS = unplayed(Ls8, Rs8);
        const double d = lsd(Lc8, Ls8, from, n);
        printf("      ring-out after note-off (-40 dB): dry %.1f s, Reso (Decay 3, default) %.1f s, Reso Decay 8 %.1f s, Strings (Decay 8, default) %.1f s\n", tDry, tC, tC8, tS);
        printf("      L/R correlation while playing: dry %.2f, Reso %.2f, Strings %.2f\n", c0, cC, cS);
        printf("      tails at Decay 8: energy on notes not played (C/E/G chord): Reso %.0f %%, Strings %.0f %%; log-spectral distance %.1f dB\n", 100.0 * uC, 100.0 * uS, d);
        CHECK(tS > 1.5 * tC && cS < cC - 0.05 && d > 6.0 && uS > 2.0 * uC,
              "Strings differ from the Colour Reso: ring %.1f vs %.1f s (defaults; same at equal Decay), wider (corr %.2f vs %.2f), unplayed notes %.0f vs %.0f %%, LSD %.1f dB",
              tS, tC, cS, cC, 100.0 * uS, 100.0 * uC, d);
    }

    // B11 CPU budget
    {
        int heavy = 0; double hc = 0;
        for (int p = 0; p < np; ++p)
        {
            if (p >= 44) continue;
            const double c = cpuOf(p, 1, false, 3.0);
            if (c > hc) { hc = c; heavy = p; }
        }
        double base[3] = {1e9, 1e9, 1e9}, on[3] = {1e9, 1e9, 1e9};
        for (int rep = 0; rep < 5; ++rep)
            for (int q = 0; q < 3; ++q)
            {
                base[q] = std::min(base[q], cpuOf(heavy, q, false, 6.0));
                on[q] = std::min(on[q], cpuOf(heavy, q, true, 6.0));
            }
        static const char* qn[3] = {"Eco", "Normal", "High"};
        printf("      heaviest program %d (%s); desktop %% of real time, best of 5 (x15-25 = one Live III core):\n", heavy, gProbe->progName(heavy).c_str());
        for (int q = 0; q < 3; ++q)
            printf("      %-6s Strings off %.2f  worst-case Strings on %.2f  (+%.2f, %+.0f %%)\n", qn[q], base[q], on[q], on[q] - base[q], 100.0 * (on[q] / base[q] - 1.0));
        CHECK(on[1] <= 1.20 * base[1], "worst-case Strings add <= 20 %% to the heaviest program in Normal (%+.0f %%)", 100.0 * (on[1] / base[1] - 1.0));
        CHECK(on[0] - base[0] < on[1] - base[1], "Strings cheaper in Eco (+%.2f) than Normal (+%.2f)", on[0] - base[0], on[1] - base[1]);
    }
    }

    // B12 SYM programs: 30 s finite, unclipped, level-matched to Init
    {
        auto loud = [&](int p, double& r, float& pk, bool& fin, double& cpu) {
            Inst a; a.prog(p); a.chord();
            Buf L, R; L.reserve(44100 * 31); R.reserve(44100 * 31);
            const auto t0 = std::chrono::steady_clock::now();
            a.render(44100 * 30, L, R);
            cpu = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 30.0 * 100.0;
            fin = true;
            pk = std::max(peakOf(L, fin), peakOf(R, fin));
            r = rms2(L, R, 44100 * 10, L.size());
        };
        double r0, c0; float pk0; bool f0; loud(0, r0, pk0, f0, c0);
        printf("      %-2s %-22s %9s %8s %8s %7s\n", "#", "program", "RMS dBFS", "vs Init", "peak", "CPU %");
        printf("      %-2d %-22s %9.1f %8s %8.3f %7.2f\n", 0, gProbe->progName(0).c_str(), db(r0), "-", pk0, c0);
        bool ok = true, lvl = true;
        for (int p = 44; p < np; ++p)
        {
            double r, c; float pk; bool fin; loud(p, r, pk, fin, c);
            const double d = db(r) - db(r0);
            printf("      %-2d %-22s %9.1f %+8.1f %8.3f %7.2f\n", p, gProbe->progName(p).c_str(), db(r), d, pk, c);
            if (!fin || pk >= 0.999f) ok = false;
            // 1.28: TEX Organ Memory (51) and WTR 53-58 keep their 1.20 / 1.22 Master trims (their
            // sound stays bit-identical to 1.22.2); their known offsets (-1.6..+4.6 dB) are allowed
            // within -2..+5 dB. Every other program, the 1.28 ones included, within +-1.5 dB.
            const bool legacy = p == 51 || (p >= 53 && p <= 58);
            // 1.78: the struck NOR sounds (Glass Chimes, Far Bells, Night Keys) die away by design: their level is
            // the short-term maximum of the strike (nortest, loudtest pre=3), not a held chord at 10-30 s.
            const std::string pn = gProbe->progName(p);
            if (pn == "NOR Glass Chimes" || pn == "NOR Far Bells" || pn == "NOR Night Keys") continue;
            if (legacy ? (d < -2.0 || d > 5.0) : std::fabs(d) > 1.5) lvl = false;
        }
        CHECK(ok, "SYM programs: 30 s finite, no clipping");
        CHECK(lvl, "SYM programs: level matched (+-1.5 dB RMS vs Init Nebula, 3-note chord, 10-30 s; TEX Organ / WTR 53-58: -2..+5 dB, kept as in 1.22)");
    }

    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails ? 1 : 0;
}
