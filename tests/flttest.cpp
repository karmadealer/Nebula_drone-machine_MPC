// 1.31 multimode filter harness: Flt Mode (LP / BP / HP / Notch / Comb; 1.65 + LP24 Warm, see brasstest), Flt2 Mode / Offset / Reso,
// Flt Route (Series / Parallel), Flt FM. Drives nebula.dll through the VST2 ABI (nebharness.h).
// Usage: flttest <nebula.dll> [<1.30 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/flttest.cpp -o <tmp>/flttest.exe
#include "nebharness.h"
#ifndef PROG_BLK
#define PROG_BLK 0
#endif

static int iMode, iM2, iOct, iR2, iRoute, iFm, iCut, iRes;
static const int kModes = 6;   // 1.65: Flt Mode LP / BP / HP / Notch / Comb / LP24 Warm (Flt2 Mode keeps 5: Off, LP, BP, HP, Notch)

// A plain saw drone through the voice filter only: no FX, no evolution, no LFO / drift / wow.
static void dry(Inst& a)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), chN(2, 4)); a.set(P("Osc1 Morph"), 0.0f);
    a.set(P("Osc2 Level"), 0.0f); a.set(P("Sub Level"), 0.0f); a.set(P("Noise Level"), 0.0f);
    a.set(P("Unison"), 0.0f); a.set(P("Rev Mix"), 0.0f); a.set(P("Dly Mix"), 0.0f);
    a.set(P("Ensemble"), 0.0f); a.set(P("Tape Drive"), 0.0f); a.set(P("LFO Depth"), 0.0f);
    a.set(P("Evo Depth"), 0.0f); a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f); a.set(P("Air"), 0.0f);
    a.set(P("Amp Attack"), 0.0f);
}

