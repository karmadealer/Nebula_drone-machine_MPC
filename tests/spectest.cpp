// spectest.cpp - Phase 23 Spectral Freeze checks for Nebula 1.16 and Nebula FX 1.5 (one harness,
// both plugins; the mode comes from the DLL, parameters are found by name).
//   zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/spectest.cpp -o <tmp>/spectest.exe
//   spectest.exe <nebula.dll | nebula-fx.dll> [<reference.dll of the previous version>]
// Scenario (Nebula): Rev Mix 100 %, 4-note chord from 0 s, Freeze at ~6 s, notes off at ~8 s.
// (FX): Dry/Wet 100 %, drum loop + noise in until ~8 s, then silence, Freeze at ~6 s.
// Event times are multiples of 18944 samples (= 37 x 512, a multiple of 128) so blocks of 128, 37
// and 512 see them at the same sample.
// Sections:
//   1 identity  "Freeze Mode" at Nebula 174 (1.18 Strings params follow) / FX 48 (last), Classic / Spectral, default
//               Classic; a program change keeps it.
//   2 neutral   Spectral with Freeze off = Classic with Freeze off, bit for bit (nothing runs).
//   3 hold      Spectral frozen 60 s (from 3 s after Freeze), Evo Freeze on (both modes: the
//               evolution's Width / Size motion is not the freeze): short-term level (3 s RMS
//               windows, as EBU R128 short-term loudness) within +-0.5 dB of the mean (1 s windows
//               printed: the random-phase texture itself wanders a few tenths of a dB there, like
//               any stationary noise with the same spectrum); 10 ms power-envelope spectrum
//               0.05-40 Hz: no line more than 16 dB above the median of its +-1.5 Hz
//               neighbourhood (a periodic beat is a narrow line; Classic printed for comparison);
//               hop-synchronous ripple printed; level vs the live tail before Freeze within
//               +-3 dB. Programs x Quality, and 48 / 96 kHz.
//   4 clicks    Freeze on / off, on again during the release tail (steady input, Evo Freeze;
//               the new capture then holds within +-0.5 dB, 3 s windows), Mode switches while frozen:
//               peak |2nd difference| in 2 ms windows / its RMS over the surrounding 100 ms <= 8
//               in every transition (Classic printed for comparison); the release decays (RMS
//               falls from +1 s to +5 s to +10 s, < -70 dBFS 40 s later).
//   5 blocks    the same Spectral render with blocks 128 / 37 / 512: bit-identical.
//   6 cpu       time per 128-sample block over Freeze on -> 20 s hold -> off (min of 5 runs per
//               block): no block above 2x the average; heaviest program in Normal with Spectral
//               frozen vs Freeze off <= 1.20x (Eco printed).
//   7 state     project round trip keeps Freeze Mode Spectral (two fresh instances render
//               identically); a project of the previous version loads Classic.
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"
#include "progmap.h"   // 1.48: programs by their 1.47 numbers

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    return 0;
}
typedef AEffect* (*MainFn)(audioMasterCallback);
static bool gSynth = false;
static bool gDrums = true;   // FX input: drum loop + pad (false: the pad only, a steady input)
static int gFails = 0;
static const int64_t kAlign = 18944;

static void check(bool ok, const char* what, const char* detail = "")
{
    printf("  [%s] %s %s\n", ok ? "PASS" : "FAIL", what, detail);
    if (!ok) ++gFails;
}

struct Rng
{
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ull + 1) {}
    uint32_t u() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 16); }
    double f() { return (double)u() / 4294967296.0; }
};

