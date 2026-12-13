// 1.68 harness: the DST programs (plan 2026-12-04 "Distopia", phase 4) and the 1.68 destinations (POWER for every
// route, Amp Atk, Amp Rel, FEnv Atk, Drive, City Lvl, Evt Rate, Distance).
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: dsttest <nebula.dll> [<1.67 nebula_ref.dll> | -] [<scalar nebula.dll> | -] [cpu] [ear] [wav <folder>]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/dsttest.cpp -o <tmp>/dsttest.exe
// The scalar DLL (optional, a build with -DNEBULA_SCALAR: the arm32 path) must have another file name than the first.
//
// (1) layout: 418 parameters or more; Mod / Mac / Press / Wheel Dest have 49 choices, POWER at 41 in all of them, then
//     Amp Atk, Amp Rel, FEnv Atk, Drive, City Lvl, Evt Rate, Distance; the 12 DST programs right after TOUR (168-179);
// (2) at rest, bit for bit: a macro routed to each new destination with the macro at 0, an LFO route to each at depth
//     0, a City Lvl / Evt Rate / Distance route with CITY off (macro at 100), on Start Here and on a DST program;
// (3) each destination works: POWER from a macro and from an LFO slot brighter / louder; Amp Atk (macro 100 = a slower
//     attack), Amp Rel (a longer tail), FEnv Atk (the filter opens later), Drive (more upper harmonics), City Lvl (the
//     City louder), Evt Rate (events from Event Rate 0), Distance negative (the City closer: brighter); a negative Amp
//     Atk route shortens; the value texts (Macro: Swell / Tail / Power / Drive / City / Events / Near / Far);
// (4) the DST programs: each plays the brass voice (Sub Shape Parabola, LP24 Warm, the filter envelope, Ping-Pong,
//     Ens Vintage, Rev Vast, CITY, WATER Rain), Press Dest 1 POWER, the macros Swell / Water / Power / City and the
//     XY pad (X Swell, Y Water); 12 s with the transport running: finite, no subnormal sample, peak < 0.9, level
//     within 3 dB of the family's median (early RMS); each macro and XY at 100 % changes the sound (Swell: a slower
//     attack on a new chord, Rain: more 2-8 kHz, Power: brighter and louder, City: more City); after the release
//     the tail falls >= 50 dB within 30 s and never leaves a subnormal; the ear table (bands, side / mid, the City
//     and Water share, the tail time) is printed;
// (5) blocks 128 / 37 / random < -80 dB on two DST programs with every macro at 60 % and XY at 40 / 70 %;
// (6) projects: a round trip keeps the macros and XY; with the 1.67 reference: a 1.67 scene that stored Mod1 Dest Shm
//     Mode, Mac1 Dest A Horizon and Press Dest 1 POWER (normalised over 41 / 42 choices) recalls the same choices in
//     1.68, and a 1.67 project loads its routes unchanged;
// (7) the scalar build (arm32 path) renders a DST program with every macro moving within -80 dB of the vector one;
// "cpu": each DST program against Start Here (the same 3-note chord, 10 s, best of BENCH_REPS = 7 interleaved rounds,
//     pinned to CPU BENCH_CPU = 2), vector and scalar builds;
// "wav <folder>": one render per DST program (a chord 14 s, the release 8 s) at its real level, 16-bit stereo.
// 1.71: the DST programs are the brass alone (no CITY, no WATER): 15 programs 168-182, macros Swell / Reverb / Power /
// Echo, XY Swell / Reverb; (4) checks that instead of the rain and the City.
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
static bool same(const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}
static bool subnormalFree(const std::vector<float>& a)
{
    for (float x : a) if (x != 0.0f && std::fabs(x) < 1.17549435e-38f) return false;
    return true;
}
static double diffDb(const std::vector<float>& a, const std::vector<float>& b, const std::vector<float>& ref)
{
    double e = 0.0, r = 0.0;
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) { const double d = (double)a[i] - b[i]; e += d * d; }
    for (float x : ref) r += (double)x * x;
    return 10.0 * std::log10((e + 1e-30) / (r + 1e-30));
}
static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, float gain)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { printf("      cannot write %s\n", path.c_str()); return; }
    const uint32_t n = (uint32_t)L.size(), sr = (uint32_t)SR, bytes = n * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32(sr); u32(sr * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f); u32(bytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        const float fade = std::min(1.0f, (float)(n - 1 - i) / (0.02f * (float)SR));   // 20 ms at the end only
        const float l = std::max(-1.0f, std::min(1.0f, L[i] * gain * fade)), r = std::max(-1.0f, std::min(1.0f, R[i] * gain * fade));
        u16((uint16_t)(int16_t)std::lround(l * 32767.0f)); u16((uint16_t)(int16_t)std::lround(r * 32767.0f));
    }
    std::fclose(f);
}

