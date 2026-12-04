// 1.67 harness: the City stage (plan 2026-12-04, phase 3; NebulaCity.h) - seven beds, four events, the bus
// (Distance, City Tone, City Width), Mute City, Init Layer City.
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: citytest <nebula.dll> [<1.66 nebula_ref.dll> | -] [<scalar nebula.dll> | -] [cpu] [wav <folder>]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/citytest.cpp -o <tmp>/citytest.exe
// The scalar DLL (optional, a build with -DNEBULA_SCALAR: the arm32 path) must have another file name than the first.
//
// (1) layout: 9 parameters appended after Ens Mode (CITY, City Level, City Scene, City Tone, Event Rate, Event Mix,
//     Distance, City Width, Mute City), defaults (CITY Off, 70, Traffic, 50, 30, 50, 40, 70, not muted) and value
//     texts; Init Layer ends with City;
// (2) at rest: every City setting (and Mute City) with CITY Off changes nothing, bit for bit;
// (3) each City Scene alone (Event Rate 0) adds sound (> -45 dB re the drone), finite, unclipped; the seven scenes
//     differ (>= 3 dB in some band); the default sits within 8 dB of the Water stage; two runs are equal;
// (4) events: Event Rate 0 adds nothing to the beds (bit for bit with the events' lanes off); at Event Rate 100 each
//     part of Event Mix (0 / 30 / 65 / 100 %) adds sound, finite, unclipped; Event Rate 100 >= 3 dB more than 30;
// (5) the hum is tuned: Holo Hum at Cosmos Key 100 rings on the root (C2 65.4 Hz >= 10 dB over 50 Hz), at Cosmos
//     Key 0 on the 50 Hz mains (the other way round);
// (6) the bus: Distance Far >= 10 dB darker (4-12 kHz re 100-1000 Hz) than Close; City Tone 100 brighter than 0
//     (>= 6 dB); City Width 0 = mono (its side >= 25 dB below Width 100's: the difference of two renders also holds
//     the drone's stereo meeting the City in the tape stage, so an absolute side level would measure the tape);
// (7) the stage follows the drone: >= 40 dB down 8 s after the release;
// (8) Mute City: faded (< -60 dB re the drone 1 s after Mute Fade), no click; a scene recalls CITY but not Mute City;
//     Init Layer City puts the City settings back (CITY and City Level stay);
// (9) programs and projects: a program change sets City (Init: Off); project round trip; with the 1.66 reference: a
//     1.66 project loads City at its defaults; MUTATE (Mut Dir Darker) leans City Tone while CITY is on and leaves it
//     alone while it is off;
// (10) every scene with events: blocks 128 / 37 / random < -80 dB; the scalar build (arm32 path) within -80 dB of the
//     vector one; CITY on / off and a scene change without click; with "cpu": the cost of each scene, of the events
//     and of Crowd + events (Init with 8 notes, 10 s, best of BENCH_REPS = 7 rounds, pinned to CPU BENCH_CPU = 2),
//     vector and scalar;
// "wav <folder>": short renders to listen to (City alone = the render minus the same render without City; the
//     events alone = Event Rate 100 minus Event Rate 0), 16-bit stereo. Beds and events are raised to a -3 dBFS peak
//     (alone they are quiet: the real level is printed), the distance pair by one gain, the mix at its real level.
#include "nebharness.h"

static MainFn g_scalar = nullptr;

static double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }
static double rmsOf(const std::vector<float>& L, const std::vector<float>& R, size_t a, size_t b)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = a; i < b && i < L.size(); ++i) { s += (double)L[i] * L[i] + (double)R[i] * R[i]; ++n; }
    return n ? std::sqrt(s / (2.0 * (double)n)) : 0.0;
}
static std::vector<float> sub(const std::vector<float>& a, const std::vector<float>& b)
{
    std::vector<float> d(std::min(a.size(), b.size()));
    for (size_t i = 0; i < d.size(); ++i) d[i] = a[i] - b[i];
    return d;
}
static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, float gain)
{
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { printf("      cannot write %s\n", path.c_str()); return; }
    const uint32_t n = (uint32_t)L.size(), sr = (uint32_t)SR, bytes = n * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32(sr); u32(sr * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f); u32(bytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        // A 20 ms fade at both ends.
        const float fade = std::min(1.0f, std::min((float)i, (float)(n - 1 - i)) / (0.02f * (float)SR));
        const float l = std::max(-1.0f, std::min(1.0f, L[i] * gain * fade)), r = std::max(-1.0f, std::min(1.0f, R[i] * gain * fade));
        u16((uint16_t)(int16_t)std::lround(l * 32767.0f)); u16((uint16_t)(int16_t)std::lround(r * 32767.0f));
    }
    std::fclose(f);
}

