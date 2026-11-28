// 1.34 Cross FM harness: Cross FM / XFM Mode (Pairs / Chain / Self) / XFM Tone.
// Drives nebula.dll through the VST2 ABI (nebharness.h).
// Usage: xfmtest <nebula.dll> [<1.33 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/xfmtest.cpp -o <tmp>/xfmtest.exe
#include <cctype>
#include "nebharness.h"

static int iAmt, iMode, iTone;

// Sine voices through an open filter, no FX / movement / chord tones; Osc 2 a sine at +12 (Self needs it).
static void sine(Inst& a)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), 0.0f); a.set(P("Osc2 Wave"), 0.0f); a.set(P("Osc2 Level"), 0.0f);
    a.set(P("Osc2 Oct"), 0.75f); a.set(P("Osc2 Semi"), 0.5f); a.set(P("Osc2 Fine"), 0.5f); a.set(P("Sub Level"), 0.0f);
    a.set(P("Noise Level"), 0.0f); a.set(P("Unison"), 0.0f); a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f);
    a.set(P("Ensemble"), 0.0f); a.set(P("Tape Drive"), 0.0f); a.set(P("LFO Depth"), 0.0f);
    a.set(P("Evo Depth"), 0.0f); a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f); a.set(P("Air"), 0.0f);
    a.set(P("Amp Attack"), 0.0f); a.set(P("Cutoff"), 1.0f); a.set(P("Drone Voices"), 0.0f);
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "xfmtest <nebula.dll> [<1.33 dll> | -] [levels]");
    const bool levelsOnly = argc > 3 && !std::strcmp(argv[3], "levels");
    iAmt = P("Cross FM"); iMode = P("XFM Mode"); iTone = P("XFM Tone");
    const int iSP = P("Strum Poly");

    if (!levelsOnly)
    {
    // (1) Layout, defaults, texts.
    {
        Inst a;
        CHECK(iAmt == iSP + 1 && iMode == iSP + 2 && iTone == iSP + 3, "Cross FM / XFM Mode / XFM Tone appended after Strum Poly");
        const std::string t0 = a.text(iAmt), t1 = a.text(iMode), t2 = a.text(iTone);
        printf("      defaults: %s | %s | %s\n", t0.c_str(), t1.c_str(), t2.c_str());
        auto bare = [](const std::string& t) { const size_t s = t.find(' '); return (!t.empty() && std::isalpha((unsigned char)t[0]) && s != std::string::npos && s + 1 < t.size() && (std::isdigit((unsigned char)t[s + 1]) || t[s + 1] == '+' || t[s + 1] == '-')) ? t.substr(s + 1) : t; };   // 1.50: "Warm 2.2 kHz" -> "2.2 kHz"
        CHECK(t0 == "Off" && t1 == "Pairs: 1<>2" && bare(t2) == "60 %", "defaults Cross FM Off, Pairs, Tone 60 %");
        a.set(iMode, 1.0f); CHECK(a.text(iMode) == "Self: osc 2>1", "value text Self");
    }

    // (2) Cross FM 0 = 1.33 bit for bit (programs, stopped / playing, Mode / Tone moved while 0).
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 6, 21, 44, 75, 100, 105, 110, 113})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.playing = r.playing = play != 0;
                if (p == 21) { a.set(iMode, 0.5f); a.set(iTone, 0.1f); }
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 3, L0, R0); r.render(44100 * 3, L1, R1);
                a.chordOff(); r.chordOff();
                a.render(44100, L0, R0); r.render(44100, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "Cross FM 0: %d renders x 4 s bit-identical to 1.33", runs);
        CHECK(same, msg);
    }
    else printf("SKIP  1.33 comparison (no reference DLL)\n");

    // (3) Pairs: two sine voices C3 + G3 (130.8 / 196.0 Hz): with Cross FM 60 % the sum and difference
    //     tones (326.8 / 65.2 Hz) rise >= 20 dB; Chain with three voices differs from Pairs.
    {
        double s[2], d[2];
        for (int on = 0; on < 2; ++on)
        {
            Inst a; sine(a); a.set(iAmt, on ? 0.6f : 0.0f); a.set(iTone, 1.0f);
            a.midi(0x90, 48, 110); a.midi(0x90, 55, 110);
            std::vector<float> L, R; a.render(44100 * 2, L, R);
            s[on] = band(L, R, 44100, 8192, 320, 334); d[on] = band(L, R, 44100, 8192, 60, 71);
        }
        printf("      Pairs C3 + G3: sum tone %.1f -> %.1f dB, difference tone %.1f -> %.1f dB\n", s[0], s[1], d[0], d[1]);
        CHECK(s[1] >= s[0] + 20 && d[1] >= d[0] + 20, "Pairs: the two voices modulate each other (sum / difference tones)");
        std::vector<float> L[2], R[2];
        for (int m = 0; m < 2; ++m)
        {
            Inst a; sine(a); a.set(iAmt, 0.6f); a.set(iMode, m ? 0.5f : 0.0f);
            for (int nn : {48, 55, 64}) a.midi(0x90, (unsigned char)nn, 110);
            a.render(44100 * 2, L[m], R[m]);
        }
        CHECK(L[0] != L[1], "Chain differs from Pairs (three voices)");
    }

    // (4) Self: one sine voice with Osc 2 an octave up (level 0: only modulates): Cross FM 60 % adds
    //     sidebands (3rd harmonic of the note) >= 20 dB; XFM Tone 0 is darker than 100 (> 2 kHz).
    {
        double h[2];
        for (int on = 0; on < 2; ++on)
        {
            Inst a; sine(a); a.set(iMode, 1.0f); a.set(iAmt, on ? 0.6f : 0.0f); a.set(iTone, 1.0f);
            a.midi(0x90, 57, 110);
            std::vector<float> L, R; a.render(44100 * 2, L, R);
            h[on] = band(L, R, 44100, 8192, 650, 670);   // A3 = 220 Hz: 660 Hz
        }
        printf("      Self A3: 660 Hz %.1f -> %.1f dB\n", h[0], h[1]);
        CHECK(h[1] >= h[0] + 20, "Self: Osc 2 modulates Osc 1 inside the voice");
        double t[2];
        for (int b = 0; b < 2; ++b)
        {
            Inst a; sine(a); a.set(iAmt, 0.8f); a.set(iTone, (float)b);
            a.set(P("Osc1 Wave"), chN(2, 4)); a.set(P("Osc2 Wave"), chN(2, 4));
            a.midi(0x90, 48, 110); a.midi(0x90, 55, 110);
            std::vector<float> L, R; a.render(44100 * 2, L, R);
            t[b] = band(L, R, 44100, 4096, 2000, 8000) - eDb(L, R, 44100, 88200);
        }
        printf("      share above 2 kHz: XFM Tone 0 %.1f dB, Tone 100 %.1f dB\n", t[0], t[1]);
        CHECK(t[0] < t[1], "XFM Tone darkens the modulation");
    }

    // (5) Extremes: 60 s, 8 voices, Cross FM 100 %, every mode x Tone 0 / 100, saw: finite, < 1.0,
    //     no runaway (RMS of the last 10 s within +3 dB of 10-20 s).
    {
        bool ok = true; float worst = 0; double grow = -99;
        for (int m = 0; m < 3; ++m)
            for (int t = 0; t < 2; ++t)
            {
                Inst a; a.prog(21); a.set(iAmt, 1.0f); a.set(iMode, chN(m, 3)); a.set(iTone, (float)t);
                a.set(P("Osc1 Wave"), chN(2, 4));
                for (int nn : {36, 43, 48, 52, 55, 60, 64, 67}) a.midi(0x90, (unsigned char)nn, 127);
                std::vector<float> L, R; a.render(44100 * 60, L, R);
                const float pk = std::max(peak(L), peak(R)); worst = std::max(worst, pk);
                const double g = eDb(L, R, 44100 * 50, 44100 * 60) - eDb(L, R, 44100 * 10, 44100 * 20);
                grow = std::max(grow, g);
                if (!finite(L) || !finite(R) || pk >= 1.0f || g > 3.0) { ok = false; printf("      mode %d tone %d: peak %.3f, growth %+.1f dB\n", m, t, pk, g); }
            }
        printf("      worst peak %.3f, largest level growth %+.1f dB over 6 cases x 60 s\n", worst, grow);
        CHECK(ok, "extremes: finite, unclipped, no runaway");
    }

    // (6) No click: Cross FM 0 -> 100 -> 0 and mode changes while a chord plays: largest step <=
    //     1.2 x the steady renders'.
    {
        auto steady = [&](float amt, int m) {
            Inst a; a.prog(0); a.set(iAmt, amt); a.set(iMode, chN(m, 3));
            a.chord(); std::vector<float> L, R; a.render(44100 * 3, L, R);
            return std::max(maxStep(L, 44100, L.size()), maxStep(R, 44100, R.size()));
        };
        const float ref = std::max(std::max(steady(0.0f, 0), steady(1.0f, 0)), std::max(steady(1.0f, 1), steady(1.0f, 2)));
        Inst a; a.prog(0); a.chord();
        std::vector<float> L, R; a.render(44100 * 2, L, R);
        float st = 0;
        auto ev = [&](int idx, float v) { const size_t at = L.size(); a.set(idx, v); a.render(22050, L, R);
                                          st = std::max(st, std::max(maxStep(L, at - 1, at + 4096), maxStep(R, at - 1, at + 4096))); };
        ev(iAmt, 1.0f); ev(iMode, 0.5f); ev(iMode, 1.0f); ev(iMode, 0.0f); ev(iAmt, 0.0f);
        printf("      largest step at the changes %.4f, steady %.4f\n", st, ref);
        CHECK(st <= ref * 1.2f, "no click at Cross FM / XFM Mode changes");
    }

    // (7) Blocks 128 / 37 / 512 / random bit-identical (Pairs then Chain then Self, notes added).
    {
        std::vector<float> ref; bool same = true;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(0); a.set(iAmt, 0.7f); a.chord();
            std::vector<float> L, R; a.render(44100, L, R, bs);
            a.set(iMode, 0.5f); a.midi(0x90, 67, 100); a.render(44100, L, R, bs);
            a.set(iMode, 1.0f); a.render(44100, L, R, bs);
            L.insert(L.end(), R.begin(), R.end());
            if (ref.empty()) ref = L; else if (L != ref) { same = false; printf("      block %d differs\n", bs); }
        }
        CHECK(same, "blocks 128 / 37 / 512 / random bit-identical");
    }

    // (8) State: a project keeps it; a program change sets the program's (factory 0); a 1.33 project
    //     loads with Cross FM 0.
    {
        Inst a; a.set(iAmt, 0.55f); a.set(iMode, 0.5f); a.set(iTone, 0.2f);
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(std::fabs(b.get(iAmt) - 0.55f) < 1e-4f && b.textNow(iMode) == "Chain: 1>2>3" && std::fabs(b.get(iTone) - 0.2f) < 1e-4f,
              "a project keeps the Cross FM settings");
        b.prog(3);
        CHECK(b.get(iAmt) == 0.0f && b.textNow(iMode) == "Pairs: 1<>2", "a program change sets the program's (factory: 0, Pairs)");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(4); r.run(B);
            auto rc = r.chunk();
            Inst x; x.set(iAmt, 1.0f);
            x.load(rc); x.run(B);
            CHECK(x.get(iAmt) == 0.0f, "1.33 project: Cross FM 0");
        }
    }
    } // !levelsOnly

    // (9) XFM programs: 30 s, finite, unclipped, RMS (10-30 s) within +-1.5 dB of Init Nebula.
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
            if (n.compare(0, 4, "XFM ") != 0) continue;
            bool ok; const double d = rms(p, ok) - init;
            printf("      %3d %-24s %+5.2f dB%s\n", p, n.c_str(), d, ok ? "" : "  (not finite / clipped)");
            all = all && ok && std::fabs(d) <= 1.5;
        }
        CHECK(all, "XFM programs: finite, unclipped, within +-1.5 dB of Init");
    }

    // (10) CPU (desktop, rough): program 0, 8 voices: Cross FM 0 vs 100 % Pairs vs Self.
    if (!levelsOnly)
    {
        double t[3];
        for (int c = 0; c < 3; ++c)
        {
            Inst a; a.prog(0);
            if (c) { a.set(iAmt, 1.0f); a.set(iMode, c == 2 ? 1.0f : 0.0f); }
            for (int nn : {36, 43, 48, 52, 55, 60, 64, 67}) a.midi(0x90, (unsigned char)nn, 110);
            a.run(44100);
            LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
            for (int k = 0; k < 4; ++k) a.run(44100 * 5);
            QueryPerformanceCounter(&t1);
            t[c] = (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
        }
        printf("      CPU 20 s, 8 voices: Cross FM 0 %.3f s, Pairs %.3f s (x%.2f), Self %.3f s (x%.2f)\n",
               t[0], t[1], t[1] / t[0], t[2], t[2] / t[0]);
    }
    return finish();
}
