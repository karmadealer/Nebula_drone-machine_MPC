// 1.33 harness: subharmonics (Sub1 / Sub2 Div and Level) and polyrhythms (Pulse Poly, Strum Poly).
// Drives nebula.dll through the VST2 ABI with a host transport (nebharness.h).
// Usage: subtest <nebula.dll> [<1.32 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/subtest.cpp -o <tmp>/subtest.exe
#include "nebharness.h"

static int i1Div, i1Lvl, i2Div, i2Lvl, iPP, iSP;

// One sine voice through an open filter, no FX, no movement; Osc 2 at unison pitch but silent.
static void sine(Inst& a)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), 0.0f); a.set(P("Osc2 Wave"), 0.0f); a.set(P("Osc2 Level"), 0.0f);
    a.set(P("Osc2 Semi"), 0.5f); a.set(P("Osc2 Fine"), 0.5f); a.set(P("Sub Level"), 0.0f);
    a.set(P("Noise Level"), 0.0f); a.set(P("Unison"), 0.0f); a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f);
    a.set(P("Ensemble"), 0.0f); a.set(P("Tape Drive"), 0.0f); a.set(P("LFO Depth"), 0.0f);
    a.set(P("Evo Depth"), 0.0f); a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f); a.set(P("Air"), 0.0f);
    a.set(P("Amp Attack"), 0.0f); a.set(P("Cutoff"), 1.0f); a.set(P("Drone Voices"), 0.0f); a.set(P("Low Cut"), 0.0f);
}

