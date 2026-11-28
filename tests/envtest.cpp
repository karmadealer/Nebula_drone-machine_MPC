// 1.35 amp envelope harness: Amp Decay / Amp Sustain / Atk Curve / Rel Curve.
// Drives nebula.dll through the VST2 ABI (nebharness.h).
// Usage: envtest <nebula.dll> [<1.34 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/envtest.cpp -o <tmp>/envtest.exe
#include <cctype>
#include "nebharness.h"

static int iDec, iSus, iAc, iRc, iAtk, iRel;

// One sine voice through an open filter, no FX / movement / chord tones / noise: the output is
// the envelope times a sine.
static void sine(Inst& a)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), 0.0f); a.set(P("Osc2 Level"), 0.0f); a.set(P("Sub Level"), 0.0f);
    a.set(P("Noise Level"), 0.0f); a.set(P("Unison"), 0.0f); a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f);
    a.set(P("Ensemble"), 0.0f); a.set(P("Tape Drive"), 0.0f); a.set(P("LFO Depth"), 0.0f);
    a.set(P("Evo Depth"), 0.0f); a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f); a.set(P("Air"), 0.0f);
    a.set(P("Cutoff"), 1.0f); a.set(P("Drone Voices"), 0.0f); a.set(P("Spread"), 0.0f);
    a.set(iAtk, 0.0f);
}

