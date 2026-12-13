// r2test: the state codec, MUTATE and the factory programs on their own (engine refactor R2). StateCodec
// (NebulaStateCodec.h), Mutator (NebulaMutator.h) and ProgramBank (NebulaProgramBank.h) are included directly,
// without Nebula.cpp: no plugin instance, nothing is rendered.
//
//   $Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/r2test.cpp -o <tmp>/r2test.exe
//   r2test.exe
//
// Checks: the headers compile with only the parameter ids before them; StateWriter writes little endian and the
// read helpers clamp / reject what they should; the migration tables are in schema order, inside the parameter
// range, and resetOlder() writes, for every schema 0..56, exactly the parameters (in the same order) the flag
// chain of 1.78.2 wrote; loadDefaults() and oldDest() match their 1.78.2 code; the Mutator is deterministic, Amt 0
// changes nothing, a lock keeps its family, back / forward restore the exact values, the history keeps its last 8
// steps and survives save -> read -> adopt -> save byte for byte; Mutator::hash is the shared nebula::Sources::hash; the
// program bank has 201 programs with unique names and a legacy map that is a permutation.
#include "mpc_plugin.h"
#include "NebulaParams.h"        // the ids only (NEBULA_PARAM_DEFS not defined)
#include "NebulaStateCodec.h"
#include "NebulaMutator.h"
#include "NebulaProgramBank.h"
#include "NebulaSources.h"       // nebula::Sources::hash

#include <algorithm>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <vector>

static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

using P = NebulaParamIds;

// ---- the 1.78.2 migration code (adoptEvoState() / loadExtraState()), as the reference -------------------------
static void oldResets(uint32_t v, std::vector<int>& out)
{
    auto setRange = [&](int a, int b) { for (int i = a; i < b; ++i) out.push_back(i); };
    if (v < 4) setRange(P::kDroneVox, P::kMutate);
    if (v < 5) setRange(P::kDrone, P::kMutate);
    if (v < 6) setRange(P::kLfo1Shape, P::kMutate);
    if (v < 7) setRange(P::kStarOn, P::kMutate);
    if (v < 8) setRange(P::kPrsDst1, P::kMutate);
    if (v < 9) setRange(P::kRevMode, P::kMutate);
    if (v < 10) setRange(P::kQuality, P::kMutate);
    if (v < 11) setRange(P::kVowel, P::kMutate);
    if (v < 12) { out.push_back(P::kMutAmt); out.push_back(P::kMutHarm); }
    if (v < 13) for (int i = P::kLfo1Sync; i <= P::kOrbDiv; ++i) out.push_back(i);
    if (v < 14) { out.push_back(P::kMorphTgt); out.push_back(P::kMorph); }
    if (v < 15) setRange(P::kGrainMix, P::kStageEnd);
    if (v < 16) out.push_back(P::kFreezeMode);
    if (v < 17) setRange(P::kStrMix, P::kStageEnd);
    if (v < 18) setRange(P::kTexMix, P::kStageEnd);
    if (v < 19) setRange(P::kWaterOn, P::kStageEnd);
    if (v < 21) for (int i = P::kLockOsc; i <= P::kLockMod; ++i) out.push_back(i);
    const int n = P::kNumParams;
    if (v < 22) setRange(P::kLateFirst, n);
    else if (v < 23) setRange(P::kPulseAmt, n);
    else if (v < 24) setRange(P::kStrumAmt, n);
    else if (v < 25) setRange(P::kFltMode, n);
    else if (v < 26) setRange(P::kShimBlend, n);
    else if (v < 27) setRange(P::kSubh1Div, n);
    else if (v < 28) setRange(P::kXfmAmt, n);
    else if (v < 29) setRange(P::kAmpDecay, n);
    else if (v < 30) setRange(P::kWaterSync, n);
    else if (v < 31) setRange(P::kChaosRate, n);
    else if (v < 32) setRange(P::kMacro1, n);
    else if (v < 33) setRange(P::kProgPat, n);
    else if (v < 34) setRange(P::kLoopOn, n);
    else if (v < 35) setRange(P::kBinOn, n);
    else if (v < 36) setRange(P::kProgMode, n);
    else if (v < 39) setRange(P::kCpuGuard, n);
    else if (v < 40) setRange(P::kHorizon, n);
    else if (v < 41) setRange(P::kXyX, n);
    else if (v < 42) setRange(P::kSparks, n);
    else if (v < 43) setRange(P::kLiveFirst, n);
    else if (v < 44) setRange(P::kRhyFirst, n);
    else if (v < 45) setRange(P::kCosFirst, n);
    else if (v < 46) setRange(P::kMutDir, n);
    else if (v < 47) setRange(P::kSubShape, n);
    else if (v < 48) setRange(P::kDlyMode, n);
    else if (v < 49) setRange(P::kCityOn, n);
    else if (v < 52) setRange(P::kDuo, n);
    else if (v < 56) setRange(P::kPpRatio, n);   // 1.80
}

