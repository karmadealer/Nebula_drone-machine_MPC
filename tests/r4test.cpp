// r4test: the layers on their own (engine refactor R4). LayerEngine (NebulaLayers.h) is included directly, without
// Nebula.cpp: no plugin instance; the engine works on a deterministic noise bus.
//
//   $Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/r4test.cpp -o <tmp>/r4test.exe
//   r4test.exe
//
// Checks: the header compiles first, on its own; the engine is not polymorphic; forEachGenerator() visits Water,
// Cosmos, Sky, City and Black Hole once each, in that order; a prepared engine has every layer idle, and idle
// layers leave the bus bit for bit (generators and inserts, stereo and mono); the loop hook runs once per
// inserts() call with the block's own pointers, also in mono, where the inserts are skipped; the hook sees the bus
// after Colour (= a Colour-only engine) and Grain / Strings act on what the hook leaves (a hook that mutes = Grain and Strings on silence
// with every insert on); each insert switched on changes the bus; two engines give the same bits (blocks of 37 =
// blocks of 128 for the inserts' grid: the same samples whatever the block); the Black Hole, ticked, darkens the
// bus; every insert at its maximum on a loud bus for 20 s: finite.
#include "NebulaLayers.h"   // first: it must need nothing else

#include <cmath>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <vector>

static_assert(!std::is_polymorphic<LayerEngine>::value, "no virtual in the audio path");

static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

static constexpr float kSr = 44100.0f;

struct Bus
{
    std::vector<float> L, R;
};

static Bus noise(int n, float amp, uint32_t seed = 0x2545F491u)
{
    Bus b;
    b.L.resize((size_t)n); b.R.resize((size_t)n);
    uint32_t x = seed;
    auto rnd = [&]() { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (float)((double)x / 4294967296.0 * 2.0 - 1.0); };
    for (int i = 0; i < n; ++i) { b.L[(size_t)i] = amp * rnd(); b.R[(size_t)i] = amp * rnd(); }
    return b;
}

static bool same(const Bus& a, const Bus& b)
{
    return a.L.size() == b.L.size()
        && std::memcmp(a.L.data(), b.L.data(), a.L.size() * sizeof(float)) == 0
        && std::memcmp(a.R.data(), b.R.data(), a.R.size() * sizeof(float)) == 0;
}

static bool finite(const Bus& a)
{
    for (size_t i = 0; i < a.L.size(); ++i) if (!std::isfinite(a.L[i]) || !std::isfinite(a.R[i])) return false;
    return true;
}

// Rings as Nebula keeps them: Colour pitch classes (a C major triad), no Grain / Strings modulation.
struct Rings
{
    nebula::Colour::Tick col[NebulaGrid::kRing];
    nebula::GrainCloud::Mod grain[NebulaGrid::kRing];
    nebula::SympStrings::Mod str[NebulaGrid::kRing];
    Rings()
    {
        for (auto& t : col) { t.n = 3; t.pc[0] = 0.0f; t.pc[1] = 400.0f; t.pc[2] = 700.0f; }
    }
};

struct Rig
{
    Rings rings;
    LayerEngine e;
    bool colour = false, grain = false, strings = false, maxed = false;
    long hookCalls = 0;
    bool hookPtrs = true;
    bool hookMute = false;
    Bus* tap = nullptr;   // the bus as the hook sees it

    Rig() { e.prepare(kSr, rings.grain, rings.str); }

    void targets()
    {
        if (colour) { e.colour().fmMixT = maxed ? 1.0f : 0.6f; e.colour().vowelT = 2.0f; e.colour().rsMixT = maxed ? 1.0f : 0.5f;
                      e.colour().decayS = maxed ? 12.0f : 3.0f; e.colour().bright = maxed ? 1.0f : 0.5f; }
        if (grain) { e.grain().mixT = maxed ? 1.0f : 0.5f; e.grain().densT = maxed ? 40.0f : 12.0f; e.grain().seedT = 7u;
                     if (maxed) { e.grain().sprayT = 1.0f; e.grain().spreadT = 1.0f; e.grain().revT = 1.0f; e.grain().poolT = nebula::GrainCloud::kPoolHigh; } }
        if (strings) { e.strings().mixT = maxed ? 1.0f : 0.5f; e.strings().maskT = 0x0AB5u; e.strings().rootT = 0;
                       if (maxed) { e.strings().decayT = 30.0f; e.strings().brightT = 1.0f; e.strings().countT = nebula::SympStrings::kHigh; } }
    }

    // The inserts over the bus in blocks of `block` (the reset as Nebula's hard reset does it).
    void run(Bus& io, int block)
    {
        targets();
        e.colour().reset(); e.colour().snap();
        e.grain().reset(); e.grain().snap(0);
        e.strings().reset(); e.strings().snap(0);
        const int total = (int)io.L.size();
        const bool mono = io.R.empty();
        for (int o = 0; o < total; o += block)
        {
            const int n = std::min(block, total - o);
            float* L = io.L.data() + o;
            float* R = mono ? L : io.R.data() + o;
            e.inserts(L, R, n, (uint64_t)o, rings.col, [&](float* l, float* r, int m)
            {
                ++hookCalls;
                hookPtrs = hookPtrs && l == L && r == R && m == n;
                if (tap) for (int i = 0; i < m; ++i) { tap->L[(size_t)(o + i)] = l[i]; tap->R[(size_t)(o + i)] = r[i]; }
                if (hookMute) for (int i = 0; i < m; ++i) l[i] = r[i] = 0.0f;
            });
        }
    }
};

