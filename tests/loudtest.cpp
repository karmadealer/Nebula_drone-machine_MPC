// loudtest.cpp - Nebula factory program loudness (1.51.0, night phase B).
//
// Renders every factory program the usual way of playing it: a C3 / G3 / E4 chord (velocity 100) held
// for `secs` seconds (default 30) with the transport running at 120 BPM, and measures
//   - integrated loudness (ITU-R BS.1770-4: K-weighting, 400 ms blocks with 75 % overlap, absolute gate
//     -70 LUFS, relative gate -10 LU) over [from, secs) (default from 8 s: the attack has settled);
//   - the short-term (3 s) maximum over the same window;
//   - sample peak and 4x oversampled true peak over the whole render, attack included.
// The program is rendered with its Master lowered by `off` dB (default 20) so that the output limiter
// (threshold 0.84 = -1.5 dBFS) and the final soft clip stay out of the way; the figures are then given
// back at the program's own Master (+off): loudness / peaks as they would be without limiting, so a peak
// above -1.5 dBFS means the limiter works on that program at its level.
//
// Build (from the SDK root):
//   zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/loudtest.cpp -o <tmp>/loudtest.exe
// Run:  loudtest <nebula.dll> [prog=a-b] [secs=30] [from=8] [off=20] [sr=44100] [pre=0]
// 1.78: pre=<s> renders that much silence before the chord (not measured), so the Master's own glide (from its
// default, then by -off dB) has settled before a struck sound's attack: use it for the one-shot programs.
// Output: one tab-separated line per program (number, name, Master dB, LUFS, ST max, SP dBFS, TP dBFS).
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#define _USE_MATH_DEFINES
#include "nebharness.h"
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct Biquad
{
    double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
    double run(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};

// BS.1770 K-weighting at any rate (the 48 kHz coefficients re-derived from their analog prototypes).
static void kWeight(double fs, Biquad& shelf, Biquad& hp)
{
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan(M_PI * f0 / fs), Vh = std::pow(10.0, G / 20.0), Vb = std::pow(Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0;
        shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
        shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan(M_PI * f0 / fs), a0 = 1.0 + K / Q + K * K;
        hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
        hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0;
    }
}

// Integrated (gated) loudness and short-term maximum of [from, end).
static void loudness(const std::vector<float>& L, const std::vector<float>& R, size_t from, double fs,
                     double& lufs, double& stMax)
{
    Biquad s[2], h[2];
    kWeight(fs, s[0], h[0]); kWeight(fs, s[1], h[1]);
    const size_t n = L.size() - from, hop = (size_t)(fs * 0.1);
    std::vector<double> e(n / hop + 1, 0.0);   // energy (sum of squares, both channels) per 100 ms
    for (size_t i = 0; i < n; ++i)
    {
        const double l = h[0].run(s[0].run(L[from + i])), r = h[1].run(s[1].run(R[from + i]));
        e[i / hop] += l * l + r * r;
    }
    const size_t nb = n / hop;   // whole 100 ms steps
    auto lk = [](double ms) { return ms > 0.0 ? -0.691 + 10.0 * std::log10(ms) : -200.0; };
    std::vector<double> blocks;   // 400 ms mean squares, 75 % overlap
    for (size_t k = 0; k + 4 <= nb; ++k)
        blocks.push_back((e[k] + e[k + 1] + e[k + 2] + e[k + 3]) / (4.0 * hop));
    stMax = -200.0;
    for (size_t k = 0; k + 30 <= nb; ++k)
    {
        double a = 0.0;
        for (size_t j = 0; j < 30; ++j) a += e[k + j];
        stMax = std::max(stMax, lk(a / (30.0 * hop)));
    }
    double sum = 0.0; int cnt = 0;
    for (double b : blocks) if (lk(b) > -70.0) { sum += b; ++cnt; }
    if (!cnt) { lufs = -200.0; return; }
    const double rel = lk(sum / cnt) - 10.0;
    sum = 0.0; cnt = 0;
    for (double b : blocks) if (lk(b) > -70.0 && lk(b) > rel) { sum += b; ++cnt; }
    lufs = cnt ? lk(sum / cnt) : -200.0;
}

// 4x oversampled peak (windowed-sinc interpolation, 32 taps per phase).
static double truePeak(const std::vector<float>& x)
{
    static const int T = 32, U = 4;
    static double c[U][T];
    static bool init = false;
    if (!init)
    {
        for (int p = 0; p < U; ++p)
            for (int k = 0; k < T; ++k)
            {
                const double t = (double)(k - T / 2 + 1) - (double)p / U;   // distance to the sample
                const double sinc = t == 0.0 ? 1.0 : std::sin(M_PI * t) / (M_PI * t);
                const double w = 0.42 + 0.5 * std::cos(M_PI * t / (T / 2)) + 0.08 * std::cos(2.0 * M_PI * t / (T / 2));
                c[p][k] = sinc * w;
            }
        init = true;
    }
    double m = 0.0;
    for (size_t i = T; i < x.size(); ++i)
        for (int p = 0; p < U; ++p)
        {
            double a = 0.0;
            for (int k = 0; k < T; ++k) a += c[p][k] * x[i - k];
            m = std::max(m, std::fabs(a));
        }
    return m;
}

static double db(double g) { return g > 0.0 ? 20.0 * std::log10(g) : -200.0; }

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: loudtest <nebula.dll> [prog=a-b] [secs=30] [from=8] [off=20] [sr=44100] [pre=0]\n"); return 2; }
    HMODULE h = LoadLibraryA(argv[1]);
    if (!h) { printf("cannot load %s\n", argv[1]); return 2; }
    g_main = (MainFn)GetProcAddress(h, "VSTPluginMain");
    int pa = 0, pb = 1 << 20; double secs = 30.0, from = 8.0, off = 20.0, pre = 0.0;
    for (int i = 2; i < argc; ++i)
    {
        if (!std::strncmp(argv[i], "prog=", 5)) { std::sscanf(argv[i] + 5, "%d-%d", &pa, &pb); if (!std::strchr(argv[i], '-')) pb = pa; }
        else if (!std::strncmp(argv[i], "secs=", 5)) secs = std::atof(argv[i] + 5);
        else if (!std::strncmp(argv[i], "from=", 5)) from = std::atof(argv[i] + 5);
        else if (!std::strncmp(argv[i], "off=", 4)) off = std::atof(argv[i] + 4);
        else if (!std::strncmp(argv[i], "sr=", 3)) SR = std::atof(argv[i] + 3);
        else if (!std::strncmp(argv[i], "pre=", 4)) pre = std::atof(argv[i] + 4);
    }
    Inst probe;
    pb = std::min(pb, probe.numPrograms() - 1);
    printf("#prog\tname\tmaster_dB\tLUFS\tST_max\tSP_dBFS\tTP_dBFS\n");
    for (int p = pa; p <= pb; ++p)
    {
        Inst in;
        in.prog(p);
        const double mN = in.get(0), mDb = -40.0 + 46.0 * mN;
        in.set(0, (float)std::max(0.0, mN - off / 46.0));
        const double applied = mDb - (-40.0 + 46.0 * in.get(0));
        in.playing = true;
        std::vector<float> L, R;
        if (pre > 0.0) { in.render((int)(pre * SR), L, R); L.clear(); R.clear(); }   // 1.78: the Master glide settles
        in.chord();
        in.render((int)(secs * SR), L, R);
        double lufs, st;
        loudness(L, R, (size_t)(from * SR), SR, lufs, st);
        const double sp = std::max(peak(L), peak(R)), tp = std::max(truePeak(L), truePeak(R));
        printf("%d\t%s\t%.1f\t%.2f\t%.2f\t%.2f\t%.2f\n", p, in.progName(p).c_str(), mDb, lufs + applied, st + applied,
               db(sp) + applied, db(tp) + applied);
        fflush(stdout);
    }
    return 0;
}
