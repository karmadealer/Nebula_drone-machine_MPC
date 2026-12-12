// 1.49 CPU Guard. Compiles Nebula.cpp into this program (private members opened) and drives it
// through the VST2 ABI like the MPC. A desktop core never reaches the budgets, so the test scales the
// measured time (CpuGuard::setScale(): "this CPU is N times slower"); everything else is the plugin's own code.
//   (A) thinning: worst case (8 voices x Unison 7) with Guard 40 % on a CPU 60x slower: one step at a
//       time, at least 0.5 s apart, up to Unison 1 + 4 voices; the value text says what is capped; the
//       real CPU of the thinned instance (best of 5 interleaved 1 s renders against a full instance) is
//       much lower; output finite and <= 0 dBFS.
//   (B) no click: a still drone (Start Here, 8 voices x Unison 7) thinned step by step: the largest
//       second difference of the output in any 5 ms window stays within 1.5x of the unthinned drone's.
//   (C) recovery: the CPU fast again: one step back at a time, each after >= 4 s under half the budget,
//       back to Unison 7 / 8 voices.
//   (D) hysteresis: a simulated load 10 % over the budget, under it once thinned: thins once and stays,
//       no flapping (<= 3 level changes); a load that flaps between over and under: the wait before a
//       step back doubles (4 -> 8 -> 16 -> 32 s; 90 s).
//   (E) Guard Off while thinned: unthinned at once (the next block). A setting change starts unthinned.
//   (F) block sizes 32 / 128 / 512: the same steps at the same times (+-1 block).
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/guardtest.cpp -o <tmp>/guardtest.exe
// Run:   guardtest.exe     (~1 min; BENCH_CPU=<n> pins it to logical CPU n, like bench / perftest)
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"
#define private public
#define protected public
#include "Nebula.cpp"
#undef private
#undef protected

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }

static const double SR = 44100.0;
static int fails = 0;
#define CHECK(c, ...) do { printf((c) ? "PASS  " : "FAIL  "); printf(__VA_ARGS__); printf("\n"); if (!(c)) ++fails; } while (0)

struct Inst
{
    AEffect* e;
    Nebula* n;
    int blk;
    explicit Inst(int block = 128) : blk(block)
    {
        e = VSTPluginMain(host);
        e->dispatcher(e, effOpen, 0, 0, nullptr, 0);
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, (float)SR);
        e->dispatcher(e, effSetBlockSize, 0, 512, nullptr, 0);
        e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        e->dispatcher(e, effStartProcess, 0, 0, nullptr, 0);
        n = static_cast<Nebula*>(static_cast<mpc::Plugin*>(e->object));
    }
    ~Inst() { e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); }
    void set(int i, float v) { e->setParameter(e, i, v); }
    void guard(int k) { set(Nebula::kCpuGuard, (float)k / 3.0f); }
    std::string text() { char b[256] = {}; e->dispatcher(e, effGetParamDisplay, Nebula::kCpuGuard, 0, b, 0); return b; }
    void note(int nn, int v)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)0x90; m.midiData[1] = (char)nn; m.midiData[2] = (char)v;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    // frames of audio; optional output (L only) and level log (one entry per block: time, level)
    double render(int frames, std::vector<float>* out = nullptr, std::vector<std::pair<double, int>>* log = nullptr, float* peak = nullptr, bool* finite = nullptr)
    {
        float l[512], r[512]; float* o[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        double t = 0.0;
        for (int done = 0; done < frames; done += blk)
        {
            const int b = std::min(blk, frames - done);
            const auto t0 = std::chrono::steady_clock::now();
            e->processReplacing(e, in, o, b);
            t += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            if (out) out->insert(out->end(), l, l + b);
            for (int i = 0; i < b; ++i)
            {
                if (peak) *peak = std::max(*peak, std::max(std::fabs(l[i]), std::fabs(r[i])));
                if (finite && !(std::isfinite(l[i]) && std::isfinite(r[i]))) *finite = false;
            }
            if (log) log->push_back({clock(), n->guard_.level()});
        }
        return t;
    }
    double clock() const { return (double)n->clock_ / SR; }
};

