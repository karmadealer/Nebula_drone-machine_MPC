// 1.60 harness: live performance (scenes, journey, seamless program change, set list, bar quantize,
// layer mutes, Swell In / FADE OUT, Safety, Pad Notes, CC Map; NebulaLive.h).
// Original code by KD for Nebula. SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Usage: livetest <nebula.dll> [<1.59 nebula_ref.dll> | -]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/livetest.cpp -o <tmp>/livetest.exe
//
// (1) layout: the 36 live parameters appended after Sparks (298..333), defaults off / at rest, texts;
// (2) scenes: STORE + tap stores, a tap glides there in Scene Glide (exact at the end), Jump, an empty
//     scene does nothing, a hand edit clears the scene shown, takeover, routed depths go through 0
//     (V), no click, block-size independent;
// (3) journey: needs 2 scenes, first glide, legs in their time, Loop / Once ("Done"), status text;
// (4) seamless program change: the sound glides from the old program, tails and held notes go on;
// (5) set list: a favourite's program, glided over Seamless, the MPC's program follows;
// (6) quantize: scene taps, MUTATE and COLLAPSE wait for the bar line while the MPC plays;
// (7) mutes: each layer fades out (like the layer at 0) and back, no click;
// (8) Swell In, FADE OUT (silence, held notes let go, back), Safety (catches a jump, Off = no effect);
// (9) project: scenes, live values saved; JOURNEY / FADE OUT never come back on; a 1.59 project loads
//     with no scenes and every live control at its default;
// (10) Pad Notes (scenes, favourites, mutes, actions; consumed) and CC Map (soft takeover).
#include "nebharness.h"

static std::vector<float> both(const std::vector<float>& L, const std::vector<float>& R)
{ std::vector<float> v(L); v.insert(v.end(), R.begin(), R.end()); return v; }
static double rmsDiff(const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = from; i < to && i < a.size() && i < b.size(); ++i) { const double d = (double)a[i] - b[i]; s += d * d; ++n; }
    return n ? std::sqrt(s / (double)n) : 0.0;
}
static double rms(const std::vector<float>& a, size_t from, size_t to)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = from; i < to && i < a.size(); ++i) { s += (double)a[i] * a[i]; ++n; }
    return n ? std::sqrt(s / (double)n) : 0.0;
}
static double db(double x) { return 20.0 * std::log10(std::max(x, 1.0e-12)); }

static int iScene, iStore, iGlide, iJrny, iLoop, iLeg1, iCurve1, iQuant, iMuteW, iMuteFade, iSwell, iFade, iFadeT,
           iSafety, iSeam, iSet, iFav1, iPad, iCc, iCut, iMaster, iRevMix, iMac1, iMut;

