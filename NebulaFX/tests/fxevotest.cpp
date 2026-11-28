// Nebula FX 1.6 Evo Grain harness (Phase 26): the evolution moves Grain Mix / Spray.
// Compiles NebulaFX.cpp in (private members opened) to read what the Grain stage latches.
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src -Iplugins/Nebula/NebulaFX/src plugins/Nebula/NebulaFX/tests/fxevotest.cpp -o <tmp>/fxevotest.exe
// Run:   fxevotest.exe
// Checks: Evo Grain appended at 49 (default Off, value texts), Off = the Grain stage latches the
// knob values only; On moves Grain Mix (x 0.5 .. 1.5 of the knob, never above 1) and Spray
// (+-0.3 x Evo Depth) with the evolution (formula checked every tick), Evo Depth 0 = still, Grain Mix 0 stays off;
// programs 0-24 Off, 25-27 On (a program change sets it); blocks 128 / 37 / 512 / random
// bit-identical (programs 25-27); no clicks at random block starts; state round trip; a schema-5
// (1.5) chunk loads Evo Grain Off; Morph Target lists 28 programs; Evo Grain is not morphed.
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "mpc_vst2_abi.h"
// Nebula FX 1.10: the extra state ("NFX", schema, 37 bytes of evolution state) is no longer the end of
// the chunk (schema 8 appends the mod sources): find its start from the end.
template <class V> static size_t nfxAt(const V& c)
{
    for (size_t i = c.size() >= 37 ? c.size() - 37 : 0; ; --i)
    {
        if (c[i] == 'N' && c[i + 1] == 'F' && c[i + 2] == 'X') return i;
        if (i == 0) break;
    }
    return c.size() - 37;
}
#define private public
#define protected public
#include "NebulaFX.cpp"
#undef private
#undef protected

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
static int fails = 0;
static void check(bool ok, const char* fmt, ...)
{
    va_list a; va_start(a, fmt);
    printf(ok ? "PASS  " : "FAIL  "); vprintf(fmt, a); printf("\n");
    va_end(a);
    if (!ok) ++fails;
}
typedef std::vector<float> Buf;
static unsigned gBlk = 1;
static int rndBlk() { gBlk = gBlk * 1664525u + 1013904223u; return 32 + (int)((gBlk >> 8) % 481u); }

