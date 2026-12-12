// 1.19 modulation harness (Phase 26): the Grain / Strings destinations of the mod matrix and
// Express (appended at the end of the destination list) and programs 47-49.
// Compiles Nebula.cpp in (private members opened) to read the values the Grain / Strings stages
// latch on their 128-sample grid; also drives the built DLL(s) through the VST2 ABI.
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/modnewtest.cpp -o <tmp>/modnewtest.exe
// Run:   modnewtest.exe <nebula.dll> [<1.18 nebula.dll>] [levels]
// Checks: identity (18 destinations in every Dest list, the 11 old ones unchanged, the 7 new texts,
// 181 params, version >= 2900), each new destination moves its target over its range and nothing
// else (LFO at +-100 %), depth 0 / no route = the stage untouched (bit-identical), a route opens a
// stage at Mix 0, Express (pressure / wheel) reaches the new destinations and returns, no clicks
// (square LFO at full depth, random blocks), block sizes 128 / 37 / 512 / random bit-identical,
// state round trip, a real 1.18 project (from the 1.18 DLL) keeps its destinations, sound and
// CAPTURE status "Exact", programs 47-49 finite / unclipped / level-matched (table) and
// Morph Target lists them.
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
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
#include "progmap.h"   // 1.48: programs by their 1.47 numbers
#define private public
#define protected public
#include "Nebula.cpp"
#undef private
#undef protected

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
typedef AEffect* (*MainFn)(audioMasterCallback);
static int fails = 0;
#define CHECK(c, msg, ...) do { char _b[400]; snprintf(_b, sizeof _b, msg, ##__VA_ARGS__); \
    if (c) printf("PASS  %s\n", _b); else { printf("FAIL  %s\n", _b); ++fails; } } while (0)
typedef std::vector<float> Buf;

struct Inst
{
    AEffect* e;
    Nebula* n = nullptr;   // in-process instance only
    int bs;
    Inst(MainFn m, int blockSize = 128) : bs(blockSize)
    {
        e = m ? m(host) : VSTPluginMain(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
        if (!m) n = static_cast<Nebula*>(static_cast<mpc::Plugin*>(e->object));
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    void midi(unsigned char s, unsigned char d1, unsigned char d2)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)s; m.midiData[1] = (char)d1; m.midiData[2] = (char)d2;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    void block(int nf, Buf& L, Buf& R)
    {
        float l[512], r[512]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
        e->processReplacing(e, in, out, nf);
        L.insert(L.end(), l, l + nf); R.insert(R.end(), r, r + nf);
    }
    void render(int frames, Buf& L, Buf& R, int (*blk)() = nullptr)
    {
        for (int done = 0; done < frames; )
        {
            const int k = std::min(blk ? blk() : bs, frames - done);
            block(k, L, R);
            done += k;
        }
    }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, nebProg(e, p), nullptr, 0); }   // 1.48: 1.47 numbers (progmap.h)
    void set(int i, float v) { e->setParameter(e, i, v); }
    float get(int i) { return e->getParameter(e, i); }
    void chord() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 64, 100); }
    std::string text(int i) { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    std::string name(int i) { char b[256] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0); return b; }
    std::string progName(int p) { char b[256] = {}; e->dispatcher(e, effGetProgramNameIndexed, nebProg(e, p), 0, b, 0); return b; }
    int P(const char* nm) { for (int i = 0; i < e->numParams; ++i) if (name(i) == nm) return i; printf("parameter %s not found\n", nm); std::exit(2); }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr k = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + k);
    }
    void load(std::vector<unsigned char>& c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

// Choice list length from the value texts (smallest normalised value showing index 1 = 0.5 / (n - 1)).
static int choiceCount(Inst& in, int i)
{
    const float keep = in.get(i);
    in.set(i, 0.0f); const std::string a = in.text(i);
    float lo = 0.0f, hi = 1.0f;
    for (int it = 0; it < 40; ++it) { const float m = 0.5f * (lo + hi); in.set(i, m); if (in.text(i) == a) lo = m; else hi = m; }
    in.set(i, keep);
    return 1 + (int)std::lround(0.5 / (double)hi);
}
static float cnorm(Inst& in, int i, int k) { return (float)k / (float)(choiceCount(in, i) - 1); }

static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }
static double rms(const Buf& a, size_t from, size_t to)
{ double s = 0; to = std::min(to, a.size()); for (size_t i = from; i < to; ++i) s += (double)a[i] * a[i]; return to > from ? std::sqrt(s / (double)(to - from)) : 0.0; }
static float peakOf(const Buf& a, bool& fin)
{ float p = 0; for (float x : a) { if (!std::isfinite(x)) fin = false; else p = std::max(p, std::fabs(x)); } return p; }
static double maxDiff(const Buf& a, const Buf& b)
{ if (a.size() != b.size()) return 1e9; double d = 0; for (size_t i = 0; i < a.size(); ++i) d = std::max(d, (double)std::fabs(a[i] - b[i])); return d; }
static unsigned gRng = 1;
static int rndBlk() { gRng = gRng * 1664525u + 1013904223u; return 32 + (int)((gRng >> 8) % 481u); }

