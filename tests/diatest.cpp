// Nebula 1.42 harness: Prog Mode Diatonic (the chord quality follows the scale degree).
//
// Usage: diatest <nebula.dll> [<1.41 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/diatest.cpp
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

static double hz(int midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12.0); }
// Power of both channels apart (a chord tone's L / R pair is detuned: (L + R) / 2 beats).
static double at(const std::vector<float>& L, const std::vector<float>& R, double t, int midi, size_t n = 8192)
{
    const size_t f = (size_t)(t * SR);
    return 10.0 * std::log10(std::pow(10.0, tone(L, L, f, n, hz(midi)) / 10.0) + std::pow(10.0, tone(R, R, f, n, hz(midi)) / 10.0));
}

// Strongest out-of-scale pitch class minus strongest in-scale one (dB, octaves 2-6) at time t.
static double outOfScale(const std::vector<float>& L, const std::vector<float>& R, double t, uint16_t mask, int root)
{
    double in = -1e9, out = -1e9;
    for (int pc = 0; pc < 12; ++pc)
    {
        double e = 0;
        // 32768 points (0.74 s): neighbouring semitones of octave 2 are 1.6 Hz bins apart, not leaking.
        for (int o = 2; o <= 6; ++o) e += std::pow(10.0, at(L, R, t, 12 * (o + 1) + pc, 32768) / 10.0);
        const double d = 10.0 * std::log10(e + 1e-30);
        if ((mask >> (((pc - root) % 12 + 12) % 12)) & 1) in = std::max(in, d); else out = std::max(out, d);
    }
    return out - in;
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "diatest <nebula.dll> [<1.41 reference dll> | -] [levels]");
    const bool levels = argc > 3 && !std::strcmp(argv[3], "levels");
    const int iPat = P("Chord Prog"), iBars = P("Prog Bars"), iGl = P("Prog Glide"), iMode = P("Prog Mode");
    const int iVox = P("Drone Voices"), iScale = P("Scale"), iRoot = P("Root");

    // (1) Parameter.
    {
        // 1.49: CPU Guard follows it (appended); Prog Mode was the last parameter in 1.42-1.48.
        CHECK(iMode == P("3D Depth") + 1, "Prog Mode appended after 3D Depth");
        Inst a;
        CHECK(a.text(iMode) == "Parallel", "default Parallel");
        a.set(iMode, 1.0f);
        CHECK(a.text(iMode) == "Diatonic", "choice Diatonic");
    }

    // (2) 1.41 reference: Parallel bit-identical; Diatonic with Chord Prog Off too; a 1.41 project.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (const char* pn : {"PRG Pop Drone", "PRG Minor Saga", "PRG Circle Bells", "Init Nebula"})
            for (int play = 0; play < 2; ++play)
            {
                const int p = pn[0] == 'I' ? 0 : progByName(pn);
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                if (p == 0) a.set(iMode, 1.0f);   // Diatonic, Chord Prog Off
                a.playing = r.playing = play != 0;
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 6, L0, R0); r.render(44100 * 6, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      %s (%s) differs\n", pn, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "Parallel (and Diatonic with Chord Prog Off): %d renders x 6 s bit-identical to 1.41", runs);
        CHECK(same, msg);
        Inst r(g_ref); r.prog(progByName("PRG Minor Saga")); r.playing = true; r.chord(); r.run(44100);
        auto c = r.chunk();
        Inst a; a.load(c); a.playing = true; a.ppq = r.ppq;
        std::vector<float> L0, R0, L1, R1;
        a.render(44100 * 4, L0, R0); r.render(44100 * 4, L1, R1);
        CHECK(a.text(iMode) == "Parallel", "a 1.41 project loads Prog Mode Parallel");
    }

    // (3) Diatonic chords on a sine: C4 + maj7 tones (C E G B), Scale Free (= major), 1 bar = 2 s.
    auto runC = [&](int pat, int mode, std::vector<float>& L, std::vector<float>& R, int vox = 10, double secs = 7.0)
    {
        Inst a; sine(a);
        a.set(iVox, chN(vox, 13)); a.set(P("Chord Level"), 1.0f);
        a.set(iPat, chN(pat, 9)); a.set(iBars, 0.0f); a.set(iGl, 0.0f); a.set(iMode, (float)mode);
        a.playing = true; a.ppq = 0.0;
        a.midi(0x90, 60, 100);
        a.render((int)(44100 * secs), L, R);
    };
    {
        std::vector<float> L, R, Lp, Rp;
        runC(6, 1, L, R); runC(6, 0, Lp, Rp);   // ii-V-I
        // ii: D F A C (Dm7). Parallel: D F# A C# (Dmaj7).
        const double dF = at(L, R, 1.0, 65) - at(L, R, 1.0, 66), dC = at(L, R, 1.0, 72) - at(L, R, 1.0, 73);
        const double pF = at(Lp, Rp, 1.0, 66) - at(Lp, Rp, 1.0, 65);
        printf("      ii: Diatonic F4 over F#4 %+.1f dB, C5 over C#5 %+.1f dB; Parallel F#4 over F4 %+.1f dB\n", dF, dC, pF);
        CHECK(dF > 20.0 && dC > 20.0 && pF > 20.0, "ii in Diatonic is minor (D F A C), Parallel stays major (D F# A C#)");
        // V (folded down): G3 B3 D4 F4 (G7). Parallel: G3 B3 D4 F#4.
        const double vF = at(L, R, 3.0, 65) - at(L, R, 3.0, 66), vG = at(L, R, 3.0, 55);
        const double pv = at(Lp, Rp, 3.0, 66) - at(Lp, Rp, 3.0, 65);
        printf("      V: Diatonic F4 over F#4 %+.1f dB (G3 %.1f dB); Parallel F#4 over F4 %+.1f dB\n", vF, vG, pv);
        CHECK(vF > 20.0 && pv > 20.0, "V in Diatonic is a dominant 7th (G B D F)");
        // I again: C E G B.
        const double iE = at(L, R, 5.0, 64) - at(L, R, 5.0, 65);
        CHECK(iE > 20.0, "I returns to C E G B");
    }
    {   // A natural minor, A3 + Minor tones (A C E), i-VI-III-VII: VI = F A C (major), Parallel F Ab C.
        auto run = [&](int mode, std::vector<float>& L, std::vector<float>& R)
        {
            Inst a; sine(a);
            a.set(iVox, chN(7, 13)); a.set(P("Chord Level"), 1.0f); a.set(iScale, chN(1, 6)); a.set(iRoot, chN(9, 12));
            a.set(iPat, chN(5, 9)); a.set(iBars, 0.0f); a.set(iGl, 0.0f); a.set(iMode, (float)mode);
            a.playing = true; a.midi(0x90, 57, 100);
            a.render(44100 * 9, L, R);
        };
        std::vector<float> L, R, Lp, Rp; run(1, L, R); run(0, Lp, Rp);
        const double d = at(L, R, 3.0, 57) - at(L, R, 3.0, 56), p = at(Lp, Rp, 3.0, 56) - at(Lp, Rp, 3.0, 57);
        printf("      VI in A minor: Diatonic A3 over Ab3 %+.1f dB, Parallel Ab3 over A3 %+.1f dB\n", d, p);
        CHECK(d > 20.0 && p > 20.0, "VI in A minor: Diatonic F major (F A C), Parallel F minor");
        double worst = -1e9; for (double t = 1.0; t < 9.0; t += 2.0) worst = std::max(worst, outOfScale(L, R, t, 0x05AD, 9));
        double pw = -1e9; for (double t = 1.0; t < 9.0; t += 2.0) pw = std::max(pw, outOfScale(Lp, Rp, t, 0x05AD, 9));
        printf("      out-of-scale energy over 4 chords: Diatonic %+.1f dB, Parallel %+.1f dB\n", worst, pw);
        CHECK(worst < -30.0 && pw > -10.0, "Diatonic stays in A minor on every chord (Parallel leaves it)");
    }
    // Harmonic Drift: drifted tones move with the chord and stay in the scale (40 s, fast harmony steps).
    {
        Inst a; sine(a);
        a.set(iVox, chN(8, 13)); a.set(P("Chord Level"), 1.0f); a.set(iScale, chN(1, 6)); a.set(iRoot, chN(9, 12));
        a.set(P("Harm Drift"), 1.0f); a.set(P("Stability"), 0.0f); a.set(P("Evo Speed"), 1.0f);
        a.set(iPat, chN(5, 9)); a.set(iBars, 0.0f); a.set(iGl, logN(300.0f, 10.0f, 8000.0f)); a.set(iMode, 1.0f);
        a.playing = true; a.midi(0x90, 57, 100);
        std::vector<float> L, R; a.render(44100 * 40, L, R);
        double worst = -1e9; for (double t = 1.1; t < 39.0; t += 2.0) worst = std::max(worst, outOfScale(L, R, t, 0x05AD, 9));
        printf("      Harm Drift 100 %%, 40 s: strongest out-of-scale pitch class %+.1f dB\n", worst);
        CHECK(worst < -25.0, "Harmonic Drift tones stay in the scale through the progression");
    }
    // Glide: no jumps. With a 2 s glide the largest sample step around the chord changes stays
    // within that of the steady chord; a note played during a chord starts on its moved pitch.
    {
        Inst a; sine(a);
        a.set(iVox, chN(10, 13)); a.set(P("Chord Level"), 1.0f);
        a.set(iPat, chN(3, 9)); a.set(iBars, 0.0f); a.set(iGl, logN(2000.0f, 10.0f, 8000.0f)); a.set(iMode, 1.0f);
        a.playing = true; a.midi(0x90, 60, 100);
        std::vector<float> L, R; a.render(44100 * 8, L, R);
        const float st = maxStep(L, 44100 / 2, 44100 * 19 / 10), mv = maxStep(L, 44100 * 2, 44100 * 8);
        printf("      2 s glide: largest step %.4f while moving, %.4f steady\n", mv, st);
        CHECK(mv < 1.5f * st, "glides between chords without jumps");
        Inst b; sine(b);
        b.set(iPat, chN(6, 9)); b.set(iBars, 0.0f); b.set(iGl, logN(300.0f, 10.0f, 8000.0f)); b.set(iMode, 1.0f);
        b.playing = true; b.midi(0x90, 48, 100); b.run(44100 * 1);   // bar 1 = ii
        b.midi(0x90, 64, 100);                                         // E4 in ii -> F4
        std::vector<float> L2, R2; b.render(44100 / 2, L2, R2);
        const double f = at(L2, R2, 0.05, 65, 4096), e = at(L2, R2, 0.05, 64, 4096), fs = at(L2, R2, 0.05, 66, 4096);
        printf("      E4 played in ii: F4 %+.1f dB over E4, %+.1f dB over F#4 (first 0.1 s)\n", f - e, f - fs);
        CHECK(f - e > 15.0 && f - fs > 15.0, "a new note starts on its moved pitch (E -> F in ii)");
    }
    // Just tuning: the moved note is just to the Root (I-vi: C4 -> A3 at 5/3 = 218.0 Hz, Parallel 220).
    {
        auto run = [&](int mode, std::vector<float>& L, std::vector<float>& R)
        {
            Inst a; sine(a);
            a.set(iVox, 0.0f); a.set(P("Tuning"), chN(1, 3));
            a.set(iPat, chN(3, 9)); a.set(iBars, 0.0f); a.set(iGl, 0.0f); a.set(iMode, (float)mode);
            a.playing = true; a.midi(0x90, 60, 100);
            a.render(44100 * 4, L, R);
        };
        std::vector<float> L, R, Lp, Rp; run(1, L, R); run(0, Lp, Rp);
        const double jt = 261.6256 / 2.0 * 5.0 / 3.0;
        const double d = tone(L, R, 44100 * 23 / 10, 32768, jt) - tone(L, R, 44100 * 23 / 10, 32768, 220.0);
        const double p = tone(Lp, Rp, 44100 * 23 / 10, 32768, 220.0) - tone(Lp, Rp, 44100 * 23 / 10, 32768, jt);
        printf("      Just, vi: Diatonic 218.0 Hz over 220 Hz %+.2f dB, Parallel 220 over 218.0 %+.2f dB\n", d, p);
        CHECK(d > 0.5 && p > 0.5, "Just: the moved note is just to the Root");
    }

    // (4) Block sizes, project, extremes.
    {
        std::vector<float> ref; float md = 0.0f;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(progByName("PRG Diatonic Keys")); a.set(P("Dream"), 0.0f);
            a.set(iBars, 0.0f); a.set(P("Harm Drift"), 0.5f); a.playing = true; a.chord();
            std::vector<float> L, R; a.render(44100 * 9, L, R, bs);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); ++i) md = std::max(md, std::fabs(L[i] - ref[i]));
        }
        printf("      blocks 128 / 37 / 512 / random: max difference %.3g\n", md);
        CHECK(md == 0.0f, "blocks 128 / 37 / 512 / random bit-identical (Diatonic playing)");
    }
    {
        Inst a; a.prog(progByName("PRG Diatonic Minor")); a.run(B);
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(b.text(iMode) == "Diatonic" && b.text(iPat) == "i-VI-III-VII", "a project keeps Prog Mode");
        Inst d; d.prog(progByName("PRG Diatonic Minor")); d.prog(progByName("PRG Pop Drone"));
        CHECK(d.text(iMode) == "Parallel", "a program sets Prog Mode (1.39 programs: Parallel)");
    }
    {
        Inst a; a.prog(0); a.set(iPat, chN(8, 9)); a.set(iBars, 0.0f); a.set(iGl, 0.0f); a.set(iMode, 1.0f);
        a.set(iVox, chN(9, 13)); a.set(P("Harm Drift"), 1.0f); a.set(P("Tuning"), 1.0f);
        a.set(P("Voices"), 1.0f); a.set(P("Unison"), 1.0f);
        a.bpm = 300.0; a.playing = true;
        for (int n = 0; n < 8; ++n) a.midi(0x90, (unsigned char)(36 + 7 * n), 127);
        std::vector<float> L, R; a.render(44100 * 60, L, R);
        printf("      60 s Drift at 300 BPM, Diatonic, min9 + Harm Drift 100 %%, Just, 8 notes: peak %.3f\n", peak(L));
        CHECK(finite(L) && peak(L) < 1.0f && peak(R) < 1.0f, "extremes: finite, below 0 dBFS");
    }

    // (5) Programs level-matched to Init; CPU Diatonic vs Parallel.
    {
        // 1.46: 10-30 s, like graintest / stringtest's level table (a progression moves the level from bar to bar).
        auto lvl = [&](int p) { Inst a; a.prog(p); a.chord(); std::vector<float> L, R; a.render(44100 * 30, L, R); return std::make_pair(eDb(L, R, 44100 * 10, L.size()), finite(L) && peak(L) < 1.0f); };
        const double i0 = lvl(0).first;
        bool ok = true;
        for (const char* pn : {"PRG Diatonic Keys", "PRG Diatonic Minor", "PRG Diatonic Circle"})
        {
            const int p = progByName(pn);
            auto r = lvl(p);
            const double d = r.first - i0;
            printf("      %3d %-20s %+5.2f dB%s\n", p, pn, d, r.second ? "" : "  (not finite / clipped)");
            ok = ok && r.second && (levels || std::fabs(d) <= 2.0);
        }
        CHECK(ok, "1.42 programs: finite, unclipped, within +-2 dB of Init");
    }
    if (!levels)
    {
        struct Arg { int mode; };
        auto cpu = [&](int mode)
        {
            double best = 1e9;
            for (int k = 0; k < 3; ++k)
            {
                Arg g{mode};
                best = std::min(best, secondsOf([](void* p)
                {
                    Inst a; a.prog(progByName("PRG Diatonic Keys")); a.set(P("Prog Mode"), (float)((Arg*)p)->mode);
                    a.set(P("Prog Bars"), 0.0f); a.playing = true; a.chord(); a.run(44100 * 10);
                }, &g));
            }
            return best;
        };
        const double par = cpu(0), dia = cpu(1);
        printf("      CPU 10 s PRG Diatonic Keys: Parallel %.3f s, Diatonic %.3f s (x%.3f)\n", par, dia, dia / par);
        CHECK(dia / par < 1.05, "Diatonic costs about the same as Parallel");
    }
    return finish();
}
