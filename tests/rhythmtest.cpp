// 1.61 harness: rhythm (Step Gate, Swing, Step Chance, Human, Duck, the Steps mod source, the Euclid layers
// for Stars / Water / Hawking sparks, the Strum upgrades; NebulaRhythm.h).
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: rhythmtest <nebula.dll> [<1.60 nebula_ref.dll> | -]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/rhythmtest.cpp -o <tmp>/rhythmtest.exe
//
// (1) layout: 35 rhythm parameters appended after CC Map, defaults (every feature off), value texts, the
//     "Steps" mod source appended (15 sources);
// (2) at rest: the grid settings alone (Step Div, Steps, Shape, Swing, Chance, levels, Euclid Rotate, Duck Div /
//     Shape, Arp Pattern with Strum 0) change nothing, bit for bit;
// (3) Step Gate: a [100, 0] pattern gates by > 20 dB on the song grid, Hard and Soft without click, Step
//     Chance 0 silences every step, Swing 75 % moves the second step of each pair, Human varies the levels;
// (4) Duck: the drone dips on the beat and comes back (Soft / Pump / Breath), no click;
// (5) Steps source: a route to Cutoff follows the step levels, Seq Glide smooths it;
// (6) Euclid: stars, water drops and Hawking sparks start on the hits of their pattern (hits >= 6 dB over the
//     other steps), deterministic;
// (7) Strum upgrades: Arp Chance 0 silences the strum, each Arp Pattern / Ratchet / Accent / Human changes it,
//     finite and unclipped;
// (8) program change, scenes, project round trip; a 1.60 project loads every rhythm parameter at default;
// (9) block-size independence (free grid), CPU (desktop): everything on <= x1.25 the plain drone.
#include "nebharness.h"

static double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }
static double rmsOf(const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = a; i < b && i < L.size(); ++i) { s += (double)L[i] * L[i] + (double)R[i] * R[i]; ++n; }
    return n ? std::sqrt(s / (2.0 * (double)n)) : 0.0;
}
static double rmsDiff(const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = from; i < to && i < a.size() && i < b.size(); ++i) { const double d = (double)a[i] - b[i]; s += d * d; ++n; }
    return n ? std::sqrt(s / (double)n) : 0.0;
}

static int iGate, iDiv, iSteps, iShape, iSwing, iChance, iHuman, iSeqGl, iEucSt, iEucDr, iEucSp, iEucRot, iDuck,
           iDuckDiv, iDuckSh, iArp, iRatch, iArpCh, iAcc, iStep1, iRevMix, iDlyMix, iCc;

static float pctN(float v) { return v * 0.01f; }
static float stepsN(int s) { return (float)(s - 1) / 15.0f; }
static float swingN(float s) { return (s - 50.0f) / 25.0f; }
static float hitsN(int h) { return chN(h, 17); }
static const int kDiv16 = 4, kDiv8 = 7, kDiv4 = 10;

