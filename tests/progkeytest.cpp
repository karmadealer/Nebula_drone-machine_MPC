// Nebula 1.56 harness: a Parallel chord progression moves the Constellation stars, Water's tuned
// events and the sympathetic Strings with the drone (Diatonic / Off: as in 1.55).
//
// Usage: progkeytest <nebula.dll> [<1.55 reference dll> | -]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/progkeytest.cpp
//
// Scale Free, Root C, I-IV, Prog Bars 1 (= 2 s at 120 BPM): bar 1 = I (C), bar 2 = IV (+5 st, F).
#include "nebharness.h"

static int progByName(const char* n)
{
    Inst a;
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == n) return p;
    printf("program %s not found\n", n); std::exit(2);
}

// A plain sine voice (as diatest): one oscillator, no unison / sub / drift / wow / FX / evolution.
static void sine(Inst& a, float noise = 0.0f)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), 0.0f); a.set(P("Osc1 Morph"), 0.0f); a.set(P("Osc2 Level"), 0.0f);
    a.set(P("Unison"), 0.0f); a.set(P("Sub Level"), 0.0f); a.set(P("Noise Level"), noise);
    a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f); a.set(P("Evo Depth"), 0.0f); a.set(P("Ensemble"), 0.0f);
    a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f); a.set(P("Tape Drive"), 0.0f); a.set(P("LFO Depth"), 0.0f);
    a.set(P("Amp Attack"), 0.0f); a.set(P("Cutoff"), 1.0f); a.set(P("Drone Voices"), 0.0f);
}

static double hz(int midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12.0); }
// Energy (dB) of one pitch class over octaves lo..hi (MIDI octave numbering, C4 = 60), 0.74 s at t.
static double pcDb(const std::vector<float>& L, const std::vector<float>& R, double t, int pc, int lo, int hi)
{
    double e = 0;
    for (int o = lo; o <= hi; ++o) e += std::pow(10.0, tone(L, R, (size_t)(t * SR), 32768, hz(12 * (o + 1) + pc)) / 10.0);
    return 10.0 * std::log10(e + 1e-30);
}

struct Layers { bool stars = false, water = false, strings = false; };
static void layers(Inst& a, Layers l)
{
    if (l.stars)
    {
        a.set(P("CONSTELL"), 1.0f); a.set(P("Star Level"), 1.0f); a.set(P("Star Density"), 1.0f);
        a.set(P("Star Sync"), 0.0f); a.set(P("Star Rate"), 0.0f); a.set(P("Star Notes"), 1.0f);
        a.set(P("Star Length"), logN(0.6f, 0.2f, 12.0f)); a.set(P("Star Oct"), chN(3, 5));   // C5 .. C7
    }
    if (l.water)
    {
        a.set(P("WATER"), 1.0f); a.set(P("Water Level"), 1.0f); a.set(P("Water Scene"), 0.0f);
        a.set(P("Drop Source"), 0.0f); a.set(P("Drop Density"), 1.0f); a.set(P("Drop Notes"), 1.0f);
        a.set(P("Bed"), 0.0f);
    }
    if (l.strings) { a.set(P("Str Mix"), 1.0f); a.set(P("Str Decay"), logN(4.0f, 1.0f, 30.0f)); a.set(P("Str Detune"), 0.0f); }
}

