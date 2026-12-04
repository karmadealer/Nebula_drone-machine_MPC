// 1.62 harness: the Cosmos stage (whistlers, magnetosphere chorus, pulsar, cosmic hiss, radio static;
// NebulaCosmos.h), Mute Cosmos and the CSM programs.
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: cosmostest <nebula.dll> [<1.61 nebula_ref.dll> | -]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/cosmostest.cpp -o <tmp>/cosmostest.exe
//
// (1) layout: 15 Cosmos parameters appended after Step 16, Mute Cosmos last; defaults (COSMOS Off), texts;
// (2) at rest: every Cosmos setting with COSMOS Off changes nothing, bit for bit;
// (3) COSMOS on: each layer alone adds sound (whistlers, chorus, pulsar, hiss, static), finite, unclipped,
//     the default mix at a level near the Water stage's; deterministic (two runs equal);
// (4) in key: the tuned hiss peaks on key notes (>= 8 dB over the neighbouring semitone);
// (5) pulsar: free 4 Hz = 4 clicks a second; Euc Pulsar 4 of 16 on the song grid: the hit steps >= 10 dB over
//     the others;
// (6) the stage follows the drone: after the notes are released it fades (>= 40 dB down in 6 s);
// (7) Mute Cosmos: like COSMOS Off once faded, no click; pad note +21 toggles it; not part of a scene;
// (8) programs: the six CSM programs after BHL (156-161), CSM Init plays the stage, a program change sets it
//     (Init: Off); scenes store it, project round trip, a 1.61 project loads it at default;
// (9) block-size independence (blocks 128 / 37 / random < -80 dB), COSMOS on / off without click, CPU
//     (desktop): every layer on <= x1.25 the plain drone.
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

static int iOn, iLvl, iKey, iWid, iWhis, iFall, iCho, iRise, iPuls, iRate, iEuc, iPTone, iHiss, iStat, iTone, iMute;
static int iRevMix, iDlyMix, iStep16;

