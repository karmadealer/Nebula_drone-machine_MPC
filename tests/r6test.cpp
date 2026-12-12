// r6test: the movement on its own (engine refactor R6). ModulationEngine (NebulaModulation.h, with its support class
// Evolution, NebulaEvolution.h) is included directly, after the parameter ids only (the state codec's), without
// Nebula.cpp: no plugin instance; the engine reads snapshot structs filled here and talks to the rest of Nebula through a fake port that
// counts what it is asked.
//
//   $Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/r6test.cpp -o <tmp>/r6test.exe
//   r6test.exe
//
// Checks: the header compiles with only the parameter ids before it; the engine and the evolution are not polymorphic; at rest (no route) a tick
// moves nothing (every destination 0, detune x1, width and gain 1), asks the port for the pressure and DUO's BED once
// and never for the Flyby settings; a macro route slews to its target (the first step is exactly the slew
// coefficient's share, the target is reached exactly, a tick with advance = false snaps); the cutoff is rate-limited
// to 0.05 oct per tick; an LFO route moves its LFO's phase and its destination, forEachRoute() / usesSource() name the
// routes; the Black Hole's dilation scales every clock and 1.0 gives them back; Express pressure into a destination,
// and into POWER (no route then, the gain rises); Flyby: the settings are read once, when the pass starts (a knob
// turned during the pass changes nothing), a pass ends at rest, a cut pass glides out, dropRequests() drops a press;
// CAPTURE / RECALL: the LFO phases, the sources and the evolution clock come back bit for bit, the outputs glide over
// the jump, a RECALL without a capture does nothing; RE-EVOLVE: a new generation and seed, the lanes glide; Evo
// Freeze holds the clock; Orbit: the clock from the song position, Orbit Sync's step; Follow; hardReset(); the
// ModState / SrcState blocks pack -> read back equal and bad values are refused; two engines given the same calls
// give the same frames.
#include "mpc_plugin.h"
#include "NebulaParams.h"       // the ids only (NEBULA_PARAM_DEFS not defined)
#include "NebulaModulation.h"   // then the engine: it must need nothing else

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <type_traits>
#include <vector>

static_assert(!std::is_polymorphic<ModulationEngine>::value, "no virtual in the audio path");
static_assert(!std::is_polymorphic<Evolution>::value, "no virtual in the audio path");

using Move = nebula::Move;

static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

static constexpr float kSr = 48000.0f;
static constexpr int kChunk = ModulationEngine::kChunk;

// ---- the rest of Nebula, as the engine sees it --------------------------------------------------------------------
struct FakePort
{
    float prs = 0.0f, speed = 100.0f, dist = 50.0f;
    int dir = 0;
    int prsCalls = 0, flyReads = 0, bedCalls = 0;
    float pressure() { ++prsCalls; return prs; }
    float flySpeed() { ++flyReads; return speed; }
    float flyDist() { return dist; }
    int flyDir() { return dir; }
    void bedMod(float* raw) { ++bedCalls; (void)raw; }
};

static ParamSnapshot::Mod restMod()
{
    ParamSnapshot::Mod m{};
    for (int i = 0; i < Move::kLfos; ++i) { m.lfoRate[i] = 1.0f; m.lfoDiv[i] = 10; }
    m.gravRate = 60.0f;
    m.prsGlide = 100.0f;
    m.tideTime = 10.0f; m.chaosRate = 1.0f; m.walkRate = 1.0f; m.followTime = 300.0f; m.followGain = 50.0f;
    m.vlfoRate = 1.0f;
    return m;
}
static ParamSnapshot::Evo restEvo()
{
    ParamSnapshot::Evo e{};
    e.speed = 50.0f; e.depth = 50.0f; e.randomness = 50.0f; e.variation = 50.0f; e.orbDiv = 3;
    return e;
}

// One engine with its port, ticked like Nebula does: the movement, then the evolution, on the 32-sample grid.
struct Rig
{
    ModulationEngine e;
    FakePort p;
    ModulationEngine::Tick t;
    double ppqPerSample = 120.0 / 60.0 / (double)kSr;
    bool orbit = false;
    uint32_t hash = 0x1234u;
    bool lastCaptured = false;

