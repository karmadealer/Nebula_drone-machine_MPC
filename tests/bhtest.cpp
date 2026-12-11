// bhtest - 1.53 Black Hole checks (Horizon, COLLAPSE, Redshift, Fall Time; NebulaBlackHole.h).
//
// Build (from the SDK root, like flttest):
//   zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/bhtest.cpp -o <tmp>/bhtest.exe
// Run:  bhtest.exe <new nebula.dll> [<1.52.x reference dll> | -] [cpu]
//   (A) Horizon 0: Redshift / Fall Time moved and a route to Horizon at depth 0 render bit for bit as the
//       defaults; with a reference: Start Here / a few programs bit for bit as 1.52.x, and a 1.52 project
//       loads with Horizon 0 and renders as in 1.52.
//   (B) value texts; COLLAPSE before a press reads Off / On (tools see a switch).
//   (C) Redshift: a sine drone at Horizon 100 with Redshift -12 sits an octave down; Redshift 0 keeps it.
//   (D) COLLAPSE: Ready -> Falling -> Inside after Fall Time -> Bounce -> Ready, one display update per
//       change; the effective horizon reaches 100 % (a sine drone at A4 sits at 220 Hz, level within 6 dB),
//       the bounce brings it back to 440 Hz. Start Here keeps its level within 4 dB at Horizon 0 / 50 / 80 / 100.
//   (E) mod route LFO -> Horizon opens the Black Hole at Horizon 0; MUTATE (Amt 100, 30 presses) leaves
//       Horizon / Redshift / Fall Time / COLLAPSE and a Horizon route alone.
//   (F) project round trip keeps Horizon / Redshift / Fall Time; a program change keeps a running collapse.
//   (G) event horizon: at 100 % the reverb is held (Spectral Freeze): 8 s after the notes it still sounds;
//       Horizon back to 0 lets it fade.
//   (H) moves: Horizon swept 0 -> 100 -> 0 by a Q-Link (a value per block, 1.5 s each way), jumped
//       0 <-> 100 every 0.5 s, COLLAPSE / bounce on a dense program: finite, peak <= 0 dBFS, no block-
//       boundary click run.
//   (J) 1.59 Sparks (parameter 297, default 50 %): value texts; every program 50 % except BHL Hawking Sparks
//       (100 %); Sparks 100 %: the density of the reference (1.58) and, with the 1.59 2:1 voice, its level within
//       1.5 dB at Horizon 100 and through a collapse / bounce;
//       below the 50 % threshold (Horizon 55 %) Sparks 50 = Sparks 0 bit for bit; spark energy (2.5-9 kHz)
//       0 < 50 < 100; a white-hole bounce at 0 throws none; a project keeps it, an older one loads 50 %;
//       MUTATE leaves it.
//   (I) cpu: time of Start Here (chord) at Horizon 0 / 50 / 100 and inside a collapse, vs Horizon 0.
#include "nebharness.h"

static int iHor, iCol, iRed, iFall, iMaster;

static void press(Inst& p) { p.set(iCol, p.get(iCol) < 0.5f ? 1.0f : 0.0f); }

// A plain sine drone (one oscillator, no unison / chord / sub / noise / evolution / drift / wow).
static void sineSetup(Inst& x)
{
    x.set(P("Osc1 Wave"), 0.0f); x.set(P("Osc2 Level"), 0.0f); x.set(P("Unison"), 0.0f);
    x.set(P("Sub Level"), 0.0f); x.set(P("Noise Level"), 0.0f); x.set(P("Drone Voices"), 0.0f);
    x.set(P("Evo Depth"), 0.0f); x.set(P("Drift"), 0.0f); x.set(P("Wow"), 0.0f);
}

