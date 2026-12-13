// 1.69 harness: the Cosmos as a modulation destination (Cos Lvl, Whistler, Mag Chor, Pulsar, Cos Hiss, Static, Cos Tone,
// appended after Distance: one 56-choice list for mod slots, macros and Press / Wheel) and the CSM / TOUR XY pad.
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: cosdtest <nebula.dll> [<1.68 nebula_ref.dll> | -] [<scalar nebula.dll> | -] [cpu]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/cosdtest.cpp -o <tmp>/cosdtest.exe
// The scalar DLL (optional, a build with -DNEBULA_SCALAR: the arm32 path) must have another file name than the first.
//
// (1) layout: 418 parameters or more; Mod / Mac / Press / Wheel Dest have 56 choices: Distance 48, then Cos Lvl ..
//     Cos Tone (49-55) in all four lists; POWER still 41;
// (2) at rest, bit for bit: a macro at 0 routed to each new destination, an XY X route at depth 100 with the pad at
//     rest (the apply path runs, adds exactly 0), and with COSMOS off a macro at 100 routed to each (nothing happens);
//     with the 1.68 reference: the CSM programs and TOUR Cosmos Radio (new XY routes) render the 1.68 output;
// (3) each destination does what it says (the Cosmos part = the render minus the same render with COSMOS off):
//     Cos Lvl louder (+7 dB at least for 30 -> 90 %), Whistler / Mag Chor / Pulsar / Cos Hiss / Static from a knob at 0
//     (>= 20 dB over the knob alone), Pulsar from 0 on an Euc Pulsar pattern, a negative Cos Hiss route turns the hiss
//     down, Cos Tone +100 brighter than -100; the macro value texts (Cosmos / Whistle / Chirps / Pulsar / Hiss / Static /
//     Glow, Dim when negative);
// (4) smoothing: Macro 1 -> Cos Lvl jumped 0 -> 100 %: the Cosmos gain (render with the jump / render without, 2 ms
//     windows) climbs without a step (<= 1 dB between windows), reaches +8 dB within 0.3 s; a route jumped to Cos
//     Tone keeps the largest sample step within 1.5 x that of the second before;
// (5) the XY pad: CSM X = more events (Dawn Chorus Chirps; Whistler Night, Pulsar Clock, CSM Init Whistle), Cos Tone
//     where a noise layer leads (Deep Field, Shortwave Ghosts Glow) and on TOUR Cosmos Radio (Glow), Y Reverb; XY X at
//     100 % changes the sound (> -30 dB);
// (6) blocks 128 / 37 / random < -80 dB with Cosmos routes moving (macro steps, XY);
// (7) projects: a round trip keeps a Cosmos route; with the 1.68 reference: a 1.68 scene that stored Mod1 Dest
//     Distance, Mac1 Dest A City Lvl and Press Dest 1 POWER (normalised over 49 choices) recalls the same choices, a
//     1.68 project loads its routes unchanged and a 1.68 project of CSM Whistler Night keeps its XY X (Bright);
// (8) the scalar build (arm32 path) within -80 dB of the vector one with Cosmos routes moving;
// "cpu": Start Here alone / with an LFO -> Cos Lvl route while COSMOS is off (no cost: <= x1.03), CSM Pulsar Clock at
//     rest / with every Cosmos destination modulated by LFOs (<= x1.10), best of BENCH_REPS = 7 interleaved rounds,
//     pinned to CPU BENCH_CPU = 2; vector and scalar builds.
#include "nebharness.h"

static MainFn g_scalar = nullptr;

