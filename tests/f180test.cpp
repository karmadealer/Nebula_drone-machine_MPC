// 1.80 harness: seven more modulation destinations (Cos Key, Cos Wid, City Scn, CityTone, Dly Mode, Ens Mode, Rev Mode,
// appended after Volume: one 64-choice list for mod slots, macros and Press / Wheel), MUTATE over the Cosmos layer, and
// PP Ratio (Ping-Pong's L / R time ratio, appended at 445).
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: f180test <nebula.dll> [<1.79 nebula_ref.dll> | -]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/f180test.cpp -o <tmp>/f180test.exe
//
// (1) layout: 446 parameters or more, PP Ratio at 445 (default 2:3, value texts 1:1 / 3:4 / 1:1.20), the destination
//     lists 64 choices: Volume 56, then the seven (57-63) in all four lists; the macro texts (In Key / Free, Wide, Scene,
//     Glow / Dim, Ping, Vintage, Space);
// (2) at rest, bit for bit: a macro at 0 routed to each new destination (Cosmos, City, delay, ensemble, reverb on);
// (3) each destination changes the sound: a macro at 100 % (Cos Key, Cos Wid, CityTone, City Scn) or an LFO (the modes);
// (4) no click: an LFO (square, 0.8 Hz, depth 100 %) switching Dly Mode, Ens Mode, Rev Mode (Classic / Lush / Vast) and
//     City Scn while the sound plays: the largest sample step of the routed render within 1.5 x the largest of the
//     renders with the knob at each mode (the click detector of efxtest), finite;
// (5) PP Ratio: Ping-Pong at Dly Time 300 ms, a burst: the first right echo PP Ratio x 300 ms after the left one
//     (1:1, 3:4, 2:3);
// (6) MUTATE (Amt 100 %): with COSMOS on it moves Cos Key / Width / Tone and the voices that sound (Whistlers), never one
//     at 0 (Pulsar) nor Cosmos Level; COSMOS off or Lock FX: the Cosmos values stay; every other parameter gets the same
//     value with COSMOS on as off; Mut Dir Livelier leans Whistlers up;
// (7) blocks 128 / 37 < -80 dB with Cos Key / Cos Wid / CityTone routes moving;
// (8) projects: a round trip keeps the routes and PP Ratio; with the 1.79 reference: a 1.79 project loads PP Ratio 2:3 and
//     its routes, a 1.79 scene that stored Mod1 Dest Volume / Mac1 Dest A Cos Tone (normalised over 57) recalls them.
#include "nebharness.h"

static const int kNDst = 64;
static const char* kNew[7] = {"Cos Key", "Cos Wid", "City Scn", "CityTone", "Dly Mode", "Ens Mode", "Rev Mode"};
enum { kVolume = 56, kCosKeyD = 57, kCosWidD, kCityScnD, kCityToneD, kDlyModeD, kEnsModeD, kRevModeD };
static int iMac1, iMacDst, iMacAmt, iM1Src, iM1Dst, iM1Amt, iPrsDst1, iWhlDst2, iLfo1Shape, iLfo1Rate;
static int iCos, iCity, iDlyMix, iDlyFb, iDlySync, iDlyTime, iDMode, iEnsMix, iEMode, iRevMix, iRMode, iPp;
static int iScene, iStore, iGlide, iMut, iMutAmt, iMutDir, iLockFx, iWhis, iPuls, iCosLvl, iCosKey, iCosWid, iCosTone;