struct Inst
{
    AEffect* e;
    double sr;
    Inst(MainFn m, double rate = 44100.0) : sr(rate)
    {
        e = m(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)sr);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        start();
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    void start() { e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0); e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0); }
    void restart()
    {
        e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)sr);
        start();
    }
    void midi(unsigned char s, unsigned char d1, unsigned char d2)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)s; m.midiData[1] = (char)d1; m.midiData[2] = (char)d2;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, nebProg(e, p), nullptr, 0); }   // 1.48: 1.47 numbers (progmap.h)
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
    std::string display(int i) { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr c = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + c);
    }
    void load(std::vector<unsigned char> c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

static std::vector<std::string> gNames;
static int gMode = -1, gFreeze = -1, gMix = -1, gQ = -1, gEvoFrz = -1, gNumProg = 0;
static int find(const char* n) { for (size_t i = 0; i < gNames.size(); ++i) if (gNames[i] == n) return (int)i; return -1; }
static void scan(Inst& in)
{
    gNames.clear();
    for (int i = 0; i < in.e->numParams; ++i) { char b[256] = {}; in.e->dispatcher(in.e, effGetParamName, i, 0, b, 0); gNames.push_back(b); }
    gMode = find("Freeze Mode"); gFreeze = find("Freeze"); gQ = find("Quality"); gEvoFrz = find("Evo Freeze");
    gMix = gSynth ? find("Rev Mix") : find("Dry/Wet");
    gNumProg = in.e->numPrograms;
}

// FX input: a synthetic drum loop (120 BPM) + pink-ish noise, deterministic.
struct Source
{
    double beat = 0.0, ph = 0.0, tK = 1e9, tS = 1e9, sr = 44100.0, b0 = 0.0, b1 = 0.0;
    Rng r{4242};
    void gen(float* L, float* R, int n, bool on)
    {
        for (int i = 0; i < n; ++i)
        {
            const float a = (float)(r.f() * 2.0 - 1.0);
            b0 = 0.99 * b0 + 0.1 * a; b1 = 0.9 * b1 + 0.3 * a;
            const double prev = beat;
            beat += 2.0 / sr;
            if (std::floor(beat) != std::floor(prev)) { tK = 0.0; if (((int)std::floor(beat)) & 1) tS = 0.0; }
            ph += (50.0 + 100.0 * std::exp(-tK / 0.03)) / sr; if (ph > 1.0) ph -= 1.0;
            const float kick = 0.6f * (float)(std::exp(-tK / 0.15) * std::sin(6.283185307 * ph));
            const float snare = (float)std::exp(-tS / 0.1) * 0.3f * a;
            const float pad = 0.12f * (float)(b0 + b1);
            tK += 1.0 / sr; tS += 1.0 / sr;
            const float d = gDrums ? 1.0f : 0.0f;
            L[i] = on ? d * (kick + snare) + pad : 0.0f; R[i] = on ? d * (kick + 0.9f * snare) + 0.9f * pad : 0.0f;
        }
    }
};

struct Ev { int64_t at; std::function<void(Inst&)> f; };

// Render `seconds` with blocks of `blk`; events fire at the first block that starts at or after
// their sample; input / notes run until `inOff` samples. times: per-block seconds (optional).
static std::vector<float> render(Inst& in, double seconds, int blk, std::vector<Ev> evs, int64_t inOff,
                                 std::vector<double>* times = nullptr)
{
    const int64_t total = (int64_t)(seconds * in.sr);
    std::vector<float> out((size_t)(2 * total));
    std::vector<float> iL(512), iR(512), oL(512), oR(512);
    Source src; src.sr = in.sr;
    if (gSynth) { in.midi(0x90, 48, 100); in.midi(0x90, 55, 90); in.midi(0x90, 60, 95); in.midi(0x90, 64, 85); }
    bool notes = true;
    size_t e = 0;
    std::sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.at < b.at; });
    int64_t pos = 0;
    while (pos < total)
    {
        const int n = (int)std::min<int64_t>(blk, total - pos);
        while (e < evs.size() && evs[e].at <= pos) { evs[e].f(in); ++e; }
        if (gSynth && notes && pos >= inOff) { in.midi(0x80, 48, 0); in.midi(0x80, 55, 0); in.midi(0x80, 60, 0); in.midi(0x80, 64, 0); notes = false; }
        src.gen(iL.data(), iR.data(), n, pos < inOff);
        float* ins[2] = {iL.data(), iR.data()};
        float* outs[2] = {oL.data(), oR.data()};
        const auto t0 = std::chrono::steady_clock::now();
        in.e->processReplacing(in.e, ins, outs, n);
        if (times) times->push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        for (int i = 0; i < n; ++i) { out[(size_t)(2 * (pos + i))] = oL[(size_t)i]; out[(size_t)(2 * (pos + i) + 1)] = oR[(size_t)i]; }
        pos += n;
    }
    return out;
}

