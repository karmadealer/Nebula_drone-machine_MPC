// snaptest: the parameter snapshot on its own (engine refactor R1). ParamSnapshot (NebulaTypes.h) and
// Nebula::fillSnapshot() (NebulaParams.h), without the audio path: an instance is built and its parameter values
// are written directly, nothing is rendered.
//
//   $Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/snaptest.cpp -o <tmp>/snaptest.exe
//   snaptest.exe [verbose]
//
// Checks: NebulaTypes.h compiles on its own (included first, before any other header) and ParamSnapshot is
// trivially copyable; the fill is pure (no parameter value changes) and deterministic; every parameter's
// footprint (the snapshot bytes that change when that parameter goes from 0 to 1, normalised) is disjoint from
// every other one; the parameters with no footprint are exactly the list below (what the per-block control code
// does not read); every byte the fill does not write is padding after a bool; the example on trial (exSlot /
// exLfo) is read without Morph, and only while a slot is on trial.
#include "NebulaTypes.h"   // first: it must need nothing else

#include <type_traits>
static_assert(std::is_trivially_copyable<ParamSnapshot>::value, "ParamSnapshot must be plain data");

#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"
#define private public
#define protected public
#include "Nebula.cpp"
#undef private
#undef protected

static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

using Bytes = std::array<uint8_t, sizeof(ParamSnapshot)>;

static Bytes snap(const Nebula& n, uint8_t init = 0)
{
    ParamSnapshot s;
    std::memset(&s, init, sizeof s);
    n.fillSnapshot(s);
    Bytes b;
    std::memcpy(b.data(), &s, sizeof s);
    return b;
}

static void setNorm(Nebula& n, int i, float v) { n.values_[(size_t)i]->store(v, std::memory_order_relaxed); }

// Parameters the per-block snapshot does not hold (by name): read where they act (the Flyby pass, the state, the
// live and DUO code, MUTATE, Morph, CPU Guard), or not read at all. Changes only with a decision
// in the refactor plan (a later phase moves a reader to the snapshot: its parameters leave this list).
static const char* const kNotInSnapshot[] = {
       "Fly Speed", "Fly Dist", "Fly Dir", "MUTATE", "Mutate Amt", "Mutate Harm", "Out L", "Out R", "Morph Target",
       "Morph", "Drop Source", "MUT BACK", "MUT FWD", "Lock Osc", "Lock Filter", "Lock FX", "Lock Mod", "CPU Guard",
       "Scene", "STORE", "Scene Glide", "JOURNEY", "Jrny Loop", "Leg1 Time", "Leg2 Time", "Leg3 Time", "Leg4 Time",
       "Leg1 Curve", "Leg2 Curve", "Leg3 Curve", "Leg4 Curve", "Quantize", "Mute Water", "Mute Stars", "Mute Grain",
       "Mute Strings", "Mute Texture", "Mute Fade", "Swell In", "FADE OUT", "Fade Time", "Safety", "Seamless",
       "Set List", "Fav 1", "Fav 2", "Fav 3", "Fav 4", "Fav 5", "Fav 6", "Fav 7", "Fav 8", "Pad Notes", "CC Map",
       "Mute Cosmos", "Init Layer", "Mut Dir", "Mute City", "Sound Type", "Sound Page", "Sound", "DUO", "DUO Chords",
       "DUO Split", "BED Chord", "Pedal", "Chord Glide", "Drama", "Make Room", "BED Volume", "BED Octave",
       "BED Sound", "Sound For", "Progression", "Chord Bars", "DUO Pair", "Example", "Example In", "KEEP",
       "SET AS BED", "EDIT", "NEW CHORD", "DUO View", "Chord Pad"
};