static float dN(int k) { return chN(k, kNDst); }
static float amtN(float pct) { return linN(pct, -100.0f, 100.0f); }
static bool same(const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}
static double diffDb(const std::vector<float>& a, const std::vector<float>& b)
{
    double e = 0.0, r = 0.0;
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) { const double d = (double)a[i] - b[i]; e += d * d; r += (double)b[i] * b[i]; }
    return 10.0 * std::log10((e + 1e-30) / (r + 1e-30));
}
static float stepOf(const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{
    return std::max(maxStep(L, a, b), maxStep(R, a, b));
}
static int S() { return (int)SR; }

// Init with every stage a new destination reaches: COSMOS, CITY, delay, ensemble, reverb.
static void rig(Inst& a)
{
    a.prog(0); a.set(iGlide, 0.0f);
    a.set(iCos, 1.0f); a.set(iCity, 1.0f);
    a.set(iDlyMix, 0.5f); a.set(iDlyFb, linN(70.0f, 0.0f, 95.0f)); a.set(iDlySync, 0.0f); a.set(iDlyTime, logN(260.0f, 20.0f, 2000.0f));
    a.set(iEnsMix, 0.5f); a.set(iRevMix, 0.5f);
}
static void macro(Inst& a, int dst, float amt, float value)
{
    a.set(iMacDst, dN(dst)); a.set(iMacAmt, amtN(amt)); a.set(iMac1, value);
}
static void lfoRoute(Inst& a, int dst)
{
    a.set(iLfo1Shape, chN(3, 6)); a.set(iLfo1Rate, logN(0.8f, 0.002f, 5.0f));
    a.set(iM1Src, chN(1, 16)); a.set(iM1Dst, dN(dst)); a.set(iM1Amt, 1.0f);
}
static void play(Inst& a, double s, std::vector<float>& L, std::vector<float>& R, int bs = B)
{
    a.run(B); a.chord(); a.render((int)(s * SR), L, R, bs);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "f180test <nebula.dll> [<1.79 nebula_ref.dll> | -]");
    iMac1 = P("Macro 1"); iMacDst = P("Mac1 Dest A"); iMacAmt = P("Mac1 Amt A");
    iM1Src = P("Mod1 Src"); iM1Dst = P("Mod1 Dest"); iM1Amt = P("Mod1 Depth"); iPrsDst1 = P("Press Dest 1"); iWhlDst2 = P("Wheel Dest 2");
    iLfo1Shape = P("LFO1 Shape"); iLfo1Rate = P("LFO1 Rate");
    iCos = P("COSMOS"); iCity = P("CITY"); iDlyMix = P("Dly Mix"); iDlyFb = P("Dly Feedbk"); iDlySync = P("Dly Sync");
    iDlyTime = P("Dly Time"); iDMode = P("Dly Mode"); iEnsMix = P("Ensemble"); iEMode = P("Ens Mode"); iRevMix = P("Rev Mix");
    iRMode = P("Rev Mode"); iPp = P("PP Ratio");
    iScene = P("Scene"); iStore = P("STORE"); iGlide = P("Scene Glide");
    iMut = P("MUTATE"); iMutAmt = P("Mutate Amt"); iMutDir = P("Mut Dir"); iLockFx = P("Lock FX");
    iWhis = P("Whistlers"); iPuls = P("Pulsar"); iCosLvl = P("Cosmos Level"); iCosKey = P("Cosmos Key"); iCosWid = P("Cosmos Width");
    iCosTone = P("Cosmos Tone");

    // (1) layout.
    {
        Inst a;
        CHECK(a.e->numParams >= 446 && iPp == 445, "446 parameters or more, PP Ratio appended at 445");
        CHECK(a.textNow(iPp) == "2:3", "PP Ratio default 2:3 (the 1.66 Ping-Pong)");
        a.set(iPp, linN(1.0f, 0.5f, 2.0f)); const std::string t1 = a.textNow(iPp);
        a.set(iPp, linN(1.33f, 0.5f, 2.0f)); const std::string t2 = a.textNow(iPp);
        a.set(iPp, linN(1.2f, 0.5f, 2.0f)); const std::string t3 = a.textNow(iPp);
        printf("      PP Ratio texts: %s / %s / %s\n", t1.c_str(), t2.c_str(), t3.c_str());
        CHECK(t1 == "1:1" && t2 == "3:4" && t3 == "1:1.20", "PP Ratio texts: 1:1, 3:4 (snapped), 1:1.20 (free)");
        bool ok = true;
        for (int k = 0; k < 7; ++k)
        {
            a.set(iM1Dst, dN(57 + k)); a.set(iMacDst, dN(57 + k)); a.set(iPrsDst1, dN(57 + k)); a.set(iWhlDst2, dN(57 + k));
            const std::string t[4] = {a.textNow(iM1Dst), a.textNow(iMacDst), a.textNow(iPrsDst1), a.textNow(iWhlDst2)};
            for (const auto& s : t) ok = ok && s == kNew[k] && s.size() <= 8;
            if (!ok) { printf("      choice %d: %s / %s / %s / %s\n", 57 + k, t[0].c_str(), t[1].c_str(), t[2].c_str(), t[3].c_str()); break; }
        }
        a.set(iM1Dst, dN(kVolume)); ok = ok && a.textNow(iM1Dst) == "Volume";
        a.set(iM1Dst, 1.0f); ok = ok && a.textNow(iM1Dst) == "Rev Mode";
        CHECK(ok, "Mod / Mac / Press / Wheel Dest: 64 choices, Volume 56, then Cos Key .. Rev Mode (57-63)");
        static const char* w[7] = {"In Key 50 %", "Wide 50 %", "Scene 50 %", "Glow 50 %", "Ping 50 %", "Vintage 50 %", "Space 50 %"};
        bool tx = true;
        for (int k = 0; k < 7; ++k)
        {
            macro(a, 57 + k, 60.0f, 0.5f);
            const std::string t = a.text(iMac1);
            if (t != w[k]) { tx = false; printf("      macro text %d: '%s'\n", k, t.c_str()); }
        }
        macro(a, kCosKeyD, -60.0f, 0.5f); tx = tx && a.text(iMac1) == "Free 50 %";
        macro(a, kCityToneD, -60.0f, 0.5f); tx = tx && a.text(iMac1) == "Dim 50 %";
        CHECK(tx, "macro value texts: In Key / Free, Wide, Scene, Glow / Dim, Ping, Vintage, Space");
    }

    // (2) at rest: a macro at 0 routed to each = no route, bit for bit.
    {
        std::vector<float> L0, R0;
        { Inst a; rig(a); play(a, 3.0, L0, R0); }
        bool ok = true;
        for (int k = 0; k < 7; ++k)
        {
            std::vector<float> L, R;
            Inst a; rig(a); macro(a, 57 + k, 100.0f, 0.0f); play(a, 3.0, L, R);
            if (!same(L, L0) || !same(R, R0)) { ok = false; printf("      %s at rest differs (%.1f dB)\n", kNew[k], diffDb(L, L0)); }
        }
        CHECK(ok, "a macro at 0 routed to each new destination: bit for bit the sound without the route");
    }

    // (3) each changes the sound.
    {
        std::vector<float> L0, R0;
        { Inst a; rig(a); play(a, 4.0, L0, R0); }
        bool ok = true;
        for (int k = 0; k < 7; ++k)
        {
            std::vector<float> L, R;
            Inst a; rig(a);
            if (k <= 3) macro(a, 57 + k, 100.0f, 1.0f); else lfoRoute(a, 57 + k);
            play(a, 4.0, L, R);
            const double d = diffDb(L, L0);
            printf("      %-8s: %.1f dB from the sound without it\n", kNew[k], d);
            ok = ok && d > -60.0 && finite(L) && finite(R);
        }
        CHECK(ok, "each new destination changes the sound (> -60 dB), finite");
    }

    // (4) no click while the modes switch.
    {
        auto check = [&](int dst, int param, int modes, const char* what)
        {
            float base = 0.0f;
            for (int m = 0; m < modes; ++m)
            {
                std::vector<float> L, R;
                Inst a; rig(a); a.set(param, chN(m, modes)); play(a, 6.0, L, R);
                base = std::max(base, stepOf(L, R, (size_t)S(), L.size()));
            }
            std::vector<float> L, R;
            Inst a; rig(a); lfoRoute(a, dst); play(a, 6.0, L, R);
            const float worst = stepOf(L, R, (size_t)S(), L.size());
            printf("      %s: largest step %.4f, knob renders %.4f (x%.2f)\n", what, worst, base, worst / std::max(base, 1e-9f));
            return worst <= 1.5f * base && finite(L) && finite(R);
        };
        CHECK(check(kDlyModeD, iDMode, 2, "Dly Mode"), "an LFO switching Dly Mode (Stereo / Ping-Pong): no click");
        CHECK(check(kEnsModeD, iEMode, 2, "Ens Mode"), "an LFO switching Ens Mode (Normal / Vintage): no click");
        CHECK(check(kRevModeD, iRMode, 3, "Rev Mode"), "an LFO switching Rev Mode (Classic / Lush / Vast): no click");
        const int iScn = P("City Scene");
        CHECK(check(kCityScnD, iScn, 7, "City Scn"), "an LFO switching City Scene: no click");
    }

    // (5) PP Ratio: where the first right echo lands.
    {
        auto echo = [&](float ratio)
        {
            Inst a; a.prog(0); a.set(iGlide, 0.0f); a.set(iRevMix, 0.0f); a.set(iEnsMix, 0.0f);
            a.set(P("Amp Release"), logN(20.0f, 10.0f, 30000.0f));
            a.set(iDlyMix, 1.0f); a.set(iDlyFb, linN(60.0f, 0.0f, 95.0f)); a.set(iDlySync, 0.0f);
            a.set(iDlyTime, logN(300.0f, 20.0f, 2000.0f)); a.set(iDMode, 1.0f); a.set(iPp, linN(ratio, 0.5f, 2.0f));
            a.run((int)(2.0 * SR));
            std::vector<float> L, R;
            a.midi(0x90, 60, 110); a.render((int)(0.04 * SR), L, R); a.midi(0x80, 60, 0); a.render((int)(1.5 * SR), L, R);
            // the first time the right channel's 5 ms energy rises 20 dB over its floor after the burst
            const size_t w = (size_t)(0.005 * SR);
            double floor0 = 0.0; for (size_t i = 0; i < w; ++i) floor0 += (double)R[i] * R[i];
            double peakE = 0.0; size_t at = 0;
            for (size_t i = (size_t)(0.1 * SR); i + w < R.size() && i < (size_t)(1.2 * SR); i += w)
            {
                double e = 0.0; for (size_t j = i; j < i + w; ++j) e += (double)R[j] * R[j];
                if (e > peakE) { peakE = e; at = i; }
            }
            return (double)at / SR * 1000.0;
        };
        const double e11 = echo(1.0f), e34 = echo(1.3333f), e23 = echo(1.5f);
        printf("      first right echo: 1:1 %.0f ms, 3:4 %.0f ms, 2:3 %.0f ms (after the left one at Dly Time)\n", e11, e34, e23);
        CHECK(std::fabs(e11 - 600.0) < 50.0 && std::fabs(e34 - e11 - 100.0) < 15.0 && std::fabs(e23 - e11 - 150.0) < 15.0,
              "PP Ratio: the right echo PP Ratio x Dly Time after the left one (300 + 300 / 400 / 450 ms)");
    }

    // (6) MUTATE and the Cosmos.
    {
        auto press = [&](bool cos, bool lock, int dir, std::vector<float>& v)
        {
            Inst a; a.prog(0); a.set(iCos, cos ? 1.0f : 0.0f); a.set(iPuls, 0.0f); a.set(iWhis, 0.4f);
            a.set(iMutAmt, 1.0f); a.set(iLockFx, lock ? 1.0f : 0.0f); a.set(iMutDir, chN(dir, 6)); a.run(B);
            a.set(iMut, a.get(iMut) >= 0.5f ? 0.0f : 1.0f); a.run(B); a.run(B);
            v.clear(); for (int i = 0; i < a.e->numParams; ++i) v.push_back(a.get(i));
        };
        std::vector<float> on, off, lk, live, before;
        { Inst a; a.prog(0); a.set(iCos, 1.0f); a.set(iPuls, 0.0f); a.set(iWhis, 0.4f); a.run(B); for (int i = 0; i < a.e->numParams; ++i) before.push_back(a.get(i)); }
        press(true, false, 0, on); press(false, false, 0, off); press(true, true, 0, lk); press(true, false, 5, live);
        const bool moved = on[iCosKey] != before[iCosKey] && on[iCosWid] != before[iCosWid] && on[iCosTone] != before[iCosTone] && on[iWhis] != before[iWhis];
        CHECK(moved, "MUTATE with COSMOS on moves Cosmos Key / Width / Tone and Whistlers");
        CHECK(on[iPuls] == 0.0f && on[iCosLvl] == before[iCosLvl], "MUTATE never switches Pulsar on (at 0) and keeps Cosmos Level");
        bool kept = true;
        for (int i : {iCosKey, iCosWid, iCosTone, iWhis}) kept = kept && off[i] == before[i] && lk[i] == before[i];
        CHECK(kept, "COSMOS off or Lock FX: MUTATE leaves the Cosmos values alone");
        bool others = true;
        for (int i = 0; i < (int)on.size(); ++i)
        {
            if (i == iCos) continue;
            if (i >= iCos && i < iCos + 15) continue;   // the Cosmos block
            if (on[i] != off[i]) { others = false; printf("      parameter %d differs (%.4f / %.4f)\n", i, on[i], off[i]); }
        }
        CHECK(others, "every other parameter gets the same value with COSMOS on as off (the random numbers are per parameter)");
        CHECK(live[iWhis] > before[iWhis], "Mut Dir Livelier leans Whistlers up");
    }

    // (7) block sizes.
    {
        std::vector<float> L1, R1, L2, R2;
        auto setup = [&](Inst& a)
        {
            rig(a); lfoRoute(a, kCosKeyD);
            a.set(P("Mod2 Src"), chN(2, 16)); a.set(P("Mod2 Dest"), dN(kCosWidD)); a.set(P("Mod2 Depth"), 0.9f);
            a.set(P("Mod3 Src"), chN(3, 16)); a.set(P("Mod3 Dest"), dN(kCityToneD)); a.set(P("Mod3 Depth"), 0.1f);
        };
        { Inst a; setup(a); play(a, 3.0, L1, R1, 128); }
        { Inst a; setup(a); play(a, 3.0, L2, R2, 37); }
        const double d = diffDb(L2, L1);
        printf("      blocks 128 / 37: %.1f dB\n", d);
        CHECK(d < -80.0, "blocks 128 / 37 within -80 dB with Cos Key / Cos Wid / CityTone routes moving");
    }

    // (8) projects.
    {
        std::vector<unsigned char> c;
        { Inst a; rig(a); a.set(iM1Src, chN(1, 16)); a.set(iM1Dst, dN(kRevModeD)); a.set(iM1Amt, amtN(40.0f)); macro(a, kCosWidD, 50.0f, 0.3f); a.set(iPp, linN(1.0f, 0.5f, 2.0f)); a.run(B); c = a.chunk(); }
        { Inst b; b.load(c); b.run(B);
          CHECK(b.textNow(iM1Dst) == "Rev Mode" && b.textNow(iMacDst) == "Cos Wid" && b.textNow(iPp) == "1:1", "project round trip keeps the new routes and PP Ratio"); }
        if (g_ref)
        {
            std::vector<unsigned char> old;
            {
                Inst r(g_ref); r.prog(0); r.set(iGlide, 0.0f);
                r.set(iM1Src, chN(1, 16)); r.set(iM1Dst, chN(kVolume, 57)); r.set(iM1Amt, amtN(30.0f));
                r.set(iMacDst, chN(55, 57)); r.set(iMacAmt, amtN(30.0f)); r.run(B);
                r.set(iStore, 1.0f); r.set(iScene, chN(1, 9)); r.run(B);
                r.set(iM1Dst, chN(3, 57)); r.set(iMacDst, chN(3, 57)); r.set(iDMode, 1.0f); r.run(B);
                old = r.chunk();
            }
            // every destination parameter of a 1.79 project (8 slots, 12 macro routes, 4 Press / Wheel) names the same
            // target in 1.80, high indices included (Distance .. Volume): by text, not by normalised value.
            {
                std::vector<int> ids;
                for (int k = 0; k < 8; ++k) ids.push_back(iM1Dst + 3 * k);
                for (int k = 0; k < 12; ++k) ids.push_back(iMacDst + 2 * k);
                for (int k = 0; k < 4; ++k) ids.push_back(iPrsDst1 + 2 * k);
                std::vector<unsigned char> pj; std::vector<std::string> want;
                {
                    Inst r(g_ref); r.prog(0);
                    for (size_t k = 0; k < ids.size(); ++k) r.set(ids[k], chN(33 + (int)k, 57));   // 33 .. 56
                    r.run(B);
                    for (int i : ids) want.push_back(r.textNow(i));
                    pj = r.chunk();
                }
                Inst n; n.load(pj); n.run(B);
                bool ok = true;
                for (size_t k = 0; k < ids.size(); ++k)
                    if (n.textNow(ids[k]) != want[k]) { ok = false; printf("      %d: 1.79 %s, 1.80 %s\n", ids[k], want[k].c_str(), n.textNow(ids[k]).c_str()); }
                CHECK(ok, "a 1.79 project: all 24 destination parameters (choices 33-56) name the same target in 1.80");
            }
            Inst a; a.load(old); a.run(B);
            CHECK(a.textNow(iM1Dst) == "Cutoff" && a.textNow(iMacDst) == "Cutoff" && a.textNow(iPp) == "2:3",
                  "a 1.79 project loads its routes unchanged and PP Ratio 2:3");
            a.set(iGlide, 0.0f); a.set(iScene, chN(1, 9)); a.run(B); a.run(B);
            const std::string t1 = a.textNow(iM1Dst), t2 = a.textNow(iMacDst);
            printf("      1.79 scene recalled in 1.80: Mod1 Dest %s, Mac1 Dest A %s\n", t1.c_str(), t2.c_str());
            CHECK(t1 == "Volume" && t2 == "Cos Tone", "a 1.79 scene recalls Volume / Cos Tone (normalised over 57)");
            // the same Ping-Pong sound as 1.79 (PP Ratio 2:3)
            std::vector<float> L0, R0, L1, R1;
            { Inst r(g_ref); r.prog(0); r.set(iDlyMix, 0.6f); r.set(iDMode, 1.0f); play(r, 3.0, L0, R0); }
            { Inst n; n.prog(0); n.set(iDlyMix, 0.6f); n.set(iDMode, 1.0f); play(n, 3.0, L1, R1); }
            CHECK(same(L0, L1) && same(R0, R1), "Ping-Pong at PP Ratio 2:3 = the 1.79 Ping-Pong, bit for bit");
        }
    }
    return finish();
}
