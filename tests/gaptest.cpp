// Nebula 1.36 harness: the gaps closed. Water Sync (tempo grid for the tuned water events), the
// Water clock in CAPTURE / RECALL and in the project, the 8 new mod-matrix / Express destinations
// (Vowel, Fmt Mix, Reso Mix, Tex Mix, Tex Scan, Wtr Lvl, Pulse, Strum) and MUTATE over Texture,
// Water, Mono Bass, Pulse and Strum (with their locks).
//
// Usage: gaptest <nebula.dll> [<1.35 reference dll> | -] [levels]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/gaptest.cpp
#include "nebharness.h"
#include "progmap.h"

static int progByName(const char* n)
{
    Inst a;
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == n) return p;
    for (const auto& r : kRenamed148)   // 1.48: renamed programs (progmap.h)
        if (!std::strcmp(r.from, n)) for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == r.to) return p;
    printf("program %s not found\n", n); std::exit(2);
}

// Onsets: 64-sample frames whose energy jumps >= 12 dB over the previous frame and is above floor.
static std::vector<long> onsets(const std::vector<float>& L, const std::vector<float>& R, size_t from, double floorDb)
{
    std::vector<long> o;
    double prev = -200.0;
    for (size_t f = from; f + 64 <= L.size(); f += 64)
    {
        double e = 0; for (size_t i = f; i < f + 64; ++i) e += (double)L[i] * L[i] + (double)R[i] * R[i];
        const double d = 10.0 * std::log10(e / 64.0 + 1e-30);
        if (d > floorDb && d - prev >= 12.0 && (o.empty() || (long)f - o.back() > 2048)) o.push_back((long)f);
        prev = d;
    }
    return o;
}

