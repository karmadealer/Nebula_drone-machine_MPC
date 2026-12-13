// 1.55 harness: the 14 mod-matrix / macro / Express destinations appended after Horizon (Cross FM, XFM Tone,
// Sub1 / Sub2 Lvl, Sub Div, Amp Sus, Atk / Rel Crv, Flt Mode, F2 Mode, F2 Ofs, Flt FM, Shm Blnd, Shm Mode)
// and the MUTATE targets added with them. Original code by KD for Nebula.
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: tgttest <nebula.dll>
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/tgttest.cpp -o <tmp>/tgttest.exe
#include "nebharness.h"

static const int nDst = 64;   // 1.80: + Cos Key .. Rev Mode; 1.76: + Volume; 1.68: + POWER .. Distance (41-48); 1.69: + Cos Lvl .. Cos Tone (49-55)
static const char* kNames[14] = {"Cross FM", "XFM Tone", "Sub1 Lvl", "Sub2 Lvl", "Sub Div", "Amp Sus", "Atk Crv",
                                 "Rel Crv", "Flt Mode", "F2 Mode", "F2 Ofs", "Flt FM", "Shm Blnd", "Shm Mode"};

// Init with every module the new destinations act on running at a moderate value (so a route has
// something to move in both directions), no evolution / drift (renders comparable).
static void base(Inst& a)
{
    a.prog(0);
    a.set(P("Evo Depth"), 0.0f); a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f);
    a.set(P("Cross FM"), 0.3f); a.set(P("XFM Tone"), 0.5f);
    a.set(P("Sub1 Level"), 0.4f); a.set(P("Sub2 Level"), 0.3f);
    a.set(P("Amp Sustain"), 0.7f); a.set(P("Amp Decay"), logN(800.0f, 10.0f, 30000.0f));
    a.set(P("Flt Mode"), chN(1, 5)); a.set(P("Flt2 Mode"), chN(1, 5)); a.set(P("Flt FM"), 0.2f);
    a.set(P("Shimmer"), 0.4f); a.set(P("Shim Blend"), 0.3f);
}

// Mod1 = LFO 1 (Square at 1.5 Hz: the hardest case for the stepped destinations) -> dest at depth amt.
static void route(Inst& a, int dest, float amt, int shape = 3, float hz = 1.5f)
{
    a.set(P("LFO1 Shape"), chN(shape, 6)); a.set(P("LFO1 Rate"), logN(hz, 0.002f, 5.0f));
    a.set(P("Mod1 Src"), chN(1, 16)); a.set(P("Mod1 Dest"), chN(dest, nDst));
    a.set(P("Mod1 Depth"), linN(amt, -100.0f, 100.0f));
}