static double db(double x) { return 20.0 * std::log10(x + 1e-30); }
static double rms(const std::vector<float>& a, double sr, double t0, double t1)
{
    size_t i0 = (size_t)(t0 * sr) * 2, i1 = std::min(a.size(), (size_t)(t1 * sr) * 2);
    double s = 0.0;
    for (size_t i = i0; i < i1; ++i) s += (double)a[i] * a[i];
    return i1 > i0 ? std::sqrt(s / (double)(i1 - i0)) : 0.0;
}
static bool finiteAll(const std::vector<float>& a) { for (float x : a) if (!std::isfinite(x)) return false; return true; }
static double peak(const std::vector<float>& a) { double m = 0.0; for (float x : a) m = std::max(m, (double)std::fabs(x)); return m; }

// Click ratio: max over 2 ms windows in [t0, t1) of peak |2nd difference| / RMS of the 2nd
// difference over the surrounding 100 ms (both channels).
static double clickRatio(const std::vector<float>& a, double sr, double t0, double t1)
{
    const int64_t n = (int64_t)(a.size() / 2);
    const int64_t w = (int64_t)(0.002 * sr), ctx = (int64_t)(0.05 * sr);
    double worst = 0.0;
    for (int c = 0; c < 2; ++c)
    {
        auto d2 = [&](int64_t i) { return (double)a[(size_t)(2 * i + c)] - 2.0 * a[(size_t)(2 * (i - 1) + c)] + a[(size_t)(2 * (i - 2) + c)]; };
        for (int64_t s = (int64_t)(t0 * sr); s + w < (int64_t)(t1 * sr) && s + w + ctx < n; s += w)
        {
            if (s - ctx < 2) continue;
            double pk = 0.0, e = 0.0;
            for (int64_t i = s; i < s + w; ++i) pk = std::max(pk, std::fabs(d2(i)));
            for (int64_t i = s - ctx; i < s + w + ctx; ++i) { const double v = d2(i); e += v * v; }
            const double r = std::sqrt(e / (double)(2 * ctx + w));
            if (r > 1e-7) worst = std::max(worst, pk / r);
        }
    }
    return worst;
}

// Envelope spectrum: 10 ms power envelope over [t0, t1), DFT 0.05-40 Hz. Returns the line crest:
// max over bins of power / median power of the bins within +-1.5 Hz (excluding +-0.15 Hz), in dB
// (a periodic beat = a narrow line far above its neighbourhood; random modulation, even when it
// is stronger around some rate, stays near the ~10 dB of noise). *glob = max / global median.
static double beatCrest(const std::vector<float>& a, double sr, double t0, double t1, double* fPeak, double* glob)
{
    const int64_t w = (int64_t)(0.01 * sr);
    std::vector<double> env;
    for (int64_t s = (int64_t)(t0 * sr); s + w <= (int64_t)(t1 * sr); s += w)
    {
        double e = 0.0;
        for (int64_t i = s; i < s + w; ++i) e += (double)a[(size_t)(2 * i)] * a[(size_t)(2 * i)] + (double)a[(size_t)(2 * i + 1)] * a[(size_t)(2 * i + 1)];
        env.push_back(e);
    }
    double mean = 0.0; for (double v : env) mean += v; mean /= (double)env.size();
    for (double& v : env) v -= mean;
    const double T = (double)env.size() * 0.01;
    const int k0 = (int)std::ceil(0.05 * T), k1 = (int)(40.0 * T);
    std::vector<double> pw;
    for (int k = k0; k <= k1; ++k)
    {
        double re = 0.0, im = 0.0;
        const double step = 6.283185307179586 * k / (double)env.size();
        for (size_t i = 0; i < env.size(); ++i) { re += env[i] * std::cos(step * (double)i); im += env[i] * std::sin(step * (double)i); }
        pw.push_back(re * re + im * im);
    }
    auto median = [](std::vector<double> v) { std::nth_element(v.begin(), v.begin() + (long)(v.size() / 2), v.end()); return v[v.size() / 2]; };
    const double gmed = median(pw);
    double best = 0.0, gbest = 0.0; *fPeak = 0.0;
    const int nb = (int)(1.5 * T), ex = (int)std::ceil(0.15 * T);
    for (int i = 0; i < (int)pw.size(); ++i)
    {
        gbest = std::max(gbest, pw[(size_t)i]);
        std::vector<double> nbh;
        for (int j = std::max(0, i - nb); j <= std::min((int)pw.size() - 1, i + nb); ++j) if (std::abs(j - i) >= ex) nbh.push_back(pw[(size_t)j]);
        const double r = pw[(size_t)i] / (median(nbh) + 1e-300);
        if (r > best) { best = r; *fPeak = (i + k0) / T; }
    }
    *glob = 10.0 * std::log10(gbest / (gmed + 1e-300));
    return 10.0 * std::log10(best);
}

