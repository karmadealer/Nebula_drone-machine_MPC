// 1.9 Quality harness: Eco / Normal / High and the CPU profile.
// Part A drives nebula.dll through the VST2 ABI; part B measures the tape stage directly
// (NebulaFx.h TapeHi vs the 1x stage) for aliasing of a 5 kHz saw at Drive 100.
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/qualtest.cpp
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"
#include "NebulaFx.h"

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
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, p, nullptr, 0); }
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
    void chord() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 64, 100); }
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

static double diffE(const std::vector<float>& a, const std::vector<float>& b)
{ double s = 0; for (size_t i = 0; i < a.size() && i < b.size(); ++i) s += (double)(a[i] - b[i]) * (a[i] - b[i]); return s; }
static double rms(const std::vector<float>& a, size_t from, size_t to)
{ double s = 0; for (size_t i = from; i < to; ++i) s += (double)a[i] * a[i]; return std::sqrt(s / (double)(to - from)); }
static bool finite(const std::vector<float>& a, float& peak)
{ peak = 0; for (float x : a) { if (!std::isfinite(x)) return false; peak = std::max(peak, std::fabs(x)); } return true; }
static float maxStep(const std::vector<float>& a, size_t from, size_t to)
{ float m = 0; for (size_t i = from + 1; i < to; ++i) m = std::max(m, std::fabs(a[i] - a[i - 1])); return m; }

static const float kEco = 0.0f, kNormal = 0.5f, kHigh = 1.0f;

// Worst case: 8 voices x unison 7, chord voices on, Lush, all 8 mod slots, Gravity, Flyby,
// CONSTELL at max density, every FX on. 8 notes held.
static void worst(Inst& in, int q)
{
    in.prog(0);
    in.set(P("Voices"), 1.0f); in.set(P("Unison"), 1.0f);
    in.set(P("Drone Voices"), 1.0f); in.set(P("Chord Level"), 1.0f);
    in.set(P("Rev Mode"), choiceNorm(in.e, P("Rev Mode"), 1)); in.set(P("Shimmer"), 0.8f); in.set(P("Bloom"), 1.0f);   // Rev Mode Lush by index (1.66: 3 choices)
    in.set(P("Tape Drive"), 0.6f); in.set(P("Ensemble"), 0.6f); in.set(P("Dly Mix"), 0.4f);
    in.set(P("Memory"), 0.6f); in.set(P("Dream"), 0.6f);
    for (int s = 1; s <= 8; ++s)
    {
        char n[32];
        std::snprintf(n, sizeof n, "Mod%d Src", s);  { static const int k12[5] = {0, 1, 3, 4, 6}; in.set(P(n), (float)k12[s % 4 + 1] / 15.0f); }   // 1.57 (1.61: 15, 1.64: 16 sources): the sources (s % 4 + 1) / 8 gave with 12
        std::snprintf(n, sizeof n, "Mod%d Dest", s); in.set(P(n), choiceNorm(in.e, P(n), s));
        std::snprintf(n, sizeof n, "Mod%d Depth", s); in.set(P(n), 0.85f);
    }
    in.set(P("Gravity"), 1.0f);
    in.set(P("CONSTELL"), 1.0f); in.set(P("Star Density"), 1.0f); in.set(P("Star Level"), 0.8f);
    in.set(P("Star Sync"), 0.0f); in.set(P("Star Rate"), 0.0f);
    in.set(P("Quality"), q == 0 ? kEco : (q == 1 ? kNormal : kHigh));
    const unsigned char notes[8] = {36, 43, 48, 52, 55, 60, 64, 67};
    for (unsigned char n : notes) in.midi(0x90, n, 110);
    in.set(P("FLYBY"), 1.0f);
}