    Rig() { e.prepare(kSr); }
    void read(const ParamSnapshot::Mod& m, const ParamSnapshot::Evo& ev)
    {
        e.readRoutes(m, 120.0);
        e.readSources(m, 120.0, 4.0);
        const float seg = e.readEvolution(ev);
        e.readOrbit(ev, seg, orbit, 120.0, 4.0);
    }
    void tick(bool advance = true)
    {
        t.advance = advance;
        e.tick(p, t);
        ModulationEngine::EvoTick et;
        et.advance = advance;
        et.ppq = t.ppq;
        et.ppqPerSample = ppqPerSample;
        et.beatsPerBar = 4.0;
        et.lfoInc = 0.5f * (float)kChunk / kSr;
        et.wow = 0.3f;
        et.hash = hash;
        lastCaptured = e.evolve(et);
        if (advance) t.ppq += ppqPerSample * (double)kChunk;
    }
    void run(int n) { for (int i = 0; i < n; ++i) tick(); }
    const ModFrame& f() const { return e.frame(); }
};

static bool atRest(const ModFrame& f)
{
    bool z = true;
    for (int k = 0; k < ModFrame::kN; ++k) z = z && f.cur[k] == 0.0f;
    return z && f.cents == 0.0f && f.detMul == 1.0f && f.cut == 0.0f && f.reso == 0.0f && f.pan1 == 0.0f
        && f.wid1 == 1.0f && f.gain1 == 1.0f && f.power == 0.0f && f.rear == 0.0f;
}

static bool sameFrame(const ModFrame& a, const ModFrame& b)
{
    return std::memcmp(a.cur, b.cur, sizeof a.cur) == 0 && std::memcmp(a.lane, b.lane, sizeof a.lane) == 0
        && a.cents == b.cents && a.detMul == b.detMul && a.cut == b.cut && a.pan1 == b.pan1 && a.wid1 == b.wid1
        && a.gain1 == b.gain1 && a.rear == b.rear && a.power == b.power && a.vlfoPh == b.vlfoPh
        && a.evo.t == b.evo.t && a.evo.filtPh == b.evo.filtPh && a.lfoOff == b.lfoOff && a.wowOff == b.wowOff;
}

static std::vector<uint8_t> toBytes(const uint32_t* w, int n)
{
    std::vector<uint8_t> b((size_t)n * 4);
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < 4; ++k) b[(size_t)i * 4 + (size_t)k] = (uint8_t)(w[i] >> (8 * k));
    return b;
}

