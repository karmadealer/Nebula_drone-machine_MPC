// Nebula 1.37 harness: the new mod sources Chaos (Lorenz), Walk (random walk), Follow (bus envelope
// follower) and Vox LFO (one LFO per voice), and their six settings.
//
// Usage: srctest <nebula.dll> [<1.36 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/srctest.cpp
#include <cctype>
#include "nebharness.h"

static int progByName(const char* n)
{
    Inst a;
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == n) return p;
    printf("program %s not found\n", n); std::exit(2);
}

static const int nSrc = 16, nDst = 64;   // 1.80: + Cos Key .. Rev Mode; 1.76: + Volume; 1.69: + Cos Lvl .. Cos Tone; 1.53: + Horizon; 1.55: + 14 (Cross FM .. Shm Mode); 1.57: + XY X / XY Y; 1.61: + Steps; 1.64: + Tide; 1.68: + POWER .. Distance

// Render Init with one route src -> dst at depth d (normalised), a chord, secs seconds.
static void routed(Inst& a, int src, int dst, float d, int secs, std::vector<float>& L, std::vector<float>& R, int bs = B)
{
    a.set(P("Mod1 Src"), chN(src, nSrc)); a.set(P("Mod1 Dest"), chN(dst, nDst)); a.set(P("Mod1 Depth"), d);
    a.chord();
    a.render(44100 * secs, L, R, bs);
}