static double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }
static double rmsOf(const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = a; i < b && i < L.size(); ++i) { s += (double)L[i] * L[i] + (double)R[i] * R[i]; ++n; }
    return n ? std::sqrt(s / (2.0 * (double)n)) : 0.0;
}
static double rmsAll(const std::vector<float>& L, const std::vector<float>& R) { return rmsOf(L, R, 0, L.size()); }
static std::vector<float> sub(const std::vector<float>& a, const std::vector<float>& b)
{
    std::vector<float> d(std::min(a.size(), b.size()));
    for (size_t i = 0; i < d.size(); ++i) d[i] = a[i] - b[i];
    return d;
}
static bool same(const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}
static double diffDb(const std::vector<float>& a, const std::vector<float>& b, const std::vector<float>& ref)
{
    double e = 0.0, r = 0.0;
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) { const double d = (double)a[i] - b[i]; e += d * d; }
    for (float x : ref) r += (double)x * x;
    return 10.0 * std::log10((e + 1e-30) / (r + 1e-30));
}
// Brightness proxy: energy of the first difference over the energy (a high-pass tilt).
static double bright(const std::vector<float>& x)
{
    double e = 0.0, d = 0.0;
    for (size_t i = 1; i < x.size(); ++i) { e += (double)x[i] * x[i]; const double q = (double)x[i] - x[i - 1]; d += q * q; }
    return d / (e + 1e-30);
}

static const int kNDst = 64;   // destination choices (1.69: 56; 1.76: 57; 1.80: 64)
static const char* kNew[7] = {"Cos Lvl", "Whistler", "Mag Chor", "Pulsar", "Cos Hiss", "Static", "Cos Tone"};
static const char* kWord[7] = {"Cosmos", "Whistle", "Chirps", "Pulsar", "Hiss", "Static", "Glow"};
enum { kCosLvlD = 49, kWhisD, kChorusD, kPulsarD, kHissD, kStaticD, kCosToneD };
static int iMac[4], iMacDst[4][3], iMacAmt[4][3], iM1Src, iM1Dst, iM1Amt, iPrsDst1, iPrsAmt1, iWhlDst2;
static int iXyX, iXyY, iCos, iCosLvl, iWhis, iChor, iPuls, iPulsRate, iEucPuls, iHiss, iStat, iTone, iLfo1Rate;
static int iScene, iStore, iGlide;

static float dN(int k) { return chN(k, kNDst); }
static float amtN(float pct) { return linN(pct, -100.0f, 100.0f); }
static int progByName(Inst& a, const char* n)
{
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == n) return p;
    return -1;
}