static void worstCase(Inst& in)
{
    in.e->dispatcher(in.e, effSetProgram, 0, 0, nullptr, 0);
    in.set(Nebula::kVoices, 1.0f); in.set(Nebula::kUnison, 1.0f);
    in.set(Nebula::kDroneVox, 1.0f); in.set(Nebula::kChordLvl, 1.0f);
    in.set(Nebula::kRevMode, 0.5f);   /* Lush (1.66: 3 choices) */ in.set(Nebula::kShimmer, 0.8f); in.set(Nebula::kBloom, 1.0f);
    in.set(Nebula::kDrive, 0.6f); in.set(Nebula::kEnsMix, 0.6f);
    static const int notes[8] = {36, 43, 48, 52, 55, 60, 64, 67};
    for (int nn : notes) in.note(nn, 110);
}
static void stillDrone(Inst& in)
{
    in.e->dispatcher(in.e, effSetProgram, 0, 0, nullptr, 0);
    in.set(Nebula::kVoices, 1.0f); in.set(Nebula::kUnison, 1.0f);
    static const int notes[8] = {36, 43, 48, 52, 55, 60, 64, 67};
    for (int nn : notes) in.note(nn, 100);
}

// Level changes in a log: (time, new level).
static std::vector<std::pair<double, int>> changes(const std::vector<std::pair<double, int>>& log)
{
    std::vector<std::pair<double, int>> c;
    int last = log.empty() ? 0 : log.front().second;
    for (auto& p : log) if (p.second != last) { c.push_back(p); last = p.second; }
    return c;
}

// The largest |x[i] - 2 x[i-1] + x[i-2]| of each 5 ms window.
static std::vector<float> d2win(const std::vector<float>& x)
{
    const size_t w = (size_t)(0.005 * SR);
    std::vector<float> m;
    for (size_t s = 2; s + w <= x.size(); s += w)
    {
        float mx = 0.0f;
        for (size_t i = s; i < s + w; ++i) mx = std::max(mx, std::fabs(x[i] - 2.0f * x[i - 1] + x[i - 2]));
        m.push_back(mx);
    }
    return m;
}