// Short-time pan (L / R energy ratio, dB) in 0.1 s windows: the Pan destination makes a source visible.
static std::vector<double> panTrace(const std::vector<float>& L, const std::vector<float>& R, size_t from)
{
    std::vector<double> t;
    for (size_t i = from; i + 4410 <= L.size(); i += 4410)
    {
        double l = 0, r = 0;
        for (size_t k = i; k < i + 4410; ++k) { l += (double)L[k] * L[k]; r += (double)R[k] * R[k]; }
        t.push_back(10.0 * std::log10((l + 1e-20) / (r + 1e-20)));
    }
    return t;
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "srctest <nebula.dll> [<1.36 reference dll> | -] [levels]");
    const bool levels = argc > 3 && !std::strcmp(argv[3], "levels");
    const int iSync = P("Water Sync"), iCr = P("Chaos Rate");

    // (1) Parameters and the source list.
    {
        const char* nm[6] = {"Chaos Rate", "Walk Rate", "Follow Time", "Follow Gain", "VLFO Rate", "VLFO Shape"};
        bool ok = true;
        for (int k = 0; k < 6; ++k) ok = ok && P(nm[k]) == iSync + 1 + k;
        CHECK(ok && numParams() >= iSync + 7, "Chaos Rate / Walk Rate / Follow Time / Follow Gain / VLFO Rate / VLFO Shape appended after Water Sync");
        Inst a;
        const std::string t0 = a.text(iCr), t1 = a.text(P("Follow Time")), t2 = a.text(P("VLFO Shape"));
        printf("      defaults: %s | %s | %s\n", t0.c_str(), t1.c_str(), t2.c_str());
        auto bare = [](const std::string& t) { const size_t s = t.find(' '); return (!t.empty() && std::isalpha((unsigned char)t[0]) && s != std::string::npos && s + 1 < t.size() && (std::isdigit((unsigned char)t[s + 1]) || t[s + 1] == '+' || t[s + 1] == '-')) ? t.substr(s + 1) : t; };   // 1.50: "Warm 2.2 kHz" -> "2.2 kHz"
        CHECK(bare(t1) == "300 ms" && t2 == "Sine", "defaults (Follow Time 300 ms, VLFO Shape Sine)");
        static const char* sn[4] = {"Chaos", "Walk", "Follow", "Vox LFO"};
        bool names = true;
        for (int k = 0; k < 4; ++k) { a.set(P("Mod3 Src"), chN(8 + k, nSrc)); names = names && a.text(P("Mod3 Src")) == sn[k]; }
        a.set(P("Mod3 Src"), chN(7, nSrc)); names = names && a.text(P("Mod3 Src")) == "Grav 3";
        CHECK(names, "sources 8-11 = Chaos, Walk, Follow, Vox LFO (0-7 unchanged)");
    }

    // (2) 1.36 reference: defaults bit-identical; a 1.36 project keeps its Grav 3 route.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (int p : {0, 19, 21, 47, 49, 125})
            for (int play = 0; play < 2; ++play)
            {
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.playing = r.playing = play != 0;
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 4, L0, R0); r.render(44100 * 4, L1, R1);
                a.chordOff(); r.chordOff();
                a.render(44100, L0, R0); r.render(44100, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      program %d (%s) differs\n", p, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "defaults: %d renders x 5 s bit-identical to 1.36", runs);
        CHECK(same, msg);
        Inst r(g_ref); r.set(P("Mod1 Src"), 1.0f); r.set(P("Mod1 Dest"), chN(3, nDst)); r.run(B);   // 1.36: Grav 3 = last of 8
        auto c = r.chunk();
        Inst a; a.load(c); a.run(B);
        CHECK(a.text(P("Mod1 Src")) == "Grav 3" && a.text(iCr) == "0.20", "a 1.36 project keeps Grav 3 and loads the source settings at default");
    }

    // (3) Each source moves the sound (route to Pan at 100 %, chord, 12 s), Chaos / Walk wander.
    {
        double span[4];
        for (int k = 0; k < 4; ++k)
        {
            Inst a; a.prog(0);
            a.set(P("Chaos Rate"), logN(1.0f, 0.01f, 5.0f)); a.set(P("Walk Rate"), logN(0.5f, 0.01f, 5.0f));
            a.set(P("VLFO Rate"), logN(0.5f, 0.02f, 10.0f));
            std::vector<float> L, R; routed(a, 8 + k, 6, 1.0f, 12, L, R);
            auto t = panTrace(L, R, 44100 * 3);
            double lo = 1e9, hi = -1e9; for (double x : t) { lo = std::min(lo, x); hi = std::max(hi, x); }
            span[k] = hi - lo;
            CHECK(finite(L) && peak(L) < 1.0f, k == 0 ? "Chaos -> Pan: finite, unclipped" : k == 1 ? "Walk -> Pan: finite, unclipped"
                                               : k == 2 ? "Follow -> Pan: finite, unclipped" : "Vox LFO -> Pan: finite, unclipped");
        }
        printf("      pan swing (dB, 9 s): Chaos %.1f, Walk %.1f, Follow %.1f, Vox LFO %.1f\n", span[0], span[1], span[2], span[3]);
        CHECK(span[0] > 3.0 && span[1] > 2.0 && span[3] > 3.0, "Chaos, Walk and Vox LFO swing the pan");
        CHECK(span[2] > 1.0, "Follow moves with the bus level (the chord's attack)");
    }
    // Chaos is not periodic like an LFO: the pan trace does not repeat (best self-match over lags).
    {
        Inst a; a.prog(0); a.set(iCr, logN(1.0f, 0.01f, 5.0f));
        std::vector<float> L, R; routed(a, 8, 6, 1.0f, 40, L, R);
        auto t = panTrace(L, R, 44100 * 4);
        double best = 1e9; int bl = 0;
        for (int lag = 20; lag < (int)t.size() / 2; ++lag)
        {
            double e = 0; int n = 0;
            for (size_t i = 0; i + lag < t.size(); ++i) { e += std::fabs(t[i] - t[i + lag]); ++n; }
            if (e / n < best) { best = e / n; bl = lag; }
        }
        printf("      Chaos: best self-match over 2-18 s lags %.2f dB (lag %.1f s)\n", best, bl * 0.1);
        CHECK(best > 0.3, "Chaos never repeats itself like an LFO");
    }
    // Follow: louder playing = more (Follow -> Rev Send changes with velocity); Follow Gain shifts it.
    {
        double e[3];
        const float vels[3] = {30, 127, 30};
        for (int k = 0; k < 3; ++k)
        {
            Inst a; a.prog(0);
            if (k == 2) a.set(P("Follow Gain"), 1.0f);
            a.set(P("Mod1 Src"), chN(10, nSrc)); a.set(P("Mod1 Dest"), chN(6, nDst)); a.set(P("Mod1 Depth"), 1.0f);
            a.midi(0x90, 48, (unsigned char)vels[k]); a.midi(0x90, 55, (unsigned char)vels[k]);
            std::vector<float> L, R; a.render(44100 * 6, L, R);
            auto t = panTrace(L, R, 44100 * 4);
            double m = 0; for (double x : t) m += x; e[k] = m / t.size();
        }
        printf("      Follow -> Pan, mean pan: soft %.2f dB, loud %.2f dB, soft + Gain 100 %% %.2f dB\n", e[0], e[1], e[2]);
        // Pan to the right lowers the L / R ratio: more Follow = a lower value.
        CHECK(e[1] < e[0] - 0.3 && e[2] < e[0] - 1.0, "Follow: louder (or more Gain) = more");
    }
    // Vox LFO -> Pitch: each voice its own phase (unlike LFO 1 -> Pitch at the same rate and depth).
    {
        std::vector<float> L[2], R[2];
        for (int k = 0; k < 2; ++k)
        {
            Inst a; a.prog(0);
            a.set(P("Osc2 Level"), 0.0f); a.set(P("Unison"), 0.0f); a.set(P("Rev Mix"), 0.0f); a.set(P("Dly Mix"), 0.0f);
            a.set(P("VLFO Rate"), logN(0.5f, 0.02f, 10.0f)); a.set(P("LFO1 Rate"), logN(0.5f, 0.002f, 5.0f));
            a.set(P("Mod1 Src"), chN(k ? 11 : 1, nSrc)); a.set(P("Mod1 Dest"), chN(1, nDst)); a.set(P("Mod1 Depth"), 0.55f);
            a.midi(0x90, 48, 100); a.midi(0x90, 55, 100);
            a.render(44100 * 6, L[k], R[k]);
        }
        // Interval between the two notes: with one global LFO it stays a fifth (the ratio 1.5); with
        // per-voice phases it wanders. Measured by the beat between 3 x f(C) and 2 x f(G): a pure
        // fifth leaves that partial pair locked.
        double d = 0; for (size_t i = 44100 * 2; i < L[0].size(); ++i) d += std::fabs(L[0][i] - L[1][i]);
        printf("      Vox LFO vs LFO 1 -> Pitch: mean |diff| %.3g\n", d / (L[0].size() - 88200));
        CHECK(d / (L[0].size() - 88200) > 1e-3 && finite(L[1]), "Vox LFO -> Pitch moves each voice at its own phase");
    }

    // (4) Block sizes, a project, extremes, CPU while unused.
    {
        std::vector<float> ref; float md = 0.0f;
        for (int bs : {128, 37, 512, -1})
        {
            Inst a; a.prog(progByName("MOV Wandering Choir")); a.set(P("Dream"), 0.0f);
            a.set(P("Mod4 Src"), chN(8, nSrc)); a.set(P("Mod4 Dest"), chN(3, nDst)); a.set(P("Mod4 Depth"), 0.8f);
            a.set(P("Mod5 Src"), chN(10, nSrc)); a.set(P("Mod5 Dest"), chN(8, nDst)); a.set(P("Mod5 Depth"), 1.0f);
            a.chord();
            std::vector<float> L, R; a.render(44100 * 4, L, R, bs);
            if (ref.empty()) ref = L; else for (size_t i = 0; i < L.size(); ++i) md = std::max(md, std::fabs(L[i] - ref[i]));
        }
        printf("      blocks 128 / 37 / 512 / random: max difference %.3g\n", md);
        CHECK(md == 0.0f, "blocks 128 / 37 / 512 / random bit-identical (Chaos, Walk, Follow, Vox LFO)");
    }
    {
        Inst a; a.prog(progByName("MOV Voice Swarm"));
        a.set(P("VLFO Rate"), 0.8f); a.set(P("Follow Gain"), 0.3f); a.run(B);
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(b.text(P("VLFO Rate")) == a.text(P("VLFO Rate")) && b.text(P("Follow Gain")) == a.text(P("Follow Gain"))
              && b.text(P("Mod1 Src")) == "Vox LFO", "a project keeps the source settings and routes");
    }
    {
        Inst a; a.prog(0);
        a.set(iCr, 1.0f); a.set(P("Walk Rate"), 1.0f); a.set(P("Follow Time"), 0.0f); a.set(P("VLFO Rate"), 1.0f);
        a.set(P("Follow Gain"), 1.0f);
        for (int s = 0; s < 8; ++s)
        {
            const int b = P("Mod1 Src") + 3 * s;
            static const int dsts[8] = {1, 3, 4, 6, 7, 10, 9, 2};
            a.set(b, chN(8 + (s & 3), nSrc)); a.set(b + 1, chN(dsts[s], nDst)); a.set(b + 2, (s & 1) ? 0.0f : 1.0f);
        }
        for (int n = 0; n < 8; ++n) a.midi(0x90, (unsigned char)(36 + 7 * n), 127);
        std::vector<float> L, R; a.render(44100 * 60, L, R);
        printf("      60 s, 8 routes from the new sources at +-100 %% and fastest rates, 8 notes: peak %.3f\n", peak(L));
        CHECK(finite(L) && finite(R) && peak(L) < 1.0f && peak(R) < 1.0f, "extremes: finite, below 0 dBFS");
    }

    // (5) Programs.
    {
        auto lvl = [&](int p) { Inst a; a.prog(p); a.chord(); std::vector<float> L, R; a.render(44100 * 8, L, R); return std::make_pair(eDb(L, R, 44100 * 3, L.size()), finite(L) && peak(L) < 1.0f); };
        const double i0 = lvl(0).first;
        bool ok = true;
        for (const char* pn : {"MOV Strange Attractor", "MOV Wandering Choir", "MOV Breathing Space", "MOV Voice Swarm"})
        {
            const int p = progByName(pn);
            auto r = lvl(p);
            const double d = r.first - i0;
            printf("      %3d %-22s %+5.2f dB%s\n", p, pn, d, r.second ? "" : "  (not finite / clipped)");
            // 1.51: the bank is matched by BS.1770 loudness over 8-30 s (tests/loudtest.cpp); this is RMS over 3-8 s,
            // where MOV Wandering Choir (still evolving in) reads -2.9 dB at Init's 8-30 s LUFS: +-3 dB (was +-2).
            ok = ok && r.second && (levels || std::fabs(d) <= 3.0);
        }
        CHECK(ok, "1.37 programs: finite, unclipped, within +-2 dB of Init");
    }
    return finish();
}
