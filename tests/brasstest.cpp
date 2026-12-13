// 1.65 harness: the brass voice (plan 2026-12-04, phase 1) - Sub Shape, the filter envelope with Env Bite, Vel
// Bright, Key Track, LP24 Warm (Flt Mode), VLFO Delay and POWER (Express).
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: brasstest <nebula.dll> [<1.64 nebula_ref.dll> | -] [<scalar nebula.dll> | -] [cpu]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/brasstest.cpp -o <tmp>/brasstest.exe
// The scalar DLL (optional, a build with -DNEBULA_SCALAR: the arm32 path) must have another file name than the first.
//
// (1) layout: 9 parameters appended after Sat Range (Sub Shape .. VLFO Delay), defaults (every one off), value texts;
//     Flt Mode ends with "LP24 Warm"; the Press / Wheel Dest lists end with "POWER" (the mod-slot lists do not);
// (2) at rest: the envelope's times / Sus / Bite with Flt Env Amt 0, VLFO Delay without a Vox LFO route, POWER at depth
//     0 or without pressure, Key Track on a lone note 60: nothing changes, bit for bit;
// (3) Sub Shape: Parabola puts the sub's 3rd harmonic at about -28 dB (Sine: below -45 dB), the fundamental within 1 dB;
// (4) filter envelope: Amt +3 oct opens a dark filter at the attack and falls back to Sus; Amt -3 oct closes an open
//     one; Bite adds a short flash after the peak (gone 0.6 s later); the release closes it again;
// (5) Vel Bright: a hard note is brighter than a soft one (>= 6 dB in the 1.5-6 kHz band re the whole) only with it;
// (6) Key Track: a note two octaves above 60 gets brighter, one below darker;
// (7) LP24 Warm: >= 15 dB less two octaves above the cutoff than LP, the pass band within 2 dB; at high resonance
//     finite, unclipped; LP -> Warm -> LP without click;
// (8) VLFO Delay: with Vox LFO -> Pitch the vibrato is almost absent in the first 0.2 s and full after the delay;
// (9) POWER: pressure with Press Dest 1 POWER makes it brighter and louder; the wheel likewise; negative depth darker;
// (10) programs and project: a program change sets them (Init: off), a scene recalls them, project round trip, a
//     1.64 project loads them at default;
// (11) blocks 128 / 37 / random < -80 dB with everything on; the scalar build (arm32 path) within -80 dB of the vector
//     one; with "cpu": the cost of LP24 Warm, the filter envelope and everything on (desktop, vector and scalar).
#include "nebharness.h"

static MainFn g_scalar = nullptr;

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
// Brightness: the 1.5..6 kHz band re 40 Hz..16 kHz, dB, over [from, from + n).
static double bright(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t n)
{
    return band(L, R, from, n, 1500.0, 6000.0) - band(L, R, from, n, 40.0, 16000.0);
}

static int iShape, iAmt, iAtk, iFall, iSus, iBite, iVel, iKey, iVDel, iSatRange;
static int iRevMix, iDlyMix, iEns, iDrive, iShim, iBloom, iCut, iReso, iMode, iO1L, iO2L, iSubL, iDrift, iWow, iChord;
static int iEvoD, iMove, iAir, iRel, iAtkA, iUni, iPrs1, iPrsA1, iWhl1, iWhlA1, iVRate;
static const int nDst = 64;   // 1.80: + Cos Key .. Rev Mode; 1.76: + Volume; 1.68: one destination list for mod slots, macros, Press / Wheel (POWER at 41); 1.69: + 7 Cosmos

static float fN(float v) { return linN(v, -5.0f, 5.0f); }   // Flt Env Amt

// A dry, steady voice: no FX, no evolution / drift, no chord tones, fast amp attack.
static void dry(Inst& a)
{
    a.prog(0);
    a.set(iRevMix, 0.0f); a.set(iDlyMix, 0.0f); a.set(iEns, 0.0f); a.set(iShim, 0.0f); a.set(iBloom, 0.0f);
    a.set(iDrive, 0.0f); a.set(iDrift, 0.0f); a.set(iWow, 0.0f); a.set(iEvoD, 0.0f); a.set(iMove, 0.0f);
    a.set(iChord, 0.0f); a.set(iAtkA, logN(5.0f, 1.0f, 20000.0f)); a.set(iRel, logN(300.0f, 10.0f, 30000.0f));
    a.set(P("LFO Depth"), 0.0f); a.set(iAir, 0.0f); a.set(P("Noise Level"), 0.0f);
    a.set(iPrsA1, 0.5f);   // Init routes pressure to Cutoff: depth 0 here, so the routes below are the only ones
}
static void note(Inst& a, int n, int vel) { a.midi(0x90, (unsigned char)n, (unsigned char)vel); }

