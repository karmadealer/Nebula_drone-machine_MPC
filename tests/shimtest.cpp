// 1.32 shimmer harness: Shim Intvl in Classic, Shim Blend, Shim Mode (Normal / Reverse / Swell / Both).
// Drives nebula.dll through the VST2 ABI (nebharness.h).
// Usage: shimtest <nebula.dll> [<1.31 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/shimtest.cpp -o <tmp>/shimtest.exe
#include "nebharness.h"

static int iBlend, iMode, iInt, iRev, iShim, iMix, iSize;

// A pure sine voice (A4, 440 Hz) into the reverb only: no other FX, no movement.
static void sine(Inst& a, int revMode)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), 0.0f); a.set(P("Osc2 Level"), 0.0f); a.set(P("Sub Level"), 0.0f);
    a.set(P("Noise Level"), 0.0f); a.set(P("Unison"), 0.0f); a.set(P("Dly Mix"), 0.0f);
    a.set(P("Ensemble"), 0.0f); a.set(P("Tape Drive"), 0.0f); a.set(P("LFO Depth"), 0.0f);
    a.set(P("Evo Depth"), 0.0f); a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f); a.set(P("Air"), 0.0f);
    a.set(P("Amp Attack"), 0.0f); a.set(P("Cutoff"), 1.0f); a.set(P("Drone Voices"), 0.0f);
    a.set(iRev, 0.5f * (float)revMode); a.set(iMix, 1.0f); a.set(iShim, 1.0f); a.set(iSize, 0.7f);   // Rev Mode 1.66: Classic 0 / Lush 0.5 / Vast 1
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "shimtest <nebula.dll> [<1.31 dll> | -] [levels]");
    const bool levelsOnly = argc > 3 && !std::strcmp(argv[3], "levels");
    iBlend = P("Shim Blend"); iMode = P("Shim Mode"); iInt = P("Shim Intvl"); iRev = P("Rev Mode");
    iShim = P("Shimmer"); iMix = P("Rev Mix"); iSize = P("Rev Size");
    const int iFm = P("Flt FM");
    const double kRatio[4] = {2.0, 1.4983071, 2.9966142, 0.5};
    const char* kInt[4] = {"+12", "+7", "+19", "-12"};

    if (!levelsOnly)
    {
    // (1) Layout, defaults, texts.
    {
        Inst a;
        CHECK(iBlend == iFm + 1 && iMode == iFm + 2, "Shim Blend / Shim Mode appended after Flt FM");
        const std::string t0 = a.text(iBlend), t1 = a.text(iMode);
        printf("      defaults: %s | %s\n", t0.c_str(), t1.c_str());
        CHECK(t0 == "Off" && t1 == "Normal: rising", "defaults Shim Blend Off, Normal");
        a.set(iMode, chN(1, 4)); CHECK(a.text(iMode) == "Reverse: backwards", "value text Reverse");
    }

    // (2) Defaults = 1.31 bit for bit (Classic and Lush programs, every Lush interval, stopped /
    //     playing, Eco), and a 1.31 project with Classic + Shim Intvl +7 loads +12 and sounds as in
    //     1.31, a Lush one keeps its interval.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 16, 28, 31, 32, 34, 43, 90, 99})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                if (p == 99) { a.set(P("Quality"), 0.0f); r.set(P("Quality"), 0.0f); }
                a.playing = r.playing = play != 0;
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 3, L0, R0); r.render(44100 * 3, L1, R1);
                a.chordOff(); r.chordOff();
                a.render(44100 * 2, L0, R0); r.render(44100 * 2, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "Blend 0 / Normal: %d renders x 5 s bit-identical to 1.31", runs);
        CHECK(same, msg);
        for (int lush = 0; lush < 2; ++lush)
        {
            Inst r(g_ref); r.prog(0); r.set(iRev, lush ? 0.5f : 0.0f); r.set(iInt, chN(1, 4)); r.set(iShim, 0.8f); r.run(B);
            auto c = r.chunk();
            Inst a, r2(g_ref);
            a.load(c); r2.load(c); a.run(B); r2.run(B);
            const std::string it = a.textNow(iInt);
            a.chord(); r2.chord();
            std::vector<float> L0, R0, L1, R1; a.render(44100 * 4, L0, R0); r2.render(44100 * 4, L1, R1);
            printf("      1.31 project, %s, Shim Intvl +7: loads %s\n", lush ? "Lush" : "Classic", it.c_str());
            CHECK(L0 == L1 && R0 == R1 && it == (lush ? "+7 st" : "+12 st"),
                  lush ? "1.31 project, Lush +7: keeps +7, same sound" : "1.31 project, Classic +7: loads +12 (Classic ignored it), same sound");
        }
    }
    else printf("SKIP  1.31 comparison (no reference DLL)\n");

    // (3) Intervals: a 440 Hz sine into the reverb (Rev Mix 100, Shimmer 100). A two-head shifter's
    //     output is a comb of lines around 440 x ratio (grain-rate spacing), so energies are taken in
    //     a +-35 Hz band. The band at 440 x ratio is >= 10 dB above the same band with Shim Intvl +12
    //     (+7 / +19 / -12; Classic: new in 1.32, Lush: as since 1.8).
    auto shimRender = [&](int lush, int iv, float blend, std::vector<float>& L, std::vector<float>& R) {
        Inst a; sine(a, lush); a.set(iInt, chN(iv, 4)); a.set(iBlend, blend);
        a.run(B); a.midi(0x90, 69, 110); a.render(44100 * 4, L, R);
    };
    auto bnd = [&](std::vector<float>& L, std::vector<float>& R, double f) { return band(L, R, 44100 * 2, 8192, f - 35.0, f + 35.0); };
    for (int lush = 0; lush < 2; ++lush)
    {
        bool ok = true;
        std::vector<float> L0, R0; shimRender(lush, 0, 0.0f, L0, R0);
        for (int iv = 1; iv < 4; ++iv)
        {
            std::vector<float> L, R; shimRender(lush, iv, 0.0f, L, R);
            const double f = 440.0 * kRatio[iv];
            const double e = bnd(L, R, f), e12 = bnd(L0, R0, f), off = bnd(L, R, f * 1.06);
            printf("      %s %s: band %.0f Hz %.1f dB (with +12: %.1f dB, a semitone up: %.1f dB)\n", lush ? "Lush   " : "Classic", kInt[iv], f, e, e12, off);
            ok = ok && e >= e12 + 10;   // (the band a semitone up is printed only: +-35 Hz overlaps at 220 Hz)
        }
        CHECK(ok, lush ? "Lush: the shimmer at Shim Intvl" : "Classic (1.32): the shimmer at Shim Intvl");
    }

    // (4) Shim Blend 100: a second voice a fifth above the interval (+12 -> 1318 Hz band) >= 10 dB up.
    for (int lush = 0; lush < 2; ++lush)
    {
        std::vector<float> L0, R0, L1, R1;
        shimRender(lush, 0, 0.0f, L0, R0); shimRender(lush, 0, 1.0f, L1, R1);
        const double e0 = bnd(L0, R0, 440.0 * 2.9966142), e1 = bnd(L1, R1, 440.0 * 2.9966142);
        printf("      %s 1318 Hz band: Blend 0 %.1f dB, Blend 100 %.1f dB\n", lush ? "Lush   " : "Classic", e0, e1);
        CHECK(e1 >= e0 + 10, lush ? "Lush: Shim Blend adds the fifth above" : "Classic: Shim Blend adds the fifth above");
    }

    // (5) Reverse: the shimmer still at the interval (880 Hz >= 6 dB above 660 Hz), differs from
    //     Normal, level within +-6 dB of Normal (Classic and Lush).
    for (int lush = 0; lush < 2; ++lush)
    {
        std::vector<float> L[2], R[2];
        for (int m = 0; m < 2; ++m)
        {
            Inst a; sine(a, lush); a.set(iMode, chN(m, 4));
            a.midi(0x90, 69, 110); a.render(44100 * 4, L[m], R[m]);
        }
        const double d = eDb(L[1], R[1], 44100, 44100 * 4) - eDb(L[0], R[0], 44100, 44100 * 4);
        const double p = tone(L[1], R[1], 44100 * 2, 32768, 880.0) - tone(L[1], R[1], 44100 * 2, 32768, 660.0);
        printf("      %s Reverse: level %+.2f dB vs Normal, 880 Hz %.1f dB over 660 Hz\n", lush ? "Lush   " : "Classic", d, p);
        CHECK(L[0] != L[1] && std::fabs(d) < 6 && p >= 6, lush ? "Lush Reverse: backwards shimmer at the interval" : "Classic Reverse: backwards shimmer at the interval");
    }

    // (6) Swell: after a note-on the reverb comes in slowly: 50-400 ms >= 10 dB under Normal,
    //     5-7 s within 3 dB of Normal.
    {
        std::vector<float> L[2], R[2];
        for (int m = 0; m < 2; ++m)
        {
            Inst a; sine(a, 0); a.set(iMode, chN(m ? 2 : 0, 4)); a.set(P("Pre-Delay"), 0.0f);
            a.run(B);   // the settings reach the reverb at its first tick
            a.midi(0x90, 69, 110); a.render(44100 * 7, L[m], R[m]);
        }
        const double e0 = eDb(L[1], R[1], 2205, 17640) - eDb(L[0], R[0], 2205, 17640);
        const double e1 = eDb(L[1], R[1], 44100 * 5, 44100 * 7) - eDb(L[0], R[0], 44100 * 5, 44100 * 7);
        printf("      Swell vs Normal: 50-400 ms %+.1f dB, 5-7 s %+.1f dB\n", e0, e1);
        CHECK(e0 <= -10 && std::fabs(e1) < 3, "Swell: the reverb blooms in after a note");
    }

    // (7) Extremes: 40 s at Rev Size / Bloom / Shimmer 100, Blend 100, every mode x interval x
    //     Classic / Lush, Freeze on from 20 s, 4 notes: finite, peak < 1.0.
    {
        bool ok = true; float worst = 0;
        for (int lush = 0; lush < 2; ++lush)
            for (int iv = 0; iv < 4; ++iv)
                for (int m = 0; m < 4; ++m)
                {
                    Inst a; a.prog(0);
                    a.set(iRev, lush ? 0.5f : 0.0f); a.set(iInt, chN(iv, 4)); a.set(iMode, chN(m, 4)); a.set(iBlend, 1.0f);
                    a.set(iShim, 1.0f); a.set(iSize, 1.0f); a.set(P("Bloom"), 1.0f); a.set(iMix, 1.0f);
                    for (int nn : {36, 48, 55, 64}) a.midi(0x90, (unsigned char)nn, 120);
                    std::vector<float> L, R; a.render(44100 * 20, L, R);
                    a.set(P("Freeze"), 1.0f); a.render(44100 * 20, L, R);
                    const float pk = std::max(peak(L), peak(R));
                    worst = std::max(worst, pk);
                    if (!finite(L) || !finite(R) || pk >= 1.0f) { ok = false; printf("      %s %s mode %d: peak %.3f\n", lush ? "Lush" : "Classic", kInt[iv], m, pk); }
                }
        printf("      worst peak %.3f over 32 cases x 40 s\n", worst);
        CHECK(ok, "extremes: finite and unclipped");
    }

    // (8) No click: Shim Mode Normal -> Reverse -> Both -> Normal, Blend 0 -> 100 -> 0 and Classic
    //     Shim Intvl steps while a chord rings (Shimmer 80 %): largest step <= 1.2 x a steady render's.
    {
        auto steady = [&](int m, float b, int iv) {
            Inst a; a.prog(0); a.set(iShim, 0.8f); a.set(iMode, chN(m, 4)); a.set(iBlend, b); a.set(iInt, chN(iv, 4));
            a.chord(); std::vector<float> L, R; a.render(44100 * 4, L, R);
            return std::max(maxStep(L, 44100, L.size()), maxStep(R, 44100, R.size()));
        };
        float ref = 0;
        for (int m : {0, 1, 3}) ref = std::max(ref, steady(m, 0.0f, 0));
        ref = std::max(ref, std::max(steady(0, 1.0f, 0), std::max(steady(0, 0.0f, 2), steady(0, 0.0f, 3))));
        Inst a; a.prog(0); a.set(iShim, 0.8f); a.chord();
        std::vector<float> L, R; a.render(44100 * 2, L, R);
        float st = 0;
        auto ev = [&](int idx, float v) { const size_t at = L.size(); a.set(idx, v); a.render(44100, L, R);
                                          st = std::max(st, std::max(maxStep(L, at - 1, at + 4096), maxStep(R, at - 1, at + 4096))); };
        ev(iMode, chN(1, 4)); ev(iMode, chN(3, 4)); ev(iMode, 0.0f);
        ev(iBlend, 1.0f); ev(iBlend, 0.0f); ev(iInt, chN(2, 4)); ev(iInt, chN(3, 4)); ev(iInt, 0.0f);
        printf("      largest step at the changes %.4f, steady renders %.4f\n", st, ref);
        CHECK(st <= ref * 1.2f, "no click at Shim Mode / Blend / Classic interval changes");
    }

    // (9) Blocks 128 / 37 / 512 / random bit-identical (Classic +19, Blend 60, Both, notes at 0 / 2 s).
    {
        std::vector<float> ref; bool same = true;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(0); a.set(iInt, chN(2, 4)); a.set(iBlend, 0.6f); a.set(iMode, chN(3, 4)); a.set(iShim, 0.7f);
            a.chord(); std::vector<float> L, R; a.render(44100 * 2, L, R, bs);
            a.midi(0x90, 67, 100); a.render(44100 * 2, L, R, bs);
            L.insert(L.end(), R.begin(), R.end());
            if (ref.empty()) ref = L; else if (L != ref) { same = false; printf("      block %d differs\n", bs); }
        }
        CHECK(same, "blocks 128 / 37 / 512 / random bit-identical");
    }

    // (10) State: a project keeps Blend / Mode; a program change sets the program's (factory 0, Normal).
    {
        Inst a; a.set(iBlend, 0.45f); a.set(iMode, chN(2, 4)); a.set(iInt, chN(1, 4));
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(std::fabs(b.get(iBlend) - 0.45f) < 1e-4f && b.text(iMode) == "Swell: blooms" && b.text(iInt) == "+7 st",
              "a project keeps Shim Blend / Mode / Intvl (Classic)");
        b.prog(3);
        CHECK(b.get(iBlend) == 0.0f && b.text(iMode) == "Normal: rising", "a program change sets the program's shimmer (factory: 0, Normal)");
    }
    } // !levelsOnly

    // (11) SHM programs: 30 s, finite, unclipped, RMS (10-30 s) within +-1.5 dB of Init Nebula.
    {
        auto rms = [&](int p, bool& ok) {
            Inst a; a.prog(p); a.chord();
            std::vector<float> L, R; a.render(44100 * 30, L, R);
            ok = finite(L) && finite(R) && std::max(peak(L), peak(R)) < 0.999f;
            return eDb(L, R, 44100 * 10, 44100 * 30);
        };
        bool okI; const double init = rms(0, okI);
        Inst t; bool all = true;
        for (int p = 0; p < t.numPrograms(); ++p)
        {
            const std::string n = t.progName(p);
            if (n.compare(0, 4, "SHM ") != 0) continue;
            bool ok; const double d = rms(p, ok) - init;
            printf("      %3d %-24s %+5.2f dB%s\n", p, n.c_str(), d, ok ? "" : "  (not finite / clipped)");
            all = all && ok && std::fabs(d) <= 1.5;
        }
        CHECK(all, "SHM programs: finite, unclipped, within +-1.5 dB of Init");
    }

    // (12) CPU (desktop, rough): program 0 with a chord, Normal vs Blend 100 vs Reverse + Blend, Classic / Lush.
    if (!levelsOnly)
    {
        for (int lush = 0; lush < 2; ++lush)
        {
            double t[3];
            for (int c = 0; c < 3; ++c)
            {
                Inst a; a.prog(0); a.set(iRev, lush ? 0.5f : 0.0f); a.set(iShim, 0.5f);
                if (c >= 1) a.set(iBlend, 1.0f);
                if (c == 2) a.set(iMode, chN(1, 4));
                a.chord(); a.run(44100);
                LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
                for (int k = 0; k < 4; ++k) a.run(44100 * 5);
                QueryPerformanceCounter(&t1);
                t[c] = (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
            }
            printf("      CPU %s, 20 s: Normal %.3f s, Blend %.3f s (x%.2f), Reverse + Blend %.3f s (x%.2f)\n",
                   lush ? "Lush   " : "Classic", t[0], t[1], t[1] / t[0], t[2], t[2] / t[0]);
        }
    }
    return finish();
}