int main(int argc, char** argv)
{
    const bool verbose = argc > 1 && std::strcmp(argv[1], "verbose") == 0;
    Nebula n;
    n.prepare(44100.0, 512);
    const int np = n.numParams();
    CHECK(np == Nebula::kNumParams, "parameter count = kNumParams");
    printf("       ParamSnapshot: %d bytes, %d parameters\n", (int)sizeof(ParamSnapshot), np);

    // Pure and deterministic.
    std::vector<float> before(np);
    for (int i = 0; i < np; ++i) before[(size_t)i] = n.getNormalised(i);
    const Bytes a = snap(n), a2 = snap(n);
    bool same = true;
    for (int i = 0; i < np; ++i) same = same && n.getNormalised(i) == before[(size_t)i];
    CHECK(same, "fillSnapshot() changes no parameter value");
    CHECK(a == a2, "fillSnapshot() twice = the same bytes");

    // Written bytes: the same whatever the struct held before.
    const Bytes z = snap(n, 0x00), f = snap(n, 0xFF);
    std::vector<int> unwritten;
    for (size_t k = 0; k < sizeof(ParamSnapshot); ++k) if (z[k] != f[k]) unwritten.push_back((int)k);

    // Footprints.
    std::vector<std::vector<int>> foot((size_t)np);
    std::vector<int> owner(sizeof(ParamSnapshot), -1);
    bool disjoint = true;
    for (int i = 0; i < np; ++i)
    {
        const float v = n.getNormalised(i);
        setNorm(n, i, 0.0f); const Bytes b0 = snap(n);
        setNorm(n, i, 1.0f); const Bytes b1 = snap(n);
        setNorm(n, i, v);
        for (size_t k = 0; k < sizeof(ParamSnapshot); ++k)
            if (b0[k] != b1[k] || b0[k] != a[k])
            {
                foot[(size_t)i].push_back((int)k);
                if (owner[k] >= 0 && owner[k] != i)
                {
                    disjoint = false;
                    printf("       byte %d: %s and %s\n", (int)k, n.param(owner[k]).name.c_str(), n.param(i).name.c_str());
                }
                owner[k] = i;
            }
    }
    CHECK(disjoint, "no two parameters fill the same snapshot bytes");
    CHECK(snap(n) == a, "parameters restored: the same snapshot");

    // The parameters with no footprint.
    std::vector<int> none;
    for (int i = 0; i < np; ++i) if (foot[(size_t)i].empty()) none.push_back(i);
    printf("       %d parameters in the snapshot, %d not\n", np - (int)none.size(), (int)none.size());
    if (verbose)
        for (int i : none) printf("       not in the snapshot: %3d %s\n", i, n.param(i).name.c_str());
    {
        std::vector<std::string> want(std::begin(kNotInSnapshot), std::end(kNotInSnapshot)), got;
        for (int i : none) got.push_back(n.param(i).name);
        for (const auto& w : want) if (std::find(got.begin(), got.end(), w) == got.end()) printf("       now in the snapshot: %s\n", w.c_str());
        for (const auto& g : got) if (std::find(want.begin(), want.end(), g) == want.end()) printf("       missing from the snapshot: %s\n", g.c_str());
        CHECK(want == got, "the parameters outside the snapshot are exactly the expected ones");
    }

    // Unwritten bytes: padding after a bool only (a field the fill forgets would show up here).
    std::vector<int> boolEnds;
    {
        const ParamSnapshot& s = n.snap_;
        const auto* base = reinterpret_cast<const uint8_t*>(&s);
        const bool* bools[] = {&s.fx.dlySync, &s.fx.freeze, &s.evo.freeze, &s.evo.orbit, &s.evo.orbSync,
                               &s.grain.freeze, &s.loop.on, &s.water.on, &s.cosmos.on, &s.city.on,
                               &s.mod.lfoSync[0], &s.mod.lfoSync[1], &s.mod.lfoSync[2], &s.mod.lfoSync[3],
                               &s.bin.on, &s.stars.on, &s.hold.hold, &s.hold.releaseBtn,
                               &s.buttons.capture, &s.buttons.recall, &s.buttons.reEvolve, &s.buttons.fly,
                               &s.buttons.collapse, &s.bus.loopOn, &s.bus.loopRec, &s.bus.loopRev};
        for (const bool* p : bools) boolEnds.push_back((int)(reinterpret_cast<const uint8_t*>(p) - base) + 1);
    }
    bool padOnly = true;
    for (size_t u = 0; u < unwritten.size(); )
    {
        size_t e = u;
        while (e + 1 < unwritten.size() && unwritten[e + 1] == unwritten[e] + 1) ++e;
        const int start = unwritten[u], len = unwritten[e] - unwritten[u] + 1;
        const bool afterBool = std::find(boolEnds.begin(), boolEnds.end(), start) != boolEnds.end();
        if (!afterBool || len > 3) { padOnly = false; printf("       unwritten bytes %d..%d\n", start, start + len - 1); }
        u = e + 1;
    }
    printf("       %d padding bytes\n", (int)unwritten.size());
    CHECK(padOnly, "every byte the fill leaves alone is padding after a bool");

    // Every written byte belongs to a parameter, or to the example on trial.
    {
        const ParamSnapshot& s = n.snap_;
        const auto* base = reinterpret_cast<const uint8_t*>(&s);
        const int ex0 = (int)(reinterpret_cast<const uint8_t*>(&s.mod.exSlot) - base);
        const int ex1 = (int)(reinterpret_cast<const uint8_t*>(&s.mod.exRate) - base) + (int)sizeof(float);
        bool covered = true;
        for (int k = 0; k < (int)sizeof(ParamSnapshot); ++k)
        {
            if (std::find(unwritten.begin(), unwritten.end(), k) != unwritten.end()) continue;
            if (k >= ex0 && k < ex1) continue;
            if (owner[(size_t)k] < 0 && a[(size_t)k] == 0)
            {
                // A byte that is 0 at both ends of every parameter (e.g. the high bytes of a small int): accept
                // it only if its 4-byte word has another byte that some parameter owns.
                const int w = k & ~3;
                bool word = false;
                for (int j = w; j < w + 4 && j < (int)sizeof(ParamSnapshot); ++j) word = word || owner[(size_t)j] >= 0;
                if (!word) { covered = false; printf("       byte %d belongs to no parameter\n", k); }
            }
        }
        CHECK(covered, "every snapshot field is filled from a parameter (or is the example on trial)");
    }

    // The example on trial: none = zeros; on trial = the slot depth and the LFO rate without Morph.
    {
        ParamSnapshot s;
        n.fillSnapshot(s);
        CHECK(s.mod.exSlot == 0 && s.mod.exLfo == 0 && s.mod.exAmt == 0.0f && s.mod.exRate == 0.0f, "no example: exSlot 0, the rest 0");
        n.quiet(Nebula::kM1Src + 3 * 2 + 2, 37.0f);   // slot 3 depth
        n.quiet(Nebula::kLfo1Shape + 2 * 1 + 1, 0.5f);   // LFO 2 rate
        n.exSlot_.store(3); n.exLfo_.store(1);
        n.fillSnapshot(s);
        CHECK(s.mod.exSlot == 3 && s.mod.exLfo == 1, "example on trial: slot and LFO");
        CHECK(s.mod.exAmt == n.get(Nebula::kM1Src + 3 * 3 - 1) && std::fabs(s.mod.exAmt - 37.0f) < 1.0e-3f, "example depth = get() of its slot");
        CHECK(s.mod.exRate == n.get(Nebula::kLfo1Shape + 2 * 1 + 1) && std::fabs(s.mod.exRate - 0.5f) < 1.0e-3f, "example rate = get() of its LFO");
        CHECK(s.mod.slotAmt[2] == n.pv(Nebula::kM1Src + 3 * 2 + 2), "slot 3 depth = pv()");
        n.exSlot_.store(0); n.exLfo_.store(0);
    }

    // Spot checks of named fields against the parameters.
    {
        n.quiet(Nebula::kCutoff, 1234.0f); n.quiet(Nebula::kWaterOn, 1.0f); n.quiet(Nebula::kStepLvl1 + 5, 42.0f);
        n.quiet(Nebula::kMac1DstA + 6 * 2 + 2 * 1, 7.0f); n.quiet(Nebula::kHoldMode, 2.0f);
        ParamSnapshot s;
        n.fillSnapshot(s);
        CHECK(s.filter.cutoff == n.pv(Nebula::kCutoff), "filter.cutoff = pv(Cutoff)");
        CHECK(s.water.on == n.getBool(Nebula::kWaterOn) && s.water.on, "water.on = getBool(WATER)");
        CHECK(s.rhythm.lvl[5] == n.pv(Nebula::kStepLvl1 + 5), "rhythm.lvl[5] = pv(Step 6)");
        CHECK(s.mod.macDst[2][1] == 7 && s.mod.macDst[2][1] == n.getInt(Nebula::kMac1DstA + 6 * 2 + 2), "mod.macDst[2][1] = getInt(Mac3 Dest B)");
        CHECK(s.hold.mode == 2, "hold.mode = getInt(Hold Mode)");
    }

    // The bus group: fillBus() alone = the bus part of fillSnapshot(), with the accessors the bus stages use.
    {
        n.quiet(Nebula::kPulseAmt, 33.0f); n.quiet(Nebula::kRevMode, 1.0f); n.quiet(Nebula::kLoopRev, 1.0f);
        n.quiet(Nebula::kDuckDiv, 2.0f); n.quiet(Nebula::kCollapse, 1.0f);
        ParamSnapshot s;
        std::memset(&s, 0, sizeof s);
        n.fillSnapshot(s);
        ParamSnapshot::Bus b;
        std::memset(&b, 0, sizeof b);
        n.fillBus(b);
        CHECK(std::memcmp(&b, &s.bus, sizeof b) == 0, "fillBus() = the bus group of fillSnapshot()");
        CHECK(b.pulse == n.pv(Nebula::kPulseAmt) && b.revMode == 1 && b.loopRev && b.duckDiv == 2, "bus: Pulse = pv(), Rev Mode / Duck Div = getInt(), Loop Rev = getBool()");
        CHECK(s.buttons.collapse, "buttons.collapse = getBool(COLLAPSE)");
    }

    printf("%s: %d failure(s)\n", fails ? "RESULT FAIL" : "RESULT PASS", fails);
    return fails ? 1 : 0;
}