// Seconds of CPU for 8 s of audio (best of 3). kind: -1 = worst case, else factory program.
static double timeIt(int kind, int q)
{
    double best = 1e9;
    for (int rep = 0; rep < 3; ++rep)
    {
        Inst in;
        if (kind < 0) worst(in, q);
        else { in.prog(kind); in.set(P("Quality"), q == 0 ? kEco : (q == 1 ? kNormal : kHigh)); in.chord(); }
        std::vector<float> L, R; L.reserve(44100 * 9); R.reserve(44100 * 9);
        in.render(44100, L, R);    // settle (Eco fades its extra unison out)
        L.clear(); R.clear();
        const auto t0 = std::chrono::steady_clock::now();
        in.render(44100 * 8, L, R);
        best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    }
    return best;
}

static void report(const char* what, double t)
{
    const double pct = 100.0 * t / 8.0;
    printf("      %-30s %6.3f s / 8 s = %5.2f %% desktop core -> A17 est. %4.0f-%3.0f %%  (%.1f us/128)\n",
           what, t, pct, pct * 15.0, pct * 25.0, t / (8.0 * 44100.0 / 128.0) * 1e6);
}

// ---- part B: aliasing of the tape stage ----------------------------------------------------
static void fft(std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * 3.14159265358979323846 / (double)len;
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w(1.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl;
            }
        }
    }
}