// Start Here with COSMOS (on / off), every Cosmos layer at 0, Cosmos Level lvl; Macro 1 alone routes (dst, amt).
static void rig(Inst& a, bool on, float lvl = 70.0f)
{
    a.prog(0);
    a.set(iCos, on ? 1.0f : 0.0f); a.set(iCosLvl, lvl / 100.0f);
    a.set(iWhis, 0.0f); a.set(iChor, 0.0f); a.set(iPuls, 0.0f); a.set(iHiss, 0.0f); a.set(iStat, 0.0f);
    for (int r = 0; r < 3; ++r) { a.set(iMacDst[0][r], dN(0)); a.set(iMacAmt[0][r], amtN(0.0f)); }
    a.set(iMac[0], 0.0f);
}
static void route(Inst& a, int dst, float amt, float mac)
{
    a.set(iMacDst[0][0], dN(dst)); a.set(iMacAmt[0][0], amtN(amt)); a.set(iMac[0], mac);
}
static void play(Inst& a, double secs, std::vector<float>& L, std::vector<float>& R, int bs = B)
{
    a.playing = true; a.chord(); a.render((int)(secs * SR), L, R, bs);
}
// The Cosmos part of a setup: the render minus the same render with COSMOS off.
template <class F> static void part(F setup, double secs, std::vector<float>& L, std::vector<float>& R)
{
    std::vector<float> L1, R1, L0, R0;
    { Inst a; setup(a); play(a, secs, L1, R1); }
    { Inst a; setup(a); a.set(iCos, 0.0f); play(a, secs, L0, R0); }
    L = sub(L1, L0); R = sub(R1, R0);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "cosdtest <nebula.dll> [<1.68 nebula_ref.dll> | -] [<scalar nebula.dll> | -] [cpu]");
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
    for (int m = 0; m < 4; ++m)
    {
        iMac[m] = P(("Macro " + std::to_string(m + 1)).c_str());
        for (int r = 0; r < 3; ++r)
        {
            const std::string n = std::to_string(m + 1), s(1, (char)('A' + r));
            iMacDst[m][r] = P(("Mac" + n + " Dest " + s).c_str());
            iMacAmt[m][r] = P(("Mac" + n + " Amt " + s).c_str());
        }
    }
    iM1Src = P("Mod1 Src"); iM1Dst = P("Mod1 Dest"); iM1Amt = P("Mod1 Depth");
    iPrsDst1 = P("Press Dest 1"); iPrsAmt1 = P("Press Amt 1"); iWhlDst2 = P("Wheel Dest 2");
    iXyX = P("XY X"); iXyY = P("XY Y"); iCos = P("COSMOS"); iCosLvl = P("Cosmos Level"); iWhis = P("Whistlers");
    iChor = P("Mag Chorus"); iPuls = P("Pulsar"); iPulsRate = P("Pulsar Rate"); iEucPuls = P("Euc Pulsar");
    iHiss = P("Cosmic Hiss"); iStat = P("Radio Static"); iTone = P("Cosmos Tone"); iLfo1Rate = P("LFO1 Rate");
    iScene = P("Scene"); iStore = P("STORE"); iGlide = P("Scene Glide");
    const int S = (int)SR;

    // (1) layout.
    {
        Inst a;
        CHECK(a.e->numParams >= 418, "418 parameters or more (1.73 appends the SOUNDS page)");
        bool ok = true;
        for (int k = 0; k < 7; ++k)
        {
            a.set(iM1Dst, dN(49 + k)); a.set(iMacDst[0][0], dN(49 + k)); a.set(iPrsDst1, dN(49 + k)); a.set(iWhlDst2, dN(49 + k));
            const std::string t[4] = {a.textNow(iM1Dst), a.textNow(iMacDst[0][0]), a.textNow(iPrsDst1), a.textNow(iWhlDst2)};
            for (const auto& s : t) ok = ok && s == kNew[k];
            if (!ok) { printf("      choice %d: %s / %s / %s / %s\n", 49 + k, t[0].c_str(), t[1].c_str(), t[2].c_str(), t[3].c_str()); break; }
        }
        a.set(iM1Dst, dN(48)); a.set(iPrsDst1, dN(41)); a.set(iWhlDst2, dN(55));
        ok = ok && a.textNow(iM1Dst) == "Distance" && a.textNow(iPrsDst1) == "POWER" && a.textNow(iWhlDst2) == "Cos Tone";
        a.set(iM1Dst, dN(56));
        ok = ok && a.textNow(iM1Dst) == "Volume";
        CHECK(ok, "Mod / Mac / Press / Wheel Dest: 64 choices (1.80), Distance 48, then Cos Lvl .. Cos Tone (49-55), Volume 56; POWER still 41");
    }

    // (2) at rest, bit for bit.
    {
        bool ok = true;
        std::vector<float> L0, R0;
        // Mod1 = XY X -> Cutoff at depth 100 in the base (at rest it adds 0); the XY variant only changes its Dest.
        auto base = [&](Inst& a) { rig(a, true); a.set(iWhis, 0.4f); a.set(iChor, 0.3f); a.set(iHiss, 0.25f); a.set(iPuls, 0.3f); a.set(iStat, 0.2f);
                                   a.set(iM1Src, chN(12, 16)); a.set(iM1Dst, dN(3)); a.set(iM1Amt, 1.0f); };
        { Inst a; base(a); play(a, 4.0, L0, R0); }
        for (int k = 0; k < 7 && ok; ++k)
        {
            std::vector<float> L, R;
            { Inst a; base(a); route(a, 49 + k, 100.0f, 0.0f); play(a, 4.0, L, R); }
            ok = ok && same(L, L0) && same(R, R0);
            if (!ok) printf("      macro at 0 -> %s differs\n", kNew[k]);
            L.clear(); R.clear();
            { Inst a; base(a); a.set(iM1Dst, dN(49 + k)); play(a, 4.0, L, R); }
            ok = ok && same(L, L0) && same(R, R0);
            if (!ok) printf("      XY X at rest -> %s differs\n", kNew[k]);
        }
        CHECK(ok, "a macro at 0 and an XY X route with the pad at rest, to each Cosmos destination: bit for bit");
        ok = true;
        { Inst a; rig(a, false); L0.clear(); R0.clear(); play(a, 4.0, L0, R0); }
        for (int k = 0; k < 7 && ok; ++k)
        {
            std::vector<float> L, R;
            { Inst a; rig(a, false); route(a, 49 + k, 100.0f, 1.0f); play(a, 4.0, L, R); }
            ok = ok && same(L, L0) && same(R, R0);
            if (!ok) printf("      COSMOS off, macro 100 -> %s differs\n", kNew[k]);
        }
        CHECK(ok, "COSMOS off: a macro at 100 to each Cosmos destination changes nothing (bit for bit)");
        if (g_ref)
        {
            const char* names[7] = {"CSM Init", "CSM Whistler Night", "CSM Dawn Chorus", "CSM Pulsar Clock", "CSM Deep Field",
                                    "CSM Shortwave Ghosts", "TOUR Cosmos Radio"};
            ok = true;
            for (const char* n : names)
            {
                std::vector<float> L1, R1, L2, R2;
                { Inst a; a.prog(progByName(a, n)); play(a, 6.0, L1, R1); }
                { Inst r(g_ref); r.prog(progByName(r, n)); play(r, 6.0, L2, R2); }
                const bool s = same(L1, L2) && same(R1, R2);
                if (!s) printf("      %s differs from 1.68\n", n);
                ok = ok && s;
            }
            CHECK(ok, "CSM programs and TOUR Cosmos Radio (new XY routes, pad at rest) render the 1.68 output bit for bit");
        }
    }

    // (3) each destination.
    {
        std::vector<float> Ld, Rd;
        { Inst a; rig(a, false); play(a, 8.0, Ld, Rd); }
        const double drone = rmsAll(Ld, Rd);
        // Cos Lvl: hiss 40 % at Cosmos Level 30 %, a route +100 -> 90 %.
        std::vector<float> L0, R0, L1, R1;
        part([&](Inst& a) { rig(a, true, 30.0f); a.set(iHiss, 0.4f); }, 6.0, L0, R0);
        part([&](Inst& a) { rig(a, true, 30.0f); a.set(iHiss, 0.4f); route(a, kCosLvlD, 100.0f, 1.0f); }, 6.0, L1, R1);
        double g = db(rmsOf(L1, R1, S, 6 * S) / rmsOf(L0, R0, S, 6 * S));
        printf("      Cos Lvl 30 -> 90 %%: Cosmos part %+.1f dB\n", g);
        CHECK(g >= 7.0, "Cos Lvl: the Cosmos louder (+7 dB at least for 30 -> 90 %)");
        // Layers from a knob at 0.
        const int lay[5] = {kWhisD, kChorusD, kPulsarD, kHissD, kStaticD};
        bool ok = true;
        for (int k = 0; k < 5; ++k)
        {
            std::vector<float> La, Ra, Lb, Rb;
            part([&](Inst& a) { rig(a, true); a.set(iPulsRate, chN(5, 8)); }, 8.0, La, Ra);
            part([&](Inst& a) { rig(a, true); a.set(iPulsRate, chN(5, 8)); route(a, lay[k], 100.0f, 1.0f); }, 8.0, Lb, Rb);
            const double off = db(rmsAll(La, Ra) / drone), on = db(rmsAll(Lb, Rb) / drone);
            printf("      %-8s knob 0: %.1f dB, + route 100 %%: %.1f dB (re the drone)\n", kNew[lay[k] - 49], off, on);
            ok = ok && on > -60.0 && on - off >= 20.0;
        }
        CHECK(ok, "Whistler / Mag Chor / Pulsar / Cos Hiss / Static: a route plays the layer from a knob at 0 (>= 20 dB over it)");
        {
            std::vector<float> La, Ra, Lb, Rb;
            part([&](Inst& a) { rig(a, true); a.set(iEucPuls, chN(4, 17)); }, 8.0, La, Ra);
            part([&](Inst& a) { rig(a, true); a.set(iEucPuls, chN(4, 17)); route(a, kPulsarD, 100.0f, 1.0f); }, 8.0, Lb, Rb);
            const double off = db(rmsAll(La, Ra) / drone), on = db(rmsAll(Lb, Rb) / drone);
            printf("      Pulsar on Euc 4/16, knob 0: %.1f dB, + route: %.1f dB\n", off, on);
            CHECK(on > -60.0 && on - off >= 20.0, "a Pulsar route plays the Euc Pulsar pattern from a knob at 0");
        }
        {
            std::vector<float> La, Ra, Lb, Rb;
            part([&](Inst& a) { rig(a, true); a.set(iHiss, 0.6f); }, 6.0, La, Ra);
            part([&](Inst& a) { rig(a, true); a.set(iHiss, 0.6f); route(a, kHissD, -100.0f, 1.0f); }, 6.0, Lb, Rb);
            g = db(rmsOf(Lb, Rb, S, 6 * S) / rmsOf(La, Ra, S, 6 * S));
            printf("      Cos Hiss 60 %% with a route -100 %%: %+.1f dB\n", g);
            CHECK(g <= -10.0, "a negative Cos Hiss route turns the hiss down (>= 10 dB for 60 -> 0 %)");
        }
        {
            std::vector<float> La, Ra, Lb, Rb;
            part([&](Inst& a) { rig(a, true); a.set(iHiss, 0.5f); route(a, kCosToneD, 100.0f, 1.0f); }, 6.0, La, Ra);
            part([&](Inst& a) { rig(a, true); a.set(iHiss, 0.5f); route(a, kCosToneD, -100.0f, 1.0f); }, 6.0, Lb, Rb);
            const double b1 = bright(La), b2 = bright(Lb);
            printf("      Cos Tone +100 / -100: brightness %.4f / %.4f (x%.1f)\n", b1, b2, b1 / b2);
            CHECK(b1 >= 2.0 * b2, "Cos Tone: +100 % brighter than -100 % (x2 at least in the high-pass energy share)");
        }
        // Value texts.
        Inst a; rig(a, true);
        ok = true;
        for (int k = 0; k < 7; ++k)
        {
            route(a, 49 + k, 60.0f, 0.5f);
            const std::string t = a.text(iMac[0]);
            ok = ok && t == std::string(kWord[k]) + " 50 %";
            if (t != std::string(kWord[k]) + " 50 %") printf("      Macro 1 -> %s: \"%s\"\n", kNew[k], t.c_str());
        }
        route(a, kCosToneD, -60.0f, 0.5f);
        ok = ok && a.text(iMac[0]) == "Dim 50 %";
        CHECK(ok, "macro value texts: Cosmos / Whistle / Chirps / Pulsar / Hiss / Static / Glow, Dim when negative");
    }

    // (4) smoothing.
    {
        auto jump = [&](bool doJump, bool on, std::vector<float>& L, std::vector<float>& R)
        {
            // Dry (no reverb / echo / ensemble): the ratio of the two Cosmos parts is then the gain alone.
            Inst a; rig(a, on, 30.0f); a.set(iHiss, 0.4f); route(a, kCosLvlD, 100.0f, 0.0f);
            a.set(P("Rev Mix"), 0.0f); a.set(P("Dly Mix"), 0.0f); a.set(P("Ensemble"), 0.0f);
            play(a, 1.0, L, R);
            if (doJump) a.set(iMac[0], 1.0f);
            a.render(S, L, R);
        };
        std::vector<float> LA, RA, LB, RB, LC, RC;
        jump(true, true, LA, RA); jump(false, true, LB, RB); jump(false, false, LC, RC);
        const std::vector<float> pa = sub(LA, LC), pb = sub(LB, LC);
        const size_t w = (size_t)(0.002 * SR);
        double prev = 0.0, worst = 0.0, at300 = 0.0;
        for (size_t i = (size_t)(0.9 * SR); i + w <= (size_t)(1.6 * SR); i += w)
        {
            double ea = 0.0, eb = 0.0;
            for (size_t j = i; j < i + w; ++j) { ea += (double)pa[j] * pa[j]; eb += (double)pb[j] * pb[j]; }
            const double gdb = 10.0 * std::log10((ea + 1e-30) / (eb + 1e-30));
            if (i > (size_t)(0.9 * SR)) worst = std::max(worst, std::fabs(gdb - prev));
            if (std::getenv("COSD_TRACE") && i >= (size_t)(0.99 * SR) && i < (size_t)(1.1 * SR)) printf("        t %.3f s  %+.2f dB\n", (double)i / SR, gdb);
            prev = gdb;
            if (i <= (size_t)(1.3 * SR)) at300 = gdb;
        }
        printf("      Macro 1 -> Cos Lvl jumped 0 -> 100 %%: largest step between 2 ms windows %.2f dB, gain after 0.3 s %+.1f dB\n", worst, at300);
        CHECK(worst <= 1.0 && at300 >= 8.0, "a jump to Cos Lvl glides (<= 1 dB per 2 ms window) and arrives (+8 dB within 0.3 s)");
        // Cos Tone jumped -100 -> +100 % on a hiss-only sky: no click (largest sample step vs the second before).
        std::vector<float> L, R;
        {
            Inst a; rig(a, true); a.set(iHiss, 0.6f); route(a, kCosToneD, -100.0f, 1.0f);
            play(a, 2.0, L, R);
            a.set(iMacAmt[0][0], amtN(100.0f));
            a.render(S, L, R);
        }
        const std::vector<float> p = L;
        auto maxStep = [&](size_t a0, size_t a1) { double m = 0.0; for (size_t i = a0 + 1; i < a1; ++i) m = std::max(m, std::fabs((double)p[i] - p[i - 1])); return m; };
        const double before = maxStep((size_t)S, (size_t)(2 * S)), after = maxStep((size_t)(2 * S), (size_t)(2 * S + S / 10));
        printf("      Cos Tone -100 -> +100 %%: largest sample step %.4f (the second before %.4f)\n", after, before);
        CHECK(after <= 1.5 * before + 1e-4, "a jump to Cos Tone: no click (largest sample step <= 1.5 x the second before)");
    }

    // (5) XY pad.
    {
        struct X { const char* prog; const char* x; };
        const X xs[] = {{"CSM Init", "Whistle"}, {"CSM Whistler Night", "Whistle"}, {"CSM Dawn Chorus", "Chirps"},
                        {"CSM Pulsar Clock", "Whistle"}, {"CSM Deep Field", "Glow"}, {"CSM Shortwave Ghosts", "Glow"},
                        {"TOUR Cosmos Radio", "Glow"}};
        bool ok = true, moves = true;
        for (const X& x : xs)
        {
            Inst a; const int p = progByName(a, x.prog);
            if (p < 0) { ok = false; printf("      %s: not found\n", x.prog); continue; }
            a.prog(p); a.set(iXyX, 0.4f); a.set(iXyY, 0.4f);
            const std::string tx = a.text(iXyX), ty = a.text(iXyY);
            const bool good = tx == std::string(x.x) + " 40 %" && ty == "Reverb 40 %";
            printf("      %-22s XY X \"%s\", XY Y \"%s\"\n", x.prog, tx.c_str(), ty.c_str());
            ok = ok && good;
            std::vector<float> L0, R0, L1, R1;
            { Inst b; b.prog(p); play(b, 6.0, L0, R0); }
            { Inst b; b.prog(p); b.set(iXyX, 1.0f); play(b, 6.0, L1, R1); }
            const double d = diffDb(L1, L0, L0);
            printf("      %-22s XY X 100 %% vs 0: difference %.1f dB\n", x.prog, d);
            moves = moves && d > -30.0;
        }
        CHECK(ok, "XY: CSM X = more whistlers / chirps, Cos Tone where hiss / static lead and on TOUR Cosmos Radio (Glow), Y Reverb");
        CHECK(moves, "XY X at 100 % changes the sound of every CSM program and TOUR Cosmos Radio (> -30 dB)");
    }

    // (6) block sizes with Cosmos routes moving.
    {
        bool ok = true;
        for (const char* n : {"CSM Pulsar Clock", "TOUR Cosmos Radio"})
        {
            std::vector<float> L[3], R[3];
            const int bs[3] = {128, 37, -1};
            for (int v = 0; v < 3; ++v)
            {
                Inst a; a.prog(progByName(a, n));
                a.set(iMacDst[3][2], dN(kCosToneD)); a.set(iMacAmt[3][2], amtN(-70.0f));
                a.set(iMacDst[2][2], dN(kHissD)); a.set(iMacAmt[2][2], amtN(80.0f));
                a.playing = true; a.chord();
                for (int s = 0; s < 10; ++s)
                {
                    a.set(iXyX, (float)(s % 4) / 3.0f); a.set(iMac[3], (float)((s + 1) % 3) / 2.0f); a.set(iMac[2], (float)(s % 2));
                    a.render(S / 2, L[v], R[v], bs[v]);
                }
            }
            const double d1 = diffDb(L[1], L[0], L[0]), d2 = diffDb(L[2], L[0], L[0]);
            printf("      %s: blocks 37 %.1f dB, random %.1f dB\n", n, d1, d2);
            ok = ok && d1 < -80.0 && d2 < -80.0;
        }
        CHECK(ok, "Cosmos routes moving (XY, macros): blocks 128 / 37 / random < -80 dB");
    }

    // (7) projects.
    {
        std::vector<unsigned char> c;
        {
            Inst a; rig(a, true); a.set(iM1Src, chN(1, 16)); a.set(iM1Dst, dN(kPulsarD)); a.set(iM1Amt, amtN(40.0f));
            route(a, kCosToneD, -50.0f, 0.6f); a.run(B);
            c = a.chunk();
        }
        {
            Inst b; b.load(c); b.run(B);
            CHECK(b.textNow(iM1Dst) == "Pulsar" && b.textNow(iMacDst[0][0]) == "Cos Tone" && b.text(iMac[0]) == "Dim 60 %",
                  "project round trip keeps the Cosmos routes");
        }
        if (g_ref)
        {
            std::vector<unsigned char> old;
            {
                Inst r(g_ref); r.prog(0); r.set(iGlide, 0.0f);
                r.set(iM1Src, chN(1, 16)); r.set(iM1Dst, chN(48, 49)); r.set(iM1Amt, amtN(30.0f));
                r.set(iMacDst[0][0], chN(46, 49)); r.set(iMacAmt[0][0], amtN(30.0f));
                r.set(iPrsDst1, chN(41, 49)); r.set(iPrsAmt1, amtN(50.0f));
                r.run(B);
                r.set(iStore, 1.0f); r.set(iScene, chN(1, 9)); r.run(B);
                r.set(iM1Dst, chN(3, 49)); r.set(iMacDst[0][0], chN(3, 49)); r.set(iPrsDst1, chN(3, 49)); r.run(B);
                old = r.chunk();
            }
            Inst a; a.load(old); a.run(B);
            const bool loaded = a.textNow(iM1Dst) == "Cutoff" && a.textNow(iMacDst[0][0]) == "Cutoff" && a.textNow(iPrsDst1) == "Cutoff";
            CHECK(loaded, "a 1.68 project loads its routes unchanged (plain values)");
            a.set(iGlide, 0.0f); a.set(iScene, chN(1, 9)); a.run(B); a.run(B);
            const std::string t1 = a.textNow(iM1Dst), t2 = a.textNow(iMacDst[0][0]), t3 = a.textNow(iPrsDst1);
            printf("      1.68 scene recalled in 1.69: Mod1 Dest %s, Mac1 Dest A %s, Press Dest 1 %s\n", t1.c_str(), t2.c_str(), t3.c_str());
            CHECK(t1 == "Distance" && t2 == "City Lvl" && t3 == "POWER", "a 1.68 scene recalls Distance / City Lvl / POWER (normalised over 49)");
            std::vector<unsigned char> csm;
            {
                Inst r(g_ref); r.prog(progByName(r, "CSM Whistler Night")); r.set(iXyX, 0.4f); r.run(B);
                csm = r.chunk();
            }
            Inst b; b.load(csm);
            const std::string tx = b.text(iXyX);
            printf("      1.68 project of CSM Whistler Night in 1.69: XY X \"%s\"\n", tx.c_str());
            CHECK(tx == "Bright 40 %", "a 1.68 project of a CSM program keeps its own XY routes (X Bright)");
        }
    }

    // (8) scalar vs vector.
    if (g_scalar)
    {
        std::vector<float> L0, R0, L1, R1;
        for (int pass = 0; pass < 2; ++pass)
        {
            Inst a(pass ? g_scalar : g_main); a.prog(progByName(a, "TOUR Cosmos Radio")); a.playing = true; a.chord();
            a.set(iMacDst[3][2], dN(kCosToneD)); a.set(iMacAmt[3][2], amtN(-70.0f));
            std::vector<float>& L = pass ? L1 : L0; std::vector<float>& R = pass ? R1 : R0;
            for (int s = 0; s < 8; ++s)
            {
                a.set(iXyX, (float)(s % 3) / 2.0f); a.set(iMac[3], (float)((s + 1) % 4) / 3.0f);
                a.render(S / 2, L, R);
            }
        }
        const double d = diffDb(L1, L0, L0);
        printf("      scalar vs vector (TOUR Cosmos Radio, Cosmos routes moving): %.1f dB\n", d);
        CHECK(d < -80.0, "the scalar build (arm32 path) within -80 dB of the vector one");
    }

    if (cpu)
    {
        struct Arg { MainFn fn; int kind; int prog; };
        auto job = [](void* p) {
            const Arg* g = (const Arg*)p;
            Inst a(g->fn); a.prog(g->prog);
            if (g->kind == 1)   // an LFO -> Cos Lvl route, COSMOS off
            { a.set(iM1Src, chN(1, 16)); a.set(iM1Dst, dN(kCosLvlD)); a.set(iM1Amt, amtN(80.0f)); }
            if (g->kind == 3)   // every Cosmos destination modulated (LFO 1-4 and the XY / macros)
            {
                for (int m = 0; m < 4; ++m)
                {
                    const std::string n = std::to_string(m + 1);
                    a.set(P(("Mod" + n + " Src").c_str()), chN(1 + m, 16));
                    a.set(P(("Mod" + n + " Dest").c_str()), dN(49 + m));
                    a.set(P(("Mod" + n + " Depth").c_str()), amtN(60.0f));
                }
                a.set(iMacDst[3][0], dN(kHissD)); a.set(iMacAmt[3][0], amtN(50.0f));
                a.set(iMacDst[3][1], dN(kStaticD)); a.set(iMacAmt[3][1], amtN(50.0f));
                a.set(iMacDst[3][2], dN(kCosToneD)); a.set(iMacAmt[3][2], amtN(50.0f));
                a.set(iMac[3], 0.7f); a.set(iXyX, 0.5f); a.set(iLfo1Rate, 0.6f);
            }
            a.playing = true; a.chord();
            a.run((int)SR * 10);
        };
        const int pin = std::getenv("BENCH_CPU") ? std::max(0, std::atoi(std::getenv("BENCH_CPU"))) : 2;
        SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << pin);
        int csmP = -1;
        { Inst a; csmP = progByName(a, "CSM Pulsar Clock"); }
        for (int pass = 0; pass < (g_scalar ? 2 : 1); ++pass)
        {
            MainFn fn = pass == 0 ? g_main : g_scalar;
            const Arg args[4] = {{fn, 0, 0}, {fn, 1, 0}, {fn, 2, csmP}, {fn, 3, csmP}};
            double t[4] = {1e9, 1e9, 1e9, 1e9};
            const int reps = std::getenv("BENCH_REPS") ? std::max(1, std::atoi(std::getenv("BENCH_REPS"))) : 7;
            for (int r = 0; r < reps; ++r)
                for (int k = 0; k < 4; ++k) t[k] = std::min(t[k], secondsOf(job, (void*)&args[k]));
            printf("      CPU 10 s, %s build (3-note chord):\n", pass == 0 ? "vector (arm64 path)" : "scalar (arm32 path)");
            printf("        Start Here                      %.3f s (%.1f %% RT)\n", t[0], t[0] * 10.0);
            printf("        + LFO -> Cos Lvl, COSMOS off    %.3f s  x%.3f\n", t[1], t[1] / t[0]);
            printf("        CSM Pulsar Clock                %.3f s (%.1f %% RT)\n", t[2], t[2] * 10.0);
            printf("        + every Cosmos dest modulated   %.3f s  x%.3f\n", t[3], t[3] / t[2]);
            CHECK(t[1] / t[0] <= 1.03 && t[3] / t[2] <= 1.10,
                  pass == 0 ? "CPU vector path: a Cosmos route costs nothing with COSMOS off (<= x1.03), modulating it <= x1.10"
                            : "CPU scalar path: a Cosmos route costs nothing with COSMOS off (<= x1.03), modulating it <= x1.10");
        }
    }
    return finish();
}