static int iOn, iLvl, iScene, iTone, iRate, iMix, iDist, iWid, iMute, iEnsMode, iCosKey, iRevMix, iDlyMix, iInit;
static const char* kScenes[7] = {"Traffic", "Crowd", "Wind", "Holo Hum", "Plant", "Neon Buzz", "Rooftop"};

static void dry(Inst& a)
{
    a.prog(0);
    a.set(iRevMix, 0.0f); a.set(iDlyMix, 0.0f);
}
static void city(Inst& a, int scene, float rate)
{
    a.set(iOn, 1.0f); a.set(iScene, chN(scene, 7)); a.set(iRate, rate);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    loadDlls(argc, argv, "citytest <nebula.dll> [<1.66 nebula_ref.dll> | -] [<scalar nebula.dll> | -] [cpu] [wav <folder>]");
    bool cpu = false;
    std::string wav;
    for (int k = 3; k < argc; ++k)
    {
        if (!std::strcmp(argv[k], "cpu")) cpu = true;
        else if (!std::strcmp(argv[k], "wav") && k + 1 < argc) wav = argv[++k];
        else if (std::strcmp(argv[k], "-") != 0)
        {
            HMODULE h = LoadLibraryA(argv[k]);
            if (!h) { printf("cannot load %s\n", argv[k]); return 2; }
            g_scalar = (MainFn)GetProcAddress(h, "VSTPluginMain");
        }
    }
    iOn = P("CITY"); iLvl = P("City Level"); iScene = P("City Scene"); iTone = P("City Tone"); iRate = P("Event Rate");
    iMix = P("Event Mix"); iDist = P("Distance"); iWid = P("City Width"); iMute = P("Mute City"); iEnsMode = P("Ens Mode");
    iCosKey = P("Cosmos Key"); iRevMix = P("Rev Mix"); iDlyMix = P("Dly Mix"); iInit = P("Init Layer");
    const int S = (int)SR;

    // "wav": renders to listen to, then stop.
    if (!wav.empty())
    {
        auto cityOnly = [&](int scene, float rate, float mix, float dist, int secs, bool eventsOnly, std::vector<float>& L, std::vector<float>& R) {
            Inst a; a.prog(0); city(a, scene, rate); a.set(iMix, mix); a.set(iDist, dist); a.set(iLvl, 1.0f); a.chord();
            Inst b; b.prog(0);
            if (eventsOnly) { city(b, scene, 0.0f); b.set(iMix, mix); b.set(iDist, dist); b.set(iLvl, 1.0f); }
            b.chord();
            std::vector<float> aL, aR, bL, bR; a.render(S * secs, aL, aR); b.render(S * secs, bL, bR);
            L = sub(aL, bL); R = sub(aR, bR);
        };
        for (int s = 0; s < 7; ++s)
        {
            std::vector<float> L, R; cityOnly(s, 0.0f, 0.5f, 0.4f, 12, false, L, R);
            std::string name = kScenes[s];
            for (auto& c : name) if (c == ' ') c = '_';
            const std::string p = wav + "/bed_" + std::to_string(s + 1) + "_" + name + ".wav";
            writeWav(p, L, R, (float)(0.708 / std::max(1.0e-6, (double)std::max(peak(L), peak(R)))));
            printf("      %s  (real level %.1f dB RMS, peak %.3f)\n", p.c_str(), db(rmsOf(L, R, 0, L.size())), std::max(peak(L), peak(R)));
        }
        const struct { float mix; const char* name; } evs[4] = {{0.0f, "Metal_Clink"}, {0.3f, "Zap"}, {0.65f, "Flame"}, {1.0f, "Siren"}};
        for (int e = 0; e < 4; ++e)
        {
            std::vector<float> L, R; cityOnly(0, 1.0f, evs[e].mix, 0.3f, 30, true, L, R);
            const std::string p = wav + "/event_" + std::to_string(e + 1) + "_" + evs[e].name + ".wav";
            writeWav(p, L, R, (float)(0.708 / std::max(1.0e-6, (double)std::max(peak(L), peak(R)))));
            printf("      %s  (real level %.1f dB RMS, peak %.3f)\n", p.c_str(), db(rmsOf(L, R, 0, L.size())), std::max(peak(L), peak(R)));
        }
        // Distance: the Traffic scene close and far; the whole thing with the drone (Init) for a sense of level.
        double dGain = 1.0;
        for (int d = 0; d < 2; ++d)
        {
            std::vector<float> L, R; cityOnly(0, 0.5f, 0.5f, d ? 1.0f : 0.0f, 12, false, L, R);
            const std::string p = wav + (d ? "/distance_far.wav" : "/distance_close.wav");
            if (d == 0) dGain = 0.708 / std::max(1.0e-6, (double)std::max(peak(L), peak(R)));
            writeWav(p, L, R, (float)dGain);
            printf("      %s\n", p.c_str());
        }
        {
            Inst a; a.prog(0); city(a, 0, 0.3f); a.chord();
            std::vector<float> L, R; a.render(S * 20, L, R);
            const std::string p = wav + "/mix_Init_with_City_defaults.wav";
            writeWav(p, L, R, 1.0f);
            printf("      %s\n", p.c_str());
        }
        return 0;
    }

    // (1) Layout, defaults, texts.
    {
        Inst a; a.prog(0);
        CHECK(iOn == iEnsMode + 1 && iWid == iEnsMode + 8 && iMute == iEnsMode + 9 && a.e->numParams == iEnsMode + 10,
              "9 parameters appended after Ens Mode (CITY .. City Width), Mute City last");
        const bool def = a.get(iOn) == 0.0f && std::fabs(a.get(iLvl) - 0.7f) < 1e-6f && a.get(iScene) == 0.0f
                         && std::fabs(a.get(iTone) - 0.5f) < 1e-6f && std::fabs(a.get(iRate) - 0.3f) < 1e-6f
                         && std::fabs(a.get(iMix) - 0.5f) < 1e-6f && std::fabs(a.get(iDist) - 0.4f) < 1e-6f
                         && std::fabs(a.get(iWid) - 0.7f) < 1e-6f && a.get(iMute) == 0.0f;
        CHECK(def, "defaults: CITY Off, Level 70, Scene Traffic, Tone 50, Event Rate 30, Event Mix 50, Distance 40, Width 70, not muted");
        const std::string t0 = a.textNow(iOn), t1 = a.textNow(iScene), t2 = a.textNow(iTone), t3 = a.textNow(iRate),
                          t4 = a.textNow(iMix), t5 = a.textNow(iDist), t6 = a.textNow(iWid), t7 = a.textNow(iMute);
        printf("      texts: %s | %s | %s | %s | %s | %s | %s | %s\n", t0.c_str(), t1.c_str(), t2.c_str(), t3.c_str(),
               t4.c_str(), t5.c_str(), t6.c_str(), t7.c_str());
        a.set(iOn, 1.0f); a.set(iScene, chN(5, 7)); a.set(iDist, 0.9f); a.set(iRate, 0.0f); a.set(iMix, 1.0f); a.set(iWid, 0.0f);
        const std::string u0 = a.text(iOn), u1 = a.text(iScene), u2 = a.text(iDist), u3 = a.text(iRate), u4 = a.text(iMix), u5 = a.text(iWid);
        printf("      texts: %s | %s | %s | %s | %s | %s\n", u0.c_str(), u1.c_str(), u2.c_str(), u3.c_str(), u4.c_str(), u5.c_str());
        CHECK(t0 == "Off" && t1 == "Traffic: street" && t2 == "Flat" && t3.find("Some") == 0 && t4.find("Mixed") == 0
              && t5.find("Street") == 0 && t6.find("Wide") == 0 && t7 == "Off" && u0 == "On: alive" && u1 == "Neon: signs"
              && u2.find("Far") == 0 && u3 == "Off" && u4.find("Alarm") == 0 && u5 == "Mono",
              "value texts: Off, Traffic: street, Flat, Some 30 %, Mixed 50 %, Street 40 %, Wide 70 %; On: alive, Neon: signs, Far, Off, Alarm, Mono");
        a.set(iInit, 1.0f);
        a.set(iInit, chN(7, 8));
        const std::string ti = a.textNow(iInit);
        printf("      Init Layer pad 7: %s\n", ti.c_str());
        CHECK(a.e->numParams > iInit && ti.find("City") == 0, "Init Layer has 8 choices, the last one City");
    }

    // (2) At rest: every City setting with CITY Off changes nothing.
    {
        Inst a, b; dry(a); dry(b);
        b.set(iLvl, 1.0f); b.set(iScene, chN(4, 7)); b.set(iTone, 0.9f); b.set(iRate, 1.0f); b.set(iMix, 0.1f);
        b.set(iDist, 1.0f); b.set(iWid, 0.1f); b.set(iMute, 1.0f);
        a.playing = b.playing = true;
        a.chord(); b.chord();
        std::vector<float> aL, aR, bL, bR;
        a.render(S * 3, aL, aR); b.render(S * 3, bL, bR);
        CHECK(aL == bL && aR == bR, "CITY Off: every City setting (and Mute City) changes nothing, bit for bit");
    }

    // Reference: Init dry, CITY off.
    std::vector<float> oL, oR;
    { Inst a; dry(a); a.chord(); a.render(S * 6, oL, oR); }
    const double drone = db(rmsOf(oL, oR, S, S * 6));

    // (3) Each scene adds sound; they differ; the default near the Water stage; deterministic.
    {
        bool allOk = true;
        static const double kBands[6][2] = {{30, 120}, {120, 400}, {400, 1200}, {1200, 3000}, {3000, 7000}, {7000, 16000}};
        double sp[7][6];
        for (int s = 0; s < 7; ++s)
        {
            Inst a; dry(a); city(a, s, 0.0f); a.chord();
            std::vector<float> L, R; a.render(S * 6, L, R);
            const auto dL = sub(L, oL), dR = sub(R, oR);
            const double add = db(rmsOf(dL, dR, S * 2, S * 6)) - drone;
            for (int k = 0; k < 6; ++k) sp[s][k] = band(dL, dR, (size_t)(S * 3), 8192, kBands[k][0], kBands[k][1]);
            printf("      %-10s %.1f dB re the drone, peak %.3f; bands %.0f %.0f %.0f %.0f %.0f %.0f dB\n", kScenes[s], add,
                   std::max(peak(L), peak(R)), sp[s][0], sp[s][1], sp[s][2], sp[s][3], sp[s][4], sp[s][5]);
            allOk = allOk && add > -45.0 && finite(L) && finite(R) && peak(L) < 1.0f && peak(R) < 1.0f;
        }
        CHECK(allOk, "each City Scene alone adds sound (> -45 dB re the drone), finite, unclipped");
        bool differ = true;
        for (int s = 0; s < 7; ++s)
            for (int t = s + 1; t < 7; ++t)
            {
                // Compare the shapes (each spectrum re its own loudest band).
                double ms = -1e9, mt = -1e9, best = 0.0;
                for (int k = 0; k < 6; ++k) { ms = std::max(ms, sp[s][k]); mt = std::max(mt, sp[t][k]); }
                for (int k = 0; k < 6; ++k) best = std::max(best, std::fabs((sp[s][k] - ms) - (sp[t][k] - mt)));
                if (best < 3.0) { printf("      %s and %s sound alike (%.1f dB)\n", kScenes[s], kScenes[t], best); differ = false; }
            }
        CHECK(differ, "the seven scenes differ (spectral shapes >= 3 dB apart in some band)");
        Inst c, d; dry(c); dry(d); c.set(iOn, 1.0f); d.set(iOn, 1.0f); c.chord(); d.chord();
        std::vector<float> cL, cR, dL, dR; c.render(S * 6, cL, cR); d.render(S * 6, dL, dR);
        CHECK(cL == dL && cR == dR, "deterministic: two runs of CITY on are equal");
        const double cty = db(rmsOf(sub(cL, oL), sub(cR, oR), S * 2, S * 6)) - drone;
        Inst w; dry(w); w.set(P("WATER"), 1.0f); w.chord();
        std::vector<float> wL, wR; w.render(S * 6, wL, wR);
        const double wat = db(rmsOf(sub(wL, oL), sub(wR, oR), S * 2, S * 6)) - drone;
        printf("      default mix: City %.1f dB, Water %.1f dB re the drone\n", cty, wat);
        CHECK(std::fabs(cty - wat) < 8.0 && peak(cL) < 1.0f, "CITY at its defaults sits within 8 dB of the Water stage");
    }

    // (4) Events.
    {
        Inst a; dry(a); city(a, 0, 0.0f); a.set(iMix, 0.0f); a.chord();
        Inst b; dry(b); city(b, 0, 0.0f); b.set(iMix, 1.0f); b.chord();
        std::vector<float> aL, aR, bL, bR; a.render(S * 4, aL, aR); b.render(S * 4, bL, bR);
        CHECK(aL == bL && aR == bR, "Event Rate 0: Event Mix changes nothing (no event plays), bit for bit");
        Inst base; dry(base); city(base, 0, 0.0f); base.chord();
        std::vector<float> zL, zR; base.render(S * 30, zL, zR);
        const double bed = db(rmsOf(sub(zL, oL), sub(zR, oR), S * 2, S * 6));
        const float mixes[4] = {0.0f, 0.3f, 0.65f, 1.0f};
        const char* mn[4] = {"Metal (clinks, zaps)", "Sparks (zaps)", "Fire (flames)", "Alarm (sirens)"};
        bool allOk = true;
        double e100 = 0.0;
        for (int m = 0; m < 4; ++m)
        {
            Inst e; dry(e); city(e, 0, 1.0f); e.set(iMix, mixes[m]); e.chord();
            std::vector<float> L, R; e.render(S * 30, L, R);
            const auto dL = sub(L, zL), dR = sub(R, zR);
            const double ev = db(rmsOf(dL, dR, 0, dL.size()));
            if (m == 1) e100 = ev;
            printf("      Event Mix %3.0f %% %-22s events %.1f dB re the bed, peak %.3f\n", mixes[m] * 100.0f, mn[m], ev - bed,
                   std::max(peak(L), peak(R)));
            allOk = allOk && ev - bed > -40.0 && finite(L) && peak(L) < 1.0f && peak(R) < 1.0f;
        }
        CHECK(allOk, "Event Rate 100: every part of Event Mix adds events (> -40 dB re the bed), finite, unclipped");
        Inst e; dry(e); city(e, 0, 0.3f); e.set(iMix, 0.3f); e.chord();
        std::vector<float> L, R; e.render(S * 30, L, R);
        const double e30 = db(rmsOf(sub(L, zL), sub(R, zR), 0, L.size()));
        printf("      Event Rate 30 vs 100 (Sparks): %.1f vs %.1f dB\n", e30, e100);
        CHECK(e100 - e30 >= 3.0, "Event Rate 100 gives more events than 30 (>= 3 dB)");
    }

    // (5) The hum is tuned: Holo Hum on the root (C: C2 = 65.41 Hz) or on the 50 Hz mains.
    {
        auto hum = [&](float key, double& on, double& mains) {
            Inst a; dry(a); a.set(P("Root"), 0.0f); city(a, 3, 0.0f); a.set(iCosKey, key); a.set(iLvl, 1.0f); a.chord();
            std::vector<float> L, R; a.render(S * 5, L, R);
            const auto dL = sub(L, oL), dR = sub(R, oR);
            on = tone(dL, dR, (size_t)(S * 2), 32768, 65.41); mains = tone(dL, dR, (size_t)(S * 2), 32768, 50.0);
        };
        double t1, m1, t0, m0;
        hum(1.0f, t1, m1); hum(0.0f, t0, m0);
        printf("      Cosmos Key 100: root %.1f dB, 50 Hz %.1f dB; Cosmos Key 0: root %.1f dB, 50 Hz %.1f dB\n", t1, m1, t0, m0);
        CHECK(t1 - m1 >= 10.0 && m0 - t0 >= 10.0, "Holo Hum sits on the root at Cosmos Key 100, on the 50 Hz mains at 0 (>= 10 dB)");
    }

    // (6) The bus (Ensemble 0: its chorus would widen a mono City).
    {
        std::vector<float> eL, eR;
        { Inst a; dry(a); a.set(P("Ensemble"), 0.0f); a.chord(); a.render(S * 6, eL, eR); }
        auto run = [&](float dist, float tone_, float wid, std::vector<float>& L, std::vector<float>& R) {
            Inst a; dry(a); a.set(P("Ensemble"), 0.0f); city(a, 0, 0.0f); a.set(iDist, dist); a.set(iTone, tone_); a.set(iWid, wid); a.chord();
            std::vector<float> aL, aR; a.render(S * 6, aL, aR);
            L = sub(aL, eL); R = sub(aR, eR);
        };
        std::vector<float> nL, nR, fL, fR;
        run(0.0f, 0.5f, 0.7f, nL, nR); run(1.0f, 0.5f, 0.7f, fL, fR);
        auto tilt = [&](const std::vector<float>& L, const std::vector<float>& R) {
            return band(L, R, (size_t)(S * 3), 8192, 4000, 12000) - band(L, R, (size_t)(S * 3), 8192, 100, 1000);
        };
        const double dn = tilt(nL, nR), df = tilt(fL, fR);
        printf("      Distance Close: top %.1f dB, Far: top %.1f dB (re 100-1000 Hz)\n", dn, df);
        CHECK(dn - df >= 10.0, "Distance Far is darker than Close (>= 10 dB less 4-12 kHz)");
        std::vector<float> bL, bR, kL, kR;
        run(0.3f, 0.0f, 0.7f, kL, kR); run(0.3f, 1.0f, 0.7f, bL, bR);
        const double tk = tilt(kL, kR), tb = tilt(bL, bR);
        printf("      City Tone 0: %.1f dB, 100: %.1f dB\n", tk, tb);
        CHECK(tb - tk >= 6.0, "City Tone 100 is brighter than 0 (>= 6 dB)");
        auto side = [&](float wid) {
            std::vector<float> mL, mR;
            run(0.6f, 0.5f, wid, mL, mR);
            double sm = 0.0, ss = 0.0;
            for (size_t i = (size_t)S; i < mL.size(); ++i) { const double m = 0.5 * (mL[i] + mR[i]), s = 0.5 * (mL[i] - mR[i]); sm += m * m; ss += s * s; }
            return 10.0 * std::log10(ss / sm + 1e-30);
        };
        // What is left at Width 0 is the drone's stereo meeting the City in the tape stage (the difference of two
        // renders is not exactly the City): compare with Width 100.
        const double s0 = side(0.0f), s1 = side(1.0f);
        printf("      City Width 0: side %.1f dB re mid, Width 100: %.1f dB\n", s0, s1);
        CHECK(s1 - s0 >= 25.0, "City Width 0 is mono (side >= 25 dB below Width 100)");
    }

    // (7) Follows the drone.
    {
        Inst a; dry(a); city(a, 4, 0.0f); a.chord(); a.run(S * 3); a.chordOff();
        Inst b; dry(b); b.chord(); b.run(S * 3); b.chordOff();
        std::vector<float> aL, aR, bL, bR; a.render(S * 10, aL, aR); b.render(S * 10, bL, bR);
        const auto dL = sub(aL, bL), dR = sub(aR, bR);
        const double e0 = db(rmsOf(dL, dR, 0, S / 4)), e1 = db(rmsOf(dL, dR, (size_t)(8 * S), (size_t)(9 * S)));
        printf("      after the release: %.1f dB, 8 s later %.1f dB\n", e0, e1);
        CHECK(e1 - e0 < -40.0, "after the notes are released the stage fades (>= 40 dB down in 8 s)");
    }

    // (8) Mute City, scenes, Init Layer.
    {
        Inst a; dry(a); city(a, 0, 0.0f); a.chord(); a.run(S * 2);
        a.set(iMute, 1.0f);
        std::vector<float> L, R; a.render(S * 7, L, R);
        Inst b; dry(b); city(b, 0, 0.0f); b.chord(); b.run(S * 2);
        std::vector<float> L0, R0; b.render(S * 7, L0, R0);
        Inst c; dry(c); c.chord(); c.run(S * 2);
        std::vector<float> cL, cR; c.render(S * 7, cL, cR);
        const double res = db(rmsOf(sub(L, cL), sub(R, cR), (size_t)(3 * S), (size_t)(4 * S))) - drone;
        printf("      muted: 1 s after the fade %.1f dB re the drone from CITY off; largest step %.4f (unmuted %.4f)\n",
               res, maxStep(L, 0, L.size()), maxStep(L0, 0, L0.size()));
        CHECK(res < -60.0, "Mute City: faded in Mute Fade");
        CHECK(maxStep(L, 0, L.size()) <= 1.6f * maxStep(L0, 0, L0.size()) + 1e-4f, "Mute City fades without click");
        Inst e; e.prog(0); e.run(B);
        const int iSc = P("Scene"), iStore = P("STORE"), iGl = P("Scene Glide");
        e.set(iGl, 0.0f); e.set(iStore, 1.0f); e.set(iSc, chN(1, 9)); e.run(B);
        e.set(iMute, 1.0f); e.set(iOn, 1.0f); e.set(iDist, 0.9f); e.run(B);
        e.set(iSc, chN(1, 9)); e.run(B * 4);
        CHECK(e.get(iMute) == 1.0f && e.get(iOn) == 0.0f && std::fabs(e.get(iDist) - 0.4f) < 1e-6f,
              "a scene recalls CITY and Distance (the sound) but not Mute City (live)");
        Inst f; f.prog(0); f.set(iOn, 1.0f); f.set(iLvl, 0.5f); f.set(iDist, 0.9f); f.set(iTone, 0.1f); f.set(iScene, chN(6, 7));
        f.set(P("Whistlers"), 0.9f); f.run(B);
        f.set(iInit, chN(7, 8)); f.run(B);
        const std::string t = f.text(iInit);
        CHECK(f.get(iOn) == 1.0f && std::fabs(f.get(iLvl) - 0.5f) < 1e-6f && std::fabs(f.get(iDist) - 0.4f) < 1e-6f
              && std::fabs(f.get(iTone) - 0.5f) < 1e-6f && f.get(iScene) == 0.0f && std::fabs(f.get(P("Whistlers")) - 0.9f) < 1e-6f
              && f.get(iInit) == 0.0f && t == "City reset",
              "Init Layer City: the City settings back to their defaults (CITY, City Level and Cosmos kept), \"City reset\"");
    }

    // (9) Programs, project, MUTATE.
    {
        Inst b; b.prog(0); b.set(iOn, 1.0f); b.set(iDist, 0.9f); b.run(B); b.prog(1); b.run(B); b.prog(0); b.run(B);
        CHECK(b.get(iOn) == 0.0f && std::fabs(b.get(iDist) - 0.4f) < 1e-6f, "a program change sets the program's City (Init: Off, defaults)");
        Inst c; c.prog(0);
        c.set(iOn, 1.0f); c.set(iLvl, 0.33f); c.set(iScene, chN(3, 7)); c.set(iTone, 0.2f); c.set(iRate, 0.8f); c.set(iMix, 0.9f);
        c.set(iDist, 0.75f); c.set(iWid, 0.25f); c.set(iMute, 1.0f); c.run(B);
        auto ch = c.chunk();
        Inst d; d.load(ch); d.run(B);
        bool same = true;
        for (int i = iOn; i <= iMute; ++i) same = same && std::fabs(d.get(i) - c.get(i)) < 1e-6f;
        CHECK(same, "project round trip: every City value and Mute City come back");
        if (g_ref)
        {
            Inst r(g_ref); r.prog(0); r.run(B);
            auto rc = r.chunk();
            Inst e; e.set(iOn, 1.0f); e.set(iDist, 0.9f); e.set(iMute, 1.0f); e.load(rc); e.run(B);
            Inst f;
            bool d0 = true;
            for (int i = iOn; i <= iMute; ++i) d0 = d0 && std::fabs(e.get(i) - f.get(i)) < 1e-6f;
            CHECK(d0, "a 1.66 project loads every City parameter at its default (Off)");
        }
        else printf("      (no 1.66 reference: old-project check skipped)\n");
        const int iMut = P("MUTATE"), iAmt = P("Mutate Amt"), iDir = P("Mut Dir");
        Inst m; m.prog(0); m.set(iOn, 1.0f); m.set(iAmt, 1.0f); m.set(iDir, chN(1, 6)); m.run(B);
        m.set(iMut, 1.0f); m.run(B); m.set(iMut, 0.0f); m.run(B);
        Inst n; n.prog(0); n.set(iAmt, 1.0f); n.set(iDir, chN(1, 6)); n.run(B);
        n.set(iMut, 1.0f); n.run(B); n.set(iMut, 0.0f); n.run(B);
        printf("      MUTATE Darker: City Tone %.0f %% (CITY on), %.0f %% (CITY off); Distance %.0f %%\n",
               m.get(iTone) * 100.0f, n.get(iTone) * 100.0f, m.get(iDist) * 100.0f);
        CHECK(m.get(iTone) < 0.45f && m.get(iDist) > 0.45f && std::fabs(n.get(iTone) - 0.5f) < 1e-6f && std::fabs(n.get(iDist) - 0.4f) < 1e-6f,
              "MUTATE Darker leans City Tone down and Distance away while CITY is on, leaves them while it is off");
    }

    // (10) Block sizes, the scalar path, clicks, CPU.
    {
        bool ok = true, sc = true;
        double worst = -1e9, worstSc = -1e9;
        for (int s = 0; s < 7; ++s)
        {
            auto run = [&](MainFn fn, int bs, std::vector<float>& L, std::vector<float>& R) {
                Inst a(fn); dry(a); city(a, s, 1.0f); a.set(iMix, (float)s / 6.0f); a.set(iDist, 0.8f); a.chord(); a.render(S * 5, L, R, bs);
            };
            std::vector<float> L1, R1, L2, R2, L3, R3; run(nullptr, 128, L1, R1); run(nullptr, 37, L2, R2); run(nullptr, -1, L3, R3);
            const double sig = db(rmsOf(L1, R1, 0, L1.size()));
            const double d2 = db(rmsOf(sub(L1, L2), sub(R1, R2), 0, L1.size())) - sig, d3 = db(rmsOf(sub(L1, L3), sub(R1, R3), 0, L1.size())) - sig;
            worst = std::max(worst, std::max(d2, d3));
            ok = ok && d2 < -80.0 && d3 < -80.0 && finite(L1) && peak(L1) < 1.0f;
            if (g_scalar)
            {
                std::vector<float> L4, R4; run(g_scalar, 128, L4, R4);
                const double d4 = db(rmsOf(sub(L1, L4), sub(R1, R4), 0, L1.size())) - sig;
                worstSc = std::max(worstSc, d4);
                sc = sc && d4 < -80.0;
            }
        }
        printf("      every scene with events, blocks 128 vs 37 / random: worst %.1f dB re the signal\n", worst);
        CHECK(ok, "every scene with events: block-size independent (< -80 dB), finite, unclipped");
        if (g_scalar)
        {
            printf("      scalar build (arm32 path) vs vector build: worst %.1f dB re the signal\n", worstSc);
            CHECK(sc, "the scalar path (arm32) renders what the vector path renders (< -80 dB)");
        }
        else printf("      (no scalar build: arm32-path check skipped)\n");
        // CITY on / off / on and a scene change while it plays.
        Inst a; dry(a); a.chord(); a.run(S * 2);
        std::vector<float> L, R, P0, Q0;
        a.set(iOn, 1.0f); a.render(S, L, R); a.set(iOn, 0.0f); a.render(S, L, R);
        a.set(iOn, 1.0f); a.render(S, L, R); a.set(iScene, chN(4, 7)); a.render(S * 2, L, R); a.set(iScene, chN(1, 7)); a.render(S * 2, L, R);
        Inst b; dry(b); b.chord(); b.run(S * 2); b.render(S * 7, P0, Q0);
        printf("      CITY on / off / on, scene changes: largest step %.4f (plain %.4f)\n", maxStep(L, 0, L.size()), maxStep(P0, 0, P0.size()));
        CHECK(maxStep(L, 0, L.size()) <= 1.6f * maxStep(P0, 0, P0.size()) + 1e-4f, "CITY on / off and scene changes without click");
    }
    if (cpu)
    {
        struct Arg { MainFn fn; int what; };
        auto job = [](void* p) {
            const Arg* g = (const Arg*)p;
            Inst a(g->fn); a.prog(0); a.playing = true;
            const int w = g->what;
            if (w >= 1 && w <= 7) { a.set(iOn, 1.0f); a.set(iScene, chN(w - 1, 7)); a.set(iRate, 0.0f); }
            if (w == 8) { a.set(iOn, 1.0f); a.set(iScene, 0.0f); a.set(iRate, 1.0f); }
            if (w == 9) { a.set(iOn, 1.0f); a.set(iScene, chN(1, 7)); a.set(iRate, 1.0f); a.set(iDist, 0.9f); }
            a.midi(0x90, 36, 100); a.midi(0x90, 43, 100); a.midi(0x90, 48, 100); a.midi(0x90, 55, 100);
            a.midi(0x90, 60, 100); a.midi(0x90, 64, 100); a.midi(0x90, 67, 100); a.midi(0x90, 72, 100);
            a.run((int)SR * 10);
        };
        const char* names[10] = {"plain", "Traffic", "Crowd", "Wind", "Holo Hum", "Plant", "Neon Buzz", "Rooftop", "Traffic + events",
                                 "Crowd + events, Far"};
        const int pin = std::getenv("BENCH_CPU") ? std::max(0, std::atoi(std::getenv("BENCH_CPU"))) : 2;
        SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << pin);
        for (int pass = 0; pass < (g_scalar ? 2 : 1); ++pass)
        {
            MainFn fn = pass == 0 ? g_main : g_scalar;
            double t[10];
            for (int k = 0; k < 10; ++k) t[k] = 1e9;
            const int reps = std::getenv("BENCH_REPS") ? std::max(1, std::atoi(std::getenv("BENCH_REPS"))) : 7;
            for (int r = 0; r < reps; ++r)
                for (int k = 0; k < 10; ++k) { Arg g{fn, k}; t[k] = std::min(t[k], secondsOf(job, &g)); }
            printf("      CPU 10 s, %s build (Init, 8 voices): plain %.3f s\n", pass == 0 ? "vector (arm64 path)" : "scalar (arm32 path)", t[0]);
            double worst = 0.0;
            for (int k = 1; k < 10; ++k) { printf("        %-20s x%.3f\n", names[k], t[k] / t[0]); worst = std::max(worst, t[k] / t[0]); }
            // Loose bound (desktop timing is noisy): a guard against a per-sample mistake, not a measurement.
            CHECK(worst <= 1.3, pass == 0 ? "CPU vector path (desktop): every scene, with events too, <= x1.3 the plain drone"
                                          : "CPU scalar path (desktop): every scene, with events too, <= x1.3 the plain drone");
        }
    }
    return finish();
}
