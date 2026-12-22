// 1.57 harness: the XY pad (XY X / XY Y, parameters 295 / 296, mod-matrix sources 12 / 13).
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: xytest <nebula.dll> [<1.56 nebula_ref.dll> | -]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/xytest.cpp -o <tmp>/xytest.exe
//
// (1) layout: XY X / XY Y appended at the end (default 0 %), the source lists end in XY X / XY Y;
// (2) every factory program routes XY X and XY Y from two free mod slots (BHL: X -> Horizon at its
//     Macro 1 amount; others X -> Cutoff, Y -> Rev Send; 1.63: or the family's module); the value texts say what they move;
// (3) at rest the routes are bit-neutral (the program with its XY slots cleared renders the same);
// (4) X / Y move the sound, glide without a click and are block-size independent;
// (5) saved with the project, a program change brings them back to rest, MUTATE leaves them alone;
// (6) with a 1.56 reference DLL: its project loads with the pad at rest and its own slots.
#include "nebharness.h"

static const int nSrc = 16, nDst = 64;   // 1.80: + Cos Key .. Rev Mode; 1.76: + Volume; 1.69: + Cos Lvl .. Cos Tone; 1.68: + POWER .. Distance;   // 1.61: + Steps; 1.64: + Tide
static const int kSrcXyX = 12, kSrcXyY = 13, kCutoff = 3, kRevSend = 8, kHorizon = 26;

static int slotOf(Inst& a, int src)   // first mod slot (0-7) whose Src is src, -1 none
{
    for (int m = 1; m <= 8; ++m)
        if ((int)std::lround(a.get(P(("Mod" + std::to_string(m) + " Src").c_str())) * (nSrc - 1)) == src) return m - 1;
    return -1;
}
static int dstOf(Inst& a, int m) { return (int)std::lround(a.get(P(("Mod" + std::to_string(m + 1) + " Dest").c_str())) * (nDst - 1)); }
static float amtOf(Inst& a, int m) { return a.get(P(("Mod" + std::to_string(m + 1) + " Depth").c_str())) * 200.0f - 100.0f; }

