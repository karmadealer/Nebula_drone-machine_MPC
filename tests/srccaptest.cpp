// Nebula 1.44 harness: Chaos (Lorenz), Walk and Vox LFO in CAPTURE / RECALL and in the project.
//
// Usage: srccaptest <nebula.dll> [<1.43 reference dll> | -]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/srccaptest.cpp
#include "nebharness.h"

static const int nSrc = 16, nDst = 64;   // 1.80: + Cos Key .. Rev Mode; 1.76: + Volume; 1.69: + Cos Lvl .. Cos Tone; 1.53: + Horizon; 1.55: + 14 (Cross FM .. Shm Mode); 1.57: + XY X / XY Y; 1.61: + Steps; 1.64: + Tide; 1.68: + POWER .. Distance
static const int kChaos = 8, kWalk = 9, kVlfo = 11, kPan = 6;

// A dry centred sine (no unison, drift, wow, ensemble, delay, reverb, evolution: nothing else moves
// the stereo image) and one source -> Pan at 100 %.
static void setup(Inst& a, int src)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), 0.0f); a.set(P("Osc1 Morph"), 0.0f); a.set(P("Osc2 Level"), 0.0f);
    a.set(P("Unison"), 0.0f); a.set(P("Sub Level"), 0.0f); a.set(P("Noise Level"), 0.0f);
    a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f); a.set(P("Evo Depth"), 0.0f); a.set(P("Ensemble"), 0.0f);
    a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f); a.set(P("Tape Drive"), 0.0f); a.set(P("LFO Depth"), 0.0f);
    a.set(P("Chaos Rate"), logN(1.0f, 0.01f, 5.0f)); a.set(P("Walk Rate"), logN(0.5f, 0.01f, 5.0f));
    a.set(P("VLFO Rate"), logN(0.3f, 0.02f, 10.0f));
    if (src > 0) { a.set(P("Mod1 Src"), chN(src, nSrc)); a.set(P("Mod1 Dest"), chN(kPan, nDst)); a.set(P("Mod1 Depth"), 1.0f); }
}

// Short-time balance (L - R) / (L + R) of the energies, -1 .. +1, in 0.1 s windows (linear: a dB ratio
// would blow up near a hard pan).
static std::vector<double> panTrace(const std::vector<float>& L, const std::vector<float>& R, size_t from)
{
    std::vector<double> t;
    for (size_t i = from; i + 4410 <= L.size(); i += 4410)
    {
        double l = 0, r = 0;
        for (size_t k = i; k < i + 4410; ++k) { l += (double)L[k] * L[k]; r += (double)R[k] * R[k]; }
        t.push_back((l - r) / (l + r + 1e-20));
    }
    return t;
}

// Largest difference between two balance traces, and the swing of the first.
static double traceDiff(const std::vector<double>& a, const std::vector<double>& b, double* swing = nullptr)
{
    double d = 0, lo = 1e9, hi = -1e9;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) { d = std::max(d, std::fabs(a[i] - b[i])); lo = std::min(lo, a[i]); hi = std::max(hi, a[i]); }
    if (swing) *swing = hi - lo;
    return d;
}