static void dry(Inst& a)
{
    a.prog(0);
    a.set(iRevMix, 0.0f); a.set(iDlyMix, 0.0f);
}
// Only one layer (the others at 0).
static void only(Inst& a, int layer)
{
    a.set(iOn, 1.0f);
    a.set(iWhis, 0.0f); a.set(iCho, 0.0f); a.set(iPuls, 0.0f); a.set(iHiss, 0.0f); a.set(iStat, 0.0f);
    if (layer >= 0) a.set(layer, 1.0f);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "cosmostest <nebula.dll> [<1.61 nebula_ref.dll> | -]");
    iOn = P("COSMOS"); iLvl = P("Cosmos Level"); iKey = P("Cosmos Key"); iWid = P("Cosmos Width"); iWhis = P("Whistlers");
    iFall = P("Whistle Fall"); iCho = P("Mag Chorus"); iRise = P("Chorus Rise"); iPuls = P("Pulsar"); iRate = P("Pulsar Rate");
    iEuc = P("Euc Pulsar"); iPTone = P("Pulsar Tone"); iHiss = P("Cosmic Hiss"); iStat = P("Radio Static"); iTone = P("Cosmos Tone");
    iMute = P("Mute Cosmos"); iRevMix = P("Rev Mix"); iDlyMix = P("Dly Mix"); iStep16 = P("Step 16");
    const int S = (int)SR;

    // (1) Layout, defaults, texts.
    {
        Inst a; a.prog(0);
        CHECK(iOn == iStep16 + 1 && iTone == iStep16 + 15 && iMute == iStep16 + 16 && a.e->numParams >= iStep16 + 17,
              "15 Cosmos parameters appended after Step 16 (COSMOS .. Cosmos Tone), Mute Cosmos last");
        const bool def = a.get(iOn) == 0.0f && std::fabs(a.get(iLvl) - 0.7f) < 1e-6f && std::fabs(a.get(iKey) - 0.8f) < 1e-6f
                         && std::fabs(a.get(iWhis) - 0.4f) < 1e-6f && std::fabs(a.get(iCho) - 0.3f) < 1e-6f && a.get(iPuls) == 0.0f
                         && std::fabs(a.get(iRate) - chN(2, 8)) < 1e-6f && a.get(iEuc) == 0.0f && std::fabs(a.get(iHiss) - 0.25f) < 1e-6f
                         && a.get(iStat) == 0.0f && std::fabs(a.get(iTone) - 0.5f) < 1e-6f && a.get(iMute) == 0.0f;
        CHECK(def, "defaults: COSMOS Off, Level 70, Key 80, Whistlers 40, Chorus 30, Pulsar 0 (CP 1919), Hiss 25, Static 0, Tone 50, not muted");
        const std::string t0 = a.textNow(iOn), t1 = a.textNow(iRate), t2 = a.textNow(iTone), t3 = a.textNow(iPuls),
                          t4 = a.textNow(iKey), t5 = a.textNow(iWhis), t6 = a.textNow(iFall), t7 = a.textNow(iMute);
        printf("      texts: %s | %s | %s | %s | %s | %s | %s | %s\n", t0.c_str(), t1.c_str(), t2.c_str(), t3.c_str(),
               t4.c_str(), t5.c_str(), t6.c_str(), t7.c_str());
        a.set(iRate, chN(7, 8)); a.set(iTone, 0.3f); a.set(iOn, 1.0f);
        const std::string u0 = a.text(iRate), u1 = a.text(iTone), u2 = a.text(iOn);
        printf("      texts: %s | %s | %s\n", u0.c_str(), u1.c_str(), u2.c_str());
        CHECK(t0 == "Off" && t1 == "CP 1919" && t2 == "Flat" && t3 == "Off" && t4.find("In key") != std::string::npos
              && t5.find("Some") != std::string::npos && t7 == "Off" && u0 == "Crab 30 Hz" && u1 == "Darker 40 %" && u2 == "On: listens",
              "value texts: Off, CP 1919, Flat, Off, \"In key 80 %\", \"Some 40 %\", Crab 30 Hz, Darker 40 %, On: listens");
    }

    // (2) At rest: every Cosmos setting with COSMOS Off changes nothing.
    {
        Inst a, b; dry(a); dry(b);
        b.set(iLvl, 1.0f); b.set(iKey, 0.1f); b.set(iWid, 0.2f); b.set(iWhis, 1.0f); b.set(iFall, 0.9f); b.set(iCho, 1.0f);
        b.set(iRise, 0.9f); b.set(iPuls, 1.0f); b.set(iRate, chN(5, 8)); b.set(iEuc, chN(5, 17)); b.set(iPTone, 0.9f);
        b.set(iHiss, 1.0f); b.set(iStat, 1.0f); b.set(iTone, 0.9f); b.set(iMute, 1.0f);
        a.playing = b.playing = true;
        a.chord(); b.chord();
        std::vector<float> aL, aR, bL, bR;
        a.render(S * 3, aL, aR); b.render(S * 3, bL, bR);
        CHECK(aL == bL && aR == bR, "COSMOS Off: every Cosmos setting (and Mute Cosmos) changes nothing, bit for bit");
    }

    // Reference: Init dry, COSMOS off.
    std::vector<float> oL, oR;
    { Inst a; dry(a); a.chord(); a.render(S * 6, oL, oR); }
    const double drone = db(rmsOf(oL, oR, S, S * 6));

    // (3) Each layer adds sound; the default mix near the Water stage; deterministic.
    {
        struct Ly { int p; const char* name; };
        const Ly lys[5] = {{iWhis, "Whistlers"}, {iCho, "Mag Chorus"}, {iPuls, "Pulsar"}, {iHiss, "Cosmic Hiss"}, {iStat, "Radio Static"}};
        bool allOk = true;
        for (const Ly& ly : lys)
        {
            Inst a; dry(a); only(a, ly.p);
            if (ly.p == iPuls) a.set(iRate, chN(5, 8));
            a.chord();
            std::vector<float> L, R; a.render(S * 6, L, R);
            const auto dL = sub(L, oL), dR = sub(R, oR);
            const double add = db(rmsOf(dL, dR, S, S * 6)) - drone;
            printf("      %-12s alone: %.1f dB re the drone, peak %.3f\n", ly.name, add, peak(L));
            allOk = allOk && add > -45.0 && finite(L) && finite(R) && peak(L) < 1.0f && peak(R) < 1.0f;
        }
        CHECK(allOk, "each layer alone adds sound (> -45 dB re the drone), finite, unclipped");
        Inst c, d; dry(c); dry(d); c.set(iOn, 1.0f); d.set(iOn, 1.0f); c.chord(); d.chord();
        std::vector<float> cL, cR, dL, dR; c.render(S * 6, cL, cR); d.render(S * 6, dL, dR);
        CHECK(cL == dL && cR == dR, "deterministic: two runs of COSMOS on are equal");
        const double cos = db(rmsOf(sub(cL, oL), sub(cR, oR), S, S * 6)) - drone;
        // The Water stage at its defaults (WATER on, Init) for comparison.
        Inst w; dry(w); w.set(P("WATER"), 1.0f); w.chord();
        std::vector<float> wL, wR; w.render(S * 6, wL, wR);
        const double wat = db(rmsOf(sub(wL, oL), sub(wR, oR), S, S * 6)) - drone;
        printf("      default mix: Cosmos %.1f dB, Water %.1f dB re the drone\n", cos, wat);
        CHECK(std::fabs(cos - wat) < 8.0 && peak(cL) < 1.0f, "COSMOS at its defaults sits within 8 dB of the Water stage");
    }

    // (4) In key: Cosmic Hiss at Cosmos Key 100 rings on key notes. C minor pentatonic, Equal: the resonances
    // sit on the lowest, middle and highest key note of D5..D7 = Eb5, Eb6, C7; the semitone above each
    // (E5, E6, C#7) is not in the key.
    {
        auto key = [&](Inst& a) {
            dry(a); a.set(P("Root"), 0.0f); a.set(P("Scale"), chN(5, 6)); a.set(P("Tuning"), 0.0f);
        };
        Inst a; key(a); only(a, iHiss); a.set(iKey, 1.0f); a.chord();
        Inst b; key(b); b.chord();
        std::vector<float> L, R, bL, bR; a.render(S * 6, L, R); b.render(S * 6, bL, bR);
        const auto dL = sub(L, bL), dR = sub(R, bR);
        const size_t n = 8192;
        double worst = 1e9;
        const double keys[3] = {622.25, 1244.51, 2093.0};
        for (double f : keys)
        {
            const double q = std::exp2(0.4 / 12.0), up = std::exp2(1.0 / 12.0);
            double on = 0.0, off = 0.0;
            for (int w = 0; w < 4; ++w)
            {
                on += std::pow(10.0, 0.1 * band(dL, dR, (size_t)S + (size_t)w * n, n, f / q, f * q));
                off += std::pow(10.0, 0.1 * band(dL, dR, (size_t)S + (size_t)w * n, n, f * up / q, f * up * q));
            }
            const double d = 10.0 * std::log10(on / off);
            printf("      tuned hiss: around %.0f Hz %.1f dB over the semitone above\n", f, d);
            worst = std::min(worst, d);
        }
        CHECK(worst >= 8.0, "Cosmos Key 100: the hiss rings on key notes (>= 8 dB over the semitone above)");
    }

    // (5) Pulsar: free 4 Hz, and Euc Pulsar on the song grid.
    {
        Inst a; dry(a); only(a, iPuls); a.set(iRate, chN(5, 8)); a.set(iPTone, 0.6f); a.chord();
        std::vector<float> L, R; a.render(S * 6, L, R);
        const auto dL = sub(L, oL), dR = sub(R, oR);
        // Click onsets: 2 ms windows whose energy jumps by > 12 dB over the previous 20 ms.
        const size_t w = (size_t)(0.002 * SR);
        int clicks = 0;
        size_t last = 0;
        for (size_t i = (size_t)(2 * S); i + w < (size_t)(6 * S); i += w)
        {
            const double e = rmsOf(dL, dR, i, i + w), b = rmsOf(dL, dR, i - 10 * w, i);
            if (db(e) - db(b) > 12.0 && i - last > (size_t)(0.1 * SR)) { ++clicks; last = i; }
        }
        printf("      pulsar 4 Hz: %d clicks in 4 s\n", clicks);
        CHECK(clicks >= 15 && clicks <= 17, "Pulsar Rate 4 Hz: 4 clicks a second");
        Inst b; dry(b); only(b, iPuls); b.set(iEuc, chN(4, 17)); b.playing = true; b.chord();
        std::vector<float> bL, bR; b.render(S * 8, bL, bR);
        Inst c; dry(c); c.playing = true; c.chord();
        std::vector<float> cL, cR; c.render(S * 8, cL, cR);
        const auto eL = sub(bL, cL), eR = sub(bR, cR);
        const double step = SR * 0.5 / 4.0;   // 1/16 at 120 BPM
        double hit = 0.0, other = 0.0; int nh = 0, no = 0;
        for (int k = 16; k < 64; ++k)
        {
            const size_t s0 = (size_t)(k * step), s1 = (size_t)((k + 0.4) * step);
            const double r = rmsOf(eL, eR, s0, s1);
            if (k % 4 == 0) { hit += r * r; ++nh; } else { other += r * r; ++no; }
        }
        const double dh = db(std::sqrt(hit / nh)) - db(std::sqrt(other / no));
        printf("      Euc Pulsar 4/16: hit steps %.1f dB over the others\n", dh);
        CHECK(dh >= 10.0, "Euc Pulsar 4 of 16: the clicks fall on the hits (>= 10 dB over the other steps)");
    }

    // (6) Follows the drone: fades after the release.
    {
        Inst a; dry(a); a.set(iOn, 1.0f); a.set(iHiss, 1.0f); a.chord(); a.run(S * 3); a.chordOff();
        Inst b; dry(b); b.chord(); b.run(S * 3); b.chordOff();
        std::vector<float> aL, aR, bL, bR; a.render(S * 8, aL, aR); b.render(S * 8, bL, bR);
        const auto dL = sub(aL, bL), dR = sub(aR, bR);
        const double e0 = db(rmsOf(dL, dR, 0, S / 4)), e1 = db(rmsOf(dL, dR, (size_t)(6 * S), (size_t)(7 * S)));
        printf("      after the release: %.1f dB, 6 s later %.1f dB\n", e0, e1);
        CHECK(e1 - e0 < -40.0, "after the notes are released the stage fades (>= 40 dB down in 6 s)");
    }

    // (7) Mute Cosmos.
    {
        Inst a; dry(a); a.set(iOn, 1.0f); a.set(iHiss, 1.0f); a.chord(); a.run(S * 2);
        a.set(iMute, 1.0f);
        std::vector<float> L, R; a.render(S * 7, L, R);
        Inst b; dry(b); b.set(iOn, 1.0f); b.set(iHiss, 1.0f); b.set(iCho, 0.0f); b.set(iWhis, 0.0f); b.chord(); b.run(S * 2);
        std::vector<float> L0, R0; b.render(S * 7, L0, R0);
        // Muted (Mute Fade 2 s): 1 s after the fade far below the drone; once the downstream stages have
        // settled (5 s) exactly COSMOS off.
        Inst c; dry(c); c.chord(); c.run(S * 2);
        std::vector<float> cL, cR; c.render(S * 7, cL, cR);
        const double res = db(rmsOf(sub(L, cL), sub(R, cR), (size_t)(3 * S), (size_t)(4 * S))) - drone;
        const double late = db(rmsOf(sub(L, cL), sub(R, cR), (size_t)(6 * S), (size_t)(7 * S))) - drone;
        printf("      muted: 1 s after the fade %.1f dB, 4 s after %.1f dB re the drone from COSMOS off; largest step %.4f (unmuted %.4f)\n",
               res, late, maxStep(L, 0, L.size()), maxStep(L0, 0, L0.size()));
        CHECK(res < -60.0 && late < -75.0, "Mute Cosmos: faded in Mute Fade (what is left: the bus stages' memory of it, < -75 dB)");
        CHECK(maxStep(L, 0, L.size()) <= 1.6f * maxStep(L0, 0, L0.size()) + 1e-4f, "Mute Cosmos fades without click");
        Inst d; d.prog(0); d.set(P("Pad Notes"), chN(1, 6)); d.run(B);
        d.midi(0x90, 21, 100); d.run(B);
        const bool m1 = d.get(iMute) == 1.0f;
        d.midi(0x90, 21, 100); d.run(B);
        CHECK(m1 && d.get(iMute) == 0.0f, "pad note +21 toggles Mute Cosmos");
        Inst e; e.prog(0); e.run(B);
        const int iSc = P("Scene"), iStore = P("STORE"), iGl = P("Scene Glide");
        e.set(iGl, 0.0f); e.set(iStore, 1.0f); e.set(iSc, chN(1, 9)); e.run(B);
        e.set(iMute, 1.0f); e.set(iOn, 1.0f); e.run(B);
        e.set(iSc, chN(1, 9)); e.run(B * 4);
        CHECK(e.get(iMute) == 1.0f && e.get(iOn) == 0.0f, "a scene recalls COSMOS (the sound) but not Mute Cosmos (live)");
    }

    // (8) Programs, project.
    {
        Inst a;
        const char* names[6] = {"CSM Init", "CSM Whistler Night", "CSM Dawn Chorus", "CSM Pulsar Clock", "CSM Deep Field", "CSM Shortwave Ghosts"};
        bool at = a.numPrograms() >= 162 && a.progName(155) == "BHL Singularity";
        for (int k = 0; k < 6; ++k) at = at && a.progName(156 + k) == names[k];
        CHECK(at, "the CSM family: programs 156-161 after BHL (every older number unchanged)");
        bool plays = true;
        for (int k = 0; k < 6; ++k)
        {
            Inst p; p.prog(156 + k); p.run(B);
            plays = plays && p.get(iOn) == 1.0f;
            p.chord();
            std::vector<float> L, R; p.render(S * 8, L, R);
            const double lv = db(rmsOf(L, R, (size_t)(4 * S), (size_t)(8 * S)));
            printf("      %-22s %.1f dB RMS, peak %.3f\n", names[k], lv, std::max(peak(L), peak(R)));
            plays = plays && finite(L) && peak(L) < 1.0f && peak(R) < 1.0f && lv > -40.0;
        }
        CHECK(plays, "every CSM program plays COSMOS, finite, unclipped");
        Inst b; b.prog(156); b.run(B); b.prog(0); b.run(B);
        CHECK(b.get(iOn) == 0.0f && std::fabs(b.get(iWhis) - 0.4f) < 1e-6f, "a program change sets the program's Cosmos (Init: Off, defaults)");
        Inst c; c.prog(0);
        c.set(iOn, 1.0f); c.set(iLvl, 0.33f); c.set(iWhis, 0.9f); c.set(iRate, chN(6, 8)); c.set(iEuc, chN(3, 17)); c.set(iTone, 0.2f);
        c.set(iMute, 1.0f); c.run(B);
        auto ch = c.chunk();
        Inst d; d.load(ch); d.run(B);
        bool same = true;
        for (int i = iOn; i <= iMute; ++i) same = same && std::fabs(d.get(i) - c.get(i)) < 1e-6f;
        CHECK(same, "project round trip: every Cosmos value and Mute Cosmos come back");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(0); r.run(B);
            auto rc = r.chunk();
            Inst e; e.set(iOn, 1.0f); e.set(iHiss, 0.9f); e.set(iMute, 1.0f); e.load(rc); e.run(B);
            Inst f;
            bool d0 = true;
            for (int i = iOn; i <= iMute; ++i) d0 = d0 && std::fabs(e.get(i) - f.get(i)) < 1e-6f;
            CHECK(d0, "a 1.61 project loads every Cosmos parameter at its default (Off)");
        }
        else printf("      (no 1.61 reference: old-project check skipped)\n");
    }

    // (9) Block sizes, on / off click, CPU.
    {
        auto run = [&](int bs, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(iOn, 1.0f); a.set(iWhis, 1.0f); a.set(iCho, 1.0f); a.set(iPuls, 0.8f); a.set(iRate, chN(5, 8));
            a.set(iStat, 0.8f); a.set(iHiss, 0.6f); a.chord(); a.render(S * 5, L, R, bs);
        };
        std::vector<float> L1, R1, L2, R2, L3, R3; run(128, L1, R1); run(37, L2, R2); run(-1, L3, R3);
        const double sig = db(rmsOf(L1, R1, 0, L1.size()));
        const double d2 = db(rmsOf(sub(L1, L2), sub(R1, R2), 0, L1.size())) - sig, d3 = db(rmsOf(sub(L1, L3), sub(R1, R3), 0, L1.size())) - sig;
        printf("      blocks 128 vs 37: %.1f dB, vs random: %.1f dB re the signal\n", d2, d3);
        CHECK(d2 < -80.0 && d3 < -80.0, "block-size independent (difference < -80 dB)");
        Inst a; dry(a); a.set(iHiss, 1.0f); a.chord(); a.run(S * 2);
        std::vector<float> L, R, P0, Q0;
        a.set(iOn, 1.0f); a.render(S, L, R); a.set(iOn, 0.0f); a.render(S, L, R);
        a.set(iOn, 1.0f); a.render(S, L, R);
        Inst b; dry(b); b.chord(); b.run(S * 2); b.render(S * 3, P0, Q0);
        printf("      COSMOS on / off / on: largest step %.4f (plain %.4f)\n", maxStep(L, 0, L.size()), maxStep(P0, 0, P0.size()));
        CHECK(maxStep(L, 0, L.size()) <= 1.6f * maxStep(P0, 0, P0.size()) + 1e-4f, "COSMOS on / off without click");
        struct Arg { bool on; };
        auto job = [](void* p) {
            const bool on = ((Arg*)p)->on;
            Inst a; a.prog(0); a.playing = true;
            if (on)
            {
                a.set(iOn, 1.0f); a.set(iWhis, 1.0f); a.set(iCho, 1.0f); a.set(iPuls, 0.8f); a.set(iRate, chN(6, 8));
                a.set(iHiss, 1.0f); a.set(iStat, 1.0f); a.set(iKey, 1.0f);
            }
            a.chord(); a.run((int)SR * 20);
        };
        Arg off{false}, on{true};
        double tOff = 1e9, tOn = 1e9;
        for (int r = 0; r < 3; ++r) { tOff = std::min(tOff, secondsOf(job, &off)); tOn = std::min(tOn, secondsOf(job, &on)); }
        printf("      CPU 20 s: plain %.3f s, every Cosmos layer %.3f s (x%.2f)\n", tOff, tOn, tOn / tOff);
        CHECK(tOn / tOff <= 1.25, "CPU (desktop): every Cosmos layer on <= x1.25 the plain drone");
    }
    return finish();
}
