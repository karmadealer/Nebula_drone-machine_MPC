// 1.66 harness: the effects (plan 2026-12-04, phase 2) - Dly Mode (Stereo / Ping-Pong), Dly Sat, Ens Mode (Normal /
// Vintage) and Rev Mode Vast.
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: efxtest <nebula.dll> [<1.65 nebula_ref.dll> | -] [<scalar nebula.dll> | -] [cpu]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/efxtest.cpp -o <tmp>/efxtest.exe
// The scalar DLL (optional, a build with -DNEBULA_SCALAR: the arm32 path) must have another file name than the first.
//
// (1) layout: 3 parameters appended after VLFO Delay (Dly Mode, Dly Sat, Ens Mode), defaults (Stereo, 0, Normal) and
//     value texts; Rev Mode has 3 choices (Classic, Lush, Vast) and Lush keeps its text;
// (2) at rest: Dly Mode / Dly Sat with Dly Mix 0, Ens Mode with Ensemble 0, Vast with Rev Mix 0: bit for bit;
// (3) Ping-Pong (Dly Time 300 ms): the first echo on the left only (>= 15 dB over the right), the second on the right
//     only, 1.5 x 300 ms later (2 : 3); Stereo: both sides together; Dly Sync 1/4 at 120 BPM: left 500 ms, right
//     1250 ms;
// (4) Stereo <-> Ping-Pong while echoes ring, and Dly Sat 0 <-> 100: no click (largest sample step after a switch
//     within 1.5 x the largest before);
// (5) Dly Sat: the repeats of a pure low tone get a 2nd harmonic (> -40 dB re the fundamental; clean: < -55 dB) and a
//     darker top (>= 3 dB less in 2-8 kHz re the whole); feedback 95 % with Sat 100 % stays finite and unclipped;
// (6) Ens Mode Vintage: a different sound at the same level (within 1.5 dB), a darker top (8-16 kHz), Normal <->
//     Vintage without click;
// (7) Rev Mode Vast: decay time through the plugin (a burst, Rev Mix 100 %, Schroeder T30): Classic / Lush / Vast at
//     Rev Size 100 % (each 26-34 s, Vast >= Classic) and at 50 % (Vast >= 1.3 x Lush); a held drone (Noise osc, broadband) at the
//     level of Lush (within 1.5 dB); Classic <-> Vast and Lush <-> Vast while it plays without click; Freeze holds a Vast tail;
//     switching to Vast while frozen changes nothing until Freeze is released (bit for bit), then it does; Spectral
//     Freeze and Quality Eco with Vast finite; 60 s of Vast at Rev Size / Shimmer / Bloom 100 % finite, unclipped,
//     no runaway;
// (8) programs, scenes and project: a program change sets them (Init: Stereo / 0 / Normal, Classic), a scene recalls
//     them, project round trip; with the 1.65 reference: a 1.65 project loads them at default, a 1.65 scene with Rev
//     Mode Lush recalls Lush (not Vast);
// (9) blocks 128 / 37 / random < -80 dB with everything on; the scalar build (arm32 path) within -80 dB of the vector
//     one; with "cpu": the cost of Ping-Pong + Sat, Vintage, Vast (vs Classic and vs Lush) and everything on
//     (Init with 8 notes, 10 s, best of BENCH_REPS = 7 rounds, pinned to CPU BENCH_CPU = 2), vector and scalar;
//     Ping-Pong alone too.
#include "nebharness.h"

static MainFn g_scalar = nullptr;

static double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }
static double rmsOf(const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = a; i < b && i < L.size(); ++i) { s += (double)L[i] * L[i] + (double)R[i] * R[i]; ++n; }
    return n ? std::sqrt(s / (2.0 * (double)n)) : 0.0;
}
static double chDb(const std::vector<float>& X, size_t a, size_t b)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = a; i < b && i < X.size(); ++i) { s += (double)X[i] * X[i]; ++n; }
    return 10.0 * std::log10(s / (double)std::max<size_t>(n, 1) + 1e-30);
}
static std::vector<float> sub(const std::vector<float>& a, const std::vector<float>& b)
{
    std::vector<float> d(std::min(a.size(), b.size()));
    for (size_t i = 0; i < d.size(); ++i) d[i] = a[i] - b[i];
    return d;
}
// Schroeder backward integration of (L, R) from `from`, T30 fit (-5 .. -35 dB), seconds; -1 if not reached.
static double t60Of(const std::vector<float>& L, const std::vector<float>& R, size_t from)
{
    const size_t hop = (size_t)(0.02 * SR);
    std::vector<double> e;
    for (size_t i = from; i + hop <= L.size(); i += hop)
    {
        double s = 0.0;
        for (size_t k = i; k < i + hop; ++k) s += (double)L[k] * L[k] + (double)R[k] * R[k];
        e.push_back(s);
    }
    std::vector<double> c(e.size() + 1, 0.0);
    for (size_t i = e.size(); i-- > 0;) c[i] = c[i + 1] + e[i];
    if (c[0] <= 0.0) return -1.0;
    auto d = [&](size_t i) { return 10.0 * std::log10(std::max(1e-30, c[i] / c[0])); };
    long i5 = -1, i35 = -1;
    for (size_t i = 0; i < e.size(); ++i)
    {
        if (i5 < 0 && d(i) <= -5.0) i5 = (long)i;
        if (d(i) <= -35.0) { i35 = (long)i; break; }
    }
    if (i5 < 0 || i35 < 0) return -1.0;
    double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
    for (long i = i5; i <= i35; ++i) { const double x = (double)i * (double)hop / SR, y = d((size_t)i); sx += x; sy += y; sxx += x * x; sxy += x * y; ++n; }
    return -60.0 / ((n * sxy - sx * sy) / (n * sxx - sx * sx));
}

