// 1.64 harness: the phase 3b extras - Mut Dir (directional MUTATE), the Tide mod source, Endless
// (Shepard-Risset) and Satellite (slow melodic line; NebulaSky.h).
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: skytest <nebula.dll> [<1.63 nebula_ref.dll> | -]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/skytest.cpp -o <tmp>/skytest.exe
//
// (1) layout: 11 parameters appended after Init Layer (Mut Dir .. Sat Range), defaults (every one off), value
//     texts; 16 mod sources, "Tide" the last;
// (2) at rest: Endless / Satellite 0 with their other settings changed, the Tide settings with no route and Mut
//     Dir alone change nothing, bit for bit;
// (3) Endless: adds sound, finite, unclipped, near the Water stage's level; Glide Rise: the bell's centre moves
//     up an octave in Endless Time (the component at C5 + 6 st is >= 10 dB over C5 half-way, the other way
//     round at a whole octave); Fall goes the other way; Scale: it holds on key notes (Eb over E); no click
//     at the octave wraps; deterministic;
// (4) Satellite: adds sound; a new note every Sat Pace; >= 90 % of its notes are key notes (C minor
//     pentatonic); Mute Stars mutes it; it fades after the release (>= 40 dB in 6 s);
// (5) Tide: routed to Cutoff, 0 at the start, the largest change a quarter tide later (Tide Time 1 min: 15 s);
//     Tide Bars 8 on the song position: block-size independent and the same at the same bar;
// (6) Mut Dir: Darker / Brighter move Cutoff and Air down / up and the spectrum's centroid with them; Wider
//     raises Spread and Rev Size; Calmer / Livelier lower / raise LFO Rate and Drive; Lock Filter keeps Cutoff;
//     MUT BACK undoes a directional press; Random = the 1.63 press (with the reference: five presses give the
//     same parameters);
// (7) programs and project: a program change sets Endless / Satellite / Tide (Init: off) and keeps Mut Dir;
//     a scene stores Endless but not Mut Dir; project round trip; a 1.63 project loads them at default;
// (8) block sizes 128 / 37 / random (< -80 dB), Endless + Satellite on / off without click, CPU (desktop):
//     both on <= x1.25 the plain drone.
#include "nebharness.h"

static double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }
static double rmsOf(const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = a; i < b && i < L.size(); ++i) { s += (double)L[i] * L[i] + (double)R[i] * R[i]; ++n; }
    return n ? std::sqrt(s / (2.0 * (double)n)) : 0.0;
}
static std::vector<float> sub(const std::vector<float>& a, const std::vector<float>& b)
{
    std::vector<float> d(std::min(a.size(), b.size()));
    for (size_t i = 0; i < d.size(); ++i) d[i] = a[i] - b[i];
    return d;
}
// High band (2..8 kHz) re the whole signal, dB.
static double hf(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t n)
{
    return band(L, R, from, n, 2000.0, 8000.0) - band(L, R, from, n, 40.0, 16000.0);
}

static int iDir, iTideT, iTideB, iEnd, iEndDir, iEndT, iEndM, iSat, iPace, iGlide, iRange, iInit;
static int iRevMix, iDlyMix, iRoot, iScale, iTuning;