static float oldDestRef(uint32_t v, int i, float o, int choices)
{
    using nebula::Move;
    if (v >= 57) return o;   // 1.80: + the 57-choice lists of schemas 54 / 55
    int n = 0;
    // 1.81: before schema 57 the program lists held 201 programs and Chord Bars 4 choices
    if (i == P::kMorphTgt || i == P::kBedProg || (i >= P::kFav1 && i <= P::kFav8)) n = 201;
    else if (i == P::kDuoBars) n = 4;
    if (v >= 56 && n == 0) return o;
    const int mod = v >= 54 ? Move::kDest179 : v >= 51 ? Move::kDest175 : v >= 50 ? Move::kDest168 : Move::kDest167;
    const int ex = v >= 50 ? mod : Move::kDest167 + (v >= 47 ? 1 : 0);
    if (i >= P::kM1Src && i < P::kM1Src + 3 * Move::kSlots && (i - P::kM1Src) % 3 == 1) n = mod;
    else if (i >= P::kMac1DstA && i <= P::kMacLast && ((i - P::kMac1DstA) & 1) == 0) n = mod;
    else if (i >= P::kPrsDst1 && i < P::kPrsDst1 + 8 && ((i - P::kPrsDst1) & 1) == 0) n = ex;
    if (n == 0) return o;
    const int idx = mpc::dsp::clamp((int)std::lround(mpc::dsp::clamp(o, 0.0f, 1.0f) * (float)(n - 1)), 0, n - 1);
    return (float)idx / (float)(choices - 1);
}

// ---- a parameter set for the Mutator: float 0..100 everywhere, the switches it reads as switches --------------
struct FakePort
{
    std::vector<mpc::Param> params;
    std::vector<float> v;   // normalised
    FakePort()
    {
        for (int i = 0; i < P::kNumParams; ++i)
        {
            mpc::Param p = mpc::floatParam("p", "p", 0.0f, 100.0f, 0.0f);
            if (i == P::kMutHarm || i == P::kLockOsc || i == P::kLockFlt || i == P::kLockFx || i == P::kLockMod
                || i == P::kWaterOn || i == P::kCityOn || i == P::kMonoBass || i == P::kCosmosOn || i == P::kStarOn)
                p = mpc::boolParam("b", "b", false);
            if (i == P::kMutDir) p = mpc::choiceParam("d", "d", {"R", "D", "B", "W", "C", "L"}, 0);
            if (i == P::kCutoff || i == P::kDlyTone || i == P::kNoiseTone) p = mpc::logParam("f", "f", 20.0f, 20000.0f, 1000.0f);
            params.push_back(p);
            v.push_back(p.toNormalised(p.def));
        }
        // Something in use for every module the Mutator only moves while it plays.
        for (int i : {(int)P::kTexMix, (int)P::kXfmAmt, (int)P::kSubh1Lvl, (int)P::kPulseAmt, (int)P::kStrumAmt})
            v[(size_t)i] = 0.3f;
        setPlain(P::kMutAmt, 60.0f);
        setPlain(P::kOsc1Level, 70.0f);
        setPlain(P::kAmpSus, 80.0f);
    }
    float plain(int i) const { return params[(size_t)i].toPlain(v[(size_t)i]); }
    int whole(int i) const { return (int)std::lround(plain(i)); }
    bool on(int i) const { return plain(i) >= 0.5f; }
    float norm(int i) const { return v[(size_t)i]; }
    void setPlain(int i, float x) { setNorm(i, params[(size_t)i].toNormalised(x)); }
    void setNorm(int i, float x) { v[(size_t)i] = mpc::dsp::clamp(x, 0.0f, 1.0f); }
    const mpc::Param& info(int i) const { return params[(size_t)i]; }
};

