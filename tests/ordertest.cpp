// ordertest.cpp - Nebula 1.48 checks: the program list in sound families, the four macros of every
// program, the macro value texts, and 1.47 projects (old program numbers) loading as before.
//
//   ordertest.exe <new.dll> [<1.47 reference dll>|-] [levels]
//
// 1. List: 209 programs (201 until 1.80, 148 until 1.53, 156 until 1.61, 162 until 1.62, 168 until 1.67, 180 until 1.69, 188 in 1.70, 191 until 1.77), program 0 "Start Here", names <= 24 characters and unique, each family
//    (the name's first word) in one run, the core families (NEB DRM COS MEL FRZ ABY MOV EXP) right
//    after Start Here, every other family opened by its "<FAM> Init".
// 2. Macros: every program sets Macro 1-4 to 0 and routes A of all four (Dest != Off, Amt != 0).
// 3. Texts: Macro 1 of Start Here reads "Bright 0 %", then "Bright 40 %" at 40 %; Macro 2 "Shine";
//    MAC Init's Macro 2 "Dark" (a negative Cutoff route); a macro without route A reads "40 %".
// 4. Every program, 3-note chord, 2-6 s: each macro at 100 % alone changes the sound (difference
//    >= -32 dB re the program, the "audible" floor), all four at 100 % stay finite, <= 0 dBFS and
//    no runaway (<= +8 dB over the program; 1.48: loudest +6.8 dB, COL Cosmic Choir: brighter, more
//    shimmer, wider and a vowel move at once; 1.78: the struck NOR sounds against their strike, 0-1 s). "levels" prints the table (+ level change per macro).
// 5. With the 1.47 DLL: a 1.47 project (program p, Morph Target t, Morph 50 %) loads in 1.48 as the
//    same program (by name), Morph Target = the same program, and renders bit for bit as in 1.47
//    (8 projects, renamed and moved programs); saved again before any audio, it still loads right
//    (no double mapping); a 1.48 project keeps its program and target.
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/ordertest.cpp
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "nebharness.h"
#include "progmap.h"

static int idx(Inst& in, int i, int n) { return (int)std::lround(in.get(i) * (float)(n - 1)); }

static std::string fam(const std::string& name)
{
    if (name == "Start Here") return "START";
    const size_t s = name.find(' ');
    return s == std::string::npos ? name : name.substr(0, s);
}

