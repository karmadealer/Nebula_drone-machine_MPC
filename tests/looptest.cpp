// Nebula 1.40 harness: the looper / resampler (Loop, LOOP REC, Loop Bars, Loop Speed, Loop Rev,
// Loop Level, Loop Grain). 1.43: 16-bit takes up to 64 s (section 4b).
//
// Usage: looptest <nebula.dll> [<1.39 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/looptest.cpp
#include <cctype>
#include "nebharness.h"

static int progByName(const char* n)
{
    Inst a;
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == n) return p;
    printf("program %s not found\n", n); std::exit(2);
}

// A dry sine at 440 Hz (A4), short release, no FX: what the loop recorded is easy to see.
static void dry(Inst& a)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), 0.0f); a.set(P("Osc1 Morph"), 0.0f); a.set(P("Osc2 Level"), 0.0f);
    a.set(P("Unison"), 0.0f); a.set(P("Sub Level"), 0.0f); a.set(P("Noise Level"), 0.0f);
    a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f); a.set(P("Evo Depth"), 0.0f); a.set(P("Ensemble"), 0.0f);
    a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f); a.set(P("Tape Drive"), 0.0f); a.set(P("LFO Depth"), 0.0f);
    a.set(P("Amp Attack"), 0.0f); a.set(P("Amp Release"), 0.0f); a.set(P("Hold Mode"), 0.0f); a.set(P("Cutoff"), 1.0f);
    a.set(P("Loop Bars"), 0.0f);   // 1 bar = 2 s at 120 BPM
}

