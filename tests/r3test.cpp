// r3test: the bus effects on their own (engine refactor R3). EffectsEngine (NebulaEffects.h) is included directly,
// without Nebula.cpp: no plugin instance; the engine renders a deterministic noise bus.
//
//   $Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/r3test.cpp -o <tmp>/r3test.exe
//   r3test.exe
//
// Checks: the header compiles first, on its own; the engine is not polymorphic; silence in = silence out; the same
// input gives the same bits (two engines), and a hard reset clears every line; the output hook runs
// once per sample before the limiter (a hook that mutes = silence), never with Block::bare, and bare skips the
// limiter and the soft clip, and limit() is the chain's limiter; the neutral stages (Step Gate, Duck, Pulse, Mono
// Bass at 0 / Off) leave the output alone and each stage, switched on, changes it; the delay / ensemble / reverb mix
// 0 with Drive 0 passes the bus through Low Cut, Air and the DC blocker only; an FX value of the ring acts from its
// own 128-sample tick; every setting at its maximum on a loud bus for 20 s, then frozen: finite and within the soft
// clip's bound.
#include "NebulaEffects.h"   // first: it must need nothing else

#include <cmath>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <vector>

static_assert(!std::is_polymorphic<EffectsEngine>::value, "no virtual in the audio path");

static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

static constexpr double kSr = 44100.0;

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

static ParamSnapshot::Bus offBus()
{
    ParamSnapshot::Bus p;
    std::memset(&p, 0, sizeof p);
    p.monoFreq = 120.0f; p.pulseDiv = 7; p.pulseWidth = 50.0f; p.loopSpeed = 100.0f;
    return p;
}

// A run of the chain: hard reset, then `total` samples in blocks of `block` (eq() then process(), as processBlock()).
struct Rig
{
    FxControls c;
    ParamSnapshot::Bus p = offBus();
    FxMod ring[NebulaGrid::kRing];
    float pulseRing[NebulaGrid::kRing] = {};
    nebula::Rhythm grid;
    bool bare = false;
    float hookGain = 1.0f;
    long hookCalls = 0;
    // A ring entry that differs from the rest (FX tick `tick` of the run), -1 = none.
    int oddTick = -1;
    FxMod odd;

    void render(EffectsEngine& e, Bus& io, int block, bool reset = true)
    {
        if (reset) e.hardReset(c, p, FxMod(), 1.0f, true);
        const int total = (int)io.L.size();
        uint64_t clock = 0;
        double q = 0.0;
        const double qps = 2.0 / kSr;
        for (int o = 0; o < total; o += block)
        {
            const int n = std::min(block, total - o);
            // The ring for the FX ticks of this block.
            for (uint64_t ck = clock; ck < clock + (uint64_t)n; ++ck)
                if (ck % NebulaGrid::kFxTick == 0)
                {
                    const int t = (int)(ck / NebulaGrid::kFxTick);
                    ring[t & (NebulaGrid::kRing - 1)] = t == oddTick ? odd : FxMod();
                }
            EffectsEngine::Block b;
            b.clock = clock; b.gridQ0 = q; b.ppqPerSample = 0.0; b.songPpq = -1.0; b.stepBeats = 0.25f;
            b.grid = &grid; b.fxRing = ring; b.pulseRing = pulseRing; b.pulseRoute = false; b.bare = bare;
            float* L = io.L.data() + o;
            float* R = io.R.data() + o;
            e.eq(L, R, n, c);
            e.process(L, R, n, c, p, b, [this](float& l, float& r) { ++hookCalls; l *= hookGain; r *= hookGain; });
            clock += (uint64_t)n;
            q += (double)n * qps;
        }
    }
};

static bool same(const Bus& a, const Bus& b)
{
    return a.L.size() == b.L.size() && std::memcmp(a.L.data(), b.L.data(), a.L.size() * 4) == 0
        && std::memcmp(a.R.data(), b.R.data(), a.R.size() * 4) == 0;
}

