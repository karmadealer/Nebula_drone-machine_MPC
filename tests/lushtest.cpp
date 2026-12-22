// 1.8 Premium space harness: Rev Mode (Classic / Lush) and Shim Interval.
// Part A drives nebula.dll through the VST2 ABI; part B measures the shimmer shifters directly
// (NebulaFx.h) for grain periodicity ("metallic" sidebands).
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/lushtest.cpp
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"
#include "NebulaReverb.h"

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{ return op == audioMasterVersion ? 2400 : 0; }

typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn g_main;
static const int B = 128;
static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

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
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, p, nullptr, 0); }
    void set(int i, float v) { e->setParameter(e, i, v); }
    void chord() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 64, 100); }
};

static int findParam(const char* name)
{
    Inst in;
    for (int i = 0; i < in.e->numParams; ++i)
    {
        char buf[256] = {};
        in.e->dispatcher(in.e, effGetParamName, i, 0, buf, 0);
        if (!std::strcmp(buf, name)) return i;
    }
    printf("parameter %s not found\n", name);
    return -1;
}

static double diffE(const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to)
{ double s = 0; for (size_t i = from; i < to; ++i) s += (double)(a[i] - b[i]) * (a[i] - b[i]); return s; }
static double rms(const std::vector<float>& a, size_t from, size_t to)
{ double s = 0; for (size_t i = from; i < to; ++i) s += (double)a[i] * a[i]; return std::sqrt(s / (double)(to - from)); }
static bool finite(const std::vector<float>& a, float& peak)
{ peak = 0; for (float x : a) { if (!std::isfinite(x)) return false; peak = std::max(peak, std::fabs(x)); } return true; }
static float maxStep(const std::vector<float>& a, size_t from, size_t to)
{ float m = 0; for (size_t i = from + 1; i < to; ++i) m = std::max(m, std::fabs(a[i] - a[i - 1])); return m; }

// Render program p (chord 3 s, release 3 s) with parameter overrides.
static void renderProg(int p, const std::vector<std::pair<int, float>>& ov, std::vector<float>& L, std::vector<float>& R)
{
    Inst in; in.prog(p);
    for (auto& o : ov) in.set(o.first, o.second);
    in.chord(); in.render(44100 * 3, L, R);
    in.midi(0x80, 48, 0); in.midi(0x80, 55, 0); in.midi(0x80, 64, 0);
    in.render(44100 * 3, L, R);
}

static double timeProg(int p, float mode, int iRev)
{
    double best = 1e9;
    for (int rep = 0; rep < 3; ++rep)
    {
        Inst in; in.prog(p); in.set(iRev, mode); in.chord();
        std::vector<float> L, R; L.reserve(44100 * 9); R.reserve(44100 * 9);
        const auto t0 = std::chrono::steady_clock::now();
        in.render(44100 * 8, L, R);
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        best = std::min(best, t);
    }
    return best;
}