static std::vector<uint8_t> saveHist(const Mutator& m)
{
    std::vector<uint8_t> out;
    StateWriter w{out};
    m.save(w);
    return out;
}

int main()
{
    // ---- StateWriter and the read helpers ----
    {
        std::vector<uint8_t> b;
        StateWriter w{b};
        w.u8(0x1FF); w.u16(0xBEEF); w.u32(0x12345678u); w.f32(1.0f); w.bytes("NX", 2);
        const uint8_t want[] = {0xFF, 0xEF, 0xBE, 0x78, 0x56, 0x34, 0x12, 0x00, 0x00, 0x80, 0x3F, 'N', 'X'};
        CHECK(b.size() == sizeof want && std::equal(b.begin(), b.end(), want), "StateWriter: little endian u8 / u16 / u32 / f32 / bytes");
        CHECK(StateCodec::get32(b.data() + 3) == 0x12345678u, "get32 reads what u32 wrote");
        std::vector<uint8_t> f;
        StateCodec::put32(f, 0x7FC00000u);   // NaN
        StateWriter{f}.f32(2.5f);
        StateWriter{f}.f32(-3.0f);
        CHECK(StateCodec::getF(f.data(), 0.25f, 1.0f) == 0.25f, "getF: a NaN reads as lo");
        CHECK(StateCodec::getF(f.data() + 4, 0.0f, 1.0f) == 1.0f && StateCodec::getF(f.data() + 8, 0.0f, 1.0f) == 0.0f, "getF clamps");
        uint32_t wd[2];
        StateCodec::packF64(12345.678, wd);
        uint8_t d[8];
        for (int k = 0; k < 2; ++k) for (int j = 0; j < 4; ++j) d[4 * k + j] = (uint8_t)(wd[k] >> (8 * j));
        CHECK(StateCodec::readF64(d) == 12345.678, "packF64 / readF64 round trip");
        StateCodec::packF64(2.0e12, wd);
        for (int k = 0; k < 2; ++k) for (int j = 0; j < 4; ++j) d[4 * k + j] = (uint8_t)(wd[k] >> (8 * j));
        CHECK(StateCodec::readF64(d) == 0.0, "readF64: beyond 1e12 reads as 0");
    }

    // ---- migration tables ----
    {
        bool order = true, range = true, cover = true;
        uint32_t last = 0;
        for (const auto& r : StateCodec::kResets)
        {
            order = order && r.schema >= last; last = r.schema;
            range = range && r.from >= 0 && r.from < r.to && r.to <= P::kNumParams;
        }
        int lastFrom = -1;
        for (const auto& r : StateCodec::kLateResets)
        {
            order = order && r.schema > last; last = r.schema;
            range = range && r.from >= 0 && r.from < P::kNumParams && r.to == P::kNumParams;
            cover = cover && r.from > lastFrom; lastFrom = r.from;
        }
        CHECK(order, "migration tables in schema order (independent ones first, then the late chain)");
        CHECK(range, "every reset range inside the parameters; the late ones run to the last parameter");
        CHECK(cover, "late chain: each entry starts after the one before (the oldest covers every later one)");
        CHECK(last <= StateCodec::kSchemaVersion, "every migration is for a schema up to the current one (1.80: PP Ratio, older than 56)");
        bool same = true;
        int firstBad = -1;
        for (uint32_t v = 0; v <= StateCodec::kSchemaVersion + 1; ++v)
        {
            std::vector<int> a, b;
            oldResets(v, a);
            StateCodec::resetOlder(v, [&](int i) { b.push_back(i); });
            if (a != b) { same = false; if (firstBad < 0) firstBad = (int)v; }
        }
        CHECK(same, "resetOlder(v) writes the 1.78.2 chain's parameters in its order, every schema 0..56");
        if (!same) printf("      first schema that differs: %d\n", firstBad);
        std::vector<int> none;
        StateCodec::resetOlder(StateCodec::kSchemaVersion, [&](int i) { none.push_back(i); });
        CHECK(none.empty(), "a current project resets nothing");

        std::vector<int> q;
        const uint32_t to52 = StateCodec::loadDefaults(52, false, [&](int i) { q.push_back(i); });
        std::vector<int> want;
        for (int i = P::kDuoProg; i < P::kExample; ++i) want.push_back(i);
        for (int i = P::kExample; i <= P::kExKeep; ++i) want.push_back(i);
        CHECK(to52 == 53 && q == want, "loadDefaults(52): the 1.75 DUO parameters and the example, the copy becomes 53");
        q.clear();
        const uint32_t to52k = StateCodec::loadDefaults(52, true, [&](int i) { q.push_back(i); });
        CHECK(to52k == 52 && (int)q.size() == P::kExKeep + 1 - P::kExample, "loadDefaults(52) for one DUO engine: only the example");
        q.clear();
        CHECK(StateCodec::loadDefaults(54, false, [&](int i) { q.push_back(i); }) == 54 && q.empty(), "loadDefaults(54): nothing");

        bool dest = true;
        const int choices = nebula::Move::kNumDest;
        for (uint32_t v : {40u, 47u, 49u, 50u, 51u, 53u, 54u, 55u, 56u, 57u})
            for (int i = 0; i < P::kNumParams; ++i)
                for (float o : {0.0f, 0.13f, 0.5f, 0.77f, 1.0f})
                {
                    const float a = StateCodec::oldDest(v, i, o, [&](int, float x) { return x / (float)(choices - 1); });
                    if (a != oldDestRef(v, i, o, choices)) dest = false;
                }
        CHECK(dest, "oldDest = the 1.78.2 mapping (mod slots, macros, Express; schemas 40..55; 1.80: 54 / 55 over 57 choices; 1.81: program lists and Chord Bars before 57)");
    }

    // ---- Mutator ----
    {
        CHECK(Mutator::hash(12345u) == nebula::Sources::hash(12345u) && Mutator::hash(0xDEADBEEFu) == nebula::Sources::hash(0xDEADBEEFu),
              "Mutator::hash = nebula::Sources::hash (NebulaSources.h)");
        auto m1 = std::make_unique<Mutator>(), m2 = std::make_unique<Mutator>();
        FakePort a, b;
        const FakePort start = a;
        m1->press(a); m2->press(b);
        CHECK(a.v == b.v && m1->count() == 1, "a press is deterministic (same counter, same values)");
        CHECK(a.v != start.v, "a press at Amt 60 changes the sound");
        CHECK(saveHist(*m1).size() > 3 && saveHist(*m1)[1] == 1 && saveHist(*m1)[2] == 1, "the press is history step 1");
        const FakePort after1 = a;
        m1->back(a);
        bool restored = true;
        for (int i = 0; i < P::kNumParams; ++i) if (a.v[(size_t)i] != start.v[(size_t)i]) restored = false;
        CHECK(restored, "MUT BACK restores every value exactly");
        m1->forward(a);
        CHECK(a.v == after1.v, "MUT FWD gives the press's values again");

        FakePort z;
        z.setPlain(P::kMutAmt, 0.0f);
        const FakePort z0 = z;
        auto m3 = std::make_unique<Mutator>();
        m3->press(z);
        CHECK(z.v == z0.v && saveHist(*m3)[1] == 0 && m3->count() == 1, "Amt 0: nothing changes, no history step (the counter still counts)");

        FakePort l;
        l.setPlain(P::kLockOsc, 1.0f);
        const FakePort l0 = l;
        auto m4 = std::make_unique<Mutator>();
        m4->press(l);
        bool osc = true;
        for (int i : {(int)P::kOsc1Wave, (int)P::kOsc2Wave, (int)P::kOsc1Morph, (int)P::kOsc1Level, (int)P::kDetune, (int)P::kSpread, (int)P::kTexMix})
            if (l.v[(size_t)i] != l0.v[(size_t)i]) osc = false;
        CHECK(osc, "Lock Osc keeps the oscillator family");
        CHECK(l.v[(size_t)P::kCutoff] != l0.v[(size_t)P::kCutoff], "... while the filter still moves");

        for (int k = 0; k < 9; ++k) m1->press(a);
        const std::vector<uint8_t> h = saveHist(*m1);
        CHECK(h[1] == Mutator::kHist && h[2] == Mutator::kHist && m1->count() == 10, "ten presses keep the last 8 steps");

        Mutator::Loaded in;
        size_t q = 0;
        const bool ok = Mutator::read(h.data(), h.size(), 0, q, [](int, float f) { return f; }, in);
        CHECK(ok && q == h.size() && (int)in.steps.size() == Mutator::kHist && in.pos == Mutator::kHist, "read: the whole history, to its last byte");
        auto m5 = std::make_unique<Mutator>();
        FakePort c = a;
        if (m5->lock()) { m5->adopt(in, c); m5->leave(); }
        CHECK(saveHist(*m5) == h, "save -> read -> adopt -> save: identical bytes");
        std::vector<uint8_t> bad = h;
        bad[2] = 9;   // position beyond the steps
        Mutator::Loaded in2;
        CHECK(!Mutator::read(bad.data(), bad.size(), 0, q, [](int, float f) { return f; }, in2) && in2.steps.empty(), "read: a damaged block gives no history");
        Mutator::Loaded in3;
        CHECK(!Mutator::read(h.data(), h.size() - 5, 0, q, [](int, float f) { return f; }, in3) && in3.steps.empty(), "read: a cut block gives no history");

        CHECK(m5->enter() == true && m5->enter() == false, "the guard: a second enter() while held fails");
        m5->leave();
        CHECK(m5->lock(), "lock() after leave()");
        m5->clear();
        m5->leave();
        CHECK(saveHist(*m5)[1] == 0, "clear(): an empty history");
        m5->latchTexts();
        CHECK(m5->shownSteps() == 0 && m5->shownPos() == 0, "the texts follow after latchTexts()");
        m1->latchTexts();
        CHECK(m1->shownSteps() == Mutator::kHist && m1->shownPos() == Mutator::kHist, "... 8 steps, all undoable");
    }

    // ---- ProgramBank ----
    {
        std::vector<float> def((size_t)P::kNumParams, 0.0f);
        auto bank = std::make_unique<ProgramBank>();
        bank->build(def.data(), [](const char*) { return 0; });
        std::set<std::string> names(bank->names().begin(), bank->names().end());
        CHECK(bank->size() == 209 && (int)names.size() == bank->size(), "209 factory programs (1.81: + 8 ORB), every name unique");
        std::vector<int> leg = bank->legacy();
        std::sort(leg.begin(), leg.end());
        bool perm = (int)leg.size() <= bank->size();
        for (size_t k = 0; k < leg.size() && perm; ++k) perm = leg[k] >= 0 && leg[k] < bank->size() && (k == 0 || leg[k] != leg[k - 1]);
        CHECK(perm && !leg.empty(), "the pre-1.48 program numbers map to distinct programs");
        bool sizes = true;
        for (int p = 0; p < bank->size(); ++p)
            sizes = sizes && (int)bank->values(p).size() == P::kQuality && (int)bank->late(p).size() == P::kNumLate
                    && (int)bank->tail(p).size() == P::kNumTail;
        CHECK(sizes, "every program has its values before Quality, the late block and the tail");
    }

    printf("%s (%d failed)\n", fails ? "FAIL" : "ALL PASS", fails);
    return fails ? 1 : 0;
}