// Sine C4, I-IV Parallel (or the given mode), Prog Glide glideMs, 6 s playing.
static void runProg(MainFn fn, Layers l, int mode, float glideMs, std::vector<float>& L, std::vector<float>& R,
                    float noise = 0.0f, int pat = 1, int bs = B)
{
    Inst a(fn); sine(a, noise); layers(a, l);
    a.set(P("Chord Prog"), chN(pat, 9)); a.set(P("Prog Bars"), 0.0f);
    a.set(P("Prog Glide"), logN(glideMs, 10.0f, 8000.0f)); a.set(P("Prog Mode"), (float)mode);
    a.playing = true; a.ppq = 0.0;
    a.midi(0x90, 60, 100);
    a.render(44100 * 6, L, R, bs);
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "progkeytest <nebula.dll> [<1.55 reference dll> | -]");
    const int C = 0, F = 5;

    // (1) Stars (Star Notes Chord: the drone's pitch class; C5..C7, above the C4 / F4 drone).
    {
        std::vector<float> L, R; runProg(nullptr, {true, false, false}, 0, 10.0f, L, R);
        const double i = pcDb(L, R, 1.2, C, 5, 6) - pcDb(L, R, 1.2, F, 5, 6);
        const double iv = pcDb(L, R, 3.2, F, 5, 6) - pcDb(L, R, 3.2, C, 5, 6);
        const double back = pcDb(L, R, 5.2, C, 5, 6) - pcDb(L, R, 5.2, F, 5, 6);
        printf("      stars: I C over F %+.1f dB, IV F over C %+.1f dB, I again C over F %+.1f dB\n", i, iv, back);
        CHECK(i > 15.0 && iv > 15.0 && back > 15.0, "Parallel: the stars move to the chord (C -> F -> C)");
        if (g_ref)
        {
            std::vector<float> Lr, Rr; runProg(g_ref, {true, false, false}, 0, 10.0f, Lr, Rr);
            const double r = pcDb(Lr, Rr, 3.2, C, 5, 6) - pcDb(Lr, Rr, 3.2, F, 5, 6);
            printf("      stars in 1.55: IV C over F %+.1f dB (stayed in the key)\n", r);
            CHECK(r > 15.0, "1.55 reference: the stars stayed on C (the change is real)");
        }
        // Ringing stars glide with the drone (a 1.5 s Prog Glide): no step larger than in the steady chord.
        std::vector<float> Lg, Rg; runProg(nullptr, {true, false, false}, 0, 1500.0f, Lg, Rg);
        const float st = maxStep(Lg, 44100 / 2, 44100 * 19 / 10), mv = maxStep(Lg, 44100 * 2, 44100 * 4);
        printf("      stars, 1.5 s glide: largest step %.4f while moving, %.4f steady\n", mv, st);
        CHECK(mv < 1.5f * st && finite(Lg), "stars glide with the chord (no jumps)");
    }

    // (2) Water (Drops, Drop Notes Chord): new tuned drops take the chord. Octaves 5-7 (the drone is F4 / C4).
    {
        std::vector<float> L, R; runProg(nullptr, {false, true, false}, 0, 10.0f, L, R);
        const double i = pcDb(L, R, 1.2, C, 5, 7) - pcDb(L, R, 1.2, F, 5, 7);
        const double iv = pcDb(L, R, 3.2, F, 5, 7) - pcDb(L, R, 3.2, C, 5, 7);
        printf("      water: I C over F %+.1f dB, IV F over C %+.1f dB\n", i, iv);
        CHECK(i > 10.0 && iv > 10.0, "Parallel: Water's tuned drops move to the chord");
        if (g_ref)
        {
            std::vector<float> Lr, Rr; runProg(g_ref, {false, true, false}, 0, 10.0f, Lr, Rr);
            const double r = pcDb(Lr, Rr, 3.2, C, 5, 7) - pcDb(Lr, Rr, 3.2, F, 5, 7);
            printf("      water in 1.55: IV C over F %+.1f dB\n", r);
            CHECK(r > 10.0, "1.55 reference: the drops stayed on C");
        }
    }

    // (3) Strings (Str Range 2 Oct on C3, excited by a little Noise and the drone). Their part of the output =
    // the render with Str Mix 100 % against the same render with Str Mix 0 (the noise is deterministic).
    // In I the C4 / D4 strings ring hard; in IV (+5 st) they have glided to F4 / G4 and the C3 string to F3.
    {
        auto strDb = [](MainFn fn, int midi, double t)
        {
            std::vector<float> L, R, L0, R0;
            runProg(fn, {false, false, true}, 0, 400.0f, L, R, 0.1f); runProg(fn, {}, 0, 400.0f, L0, R0, 0.1f);
            return tone(L, R, (size_t)(t * SR), 32768, hz(midi)) - tone(L0, R0, (size_t)(t * SR), 32768, hz(midi));
        };
        const double c4 = strDb(nullptr, 60, 3.2), d4 = strDb(nullptr, 62, 3.2), f3 = strDb(nullptr, 53, 3.2);
        printf("      strings in IV: C4 %+.1f dB, D4 %+.1f dB, F3 %+.1f dB over the dry render\n", c4, d4, f3);
        CHECK(c4 < 10.0 && d4 < 10.0 && f3 > 12.0, "Parallel: the strings retune to the chord (C4 / D4 left, F3 rings)");
        if (g_ref)
        {
            const double rc = strDb(g_ref, 60, 3.2), rd = strDb(g_ref, 62, 3.2);
            printf("      strings in 1.55, IV: C4 %+.1f dB, D4 %+.1f dB (still in C)\n", rc, rd);
            CHECK(rc > 40.0 && rd > 30.0, "1.55 reference: the strings stayed in C");
        }
        // Retune by gliding, not restarting: with a 1.5 s glide no step beyond those of the steady chords
        // (the IV sine is higher, so its steps are larger) and no dropout of the level.
        std::vector<float> Lg, Rg; runProg(nullptr, {false, false, true}, 0, 1500.0f, Lg, Rg);
        const float st = std::max(maxStep(Lg, 44100 / 2, 44100 * 19 / 10), maxStep(Lg, 44100 * 37 / 10, 44100 * 399 / 100));
        const float mv = maxStep(Lg, 44100 * 2, 44100 * 37 / 10);
        const double eSteady = eDb(Lg, Rg, 44100 * 1, 44100 * 2), eMove = eDb(Lg, Rg, 44100 * 2, 44100 * 3);
        printf("      strings, 1.5 s glide: largest step %.4f moving / %.4f steady, level %+.2f dB while moving\n", mv, st, eMove - eSteady);
        CHECK(mv <= 1.05f * st && std::fabs(eMove - eSteady) < 1.5, "strings glide to the chord (no restart, no click)");
    }

    // (4) Diatonic, Off and Parallel without the layers: bit-identical to 1.55.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        auto cmp = [&](const char* what, Layers l, int mode, int pat)
        {
            std::vector<float> L0, R0, L1, R1;
            runProg(nullptr, l, mode, 300.0f, L0, R0, 0.2f, pat); runProg(g_ref, l, mode, 300.0f, L1, R1, 0.2f, pat);
            if (L0 != L1 || R0 != R1) { same = false; printf("      %s differs\n", what); }
            ++runs;
        };
        const Layers all{true, true, true};
        cmp("Diatonic I-IV + stars / water / strings", all, 1, 1);
        cmp("Diatonic ii-V-I + stars / water / strings", all, 1, 6);
        cmp("Chord Prog Off + stars / water / strings", all, 0, 0);
        cmp("Parallel I-vi-IV-V, no layers", Layers{}, 0, 3);
        for (const char* pn : {"PRG Pop Drone", "PRG Minor Saga", "PRG Circle Bells", "PRG Diatonic Keys"})
        {
            Inst a, r(g_ref);
            a.prog(progByName(pn)); r.prog(progByName(pn));
            a.playing = r.playing = true; a.chord(); r.chord();
            std::vector<float> L0, R0, L1, R1; a.render(44100 * 6, L0, R0); r.render(44100 * 6, L1, R1);
            if (L0 != L1 || R0 != R1) { same = false; printf("      %s differs\n", pn); }
            ++runs;
        }
        char msg[160]; std::snprintf(msg, sizeof msg, "Diatonic / Off / no layers / the PRG programs: %d renders x 6 s bit-identical to 1.55", runs);
        CHECK(same, msg);
    }

    // (5) Block sizes: Parallel with every layer, 128 / 37 / 512 / random bit-identical.
    {
        std::vector<float> ref; float md = 0.0f;
        for (int bs : {128, 37, 512, -1})
        {
            std::vector<float> L, R; runProg(nullptr, {true, true, true}, 0, 800.0f, L, R, 0.2f, 3, bs);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); ++i) md = std::max(md, std::fabs(L[i] - ref[i]));
        }
        printf("      blocks 128 / 37 / 512 / random: max difference %.3g\n", md);
        CHECK(md == 0.0f, "blocks 128 / 37 / 512 / random bit-identical (Parallel, every layer)");
    }
    return finish();
}