struct Clicks { long long at = 0, total = 0, n = 0, nAt = 0; double expect() const { return n ? (double)total * nAt / n : 0; } };
static Clicks clicks(const Buf& x, const std::vector<size_t>& starts)
{
    Clicks c;
    std::vector<char> mark(x.size(), 0);
    for (size_t s : starts) for (size_t k = s; k < s + 2 && k < x.size(); ++k) mark[k] = 1;
    double run = 1e-6;
    for (size_t i = 2; i < x.size(); ++i)
    {
        const double d2 = std::fabs((double)x[i] - 2.0 * x[i - 1] + x[i - 2]);
        const bool out = d2 > 10.0 * run && d2 > 0.005;
        run += (d2 - run) * 0.001;
        ++c.n; if (mark[i]) ++c.nAt;
        if (out) { ++c.total; if (mark[i]) ++c.at; }
    }
    return c;
}

// The 7 values the stages latch (Grain mix / size / dens / spray, Strings mix / decay / bright).
static void latched(Nebula* n, float v[7])
{
    v[0] = n->layers_.grain().mix_; v[1] = n->layers_.grain().sizeMs_; v[2] = n->layers_.grain().dens_; v[3] = n->layers_.grain().spray_;
    v[4] = n->layers_.strings().mix_; v[5] = n->layers_.strings().decay_; v[6] = n->layers_.strings().bright_;
}
static const char* kNames[7] = {"Grn Mix", "Grn Size", "Grn Dens", "Grn Spry", "Str Mix", "Str Dcy", "Str Brt"};