static int iDMode, iDSat, iEMode, iVDel, iRevMode, iRevMix, iRevSize, iDlyMix, iDlyFb, iDlyTime, iDlySync, iDlyDiv, iDlyTone;
static int iEns, iEnsD, iDrive, iShim, iBloom, iCut, iO1L, iO2L, iSubL, iDrift, iWow, iChord, iEvoD, iMove, iAir, iRel, iAtkA;
static int iFreeze, iFrzMode, iQual, iPrsA1, iDamp, iPre;

static float rmN(int k) { return chN(k, 3); }   // Rev Mode: 0 Classic, 1 Lush, 2 Vast

// A dry, steady voice: no FX, no evolution / drift, no chord tones, fast amp attack.
static void dry(Inst& a)
{
    a.prog(0);
    a.set(iRevMix, 0.0f); a.set(iDlyMix, 0.0f); a.set(iEns, 0.0f); a.set(iShim, 0.0f); a.set(iBloom, 0.0f);
    a.set(iDrive, 0.0f); a.set(iDrift, 0.0f); a.set(iWow, 0.0f); a.set(iEvoD, 0.0f); a.set(iMove, 0.0f);
    a.set(iChord, 0.0f); a.set(iAtkA, logN(5.0f, 1.0f, 20000.0f)); a.set(iRel, logN(300.0f, 10.0f, 30000.0f));
    a.set(P("LFO Depth"), 0.0f); a.set(iAir, 0.0f); a.set(P("Noise Level"), 0.0f); a.set(iPrsA1, 0.5f);
}
static void note(Inst& a, int n, int vel) { a.midi(0x90, (unsigned char)n, (unsigned char)vel); }
static void noteOff(Inst& a, int n) { a.midi(0x80, (unsigned char)n, 0); }
// A short burst (40 ms note, 20 ms release) into the delay only: Dly Mix 100 %, the given feedback and time.
static void burstSetup(Inst& a, float fbPct, float timeMs)
{
    dry(a);
    a.set(iRel, logN(20.0f, 10.0f, 30000.0f));
    a.set(iDlyMix, 1.0f); a.set(iDlyFb, linN(fbPct, 0.0f, 95.0f)); a.set(iDlySync, 0.0f);
    a.set(iDlyTime, logN(timeMs, 20.0f, 2000.0f)); a.set(iDlyTone, logN(6000.0f, 500.0f, 12000.0f));
}
static void burst(Inst& a, int n, std::vector<float>& L, std::vector<float>& R, int totalFrames)
{
    a.run((int)(2.0 * SR));   // Dly Time glides (250 ms): let it settle on the time just set
    note(a, n, 110); a.render((int)(0.04 * SR), L, R); noteOff(a, n);
    a.render(totalFrames - (int)(0.04 * SR), L, R);
}
// Largest sample step of L / R in [a, b).
static float stepOf(const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{
    return std::max(maxStep(L, a, b), maxStep(R, a, b));
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "efxtest <nebula.dll> [<1.65 nebula_ref.dll> | -] [<scalar nebula.dll> | -] [cpu]");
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
    iDMode = P("Dly Mode"); iDSat = P("Dly Sat"); iEMode = P("Ens Mode"); iVDel = P("VLFO Delay"); iRevMode = P("Rev Mode");
    iRevMix = P("Rev Mix"); iRevSize = P("Rev Size"); iDlyMix = P("Dly Mix"); iDlyFb = P("Dly Feedbk"); iDlyTime = P("Dly Time");
    iDlySync = P("Dly Sync"); iDlyDiv = P("Dly Div"); iDlyTone = P("Dly Tone"); iEns = P("Ensemble"); iEnsD = P("Ens Depth");
    iDrive = P("Tape Drive"); iShim = P("Shimmer"); iBloom = P("Bloom"); iCut = P("Cutoff"); iO1L = P("Osc1 Level");
    iO2L = P("Osc2 Level"); iSubL = P("Sub Level"); iDrift = P("Drift"); iWow = P("Wow"); iChord = P("Chord Level");
    iEvoD = P("Evo Depth"); iMove = P("Movement"); iAir = P("Air"); iRel = P("Amp Release"); iAtkA = P("Amp Attack");
    iFreeze = P("Freeze"); iFrzMode = P("Freeze Mode"); iQual = P("Quality"); iPrsA1 = P("Press Amt 1"); iDamp = P("Damping");
    iPre = P("Pre-Delay");
    const int S = (int)SR;

    // (1) Layout, defaults, texts.
    {
        Inst a; a.prog(0);
        CHECK(iDMode == iVDel + 1 && iDSat == iVDel + 2 && iEMode == iVDel + 3 && a.e->numParams >= iVDel + 4,
              "3 parameters appended after VLFO Delay (Dly Mode, Dly Sat, Ens Mode; 1.67: City follows them)");
        CHECK(a.get(iDMode) == 0.0f && a.get(iDSat) == 0.0f && a.get(iEMode) == 0.0f && a.get(iRevMode) == 0.0f,
              "defaults: Dly Mode Stereo, Dly Sat 0, Ens Mode Normal (Rev Mode Classic)");
        const std::string t0 = a.textNow(iDMode), t1 = a.textNow(iDSat), t2 = a.textNow(iEMode);
        a.set(iDMode, 1.0f); a.set(iDSat, 0.5f); a.set(iEMode, 1.0f); a.set(iRevMode, rmN(2));
        const std::string u0 = a.text(iDMode), u1 = a.text(iDSat), u2 = a.text(iEMode), u3 = a.text(iRevMode);
        a.set(iRevMode, rmN(1));
        const std::string u4 = a.text(iRevMode);
        a.set(iDSat, 0.9f);
        const std::string u5 = a.text(iDSat);
        printf("      texts: %s | %s | %s ; %s | %s | %s | %s | %s | %s\n", t0.c_str(), t1.c_str(), t2.c_str(), u0.c_str(),
               u1.c_str(), u2.c_str(), u3.c_str(), u4.c_str(), u5.c_str());
        CHECK(t0.find("Stereo") == 0 && t1 == "Off" && t2.find("Normal") == 0 && u0.find("Ping-Pong") == 0
              && u1.find("50 %") != std::string::npos && u2.find("Vintage") == 0 && u3.find("Vast") == 0
              && u4.find("Lush") == 0 && u5.find("Dark") == 0,
              "value texts: Stereo, Off, Normal; Ping-Pong, \"... 50 %\", Vintage, Rev Mode Vast (3rd) and Lush (2nd), Dark at 90 %");
    }

    // (2) At rest: nothing changes.
    {
        auto same = [&](void (*mod)(Inst&)) {
            Inst a, b; a.prog(0); b.prog(0); mod(b);
            a.chord(); b.chord();
            std::vector<float> aL, aR, bL, bR;
            a.render(S * 2, aL, aR); b.render(S * 2, bL, bR);
            a.chordOff(); b.chordOff(); a.render(S, aL, aR); b.render(S, bL, bR);
            return aL == bL && aR == bR;
        };
        auto same2 = [&](void (*setup)(Inst&), void (*mod)(Inst&)) {
            Inst a, b; a.prog(0); b.prog(0); setup(a); setup(b); mod(b);
            a.chord(); b.chord();
            std::vector<float> aL, aR, bL, bR;
            a.render(S * 2, aL, aR); b.render(S * 2, bL, bR);
            return aL == bL && aR == bR;
        };
        CHECK(same2([](Inst& a) { a.set(iDlyMix, 0.0f); }, [](Inst& b) { b.set(iDMode, 1.0f); b.set(iDSat, 1.0f); }),
              "Dly Mode Ping-Pong and Dly Sat 100 % with Dly Mix 0: bit for bit");
        CHECK(same2([](Inst& a) { a.set(iEns, 0.0f); }, [](Inst& b) { b.set(iEMode, 1.0f); }),
              "Ens Mode Vintage with Ensemble 0: bit for bit");
        CHECK(same2([](Inst& a) { a.set(iRevMix, 0.0f); }, [](Inst& b) { b.set(iRevMode, rmN(2)); }),
              "Rev Mode Vast with Rev Mix 0: bit for bit");
        CHECK(same([](Inst& b) { b.set(iDMode, 0.0f); b.set(iDSat, 0.0f); b.set(iEMode, 0.0f); }),
              "the three at their defaults, set explicitly: bit for bit");
    }

    // (3) Ping-Pong: where and when the echoes are.
    {
        auto run = [&](float mode, std::vector<float>& L, std::vector<float>& R) {
            Inst a; burstSetup(a, 50.0f, 300.0f); a.set(iDMode, mode); a.run(B * 4);
            burst(a, 60, L, R, S * 2);
        };
        std::vector<float> sL, sR, pL, pR;
        run(0.0f, sL, sR); run(1.0f, pL, pR);
        const size_t w = (size_t)(0.03 * SR);
        auto at = [&](double ms) { return (size_t)(ms * 0.001 * SR); };
        // Echo windows: the burst is 40 ms + 20 ms release; an echo occupies [t, t + 60 ms).
        const double eL1 = chDb(pL, at(300), at(300) + 2 * w), eR1 = chDb(pR, at(300), at(300) + 2 * w);
        const double eL2 = chDb(pL, at(750), at(750) + 2 * w), eR2 = chDb(pR, at(750), at(750) + 2 * w);
        const double eL3 = chDb(pL, at(1050), at(1050) + 2 * w), eR3 = chDb(pR, at(1050), at(1050) + 2 * w);
        const double gap = chDb(pR, at(450), at(450) + 2 * w);   // nothing between the first and the second echo
        const double sL1 = chDb(sL, at(300), at(300) + 2 * w), sR1 = chDb(sR, at(300), at(300) + 2 * w);
        printf("      Ping-Pong 300 ms: echo 1 (300 ms) L %.1f / R %.1f dB, echo 2 (750 ms) L %.1f / R %.1f dB, echo 3 (1050 ms) L %.1f / R %.1f dB; R at 450 ms %.1f dB\n",
               eL1, eR1, eL2, eR2, eL3, eR3, gap);
        printf("      Stereo 300 ms: echo 1 L %.1f / R %.1f dB\n", sL1, sR1);
        CHECK(eL1 - eR1 >= 15.0 && eR2 - eL2 >= 15.0 && eL3 - eR3 >= 15.0 && eR2 - gap >= 20.0,
              "Ping-Pong: echo 1 left, echo 2 right 1.5 x Dly Time later (2 : 3), echo 3 left again (>= 15 dB apart)");
        CHECK(std::fabs(sL1 - sR1) < 3.0, "Stereo: the first echo on both sides (within 3 dB), as before");
        CHECK(finite(pL) && peak(pL) < 1.0f && peak(pR) < 1.0f, "Ping-Pong: finite, unclipped");
        // Dly Sync 1/4 at 120 BPM: left 500 ms, right 1250 ms.
        Inst a; burstSetup(a, 50.0f, 300.0f); a.set(iDMode, 1.0f); a.set(iDlySync, 1.0f);
        float q = -1.0f;
        for (int k = 0; k <= 400 && q < 0.0f; ++k) { a.set(iDlyDiv, (float)k / 400.0f); if (a.textNow(iDlyDiv) == "1/4") q = (float)k / 400.0f; }
        a.set(iDlyDiv, q); a.run(B * 8);
        std::vector<float> yL, yR; burst(a, 60, yL, yR, S * 3);
        const double y1 = chDb(yL, at(500), at(500) + 2 * w) - chDb(yR, at(500), at(500) + 2 * w);
        const double y2 = chDb(yR, at(1250), at(1250) + 2 * w) - chDb(yL, at(1250), at(1250) + 2 * w);
        const double y0 = chDb(yR, at(750), at(750) + 2 * w);
        printf("      Ping-Pong Dly Sync 1/4 (div %.3f) at 120 BPM: L-R at 500 ms %+.1f dB, R-L at 1250 ms %+.1f dB, R at 750 ms %.1f dB\n",
               q, y1, y2, y0);
        CHECK(q >= 0.0f && y1 >= 15.0 && y2 >= 15.0 && chDb(yR, at(1250), at(1250) + 2 * w) - y0 >= 20.0,
              "Ping-Pong with Dly Sync 1/4 at 120 BPM: left at 500 ms, right at 1250 ms (1/4D later)");
    }

    // (4) Switches while echoes ring: no click.
    {
        auto sw = [&](int param, float v0, float v1, const char* what) {
            Inst a; dry(a); a.set(iDlyMix, 0.6f); a.set(iDlyFb, linN(75.0f, 0.0f, 95.0f)); a.set(iDlySync, 0.0f);
            a.set(iDlyTime, logN(260.0f, 20.0f, 2000.0f)); a.set(param, v0);
            a.chord();
            std::vector<float> L, R; a.render(S * 2, L, R);
            float worst = 0.0f, base = 0.0f;
            for (int k = 0; k < 6; ++k)
            {
                const size_t t0 = L.size();
                base = std::max(base, stepOf(L, R, t0 - (size_t)(S / 2), t0));
                a.set(param, (k & 1) ? v0 : v1);
                a.render(S / 2, L, R);
                worst = std::max(worst, stepOf(L, R, t0, t0 + (size_t)(0.06 * SR)));
            }
            printf("      %s: largest step after a switch %.4f, before %.4f (x%.2f)\n", what, worst, base, worst / std::max(base, 1e-9f));
            return worst <= 1.5f * base && finite(L);
        };
        CHECK(sw(iDMode, 0.0f, 1.0f, "Stereo <-> Ping-Pong"), "Stereo <-> Ping-Pong while echoes ring: no click");
        CHECK(sw(iDSat, 0.0f, 1.0f, "Dly Sat 0 <-> 100 %"), "Dly Sat 0 <-> 100 % while echoes ring: no click");
    }

    // (5) Dly Sat: harmonics and a darker top in the repeats; bounded at the top.
    {
        auto run = [&](float sat, float fb, int n, std::vector<float>& L, std::vector<float>& R) {
            Inst a; burstSetup(a, fb, 400.0f); a.set(iDSat, sat);
            a.set(iO1L, 0.0f); a.set(iO2L, 0.0f); a.set(iSubL, 1.0f); a.set(iCut, 1.0f);   // the sub alone: a sine
            a.set(iRel, logN(20.0f, 10.0f, 30000.0f)); a.run((int)(2.0 * SR));
            note(a, n, 127); a.render((int)(0.3 * SR), L, R); noteOff(a, n); a.render(S * 3, L, R);
        };
        std::vector<float> cL, cR, sL, sR;
        run(0.0f, 70.0f, 60, cL, cR); run(1.0f, 70.0f, 60, sL, sR);
        const double f0 = 440.0 * std::pow(2.0, (60.0 - 69.0) / 12.0) * 0.5;   // the sub: an octave under note 60
        const size_t n = 8192, at = (size_t)(1.25 * SR);                          // inside the 3rd repeat (1.2 .. 1.5 s)
        const double c1 = tone(cL, cR, at, n, f0), c2 = tone(cL, cR, at, n, 2.0 * f0);
        const double s1 = tone(sL, sR, at, n, f0), s2 = tone(sL, sR, at, n, 2.0 * f0);
        printf("      3rd repeat of a %.1f Hz sine: 2nd harmonic clean %.1f dB, Sat 100 %% %.1f dB re the fundamental\n", f0, c2 - c1, s2 - s1);
        CHECK(c2 - c1 < -55.0 && s2 - s1 > -40.0, "Dly Sat: the repeats of a pure tone gain harmonics (2nd > -40 dB; clean < -55 dB)");
        std::vector<float> bL, bR, dL, dR;
        auto runB = [&](float sat, std::vector<float>& L, std::vector<float>& R) {
            Inst a; burstSetup(a, 70.0f, 400.0f); a.set(iDSat, sat); a.set(iCut, 1.0f); a.run(B * 4);
            burst(a, 60, L, R, S * 3);
        };
        runB(0.0f, bL, bR); runB(1.0f, dL, dR);
        const size_t m = 4096, e3 = (size_t)(1.2 * SR);
        const double bb = band(bL, bR, e3, m, 2000.0, 8000.0) - band(bL, bR, e3, m, 40.0, 16000.0);
        const double bd = band(dL, dR, e3, m, 2000.0, 8000.0) - band(dL, dR, e3, m, 40.0, 16000.0);
        printf("      3rd repeat of a saw burst: 2-8 kHz re the whole: clean %.1f dB, Sat 100 %% %.1f dB\n", bb, bd);
        CHECK(bd <= bb - 3.0, "Dly Sat: darker repeats (>= 3 dB less 2-8 kHz)");
        std::vector<float> hL, hR;
        {
            Inst a; dry(a); a.set(iDlyMix, 1.0f); a.set(iDlyFb, 1.0f); a.set(iDSat, 1.0f); a.set(iDMode, 1.0f);
            a.set(iDlySync, 0.0f); a.set(iDlyTime, logN(150.0f, 20.0f, 2000.0f)); a.set(iCut, 1.0f);
            a.chord(); a.render(S * 20, hL, hR);
        }
        const double h1 = db(rmsOf(hL, hR, (size_t)S * 8, (size_t)S * 10)), h2 = db(rmsOf(hL, hR, (size_t)S * 18, (size_t)S * 20));
        printf("      feedback 95 %%, Sat 100 %%, Ping-Pong, a chord 20 s: level %.1f dB at 8 s, %.1f dB at 18 s, peak %.3f\n", h1, h2, peak(hL));
        CHECK(finite(hL) && finite(hR) && peak(hL) < 1.0f && peak(hR) < 1.0f && h2 - h1 < 3.0,
              "Dly Sat 100 % at feedback 95 %: finite, unclipped, no runaway");
    }

    // (6) Ens Mode Vintage.
    {
        auto run = [&](float mode, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(iEns, 0.8f); a.set(iEnsD, 0.6f); a.set(iEMode, mode); a.set(iCut, 1.0f);
            a.chord(); a.render(S * 3, L, R);
        };
        std::vector<float> nL, nR, vL, vR; run(0.0f, nL, nR); run(1.0f, vL, vR);
        const size_t a0 = (size_t)S, a1 = (size_t)S * 3;
        const double ln = db(rmsOf(nL, nR, a0, a1)), lv = db(rmsOf(vL, vR, a0, a1));
        const double dif = db(rmsOf(sub(nL, vL), sub(nR, vR), a0, a1)) - ln;
        const size_t m = 16384;
        const double tn = band(nL, nR, a0, m, 8000.0, 16000.0) - band(nL, nR, a0, m, 40.0, 16000.0);
        const double tv = band(vL, vR, a0, m, 8000.0, 16000.0) - band(vL, vR, a0, m, 40.0, 16000.0);
        printf("      Ens Mode: Vintage level %+.2f dB re Normal, difference %.1f dB re the signal, 8-16 kHz %.1f vs %.1f dB\n",
               lv - ln, dif, tv, tn);
        CHECK(std::fabs(lv - ln) < 1.5 && dif > -30.0 && tv < tn - 0.5, "Vintage: another movement at the same level (1.5 dB), a darker top");
        Inst a; dry(a); a.set(iEns, 0.8f); a.set(iEnsD, 0.6f); a.set(iCut, 1.0f); a.chord();
        std::vector<float> L, R; a.render(S * 2, L, R);
        float worst = 0.0f, base = 0.0f;
        for (int k = 0; k < 6; ++k)
        {
            const size_t t0 = L.size();
            base = std::max(base, stepOf(L, R, t0 - (size_t)(S / 2), t0));
            a.set(iEMode, (k & 1) ? 0.0f : 1.0f); a.render(S / 2, L, R);
            worst = std::max(worst, stepOf(L, R, t0, t0 + (size_t)(0.08 * SR)));
        }
        printf("      Normal <-> Vintage: largest step after a switch %.4f, before %.4f\n", worst, base);
        CHECK(worst <= 1.5f * base && finite(L), "Normal <-> Vintage while playing: no click");
    }

    // (7) Rev Mode Vast.
    {
        // Decay through the plugin: a burst, Rev Mix 100 %, Damping 0, the tail measured from 0.5 s.
        auto t60 = [&](int mode, float size) {
            Inst a; dry(a); a.set(iRel, logN(20.0f, 10.0f, 30000.0f)); a.set(iRevMix, 1.0f); a.set(iRevSize, size);
            a.set(iRevMode, rmN(mode)); a.set(iDamp, 0.0f); a.set(iPre, 0.0f); a.run(S);
            std::vector<float> L, R; burst(a, 48, L, R, S * 34);
            return t60Of(L, R, (size_t)(S / 2));
        };
        const double c100 = t60(0, 1.0f), l100 = t60(1, 1.0f), v100 = t60(2, 1.0f), l50 = t60(1, 0.5f), v50 = t60(2, 0.5f);
        const double c0 = t60(0, 0.0f), l0 = t60(1, 0.0f), v0 = t60(2, 0.0f);
        printf("      T60 at Rev Size 100 %%: Classic %.1f s, Lush %.1f s, Vast %.1f s; 50 %%: Lush %.1f s, Vast %.1f s; 0 %%: Classic %.2f, Lush %.2f, Vast %.2f s\n",
               c100, l100, v100, l50, v50, c0, l0, v0);
        CHECK(c100 > 26.0 && c100 < 34.0 && l100 > 26.0 && l100 < 34.0 && v100 > 26.0 && v100 < 34.0 && v100 >= c100 - 0.5,
              "Rev Size 100 %: every mode decays in 26-34 s (Classic / Lush already ~29 s), Vast at least as long");
        CHECK(v50 >= 1.3 * l50 && v0 >= 2.0 * l0, "Vast decays longer than Lush at smaller sizes (50 %: >= x1.3; 0 %: >= x2)");

        // A held drone: level of Vast vs Lush. Measured on a broadband source (the Noise oscillator alone, filter
        // open): a few pure tones land on or between the reverb's modes, so any two modes (even Classic vs Lush)
        // differ by several dB on a 3-note chord; the chord is printed for information.
        auto drone = [&](int mode, bool noise, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(iRevMix, 0.6f); a.set(iRevSize, 0.7f); a.set(iRevMode, rmN(mode));
            if (noise) { a.set(iO1L, 0.0f); a.set(iO2L, 0.0f); a.set(iSubL, 0.0f); a.set(P("Noise Level"), 1.0f); a.set(iCut, 1.0f); }
            a.chord(); a.render(S * 8, L, R);
        };
        std::vector<float> lL, lR, vL, vR, cL, cR, dL, dR;
        drone(1, true, lL, lR); drone(2, true, vL, vR); drone(1, false, cL, cR); drone(2, false, dL, dR);
        const double ll = db(rmsOf(lL, lR, (size_t)S * 5, (size_t)S * 8)), lv = db(rmsOf(vL, vR, (size_t)S * 5, (size_t)S * 8));
        const double cl = db(rmsOf(cL, cR, (size_t)S * 5, (size_t)S * 8)), cv = db(rmsOf(dL, dR, (size_t)S * 5, (size_t)S * 8));
        printf("      held noise, Rev Mix 60 %%, Size 70 %%: Vast %+.2f dB re Lush (a 3-note chord: %+.2f dB, mode luck)\n", lv - ll, cv - cl);
        CHECK(std::fabs(lv - ll) < 1.5 && finite(vL) && peak(vL) < 1.0f && finite(dL) && peak(dL) < 1.0f,
              "Vast plays at the level of Lush (broadband, within 1.5 dB), finite, unclipped");

        // Switches while it plays: no click.
        auto sw = [&](int m0, int m1, const char* what) {
            Inst a; dry(a); a.set(iRevMix, 0.7f); a.set(iRevSize, 0.8f); a.set(iRevMode, rmN(m0)); a.set(iShim, 0.3f);
            a.chord();
            std::vector<float> L, R; a.render(S * 3, L, R);
            float worst = 0.0f, base = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                const size_t t0 = L.size();
                base = std::max(base, stepOf(L, R, t0 - (size_t)S, t0));
                a.set(iRevMode, rmN((k & 1) ? m0 : m1)); a.render(S * 2, L, R);
                worst = std::max(worst, stepOf(L, R, t0, t0 + (size_t)(S * 2)));
            }
            printf("      %s: largest step in the 2 s after a switch %.4f, before %.4f\n", what, worst, base);
            return worst <= 1.5f * base && finite(L);
        };
        CHECK(sw(0, 2, "Classic <-> Vast"), "Classic <-> Vast while playing: no click");
        CHECK(sw(1, 2, "Lush <-> Vast"), "Lush <-> Vast while playing: no click");

        // Freeze: holds a Vast tail; a switch to Vast while frozen waits for the release.
        {
            Inst a; dry(a); a.set(iRevMix, 1.0f); a.set(iRevSize, 0.8f); a.set(iRevMode, rmN(2)); a.chord();
            std::vector<float> L, R; a.render(S * 3, L, R);
            a.set(iFreeze, 1.0f); a.run(S); a.chordOff(); a.render(S * 12, L, R);
            const double f1 = db(rmsOf(L, R, (size_t)S * 5, (size_t)S * 6)), f2 = db(rmsOf(L, R, (size_t)S * 14, (size_t)S * 15));
            printf("      Vast frozen: level %.1f dB 1 s after the release, %.1f dB 10 s later\n", f1, f2);
            CHECK(std::fabs(f2 - f1) < 3.0 && finite(L) && peak(L) < 1.0f, "Freeze holds a Vast tail (within 3 dB over 10 s)");
        }
        {
            auto frozen = [&](bool toVast, bool release, std::vector<float>& L, std::vector<float>& R) {
                Inst a; dry(a); a.set(iRevMix, 1.0f); a.set(iRevSize, 0.7f); a.set(iRevMode, rmN(1)); a.chord();
                a.run(S * 3); a.set(iFreeze, 1.0f); a.run(S); a.chordOff(); a.run(S);
                if (toVast) a.set(iRevMode, rmN(2));
                a.render(S * 3, L, R);
                if (release) { a.set(iFreeze, 0.0f); a.render(S * 3, L, R); }
            };
            std::vector<float> aL, aR, bL, bR, cL, cR, dL, dR;
            frozen(false, false, aL, aR); frozen(true, false, bL, bR);
            CHECK(aL == bL && aR == bR, "Lush -> Vast while frozen: nothing changes while Freeze holds (bit for bit)");
            frozen(false, true, cL, cR); frozen(true, true, dL, dR);
            const double d = db(rmsOf(sub(cL, dL), sub(cR, dR), (size_t)S * 4, (size_t)S * 6)) - db(rmsOf(cL, cR, (size_t)S * 4, (size_t)S * 6));
            printf("      after the release: Vast vs Lush %.1f dB re the signal\n", d);
            CHECK(d > -30.0 && finite(dL), "... and after the release the tail becomes Vast");
        }
        // Spectral Freeze, Eco, the worst case.
        {
            Inst a; dry(a); a.set(iRevMix, 1.0f); a.set(iRevSize, 0.9f); a.set(iRevMode, rmN(2)); a.set(iFrzMode, 1.0f); a.chord();
            std::vector<float> L, R; a.render(S * 3, L, R); a.set(iFreeze, 1.0f); a.render(S * 4, L, R); a.chordOff();
            a.render(S * 4, L, R); a.set(iFreeze, 0.0f); a.render(S * 4, L, R);
            CHECK(finite(L) && finite(R) && peak(L) < 1.0f && db(rmsOf(L, R, (size_t)S * 9, (size_t)S * 11)) > -60.0,
                  "Vast with Spectral Freeze: holds, finite, unclipped");
            Inst e, f; dry(e); dry(f);
            for (Inst* x : {&e, &f}) { x->set(iQual, 0.0f); x->set(iRevMix, 0.8f); x->set(iRevSize, 0.8f); }
            e.set(iRevMode, rmN(1)); f.set(iRevMode, rmN(2)); e.chord(); f.chord();
            std::vector<float> eL, eR, fL, fR; e.render(S * 6, eL, eR); f.render(S * 6, fL, fR);
            const double d = db(rmsOf(sub(eL, fL), sub(eR, fR), (size_t)S * 3, (size_t)S * 6)) - db(rmsOf(eL, eR, (size_t)S * 3, (size_t)S * 6));
            const double lv = db(rmsOf(fL, fR, (size_t)S * 3, (size_t)S * 6)) - db(rmsOf(eL, eR, (size_t)S * 3, (size_t)S * 6));
            printf("      Quality Eco: Vast vs Lush (= Classic in Eco) %.1f dB re the signal, level %+.2f dB\n", d, lv);
            CHECK(d > -30.0 && std::fabs(lv) < 2.0 && finite(fL) && peak(fL) < 1.0f, "Quality Eco: Vast runs (on the Classic loop), same level, finite");
            Inst w; dry(w); w.set(iRevMix, 1.0f); w.set(iRevSize, 1.0f); w.set(iShim, 1.0f); w.set(iBloom, 1.0f);
            w.set(iRevMode, rmN(2)); w.set(P("Shim Blend"), 1.0f); w.chord();
            std::vector<float> wL, wR; w.render(S * 60, wL, wR);
            const double w1 = db(rmsOf(wL, wR, (size_t)S * 20, (size_t)S * 25)), w2 = db(rmsOf(wL, wR, (size_t)S * 55, (size_t)S * 60));
            printf("      Vast, Size / Shimmer / Bloom / Shim Blend 100 %%, 60 s: %.1f dB at 20 s, %.1f dB at 55 s, peak %.3f\n", w1, w2, peak(wL));
            CHECK(finite(wL) && finite(wR) && peak(wL) < 1.0f && peak(wR) < 1.0f && w2 - w1 < 3.0,
                  "Vast at Size / Shimmer / Bloom 100 % for 60 s: finite, unclipped, no runaway");
        }
    }

    // (8) Programs, scenes, project.
    {
        Inst a; a.prog(0); a.set(iDMode, 1.0f); a.set(iDSat, 0.7f); a.set(iEMode, 1.0f); a.set(iRevMode, rmN(2)); a.run(B);
        a.prog(5); a.run(B); a.prog(0); a.run(B);
        CHECK(a.get(iDMode) == 0.0f && a.get(iDSat) == 0.0f && a.get(iEMode) == 0.0f && a.get(iRevMode) == 0.0f,
              "a program change sets them (Init: Stereo, 0, Normal, Classic)");
        Inst e; e.prog(0); e.run(B);
        const int iSc = P("Scene"), iStore = P("STORE"), iGl = P("Scene Glide");
        e.set(iGl, 0.0f); e.set(iDMode, 1.0f); e.set(iDSat, 0.4f); e.set(iEMode, 1.0f); e.set(iRevMode, rmN(2));
        e.set(iStore, 1.0f); e.set(iSc, chN(1, 9)); e.run(B);
        e.set(iDMode, 0.0f); e.set(iDSat, 0.0f); e.set(iEMode, 0.0f); e.set(iRevMode, rmN(1)); e.run(B);
        e.set(iSc, chN(1, 9)); e.run(B * 4);
        CHECK(e.get(iDMode) == 1.0f && std::fabs(e.get(iDSat) - 0.4f) < 1e-4f && e.get(iEMode) == 1.0f && e.get(iRevMode) == 1.0f,
              "a scene recalls Dly Mode, Dly Sat, Ens Mode and Rev Mode Vast");
        Inst c; c.prog(0); c.set(iDMode, 1.0f); c.set(iDSat, 0.33f); c.set(iEMode, 1.0f); c.set(iRevMode, rmN(2)); c.run(B);
        auto ch = c.chunk();
        Inst d; d.load(ch); d.run(B);
        CHECK(d.get(iDMode) == 1.0f && std::fabs(d.get(iDSat) - 0.33f) < 1e-6f && d.get(iEMode) == 1.0f && d.get(iRevMode) == 1.0f,
              "project round trip: Dly Mode, Dly Sat, Ens Mode, Rev Mode Vast come back");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(0); r.run(B);
            const int rSc = iSc, rStore = iStore;   // the same indices in 1.65 (appended after)
            r.set(iGl, 0.0f); r.set(iRevMode, 1.0f);   // 1.65: Rev Mode Lush = normalised 1 (two choices)
            r.set(rStore, 1.0f); r.set(rSc, chN(2, 9)); r.run(B);
            r.set(iRevMode, 0.0f); r.run(B);
            auto rc = r.chunk();
            Inst x; x.set(iDMode, 1.0f); x.set(iDSat, 1.0f); x.set(iEMode, 1.0f); x.load(rc); x.run(B);
            CHECK(x.get(iDMode) == 0.0f && x.get(iDSat) == 0.0f && x.get(iEMode) == 0.0f && x.get(iRevMode) == 0.0f,
                  "a 1.65 project loads Dly Mode / Dly Sat / Ens Mode at their defaults (Rev Mode as saved)");
            x.set(iGl, 0.0f); x.set(iSc, chN(2, 9)); x.run(B * 4);
            const std::string t = x.text(iRevMode);
            printf("      1.65 scene with Rev Mode Lush, recalled in 1.66: %s\n", t.c_str());
            CHECK(t.find("Lush") == 0, "a 1.65 scene with Rev Mode Lush recalls Lush (not Vast)");
        }
        else printf("      (no 1.65 reference: old-project checks skipped)\n");
    }

    // (9) Block sizes, the scalar path, CPU.
    auto full = [&](Inst& a) {
        dry(a); a.set(iDlyMix, 0.5f); a.set(iDlyFb, linN(70.0f, 0.0f, 95.0f)); a.set(iDMode, 1.0f); a.set(iDSat, 0.7f);
        a.set(iEns, 0.6f); a.set(iEMode, 1.0f); a.set(iRevMix, 0.6f); a.set(iRevSize, 0.85f); a.set(iRevMode, rmN(2));
        a.set(iShim, 0.3f); a.set(iBloom, 0.5f);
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
            const int w = g->what;
            if (w == 1) a.set(P("Rev Mode"), chN(1, 3));
            if (w == 2 || w == 6) a.set(P("Rev Mode"), chN(2, 3));
            if (w == 3 || w == 6) { a.set(P("Dly Mode"), 1.0f); a.set(P("Dly Sat"), 0.7f); }
            if (w == 4 || w == 6) a.set(P("Ens Mode"), 1.0f);
            if (w == 5) a.set(P("Dly Sat"), 0.7f);
            if (w == 7) a.set(P("Dly Mode"), 1.0f);
            a.midi(0x90, 36, 100); a.midi(0x90, 43, 100); a.midi(0x90, 48, 100); a.midi(0x90, 55, 100);
            a.midi(0x90, 60, 100); a.midi(0x90, 64, 100); a.midi(0x90, 67, 100); a.midi(0x90, 72, 100);
            a.run((int)SR * 10);
        };
        const char* names[8] = {"plain (Init, 8 voices, Classic)", "Lush", "Vast", "Ping-Pong + Sat 70 %", "Vintage", "Sat 70 % (Stereo)", "everything (Vast)", "Ping-Pong"};
        // One core (BENCH_CPU, default 2, as in bench / perftest): less turbo / migration noise.
        const int pin = std::getenv("BENCH_CPU") ? std::max(0, std::atoi(std::getenv("BENCH_CPU"))) : 2;
        SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << pin);
        for (int pass = 0; pass < (g_scalar ? 2 : 1); ++pass)
        {
            MainFn fn = pass == 0 ? g_main : g_scalar;
            double t[8];
            for (int k = 0; k < 8; ++k) t[k] = 1e9;
            const int reps = std::getenv("BENCH_REPS") ? std::max(1, std::atoi(std::getenv("BENCH_REPS"))) : 7;
            for (int r = 0; r < reps; ++r)
                for (int k = 0; k < 8; ++k) { Arg g{fn, k}; t[k] = std::min(t[k], secondsOf(job, &g)); }
            printf("      CPU 10 s, %s build:", pass == 0 ? "vector (arm64 path)" : "scalar (arm32 path)");
            for (int k = 0; k < 8; ++k) printf(" %s %.3f s%s", names[k], t[k], k < 7 ? "," : "");
            printf("\n      ratios re plain: Lush x%.3f, Vast x%.3f (re Lush x%.3f), Ping-Pong x%.3f, Ping-Pong + Sat x%.3f, Sat x%.3f, Vintage x%.3f, everything x%.3f\n",
                   t[1] / t[0], t[2] / t[0], t[2] / t[1], t[7] / t[0], t[3] / t[0], t[5] / t[0], t[4] / t[0], t[6] / t[0]);
            // Loose bounds (desktop timing is noisy; best of BENCH_REPS interleaved runs, default 7): a guard against a
            // per-sample mistake, not a measurement. The numbers above are the measurement.
            CHECK(t[2] / t[1] <= 1.4 && t[3] / t[0] <= 1.3 && t[4] / t[0] <= 1.3 && t[6] / t[0] <= 1.7,
                  pass == 0 ? "CPU vector path (desktop): Vast <= x1.4 Lush, Ping-Pong + Sat / Vintage <= x1.3, everything <= x1.7"
                            : "CPU scalar path (desktop): Vast <= x1.4 Lush, Ping-Pong + Sat / Vintage <= x1.3, everything <= x1.7");
        }
    }
    return finish();
}
