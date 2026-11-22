// Express (1.7) harness: loads nebula.dll through the VST2 ABI and checks pressure / wheel.
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>
#include "mpc_vst2_abi.h"

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{ return op == audioMasterVersion ? 2400 : 0; }

typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn g_main;
static const int B = 128;
static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)


// 1.19: choice lists can grow (Nebula 1.19 mod destinations 11 -> 18), which moves every index's
// normalised value. choiceNorm() finds the list length from the value texts (the smallest
// normalised value that shows index 1 is 0.5 / (n - 1)) so a harness can drive any DLL by index.
static float choiceNorm(AEffect* e, int i, int k)
{
    const float keep = e->getParameter(e, i);
    char a[256] = {};
    e->setParameter(e, i, 0.0f); e->dispatcher(e, effGetParamDisplay, i, 0, a, 0);
    float lo = 0.0f, hi = 1.0f;
    for (int it = 0; it < 40; ++it)
    {
        const float m = 0.5f * (lo + hi);
        char b[256] = {};
        e->setParameter(e, i, m); e->dispatcher(e, effGetParamDisplay, i, 0, b, 0);
        if (!std::strcmp(a, b)) lo = m; else hi = m;
    }
    e->setParameter(e, i, keep);
    const int n = 1 + (int)std::lround(0.5 / (double)hi);
    return (float)k / (float)(n - 1);
}