// Largest second difference (a click shows as a spike of it) over [from, to), both channels.
static float maxCurv(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t to)
{
    float m = 0;
    for (size_t i = from + 2; i < to && i < L.size(); ++i)
    {
        m = std::max(m, std::fabs(L[i] - 2 * L[i - 1] + L[i - 2]));
        m = std::max(m, std::fabs(R[i] - 2 * R[i - 1] + R[i - 2]));
    }
    return m;
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "tgttest <nebula.dll>");
    const int iDst = P("Mod1 Dest");

    // (1) The list: 41 choices, Horizon still the 27th, the 14 new names (value text <= 8 characters).
    {
        Inst a;
        a.set(iDst, chN(26, nDst));
        bool ok = a.text(iDst) == "Horizon";
        for (int k = 0; k < 14; ++k)
        {
            a.set(iDst, chN(27 + k, nDst));
            const std::string t = a.text(iDst);
            if (t != kNames[k] || t.size() > 8) { ok = false; printf("      choice %d: '%s'\n", 27 + k, t.c_str()); }
        }
        a.set(iDst, chN(40, nDst));
        ok = ok && a.text(iDst) == "Shm Mode";
        CHECK(ok, "Mod Dest: Horizon 26, Cross FM .. Shm Mode 27-40 appended (64 choices since 1.80)");
        a.set(P("Macro 1"), 0.5f); a.set(P("Mac1 Dest A"), chN(27, nDst)); a.set(P("Mac1 Amt A"), 0.8f);
        const std::string mt = a.text(P("Macro 1"));
        printf("      Macro 1 -> Cross FM: '%s'\n", mt.c_str());
        CHECK(mt == "Cross FM 50 %", "a macro on Cross FM says what it does");
    }

    // (2) Each destination moves the sound, stays finite and adds no click (second-difference peak
    //     within 2x of the same render without the route); depth 0 = no route, bit for bit.
    {
        std::vector<float> L0, R0;
        { Inst a; base(a); route(a, 27, 0.0f); a.chord(); a.render(44100 * 6, L0, R0); }
        std::vector<float> Ln, Rn;
        { Inst a; base(a); a.chord(); a.render(44100 * 6, Ln, Rn); }
        CHECK(L0 == Ln && R0 == Rn, "a route at depth 0 renders as no route (bit for bit)");
        const float c0 = maxCurv(L0, R0, 44100, L0.size());
        bool moved = true, clean = true, fin = true;
        for (int k = 0; k < 14; ++k)
        {
            const int d = 27 + k;
            Inst a; base(a); route(a, d, k == 6 || k == 7 ? 100.0f : -80.0f);
            a.chord();
            std::vector<float> L, R; a.render(44100 * 6, L, R);
            // The envelope curves act on the attack / decay: release the chord and play it again.
            if (k == 5 || k == 6 || k == 7)
            {
                a.chordOff(); a.render(44100 * 2, L, R); a.chord(); a.render(44100 * 2, L, R);
                Inst b; base(b); b.chord();
                std::vector<float> Lb, Rb; b.render(44100 * 6, Lb, Rb);
                b.chordOff(); b.render(44100 * 2, Lb, Rb); b.chord(); b.render(44100 * 2, Lb, Rb);
                L0.swap(Lb); R0.swap(Rb);
                const double diff = [&] { double e = 0; for (size_t i = 0; i < L.size(); ++i) e += std::fabs(L[i] - L0[i]); return e; }();
                const float c = maxCurv(L, R, 44100, L.size()), cb = maxCurv(L0, R0, 44100, L0.size());
                printf("      %-8s  diff %.1f  curv %.4f (no route %.4f)\n", kNames[k], diff, c, cb);
                if (diff < 1.0) moved = false;
                if (c > 2.0f * cb + 1e-4f) { clean = false; printf("      ^ click?\n"); }
                if (!finite(L) || !finite(R)) fin = false;
                L0.swap(Lb); R0.swap(Rb);
                continue;
            }
            double diff = 0; for (size_t i = 0; i < L.size(); ++i) diff += std::fabs(L[i] - L0[i]);
            const float c = maxCurv(L, R, 44100, L.size());
            // The same destination held at both ends of the square (Macro 1 at 100 % with Amt -80 / +80):
            // a brighter end has larger second differences without any click.
            float cs = c0;
            for (int sgn = -1; sgn <= 1; sgn += 2)
            {
                Inst s; base(s);
                s.set(P("Macro 1"), 1.0f); s.set(P("Mac1 Dest A"), chN(d, nDst));
                s.set(P("Mac1 Amt A"), linN(80.0f * (float)sgn, -100.0f, 100.0f));
                s.chord();
                std::vector<float> Ls, Rs; s.render(44100 * 6, Ls, Rs);
                cs = std::max(cs, maxCurv(Ls, Rs, 44100, Ls.size()));
            }
            printf("      %-8s  diff %.1f  curv %.4f (held at the ends %.4f)\n", kNames[k], diff, c, cs);
            if (diff < 1.0) moved = false;
            if (c > 1.5f * cs + 1e-4f) { clean = false; printf("      ^ click?\n"); }
            if (!finite(L) || !finite(R)) fin = false;
        }
        CHECK(moved, "every new destination changes the sound");
        CHECK(fin, "all renders finite");
        CHECK(clean, "no clicks (square LFO 1.5 Hz on each, the stepped ones included)");
    }

    // (3) A route opens a module at 0 (Cross FM / Sub1 / Flt FM / Shim Blend at 0 in Init).
    {
        bool ok = true;
        const int dsts[4] = {27, 29, 38, 39};
        std::vector<float> L0, R0;
        { Inst a; a.prog(0); a.set(P("Evo Depth"), 0.0f); a.set(P("Drift"), 0.0f); a.chord(); a.render(44100 * 3, L0, R0); }
        for (int d : dsts)
        {
            Inst a; a.prog(0); a.set(P("Evo Depth"), 0.0f); a.set(P("Drift"), 0.0f);
            route(a, d, 100.0f, 0, 0.5f);
            a.chord();
            std::vector<float> L, R; a.render(44100 * 3, L, R);
            if (L == L0) { ok = false; printf("      dest %d did not open its module\n", d); }
        }
        CHECK(ok, "a route opens Cross FM / Sub1 / Flt FM / Shim Blend from 0");
    }

    // (4) Amp Sus route: the held drone breathes but never ends (Sustain >= 2 % while routed).
    {
        Inst a; a.prog(0); a.set(P("Evo Depth"), 0.0f);
        a.set(P("Amp Sustain"), 0.05f); a.set(P("Amp Decay"), logN(200.0f, 10.0f, 30000.0f));
        route(a, 32, -100.0f, 3, 0.25f);
        a.chord();
        std::vector<float> L, R; a.render(44100 * 12, L, R);
        const double e = eDb(L, R, 44100 * 10, 44100 * 12);
        printf("      Sustain 5 %% - 100 %% route: level after 10 s %.1f dB\n", e);
        CHECK(e > -80.0, "Amp Sus route never takes Sustain to 0 (the drone keeps sounding)");
    }

    // (5) MUTATE: a program using every new target moves each of them within 30 presses (Amt 100);
    //     Init (modules off) keeps them off; Attack / Release times always stay.
    {
        const char* tg[] = {"Cross FM", "XFM Tone", "Sub1 Level", "Sub2 Level", "Flt2 Offset", "Flt2 Reso", "Flt FM",
                            "Shim Blend", "Atk Curve", "Rel Curve", "Amp Sustain", "Amp Decay"};
        const char* st[] = {"XFM Mode", "Sub1 Div", "Sub2 Div", "Flt Mode", "Flt2 Mode", "Flt Route", "Shim Mode"};
        Inst a; base(a);
        a.set(P("Shim Mode"), chN(1, 4)); a.set(P("Rev Mode"), 0.5f);   /* Lush (1.66) */
        a.set(P("Mutate Amt"), 1.0f);
        const int iMut = P("MUTATE"), iAtk = P("Amp Attack"), iRel = P("Amp Release");
        const float atk0 = a.get(iAtk), rel0 = a.get(iRel);
        std::vector<float> p0; for (auto n : tg) p0.push_back(a.get(P(n)));
        std::vector<float> s0; for (auto n : st) s0.push_back(a.get(P(n)));
        std::vector<bool> mv(12, false), smv(7, false);
        for (int k = 0; k < 30; ++k)
        {
            a.set(iMut, 1.0f); a.run(B); a.set(iMut, 0.0f); a.run(B);
            for (int i = 0; i < 12; ++i) if (a.get(P(tg[i])) != p0[i]) mv[i] = true;
            for (int i = 0; i < 7; ++i) if (a.get(P(st[i])) != s0[i]) smv[i] = true;
        }
        bool all = true;
        for (int i = 0; i < 12; ++i) if (!mv[i]) { all = false; printf("      %s never moved\n", tg[i]); }
        for (int i = 0; i < 7; ++i) if (!smv[i]) { all = false; printf("      %s never moved\n", st[i]); }
        CHECK(all, "MUTATE moves Cross FM, subharmonics, filter modes / filter 2 / Flt FM, Shim Blend / Mode, envelope");
        CHECK(a.get(iAtk) == atk0 && a.get(iRel) == rel0, "MUTATE keeps Amp Attack / Release");
        const int fm = (int)std::lround(a.get(P("Flt Mode")) * 5.0f);   // 1.65: 6 modes (+ LP24 Warm)
        CHECK(fm >= 1 && fm <= 3, "Flt Mode stays among BP / HP / Notch");

        Inst b; b.prog(0); b.set(P("Mutate Amt"), 1.0f);
        const char* off[] = {"Cross FM", "Sub1 Level", "Sub2 Level", "Flt FM", "Shim Blend", "Shim Mode", "Flt Mode", "Flt2 Mode", "Amp Sustain"};
        std::vector<float> o0; for (auto n : off) o0.push_back(b.get(P(n)));
        bool kept = true;
        for (int k = 0; k < 30; ++k)
        {
            b.set(iMut, 1.0f); b.run(B); b.set(iMut, 0.0f); b.run(B);
            for (int i = 0; i < 9; ++i) if (b.get(P(off[i])) != o0[i]) { kept = false; printf("      Init: %s changed\n", off[i]); }
        }
        CHECK(kept, "MUTATE never switches these modules on (Init: Cross FM / subs / Flt FM / Shim / filter modes / Sustain kept)");
    }

    return finish();
}