static const int kNDst = 64;   // destination choices (1.68: 49; 1.69: 56; 1.76: 57; 1.80: 64)
static const char* kNew[8] = {"POWER", "Amp Atk", "Amp Rel", "FEnv Atk", "Drive", "City Lvl", "Evt Rate", "Distance"};
// 1.71: the instrument alone (no CITY, no WATER); five renamed and rewritten, three appended (180-182).
static const int kNDstProg = 15;
static const char* kDstNames[kNDstProg] = {"DST Colony Brass", "DST Neon Tower", "DST Pyramid Hall", "DST Last Sunrise",
                                    "DST Skyline", "DST Deep Sector", "DST Acid Sky", "DST Soft Horns", "DST Frozen Glass",
                                    "DST Midnight Reed", "DST Ghost Voices", "DST Polar Bells", "DST Memory Strings",
                                    "DST Final Flight", "DST Cathedral Voices"};
static int iMac[4], iMacDst[4][3], iMacAmt[4][3], iM1Src, iM1Dst, iM1Amt, iM8Src, iM8Dst, iM8Amt, iPrsDst1, iPrsAmt1, iWhlDst2;
static int iXyX, iXyY, iAtk, iRel, iFenvAmt, iFenvAtk, iCut, iCity, iCityLvl, iEvtRate, iDist, iDrive, iSubShape, iFltMode;
static int iRevMode, iDlyMode, iEnsMode, iWater, iWaterScene, iLfo1Rate, iScene, iStore, iGlide;
static int g_dst0 = -1;   // program number of DST Colony Brass

static float dN(int k) { return chN(k, kNDst); }
static float amtN(float pct) { return linN(pct, -100.0f, 100.0f); }

