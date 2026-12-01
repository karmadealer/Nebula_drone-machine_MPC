// Shared helpers of the 1.31+ Nebula harnesses (flttest, shimtest, subtest, xfmtest): a VST2 host
// with a transport, parameters by name, plain-value setters, spectra and level measurements.
// Header-only; each harness includes it once. Windows (LoadLibrary), like the other harnesses.
#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <chrono>
#include <thread>
#include "mpc_vst2_abi.h"

static VstTimeInfo g_ti;
static bool g_transport = true;
static int g_dispUpd = 0;   // 1.52.1: audioMasterUpdateDisplay requests seen (lazylooptest)
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterUpdateDisplay) { ++g_dispUpd; return 0; }
    if (op == audioMasterGetTime && g_transport) return (VstIntPtr)&g_ti;
    return 0;
}

typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn g_main, g_ref;
static const int B = 128;
static double SR = 44100.0;
static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

struct Inst
{
    AEffect* e;
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    explicit Inst(MainFn fn = nullptr, double sr = SR)
    {
        e = (fn ? fn : g_main)(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)sr);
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
    void chordOff() { midi(0x80, 48, 0); midi(0x80, 55, 0); midi(0x80, 64, 0); }
    // bs < 0: random block sizes 32..512 (fixed seed).
    void render(int frames, std::vector<float>& L, std::vector<float>& R, int bs = B)
    {
        float l[512], r[512]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        static uint32_t rs = 12345u;
        for (int done = 0; done < frames; )
        {
            int want = bs;
            if (bs < 0) { rs = rs * 1664525u + 1013904223u; want = 32 + (int)((rs >> 8) % 481u); }
            const int n = std::min(want, frames - done);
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
    // 1.51.1: the looper's take buffer is made by a worker thread on first use (Loop / LOOP REC).
    // A real host keeps calling process() in real time while it is made ("Loading"; "Load" in
    // 1.51.1-1.52.0, ~10-40 ms); this
    // harness renders much faster than real time, so set() waits (wall clock, no audio rendered)
    // until the buffer is there: the take then starts at the same sample as with 1.51.0.
    void set(int i, float v)
    {
        e->setParameter(e, i, v);
        if (iLoop_ == -2) { iLoop_ = findParam("Loop"); iLoopRec_ = findParam("LOOP REC"); }
        if (iLoop_ >= 0 && (i == iLoop_ || i == iLoopRec_)) waitLoop();
    }
    // Wall-clock ms spent waiting for the buffer (-1 = it never came within 5 s).
    double waitLoop()
    {
        const auto t0 = std::chrono::steady_clock::now();
        for (std::string t = textNow(iLoop_); t == "Load" || t == "Loading"; t = textNow(iLoop_))
        {
            if (std::chrono::steady_clock::now() - t0 > std::chrono::seconds(5)) return -1.0;
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }
    int findParam(const char* name)
    {
        for (int k = 0; k < e->numParams; ++k)
        {
            char b[256] = {}; e->dispatcher(e, effGetParamName, k, 0, b, 0);
            if (!std::strcmp(b, name)) return k;
        }
        return -1;
    }
    int iLoop_ = -2, iLoopRec_ = -1;
    float get(int i) { return e->getParameter(e, i); }
    std::string text(int i) { run(B); char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    std::string textNow(int i) { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    int numPrograms() const { return e->numPrograms; }
    std::string progName(int p) { char b[256] = {}; e->dispatcher(e, effGetProgramNameIndexed, p, 0, b, 0); return b; }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr n = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + n);
    }
    // 1.51.1: a project with Loop On asks for the take buffer while it loads: wait for it as set() does.
    void load(std::vector<unsigned char>& c)
    {
        e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0);
        if (iLoop_ == -2) { iLoop_ = findParam("Loop"); iLoopRec_ = findParam("LOOP REC"); }
        if (iLoop_ >= 0) waitLoop();
    }
};

static Inst* g_probe = nullptr;
static int P(const char* name)
{
    if (!g_probe) g_probe = new Inst;
    for (int i = 0; i < g_probe->e->numParams; ++i)
    {
        char buf[256] = {};
        g_probe->e->dispatcher(g_probe->e, effGetParamName, i, 0, buf, 0);
        if (!std::strcmp(buf, name)) return i;
    }
    printf("parameter %s not found\n", name);
    std::exit(2);
}
static int numParams() { if (!g_probe) g_probe = new Inst; return g_probe->e->numParams; }

// Normalised value of a linear / log parameter (the SDK's mapping) and of choice k of n.
static float linN(float v, float lo, float hi) { return (v - lo) / (hi - lo); }
static float logN(float v, float lo, float hi) { return (float)(std::log(v / lo) / std::log(hi / lo)); }
static float chN(int k, int n) { return n > 1 ? (float)k / (float)(n - 1) : 0.0f; }

static float maxStep(const std::vector<float>& a, size_t from, size_t to)
{ float m = 0; for (size_t i = from + 1; i < to && i < a.size(); ++i) m = std::max(m, std::fabs(a[i] - a[i - 1])); return m; }
static float peak(const std::vector<float>& a, size_t from = 0, size_t to = (size_t)-1)
{ float m = 0; for (size_t i = from; i < to && i < a.size(); ++i) m = std::max(m, std::fabs(a[i])); return m; }
static bool finite(const std::vector<float>& a) { for (float x : a) if (!std::isfinite(x)) return false; return true; }

// Energy (dB) of both channels in [from, to).
static double eDb(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t to)
{
    double e = 0; size_t n = 0;
    for (size_t i = from; i < to && i < L.size(); ++i) { e += (double)L[i] * L[i] + (double)R[i] * R[i]; ++n; }
    return 10.0 * std::log10(e / (double)std::max<size_t>(1, n) + 1e-30);
}

// Goertzel power (dB) of (L + R) / 2 at hz over [from, from + n), Hann window.
static double tone(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t n, double hz)
{
    const double w = 2.0 * 3.14159265358979 * hz / SR, k = 2.0 * std::cos(w);
    double s1 = 0, s2 = 0;
    for (size_t i = 0; i < n && from + i < L.size(); ++i)
    {
        const double win = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979 * (double)i / (double)(n - 1));
        const double s0 = win * 0.5 * ((double)L[from + i] + R[from + i]) + k * s1 - s2;
        s2 = s1; s1 = s0;
    }
    const double p = s1 * s1 + s2 * s2 - k * s1 * s2;
    return 10.0 * std::log10(p + 1e-30);
}

// Energy (dB) of (L + R) / 2 between lo and hi Hz over [from, from + n): sum of Goertzel bins
// (n-point grid) inside the band. n = a few thousand: cheap enough for a test.
static double band(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t n, double lo, double hi)
{
    const double df = SR / (double)n;
    double e = 0;
    for (double f = std::ceil(lo / df) * df; f <= hi; f += df) e += std::pow(10.0, tone(L, R, from, n, f) / 10.0);
    return 10.0 * std::log10(e + 1e-30);
}

static double secondsOf(void (*fn)(void*), void* arg)
{
    LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
    fn(arg);
    QueryPerformanceCounter(&t1);
    return (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
}

static void loadDlls(int argc, char** argv, const char* usage)
{
    if (argc < 2) { printf("usage: %s\n", usage); std::exit(2); }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); std::exit(2); }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");
    if (argc > 2 && std::strcmp(argv[2], "-") != 0)
    {
        HMODULE hr = LoadLibraryA(argv[2]);
        if (!hr) { printf("cannot load %s\n", argv[2]); std::exit(2); }
        g_ref = (MainFn)GetProcAddress(hr, "VSTPluginMain");
    }
}

static int finish()
{
    printf("RESULT %s", fails ? "FAIL" : "PASS");
    if (fails) printf(" (%d)", fails);
    printf("\n");
    return fails ? 1 : 0;
}
