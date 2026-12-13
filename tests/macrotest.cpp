// Nebula 1.38 harness: Macro 1-4, three routes each (Mac<n> Dest / Amt A-C) to any mod destination.
//
// Usage: macrotest <nebula.dll> [<1.37 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/macrotest.cpp
#include "nebharness.h"

static int progByName(const char* n)
{
    Inst a;
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == n) return p;
    printf("program %s not found\n", n); std::exit(2);
}

static const int nDst = 64;   // 1.80: + Cos Key .. Rev Mode; 1.76: + Volume; 1.53: + Horizon; 1.55: + 14 (Cross FM .. Shm Mode); 1.68: + 8 (POWER .. Distance); 1.69: + 7 (Cos Lvl .. Cos Tone)
static int M(int m) { return P(("Macro " + std::to_string(m)).c_str()); }
static int D(int m, char r) { return P(("Mac" + std::to_string(m) + " Dest " + r).c_str()); }
static int A(int m, char r) { return P(("Mac" + std::to_string(m) + " Amt " + r).c_str()); }

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "macrotest <nebula.dll> [<1.37 reference dll> | -] [levels]");
    const bool levels = argc > 3 && !std::strcmp(argv[3], "levels");
    const int iShape = P("VLFO Shape");

    // (1) Parameters.
    {
        bool ok = true;
        for (int m = 1; m <= 4; ++m) ok = ok && M(m) == iShape + m;
        int i = iShape + 5;
        for (int m = 1; m <= 4; ++m)
            for (char r : {'A', 'B', 'C'}) { ok = ok && D(m, r) == i && A(m, r) == i + 1; i += 2; }
        CHECK(ok && numParams() >= iShape + 29, "Macro 1-4 and Mac1-4 Dest / Amt A-C appended after VLFO Shape");
        Inst a;
        CHECK(a.text(M(1)) == "0 %" && a.text(D(2, 'B')) == "Off" && a.text(A(4, 'C')) == "0 %", "defaults: Macro 0 %, routes Off / 0 %");
        a.set(D(1, 'A'), chN(25, nDst));
        CHECK(a.text(D(1, 'A')) == "Strum", "a macro reaches every destination (Off ... Strum)");
    }

    // (2) 1.37 reference: defaults bit-identical; macro routes at Macro 0 change nothing.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 21, 47, 125, 129})
            for (int k = 0; k < 2; ++k)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                if (k) for (int m = 1; m <= 4; ++m) { a.set(D(m, 'A'), chN(3 + m, nDst)); a.set(A(m, 'A'), 1.0f); }
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 4, L0, R0); r.render(44100 * 4, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, k ? "routes at Macro 0" : "default"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "%d renders: defaults and routes at Macro 0 bit-identical to 1.37", runs);
        CHECK(same, msg);
    }

    // (3) A macro moves its three destinations together; depth and sign count.
    {
        auto bright = [&](float mac, float amt, bool three)
        {
            Inst a; a.prog(0);
            a.set(D(1, 'A'), chN(3, nDst)); a.set(A(1, 'A'), amt);   // Cutoff
            if (three) { a.set(D(1, 'B'), chN(4, nDst)); a.set(A(1, 'B'), 1.0f); a.set(D(1, 'C'), chN(7, nDst)); a.set(A(1, 'C'), 0.0f); }
            a.set(M(1), mac);
            a.chord();
            std::vector<float> L, R; a.render(44100 * 3, L, R);
            return band(L, R, 44100 * 2, 8192, 2000.0, 8000.0) - band(L, R, 44100 * 2, 8192, 100.0, 600.0);
        };
        const double b0 = bright(0.0f, 1.0f, false), bUp = bright(1.0f, 0.8f, false), bDn = bright(1.0f, 0.2f, false), bHalf = bright(0.5f, 0.8f, false);
        printf("      highs - lows (dB): Macro 0 %.1f, Macro 100 +60 %% %.1f, Macro 50 +60 %% %.1f, Macro 100 -60 %% %.1f\n", b0, bUp, bHalf, bDn);
        CHECK(bUp > bHalf + 1.0 && bHalf > b0 + 2.0 && bDn < b0 - 2.0, "Macro -> Cutoff: brighter with the knob, darker with a negative depth");
        const double b3 = bright(1.0f, 0.8f, true);
        printf("      with Reso and Width routes too: %.1f\n", b3);
        CHECK(std::fabs(b3 - bUp) > 0.2, "the other routes of the same macro act at once");
    }
    // A macro opens stages at 0 (Grain Mix, Fmt Mix) and moves a 1.36 destination.
    {
        double d[2];
        for (int k = 0; k < 2; ++k)
        {
            std::vector<float> L[2], R[2];
            for (int on = 0; on < 2; ++on)
            {
                Inst a; a.prog(0);
                a.set(D(2, 'A'), chN(k ? 19 : 11, nDst)); a.set(A(2, 'A'), 1.0f);   // Fmt Mix / Grain Mix
                a.set(M(2), on ? 1.0f : 0.0f);
                a.chord(); a.render(44100 * 3, L[on], R[on]);
            }
            double s = 0; for (size_t i = 44100; i < L[0].size(); ++i) s += std::fabs(L[0][i] - L[1][i]);
            d[k] = s / (L[0].size() - 44100);
        }
        printf("      Macro 2 at 100 %%: Grain Mix route mean |diff| %.3g, Fmt Mix route %.3g\n", d[0], d[1]);
        CHECK(d[0] > 1e-3 && d[1] > 1e-3, "a macro opens Grain and Colour from 0 (stage runs while routed)");
    }
    // No click when a macro jumps 0 -> 100 % (routes slewed like the matrix).
    {
        Inst a; a.prog(0);
        a.set(D(1, 'A'), chN(3, nDst)); a.set(A(1, 'A'), 1.0f); a.set(D(1, 'B'), chN(6, nDst)); a.set(A(1, 'B'), 1.0f);
        a.chord();
        std::vector<float> L, R; a.render(44100 * 2, L, R);
        const float s0 = maxStep(L, 44100, L.size());
        a.set(M(1), 1.0f); a.render(44100, L, R);
        const float s1 = maxStep(L, 44100 * 2 - 10, L.size());
        printf("      max sample step: before %.4f, at the jump %.4f\n", s0, s1);
        CHECK(s1 < 3.0f * s0 + 0.002f, "no click when a macro jumps");
    }

    // (4) Block sizes, project, program, extremes.
    {
        std::vector<float> ref; float md = 0.0f;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(progByName("MAC Storm Front"));
            for (int m = 1; m <= 4; ++m) a.set(M(m), 0.7f);
            a.chord();
            std::vector<float> L, R; a.render(44100 * 4, L, R, bs);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); ++i) md = std::max(md, std::fabs(L[i] - ref[i]));
        }
        printf("      blocks 128 / 37 / 512 / random: max difference %.3g\n", md);
        CHECK(md == 0.0f, "blocks 128 / 37 / 512 / random bit-identical (four macros on)");
    }
    {
        Inst a; a.prog(progByName("MAC Dawn Ritual")); a.set(M(3), 0.4f); a.run(B);
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        // 1.48: a macro's value names its route A ("Texture 40 %").
        CHECK(b.text(M(3)) == "Texture 40 %" && b.text(D(1, 'A')) == "Cutoff" && b.text(A(1, 'A')) == a.text(A(1, 'A')),
              "a project keeps macro values and routes");
        b.prog(0);
        CHECK(b.text(M(3)) == "Layer 0 %" && b.text(D(1, 'A')) == "Cutoff",   // 1.48: Start Here has its macros
              "a program change sets the program's macros (factory: 0 %, its routes)");
    }
    {
        Inst a; a.prog(0);
        for (int m = 1; m <= 4; ++m)
        {
            a.set(M(m), 1.0f);
            int k = 0;
            for (char r : {'A', 'B', 'C'}) { a.set(D(m, r), chN(1 + ((m * 7 + k * 5) % 25), nDst)); a.set(A(m, r), (k & 1) ? 0.0f : 1.0f); ++k; }
        }
        for (int n = 0; n < 8; ++n) a.midi(0x90, (unsigned char)(36 + 7 * n), 127);
        std::vector<float> L, R; a.render(44100 * 60, L, R);
        printf("      60 s, 12 macro routes at +-100 %%, 8 notes: peak %.3f\n", peak(L));
        CHECK(finite(L) && finite(R) && peak(L) < 1.0f && peak(R) < 1.0f, "extremes: finite, below 0 dBFS");
    }

    // (5) Programs at Macro 0 level-matched; every macro of them changes the sound.
    {
        auto run = [&](int p, int mac) { Inst a; a.prog(p); if (mac) a.set(M(mac), 1.0f); a.chord(); std::vector<float> L, R; a.render(44100 * 6, L, R); return L; };
        const std::vector<float> i0 = run(0, 0);
        bool ok = true;
        for (const char* pn : {"MAC Init", "MAC Dawn Ritual", "MAC Storm Front"})
        {
            const int p = progByName(pn);
            const std::vector<float> l0 = run(p, 0);
            std::vector<float> dummy;
            const double d = eDb(l0, l0, 44100 * 3, l0.size()) - eDb(i0, i0, 44100 * 3, i0.size());
            int moved = 0;
            for (int m = 1; m <= 4; ++m)
            {
                const std::vector<float> lm = run(p, m);
                double s = 0; for (size_t i = 44100 * 2; i < lm.size(); ++i) s += std::fabs(lm[i] - l0[i]);
                if (s / (lm.size() - 88200) > 1e-4 && finite(lm) && peak(lm) < 1.0f) ++moved;
            }
            printf("      %3d %-18s %+5.2f dB at Macro 0, %d of 4 macros change the sound\n", p, pn, d, moved);
            // 1.51: the bank is matched by BS.1770 loudness (tests/loudtest.cpp); this is unweighted RMS of L over
            // 3-6 s, where bright MAC Storm Front reads -2.5 dB at the same LUFS as Init: +-3 dB (was +-2).
            ok = ok && moved == 4 && (levels || std::fabs(d) <= 3.0);
        }
        CHECK(ok, "1.38 programs: level-matched at Macro 0, every macro audible, finite, unclipped");
    }
    return finish();
}