// Hop-synchronous ripple: power folded at period `per` samples over [t0, t1) in 32 bins; returns
// max / min of the folded mean in dB (a deterministic modulation at the overlap-add hop rate).
static double hopRipple(const std::vector<float>& a, double sr, double t0, double t1, int per)
{
    std::vector<double> acc(32, 0.0); std::vector<int> cnt(32, 0);
    for (int64_t i = (int64_t)(t0 * sr); i < (int64_t)(t1 * sr); ++i)
    {
        const int b = (int)((i % per) * 32 / per);
        acc[(size_t)b] += (double)a[(size_t)(2 * i)] * a[(size_t)(2 * i)] + (double)a[(size_t)(2 * i + 1)] * a[(size_t)(2 * i + 1)];
        ++cnt[(size_t)b];
    }
    double hi = 0.0, lo = 1e300;
    for (int b = 0; b < 32; ++b) { const double v = acc[(size_t)b] / cnt[(size_t)b]; hi = std::max(hi, v); lo = std::min(lo, v); }
    return 10.0 * std::log10(hi / (lo + 1e-300));
}

static float qNorm(int q) { return (float)q / 2.0f; }
static int64_t al(double sec, double sr) { return (int64_t)std::llround(sec * sr / (double)kAlign) * kAlign; }

