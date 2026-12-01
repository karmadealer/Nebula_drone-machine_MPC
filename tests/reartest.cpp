// Nebula 1.45 harness: binaural front / back (a pinna-like high-shelf cue while the drone is behind).
//
// Usage: reartest <nebula.dll> [<1.44 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/reartest.cpp
// Without the reference most checks cannot run (front / back are found where 1.45 differs from 1.44).
#include "nebharness.h"

static int progByName(const char* n)
{
    Inst a;
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == n) return p;
    printf("program %s not found\n", n); std::exit(2);
}

// A bright, dry saw drone (no delay / reverb / ensemble / evolution): the highs are easy to see.
static void bright(Inst& a)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), chN(2, 4)); a.set(P("Cutoff"), 1.0f); a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f);
    a.set(P("Ensemble"), 0.0f); a.set(P("Evo Depth"), 0.0f); a.set(P("Amp Attack"), 0.0f);
}

static double bandDb(const std::vector<float>& L, const std::vector<float>& R, size_t from, double lo, double hi)
{ return band(L, R, from, 4096, lo, hi); }

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "reartest <nebula.dll> [<1.44 reference dll> | -] [levels]");
    const bool levels = argc > 3 && !std::strcmp(argv[3], "levels");
    if (!g_ref) { printf("reartest needs the 1.44 reference DLL for most checks\n"); }

    // (1) 1.44 reference: Binaural Off, 3D Depth 0, and pan routes alone (no depth) = bit for bit.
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
        for (const char* pn : {"MOV Binaural Orbit", "MOV Headphone Flyby"})
        {
            Inst a, r(g_ref); a.prog(progByName(pn)); r.prog(progByName(pn));
            a.set(P("Binaural"), 0.0f); r.set(P("Binaural"), 0.0f); a.chord(); r.chord();
            a.set(P("FLYBY"), 1.0f); r.set(P("FLYBY"), 1.0f);
            cmp(a, r, 12, pn);
            Inst b, q(g_ref); b.prog(progByName(pn)); q.prog(progByName(pn));
            b.set(P("3D Depth"), 0.0f); q.set(P("3D Depth"), 0.0f); b.chord(); q.chord();
            b.set(P("FLYBY"), 1.0f); q.set(P("FLYBY"), 1.0f);
            cmp(b, q, 12, "3D Depth 0");
        }
        {
            Inst a, r(g_ref);
            for (Inst* x : {&a, &r})
            {
                x->prog(0); x->set(P("Binaural"), 1.0f); x->set(P("3D Depth"), 1.0f);
                x->set(P("Mod1 Src"), chN(1, 12)); x->set(P("Mod1 Dest"), chN(6, 27)); x->set(P("Mod1 Depth"), 1.0f);
                x->chord();
            }
            cmp(a, r, 10, "LFO 1 -> Pan, Binaural");
        }
        char msg[160]; std::snprintf(msg, sizeof msg, "Binaural Off, 3D Depth 0 and Pan routes alone: %d renders bit-identical to 1.44", runs);
        CHECK(same, msg);
    }

    // (2) A Gravity orbit (Grav Period 10 s, Gravity 100 %, 3D Depth 100 %): half of each orbit is behind.
    // In front the highs (6-12 kHz) equal 1.44's (within 0.3 dB: once the drone has been behind, the ear
    // filters keep a trace, so not bit for bit); behind they fall; the lows (< 1 kHz) stay.
    if (g_ref)
    {
        std::vector<float> L[2], R[2];
        for (int k = 0; k < 2; ++k)
        {
            Inst a(k ? g_ref : nullptr); bright(a);
            a.set(P("Gravity"), 1.0f); a.set(P("Grav Period"), logN(10.0f, 5.0f, 300.0f));
            a.set(P("Binaural"), 1.0f); a.set(P("3D Depth"), 1.0f);
            a.midi(0x90, 48, 100);
            a.render(44100 * 30, L[k], R[k]);
        }
        int front = 0, back = 0;
        double worst = 0, lows = 0;
        for (size_t w = 44100 * 2; w + 4096 <= L[0].size(); w += 4096)
        {
            const double hi = bandDb(L[0], R[0], w, 6000, 12000) - bandDb(L[1], R[1], w, 6000, 12000);
            const double lo = bandDb(L[0], R[0], w, 100, 1000) - bandDb(L[1], R[1], w, 100, 1000);
            if (hi > -0.3) ++front; else if (hi < -1.0) ++back;
            worst = std::min(worst, hi);
            lows = std::max(lows, std::fabs(lo));
        }
        const double share = (double)back / (double)(front + back);
        printf("      Gravity orbit: %.0f %% of the windows behind; there the highs down to %.1f dB, the lows within %.2f dB\n",
               100.0 * share, worst, lows);
        CHECK(share > 0.3 && share < 0.7, "about half of the orbit is behind the head (in front: the 1.44 highs)");
        CHECK(worst < -5.0 && lows < 1.0, "behind: the highs fall (>= 5 dB at the back), the lows stay (< 1 dB)");
        const float s0 = std::max(maxStep(L[0], 44100, L[0].size()), maxStep(R[0], 44100, R[0].size()));
        const float s1 = std::max(maxStep(L[1], 44100, L[1].size()), maxStep(R[1], 44100, R[1].size()));
        printf("      largest sample step %.4f (1.44: %.4f)\n", s0, s1);
        CHECK(s0 <= 1.05f * s1, "no click when the drone goes round (largest step <= 1.44's)");
    }

    // (3) A Flyby pass in 3D: up to the closest point = 1.44; flying away it goes behind (highs down).
    if (g_ref)
    {
        std::vector<float> L[2], R[2];
        for (int k = 0; k < 2; ++k)
        {
            Inst a(k ? g_ref : nullptr); bright(a);
            a.set(P("Fly Speed"), 0.5f); a.set(P("Fly Dist"), 0.2f);
            a.set(P("Binaural"), 1.0f); a.set(P("3D Depth"), 1.0f);
            a.midi(0x90, 48, 100); a.run(44100);
            a.set(P("FLYBY"), 1.0f);
            a.render(44100 * 25, L[k], R[k]);
        }
        size_t first = 0;
        for (size_t i = 0; i < L[0].size(); ++i) if (L[0][i] != L[1][i] || R[0][i] != R[1][i]) { first = i; break; }
        double worst = 0;
        for (size_t w = first; w + 4096 <= L[0].size(); w += 4096)
            worst = std::min(worst, bandDb(L[0], R[0], w, 6000, 12000) - bandDb(L[1], R[1], w, 6000, 12000));
        printf("      Flyby: 1.44 until %.2f s into the pass, then the highs down to %.1f dB\n", first / 44100.0, worst);
        CHECK(first > 44100 && worst < -2.5, "a Flyby goes behind after its closest point (before it: 1.44 bit for bit)");
    }

    // (4) Block sizes; extremes; programs; CPU.
    {
        std::vector<float> ref; float md = 0.0f;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(progByName("MOV Binaural Orbit")); a.set(P("Dream"), 0.0f); a.set(P("3D Depth"), 1.0f);
            a.set(P("Grav Period"), 0.0f); a.chord();
            std::vector<float> L, R; a.render(44100 * 8, L, R, bs);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); ++i) md = std::max(md, std::fabs(L[i] - ref[i]));
        }
        printf("      blocks 128 / 37 / 512 / random: max difference %.3g\n", md);
        CHECK(md == 0.0f, "blocks 128 / 37 / 512 / random bit-identical (orbit behind and in front)");
    }
    {
        Inst a; bright(a); a.set(P("Gravity"), 1.0f); a.set(P("Grav Period"), 0.0f); a.set(P("Binaural"), 1.0f); a.set(P("3D Depth"), 1.0f);
        a.set(P("Fly Speed"), 1.0f); a.set(P("Fly Source"), 0.0f);
        for (int n = 0; n < 8; ++n) a.midi(0x90, (unsigned char)(36 + 7 * n), 127);
        std::vector<float> L, R;
        for (int k = 0; k < 12; ++k) { a.set(P("FLYBY"), (k & 1) ? 0.0f : 1.0f); a.render(44100 * 5, L, R); }
        printf("      60 s orbit 5 s + a Flyby every 5 s, 8 notes: peak %.3f\n", std::max(peak(L), peak(R)));
        CHECK(finite(L) && finite(R) && peak(L) < 1.0f && peak(R) < 1.0f, "extremes: finite, below 0 dBFS");
    }
    {
        auto lvl = [&](int p) { Inst a; a.prog(p); a.chord(); std::vector<float> L, R; a.render(44100 * 20, L, R); return eDb(L, R, 44100 * 3, L.size()); };
        const double i0 = lvl(0);
        bool ok = true;
        for (const char* pn : {"MOV Binaural Orbit", "MOV Headphone Flyby"})
        {
            const double d = lvl(progByName(pn)) - i0;
            printf("      %-20s %+5.2f dB vs Init\n", pn, d);
            ok = ok && (levels || std::fabs(d) <= 2.0);
        }
        CHECK(ok, "the binaural programs stay within +-2 dB of Init (20 s)");
    }
    if (g_ref && !levels)
    {
        // Rendering only (an instance is created outside the timing: the built DLL finds Content/ and
        // loads the WAV textures when it opens, a copied reference DLL does not).
        const int prg = progByName("MOV Binaural Orbit");
        auto job = [](void* p) { ((Inst*)p)->run(44100 * 10); };
        double t0 = 1e9, t1 = 1e9;
        for (int k = 0; k < 3; ++k)
        {
            Inst a(g_ref), b(g_main);
            for (Inst* x : {&a, &b}) { x->prog(prg); x->set(P("Grav Period"), 0.0f); x->chord(); x->run(44100); }
            t0 = std::min(t0, secondsOf(job, &a)); t1 = std::min(t1, secondsOf(job, &b));
        }
        printf("      CPU MOV Binaural Orbit (fast orbit) 10 s: 1.44 %.3f s, 1.45 %.3f s (x%.3f)\n", t0, t1, t1 / t0);
        CHECK(t1 / t0 < 1.05, "the rear cue costs < 5 % of the plugin");
    }
    return finish();
}