// Zero-crossing frequencies (Hz) of L in [from, to): one value per rising crossing (interpolated).
static std::vector<double> zcFreqs(const std::vector<float>& L, size_t from, size_t to)
{
    std::vector<double> f; double last = -1.0;
    for (size_t i = from + 1; i < to && i < L.size(); ++i)
        if (L[i - 1] < 0.0f && L[i] >= 0.0f)
        {
            const double t = (double)(i - 1) + (double)(-L[i - 1]) / (double)(L[i] - L[i - 1]);
            if (last >= 0.0) f.push_back(SR / (t - last));
            last = t;
        }
    return f;
}
static double spreadHz(const std::vector<double>& f)
{
    if (f.size() < 3) return 0.0;
    double lo = 1e9, hi = -1e9;
    for (double x : f) { lo = std::min(lo, x); hi = std::max(hi, x); }
    return hi - lo;
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "brasstest <nebula.dll> [<1.64 nebula_ref.dll> | -] [<scalar nebula.dll> | -] [cpu]");
    bool cpu = false;
    for (int k = 3; k < argc; ++k)
    {
        if (!std::strcmp(argv[k], "cpu")) cpu = true;
        else if (std::strcmp(argv[k], "-") != 0)
        {
            HMODULE h = LoadLibraryA(argv[k]);
            if (!h) { printf("cannot load %s\n", argv[k]); return 2; }
            g_scalar = (MainFn)GetProcAddress(h, "VSTPluginMain");
        }
    }
    iShape = P("Sub Shape"); iAmt = P("Flt Env Amt"); iAtk = P("Flt Env Atk"); iFall = P("Flt Env Fall"); iSus = P("Flt Env Sus");
    iBite = P("Env Bite"); iVel = P("Vel Bright"); iKey = P("Key Track"); iVDel = P("VLFO Delay"); iSatRange = P("Sat Range");
    iRevMix = P("Rev Mix"); iDlyMix = P("Dly Mix"); iEns = P("Ensemble"); iDrive = P("Tape Drive"); iShim = P("Shimmer");
    iBloom = P("Bloom"); iCut = P("Cutoff"); iReso = P("Resonance"); iMode = P("Flt Mode"); iO1L = P("Osc1 Level");
    iO2L = P("Osc2 Level"); iSubL = P("Sub Level"); iDrift = P("Drift"); iWow = P("Wow"); iChord = P("Chord Level");
    iEvoD = P("Evo Depth"); iMove = P("Movement"); iAir = P("Air"); iRel = P("Amp Release"); iAtkA = P("Amp Attack");
    iUni = P("Unison"); iPrs1 = P("Press Dest 1"); iPrsA1 = P("Press Amt 1"); iWhl1 = P("Wheel Dest 1"); iWhlA1 = P("Wheel Amt 1");
    iVRate = P("VLFO Rate");
    const int S = (int)SR;
    const int iM1S = P("Mod1 Src"), iM1D = P("Mod1 Dest"), iM1A = P("Mod1 Depth");
    auto cutN = [](float hz) { return logN(hz, 20.0f, 20000.0f); };
    {
        // Cutoff's range from the DLL itself (its normalised value of a known text would be fragile).
        Inst a; a.prog(0);
        a.set(iCut, 0.0f); const std::string lo = a.text(iCut); a.set(iCut, 1.0f); const std::string hi = a.text(iCut);
        printf("      Cutoff range: %s .. %s\n", lo.c_str(), hi.c_str());
    }

    // (1) Layout, defaults, texts.
    {
        Inst a; a.prog(0);
        CHECK(iShape == iSatRange + 1 && iVDel == iSatRange + 9 && a.e->numParams >= iSatRange + 10,
              "9 parameters appended after Sat Range (Sub Shape .. VLFO Delay; 1.66 / 1.67 follow them)");
        const bool def = a.get(iShape) == 0.0f && std::fabs(a.get(iAmt) - 0.5f) < 1e-6f
                         && std::fabs(a.get(iAtk) - logN(300.0f, 1.0f, 20000.0f)) < 1e-5f
                         && std::fabs(a.get(iFall) - logN(1500.0f, 10.0f, 20000.0f)) < 1e-5f && std::fabs(a.get(iSus) - 0.6f) < 1e-6f
                         && a.get(iBite) == 0.0f && a.get(iVel) == 0.0f && a.get(iKey) == 0.0f && a.get(iVDel) == 0.0f;
        CHECK(def, "defaults: Sine, Flt Env Amt 0 (Atk 300 ms, Fall 1.5 s, Sus 60 %), Bite / Vel Bright / Key Track 0, VLFO Delay 0");
        const std::string t0 = a.textNow(iShape), t1 = a.textNow(iAmt), t2 = a.textNow(iAtk), t3 = a.textNow(iFall), t4 = a.textNow(iSus),
                          t5 = a.textNow(iBite), t6 = a.textNow(iVel), t7 = a.textNow(iKey), t8 = a.textNow(iVDel);
        printf("      texts: %s | %s | %s | %s | %s | %s | %s | %s | %s\n", t0.c_str(), t1.c_str(), t2.c_str(), t3.c_str(), t4.c_str(),
               t5.c_str(), t6.c_str(), t7.c_str(), t8.c_str());
        a.set(iShape, 1.0f); a.set(iAmt, fN(2.5f)); a.set(iBite, 0.8f); a.set(iVDel, 0.5f); a.set(iMode, 1.0f);
        const std::string u0 = a.text(iShape), u1 = a.text(iAmt), u2 = a.text(iBite), u3 = a.text(iVDel), u4 = a.text(iMode);
        a.set(iAmt, fN(-1.5f));
        const std::string u5 = a.text(iAmt);
        printf("      texts: %s | %s | %s | %s | %s | %s\n", u0.c_str(), u1.c_str(), u2.c_str(), u3.c_str(), u4.c_str(), u5.c_str());
        CHECK(t0.find("Sine") == 0 && t1 == "Off" && t2.find("300 ms") != std::string::npos && t3.find("1.5 s") != std::string::npos
              && t4.find("60 %") != std::string::npos && t5 == "Off" && t6 == "Off" && t7 == "Off" && t8 == "Off"
              && u0.find("Parabola") == 0 && u1 == "+2.5 oct" && u2.find("Blip") == 0 && u3.find("1.00 s") != std::string::npos
              && u4.find("LP24 Warm") == 0 && u5 == "-1.5 oct",
              "value texts: Sine, Off, \"... 300 ms\", \"... 1.5 s\", \"... 60 %\", Off x4; Parabola, +2.5 oct, \"Blip 80 %\", \"... 1.00 s\", LP24 Warm, -1.5 oct");
        a.set(iPrs1, chN(41, nDst)); a.set(iWhl1, chN(41, nDst)); a.set(iM1D, chN(41, nDst));
        const std::string p = a.text(iPrs1), w = a.text(iWhl1), m = a.text(iM1D);
        printf("      choice 41: Press Dest 1 %s, Wheel Dest 1 %s, Mod1 Dest %s\n", p.c_str(), w.c_str(), m.c_str());
        a.set(iPrs1, chN(3, nDst));
        const std::string c = a.text(iPrs1);
        CHECK(p == "POWER" && w == "POWER" && m == "POWER" && c == "Cutoff",
              "POWER is choice 41 of Press / Wheel Dest (Cutoff still 3) and, since 1.68, of the mod-slot lists too");
    }

    // (2) At rest: nothing changes.
    {
        auto same = [&](void (*mod)(Inst&)) {
            Inst a, b; dry(a); dry(b); mod(b);
            a.chord(); b.chord();
            a.midi(0xD0, 100, 0); b.midi(0xD0, 100, 0);
            std::vector<float> aL, aR, bL, bR;
            a.render(S * 2, aL, aR); b.render(S * 2, bL, bR);
            a.chordOff(); b.chordOff(); a.render(S, aL, aR); b.render(S, bL, bR);
            return aL == bL && aR == bR;
        };
        CHECK(same([](Inst& b) { b.set(iAtk, 0.1f); b.set(iFall, 0.9f); b.set(iSus, 0.1f); b.set(iBite, 1.0f); }),
              "envelope times, Sus, Bite with Flt Env Amt 0: bit for bit");
        CHECK(same([](Inst& b) { b.set(iVDel, 1.0f); }), "VLFO Delay without a Vox LFO route: bit for bit");
        CHECK(same([](Inst& b) { b.set(iPrs1, chN(41, nDst)); }), "POWER at depth 0 (Press Amt 0 %), with pressure: bit for bit");
        Inst c, d; dry(c); dry(d);
        d.set(iPrs1, chN(41, nDst)); d.set(iPrsA1, 1.0f);   // POWER 100 %, but no pressure
        c.chord(); d.chord();
        std::vector<float> cL, cR, dL, dR;
        c.render(S * 2, cL, cR); d.render(S * 2, dL, dR);
        CHECK(cL == dL && cR == dR, "POWER at 100 % without pressure: bit for bit");
        Inst e, f; dry(e); dry(f); f.set(iKey, 1.0f);
        note(e, 60, 100); note(f, 60, 100);
        std::vector<float> eL, eR, fL, fR;
        e.render(S * 2, eL, eR); f.render(S * 2, fL, fR);
        CHECK(eL == fL && eR == fR, "Key Track 100 % on a lone note 60 (no offset): bit for bit");
    }

    // (3) Sub Shape.
    {
        auto run = [&](float shape, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(iO1L, 0.0f); a.set(iO2L, 0.0f); a.set(iSubL, 1.0f); a.set(iCut, 1.0f); a.set(iShape, shape);
            a.set(iAir, 0.0f);
            note(a, 48, 100); a.render(S * 3, L, R);
        };
        std::vector<float> sL, sR, pL, pR; run(0.0f, sL, sR); run(1.0f, pL, pR);
        const double f0 = 440.0 * std::pow(2.0, (48.0 - 69.0) / 12.0) * 0.5;   // the sub: an octave under note 48
        const size_t n = (size_t)S;
        const double s1 = tone(sL, sR, S, n, f0), s3 = tone(sL, sR, S, n, 3.0 * f0);
        const double p1 = tone(pL, pR, S, n, f0), p3 = tone(pL, pR, S, n, 3.0 * f0);
        printf("      sub %.1f Hz: Sine 3rd %.1f dB, Parabola 3rd %.1f dB re the fundamental; fundamentals %.2f dB apart\n",
               f0, s3 - s1, p3 - p1, p1 - s1);
        CHECK(s3 - s1 < -45.0 && p3 - p1 > -34.0 && p3 - p1 < -22.0 && std::fabs(p1 - s1) < 1.0,
              "Parabola: the sub's 3rd harmonic near -28 dB (Sine below -45 dB), the same fundamental (within 1 dB)");
        CHECK(finite(pL) && peak(pL) < 1.0f, "Parabola sub: finite, unclipped");
    }

    // (4) Filter envelope and Bite.
    {
        auto run = [&](float amt, float cut, float bite, float sus, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(iCut, cutN(cut)); a.set(iAmt, fN(amt)); a.set(iAtk, logN(20.0f, 1.0f, 20000.0f));
            a.set(iFall, logN(300.0f, 10.0f, 20000.0f)); a.set(iSus, sus); a.set(iBite, bite);
            a.set(iRel, logN(1500.0f, 10.0f, 30000.0f));
            note(a, 48, 100); a.render(S * 2, L, R); a.midi(0x80, 48, 0); a.render(S * 2, L, R);
        };
        const size_t w = 2048;
        std::vector<float> oL, oR, eL, eR, nL, nR, bL, bR;
        run(0.0f, 300.0f, 0.0f, 0.0f, oL, oR);
        run(3.0f, 300.0f, 0.0f, 0.0f, eL, eR);
        run(3.0f, 300.0f, 1.0f, 0.0f, bL, bR);
        const size_t tPk = (size_t)(0.03 * SR), tLate = (size_t)(1.4 * SR), tRel = (size_t)(3.5 * SR);
        const double o0 = bright(oL, oR, tPk, w), e0 = bright(eL, eR, tPk, w), eL1 = bright(eL, eR, tLate, w), oL1 = bright(oL, oR, tLate, w);
        const double eR1 = bright(eL, eR, tRel, w) - bright(oL, oR, tRel, w);
        printf("      Amt +3 oct, Cutoff 300 Hz, Sus 0: brightness at the peak %.1f dB (Amt 0: %.1f), at 1.4 s %.1f (Amt 0: %.1f), "
               "1.5 s into the release %+.1f re Amt 0\n", e0, o0, eL1, oL1, eR1);
        CHECK(e0 - o0 >= 10.0 && std::fabs(eL1 - oL1) < 2.0, "Amt +3 oct opens the filter at the attack and falls back to Sus (0: the knob's cutoff)");
        run(3.0f, 300.0f, 0.0f, 0.5f, nL, nR);
        const size_t tR2 = (size_t)(2.9 * SR);   // 0.9 s into the release (Amp Release 1.5 s)
        const double nL1 = bright(nL, nR, tLate, w), nR1 = bright(nL, nR, tR2, w) - bright(eL, eR, tR2, w);
        printf("      Sus 50 %%: at 1.4 s %+.1f dB re Sus 0, 0.9 s into the release %+.1f dB re Sus 0\n", nL1 - eL1, nR1);
        CHECK(nL1 - eL1 >= 6.0 && nR1 < 0.5 * (nL1 - eL1), "Sus 50 %: stays open while the key is down, closes with the release");
        const size_t tB = (size_t)(0.06 * SR);
        const double b0 = bright(bL, bR, tB, w), e1 = bright(eL, eR, tB, w), b1 = bright(bL, bR, tLate, w);
        printf("      Bite 100 %%: brightness just after the peak %.1f dB (Bite 0: %.1f), at 1.4 s %.1f (Bite 0: %.1f)\n", b0, e1, b1, eL1);
        CHECK(b0 - e1 >= 3.0 && std::fabs(b1 - eL1) < 1.0, "Env Bite: a flash just after the peak, gone later");
        std::vector<float> qL, qR, rL, rR;
        run(0.0f, 5000.0f, 0.0f, 0.0f, qL, qR);
        run(-3.0f, 5000.0f, 0.0f, 0.0f, rL, rR);
        const double q0 = bright(qL, qR, tPk, w), r0 = bright(rL, rR, tPk, w), r1 = bright(rL, rR, tLate, w);
        printf("      Amt -3 oct, Cutoff 5 kHz: at the peak %.1f dB (Amt 0: %.1f), at 1.4 s %.1f\n", r0, q0, r1);
        CHECK(q0 - r0 >= 8.0 && std::fabs(r1 - bright(qL, qR, tLate, w)) < 2.0, "Amt -3 oct closes an open filter at the attack");
        CHECK(finite(bL) && peak(bL) < 1.0f && finite(rL), "filter envelope: finite, unclipped");
    }

    // (5) Vel Bright.
    {
        auto run = [&](float vb, int vel, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(iCut, cutN(800.0f)); a.set(iVel, vb); note(a, 48, vel); a.render(S * 2, L, R);
        };
        std::vector<float> hL, hR, sL, sR, h0L, h0R, s0L, s0R;
        run(1.0f, 127, hL, hR); run(1.0f, 30, sL, sR); run(0.0f, 127, h0L, h0R); run(0.0f, 30, s0L, s0R);
        const size_t w = 8192;
        const double d1 = bright(hL, hR, S, w) - bright(sL, sR, S, w), d0 = bright(h0L, h0R, S, w) - bright(s0L, s0R, S, w);
        printf("      velocity 127 vs 30: %.1f dB brighter with Vel Bright 100 %%, %.1f dB with 0\n", d1, d0);
        CHECK(d1 >= 6.0 && std::fabs(d0) < 1.0, "Vel Bright: harder notes are brighter (velocity alone only louder)");
    }

    // (6) Key Track.
    {
        auto run = [&](float kt, int n, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(iCut, cutN(800.0f)); a.set(iKey, kt); note(a, n, 100); a.render(S * 2, L, R);
        };
        std::vector<float> aL, aR, bL, bR, cL, cR, dL, dR;
        run(1.0f, 84, aL, aR); run(0.0f, 84, bL, bR); run(1.0f, 36, cL, cR); run(0.0f, 36, dL, dR);
        const size_t w = 8192;
        const double up = bright(aL, aR, S, w) - bright(bL, bR, S, w), dn = bright(cL, cR, S, w) - bright(dL, dR, S, w);
        printf("      Key Track 100 %%: note 84 %+.1f dB, note 36 %+.1f dB brightness\n", up, dn);
        CHECK(up >= 4.0 && dn <= -4.0, "Key Track: higher notes brighter, lower notes darker");
    }

    // (7) LP24 Warm.
    {
        auto run = [&](int mode, float reso, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(iCut, cutN(1000.0f)); a.set(iReso, reso); a.set(iMode, chN(mode, 6)); a.set(iUni, 0.0f);
            note(a, 36, 100); a.render(S * 2, L, R);
        };
        std::vector<float> lL, lR, wL, wR, xL, xR;
        run(0, 0.0f, lL, lR); run(5, 0.0f, wL, wR); run(5, 0.85f, xL, xR);
        const size_t n = 16384;
        const double lo = band(wL, wR, S, n, 60.0, 300.0) - band(lL, lR, S, n, 60.0, 300.0);
        const double hi = band(wL, wR, S, n, 3500.0, 4500.0) - band(lL, lR, S, n, 3500.0, 4500.0);
        printf("      LP24 Warm vs LP at 1 kHz: pass band %+.1f dB, 4 kHz %+.1f dB; resonance 85 %%: peak %.3f\n", lo, hi, peak(xL));
        CHECK(hi <= -15.0 && std::fabs(lo) < 2.0, "LP24 Warm: >= 15 dB steeper two octaves above the cutoff, the same pass band");
        CHECK(finite(xL) && finite(xR) && peak(xL) < 1.0f && peak(xR) < 1.0f, "LP24 Warm at high resonance: finite, unclipped");
        Inst a; dry(a); a.set(iCut, cutN(1000.0f)); note(a, 36, 100); a.run(S);
        std::vector<float> L, R, P0, Q0;
        a.set(iMode, 1.0f); a.render(S / 2, L, R); a.set(iMode, 0.0f); a.render(S / 2, L, R); a.set(iMode, 1.0f); a.render(S / 2, L, R);
        Inst b; dry(b); b.set(iCut, cutN(1000.0f)); note(b, 36, 100); b.run(S); b.render(S * 3 / 2, P0, Q0);
        printf("      LP -> Warm -> LP -> Warm: largest step %.4f (LP alone %.4f)\n", maxStep(L, 0, L.size()), maxStep(P0, 0, P0.size()));
        CHECK(maxStep(L, 0, L.size()) <= 1.5f * maxStep(P0, 0, P0.size()) + 1e-4f, "LP <-> LP24 Warm without click");
    }

    // (8) VLFO Delay: the sub alone (a clean sine to count zero crossings), Vox LFO -> Pitch 30 %, 5 Hz.
    {
        auto run = [&](float delay, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(iO1L, 0.0f); a.set(iO2L, 0.0f); a.set(iSubL, 1.0f); a.set(iCut, 1.0f);
            a.set(iM1S, chN(11, 16)); a.set(iM1D, chN(1, nDst)); a.set(iM1A, linN(30.0f, -100.0f, 100.0f));
            a.set(iVRate, logN(5.0f, 0.02f, 10.0f)); a.set(iVDel, linN(delay, 0.0f, 2.0f));
            a.run(S / 2);   // the route's depth glides in before the note
            note(a, 60, 100); a.render(S * 3, L, R);
        };
        std::vector<float> nL, nR, dL, dR;
        run(0.0f, nL, nR); run(1.0f, dL, dR);
        const double eN = spreadHz(zcFreqs(nL, (size_t)(0.02 * SR), (size_t)(0.22 * SR)));
        const double eD = spreadHz(zcFreqs(dL, (size_t)(0.02 * SR), (size_t)(0.22 * SR)));
        const double lN = spreadHz(zcFreqs(nL, (size_t)(1.5 * SR), (size_t)(2.5 * SR)));
        const double lD = spreadHz(zcFreqs(dL, (size_t)(1.5 * SR), (size_t)(2.5 * SR)));
        printf("      vibrato pitch swing (Hz of the sub): first 0.2 s %.2f (delay 0: %.2f), 1.5-2.5 s %.2f (delay 0: %.2f)\n", eD, eN, lD, lN);
        CHECK(eD < 0.3 * eN && std::fabs(lD - lN) < 0.15 * lN + 0.05, "VLFO Delay 1 s: the vibrato fades in after the note-on, full afterwards");
    }

    // (9) POWER.
    {
        auto run = [&](int dstParam, int amtParam, float depth, unsigned char st, unsigned char d1, unsigned char d2,
                       std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(iCut, cutN(800.0f));
            a.set(dstParam, chN(41, nDst)); a.set(amtParam, linN(depth, -100.0f, 100.0f));
            a.chord(); a.run(S / 2); a.midi(st, d1, d2); a.render(S * 2, L, R);
        };
        std::vector<float> oL, oR, pL, pR, wL, wR, nL, nR;
        run(iPrs1, iPrsA1, 0.0f, 0xD0, 127, 0, oL, oR);
        run(iPrs1, iPrsA1, 100.0f, 0xD0, 127, 0, pL, pR);
        run(iWhl1, iWhlA1, 100.0f, 0xB0, 1, 127, wL, wR);
        run(iPrs1, iPrsA1, -100.0f, 0xD0, 127, 0, nL, nR);
        const size_t w = 8192, at = (size_t)S;
        const double bo = bright(oL, oR, at, w), bp = bright(pL, pR, at, w), bw = bright(wL, wR, at, w), bn = bright(nL, nR, at, w);
        const double lo = db(rmsOf(oL, oR, at, at + w)), lp = db(rmsOf(pL, pR, at, at + w));
        printf("      POWER: brightness %+.1f dB (wheel %+.1f, depth -100 %+.1f), level %+.1f dB\n", bp - bo, bw - bo, bn - bo, lp - lo);
        CHECK(bp - bo >= 3.0 && lp - lo >= 0.5 && bw - bo >= 3.0 && bn - bo <= -3.0,
              "POWER: pressure (and the wheel) opens and lifts the sound; a negative depth darkens it");
        CHECK(finite(pL) && peak(pL) < 1.0f, "POWER at full pressure: finite, unclipped");
    }

    // (10) Programs, scenes, project.
    {
        Inst a; a.prog(0); a.set(iAmt, fN(2.0f)); a.set(iShape, 1.0f); a.set(iVDel, 0.6f); a.set(iMode, 1.0f); a.run(B);
        a.prog(5); a.run(B); a.prog(0); a.run(B);
        CHECK(a.get(iAmt) == 0.5f && a.get(iShape) == 0.0f && a.get(iVDel) == 0.0f && a.get(iMode) == 0.0f,
              "a program change sets the brass-voice parameters (Init: off, Flt Mode LP)");
        Inst e; e.prog(0); e.run(B);
        const int iSc = P("Scene"), iStore = P("STORE"), iGl = P("Scene Glide");
        e.set(iGl, 0.0f); e.set(iAmt, fN(1.5f)); e.set(iKey, 0.5f); e.set(iStore, 1.0f); e.set(iSc, chN(1, 9)); e.run(B);
        e.set(iAmt, fN(-2.0f)); e.set(iKey, 0.0f); e.run(B);
        e.set(iSc, chN(1, 9)); e.run(B * 4);
        CHECK(std::fabs(e.get(iAmt) - fN(1.5f)) < 1e-4f && std::fabs(e.get(iKey) - 0.5f) < 1e-4f, "a scene recalls Flt Env Amt and Key Track");
        Inst c; c.prog(0);
        c.set(iShape, 1.0f); c.set(iAmt, fN(-3.3f)); c.set(iAtk, 0.2f); c.set(iFall, 0.7f); c.set(iSus, 0.15f); c.set(iBite, 0.66f);
        c.set(iVel, 0.4f); c.set(iKey, 0.75f); c.set(iVDel, 0.3f); c.run(B);
        auto ch = c.chunk();
        Inst d; d.load(ch); d.run(B);
        bool same = true;
        for (int i = iShape; i <= iVDel; ++i) same = same && std::fabs(d.get(i) - c.get(i)) < 1e-6f;
        CHECK(same, "project round trip: every brass-voice parameter comes back");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(0); r.run(B);
            auto rc = r.chunk();
            Inst x; x.set(iAmt, fN(4.0f)); x.set(iShape, 1.0f); x.set(iKey, 1.0f); x.set(iVDel, 1.0f); x.load(rc); x.run(B);
            Inst f;
            bool d0 = true;
            for (int i = iShape; i <= iVDel; ++i) d0 = d0 && std::fabs(x.get(i) - f.get(i)) < 1e-6f;
            CHECK(d0, "a 1.64 project loads every brass-voice parameter at its default (off)");
        }
        else printf("      (no 1.64 reference: old-project check skipped)\n");
    }

    // (11) Block sizes, the scalar path, CPU.
    auto full = [&](Inst& a) {
        dry(a); a.set(iShape, 1.0f); a.set(iSubL, 0.6f); a.set(iCut, cutN(600.0f)); a.set(iReso, 0.4f); a.set(iMode, 1.0f);
        a.set(iAmt, fN(2.5f)); a.set(iAtk, logN(150.0f, 1.0f, 20000.0f)); a.set(iBite, 0.6f); a.set(iVel, 0.5f); a.set(iKey, 0.5f);
        a.set(iM1S, chN(11, 16)); a.set(iM1D, chN(1, nDst)); a.set(iM1A, linN(10.0f, -100.0f, 100.0f)); a.set(iVDel, 0.4f);
        a.set(P("Flt FM"), 0.3f);
    };
    {
        auto run = [&](MainFn fn, int bs, std::vector<float>& L, std::vector<float>& R) {
            Inst a(fn); full(a); a.chord(); a.render(S * 3, L, R, bs); a.chordOff(); a.render(S, L, R, bs);
        };
        std::vector<float> L1, R1, L2, R2, L3, R3; run(nullptr, 128, L1, R1); run(nullptr, 37, L2, R2); run(nullptr, -1, L3, R3);
        const double sig = db(rmsOf(L1, R1, 0, L1.size()));
        const double d2 = db(rmsOf(sub(L1, L2), sub(R1, R2), 0, L1.size())) - sig, d3 = db(rmsOf(sub(L1, L3), sub(R1, R3), 0, L1.size())) - sig;
        printf("      everything on, blocks 128 vs 37: %.1f dB, vs random: %.1f dB re the signal\n", d2, d3);
        CHECK(d2 < -80.0 && d3 < -80.0 && finite(L1) && peak(L1) < 1.0f, "everything on: block-size independent (< -80 dB), finite, unclipped");
        if (g_scalar)
        {
            std::vector<float> L4, R4; run(g_scalar, 128, L4, R4);
            const double d4 = db(rmsOf(sub(L1, L4), sub(R1, R4), 0, L1.size())) - sig;
            printf("      scalar build (arm32 path) vs vector build: %.1f dB re the signal\n", d4);
            CHECK(d4 < -80.0, "the scalar path (arm32) renders what the vector path renders (< -80 dB)");
        }
        else printf("      (no scalar build: arm32-path check skipped)\n");
    }
    if (cpu)
    {
        struct Arg { MainFn fn; int what; };
        auto job = [](void* p) {
            const Arg* g = (const Arg*)p;
            Inst a(g->fn); a.prog(0); a.playing = true;
            if (g->what == 1) a.set(P("Flt Mode"), 1.0f);
            if (g->what == 2) { a.set(P("Flt Env Amt"), linN(2.5f, -5.0f, 5.0f)); a.set(P("Env Bite"), 0.6f); a.set(P("Key Track"), 0.5f); a.set(P("Vel Bright"), 0.5f); }
            if (g->what == 3)
            {
                a.set(P("Flt Mode"), 1.0f); a.set(P("Flt Env Amt"), linN(2.5f, -5.0f, 5.0f)); a.set(P("Env Bite"), 0.6f);
                a.set(P("Key Track"), 0.5f); a.set(P("Vel Bright"), 0.5f); a.set(P("Sub Shape"), 1.0f); a.set(P("Sub Level"), 0.5f);
            }
            if (g->what == 4) a.set(P("Sub Level"), 0.5f);
            if (g->what == 5) { a.set(P("Sub Level"), 0.5f); a.set(P("Sub Shape"), 1.0f); }
            a.midi(0x90, 36, 100); a.midi(0x90, 43, 100); a.midi(0x90, 48, 100); a.midi(0x90, 55, 100);
            a.midi(0x90, 60, 100); a.midi(0x90, 64, 100); a.midi(0x90, 67, 100); a.midi(0x90, 72, 100);
            a.run((int)SR * 10);
        };
        const char* names[6] = {"plain (Init, 8 voices)", "LP24 Warm", "filter env + Bite + Key + Vel", "everything", "Sub 50 % Sine", "Sub 50 % Parabola"};
        SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << 2);   // one core: less turbo / migration noise
        for (int pass = 0; pass < (g_scalar ? 2 : 1); ++pass)
        {
            MainFn fn = pass == 0 ? g_main : g_scalar;
            double t[6];
            for (int k = 0; k < 6; ++k) t[k] = 1e9;
            const int reps = std::getenv("BENCH_CPU") ? std::max(1, std::atoi(std::getenv("BENCH_CPU"))) : 7;
            for (int r = 0; r < reps; ++r)
                for (int k = 0; k < 6; ++k) { Arg g{fn, k}; t[k] = std::min(t[k], secondsOf(job, &g)); }
            printf("      CPU 10 s, %s build:", pass == 0 ? "vector (arm64 path)" : "scalar (arm32 path)");
            for (int k = 0; k < 6; ++k) printf(" %s %.3f s%s", names[k], t[k], k ? "" : ",");
            printf("\n      ratios: LP24 Warm x%.3f, filter env x%.3f, everything x%.3f, Parabola vs Sine sub x%.3f\n",
                   t[1] / t[0], t[2] / t[0], t[3] / t[0], t[5] / t[4]);
            // Loose bounds (desktop timing is noisy; best of BENCH_CPU interleaved runs, default 7): a guard against a
            // per-sample mistake, not a measurement. The numbers above are the measurement.
            CHECK(t[1] / t[0] <= 1.5 && t[2] / t[0] <= 1.5 && t[3] / t[0] <= 1.7,
                  pass == 0 ? "CPU vector path (desktop): Warm <= x1.5, filter env <= x1.5, everything <= x1.7"
                            : "CPU scalar path (desktop): Warm <= x1.5, filter env <= x1.5, everything <= x1.7");
        }
    }
    return finish();
}