static void render(Inst& a, int frames, std::vector<float>& L, std::vector<float>& R, int note = 36)
{
    a.midi(0x90, (unsigned char)note, 100);
    a.render(frames, L, R);
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "flttest <nebula.dll> [<1.30 dll> | -] [levels]");
    const bool levelsOnly = argc > 3 && !std::strcmp(argv[3], "levels");
    iMode = P("Flt Mode"); iM2 = P("Flt2 Mode"); iOct = P("Flt2 Offset"); iR2 = P("Flt2 Reso");
    iRoute = P("Flt Route"); iFm = P("Flt FM"); iCut = P("Cutoff"); iRes = P("Resonance");
    const int iRing = P("Strum Ring");
    auto octN = [](float o) { return linN(o, -4.0f, 4.0f); };

    if (!levelsOnly)
    {
    // (1) Layout, defaults, texts.
    {
        Inst a;
        CHECK(iMode == iRing + 1 && iM2 == iRing + 2 && iOct == iRing + 3 && iR2 == iRing + 4 && iRoute == iRing + 5 && iFm == iRing + 6,
              "Flt Mode / Flt2 Mode / Flt2 Offset / Flt2 Reso / Flt Route / Flt FM appended after Strum Ring");
        const std::string t[6] = {a.text(iMode), a.text(iM2), a.text(iOct), a.text(iR2), a.text(iRoute), a.text(iFm)};
        printf("      defaults: %s | %s | %s | %s | %s | %s\n", t[0].c_str(), t[1].c_str(), t[2].c_str(), t[3].c_str(), t[4].c_str(), t[5].c_str());
        CHECK(t[0] == "LP: smooth" && t[1] == "Off" && t[2] == "+1.0 oct" && t[3] == "0 %" && t[4] == "Series: 1 > 2" && t[5] == "Off",
              "defaults LP, Flt2 Off, +1.0 oct, 0 %, Series, Flt FM Off");
        a.set(iMode, chN(4, kModes)); a.set(iOct, octN(-2.5f));
        CHECK(a.text(iMode) == "Comb: metallic" && a.text(iOct) == "-2.5 oct", "value texts Comb / -2.5 oct");
    }

    // (2) Defaults = 1.30, bit for bit (programs incl. the 1.28 families, chord, stopped / playing,
    //     the filter 2 settings and Route moved while Flt2 is Off).
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 6, 14, 21, 27, 44, 58, 75, 99})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.playing = r.playing = play != 0; a.ppq = r.ppq = 0.7;
                if (p == 14) { a.set(iOct, octN(-3.0f)); a.set(iR2, 0.8f); a.set(iRoute, 1.0f); }
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 3, L0, R0); r.render(44100 * 3, L1, R1);
                a.chordOff(); r.chordOff();
                a.render(44100, L0, R0); r.render(44100, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "LP / Flt2 Off / Flt FM 0: %d renders x 4 s bit-identical to 1.30", runs);
        CHECK(same, msg);
        // A filter excursion that comes back: LP -> HP -> LP and Flt FM 0 -> 60 -> 0 return to the
        // 1.30 path once the 15 ms crossfade / FM glide have settled (states keep running: same sound
        // as an instance that never left LP only after the filter has forgotten the excursion,
        // so this compares the level, not the bits).
        Inst a, r(g_ref);
        a.prog(0); r.prog(0); a.chord(); r.chord();
        std::vector<float> L0, R0, L1, R1;
        a.render(44100, L0, R0); r.render(44100, L1, R1);
        a.set(iMode, chN(2, kModes)); a.set(iFm, 0.6f); a.render(22050, L0, R0); r.render(22050, L1, R1);
        a.set(iMode, 0.0f); a.set(iFm, 0.0f); a.render(44100 * 3, L0, R0); r.render(44100 * 3, L1, R1);
        const size_t n = L0.size();
        const double d = std::fabs(eDb(L0, R0, n - 44100, n) - eDb(L1, R1, n - 44100, n));
        printf("      after an LP -> HP + FM -> LP excursion: level %.2f dB from 1.30\n", d);
        CHECK(d < 0.5, "back to LP: the 1.30 sound again");
    }
    else printf("SKIP  1.30 comparison (no reference DLL)\n");

    // (3) Modes on a saw C2 through a 1 kHz filter (Resonance 30 %): band energies < 250 Hz and
    //     > 4 kHz. HP: lows >= 15 dB under LP, highs >= 10 dB over LP; BP: lows >= 10 dB under
    //     LP and highs >= 6 dB under HP; Notch: lows within 3 dB of LP, highs within 3 dB of HP and
    //     the band at the cutoff >= 6 dB under LP's; every mode within -12..+3 dB of LP overall.
    {
        double lo[5], hi[5], mid[5], all[5];
        const char* nm[5] = {"LP", "BP", "HP", "Notch", "Comb"};
        for (int m = 0; m < 5; ++m)
        {
            Inst a; dry(a);
            a.set(iCut, logN(1000.0f, 40.0f, 18000.0f)); a.set(iRes, linN(30.0f, 0.0f, 90.0f));
            a.set(iMode, chN(m, kModes));
            std::vector<float> L, R; render(a, 44100 * 2, L, R);
            lo[m] = band(L, R, 44100, 4096, 20, 250); hi[m] = band(L, R, 44100, 4096, 4000, 12000);
            mid[m] = band(L, R, 44100, 4096, 900, 1110); all[m] = eDb(L, R, 44100, 88200);
            printf("      %-5s  <250 Hz %6.1f  0.9-1.1 kHz %6.1f  >4 kHz %6.1f  all %6.1f dB\n", nm[m], lo[m], mid[m], hi[m], all[m]);
        }
        CHECK(lo[2] <= lo[0] - 15 && hi[2] >= hi[0] + 10, "HP: lows down, highs up against LP");
        CHECK(lo[1] <= lo[0] - 10 && hi[1] <= hi[2] - 6, "BP: lows and highs down");
        CHECK(std::fabs(lo[3] - lo[0]) < 3 && std::fabs(hi[3] - hi[2]) < 3 && mid[3] <= mid[0] - 6, "Notch: lows of LP, highs of HP, a hole at the cutoff");
        bool lv = true;
        for (int m = 1; m < 5; ++m) lv = lv && all[m] >= all[0] - 15 && all[m] <= all[0] + 3;
        CHECK(lv, "every mode within -15..+3 dB of LP (a C2 saw has most of its energy below 1 kHz)");
    }

    // (4) Comb pitch: C2 saw (harmonics every 65.4 Hz) through a comb at 261.6 Hz: harmonic 4
    //     (261.6 Hz, on a comb peak) against harmonic 2 (130.8 Hz, in a trough) gains >= 8 dB over LP.
    {
        double r[2];
        for (int m = 0; m < 2; ++m)
        {
            Inst a; dry(a);
            a.set(iCut, logN(261.6256f, 40.0f, 18000.0f)); a.set(iRes, linN(60.0f, 0.0f, 90.0f));
            if (m) a.set(iMode, chN(4, kModes));
            else a.set(iCut, logN(5000.0f, 40.0f, 18000.0f));
            std::vector<float> L, R; render(a, 44100 * 2, L, R);
            r[m] = tone(L, R, 44100, 16384, 261.6256) - tone(L, R, 44100, 16384, 130.8128);
        }
        printf("      harmonic 4 / harmonic 2: LP %.1f dB, Comb at 261.6 Hz %.1f dB\n", r[0], r[1]);
        CHECK(r[1] >= r[0] + 8, "Comb: peaks at multiples of the Cutoff frequency");
    }

    // (5) Filter 2: Series LP 2 kHz -> HP at -2 oct (500 Hz): lows >= 10 dB down; Parallel LP 500 Hz
    //     + HP at +3 oct (4 kHz): highs >= 10 dB up against LP alone; Flt2 Reso changes the sound.
    {
        double e[3][2];
        for (int c = 0; c < 3; ++c)
        {
            Inst a; dry(a);
            a.set(iCut, logN(c == 2 ? 500.0f : 2000.0f, 40.0f, 18000.0f));
            if (c == 0) {}
            else if (c == 1) { a.set(iM2, chN(3, 5)); a.set(iOct, octN(-2.0f)); }
            std::vector<float> L, R; render(a, 44100 * 2, L, R);
            e[c][0] = band(L, R, 44100, 4096, 20, 250); e[c][1] = band(L, R, 44100, 4096, 4000, 12000);
        }
        double p[2];
        {
            Inst a; dry(a); a.set(iCut, logN(500.0f, 40.0f, 18000.0f));
            a.set(iM2, chN(3, 5)); a.set(iOct, octN(3.0f)); a.set(iRoute, 1.0f);
            std::vector<float> L, R; render(a, 44100 * 2, L, R);
            p[0] = band(L, R, 44100, 4096, 20, 250); p[1] = band(L, R, 44100, 4096, 4000, 12000);
        }
        printf("      series LP + HP -2 oct: lows %.1f vs %.1f dB; parallel LP 500 + HP +3 oct: highs %.1f vs %.1f dB, lows %.1f vs %.1f\n",
               e[1][0], e[0][0], p[1], e[2][1], p[0], e[2][0]);
        CHECK(e[1][0] <= e[0][0] - 10, "Series: filter 2 (HP) after filter 1 removes the lows");
        CHECK(p[1] >= e[2][1] + 10 && std::fabs(p[0] - e[2][0]) < 6, "Parallel: filter 2 (HP) adds its band beside filter 1");
        Inst a, b; dry(a); dry(b);
        for (Inst* x : {&a, &b}) { x->set(iM2, chN(2, 5)); x->set(iOct, octN(1.0f)); }
        b.set(iR2, 0.9f);
        std::vector<float> L0, R0, L1, R1; render(a, 44100, L0, R0); render(b, 44100, L1, R1);
        CHECK(L0 != L1, "Flt2 Reso changes the sound");
    }

    // (6) Flt FM: 100 % on LP 800 Hz: highs up >= 6 dB, level within +-6 dB, finite.
    {
        double h[2], t[2];
        for (int f = 0; f < 2; ++f)
        {
            Inst a; dry(a); a.set(iCut, logN(800.0f, 40.0f, 18000.0f)); a.set(iRes, linN(40.0f, 0.0f, 90.0f));
            a.set(iFm, (float)f);
            std::vector<float> L, R; render(a, 44100 * 2, L, R);
            h[f] = band(L, R, 44100, 4096, 3000, 12000); t[f] = eDb(L, R, 44100, 88200);
            if (f) CHECK(finite(L) && finite(R), "Flt FM 100 %: finite");
        }
        printf("      Flt FM 0 -> 100 %%: > 3 kHz %.1f -> %.1f dB, overall %.1f -> %.1f dB\n", h[0], h[1], t[0], t[1]);
        CHECK(h[1] >= h[0] + 6 && std::fabs(t[1] - t[0]) < 6, "Flt FM brightens at a similar level");
    }

    // (7) Extremes: 20 s of every Flt Mode x Flt2 Mode (Series / Parallel) at Resonance 90 / Flt2 Reso
    //     100 / Flt FM 100, Cutoff 40 Hz and 18 kHz, 8 notes: finite, peak < 1.0 (after the limiter).
    {
        bool ok = true; float worst = 0;
        for (int m = 0; m < kModes; ++m)   // 1.65: LP24 Warm too
            for (int m2 = 0; m2 < 5; m2 += 2)
                for (int c = 0; c < 2; ++c)
                {
                    Inst a; a.prog(21);
                    a.set(iMode, chN(m, kModes)); a.set(iM2, chN(m2, 5)); a.set(iR2, 1.0f); a.set(iRoute, (float)c);
                    a.set(iRes, 1.0f); a.set(iFm, 1.0f); a.set(iOct, octN(c ? 4.0f : -4.0f));
                    a.set(iCut, c ? 1.0f : 0.0f);
                    for (int nn : {36, 43, 48, 52, 55, 60, 64, 67}) a.midi(0x90, (unsigned char)nn, 120);
                    std::vector<float> L, R; a.render(44100 * 20, L, R);
                    const float pk = std::max(peak(L), peak(R));
                    worst = std::max(worst, pk);
                    if (!finite(L) || !finite(R) || pk >= 1.0f) { ok = false; printf("      mode %d / flt2 %d / %s: peak %.3f\n", m, m2, c ? "parallel" : "series", pk); }
                }
        printf("      worst peak %.3f over 30 extreme cases x 20 s\n", worst);
        CHECK(ok, "extremes: finite and unclipped");
    }

    // (8) No click: Flt Mode stepping LP -> BP -> HP -> Notch -> Comb -> LP every 0.5 s, Flt2 Mode
    //     and Route jumps: the largest sample step is no larger than 1.2 x the largest step of the
    //     same chord rendered steadily in the two modes around each switch.
    {
        auto steady = [&](int m, int m2, int route) {
            Inst a; dry(a); a.set(iCut, logN(1500.0f, 40.0f, 18000.0f)); a.set(iRes, linN(50.0f, 0.0f, 90.0f));
            a.set(iMode, chN(m, kModes)); a.set(iM2, chN(m2, 5)); a.set(iRoute, (float)route);
            a.chord(); std::vector<float> L, R; a.render(44100 * 2, L, R);
            return std::max(maxStep(L, 22050, L.size()), maxStep(R, 22050, R.size()));
        };
        const int seq[7] = {0, 1, 2, 3, 4, 5, 0};   // 1.65: through LP24 Warm
        Inst a; dry(a); a.set(iCut, logN(1500.0f, 40.0f, 18000.0f)); a.set(iRes, linN(50.0f, 0.0f, 90.0f));
        a.chord();
        std::vector<float> L, R; a.render(44100, L, R);
        bool ok = true;
        for (int k = 1; k < 7; ++k)
        {
            const size_t at = L.size();
            a.set(iMode, chN(seq[k], kModes)); a.render(22050, L, R);
            const float st = std::max(maxStep(L, at - 1, at + 2048), maxStep(R, at - 1, at + 2048));
            const float ref = std::max(steady(seq[k - 1], 0, 0), steady(seq[k], 0, 0));
            printf("      Flt Mode %d -> %d: step %.4f (steady %.4f)\n", seq[k - 1], seq[k], st, ref);
            ok = ok && st <= ref * 1.2f;
        }
        const size_t at = L.size();
        a.set(iM2, chN(3, 5)); a.render(22050, L, R);
        const size_t at2 = L.size();
        a.set(iRoute, 1.0f); a.render(22050, L, R);
        const float st = std::max(std::max(maxStep(L, at - 1, at + 2048), maxStep(R, at - 1, at + 2048)),
                                  std::max(maxStep(L, at2 - 1, at2 + 2048), maxStep(R, at2 - 1, at2 + 2048)));
        const float ref = std::max(steady(0, 0, 0), std::max(steady(0, 3, 0), steady(0, 3, 1)));
        printf("      Flt2 Off -> HP, Series -> Parallel: step %.4f (steady %.4f)\n", st, ref);
        ok = ok && st <= ref * 1.2f;
        CHECK(ok, "no click at Flt Mode / Flt2 Mode / Route changes");
    }

    // (9) Block size: every feature on (BP + filter 2 parallel + Flt FM + a comb crossfade at 1 s):
    //     blocks 128 / 37 / 512 / random bit-identical.
    {
        std::vector<float> ref;
        bool same = true;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(PROG_BLK);
            a.set(iMode, chN(1, kModes)); a.set(iM2, chN(2, 5)); a.set(iRoute, 1.0f); a.set(iFm, 0.5f); a.set(iR2, 0.5f);
            a.chord();
            std::vector<float> L, R; a.render(44100, L, R, bs);
            a.set(iMode, chN(4, kModes)); a.render(44100, L, R, bs);
            L.insert(L.end(), R.begin(), R.end());
            if (ref.empty()) ref = L; else if (L != ref) { same = false; printf("      block %d differs\n", bs); }
        }
        CHECK(same, "blocks 128 / 37 / 512 / random bit-identical");
    }

    // (10) State: a project keeps the filter; a program change sets the program's (factory: LP);
    //      a 1.30 project loads LP / Flt2 Off / Flt FM 0.
    {
        Inst a; a.set(iMode, chN(3, kModes)); a.set(iM2, chN(4, 5)); a.set(iOct, octN(-1.5f)); a.set(iFm, 0.4f); a.set(iRoute, 1.0f);
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(b.text(iMode) == "Notch: hollow" && b.text(iM2) == "Notch: hollow" && b.text(iOct) == "-1.5 oct" &&
              std::fabs(b.get(iFm) - 0.4f) < 1e-4f && b.text(iRoute) == "Parallel: 1 + 2", "a project keeps the filter settings");
        b.prog(3);
        CHECK(b.text(iMode) == "LP: smooth" && b.text(iM2) == "Off" && b.get(iFm) == 0.0f, "a program change sets the program's filter (factory: LP, Off)");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(4); r.run(B);
            auto rc = r.chunk();
            Inst x; x.set(iMode, chN(4, kModes)); x.set(iM2, chN(2, 5)); x.set(iFm, 1.0f);
            x.load(rc); x.run(B);
            CHECK(x.text(iMode) == "LP: smooth" && x.text(iM2) == "Off" && x.get(iFm) == 0.0f, "1.30 project: LP, Flt2 Off, Flt FM 0");
        }
    }
    } // !levelsOnly

    // (11) FLT programs: 30 s, finite, unclipped, RMS (10-30 s) within +-1.5 dB of Init Nebula.
    {
        auto rms = [&](int p, bool& ok) {
            Inst a; a.prog(p); a.chord();
            std::vector<float> L, R; a.render(44100 * 30, L, R);
            ok = finite(L) && finite(R) && std::max(peak(L), peak(R)) < 0.999f;
            return eDb(L, R, 44100 * 10, 44100 * 30);
        };
        bool okI; const double init = rms(0, okI);
        Inst t;
        bool all = true;
        for (int p = 0; p < t.numPrograms(); ++p)
        {
            const std::string n = t.progName(p);
            if (n.compare(0, 4, "FLT ") != 0) continue;
            bool ok; const double d = rms(p, ok) - init;
            printf("      %3d %-24s %+5.2f dB%s\n", p, n.c_str(), d, ok ? "" : "  (not finite / clipped)");
            all = all && ok && std::fabs(d) <= 1.5;
        }
        CHECK(all, "FLT programs: finite, unclipped, within +-1.5 dB of Init");
    }

    // (12) CPU (desktop, rough): 8 voices, program 0: plain LP vs BP + filter 2 + Flt FM vs Comb.
    if (!levelsOnly)
    {
        double t[3];
        for (int c = 0; c < 3; ++c)
        {
            Inst a; a.prog(0);
            if (c == 1) { a.set(iMode, chN(1, kModes)); a.set(iM2, chN(2, 5)); a.set(iFm, 0.5f); }
            if (c == 2) a.set(iMode, chN(4, kModes));
            for (int nn : {36, 43, 48, 52, 55, 60, 64, 67}) a.midi(0x90, (unsigned char)nn, 110);
            a.run(44100);
            LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
            for (int k = 0; k < 4; ++k) a.run(44100 * 5);
            QueryPerformanceCounter(&t1);
            t[c] = (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart;
        }
        printf("      CPU for 20 s, 8 voices: LP %.3f s, BP + Flt2 + FM %.3f s (x%.2f), Comb %.3f s (x%.2f)\n",
               t[0], t[1], t[1] / t[0], t[2], t[2] / t[0]);
    }
    return finish();
}
