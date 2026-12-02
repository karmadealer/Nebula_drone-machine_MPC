// Nebula 1.41 harness: binaural space (Binaural / 3D Depth): the movement pans as 3D azimuths.
//
// Usage: bintest <nebula.dll> [<1.40 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/bintest.cpp
#include "nebharness.h"

static int progByName(const char* n)
{
    Inst a;
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == n) return p;
    printf("program %s not found\n", n); std::exit(2);
}

// Dry saw drone panned by the mod wheel (Wheel Dest 1 = Pan at Amt a, CC1 = 127): a fixed azimuth.
static void panned(Inst& a, float amt, bool bin, float depth = 0.7f)
{
    a.prog(0);
    a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f); a.set(P("Ensemble"), 0.0f); a.set(P("Spread"), 0.0f);
    a.set(P("Wheel Dest 1"), chN(6, 41)); a.set(P("Wheel Amt 1"), 0.5f + 0.5f * amt);
    a.set(P("Binaural"), bin ? 1.0f : 0.0f); a.set(P("3D Depth"), depth);
    a.midi(0xB0, 1, 127);
}

// Lag (samples, -40..40) of the best cross-correlation of R against L; positive = L later.
static int lag(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t n)
{
    int best = 0; double bv = -1e30;
    for (int d = -40; d <= 40; ++d)
    {
        double s = 0;
        for (size_t i = from; i < from + n; ++i) s += (double)R[i] * L[i + d];
        if (s > bv) { bv = s; best = d; }
    }
    return best;
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "bintest <nebula.dll> [<1.40 reference dll> | -] [levels]");
    const bool levels = argc > 3 && !std::strcmp(argv[3], "levels");
    const int iOn = P("Binaural"), iDep = P("3D Depth");

    // (1) Parameters.
    {
        CHECK(iOn == P("Loop Grain") + 1 && iDep == iOn + 1, "Binaural / 3D Depth appended after Loop Grain");
        Inst a;
        CHECK(a.text(iOn) == "Off" && a.text(iDep) == "70 %", "defaults Off, 70 %");
    }

    // (2) 1.40 reference: Off bit-identical (3D Depth moved), with Gravity and Flyby moving.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 19, 20, 47, 129})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.set(iDep, 0.2f);
                a.playing = r.playing = play != 0;
                a.chord(); r.chord();
                a.set(P("FLYBY"), 1.0f); r.set(P("FLYBY"), 1.0f);
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 5, L0, R0); r.render(44100 * 5, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "Binaural Off: %d renders x 5 s bit-identical to 1.40", runs);
        CHECK(same, msg);
    }

    // (3) Centre = transparent; a source on the right reaches the left ear later and darker.
    {
        std::vector<float> L[2], R[2];
        for (int k = 0; k < 2; ++k) { Inst a; panned(a, 0.0f, k != 0); a.chord(); a.render(44100 * 3, L[k], R[k]); }
        float md = 0; for (size_t i = 0; i < L[0].size(); ++i) md = std::max(md, std::max(std::fabs(L[0][i] - L[1][i]), std::fabs(R[0][i] - R[1][i])));
        printf("      centred, Binaural On vs Off: max difference %.2g\n", md);
        CHECK(md < 1e-4f, "a centred drone sounds the same with Binaural On (no colouring at 0 degrees; float rounding only)");
    }
    {
        Inst a; panned(a, 1.0f, true, 1.0f);
        a.chord();
        std::vector<float> L, R; a.render(44100 * 3, L, R);
        const int lg = lag(L, R, 44100 * 2, 8192);
        const double hiL = band(L, L, 44100 * 2, 8192, 4000, 12000), hiR = band(R, R, 44100 * 2, 8192, 4000, 12000);
        const double loL = band(L, L, 44100 * 2, 8192, 100, 500), loR = band(R, R, 44100 * 2, 8192, 100, 500);
        printf("      right (90 deg, Depth 100 %%): left ear %d samples later; highs L-R %.1f dB, lows L-R %.1f dB\n", lg, hiL - hiR, loL - loR);
        CHECK(lg >= 20 && lg <= 34, "interaural time difference ~0.5-0.75 ms at the side (Woodworth)");
        CHECK(hiL - hiR < -8.0 && loL - loR > -4.0, "head shadow: the far ear loses its highs, keeps its lows");
        Inst b; panned(b, 1.0f, true, 0.3f); b.chord();
        std::vector<float> L2, R2; b.render(44100 * 3, L2, R2);
        const int lg2 = lag(L2, R2, 44100 * 2, 8192);
        printf("      3D Depth 30 %%: %d samples\n", lg2);
        CHECK(lg2 >= 5 && lg2 < lg, "3D Depth scales the cues");
    }
    // Gravity / Flyby move through the 3D field without clicks.
    {
        Inst a; a.prog(progByName("MOV Headphone Flyby")); a.chord();
        std::vector<float> L, R; a.render(44100 * 2, L, R);
        a.set(P("FLYBY"), 1.0f);
        a.render(44100 * 8, L, R);
        const float st = std::max(maxStep(L, 44100 * 2, L.size()), maxStep(R, 44100 * 2, R.size()));
        const float st0 = std::max(maxStep(L, 22050, 44100 * 2), maxStep(R, 22050, 44100 * 2));
        printf("      Flyby pass in 3D: max step %.4f (before %.4f), peak %.3f\n", st, st0, peak(L));
        CHECK(finite(L) && peak(L) < 1.0f && st < 3.0f * st0 + 0.003f, "a Flyby pass and Gravity move smoothly in 3D");
    }

    // (4) Blocks, extremes, CPU.
    {
        std::vector<float> ref; float md = 0.0f;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(progByName("MOV Binaural Orbit")); a.set(P("Dream"), 0.0f); a.chord();
            std::vector<float> L, R; a.render(44100 * 5, L, R, bs);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); ++i) md = std::max(md, std::fabs(L[i] - ref[i]));
        }
        printf("      blocks 128 / 37 / 512 / random: max difference %.3g\n", md);
        CHECK(md == 0.0f, "blocks 128 / 37 / 512 / random bit-identical (Binaural, Gravity)");
    }
    {
        Inst a; a.prog(0); a.set(iOn, 1.0f); a.set(iDep, 1.0f); a.set(P("Gravity"), 1.0f); a.set(P("Grav Period"), 0.0f);
        a.set(P("Mod1 Src"), chN(4, 12)); a.set(P("Mod1 Dest"), chN(6, 41)); a.set(P("Mod1 Depth"), 1.0f); a.set(P("LFO4 Rate"), 1.0f);
        for (int n = 0; n < 8; ++n) a.midi(0x90, (unsigned char)(36 + 7 * n), 127);
        std::vector<float> L, R;
        for (int k = 0; k < 6; ++k) { a.set(P("FLYBY"), (k & 1) ? 0.0f : 1.0f); a.render(44100 * 10, L, R); }
        printf("      60 s, pan swinging at 5 Hz + Gravity + Flybys, Depth 100 %%, 8 notes: peak %.3f\n", peak(L));
        CHECK(finite(L) && finite(R) && peak(L) < 1.0f && peak(R) < 1.0f, "extremes: finite, below 0 dBFS");
    }
    {
        struct Ctx { MainFn f; bool on; };
        auto job = [](void* p) { Ctx* c = (Ctx*)p; Inst a(c->f); a.prog(0); a.set(P("Gravity"), 0.6f); if (c->on) a.set(P("Binaural"), 1.0f); a.chord(); a.run(44100 * 8); };
        Ctx c0{g_main, false}, c1{g_main, true};
        double t0 = 1e9, t1 = 1e9;
        for (int k = 0; k < 3; ++k) { t0 = std::min(t0, secondsOf(job, &c0)); t1 = std::min(t1, secondsOf(job, &c1)); }
        printf("      CPU (8 s render incl. harness): Off %.3f s, Binaural %.3f s (x%.3f)\n", t0, t1, t1 / t0);
        CHECK(t1 / t0 < 1.10, "Binaural costs < 10 % of the plugin");
    }

    // (5) Programs.
    {
        auto lvl = [&](int p) { Inst a; a.prog(p); a.chord(); std::vector<float> L, R; a.render(44100 * 8, L, R); return std::make_pair(eDb(L, R, 44100 * 3, L.size()), finite(L) && peak(L) < 1.0f); };
        const double i0 = lvl(0).first;
        bool ok = true;
        for (const char* pn : {"MOV Binaural Orbit", "MOV Headphone Flyby"})
        {
            const int p = progByName(pn);
            auto r = lvl(p);
            const double d = r.first - i0;
            printf("      %3d %-20s %+5.2f dB%s\n", p, pn, d, r.second ? "" : "  (not finite / clipped)");
            ok = ok && r.second && (levels || std::fabs(d) <= 2.0);
        }
        CHECK(ok, "1.41 programs: finite, unclipped, within +-2 dB of Init");
    }
    return finish();
}
