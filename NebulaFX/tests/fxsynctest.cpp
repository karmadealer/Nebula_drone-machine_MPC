// fxsynctest.cpp - Nebula FX 1.2 Evo Sync / Evo Div checks.
// Compiles NebulaFX.cpp into this program (private members opened for inspection) and drives it
// through the VST2 ABI with a host that reports a transport (tempo, song position, playing).
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/NebulaFX/src plugins/Nebula/NebulaFX/tests/fxsynctest.cpp
// Run:   fxsynctest.exe            (no DLL argument: the plugin is built in). Prints RESULT PASS / FAIL.
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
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

static VstTimeInfo g_ti;
static bool g_transport = true;
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterGetTime && g_transport) return (VstIntPtr)&g_ti;
    return 0;
}

static const double SR = 44100.0;
static int fails = 0;
static void check(bool ok, const char* fmt, ...)
{
    va_list a; va_start(a, fmt);
    printf(ok ? "PASS  " : "FAIL  "); vprintf(fmt, a); printf("\n");
    va_end(a);
    if (!ok) ++fails;
}

static uint32_t rng = 777;
static float noise() { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) * (2.0f / 16777216.0f) - 1.0f; }

struct Inst
{
    AEffect* e;
    NebulaFX* fx;
    int bs;
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    int64_t pos = 0;                         // frames rendered
    std::map<int64_t, double> tAtTick;       // last control tick of each block -> evolution time
    explicit Inst(int blockSize = 128) : bs(blockSize)
    {
        e = VSTPluginMain(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)SR);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
        fx = static_cast<NebulaFX*>(static_cast<mpc::Plugin*>(e->object));
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    void block(int nf, std::vector<float>* L, bool input)
    {
        float l[512], r[512]; float* io[2] = {l, r};
        std::memset(&g_ti, 0, sizeof g_ti);
        g_ti.sampleRate = SR; g_ti.tempo = bpm; g_ti.ppqPos = ppq;
        g_ti.timeSigNumerator = 4; g_ti.timeSigDenominator = 4;
        g_ti.flags = kVstTempoValid | kVstPpqPosValid | kVstTimeSigValid | (playing ? kVstTransportPlaying : 0);
        for (int i = 0; i < nf; ++i) { l[i] = input ? 0.3f * noise() : 0.0f; r[i] = input ? 0.3f * noise() : 0.0f; }
        e->processReplacing(e, io, io, nf);
        if (L) L->insert(L->end(), l, l + nf);
        pos += nf;
        tAtTick[((pos - 1) / NebulaFX::kTick) * NebulaFX::kTick] = fx->evo_.t;
        if (playing) ppq += (double)nf * bpm / 60.0 / SR;
    }
    void render(double seconds, std::vector<float>* L = nullptr, bool input = false)
    {
        const int64_t frames = (int64_t)std::llround(seconds * SR);
        for (int64_t done = 0; done < frames; )
        {
            const int k = (int)std::min<int64_t>(bs, frames - done);
            block(k, L, input);
            done += k;
        }
    }
    void set(int i, float plain) { fx->set(i, plain); }
    bool glideIdle() const { for (float g : fx->glide_) if (g != 0.0f) return false; return true; }
    std::vector<uint8_t> chunk()
    {
        void* p = nullptr;
        const VstIntPtr c = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<uint8_t>((uint8_t*)p, (uint8_t*)p + c);
    }
    void load(std::vector<uint8_t>& c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
};

static const double kDivBars[7] = {0.5, 1, 2, 4, 8, 16, 32};

int main()
{
    // ---- layout and defaults ---------------------------------------------------------
    {
        Inst in;
        char a[64] = {}, b[64] = {};
        in.e->dispatcher(in.e, effGetParamName, 36, 0, a, 0);
        in.e->dispatcher(in.e, effGetParamName, 37, 0, b, 0);
        check(in.e->numParams >= 38 && !std::strcmp(a, "Evo Sync") && !std::strcmp(b, "Evo Div"),
              "Evo Sync = 36, Evo Div = 37, >= 38 params (1.3: 40)");
        check(!in.fx->getBool(NebulaFX::kEvoSync) && in.fx->getInt(NebulaFX::kEvoDiv) == 5,
              "defaults: Evo Sync Off, Evo Div 16 bars");
        check(in.e->numPrograms >= 21 && NebulaFX::kNumProg == NebulaFX::kCapture, ">= 21 programs (1.4: 25), programs stop before CAPTURE");
    }

    // ---- 1. segment length = division (within 1 sample over 60 s), 90 / 120 / 174 BPM ------
    for (double bpm : {90.0, 120.0, 174.0})
    {
        double worst = 0.0;
        for (int div = 0; div < 7; ++div)
        {
            Inst in;
            in.bpm = bpm; in.playing = true;
            in.set(NebulaFX::kEvoSync, 1); in.set(NebulaFX::kEvoDiv, (float)div);
            in.render(60.0);
            const double segBeats = kDivBars[div] * 4.0, segSmp = segBeats * 60.0 / bpm * SR;
            for (const auto& kv : in.tAtTick)
            {
                const double expect = (double)kv.first / segSmp;          // segments at that tick
                worst = std::max(worst, std::fabs(kv.second - expect) * segSmp);
            }
        }
        check(worst <= 1.0, "%.0f BPM, all 7 divisions, 60 s playing: segment error %.2e samples (<= 1)", bpm, worst);
    }

    // ---- 2. block sizes 128 / 37 / 512: same evolution time and (nearly) the same audio ---------
    {
        std::vector<float> out[3];
        std::map<int64_t, double> tt[3];
        const int bss[3] = {128, 37, 512};
        for (int k = 0; k < 3; ++k)
        {
            rng = 777;
            Inst in(bss[k]);
            in.bpm = 174.0; in.playing = true;
            in.set(NebulaFX::kEvoSync, 1); in.set(NebulaFX::kEvoDiv, 0); in.set(NebulaFX::kEvoDepth, 100);
            in.set(NebulaFX::kDryWet, 100);
            // the input must not depend on the block size: generate per sample
            in.render(60.0, &out[k], true);
            tt[k] = in.tAtTick;
        }
        double dt = 0.0; int common = 0;
        for (int k = 1; k < 3; ++k)
            for (const auto& kv : tt[k])
            {
                auto it = tt[0].find(kv.first);
                if (it == tt[0].end()) continue;
                ++common; dt = std::max(dt, std::fabs(it->second - kv.second));
            }
        float da = 0.0f;
        for (int k = 1; k < 3; ++k)
            for (size_t i = 0; i < out[0].size(); ++i) da = std::max(da, std::fabs(out[0][i] - out[k][i]));
        check(common > 1000 && dt < 1.0e-9, "blocks 128 / 37 / 512: evolution time equal (max diff %.1e segments, %d ticks)", dt, common);
        check(da < 1.0e-4f, "blocks 128 / 37 / 512: audio max diff %.1e (%.0f dB)", (double)da, 20.0 * std::log10(std::max(da, 1e-12f)));
    }

    // ---- 3. tempo changes mid-play: continuous evolution, no glide (= no jump) ---------------
    {
        Inst in;
        in.playing = true; in.bpm = 120.0;
        in.set(NebulaFX::kEvoSync, 1); in.set(NebulaFX::kEvoDiv, 1); in.set(NebulaFX::kEvoDepth, 100);
        in.render(20.0);
        bool idle = in.glideIdle();
        double prevT = in.fx->evo_.t;
        double maxStep = 0.0, minStep = 1e9;
        float maxLane = 0.0f;
        float prevLane[EvoLanes::kLanes]; std::memcpy(prevLane, in.fx->lane_, sizeof prevLane);
        for (double bpm : {90.0, 174.0, 60.0, 140.0})
        {
            in.bpm = bpm;
            for (int b = 0; b < (int)(10.0 * SR / 128); ++b)
            {
                in.block(128, nullptr, false);
                const double t = in.fx->evo_.t;
                maxStep = std::max(maxStep, t - prevT); minStep = std::min(minStep, t - prevT);
                prevT = t;
                for (int l = 0; l < EvoLanes::kLanes; ++l)
                {
                    maxLane = std::max(maxLane, std::fabs(in.fx->lane_[l] - prevLane[l]));
                    prevLane[l] = in.fx->lane_[l];
                }
                idle = idle && in.glideIdle();
            }
        }
        // 1 bar = 4 beats; per 128-sample tick at 174 BPM: 128 * 174 / 60 / 44100 / 4 segments
        const double maxExpect = 128.0 * 174.0 / 60.0 / SR / 4.0, minExpect = 128.0 * 60.0 / 60.0 / SR / 4.0;
        check(idle, "tempo 120 -> 90 -> 174 -> 60 -> 140 while playing: no glide triggered (continuous)");
        check(maxStep <= maxExpect * 1.0001 && minStep >= minExpect * 0.9999,
              "per-tick evolution step within the tempo range (%.3e .. %.3e)", minStep, maxStep);
        check(maxLane < 0.024f, "lanes move smoothly (max %.4f per tick < 0.024)", (double)maxLane);
    }

    // ---- 4. stop: keeps running at the synced rate from where it is; play from bar 1: glide -----
    {
        Inst in;
        in.playing = true; in.bpm = 90.0;
        in.set(NebulaFX::kEvoSync, 1); in.set(NebulaFX::kEvoDiv, 2);   // 2 bars
        in.render(10.0);
        const double tStop = in.fx->evo_.t;
        in.playing = false;
        in.render(10.0);
        const double rate = (in.fx->evo_.t - tStop) / 10.0, expect = 90.0 / 60.0 / 8.0;   // segments / s
        check(std::fabs(rate / expect - 1.0) < 0.002, "stopped: runs on at the synced rate (%.5f vs %.5f seg/s)", rate, expect);
        check(in.glideIdle(), "stopped: no jump at the stop");
        in.playing = true; in.ppq = 0.0;
        in.block(128, nullptr, false);
        check(!in.glideIdle(), "play from bar 1 (locate): the evolution glides back to the song position");
        check(std::fabs(in.fx->evo_.t) < 1.0e-3, "play from bar 1: evolution time = song position (%.2e)", in.fx->evo_.t);
        // no transport at all (tempo unknown): 120 BPM fallback
        g_transport = false;
        const double t0 = in.fx->evo_.t;
        in.render(8.0);
        g_transport = true;
        const double r2 = (in.fx->evo_.t - t0) / 8.0, e2 = 120.0 / 60.0 / 8.0;
        check(std::fabs(r2 / e2 - 1.0) < 0.002, "no transport: 120 BPM fallback (%.5f vs %.5f seg/s)", r2, e2);
    }

    // ---- 5. Orbit keeps priority: wraps the synced segments into Orbit Len --------------------
    {
        Inst in;
        in.playing = true;
        in.set(NebulaFX::kEvoSync, 1); in.set(NebulaFX::kEvoDiv, 1);     // 1 bar
        in.set(NebulaFX::kOrbit, 1); in.set(NebulaFX::kOrbitLen, 1);     // 8 bars
        in.render(20.0);   // 10 bars at 120 BPM
        const double expect = std::fmod(in.ppq - 0.0, 32.0) / 32.0 * 8.0;   // last tick close to ppq
        check(in.fx->orbitActive_ && in.fx->orbitK_ == 8, "Orbit on: K = Orbit Len / Evo Div = 8 (%d)", in.fx->orbitK_);
        check(std::fabs(in.fx->evo_.t - expect) < 0.01, "Orbit on: evolution wraps every 8 bars (t %.4f vs %.4f)", in.fx->evo_.t, expect);
    }

    // ---- 6. Sync Off ignores Evo Div and the transport ---------------------------------------
    {
        std::vector<float> a, b;
        { rng = 5; Inst in; in.playing = true; in.set(NebulaFX::kEvoSpeed, 80); in.render(10.0, &a, true); }
        { rng = 5; Inst in; in.playing = true; in.set(NebulaFX::kEvoSpeed, 80); in.set(NebulaFX::kEvoDiv, 0); in.render(10.0, &b, true); }
        check(a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * 4) == 0, "Sync Off: Evo Div changes nothing (bit-identical)");
        std::vector<float> c;
        { rng = 5; Inst in; in.set(NebulaFX::kEvoSpeed, 80); in.set(NebulaFX::kEvoSync, 1); in.render(10.0, &c, true); }
        check(std::memcmp(a.data(), c.data(), a.size() * 4) != 0, "Sync On changes the evolution");
    }