static double diff(const Bus& a, const Bus& b, size_t from = 0, size_t to = (size_t)-1)
{
    double d = 0.0;
    to = std::min(to, a.L.size());
    for (size_t i = from; i < to; ++i) d = std::max(d, (double)std::max(std::fabs(a.L[i] - b.L[i]), std::fabs(a.R[i] - b.R[i])));
    return d;
}

static size_t firstDiff(const Bus& a, const Bus& b)
{
    for (size_t i = 0; i < a.L.size(); ++i) if (a.L[i] != b.L[i] || a.R[i] != b.R[i]) return i;
    return a.L.size();
}

int main()
{
    const int N = (int)kSr * 2;

    {   // silence in, silence out
        EffectsEngine e; e.prepare(kSr);
        Rig rig;
        Bus io; io.L.assign((size_t)N, 0.0f); io.R.assign((size_t)N, 0.0f);
        rig.render(e, io, 128);
        bool zero = true;
        for (int i = 0; i < N; ++i) zero = zero && io.L[(size_t)i] == 0.0f && io.R[(size_t)i] == 0.0f;
        CHECK(zero, "silence in = silence out (default controls)");
        CHECK(rig.hookCalls == N, "the output hook runs once per sample");
    }

    const Bus in = noise(N, 0.3f);
    Bus ref = in;
    {   // determinism, hard reset
        EffectsEngine a; a.prepare(kSr);
        Rig rig; rig.render(a, ref, 128);
        EffectsEngine b; b.prepare(kSr);
        Bus x = in; Rig r2; r2.render(b, x, 128);
        CHECK(same(ref, x), "two engines, the same input: the same bits");
        // A loud run with long tails, then a hard reset and silence: every line is cleared. (A reset engine is not bit
        // for bit a fresh one: the reverb starts its line lengths and pre-delay at its last settings, a new one at its
        // constructor's, and glides from there.)
        Bus y = noise(N, 0.9f, 77u); Rig r3; r3.c.revMix = 1.0f; r3.c.revSize = 1.0f; r3.c.dlyMix = 0.8f; r3.c.dlyFb = 0.9f;
        r3.render(b, y, 256);
        Bus z; z.L.assign((size_t)N, 0.0f); z.R.assign((size_t)N, 0.0f);
        Rig r4; r4.render(b, z, 128);
        bool zero = true;
        for (int i = 0; i < N; ++i) zero = zero && z.L[(size_t)i] == 0.0f && z.R[(size_t)i] == 0.0f;
        CHECK(zero, "a hard reset clears every line: silence after a loud run with long tails");
        CHECK(diff(ref, in) > 1.0e-3, "the default chain (reverb 40 %) changes the bus");
    }

    {   // the output hook and bare
        EffectsEngine e; e.prepare(kSr);
        Bus x = in; Rig rig; rig.hookGain = 0.0f; rig.render(e, x, 128);
        bool zero = true;
        for (int i = 0; i < N; ++i) zero = zero && x.L[(size_t)i] == 0.0f && x.R[(size_t)i] == 0.0f;
        CHECK(zero, "a hook that mutes = silence (the hook runs before the limiter)");
        EffectsEngine f; f.prepare(kSr);
        Bus y = in; Rig bare; bare.bare = true; bare.render(f, y, 128);
        CHECK(bare.hookCalls == 0, "Block::bare: no hook");
        bool soft = true;
        for (int i = 0; i < N; ++i)
        {
            soft = soft && std::fabs(ref.L[(size_t)i] - mpc::dsp::softClip(y.L[(size_t)i])) < 0.05f;
        }
        CHECK(firstDiff(y, ref) < (size_t)N && soft, "Block::bare: the samples before the limiter and the soft clip");
        // limit() is the chain's limiter: bare + limit() + softClip() = the full chain.
        EffectsEngine g; g.prepare(kSr);
        g.hardReset(FxControls(), offBus(), FxMod(), 1.0f, true);
        Bus w = y;
        for (int i = 0; i < N; ++i)
        {
            float l = w.L[(size_t)i], r = w.R[(size_t)i];
            g.limit(l, r);
            w.L[(size_t)i] = mpc::dsp::softClip(l); w.R[(size_t)i] = mpc::dsp::softClip(r);
        }
        CHECK(same(w, ref), "bare, then limit() and the soft clip = the whole chain, bit for bit");
    }

    {   // the neutral stages and each one switched on
        struct Case { const char* name; void (*on)(Rig&); };
        const Case cases[] = {
            {"Step Gate 80 % changes the output", [](Rig& r) { r.p.stepGate = 80.0f; for (auto& l : r.grid.lvl) l = 0.5f; }},
            {"Duck 70 % changes the output", [](Rig& r) { r.p.duck = 70.0f; }},
            {"Pulse 60 % changes the output", [](Rig& r) { r.p.pulse = 60.0f; }},
            {"Mono Bass on changes the output", [](Rig& r) { r.p.monoBass = 1.0f; }},
            {"Tape Drive 50 % changes the output", [](Rig& r) { r.c.drive = 0.5f; }},
            {"Quality High (2x tape) at Drive 50 % differs from 1x", [](Rig& r) { r.c.drive = 0.5f; r.c.hiT = 1.0f; }},
            {"Low Cut 150 Hz changes the output", [](Rig& r) { r.c.lowCut = 150.0f; }},
            {"Air 6 dB changes the output", [](Rig& r) { r.c.airDb = 6.0f; }},
            {"Ensemble mix 50 % changes the output", [](Rig& r) { r.c.ensMix = 0.5f; }},
            {"Delay mix 40 % changes the output", [](Rig& r) { r.c.dlyMix = 0.4f; }},
            {"Master -6 dB changes the output", [](Rig& r) { r.c.master = 0.5f; }},
        };
        Bus drive50;
        for (const Case& k : cases)
        {
            EffectsEngine e; e.prepare(kSr);
            Bus x = in; Rig rig; k.on(rig); rig.render(e, x, 128);
            if (std::strstr(k.name, "Tape Drive")) drive50 = x;
            if (std::strstr(k.name, "Quality High")) CHECK(diff(x, drive50) > 1.0e-5, k.name);
            else CHECK(diff(x, ref) > 1.0e-4, k.name);
        }
        // Explicitly neutral settings = the default bits.
        EffectsEngine e; e.prepare(kSr);
        Bus x = in; Rig rig;
        rig.p.monoBass = 0.4f; rig.p.pulseShape = 2; rig.p.stepShape = 1; rig.p.duckShape = 2; rig.p.pulsePoly = 3;
        rig.render(e, x, 128);
        CHECK(same(x, ref), "Step Gate 0, Duck 0, Pulse 0, Mono Bass off: the default bits whatever their other settings");
    }

    {   // dry chain: mixes 0, Drive 0, a quiet bus -> Low Cut, Air (0 dB), the DC blocker; the limiter and the soft
        // clip all but transparent
        const Bus q = noise(N, 0.02f, 5u);
        EffectsEngine e; e.prepare(kSr);
        Bus x = q; Rig rig; rig.c.revMix = 0.0f; rig.render(e, x, 128);
        mpc::dsp::StereoBiquad hp, air;
        hp.setCoeffs(mpc::dsp::BiquadCoeffs::highpass((float)kSr, 40.0f, 0.7071f));
        air.setCoeffs(mpc::dsp::BiquadCoeffs::highShelf((float)kSr, 5000.0f, 0.7071f, 0.0f));
        mpc::dsp::DCBlocker dl, dr; dl.prepare(kSr); dr.prepare(kSr);
        double d = 0.0;
        for (int i = 0; i < N; ++i)
        {
            const float l = dl.process(air.left().process(hp.left().process(q.L[(size_t)i])));
            const float r = dr.process(air.right().process(hp.right().process(q.R[(size_t)i])));
            d = std::max(d, (double)std::max(std::fabs(x.L[(size_t)i] - l), std::fabs(x.R[(size_t)i] - r)));
        }
        printf("       dry chain vs Low Cut + Air + DC blocker: max |d| = %.3g\n", d);
        CHECK(d < 1.0e-5, "Rev / Dly / Ens mix 0, Drive 0: the bus through Low Cut, Air and the DC blocker only");
    }

    {   // the ring acts on the FX grid
        EffectsEngine a; a.prepare(kSr);
        Bus x = in; Rig rig; rig.oddTick = 100; rig.odd.vol = -0.5f; rig.render(a, x, 37);
        const size_t f = firstDiff(x, ref);
        printf("       first sample changed by FX tick 100's ring entry (Volume): %d\n", (int)f);
        CHECK(f >= 100 * 128 && f < 101 * 128, "a ring entry acts from its own FX tick (block 37)");
        EffectsEngine b; b.prepare(kSr);
        Bus y = in; Rig r2; r2.oddTick = 100; r2.odd.rev = 1.0f; r2.render(b, y, 37);
        CHECK(firstDiff(y, ref) >= 100 * 128, "a reverb send entry: nothing changes before its FX tick");
    }

    {   // the worst case: every setting at its maximum, a loud bus, 20 s
        EffectsEngine e; e.prepare(kSr);
        Rig rig;
        FxControls& c = rig.c;
        c.drive = 1.0f; c.ensMix = 1.0f; c.dlyMix = 1.0f; c.dlyFb = 0.95f; c.dlyTarget = 30000.0f; c.dlySat = 1.0f; c.dlyPP = true;
        c.revMix = 1.0f; c.revSize = 1.0f; c.revDamp = 0.0f; c.revLush = true; c.revVast = true; c.shimInt = 3; c.shimBlend = 1.0f;
        c.hiT = 1.0f; c.airDb = 8.0f; c.lowCut = 200.0f; c.master = 2.0f; c.ensVintage = true;
        rig.p.monoBass = 1.0f; rig.p.pulse = 100.0f; rig.p.stepGate = 100.0f; rig.p.duck = 100.0f;
        for (auto& l : rig.grid.lvl) l = 1.0f;
        rig.odd.rev = 1.5f; rig.odd.fb = 1.0f; rig.odd.vol = 1.0f; rig.odd.shim = 1.0f; rig.odd.bloom = 1.0f;
        Bus x = noise((int)kSr * 20, 1.5f, 99u);
        rig.render(e, x, 512);
        bool fin = true; float pk = 0.0f;
        for (size_t i = 0; i < x.L.size(); ++i)
        {
            fin = fin && std::isfinite(x.L[i]) && std::isfinite(x.R[i]);
            pk = std::max(pk, std::max(std::fabs(x.L[i]), std::fabs(x.R[i])));
        }
        printf("       worst case peak %.4f\n", pk);
        CHECK(fin && pk <= 1.0f && pk > 0.1f, "every setting at its maximum, 20 s: finite, sounding, within the soft clip's bound");
        // Freeze (Classic loop, then Spectral) after 2 s of that: the held tail stays finite and bounded.
        Rig fz = rig; fz.c.freezeT = 1.0f; fz.c.specOn = true;
        Bus h = noise((int)kSr * 8, 1.5f, 98u);
        rig.render(e, h, 512);
        Bus t; t.L.assign((size_t)kSr * 10, 0.0f); t.R.assign((size_t)kSr * 10, 0.0f);
        fz.render(e, t, 512, false);
        bool fin2 = true; float pk2 = 0.0f, tail = 0.0f;
        for (size_t i = 0; i < t.L.size(); ++i)
        {
            fin2 = fin2 && std::isfinite(t.L[i]) && std::isfinite(t.R[i]);
            pk2 = std::max(pk2, std::max(std::fabs(t.L[i]), std::fabs(t.R[i])));
            if (i > t.L.size() - (size_t)kSr) tail = std::max(tail, std::fabs(t.L[i]));
        }
        printf("       frozen tail: peak %.4f, last second %.4f\n", pk2, tail);
        CHECK(fin2 && pk2 <= 1.0f && tail > 1.0e-3f, "Freeze at the maximum settings: the tail holds, finite and bounded");
    }

    printf("%s (%d failed)\n", fails ? "FAILURES" : "ALL PASS", fails);
    return fails ? 1 : 0;
}