int main()
{
    const int N = (int)kSr * 2;
    const Bus in = noise(N, 0.3f);

    {   // the generators: order, idle
        LayerEngine e; Rings r; e.prepare(kSr, r.grain, r.str);
        int order[5] = {-1, -1, -1, -1, -1}, k = 0, running = 0;
        e.forEachGenerator([&](auto& g)
        {
            using G = std::decay_t<decltype(g)>;
            const int id = std::is_same<G, nebula::Water>::value ? 0 : std::is_same<G, nebula::Cosmos>::value ? 1
                         : std::is_same<G, nebula::Sky>::value ? 2 : std::is_same<G, nebula::City>::value ? 3
                         : std::is_same<G, nebula::BlackHole>::value ? 4 : 9;
            if (k < 5) order[k] = id;
            ++k;
            if (g.needsRun()) ++running;
        });
        CHECK(k == 5 && order[0] == 0 && order[1] == 1 && order[2] == 2 && order[3] == 3 && order[4] == 4,
              "forEachGenerator: Water, Cosmos, Sky, City, Black Hole, once each");
        CHECK(running == 0, "a prepared engine: every generator idle");
        CHECK(!e.colour().needsRun() && !e.grain().needsRun() && !e.strings().needsRun(), "a prepared engine: every insert idle");
        Bus x = in;
        for (int o = 0; o < N; o += 32) e.renderGenerators(x.L.data(), x.R.data(), o, std::min(32, N - o), 0);
        CHECK(same(x, in), "idle generators leave the bus bit for bit");
        e.resetGenerators();
        Bus y = in;
        for (int o = 0; o < N; o += 32) e.renderGenerators(y.L.data(), y.R.data(), o, std::min(32, N - o), 0);
        CHECK(same(y, in), "after resetGenerators(): still idle");
    }

    {   // idle inserts, the hook
        Rig rig; Bus x = in; rig.run(x, 128);
        CHECK(same(x, in), "idle inserts leave the bus bit for bit");
        CHECK(rig.hookCalls == (N + 127) / 128 && rig.hookPtrs, "the loop hook runs once per call, with the block's pointers");
        Rig mono; mono.colour = mono.grain = mono.strings = true;
        Bus m; m.L = in.L;
        mono.run(m, 128);
        CHECK(m.L == in.L && mono.hookCalls == (N + 127) / 128 && mono.hookPtrs, "mono: the inserts are skipped, the hook still runs");
    }

    {   // where the hook sits
        Rig a; a.colour = a.grain = a.strings = true;
        Bus t; t.L.assign((size_t)N, 0.0f); t.R.assign((size_t)N, 0.0f);
        a.tap = &t;
        Bus x = in; a.run(x, 128);
        Rig b; b.colour = true;
        Bus y = in; b.run(y, 128);
        CHECK(same(t, y), "the hook sees the bus after Colour (= a Colour-only engine)");
        Rig c; c.colour = c.grain = c.strings = true; c.hookMute = true;
        Bus z = in; c.run(z, 128);
        Rig d; d.grain = d.strings = true;
        Bus s; s.L.assign((size_t)N, 0.0f); s.R.assign((size_t)N, 0.0f);
        d.run(s, 128);
        CHECK(same(z, s), "a hook that mutes, every insert on = Grain and Strings on silence (they come after it)");
    }

    {   // each insert changes the bus; determinism
        const char* names[3] = {"Colour on changes the bus", "Grain on changes the bus", "Strings on changes the bus"};
        for (int s = 0; s < 3; ++s)
        {
            Rig r; r.colour = s == 0; r.grain = s == 1; r.strings = s == 2;
            Bus x = in; r.run(x, 128);
            CHECK(!same(x, in) && finite(x), names[s]);
        }
        Rig a; a.colour = a.grain = a.strings = true;
        Bus x = in; a.run(x, 128);
        Rig b; b.colour = b.grain = b.strings = true;
        Bus y = in; b.run(y, 128);
        CHECK(same(x, y), "two engines, the same input: the same bits");
        Rig c; c.colour = c.grain = c.strings = true;
        Bus z = in; c.run(z, 37);
        CHECK(same(x, z), "blocks of 37 = blocks of 128 (the inserts' grid is absolute)");
    }

    {   // the Black Hole, ticked per chunk, darkens the bus
        LayerEngine e; Rings r; e.prepare(kSr, r.grain, r.str);
        Bus x = in;
        for (int o = 0; o < N; o += 32)
        {
            e.blackHole().tick(1.0f, 1.0f, 0.0f);
            e.renderGenerators(x.L.data(), x.R.data(), o, std::min(32, N - o), 0);
        }
        CHECK(e.blackHole().needsRun() && !same(x, in) && finite(x), "Black Hole ticked: it runs and changes the bus");
    }

    {   // every insert at its maximum, a loud bus, 20 s
        Rig r; r.colour = r.grain = r.strings = true; r.maxed = true;
        Bus x = noise((int)kSr * 20, 0.95f, 99u);
        r.run(x, 256);
        CHECK(finite(x), "every insert at its maximum for 20 s: finite");
    }

    printf(fails ? "\nr4test: %d FAILED\n" : "\nr4test: all PASS\n", fails);
    return fails ? 1 : 0;
}