// RMS (linear) of L in [t0, t1) seconds.
static double rmsAt(const std::vector<float>& L, double t0, double t1)
{
    double e = 0; size_t n = 0;
    for (size_t i = (size_t)(t0 * SR); i < (size_t)(t1 * SR) && i < L.size(); ++i) { e += (double)L[i] * L[i]; ++n; }
    return std::sqrt(e / (double)std::max<size_t>(1, n));
}
static double db(double x) { return 20.0 * std::log10(x + 1e-12); }

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "envtest <nebula.dll> [<1.34 dll> | -] [levels]");
    const bool levelsOnly = argc > 3 && !std::strcmp(argv[3], "levels");
    iDec = P("Amp Decay"); iSus = P("Amp Sustain"); iAc = P("Atk Curve"); iRc = P("Rel Curve");
    iAtk = P("Amp Attack"); iRel = P("Amp Release");
    const int iXT = P("XFM Tone");

    if (!levelsOnly)
    {
    // (1) Layout, defaults, texts.
    {
        Inst a;
        CHECK(iDec == iXT + 1 && iSus == iXT + 2 && iAc == iXT + 3 && iRc == iXT + 4, "Amp Decay / Sustain / Atk / Rel Curve appended after XFM Tone");
        const std::string t0 = a.text(iDec), t1 = a.text(iSus), t2 = a.text(iAc), t3 = a.text(iRc);
        printf("      defaults: %s | %s | %s | %s\n", t0.c_str(), t1.c_str(), t2.c_str(), t3.c_str());
        auto bare = [](const std::string& t) { const size_t s = t.find(' '); return (!t.empty() && std::isalpha((unsigned char)t[0]) && s != std::string::npos && s + 1 < t.size() && (std::isdigit((unsigned char)t[s + 1]) || t[s + 1] == '+' || t[s + 1] == '-')) ? t.substr(s + 1) : t; };   // 1.50: "Warm 2.2 kHz" -> "2.2 kHz"
        CHECK(bare(t0) == "2.0 s" && t1 == "100 %" && t2 == "Natural" && t3 == "Natural", "defaults Decay 2 s, Sustain 100 %, curves Natural");
        a.set(iAc, 0.75f); const std::string l = a.text(iAc);
        a.set(iAc, 1.0f); const std::string s = a.text(iAc);
        a.set(iAc, 0.0f); const std::string p = a.text(iAc);
        a.set(iRc, 1.0f); const std::string st = a.text(iRc);
        a.set(iSus, 0.0f); const std::string os = a.text(iSus);
        printf("      texts: %s | %s | %s | %s | %s\n", l.c_str(), s.c_str(), p.c_str(), st.c_str(), os.c_str());
        CHECK(l == "Linear" && s == "Swell" && p == "Punchy" && st == "Straight" && os == "One-shot", "talking values");
    }

    // (2) Defaults = 1.34 bit for bit (programs, stopped / playing, Hold Fade path, Amp Decay moved
    //     while Sustain is 100 %).
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 6, 21, 44, 75, 100, 105, 110, 115})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.playing = r.playing = play != 0;
                if (p == 21 || p == 110) a.set(iDec, 0.1f);
                if (p == 44) { a.set(P("HOLD"), 1.0f); r.set(P("HOLD"), 1.0f); }
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 3, L0, R0); r.render(44100 * 3, L1, R1);
                a.chordOff(); r.chordOff();
                if (p == 44) { a.set(P("HOLD"), 0.0f); r.set(P("HOLD"), 0.0f); }
                a.render(44100, L0, R0); r.render(44100, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "defaults: %d renders x 4 s bit-identical to 1.34", runs);
        CHECK(same, msg);
    }

    // (3) Sustain 50 % = -6 dB after the decay; Decay 1 s reaches it within ~1 s.
    {
        double lv[2];
        for (int k = 0; k < 2; ++k)
        {
            Inst a; sine(a);
            a.set(iDec, logN(1000.0f, 10.0f, 30000.0f)); a.set(iSus, k ? 0.5f : 1.0f);
            a.midi(0x90, 60, 100);
            std::vector<float> L, R; a.render(44100 * 3, L, R);
            lv[k] = rmsAt(L, 2.0, 3.0);
        }
        const double d = db(lv[1] / lv[0]);
        printf("      Sustain 50 %% vs 100 %%: %+.2f dB\n", d);
        CHECK(std::fabs(d + 6.02) < 0.3, "Sustain 50 % holds the note 6 dB down");
    }

    // (4) Sustain 0 = one-shot: the decay ends in silence and the voice stops (exact zeros).
    {
        Inst a; sine(a);
        a.set(iDec, logN(800.0f, 10.0f, 30000.0f)); a.set(iSus, 0.0f);
        a.midi(0x90, 60, 100);
        std::vector<float> L, R; a.render(44100 * 2, L, R);
        const double early = rmsAt(L, 0.05, 0.15), mid = rmsAt(L, 0.35, 0.45);
        const float tail = peak(L, 44100 + 44100 / 2, L.size());
        printf("      one-shot: %.1f dB at 0.1 s, %.1f dB at 0.4 s, tail peak %.2g\n", db(early), db(mid), (double)tail);
        CHECK(mid < early * 0.5 && tail < 1.0e-6f, "Sustain 0: decays and goes silent with the key still down");
    }

    // (5) Atk Curve: at a quarter of a 1 s attack, Punchy > Natural > Linear > Swell; Linear ~ 0.25,
    //     Swell ~ 0.0625 of full; every curve is at full level when the attack time is over.
    {
        const float cs[4] = {-1.0f, 0.0f, 0.5f, 1.0f};
        double q[4], full[4];
        for (int k = 0; k < 4; ++k)
        {
            Inst a; sine(a);
            a.set(iAtk, logN(1000.0f, 1.0f, 20000.0f)); a.set(iAc, 0.5f + 0.5f * cs[k]);
            a.midi(0x90, 60, 100);
            std::vector<float> L, R; a.render(44100 * 2, L, R);
            q[k] = rmsAt(L, 0.24, 0.26); full[k] = rmsAt(L, 1.4, 1.6);
        }
        const double lin = q[2] / full[2], sw = q[3] / full[3];
        printf("      attack at 25 %%: punchy %.3f natural %.3f linear %.3f swell %.3f (of full); full %.1f %.1f %.1f %.1f dB\n",
               q[0] / full[0], q[1] / full[1], lin, sw, db(full[0]), db(full[1]), db(full[2]), db(full[3]));
        CHECK(q[0] > q[1] && q[1] > q[2] && q[2] > q[3], "Atk Curve orders the attack shapes");
        CHECK(std::fabs(lin - 0.25) < 0.03 && std::fabs(sw - 0.0625) < 0.02, "Linear and Swell follow t and t^2");
        CHECK(std::fabs(db(full[0] / full[1])) < 0.1 && std::fabs(db(full[3] / full[1])) < 0.1, "every curve reaches the same level");
    }

    // (6) Rel Curve: 0.3 s into a 1 s release, Fast < Natural < Straight; all silent after the release.
    {
        double q[3], tail[3];
        for (int k = 0; k < 3; ++k)
        {
            Inst a; sine(a);
            a.set(iRel, logN(1000.0f, 10.0f, 30000.0f)); a.set(iRc, 0.5f * (float)k);
            a.midi(0x90, 60, 100);
            std::vector<float> L, R; a.render(44100, L, R);
            a.midi(0x80, 60, 0);
            a.render(44100 * 2, L, R);
            q[k] = rmsAt(L, 1.28, 1.32) / rmsAt(L, 0.8, 0.95); tail[k] = peak(L, (size_t)(44100 * 2.1), L.size());
        }
        printf("      release at 30 %%: fast %.4f natural %.4f straight %.4f; tails %.2g %.2g %.2g\n",
               q[0], q[1], q[2], (double)tail[0], (double)tail[1], (double)tail[2]);
        CHECK(q[0] < q[1] && q[1] < q[2] && q[2] > 0.5, "Rel Curve orders the release shapes (Straight holds the level)");
        CHECK(tail[0] < 1e-6f && tail[1] < 1e-6f && tail[2] < 1e-6f, "every release ends in silence");
    }

    // (7) No click: curves / Sustain / Decay moved while notes sound; Atk Curve switched mid-attack.
    {
        float st[2];
        for (int k = 0; k < 2; ++k)
        {
            Inst a; sine(a);
            a.set(iAtk, logN(2000.0f, 1.0f, 20000.0f));
            a.midi(0x90, 60, 100);
            std::vector<float> L, R;
            a.render(44100 / 2, L, R);
            if (k) a.set(iAc, 1.0f);   // switch to Swell half-way through the attack
            a.render(44100 / 2, L, R);
            if (k) { a.set(iAc, 0.0f); a.set(iSus, 0.3f); a.set(iDec, 0.2f); }
            a.render(44100 * 2, L, R);
            if (k) { a.set(iRc, 1.0f); a.set(iSus, 1.0f); }
            a.render(44100, L, R);
            st[k] = maxStep(L, 0, L.size());
        }
        printf("      max sample step: plain %.4f, with the changes %.4f\n", st[0], st[1]);
        CHECK(st[1] <= st[0] * 1.2f, "no click when the envelope settings change while playing");
    }

    // (8) Block sizes 128 / 37 / 512 / random: bit-identical with every setting off its default.
    {
        bool same = true; std::vector<float> ref;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(0);   // (some programs, e.g. 6 and 21, differ by block size since before 1.35)
            a.set(iDec, 0.4f); a.set(iSus, 0.4f); a.set(iAc, 0.9f); a.set(iRc, 0.2f); a.set(iAtk, 0.4f);
            a.chord();
            std::vector<float> L, R; a.render(44100 * 2, L, R, bs);
            a.chordOff(); a.set(iAc, 0.2f); a.render(44100, L, R, bs);
            L.insert(L.end(), R.begin(), R.end());
            if (ref.empty()) ref = L; else if (L != ref) { same = false; printf("      block %d differs\n", bs); }
        }
        CHECK(same, "blocks 128 / 37 / 512 / random bit-identical");
    }

    // (9) State: a project keeps it; a program change sets the program's; a 1.34 project loads
    //     Sustain 100 %, curves 0.
    {
        Inst a; a.set(iDec, 0.3f); a.set(iSus, 0.45f); a.set(iAc, 0.8f); a.set(iRc, 0.1f);
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(std::fabs(b.get(iDec) - 0.3f) < 1e-4f && std::fabs(b.get(iSus) - 0.45f) < 1e-4f
              && std::fabs(b.get(iAc) - 0.8f) < 1e-4f && std::fabs(b.get(iRc) - 0.1f) < 1e-4f, "a project keeps the envelope settings");
        b.prog(3);
        CHECK(b.get(iSus) == 1.0f && b.get(iAc) == 0.5f && b.get(iRc) == 0.5f, "a program change sets the program's (factory: Sustain 100 %, Natural)");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(4); r.run(B);
            auto rc = r.chunk();
            Inst x; x.set(iSus, 0.2f); x.set(iAc, 1.0f);
            x.load(rc); x.run(B);
            CHECK(x.get(iSus) == 1.0f && x.get(iAc) == 0.5f, "1.34 project: Sustain 100 %, Atk Curve Natural");
        }
    }
    } // !levelsOnly

    // (10) ENV programs: 30 s, finite, unclipped, RMS (10-30 s) within +-1.5 dB of Init Nebula.
    {
        auto rms = [&](int p, bool& ok) {
            Inst a; a.prog(p); a.chord();
            std::vector<float> L, R; a.render(44100 * 30, L, R);
            ok = finite(L) && finite(R) && std::max(peak(L), peak(R)) < 0.999f;
            return eDb(L, R, 44100 * 10, 44100 * 30);
        };
        bool okI; const double init = rms(0, okI);
        Inst t; bool all = true; int n = 0;
        for (int p = 0; p < t.numPrograms(); ++p)
        {
            const std::string nm = t.progName(p);
            if (nm.compare(0, 4, "ENV ") != 0) continue;
            bool ok; const double d = rms(p, ok) - init;
            printf("      %3d %-24s %+5.2f dB%s\n", p, nm.c_str(), d, ok ? "" : "  (not finite / clipped)");
            all = all && ok && std::fabs(d) <= 1.5; ++n;
        }
        CHECK(all && n > 0, "ENV programs: finite, unclipped, within +-1.5 dB of Init");
    }
    return finish();
}