static double rms(const std::vector<float>& L, double t0, double t1)
{
    double e = 0; size_t n = 0;
    for (size_t i = (size_t)(t0 * 44100); i < (size_t)(t1 * 44100) && i < L.size(); ++i) { e += (double)L[i] * L[i]; ++n; }
    return std::sqrt(e / (double)std::max<size_t>(1, n));
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "looptest <nebula.dll> [<1.39 reference dll> | -] [levels]");
    const bool levels = argc > 3 && !std::strcmp(argv[3], "levels");
    const int iOn = P("Loop"), iRec = P("LOOP REC"), iBars = P("Loop Bars"), iSpd = P("Loop Speed"), iRev = P("Loop Rev"),
              iLvl = P("Loop Level"), iGr = P("Loop Grain");

    // (1) Parameters.
    {
        CHECK(iOn == P("Prog Glide") + 1 && iRec == iOn + 1 && iBars == iOn + 2 && iSpd == iOn + 3 && iRev == iOn + 4
              && iLvl == iOn + 5 && iGr == iOn + 6, "Loop / LOOP REC / Loop Bars / Speed / Rev / Level / Grain appended after Prog Glide");
        Inst a;
        CHECK(a.text(iOn) == "Off" && a.text(iBars) == "4 bars" && a.text(iSpd) == "Normal" /* 1.50: 100 % */ && a.text(iLvl) == "70 %"
              && a.text(iGr) == "0 %", "defaults: Off, 4 bars, 100 %, 70 %, Grain 0 %");
    }

    // (2) 1.39 reference: Loop Off = bit-identical (settings moved, LOOP REC untouched).
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 21, 53, 136})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.set(iSpd, 0.3f); a.set(iRev, 1.0f); a.set(iGr, 0.5f); a.set(iBars, 0.0f);
                a.playing = r.playing = play != 0;
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 5, L0, R0); r.render(44100 * 5, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "Loop Off: %d renders x 5 s bit-identical to 1.39", runs);
        CHECK(same, msg);
    }

    // (3) Loop On with nothing recorded: records 1 bar, then plays it after the notes are gone.
    {
        Inst a; dry(a);
        a.midi(0x90, 69, 100);
        a.set(iOn, 1.0f);
        std::vector<float> L, R;
        a.render(44100 / 10, L, R);
        const std::string st0 = a.textNow(iOn);
        a.render(44100 * 2, L, R);                  // the take (2 s + 10 ms)
        const std::string st1 = a.textNow(iOn);
        a.midi(0x80, 69, 0);
        a.render(44100 * 6, L, R);
        const double live = rms(L, 0.5, 1.5), after = rms(L, 4.0, 8.0);
        printf("      status %s -> %s; level while played %.4f, loop alone (2-6 s after note-off) %.4f\n", st0.c_str(), st1.c_str(), live, after);
        CHECK(st0 == "Rec" && st1 == "Play", "Loop On records first (Rec), then plays (Play)");
        CHECK(after > 0.5 * live * 0.7 && after < 1.2 * live, "the take plays at Loop Level after the notes are gone");
        // Period 2 s: the loop repeats (4-5 s matches 6-7 s), and A4 is still A4.
        double d = 0, e = 0;
        for (size_t i = 44100 * 4; i < 44100 * 5; ++i) { d += std::fabs(L[i] - L[i + 88200]); e += std::fabs(L[i]); }
        printf("      repeat error over 1 s (2 s apart): %.4f of the level\n", d / e);
        CHECK(d / e < 0.02, "the loop repeats every bar");
        const double a4 = tone(L, R, 44100 * 5, 8192, 440.0), a3 = tone(L, R, 44100 * 5, 8192, 220.0);
        CHECK(a4 > a3 + 20.0, "Loop Speed 100 %: the recorded pitch");
        // No click at the seam: steps around the loop start no larger than inside the take.
        const float inside = maxStep(L, 44100 * 4 + 1000, 44100 * 4 + 40000);
        float seam = 0.0f;
        for (int k = 0; k < 3; ++k) { const size_t s = (size_t)(44100 * 2 + 441 + 88200 * k + 44100 / 10); seam = std::max(seam, maxStep(L, s - 2000, s + 2000)); }
        printf("      max step inside the take %.4f, around the seams %.4f\n", inside, seam);
        CHECK(seam < 1.5f * inside + 1e-4f, "a seamless seam (the last 10 ms folded into the start)");
    }
    // Speed 50 %: an octave down and twice as long; Rev: the take backwards.
    {
        Inst a; dry(a);
        a.set(iSpd, logN(50.0f, 25.0f, 200.0f));
        a.midi(0x90, 69, 100); a.set(iOn, 1.0f);
        std::vector<float> L, R; a.render(44100 * 2 + 4410, L, R);
        a.midi(0x80, 69, 0); a.render(44100 * 6, L, R);
        const double a3 = tone(L, R, 44100 * 5, 8192, 220.0), a4 = tone(L, R, 44100 * 5, 8192, 440.0);
        printf("      Speed 50 %%: 220 Hz %.1f dB vs 440 Hz %.1f dB\n", a3, a4);
        CHECK(a3 > a4 + 20.0, "Loop Speed 50 %: an octave down (tape varispeed)");
    }
    {
        // A take with a rising level (attack 1.5 s), played backwards: falls instead.
        Inst a; dry(a); a.set(P("Amp Attack"), logN(1500.0f, 1.0f, 20000.0f)); a.set(iRev, 1.0f);
        a.midi(0x90, 69, 100); a.set(iOn, 1.0f);
        std::vector<float> L, R; a.render(44100 * 2 + 4410, L, R);
        a.midi(0x80, 69, 0); a.render(44100 * 4, L, R);
        // Find the loop's own level curve over one period after the note-off: early vs late half.
        const double t0 = 2.1 + 2.0;   // a whole period after the note-off (the release is gone)
        const double first = rms(L, t0 + 0.1, t0 + 0.7), second = rms(L, t0 + 1.2, t0 + 1.9);
        printf("      Rev: first part of the period %.4f, second part %.4f\n", first, second);
        CHECK(first > second * 1.2, "Loop Rev plays the take backwards (the swell falls)");
    }

    // (4) LOOP REC while the MPC plays: the take starts on the next bar.
    {
        Inst a; dry(a);
        a.run(B);                                   // (a press in the block of a program change is not a press)
        a.playing = true; a.ppq = 0.5;              // half a beat into bar 1: next bar at ppq 4 (1.75 s)
        a.midi(0x90, 69, 100);
        a.set(iRec, 1.0f);
        std::vector<float> L, R;
        a.render(44100, L, R);
        const std::string w = a.textNow(iOn);
        a.render(44100, L, R);                      // 2.0 s: past the bar (1.75 s)
        const std::string r = a.textNow(iRec), s = a.textNow(iOn);
        printf("      LOOP REC at ppq 0.5: after 1 s '%s', after 2 s '%s'\n", w.c_str(), s.c_str());
        CHECK(w == "Wait" && s == "Rec", "LOOP REC waits for the next bar while the MPC plays");
        a.render(44100 * 2, L, R);
        CHECK(a.textNow(iOn) == "Off", "Loop Off: the new take is kept, not played");
        a.set(iOn, 1.0f); a.render(B, L, R);
        CHECK(a.textNow(iOn) == "Play", "Loop On with a take: it plays (no new recording)");
        // A program change keeps the loop and its take.
        a.prog(progByName("LOOP Half Cloud")); a.render(B, L, R);
        CHECK(a.textNow(iOn) == "Play" && a.get(iOn) >= 0.5f, "a program change keeps Loop and the take (its Speed / Level apply)");
        // A project: Loop On comes back, the take does not (no recording starts by itself).
        auto c = a.chunk();
        Inst b; b.load(c); std::vector<float> L2, R2; b.render(44100, L2, R2);
        printf("      project reload: Loop '%s', level %.5f\n", b.textNow(iOn).c_str(), rms(L2, 0.2, 1.0));
        CHECK(b.textNow(iOn) == "On" && rms(L2, 0.2, 1.0) < 1e-6, "a project keeps Loop On but no take (it never records by itself)");
    }
    // Loop Grain feeds the cloud while Loop is On.
    {
        std::vector<float> L[2], R[2];
        for (int k = 0; k < 2; ++k)
        {
            Inst a; a.prog(0); a.set(iBars, 0.0f); a.set(iGr, k ? 0.6f : 0.0f);
            a.chord(); a.set(iOn, 1.0f);
            a.render(44100 * 5, L[k], R[k]);
        }
        double d = 0; for (size_t i = 44100 * 3; i < L[0].size(); ++i) d += std::fabs(L[0][i] - L[1][i]);
        printf("      Loop Grain 60 %% vs 0 %%: mean |diff| %.4f\n", d / (L[0].size() - 44100 * 3));
        CHECK(d / (L[0].size() - 44100 * 3) > 1e-3, "Loop Grain opens the Grain cloud while Loop is On");
    }

    // (4b) 1.43: 16-bit takes, up to 64 s. 16 bars at 60 BPM (64 s, cut to the buffer's 63.99 s):
    // A4 for 40 s then E5; after the note-off the take must play E5 at its 50th second and A4 again a
    // whole take later (a 32 s take could not). The playback equals the live take to 16-bit rounding.
    {
        Inst a; dry(a); a.bpm = 60.0; a.set(iBars, 1.0f); a.set(iLvl, 1.0f);
        std::vector<float> L, R;
        a.midi(0x90, 69, 100); a.set(iOn, 1.0f);
        a.render(44100 * 40, L, R);
        a.midi(0x80, 69, 0); a.midi(0x90, 76, 100);
        a.render(44100 * 24, L, R);                  // 64 s: the take ends here
        a.midi(0x80, 76, 0);
        a.render(44100 * 80, L, R);
        const double take = 64.0 - 0.0101;          // the buffer's longest take
        const double e5 = tone(L, R, (size_t)((take + 50.0) * 44100), 8192, 659.26) - tone(L, R, (size_t)((take + 50.0) * 44100), 8192, 440.0);
        const double a4 = tone(L, R, (size_t)((2 * take + 10.0) * 44100), 8192, 440.0) - tone(L, R, (size_t)((2 * take + 10.0) * 44100), 8192, 659.26);
        printf("      64 s take at 60 BPM: E5 over A4 at take second 50: %+.1f dB; A4 over E5 at second 10 of the next pass: %+.1f dB\n", e5, a4);
        CHECK(e5 > 20.0 && a4 > 20.0, "1.43: a 16-bar take at 60 BPM holds 64 s (1.40: 32 s)");
        // Live (recording, the loop silent) vs the same take position played back (Speed 100 %: whole samples).
        // Played back from the end of the recording (take + 10 ms fold); the exact start is searched
        // over +-300 samples (the take starts on the block / control grid).
        double err = 1e9;
        for (int lag = -300; lag <= 300; ++lag)
        {
            double d = 0, e = 0;
            const size_t off = (size_t)((long)44100 * 64 + lag);
            for (size_t i = 44100 * 10; i < 44100 * 12; ++i) { const double x = L[i]; d += (L[i + off] - x) * (L[i + off] - x); e += x * x; }
            err = std::min(err, 10.0 * std::log10(d / e + 1e-30));
        }
        printf("      playback vs the live take (2 s of A4, best alignment): error %.1f dB below the signal\n", -err);
        CHECK(err < -60.0, "1.43: 16-bit storage is transparent (error > 60 dB down)");
    }

    // (5) Blocks, extremes, CPU.
    {
        std::vector<float> ref; float md = 0.0f;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(progByName("LOOP Half Cloud")); a.set(P("Dream"), 0.0f); a.set(iBars, 0.0f);
            a.chord(); a.set(iOn, 1.0f);
            std::vector<float> L, R; a.render(44100 * 6, L, R, bs);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); ++i) md = std::max(md, std::fabs(L[i] - ref[i]));
        }
        printf("      blocks 128 / 37 / 512 / random: max difference %.3g\n", md);
        CHECK(md == 0.0f, "blocks 128 / 37 / 512 / random bit-identical (record + varispeed playback)");
    }
    {
        Inst a; a.prog(0);
        a.set(iBars, 1.0f); a.set(iSpd, 1.0f); a.set(iLvl, 1.0f); a.set(iGr, 1.0f); a.set(P("Rev Mix"), 1.0f);
        a.set(P("Dly Feedbk"), 1.0f); a.set(P("Dly Mix"), 1.0f);
        for (int n = 0; n < 8; ++n) a.midi(0x90, (unsigned char)(36 + 7 * n), 127);
        a.set(iOn, 1.0f);
        std::vector<float> L, R;
        for (int k = 0; k < 6; ++k) { a.render(44100 * 10, L, R); a.set(iRec, (k & 1) ? 0.0f : 1.0f); a.set(iRev, (k & 1) ? 1.0f : 0.0f); }
        printf("      60 s resampling 2 bars at 200 %% with full delay / reverb / grain, a new take every 10 s: peak %.3f\n", peak(L));
        CHECK(finite(L) && finite(R) && peak(L) < 1.0f && peak(R) < 1.0f, "extremes: finite, below 0 dBFS (takes of takes stay bounded)");
    }
    {
        // 1.51.1: only the 8 s render is timed (not the instance's construction, nor the harness's
        // wall-clock wait while the looper's worker makes the take buffer on first use).
        struct Ctx { MainFn f; bool on; double t; };
        auto job = [](void* p)
        {
            Ctx* c = (Ctx*)p; Inst a(c->f); a.prog(0); a.chord();
            if (c->on) { a.set(P("Loop Bars"), 0.0f); a.set(P("Loop"), 1.0f); }
            c->t = secondsOf([](void* q) { ((Inst*)q)->run(44100 * 8); }, &a);
        };
        Ctx c0{g_main, false, 0.0}, c1{g_main, true, 0.0};
        double t0 = 1e9, t1 = 1e9;
        for (int k = 0; k < 3; ++k) { job(&c0); t0 = std::min(t0, c0.t); job(&c1); t1 = std::min(t1, c1.t); }
        printf("      CPU (8 s render incl. harness): Loop Off %.3f s, recording + playing %.3f s (x%.3f)\n", t0, t1, t1 / t0);
        CHECK(t1 / t0 < 1.15, "the looper costs < 15 % of the plugin while it records and plays");
    }

    // (6) Programs (without a take): level-matched to Init.
    {
        auto lvl = [&](int p) { Inst a; a.prog(p); a.chord(); std::vector<float> L, R; a.render(44100 * 8, L, R); return std::make_pair(eDb(L, R, 44100 * 3, L.size()), finite(L) && peak(L) < 1.0f); };
        const double i0 = lvl(0).first;
        bool ok = true;
        for (const char* pn : {"LOOP Init", "LOOP Half Cloud", "LOOP Reverse Tide"})
        {
            const int p = progByName(pn);
            auto r = lvl(p);
            const double d = r.first - i0;
            printf("      %3d %-18s %+5.2f dB%s\n", p, pn, d, r.second ? "" : "  (not finite / clipped)");
            ok = ok && r.second && (levels || std::fabs(d) <= 2.0);
        }
        CHECK(ok, "1.40 programs: finite, unclipped, within +-2 dB of Init");
    }
    return finish();
}