static bool same(const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

// Render a chord on program p for secs (setup applied before the notes).
template <class F>
static void play(MainFn fn, int p, double secs, std::vector<float>& L, std::vector<float>& R, F setup, int bs = B)
{
    Inst x(fn);
    x.prog(p);
    setup(x);
    x.run(B);
    x.chord();
    x.render((int)(secs * SR), L, R, bs);
}

// Block-boundary click count: samples at a block start whose step is > 6x the median local step.
static int clicks(const std::vector<float>& a, int bs)
{
    int n = 0;
    for (size_t i = (size_t)bs; i + 2 < a.size(); i += (size_t)bs)
    {
        const float s = std::fabs(a[i] - a[i - 1]);
        float m = 0;
        for (int k = -6; k <= 6; ++k)
            if (k != 0) m += std::fabs(a[i + k] - a[i + k - 1]);
        m /= 12.0f;
        if (s > 6.0f * m && s > 0.02f) ++n;
    }
    return n;
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "bhtest <nebula.dll> [<1.52 reference dll> | -] [cpu]");
    const bool cpu = argc > 3 && !std::strcmp(argv[3], "cpu");
    iHor = P("Horizon"); iCol = P("COLLAPSE"); iRed = P("Redshift"); iFall = P("Fall Time"); iMaster = P("Master");
    printf("Horizon %d, COLLAPSE %d, Redshift %d, Fall Time %d of %d parameters\n", iHor, iCol, iRed, iFall, numParams());
    CHECK(iHor == 291 && iCol == 292 && iRed == 293 && iFall == 294 && numParams() >= 295, "Black Hole appended after CPU Guard (291-294)");   // 1.57: + XY X / XY Y

    // ---- (A) Horizon 0 = nothing -----------------------------------------------------------
    {
        std::vector<float> L0, R0, L1, R1, L2, R2;
        play(g_main, 0, 4.0, L0, R0, [](Inst&) {});
        play(g_main, 0, 4.0, L1, R1, [](Inst& x) { x.set(iRed, linN(-3.0f, -12.0f, 0.0f)); x.set(iFall, logN(7.0f, 5.0f, 60.0f)); });
        CHECK(same(L0, L1) && same(R0, R1), "Horizon 0: Redshift / Fall Time moved = default, bit for bit");
        const int m1s = P("Mod1 Src"), m1d = P("Mod1 Dest");
        play(g_main, 0, 4.0, L2, R2, [&](Inst& x) { x.set(m1s, chN(1, 16)); x.set(m1d, chN(26, 57)); });
        CHECK(same(L0, L2) && same(R0, R2), "Horizon 0: LFO 1 -> Horizon at depth 0 = no route, bit for bit");
        if (g_ref)
        {
            for (int p : {0, 7, 30, 60, 100, 140})
            {
                std::vector<float> a, b, c, d;
                play(g_main, p, 3.0, a, b, [](Inst&) {}, 37);
                play(g_ref, p, 3.0, c, d, [](Inst&) {}, 37);
                char m[96]; std::snprintf(m, sizeof m, "program %d (block 37) bit for bit as the reference", p);
                CHECK(same(a, c) && same(b, d), m);
            }
            // A 1.52 project (Horizon did not exist) loads with Horizon 0 and renders as in 1.52.
            Inst old(g_ref);
            old.prog(30); old.run(B);
            std::vector<unsigned char> ch = old.chunk();
            Inst nw(g_main), rf(g_ref);
            nw.load(ch); rf.load(ch);
            CHECK(nw.get(iHor) == 0.0f, "1.52 project: Horizon 0");
            std::vector<float> a, b, c, d;
            nw.chord(); rf.chord();
            nw.render((int)(2 * SR), a, b); rf.render((int)(2 * SR), c, d);
            CHECK(same(a, c) && same(b, d), "1.52 project renders bit for bit as in 1.52");
        }
    }

    // ---- (B) texts -------------------------------------------------------------------------
    {
        Inst x;
        CHECK(x.textNow(iHor) == "Off", ("Horizon 0 reads Off: " + x.textNow(iHor)).c_str());
        x.set(iHor, 0.4f);
        CHECK(x.textNow(iHor) == "Slow 40 %", ("Horizon 40: " + x.textNow(iHor)).c_str());
        x.set(iHor, 0.95f);
        CHECK(x.textNow(iHor) == "Trapped 95 %", ("Horizon 95: " + x.textNow(iHor)).c_str());
        x.set(iRed, 1.0f);
        CHECK(x.textNow(iRed) == "Darker", ("Redshift 0: " + x.textNow(iRed)).c_str());
        x.set(iRed, linN(-7.0f, -12.0f, 0.0f));
        CHECK(x.textNow(iRed) == "Fall -7.0 st", ("Redshift -7: " + x.textNow(iRed)).c_str());
        x.set(iFall, logN(20.0f, 5.0f, 60.0f));
        CHECK(x.textNow(iFall) == "Slow 20.0 s", ("Fall Time 20: " + x.textNow(iFall)).c_str());
        CHECK(x.textNow(iCol) == "Off", ("COLLAPSE before a press: " + x.textNow(iCol)).c_str());
    }

    // ---- (C) redshift: a sine drone falls an octave ---------------------------------------
    {
        auto sine = [](Inst& x) {
            x.set(P("Osc1 Wave"), 0.0f); x.set(P("Osc2 Level"), 0.0f); x.set(P("Unison"), 0.0f);
            x.set(P("Sub Level"), 0.0f); x.set(P("Noise Level"), 0.0f); x.set(P("Drone Voices"), 0.0f);
            x.set(P("Evo Depth"), 0.0f); x.set(P("Drift"), 0.0f); x.set(P("Wow"), 0.0f);
        };
        auto measure = [&](float hor, float red, double& lo, double& hi) {
            Inst x;
            sine(x);
            x.set(iHor, hor); x.set(iRed, linN(red, -12.0f, 0.0f));
            x.run(B);
            x.midi(0x90, 69, 100);   // A4 440 Hz
            std::vector<float> L, R;
            x.render((int)(4 * SR), L, R);
            const size_t at = (size_t)(3.0 * SR), n = 8192;
            lo = tone(L, R, at, n, 220.0); hi = tone(L, R, at, n, 440.0);
        };
        double lo0, hi0, lo1, hi1, lo2, hi2;
        measure(0.0f, -12.0f, lo0, hi0);
        measure(1.0f, -12.0f, lo1, hi1);
        measure(1.0f, 0.0f, lo2, hi2);
        printf("  220 / 440 Hz: Horizon 0 %.1f / %.1f dB, 100 & -12 st %.1f / %.1f dB, 100 & 0 st %.1f / %.1f dB\n",
               lo0, hi0, lo1, hi1, lo2, hi2);
        CHECK(hi0 - lo0 > 20.0, "Horizon 0: the drone at 440 Hz");
        CHECK(lo1 - hi1 > 20.0, "Horizon 100, Redshift -12: the drone an octave down (220 Hz)");
        CHECK(hi2 - lo2 > 20.0, "Horizon 100, Redshift 0: the pitch stays");
    }

    // ---- (D) COLLAPSE ----------------------------------------------------------------------
    {
        Inst x;
        sineSetup(x);
        x.set(iFall, 0.0f);   // 5 s
        x.run(B);
        x.midi(0x90, 69, 100);   // A4 440 Hz
        std::vector<float> L, R;
        x.render((int)(3 * SR), L, R);
        const double hiB = tone(L, R, L.size() - 8192, 8192, 440.0), loB = tone(L, R, L.size() - 8192, 8192, 220.0);
        const double lvB = eDb(L, R, L.size() - 44100, L.size());
        const int u0 = g_dispUpd;
        press(x);
        std::string t1 = x.text(iCol);
        x.render((int)(5.5 * SR), L, R);
        std::string t2 = x.textNow(iCol);
        const double hiI = tone(L, R, L.size() - 8192, 8192, 440.0), loI = tone(L, R, L.size() - 8192, 8192, 220.0);
        const double lvI = eDb(L, R, L.size() - 44100, L.size());
        press(x);
        std::string t3 = x.text(iCol);
        x.render((int)(8 * SR), L, R);   // the trapped (frozen) sound fades like a reverb tail
        std::string t4 = x.textNow(iCol);
        const double hiA = tone(L, R, L.size() - 8192, 8192, 440.0), loA = tone(L, R, L.size() - 8192, 8192, 220.0);
        printf("  COLLAPSE texts: %s -> %s -> %s -> %s; display updates %d; 440 / 220 Hz before %.1f / %.1f, inside %.1f / %.1f, after %.1f / %.1f dB; level %.1f / %.1f dB\n",
               t1.c_str(), t2.c_str(), t3.c_str(), t4.c_str(), g_dispUpd - u0, hiB, loB, hiI, loI, hiA, loA, lvB, lvI);
        CHECK(t1 == "Falling" && t2 == "Inside" && t3 == "Bounce" && t4 == "Ready", "COLLAPSE: Falling -> Inside -> Bounce -> Ready");
        CHECK(g_dispUpd - u0 == 4, "one display update per state change");
        // Inside, the frozen reverb still holds some of the fall (higher pitches): 220 Hz leads by > 5 dB.
        CHECK(hiB - loB > 20.0 && loI - hiI > 5.0, "inside the horizon the drone sits an octave down (Redshift -12)");
        CHECK(hiA - loA > 10.0, "8 s after the bounce it is back at 440 Hz");
        CHECK(std::fabs(lvI - lvB) < 6.0, "inside the horizon the level stays within 6 dB");
        CHECK(finite(L) && peak(L) <= 1.0f && peak(R) <= 1.0f, "collapse and bounce: finite, peak <= 0 dBFS");
    }
    {
        // A bright drone (Start Here) keeps its level at the horizon (the make-up gives back what the
        // darkening takes).
        auto lv = [](float h) {
            Inst x; x.prog(0); x.set(iHor, h); x.set(P("Evo Depth"), 0.0f); x.set(P("LFO Depth"), 0.0f); x.run(B); x.chord();
            std::vector<float> L, R; x.render((int)(8 * SR), L, R); return eDb(L, R, (size_t)(5 * SR), (size_t)(8 * SR));
        };
        const double l0 = lv(0.0f), l5 = lv(0.5f), l8 = lv(0.8f), l1 = lv(1.0f);
        printf("  Start Here level at Horizon 0 / 50 / 80 / 100: %.1f / %.1f / %.1f / %.1f dB\n", l0, l5, l8, l1);
        CHECK(std::fabs(l5 - l0) < 4.0 && std::fabs(l8 - l0) < 4.0 && std::fabs(l1 - l0) < 4.0, "Start Here level within 4 dB over the whole Horizon range");
    }

    // ---- (E) routes and MUTATE ---------------------------------------------------------------
    {
        std::vector<float> L0, R0, L1, R1;
        const int m1s = P("Mod1 Src"), m1d = P("Mod1 Dest"), m1a = P("Mod1 Depth");
        play(g_main, 0, 4.0, L0, R0, [](Inst&) {});
        play(g_main, 0, 4.0, L1, R1, [&](Inst& x) { x.set(m1s, chN(1, 16)); x.set(m1d, chN(26, 57)); x.set(m1a, linN(80.0f, -100.0f, 100.0f)); });
        CHECK(!same(L0, L1), "LFO 1 -> Horizon 80 % at Horizon 0 opens the Black Hole");
        Inst x;
        x.prog(0);
        x.set(iHor, 0.37f); x.set(iRed, linN(-5.0f, -12.0f, 0.0f)); x.set(iFall, logN(11.0f, 5.0f, 60.0f));
        x.set(m1s, chN(2, 16)); x.set(m1d, chN(26, 57)); x.set(m1a, linN(40.0f, -100.0f, 100.0f));
        x.set(P("Mutate Amt"), 1.0f); x.set(P("Mutate Harm"), 1.0f);
        const float c0 = x.get(iCol), h0 = x.get(iHor), r0 = x.get(iRed), f0 = x.get(iFall);
        const float s0 = x.get(m1s), d0 = x.get(m1d), a0 = x.get(m1a);
        const int mut = P("MUTATE");
        for (int k = 0; k < 30; ++k) { x.set(mut, (k & 1) ? 0.0f : 1.0f); x.run(B); }
        CHECK(x.get(iHor) == h0 && x.get(iRed) == r0 && x.get(iFall) == f0 && x.get(iCol) == c0,
              "MUTATE x30 leaves Horizon / Redshift / Fall Time / COLLAPSE");
        CHECK(x.get(m1s) == s0 && x.get(m1d) == d0 && x.get(m1a) == a0, "MUTATE x30 leaves a route to Horizon");
    }

    // ---- (F) project / program change --------------------------------------------------------
    {
        Inst x;
        x.prog(0);
        x.set(iHor, 0.6f); x.set(iRed, linN(-4.0f, -12.0f, 0.0f)); x.set(iFall, logN(9.0f, 5.0f, 60.0f));
        x.run(B);
        std::vector<unsigned char> ch = x.chunk();
        Inst y;
        y.load(ch);
        CHECK(y.get(iHor) == x.get(iHor) && y.get(iRed) == x.get(iRed) && y.get(iFall) == x.get(iFall), "project keeps Horizon / Redshift / Fall Time");
        press(x);
        x.run((int)(0.5 * SR));
        x.prog(1);
        x.run((int)(0.5 * SR));
        CHECK(x.textNow(iCol) == "Falling", ("program change keeps the collapse: " + x.textNow(iCol)).c_str());
        CHECK(x.get(iHor) == 0.0f, "the program sets its own Horizon (0)");
    }

    // ---- (G) event horizon ---------------------------------------------------------------------
    {
        auto tailDb = [](float hor, float after) {
            Inst x;
            x.prog(0);
            x.set(iHor, hor);
            x.run(B);
            x.chord();
            x.run((int)(4 * SR));
            x.chordOff();
            x.run((int)(2 * SR));
            if (after >= 0.0f) x.set(iHor, after);
            std::vector<float> L, R;
            x.render((int)(14 * SR), L, R);
            return eDb(L, R, (size_t)(12 * SR), (size_t)(14 * SR));
        };
        const double t0 = tailDb(0.0f, -1.0f), t1 = tailDb(1.0f, -1.0f), t2 = tailDb(1.0f, 0.0f);
        printf("  level 20-22 s after the notes: Horizon 0 %.1f dB, 100 %.1f dB, 100 then 0 %.1f dB\n", t0, t1, t2);
        CHECK(t1 > -60.0 && t1 > t0 + 20.0, "Horizon 100: the reverb is held (Spectral Freeze)");
        CHECK(t2 < t1 - 20.0, "back to 0: the held sound fades");
    }

    // ---- (H) moves -------------------------------------------------------------------------------
    {
        for (int p : {0, 58})
        {
            Inst x;
            x.prog(p);
            x.set(iFall, 0.0f);
            x.run(B);
            x.chord();
            x.run((int)(1 * SR));
            std::vector<float> L, R;
            const int steps = (int)(1.5 * SR / B);
            for (int k = 0; k <= steps; ++k) { x.set(iHor, (float)k / steps); x.render(B, L, R); }
            for (int k = steps; k >= 0; --k) { x.set(iHor, (float)k / steps); x.render(B, L, R); }
            const size_t sweepEnd = L.size();
            for (int k = 0; k < 8; ++k) { x.set(iHor, (k & 1) ? 0.0f : 1.0f); x.render((int)(0.5 * SR), L, R); }
            press(x); x.render((int)(6 * SR), L, R);
            press(x); x.render((int)(3 * SR), L, R);
            const int c = clicks(L, B) + clicks(R, B);
            const int cs = clicks(std::vector<float>(L.begin(), L.begin() + sweepEnd), B);
            char m[128];
            std::snprintf(m, sizeof m, "program %d: sweeps / jumps / collapse finite, peak %.2f, clicks %d (sweep %d)", p,
                          std::max(peak(L), peak(R)), c, cs);
            CHECK(finite(L) && finite(R) && peak(L) <= 1.0f && peak(R) <= 1.0f && cs <= 2 && c <= 8, m);
        }
    }

    // ---- (J) 1.59 Sparks ---------------------------------------------------------------------------
    {
        const int iSpk = P("Sparks");
        CHECK(iSpk == 297 && numParams() >= 298, "Sparks appended after XY Y (297; 1.60 appends the live parameters after it)");
        {
            Inst x;
            CHECK(std::fabs(x.get(iSpk) - 0.5f) < 1e-6f, "Sparks default 50 %");
            struct { float v; const char* t; } tx[] = {{0.0f, "Off"}, {0.2f, "Rare 20 %"}, {0.5f, "Sparse 50 %"}, {0.75f, "Often 75 %"}, {1.0f, "Shower 100 %"}};
            for (auto& k : tx) { x.set(iSpk, k.v); CHECK(x.textNow(iSpk) == k.t, ("Sparks text: " + x.textNow(iSpk)).c_str()); }
        }
        int hawk = -1, bad = 0;
        {
            Inst x;
            for (int p = 0; ; ++p)
            {
                const std::string n = x.progName(p);
                if (n.empty()) break;
                x.prog(p);
                const float want = n == "BHL Hawking Sparks" ? 1.0f : n == "TOUR Black Hole" ? 0.7f : n.rfind("NOR ", 0) == 0 ? 0.0f : 0.5f;   // 1.63: TOUR Black Hole 70 %; 1.78: NOR 0 % (they fall without sparks)
                if (n == "BHL Hawking Sparks") hawk = p;
                if (std::fabs(x.get(iSpk) - want) > 1e-6f) { ++bad; printf("  %s: Sparks %.2f\n", n.c_str(), x.get(iSpk)); }
            }
        }
        CHECK(hawk >= 0 && bad == 0, "every program Sparks 50 %, BHL Hawking Sparks 100 % (1.63: TOUR Black Hole 70 %; 1.78: NOR 0 %)");
        // Spark energy over 20 s at Horizon 100 (Start Here), a COLLAPSE / bounce at the end.
        auto sparks = [&](MainFn fn, float s, float hor, std::vector<float>& L, std::vector<float>& R, bool bounce) {
            Inst x(fn);
            x.prog(0);
            x.set(iHor, hor); x.set(iFall, 0.0f);
            if (s >= 0.0f) x.set(iSpk, s);
            x.run(B);
            x.chord();
            x.render((int)(20 * SR), L, R);
            if (bounce) { press(x); x.render((int)(6 * SR), L, R); press(x); x.render((int)(4 * SR), L, R); }
        };
        std::vector<float> a0, b0, a5, b5, a1, b1;
        sparks(g_main, 0.0f, 1.0f, a0, b0, false); sparks(g_main, 0.5f, 1.0f, a5, b5, false); sparks(g_main, 1.0f, 1.0f, a1, b1, false);
        // What the sparks add: the energy of (Sparks x) - (Sparks 0), everything else being the same.
        auto diff = [&](const std::vector<float>& L, const std::vector<float>& R, const std::vector<float>& L0,
                        const std::vector<float>& R0, size_t from) {
            std::vector<float> dl(L.size()), dr(R.size());
            for (size_t i = 0; i < L.size(); ++i) { dl[i] = L[i] - L0[i]; dr[i] = R[i] - R0[i]; }
            return eDb(dl, dr, from, dl.size()) - eDb(L0, R0, from, L0.size());
        };
        const double d5 = diff(a5, b5, a0, b0, (size_t)(2 * SR)), d1 = diff(a1, b1, a0, b0, (size_t)(2 * SR));
        printf("  Horizon 100, 18 s, what the sparks add (re the drone): Sparks 50 %.1f dB, 100 %.1f dB\n", d5, d1);
        CHECK(d5 > -40.0 && d1 > d5 + 2.0 && d1 < -3.0, "Sparks 50 adds sparks, 100 more (still under the drone)");
        {
            std::vector<float> c, d, e, f;
            sparks(g_main, 0.0f, 0.55f, c, d, false); sparks(g_main, 0.5f, 0.55f, e, f, false);
            CHECK(same(c, e) && same(d, f), "Horizon 55 %: Sparks 50 = Sparks 0 bit for bit (sparks start at 60 %)");
        }
        if (g_ref)
        {
            std::vector<float> c, d, e, f;
            // The 1.59 voice (FM 2:1) is new; everything but the sparks is the same, so both builds' spark layers
            // are measured against this build's Sparks 0 render.
            std::vector<float> z, zr;
            sparks(g_main, 1.0f, 1.0f, c, d, true); sparks(g_ref, -1.0f, 1.0f, e, f, true); sparks(g_main, 0.0f, 1.0f, z, zr, true);
            const double dn = diff(c, d, z, zr, (size_t)(2 * SR)), dr = diff(e, f, z, zr, (size_t)(2 * SR));
            printf("  Sparks 100 %% vs the reference's sparks (re the drone): %.1f / %.1f dB\n", dn, dr);
            CHECK(!same(c, e) && std::fabs(dn - dr) < 1.5, "Sparks 100 %: the 1.59 voice at the reference's spark level (+-1.5 dB)");
            Inst old(g_ref);
            old.prog(hawk); old.run(B);
            std::vector<unsigned char> ch = old.chunk();
            Inst nw(g_main);
            nw.load(ch);
            CHECK(std::fabs(nw.get(iSpk) - 0.5f) < 1e-6f, "an older project loads Sparks 50 %");
        }
        {
            // A white-hole bounce at Sparks 0 throws no spark: Horizon 0, collapse, bounce.
            std::vector<float> c, d, e, f;
            sparks(g_main, 0.0f, 0.0f, c, d, true); sparks(g_main, 1.0f, 0.0f, e, f, true);
            // The bounce burst is in the 4 s after the second press, measured against Sparks 0's own bounce.
            const double db = diff(e, f, c, d, (size_t)(26 * SR));
            printf("  white-hole bounce: Sparks 100 adds %.1f dB (re Sparks 0, which throws none)\n", db);
            CHECK(db > -40.0, "the bounce throws sparks at 100 %");
        }
        {
            Inst x;
            x.prog(0); x.set(iSpk, 0.3f); x.run(B);
            std::vector<unsigned char> ch = x.chunk();
            Inst y; y.load(ch);
            CHECK(y.get(iSpk) == x.get(iSpk), "a project keeps Sparks");
            x.set(P("Mutate Amt"), 1.0f); x.set(P("Mutate Harm"), 1.0f);
            const int mut = P("MUTATE");
            for (int k = 0; k < 30; ++k) { x.set(mut, (k & 1) ? 0.0f : 1.0f); x.run(B); }
            CHECK(x.get(iSpk) == y.get(iSpk), "MUTATE x30 leaves Sparks");
        }
    }

    // ---- (I) CPU ---------------------------------------------------------------------------------
    if (cpu)
    {
        struct Arg { float h; bool col; double t; };
        auto run = [](void* a) {
            Arg* g = (Arg*)a;
            Inst x;
            x.prog(0);
            x.set(iHor, g->h);
            x.run(B);
            x.chord();
            if (g->col) { x.set(iFall, 0.0f); press(x); x.run((int)(6 * SR)); }
            x.run((int)(1 * SR));
            const auto t0 = std::chrono::steady_clock::now();
            x.run((int)(10 * SR));
            g->t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        };
        double best[4] = {1e9, 1e9, 1e9, 1e9};
        const float hs[4] = {0.0f, 0.5f, 1.0f, 0.0f};
        for (int r = 0; r < 5; ++r)
            for (int k = 0; k < 4; ++k)
            {
                Arg a{hs[k], k == 3, 0.0};
                run(&a);
                best[k] = std::min(best[k], a.t);
            }
        printf("  CPU Start Here chord, 10 s (best of 5): Horizon 0 %.3f s, 50 %% %.3f s (x%.2f), 100 %% %.3f s (x%.2f), collapsed %.3f s (x%.2f)\n",
               best[0], best[1], best[1] / best[0], best[2], best[2] / best[0], best[3], best[3] / best[0]);
        printf("  realtime share: Horizon 0 %.2f %%, 50 %.2f %%, 100 %.2f %%\n", best[0] * 10.0, best[1] * 10.0, best[2] * 10.0);
    }
    return finish();
}