struct Inst
{
    AEffect* e;
    NebulaFX* fx;
    int bs;
    uint32_t rng = 777;
    explicit Inst(int blockSize = 128) : bs(blockSize)
    {
        e = VSTPluginMain(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
        fx = static_cast<NebulaFX*>(static_cast<mpc::Plugin*>(e->object));
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    float noise() { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) * (2.0f / 16777216.0f) - 1.0f; }
    void block(int nf, Buf& L, Buf& R)
    {
        float l[512], r[512]; float* io[2] = {l, r};
        for (int i = 0; i < nf; ++i) { const float x = 0.25f * noise(); l[i] = x; r[i] = 0.7f * x + 0.25f * 0.3f * noise(); }
        e->processReplacing(e, io, io, nf);
        L.insert(L.end(), l, l + nf); R.insert(R.end(), r, r + nf);
    }
    void render(int frames, Buf& L, Buf& R, int (*blk)() = nullptr)
    {
        for (int done = 0; done < frames; ) { const int k = std::min(blk ? blk() : bs, frames - done); block(k, L, R); done += k; }
    }
    void set(int i, float plain) { fx->set(i, plain); }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, p, nullptr, 0); }
    std::string text(int i) { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, i, 0, b, 0); return b; }
    std::string name(int i) { char b[256] = {}; e->dispatcher(e, effGetParamName, i, 0, b, 0); return b; }
    std::vector<uint8_t> chunk()
    {
        void* p = nullptr;
        const VstIntPtr c = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<uint8_t>((uint8_t*)p, (uint8_t*)p + c);
    }
    void load(std::vector<uint8_t>& c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

static double maxDiff(const Buf& a, const Buf& b)
{ if (a.size() != b.size()) return 1e9; double d = 0; for (size_t i = 0; i < a.size(); ++i) d = std::max(d, (double)std::fabs(a[i] - b[i])); return d; }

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

int main()
{
    const int kEG = NebulaFX::kEvoGrain;
    // layout
    {
        Inst in;
        check(kEG == 49 && in.e->numParams >= 50 && in.name(kEG) == "Evo Grain" && in.fx->get(kEG) == 0.0f,
              "Evo Grain appended at 49 (after Freeze Mode), >= 50 params (1.7: 58), default Off (%s)", in.text(kEG).c_str());
        const VstIntPtr ver = in.e->dispatcher(in.e, effGetVendorVersion, 0, 0, nullptr, 0);
        check(ver >= 1600 && NebulaFX::kSchema >= 6, "version %d >= 1.6.0, extra state schema %d >= 6", (int)ver, (int)NebulaFX::kSchema);
    }
    // movement: Off still, On moves within the documented range, Depth 0 still, Grain Mix 0 stays off
    {
        double ferr = 0.0;   // largest error vs the documented formula (On)
        auto scan = [&](bool on, float depth, float mix, bool freeze, float& mn, float& mx, float& smn, float& smx, bool& act) {
            Inst in;
            in.set(NebulaFX::kGrainMix, mix); in.set(NebulaFX::kGrainSpray, 40.0f);
            in.set(NebulaFX::kEvoDepth, depth); in.set(NebulaFX::kEvoSpeed, 100.0f); in.set(NebulaFX::kRandomness, 80.0f);
            in.set(NebulaFX::kEvoFreeze, freeze ? 1.0f : 0.0f);
            in.set(kEG, on ? 1.0f : 0.0f);
            Buf L, R; in.render(128, L, R);
            mn = smn = 1e9f; mx = smx = -1e9f; act = false;
            for (int b = 0; b < 44100 * 60 / 128; ++b)
            {
                in.render(128, L, R);
                mn = std::min(mn, in.fx->grain_.mix_); mx = std::max(mx, in.fx->grain_.mix_);
                smn = std::min(smn, in.fx->grain_.spray_); smx = std::max(smx, in.fx->grain_.spray_);
                act = act || in.fx->grain_.active();
                if (on && mix > 0.0f)
                {
                    const float d = in.fx->depth_, m0 = mix * 0.01f, s0 = 0.4f;
                    const float fm = std::min(1.0f, m0 * std::max(0.5f, 1.0f + 0.5f * in.fx->lane_[2] * d));
                    const float fs = std::min(1.0f, std::max(0.0f, s0 + 0.3f * in.fx->lane_[5] * d));
                    ferr = std::max(ferr, (double)std::max(std::fabs(fm - in.fx->grain_.mix_), std::fabs(fs - in.fx->grain_.spray_)));
                }
            }
        };
        float a, b, c, d; bool act;
        scan(false, 100.0f, 50.0f, false, a, b, c, d, act);
        auto at = [](float x, float v) { return std::fabs(x - v) < 1e-6f; };
        check(at(a, 0.5f) && at(b, 0.5f) && at(c, 0.4f) && at(d, 0.4f), "Off, Evo Depth 100: Grain Mix / Spray stay at the knobs (%.3f..%.3f, %.3f..%.3f)", a, b, c, d);
        scan(true, 100.0f, 50.0f, false, a, b, c, d, act);
        check(a >= 0.25f && b <= 0.75f && b - a > 0.15f && c >= 0.1f - 1e-6f && d <= 0.7f + 1e-6f && d - c > 0.15f,
              "On, Evo Depth 100, 60 s: Grain Mix %.3f..%.3f (0.25..0.75), Spray %.3f..%.3f (0.1..0.7)", a, b, c, d);
        scan(true, 0.0f, 50.0f, false, a, b, c, d, act);
        check(at(a, 0.5f) && at(b, 0.5f) && at(c, 0.4f) && at(d, 0.4f), "On, Evo Depth 0: still");
        scan(true, 100.0f, 0.0f, false, a, b, c, d, act);
        check(b == 0.0f && !act, "On, Grain Mix 0: the stage stays off");
        scan(true, 100.0f, 50.0f, true, a, b, c, d, act);
        check(ferr < 1e-6, "On: Grain Mix = knob x max(0.5, 1 + 0.5 x lane 3 x Depth), Spray = knob + 0.3 x lane 6 x Depth on every tick, also with Evo Freeze (lanes follow the evolution; max error %.2g)", ferr);
    }
    // programs
    {
        Inst in;
        bool ok = in.e->numPrograms >= 28;   // 1.7: + 3 Strings programs (Evo Grain Off)
        for (int p = 0; p < in.e->numPrograms; ++p) { in.prog(p); ok = ok && (in.fx->get(kEG) >= 0.5f) == (p >= 25 && p < 28); }
        in.prog(26); in.prog(3);
        check(ok && in.fx->get(kEG) == 0.0f, ">= 28 programs: 0-24 and 28.. Evo Grain Off, 25-27 On; a program change sets it");
        check(in.fx->param(NebulaFX::kMorphTgt).choices.size() == in.fx->progNames_.size() && in.fx->progNames_.size() >= 28, "Morph Target lists every program (%d)", (int)in.fx->progNames_.size());
        check(in.fx->param(kEG).kind != mpc::Param::Kind::Float, "Evo Grain is discrete (not morphed)");
    }
    // block sizes
    for (int p = 25; p < 28; ++p)
    {
        auto run = [&](int bs, bool rnd, Buf& L, Buf& R) { Inst in(bs); in.prog(p); gBlk = 9; in.render(44100 * 8, L, R, rnd ? rndBlk : nullptr); };
        Buf a, b, c, d, e, f, g, h;
        run(128, false, a, b); run(37, false, c, d); run(512, false, e, f); run(128, true, g, h);
        const double m = std::max({maxDiff(a, c), maxDiff(b, d), maxDiff(a, e), maxDiff(b, f), maxDiff(a, g), maxDiff(b, h)});
        check(m == 0.0, "program %d: blocks 128 / 37 / 512 / random bit-identical (max diff %.3g)", p, m);
    }
    // clicks at block starts (random blocks), program 27 (deepest)
    {
        Inst in; in.prog(27);
        Buf L, R; std::vector<size_t> starts; gBlk = 3; size_t pos = 0;
        while (pos < (size_t)44100 * 30) { const int nb = rndBlk(); starts.push_back(pos); in.block(nb, L, R); pos += (size_t)nb; }
        const Clicks cl = clicks(L, starts), cr = clicks(R, starts);
        const double ex = cl.expect() + cr.expect();
        check(cl.at + cr.at <= 1.0 + 3.0 * ex + 10.0, "program 27, 30 s random blocks: %lld outliers at block starts vs %.1f expected (%lld total)", cl.at + cr.at, ex, cl.total + cr.total);
    }
    // state
    {
        Inst a; a.prog(25); a.set(kEG, 1.0f);
        Buf L, R; a.render(44100, L, R);
        auto c = a.chunk();
        Inst b; b.load(c);
        check(b.fx->get(kEG) == 1.0f, "state: Evo Grain On restored");
        auto c5 = c; c5[nfxAt(c5) + 3] = 5;   // schema 5 = 1.5
        Inst d; d.set(kEG, 1.0f); d.load(c5);
        check(d.fx->get(kEG) == 0.0f, "a schema-5 (1.5) chunk loads Evo Grain Off");
    }
    printf("%s (%d failures)\n", fails ? "FAILED" : "ALL PASS", fails);
    return fails ? 1 : 0;
}