static std::vector<float> play(Inst& a, int secs, int bs = B)
{
    std::vector<float> L, R;
    a.chord();
    a.render((int)(SR * secs), L, R, bs);
    L.insert(L.end(), R.begin(), R.end());
    return L;
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "xytest <nebula.dll> [<1.56 nebula_ref.dll> | -]");
    const int iX = P("XY X"), iY = P("XY Y");
    // (1) Layout.
    {
        Inst a;
        CHECK(iX == 295 && iY == 296 && a.e->numParams >= 297, "XY X / XY Y appended as parameters 295 / 296 (1.59: + Sparks)");
        a.prog(0);
        CHECK(a.get(iX) == 0.0f && a.get(iY) == 0.0f, "XY X / XY Y default 0 % (at rest)");
        const int s8 = P("Mod8 Src");
        a.set(s8, chN(kSrcXyX, nSrc)); const std::string tx = a.text(s8);
        a.set(s8, chN(kSrcXyY, nSrc)); const std::string ty = a.text(s8);
        a.set(s8, chN(11, nSrc)); const std::string tv = a.text(s8);
        CHECK(tx == "XY X" && ty == "XY Y" && tv == "Vox LFO", "mod sources 12 / 13 = XY X / XY Y (0-11 unchanged)");
    }
    // (2) Every program routes the pad; BHL: X -> Horizon at the Macro 1 amount.
    {
        Inst a;
        const int n = a.numPrograms();
        int both = 0, bhl = 0, bhlOk = 0, textsOk = 0;
        std::string missing;
        for (int p = 0; p < n; ++p)
        {
            a.prog(p);
            const int mx = slotOf(a, kSrcXyX), my = slotOf(a, kSrcXyY);
            if (mx >= 0 && my >= 0) ++both;
            else missing += " " + a.progName(p);
            const bool isBhl = a.progName(p).rfind("BHL", 0) == 0;
            const bool isDst = a.progName(p).rfind("DST", 0) == 0;   // 1.68: X = Swell (Amp Atk / Amp Rel / FEnv Atk), Y = Water
            const bool isNor = a.progName(p).rfind("NOR", 0) == 0;   // 1.78: X = Swell (Macro 1's routes), Y = Horizon / Rev Send
            if (isBhl)
            {
                ++bhl;
                const float m1 = a.get(P("Mac1 Amt A")) * 200.0f - 100.0f;
                if (mx >= 0 && dstOf(a, mx) == kHorizon && std::fabs(amtOf(a, mx) - m1) < 0.6f) ++bhlOk;
            }
            // 1.63 XY per family: X = Cutoff or the family's own module, Y = Rev Send or the family's second one
            // (uitest checks which family gets which); the texts name them.
            static const char* const kWord[27] = {"", "Pitch", "Detune", "Bright", "Reso", "Layer", "Pan", "Wide", "Reverb",
                "Echo", "Shine", "Grain", "Size", "Grain", "Spray", "Strings", "Ring", "Strings", "Vowel", "Formant", "Ring",
                "Texture", "Texture", "Water", "Pulse", "Strum", "Horizon"};
            const int dx = mx >= 0 ? dstOf(a, mx) : -1, dy = my >= 0 ? dstOf(a, my) : -1;
            const bool xFam = dx == kCutoff || dx == kHorizon || dx == 10 || dx == 13 || dx == 17 || dx == 18 || dx == 20
                              || (dx >= 22 && dx <= 25);
            const bool yFam = dy == kRevSend || dy == 4 || dy == 7 || dy == 14 || dy == 16 || (isDst && dy == 23) || (isNor && dy == kHorizon);
            const bool dstX = (isDst || isNor) && dx >= 42 && dx <= 44;
            const bool isCos = a.progName(p).rfind("CSM", 0) == 0 || a.progName(p) == "TOUR Cosmos Radio"
                               || a.progName(p) == "ORB Static Moon";   // 1.69, 1.81
            const bool cosX = isCos && (dx == 50 || dx == 51 || dx == 55);   // Whistler, Mag Chor, Cos Tone
            if (!isBhl && mx >= 0 && !xFam && !dstX && !cosX) missing += " (X not Cutoff / a family module: " + a.progName(p) + ")";
            if (my >= 0 && !yFam) missing += " (Y not Rev Send / a family module: " + a.progName(p) + ")";
            a.set(iX, 0.4f); a.set(iY, 0.4f);
            const std::string tx = a.text(iX), ty = a.text(iY);
            const std::string wx = cosX ? (dx == 50 ? "Whistle" : dx == 51 ? "Chirps" : "Glow") : dstX ? "Swell" : dx == kCutoff && mx >= 0 && amtOf(a, mx) < 0.0f ? "Dark" : (dx >= 0 && dx <= 26 ? kWord[dx] : "?");
            const std::string wy = dy >= 0 && dy <= 26 ? kWord[dy] : "?";
            if (tx == wx + " 40 %" && ty == wy + " 40 %") ++textsOk;
            else printf("      %s: \"%s\" / \"%s\"\n", a.progName(p).c_str(), tx.c_str(), ty.c_str());
        }
        char msg[256];
        std::snprintf(msg, sizeof msg, "every program routes XY X and XY Y (%d / %d)%s", both, n, missing.c_str());
        CHECK(both == n && missing.empty(), msg);
        std::snprintf(msg, sizeof msg, "BHL: XY X -> Horizon at the Macro 1 amount (%d / %d)", bhlOk, bhl);
        CHECK(bhl == 8 && bhlOk == bhl, msg);
        std::snprintf(msg, sizeof msg, "value texts say what the pad moves (\"Horizon 40 %%\", \"Water 40 %%\", \"Reverb 40 %%\" ...): %d / %d", textsOk, n);
        CHECK(textsOk == n, msg);
        Inst b; b.prog(0);
        for (int m = 1; m <= 8; ++m) b.set(P(("Mod" + std::to_string(m) + " Src").c_str()), 0.0f);
        b.set(iX, 0.4f);
        CHECK(b.text(iX) == "40 %", "no route from XY X: the value text is the plain position (\"40 %\")");
    }
    // (3) At rest: bit-neutral (the routes add 0 and open nothing), several programs, two block sizes.
    {
        bool same = true;
        for (int p : {0, 9, 40, 77, 120, 148, 152, 155})
            for (int bs : {128, 37})
            {
                Inst a, b;
                a.prog(p); b.prog(p);
                const int mx = slotOf(b, kSrcXyX), my = slotOf(b, kSrcXyY);
                for (int m : {mx, my})
                    if (m >= 0)
                    {
                        const std::string s = "Mod" + std::to_string(m + 1);
                        b.set(P((s + " Depth").c_str()), 0.5f); b.set(P((s + " Src").c_str()), 0.0f); b.set(P((s + " Dest").c_str()), 0.0f);
                    }
                if (play(a, 3, bs) != play(b, 3, bs)) same = false;
            }
        CHECK(same, "XY at rest: 8 programs x 2 block sizes render bit-identically to the same program without its XY routes");
    }
    // (4) The pad moves the sound, glides without a click, is block-size independent.
    {
        Inst a, b;
        a.prog(0); b.prog(0);
        b.set(iX, 1.0f);
        const auto x0 = play(a, 3), x1 = play(b, 3);
        double d = 0.0; for (size_t i = 0; i < x0.size(); ++i) d += std::fabs((double)x0[i] - x1[i]);
        Inst c, e; c.prog(0); e.prog(0);
        e.set(iY, 1.0f);
        const auto y0 = play(c, 3), y1 = play(e, 3);
        double dy = 0.0; for (size_t i = 0; i < y0.size(); ++i) dy += std::fabs((double)y0[i] - y1[i]);
        CHECK(d > 1.0 && dy > 1.0, "XY X (Cutoff) and XY Y (Rev Send) change the sound of Init");
        // BHL Init: X -> Horizon; X 100 % deepens the hole (the Horizon text of the program stays its knob).
        Inst h0, h1; h0.prog(148); h1.prog(148);
        h1.set(iX, 1.0f);
        const auto b0 = play(h0, 4), b1 = play(h1, 4);
        double dh = 0.0; for (size_t i = 0; i < b0.size(); ++i) dh += std::fabs((double)b0[i] - b1[i]);
        CHECK(dh > 1.0 && finite(b1) && peak(b1) < 1.0f, "BHL Init: XY X 100 % moves the Horizon (finite, unclipped)");
        // Jumps 0 -> 100 -> 0 on both axes while playing: no step bigger than the program's own.
        bool smooth = true;
        for (int p : {0, 148, 40})
        {
            Inst r, m; r.prog(p); m.prog(p);
            std::vector<float> L0, R0, L1, R1, tL, tR;
            r.chord(); m.chord();
            for (int k = 0; k < 8; ++k)
            {
                if (k > 0) { m.set(iX, (k & 1) ? 1.0f : 0.0f); m.set(iY, (k & 2) ? 1.0f : 0.0f); }
                r.render((int)SR / 2, tL, tR); L0.insert(L0.end(), tL.begin(), tL.end());
                m.render((int)SR / 2, tL, tR); L1.insert(L1.end(), tL.begin(), tL.end());
            }
            const float s0 = maxStep(L0, (size_t)SR, L0.size()), s1 = maxStep(L1, (size_t)SR, L1.size());
            printf("      program %d: largest sample step %.4f with pad jumps, %.4f without\n", p, s1, s0);
            if (!(s1 < 1.6f * s0 + 0.01f) || !finite(L1)) smooth = false;
        }
        CHECK(smooth, "pad jumps 0 <-> 100 % on both axes glide (largest step within 1.6x the program's own)");
        bool blk = true;
        for (int bs : {37, 300})
        {
            Inst r, m; r.prog(0); m.prog(0);
            r.set(iX, 0.7f); m.set(iX, 0.7f); r.set(iY, 0.3f); m.set(iY, 0.3f);
            if (play(r, 2, 128) != play(m, 2, bs)) blk = false;
        }
        CHECK(blk, "XY at 70 / 30 %: blocks 128 / 37 / 300 render bit-identically");
    }
    // (5) Project, program change, MUTATE.
    {
        Inst a; a.prog(9);
        a.set(iX, 0.63f); a.set(iY, 0.21f); a.run(B);
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(b.get(iX) == a.get(iX) && b.get(iY) == a.get(iY), "XY X / XY Y are saved with the project");
        b.prog(10);
        CHECK(b.get(iX) == 0.0f && b.get(iY) == 0.0f, "a program change brings the pad back to rest");
        Inst m; m.prog(152);
        m.set(iX, 0.4f); m.set(iY, 0.7f); m.set(P("Mutate Amt"), 1.0f);
        const int mx = slotOf(m, kSrcXyX), my = slotOf(m, kSrcXyY);
        const float before[6] = {m.get(P(("Mod" + std::to_string(mx + 1) + " Dest").c_str())), m.get(P(("Mod" + std::to_string(mx + 1) + " Depth").c_str())),
                                 m.get(P(("Mod" + std::to_string(my + 1) + " Dest").c_str())), m.get(P(("Mod" + std::to_string(my + 1) + " Depth").c_str())),
                                 m.get(iX), m.get(iY)};
        bool kept = true;
        for (int k = 0; k < 30; ++k)
        {
            m.set(P("MUTATE"), m.get(P("MUTATE")) > 0.5f ? 0.0f : 1.0f); m.run(B);   // a press = a change of the switch
            const float now[6] = {m.get(P(("Mod" + std::to_string(mx + 1) + " Dest").c_str())), m.get(P(("Mod" + std::to_string(mx + 1) + " Depth").c_str())),
                                  m.get(P(("Mod" + std::to_string(my + 1) + " Dest").c_str())), m.get(P(("Mod" + std::to_string(my + 1) + " Depth").c_str())),
                                  m.get(iX), m.get(iY)};
            for (int i = 0; i < 6; ++i) kept = kept && now[i] == before[i];
            kept = kept && slotOf(m, kSrcXyX) == mx && slotOf(m, kSrcXyY) == my;
        }
        CHECK(kept, "30 MUTATE presses at Amt 100 leave XY X / XY Y and their routes alone");
    }
    // (6) A 1.56 project.
    if (g_ref)
    {
        Inst r(g_ref); r.prog(0);
        r.set(P("Mod8 Src"), chN(3, 12)); r.set(P("Mod8 Dest"), chN(kCutoff, nDst)); r.set(P("Mod8 Depth"), 0.8f);
        r.run(B);
        auto c = r.chunk();
        Inst a; a.load(c); a.run(B);
        CHECK(a.get(iX) == 0.0f && a.get(iY) == 0.0f && (int)std::lround(a.get(P("Mod8 Src")) * (nSrc - 1)) == 3 && slotOf(a, kSrcXyX) < 0,
              "a 1.56 project loads with the pad at rest and its own mod slots (no XY route added)");
    }
    return finish();
}
