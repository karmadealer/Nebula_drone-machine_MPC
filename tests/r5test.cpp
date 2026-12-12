// r5test: the live performance on its own (engine refactor R5). LiveEngine (NebulaLive.h) is included directly,
// after the parameter ids only, without Nebula.cpp: no plugin instance; the engine works on a fake parameter set
// through a fake port that records what the engine asks of the rest of Nebula.
//
//   $Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/r5test.cpp -o <tmp>/r5test.exe
//   r5test.exe
//
// Checks: the header compiles with only the parameter ids before it; the engine is not polymorphic; the scene set
// leaves out the live parameters and the program set is inside it; at rest (every live parameter at its default) a
// tick writes nothing, asks for nothing, needs no pieces and leaves the output stage off; a scene stored and
// recalled glides on the 128-sample grid (continuous values in between, a switch at half-way, the exact targets at
// the end), Jump writes at once, a knob taking a parameter over leaves the glide; Quantize: the bar line found from
// the transport, a request waits for it and fires on it; a set-list favourite changes the program through the port;
// a mute fades in Mute Fade; FADE OUT reaches silence in Fade Time and lets the notes go once, then comes back;
// Safety leaves a quiet signal bit for bit and catches a loud one; pad notes (scenes, favourites, toggles) and the
// CC map's soft takeover; Swell In; the scene block saves -> reads -> saves byte for byte, a missing block is not
// read; two engines given the same calls give the same values.
#include "mpc_plugin.h"
#include "NebulaParams.h"   // the ids only (NEBULA_PARAM_DEFS not defined)
#include "NebulaLive.h"     // then the engine: it must need nothing else

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

static_assert(!std::is_polymorphic<LiveEngine>::value, "no virtual in the audio path");

using P = NebulaParamIds;

static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

static constexpr float kSr = 48000.0f;

// ---- a parameter set and the rest of Nebula, as the engine sees them --------------------------------------------
struct FakePort
{
    std::vector<mpc::Param> params;
    std::vector<float> v;              // normalised
    std::vector<std::string> progNames{"PAD One", "DRN Two", "BRS Three"};
    std::vector<std::vector<float>> progs;   // normalised values per program
    uint64_t clk = 0, nowAt = 0;
    int prog = 0, writes = 0, asks = 0, released = 0, mutates = 0, collapses = 0, redraws = 0;
    bool voices = false, fadingTop = false;