static float sceneN(int s) { return chN(s, 9); }
static float glideN(float s) { return std::sqrt(s / 60.0f); }
static float seamN(float s) { return std::sqrt(s / 30.0f); }
static float legN(float m) { return std::pow((m - 1.0f) / 19.0f, 0.6f); }
static int progOf(Inst& a) { return (int)a.e->dispatcher(a.e, effGetProgram, 0, 0, nullptr, 0); }
static int progByName(Inst& a, const char* nm)
{
    for (int p = 0; p < a.numPrograms(); ++p) if (a.progName(p) == nm) return p;
    return -1;
}
static void tap(Inst& a, int i, int s, int n) { a.set(i, chN(s, n)); }

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "livetest <nebula.dll> [<1.59 nebula_ref.dll> | -]");
    iScene = P("Scene"); iStore = P("STORE"); iGlide = P("Scene Glide"); iJrny = P("JOURNEY"); iLoop = P("Jrny Loop");
    iLeg1 = P("Leg1 Time"); iCurve1 = P("Leg1 Curve"); iQuant = P("Quantize"); iMuteW = P("Mute Water");
    iMuteFade = P("Mute Fade"); iSwell = P("Swell In"); iFade = P("FADE OUT"); iFadeT = P("Fade Time");
    iSafety = P("Safety"); iSeam = P("Seamless"); iSet = P("Set List"); iFav1 = P("Fav 1"); iPad = P("Pad Notes");
    iCc = P("CC Map"); iCut = P("Cutoff"); iMaster = P("Master"); iRevMix = P("Rev Mix"); iMac1 = P("Macro 1");
    iMut = P("MUTATE");
    const int iSparks = P("Sparks");

    // (1) Layout and defaults.
    {
        Inst a; a.prog(0);
        CHECK(iScene == iSparks + 1 && iCc == iSparks + 36 && a.e->numParams >= iSparks + 37,   // 1.61: + rhythm after CC Map
              "36 live parameters appended after Sparks (Scene .. CC Map)");
        bool def = a.get(iScene) == 0.0f && a.get(iStore) == 0.0f && a.get(iJrny) == 0.0f && a.get(iQuant) == 0.0f
                   && a.get(iSwell) == 0.0f && a.get(iFade) == 0.0f && a.get(iSafety) == 0.0f && a.get(iSeam) == 0.0f
                   && a.get(iSet) == 0.0f && a.get(iPad) == 0.0f && a.get(iCc) == 0.0f && a.get(iLoop) == 1.0f;
        for (int k = 0; k < 5; ++k) def = def && a.get(iMuteW + k) == 0.0f;
        CHECK(def, "defaults: no scene, STORE / JOURNEY / FADE OUT / Safety / mutes Off, Quantize / Seamless / Swell Off, Jrny Loop On");
        const std::string t[] = {a.text(iScene), a.text(iStore), a.text(iGlide), a.text(iJrny), a.text(iSwell),
                                 a.text(iFade), a.text(iSafety), a.text(iSeam), a.text(iSet), a.text(iMuteW), a.text(iLeg1)};
        printf("      texts: %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s\n", t[0].c_str(), t[1].c_str(), t[2].c_str(),
               t[3].c_str(), t[4].c_str(), t[5].c_str(), t[6].c_str(), t[7].c_str(), t[8].c_str(), t[9].c_str(), t[10].c_str());
        CHECK(t[0] == "None" && t[1] == "Tap" && t[2] == "4.0 s" && t[3] == "Off" && t[4] == "Off" && t[5] == "Off"
              && t[6] == "Off" && t[7] == "Off" && t[8] == "None" && t[9] == "Off" && t[10] == "5.0 min",
              "value texts of the defaults (None, Tap, 4.0 s, Off, 5.0 min)");
        a.set(iGlide, 0.0f); a.set(iStore, 1.0f); a.set(iSet, chN(2, 9));
        const std::string g0 = a.textNow(iGlide), st = a.textNow(iStore), sl = a.textNow(iSet);
        printf("      Scene Glide 0: %s, STORE On: %s, Set List 2: %s\n", g0.c_str(), st.c_str(), sl.c_str());
        CHECK(g0 == "Jump" && st == "Tap a scene" && sl == "2 Velvet Sky", "texts: Jump, STORE armed Tap a scene, \"2 Velvet Sky\" (the favourite without its family)");
    }

    // (2) Scenes.
    {
        Inst a; a.prog(0); a.chord(); a.run((int)SR);
        const float cutA = a.get(iCut), revA = a.get(iRevMix);
        a.set(iStore, 1.0f); tap(a, iScene, 1, 9); a.run(B);
        CHECK(a.get(iStore) == 0.0f && a.textNow(iScene) == "Scene 1", "STORE + tap 1: stored, STORE turns itself off, Scene 1 shown");
        a.set(iCut, 0.25f); a.set(iRevMix, 0.9f);
        CHECK(a.get(iScene) == 0.0f, "a knob turned by hand: the scene is no longer shown (None)");
        a.set(iStore, 1.0f); tap(a, iScene, 2, 9); a.run(B);
        tap(a, iScene, 5, 9); a.run(B);
        CHECK(a.get(iScene) == sceneN(2) && a.get(iCut) == 0.25f, "an empty scene (5): nothing happens, the scene playing stays shown");
        a.set(iGlide, glideN(2.0f));
        tap(a, iScene, 1, 9);
        a.run((int)SR);
        const float mid = a.get(iCut);
        const std::string tm = a.textNow(iScene);
        a.run((int)(SR * 1.1));
        printf("      glide 2 s to scene 1: Cutoff %.4f -> %.4f (mid) -> %.4f (target %.4f), text mid \"%s\"\n", 0.25f, mid, a.get(iCut), cutA, tm.c_str());
        CHECK(mid > 0.25f && mid < cutA && tm.rfind("To 1 ", 0) == 0, "half-way: the values are between the scenes (\"To 1 ..%\")");
        CHECK(a.get(iCut) == cutA && a.get(iRevMix) == revA && a.textNow(iScene) == "Scene 1", "the end: exactly scene 1's values, \"Scene 1\"");
        // Re-tap after an edit; Jump.
        a.set(iCut, 0.4f); a.set(iGlide, 0.0f); tap(a, iScene, 1, 9); a.run(B);
        CHECK(a.get(iCut) == cutA, "a re-tap brings an edited scene back; Scene Glide 0 = Jump (at once)");
        // Takeover: a knob moved during a glide stays where the hand put it.
        a.set(iGlide, glideN(3.0f)); tap(a, iScene, 2, 9); a.run((int)SR);
        a.set(iRevMix, 0.3f); a.run((int)(SR * 2.5));
        CHECK(a.get(iRevMix) == 0.3f && a.get(iCut) == 0.25f, "takeover: Rev Mix moved during the glide keeps the hand's value, the rest arrives");
    }
    // Routed depth: a mod slot whose destination differs between the scenes passes through 0.
    {
        Inst a; a.prog(0);
        const int s = P("Mod1 Src"), d = P("Mod1 Dest"), m = P("Mod1 Depth");
        a.set(s, chN(1, 16)); a.set(d, chN(3, 64)); a.set(m, 0.9f);
        a.set(iStore, 1.0f); tap(a, iScene, 1, 9); a.run(B);
        a.set(d, chN(8, 64)); a.set(m, 0.8f);
        a.set(iStore, 1.0f); tap(a, iScene, 2, 9); a.run(B);
        a.set(iGlide, glideN(4.0f)); tap(a, iScene, 1, 9);
        float minDev = 1.0f; bool switchedMid = true;
        for (int k = 0; k < 40; ++k)
        {
            a.run((int)(SR * 0.1));
            minDev = std::min(minDev, std::fabs(a.get(m) - 0.5f));
            if (k < 15 && a.get(d) != chN(8, 64)) switchedMid = false;
        }
        a.run((int)SR);
        printf("      V glide: closest depth to 0 = %.4f (normalised from 0.5)\n", minDev);
        CHECK(minDev < 0.03f && switchedMid && a.get(d) == chN(3, 64) && a.get(m) == 0.9f,
              "a depth whose route changes goes through 0, the route switches half-way, then the depth grows (V)");
    }
    // No click; block-size independence.
    {
        // mode 0: glide from scene 2 to scene 1 (3 s); 1: still at scene 2; 2: still at scene 1.
        auto glideRun = [&](int bs, int mode) {
            Inst a; a.prog(9); a.run(B);
            a.set(iStore, 1.0f); tap(a, iScene, 1, 9);
            a.set(iCut, 0.15f); a.set(P("Rev Size"), 0.95f);
            a.set(iStore, 1.0f); tap(a, iScene, 2, 9);
            if (mode == 2) { a.set(iGlide, 0.0f); tap(a, iScene, 1, 9); a.run(B); }
            a.chord();
            std::vector<float> L, R, tL, tR;
            a.render((int)SR, tL, tR, bs);
            a.set(iGlide, glideN(3.0f));
            if (mode == 0) tap(a, iScene, 1, 9);
            a.render((int)(SR * 4), L, R, bs);
            return both(L, R);
        };
        const auto g128 = glideRun(128, 0), g37 = glideRun(37, 0), g300 = glideRun(300, 0), still = glideRun(128, 1);
        auto maxDiff = [](const std::vector<float>& x, const std::vector<float>& y) {
            double m = 0.0; for (size_t i = 0; i < x.size() && i < y.size(); ++i) m = std::max(m, std::fabs((double)x[i] - y[i])); return m; };
        // The synth itself is not bit-exact across block sizes (morphtest's rule): the glide may differ
        // between block sizes no more than the sound at either end of it does.
        const double dg = std::max(maxDiff(g128, g37), maxDiff(g128, g300));
        const auto s1b = glideRun(128, 2);
        const double ds = std::max(std::max(maxDiff(still, glideRun(37, 1)), maxDiff(still, glideRun(300, 1))),
                                   std::max(maxDiff(s1b, glideRun(37, 2)), maxDiff(s1b, glideRun(300, 2))));
        printf("      blocks 128 vs 37 / 300: gliding %.3g, still at either scene %.3g\n", dg, ds);
        CHECK(dg <= ds + 1e-6, "a scene glide is block-size independent (blocks 128 / 37 / 300 differ no more than the still scenes)");
        const float s1 = maxStep(g128, 0, g128.size() / 2), s0 = maxStep(still, 0, still.size() / 2);
        printf("      largest sample step: %.4f gliding, %.4f still\n", s1, s0);
        CHECK(finite(g128) && s1 < 1.6f * s0 + 0.01f, "the glide has no click (largest step within 1.6x the still sound's)");
    }

    // (3) Journey.
    {
        Inst a; a.prog(0); a.chord();
        a.set(iJrny, 1.0f); a.run(B);
        CHECK(a.textNow(iJrny) == "Need 2 scenes", "JOURNEY with fewer than two scenes: \"Need 2 scenes\"");
        a.set(iJrny, 0.0f); a.run(B);
        const float cut1 = a.get(iCut);
        a.set(iStore, 1.0f); tap(a, iScene, 1, 9);
        a.set(iCut, 0.2f);
        a.set(iStore, 1.0f); tap(a, iScene, 3, 9);
        a.set(iGlide, glideN(1.0f)); a.set(iLeg1, legN(1.0f)); a.set(iLeg1 + 2, legN(1.0f));
        a.set(iCurve1, chN(0, 5));
        a.set(iJrny, 1.0f); a.run((int)(SR * 0.5));
        const std::string t0 = a.textNow(iJrny);
        a.run((int)(SR * 0.7));
        const std::string t1 = a.textNow(iJrny);
        CHECK(std::fabs(a.get(iCut) - cut1) < 0.003f, "JOURNEY: first a glide to the first scene (Scene Glide)");
        a.run((int)(SR * 30));
        const float half = a.get(iCut);
        const std::string t2 = a.textNow(iJrny);
        a.run((int)(SR * 29.75));
        const float atEnd = a.get(iCut);
        a.run((int)(SR * 0.75));
        const std::string t3 = a.textNow(iJrny);
        printf("      journey texts: \"%s\" \"%s\" \"%s\" \"%s\"; Cutoff %.4f -> %.4f (half) -> %.4f\n", t0.c_str(), t1.c_str(), t2.c_str(), t3.c_str(), cut1, half, atEnd);
        CHECK(t0.rfind("To 1 ", 0) == 0 && t1.rfind("1>3 ", 0) == 0 && t3.rfind("3>1 ", 0) == 0, "status texts: \"To 1 0:01\", \"1>3 1:00\", then (Loop) \"3>1 ..\"");
        CHECK(std::fabs(half - 0.5f * (cut1 + 0.2f)) < 0.02f && std::fabs(atEnd - 0.2f) < 0.003f, "leg 1 (Linear, 1 min): half-way at 30 s, scene 3 at 60 s");
        a.set(iLoop, 0.0f);
        a.run((int)(SR * 61));
        CHECK(a.get(iJrny) == 0.0f && a.textNow(iJrny) == "Done" && a.get(iCut) == cut1, "Jrny Loop Off: the journey stops on the last scene (\"Done\", JOURNEY Off)");
        a.set(iJrny, 1.0f); a.run((int)(SR * 2));
        tap(a, iScene, 3, 9); a.run(B);
        CHECK(a.get(iJrny) == 0.0f, "a scene tap stops the journey");
        a.set(iJrny, 1.0f); a.run((int)(SR * 2));
        a.prog(5); a.run(B);
        CHECK(a.get(iJrny) == 0.0f && a.get(iScene) == 0.0f, "a program change stops the journey (and no scene is shown)");
    }

    // (4) Seamless program change.
    {
        const int pB = 40;
        Inst ref; ref.prog(pB); const float cutB = ref.get(iCut), masB = ref.get(iMaster);
        Inst a; a.prog(0); a.set(iSeam, seamN(4.0f)); a.chord();
        std::vector<float> L, R, tL, tR;
        a.render((int)(SR * 2), L, R);
        const float cutA = a.get(iCut);
        a.prog(pB);
        a.render(B, L, R);
        const float c0 = a.get(iCut);
        a.render((int)(SR * 4.2), L, R);
        printf("      Seamless 4 s: Cutoff %.4f (old) -> %.4f right after the change -> %.4f (new program %.4f)\n", cutA, c0, a.get(iCut), cutB);
        CHECK(std::fabs(c0 - cutA) < 0.01f && a.get(iCut) == cutB && a.get(iMaster) == masB,
              "the program change glides from the old sound to the new program (exact at the end)");
        const size_t at = (size_t)(SR * 2);
        const double before = rms(L, at - (size_t)SR / 2, at), after = rms(L, at, at + (size_t)SR / 2);
        printf("      level 0.5 s before / after the change: %.1f / %.1f dB\n", db(before), db(after));
        CHECK(after > 0.5 * before && finite(L) && maxStep(L, at - 1000, at + 20000) < 0.2f, "tails and held notes go on (no drop, no click)");
    }

    // (5) Set list.
    {
        Inst a; a.prog(0); a.chord(); a.run((int)SR);
        const int fav2 = (int)std::lround(a.get(iFav1 + 1) * (a.numPrograms() - 1));
        Inst ref; ref.prog(fav2);
        tap(a, iSet, 2, 9); a.run(B);
        CHECK(progOf(a) == fav2 && a.get(iCut) == ref.get(iCut) && a.get(iMaster) == ref.get(iMaster) && a.get(P("Osc1 Wave")) == ref.get(P("Osc1 Wave")),
              "Set List 2 (Seamless Off): Fav 2's program at once, and the MPC's program is Fav 2");
        a.set(iSeam, seamN(3.0f));
        tap(a, iSet, 1, 9); a.run((int)(SR * 1.5));
        const int fav1 = (int)std::lround(a.get(iFav1) * (a.numPrograms() - 1));
        Inst r1; r1.prog(fav1);
        const float mid = a.get(iCut);
        a.run((int)(SR * 1.7));
        printf("      Set List 1 over Seamless 3 s: Cutoff %.4f -> %.4f -> %.4f\n", ref.get(iCut), mid, a.get(iCut));
        CHECK(progOf(a) == fav1 && a.get(iCut) == r1.get(iCut) && (mid != r1.get(iCut) || ref.get(iCut) == r1.get(iCut)),
              "Set List 1 with Seamless 3 s: glides to Fav 1's program");
    }

    // (6) Quantize (1 bar = 2 s at 120 BPM, 4/4).
    {
        Inst a; a.prog(0); a.chord();
        a.playing = true; a.ppq = 0.0;
        a.run((int)(SR * 0.5));
        a.set(iStore, 1.0f); tap(a, iScene, 1, 9);
        const float cut1 = a.get(iCut);
        a.set(iCut, 0.2f);
        a.set(iGlide, 0.0f); a.set(iQuant, chN(1, 5));
        tap(a, iScene, 1, 9); a.run(B);
        const std::string tw = a.textNow(iScene);
        a.run((int)(SR * 1.3));
        const float wait = a.get(iCut);
        a.run((int)(SR * 0.3));
        printf("      quantized tap at 0.5 s: \"%s\", Cutoff %.4f at 1.8 s, %.4f at 2.1 s\n", tw.c_str(), wait, a.get(iCut));
        CHECK(tw == "Scene 1 bar" && wait == 0.2f && a.get(iCut) == cut1, "Quantize 1 Bar: a scene tap waits for the bar line (\"Scene 1 bar\")");
        // MUTATE at the bar.
        const float c0 = a.get(iCut), r0 = a.get(iRevMix), d0 = a.get(P("Detune"));
        a.set(iMut, 1.0f);
        const bool same = a.get(iCut) == c0 && a.get(iRevMix) == r0 && a.get(P("Detune")) == d0;
        a.run((int)(SR * 0.5));
        const bool still = a.get(iCut) == c0 && a.get(iRevMix) == r0 && a.get(P("Detune")) == d0;
        a.run((int)(SR * 1.6));
        const bool moved = !(a.get(iCut) == c0 && a.get(iRevMix) == r0 && a.get(P("Detune")) == d0);
        CHECK(same && still && moved, "MUTATE pressed mid-bar mutates at the bar line");
        // COLLAPSE at the bar.
        a.set(P("Horizon"), 0.3f); a.run(B);
        const int iCol = P("COLLAPSE");
        const std::string cBefore = a.textNow(iCol);
        a.set(iCol, a.get(iCol) > 0.5f ? 0.0f : 1.0f); a.run((int)(SR * 0.3));
        const std::string cWait = a.textNow(iCol);
        a.run((int)(SR * 2.0));
        const std::string cAfter = a.textNow(iCol);
        printf("      COLLAPSE texts: before \"%s\", waiting \"%s\", after the bar \"%s\"\n", cBefore.c_str(), cWait.c_str(), cAfter.c_str());
        CHECK(cWait != "Falling" && cAfter == "Falling", "COLLAPSE pressed mid-bar falls at the bar line");
        // Stopped transport: at once.
        a.playing = false; a.set(iCut, 0.3f); tap(a, iScene, 1, 9); a.run(B);
        CHECK(a.get(iCut) == cut1, "Quantize with the MPC stopped: at once");
    }

    // (7) Mutes: each layer like the layer at 0, and back.
    {
        struct L { int mute; const char* level; const char* prog; };
        const L layers[5] = {{0, "Water Level", nullptr}, {1, "Star Level", nullptr}, {2, "Grain Mix", nullptr},
                             {3, "Str Mix", nullptr}, {4, "Tex Mix", nullptr}};
        Inst probe;
        for (const L& ly : layers)
        {
            int p = ly.prog ? progByName(probe, ly.prog) : -1;
            const int lv = P(ly.level);
            for (int q = 0; q < probe.numPrograms() && p < 0; ++q)
            {
                probe.prog(q);
                const bool on = ly.mute == 1 ? probe.get(P("CONSTELL")) > 0.5f : ly.mute == 0 ? probe.get(P("WATER")) > 0.5f : true;
                if (on && probe.get(lv) > 0.3f) p = q;
            }
            auto run = [&](int mode) {   // 0 normal, 1 muted, 2 layer at 0
                Inst a; a.prog(p);
                a.set(iMuteFade, logN(0.5f, 0.1f, 10.0f));
                if (mode == 1) a.set(iMuteW + ly.mute, 1.0f);
                if (mode == 2) a.set(lv, 0.0f);
                a.chord();
                std::vector<float> L, R; a.render((int)(SR * 4), L, R);
                return both(L, R);
            };
            const auto n = run(0), m = run(1), z = run(2);
            const size_t from = (size_t)(SR * 2), to = (size_t)(SR * 4);
            const double dm = rmsDiff(m, z, from, to), dn = rmsDiff(n, z, from, to);
            char msg[200];
            std::snprintf(msg, sizeof msg, "%s muted (program %d): like %s 0 (%.1f vs %.1f dB from it unmuted)",
                          probe.e ? ly.level : "", p, ly.level, db(dm), db(dn));
            CHECK(p >= 0 && finite(m) && dm < 0.35 * dn, msg);
        }
        // Fade out / back, no click.
        Inst a; const int p = progByName(a, "ABY Sunken Choir"); a.prog(p); a.chord();
        std::vector<float> L, R, tL, tR;
        a.render((int)(SR * 2), L, R);
        for (int k = 0; k < 5; ++k) a.set(iMuteW + k, 1.0f);
        a.render((int)(SR * 3), L, R);
        for (int k = 0; k < 5; ++k) a.set(iMuteW + k, 0.0f);
        a.render((int)(SR * 3), L, R);
        Inst b; b.prog(p); b.chord(); std::vector<float> L0, R0; b.render((int)(SR * 8), L0, R0);
        printf("      mutes: largest step %.4f (unmuted %.4f)\n", maxStep(L, (size_t)SR, L.size()), maxStep(L0, (size_t)SR, L0.size()));
        CHECK(finite(L) && maxStep(L, (size_t)SR, L.size()) < 1.6f * maxStep(L0, (size_t)SR, L0.size()) + 0.01f
              && a.textNow(iMuteW) == "Off", "all five muted and back while playing: no click");
    }

    // (8) Swell In, FADE OUT, Safety.
    {
        auto lvl = [&](float swell, double t0, double t1) {
            Inst a; a.prog(0); if (swell > 0.0f) a.set(iSwell, std::pow(swell / 60.0f, 0.6f));
            a.chord(); std::vector<float> L, R; a.render((int)(SR * t1), L, R);
            return db(rms(L, (size_t)(SR * t0), (size_t)(SR * t1)));
        };
        const double e0 = lvl(0.0f, 0.3, 1.0), e1 = lvl(10.0f, 0.3, 1.0), f0 = lvl(0.0f, 11.0, 12.0), f1 = lvl(10.0f, 11.0, 12.0);
        printf("      Swell In 10 s: %.1f dB (vs %.1f) at 0.3-1 s, %.1f dB (vs %.1f) at 11-12 s\n", e1, e0, f1, f0);
        CHECK(e1 < e0 - 10.0 && std::fabs(f1 - f0) < 1.0, "Swell In 10 s: the first chord after silence fades in, then plays at its level");
        Inst a; a.prog(0); a.run(B); a.set(P("HOLD"), 1.0f); a.run(B); a.chord(); a.run((int)SR); a.chordOff(); a.run((int)SR);
        a.set(iFadeT, logN(5.0f, 5.0f, 120.0f)); a.set(iFade, 1.0f);
        a.run((int)(SR * 2));
        const std::string tf = a.textNow(iFade);
        std::vector<float> L, R; a.render((int)(SR * 3.5), L, R);
        const float pk = peak(L, (size_t)(SR * 3.2), L.size());
        printf("      FADE OUT 5 s: \"%s\" at 2 s, peak after the end %.2e, \"%s\", HOLD \"%s\"\n", tf.c_str(), pk, a.textNow(iFade).c_str(), a.textNow(P("HOLD")).c_str());
        CHECK(tf.rfind("Fading ", 0) == 0 && pk < 1.0e-6f && a.textNow(iFade) == "Silent" && a.textNow(P("HOLD")) == "Armed",
              "FADE OUT: fades everything (tails too) to silence in Fade Time, the held notes let go (\"Silent\")");
        a.set(iFade, 0.0f); a.chord();
        a.render((int)(SR * 3), L, R);
        CHECK(rms(L, (size_t)(SR * 2), L.size()) > 1.0e-3 && a.textNow(iFade) == "Off", "FADE OUT off: the sound comes back");
        // Safety: a +18 dB jump of Master.
        auto jump = [&](bool safety) {
            Inst s; s.prog(0); s.set(iMaster, linN(-24.0f, -40.0f, 6.0f));
            if (safety) s.set(iSafety, 1.0f);
            s.chord(); std::vector<float> L, R, tL, tR; s.render((int)(SR * 6), L, R);
            s.set(iMaster, linN(6.0f, -40.0f, 6.0f)); s.render((int)(SR * 12), L, R);
            return L;
        };
        const float mn = linN(-24.0f, -40.0f, 6.0f);
        Inst chk; chk.set(iMaster, mn); chk.set(iSafety, 1.0f); const std::string mt = chk.textNow(iMaster);
        const auto off = jump(false), on = jump(true);
        const size_t j = (size_t)(SR * 6);
        const double jOff = db(rms(off, j, j + (size_t)SR)), jOn = db(rms(on, j, j + (size_t)SR));
        const double lOff = db(rms(off, j + (size_t)(SR * 10), j + (size_t)(SR * 12))), lOn = db(rms(on, j + (size_t)(SR * 10), j + (size_t)(SR * 12)));
        printf("      Safety (Master %s -> +6 dB): first second after the jump %.1f dB (Off %.1f), 10-12 s later %.1f (Off %.1f), \"%s\"\n",
               mt.c_str(), jOn, jOff, lOn, lOff, chk.textNow(iSafety).c_str());
        CHECK(jOn < jOff - 4.0 && std::fabs(lOn - lOff) < 1.5 && finite(on), "Safety catches a sudden +30 dB jump, then lets the new level in");
        Inst q; q.prog(0); q.set(iSafety, 1.0f); q.chord(); std::vector<float> L2, R2; q.render((int)(SR * 4), L2, R2);
        Inst w; w.prog(0); w.chord(); std::vector<float> L3, R3; w.render((int)(SR * 4), L3, R3);
        CHECK(std::fabs(db(rms(L2, 0, L2.size())) - db(rms(L3, 0, L3.size()))) < 0.5, "Safety On with a steady sound: the same level (within 0.5 dB)");
    }

    // (9) Project.
    {
        Inst a; a.prog(9);
        a.set(iStore, 1.0f); tap(a, iScene, 2, 9);
        a.set(iCut, 0.3f);
        a.set(iStore, 1.0f); tap(a, iScene, 7, 9);
        a.set(iQuant, chN(3, 5)); a.set(iSafety, 1.0f); a.set(iMuteW + 2, 1.0f); a.set(iFav1 + 4, chN(7, a.numPrograms()));
        a.set(iJrny, 1.0f); a.set(iFade, 1.0f);
        a.run(B);
        auto c = a.chunk();
        Inst b; b.load(c); b.run(B);
        CHECK(b.get(iQuant) == a.get(iQuant) && b.get(iSafety) == 1.0f && b.get(iMuteW + 2) == 1.0f && b.get(iFav1 + 4) == a.get(iFav1 + 4),
              "live settings are saved with the project");
        CHECK(b.get(iJrny) == 0.0f && b.get(iFade) == 0.0f, "a project never opens with JOURNEY running or faded out");
        b.set(iGlide, 0.0f); tap(b, iScene, 2, 9); b.run(B);
        const float c2 = b.get(iCut);
        tap(b, iScene, 7, 9); b.run(B);
        CHECK(c2 != 0.3f && b.get(iCut) == 0.3f, "the scenes are saved with the project");
    }
    if (g_ref)
    {
        Inst r(g_ref); r.prog(9); r.set(iCut, 0.33f); r.run(B);
        auto c = r.chunk();
        Inst a; a.prog(0); a.set(iStore, 1.0f); tap(a, iScene, 1, 9); a.set(iSafety, 1.0f); a.set(iSwell, 0.5f);
        a.load(c); a.run(B);
        bool def = true;
        for (int i = iScene; i < a.e->numParams; ++i)
        {
            Inst d; if (a.get(i) != d.get(i)) def = false;
            if (!def) break;
        }
        tap(a, iScene, 1, 9); a.run(B);
        CHECK(def && a.get(iCut) == 0.33f, "a 1.59 project: every live control at its default, no scenes (a tap does nothing)");
    }

    // (10) Pad Notes, CC Map.
    {
        Inst a; a.prog(0); a.set(iPad, chN(4, 6));   // C1 (36)
        std::vector<float> L, R;
        a.midi(0x90, 40, 100); a.render((int)SR, L, R);
        CHECK(peak(L) == 0.0f, "Pad Notes C1: a note in 36..63 does not play");
        a.midi(0x80, 40, 0); a.midi(0x90, 48 + 24, 100); a.render((int)SR, L, R);
        CHECK(peak(L) > 0.0f, "a note outside the pad range plays");
        a.midi(0x80, 72, 0);
        const float cut0 = a.get(iCut);
        a.midi(0x90, 36 + 26, 100); a.midi(0x80, 36 + 26, 0); a.run(B);   // STORE
        a.midi(0x90, 36 + 0, 100); a.run(B);                               // scene 1
        a.set(iCut, 0.2f); a.set(iGlide, 0.0f);
        a.midi(0x90, 36 + 26, 100); a.run(B); a.midi(0x90, 36 + 1, 100); a.run(B);   // STORE, scene 2
        a.midi(0x90, 36 + 0, 100); a.run(B); a.run(B);
        CHECK(a.get(iCut) == cut0 && a.get(iScene) == sceneN(1), "pads +26 / +0..+7: STORE and scenes");
        a.midi(0x90, 36 + 16, 100); a.midi(0x90, 36 + 20, 100); a.run(B);
        CHECK(a.get(iMuteW) == 1.0f && a.get(iMuteW + 4) == 1.0f, "pads +16..+20: layer mutes (toggles)");
        a.midi(0x90, 36 + 9, 100); a.run(B); a.run(B);
        const int fav2 = (int)std::lround(a.get(iFav1 + 1) * (a.numPrograms() - 1));
        CHECK(progOf(a) == fav2 && a.get(iSet) == chN(2, 9), "pad +9: favourite 2");
        a.midi(0x90, 36 + 24, 100); a.run(B);
        CHECK(a.get(iFade) == 1.0f, "pad +24: FADE OUT");
        a.midi(0x90, 36 + 24, 100); a.midi(0x90, 36 + 27, 100); a.run(B);
        CHECK(a.get(iFade) == 0.0f && a.get(P("HOLD")) == 1.0f, "pad +27: HOLD");
        std::vector<float> m0; for (int i = 0; i < iScene; ++i) m0.push_back(a.get(i));
        a.midi(0x90, 36 + 23, 100); a.run(B);
        int moved = 0; for (int i = 0; i < iScene; ++i) moved += a.get(i) != m0[(size_t)i];
        CHECK(moved > 3, "pad +23: MUTATE");
        // CC Map with soft takeover.
        Inst c; c.prog(0); c.set(iCc, chN(1, 4));   // MPK 70-77
        c.set(iMac1, 0.6f);
        c.midi(0xB0, 70, 20); c.run(B);
        const float notYet = c.get(iMac1);
        c.midi(0xB0, 70, 70); c.run(B);
        c.midi(0xB0, 70, 100); c.run(B);
        printf("      CC 70: Macro 1 %.3f after CC 20 (not picked up), %.3f after 70 -> 100\n", notYet, c.get(iMac1));
        CHECK(notYet == 0.6f && std::fabs(c.get(iMac1) - 100.0f / 127.0f) < 1e-6f, "CC Map: knob 1 moves Macro 1 once it crosses its value (soft takeover)");
        c.midi(0xB0, 75, 64); c.midi(0xB0, 75, 0); c.midi(0xB0, 75, 30); c.run(B);
        CHECK(std::fabs(c.get(P("XY Y")) - 30.0f / 127.0f) < 1e-6f, "knob 6 -> XY Y");
        Inst o; o.prog(0); o.midi(0xB0, 70, 100); o.run(B);
        CHECK(o.get(iMac1) == 0.0f, "CC Map Off: CC 70 moves nothing");
    }

    // CPU: a glide costs little (the block runs in 128-sample pieces).
    {
        auto timeIt = [&](bool glide) {
            Inst a; a.prog(9); a.chord(); a.run((int)SR);
            a.set(iStore, 1.0f); tap(a, iScene, 1, 9); a.set(iCut, 0.2f);
            a.set(iGlide, glideN(60.0f));
            if (glide) tap(a, iScene, 1, 9);
            const auto t0 = std::chrono::steady_clock::now();
            std::vector<float> L, R; a.render((int)(SR * 10), L, R, 512);
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        };
        timeIt(false);
        const double t0 = std::min(timeIt(false), timeIt(false)), t1 = std::min(timeIt(true), timeIt(true));
        printf("      10 s render: %.3f s still, %.3f s gliding (x%.2f)\n", t0, t1, t1 / t0);
        CHECK(t1 < 1.35 * t0, "a 60 s scene glide costs at most 35 % more CPU than the still sound (desktop)");
    }
    return finish();
}
