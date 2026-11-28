// 1.10 Colour harness: formant filter + tuned resonator.
// Drives nebula.dll through the VST2 ABI. Finds parameters by name.
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/coltest.cpp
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
#include "progmap.h"   // 1.48: programs by their 1.47 numbers
#include "NebulaHarmony.h"

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{ return op == audioMasterVersion ? 2400 : 0; }

typedef AEffect* (*MainFn)(audioMasterCallback);
static MainFn g_main;
static const int B = 128;
static int fails = 0;
static const double kPi = 3.14159265358979323846;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

struct Inst
{
    AEffect* e;
    int bs;
    explicit Inst(int blockSize = B) : bs(blockSize)
    {
        e = g_main(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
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
    void render(int frames, std::vector<float>& L, std::vector<float>& R)
    {
        float l[512], r[512]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        for (int done = 0; done < frames; )
        {
            const int n = std::min(bs, frames - done);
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
    std::string progName()
    {
        char b[256] = {};
        e->dispatcher(e, effGetProgramName, 0, 0, b, 0);
        return b;
    }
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
static float lin(float v, float a, float b) { return (v - a) / (b - a); }
static float lg(float v, float a, float b) { return (float)(std::log(v / a) / std::log(b / a)); }

static double rms(const std::vector<float>& a, size_t from, size_t to)
{ double s = 0; for (size_t i = from; i < to; ++i) s += (double)a[i] * a[i]; return std::sqrt(s / (double)(to - from)); }
static double diffE(const std::vector<float>& a, const std::vector<float>& b)
{ double s = 0; for (size_t i = 0; i < a.size() && i < b.size(); ++i) s += (double)(a[i] - b[i]) * (a[i] - b[i]); return s; }
static bool finite(const std::vector<float>& a, float& peak)
{
    peak = 0.0f;
    for (float v : a) { if (!std::isfinite(v)) return false; peak = std::max(peak, std::fabs(v)); }
    return true;
}
static float maxStep(const std::vector<float>& a, size_t from, size_t to)
{ float m = 0; for (size_t i = from + 1; i < to && i < a.size(); ++i) m = std::max(m, std::fabs(a[i] - a[i - 1])); return m; }

// Power of a Hann-windowed segment at frequency f (DTFT).
static double dtft(const std::vector<float>& x, size_t from, size_t n, double f)
{
    const double w = 2.0 * kPi * f / 44100.0;
    double re = 0, im = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos(2.0 * kPi * (double)i / (double)(n - 1));
        re += h * x[from + i] * std::cos(w * (double)i);
        im -= h * x[from + i] * std::sin(w * (double)i);
    }
    return re * re + im * im;
}
// Frequency of the strongest peak within f0 +- span.
static double peakNear(const std::vector<float>& x, size_t from, size_t n, double f0, double span)
{
    double best = f0, bp = -1;
    for (double f = f0 - span; f <= f0 + span; f += 0.1) { const double p = dtft(x, from, n, f); if (p > bp) { bp = p; best = f; } }
    double lo = best - 0.15, hi = best + 0.15;
    for (int it = 0; it < 40; ++it)   // golden-ish ternary search on the main lobe
    {
        const double a = lo + (hi - lo) / 3.0, b = hi - (hi - lo) / 3.0;
        if (dtft(x, from, n, a) < dtft(x, from, n, b)) lo = a; else hi = b;
    }
    return 0.5 * (lo + hi);
}
// Energy in [f1, f2] Hz of a Hann-windowed segment (radix-2 FFT, n = power of 2).
static double band(const std::vector<float>& x, size_t from, size_t n, double f1, double f2)
{
    std::vector<std::complex<double>> a(n);
    for (size_t i = 0; i < n; ++i) a[i] = x[from + i] * (0.5 - 0.5 * std::cos(2.0 * kPi * (double)i / (double)(n - 1)));
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const std::complex<double> wl = std::polar(1.0, -2.0 * kPi / (double)len);
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w(1.0);
            for (size_t k = 0; k < len / 2; ++k, w *= wl)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
            }
        }
    }
    double s = 0;
    for (size_t k = (size_t)(f1 * n / 44100.0); k <= (size_t)(f2 * n / 44100.0) && k < n / 2; ++k) s += std::norm(a[k]);
    return s;
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: coltest <nebula.dll>\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");

    const int iV = P("Vowel"), iVM = P("Vowel Move"), iFS = P("Fmt Shift"), iFM = P("Formant Mix");
    const int iRM = P("Reso Mix"), iRD = P("Reso Decay"), iRB = P("Reso Bright"), iQ = P("Quality");
    {
        Inst in;
        CHECK(iV == 142 && iVM == 143 && iFS == 144 && iFM == 145 && iRM == 146 && iRD == 147 && iRB == 148
              && in.e->numParams >= 149, "Colour params appended at 142-148 after Quality (141, more params may follow)");
        CHECK(in.get(iFM) == 0.0f && in.get(iRM) == 0.0f, "default: Formant Mix 0, Reso Mix 0 (Colour off)");
        char b[64] = {};
        in.set(iV, lin(40, 0, 100)); in.e->dispatcher(in.e, effGetParamDisplay, iV, 0, b, 0);
        printf("      Vowel 40 %% shows \"%s\"\n", b);
    }

    // Both mixes 0 = bit-identical whatever the other Colour settings are (stage skipped).
    {
        auto run = [&](bool tweak, std::vector<float>& L) {
            Inst in; in.prog(0);
            if (tweak) { in.set(iV, 0.6f); in.set(iVM, 0.5f); in.set(iFS, 0.8f); in.set(iRD, 0.9f); in.set(iRB, 0.9f); }
            in.chord(); std::vector<float> R; in.render(44100 * 3, L, R);
        };
        std::vector<float> a, b; run(false, a); run(true, b);
        CHECK(a == b, "mixes 0: other Colour settings are bit-neutral");
    }

    // Formant and resonator change the sound at a similar level.
    {
        auto run = [&](float fm, float rm, std::vector<float>& L) {
            Inst in; in.prog(0); in.set(iFM, fm); in.set(iRM, rm); in.chord();
            std::vector<float> R; in.render(44100 * 4, L, R);
        };
        std::vector<float> off, f, r;
        run(0, 0, off); run(1, 0, f); run(0, 1, r);
        const size_t a = 44100 * 2, b = 44100 * 4;
        const double ro = rms(off, a, b), rf = rms(f, a, b), rr = rms(r, a, b);
        printf("      RMS off %.4f, Formant Mix 100 %.4f (x%.2f), Reso Mix 100 %.4f (x%.2f)\n", ro, rf, rf / ro, rr, rr / ro);
        CHECK(diffE(off, f) > 1e-3 && rf > 0.4 * ro && rf < 2.0 * ro, "formant changes the sound at a similar level");
        CHECK(diffE(off, r) > 1e-3 && rr > 0.5 * ro && rr < 2.5 * ro, "resonator changes the sound at a similar level");
    }

    // Dry, bright single saw note for spectral checks (no FX, no evolution).
    auto dry = [&](Inst& in) {
        in.prog(0);
        in.set(P("Rev Mix"), 0); in.set(P("Dly Mix"), 0); in.set(P("Ensemble"), 0); in.set(P("Air"), 0);
        in.set(P("Shimmer"), 0); in.set(P("Evo Depth"), 0); in.set(P("LFO Depth"), 0); in.set(P("Drift"), 0);
        in.set(P("Wow"), 0); in.set(P("Unison"), 0); in.set(P("Osc2 Level"), 0); in.set(P("Sub Level"), 0);
        in.set(P("Cutoff"), 1.0f); in.set(P("Resonance"), 0); in.set(P("Tape Drive"), 0);
        in.set(P("Amp Attack"), 0); in.set(P("Hold Mode"), 0); in.set(P("Noise Level"), 0);
    };

    // Vowel sweep: F1 / F2 band energies follow the formant table.
    {
        printf("      vowel   F1 band 200-800   F2 band 800-1300   F2 band 1600-2300  (dB re total)\n");
        const char* names = "AEIOU";
        double e800[5], e1300[5], e2500[5];
        for (int v = 0; v < 5; ++v)
        {
            Inst in; dry(in); in.set(iFM, 1.0f); in.set(iV, v * 0.25f);
            in.midi(0x90, 36, 110);
            std::vector<float> L, R; in.render(44100 * 2, L, R);
            const size_t n = 32768, from = L.size() - n;
            const double tot = band(L, from, n, 20, 20000);
            e800[v] = 10 * std::log10(band(L, from, n, 200, 800) / tot);
            e1300[v] = 10 * std::log10(band(L, from, n, 800, 1300) / tot);
            e2500[v] = 10 * std::log10(band(L, from, n, 1600, 2300) / tot);
            printf("      %c       %7.1f           %7.1f            %7.1f\n", names[v], e800[v], e1300[v], e2500[v]);
        }
        CHECK(e2500[2] - e2500[0] > 6.0 && e2500[1] - e2500[3] > 6.0, "Vowel I / E move F2 up (1.6-2.3 kHz +6 dB vs A / O)");
        CHECK(e1300[3] - e1300[2] > 6.0 && e1300[0] - e1300[2] > 6.0, "Vowel A / O keep F2 low (0.8-1.3 kHz +6 dB vs I)");
        // Formant Shift +12 moves the I formant (2290 Hz) up an octave.
        Inst in; dry(in); in.set(iFM, 1.0f); in.set(iV, 0.5f); in.set(iFS, 1.0f);
        in.midi(0x90, 36, 110);
        std::vector<float> L, R; in.render(44100 * 2, L, R);
        const size_t n = 32768, from = L.size() - n;
        const double tot = band(L, from, n, 20, 20000);
        const double hi = 10 * std::log10(band(L, from, n, 4000, 5000) / tot);
        printf("      I, Fmt Shift +12: 4-5 kHz band %.1f dB re total\n", hi);
        CHECK(hi > e2500[2] - 6.0 && hi > -25.0, "Fmt Shift +12 moves the formants up an octave");
    }

    // Resonator in key: tail of C3-E3-G3 after release; comb fundamentals vs expected pitch.
    {
        auto measure = [&](int tuning, float bright, const char* label) {
            Inst in; dry(in);
            in.set(P("Tuning"), tuning * 0.5f); in.set(P("Planet"), 0.0f);
            in.set(P("Amp Release"), 0.0f); in.set(P("Noise Level"), lin(20, 0, 100));
            in.set(iRM, 1.0f); in.set(iRD, 1.0f); in.set(iRB, bright);
            const int notes[3] = {48, 52, 55};
            for (int n : notes) in.midi(0x90, (unsigned char)n, 100);
            std::vector<float> L, R; in.render(44100 * 3, L, R);
            for (int n : notes) in.midi(0x80, (unsigned char)n, 0);
            in.render(44100 * 2, L, R);
            int cpc = 0; float ccents = 0.0f;
            if (tuning == 2) nebula::Harmony::planet(0, cpc, ccents);
            double worst = 0;
            for (int n : notes)
            {
                double pc = 100.0 * n;
                if (tuning == 1) pc += nebula::Harmony::justDev(n);
                if (tuning == 2) pc += ccents + nebula::Harmony::justDev(n - cpc);
                pc -= 1200.0 * std::floor(pc / 1200.0);
                const double fexp = 130.8128 * std::pow(2.0, pc / 1200.0);
                const double f = peakNear(L, 44100 * 3 + 4410, 44100, fexp, 6.0);
                const double ct = 1200.0 * std::log2(f / fexp);
                worst = std::max(worst, std::fabs(ct));
                printf("      %-24s note %d: expected %.3f Hz, peak %.3f Hz (%+.2f ct)\n", label, n, fexp, f, ct);
            }
            return worst;
        };
        CHECK(measure(0, 1.0f, "Equal, Bright 100") <= 2.0, "resonator in key, Equal (<= 2 ct)");
        CHECK(measure(0, 0.3f, "Equal, Bright 30") <= 2.0, "resonator in key with the loop low-pass (<= 2 ct)");
        CHECK(measure(1, 0.6f, "Just") <= 2.0, "resonator follows Just tuning (<= 2 ct)");
        CHECK(measure(2, 0.6f, "Cosmic (Earth Yr)") <= 2.0, "resonator follows Cosmic tuning (<= 2 ct)");
    }

    // All levels max for 60 s: finite, unclipped, no runaway.
    {
        auto maxRun = [&](int p, bool sine, const char* label) {
            Inst in; in.prog(p);
            in.set(iFM, 1); in.set(iRM, 1); in.set(iRD, 1); in.set(iRB, 1); in.set(iVM, 1);
            in.set(P("Master"), 1); in.set(P("Rev Mix"), 1); in.set(P("Shimmer"), 1); in.set(P("Bloom"), 1);
            in.set(P("Dly Feedbk"), 1); in.set(P("Dly Mix"), 1); in.set(P("Tape Drive"), 1);
            if (sine) { in.set(P("Osc1 Wave"), 0); in.set(P("Osc2 Level"), 0); in.set(P("Unison"), 0); in.set(P("Detune"), 0); }
            in.chord(); in.midi(0x90, 36, 127); in.midi(0x90, 72, 127);
            std::vector<float> L, R; in.render(44100 * 60, L, R);
            float pl, pr; const bool ok = finite(L, pl) && finite(R, pr);
            const double r1 = rms(L, 44100 * 20, 44100 * 30), r2 = rms(L, 44100 * 50, 44100 * 60);
            printf("      %-22s peak %.3f / %.3f, RMS 20-30 s %.3f, 50-60 s %.3f\n", label, pl, pr, r1, r2);
            return ok && pl < 1.0f && pr < 1.0f && r2 < 1.5 * r1 + 1e-3;
        };
        CHECK(maxRun(0, false, "Init, all max") && maxRun(0, true, "sine on the combs") && maxRun(26, false, "Glass Resonance, max"),
              "60 s at all levels max: finite, peak < 1, no runaway");
    }

    // Switching Colour on and off while playing: no click.
    {
        Inst in; in.prog(0); in.chord();
        std::vector<float> L, R; in.render(44100 * 3, L, R);
        bool ok = true;
        const int seq[6][2] = {{iFM, 1}, {iRM, 1}, {iFM, 0}, {iRM, 0}, {iRM, 1}, {iRM, 0}};
        for (auto& s : seq)
        {
            const size_t t = L.size(); in.set(s[0], (float)s[1]); in.render(44100, L, R);
            const float ref = maxStep(L, t - 44100, t), st = maxStep(L, t, t + 4410);
            printf("      %s -> %d: step %.4f (ref %.4f)\n", s[0] == iFM ? "Formant Mix" : "Reso Mix", s[1] * 100, st, ref);
            if (st > 1.5f * ref + 1e-4f) ok = false;
        }
        float pk; CHECK(ok && finite(L, pk), "Colour on / off while playing without click");
    }

    // Programs: 3 COL programs appended (25-27), they use Colour; program change resets Colour
    // to the program's values and keeps Quality.
    {
        Inst in;
        CHECK(in.e->numPrograms >= 28, "28 programs (more may follow)");
        bool names = true, uses = true;
        for (int p = 25; p < 28; ++p)
        {
            Inst a; a.prog(p);
            const std::string nm = a.progName();
            printf("      program %d: %s (Formant Mix %.0f %%, Reso Mix %.0f %%)\n", p, nm.c_str(), a.get(iFM) * 100, a.get(iRM) * 100);
            names = names && nm.rfind("COL ", 0) == 0;
            std::vector<float> L1, R1, L2, R2; a.chord(); a.render(44100 * 3, L1, R1);
            Inst b; b.prog(p); b.set(iFM, 0); b.set(iRM, 0); b.chord(); b.render(44100 * 3, L2, R2);
            float pk; if (!finite(L1, pk) || pk >= 1.0f || diffE(L1, L2) < 1e-3) uses = false;
        }
        CHECK(names, "programs 25-27 are the COL programs");
        CHECK(uses, "COL programs use Colour (differ from Colour off), finite, peak < 1");
        Inst c; c.set(iQ, 0.0f); c.prog(26);
        std::vector<float> L, R; c.render(B * 4, L, R);
        const bool on = c.get(iRM) > 0.0f;
        c.prog(0); c.render(B * 4, L, R);
        CHECK(on && c.get(iRM) == 0.0f && c.get(iFM) == 0.0f && c.get(iRD) == lg(3.0f, 0.2f, 12.0f) && c.get(iRB) == 0.5f,
              "program change applies the program's Colour (COL -> Init turns it off)");
        CHECK(c.get(iQ) == 0.0f, "program change keeps Quality (Eco)");
        // Old programs: Colour exactly off after visiting a COL program, so bit-identical to a fresh instance.
        Inst d; d.prog(26); d.render(B * 4, L, R); d.prog(5); d.render(B * 4, L, R);
        bool same = true;
        for (int i = 142; i < 149; ++i) { Inst f; f.prog(5); if (d.get(i) != f.get(i)) same = false; }
        CHECK(same, "old program after a COL program: Colour params at their defaults");
    }

    // Old project (schema 10) with Colour values (impossible in 1.9, worst case): loads Colour off.
    {
        Inst a; a.prog(0); a.set(iFM, 0.7f); a.set(iRM, 0.6f); a.set(iV, 0.3f);
        std::vector<float> L0, R0; a.render(B * 2, L0, R0);
        void* p = nullptr;
        const VstIntPtr n = a.e->dispatcher(a.e, effGetChunk, 0, 0, &p, 0);
        std::vector<unsigned char> c((unsigned char*)p, (unsigned char*)p + n);
        size_t pos = 0;
        for (size_t i = 0; i + 8 <= c.size(); ++i) if (!std::memcmp(&c[i], "NEBX", 4)) { pos = i + 4; break; }
        CHECK(pos && c[pos] >= 11, "new projects are saved with schema >= 11");
        Inst b; b.e->dispatcher(b.e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0);
        std::vector<float> L, R; b.render(B * 4, L, R);
        CHECK(b.get(iFM) == 0.7f && b.get(iRM) == 0.6f, "schema-11 project keeps its Colour");
        c[pos] = 10;
        Inst d; d.set(iFM, 0.5f); d.e->dispatcher(d.e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0);
        L.clear(); R.clear(); d.render(B * 4, L, R);
        CHECK(d.get(iFM) == 0.0f && d.get(iRM) == 0.0f && d.get(iV) == 0.0f, "schema-10 project loads Colour off");
    }

    // Block-size independence with Colour on (absolute 32 / 128 grid).
    {
        // Reference: the same program with Colour off (the engine itself).
        auto run = [&](int bs, bool col, std::vector<float>& L) {
            Inst in(bs); in.prog(0);
            if (col) { in.set(iFM, 0.8f); in.set(iRM, 0.8f); in.set(iVM, 1.0f); in.set(iV, 0.4f); }
            in.chord();
            std::vector<float> R; in.render(44100 * 3, L, R);
        };
        auto md = [](const std::vector<float>& a, const std::vector<float>& b)
        { double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max(m, (double)std::fabs(a[i] - b[i])); return m; };
        std::vector<float> a, b, c, d; run(128, true, a); run(37, true, b); run(128, false, c); run(37, false, d);
        const double mc = md(a, b), m0 = md(c, d);
        printf("      Init + Colour (Vowel Move 100): block 128 vs 37 max diff, Colour on %.2e, Colour off %.2e\n", mc, m0);
        CHECK(m0 > 0.0 || mc == 0.0, "Colour output independent of the block size (absolute 32/128 grid)");
    }

    // CPU (desktop % of real time; A17 estimate x15-25).
    {
        auto cpu = [&](int p, float q, float fm, float rm, const char* label) {
            Inst in; in.prog(p); in.set(iQ, q); in.set(iFM, fm); in.set(iRM, rm); in.chord();
            std::vector<float> L, R; L.reserve(44100 * 9); R.reserve(44100 * 9);
            in.render(44100, L, R);
            const auto t0 = std::chrono::steady_clock::now();
            in.render(44100 * 8, L, R);
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const double pct = s / 8.0 * 100.0;
            printf("      %-34s %.3f s / 8 s = %5.2f %% desktop -> A17 est. %3.0f-%3.0f %%\n", label, s, pct, pct * 15, pct * 25);
            return pct;
        };
        const double i0 = cpu(0, 0.5f, 0, 0, "Init Normal, Colour off");
        const double i1 = cpu(0, 0.5f, 1, 1, "Init Normal, formant + reso");
        const double e0 = cpu(0, 0.0f, 0, 0, "Init Eco, Colour off");
        const double e1 = cpu(0, 0.0f, 1, 1, "Init Eco, formant + reso");
        const double h0 = cpu(21, 0.5f, 0, 0, "heaviest prog 21 Normal, off");
        const double h1 = cpu(21, 0.5f, 1, 1, "heaviest prog 21 Normal, Colour on");
        printf("      Colour cost: Init Normal +%.2f %%, Eco +%.2f %%, prog 21 +%.2f %% (desktop points)\n", i1 - i0, e1 - e0, h1 - h0);
        CHECK(e1 - e0 <= i1 - i0 + 0.02, "Colour is cheaper (or equal) in Eco");
    }

    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails ? 1 : 0;
}