// A fresh Init instance, dry (no reverb / delay tails across the steps), the MPC playing at 120 BPM.
static void dry(Inst& a)
{
    a.prog(0);
    a.set(iRevMix, 0.0f); a.set(iDlyMix, 0.0f);
    a.playing = true; a.ppq = 0.0; a.bpm = 120.0;
}
static void pattern(Inst& a, std::initializer_list<float> lv)
{
    int k = 0;
    for (float v : lv) a.set(iStep1 + k++, pctN(v));
}
// RMS (dB) of the step windows [from, to) (fractions of a step) of steps s0..s1-1 (step = stepSmp samples).
static double stepDb(const std::vector<float>& L, const std::vector<float>& R, size_t start, double stepSmp,
                     int s0, int s1, int every, int phase, double from = 0.15, double to = 0.85)
{
    double s = 0.0; int n = 0;
    for (int k = s0; k < s1; ++k)
    {
        if (every > 1 && (k % every) != phase) continue;
        const size_t a = start + (size_t)((k + from) * stepSmp), b = start + (size_t)((k + to) * stepSmp);
        const double r = rmsOf(L, R, a, b);
        s += r * r; ++n;
    }
    return db(std::sqrt(s / std::max(1, n)));
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "rhythmtest <nebula.dll> [<1.60 nebula_ref.dll> | -]");
    iGate = P("Step Gate"); iDiv = P("Step Div"); iSteps = P("Steps"); iShape = P("Step Shape"); iSwing = P("Swing");
    iChance = P("Step Chance"); iHuman = P("Human"); iSeqGl = P("Seq Glide"); iEucSt = P("Euc Stars");
    iEucDr = P("Euc Drops"); iEucSp = P("Euc Sparks"); iEucRot = P("Euc Rotate"); iDuck = P("Duck");
    iDuckDiv = P("Duck Div"); iDuckSh = P("Duck Shape"); iArp = P("Arp Pattern"); iRatch = P("Ratchet");
    iArpCh = P("Arp Chance"); iAcc = P("Accent"); iStep1 = P("Step 1"); iRevMix = P("Rev Mix"); iDlyMix = P("Dly Mix");
    iCc = P("CC Map");
    const double SPB = SR * 0.5;   // samples per beat at 120 BPM

    // (1) Layout, defaults, texts.
    {
        Inst a; a.prog(0);
        CHECK(iGate == iCc + 1 && iAcc == iCc + 19 && iStep1 == iCc + 20 && P("Step 16") == iCc + 35 && a.e->numParams >= iCc + 36,
              "35 rhythm parameters appended after CC Map (Step Gate .. Step 16; 1.62: Cosmos after them)");
        const bool def = a.get(iGate) == 0.0f && a.get(iDuck) == 0.0f && a.get(iEucSt) == 0.0f && a.get(iEucDr) == 0.0f
                         && a.get(iEucSp) == 0.0f && a.get(iHuman) == 0.0f && a.get(iRatch) == 0.0f && a.get(iAcc) == 0.0f
                         && a.get(iArp) == 0.0f && a.get(iChance) == 1.0f && a.get(iArpCh) == 1.0f && a.get(iSteps) == 1.0f
                         && a.get(iSwing) == 0.0f && std::fabs(a.get(iDiv) - chN(kDiv16, 17)) < 1e-6f;
        CHECK(def, "defaults: Step Gate / Duck / Euclid / Human / Ratchet / Accent off, Chances 100 %, 16 steps, straight, 1/16");
        const std::string t0 = a.textNow(iGate), t1 = a.textNow(iSteps), t2 = a.textNow(iSwing), t3 = a.textNow(iChance),
                          t4 = a.textNow(iEucRot), t5 = a.textNow(iStep1 + 1), t6 = a.textNow(iSeqGl);
        printf("      texts: %s | %s | %s | %s | %s | %s | %s\n", t0.c_str(), t1.c_str(), t2.c_str(), t3.c_str(), t4.c_str(), t5.c_str(), t6.c_str());
        a.set(iSwing, swingN(66.0f)); a.set(iDuck, 0.8f); a.set(iHuman, 0.5f);
        const std::string u0 = a.text(iSwing), u1 = a.text(iDuck), u2 = a.text(iHuman);
        printf("      texts: %s | %s | %s\n", u0.c_str(), u1.c_str(), u2.c_str());
        CHECK(t0 == "Off" && t1 == "16 steps" && t2 == "Straight" && t3 == "Always" && t4 == "None" && t5 == "Rest"
              && u0.find("66") != std::string::npos && u1.find("Pump") != std::string::npos && u2.find("Loose") != std::string::npos,
              "value texts: Off, 16 steps, Straight, Always, None, Rest, \"Shuffle 66 %\", \"Pump 80 %\", \"Loose 50 %\"");
        const int m1s = P("Mod1 Src");
        a.set(m1s, chN(14, 16));   // 1.64: Tide appended after Steps (16 sources)
        CHECK(a.text(m1s) == "Steps", "mod sources: \"Steps\" appended (source 14; 1.64: Tide after it)");
    }

    // (2) At rest: the grid settings alone change nothing.
    {
        Inst a, b; dry(a); dry(b);
        b.set(iDiv, chN(kDiv8, 17)); b.set(iSteps, stepsN(5)); b.set(iShape, 1.0f); b.set(iSwing, 1.0f);
        b.set(iChance, 0.3f); b.set(iSeqGl, 0.9f); b.set(iEucRot, 0.4f); b.set(iDuckDiv, 1.0f); b.set(iDuckSh, 1.0f);
        b.set(iArp, chN(3, 6)); pattern(b, {10, 20, 30});
        a.chord(); b.chord();
        std::vector<float> aL, aR, bL, bR;
        a.render((int)SR * 3, aL, aR); b.render((int)SR * 3, bL, bR);
        CHECK(aL == bL && aR == bR, "at rest (Step Gate 0, Duck 0, Euclid Off, Strum 0): grid settings change nothing, bit for bit");
    }

    // (3) Step Gate.
    const double step8 = SPB * 0.5;   // 1/8 at 120 BPM
    {
        Inst a; dry(a);
        a.set(iDiv, chN(kDiv8, 17)); a.set(iSteps, stepsN(2)); pattern(a, {100, 0}); a.set(iShape, 1.0f); a.set(iGate, 1.0f);
        a.chord();
        std::vector<float> L, R; a.render((int)SR * 6, L, R);
        const size_t st = (size_t)(SR * 2.0);   // after the attack
        const double on = stepDb(L, R, st, step8, 0, 14, 2, 0), off = stepDb(L, R, st, step8, 0, 14, 2, 1);
        printf("      Hard [100,0]: on %.1f dB, off %.1f dB\n", on, off);
        CHECK(on - off > 20.0, "Step Gate 100 % Hard [100, 0]: the rest steps are > 20 dB down");
        Inst b; dry(b); b.chord();
        std::vector<float> bL, bR; b.render((int)SR * 6, bL, bR);
        const float msA = std::max(maxStep(L, st, L.size()), maxStep(R, st, R.size()));
        const float msB = std::max(maxStep(bL, st, bL.size()), maxStep(bR, st, bR.size()));
        printf("      largest sample step: gated %.4f, plain %.4f\n", msA, msB);
        CHECK(msA <= 1.6f * msB && finite(L), "Hard gate: no click (largest sample step <= 1.6x the plain drone's)");
        Inst c; dry(c);
        c.set(iDiv, chN(kDiv8, 17)); c.set(iSteps, stepsN(2)); pattern(c, {100, 0}); c.set(iGate, 1.0f);
        c.chord();
        std::vector<float> cL, cR; c.render((int)SR * 6, cL, cR);
        const double con = stepDb(cL, cR, st, step8, 0, 14, 2, 0, 0.1, 0.3), coff = stepDb(cL, cR, st, step8, 0, 14, 2, 1);
        const float msC = std::max(maxStep(cL, st, cL.size()), maxStep(cR, st, cR.size()));
        printf("      Soft [100,0]: swell %.1f dB, rest %.1f dB, largest step %.4f\n", con, coff, msC);
        CHECK(con - coff > 15.0 && msC <= 1.6f * msB, "Soft gate: gates (> 15 dB) without click");
        Inst d; dry(d);
        d.set(iDiv, chN(kDiv8, 17)); d.set(iShape, 1.0f); d.set(iGate, 1.0f); d.set(iChance, 0.0f);
        pattern(d, {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100});
        d.chord();
        std::vector<float> dL, dR; d.render((int)SR * 6, dL, dR);
        const double dAll = stepDb(dL, dR, st, step8, 0, 14, 1, 0), bAll = stepDb(bL, bR, st, step8, 0, 14, 1, 0);
        printf("      Step Chance 0: %.1f dB vs plain %.1f dB\n", dAll, bAll);
        CHECK(bAll - dAll > 20.0, "Step Chance 0 %: every step skipped (> 20 dB down)");
        // Swing 75 %: [0, 100] -> the on step starts at 75 % of the pair instead of 50 %.
        Inst e; dry(e), e.set(iDiv, chN(kDiv8, 17)); e.set(iSteps, stepsN(2)); pattern(e, {0, 100});
        e.set(iShape, 1.0f); e.set(iGate, 1.0f);
        Inst f; dry(f); f.set(iDiv, chN(kDiv8, 17)); f.set(iSteps, stepsN(2)); pattern(f, {0, 100});
        f.set(iShape, 1.0f); f.set(iGate, 1.0f); f.set(iSwing, 1.0f);
        e.chord(); f.chord();
        std::vector<float> eL, eR, fL, fR; e.render((int)SR * 6, eL, eR); f.render((int)SR * 6, fL, fR);
        // window 55..70 % of each pair: open when straight, closed at Swing 75 %
        const double es = stepDb(eL, eR, st, 2.0 * step8, 0, 7, 1, 0, 0.55, 0.70), fs = stepDb(fL, fR, st, 2.0 * step8, 0, 7, 1, 0, 0.55, 0.70);
        const double fl = stepDb(fL, fR, st, 2.0 * step8, 0, 7, 1, 0, 0.78, 0.92);
        printf("      Swing: 55-70 %% of the pair straight %.1f dB, swung %.1f dB; 78-92 %% swung %.1f dB\n", es, fs, fl);
        CHECK(es - fs > 20.0 && fl - fs > 20.0, "Swing 75 %: the second step of each pair starts at 75 % of the pair");
        // Human: the step levels vary.
        Inst h; dry(h); h.set(iDiv, chN(kDiv8, 17)); h.set(iShape, 1.0f); h.set(iGate, 1.0f); h.set(iHuman, 1.0f);
        pattern(h, {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100});
        Inst g; dry(g); g.set(iDiv, chN(kDiv8, 17)); g.set(iShape, 1.0f); g.set(iGate, 1.0f);
        pattern(g, {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100});
        h.chord(); g.chord();
        std::vector<float> hL, hR, gL, gR; h.render((int)SR * 6, hL, hR); g.render((int)SR * 6, gL, gR);
        double mn = 1e9, mx = -1e9;
        for (int k = 0; k < 14; ++k)
        {
            const double v = stepDb(hL, hR, st, step8, k, k + 1, 1, 0, 0.4, 0.8) - stepDb(gL, gR, st, step8, k, k + 1, 1, 0, 0.4, 0.8);
            mn = std::min(mn, v); mx = std::max(mx, v);
        }
        printf("      Human 100: step levels re Human 0 span %.2f dB (%.2f .. %.2f)\n", mx - mn, mn, mx);
        CHECK(mx - mn > 1.5 && mn > -5.0, "Human 100 %: the step levels vary (within -3.7 dB)");
    }

    // (4) Duck.
    {
        for (int sh = 0; sh < 3; ++sh)
        {
            Inst a; dry(a); a.set(iDuck, 1.0f); a.set(iDuckSh, chN(sh, 3));
            Inst b; dry(b);
            a.chord(); b.chord();
            std::vector<float> L, R, bL, bR; a.render((int)SR * 6, L, R); b.render((int)SR * 6, bL, bR);
            const size_t st = (size_t)(SR * 2.0);
            const double dip = stepDb(L, R, st, SPB, 0, 7, 1, 0, 0.01, 0.06), peakW = stepDb(L, R, st, SPB, 0, 7, 1, 0, sh == 2 ? 0.45 : 0.85, sh == 2 ? 0.55 : 0.97);
            const float msA = std::max(maxStep(L, st, L.size()), maxStep(R, st, R.size()));
            const float msB = std::max(maxStep(bL, st, bL.size()), maxStep(bR, st, bR.size()));
            printf("      Duck %s: on the beat %.1f dB, back %.1f dB, largest step %.4f (plain %.4f)\n",
                   sh == 0 ? "Soft" : (sh == 1 ? "Pump" : "Breath"), dip, peakW, msA, msB);
            CHECK(peakW - dip > 10.0 && msA <= 1.6f * msB && finite(L), sh == 0 ? "Duck Soft 100 %: dips > 10 dB on the beat, no click"
                  : (sh == 1 ? "Duck Pump 100 %: dips > 10 dB on the beat, no click" : "Duck Breath 100 %: low on the beat, full half-way, no click"));
        }
    }

    // (5) Steps mod source -> Cutoff.
    {
        const int m1s = P("Mod1 Src"), m1d = P("Mod1 Dest"), m1a = P("Mod1 Depth");
        auto run = [&](float glide, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a);
            a.set(m1s, chN(14, 16)); a.set(m1d, chN(3, 41)); a.set(m1a, 1.0f);   // Steps -> Cutoff, +100 % (1.64: 16 sources)
            a.set(iDiv, chN(kDiv4, 17)); a.set(iSteps, stepsN(2)); pattern(a, {0, 100}); a.set(iSeqGl, glide);
            a.chord(); a.render((int)SR * 6, L, R);
        };
        std::vector<float> L, R, gL, gR; run(0.0f, L, R); run(1.0f, gL, gR);
        const size_t st = (size_t)(SR * 2.0);
        auto bright = [&](const std::vector<float>& l, const std::vector<float>& r, int ph, double a0, double a1) {
            double s = 0.0; int n = 0;
            for (int k = 0; k < 8; ++k) if ((k & 1) == ph) { const size_t a = st + (size_t)((k + a0) * SPB); s += band(l, r, a, (size_t)((a1 - a0) * SPB), 2000.0, 8000.0); ++n; }
            return s / n;
        };
        const double lo = bright(L, R, 0, 0.3, 0.9), hi = bright(L, R, 1, 0.3, 0.9);
        const double glo = bright(gL, gR, 0, 0.1, 0.4), ghi = bright(gL, gR, 1, 0.1, 0.4);
        const double hlo = bright(L, R, 0, 0.1, 0.4), hhi = bright(L, R, 1, 0.1, 0.4);
        printf("      Steps -> Cutoff: 2-8 kHz step 0 %.1f dB, step 100 %.1f dB; 10-40 %% of a step: hard %.1f dB apart, Seq Glide 100 %.1f dB apart\n",
               lo, hi, hhi - hlo, ghi - glo);
        CHECK(hi - lo > 6.0, "Steps source: a route to Cutoff follows the step levels (> 6 dB brighter on the full step)");
        CHECK(std::fabs(ghi - glo) < std::fabs(hhi - hlo) - 2.0, "Seq Glide 100 %: the cutoff glides into each step (smaller jump)");
    }

    // (6) Euclid layers: the layer's onsets fall on the hits.
    {
        // Stars: CONSTELL on, Star Density 0 (no free stars), short stars; 5 hits of 16 at 1/8.
        auto stars = [&](int hits, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a);
            a.set(P("CONSTELL"), 1.0f); a.set(P("Star Density"), 0.0f); a.set(P("Star Level"), 1.0f);
            a.set(P("Star Length"), 0.0f);
            a.set(iDiv, chN(kDiv8, 17)); a.set(iEucSt, hitsN(hits));
            a.chord(); a.render((int)SR * 13, L, R);
        };
        std::vector<float> L, R, nL, nR, L2, R2; stars(5, L, R); stars(0, nL, nR); stars(5, L2, R2);
        std::vector<float> dL(L.size()), dR(R.size());
        for (size_t i = 0; i < L.size(); ++i) { dL[i] = L[i] - nL[i]; dR[i] = R[i] - nR[i]; }
        const size_t st = (size_t)(SR * 4.0);   // the pattern's first step (16 x 1/8 = 4 s at 120 BPM)
        const bool hit[16] = {1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0};
        double h = 0.0, o = 0.0; int nh = 0, no = 0;
        for (int k = 0; k < 32; ++k)
        {
            const double r = rmsOf(dL, dR, st + (size_t)(k * step8), st + (size_t)((k + 0.4) * step8));
            if (hit[k % 16]) { h += r * r; ++nh; } else { o += r * r; ++no; }
        }
        const double hd = db(std::sqrt(h / nh)), od = db(std::sqrt(o / no));
        printf("      Euc Stars 5/16: hit steps %.1f dB, other steps %.1f dB\n", hd, od);
        CHECK(hd > -70.0 && hd - od > 6.0, "Euc Stars 5 of 16: the stars start on the hits (>= 6 dB over the other steps)");
        CHECK(L == L2 && R == R2, "Euc Stars: deterministic (two renders bit-identical)");

        // Water drops: WATER on, Drops, no bed / waves / abyss / sonar; 4 hits of 16 at 1/8.
        auto water = [&](bool on, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a);
            a.set(P("WATER"), on ? 1.0f : 0.0f); a.set(P("Water Level"), 1.0f); a.set(P("Water Scene"), 0.0f);
            a.set(P("Bed"), 0.0f); a.set(P("Waves"), 0.0f); a.set(P("Abyss"), 0.0f); a.set(P("Sonar"), 0.0f);
            a.set(P("Drop Density"), 1.0f);
            a.set(iDiv, chN(kDiv8, 17)); a.set(iEucDr, hitsN(4));
            a.chord(); a.render((int)SR * 13, L, R);
        };
        std::vector<float> wL, wR, xL, xR; water(true, wL, wR); water(false, xL, xR);
        for (size_t i = 0; i < wL.size(); ++i) { dL[i] = wL[i] - xL[i]; dR[i] = wR[i] - xR[i]; }
        h = o = 0.0; nh = no = 0;
        for (int k = 0; k < 32; ++k)
        {
            const double r = rmsOf(dL, dR, st + (size_t)(k * step8), st + (size_t)((k + 0.4) * step8));
            if ((k % 4) == 0) { h += r * r; ++nh; } else { o += r * r; ++no; }
        }
        const double wh = db(std::sqrt(h / nh)), wo = db(std::sqrt(o / no));
        printf("      Euc Drops 4/16: hit steps %.1f dB, other steps %.1f dB\n", wh, wo);
        CHECK(wh > -70.0 && wh - wo > 6.0, "Euc Drops 4 of 16: the drops start on the hits (>= 6 dB over the other steps)");

        // Hawking sparks: Horizon 100, Sparks 100; Euc Sparks 4 hits vs Sparks 0.
        auto sparks = [&](float amount, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a);
            a.set(P("Horizon"), 1.0f); a.set(P("Sparks"), amount);
            a.set(iDiv, chN(kDiv8, 17)); a.set(iEucSp, hitsN(4));
            a.chord(); a.render((int)SR * 12, L, R);
        };
        std::vector<float> sL, sR, zL, zR; sparks(1.0f, sL, sR); sparks(0.0f, zL, zR);
        for (size_t i = 0; i < sL.size(); ++i) { dL[i] = sL[i] - zL[i]; dR[i] = sR[i] - zR[i]; }
        h = o = 0.0; nh = no = 0;
        const size_t s4 = (size_t)(SR * 4.0);
        for (int k = 0; k < 48; ++k)
        {
            const double r = rmsOf(dL, dR, s4 + (size_t)(k * step8), s4 + (size_t)((k + 0.4) * step8));
            if ((k % 4) == 0) { h += r * r; ++nh; } else { o += r * r; ++no; }
        }
        const double sh = db(std::sqrt(h / nh)), so = db(std::sqrt(o / no));
        printf("      Euc Sparks 4/16: hit steps %.1f dB, other steps %.1f dB\n", sh, so);
        CHECK(sh > -80.0 && sh - so > 3.0, "Euc Sparks 4 of 16: the sparks start on the hits (>= 3 dB over the other steps)");
    }

    // (7) Strum upgrades on ARP Init.
    {
        int arp = -1;
        { Inst p; for (int k = 0; k < p.numPrograms(); ++k) if (p.progName(k) == "ARP Init") arp = k; }
        auto strum = [&](std::initializer_list<std::pair<int, float>> s, std::vector<float>& L, std::vector<float>& R) {
            Inst a; a.prog(arp); a.playing = true; a.bpm = 120.0;
            for (auto& q : s) a.set(q.first, q.second);
            a.chord(); a.render((int)SR * 6, L, R);
        };
        std::vector<float> L0, R0; strum({}, L0, R0);
        const size_t st = (size_t)(SR * 1.0);
        const double base = db(rmsOf(L0, R0, st, L0.size()));
        // Arp Chance 0 at Strum 100 %: no step plays, so the chord tones (only voiced by a strum step) fall
        // silent: the render matches the one with Chord Level 0, while Arp Chance 100 does not. (The chord is
        // quiet in ARP Init next to the root, so a plain level or level-flux comparison is too weak.)
        const int iStrum = P("Strum"), iChLvl = P("Chord Level");
        std::vector<float> L, R, Lf, Rf, Lz, Rz;
        strum({{iStrum, 1.0f}}, Lf, Rf); strum({{iStrum, 1.0f}, {iArpCh, 0.0f}}, L, R);
        strum({{iStrum, 1.0f}, {iChLvl, 0.0f}}, Lz, Rz);
        const size_t st2 = (size_t)(SR * 3.0);
        const double full = db(rmsDiff(Lf, Lz, st2, Lf.size())), none = db(rmsDiff(L, Lz, st2, L.size()));
        printf("      Strum 100 %%, re Chord Level 0: Arp Chance 100 %.1f dB, Arp Chance 0 %.1f dB\n", full, none);
        CHECK(full - none > 30.0 && finite(L), "Arp Chance 0 %: no strum step plays (the chord tones fall silent at Strum 100 %)");
        bool allDiff = true, ok = true;
        for (int p = 1; p < 6; ++p)
        {
            std::vector<float> l, r; strum({{iArp, chN(p, 6)}}, l, r);
            const double d = db(rmsDiff(l, L0, st, l.size())) - base;
            allDiff = allDiff && d > -40.0;
            ok = ok && finite(l) && peak(l) < 1.0f;
        }
        CHECK(allDiff && ok, "Arp Pattern Converge / Diverge / Thumb / Pinky / Skip: each plays another order, finite, unclipped");
        std::vector<float> rl, rr, al, ar, hl, hr; strum({{iRatch, 1.0f}}, rl, rr); strum({{iAcc, 1.0f}}, al, ar); strum({{iHuman, 1.0f}}, hl, hr);
        const double dr = db(rmsDiff(rl, L0, st, rl.size())) - base, da = db(rmsDiff(al, L0, st, al.size())) - base,
                     dh = db(rmsDiff(hl, L0, st, hl.size())) - base;
        printf("      differences re ARP Init: Ratchet %.1f dB, Accent %.1f dB, Human %.1f dB\n", dr, da, dh);
        CHECK(dr > -40.0 && da > -40.0 && dh > -40.0 && finite(rl) && finite(al) && finite(hl) && peak(rl) < 1.0f,
              "Ratchet / Accent / Human change the strum, finite, unclipped");
    }

    // (8) Program change, scenes, project.
    {
        Inst a; a.prog(0); a.set(iGate, 0.7f); a.set(iEucSt, hitsN(3)); a.run(B);
        a.prog(1); a.run(B);
        CHECK(a.get(iGate) == 0.0f && a.get(iEucSt) == 0.0f, "a program change sets the program's rhythm (Init: off)");
        Inst b; b.prog(0); b.run(B);
        const int iSc = P("Scene"), iStore = P("STORE"), iGl = P("Scene Glide");
        b.set(iGl, 0.0f); b.set(iStore, 1.0f); b.set(iSc, chN(1, 9)); b.run(B);
        b.set(iGate, 0.8f); b.set(iSwing, 0.6f); b.run(B);
        b.set(iSc, chN(1, 9)); b.run(B * 4);
        CHECK(b.get(iGate) == 0.0f && b.get(iSwing) == 0.0f, "scenes store and recall the rhythm (it is the sound)");
        Inst c; c.prog(0);
        c.set(iGate, 0.55f); c.set(iDiv, chN(kDiv8, 17)); c.set(iSteps, stepsN(7)); c.set(iSwing, 0.4f); c.set(iEucDr, hitsN(5));
        c.set(iDuck, 0.3f); c.set(iArp, chN(2, 6)); c.set(iStep1 + 3, 0.25f); c.run(B);
        auto ch = c.chunk();
        Inst d; d.load(ch); d.run(B);
        bool same = true;
        for (int i = iGate; i <= iStep1 + 15; ++i) same = same && std::fabs(d.get(i) - c.get(i)) < 1e-6f;
        CHECK(same, "project round trip: every rhythm value comes back");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(0); r.run(B);
            auto rc = r.chunk();
            Inst e; e.set(iGate, 0.9f); e.set(iDuck, 0.9f); e.load(rc); e.run(B);
            bool d0 = true;
            Inst f;
            for (int i = iGate; i <= iStep1 + 15; ++i) d0 = d0 && std::fabs(e.get(i) - f.get(i)) < 1e-6f;
            CHECK(d0, "a 1.60 project loads every rhythm parameter at its default (off)");
        }
        else printf("      (no 1.60 reference: old-project check skipped)\n");
    }

    // (9) Block sizes (free grid: transport stopped) and CPU.
    {
        auto run = [&](int bs, std::vector<float>& L, std::vector<float>& R) {
            Inst a; a.prog(0); a.playing = false;
            a.set(iGate, 1.0f); a.set(iDuck, 0.6f); a.set(iSwing, 0.5f);
            a.chord(); a.render((int)SR * 4, L, R, bs);
        };
        std::vector<float> L1, R1, L2, R2; run(128, L1, R1); run(37, L2, R2);
        const double sig = db(rmsOf(L1, R1, 0, L1.size())), dif = db(rmsDiff(L1, L2, 0, L1.size()));
        printf("      blocks 128 vs 37 (stopped): difference %.1f dB re the signal\n", dif - sig);
        CHECK(dif - sig < -80.0, "free grid: block-size independent (difference < -80 dB)");
        struct Arg { bool on; };
        auto job = [](void* p) {
            const bool on = ((Arg*)p)->on;
            Inst a; a.prog(0); a.playing = true;
            if (on)
            {
                a.set(iGate, 1.0f); a.set(iDuck, 0.5f); a.set(iHuman, 0.5f); a.set(iSwing, 0.4f);
                a.set(P("CONSTELL"), 1.0f); a.set(iEucSt, hitsN(5)); a.set(P("Mod1 Src"), 1.0f);
                a.set(P("Mod1 Dest"), chN(3, 41)); a.set(P("Mod1 Depth"), 0.6f);
            }
            a.chord(); a.run((int)SR * 20);
        };
        Arg off{false}, on{true};
        double tOff = 1e9, tOn = 1e9;
        for (int r = 0; r < 3; ++r) { tOff = std::min(tOff, secondsOf(job, &off)); tOn = std::min(tOn, secondsOf(job, &on)); }
        printf("      CPU 20 s: plain %.3f s, gate + duck + Euclid stars + Steps route %.3f s (x%.2f)\n", tOff, tOn, tOn / tOff);
        CHECK(tOn / tOff <= 1.25, "CPU (desktop): everything on <= x1.25 the plain drone");
    }
    return finish();
}