// ---- part B: grain periodicity of a shifter fed with a 440 Hz sine ---------------------------
// Hann-windowed DFT 600..1200 Hz at 0.5 Hz steps over 2 s. A periodic grain pattern turns the
// shifted tone into a comb of discrete lines spaced by the grain rate (the "metallic" ring);
// random grains smear that energy into a smooth skirt. Reported: main line frequency, sideband
// power re the main line (+-4 Hz), and comb crest = strongest sideband bin / median sideband
// bin (dB): tall isolated lines = high crest = metallic.
template <class F>
static void sidebands(F&& shift, double& mainHz, double& sideDb, double& crestDb)
{
    const int N = 88200, warm = 44100;
    std::vector<float> y(N);
    for (int n = 0; n < warm + N; ++n)
    {
        const float x = 0.5f * (float)std::sin(2.0 * 3.14159265358979 * 440.0 * n / 44100.0);
        const float o = shift(x);
        if (n >= warm) y[n - warm] = o;
    }
    std::vector<double> w(N), pw, fr;
    for (int n = 0; n < N; ++n) w[n] = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979 * n / (N - 1));
    for (double f = 600.0; f <= 1200.0; f += 0.5)
    {
        double re = 0, im = 0, c = 1, s = 0;
        const double k = 2.0 * 3.14159265358979 * f / 44100.0, cr = std::cos(k), sr = std::sin(k);
        for (int n = 0; n < N; ++n)
        {
            const double v = y[n] * w[n];
            re += v * c; im -= v * s;
            const double c2 = c * cr - s * sr; s = s * cr + c * sr; c = c2;
        }
        pw.push_back(re * re + im * im); fr.push_back(f);
    }
    size_t m = 0; for (size_t i = 1; i < pw.size(); ++i) if (pw[i] > pw[m]) m = i;
    mainHz = fr[m];
    double main = 0, side = 0, peak = 0; std::vector<double> sb;
    for (size_t i = 0; i < pw.size(); ++i)
    {
        if (std::fabs(fr[i] - mainHz) <= 4.0) main += pw[i];
        else { side += pw[i]; peak = std::max(peak, pw[i]); sb.push_back(pw[i]); }
    }
    std::sort(sb.begin(), sb.end());
    sideDb = 10.0 * std::log10(side / main);
    crestDb = 10.0 * std::log10(peak / sb[sb.size() / 2]);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: lushtest <nebula.dll>\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");

    const int iRev = findParam("Rev Mode"), iInt = findParam("Shim Intvl"), iSize = findParam("Rev Size"),
              iShim = findParam("Shimmer"), iBloom = findParam("Bloom"), iFb = findParam("Dly Feedbk"),
              iMix = findParam("Rev Mix"), iFrz = findParam("Freeze"), iDmix = findParam("Dly Mix");
    CHECK(iRev == 139 && iInt == 140, "Rev Mode / Shim Intvl appended at the end (139, 140)");
    if (iRev < 0 || iInt < 0 || iSize < 0 || iShim < 0 || iBloom < 0 || iFb < 0 || iMix < 0 || iFrz < 0) return 1;
    { Inst in; CHECK(in.e->getParameter(in.e, iRev) == 0.0f && in.e->getParameter(in.e, iInt) == 0.0f, "defaults: Classic, +12 st"); }

    // Classic: default vs explicit Classic. 1.32: Shim Intvl now sets the Classic shimmer too (before
    // 1.32 Classic ignored it), so +19 must differ.
    const int P = 0; const size_t end = 44100 * 6, tail = 44100 * 3;
    std::vector<float> aL, aR, bL, bR, cL, cR, dL, dR, eL, eR;
    renderProg(P, {}, aL, aR);
    renderProg(P, {{iRev, 0.0f}, {iInt, 2.0f / 3.0f}}, bL, bR);
    CHECK(diffE(aL, bL, 0, end) > 0.0 || diffE(aR, bR, 0, end) > 0.0, "Classic plays Shim Intvl (1.32: +19 differs from +12)");
    renderProg(P, {{iRev, 0.5f}}, cL, cR);
    printf("      tail RMS Classic %.4f, Lush %.4f\n", rms(aL, tail, end), rms(cL, tail, end));
    CHECK(diffE(aL, cL, 0, end) > 1e-3 * (1 + rms(aL, tail, end)), "Lush changes the sound");
    CHECK(rms(cL, tail, end) > 0.5 * rms(aL, tail, end) && rms(cL, tail, end) < 2.0 * rms(aL, tail, end),
          "Lush tail level within +-6 dB of Classic");
    renderProg(P, {{iRev, 0.5f}, {iShim, 0.8f}, {iInt, 1.0f / 3.0f}}, dL, dR);
    renderProg(P, {{iRev, 0.5f}, {iShim, 0.8f}, {iInt, 1.0f}}, eL, eR);
    CHECK(diffE(dL, eL, 0, end) > 1e-3 * (1 + rms(dL, tail, end)), "Lush: Shim Intvl +7 vs -12 differ");

    // Stress: Lush, Size / Shimmer / Bloom / Dly Feedback / mixes at max, every interval, 60 s.
    {
        bool ok = true; float worst = 0;
        for (int iv = 0; iv < 4; ++iv)
        {
            Inst in; in.prog(P);
            in.set(iRev, 0.5f); in.set(iInt, iv / 3.0f);
            in.set(iSize, 1.0f); in.set(iShim, 1.0f); in.set(iBloom, 1.0f); in.set(iFb, 1.0f);
            in.set(iMix, 1.0f); if (iDmix >= 0) in.set(iDmix, 1.0f);
            in.midi(0x90, 36, 127); in.midi(0x90, 48, 127); in.midi(0x90, 67, 127); in.midi(0x90, 84, 127);
            std::vector<float> L, R;
            for (int s = 0; s < (iv == 0 ? 60 : 20); ++s) { L.clear(); R.clear(); in.render(44100, L, R);
                float pk; if (!finite(L, pk) || !finite(R, pk)) ok = false; worst = std::max(worst, pk);
                float pr; finite(R, pr); worst = std::max(worst, pr); }
        }
        printf("      peak %.3f\n", worst);
        CHECK(ok && worst <= 1.0f, "Lush at max Size/Shimmer/Bloom/Feedback (60 s +12, 20 s others): finite, no clipping");
    }

    // Freeze on / off and Classic <-> Lush switches: no click (largest sample step around the
    // switch no bigger than 1.5x the largest step of the second before), Freeze holds the tail.
    {
        Inst in; in.prog(P); in.set(iRev, 0.5f); in.set(iShim, 0.6f);
        std::vector<float> L, R;
        in.chord(); in.render(44100 * 4, L, R);
        const size_t t1 = L.size();
        in.set(iFrz, 1.0f); in.render(44100, L, R);
        in.midi(0x80, 48, 0); in.midi(0x80, 55, 0); in.midi(0x80, 64, 0);
        in.render(44100 * 2, L, R);
        const double heldA = rms(L, t1 + 44100 * 2, t1 + 44100 * 2 + 22050);
        in.render(44100 * 8, L, R);
        const double heldB = rms(L, L.size() - 22050, L.size());
        const size_t t2 = L.size();
        in.set(iFrz, 0.0f); in.render(44100, L, R);
        const float ref1 = maxStep(L, t1 - 44100, t1), sw1 = maxStep(L, t1, t1 + 2205);
        const float ref2 = maxStep(L, t2 - 44100, t2), sw2 = maxStep(L, t2, t2 + 2205);
        printf("      freeze on step %.4f (ref %.4f), off %.4f (ref %.4f); held RMS %.4f -> %.4f after 8 s\n",
               sw1, ref1, sw2, ref2, heldA, heldB);
        CHECK(sw1 <= 1.5f * ref1 && sw2 <= 1.5f * ref2, "Lush: Freeze on/off without click");
        CHECK(heldB > 0.5 * heldA && heldA > 1e-3, "Lush: Freeze holds the tail (8 s, no notes)");
        float pk; CHECK(finite(L, pk) && pk <= 1.0f, "Lush freeze run finite, no clipping");
    }
    {
        Inst in; in.prog(P); in.set(iShim, 0.6f);
        std::vector<float> L, R; in.chord(); in.render(44100 * 4, L, R);
        const size_t t1 = L.size(); in.set(iRev, 0.5f); in.render(44100 * 2, L, R);
        const size_t t2 = L.size(); in.set(iRev, 0.0f); in.render(44100 * 2, L, R);
        const size_t t3 = L.size(); in.set(iRev, 0.5f); in.set(iInt, 1.0f); in.render(44100, L, R);
        const float r1 = maxStep(L, t1 - 44100, t1), s1 = maxStep(L, t1, t1 + 6615);
        const float r2 = maxStep(L, t2 - 44100, t2), s2 = maxStep(L, t2, t2 + 6615);
        const float r3 = maxStep(L, t3 - 44100, t3), s3 = maxStep(L, t3, t3 + 6615);
        printf("      mode switch steps %.4f/%.4f, %.4f/%.4f, %.4f/%.4f\n", s1, r1, s2, r2, s3, r3);
        CHECK(s1 <= 1.5f * r1 && s2 <= 1.5f * r2 && s3 <= 1.5f * r3, "Classic <-> Lush switches without click");
    }

    // Old project (schema 8) saved with Lush (impossible in 1.7, worst case): loads Classic.
    {
        Inst a; a.prog(P); a.set(iRev, 0.5f); a.set(iInt, 1.0f);
        void* p = nullptr;
        const VstIntPtr n = a.e->dispatcher(a.e, effGetChunk, 0, 0, &p, 0);
        std::vector<unsigned char> c((unsigned char*)p, (unsigned char*)p + n);
        size_t pos = 0;
        for (size_t i = 0; i + 8 <= c.size(); ++i) if (!std::memcmp(&c[i], "NEBX", 4)) { pos = i + 4; break; }
        CHECK(pos && c[pos] >= 9, "new projects are saved with schema >= 9");
        Inst b; b.e->dispatcher(b.e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0);
        std::vector<float> L, R; b.render(B * 4, L, R);
        CHECK(b.e->getParameter(b.e, iRev) == 0.5f && b.e->getParameter(b.e, iInt) == 1.0f, "schema-9 project keeps Lush / -12 st");
        c[pos] = 8;
        Inst d; d.e->dispatcher(d.e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0);
        L.clear(); R.clear(); d.render(B * 4, L, R);
        CHECK(d.e->getParameter(d.e, iRev) == 0.0f && d.e->getParameter(d.e, iInt) == 0.0f, "schema-8 project loads Classic / +12 st");
    }

    // CPU: heaviest program in Classic, then the same program in Lush.
    {
        Inst q; const int np = q.e->numPrograms;
        int heavy = 0; double tHeavy = 0;
        for (int p = 0; p < np; ++p) { const double t = timeProg(p, 0.0f, iRev); if (t > tHeavy) { tHeavy = t; heavy = p; } }
        const double tC = timeProg(heavy, 0.0f, iRev), tL = timeProg(heavy, 0.5f, iRev);
        printf("      heaviest program %d: Classic %.3f s, Lush %.3f s for 8 s audio (x%.2f)\n", heavy, tC, tL, tL / tC);
        CHECK(tL <= 1.3 * tC, "Lush CPU <= 1.3x Classic on the heaviest program");
    }

    // Part B: grain periodicity of the shimmer shifters.
    {
        nebula::OctaveUp cl; cl.prepare(); cl.reset();
        nebula::LushShift lu; lu.prepare(44100.0); lu.setRatio(2.0f); lu.reset();
        double fC, sC, cC, fL, sL, cLc;
        sidebands([&](float x) { return cl.process(x); }, fC, sC, cC);
        sidebands([&](float x) { return lu.process(x); }, fL, sL, cLc);
        printf("      440 Hz in, +12 st: main line Classic %.1f Hz, Lush %.1f Hz; sideband power re main\n"
               "      Classic %.1f dB, Lush %.1f dB; comb crest Classic %.1f dB, Lush %.1f dB\n", fC, fL, sC, sL, cC, cLc);
        CHECK(cLc < cC - 6.0, "Lush shimmer: comb crest >= 6 dB lower (no periodic grain lines)");
        CHECK(std::fabs(fL - 880.0) <= std::fabs(fC - 880.0), "Lush shimmer: main line at least as close to 880 Hz");
    }

    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails ? 1 : 0;
}