// Alias power re total (dB): Hann-windowed 65536-point spectrum, every bin farther than 30 Hz
// from a multiple of f0 (and above 30 Hz) counts as alias.
static double aliasDb(const std::vector<float>& y, double f0)
{
    const size_t N = 65536;
    std::vector<std::complex<double>> a(N);
    for (size_t n = 0; n < N; ++n) a[n] = y[y.size() - N + n] * (0.5 - 0.5 * std::cos(2.0 * 3.14159265358979 * n / (N - 1)));
    fft(a);
    double al = 0, tot = 0;
    for (size_t k = 1; k < N / 2; ++k)
    {
        const double f = k * 44100.0 / N, p = std::norm(a[k]);
        if (f < 30.0) continue;
        tot += p;
        const double m = std::fmod(f, f0), d = std::min(m, f0 - m);
        if (d > 30.0) al += p;
    }
    return 10.0 * std::log10(al / tot);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: qualtest <nebula.dll>\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");

    const int iQ = P("Quality");
    { Inst in; CHECK(iQ == 141 && in.e->numParams >= 142, "Quality appended at 141 (1.10 params follow)"); }
    { Inst in; CHECK(in.get(iQ) == kNormal, "default Quality = Normal"); }

    // Normal explicit == default (bit-exact), Eco and High change the sound.
    {
        auto run = [&](int p, float q, bool setQ, std::vector<float>& L) {
            Inst in; in.prog(p); if (setQ) in.set(iQ, q); in.set(P("Tape Drive"), 1.0f); in.set(P("Unison"), 1.0f);
            in.chord(); std::vector<float> R; in.render(44100 * 3, L, R);
        };
        std::vector<float> d, n, e, hi;
        run(0, kNormal, false, d); run(0, kNormal, true, n); run(0, kEco, true, e); run(0, kHigh, true, hi);
        CHECK(diffE(d, n) == 0.0, "Quality Normal == default (bit-identical)");
        CHECK(diffE(d, e) > 1e-3, "Eco changes the sound (unison capped)");
        CHECK(diffE(d, hi) > 1e-3, "High changes the sound (oversampled tape)");
        const double rn = rms(n, 44100, n.size()), re = rms(e, 44100, e.size()), rh = rms(hi, 44100, hi.size());
        printf("      RMS Normal %.4f, Eco %.4f, High %.4f\n", rn, re, rh);
        CHECK(re > 0.7 * rn && re < 1.4 * rn && rh > 0.85 * rn && rh < 1.18 * rn, "Eco / High levels close to Normal");
    }

    // CPU profile.
    double tInit[3], tW[3];
    {
        Inst q; const int np = q.e->numPrograms;
        int heavy = 0; double tHeavy = 0;
        for (int p = 0; p < np; ++p) { const double t = timeIt(p, 1); if (t > tHeavy) { tHeavy = t; heavy = p; } }
        char b[64];
        for (int k = 0; k < 3; ++k) tInit[k] = timeIt(0, k);
        report("Init Normal", tInit[1]); report("Init Eco", tInit[0]); report("Init High", tInit[2]);
        double tH[3]; for (int k = 0; k < 3; ++k) tH[k] = timeIt(heavy, k);
        std::snprintf(b, sizeof b, "heaviest prog %d Normal", heavy); report(b, tH[1]);
        std::snprintf(b, sizeof b, "heaviest prog %d Eco", heavy); report(b, tH[0]);
        std::snprintf(b, sizeof b, "heaviest prog %d High", heavy); report(b, tH[2]);
        for (int k = 0; k < 3; ++k) tW[k] = timeIt(-1, k);
        report("worst case Normal", tW[1]); report("worst case Eco", tW[0]); report("worst case High", tW[2]);
        printf("      worst case: Eco %.0f %% less than Normal, High +%.0f %%\n",
               100.0 * (1.0 - tW[0] / tW[1]), 100.0 * (tW[2] / tW[1] - 1.0));
        // 1.12.2 made the unison oscillators much cheaper in every mode; Normal (unison 7) gained
        // more than Eco (capped at 3), so the Eco saving relative to Normal fell from ~36 % to
        // ~26 % while Eco itself got ~35 % cheaper in absolute terms. Threshold 30 % -> 20 %.
        CHECK(tW[0] <= 0.8 * tW[1], "Eco worst case >= 20 % cheaper than Normal");
        CHECK(tW[2] <= 1.25 * tW[1], "High worst case <= 1.25x Normal");
    }

    // High: every program and the worst case at Drive 100, finite and unclipped.
    {
        bool ok = true; float worstPk = 0;
        Inst q; const int np = q.e->numPrograms;
        for (int p = 0; p < np; ++p)
        {
            Inst in; in.prog(p); in.set(iQ, kHigh); in.set(P("Tape Drive"), 1.0f);
            in.midi(0x90, 36, 127); in.midi(0x90, 60, 127); in.midi(0x90, 79, 127); in.midi(0x90, 96, 127);
            std::vector<float> L, R; in.render(44100 * 3, L, R);
            float a, b; if (!finite(L, a) || !finite(R, b)) ok = false; else worstPk = std::max(worstPk, std::max(a, b));
        }
        { Inst in; worst(in, 2); in.set(P("Tape Drive"), 1.0f); std::vector<float> L, R; in.render(44100 * 10, L, R);
          float a, b; if (!finite(L, a) || !finite(R, b)) ok = false; else worstPk = std::max(worstPk, std::max(a, b)); }
        printf("      peak %.3f\n", worstPk);
        CHECK(ok && worstPk <= 1.0f, "High, Drive 100: all programs + worst case finite, no clipping");
    }

    // Switches while playing: Normal -> Eco -> Normal -> High -> Normal, no click.
    {
        Inst in; in.prog(21 < in.e->numPrograms ? 21 : 0); in.set(P("Tape Drive"), 0.7f); in.set(P("Unison"), 1.0f);
        in.set(P("Rev Mode"), choiceNorm(in.e, P("Rev Mode"), 1));   // Lush by index (1.66)
        in.chord();
        std::vector<float> L, R; in.render(44100 * 3, L, R);
        const float qs[4] = {kEco, kNormal, kHigh, kNormal};
        bool ok = true;
        for (float q : qs)
        {
            const size_t t = L.size(); in.set(iQ, q); in.render(44100 * 2, L, R);
            const float ref = maxStep(L, t - 44100, t), s = maxStep(L, t, t + 4410);
            printf("      switch to %.1f: step %.4f (ref %.4f)\n", q, s, ref);
            if (s > 1.5f * ref) ok = false;
        }
        float pk; CHECK(ok && finite(L, pk), "Quality switches while playing without click");
    }

    // Program change keeps the Quality of the instance.
    { Inst in; in.set(iQ, kEco); in.prog(3); std::vector<float> L, R; in.render(B * 4, L, R);
      CHECK(in.get(iQ) == kEco, "program change keeps Quality (Eco)"); }

    // Old project (schema 9) saved with Eco (impossible in 1.8, worst case): loads Normal.
    {
        Inst a; a.prog(0); a.set(iQ, kEco);
        std::vector<float> L0, R0; a.render(B * 2, L0, R0);
        void* p = nullptr;
        const VstIntPtr n = a.e->dispatcher(a.e, effGetChunk, 0, 0, &p, 0);
        std::vector<unsigned char> c((unsigned char*)p, (unsigned char*)p + n);
        size_t pos = 0;
        for (size_t i = 0; i + 8 <= c.size(); ++i) if (!std::memcmp(&c[i], "NEBX", 4)) { pos = i + 4; break; }
        CHECK(pos && c[pos] >= 10, "new projects are saved with schema >= 10");
        Inst b; b.e->dispatcher(b.e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0);
        std::vector<float> L, R; b.render(B * 4, L, R);
        CHECK(b.get(iQ) == kEco, "schema-10 project keeps Eco");
        c[pos] = 9;
        Inst d; d.set(iQ, kHigh); d.e->dispatcher(d.e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0);
        L.clear(); R.clear(); d.render(B * 4, L, R);
        CHECK(d.get(iQ) == kNormal, "schema-9 project loads Normal");
    }

    // Part B: 5 kHz band-limited saw (4 harmonics), Drive 100, 1x stage vs TapeHi.
    {
        const int N = 44100 * 2;
        const float drive = 1.0f, pre = 1.0f + 5.0f * drive, bias = 0.15f * drive;
        const float comp = 1.0f / (1.0f + 4.0f * drive), biasOut = mpc::dsp::fastTanh(bias);
        const float satMix = 1.0f, fc = 20000.0f - 12000.0f * drive;
        mpc::dsp::OnePoleLP lp; lp.setCutoff(fc, 44100.0);
        nebula::TapeHi hi; hi.prepare(44100.0); hi.setCutoff(fc);
        std::vector<float> y1(N), y2(N), x(N);
        for (int n = 0; n < N; ++n)
        {
            double s = 0;
            for (int k = 1; k <= 4; ++k) s += std::sin(2.0 * 3.14159265358979 * 5000.0 * k * n / 44100.0) / k;
            x[n] = (float)(0.6 * s * 2.0 / 3.14159265358979);
            const float l = x[n];
            const float sl = lp.process((mpc::dsp::fastTanh(pre * l + bias) - biasOut) * comp);
            y1[n] = l + satMix * (sl - l);
            float a = l, b = l; hi.process(a, b, pre, bias, biasOut, comp, satMix); y2[n] = a;
        }
        const double a1 = aliasDb(y1, 5000.0), a2 = aliasDb(y2, 5000.0), a0 = aliasDb(x, 5000.0);
        printf("      5 kHz saw, Drive 100: alias power re total: input %.1f dB, Normal (1x) %.1f dB, High (2x) %.1f dB\n", a0, a1, a2);
        CHECK(a2 < a1 - 10.0, "High: tape aliasing at least 10 dB lower than Normal");
        // Pass-through: drive 0 (mix 0) = pure delay of 31 samples, unity gain.
        nebula::TapeHi t; t.prepare(44100.0); t.setCutoff(20000.0f);
        double err = 0;
        for (int n = 0; n < N; ++n)
        {
            x[n] = 0.5f * (float)(std::sin(2.0 * 3.14159265358979 * 1000.0 * n / 44100.0)
                                  + std::sin(2.0 * 3.14159265358979 * 9000.0 * n / 44100.0));
            float a = x[n], b = x[n]; t.process(a, b, 1, 0, 0, 1, 0.0f);
            if (n > 2000) err = std::max(err, (double)std::fabs(a - x[n - 31]));
        }
        printf("      High at Drive 0 (1 kHz + 9 kHz): max |y[n] - x[n-31]| = %.6f\n", err);
        CHECK(err < 0.01, "High at Drive 0: transparent (31-sample delay)");
    }

    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails ? 1 : 0;
}