// In-process instance at Init with both stages on at mid settings (plain values).
static void stagesOn(Inst& in)
{
    Nebula* n = in.n;
    n->set(Nebula::kGrainMix, 50.0f); n->set(Nebula::kGrainSize, 120.0f); n->set(Nebula::kGrainDens, 12.0f);
    n->set(Nebula::kGrainSpray, 20.0f);
    n->set(Nebula::kStrMix, 50.0f); n->set(Nebula::kStrDecay, 8.0f); n->set(Nebula::kStrBright, 50.0f);
}
static void route(Inst& in, int slot, int src, int dst, float amt)
{
    in.n->set(Nebula::kM1Src + 3 * slot, (float)src);
    in.n->set(Nebula::kM1Dst + 3 * slot, (float)dst);
    in.n->set(Nebula::kM1Amt + 3 * slot, amt);
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("usage: modnewtest <nebula.dll> [<1.18 nebula.dll>] [levels]\n"); return 2; }
    MainFn dll = (MainFn)GetProcAddress(LoadLibraryA(argv[1]), "VSTPluginMain");
    MainFn ref = nullptr;
    bool levelsOnly = false;
    for (int a = 2; a < argc; ++a)
    {
        if (!std::strcmp(argv[a], "levels")) levelsOnly = true;
        else ref = (MainFn)GetProcAddress(LoadLibraryA(argv[a]), "VSTPluginMain");
    }
    if (!dll) { printf("cannot load %s\n", argv[1]); return 2; }
    Inst probe(dll);
    const int iTgt = probe.P("Morph Target");
    int p47 = -1;
    for (int p = 0; p < probe.e->numPrograms; ++p) if (probe.progName(p) == "MOV Breathing Cloud") p47 = p;

    if (!levelsOnly)
    {
        // A. identity
        {
            const char* lists[] = {"Mod1 Dest", "Mod8 Dest", "Press Dest 1", "Press Dest 2", "Wheel Dest 1", "Wheel Dest 2"};
            bool ok = true;
            // 1.36 appended 8 more (Vowel .. Strum, tests/gaptest.cpp): 26 choices, the first 18 unchanged.
            const int nd = choiceCount(probe, probe.P("Mod1 Dest"));
            // 1.65: the Press / Wheel lists end with POWER (one more choice than the mod slots).
            for (const char* l : lists)
            {
                const bool ex = l[0] == 'P' || l[0] == 'W';
                const int n = choiceCount(probe, probe.P(l));
                ok = ok && nd >= 18 && (n == nd || (ex && n == nd + 1));
            }
            CHECK(ok, "every destination list (8 slots, Press 1-2, Wheel 1-2) has the same >= 18 choices (1.65: Express + POWER)");
            const float dn = (float)(nd - 1);
            const char* old[11] = {"Off", "Pitch", "Detune", "Cutoff", "Reso", "Layer", "Pan", "Width", "Rev Send", "Dly Fdbk", "Shimmer"};
            const int d = probe.P("Mod1 Dest");
            bool same = true, neu = true;
            for (int k = 0; k < 11; ++k) { probe.set(d, k / dn); same = same && probe.text(d) == old[k]; }
            for (int k = 0; k < 7; ++k) { probe.set(d, (11 + k) / dn); neu = neu && probe.text(d) == kNames[k] && std::strlen(kNames[k]) <= 8; }
            probe.set(d, 0.0f);
            CHECK(same, "indices 0-10 unchanged (Off ... Shimmer)");
            CHECK(neu, "indices 11-17 = Grn Mix, Grn Size, Grn Dens, Grn Spry, Str Mix, Str Dcy, Str Brt (<= 8 chars)");
            const VstIntPtr ver = probe.e->dispatcher(probe.e, effGetVendorVersion, 0, 0, nullptr, 0);
            CHECK(probe.e->numParams >= 181 && ver >= 2900, "%d params (>= 181: 1.19 added none, 1.20 Texture follows), version %d >= 2900", probe.e->numParams, (int)ver);
            CHECK(Move::kNumDest >= 18 && Move::kGrainMix == 11 && Move::kStrBright == 17, "Move::Dest appended (kGrainMix 11 .. kStrBright 17)");
        }

        // B. each destination moves its target over its range, and only its target
        {
            const float lo[7] = {0.0f, 20.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f}, hi[7] = {1.0f, 500.0f, 40.0f, 1.0f, 1.0f, 30.0f, 1.0f};
            for (int k = 0; k < 7; ++k)
            {
                Inst in(nullptr);
                stagesOn(in);
                in.n->set(Nebula::kLfo1Shape, 0.0f); in.n->set(Nebula::kLfo1Rate, 1.0f);
                route(in, 0, 1, Move::kGrainMix + k, 100.0f);
                in.chord();
                Buf L, R; float base[7], mn[7], mx[7]; bool inRange = true, othersStill = true;
                in.render(128, L, R); latched(in.n, base);   // (the route already moves its own value)
                for (int j = 0; j < 7; ++j) mn[j] = mx[j] = base[j];
                for (int b = 0; b < 44100 * 3 / 128; ++b)
                {
                    in.render(128, L, R);
                    float v[7]; latched(in.n, v);
                    for (int j = 0; j < 7; ++j) { mn[j] = std::min(mn[j], v[j]); mx[j] = std::max(mx[j], v[j]); }
                    inRange = inRange && v[k] >= lo[k] && v[k] <= hi[k];
                    for (int j = 0; j < 7; ++j) if (j != k && v[j] != base[j]) othersStill = false;
                }
                bool fin = true; const float pk = std::max(peakOf(L, fin), peakOf(R, fin));
                const bool ratio = k == 1 || k == 2 || k == 5;
                const float span = ratio ? mx[k] / std::max(mn[k], 1e-6f) : mx[k] - mn[k];
                const float need = k == 1 ? 12.0f : k == 2 ? 8.0f : k == 5 ? 10.0f : k == 3 ? 0.7f : 0.95f;
                CHECK(span >= need && inRange && othersStill && fin && pk < 1.0f,
                      "%-8s LFO 1 Hz +-100 %%: %s %.3g .. %.3g (%s %.3g >= %.3g), in range, other 6 still, peak %.2f",
                      kNames[k], kNames[k], mn[k], mx[k], ratio ? "ratio" : "span", span, need, pk);
            }
        }

        // C. depth 0 / no route / Src Off = stages untouched (bit-identical); a route opens a closed stage
        {
            auto run = [&](int mode, Buf& L, Buf& R, float* mixMax) {
                Inst in(nullptr);
                in.n->set(Nebula::kGrainSize, 200.0f); in.n->set(Nebula::kStrDecay, 15.0f);
                stagesOn(in);
                if (mode == 3 || mode == 4) { in.n->set(Nebula::kGrainMix, 0.0f); in.n->set(Nebula::kStrMix, 0.0f); }
                for (int k = 0; k < 7; ++k)
                {
                    const int s = k;   // 7 slots
                    if (mode == 1) route(in, s, 1, Move::kGrainMix + k, 0.0f);          // depth 0
                    if (mode == 2) route(in, s, 0, Move::kGrainMix + k, 100.0f);        // Src Off
                    if (mode == 4 && (k == 0 || k == 4)) route(in, s, 2, Move::kGrainMix + k, 80.0f);
                }
                in.n->set(Nebula::kLfo2Rate, 0.5f);
                in.chord();
                *mixMax = 0.0f;
                for (int b = 0; b < 44100 * 4 / 128; ++b)
                {
                    in.render(128, L, R);
                    *mixMax = std::max(*mixMax, std::max(in.n->layers_.grain().mix_, in.n->layers_.strings().mix_));
                }
                return in.n->layers_.grain().active() || in.n->layers_.strings().active();
            };
            Buf a0, a1, b0, b1, c0, c1, d0, d1, e0, e1; float m0, m1, m2, m3, m4;
            run(0, a0, a1, &m0); run(1, b0, b1, &m1); run(2, c0, c1, &m2);
            const bool act3 = run(3, d0, d1, &m3); run(4, e0, e1, &m4);
            CHECK(maxDiff(a0, b0) == 0.0 && maxDiff(a1, b1) == 0.0, "routes to the 7 new destinations at depth 0: bit-identical to no route");
            CHECK(maxDiff(a0, c0) == 0.0 && maxDiff(a1, c1) == 0.0, "routes with Src Off: bit-identical to no route");
            CHECK(!act3 && m3 == 0.0f, "Grain / Str Mix 0 without routes: stages stay off");
            CHECK(m4 > 0.3f && maxDiff(d0, e0) > 1e-3, "Grain / Str Mix 0 + LFO route at 80 %%: the route opens the stages (mix up to %.2f), sound changes", m4);
        }

        // D. Express: pressure -> Grn Mix, wheel -> Str Mix (from Mix 0), and back
        {
            Inst in(nullptr);
            in.n->set(Nebula::kPrsDst1, (float)Move::kGrainMix); in.n->set(Nebula::kPrsAmt1, 100.0f);
            in.n->set(Nebula::kWhlDst1, (float)Move::kStrMix); in.n->set(Nebula::kWhlAmt1, 100.0f);
            in.n->set(Nebula::kPrsGlide, 50.0f);
            in.chord();
            Buf L, R; in.render(44100, L, R);
            const float g0 = in.n->layers_.grain().mix_, s0 = in.n->layers_.strings().mix_;
            in.midi(0xD0, 127, 0); in.midi(0xB0, 1, 127);
            in.render(44100, L, R);
            const float g1 = in.n->layers_.grain().mix_, s1 = in.n->layers_.strings().mix_;
            in.midi(0xD0, 0, 0); in.midi(0xB0, 1, 0);
            in.render(44100 * 2, L, R);
            const float g2 = in.n->layers_.grain().mix_, s2 = in.n->layers_.strings().mix_;
            CHECK(g0 == 0.0f && s0 == 0.0f && std::fabs(g1 - 0.6f) < 0.01f && std::fabs(s1 - 0.6f) < 0.01f && g2 == 0.0f && s2 == 0.0f,
                  "Express: pressure 127 -> Grn Mix %.3f, wheel 127 -> Str Mix %.3f (0.6 at 100 %%), released -> %.3f / %.3f", g1, s1, g2, s2);
        }

        // E. clicks: square LFO 2 Hz at full depth on each destination, random blocks
        {
            for (int k = 0; k < 7; ++k)
            {
                long long tot[2] = {0, 0}; long long at = 0; double ex = 0;
                for (int withMod = 0; withMod < 2; ++withMod)
                {
                    Inst in(nullptr);
                    stagesOn(in);
                    in.n->set(Nebula::kRevMix, 0.0f);
                    in.n->set(Nebula::kLfo1Shape, 3.0f); in.n->set(Nebula::kLfo1Rate, 2.0f);
                    route(in, 0, 1, Move::kGrainMix + k, withMod ? 100.0f : 0.0f);
                    in.chord();
                    Buf L, R; std::vector<size_t> starts; gRng = 7;
                    size_t pos = 0;
                    while (pos < (size_t)44100 * 12) { const int nb = rndBlk(); starts.push_back(pos); in.block(nb, L, R); pos += (size_t)nb; }
                    const Clicks cl = clicks(L, starts), cr = clicks(R, starts);
                    tot[withMod] = cl.total + cr.total;
                    if (withMod) { at = cl.at + cr.at; ex = cl.expect() + cr.expect(); }
                }
                CHECK(at <= 1.0 + 3.0 * ex + 10.0 && tot[1] <= 2 * tot[0] + 30,
                      "%-8s square LFO 2 Hz +-100 %%, 12 s random blocks: outliers %lld (no mod %lld), at block starts %lld vs %.1f expected",
                      kNames[k], tot[1], tot[0], at, ex);
            }
        }

        // E2. reference for the click counts: the same square LFO on a 1.18 destination (Shimmer)
        // and on Grain Mix at 40 % (never reaching 0: the cloud is never switched off)
        {
            const int dsts[2] = {Move::kShimmer, Move::kGrainMix};
            const float amts[2] = {100.0f, 40.0f};
            for (int c = 0; c < 2; ++c)
            {
                Inst in(nullptr);
                stagesOn(in);
                in.n->set(Nebula::kRevMix, 0.0f);
                in.n->set(Nebula::kLfo1Shape, 3.0f); in.n->set(Nebula::kLfo1Rate, 2.0f);
                route(in, 0, 1, dsts[c], amts[c]);
                in.chord();
                Buf L, R; std::vector<size_t> starts; gRng = 7; size_t pos = 0;
                while (pos < (size_t)44100 * 12) { const int nb = rndBlk(); starts.push_back(pos); in.block(nb, L, R); pos += (size_t)nb; }
                const Clicks cl = clicks(L, starts), cr = clicks(R, starts);
                printf("      reference: %s square LFO 2 Hz %.0f %%: outliers %lld\n", c ? "Grn Mix" : "Shimmer", amts[c], cl.total + cr.total);
            }
        }

        // F. block sizes: Init + all 7 routes (LFO 1-4), 128 / 37 / 512 / random bit-identical
        {
            auto run = [&](int bs, bool rnd, Buf& L, Buf& R) {
                Inst in(nullptr, bs);
                stagesOn(in);
                for (int k = 0; k < 7; ++k) route(in, k, 1 + k % 4, Move::kGrainMix + k, k % 2 ? -70.0f : 85.0f);
                in.n->set(Nebula::kLfo1Rate, 0.7f); in.n->set(Nebula::kLfo4Rate, 1.3f);
                in.chord();
                gRng = 11;
                in.render(44100 * 6, L, R, rnd ? rndBlk : nullptr);
            };
            Buf a, b, c, d, e, f, g, h;
            run(128, false, a, b); run(37, false, c, d); run(512, false, e, f); run(128, true, g, h);
            const double m = std::max({maxDiff(a, c), maxDiff(b, d), maxDiff(a, e), maxDiff(b, f), maxDiff(a, g), maxDiff(b, h)});
            CHECK(m == 0.0, "7 routes to the new destinations: blocks 128 / 37 / 512 / random bit-identical (max diff %.3g)", m);
            // and programs 47-49
            if (p47 >= 0)
                for (int p = p47; p < p47 + 3; ++p)
                {
                    auto runp = [&](int bs, bool rnd, Buf& L, Buf& R) {
                        Inst in(nullptr, bs); in.prog(p); in.chord(); gRng = 5;
                        in.render(44100 * 6, L, R, rnd ? rndBlk : nullptr);
                    };
                    Buf p0, p1, q0, q1, r0, r1;
                    runp(128, false, p0, p1); runp(37, false, q0, q1); runp(128, true, r0, r1);
                    const double mm = std::max({maxDiff(p0, q0), maxDiff(p1, q1), maxDiff(p0, r0), maxDiff(p1, r1)});
                    CHECK(mm == 0.0, "program %d %s: blocks 128 / 37 / random bit-identical (max diff %.3g)", p, probe.progName(p).c_str(), mm);
                }
        }

        // G. state round trip (DLL): routes to the new destinations survive save / load
        {
            Inst a(dll);
            a.set(a.P("Grain Mix"), 0.4f); a.set(a.P("Str Mix"), 0.4f);
            const int d1 = a.P("Mod1 Dest"), d2 = a.P("Mod2 Dest"), pd = a.P("Press Dest 1"), wd = a.P("Wheel Dest 2");
            a.set(a.P("Mod1 Src"), 1.0f / 7.0f); a.set(d1, cnorm(a, d1, Move::kGrainSize)); a.set(a.P("Mod1 Depth"), 0.9f);
            a.set(a.P("Mod2 Src"), 5.0f / 15.0f); a.set(d2, cnorm(a, d2, Move::kStrBright)); a.set(a.P("Mod2 Depth"), 0.2f);   // 1.57 (14 sources; 1.61: 15; 1.64: 16): Grav 1, as 3 / 7 gave with 12
            a.set(pd, cnorm(a, pd, Move::kGrainDens)); a.set(wd, cnorm(a, wd, Move::kStrDecay));
            a.chord();
            Buf L, R; a.render(44100, L, R);
            auto c = a.chunk();
            Inst b(dll); b.load(c);
            const bool same = a.text(d1) == "Grn Size" && b.text(d1) == "Grn Size" && b.text(d2) == "Str Brt"
                           && b.text(pd) == "Grn Dens" && b.text(wd) == "Str Dcy";
            Inst c1(dll), c2(dll); c1.load(c); c2.load(c);
            c1.chord(); c2.chord();
            Buf x0, x1, y0, y1; c1.render(44100 * 3, x0, x1); c2.render(44100 * 3, y0, y1);
            CHECK(same && maxDiff(x0, y0) == 0.0 && maxDiff(x1, y1) == 0.0, "state round trip: new destinations restored (Grn Size, Str Brt, Grn Dens, Str Dcy), reload deterministic");
        }

        // H. a real 1.18 project keeps its destinations, its sound and CAPTURE "Exact"
        if (ref)
        {
            Inst a(ref);
            a.prog(33);   // MOV Drifting Moons (routes)
            const int d1 = a.P("Mod1 Dest"), d3 = a.P("Mod3 Dest"), pd = a.P("Press Dest 2");
            a.set(a.P("Mod3 Src"), 2.0f / 7.0f); a.set(d3, 3.0f / 10.0f); a.set(a.P("Mod3 Depth"), 0.7f);   // Cutoff in 1.18 (the reference DLL: its own source list)
            a.set(pd, 10.0f / 10.0f);                                                                         // Shimmer
            a.chord();
            Buf L, R; a.render(44100, L, R);
            a.set(a.P("CAPTURE"), 1.0f); a.render(4096, L, R);
            const std::string t1 = a.text(d1), t3 = a.text(d3), tp = a.text(pd), cap = a.text(a.P("CAPTURE"));
            auto c = a.chunk();
            Inst r1(ref), n1(dll);
            r1.load(c); n1.load(c);
            Buf rl, rr, nl, nr; r1.render(44100 * 4, rl, rr); n1.render(44100 * 4, nl, nr);
            const std::string u1 = n1.text(d1), u3 = n1.text(d3), up = n1.text(pd), ncap = n1.text(n1.P("CAPTURE"));
            CHECK(t1 == u1 && t3 == "Cutoff" && u3 == "Cutoff" && tp == "Shimmer" && up == "Shimmer",
                  "1.18 project: destinations kept (Mod1 %s -> %s, Mod3 Cutoff -> %s, Press 2 Shimmer -> %s)", t1.c_str(), u1.c_str(), u3.c_str(), up.c_str());
            CHECK(maxDiff(rl, nl) == 0.0 && maxDiff(rr, nr) == 0.0, "1.18 project: 4 s bit-identical to the 1.18 DLL (max diff %.3g)", std::max(maxDiff(rl, nl), maxDiff(rr, nr)));
            CHECK(cap == "Exact" && ncap == "Exact", "1.18 project: CAPTURE status %s in 1.18, %s in 1.19 (hash uses the 1.18 normalisation)", cap.c_str(), ncap.c_str());
        }
        else printf("SKIP  1.18 project checks (no 1.18 DLL given)\n");

        // I. Morph Target lists the new programs
        {
            const int n = choiceCount(probe, iTgt);
            probe.set(iTgt, 1.0f); const std::string last = probe.text(iTgt); probe.set(iTgt, 0.0f);
            CHECK(n == probe.e->numPrograms && n >= 50 && p47 == 47 && (n > 50 || last == "EXP Cloud Breath"),
                  ">= 50 programs (1.20: TEX follow), 47-49 = MOV Breathing Cloud / MOV Tidal Strings / EXP Cloud Breath; Morph Target %d choices, last %s", n, last.c_str());
        }
        // J. program 49: pressure / wheel open the cloud / strings
        if (p47 >= 0)
        {
            Inst in(nullptr); in.prog(p47 + 2); in.chord();
            Buf L, R; in.render(44100 * 2, L, R);
            const float g0 = in.n->layers_.grain().mix_, s0 = in.n->layers_.strings().mix_;
            in.midi(0xD0, 127, 0); in.midi(0xB0, 1, 127); in.render(44100 * 3, L, R);
            const float g1 = in.n->layers_.grain().mix_, s1 = in.n->layers_.strings().mix_;
            bool fin = true; const float pk = std::max(peakOf(L, fin), peakOf(R, fin));
            CHECK(g1 > g0 + 0.3f && s1 > s0 + 0.3f && fin && pk < 1.0f, "EXP Cloud Breath: pressure Grn Mix %.2f -> %.2f, wheel Str Mix %.2f -> %.2f, peak %.2f", g0, g1, s0, s1, pk);
        }
    }

    // K. programs 47-49: 30 s chord, finite / unclipped, RMS 10-30 s vs Init (+-1.5 dB), CPU
    {
        auto lvl = [&](int p, double& r, float& pk, bool& fin, double& cpu) {
            Inst in(dll); in.prog(p); in.chord();
            Buf L, R; L.reserve(44100 * 31); R.reserve(44100 * 31);
            const auto t0 = std::chrono::steady_clock::now();
            in.render(44100 * 30, L, R);
            cpu = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 30.0 * 100.0;
            const double l = rms(L, 44100 * 10, L.size()), rr = rms(R, 44100 * 10, R.size());
            r = std::sqrt(0.5 * (l * l + rr * rr));
            fin = true; pk = std::max(peakOf(L, fin), peakOf(R, fin));
        };
        double r0, c0; float pk0; bool f0;
        lvl(0, r0, pk0, f0, c0);
        printf("      Init: %.1f dBFS RMS, peak %.2f, CPU %.2f %%\n", db(r0), pk0, c0);
        if (p47 < 0) CHECK(false, "programs 47-49 present");
        else
            for (int p = p47; p < p47 + 3; ++p)
            {
                double r, c; float pk; bool fin;
                lvl(p, r, pk, fin, c);
                const double d = db(r) - db(r0);
                CHECK(fin && pk < 1.0f && std::fabs(d) <= 1.5, "%2d %-20s %+5.1f dB vs Init, peak %.2f, CPU %.2f %%", p, probe.progName(p).c_str(), d, pk, c);
            }
    }

    printf("%s (%d failures)\n", fails ? "FAILED" : "ALL PASS", fails);
    return fails ? 1 : 0;
}