    FakePort()
    {
        for (int i = 0; i < P::kNumParams; ++i)
        {
            mpc::Param p = mpc::floatParam("p", "p", 0.0f, 100.0f, 0.0f);
            for (int b : {(int)P::kStore, (int)P::kJourney, (int)P::kJrnyLoop, (int)P::kFadeOut, (int)P::kSafety, (int)P::kHold,
                          (int)P::kCollapse, (int)P::kMuteWater, (int)P::kMuteStars, (int)P::kMuteGrain, (int)P::kMuteStr,
                          (int)P::kMuteTex, (int)P::kMuteCosmos, (int)P::kMuteCity, (int)P::kWaterOn})
                if (i == b) p = mpc::boolParam("b", "b", false);
            if (i == P::kScene || i == P::kSetList) p = mpc::intParam("s", "s", 0, 8, 0);
            if (i == P::kQuantize) p = mpc::intParam("q", "q", 0, 4, 0);
            if (i == P::kPadNotes) p = mpc::intParam("n", "n", 0, 5, 0);
            if (i == P::kCcMap) p = mpc::intParam("c", "c", 0, 3, 0);
            if (i >= P::kFav1 && i < P::kFav1 + 8) p = mpc::intParam("f", "f", 0, 2, 0);
            if (i == P::kSndType) p = mpc::intParam("t", "t", 0, 7, 0);
            if (i == P::kSndPage) p = mpc::intParam("g", "g", 0, 2, 0);
            if (i == P::kSound) p = mpc::intParam("o", "o", 0, 36, 0);
            if (i == P::kOsc1Wave) p = mpc::choiceParam("w", "w", {"A", "B", "C", "D"}, 0);
            params.push_back(p);
            v.push_back(p.toNormalised(p.def));
        }
        for (int k = 0; k < 3; ++k)
        {
            progs.push_back(v);
            progs[(size_t)k][(size_t)P::kCutoff] = 0.2f + 0.3f * (float)k;
        }
    }
    // parameters
    float plain(int i) const { return params[(size_t)i].toPlain(v[(size_t)i]); }
    int whole(int i) const { return (int)std::lround(plain(i)); }
    bool on(int i) const { return plain(i) >= 0.5f; }
    float norm(int i) const { return v[(size_t)i]; }
    bool isFloat(int i) const { return params[(size_t)i].kind == mpc::Param::Kind::Float; }
    float def(int i) const { return params[(size_t)i].def; }
    float normOf(int i, float x) const { return params[(size_t)i].toNormalised(x); }
    void quiet(int i, float x) { v[(size_t)i] = normOf(i, x); ++writes; }
    void store(int i, float n) { v[(size_t)i] = n; ++writes; }
    void set(int i, float x) { v[(size_t)i] = normOf(i, x); ++writes; }
    void flip(int i) { quiet(i, on(i) ? 0.0f : 1.0f); }
    void texChosen() {}
    void setPlain(int i, float x) { v[(size_t)i] = normOf(i, x); }
    // time
    float sr() const { return kSr; }
    uint64_t clock() const { return clk; }
    uint64_t now() const { return nowAt; }
    // programs
    int program() const { return prog; }
    void setProgram(int pr) { prog = pr; ++asks; }
    int numPrograms() const { return 3; }
    float progNorm(int pr, int i) const { return progs[(size_t)pr][(size_t)i]; }
    const std::vector<std::string>& names() const { return progNames; }
    float seamSec() const { return plain(P::kSeamless); }
    void keepKey(uint8_t*) const {}
    // instance
    bool under() const { return false; }
    bool engOnly() const { return false; }
    bool ownsOutput() const { return true; }
    bool topFading() const { return fadingTop; }
    bool anyVoice() const { return voices; }
    bool loading() const { return false; }
    int padBase() const { static const int kPadBase[6] = {-1, 0, 12, 24, 36, 48}; return kPadBase[mpc::dsp::clamp(whole(P::kPadNotes), 0, 5)]; }
    // requests
    void mutate() { ++mutates; ++asks; }
    void collapse() { ++collapses; ++asks; }
    void exDrop() {}
    void exTick() {}
    void exReset() {}
    bool exPending() const { return false; }
    int takePair() { return 0; }
    void pairGo(int, uint64_t) { ++asks; }
    void pairCheck() {}
    bool pairAsked() const { return false; }
    void clearPair() {}
    bool setBusy() const { return false; }
    void setBedProgram(int) { ++asks; }
    void releaseSolo() { ++released; ++asks; }
    void redraw() { ++redraws; }
    void requestDisplayUpdate() {}
};

static LiveEngine::Transport stopped(int frames = 128)
{
    LiveEngine::Transport t;
    t.rate = kSr; t.frames = frames;
    return t;
}

static LiveEngine::Transport playing(double ppq, int frames = 128)
{
    LiveEngine::Transport t = stopped(frames);
    t.playing = t.timed = true; t.bpm = 120.0; t.ppq = ppq; t.num = 4; t.den = 4;
    return t;
}

static std::unique_ptr<LiveEngine> fresh(FakePort& p)
{
    std::unique_ptr<LiveEngine> e(new LiveEngine());
    e->init();
    e->prepare(kSr);
    e->soundInit(p.progNames);
    e->reset(p, true);
    return e;
}

// Ticks on the 128 grid for `sec` seconds (the transport stopped).
static void run(LiveEngine& e, FakePort& p, double sec)
{
    const uint64_t end = p.clk + (uint64_t)(sec * kSr);
    while (p.clk < end) { e.tick(p, stopped()); p.clk += 128; }
}