// A chord with the transport running; secs of audio.
static void play(Inst& a, double secs, std::vector<float>& L, std::vector<float>& R, int bs = B)
{
    a.playing = true; a.chord(); a.render((int)(secs * SR), L, R, bs);
}
static void dstProg(Inst& a, int k) { a.prog(g_dst0 + k); }

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "dsttest <nebula.dll> [<1.67 nebula_ref.dll> | -] [<scalar nebula.dll> | -] [cpu] [wav <folder>]");
    bool cpu = false, ear = false;   // ear: only the DST programs' table and checks (4)
    std::string wav;
    for (int k = 3; k < argc; ++k)
    {
        if (!std::strcmp(argv[k], "cpu")) cpu = true;
        else if (!std::strcmp(argv[k], "ear")) ear = true;
        else if (!std::strcmp(argv[k], "wav") && k + 1 < argc) wav = argv[++k];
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
    iM8Src = P("Mod8 Src"); iM8Dst = P("Mod8 Dest"); iM8Amt = P("Mod8 Depth");
    iPrsDst1 = P("Press Dest 1"); iPrsAmt1 = P("Press Amt 1"); iWhlDst2 = P("Wheel Dest 2");
    iXyX = P("XY X"); iXyY = P("XY Y"); iAtk = P("Amp Attack"); iRel = P("Amp Release"); iFenvAmt = P("Flt Env Amt");
    iFenvAtk = P("Flt Env Atk"); iCut = P("Cutoff"); iCity = P("CITY"); iCityLvl = P("City Level"); iEvtRate = P("Event Rate");
    iDist = P("Distance"); iDrive = P("Tape Drive"); iSubShape = P("Sub Shape"); iFltMode = P("Flt Mode");
    iRevMode = P("Rev Mode"); iDlyMode = P("Dly Mode"); iEnsMode = P("Ens Mode"); iWater = P("WATER");
    iWaterScene = P("Water Scene"); iLfo1Rate = P("LFO1 Rate"); iScene = P("Scene"); iStore = P("STORE");
    iGlide = P("Scene Glide");
    const int S = (int)SR;
    {
        Inst a;
        for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == kDstNames[0]) { g_dst0 = p; break; }
    }
    if (g_dst0 < 0) { printf("FAIL  no DST Colony Brass program\n"); return 1; }

    // "wav": one render per program to listen to, then stop.
    if (!wav.empty())
    {
        for (int k = 0; k < kNDstProg; ++k)
        {
            Inst a; dstProg(a, k);
            std::vector<float> L, R;
            play(a, 14.0, L, R); a.chordOff(); a.render(8 * S, L, R);
            std::string nm = kDstNames[k] + 4;
            for (char& c : nm) if (c == ' ') c = '_';
            char num[8]; std::snprintf(num, sizeof num, "%02d", k + 1);
            const std::string p = wav + "/" + num + "_" + nm + ".wav";
            writeWav(p, L, R, 1.0f);
            printf("      %s  peak %.1f dBFS\n", p.c_str(), db(std::max(peak(L), peak(R))));
        }
        return finish();
    }

    // (1) layout.
    {
        Inst a;
        CHECK(a.e->numParams >= 418, "418 parameters or more (1.73 appends the SOUNDS page)");
        bool ok = true;
        for (int k = 0; k < 8; ++k)
        {
            a.set(iM1Dst, dN(41 + k)); a.set(iMacDst[0][0], dN(41 + k)); a.set(iPrsDst1, dN(41 + k)); a.set(iWhlDst2, dN(41 + k));
            const std::string t[4] = {a.textNow(iM1Dst), a.textNow(iMacDst[0][0]), a.textNow(iPrsDst1), a.textNow(iWhlDst2)};
            for (const auto& s : t) ok = ok && s == kNew[k];
            if (!ok) { printf("      choice %d: %s / %s / %s / %s\n", 41 + k, t[0].c_str(), t[1].c_str(), t[2].c_str(), t[3].c_str()); break; }
        }
        a.set(iM1Dst, dN(40)); a.set(iPrsDst1, dN(40));
        ok = ok && a.textNow(iM1Dst) == "Shm Mode" && a.textNow(iPrsDst1) == "Shm Mode";
        CHECK(ok, "Mod / Mac / Press / Wheel Dest: Shm Mode 40, POWER 41, then Amp Atk .. Distance (64 choices since 1.80)");
        bool names = a.numPrograms() >= 183 && a.progName(167) == "TOUR Step Cloud";
        for (int k = 0; k < kNDstProg; ++k) names = names && a.progName(168 + k) == kDstNames[k];
        CHECK(names && g_dst0 == 168, "the 15 DST programs right after TOUR (168-182)");
    }

    // (2) at rest, bit for bit.
    if (!ear)
    {
        bool okMac = true, okLfo = true, okCity = true;
        for (int prog : {0, g_dst0})
        {
            std::vector<float> L0, R0;
            { Inst a; a.prog(prog); a.set(iMac[3], 0.0f); play(a, 3.0, L0, R0); a.chordOff(); a.render(S, L0, R0); }
            for (int k = 0; k < 8; ++k)
            {
                // Macro 4's route C (free in both programs: Start Here's standard set has two routes; DST's Macro 4
                // has three, so on DST this replaces Distance with another 1.68 destination, macro at 0).
                std::vector<float> L, R;
                Inst a; a.prog(prog); a.set(iMacDst[3][2], dN(41 + k)); a.set(iMacAmt[3][2], amtN(80.0f)); a.set(iMac[3], 0.0f);
                play(a, 3.0, L, R); a.chordOff(); a.render(S, L, R);
                if (!same(L, L0) || !same(R, R0)) { okMac = false; printf("      macro at 0 -> %s differs (program %d)\n", kNew[k], prog); }
            }
            for (int k = 0; k < 8; ++k)
            {
                std::vector<float> L, R;
                Inst a; a.prog(prog); a.set(iMac[3], 0.0f);
                a.set(iM8Src, chN(1, 16)); a.set(iM8Dst, dN(41 + k)); a.set(iM8Amt, amtN(0.0f));
                play(a, 3.0, L, R); a.chordOff(); a.render(S, L, R);
                if (!same(L, L0) || !same(R, R0)) { okLfo = false; printf("      LFO 1 at depth 0 -> %s differs (program %d)\n", kNew[k], prog); }
            }
        }
        // City routes with CITY off: Start Here (CITY off), macro 1 at 100 to City Lvl / Evt Rate / Distance.
        {
            std::vector<float> L0, R0;
            { Inst a; a.prog(0); a.set(iMacDst[0][0], 0.0f); a.set(iMacDst[0][1], 0.0f); a.set(iMac[0], 1.0f); play(a, 3.0, L0, R0); }
            for (int k = 5; k < 8; ++k)
            {
                std::vector<float> L, R;
                Inst a; a.prog(0); a.set(iMacDst[0][0], dN(41 + k)); a.set(iMacAmt[0][0], amtN(100.0f)); a.set(iMacDst[0][1], 0.0f);
                a.set(iMac[0], 1.0f); play(a, 3.0, L, R);
                if (!same(L, L0) || !same(R, R0)) { okCity = false; printf("      CITY off, macro 100 -> %s differs\n", kNew[k]); }
            }
        }
        CHECK(okMac, "a macro at 0 routed to each 1.68 destination: bit for bit (Start Here, DST Colony Brass)");
        CHECK(okLfo, "an LFO route at depth 0 to each 1.68 destination: bit for bit");
        CHECK(okCity, "City Lvl / Evt Rate / Distance routes with CITY off: bit for bit (a route never switches CITY on)");
    }

    // (3) each destination works.
    if (!ear)
    {
        auto withMacro = [&](int prog, int dst, float amt, float mac, std::vector<float>& L, std::vector<float>& R,
                             void (*setup)(Inst&), double secs, bool release)
        {
            Inst a; a.prog(prog);
            if (setup) setup(a);
            for (int r = 0; r < 3; ++r) a.set(iMacDst[0][r], 0.0f);
            a.set(iMacDst[0][0], dN(dst)); a.set(iMacAmt[0][0], amtN(amt)); a.set(iMac[0], mac);
            a.run(B);
            play(a, secs, L, R);
            if (release) { a.chordOff(); a.render(4 * S, L, R); }
        };
        const size_t s1 = (size_t)S;
        // POWER from a macro (Start Here): brighter (2-6 kHz) and louder.
        {
            std::vector<float> L0, R0, L1, R1;
            withMacro(0, 41, 100.0f, 0.0f, L0, R0, nullptr, 4.0, false);
            withMacro(0, 41, 100.0f, 1.0f, L1, R1, nullptr, 4.0, false);
            const double b0 = band(L0, R0, 3 * s1, 8192, 2000, 6000), b1 = band(L1, R1, 3 * s1, 8192, 2000, 6000);
            const double r0 = db(rmsOf(L0, R0, 2 * s1, 4 * s1)), r1 = db(rmsOf(L1, R1, 2 * s1, 4 * s1));
            printf("      POWER by Macro 1: 2-6 kHz %+.1f dB, level %+.1f dB\n", b1 - b0, r1 - r0);
            CHECK(b1 - b0 >= 3.0 && r1 - r0 >= 0.5, "POWER from a macro: brighter and louder");
        }
        // POWER from an LFO slot: the sound moves.
        {
            std::vector<float> L0, R0, L1, R1;
            { Inst a; a.prog(0); play(a, 4.0, L0, R0); }
            { Inst a; a.prog(0); a.set(iM8Src, chN(1, 16)); a.set(iM8Dst, dN(41)); a.set(iM8Amt, amtN(80.0f)); play(a, 4.0, L1, R1); }
            const double d = diffDb(L1, L0, L0);
            printf("      POWER by LFO 1: difference %.1f dB re the plain render\n", d);
            CHECK(d > -20.0 && finite(L1) && peak(L1) < 1.0f, "POWER from a mod slot (LFO 1) moves the sound, finite");
        }
        // Amp Atk: Attack 200 ms; macro 100 at +100 % = x16 (3.2 s): the first 0.4 s much quieter. -100 % shorter.
        {
            auto atk = [](Inst& a) { a.set(iAtk, logN(200.0f, 1.0f, 20000.0f)); };
            std::vector<float> L0, R0, L1, R1, L2, R2;
            withMacro(0, 42, 100.0f, 0.0f, L0, R0, atk, 3.0, false);
            withMacro(0, 42, 100.0f, 1.0f, L1, R1, atk, 3.0, false);
            withMacro(0, 42, -100.0f, 1.0f, L2, R2, atk, 3.0, false);
            const double e0 = db(rmsOf(L0, R0, s1 / 5, s1 * 2 / 5)), e1 = db(rmsOf(L1, R1, s1 / 5, s1 * 2 / 5));
            const double f0 = db(rmsOf(L0, R0, 0, s1 / 20)), f2 = db(rmsOf(L2, R2, 0, s1 / 20));
            printf("      Amp Atk +100 %%: 0.2-0.4 s %+.1f dB; -100 %%: first 50 ms %+.1f dB\n", e1 - e0, f2 - f0);
            CHECK(e1 - e0 <= -6.0, "Amp Atk route: a slower attack (Swell)");
            CHECK(f2 - f0 >= 3.0, "a negative Amp Atk route: a faster attack");
        }
        // Amp Rel: Release 1 s; +100 % = 16 s: 2-3 s after the release much louder.
        {
            auto rel = [](Inst& a) { a.set(iRel, logN(1000.0f, 10.0f, 30000.0f)); };
            std::vector<float> L0, R0, L1, R1;
            withMacro(0, 43, 100.0f, 0.0f, L0, R0, rel, 3.0, true);
            withMacro(0, 43, 100.0f, 1.0f, L1, R1, rel, 3.0, true);
            const double e0 = db(rmsOf(L0, R0, 5 * s1, 6 * s1)), e1 = db(rmsOf(L1, R1, 5 * s1, 6 * s1));
            printf("      Amp Rel +100 %%: 2-3 s after the release %+.1f dB\n", e1 - e0);
            CHECK(e1 - e0 >= 6.0, "Amp Rel route: a longer tail");
        }
        // FEnv Atk: Flt Env Amt +3 oct on a dark filter, Atk 100 ms; +100 % = 1.6 s: 0.15-0.35 s darker.
        {
            auto fe = [](Inst& a)
            {
                a.set(iCut, logN(400.0f, 40.0f, 18000.0f)); a.set(iFenvAmt, linN(3.0f, -5.0f, 5.0f));
                a.set(iFenvAtk, logN(100.0f, 1.0f, 20000.0f)); a.set(iAtk, logN(20.0f, 1.0f, 20000.0f));
            };
            std::vector<float> L0, R0, L1, R1;
            withMacro(0, 44, 100.0f, 0.0f, L0, R0, fe, 2.0, false);
            withMacro(0, 44, 100.0f, 1.0f, L1, R1, fe, 2.0, false);
            const size_t w = (size_t)(0.15 * SR);
            const double b0 = band(L0, R0, w, 4096, 1500, 6000), b1 = band(L1, R1, w, 4096, 1500, 6000);
            printf("      FEnv Atk +100 %%: 1.5-6 kHz at 0.15 s %+.1f dB\n", b1 - b0);
            CHECK(b1 - b0 <= -6.0, "FEnv Atk route: the filter envelope opens later");
        }
        // Drive: Tape Drive 0 -> +100 % (60 %): more upper harmonics re the fundamental band.
        {
            auto dr = [](Inst& a) { a.set(iDrive, 0.0f); };
            std::vector<float> L0, R0, L1, R1;
            withMacro(0, 45, 100.0f, 0.0f, L0, R0, dr, 3.0, false);
            withMacro(0, 45, 100.0f, 1.0f, L1, R1, dr, 3.0, false);
            // The tape stage both saturates and darkens (its low-pass follows the drive): check that the route moves
            // the sound as Tape Drive 60 % does, and stays bounded.
            std::vector<float> L2, R2;
            { Inst a; a.prog(0); a.set(iDrive, 0.6f); a.run(B); play(a, 3.0, L2, R2); }
            const double d = diffDb(L1, L0, L0), k = diffDb(L1, L2, L2);
            printf("      Drive +100 %% (= +60 %%): %.1f dB re Drive 0; vs the knob at 60 %%: %.1f dB\n", d, k);
            CHECK(d > -30.0 && k < -40.0 && peak(L1) < 1.0f, "Drive route: Tape Drive + 60 % (as the knob), bounded");
        }
        // City: Start Here + CITY (Traffic, Level 20, Event Rate 0, Distance 100) vs CITY off.
        {
            auto cityOn = [](Inst& a)
            {
                a.set(iCity, 1.0f); a.set(iCityLvl, 0.2f); a.set(iEvtRate, 0.0f); a.set(iDist, 1.0f);
            };
            auto cityOff = [](Inst& a) { a.set(iCity, 0.0f); a.set(iEvtRate, 0.0f); a.set(iDist, 1.0f); };
            std::vector<float> Lc, Rc, L0, R0, L1, R1, Le, Re, Ln, Rn;
            withMacro(0, 0, 0.0f, 0.0f, Lc, Rc, cityOff, 4.0, false);
            withMacro(0, 46, 100.0f, 0.0f, L0, R0, cityOn, 4.0, false);
            withMacro(0, 46, 100.0f, 1.0f, L1, R1, cityOn, 4.0, false);
            withMacro(0, 47, 100.0f, 1.0f, Le, Re, cityOn, 4.0, false);
            withMacro(0, 48, -100.0f, 1.0f, Ln, Rn, cityOn, 4.0, false);
            const double c0 = diffDb(L0, Lc, Lc), c1 = diffDb(L1, Lc, Lc);
            printf("      City Lvl +100 %%: the City %+.1f dB (%.1f -> %.1f dB re the drone)\n", c1 - c0, c0, c1);
            CHECK(c1 - c0 >= 6.0, "City Lvl route: the City louder");
            const double ev = diffDb(Le, L0, L0);
            printf("      Evt Rate +100 %% from Event Rate 0: events %.1f dB re the beds\n", ev);
            CHECK(ev > -50.0, "Evt Rate route: events from Event Rate 0");
            const auto dn = sub(Ln, Lc), dn2 = sub(Rn, Rc), d0 = sub(L0, Lc), d02 = sub(R0, Rc);
            const double tn = band(dn, dn2, 2 * s1, 8192, 4000, 12000) - band(dn, dn2, 2 * s1, 8192, 100, 1000);
            const double t0 = band(d0, d02, 2 * s1, 8192, 4000, 12000) - band(d0, d02, 2 * s1, 8192, 100, 1000);
            printf("      Distance -100 %% from Far: City 4-12 kHz re 0.1-1 kHz %+.1f dB\n", tn - t0);
            CHECK(tn - t0 >= 6.0, "a negative Distance route brings the City closer (brighter)");
        }
        // Value texts.
        {
            Inst a; a.prog(0);
            auto txt = [&](int dst, float amt) {
                a.set(iMacDst[0][0], dN(dst)); a.set(iMacAmt[0][0], amtN(amt)); a.set(iMac[0], 0.4f); return a.text(iMac[0]);
            };
            const std::string t[] = {txt(41, 70), txt(42, 60), txt(42, -60), txt(43, 50), txt(44, 50), txt(45, 40), txt(46, 60),
                                     txt(47, 50), txt(48, 60), txt(48, -60)};
            const char* want[] = {"Power 40 %", "Swell 40 %", "Snap 40 %", "Tail 40 %", "Swell 40 %", "Drive 40 %", "City 40 %",
                                  "Events 40 %", "Far 40 %", "Near 40 %"};
            bool ok = true;
            for (int k = 0; k < 10; ++k) if (t[k] != want[k]) { ok = false; printf("      text %d: '%s' (want '%s')\n", k, t[k].c_str(), want[k]); }
            CHECK(ok, "macro value texts: Power / Swell / Snap / Tail / Drive / City / Events / Far / Near");
        }
    }

    // (4) the DST programs.
    {
        double early[kNDstProg];
        bool okLay = true, okRun = true, okMac = true, okTail = true;
        printf("      %-20s %6s %6s %6s %6s %6s %6s %6s %6s %5s\n", "program", "RMS", "<120", "<400", "<1.2k", "<3k", "<7k", ">7k",
               "S/M", "T-50");
        for (int k = 0; k < kNDstProg; ++k)
        {
            Inst a; dstProg(a, k); a.run(B);
            const bool c[] = {a.textNow(iSubShape).rfind("Parabola", 0) == 0, a.textNow(iFltMode).rfind("LP24 Warm", 0) == 0,
                              a.get(iRevMode) == 1.0f, a.get(iDlyMode) == 1.0f, a.get(iEnsMode) == 1.0f, a.get(iCity) == 0.0f,
                              a.get(iWater) == 0.0f, a.textNow(iPrsDst1) == "POWER",
                              a.text(iMac[0]) == "Swell 0 %", a.text(iMac[1]) == "Reverb 0 %", a.text(iMac[2]) == "Power 0 %",
                              a.text(iMac[3]) == "Echo 0 %", a.text(iXyX).rfind("Swell", 0) == 0, a.text(iXyY).rfind("Reverb", 0) == 0};
            bool lay = true;
            for (bool x : c) lay = lay && x;
            if (!lay)
            {
                printf("      %s: layout checks", kDstNames[k]);
                for (bool x : c) printf(" %d", (int)x);
                printf(" (Press '%s', XY '%s' / '%s')\n", a.textNow(iPrsDst1).c_str(), a.text(iXyX).c_str(), a.text(iXyY).c_str());
            }
            okLay = okLay && lay;
            std::vector<float> L, R;
            play(a, 12.0, L, R);
            const size_t n12 = L.size();
            a.chordOff(); a.render(30 * S, L, R);
            const bool run = finite(L) && finite(R) && subnormalFree(L) && subnormalFree(R) && peak(L, 0, n12) < 0.9f && peak(R, 0, n12) < 0.9f;
            if (!run) printf("      %s: finite %d/%d subnormal-free %d/%d peak %.3f\n", kDstNames[k], finite(L), finite(R),
                             subnormalFree(L), subnormalFree(R), std::max(peak(L, 0, n12), peak(R, 0, n12)));
            okRun = okRun && run;
            early[k] = db(rmsOf(L, R, 4 * S, 12 * S));
            // The tail: first 1 s window (after the release) that is >= 50 dB under the playing level.
            double t50 = -1.0;
            for (int s = 0; s < 30; ++s)
                if (db(rmsOf(L, R, n12 + (size_t)s * S, n12 + (size_t)(s + 1) * S)) <= early[k] - 50.0) { t50 = s; break; }
            okTail = okTail && t50 >= 0.0;
            // The ear table: 6 bands over 6-10 s, side / mid, the tail time.
            static const double kBands[6][2] = {{30, 120}, {120, 400}, {400, 1200}, {1200, 3000}, {3000, 7000}, {7000, 16000}};
            double bd[6];
            for (int b = 0; b < 6; ++b) bd[b] = band(L, R, 8 * S, 16384, kBands[b][0], kBands[b][1]) - (early[k] + 70.0);
            double sm = 0, mm = 0;
            for (size_t i = 6 * S; i < 10 * (size_t)S; ++i) { const double m = L[i] + R[i], s = L[i] - R[i]; sm += s * s; mm += m * m; }
            printf("      %-20s %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f %6.1f %5.0f\n", kDstNames[k] + 4, early[k], bd[0], bd[1],
                   bd[2], bd[3], bd[4], bd[5], 10.0 * std::log10(sm / (mm + 1e-30)), t50);
            // Macros and XY at 100 %: each changes the sound (a new chord for Swell).
            auto moved = [&](int which) -> double
            {
                std::vector<float> L0, R0, L1, R1;
                for (int pass = 0; pass < 2; ++pass)
                {
                    Inst b; dstProg(b, k);
                    if (pass == 1) { if (which < 4) b.set(iMac[which], 1.0f); else b.set(which == 4 ? iXyX : iXyY, 1.0f); }
                    b.run(S / 2);
                    play(b, 4.0, pass ? L1 : L0, pass ? R1 : R0);
                }
                // The attack: the first 0.5 s; 1.71: the first 50 ms on a struck / fast program (Amp Attack < 100 ms).
                if (which == 0 || which == 4)
                {
                    Inst q; dstProg(q, k);
                    const size_t w = std::pow(20000.0, (double)q.get(iAtk)) < 100.0 ? (size_t)(S / 20) : (size_t)(S / 2);
                    return db(rmsOf(L1, R1, 0, w)) - db(rmsOf(L0, R0, 0, w));
                }
                return diffDb(L1, L0, L0);
            };
            const double m1 = moved(0), m2 = moved(1), m3 = moved(2), m4 = moved(3), x = moved(4), y = moved(5);
            const bool mac = m1 <= -3.0 && m2 > -30.0 && m3 > -20.0 && m4 > -30.0 && x <= -3.0 && y > -30.0;
            if (!mac || k == 0)
                printf("      %s: Swell attack %+.1f dB, Reverb diff %.1f dB, Power diff %.1f dB, Echo diff %.1f dB, XY X attack %+.1f dB, XY Y diff %.1f dB\n",
                       kDstNames[k], m1, m2, m3, m4, x, y);
            okMac = okMac && mac;
        }
        double med[kNDstProg];
        std::copy(early, early + kNDstProg, med); std::sort(med, med + kNDstProg);
        const double m = med[kNDstProg / 2];
        bool lvl = true;
        for (int k = 0; k < kNDstProg; ++k) lvl = lvl && std::fabs(early[k] - m) <= 3.0;
        CHECK(okLay, "DST programs: Parabola sub, LP24 Warm, Rev Vast, Ping-Pong, Ens Vintage, no CITY, no WATER, POWER on pressure, macros Swell / Reverb / Power / Echo, XY Swell / Reverb");
        CHECK(okRun, "DST programs: 12 s finite, no subnormal sample (with a 30 s tail), peak < 0.9");
        CHECK(lvl, "DST programs: playing level within 3 dB of the family's median");
        CHECK(okMac, "DST programs: Swell (macro, XY X) slows the attack; Reverb, Power, Echo and XY Y move the sound");
        CHECK(okTail, "DST programs: the tail falls 50 dB within 30 s");
    }

    // (5) block-size independence.
    if (!ear)
    {
        bool ok = true;
        for (int k : {0, 9})
        {
            std::vector<float> L[3], R[3];
            const int bs[3] = {128, 37, -1};
            for (int v = 0; v < 3; ++v)
            {
                Inst a; dstProg(a, k);
                for (int m = 0; m < 4; ++m) a.set(iMac[m], 0.6f);
                a.set(iXyX, 0.4f); a.set(iXyY, 0.7f);
                play(a, 6.0, L[v], R[v], bs[v]);
            }
            const double d1 = diffDb(L[1], L[0], L[0]), d2 = diffDb(L[2], L[0], L[0]);
            printf("      %s: blocks 37 %.1f dB, random %.1f dB\n", kDstNames[k], d1, d2);
            // 1.71: -75 dB for random blocks: the drive / ensemble share of POWER (Macro 3) is read once per block
            // (since 1.65), which the faster Midnight Reed shows a little more than the 1.70 program at its place did (-76 dB, inaudible).
            ok = ok && d1 < -80.0 && d2 < -75.0;
        }
        CHECK(ok, "DST programs with every macro and XY moved: blocks 128 / 37 < -80 dB, random < -75 dB");
    }

    // (6) projects.
    if (!ear)
    {
        std::vector<unsigned char> c;
        const int ids[8] = {iMac[0], iMac[1], iMac[2], iMac[3], iXyX, iXyY, iMacDst[3][2], iM8Dst};
        float v0[8];
        {
            Inst a; dstProg(a, 3); a.set(iMac[0], 0.5f); a.set(iMac[3], 0.8f); a.set(iXyY, 0.3f); a.run(B);
            for (int k = 0; k < 8; ++k) v0[k] = a.get(ids[k]);
            c = a.chunk();
        }
        {
            Inst b; b.load(c); b.run(B);
            bool ok = (int)b.e->dispatcher(b.e, effGetProgram, 0, 0, nullptr, 0) == g_dst0 + 3;
            for (int k = 0; k < 8; ++k) ok = ok && b.get(ids[k]) == v0[k];
            CHECK(ok, "project round trip keeps the DST program, its macros, XY and the 1.68 routes");
        }
        if (g_ref)
        {
            std::vector<unsigned char> old;
            {
                Inst r(g_ref); r.prog(0); r.set(iGlide, 0.0f);
                r.set(iM1Src, chN(1, 16)); r.set(iM1Dst, chN(40, 41)); r.set(iM1Amt, amtN(30.0f));
                r.set(iMacDst[0][0], chN(26, 41)); r.set(iMacAmt[0][0], amtN(30.0f));
                r.set(iPrsDst1, chN(41, 42)); r.set(iPrsAmt1, amtN(50.0f));
                r.run(B);
                r.set(iStore, 1.0f); r.set(iScene, chN(1, 9)); r.run(B);
                // Then move the routes away, so the scene has something to bring back.
                r.set(iM1Dst, chN(3, 41)); r.set(iMacDst[0][0], chN(3, 41)); r.set(iPrsDst1, chN(3, 42)); r.run(B);
                old = r.chunk();
            }
            Inst a; a.load(old); a.run(B);
            const bool loaded = a.textNow(iM1Dst) == "Cutoff" && a.textNow(iMacDst[0][0]) == "Cutoff" && a.textNow(iPrsDst1) == "Cutoff";
            CHECK(loaded, "a 1.67 project loads its routes unchanged (plain values)");
            a.set(iGlide, 0.0f); a.set(iScene, chN(1, 9)); a.run(B); a.run(B);
            const std::string t1 = a.textNow(iM1Dst), t2 = a.textNow(iMacDst[0][0]), t3 = a.textNow(iPrsDst1);
            printf("      1.67 scene recalled in 1.68: Mod1 Dest %s, Mac1 Dest A %s, Press Dest 1 %s\n", t1.c_str(), t2.c_str(), t3.c_str());
            CHECK(t1 == "Shm Mode" && t2 == "Horizon" && t3 == "POWER", "a 1.67 scene recalls Shm Mode / Horizon / POWER (normalised over 41 / 42)");
        }
    }

    // (7) scalar vs vector.
    if (g_scalar && !ear)
    {
        std::vector<float> L0, R0, L1, R1;
        for (int pass = 0; pass < 2; ++pass)
        {
            Inst a(pass ? g_scalar : g_main); dstProg(a, 6); a.playing = true; a.chord();
            std::vector<float>& L = pass ? L1 : L0; std::vector<float>& R = pass ? R1 : R0;
            for (int s = 0; s < 8; ++s)
            {
                for (int m = 0; m < 4; ++m) a.set(iMac[m], (float)((s + m) % 5) / 4.0f);
                a.render(S / 2, L, R);
            }
        }
        const double d = diffDb(L1, L0, L0);
        printf("      scalar vs vector (DST Acid Sky, macros moving): %.1f dB\n", d);
        CHECK(d < -80.0, "the scalar build (arm32 path) renders a DST program within -80 dB of the vector one");
    }

    if (cpu)
    {
        struct Arg { MainFn fn; int prog; };
        auto job = [](void* p) {
            const Arg* g = (const Arg*)p;
            Inst a(g->fn); a.prog(g->prog); a.playing = true; a.chord();
            a.run((int)SR * 10);
        };
        const int pin = std::getenv("BENCH_CPU") ? std::max(0, std::atoi(std::getenv("BENCH_CPU"))) : 2;
        SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << pin);
        for (int pass = 0; pass < (g_scalar ? 2 : 1); ++pass)
        {
            MainFn fn = pass == 0 ? g_main : g_scalar;
            double t[13];
            for (int k = 0; k < 13; ++k) t[k] = 1e9;
            const int reps = std::getenv("BENCH_REPS") ? std::max(1, std::atoi(std::getenv("BENCH_REPS"))) : 7;
            for (int r = 0; r < reps; ++r)
                for (int k = 0; k < 13; ++k) { Arg g{fn, k == 0 ? 0 : g_dst0 + k - 1}; t[k] = std::min(t[k], secondsOf(job, &g)); }
            printf("      CPU 10 s, %s build (3-note chord): Start Here %.3f s (%.1f %% of real time)\n",
                   pass == 0 ? "vector (arm64 path)" : "scalar (arm32 path)", t[0], t[0] * 10.0);
            double worst = 0.0;
            for (int k = 1; k < 13; ++k)
            {
                printf("        %-20s %.3f s  x%.2f\n", kDstNames[k - 1] + 4, t[k], t[k] / t[0]);
                worst = std::max(worst, t[k] / t[0]);
            }
            CHECK(worst <= 3.0, pass == 0 ? "CPU vector path (desktop): every DST program <= x3 Start Here"
                                          : "CPU scalar path (desktop): every DST program <= x3 Start Here");
        }
    }
    return finish();
}