    // ---- 7. state, programs ---------------------------------------------------------------
    {
        Inst in;
        in.set(NebulaFX::kEvoSync, 1); in.set(NebulaFX::kEvoDiv, 2);
        in.render(1.0);
        std::vector<uint8_t> c = in.chunk();
        Inst b; b.load(c); b.render(0.1);
        check(b.fx->getBool(NebulaFX::kEvoSync) && b.fx->getInt(NebulaFX::kEvoDiv) == 2, "project round trip keeps Evo Sync On / 2 bars");
        // A 1.1 project (extra state schema 1, no Evo Sync ids) into an instance that has Sync On.
        std::vector<uint8_t> old;
        { Inst o; o.render(0.1); old = o.chunk(); }
        // strip the two new ids from the framework chunk and mark the extra state schema 1
        // (format: "MPCP" u32 version u32 n, then n x {u8 len, id, f32 plain[, f32 norm]}, u32 extra len, extra)
        {
            size_t p = 4; auto u32 = [&](size_t at) { uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= (uint32_t)old[at + i] << (8 * i); return v; };
            const uint32_t ver = u32(p); p += 4; const uint32_t n = u32(p); const size_t nPos = p; p += 4;
            std::vector<uint8_t> out(old.begin(), old.begin() + (long)p);
            uint32_t kept = 0;
            for (uint32_t k = 0; k < n; ++k)
            {
                const size_t start = p; const uint8_t len = old[p];
                const std::string id((const char*)&old[p + 1], len);
                p += 1 + len + 4 + (ver >= 2 ? 4 : 0);
                if (id == "evosync" || id == "evodiv") continue;
                out.insert(out.end(), old.begin() + (long)start, old.begin() + (long)p); ++kept;
            }
            for (int i = 0; i < 4; ++i) out[nPos + i] = (uint8_t)(kept >> (8 * i));
            out.insert(out.end(), old.begin() + (long)p, old.end());
            const size_t ex = nfxAt(out);
            check(out[ex] == 'N' && out[ex + 3] >= 2, "extra state is NFX schema >= 2 (1.2; 1.3: 3)");
            out[ex + 3] = 1;
            Inst t; t.set(NebulaFX::kEvoSync, 1); t.set(NebulaFX::kEvoDiv, 0);
            t.load(out); t.render(0.1);
            check(!t.fx->getBool(NebulaFX::kEvoSync) && t.fx->getInt(NebulaFX::kEvoDiv) == 5,
                  "1.1 project (schema 1) loads Evo Sync Off / Div default (%d removed ids)", (int)(n - kept));
        }
        Inst p; p.set(NebulaFX::kEvoSync, 1); p.set(NebulaFX::kEvoDiv, 4);
        p.e->dispatcher(p.e, effSetProgram, 0, 5, nullptr, 0);
        p.render(0.1);
        check(p.fx->getBool(NebulaFX::kEvoSync) && p.fx->getInt(NebulaFX::kEvoDiv) == 4, "program change keeps Evo Sync / Div (like Quality)");
    }

    printf("RESULT %s\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
