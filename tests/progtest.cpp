// Nebula 1.39 harness: chord progressions (Chord Prog / Prog Bars / Prog Glide).
//
// Usage: progtest <nebula.dll> [<1.38 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/progtest.cpp
#include <cctype>
#include "nebharness.h"

static int progByName(const char* n)
{
    Inst a;
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == n) return p;
    printf("program %s not found\n", n); std::exit(2);
}

// A plain sine voice: one oscillator, no unison / sub / noise / drift / wow / FX / evolution.
static void sine(Inst& a)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), 0.0f); a.set(P("Osc1 Morph"), 0.0f); a.set(P("Osc2 Level"), 0.0f);
    a.set(P("Unison"), 0.0f); a.set(P("Sub Level"), 0.0f); a.set(P("Noise Level"), 0.0f);
    a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f); a.set(P("Evo Depth"), 0.0f); a.set(P("Ensemble"), 0.0f);
    a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f); a.set(P("Tape Drive"), 0.0f); a.set(P("LFO Depth"), 0.0f);
    a.set(P("Amp Attack"), 0.0f); a.set(P("Cutoff"), 1.0f);
}

// Strongest of the candidate frequencies at [t0, t0 + 0.19 s).
static double pitchAt(const std::vector<float>& L, const std::vector<float>& R, double t0, std::initializer_list<double> cand)
{
    double best = -1e9, f = 0;
    for (double hz : cand) { const double p = tone(L, R, (size_t)(t0 * 44100), 8192, hz); if (p > best) { best = p; f = hz; } }
    return f;
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "progtest <nebula.dll> [<1.38 reference dll> | -] [levels]");
    const bool levels = argc > 3 && !std::strcmp(argv[3], "levels");
    const int iPat = P("Chord Prog"), iBars = P("Prog Bars"), iGl = P("Prog Glide");
    const double C4 = 261.63, F4 = 349.23, G3 = 196.00, Ab3 = 207.65, A3 = 220.0, Eb4 = 311.13, Bb3 = 233.08, D4 = 293.66;

    // (1) Parameters.
    {
        CHECK(iPat == P("Mac4 Amt C") + 1 && iBars == iPat + 1 && iGl == iPat + 2, "Chord Prog / Prog Bars / Prog Glide appended after Mac4 Amt C");
        Inst a;
        auto bare = [](const std::string& t) { const size_t s = t.find(' '); return (!t.empty() && std::isalpha((unsigned char)t[0]) && s != std::string::npos && s + 1 < t.size() && (std::isdigit((unsigned char)t[s + 1]) || t[s + 1] == '+' || t[s + 1] == '-')) ? t.substr(s + 1) : t; };   // 1.50: "Warm 2.2 kHz" -> "2.2 kHz"
        CHECK(a.text(iPat) == "Off" && a.text(iBars) == "2 bars" && bare(a.text(iGl)) == "1.5 s", "defaults Off, 2 bars, 1.5 s");
        a.set(iPat, chN(5, 9));
        CHECK(a.text(iPat) == "i-VI-III-VII", "pattern names");
    }

    // (2) 1.38 reference: Off bit-identical (with Prog Bars / Glide moved).
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 21, 75, 133})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.set(iBars, 1.0f); a.set(iGl, 0.0f);
                a.playing = r.playing = play != 0;
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 5, L0, R0); r.render(44100 * 5, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "Chord Prog Off: %d renders x 5 s bit-identical to 1.38", runs);
        CHECK(same, msg);
    }

    // (3) The drone moves through the degrees on the bar (120 BPM, 1 bar = 2 s), playing.
    {
        auto run = [&](int pat, int scale, std::vector<float>& L, std::vector<float>& R)
        {
            Inst a; sine(a);
            a.set(iPat, chN(pat, 9)); a.set(iBars, 0.0f); a.set(iGl, 0.0f);
            a.set(P("Scale"), chN(scale, 6));
            a.playing = true; a.ppq = 0.0;
            a.midi(0x90, 60, 100);
            a.render(44100 * 9, L, R);
        };
        std::vector<float> L, R;
        run(2, 0, L, R);   // I-V, Free = major
        const double p0 = pitchAt(L, R, 1.2, {C4, G3, F4}), p1 = pitchAt(L, R, 2.6, {C4, G3, F4}), p2 = pitchAt(L, R, 4.6, {C4, G3, F4});
        printf("      I-V: bar 1 %.1f Hz, bar 2 %.1f Hz, bar 3 %.1f Hz\n", p0, p1, p2);
        CHECK(p0 == C4 && p1 == G3 && p2 == C4, "I-V: C, then G below (folded), then C again");
        L.clear(); R.clear();
        run(5, 1, L, R);   // i-VI-III-VII in C minor: C, Ab, Eb, Bb
        const std::initializer_list<double> cm = {C4, Ab3, Eb4, Bb3, A3, D4};
        const double q0 = pitchAt(L, R, 1.2, cm), q1 = pitchAt(L, R, 3.2, cm), q2 = pitchAt(L, R, 5.2, cm), q3 = pitchAt(L, R, 7.2, cm);
        printf("      i-VI-III-VII (C minor): %.1f, %.1f, %.1f, %.1f Hz\n", q0, q1, q2, q3);
        CHECK(q0 == C4 && q1 == Ab3 && q2 == Eb4 && q3 == Bb3, "i-VI-III-VII follows the minor scale (C, Ab, Eb, Bb)");
    }
    // Glide: halfway through Prog Glide the pitch is between the chords; 0 = a step.
    {
        Inst a; sine(a);
        a.set(iPat, chN(1, 9)); a.set(iBars, 0.0f); a.set(iGl, logN(2000.0f, 10.0f, 8000.0f));
        a.playing = true; a.midi(0x90, 60, 100);
        std::vector<float> L, R; a.render(44100 * 4, L, R);
        const double mid = pitchAt(L, R, 2.2, {C4, F4, 300.0, 320.0}), end = pitchAt(L, R, 3.6, {C4, F4, 300.0, 320.0});
        printf("      I-IV with a 2 s glide: 0.2 s after the bar %.0f Hz, 1.6 s after %.0f Hz\n", mid, end);
        CHECK(mid != C4 && mid != F4 && end == F4, "Prog Glide glides to the next chord");
    }
    // Synced: the same bar plays the same chord after a locate; stopped, it runs at the tempo.
    {
        std::vector<float> L[2], R[2];
        for (int k = 0; k < 2; ++k)
        {
            Inst a; sine(a);
            a.set(iPat, chN(3, 9)); a.set(iBars, 0.0f); a.set(iGl, 0.0f);
            a.midi(0x90, 60, 100);
            a.run(44100 * (k ? 5 : 1));          // a different past, stopped
            a.playing = true; a.ppq = 8.0;       // play from bar 3 (IV)
            a.render(44100, L[k], R[k]);
        }
        const double f0 = pitchAt(L[0], R[0], 0.6, {C4, F4, G3, A3}), f1 = pitchAt(L[1], R[1], 0.6, {C4, F4, G3, A3});
        printf("      play from bar 3 of I-vi-IV-V after 1 s / 5 s stopped: %.1f / %.1f Hz\n", f0, f1);
        CHECK(f0 == F4 && f1 == F4, "synced: bar 3 plays IV whatever came before");
    }

    // (4) Block sizes, project, extremes.
    {
        std::vector<float> ref; float md = 0.0f;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(progByName("PRG Pop Drone")); a.set(P("Dream"), 0.0f);
            a.set(iBars, 0.0f); a.playing = true; a.chord();
            std::vector<float> L, R; a.render(44100 * 6, L, R, bs);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); ++i) md = std::max(md, std::fabs(L[i] - ref[i]));
        }
        printf("      blocks 128 / 37 / 512 / random: max difference %.3g\n", md);
        CHECK(md == 0.0f, "blocks 128 / 37 / 512 / random bit-identical (progression playing)");
    }
    {
        Inst a; a.prog(progByName("PRG Minor Saga")); a.run(B);
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(b.text(iPat) == "i-VI-III-VII" && b.text(iBars) == "4 bars" && b.text(iGl) == a.text(iGl), "a project keeps the progression");
    }
    {
        Inst a; a.prog(0); a.set(iPat, chN(8, 9)); a.set(iBars, 0.0f); a.set(iGl, 0.0f);
        a.set(P("Drone Voices"), 1.0f); a.set(P("Voices"), 1.0f); a.set(P("Unison"), 1.0f);
        a.bpm = 300.0; a.playing = true;
        for (int n = 0; n < 8; ++n) a.midi(0x90, (unsigned char)(36 + 7 * n), 127);
        std::vector<float> L, R; a.render(44100 * 60, L, R);
        printf("      60 s Drift at 300 BPM, 1 bar, no glide, 8 notes + chords: peak %.3f\n", peak(L));
        CHECK(finite(L) && peak(L) < 1.0f && peak(R) < 1.0f, "extremes: finite, below 0 dBFS");
    }

    // (5) Programs: the first chord is the one played (level-matched to Init).
    {
        auto lvl = [&](int p) { Inst a; a.prog(p); a.chord(); std::vector<float> L, R; a.render(44100 * 8, L, R); return std::make_pair(eDb(L, R, 44100 * 3, L.size()), finite(L) && peak(L) < 1.0f); };
        const double i0 = lvl(0).first;
        bool ok = true;
        for (const char* pn : {"PRG Init", "PRG Pop Drone", "PRG Minor Saga", "PRG Circle Bells"})
        {
            const int p = progByName(pn);
            auto r = lvl(p);
            const double d = r.first - i0;
            printf("      %3d %-18s %+5.2f dB%s\n", p, pn, d, r.second ? "" : "  (not finite / clipped)");
            ok = ok && r.second && (levels || std::fabs(d) <= 2.0);
        }
        CHECK(ok, "1.39 programs: finite, unclipped, within +-2 dB of Init");
    }
    return finish();
}