// Water alone: oscillators, sub, noise and chord silent, no delay / reverb, Real drops in a scale.
static void waterOnly(Inst& a, float densN)
{
    a.prog(progByName("WTR Init"));
    a.set(P("Osc1 Level"), 0.0f); a.set(P("Osc2 Level"), 0.0f); a.set(P("Sub Level"), 0.0f);
    a.set(P("Noise Level"), 0.0f); a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f);
    a.set(P("Bed"), 0.0f); a.set(P("Drop Density"), densN); a.set(P("Water Scene"), 0.0f);
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "gaptest <nebula.dll> [<1.35 reference dll> | -] [levels]");
    const bool levels = argc > 3 && !std::strcmp(argv[3], "levels");
    const int iSync = P("Water Sync"), iRel = P("Rel Curve");
    const int iM1S = P("Mod1 Src"), iM1D = P("Mod1 Dest"), iM1A = P("Mod1 Depth");
    const int iMut = P("MUTATE"), iAmt = P("Mutate Amt");
    const int nDst = 64;   // 1.80: + Cos Key .. Rev Mode; 1.76: + Volume; 1.53: + Horizon; 1.55: + 14 (Cross FM .. Shm Mode); 1.68: + 8 (POWER .. Distance); 1.69: + 7 (Cos Lvl .. Cos Tone)

    // (1) Appended parameter and the destination list.
    {
        CHECK(iSync == iRel + 1, "Water Sync appended after Rel Curve");
        Inst a;
        CHECK(a.get(iSync) == 0.0f && a.text(iSync) == "Off", "Water Sync default Off");
        a.set(iSync, chN(3, 5)); const std::string t16 = a.text(iSync);
        a.set(iSync, chN(4, 5)); const std::string t8t = a.text(iSync);
        printf("      Water Sync texts: %s | %s\n", t16.c_str(), t8t.c_str());
        CHECK(t16 == "1/16" && t8t == "1/8T", "Water Sync choices");
        static const char* nm[8] = {"Vowel", "Fmt Mix", "Reso Mix", "Tex Mix", "Tex Scan", "Wtr Lvl", "Pulse", "Strum"};
        bool ok = true;
        for (int k = 0; k < 8; ++k) { a.set(iM1D, chN(18 + k, nDst)); ok = ok && a.text(iM1D) == nm[k]; }
        a.set(iM1D, chN(17, nDst)); ok = ok && a.text(iM1D) == "Str Brt";
        CHECK(ok, "8 destinations appended after Str Brt (Mod Dest, Press / Wheel Dest)");
        a.set(P("Press Dest 1"), chN(25, nDst));   // 1.68: Press / Wheel Dest = the same list (POWER at 41)
        CHECK(a.text(P("Press Dest 1")) == "Strum", "Express routes reach the new destinations");
    }

    // (2) 1.35 reference: no new route, Water Sync Off, MUTATE with the modules off = bit-identical.
    if (g_ref)
    {
        bool same = true; int runs = 0;
        for (const char* pn : {"Init Nebula", "WTR Raindrops", "WTR Cave Drips", "PLS Init", "ARP Init", "TEX Init", "MOV Tidal Pulse"})
            for (int play = 0; play < 2; ++play)
            {
                const int p = progByName(pn);
                Inst a, r(g_ref);
                a.prog(p); r.prog(p);
                a.playing = r.playing = play != 0;
                a.chord(); r.chord();
                std::vector<float> L0, R0, L1, R1;
                a.render(44100 * 4, L0, R0); r.render(44100 * 4, L1, R1);
                a.set(P("CAPTURE"), 1.0f); r.set(P("CAPTURE"), 1.0f);
                a.render(44100, L0, R0); r.render(44100, L1, R1);
                a.chordOff(); r.chordOff();
                a.render(44100, L0, R0); r.render(44100, L1, R1);
                if (L0 != L1 || R0 != R1) { same = false; printf("      %s (%s) differs\n", pn, play ? "playing" : "stopped"); }
                ++runs;
            }
        char msg[128]; std::snprintf(msg, sizeof msg, "defaults: %d renders x 6 s bit-identical to 1.35", runs);
        CHECK(same, msg);
        // 20 MUTATE presses at Amt 100 on programs whose Water / Texture / Pulse / Strum / Mono are
        // off: the same sound as 1.35 (the press sequence only adds steps for modules that are on).
        bool msame = true;
        for (const char* pn : {"Init Nebula", "COL Init", "DRM Glass Nebula"})
        {
            Inst a, r(g_ref);
            const int p = progByName(pn);
            a.prog(p); r.prog(p); a.set(iAmt, 1.0f); r.set(iAmt, 1.0f);
            a.chord(); r.chord();
            std::vector<float> L0, R0, L1, R1;
            for (int k = 0; k < 20; ++k)
            {
                a.set(iMut, a.get(iMut) >= 0.5f ? 0.0f : 1.0f); r.set(iMut, r.get(iMut) >= 0.5f ? 0.0f : 1.0f);
                a.render(4410, L0, R0); r.render(4410, L1, R1);
            }
            if (L0 != L1 || R0 != R1) { msame = false; printf("      MUTATE on %s differs\n", pn); }
        }
        CHECK(msame, "20 MUTATE presses with the new modules off = 1.35 bit for bit");
        // A 1.35 project: Water Sync Off, a Str Brt route keeps its index.
        {
            Inst r(g_ref);
            r.set(iM1S, chN(1, 8)); r.set(iM1D, 1.0f);   // 1.35: Str Brt is the last of 18
            r.run(B);
            auto c = r.chunk();
            Inst a; a.set(iSync, chN(2, 5)); a.load(c); a.run(B);
            CHECK(a.text(iSync) == "Off" && a.text(iM1D) == "Str Brt", "a 1.35 project: Water Sync Off, its Str Brt route kept");
        }
    }

    // (3) Every new destination moves its stage (LFO 4 at 2 Hz, depth 100 %).
    {
        struct T { const char* prog; int dst; const char* name; };
        const T ts[8] = {{"COL Init", 18, "Vowel"}, {"Init Nebula", 19, "Fmt Mix (opens Colour at 0)"},
                         {"COL Init", 20, "Reso Mix"}, {"TEX Init", 21, "Tex Mix"}, {"TEX Init", 22, "Tex Scan"},
                         {"WTR Init", 23, "Wtr Lvl"}, {"PLS Init", 24, "Pulse"}, {"ARP Init", 25, "Strum"}};
        bool all = true;
        for (const T& t : ts)
        {
            std::vector<float> L[2], R[2];
            for (int k = 0; k < 2; ++k)
            {
                Inst a; a.prog(progByName(t.prog));
                a.set(P("LFO4 Rate"), logN(2.0f, 0.002f, 5.0f));
                if (k) { a.set(iM1S, chN(6, 16));   /* 1.57: Grav 2, as chN(4, 8) gave with 12 sources */ a.set(iM1D, chN(t.dst, nDst)); a.set(iM1A, 1.0f); }
                a.chord(); a.render(44100 * 4, L[k], R[k]);
            }
            double d = 0; for (size_t i = 44100; i < L[0].size(); ++i) d += std::fabs(L[0][i] - L[1][i]);
            const double rel = d / (double)(L[0].size() - 44100);
            const bool ok = rel > 1e-5 && finite(L[1]) && peak(L[1]) < 1.0f;
            printf("      %-30s mean |diff| %.2e%s\n", t.name, rel, ok ? "" : "  <-");
            all = all && ok;
        }
        CHECK(all, "Vowel / Fmt Mix / Reso Mix / Tex Mix / Tex Scan / Wtr Lvl / Pulse / Strum routes change the sound");
    }

    // (4) MUTATE over the modules that are on, and the locks.
    {
        auto pressN = [&](Inst& a, int n) { for (int k = 0; k < n; ++k) a.set(iMut, a.get(iMut) >= 0.5f ? 0.0f : 1.0f); };
        struct M { const char* prog; const char* param; const char* lock; };
        const M ms[6] = {{"WTR Init", "Drop Density", "Lock FX"}, {"TEX Init", "Tex Scan", "Lock Osc"},
                         {"PLS Init", "Pulse Width", "Lock Mod"}, {"ARP Init", "Strum Ring", "Lock Mod"},
                         {"SUB Init", "Mono Freq", "Lock FX"}, {"COL Init", "Vowel", "Lock Filter"}};
        bool moved = true, locked = true;
        for (const M& m : ms)
        {
            Inst a, b; a.prog(progByName(m.prog)); b.prog(progByName(m.prog));
            a.set(iAmt, 1.0f); b.set(iAmt, 1.0f); b.set(P(m.lock), 1.0f);
            const float v0 = a.get(P(m.param));
            pressN(a, 5); pressN(b, 5);
            const bool mv = a.get(P(m.param)) != v0, lk = b.get(P(m.param)) == v0;
            printf("      %-9s %-12s %.3f -> %.3f, with %s %.3f\n", m.prog, m.param, v0, a.get(P(m.param)), m.lock, b.get(P(m.param)));
            moved = moved && mv; locked = locked && lk;
        }
        CHECK(moved, "MUTATE moves Water / Texture / Pulse / Strum / Mono Bass / Colour while they are on");
        CHECK(locked, "their locks keep them (Water + Mono: FX, Texture: Osc, Pulse + Strum: Mod, Colour: Filter)");
        Inst a; a.prog(0); a.set(iAmt, 1.0f);
        const float w = a.get(P("WATER")), t = a.get(P("Tex Mix")), pu = a.get(P("Pulse")), st = a.get(P("Strum")), mb = a.get(P("Mono Bass"));
        pressN(a, 30);
        CHECK(a.get(P("WATER")) == w && a.get(P("Tex Mix")) == t && a.get(P("Pulse")) == pu && a.get(P("Strum")) == st
              && a.get(P("Mono Bass")) == mb, "30 presses never switch Water / Texture / Pulse / Strum / Mono Bass on");
    }

    // (5) Water Sync: the drops start on the grid (1/16 at 120 BPM = 5512.5 samples).
    {
        double frac[2];
        int count[2];
        for (int k = 0; k < 2; ++k)
        {
            Inst a; waterOnly(a, 0.7f);
            if (k) a.set(iSync, chN(3, 5));
            a.playing = true; a.ppq = 0.0;
            a.midi(0x90, 48, 100);
            std::vector<float> L, R; a.render(44100 * 20, L, R);
            auto o = onsets(L, R, 44100, -70.0);
            int on = 0;
            for (long s : o)
            {
                const double g = (double)s / 5512.5, d = (g - std::floor(g + 0.5)) * 5512.5;
                if (d > -200.0 && d <= 200.0) ++on;   // the onset frame (64) holds the grid step
            }
            count[k] = (int)o.size(); frac[k] = o.empty() ? 0.0 : (double)on / (double)o.size();
        }
        printf("      onsets on the 1/16 grid: free %d (%.0f %%), synced %d (%.0f %%)\n", count[0], 100 * frac[0], count[1], 100 * frac[1]);
        CHECK(count[1] >= 10 && frac[1] >= 0.85 && frac[0] < 0.4, "Water Sync 1/16: the drops start on the grid");
        // The same song position plays the same water, whatever came before.
        std::vector<float> L[2], R[2];
        for (int k = 0; k < 2; ++k)
        {
            Inst a; waterOnly(a, 0.7f); a.set(iSync, chN(2, 5));
            a.midi(0x90, 48, 100);
            a.run(44100 * (k ? 7 : 2));            // a different past (stopped)
            a.playing = true; a.ppq = 16.0;        // play from bar 5
            a.render(44100 * 8, L[k], R[k]);
        }
        auto o0 = onsets(L[0], R[0], 44100 * 2, -70.0), o1 = onsets(L[1], R[1], 44100 * 2, -70.0);
        int match = 0;
        for (long s : o0) for (long t : o1) if (std::labs(s - t) <= 64) { ++match; break; }
        printf("      from bar 5 after different pasts: %d / %d onsets match\n", match, (int)o0.size());
        CHECK(o0.size() >= 4 && match >= (int)(0.9 * o0.size()), "synced and playing: the same bar plays the same water");
    }

    // (6) CAPTURE / RECALL rewind the water, also through a project.
    {
        Inst a; waterOnly(a, 0.6f);
        a.midi(0x90, 48, 100);
        a.run(44100 * 3);
        a.set(P("CAPTURE"), 1.0f); a.run(B);
        std::vector<float> L0, R0; a.render(44100 * 6, L0, R0);
        auto c = a.chunk();
        a.set(P("RECALL"), 1.0f);
        std::vector<float> L1, R1; a.render(44100 * 6, L1, R1);
        auto o0 = onsets(L0, R0, 4410, -70.0), o1 = onsets(L1, R1, 4410, -70.0);
        int match = 0;
        for (long s : o0) for (long t : o1) if (std::labs(s - t) <= 192) { ++match; break; }
        printf("      after RECALL: %d / %d onsets of the captured moment repeat\n", match, (int)o0.size());
        CHECK(o0.size() >= 4 && match >= (int)(0.8 * o0.size()), "RECALL replays the water of the captured moment");
        Inst b; b.load(c); b.midi(0x90, 48, 100); b.run(44100);
        b.set(P("RECALL"), 1.0f);
        std::vector<float> L2, R2; b.render(44100 * 6, L2, R2);
        auto o2 = onsets(L2, R2, 4410, -70.0);
        int m2 = 0;
        for (long s : o0) for (long t : o2) if (std::labs(s - t) <= 192) { ++m2; break; }
        printf("      project reload + RECALL: %d / %d onsets repeat\n", m2, (int)o0.size());
        CHECK(m2 >= (int)(0.8 * o0.size()), "the captured water clock is saved with the project");
    }

    // (7) Block sizes, extremes.
    {
        bool same = true;
        float worst = 0.0f;
        for (int cfg = 0; cfg < 4; ++cfg)
        {
            // 0: Water Sync + Wtr Lvl / Fmt Mix / Tex Mix routes, playing; 1: the same stopped, Sync
            // Off; 2: Strum / Pulse / Fmt Mix routes on a strummed chord; 3: Water Sync alone.
            std::vector<float> ref;
            for (int bs : {128, 37, 512, -1})
            {
                Inst a; a.prog(progByName(cfg == 2 ? "PLS Breathing Gate" : "WTR Sync Drops"));
                a.set(P("Dream"), 0.0f);   // Dream is not block-size independent (1.35 and before; see docs/MANUAL.md)
                if (cfg == 1) a.set(iSync, 0.0f);
                if (cfg != 3)
                {
                    a.set(iM1S, chN(6, 16)); a.set(iM1D, chN(cfg == 2 ? 25 : 23, nDst));   // 1.57: Grav 2 (chN(4, 8) with 12)
                    a.set(iM1A, 0.8f);
                    a.set(P("Mod2 Src"), chN(3, 16)); a.set(P("Mod2 Dest"), chN(19, nDst)); a.set(P("Mod2 Depth"), 1.0f);
                    a.set(P("Mod3 Src"), chN(5, 16)); a.set(P("Mod3 Dest"), chN(cfg == 2 ? 24 : 21, nDst)); a.set(P("Mod3 Depth"), 1.0f);   // 1.57: the sources these resolved to with 12 (LFO 3, Grav 1)
                }
                // Pulse Gate / Pluck while playing is not block-size exact either (1.26, programs 69-70): Sine.
                if (cfg == 2) { a.set(P("Drone Voices"), chN(10, 13)); a.set(P("Pulse Shape"), 0.0f); }
                a.playing = cfg != 1; a.chord();
                std::vector<float> L, R; a.render(44100 * 4, L, R, bs);
                if (ref.empty()) ref = L;
                else if (L != ref)
                {
                    float md = 0.0f; size_t at = 0;
                    for (size_t i = 0; i < L.size(); ++i) if (std::fabs(L[i] - ref[i]) > md) { md = std::fabs(L[i] - ref[i]); if (!at) at = i; }
                    worst = std::max(worst, md);
                    if (md > 1.0e-6f) same = false;
                    printf("      config %d block %d differs: max %.3g (from sample %zu)\n", cfg, bs, md, at);
                }
            }
        }
        printf("      largest difference between block sizes: %.3g (float rounding of the water mixes / filters)\n", worst);
        CHECK(same, "blocks 128 / 37 / 512 / random: the same within 1e-6 (-120 dBFS; Water Sync, every kind of route, playing / stopped)");
    }
    {
        Inst a; a.prog(progByName("WTR Init"));
        a.set(iSync, chN(3, 5)); a.set(P("Drop Density"), 1.0f); a.set(P("Water Level"), 1.0f);
        a.set(P("Pulse"), 1.0f); a.set(P("Strum"), 1.0f); a.set(P("Drone Voices"), chN(10, 13));
        a.set(P("Tex Mix"), 1.0f); a.set(P("Formant Mix"), 1.0f); a.set(P("Reso Mix"), 1.0f);
        for (int s = 0; s < 8; ++s)
        {
            const int b = iM1S + 3 * s;
            { static const int k12[4] = {2, 3, 5, 6}; a.set(b, chN(k12[s & 3], 14)); }   // 1.57: what chN(1 + (s & 3), 8) gave with 12 sources
            a.set(b + 1, chN(18 + s, nDst)); a.set(b + 2, 1.0f);
        }
        for (int l = 0; l < 4; ++l) a.set(P(("LFO" + std::to_string(l + 1) + " Rate").c_str()), 1.0f);
        a.playing = true;
        for (int n = 0; n < 8; ++n) a.midi(0x90, (unsigned char)(40 + 5 * n), 127);
        std::vector<float> L, R; a.render(44100 * 60, L, R);
        printf("      60 s, every new route at 100 %% (5 Hz), all modules on, 8 notes: peak %.3f\n", peak(L));
        CHECK(finite(L) && finite(R) && peak(L) < 1.0f && peak(R) < 1.0f, "extremes: finite, below 0 dBFS");
    }

    // (8) The 1.36 programs: finite, unclipped, level-matched to Init.
    {
        auto lvl = [&](int p) { Inst a; a.prog(p); a.playing = true; a.chord(); std::vector<float> L, R; a.render(44100 * 8, L, R); return std::make_pair(eDb(L, R, 44100 * 3, L.size()), finite(L) && peak(L) < 1.0f); };
        const double i0 = lvl(0).first;
        bool ok = true;
        for (const char* pn : {"WTR Sync Drops", "MOV Vowel Tide", "TEX Scan Drift", "PLS Breathing Gate"})
        {
            const int p = progByName(pn);
            auto r = lvl(p);
            const double d = r.first - i0;
            printf("      %3d %-22s %+5.2f dB%s\n", p, pn, d, r.second ? "" : "  (not finite / clipped)");
            ok = ok && r.second && (levels || std::fabs(d) <= 2.0);
        }
        CHECK(ok, "1.36 programs: finite, unclipped, within +-2 dB of Init");
    }
    return finish();
}