struct Inst
{
    AEffect* e;
    Inst()
    {
        e = g_main(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
        e->dispatcher(e, effSetBlockSize, 0, B, nullptr, 0);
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
        float l[B], r[B]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        for (int done = 0; done < frames; done += B)
        {
            std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
            e->processReplacing(e, in, out, B);
            L.insert(L.end(), l, l + B); R.insert(R.end(), r, r + B);
        }
    }
};

static double diffE(const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to)
{ double s = 0; for (size_t i = from; i < to; ++i) s += (double)(a[i] - b[i]) * (a[i] - b[i]); return s; }
static double hfE(const std::vector<float>& a, size_t from, size_t to)
{ double s = 0; for (size_t i = from + 1; i < to; ++i) s += (double)(a[i] - a[i-1]) * (a[i] - a[i-1]); return s; }
static double rms(const std::vector<float>& a, size_t from, size_t to)
{ double s = 0; for (size_t i = from; i < to; ++i) s += (double)a[i] * a[i]; return std::sqrt(s / (double)(to - from)); }
static bool finite(const std::vector<float>& a, float& peak)
{ peak = 0; for (float x : a) { if (!std::isfinite(x)) return false; peak = std::max(peak, std::fabs(x)); } return true; }

// Program 0, note 48 for 2 s, then optional event, then 4 s more.
static void run(int prog, int evStatus, int d1, int d2, std::vector<float>& L, std::vector<float>& R,
                const std::vector<std::pair<int, float>>& params = {})
{
    Inst in;
    in.e->dispatcher(in.e, effSetProgram, 0, prog, nullptr, 0);
    for (auto& p : params) in.e->setParameter(in.e, p.first, p.second);
    in.midi(0x90, 48, 100);
    in.render(44100 * 2, L, R);
    if (evStatus) in.midi((unsigned char)evStatus, (unsigned char)d1, (unsigned char)d2);
    in.render(44100 * 4, L, R);
}

int main(int argc, char** argv)
{
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");
    const size_t s2 = 44100 * 2, end = 44100 * 6, last = 44100 * 5;

    std::vector<float> aL, aR, bL, bR, cL, cR, dL, dR, eL, eR;
    run(0, 0, 0, 0, aL, aR);
    run(0, 0xD0, 127, 0, bL, bR);
    run(0, 0xB0, 1, 127, cL, cR);
    CHECK(diffE(aL, bL, 0, s2) == 0.0, "before any pressure: identical to the no-pressure render");
    CHECK(diffE(aL, bL, last, end) > 1e-3 * (1 + rms(aL, last, end)), "channel aftertouch changes the sound (Init)");
    const double hfA = hfE(aL, last, end) / (rms(aL, last, end) + 1e-12), hfB = hfE(bL, last, end) / (rms(bL, last, end) + 1e-12);
    printf("      HF/RMS no-press %.4g, press 127 %.4g\n", hfA, hfB);
    CHECK(hfB > hfA * 1.05, "pressure opens the filter (brighter)");
    CHECK(diffE(aL, cL, last, end) > 1e-3 * (1 + rms(aL, last, end)), "mod wheel CC1 changes the sound (Init)");

    // Depths 0: pressure and wheel must be bit-neutral.
    std::vector<std::pair<int, float>> zero = {{130, 0.5f}, {132, 0.5f}, {134, 0.5f}, {136, 0.5f}};
    std::vector<float> zL, zR, z2L, z2R;
    run(0, 0, 0, 0, zL, zR, zero);
    run(0, 0xD0, 127, 0, z2L, z2R, zero);
    CHECK(diffE(zL, z2L, 0, end) == 0.0, "all Express depths 0: aftertouch is bit-neutral");

    // Poly aftertouch, then pad up: pressure returns, no stuck value.
    {
        Inst in; std::vector<float> L, R;
        in.e->dispatcher(in.e, effSetProgram, 0, 0, nullptr, 0);
        in.midi(0x90, 48, 100); in.render(44100, L, R);
        in.midi(0xA0, 48, 127); in.render(44100, L, R);
        in.midi(0x80, 48, 0);   in.render(44100 * 4, L, R);
        float pk; CHECK(finite(L, pk), "poly aftertouch + note off: output finite");
    }

    // Worst case: all four routes to Pitch/Reso/Dly Fdbk/Shimmer at +-100, full pressure + wheel.
    {
        Inst in; std::vector<float> L, R;
        in.e->dispatcher(in.e, effSetProgram, 0, 0, nullptr, 0);
        const float dst = choiceNorm(in.e, 129, 1);   // choice index k -> k/(n-1)
        in.e->setParameter(in.e, 129, 1 * dst); in.e->setParameter(in.e, 130, 1.0f);
        in.e->setParameter(in.e, 131, 4 * dst); in.e->setParameter(in.e, 132, 1.0f);
        in.e->setParameter(in.e, 133, 9 * dst); in.e->setParameter(in.e, 134, 1.0f);
        in.e->setParameter(in.e, 135, 10 * dst); in.e->setParameter(in.e, 136, 0.0f);
        in.e->setParameter(in.e, 137, 0.0f);   // fastest glide
        in.midi(0x90, 48, 127); in.midi(0x90, 55, 127);
        for (int k = 0; k < 40; ++k)
        {
            in.midi(0xD0, (unsigned char)((k * 37) & 127), 0);
            in.midi(0xB0, 1, (unsigned char)((k * 53) & 127));
            in.render(44100 / 4, L, R);
        }
        float pk; const bool ok = finite(L, pk) && finite(R, pk);
        printf("      peak %.3f\n", pk);
        CHECK(ok && pk <= 1.0f, "max routes + fast pressure/wheel sweeps: finite, no clipping");
    }

    // Old project (schema 7): Express depths reset to neutral.
    {
        Inst a;
        a.e->dispatcher(a.e, effSetProgram, 0, 0, nullptr, 0);   // Init has Press Amt 1 = 35
        void* p = nullptr;
        const VstIntPtr n = a.e->dispatcher(a.e, effGetChunk, 0, 0, &p, 0);
        std::vector<unsigned char> c((unsigned char*)p, (unsigned char*)p + n);
        size_t pos = 0;
        for (size_t i = 0; i + 8 <= c.size(); ++i) if (!std::memcmp(&c[i], "NEBX", 4)) { pos = i + 4; break; }
        CHECK(pos && c[pos] >= 8, "new projects are saved with schema >= 8");
        c[pos] = 7;
        Inst b;
        b.e->dispatcher(b.e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0);
        std::vector<float> L, R; b.render(B * 4, L, R);
        CHECK(std::fabs(b.e->getParameter(b.e, 130) - 0.5f) < 1e-6f, "schema-7 project: Press Amt 1 neutral (0 %)");
        CHECK(std::fabs(a.e->getParameter(a.e, 130) - 0.675f) < 1e-4f, "Init program: Press Amt 1 = 35 %");
    }
    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails ? 1 : 0;
}