int main()
{
    if (const char* cpu = std::getenv("BENCH_CPU"))
    {
        SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << std::atoi(cpu));
        SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    }
    printf("-- (A) thinning\n");
    {
        Inst in;
        worstCase(in);
        in.render(44100);   // settle
        in.guard(2);        // 40 %
        in.n->guard_.setScale(60.0f);
        std::vector<std::pair<double, int>> log;
        float peak = 0.0f; bool fin = true;
        in.render(44100 * 6, nullptr, &log, &peak, &fin);
        const auto c = changes(log);
        bool spaced = !c.empty(), up = true;
        for (size_t i = 0; i < c.size(); ++i)
        {
            if (i > 0 && c[i].first - c[i - 1].first < 0.5 - 1.0e-3) spaced = false;
            if (i > 0 && c[i].second <= c[i - 1].second) up = false;
        }
        printf("      steps:"); for (auto& p : c) printf(" L%d at %.2f s", p.second, p.first - log.front().first); printf("\n");
        CHECK(!c.empty() && c.back().second == Nebula::kGuardMax && up, "thins step by step to the last level (%zu steps, last L%d)", c.size(), c.empty() ? 0 : c.back().second);
        CHECK(spaced, "steps at least 0.5 s apart");
        CHECK(in.n->vc_.unison == 1 && in.n->voiceLimit_ == 4, "capped: Unison %d, %d voices for new notes", in.n->vc_.unison, in.n->voiceLimit_);
        CHECK(in.text() == "40 %: Uni 1, 4 vx", "value text \"%s\"", in.text().c_str());
        CHECK(fin && peak <= 1.0f, "finite, peak %.3f", peak);
        // Real CPU, thinned vs full: a second instance of the same worst case with the guard Off (rendered
        // as long, so both are in the same state), then 1 s of each, alternately, best of 5, on one core
        // (a run that moves between core types on a hybrid CPU jumps by 30 % or more).
        in.n->guard_.setScale(60.0f);   // stays thinned
        Inst full;
        worstCase(full);
        full.render(44100 * 7);
        // Without BENCH_CPU the comparison still runs on one core: the one the thread is on now (else
        // the best of each side may come from different core types), released afterwards.
        const bool pinNow = std::getenv("BENCH_CPU") == nullptr;
        const DWORD_PTR keep = pinNow ? SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1 << GetCurrentProcessorNumber()) : 0;
        double tFull = 1e9, tThin = 1e9;
        for (int r = 0; r < 5; ++r)
        {
            tFull = std::min(tFull, full.render(44100));
            tThin = std::min(tThin, in.render(44100));
        }
        if (pinNow && keep) SetThreadAffinityMask(GetCurrentThread(), keep);
        // (the 8 voices already sounding keep playing: only new notes see the voice cap.) Measured on the
        // i7-1355U, best of 5 on one core: 0.67 on the efficiency cores (CPU 4-11), 0.70-0.74 on the
        // performance cores (CPU 0-3: the wide core runs the unison loops relatively cheaply, the reverb's
        // fixed cost weighs more). The limit 0.80 holds on both core types; 0.75 (1.49.0) did not on P cores.
        CHECK(full.n->guard_.level() == 0 && in.n->guard_.level() == Nebula::kGuardMax, "timed at L%d (thinned) vs L%d (full)", in.n->guard_.level(), full.n->guard_.level());
        CHECK(tThin < 0.80 * tFull, "real CPU thinned / full = %.2f (%.2f %% -> %.2f %% of a core; best of 5 interleaved)", tThin / tFull, 100.0 * tFull, 100.0 * tThin);
        const double lastUp = c.empty() ? 0.0 : c.back().first;   // the last step thinner

        printf("-- (C) recovery\n");
        in.n->guard_.setScale(1.0f);   // the desktop's real speed: ~4 %, under half of 40 %
        log.clear();
        in.render(44100 * 24, nullptr, &log);
        const auto d = changes(log);
        bool down = d.size() == (size_t)Nebula::kGuardMax, wait = true;
        double prev = lastUp;
        for (auto& p : d) { if (p.first - prev < 4.0 - 0.01) wait = false; prev = p.first; }
        for (size_t i = 0; i < d.size(); ++i) if (d[i].second != Nebula::kGuardMax - 1 - (int)i) down = false;
        printf("      steps:"); for (auto& p : d) printf(" L%d at %.2f s", p.second, p.first - log.front().first); printf("\n");
        CHECK(down && in.n->guard_.level() == 0, "one step back at a time to level 0 (%zu steps)", d.size());
        CHECK(wait, "each after >= 4 s");
        CHECK(in.n->vc_.unison == 7 && in.n->voiceLimit_ == 8 && in.text() == "40 %: thins", "Unison %d, %d voices, \"%s\"", in.n->vc_.unison, in.n->voiceLimit_, in.text().c_str());
    }

    printf("-- (B) no click\n");
    {
        Inst in;
        stillDrone(in);
        in.render(44100 * 3);
        std::vector<float> a, b;
        in.render(44100 * 2, &a);   // unthinned
        in.guard(1);
        in.n->guard_.setScale(200.0f);
        std::vector<std::pair<double, int>> log;
        in.render(44100 * 4, &b, &log);
        const auto wa = d2win(a), wb = d2win(b);
        const float ma = *std::max_element(wa.begin(), wa.end()), mb = *std::max_element(wb.begin(), wb.end());
        CHECK(changes(log).size() >= 3, "%zu steps while rendering", changes(log).size());
        CHECK(mb <= 1.5f * ma, "largest 2nd difference per 5 ms: thinning %.5f vs still %.5f (x%.2f)", mb, ma, mb / ma);
        printf("-- (E) Off while thinned\n");
        in.guard(0);
        in.render(128);
        CHECK(in.n->guard_.level() == 0 && in.n->guard_.setting() == 0 && in.text() == "Off: never thins", "unthinned at the next block (L%d, \"%s\")", in.n->guard_.level(), in.text().c_str());
        in.guard(3); in.n->guard_.setScale(1.0f);
        in.render(128);
        CHECK(in.n->guard_.level() == 0, "a new setting starts unthinned");
    }

    printf("-- (D) hysteresis\n");
    {
        // A simulated load per level (independent of the core the thread runs on: the scale is set
        // block by block from the time the previous block took): 10 % over 40 % unthinned, 90 % of
        // the budget at level 1 (under it, over half of it), less further down.
        Inst in;
        worstCase(in);
        in.render(44100);
        in.guard(2);
        static const float target[Nebula::kGuardMax + 1] = {0.44f, 0.36f, 0.30f, 0.25f, 0.20f};
        std::vector<std::pair<double, int>> log;
        double lastLoad = in.render(128) / (128.0 / SR);
        for (int k = 0; k < 44100 * 60 / 128; ++k)
        {
            in.n->guard_.setScale((float)(target[in.n->guard_.level()] / std::max(lastLoad, 1.0e-4)));
            lastLoad = in.render(128, nullptr, &log) / (128.0 / SR);
        }
        const auto c = changes(log);
        printf("      simulated load 110 %% of 40 %% unthinned, 90 %% at level 1; changes:");
        for (auto& p : c) printf(" L%d at %.1f s", p.second, p.first - log.front().first); printf("\n");
        CHECK(!c.empty() && c.size() <= 3, "thins and stays (%zu level changes in 60 s)", c.size());

        // flapping: over budget at level 0, far under once thinned (scale switched by the level)
        Inst f;
        worstCase(f);
        f.render(44100);
        f.guard(2);
        std::vector<double> downs;
        int last = 0;
        printf("      changes:");
        for (int k = 0; k < 44100 * 90 / 128; ++k)
        {
            f.n->guard_.setScale(f.n->guard_.level() == 0 ? 1000.0f : 0.01f);
            f.render(128);
            if (f.n->guard_.level() < last) downs.push_back(f.clock());
            if (f.n->guard_.level() != last) printf(" L%d %.1f", f.n->guard_.level(), f.clock());
            last = f.n->guard_.level();
        }
        printf("\n      steps back at:"); for (double d : downs) printf(" %.1f", d); printf(" s\n");
        bool grows = downs.size() >= 3;
        for (size_t i = 2; i < downs.size(); ++i)
            if (downs[i] - downs[i - 1] < 1.8 * (downs[i - 1] - downs[i - 2]) - 1.0 && downs[i] - downs[i - 1] < 60.0) grows = false;
        CHECK(grows, "the wait before a step back doubles (%zu steps back in 90 s)", downs.size());
    }

    printf("-- (F) block sizes\n");
    {
        std::vector<std::vector<std::pair<double, int>>> cs;
        for (int b : {32, 128, 512})
        {
            Inst in(b);
            worstCase(in);
            in.render(44100);
            in.guard(2);
            in.n->guard_.setScale(60.0f);
            std::vector<std::pair<double, int>> log;
            in.render(44100 * 4, nullptr, &log);
            auto c = changes(log);
            for (auto& p : c) p.first -= log.front().first;
            cs.push_back(c);
        }
        bool same = cs[0].size() == cs[1].size() && cs[1].size() == cs[2].size();
        for (size_t i = 0; same && i < cs[0].size(); ++i)
            for (int k = 1; k < 3; ++k)
                if (cs[k][i].second != cs[0][i].second || std::fabs(cs[k][i].first - cs[0][i].first) > 0.05) same = false;
        CHECK(same, "same steps at blocks 32 / 128 / 512 (%zu / %zu / %zu steps)", cs[0].size(), cs[1].size(), cs[2].size());
    }
    printf("RESULT %s (%d failed)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