static void dry(Inst& a)
{
    a.prog(0);
    a.set(iRevMix, 0.0f); a.set(iDlyMix, 0.0f);
}
// C minor pentatonic, Equal tuning.
static void pent(Inst& a) { a.set(iRoot, 0.0f); a.set(iScale, chN(5, 6)); a.set(iTuning, 0.0f); }

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "skytest <nebula.dll> [<1.63 nebula_ref.dll> | -]");
    iDir = P("Mut Dir"); iTideT = P("Tide Time"); iTideB = P("Tide Bars"); iEnd = P("Endless"); iEndDir = P("Endless Dir");
    iEndT = P("Endless Time"); iEndM = P("Endless Mode"); iSat = P("Satellite"); iPace = P("Sat Pace"); iGlide = P("Sat Glide");
    iRange = P("Sat Range"); iInit = P("Init Layer");
    iRevMix = P("Rev Mix"); iDlyMix = P("Dly Mix"); iRoot = P("Root"); iScale = P("Scale"); iTuning = P("Tuning");
    const int S = (int)SR;
    const int iM1S = P("Mod1 Src"), iM1D = P("Mod1 Dest"), iM1A = P("Mod1 Depth");
    const int nSrc = 16, nDst = 64;   // 1.80: 64 destinations

    // (1) Layout, defaults, texts.
    {
        Inst a; a.prog(0);
        CHECK(iDir == iInit + 1 && iRange == iInit + 11 && a.e->numParams >= iInit + 12,
              "11 parameters appended after Init Layer (Mut Dir .. Sat Range)");
        const bool def = a.get(iDir) == 0.0f && std::fabs(a.get(iTideT) - logN(10.0f, 1.0f, 60.0f)) < 1e-5f && a.get(iTideB) == 0.0f
                         && a.get(iEnd) == 0.0f && a.get(iEndDir) == 0.0f && std::fabs(a.get(iEndT) - logN(20.0f, 4.0f, 120.0f)) < 1e-5f
                         && a.get(iEndM) == 0.0f && a.get(iSat) == 0.0f && std::fabs(a.get(iPace) - logN(6.0f, 1.0f, 30.0f)) < 1e-5f
                         && std::fabs(a.get(iGlide) - 0.4f) < 1e-6f && std::fabs(a.get(iRange) - 0.5f) < 1e-6f;
        CHECK(def, "defaults: Mut Dir Random, Tide 10 min Free, Endless 0 (Rise, 20 s, Glide), Satellite 0 (6 s, 40 %, 2 Oct)");
        const std::string t0 = a.textNow(iDir), t1 = a.textNow(iTideT), t2 = a.textNow(iTideB), t3 = a.textNow(iEnd),
                          t4 = a.textNow(iEndT), t5 = a.textNow(iSat), t6 = a.textNow(iPace), t7 = a.textNow(iGlide), t8 = a.textNow(iRange);
        printf("      texts: %s | %s | %s | %s | %s | %s | %s | %s | %s\n", t0.c_str(), t1.c_str(), t2.c_str(), t3.c_str(), t4.c_str(),
               t5.c_str(), t6.c_str(), t7.c_str(), t8.c_str());
        a.set(iDir, chN(1, 6)); a.set(iEnd, 0.5f); a.set(iGlide, 0.0f); a.set(iTideB, chN(1, 7));
        const std::string u0 = a.text(iDir), u1 = a.text(iEnd), u2 = a.text(iGlide), u3 = a.text(iTideT), u4 = a.text(iTideB);
        printf("      texts: %s | %s | %s | %s | %s\n", u0.c_str(), u1.c_str(), u2.c_str(), u3.c_str(), u4.c_str());
        CHECK(t0 == "Random" && t1.find("Tide") != std::string::npos && t1.find("10 min") != std::string::npos && t2 == "Free"
              && t3 == "Off" && t4.find("Slow") != std::string::npos && t5 == "Off" && t6.find("Slow") != std::string::npos
              && t7.find("Glide") != std::string::npos && t8 == "2 Oct" && u0 == "Darker" && u1.find("Endless") != std::string::npos
              && u2 == "Steps" && u3.find("Free:") == 0 && u4 == "8 Bars",
              "value texts: Random, \"Tide 10 min\", Free, Off, \"Slow 20 s\", Off, \"Slow 6.0 s\", \"Glide 40 %\", 2 Oct, Darker, Steps, \"Free: ...\" while synced");
        a.set(iM1S, chN(15, nSrc));
        const std::string s = a.text(iM1S);
        CHECK(s == "Tide", "16 mod sources, the last is Tide");
    }

    // (2) At rest: nothing changes.
    {
        Inst a, b; dry(a); dry(b);
        b.set(iTideT, 0.9f); b.set(iTideB, chN(3, 7)); b.set(iEndDir, 1.0f); b.set(iEndT, 0.1f); b.set(iEndM, 1.0f);
        b.set(iPace, 0.2f); b.set(iGlide, 0.9f); b.set(iRange, 1.0f); b.set(iDir, chN(4, 6));
        a.playing = b.playing = true;
        a.chord(); b.chord();
        std::vector<float> aL, aR, bL, bR;
        a.render(S * 3, aL, aR); b.render(S * 3, bL, bR);
        CHECK(aL == bL && aR == bR, "Endless / Satellite 0, no Tide route, Mut Dir alone: nothing changes, bit for bit");
    }

    std::vector<float> oL, oR;
    { Inst a; dry(a); pent(a); a.chord(); a.render(S * 24, oL, oR); }
    const double drone = db(rmsOf(oL, oR, S, S * 6));

    // (3) Endless.
    {
        Inst a; dry(a); pent(a); a.set(iEnd, 1.0f); a.set(iEndT, logN(8.0f, 4.0f, 120.0f)); a.chord();
        std::vector<float> L, R; a.render(S * 24, L, R);
        const auto dL = sub(L, oL), dR = sub(R, oR);
        const double add = db(rmsOf(dL, dR, S, S * 6)) - drone;
        Inst w; dry(w); pent(w); w.set(P("WATER"), 1.0f); w.chord();
        std::vector<float> wL, wR; w.render(S * 6, wL, wR);
        const double wat = db(rmsOf(sub(wL, oL), sub(wR, oR), S, S * 6)) - drone;
        printf("      Endless 100 %%: %.1f dB re the drone (Water %.1f dB), peak %.3f\n", add, wat, std::max(peak(L), peak(R)));
        CHECK(add > -30.0 && std::fabs(add - wat) < 10.0 && finite(L) && peak(L) < 1.0f && peak(R) < 1.0f,
              "Endless adds sound near the Water stage's level (within 10 dB), finite, unclipped");
        // C1 = 32.70 Hz; components at C1 x 2^(j + t / 8 s). Probe C5 (523.25) and F#5 (740.0) half-way (t = 4 s)
        // and a whole octave on (t = 8 s and 16 s).
        const size_t n = 4096;
        auto at = [&](double t, double hz) { return tone(dL, dR, (size_t)(t * SR) - n / 2, n, hz); };
        const double h1 = at(4.0, 740.0) - at(4.0, 523.25), w1 = at(8.0, 523.25) - at(8.0, 740.0), w2 = at(16.0, 523.25) - at(16.0, 740.0);
        printf("      Rise: half-way F#5 over C5 %.1f dB; one octave on C5 over F#5 %.1f dB, two octaves %.1f dB\n", h1, w1, w2);
        CHECK(h1 >= 10.0 && w1 >= 10.0 && w2 >= 10.0, "Endless Rise: the components glide up an octave in Endless Time, again and again");
        float worst = 0.0f;
        for (int k = 1; k <= 2; ++k) worst = std::max(worst, maxStep(dL, (size_t)(k * 8 * S) - 2000, (size_t)(k * 8 * S) + 2000));
        // The same spectrum a quarter second earlier (the bell moves 3 % of an octave in that time).
        float typical = 0.0f;
        for (int k = 1; k <= 2; ++k) typical = std::max(typical, maxStep(dL, (size_t)(k * 8 * S - S / 4) - 2000, (size_t)(k * 8 * S - S / 4) + 2000));
        printf("      largest step at the octave wraps %.5f, a quarter second before %.5f\n", worst, typical);
        CHECK(worst <= 1.6f * typical + 1e-5f, "no click at the octave wraps");
        Inst b; dry(b); pent(b); b.set(iEnd, 1.0f); b.set(iEndT, logN(8.0f, 4.0f, 120.0f)); b.set(iEndDir, 1.0f); b.chord();
        std::vector<float> bL, bR; b.render(S * 6, bL, bR);
        const auto eL = sub(bL, oL), eR = sub(bR, oR);
        // Fall: t = 4 s is half an octave down: C1 x 2^(j - 0.5): F#4 x 2 = F#5 again but from above; probe the
        // quarter: t = 2 s = -3 st: A4 (440) over C5.
        const double f1 = tone(eL, eR, (size_t)(2.0 * SR) - n / 2, n, 440.0) - tone(eL, eR, (size_t)(2.0 * SR) - n / 2, n, 523.25);
        const double r1 = at(2.0, 622.25) - at(2.0, 523.25);
        printf("      Fall: a quarter on, A4 over C5 %.1f dB (Rise: Eb5 over C5 %.1f dB)\n", f1, r1);
        CHECK(f1 >= 10.0 && r1 >= 10.0, "Endless Fall glides the other way");
        Inst c; dry(c); pent(c); c.set(iEnd, 1.0f); c.set(iEndT, logN(10.0f, 4.0f, 120.0f)); c.set(iEndM, 1.0f); c.chord();
        std::vector<float> cL, cR; c.render(S * 6, cL, cR);
        const auto gL = sub(cL, oL), gR = sub(cR, oR);
        // Scale: 5 notes an octave, 2 s each; degree 1 (Eb) held at t = 2.0 .. 3.5 s.
        const double sc = tone(gL, gR, (size_t)(2.8 * SR) - n / 2, n, 622.25) - tone(gL, gR, (size_t)(2.8 * SR) - n / 2, n, 659.26);
        printf("      Scale: on degree 2, Eb5 over E5 %.1f dB\n", sc);
        CHECK(sc >= 10.0, "Endless Scale holds on key notes (Eb over E in C minor pentatonic)");
        Inst d; dry(d); pent(d); d.set(iEnd, 1.0f); d.set(iEndT, logN(8.0f, 4.0f, 120.0f)); d.chord();
        std::vector<float> L2, R2; d.render(S * 24, L2, R2);
        CHECK(L2 == L && R2 == R, "deterministic: two runs equal");
    }

    // (4) Satellite.
    {
        Inst a; dry(a); pent(a); a.set(iSat, 1.0f); a.set(iPace, logN(2.0f, 1.0f, 30.0f)); a.set(iGlide, 0.0f); a.chord();
        std::vector<float> L, R; a.render(S * 24, L, R);
        const auto dL = sub(L, oL), dR = sub(R, oR);
        const double add = db(rmsOf(dL, dR, S, S * 20)) - drone;
        printf("      Satellite 100 %%: %.1f dB re the drone, peak %.3f\n", add, std::max(peak(L), peak(R)));
        CHECK(add > -30.0 && finite(L) && peak(L) < 1.0f && peak(R) < 1.0f, "Satellite adds sound, finite, unclipped");
        // Each 2 s note: the strongest of the semitones D4 .. D7 in the second half of the note.
        static const bool inKey[12] = {true, false, false, true, false, true, false, true, false, false, true, false};
        int notes = 0, keyed = 0, changes = 0, prev = -1, rests = 0;
        const size_t n = 16384;
        for (int k = 1; k < 11; ++k)
        {
            const size_t from = (size_t)((2.0 * k + 0.9) * SR);
            const double tot = db(rmsOf(dL, dR, from, from + n));
            if (tot - drone < -45.0) { ++rests; continue; }
            int best = -1; double bv = -1e9;
            for (int m = 62; m <= 98; ++m)
            {
                const double v = tone(dL, dR, from, n, 440.0 * std::pow(2.0, (m - 69) / 12.0));
                if (v > bv) { bv = v; best = m; }
            }
            ++notes;
            if (inKey[best % 12]) ++keyed;
            if (best != prev) ++changes;
            prev = best;
        }
        printf("      Satellite: %d notes (%d rests), %d in key, %d changes\n", notes, rests, keyed, changes);
        CHECK(notes >= 7 && keyed * 10 >= notes * 9 && changes >= 4, "Satellite walks the key's notes (>= 90 % key notes, a new note every Sat Pace)");
        Inst b; dry(b); b.set(iSat, 1.0f); b.chord(); b.run(S * 3); b.chordOff();
        Inst c; dry(c); c.chord(); c.run(S * 3); c.chordOff();
        std::vector<float> bL, bR, cL, cR; b.render(S * 8, bL, bR); c.render(S * 8, cL, cR);
        const auto eL = sub(bL, cL), eR = sub(bR, cR);
        const double e0 = db(rmsOf(eL, eR, 0, S / 4)), e1 = db(rmsOf(eL, eR, (size_t)(6 * S), (size_t)(7 * S)));
        printf("      after the release: %.1f dB, 6 s later %.1f dB\n", e0, e1);
        CHECK(e1 - e0 < -40.0, "Satellite fades after the release (>= 40 dB down in 6 s)");
        Inst m; dry(m); m.set(iSat, 1.0f); m.set(P("Mute Stars"), 1.0f); m.chord();
        std::vector<float> mL, mR, pL, pR; m.render(S * 6, mL, mR);
        Inst p; dry(p); p.chord(); p.render(S * 6, pL, pR);
        const double res = db(rmsOf(sub(mL, pL), sub(mR, pR), (size_t)(4 * S), (size_t)(6 * S))) - drone;
        printf("      Mute Stars with Satellite 100 %%: %.1f dB re the drone\n", res);
        CHECK(res < -60.0, "Mute Stars mutes the Satellite too");
    }

    // (5) Tide.
    {
        auto run = [&](bool route, int bs, bool sync, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.playing = sync;
            if (route) { a.set(iM1S, chN(15, nSrc)); a.set(iM1D, chN(3, nDst)); a.set(iM1A, 0.0f); a.set(iM1A, 1.0f); }
            a.set(iTideT, logN(1.0f, 1.0f, 60.0f));
            if (sync) a.set(iTideB, chN(1, 7));
            a.chord(); a.render(S * 20, L, R, bs);
        };
        std::vector<float> L0, R0, L1, R1;
        run(false, 128, false, L0, R0); run(true, 128, false, L1, R1);
        const double sig = db(rmsOf(L0, R0, S, 20 * S));
        const double d0 = db(rmsOf(sub(L1, L0), sub(R1, R0), (size_t)(S / 4), (size_t)(S / 2))) - sig;
        const double d1 = db(rmsOf(sub(L1, L0), sub(R1, R0), (size_t)(14 * S), (size_t)(16 * S))) - sig;
        const double c0 = hf(L0, R0, (size_t)(15 * S), 4096), c1 = hf(L1, R1, (size_t)(15 * S), 4096);
        printf("      Tide 1 min -> Cutoff: at 0.3 s %.1f dB, at 15 s %.1f dB re the signal; 2-8 kHz share %.1f -> %.1f dB\n", d0, d1, c0, c1);
        CHECK(d1 - d0 > 15.0 && c1 > c0 + 3.0,"Tide -> Cutoff: 0 at the start, the filter wide open a quarter tide (15 s) later");
        std::vector<float> L2, R2, L3, R3, L4, R4;
        run(true, 128, true, L2, R2); run(true, -1, true, L3, R3); run(false, 128, true, L4, R4);
        const double s2 = db(rmsOf(L2, R2, 0, L2.size()));
        const double dd = db(rmsOf(sub(L2, L3), sub(R2, R3), 0, L2.size())) - s2;
        const double cz = hf(L2, R2, (size_t)(S / 4), 4096) - hf(L4, R4, (size_t)(S / 4), 4096);
        const double cq = hf(L2, R2, (size_t)(4 * S), 4096) - hf(L4, R4, (size_t)(4 * S), 4096);
        printf("      Tide Bars 8 (16 s at 120 BPM): blocks 128 vs random %.1f dB; 2-8 kHz share over no route at 0.25 s %.1f dB, at 4 s %.1f dB\n", dd, cz, cq);
        CHECK(dd < -80.0 && cq > cz + 3.0,"Tide Bars on the song position: block-size independent, a quarter tide in 2 bars");
    }

    // (6) Mut Dir.
    {
        const int iMut = P("MUTATE"), iAmt = P("Mutate Amt"), iCut = P("Cutoff"), iAir = P("Air"), iSpr = P("Spread"),
                  iRs = P("Rev Size"), iLr = P("LFO Rate"), iDrv = P("Tape Drive"), iBack = P("MUT BACK"), iLockF = P("Lock Filter");
        auto press = [&](Inst& in) { in.set(iMut, in.get(iMut) >= 0.5f ? 0.0f : 1.0f); in.run(B); };
        auto dirTest = [&](int dir, int p, bool up) {
            Inst a; a.prog(0); a.set(iAmt, 0.6f); a.set(iDir, chN(dir, 6)); a.run(B);
            bool ok = true;
            for (int k = 0; k < 4; ++k)
            {
                const float v0 = a.get(p);
                press(a);
                const float v1 = a.get(p);
                ok = ok && (up ? v1 > v0 : v1 < v0);
            }
            return ok;
        };
        const bool dk = dirTest(1, iCut, false) && dirTest(1, iAir, false), br = dirTest(2, iCut, true) && dirTest(2, iAir, true);
        const bool wd = dirTest(3, iSpr, true) && dirTest(3, iRs, true);
        const bool cm = dirTest(4, iLr, false) && dirTest(4, iDrv, false), lv = dirTest(5, iLr, true) && dirTest(5, iDrv, true);
        printf("      four presses each: Darker %d, Brighter %d, Wider %d, Calmer %d, Livelier %d\n", dk, br, wd, cm, lv);
        CHECK(dk && br && wd && cm && lv, "every press leans its way: Darker / Brighter (Cutoff, Air), Wider (Spread, Rev Size), Calmer / Livelier (LFO Rate, Drive)");
        auto bright = [&](int dir) {
            Inst a; dry(a); a.set(iAmt, 0.8f); a.set(iDir, chN(dir, 6)); a.run(B);
            for (int k = 0; k < 3; ++k) press(a);
            a.chord();
            std::vector<float> L, R; a.render(S * 3, L, R);
            return hf(L, R, (size_t)(2 * S), 8192);
        };
        // The same presses (the same random part): only the direction differs.
        Inst z; dry(z); z.chord(); std::vector<float> zL, zR; z.render(S * 3, zL, zR);
        const double c0 = hf(zL, zR, (size_t)(2 * S), 8192), cd = bright(1), cb = bright(2);
        printf("      2-8 kHz share: Init %.1f dB, three Darker presses %.1f dB, three Brighter presses %.1f dB\n", c0, cd, cb);
        CHECK(cb - cd > 10.0 && cd < c0, "Darker / Brighter presses move the spectrum down / up (the same presses: >= 10 dB apart in 2-8 kHz)");
        Inst l; l.prog(0); l.set(iAmt, 1.0f); l.set(iDir, chN(1, 6)); l.set(iLockF, 1.0f); l.run(B);
        const float cut = l.get(iCut), air = l.get(iAir);
        press(l); press(l);
        CHECK(l.get(iCut) == cut && l.get(iAir) == air, "Lock Filter: Darker leaves Cutoff and Air as they are");
        Inst u; u.prog(0); u.set(iAmt, 0.7f); u.set(iDir, chN(2, 6)); u.run(B);
        const int np = u.e->numParams;
        std::vector<float> before(np);
        for (int i = 0; i < np; ++i) before[i] = u.get(i);
        press(u);
        const bool moved = u.get(iCut) != before[iCut];
        u.set(iBack, u.get(iBack) >= 0.5f ? 0.0f : 1.0f); u.run(B);
        bool back = true;
        for (int i = 0; i < np; ++i)
            if (i != iMut && i != iBack && i != P("MUT FWD") && std::fabs(u.get(i) - before[i]) > 1e-6f) back = false;
        CHECK(moved && back, "MUT BACK undoes a directional press");
        if (g_ref)
        {
            Inst a, r(g_ref); a.prog(0); r.prog(0); a.set(iAmt, 0.7f); r.set(iAmt, 0.7f);
            for (int k = 0; k < 5; ++k) { press(a); press(r); }
            const int nr = r.e->numParams;
            bool same = true;
            for (int i = 0; i < nr; ++i)
            {
                const bool src = i >= iM1S && i < iM1S + 24 && (i - iM1S) % 3 == 0;   // 16 sources now (normalised / 15)
                if (src ? a.textNow(i) != r.textNow(i) : a.get(i) != r.get(i)) { same = false; printf("      differs: %d\n", i); }
            }
            CHECK(same, "Mut Dir Random: five presses give the same parameters as 1.63");
        }
        else printf("      (no 1.63 reference: the Random press comparison skipped)\n");
    }

    // (7) Programs, scenes, project.
    {
        Inst a; a.prog(0); a.set(iEnd, 0.7f); a.set(iSat, 0.6f); a.set(iTideT, 0.3f); a.set(iDir, chN(3, 6)); a.run(B);
        a.prog(5); a.run(B); a.prog(0); a.run(B);
        CHECK(a.get(iEnd) == 0.0f && a.get(iSat) == 0.0f && std::fabs(a.get(iTideT) - logN(10.0f, 1.0f, 60.0f)) < 1e-5f
              && std::fabs(a.get(iDir) - chN(3, 6)) < 1e-6f,
              "a program change sets Endless / Satellite / Tide (Init: off) and keeps Mut Dir");
        Inst e; e.prog(0); e.run(B);
        const int iSc = P("Scene"), iStore = P("STORE"), iGl = P("Scene Glide");
        e.set(iGl, 0.0f); e.set(iEnd, 0.4f); e.set(iDir, chN(2, 6)); e.set(iStore, 1.0f); e.set(iSc, chN(1, 9)); e.run(B);
        e.set(iEnd, 0.9f); e.set(iDir, chN(5, 6)); e.run(B);
        e.set(iSc, chN(1, 9)); e.run(B * 4);
        CHECK(std::fabs(e.get(iEnd) - 0.4f) < 1e-4f && std::fabs(e.get(iDir) - chN(5, 6)) < 1e-6f,
              "a scene recalls Endless (the sound) but not Mut Dir (a MUTATE setting)");
        Inst c; c.prog(0);
        c.set(iDir, chN(4, 6)); c.set(iTideT, 0.25f); c.set(iTideB, chN(4, 7)); c.set(iEnd, 0.33f); c.set(iEndDir, 1.0f);
        c.set(iEndT, 0.6f); c.set(iEndM, 1.0f); c.set(iSat, 0.45f); c.set(iPace, 0.7f); c.set(iGlide, 0.1f); c.set(iRange, 1.0f); c.run(B);
        auto ch = c.chunk();
        Inst d; d.load(ch); d.run(B);
        bool same = true;
        for (int i = iDir; i <= iRange; ++i) same = same && std::fabs(d.get(i) - c.get(i)) < 1e-6f;
        CHECK(same, "project round trip: Mut Dir and every extra come back");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(0); r.run(B);
            auto rc = r.chunk();
            Inst x; x.set(iEnd, 0.8f); x.set(iSat, 0.9f); x.set(iDir, 1.0f); x.load(rc); x.run(B);
            Inst f;
            bool d0 = true;
            for (int i = iDir; i <= iRange; ++i) d0 = d0 && std::fabs(x.get(i) - f.get(i)) < 1e-6f;
            CHECK(d0, "a 1.63 project loads Mut Dir and every extra at its default (off)");
        }
        else printf("      (no 1.63 reference: old-project check skipped)\n");
    }

    // (8) Block sizes, on / off click, CPU.
    {
        auto run = [&](int bs, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); pent(a); a.set(iEnd, 0.8f); a.set(iEndT, logN(5.0f, 4.0f, 120.0f)); a.set(iEndM, 1.0f);
            a.set(iSat, 1.0f); a.set(iPace, logN(1.5f, 1.0f, 30.0f)); a.chord(); a.render(S * 8, L, R, bs);
        };
        std::vector<float> L1, R1, L2, R2, L3, R3; run(128, L1, R1); run(37, L2, R2); run(-1, L3, R3);
        const double sig = db(rmsOf(L1, R1, 0, L1.size()));
        const double d2 = db(rmsOf(sub(L1, L2), sub(R1, R2), 0, L1.size())) - sig, d3 = db(rmsOf(sub(L1, L3), sub(R1, R3), 0, L1.size())) - sig;
        printf("      blocks 128 vs 37: %.1f dB, vs random: %.1f dB re the signal\n", d2, d3);
        CHECK(d2 < -80.0 && d3 < -80.0, "block-size independent (difference < -80 dB)");
        Inst a; dry(a); a.chord(); a.run(S * 2);
        std::vector<float> L, R, P0, Q0;
        a.set(iEnd, 1.0f); a.set(iSat, 1.0f); a.render(S, L, R); a.set(iEnd, 0.0f); a.set(iSat, 0.0f); a.render(S, L, R);
        a.set(iEnd, 1.0f); a.set(iSat, 1.0f); a.render(S, L, R);
        Inst b; dry(b); b.chord(); b.run(S * 2); b.render(S * 3, P0, Q0);
        printf("      Endless + Satellite on / off / on: largest step %.4f (plain %.4f)\n", maxStep(L, 0, L.size()), maxStep(P0, 0, P0.size()));
        CHECK(maxStep(L, 0, L.size()) <= 1.6f * maxStep(P0, 0, P0.size()) + 1e-4f, "Endless + Satellite on / off without click");
        struct Arg { bool on; };
        auto job = [](void* p) {
            const bool on = ((Arg*)p)->on;
            Inst a; a.prog(0); a.playing = true;
            if (on) { a.set(iEnd, 1.0f); a.set(iEndM, 1.0f); a.set(iSat, 1.0f); }
            a.chord(); a.run((int)SR * 20);
        };
        Arg off{false}, on{true};
        double tOff = 1e9, tOn = 1e9;
        for (int r = 0; r < 3; ++r) { tOff = std::min(tOff, secondsOf(job, &off)); tOn = std::min(tOn, secondsOf(job, &on)); }
        printf("      CPU 20 s: plain %.3f s, Endless + Satellite %.3f s (x%.2f)\n", tOff, tOn, tOn / tOff);
        CHECK(tOn / tOff <= 1.25, "CPU (desktop): Endless + Satellite on <= x1.25 the plain drone");
    }
    return finish();
}