// Common setup: program, Quality, wet 100 %, Freeze Mode.
static void setup(Inst& in, int prog, int q, bool spectral)
{
    in.prog(prog);
    in.set(gQ, qNorm(q));
    in.set(gMix, 1.0f);
    in.set(gMode, spectral ? 1.0f : 0.0f);
    in.set(gFreeze, 0.0f);
    in.restart();
}
static std::function<void(Inst&)> setP(int i, float v) { return [i, v](Inst& x) { x.set(i, v); }; }

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: spectest <nebula.dll | nebula-fx.dll> [reference.dll]\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    MainFn m = h ? (MainFn)GetProcAddress(h, "VSTPluginMain") : nullptr;
    if (!m) { printf("cannot load %s\n", argv[1]); return 2; }
    { Inst in(m); gSynth = (in.e->flags & effFlagsIsSynth) != 0; scan(in); }
    printf("spectest: %s (%s), %zu params, %d programs\n", argv[1], gSynth ? "Nebula" : "Nebula FX", gNames.size(), gNumProg);
    const int heavy = gSynth ? 25 : 20;
    const std::vector<int> progs = gSynth ? std::vector<int>{0, 21, 25, 31} : std::vector<int>{0, 6, 16, 20};

    // 1 identity
    printf("1 identity\n");
    {
        const int np = (int)gNames.size();
        // 1.18: Nebula's Strings params follow Freeze Mode (index unchanged).
        check(gMode == (gSynth ? 174 : 48) && (gSynth ? np >= 175 : np >= 49), "Freeze Mode at Nebula 174 (Strings follow from 1.18) / FX 48 (Evo Grain follows from 1.6)");
        Inst in(m);
        check(in.get(gMode) == 0.0f && in.display(gMode).rfind("Classic", 0) == 0, "default Classic (1.21: \"Classic: loop\")", in.display(gMode).c_str());
        in.set(gMode, 1.0f);
        check(in.display(gMode).rfind("Spectral", 0) == 0, "second choice Spectral", in.display(gMode).c_str());
        in.prog(gNumProg - 1); render(in, 0.1, 128, {}, 0); in.prog(1); render(in, 0.1, 128, {}, 0);
        check(in.get(gMode) == 1.0f, "program change keeps Freeze Mode");
    }
    if (gMode < 0 || gFreeze < 0 || gMix < 0 || gQ < 0) { printf("RESULT FAIL (parameters missing)\n"); return 1; }

    // 2 neutral
    printf("2 neutral (Freeze off)\n");
    {
        bool same = true;
        for (int p : {0, heavy})
        {
            Inst a(m), b(m);
            setup(a, p, 1, false); setup(b, p, 1, true);
            const auto x = render(a, 12.0, 128, {}, al(8.0, 44100.0)), y = render(b, 12.0, 128, {}, al(8.0, 44100.0));
            same = same && x == y;
        }
        check(same, "Spectral with Freeze off = Classic, bit for bit (programs 0 and heaviest)");
    }

    // 3 hold
    printf("3 hold (60 s frozen)\n");
    struct HoldCase { int prog, q; double sr; };
    std::vector<HoldCase> hc;
    for (int p : progs) hc.push_back({p, 1, 44100.0});
    hc.push_back({0, 0, 44100.0}); hc.push_back({0, 2, 44100.0});
    hc.push_back({0, 1, 48000.0}); hc.push_back({0, 1, 96000.0});
    printf("    case                   pre dB  hold dB  dev+ dB  dev- dB  line dB @ Hz (global) | Classic dev+/- line @ Hz (global)\n");
    for (const auto& c : hc)
    {
        const int64_t tF = al(6.0, c.sr), tIn = al(8.0, c.sr);
        const double fS = (double)tF / c.sr;
        double dev[2][2], dev3[2][2], crest[2], fpk[2], glob[2], rip = 0.0, lvl = 0.0, pre = 0.0;
        bool fin = true; double pk = 0.0;
        for (int mode = 1; mode >= 0; --mode)
        {
            Inst in(m, c.sr);
            setup(in, c.prog, c.q, mode == 1);
            in.set(gEvoFrz, 1.0f);
            const auto out = render(in, fS + 64.0, 128, {{tF, setP(gFreeze, 1.0f)}}, tIn);
            fin = fin && finiteAll(out); pk = std::max(pk, peak(out));
            std::vector<double> w;
            for (int s = 0; s < 60; ++s) w.push_back(db(rms(out, c.sr, fS + 3.0 + s, fS + 4.0 + s)));
            double mean = 0.0; for (double v : w) mean += v; mean /= (double)w.size();
            double hi = -1e9, lo = 1e9; for (double v : w) { hi = std::max(hi, v - mean); lo = std::min(lo, v - mean); }
            dev[mode][0] = hi; dev[mode][1] = lo;
            {
                double s3 = 0.0, h3 = -1e9, l3 = 1e9; std::vector<double> w3;
                for (int s = 0; s < 20; ++s) { w3.push_back(db(rms(out, c.sr, fS + 3.0 + 3 * s, fS + 6.0 + 3 * s))); s3 += w3.back(); }
                s3 /= 20.0; for (double v : w3) { h3 = std::max(h3, v - s3); l3 = std::min(l3, v - s3); }
                dev3[mode][0] = h3; dev3[mode][1] = l3;
            }
            crest[mode] = beatCrest(out, c.sr, fS + 3.0, fS + 63.0, &fpk[mode], &glob[mode]);
            if (mode == 1)
            {
                lvl = mean; pre = db(rms(out, c.sr, fS - 0.5, fS));
                const int fft = (c.sr > 50000.0 ? 16384 : 8192) / (c.q == 0 ? 2 : 1);   // NebulaSpectral.h sizes
                rip = hopRipple(out, c.sr, fS + 3.0, fS + 63.0, fft / 2);
            }
        }
        char name[64]; snprintf(name, sizeof name, "%s %d %s %.0fk", gSynth ? "prog" : "fx", c.prog, c.q == 0 ? "Eco" : (c.q == 2 ? "High" : "Normal"), c.sr / 1000.0);
        printf("    %-22s %6.1f  %7.1f  %+6.2f  %+6.2f  %5.1f @ %5.2f (%4.1f)  | %+5.2f/%+5.2f %5.1f @ %5.2f (%4.1f)\n", name, pre, lvl, dev[1][0], dev[1][1],
               crest[1], fpk[1], glob[1], dev[0][0], dev[0][1], crest[0], fpk[0], glob[0]);
        printf("      1 s windows %+.2f / %+.2f dB, 3 s windows %+.2f / %+.2f dB (Classic 3 s %+.2f / %+.2f), hop ripple %.3f dB\n", dev[1][0], dev[1][1],
               dev3[1][0], dev3[1][1], dev3[0][0], dev3[0][1], rip);
        char d[200]; snprintf(d, sizeof d, "(%s: 1 s %+.2f / %+.2f dB, 3 s %+.2f / %+.2f dB, line %.1f dB, level %+.1f dB vs pre)", name, dev[1][0], dev[1][1],
                              dev3[1][0], dev3[1][1], crest[1], lvl - pre);
        check(fin && pk < 1.0, "finite, below full scale", name);
        check(dev3[1][0] <= 0.5 && dev3[1][1] >= -0.5, "short-term level (3 s) stable within +-0.5 dB over 60 s", d);
        check(crest[1] <= 16.0, "no periodic beat (envelope spectrum: no line > 16 dB above its +-1.5 Hz neighbourhood)", d);
        check(std::fabs(lvl - pre) <= 3.0, "frozen level within +-3 dB of the live tail before Freeze", d);
    }

    if (argc > 2 && std::string(argv[argc - 1]) == "hold") { printf("RESULT %s (%d failures, hold only)\n", gFails == 0 ? "PASS" : "FAIL", gFails); return gFails ? 1 : 0; }
    // 4 clicks and release
    printf("4 clicks / release\n");
    for (int p : {0, heavy})
    {
        const double sr = 44100.0;
        char d[200];
        // A: notes / input stop at 8 s; Freeze 6 s -> 20 s; the release tail alone.
        {
            const int64_t tF = al(6.0, sr), tIn = al(8.0, sr), tR = al(20.0, sr);
            const double F = (double)tF / sr, R = (double)tR / sr;
            double rc[2] = {0, 0};
            std::vector<float> spec;
            for (int mode = 1; mode >= 0; --mode)
            {
                Inst in(m);
                setup(in, p, 1, mode == 1);
                const auto out = render(in, R + 45.0, 128, {{tF, setP(gFreeze, 1.0f)}, {tR, setP(gFreeze, 0.0f)}}, tIn);
                rc[mode] = std::max(clickRatio(out, sr, F, F + 2.5), clickRatio(out, sr, R, R + 2.5));
                if (mode == 1) spec = out;
            }
            snprintf(d, sizeof d, "(prog %d: worst %.1f, steady %.1f; Classic %.1f)", p, rc[1], clickRatio(spec, sr, F + 8.0, F + 11.0), rc[0]);
            check(rc[1] <= 8.0, "no click at Freeze on / off", d);
            const double r1 = db(rms(spec, sr, R + 1.0, R + 2.0)), r5 = db(rms(spec, sr, R + 5.0, R + 6.0)), r10 = db(rms(spec, sr, R + 10.0, R + 11.0));
            const double r40 = db(rms(spec, sr, R + 40.0, R + 45.0)), hold = db(rms(spec, sr, F + 4.0, R));
            snprintf(d, sizeof d, "(prog %d: hold %.1f, +1 s %.1f, +5 s %.1f, +10 s %.1f, +40 s %.1f dBFS)", p, hold, r1, r5, r10, r40);
            check(r1 > r5 && r5 > r10 && r40 < -70.0, "release decays like a tail, then silence", d);
        }
        // B: notes / input all the time; Freeze 6 s, off 14 s, on again 16 s (spectral tail still
        // sounding), quick off / on at 30 s, off 36 s.
        {
            const int64_t tF = al(6.0, sr), tR = al(14.0, sr), tF2 = al(16.0, sr), tQ = al(30.0, sr), tR2 = al(36.0, sr);
            Inst in(m);
            setup(in, p, 1, true);
            in.set(gEvoFrz, 1.0f);
            gDrums = false;   // a steady input (FX: the pad only), so transitions are not drum hits
            const auto out = render(in, 42.0, 128, {{tF, setP(gFreeze, 1.0f)}, {tR, setP(gFreeze, 0.0f)}, {tF2, setP(gFreeze, 1.0f)},
                                                    {tQ, setP(gFreeze, 0.0f)}, {tQ + kAlign, setP(gFreeze, 1.0f)}, {tR2, setP(gFreeze, 0.0f)}}, (int64_t)(60.0 * sr));
            gDrums = true;
            double worst = 0.0;
            for (int64_t t : {tF, tR, tF2, tQ, tR2}) worst = std::max(worst, clickRatio(out, sr, (double)t / sr, (double)t / sr + 2.5));
            snprintf(d, sizeof d, "(prog %d: worst %.1f)", p, worst);
            check(worst <= 8.0, "no click: on again in the spectral tail, quick off / on", d);
            const double F2 = (double)tF2 / sr, Q = (double)tQ / sr;
            const double ref = db(rms(out, sr, F2 + 3.0, Q));
            double hi = -1e9, lo = 1e9;
            for (double t = F2 + 3.0; t + 3.0 <= Q + 1e-9; t += 3.0) { const double v = db(rms(out, sr, t, t + 3.0)) - ref; hi = std::max(hi, v); lo = std::min(lo, v); }
            snprintf(d, sizeof d, "(prog %d: 3 s windows %+.2f / %+.2f dB over %.0f s)", p, hi, lo, Q - F2 - 3.0);
            check(hi <= 0.5 && lo >= -0.5, "after Freeze on again in the tail the new capture holds steady", d);
        }
    }
    // Mode switches while frozen (Classic <-> Spectral) and Quality switches while Spectral holds.
    {
        const double sr = 44100.0;
        const int64_t tF = al(6.0, sr), tIn = al(8.0, sr), tS1 = al(14.0, sr), tS2 = al(22.0, sr), tQ = al(30.0, sr);
        Inst in(m);
        setup(in, 0, 1, false);
        const auto out = render(in, 40.0, 128, {{tF, setP(gFreeze, 1.0f)}, {tS1, setP(gMode, 1.0f)}, {tS2, setP(gMode, 0.0f)},
                                                {tS2 + 2 * kAlign, setP(gMode, 1.0f)}, {tQ, setP(gQ, 0.0f)}, {tQ + 4 * kAlign, setP(gQ, 2.0f / 2.0f)}}, tIn);
        double worst = 0.0;
        for (int64_t t : {tS1, tS2, tQ}) worst = std::max(worst, clickRatio(out, sr, (double)t / sr, (double)t / sr + 3.0));
        char d[96]; snprintf(d, sizeof d, "(worst %.1f, peak %.2f)", worst, peak(out));
        check(worst <= 8.0 && finiteAll(out) && peak(out) < 1.0, "Mode Classic <-> Spectral and Quality switches while frozen: no click", d);
    }

    // 5 blocks
    printf("5 blocks\n");
    {
        std::vector<float> ref;
        bool same = true;
        for (int blk : {128, 37, 512})
        {
            Inst in(m);
            setup(in, 0, 1, true);
            const auto out = render(in, 30.0, blk, {{al(6.0, 44100.0), setP(gFreeze, 1.0f)}, {al(20.0, 44100.0), setP(gFreeze, 0.0f)}}, al(8.0, 44100.0));
            if (ref.empty()) ref = out; else same = same && out == ref;
        }
        check(same, "Spectral freeze on / hold / off with blocks 128 / 37 / 512: bit-identical");
    }

    // 6 cpu
    printf("6 cpu\n");
    {
        const double sr = 44100.0;
        const int64_t tF = al(2.0, sr), tR = al(24.0, sr);
        std::vector<double> best;
        for (int r = 0; r < 5; ++r)
        {
            Inst in(m);
            setup(in, heavy, 1, true);
            std::vector<double> t;
            render(in, 30.0, 128, {{tF, setP(gFreeze, 1.0f)}, {tR, setP(gFreeze, 0.0f)}}, (int64_t)(40.0 * sr), &t);
            if (best.empty()) best = t; else for (size_t i = 0; i < t.size() && i < best.size(); ++i) best[i] = std::min(best[i], t[i]);
        }
        // the frozen part (Freeze on -> off), where the FFT work runs
        const size_t b0 = (size_t)(tF / 128), b1 = (size_t)(tR / 128);
        double sum = 0.0, mx = 0.0; size_t imx = 0;
        for (size_t i = b0; i < b1; ++i) { sum += best[i]; if (best[i] > mx) { mx = best[i]; imx = i; } }
        const double avg = sum / (double)(b1 - b0);
        double sumOff = 0.0; for (size_t i = 0; i < b0; ++i) sumOff += best[i];
        char d[160]; snprintf(d, sizeof d, "(avg %.2f us, max %.2f us at %.2f s = %.2fx; before Freeze avg %.2f us)", avg * 1e6, mx * 1e6,
                              (double)imx * 128.0 / sr, mx / avg, sumOff / (double)b0 * 1e6);
        check(mx <= 2.0 * avg, "CPU per 128-sample block flat while Spectral runs (max <= 2x average)", d);

        for (int q : {1, 0, 2})
        {
            double tt[2];
            for (int mode = 0; mode < 2; ++mode)
            {
                double b = 1e9;
                for (int r = 0; r < 5; ++r)
                {
                    Inst in(m);
                    setup(in, heavy, q, true);
                    std::vector<Ev> ev;
                    if (mode == 1) ev.push_back({0, setP(gFreeze, 1.0f)});
                    std::vector<double> t;
                    render(in, 12.0, 128, ev, (int64_t)(20.0 * sr), &t);
                    double s = 0.0; for (size_t i = (size_t)(2.0 * sr / 128); i < t.size(); ++i) s += t[i];
                    b = std::min(b, s);
                }
                tt[mode] = b / 10.0 * 100.0;   // % real time over the last 10 s
            }
            snprintf(d, sizeof d, "(prog %d %s: Freeze off %.3f %%, Spectral frozen %.3f %% = x%.3f)", heavy, q == 0 ? "Eco" : (q == 2 ? "High" : "Normal"), tt[0], tt[1], tt[1] / tt[0]);
            if (q == 1) check(tt[1] <= 1.20 * tt[0], "Spectral frozen <= 1.20x the heaviest program in Normal", d);
            else printf("  [info] %s\n", d);
        }
    }

    // 7 state
    printf("7 state\n");
    {
        Inst a(m);
        setup(a, 0, 1, true);
        a.set(gFreeze, 1.0f);
        render(a, 1.0, 128, {}, 0);
        const auto c = a.chunk();
        Inst b(m), d(m);
        b.load(c); d.load(c);
        check(b.chunk() == c, "chunk round-trips byte for byte (saved right after the load)");
        b.restart(); d.restart();
        check(b.get(gMode) == 1.0f && b.get(gFreeze) == 1.0f, "project keeps Freeze Mode Spectral (and Freeze)");
        const auto x = render(b, 8.0, 128, {}, (int64_t)(4.0 * 44100.0)), y = render(d, 8.0, 128, {}, (int64_t)(4.0 * 44100.0));
        check(x == y && finiteAll(x), "two fresh instances from the project render identically");
        if (argc > 2)
        {
            HMODULE h2 = LoadLibraryA(argv[2]);
            MainFn m2 = h2 ? (MainFn)GetProcAddress(h2, "VSTPluginMain") : nullptr;
            if (!m2) { printf("cannot load %s\n", argv[2]); ++gFails; }
            else
            {
                std::vector<unsigned char> old;
                { Inst o(m2); o.prog(0); o.e->setParameter(o.e, gFreeze, 1.0f); old = o.chunk(); }
                Inst n(m);
                n.set(gMode, 1.0f);
                n.load(old); n.restart();
                check(n.get(gMode) == 0.0f && n.get(gFreeze) == 1.0f, "a previous-version project loads Freeze Mode Classic");
            }
        }
        else printf("  (no reference DLL: older-project check skipped)\n");
    }

    printf("RESULT %s (%d failures)\n", gFails == 0 ? "PASS" : "FAIL", gFails);
    return gFails == 0 ? 0 : 1;
}