// CAPTURE after 3 s, 15 s (A), RECALL, 15 s (B): the pan traces of A and B from 9 s on (RECALL glides
// every destination over a ~1.5 s time constant: after 9 s what is left of it is < 0.3 %).
static double recallDiff(MainFn fn, int src, double* swing)
{
    Inst a(fn); setup(a, src); a.chord(); a.run(44100 * 3);
    a.set(P("CAPTURE"), 1.0f); a.run(B);
    std::vector<float> L0, R0, L1, R1;
    a.render(44100 * 15, L0, R0);
    a.set(P("RECALL"), 1.0f);
    a.render(44100 * 15, L1, R1);
    return traceDiff(panTrace(L0, R0, 44100 * 9), panTrace(L1, R1, 44100 * 9), swing);
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "srccaptest <nebula.dll> [<1.43 reference dll> | -]");
    const char* names[3] = {"Chaos", "Walk", "Vox LFO"};
    const int srcs[3] = {kChaos, kWalk, kVlfo};

    // (1) RECALL replays the captured moment of each source (pan traces equal after the recall glide).
    for (int k = 0; k < 3; ++k)
    {
        double sw = 0, swr = 0;
        const double d = recallDiff(g_main, srcs[k], &sw);
        char msg[160];
        if (g_ref)
        {
            const double dr = recallDiff(g_ref, srcs[k], &swr);
            printf("      %s -> Pan: balance swing %.2f; after RECALL the trace differs by %.4f (1.43: %.3f)\n", names[k], sw, d, dr);
        }
        else printf("      %s -> Pan: balance swing %.2f; after RECALL the trace differs by %.4f\n", names[k], sw, d);
        // What is left is the tail of RECALL's own glide (< 0.3 % of the jump after 9 s).
        std::snprintf(msg, sizeof msg, "RECALL replays %s exactly (balance within 1 %% of its swing over 6 s, swing > 0.3)", names[k]);
        CHECK(sw > 0.3 && d < 0.01 * sw, msg);
    }

    // (2) The project: the captured sources come back (RECALL after a reload), and the live ones go on.
    {
        Inst a; setup(a, kChaos); a.set(P("Mod2 Src"), chN(kWalk, nSrc)); a.set(P("Mod2 Dest"), chN(1, nDst));
        a.set(P("Mod2 Depth"), 0.6f);
        a.chord(); a.run(44100 * 3);
        a.set(P("CAPTURE"), 1.0f); a.run(B);
        std::vector<float> L0, R0; a.render(44100 * 15, L0, R0);
        auto c = a.chunk();
        std::vector<float> L1, R1; a.render(44100 * 15, L1, R1);           // the original goes on
        Inst b; b.load(c); b.chord();
        std::vector<float> L2, R2; b.render(44100 * 15, L2, R2);           // the reload goes on
        const double live = traceDiff(panTrace(L1, R1, 44100 * 9), panTrace(L2, R2, 44100 * 9));
        Inst d; d.load(c); d.chord(); d.run(44100);
        d.set(P("RECALL"), 1.0f);
        std::vector<float> L3, R3; d.render(44100 * 15, L3, R3);
        const double cap = traceDiff(panTrace(L0, R0, 44100 * 9), panTrace(L3, R3, 44100 * 9));
        printf("      project: live sources go on (balance within %.4f), reload + RECALL = the moment (within %.4f)\n", live, cap);
        CHECK(live < 0.01, "a project continues Chaos / Walk from where they were");
        CHECK(cap < 0.01, "a project keeps the captured Chaos / Walk (RECALL after a reload)");
    }

    // (3) 1.43: never captured = bit for bit; CAPTURE / RECALL without source routes = bit for bit;
    // a 1.43 project loads and recalls as in 1.43 (its capture has no sources: they keep running).
    if (g_ref)
    {
        bool same = true; int runs = 0;
        auto cmp = [&](Inst& a, Inst& r, int secs, const char* what)
        {
            std::vector<float> L0, R0, L1, R1;
            a.render(44100 * secs, L0, R0); r.render(44100 * secs, L1, R1);
            if (L0 != L1 || R0 != R1) { same = false; printf("      differs: %s\n", what); }
            ++runs;
        };
        for (int k = 0; k < 3; ++k)
        {
            Inst a, r(g_ref); setup(a, srcs[k]); setup(r, srcs[k]); a.chord(); r.chord();
            cmp(a, r, 6, names[k]);
        }
        {
            Inst a, r(g_ref); setup(a, 1); setup(r, 1); a.chord(); r.chord();   // LFO 1 -> Pan
            a.run(44100 * 2); r.run(44100 * 2);
            a.set(P("CAPTURE"), 1.0f); r.set(P("CAPTURE"), 1.0f);
            cmp(a, r, 3, "LFO 1 + CAPTURE");
            a.set(P("RECALL"), 1.0f); r.set(P("RECALL"), 1.0f);
            cmp(a, r, 4, "LFO 1 + RECALL");
        }
        char msg[160]; std::snprintf(msg, sizeof msg, "never captured / no source routes: %d renders bit-identical to 1.43", runs);
        CHECK(same, msg);
        bool old = true;
        for (int k = 0; k < 2; ++k)
        {
            Inst r(g_ref); setup(r, srcs[k]); r.chord(); r.run(44100 * 3);
            r.set(P("CAPTURE"), 1.0f); r.run(44100 * 2);
            auto c = r.chunk();
            Inst a, q(g_ref); a.load(c); q.load(c); a.chord(); q.chord();
            std::vector<float> L0, R0, L1, R1;
            a.render(44100 * 3, L0, R0); q.render(44100 * 3, L1, R1);
            a.set(P("RECALL"), 1.0f); q.set(P("RECALL"), 1.0f);
            a.render(44100 * 4, L0, R0); q.render(44100 * 4, L1, R1);
            if (L0 != L1 || R0 != R1) { old = false; printf("      1.43 project with %s differs\n", names[k]); }
        }
        CHECK(old, "a 1.43 project (Chaos / Walk routed, a capture) loads and recalls bit for bit as in 1.43");
    }

    // (4) Corrupt source blocks are ignored (a project with impossible values loads, stays finite).
    {
        Inst a; setup(a, kChaos); a.chord(); a.run(44100);
        a.set(P("CAPTURE"), 1.0f); a.run(B);
        auto c = a.chunk();
        // The source block is the last 2 + 2 x 44 bytes of the extra state, at the very end of the chunk.
        const size_t n = c.size();
        double bad = 1.0e300; std::memcpy(&c[n - 89 - 44], &bad, 8);   // live x
        Inst b; b.load(c); b.chord();
        std::vector<float> L, R; b.render(44100 * 10, L, R);
        CHECK(finite(L) && finite(R) && peak(L) < 1.0f, "a corrupt source block is ignored (finite, unclipped)");
    }
    return finish();
}