int main()
{
    // ---- at rest --------------------------------------------------------------------------------------------------
    {
        Rig r;
        r.read(restMod(), restEvo());
        r.run(200);
        CHECK(atRest(r.f()), "at rest: every destination 0, detune x1, width and gain 1, no POWER, no rear");
        CHECK(r.p.prsCalls == 200 && r.p.bedCalls == 200, "a tick asks the port for the pressure and DUO's BED once");
        CHECK(r.p.flyReads == 0, "no Flyby pass: the Flyby settings are never read");
        int routes = 0;
        r.e.forEachRoute([&](int) { ++routes; });
        bool used = false;
        for (int s = 1; s < Move::kSources; ++s) used = used || r.e.usesSource(s);
        CHECK(routes == 0 && !used && !r.e.followOn(), "no route: forEachRoute() names none, no source is used");
    }

    // ---- a macro route: the slew --------------------------------------------------------------------------------
    {
        Rig r;
        ParamSnapshot::Mod m = restMod();
        m.macro[0] = 100.0f; m.macDst[0][0] = Move::kPitch; m.macAmt[0][0] = 50.0f;
        r.read(m, restEvo());
        r.tick();
        const float sl = 1.0f - std::exp(-(float)kChunk / (0.010f * kSr));
        CHECK(r.f().cur[Move::kPitch] == sl * 0.5f, "a macro route: the first tick moves the slew coefficient's share");
        r.run(400);
        CHECK(r.f().cur[Move::kPitch] == 0.5f && r.f().cents == 100.0f, "the slew reaches the target exactly (+100 cents)");
        int dst = -1, n = 0;
        r.e.forEachRoute([&](int d) { dst = d; ++n; });
        CHECK(n == 1 && dst == Move::kPitch, "forEachRoute() names the macro route's destination");
        m.macAmt[0][0] = 0.0f;
        r.read(m, restEvo());
        r.tick(false);
        CHECK(r.f().cur[Move::kPitch] == 0.0f && r.f().cents == 0.0f, "advance = false: the slews snap to the destination");
    }

    // ---- the cutoff's rate limit --------------------------------------------------------------------------------
    {
        Rig r;
        ParamSnapshot::Mod m = restMod();
        m.macro[1] = 100.0f; m.macDst[1][0] = Move::kCutoff; m.macAmt[1][0] = 100.0f;
        r.read(m, restEvo());
        float maxStep = 0.0f, last = 0.0f;
        for (int i = 0; i < 1500; ++i)
        {
            r.tick();
            maxStep = std::max(maxStep, std::fabs(r.f().cut - last));
            last = r.f().cut;
        }
        CHECK(maxStep <= 0.05f + 1.0e-6f && std::fabs(r.f().cut - 3.0f) < 1.0e-4f,
              "the cutoff moves at most 0.05 oct per tick and reaches +3 oct");
    }

    // ---- an LFO route, the clocks and the dilation ----------------------------------------------------------------
    {
        Rig r;
        ParamSnapshot::Mod m = restMod();
        m.slotSrc[0] = 1; m.slotDst[0] = Move::kPan; m.slotAmt[0] = 100.0f;
        r.read(m, restEvo());
        float lo = 1.0f, hi = -1.0f;
        for (int i = 0; i < 2000; ++i) { r.tick(); lo = std::min(lo, r.f().pan1); hi = std::max(hi, r.f().pan1); }
        CHECK(r.e.state().lfo[0] > 0.0 && hi - lo > 1.0f && lo >= -1.0f && hi <= 1.0f, "LFO 1 -> Pan: the phase runs, the pan swings within -1..1");
        CHECK(r.e.usesSource(1) && !r.e.usesSource(2) && !r.e.usesSource(Move::kSrcChaos), "usesSource(): LFO 1 only");
        const ModulationEngine::Rates b = r.e.rates();
        r.e.dilate(b, 0.5f);
        const ModulationEngine::Rates h = r.e.rates();
        CHECK(h.lfo[0] == b.lfo[0] * 0.5 && h.grav == b.grav * 0.5 && h.vlfo == b.vlfo * 0.5 && h.evo == b.evo * 0.5,
              "dilate(): every clock (LFOs, Gravity, Vox LFO, evolution) at tf");
        r.e.dilate(b, 1.0f);
        const ModulationEngine::Rates o = r.e.rates();
        CHECK(o.lfo[0] == b.lfo[0] && o.evo == b.evo && o.grav == b.grav, "dilate() at 1: the clocks as read");
    }

    // ---- Express and POWER ----------------------------------------------------------------------------------------
    {
        Rig r;
        ParamSnapshot::Mod m = restMod();
        m.exDst[0] = Move::kCutoff; m.exDepth[0] = 100.0f;
        r.read(m, restEvo());
        r.p.prs = 1.0f;
        r.run(300);
        int n = 0;
        r.e.forEachRoute([&](int d) { n += d == Move::kCutoff; });
        CHECK(r.f().cur[Move::kCutoff] > 0.5f && n == 1, "pressure 1 -> Cutoff: the pressure opens the filter, a route");
        m.exDst[0] = Move::kPower;
        r.read(m, restEvo());
        int routes = 0;
        r.e.forEachRoute([&](int) { ++routes; });
        r.run(300);
        CHECK(routes == 0 && r.f().power > 0.9f && r.f().gain1 > 1.1f, "pressure 1 -> POWER: no route, the gesture lifts the gain");
        r.p.prs = 0.0f;
        r.run(3000);
        CHECK(r.f().power == 0.0f, "pressure released: POWER back to 0");
    }

    // ---- Flyby: the settings at the start of a pass -------------------------------------------------------------
    {
        Rig r;
        r.read(restMod(), restEvo());
        r.p.dir = 0;
        r.e.requestFly();
        r.tick();
        CHECK(r.p.flyReads == 1, "a Flyby press: the settings are read at the next tick");
        r.p.speed = 0.0f;   // a knob turned during the pass
        float maxGain = 1.0f, maxPan = 0.0f;
        for (int i = 0; i < 2000; ++i) { r.tick(); maxGain = std::max(maxGain, r.f().gain1); maxPan = std::max(maxPan, std::fabs(r.f().pan1)); }
        CHECK(r.p.flyReads == 1, "during the pass the settings are not read again");
        CHECK(maxGain > 1.0f && maxPan > 0.05f, "the pass moves the gain and the pan");
        r.run(3000);   // 3 s at Speed 100 (= 4500 ticks), then the slews
        CHECK(atRest(r.f()), "the pass ends at rest");
        // A cut pass: a press during a pass glides the old one out.
        r.p.speed = 100.0f;
        r.e.requestFly();
        r.run(1500);
        const float before = r.f().pan1;
        r.e.requestFly();
        r.tick();
        CHECK(r.p.flyReads == 3 && std::fabs(r.f().pan1 - before) < 0.02f, "a press during a pass: a new pass, the old one glides out");
        r.e.requestFly();
        r.e.dropRequests();
        r.tick();
        CHECK(r.p.flyReads == 3, "dropRequests() drops a pending Flyby press");
        r.e.hardReset(true);
        r.run(400);
        CHECK(atRest(r.f()), "hardReset(): no pass any more");
    }

    // ---- CAPTURE / RECALL ---------------------------------------------------------------------------------------
    {
        Rig r;
        ParamSnapshot::Mod m = restMod();
        m.slotSrc[0] = 1; m.slotDst[0] = Move::kPan; m.slotAmt[0] = 100.0f;
        m.slotSrc[1] = Move::kSrcChaos; m.slotDst[1] = Move::kDetune; m.slotAmt[1] = 30.0f;
        r.read(m, restEvo());
        r.run(700);
        r.hash = 0xBEEFu;
        r.e.requestCapture();
        CHECK(r.e.capturing() && !r.e.evoCaptured(), "a CAPTURE press: capturing() until the next tick");
        r.tick();
        CHECK(!r.e.capturing() && r.lastCaptured && r.e.evoCaptured() && r.e.captureHash() == 0xBEEFu,
              "after the tick: captured, with the sound's hash");
        const double lfo = r.e.state().lfo[0], t = r.f().evo.t;
        const ModulationEngine::SrcState src = r.e.sources();
        r.run(900);
        CHECK(r.e.state().lfo[0] != lfo && r.f().evo.t != t, "the movement runs on after the capture");
        const float pan = r.f().pan1;
        r.e.requestRecall();
        CHECK(r.e.recalling(), "a RECALL press with a capture: recalling()");
        r.tick();
        const ModulationEngine::SrcState now = r.e.sources();
        CHECK(r.e.state().lfo[0] == lfo && r.f().evo.t == t, "RECALL: the LFO phases and the evolution clock as captured, bit for bit");
        CHECK(now.x == src.x && now.y == src.y && now.z == src.z && now.walkN == src.walkN, "RECALL: the sources replay from the capture");
        CHECK(std::fabs(r.f().pan1 - pan) < 0.02f, "RECALL: the output glides over the jump");

        Rig q;
        q.read(restMod(), restEvo());
        q.e.requestRecall();
        CHECK(!q.e.recalling(), "a RECALL press without a capture does nothing");
        q.run(10);
        CHECK(!q.e.evoCaptured() && atRest(q.f()), "... and leaves everything at rest");
    }

    // ---- the evolution: RE-EVOLVE, Freeze, Orbit ----------------------------------------------------------------
    {
        Rig r;
        r.read(restMod(), restEvo());
        r.run(3000);
        bool inRange = true;
        for (int l = 0; l < ModFrame::kLanes; ++l) inRange = inRange && std::fabs(r.f().lane[l]) <= 1.0f;
        CHECK(r.f().evo.t > 0.0 && inRange, "the evolution clock runs, the lanes stay within -1..1");
        const uint32_t seed = r.f().evo.varSeed;
        r.e.requestReEvolve();
        float prev[ModFrame::kLanes], maxStep = 0.0f;
        std::memcpy(prev, r.f().lane, sizeof prev);
        for (int i = 0; i < 300; ++i)
        {
            r.tick();
            for (int l = 0; l < ModFrame::kLanes; ++l) { maxStep = std::max(maxStep, std::fabs(r.f().lane[l] - prev[l])); prev[l] = r.f().lane[l]; }
        }
        CHECK(r.f().evo.gen == 1 && r.f().evo.varSeed != seed, "RE-EVOLVE: a new generation and seed");
        CHECK(maxStep < 0.01f, "RE-EVOLVE: the lanes glide to the new path");

        ParamSnapshot::Evo ev = restEvo();
        ev.freeze = true;
        r.read(restMod(), ev);
        const double t = r.f().evo.t;
        r.run(500);
        CHECK(r.f().evo.t == t, "Evo Freeze: the clock holds");

        Rig o;
        o.orbit = true;
        ParamSnapshot::Evo oe = restEvo();
        oe.orbit = true; oe.orbitLen = 0;   // 4 bars
        o.read(restMod(), oe);
        CHECK(o.e.orbiting() && o.e.orbitBars() == 4, "Orbit on and playing: orbiting(), Orbit Len 4 bars");
        const float seg = 120.0f * std::pow(60.0f, -0.5f);
        const int K = std::max(2, (int)std::lround(4.0 * 2.0 / (double)seg));
        o.t.ppq = 8.0;   // half the orbit
        o.tick();
        CHECK(o.f().evo.t == 0.5 * (double)K, "Orbit: the evolution clock from the song position");
        oe.orbSync = true; oe.orbDiv = 3;   // 4 bars
        o.read(restMod(), oe);
        CHECK(o.e.rates().evo == (double)kChunk * 120.0 / (60.0 * 4.0 * 4.0 * (double)kSr), "Orbit Sync: one segment = Orbit Div bars");
    }

    // ---- Follow, the sources, hardReset ---------------------------------------------------------------------------
    {
        Rig r;
        ParamSnapshot::Mod m = restMod();
        m.slotSrc[0] = Move::kSrcFollow; m.slotDst[0] = Move::kCutoff; m.slotAmt[0] = 100.0f;
        m.slotSrc[1] = Move::kSrcWalk; m.slotDst[1] = Move::kWidth; m.slotAmt[1] = 50.0f;
        r.read(m, restEvo());
        CHECK(r.e.followOn() && r.e.usesSource(Move::kSrcFollow), "a Follow route: followOn()");
        r.run(100);
        CHECK(r.f().cur[Move::kCutoff] == 0.0f, "Follow: silence leaves the destination at 0");
        float sig[kChunk];
        for (int i = 0; i < kChunk; ++i) sig[i] = 0.5f * std::sin(0.3f * (float)i);
        for (int i = 0; i < 300; ++i) { r.e.follow(sig, sig, 0, kChunk); r.tick(); }
        CHECK(r.f().cur[Move::kCutoff] > 0.2f, "Follow: a loud bus opens the filter");
        CHECK(r.e.sources().walkN > 0, "a Walk route: the walk runs");
        r.e.hardReset(false);
        const ModulationEngine::SrcState s = r.e.sources();
        CHECK(s.x == -6.0 && s.y == -8.0 && s.z == 22.0 && s.walkN == 0 && s.walk == 0.0f, "hardReset(): the sources from their start");
        r.run(50);
        const ModulationEngine::SrcState keep = r.e.sources();
        r.e.hardReset(true);
        CHECK(r.e.sources().walkN == keep.walkN, "hardReset(keepSources): the adopted sources stay");
    }

    // ---- the state blocks -------------------------------------------------------------------------------------------
    {
        Rig r;
        ParamSnapshot::Mod m = restMod();
        m.slotSrc[0] = 1; m.slotDst[0] = Move::kPan; m.slotAmt[0] = 100.0f;
        m.slotSrc[1] = Move::kSrcChaos; m.slotDst[1] = Move::kDetune; m.slotAmt[1] = 30.0f;
        m.gravity = 50.0f;
        r.read(m, restEvo());
        r.run(1234);
        uint32_t w[ModulationEngine::kModBytes / 4];
        ModulationEngine::packMod(r.e.state(), w);
        std::vector<uint8_t> b = toBytes(w, (int)(ModulationEngine::kModBytes / 4));
        ModulationEngine::ModState back;
        ModulationEngine::readMod(b.data(), back);
        bool same = back.grav == r.e.state().grav;
        for (int i = 0; i < Move::kLfos; ++i) same = same && back.lfo[i] == r.e.state().lfo[i];
        CHECK(same && r.e.state().grav > 0.0, "ModState: pack -> read gives the phases back bit for bit");
        const double nan = std::numeric_limits<double>::quiet_NaN();
        ModulationEngine::ModState bad = r.e.state();
        bad.lfo[2] = nan;
        ModulationEngine::packMod(bad, w);
        b = toBytes(w, (int)(ModulationEngine::kModBytes / 4));
        ModulationEngine::readMod(b.data(), back);
        CHECK(back.lfo[2] == 0.0 && back.lfo[0] == r.e.state().lfo[0], "ModState: a bad phase is read as 0");

        uint32_t sw[ModulationEngine::kSrcWords];
        const ModulationEngine::SrcState s = r.e.sources();
        ModulationEngine::packSrc(s, sw);
        std::vector<uint8_t> sb = toBytes(sw, ModulationEngine::kSrcWords);
        CHECK(sb.size() == ModulationEngine::kSrcBytes, "SrcState: kSrcWords words = kSrcBytes bytes");
        ModulationEngine::SrcState sr;
        const bool ok = ModulationEngine::readSrc(sb.data(), sr);
        CHECK(ok && sr.x == s.x && sr.y == s.y && sr.z == s.z && sr.vlfo == s.vlfo && sr.walk == s.walk && sr.walkS == s.walkS
              && sr.walkN == s.walkN, "SrcState: pack -> read gives the sources back bit for bit");
        ModulationEngine::SrcState sbad = s;
        sbad.y = nan;
        ModulationEngine::packSrc(sbad, sw);
        sb = toBytes(sw, ModulationEngine::kSrcWords);
        ModulationEngine::SrcState untouched;
        CHECK(!ModulationEngine::readSrc(sb.data(), untouched) && untouched.x == -6.0, "SrcState: a bad block is refused");

        Rig q;
        q.read(m, restEvo());
        q.e.setSources(s);
        CHECK(q.e.sources().x == s.x && q.e.sources().walkN == s.walkN && q.f().vlfoPh == s.vlfo, "setSources() / sources(): the same");
    }

    // ---- two engines, the same calls --------------------------------------------------------------------------------
    {
        auto a = std::make_unique<Rig>(), b = std::make_unique<Rig>();
        ParamSnapshot::Mod m = restMod();
        m.slotSrc[0] = 2; m.slotDst[0] = Move::kCutoff; m.slotAmt[0] = 60.0f;
        m.slotSrc[1] = Move::kSrcChaos; m.slotDst[1] = Move::kPitch; m.slotAmt[1] = 20.0f;
        m.slotSrc[2] = Move::kSrcWalk; m.slotDst[2] = Move::kPan; m.slotAmt[2] = 40.0f;
        m.slotSrc[3] = Move::kSrcVlfo; m.slotDst[3] = Move::kWidth; m.slotAmt[3] = 30.0f;
        m.gravity = 70.0f; m.macro[2] = 40.0f; m.macDst[2][1] = Move::kReso; m.macAmt[2][1] = 80.0f;
        m.exDst[2] = Move::kDetune; m.exDepth[2] = 50.0f;
        for (Rig* r : {a.get(), b.get()}) { r->read(m, restEvo()); r->t.binOn = true; r->t.wheel = 0.7f; }
        bool same = true;
        for (int i = 0; i < 4000; ++i)
        {
            if (i == 500) { a->e.requestFly(); b->e.requestFly(); }
            if (i == 900) { a->e.requestCapture(); b->e.requestCapture(); }
            if (i == 1700) { a->e.requestReEvolve(); b->e.requestReEvolve(); }
            if (i == 2500) { a->e.requestRecall(); b->e.requestRecall(); }
            a->tick(); b->tick();
            same = same && sameFrame(a->f(), b->f());
        }
        CHECK(same, "two engines given the same calls give the same frames, tick for tick");
        CHECK(!atRest(a->f()), "... and they move");
    }

    printf(fails ? "r6test: %d FAILED\n" : "r6test: all PASS\n", fails);
    return fails ? 1 : 0;
}
