// 1.73 harness: the SOUNDS page (Sound Type / Sound Page / Sound, NebulaSounds.h).
//
//   soundstest <nebula.dll> [<1.72 nebula_ref172.dll> | -]
//
// (1) the list: every factory program once, names on the page all different; (2) every button: the tap changes to
// its program, with exactly the program's values; (3) browsing (type, page) changes nothing in the sound; ends of the
// list; (4) the MPC's own list and the set list move the page; (5) Seamless and Quantize; (6) projects: the page opens
// where it was saved (1.79; a 1.72 project: on its program), the sound is the project's; with the reference, a 1.72 project too.
#include "nebharness.h"
#include "../src/NebulaSounds.h"
#include <set>

using namespace nebsounds;
static int iType, iPage, iSound, iSeam, iQuant, iCut;
static int progOf(Inst& a) { return (int)a.e->dispatcher(a.e, effGetProgram, 0, 0, nullptr, 0); }
static int at(Inst& a, int i, int n) { return (int)std::lround(a.get(i) * (float)(n - 1)); }
static bool page(Inst& a, int t, int p, int s) { return at(a, iType, kTypes) == t && at(a, iPage, kPages) == p && at(a, iSound, kSndSlots + 1) == s; }
static void type(Inst& a, int t) { a.set(iType, chN(t, kTypes)); }
static void sound(Inst& a, int s) { a.set(iSound, chN(s, kSndSlots + 1)); }
static int byName(Inst& a, const char* nm) { for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == nm) return p; return -1; }

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "soundstest <nebula.dll> [<1.72 nebula_ref172.dll> | -]");
    iType = P("Sound Type"); iPage = P("Sound Page"); iSound = P("Sound"); iSeam = P("Seamless"); iQuant = P("Quantize"); iCut = P("Cutoff");
    const int nSounds = (int)(sizeof kSounds / sizeof kSounds[0]);
    {
        Inst a;
        std::set<std::string> labels, progs;
        int n[kTypes] = {}; bool known = true;
        for (const Sound& s : kSounds) { labels.insert(s.label); progs.insert(s.program); ++n[s.type]; known = known && byName(a, s.program) >= 0; }
        bool fit = true; for (int t = 0; t < kTypes; ++t) fit = fit && n[t] >= 1 && n[t] <= kSndSlots;
        CHECK(known && (int)progs.size() == nSounds && nSounds == a.numPrograms(), "every factory program is on the page once");
        CHECK((int)labels.size() == nSounds && fit, "names on the page all different, at most 36 a type");
        a.run(B);
        CHECK(iType == 418 && iSound == 420 && numParams() >= 421 && page(a, 7, 0, 1) && a.textNow(iSound) == "Start Here", "parameters 418-420; a new instance shows Start Here");
    }
    {
        Inst a; a.run(B);
        int bad = 0, slot[kTypes] = {};
        for (const Sound& s : kSounds)
        {
            const int k = ++slot[s.type], pr = byName(a, s.program);
            type(a, s.type); sound(a, k); a.run(B);
            Inst r; r.prog(pr); r.run(B);
            bool same = progOf(a) == pr && page(a, s.type, (k - 1) / kPerPage, k) && a.textNow(iSound) == s.label;
            for (int i = 0; i < iType && same; ++i) same = a.get(i) == r.get(i);
            if (!same) { ++bad; printf("      %s\n", s.program); }
        }
        CHECK(bad == 0, "every button: its program, every value as from the MPC's list");
    }
    {
        Inst a, b; a.run(B); b.run(B);
        a.chord(); b.chord();
        std::vector<float> la, ra, lb, rb;
        for (int t = 0; t < kTypes; ++t)
        {
            type(a, t); a.set(iPage, 1.0f); a.render((int)SR / 4, la, ra); b.render((int)SR / 4, lb, rb);
        }
        CHECK(la == lb && ra == rb && progOf(a) == 0, "browsing types and pages: the sound goes on bit for bit");
        // 1.78: Brass has 14 sounds (two pages; no type has one page any more): Page 3 stays on its last page.
        // 1.81: 15 (+ ORB Brass Horizon, the last).
        type(a, 2); a.set(iPage, 1.0f); a.run(B);
        CHECK(page(a, 2, 1, 0) && a.textNow(iSound) == "Start Here", "a type with two pages stays on page 2, no button lit, the text still says what plays");
        sound(a, 15); a.run(B); const int last = progOf(a);
        sound(a, 16); a.run(B);
        CHECK(a.progName(last) == "ORB Brass Horizon" && progOf(a) == last && page(a, 2, 1, 15), "a turn past the last sound stays on it");
        sound(a, 0); a.run(B);
        CHECK(progOf(a) == last && page(a, 2, 1, 15), "a turn below the first changes nothing");
        type(a, 0); type(a, 2);
        CHECK(page(a, 2, 1, 15), "back to the type of the sound playing: its button is lit");
    }
    {
        Inst a; a.run(B);
        a.prog(byName(a, "SKY Long Tide")); a.run(B);
        CHECK(page(a, 0, 2, 33) && a.textNow(iSound) == "Long Tide", "the MPC's own list moves the page");
        a.set(P("Set List"), chN(3, 9)); a.run(B);
        CHECK(a.progName(progOf(a)) == "COS Deep Space Drone" && page(a, 1, 0, 1), "the set list (Pad Notes) still works and moves the page");
    }
    {
        Inst a; a.run(B); a.chord(); a.run((int)SR);
        const float c0 = a.get(iCut);
        a.set(iSeam, std::sqrt(2.0f / 30.0f)); type(a, 1); sound(a, 1); a.run((int)SR);
        const float mid = a.get(iCut); a.run((int)(SR * 1.2));
        CHECK(mid != c0 && mid != a.get(iCut) && a.progName(progOf(a)) == "COS Deep Space Drone", "Seamless 2 s: the tap glides");
        Inst q; q.playing = true; q.run((int)(SR * 0.5)); q.set(iQuant, chN(1, 5));
        type(q, 2); sound(q, 1); q.run(B * 2);
        const bool waits = progOf(q) == 0 && q.textNow(iSound) == "Next: Colony Brass";
        type(q, 4); q.run((int)(SR * 1.7));
        CHECK(waits && q.progName(progOf(q)) == "DST Colony Brass" && page(q, 4, 0, 0) && q.textNow(iSound) == "Colony Brass",
              "Quantize 1 Bar: the tap waits (\"Next:\"), browsing meanwhile is kept");
    }
    for (MainFn from : {g_main, g_ref})
    {
        if (!from) continue;
        Inst s(from); const int pr = byName(s, "MEL Rainy Window"); s.prog(pr); s.run(B); s.set(iCut, 0.3f);
        if (from == g_main) type(s, 6);
        s.run(B);
        auto c = s.chunk();
        Inst a; a.load(c); a.run(B * 4);
        bool same = progOf(a) == pr;
        // Fav 1-8 hold a program number over the program count (191 in 1.72, 201 since 1.78): compared by name.
        const int iFav = P("Fav 1");
        // 1.80: a destination list grew (64 choices): a 1.72 destination is the same choice (its text), another normalised value.
        for (int i = 0; i < iType && same; ++i)
        {
            char nm[64] = {}; a.e->dispatcher(a.e, effGetParamName, i, 0, nm, 0);
            const bool byText = (i >= iFav && i < iFav + 8) || std::strstr(nm, "Dest") != nullptr;
            same = byText ? a.textNow(i) == s.textNow(i) : a.get(i) == s.get(i);
            if (!same) printf("      parameter %d (%s): %s / %s\n", i, nm, a.textNow(i).c_str(), s.textNow(i).c_str());
        }
        // 1.79: a project of schema 52 on (1.74+) opens the SOUNDS page it was saved on (type 6, Rainy Window is not
        // in it: no button lit); an older one (1.72) opens on its program's type, as before.
        CHECK(same && (from == g_main ? page(a, 6, 0, 0) : page(a, 5, 0, 8)),
              from == g_main ? "a 1.79 project: its values, the page it was saved on" : "a 1.72 project: its values, the page on its program");
        if (from != g_ref) continue;
        Inst o(g_ref); o.load(c); o.run(B * 4);
        std::vector<float> la, ra, lo, ro;
        a.chord(); o.chord(); a.render((int)SR * 3, la, ra); o.render((int)SR * 3, lo, ro);
        CHECK(la == lo && ra == ro, "the 1.72 project sounds bit for bit as in 1.72");
    }
    return finish();
}