static void play(Inst& in, std::vector<float>& L, std::vector<float>& R, int sec = 6)
{
    in.chord();
    in.render((int)(SR * sec), L, R);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: ordertest <new.dll> [<1.47 dll>|-] [levels]\n"); return 2; }
    g_main = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    if (argc > 2 && std::strcmp(argv[2], "-") != 0)
        g_ref = (MainFn)GetProcAddress(LoadLibraryA(argv[2]), "VSTPluginMain");
    const bool levels = argc > 3 && !std::strcmp(argv[3], "levels");
    if (!g_main) { printf("cannot load %s\n", argv[1]); return 2; }

    // ---- 1. the list ----------------------------------------------------------------------
    Inst probe;
    const int np = probe.numPrograms();
    std::vector<std::string> names;
    for (int p = 0; p < np; ++p) names.push_back(probe.progName(p));
    CHECK(np == 209, "209 programs (1.54: + 8 BHL; 1.62: + 6 CSM; 1.63: + 6 TOUR; 1.68: + 12 DST; 1.70: + 8 SKY; 1.71: + 3 DST; 1.78: + 10 NOR; 1.81: + 8 ORB)");
    CHECK(np > 0 && names[0] == "Start Here", "program 0 is Start Here");
    {
        bool len = true, uniq = true;
        for (int p = 0; p < np; ++p)
        {
            len = len && !names[(size_t)p].empty() && names[(size_t)p].size() <= 24;
            for (int q = 0; q < p; ++q) uniq = uniq && names[(size_t)q] != names[(size_t)p];
        }
        CHECK(len, "names 1-24 characters");
        CHECK(uniq, "names unique");
    }
    {
        const char* core[] = {"NEB", "DRM", "COS", "MEL", "FRZ", "ABY", "MOV", "EXP"};
        auto isCore = [&](const std::string& f) { for (const char* c : core) if (f == c) return true; return false; };
        std::vector<std::string> seen;
        bool runs = true, inits = true, coreFirst = true, pastCore = false;
        for (int p = 0; p < np; ++p)
        {
            const std::string f = fam(names[(size_t)p]);
            const bool start = p == 0 || fam(names[(size_t)p - 1]) != f;
            if (!start) continue;
            for (const auto& s : seen) if (s == f) { runs = false; printf("      family %s split (program %d)\n", f.c_str(), p); }
            seen.push_back(f);
            if (p == 0) continue;
            if (isCore(f)) { if (pastCore) { coreFirst = false; printf("      core family %s after the engine families\n", f.c_str()); } }
            else
            {
                pastCore = true;
                if (f != "TOUR" && f != "DST" && f != "SKY" && f != "NOR" && f != "ORB" && names[(size_t)p] != f + " Init")   // 1.63: TOUR (guided tours), 1.68: DST, 1.70: SKY, 1.78: NOR, 1.81: ORB have no Init
                { inits = false; printf("      family %s opens with %s\n", f.c_str(), names[(size_t)p].c_str()); }
            }
        }
        CHECK(runs, "every family in one run");
        CHECK(coreFirst, "core families (Start Here is their Init) before the engine families");
        CHECK(inits, "every engine family opens with its Init (TOUR, DST, SKY, NOR, ORB: none)");
        printf("      %d families\n", (int)seen.size());
    }

    // ---- 2. macros in every program -----------------------------------------------------------
    const int kM1 = P("Macro 1"), kD1 = P("Mac1 Dest A");
    {
        int bad = 0;
        for (int p = 0; p < np; ++p)
        {
            probe.prog(p);
            for (int m = 0; m < 4; ++m)
            {
                const bool ok = probe.get(kM1 + m) == 0.0f && idx(probe, kD1 + 6 * m, 64) != 0
                                && std::fabs(probe.get(kD1 + 6 * m + 1) - 0.5f) > 1e-4f;
                if (!ok) { if (bad < 8) printf("      %s: Macro %d not routed\n", names[(size_t)p].c_str(), m + 1); ++bad; }
            }
        }
        CHECK(bad == 0, "every program: Macro 1-4 at 0 with route A (Dest and Amt)");
    }

    // ---- 3. texts ---------------------------------------------------------------------------
    {
        Inst in; in.prog(0);
        const std::string t0 = in.text(kM1);
        in.set(kM1, 0.4f);
        const std::string t1 = in.text(kM1), t2 = in.text(kM1 + 1);
        printf("      Start Here: Macro 1 \"%s\" -> \"%s\", Macro 2 \"%s\"\n", t0.c_str(), t1.c_str(), t2.c_str());
        CHECK(t0 == "Bright 0 %" && t1 == "Bright 40 %", "Macro 1 of Start Here reads Bright 0 % / 40 %");
        CHECK(t2 == "Shine 0 %", "Macro 2 reads Shine");
        const int mi = nebProgByName(in.e, "MAC Init");
        in.prog(mi);
        const std::string t3 = in.text(kM1 + 1);
        CHECK(mi >= 0 && t3 == "Dark 0 %", "MAC Init: Macro 2 (Cutoff -50 %) reads Dark");
        in.set(kD1, 0.0f); in.set(kM1, 0.4f);
        const std::string t4 = in.text(kM1);
        printf("      MAC Init, Dest A Off: Macro 1 \"%s\"\n", t4.c_str());
        CHECK(t4 == "40 %", "a macro without route A reads its plain value");
    }

    // ---- 4. every macro audible, all four safe -----------------------------------------------
    {
        int quiet = 0, unsafe = 0;
        double worst = -99.0;
        const size_t a = (size_t)(2 * SR), b = (size_t)(6 * SR);
        // ORDER_ONLY=<program name>: this part on one program only (a quick look while tuning).
        const char* only = std::getenv("ORDER_ONLY");
        if (levels) printf("      %-22s %7s %7s %7s %7s %7s %7s   level M1..M4 (dB)\n", "program", "M1 dB", "M2 dB", "M3 dB", "M4 dB", "all dB", "peak");
        for (int p = 0; p < np; ++p)
        {
            if (only && names[(size_t)p] != only) continue;
            std::vector<float> L0, R0;
            { Inst in; in.prog(p); play(in, L0, R0); }
            const double e0 = eDb(L0, R0, a, b);
            double d[4], lv[4];
            for (int m = 0; m < 4; ++m)
            {
                Inst in; in.prog(p); in.set(kM1 + m, 1.0f);
                std::vector<float> L, R; play(in, L, R);
                std::vector<float> dl(L.size()), dr(R.size());
                for (size_t i = 0; i < L.size(); ++i) { dl[i] = L[i] - L0[i]; dr[i] = R[i] - R0[i]; }
                d[m] = eDb(dl, dr, a, b) - e0;
                lv[m] = eDb(L, R, a, b) - e0;
                if (d[m] < -32.0) { if (quiet < 12) printf("      %s: Macro %d only %.1f dB\n", names[(size_t)p].c_str(), m + 1, d[m]); ++quiet; }
            }
            Inst in; in.prog(p);
            for (int m = 0; m < 4; ++m) in.set(kM1 + m, 1.0f);
            std::vector<float> L, R; play(in, L, R);
            // 1.78: the struck NOR sounds die away by design and Swell makes them sustain: their reference is the
            // strike (0-1 s), not the decayed 2-6 s.
            const std::string& pn = names[(size_t)p];
            const bool struck = pn == "NOR Glass Chimes" || pn == "NOR Far Bells" || pn == "NOR Night Keys";
            const double eAll = eDb(L, R, a, b) - (struck ? eDb(L0, R0, 0, (size_t)SR) : e0);
            const float pk = std::max(peak(L), peak(R));
            const bool safe = finite(L) && finite(R) && pk <= 1.0f && eAll <= 8.0;
            worst = std::max(worst, eAll);
            if (!safe) { printf("      %s: all macros %+.1f dB, peak %.2f\n", names[(size_t)p].c_str(), eAll, pk); ++unsafe; }
            if (levels)
                printf("      %-22s %7.1f %7.1f %7.1f %7.1f %+7.1f %7.2f   %+5.1f %+5.1f %+5.1f %+5.1f\n", names[(size_t)p].c_str(),
                       d[0], d[1], d[2], d[3], eAll, pk, lv[0], lv[1], lv[2], lv[3]);
        }
        CHECK(quiet == 0, "every macro of every program changes the sound (>= -32 dB difference)");
        printf("      loudest rise with all four macros at 100 %%: %+.1f dB\n", worst);
        CHECK(unsafe == 0, "all four macros at 100 %: finite, <= 0 dBFS, no runaway (<= +8 dB), every program");
    }

    // ---- 5. 1.47 projects ---------------------------------------------------------------------
    const int kTgt = P("Morph Target"), kMorph = P("Morph");
    if (g_ref)
    {
        const int cases[8][2] = {{0, 0}, {1, 25}, {4, 133}, {21, 147}, {113, 2}, {147, 113}, {59, 143}, {140, 3}};
        int badProg = 0, badTgt = 0, badSound = 0, badResave = 0;
        for (const auto& c : cases)
        {
            std::vector<unsigned char> old;
            { Inst r(g_ref); r.prog(c[0]); r.set(kTgt, (float)c[1] / 147.0f); r.set(kMorph, 0.5f); r.run(B * 4); old = r.chunk(); }
            std::vector<float> L1, R1, L2, R2;
            { Inst r(g_ref); r.load(old); play(r, L1, R1, 3); }
            Inst n; n.load(old);
            std::vector<unsigned char> early = n.chunk();   // saved before any audio (state pending)
            play(n, L2, R2, 3);
            const int want = nebProg(n.e, c[0]), wantT = nebProg(n.e, c[1]);
            const int got = (int)n.e->dispatcher(n.e, effGetProgram, 0, 0, nullptr, 0);
            const int gotT = idx(n, kTgt, np);
            if (got != want) { printf("      1.47 program %d: loads %d, want %d\n", c[0], got, want); ++badProg; }
            if (gotT != wantT) { printf("      1.47 Morph Target %d: %d, want %d\n", c[1], gotT, wantT); ++badTgt; }
            const bool same = L1.size() == L2.size() && !std::memcmp(L1.data(), L2.data(), L1.size() * 4)
                              && !std::memcmp(R1.data(), R2.data(), R1.size() * 4);
            if (!same) { printf("      1.47 project %d / %d renders differently\n", c[0], c[1]); ++badSound; }
            Inst e2; e2.load(early); e2.run(B * 4);
            if ((int)e2.e->dispatcher(e2.e, effGetProgram, 0, 0, nullptr, 0) != want || idx(e2, kTgt, np) != wantT) ++badResave;
        }
        CHECK(badProg == 0, "1.47 projects: the same program (by name), 8 projects");
        CHECK(badTgt == 0, "1.47 projects: Morph Target = the same program");
        CHECK(badSound == 0, "1.47 projects render bit for bit as in 1.47 (Morph 50 %)");
        CHECK(badResave == 0, "a 1.47 project saved again before any audio still loads right");
    }
    else printf("SKIP  1.47 projects (no reference DLL)\n");
    {
        int bad = 0;
        for (const auto& c : {std::make_pair(5, 77), std::make_pair(100, 0), std::make_pair(147, 60)})
        {
            std::vector<unsigned char> ch;
            { Inst a; a.prog(c.first); a.set(kTgt, (float)c.second / (float)(np - 1)); a.run(B * 4); ch = a.chunk(); }
            Inst b; b.load(ch); b.run(B * 4);
            if ((int)b.e->dispatcher(b.e, effGetProgram, 0, 0, nullptr, 0) != c.first || idx(b, kTgt, np) != c.second) ++bad;
        }
        CHECK(bad == 0, "1.48 projects keep their program and Morph Target");
    }

    printf(fails ? "RESULT FAIL (%d)\n" : "RESULT PASS\n", fails);
    return fails;
}