// Rising crossings of the 5 ms RMS envelope through the middle of its range (dB) in [from, to).
static int openings(const std::vector<float>& L, const std::vector<float>& R, size_t from, size_t to)
{
    std::vector<double> env;
    for (size_t i = from; i + 220 <= to; i += 220) env.push_back(eDb(L, R, i, i + 220));
    double lo = 1e9, hi = -1e9;
    for (double e : env) { lo = std::min(lo, e); hi = std::max(hi, e); }
    const double mid = 0.5 * (lo + hi);
    int c = 0; bool above = env.empty() ? false : env[0] > mid;
    for (double e : env) { const bool a = e > mid; if (a && !above) ++c; above = a; }
    return c;
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "subtest <nebula.dll> [<1.32 dll> | -] [levels]");
    const bool levelsOnly = argc > 3 && !std::strcmp(argv[3], "levels");
    i1Div = P("Sub1 Div"); i1Lvl = P("Sub1 Level"); i2Div = P("Sub2 Div"); i2Lvl = P("Sub2 Level");
    iPP = P("Pulse Poly"); iSP = P("Strum Poly");
    const int iSM = P("Shim Mode");
    auto divN = [](int d) { return chN(d - 2, 15); };
    auto polyN = [](int k) { return chN(k, 9); };

    if (!levelsOnly)
    {
    // (1) Layout, defaults, texts.
    {
        Inst a;
        CHECK(i1Div == iSM + 1 && i1Lvl == iSM + 2 && i2Div == iSM + 3 && i2Lvl == iSM + 4 && iPP == iSM + 5 && iSP == iSM + 6,
              "Sub1 Div / Sub1 Level / Sub2 Div / Sub2 Level / Pulse Poly / Strum Poly appended after Shim Mode");
        const std::string t[6] = {a.text(i1Div), a.text(i1Lvl), a.text(i2Div), a.text(i2Lvl), a.text(iPP), a.text(iSP)};
        printf("      defaults: %s | %s | %s | %s | %s | %s\n", t[0].c_str(), t[1].c_str(), t[2].c_str(), t[3].c_str(), t[4].c_str(), t[5].c_str());
        CHECK(t[0] == "1/3" && t[1] == "Off" && t[2] == "1/4" && t[3] == "Off" && t[4] == "1:1" && t[5] == "1:1",
              "defaults 1/3 Off, 1/4 Off, 1:1, 1:1");
        a.set(i1Div, divN(16)); a.set(iPP, polyN(5));
        CHECK(a.text(i1Div) == "1/16" && a.text(iPP) == "7:4", "value texts 1/16, 7:4");
    }

    // (2) Defaults = 1.32 bit for bit: programs incl. Pulse / Strum ones, stopped / playing, the
    //     divisions moved while the levels are 0, Poly moved on programs without Pulse / Strum.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 14, 44, 68, 72, 75, 80, 90, 97, 105})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.playing = r.playing = play != 0; a.ppq = r.ppq = 0.3; a.bpm = r.bpm = 111.0;
                a.set(i1Div, divN(7)); a.set(i2Div, divN(11));
                if (p == 0 || p == 14) { a.set(iPP, polyN(2)); a.set(iSP, polyN(4)); }
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 3, L0, R0); r.render(44100 * 3, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "levels 0 / Poly 1:1: %d renders x 3 s bit-identical to 1.32", runs);
        CHECK(same, msg);
    }
    else printf("SKIP  1.32 comparison (no reference DLL)\n");

    // (3) Pitch: a sine A5 (880 Hz): Sub1 at / d has its line at 880 / d (>= 25 dB above the same
    //     frequency without it, and above 880 / (d +- 1)); Sub2 follows Osc 2 (Semi 0: 880 Hz too).
    {
        bool ok = true;
        for (int d : {2, 3, 5, 7, 11, 16})
            for (int s = 0; s < 2; ++s)
            {
                Inst a, b; sine(a); sine(b);
                a.set(s ? i2Div : i1Div, divN(d)); a.set(s ? i2Lvl : i1Lvl, 1.0f);
                a.midi(0x90, 81, 110); b.midi(0x90, 81, 110);
                std::vector<float> L, R, BL, BR; a.render(44100 * 2, L, R); b.render(44100 * 2, BL, BR);
                const double f = 880.0 / d;
                const double e = tone(L, R, 44100, 32768, f), e0 = tone(BL, BR, 44100, 32768, f);
                const double nb = std::max(tone(L, R, 44100, 32768, 880.0 / (d + 1)), d > 2 ? tone(L, R, 44100, 32768, 880.0 / (d - 1)) : -300.0);
                if (!(e >= e0 + 25 && e >= nb + 15)) { ok = false; printf("      Sub%d / %d: %.1f Hz %.1f dB (without %.1f, neighbours %.1f)\n", s + 1, d, f, e, e0, nb); }
            }
        CHECK(ok, "subharmonics at Osc 1 / d and Osc 2 / d (d = 2, 3, 5, 7, 11, 16)");
    }

    // (4) Shape: Osc 1 Saw -> Sub1 is a saw (2nd harmonic of the sub within 3..9 dB under its
    //     fundamental); Sine -> sine (2nd harmonic >= 30 dB down).
    {
        double h[2];
        for (int w = 0; w < 2; ++w)
        {
            Inst a; sine(a); a.set(P("Osc1 Wave"), w ? chN(2, 4) : 0.0f); a.set(P("Osc1 Level"), 0.0f);
            a.set(i1Div, divN(4)); a.set(i1Lvl, 1.0f);
            a.midi(0x90, 81, 110);
            std::vector<float> L, R; a.render(44100 * 2, L, R);
            h[w] = tone(L, R, 44100, 32768, 220.0) - tone(L, R, 44100, 32768, 440.0);
        }
        printf("      sub fundamental over its 2nd harmonic: Sine %.1f dB, Saw %.1f dB\n", h[0], h[1]);
        CHECK(h[0] >= 30 && h[1] >= 3 && h[1] <= 9, "a subharmonic takes its oscillator's shape");
    }

    // (5) No click: Sub1 Level 0 -> 100 -> 0 and Div steps while a chord plays (saw): largest step
    //     <= 1.2 x the steady render's.
    {
        auto steady = [&](int d) {
            Inst a; a.prog(0); a.set(i1Div, divN(d)); a.set(i1Lvl, 1.0f); a.set(i2Lvl, 0.6f);
            a.chord(); std::vector<float> L, R; a.render(44100 * 3, L, R);
            return std::max(maxStep(L, 44100, L.size()), maxStep(R, 44100, R.size()));
        };
        const float ref = std::max(steady(3), std::max(steady(5), steady(9)));
        Inst a; a.prog(0); a.chord();
        std::vector<float> L, R; a.render(44100 * 2, L, R);
        float st = 0;
        auto ev = [&](int idx, float v) { const size_t at = L.size(); a.set(idx, v); a.render(22050, L, R);
                                          st = std::max(st, std::max(maxStep(L, at - 1, at + 4096), maxStep(R, at - 1, at + 4096))); };
        ev(i1Lvl, 1.0f); ev(i2Lvl, 0.6f); ev(i1Div, divN(5)); ev(i1Div, divN(9)); ev(i1Lvl, 0.0f); ev(i2Lvl, 0.0f);
        printf("      largest step at the changes %.4f, steady %.4f\n", st, ref);
        CHECK(st <= ref * 1.2f, "no click at Sub Level / Div changes");
    }

    // (6) Pulse Poly: Gate, 1/4 at 120 BPM while playing, 8 s (16 beats): 1:1 -> 16 openings,
    //     3:2 -> 24, 5:4 -> 20, 2:3 -> 10 (+-1); the first opening on the bar's first beat (ppq 0).
    {
        bool ok = true;
        const int ks[4] = {0, 1, 3, 6}; const int expect[4] = {16, 24, 20, 10};
        for (int k = 0; k < 4; ++k)
        {
            Inst a; sine(a); a.set(P("Pulse"), 1.0f); a.set(P("Pulse Div"), chN(10, 17)); a.set(P("Pulse Shape"), chN(1, 4));
            a.set(iPP, polyN(ks[k])); a.playing = true; a.ppq = 0.0; a.bpm = 120.0;
            a.midi(0x90, 69, 110);
            std::vector<float> L, R; a.render(44100 * 8, L, R);
            const int c = openings(L, R, 0, L.size());
            printf("      Pulse Poly %s: %d openings in 16 beats (expected %d)\n", a.textNow(iPP).c_str(), c, expect[k]);
            ok = ok && std::abs(c - expect[k]) <= 1;
        }
        CHECK(ok, "Pulse Poly: N pulses in the time of M divisions");
    }

    // (7) Strum Poly: maj7 on C3 (chord tones only), Strum 100 %, Ring 50 %, Up, 1/4 at 120 BPM
    //     playing, 8 s: onsets 1:1 -> 16, 4:3 -> 21, 3:4 -> 12 (+-1).
    {
        const int iVox = P("Drone Voices");
        bool ok = true;
        const int ks[3] = {0, 2, 7}; const int expect[3] = {16, 21, 12};
        for (int k = 0; k < 3; ++k)
        {
            Inst a; a.prog(0);
            for (const char* n : {"Rev Mix", "Dly Mix", "Evo Depth", "Harm Drift", "Osc1 Level", "Osc2 Level", "Sub Level", "Noise Level"}) a.set(P(n), 0.0f);
            a.set(P("Scale"), 0.0f); a.set(P("Tuning"), 0.0f); a.set(P("Voicing"), 0.0f); a.set(P("Chord Oct"), 0.5f);
            a.set(iVox, 10.0f / 12.0f); a.set(P("Chord Level"), 1.0f);
            a.set(P("Strum"), 1.0f); a.set(P("Strum Div"), chN(10, 17)); a.set(P("Strum Ring"), linN(50.0f, 10.0f, 800.0f));
            a.set(iSP, polyN(ks[k])); a.playing = true; a.ppq = 0.0; a.bpm = 120.0;
            a.midi(0x90, 48, 100);
            std::vector<float> L, R; a.render(44100 * 8, L, R);
            // Only the strummed chord tones sound (oscillators, sub, noise at 0): one onset per step.
            const int changes = openings(L, R, 0, L.size());
            printf("      Strum Poly %s: %d steps in 16 beats (expected %d)\n", a.textNow(iSP).c_str(), changes, expect[k]);
            ok = ok && std::abs(changes - expect[k]) <= 1;
        }
        CHECK(ok, "Strum Poly: N steps in the time of M divisions");
    }

    // (8) Blocks 128 / 37 / 512 / random bit-identical (subs + Pulse 3:2 + Strum 5:4, playing).
    {
        std::vector<float> ref; bool same = true;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(0); a.set(i1Lvl, 0.7f); a.set(i2Lvl, 0.5f); a.set(i2Div, divN(7));
            a.set(P("Pulse"), 0.6f); a.set(iPP, polyN(1)); a.set(P("Drone Voices"), 10.0f / 12.0f);
            a.set(P("Strum"), 0.8f); a.set(iSP, polyN(3)); a.playing = true; a.ppq = 0.0;
            a.chord(); std::vector<float> L, R; a.render(44100 * 3, L, R, bs);
            L.insert(L.end(), R.begin(), R.end());
            if (ref.empty()) ref = L; else if (L != ref) { same = false; printf("      block %d differs\n", bs); }
        }
        CHECK(same, "blocks 128 / 37 / 512 / random bit-identical");
    }

    // (9) Extremes: 20 s, 8 notes, both subs at / 16 and / 2 at 100 %, saw / square: finite, < 1.0.
    {
        bool ok = true; float worst = 0;
        for (int d : {2, 16})
            for (int w : {2, 3})
            {
                Inst a; a.prog(21); a.set(P("Osc1 Wave"), chN(w, 4)); a.set(P("Osc2 Wave"), chN(w, 4));
                a.set(i1Div, divN(d)); a.set(i2Div, divN(d)); a.set(i1Lvl, 1.0f); a.set(i2Lvl, 1.0f);
                for (int nn : {24, 31, 36, 43, 48, 55, 60, 67}) a.midi(0x90, (unsigned char)nn, 127);
                std::vector<float> L, R; a.render(44100 * 20, L, R);
                const float pk = std::max(peak(L), peak(R)); worst = std::max(worst, pk);
                ok = ok && finite(L) && finite(R) && pk < 1.0f;
            }
        printf("      worst peak %.3f\n", worst);
        CHECK(ok, "extremes: finite and unclipped");
    }

    // (10) State: a project keeps them; a program change sets the program's; a 1.32 project loads off / 1:1.
    {
        Inst a; a.set(i1Lvl, 0.4f); a.set(i1Div, divN(9)); a.set(iPP, polyN(2)); a.set(iSP, polyN(8));
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(std::fabs(b.get(i1Lvl) - 0.4f) < 1e-4f && b.textNow(i1Div) == "1/9" && b.textNow(iPP) == "4:3" && b.textNow(iSP) == "4:5",
              "a project keeps Sub / Poly settings");
        b.prog(3);
        CHECK(b.get(i1Lvl) == 0.0f && b.textNow(iPP) == "1:1" && b.textNow(i1Div) == "1/3", "a program change sets the program's (factory: off, 1:1)");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(4); r.run(B);
            auto rc = r.chunk();
            Inst x; x.set(i1Lvl, 1.0f); x.set(iPP, polyN(3));
            x.load(rc); x.run(B);
            CHECK(x.get(i1Lvl) == 0.0f && x.textNow(iPP) == "1:1", "1.32 project: subharmonics off, 1:1");
        }
    }
    } // !levelsOnly

    // (11) SBH / PLY programs: 30 s (Pulse / Strum free at 120 BPM), finite, unclipped, RMS (10-30 s)
    //      within +-1.5 dB of Init Nebula.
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
            if (n.compare(0, 4, "SBH ") != 0 && n.compare(0, 4, "PLY ") != 0) continue;
            bool ok; const double d = rms(p, ok) - init;
            printf("      %3d %-24s %+5.2f dB%s\n", p, n.c_str(), d, ok ? "" : "  (not finite / clipped)");
            all = all && ok && std::fabs(d) <= 1.5;
        }
        CHECK(all, "SBH / PLY programs: finite, unclipped, within +-1.5 dB of Init");
    }

    // (12) CPU (desktop, rough): program 0, 8 voices: subs off vs both at 100 %.
    if (!levelsOnly)
    {
        double t[2];
        for (int on = 0; on < 2; ++on)
        {
            Inst a; a.prog(0);
            if (on) { a.set(i1Lvl, 1.0f); a.set(i2Lvl, 1.0f); }
            for (int nn : {36, 43, 48, 52, 55, 60, 64, 67}) a.midi(0x90, (unsigned char)nn, 110);
            a.run(44100);
            LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
            for (int k = 0; k < 4; ++k) a.run(44100 * 5);
            QueryPerformanceCounter(&t1);
            t[on] = (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
        }
        printf("      CPU 20 s, 8 voices: subs off %.3f s, both on %.3f s (x%.2f)\n", t[0], t[1], t[1] / t[0]);
    }
    return finish();
}