int main()
{
    // ---- the sets ---------------------------------------------------------------------------------------------
    {
        FakePort p;
        auto e = fresh(p);
        bool inside = true;
        for (int i = 0; i < P::kNumParams; ++i) if (e->progSet()[i] && P::isLive(i)) inside = false;
        // A scene stores everything, but recalling it moves only the scene set: a live parameter stays.
        p.setPlain(P::kMuteFade, 3.0f);
        p.setPlain(P::kStore, 1.0f);
        e->paramChanged(p, P::kScene, 1.0f);
        p.setPlain(P::kMuteFade, 7.0f);
        p.setPlain(P::kSceneGlide, 0.0f);
        e->paramChanged(p, P::kScene, 1.0f);
        run(*e, p, 0.01);
        const bool liveOut = p.plain(P::kMuteFade) == 7.0f;
        CHECK(inside, "the program set holds no live parameter");
        CHECK(liveOut, "a scene recalled leaves the live parameters (Mute Fade) alone");
    }

    // ---- at rest --------------------------------------------------------------------------------------------------
    {
        FakePort p;
        auto e = fresh(p);
        p.writes = p.asks = 0;
        for (int k = 0; k < 200; ++k) { e->tick(p, stopped(37)); p.clk += 37; }
        CHECK(p.writes == 0 && p.asks == 0, "at rest a tick writes no parameter and asks for nothing");
        CHECK(!e->moving(p) && !e->outRuns() && !e->gliding() && !e->journeyRuns(), "at rest: no pieces, no output stage");
        bool unit = true;
        for (int k = 0; k < LiveEngine::kMutes; ++k) unit = unit && e->mute(k) == 1.0f;
        CHECK(unit, "at rest every mute gain is exactly 1");
    }

    // ---- a scene glide -------------------------------------------------------------------------------------------
    {
        FakePort p;
        auto e = fresh(p);
        p.setPlain(P::kCutoff, 20.0f); p.setPlain(P::kOsc1Wave, 0.0f);
        p.setPlain(P::kStore, 1.0f);
        e->paramChanged(p, P::kScene, 2.0f);
        const float aCut = p.norm(P::kCutoff), aWave = p.norm(P::kOsc1Wave);
        CHECK(!p.on(P::kStore) && p.whole(P::kScene) == 0, "STORE + a scene tap stores it and disarms STORE");
        p.setPlain(P::kCutoff, 80.0f); p.setPlain(P::kOsc1Wave, 3.0f);
        const float bCut = p.norm(P::kCutoff), bWave = p.norm(P::kOsc1Wave);
        p.setPlain(P::kSceneGlide, 2.0f);
        p.clk = 128 * 1000;
        e->paramChanged(p, P::kScene, 2.0f);
        e->tick(p, stopped()); p.clk += 128;
        CHECK(e->gliding() && e->moving(p), "the scene glide starts at the next tick");
        bool between = true, monotone = true;
        float last = bCut;
        bool waveHalf = true;
        const uint64_t start = p.clk - 128;
        while (e->gliding())
        {
            e->tick(p, stopped()); p.clk += 128;
            const float c = p.norm(P::kCutoff);
            const double prog = (double)(p.clk - 128 - start) / (2.0 * kSr);
            if (e->gliding()) between = between && c <= bCut && c >= aCut;
            monotone = monotone && c <= last;
            last = c;
            if (e->gliding() && prog < 0.45) waveHalf = waveHalf && p.norm(P::kOsc1Wave) == bWave;
            if (e->gliding() && prog > 0.55) waveHalf = waveHalf && p.norm(P::kOsc1Wave) == aWave;
            if (p.clk > start + (uint64_t)(3.0 * kSr)) break;
        }
        CHECK(between && monotone, "a continuous value glides between the two sounds");
        CHECK(waveHalf, "a switch changes at half-way");
        CHECK(!e->gliding() && p.norm(P::kCutoff) == aCut && p.norm(P::kOsc1Wave) == aWave, "the glide ends on the scene's exact values");
        CHECK(p.whole(P::kScene) == 2, "the Scene parameter shows the scene reached");

        // Jump.
        p.setPlain(P::kCutoff, 50.0f);
        p.setPlain(P::kSceneGlide, 0.0f);
        e->paramChanged(p, P::kScene, 2.0f);
        e->tick(p, stopped()); p.clk += 128;
        CHECK(!e->gliding() && p.norm(P::kCutoff) == aCut, "Scene Glide 0 = Jump: at once");

        // Taken over.
        p.setPlain(P::kCutoff, 90.0f);
        p.setPlain(P::kSceneGlide, 2.0f);
        e->paramChanged(p, P::kScene, 2.0f);
        run(*e, p, 0.5);
        p.setPlain(P::kCutoff, 33.0f);
        const float mine = p.norm(P::kCutoff);
        run(*e, p, 2.0);
        CHECK(p.norm(P::kCutoff) == mine, "a knob turned during a glide takes the parameter over");

        // An edit of a sound parameter: no longer the scene.
        e->edited(p, P::kCutoff);
        CHECK(p.whole(P::kScene) == 0, "a sound parameter edited by hand: the Scene shows None");
    }

    // ---- Quantize --------------------------------------------------------------------------------------------------
    {
        FakePort p;
        auto e = fresh(p);
        p.setPlain(P::kQuantize, 1.0f);
        const int64_t d = e->barIn(p, playing(0.5));
        CHECK(d == 84000, "Quantize 1 bar, 4/4 at 120 BPM, 0.5 beats in: the line in 84000 samples");
        CHECK(e->barIn(p, stopped()) == 0 && e->barIn(p, playing(3.999)) == 0, "stopped, or the line inside the block: now");
        p.setPlain(P::kFav1, 2.0f);
        e->paramChanged(p, P::kSetList, 1.0f);
        CHECK(e->waits(p) == false, "not playing yet: a press does not wait");
        e->tick(p, playing(0.5)); p.clk += 128;
        CHECK(e->waits(p) && p.prog == 0 && e->moving(p), "playing: the favourite waits for the bar line");
        double ppq = 0.5;
        int ticks = 0;
        while (p.prog == 0 && ticks < 2000) { ppq += 128.0 * 2.0 / kSr; e->tick(p, playing(ppq)); p.clk += 128; ++ticks; }
        CHECK(p.prog == 2 && ppq > 3.99 && ppq < 4.01, "it fires on the bar line: the program changes (through the port)");
        // COLLAPSE and MUTATE wait as well.
        p.collapses = p.mutates = 0;
        e->collapseLater();
        e->askMutate();
        e->tick(p, playing(4.5)); p.clk += 128;
        CHECK(p.collapses == 0 && p.mutates == 0 && (e->barShown() & 3) == 3, "COLLAPSE / MUTATE wait (texts: Next bar)");
        e->tick(p, playing(7.999)); p.clk += 128;
        CHECK(p.collapses == 1 && p.mutates == 1, "and act at the line");
    }

    // ---- mutes -------------------------------------------------------------------------------------------------------
    {
        FakePort p;
        auto e = fresh(p);
        p.setPlain(P::kMuteFade, 1.0f);
        p.setPlain(P::kMuteWater, 1.0f);
        run(*e, p, 0.5);
        const float half = e->mute(0);
        CHECK(half > 0.4f && half < 0.6f && e->moving(p), "Mute Water: half-way after half of Mute Fade");
        run(*e, p, 0.6);
        CHECK(e->mute(0) == 0.0f && !e->moving(p) && e->mute(1) == 1.0f, "muted after Mute Fade; the others untouched");
    }

    // ---- FADE OUT, Safety --------------------------------------------------------------------------------------------
    {
        FakePort p;
        auto e = fresh(p);
        p.setPlain(P::kFadeTime, 5.0f);
        p.setPlain(P::kFadeOut, 1.0f);
        e->tick(p, stopped()); p.clk += 128;
        CHECK(e->outRuns() && e->fading(), "FADE OUT on: the output stage runs");
        int n = 0;
        float l = 1.0f, r = 1.0f;
        while (!e->faded() && n < (int)(6.0f * kSr))
        {
            for (int i = 0; i < 128; ++i) { l = 1.0f; r = 1.0f; e->outSample(l, r); ++n; }
            e->outEnd(p);
        }
        CHECK(e->faded() && l == 0.0f && r == 0.0f && std::abs(n - (int)(5.0f * kSr)) <= (int)(0.02f * 5.0f * kSr), "silent after Fade Time");
        CHECK(p.released == 1, "the held notes let go once");
        e->outEnd(p);
        CHECK(p.released == 1, "only once");
        p.setPlain(P::kFadeOut, 0.0f);
        e->tick(p, stopped()); p.clk += 128;
        for (int k = 0; k < (int)(2.2f * kSr) / 128; ++k) { for (int i = 0; i < 128; ++i) { l = 1.0f; r = 1.0f; e->outSample(l, r); } e->outEnd(p); }
        CHECK(!e->fading() && !e->outRuns() && l == 1.0f, "FADE OUT off: back in 2 s, then the stage is off again");

        p.setPlain(P::kSafety, 1.0f);
        e->tick(p, stopped()); p.clk += 128;
        bool same = true;
        for (int i = 0; i < 48000; ++i) { float a = 0.3f * std::sin(0.01f * (float)i), b = a; const float a0 = a; e->outSample(a, b); same = same && a == a0 && b == a0; }
        CHECK(e->outRuns() && same, "Safety on: a quiet signal passes bit for bit");
        float peak = 0.0f;
        for (int i = 0; i < 48000; ++i) { float a = 8.0f, b = -8.0f; e->outSample(a, b); if (i > 24000) peak = std::max(peak, std::fabs(a)); }
        CHECK(peak < 4.0f, "and a sudden loud one is caught");
    }

    // ---- pads, CC map ---------------------------------------------------------------------------------------------------
    {
        FakePort p;
        auto e = fresh(p);
        p.setPlain(P::kPadNotes, 4.0f);   // base C1 = 36
        p.setPlain(P::kCcMap, 1.0f);      // CC 70..77
        e->tick(p, stopped()); p.clk += 128;
        CHECK(!e->pad(p, true, false, 35) && !e->pad(p, true, false, 36 + 28), "notes outside the 28 pads play");
        CHECK(e->pad(p, true, false, 36 + 16) && p.on(P::kMuteWater), "+16: Mute Water flips on");
        CHECK(e->pad(p, false, true, 36 + 16) && p.on(P::kMuteWater), "a note off does nothing (but is the pad's)");
        CHECK(e->pad(p, true, false, 36 + 16) && !p.on(P::kMuteWater), "and flips off");
        p.setPlain(P::kFav1 + 1, 1.0f);
        e->pad(p, true, false, 36 + 9);
        e->tick(p, stopped()); p.clk += 128;
        CHECK(p.prog == 1 && p.whole(P::kSetList) == 2, "+9: favourite 2, its program");
        p.setPlain(P::kStore, 1.0f);
        e->pad(p, true, false, 36 + 3);
        CHECK(!p.on(P::kStore) && p.whole(P::kScene) == 4, "STORE + pad +3: scene 4 stored, shown");
        const int before = p.mutates;
        e->pad(p, true, false, 36 + 23);
        e->tick(p, stopped()); p.clk += 128;
        CHECK(p.mutates == before + 1, "+23: MUTATE");

        // CC: Macro 1 at 0.5; a knob at 0 does not jump it; crossing it picks it up.
        p.store(P::kMacro1, 0.5f);
        const float m0 = p.norm(P::kMacro1);
        e->cc(p, true, 70, 0);
        CHECK(p.norm(P::kMacro1) == m0, "CC Map: a knob far from the value does not move it");
        e->cc(p, true, 70, 80);
        CHECK(p.norm(P::kMacro1) == 80.0f / 127.0f, "crossing the value picks it up");
        e->cc(p, true, 70, 90);
        CHECK(p.norm(P::kMacro1) == 90.0f / 127.0f, "then it follows");
        CHECK(!e->cc(p, false, 70, 10) && !e->cc(p, true, 69, 10), "other events pass");
    }

    // ---- Swell In ------------------------------------------------------------------------------------------------------
    {
        FakePort p;
        auto e = fresh(p);
        CHECK(e->swellMs(p, true) == 0.0f, "Swell In off: 0");
        p.setPlain(P::kSwellIn, 4.0f);
        p.nowAt = 1000;
        CHECK(std::fabs(e->swellMs(p, true) - 4000.0f) < 0.01f, "the first note opens a 4 s swell");
        p.voices = true;
        p.nowAt = 1000 + (uint64_t)kSr;
        CHECK(std::fabs(e->swellMs(p, true) - 3000.0f) < 0.01f, "a note 1 s later ends with it");
        p.nowAt = 1000 + (uint64_t)(5.0f * kSr);
        CHECK(e->swellMs(p, true) == 0.0f, "after the swell: its own attack");
        p.fadingTop = true; p.voices = false;
        CHECK(e->swellMs(p, true) == 0.0f, "FADE OUT running: no swell");
    }

    // ---- the scene block -----------------------------------------------------------------------------------------------
    {
        FakePort p;
        auto e = fresh(p);
        p.setPlain(P::kCutoff, 12.0f); p.setPlain(P::kStore, 1.0f); e->paramChanged(p, P::kScene, 1.0f);
        p.setPlain(P::kCutoff, 77.0f); p.setPlain(P::kStore, 1.0f); e->paramChanged(p, P::kScene, 3.0f);
        std::vector<uint8_t> a, b;
        StateWriter wa{a}; e->saveScenes(wa);
        FakePort q;
        auto f = fresh(q);
        size_t z = 0;
        auto same = [](int, float o) { return o; };
        const bool read = f->readScenes(q, a.data(), a.size(), z, StateCodec::kSchemaVersion, same);
        StateWriter wb{b}; f->saveScenes(wb);
        CHECK(read && z == a.size() && a == b, "scenes: save -> read -> save, byte for byte");
        std::vector<uint8_t> none{0, 8, 0, 0};
        size_t z0 = 0;
        CHECK(!f->readScenes(q, none.data(), none.size(), z0, StateCodec::kSchemaVersion, same) && z0 == 0, "no scene block: nothing read");
        f->clearScenes();
        std::vector<uint8_t> c;
        StateWriter wc{c}; f->saveScenes(wc);
        CHECK(c.size() == 4 + 8, "cleared: eight empty scenes");
    }

    // ---- determinism ----------------------------------------------------------------------------------------------------
    {
        FakePort p1, p2;
        auto e1 = fresh(p1);
        auto e2 = fresh(p2);
        for (FakePort* p : {&p1, &p2})
        {
            p->setPlain(P::kCutoff, 10.0f); p->setPlain(P::kStore, 1.0f);
        }
        e1->paramChanged(p1, P::kScene, 1.0f); e2->paramChanged(p2, P::kScene, 1.0f);
        for (FakePort* p : {&p1, &p2}) { p->setPlain(P::kStore, 1.0f); p->setPlain(P::kCutoff, 95.0f); }
        e1->paramChanged(p1, P::kScene, 2.0f); e2->paramChanged(p2, P::kScene, 2.0f);
        for (FakePort* p : {&p1, &p2}) { p->setPlain(P::kJourney, 1.0f); p->setPlain(P::kLeg1Time, 1.0f); p->setPlain(P::kLeg2Time, 1.0f); p->setPlain(P::kSceneGlide, 1.0f); }
        bool same = true, moved = false;
        for (int k = 0; k < 30000; ++k)
        {
            e1->tick(p1, stopped(37)); p1.clk += 37;
            e2->tick(p2, stopped(37)); p2.clk += 37;
            same = same && p1.v == p2.v;
            moved = moved || p1.norm(P::kCutoff) != p1.progs[0][(size_t)P::kCutoff];
        }
        CHECK(e1->journeyRuns() && moved, "a journey over two scenes runs");
        CHECK(same, "two engines given the same calls write the same values");
    }

    printf(fails ? "\n%d FAILED\n" : "\nALL PASS\n", fails);
    return fails ? 1 : 0;
}
