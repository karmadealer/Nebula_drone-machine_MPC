// uitest - Nebula 1.63 UI pack checks (plan 2026-12-03, phase 3a): Init Layer (MIXER pad row), the live
// status texts (mutes fading, MUTATE / COLLAPSE waiting for the bar), the XY pad's assignment per family
// and the TOUR programs. Desktop, no MPC. See tests/README.md.
//
//   uitest <nebula.dll>
#include "nebharness.h"

static int progByName(Inst& a, const char* nm)
{
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == nm) return p;
    return -1;
}
static bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "uitest <nebula.dll>");
    const int iInit = P("Init Layer"), iMuteCos = P("Mute Cosmos"), iMuteW = P("Mute Water");
    const int iXyX = P("XY X"), iXyY = P("XY Y"), iQuant = P("Quantize"), iMut = P("MUTATE"), iCol = P("COLLAPSE");

    // (1) Layout, default, text.
    {
        Inst a; a.prog(0);
        CHECK(iInit == iMuteCos + 1 && iInit == 385 && a.e->numParams >= iInit + 1, "Init Layer appended after Mute Cosmos (385; 1.64: the extras follow it)");
        const std::string t = a.text(iInit);
        printf("      Init Layer default: %.3f \"%s\"\n", a.get(iInit), t.c_str());
        CHECK(a.get(iInit) == 0.0f && t == "Tap a layer", "default None, text \"Tap a layer\"");
    }

    // (2) Init Layer: each pad resets its layer's settings, keeps the switch / level, touches nothing else.
    {
        struct Case { int k; const char* name; const char* changed; float to; const char* keep1; float keepV1; const char* keep2; float keepV2; };
        const Case cs[7] = {   // 1.67: + City (Init Layer has 8 choices)
            {1, "Water",   "Submerge",     0.8f, "WATER",       1.0f,  "Water Level",  0.3f},
            {2, "Stars",   "Star Density", 0.9f, "CONSTELL",    1.0f,  "Star Level",   0.2f},
            {3, "Grain",   "Grain Spray",  0.9f, "Grain Mix",   0.6f,  nullptr,        0.0f},
            {4, "Strings", "Str Detune",   0.9f, "Str Mix",     0.5f,  nullptr,        0.0f},
            {5, "Texture", "Tex Scan",     0.9f, "Tex Mix",     0.5f,  "Texture",      0.25f},
            {6, "Cosmos",  "Whistlers",    0.9f, "COSMOS",      1.0f,  "Cosmos Level", 0.3f},
            {7, "City",    "Event Rate",   0.9f, "CITY",        1.0f,  "City Level",   0.3f},
        };
        const int iOther = P("Cutoff");
        for (const Case& c : cs)
        {
            Inst a; a.prog(0); a.chord(); a.run(B);
            const int ic = P(c.changed), k1 = P(c.keep1), k2 = c.keep2 ? P(c.keep2) : -1;
            const float def = a.get(ic);
            a.set(k1, c.keepV1); if (k2 >= 0) a.set(k2, c.keepV2);
            a.set(ic, c.to); a.set(iOther, 0.3f);
            // a second parameter of a different layer: never touched
            const int foreign = P(c.k == 1 ? "Star Density" : "Submerge");
            a.set(foreign, 0.77f);
            a.run(B);
            a.set(iInit, chN(c.k, 8));
            a.run(B);
            const std::string t = a.textNow(iInit);
            char msg[256];
            printf("      Init %s: %s %.3f -> %.3f (default %.3f), kept %.3f%s, Init Layer %.3f \"%s\"\n", c.name, c.changed, c.to,
                   a.get(ic), def, a.get(k1), k2 >= 0 ? " and kept" : "", a.get(iInit), t.c_str());
            std::snprintf(msg, sizeof msg, "Init %s: %s back to its default, %s%s%s kept, other layers and Cutoff untouched", c.name,
                          c.changed, c.keep1, c.keep2 ? " / " : "", c.keep2 ? c.keep2 : "");
            CHECK(a.get(ic) == def && a.get(k1) == c.keepV1 && (k2 < 0 || a.get(k2) == c.keepV2)
                  && a.get(foreign) == 0.77f && a.get(iOther) == 0.3f, msg);
            std::snprintf(msg, sizeof msg, "Init %s: the pad row goes back to None, text \"%s reset\"", c.name, c.name);
            CHECK(a.get(iInit) == 0.0f && t == std::string(c.name) + " reset", msg);
        }
        // A tap on a layer at its defaults changes nothing: bit-identical output.
        Inst a, b; a.prog(0); b.prog(0); a.chord(); b.chord();
        std::vector<float> L1, R1, L2, R2;
        a.render((int)SR, L1, R1); b.render((int)SR, L2, R2);
        for (int k = 1; k <= 7; ++k) b.set(iInit, chN(k, 8));
        a.render((int)(SR * 2), L1, R1); b.render((int)(SR * 2), L2, R2);
        CHECK(L1 == L2 && R1 == R2, "Init Layer on layers at their defaults: bit-identical output");
        // Not in the program: a program change keeps None.
        b.prog(3); b.run(B);
        CHECK(b.get(iInit) == 0.0f, "a program change leaves Init Layer at None");
    }

    // (3) Live texts: a mute fading, then settled; back in.
    {
        Inst a; a.prog(0); a.chord(); a.run(B);
        a.set(iMuteW, 1.0f); a.run((int)(SR * 0.5));
        const std::string f1 = a.textNow(iMuteW);
        a.run((int)(SR * 2.0));
        const std::string f2 = a.textNow(iMuteW);
        a.set(iMuteW, 0.0f); a.run((int)(SR * 0.5));
        const std::string f3 = a.textNow(iMuteW);
        a.run((int)(SR * 2.0));
        const std::string f4 = a.textNow(iMuteW);
        printf("      Mute Water (Mute Fade 2 s): \"%s\" -> \"%s\", off: \"%s\" -> \"%s\"\n", f1.c_str(), f2.c_str(), f3.c_str(), f4.c_str());
        CHECK(f1 == "Fading" && f2 == "On" && f3 == "Back in" && f4 == "Off", "mute texts: Fading -> On, Back in -> Off");
    }
    // MUTATE / COLLAPSE pressed mid-bar while the MPC plays with Quantize 1 Bar: "Next bar", then their own texts.
    {
        Inst a; a.prog(0); a.chord();
        a.set(iQuant, chN(1, 5));
        a.playing = true; a.ppq = 0.0;
        a.run((int)(SR * 0.5));
        a.set(iMut, 1.0f); a.set(iCol, 1.0f); a.run(B);
        const std::string m1 = a.textNow(iMut), c1 = a.textNow(iCol);
        a.run((int)(SR * 1.7));
        const std::string m2 = a.textNow(iMut), c2 = a.textNow(iCol);
        printf("      MUTATE / COLLAPSE mid-bar: \"%s\" / \"%s\", after the bar: \"%s\" / \"%s\"\n", m1.c_str(), c1.c_str(), m2.c_str(), c2.c_str());
        CHECK(m1 == "Next bar" && c1 == "Next bar", "a quantized MUTATE / COLLAPSE says \"Next bar\" while it waits");
        CHECK(m2 != "Next bar" && c2 != "Next bar", "after the bar line they say their own state again");
    }

    // (4) XY pad per family (the XY X / XY Y texts name what they move).
    {
        struct Fam { const char* prog; const char* x; const char* y; };
        const Fam fs[] = {
            {"COS Deep Space Drone", "Bright", "Reverb"}, {"WTR Raindrops", "Water", "Reverb"}, {"GRN Stardust Cloud", "Grain", "Spray"},
            {"TEX Choir Veil", "Texture", "Reverb"}, {"SYM Taraf Dawn", "Strings", "Ring"}, {"PLS Heartbeat Nebula", "Pulse", "Reverb"},
            {"ARP Harp of Saturn", "Strum", "Reverb"}, {"SHM Fifth Heaven", "Shine", "Reverb"}, {"FLT Comb Cathedral", nullptr, "Reso"},
            {"MOV Gravity Well", nullptr, "Wide"}, {"BHL Slow Fall", "Horizon", "Reverb"}, {"TOUR Euclid Sky", "Water", "Reverb"},
            {"TOUR Arp Steps", "Strum", "Reverb"}, {"TOUR Step Cloud", "Grain", "Spray"}, {"TOUR Black Hole", "Horizon", "Reverb"},
        };
        Inst a;
        int ok = 0, n = 0;
        for (const Fam& f : fs)
        {
            const int p = progByName(a, f.prog);
            ++n;
            if (p < 0) { printf("      %s: not found\n", f.prog); continue; }
            a.prog(p); a.run(B);
            a.set(iXyX, 0.5f); a.set(iXyY, 0.5f);
            const std::string tx = a.textNow(iXyX), ty = a.textNow(iXyY);
            const bool good = (!f.x || starts(tx, f.x)) && starts(ty, f.y);
            printf("      %-22s XY X \"%s\", XY Y \"%s\"%s\n", f.prog, tx.c_str(), ty.c_str(), good ? "" : "   <- expected another");
            ok += good ? 1 : 0;
        }
        char msg[128];
        std::snprintf(msg, sizeof msg, "XY X / XY Y play each family's own stage (%d of %d programs as expected)", ok, n);
        CHECK(ok == n, msg);
        // The pad moves the sound (TOUR Euclid Sky: X = Water Level).
        Inst b, c;
        const int p = progByName(b, "TOUR Euclid Sky");
        b.prog(p); c.prog(p); b.chord(); c.chord();
        c.set(iXyX, 1.0f);
        std::vector<float> L1, R1, L2, R2;
        b.render((int)(SR * 4), L1, R1); c.render((int)(SR * 4), L2, R2);
        CHECK(L1 != L2, "TOUR Euclid Sky: XY X at 100 % changes the sound (more water)");
    }

    // (5) TOUR programs: six, after CSM, finite and unclipped, each sounding.
    {
        Inst a;
        const int first = progByName(a, "TOUR Gate and Duck");
        const int csm = progByName(a, "CSM Shortwave Ghosts");
        int tours = 0;
        for (int p = 0; p < a.numPrograms(); ++p) tours += starts(a.progName(p), "TOUR ") ? 1 : 0;
        printf("      %d programs, TOUR from %d (CSM Shortwave Ghosts = %d), %d TOUR programs\n", a.numPrograms(), first, csm, tours);
        CHECK(tours == 6 && first == csm + 1 && first + 6 + 15 + 8 + 10 + 8 == a.numPrograms(), "six TOUR programs appended after CSM (every older number unchanged; 1.68 / 1.71: + 15 DST, 1.70: + 8 SKY, 1.78: + 10 NOR, 1.81: + 8 ORB after them)");
        bool good = true;
        for (int p = first; p >= 0 && p < first + 6; ++p)
        {
            Inst b; b.prog(p); b.playing = true; b.chord();
            std::vector<float> L, R;
            b.render((int)(SR * 6), L, R);
            const double e = eDb(L, R, (size_t)(SR * 2), L.size());
            const float pk = std::max(peak(L), peak(R));
            printf("      %-22s level %.1f dB, peak %.3f\n", b.progName(p).c_str(), e, pk);
            good = good && finite(L) && finite(R) && pk < 0.95f && e > -45.0;
        }
        CHECK(good, "TOUR programs: finite, unclipped, every one sounding (6 s with the MPC playing)");
    }

    printf("\n%s (%d failed)\n", fails ? "RESULT FAIL" : "RESULT PASS", fails);
    return fails ? 1 : 0;
}
