// 1.13 tempo-sync harness: LFO1..4 Sync / Div and Orbit Sync / Div.
// Compiles Nebula.cpp into this program (private members opened for inspection) and drives it
// through the VST2 ABI with a host that reports a transport (tempo, song position, playing).
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/synctest.cpp
// Run:   synctest.exe            (no DLL argument: the plugin is built in)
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
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

struct Inst
{
    AEffect* e;
    Nebula* n;
    int bs;
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    explicit Inst(int blockSize = 128) : bs(blockSize)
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
    void midi(unsigned char s, unsigned char d1, unsigned char d2)
    {
        VstMidiEvent m = {}; m.type = kVstMidiType; m.byteSize = sizeof m;
        m.midiData[0] = (char)s; m.midiData[1] = (char)d1; m.midiData[2] = (char)d2;
        struct { VstInt32 n; VstIntPtr r; VstEvent* ev[2]; } evs = {1, 0, {(VstEvent*)&m, nullptr}};
        e->dispatcher(e, effProcessEvents, 0, 0, &evs, 0);
    }
    void chord() { midi(0x90, 48, 100); midi(0x90, 55, 100); midi(0x90, 64, 100); }
    // One block of n frames; the song position advances by the current tempo (accumulated).
    void block(int nf, std::vector<float>* L = nullptr, std::vector<float>* R = nullptr)
    {
        float l[512], r[512]; float* out[2] = {l, r}; float* in[2] = {nullptr, nullptr};
        std::memset(&g_ti, 0, sizeof g_ti);
        g_ti.sampleRate = SR; g_ti.tempo = bpm; g_ti.ppqPos = ppq;
        g_ti.timeSigNumerator = 4; g_ti.timeSigDenominator = 4;
        g_ti.flags = kVstTempoValid | kVstPpqPosValid | kVstTimeSigValid | (playing ? kVstTransportPlaying : 0);
        std::memset(l, 0, sizeof l); std::memset(r, 0, sizeof r);
        e->processReplacing(e, in, out, nf);
        if (L) L->insert(L->end(), l, l + nf);
        if (R) R->insert(R->end(), r, r + nf);
        if (playing) ppq += (double)nf * bpm / 60.0 / SR;
    }
    void render(int64_t frames, std::vector<float>* L = nullptr, std::vector<float>* R = nullptr)
    {
        for (int64_t done = 0; done < frames; )
        {
            const int k = (int)std::min<int64_t>(bs, frames - done);
            block(k, L, R);
            done += k;
        }
    }
    void set(int i, float plain) { n->set(i, plain); }
    std::vector<unsigned char> chunk()
    {
        void* p = nullptr;
        const VstIntPtr c = e->dispatcher(e, effGetChunk, 0, 0, &p, 0);
        return std::vector<unsigned char>((unsigned char*)p, (unsigned char*)p + c);
    }
    void load(std::vector<unsigned char>& c) { e->dispatcher(e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0); }
    void prog(int p) { e->dispatcher(e, effSetProgram, 0, p, nullptr, 0); }
};

static int P(Inst& in, const char* name)
{
    for (int i = 0; i < in.e->numParams; ++i)
    {
        char buf[256] = {};
        in.e->dispatcher(in.e, effGetParamName, i, 0, buf, 0);
        if (!std::strcmp(buf, name)) return i;
    }
    printf("parameter %s not found\n", name);
    std::exit(2);
}

static const int kChunkS = 32;

int main()
{
    // ---- layout and defaults --------------------------------------------------------
    {
        Inst in;
        const int s1 = P(in, "LFO1 Sync"), d1 = P(in, "LFO1 Div"), s4 = P(in, "LFO4 Sync"), d4 = P(in, "LFO4 Div");
        const int os = P(in, "Orbit Sync"), od = P(in, "Orbit Div");
        CHECK(s1 == 154 && d1 == 155 && s4 == 160 && d4 == 161 && os == 162 && od == 163 && in.e->numParams >= 164,
              "sync params appended at 154-163 after Out R (153; 1.14: more may follow)");
        bool def = true;
        for (int k = 0; k < 4; ++k)
            def = def && in.n->get(s1 + 2 * k) == 0.0f && in.n->getInt(d1 + 2 * k) == Nebula::kLfoDivDef;
        def = def && in.n->get(os) == 0.0f && in.n->getInt(od) == Nebula::kOrbDivDef;
        CHECK(def, "defaults: every Sync Off, LFO Div 1/1, Orbit Div 4 bars");
        char b[256] = {};
        in.e->dispatcher(in.e, effGetParamDisplay, d1, 0, b, 0);
        std::string t1 = b;
        in.set(d1, 2.0f); in.e->dispatcher(in.e, effGetParamDisplay, d1, 0, b, 0);
        std::string t2 = b;
        in.set(od, 7.0f); in.e->dispatcher(in.e, effGetParamDisplay, od, 0, b, 0);
        printf("      value texts: LFO1 Div %s / %s, Orbit Div %s\n", t1.c_str(), t2.c_str(), b);
        CHECK(t1 == "1/1" && t2 == "1/8" && std::string(b) == "16 bars", "Div value texts");
    }

    const int iS1 = 154, iD1 = 155, iOS = 162, iOD = 163;

    // ---- period: playing (locked to the song position) and stopped (free at the tempo) -----------
    {
        const double bpms[3] = {90.0, 120.0, 174.0};
        const int divs[4] = {0, 1, 5, 12};   // 1/16, 1/8T, 1/4, 4/1
        bool okPlay = true, okStop = true;
        double worstPlay = 0.0, worstStop = 0.0;
        for (double bpm : bpms)
            for (int d : divs)
                for (int play = 0; play < 2; ++play)
                {
                    Inst in; in.bpm = bpm; in.playing = play != 0;
                    for (int k = 0; k < 4; ++k) { in.set(iS1 + 2 * k, 1.0f); in.set(iD1 + 2 * k, (float)d); }
                    in.render(44100);                                // 1 s: settle, reference point
                    const double c0 = in.n->mod_.state().lfo[0];
                    const uint64_t t0 = (in.n->clock_ - 1) / kChunkS * kChunkS;   // last tick
                    in.render((int64_t)(60.0 * SR));
                    const double c1 = in.n->mod_.state().lfo[0];
                    const uint64_t t1 = (in.n->clock_ - 1) / kChunkS * kChunkS;
                    const double period = ModulationEngine::kLfoDivBeats[d] * 60.0 / bpm * SR;   // samples
                    const double measured = (double)(t1 - t0) / (c1 - c0);
                    const double driftSmp = std::fabs(measured - period) * (c1 - c0);  // accumulated error
                    double absErr = 0.0;
                    if (play)   // locked: the phase is the song position over the division
                        absErr = std::fabs(c1 - (double)t1 * bpm / 60.0 / SR / ModulationEngine::kLfoDivBeats[d]) * period;
                    const double err = std::max(driftSmp, absErr);
                    if (play) { worstPlay = std::max(worstPlay, err); okPlay = okPlay && err < 1.0; }
                    else { worstStop = std::max(worstStop, err); okStop = okStop && err < 1.0; }
                    // all four LFOs run the same division
                    if (in.n->mod_.state().lfo[3] != in.n->mod_.state().lfo[0]) okPlay = false;
                }
        printf("      worst period error over 60 s: playing %.2e smp, stopped %.2e smp\n", worstPlay, worstStop);
        CHECK(okPlay, "playing at 90/120/174 BPM: LFO period = division within 1 sample over 60 s, phase = song position");
        CHECK(okStop, "stopped at 90/120/174 BPM: LFO runs on at the synced rate (within 1 sample over 60 s)");
    }

    // ---- block size: 128 / 37 / 512 give the same phase and the same sound --------------------
    {
        std::vector<float> L[3];
        double ph[3] = {};
        const int sizes[3] = {128, 37, 512};
        for (int k = 0; k < 3; ++k)
        {
            Inst in(sizes[k]); in.playing = true; in.bpm = 120.0;
            in.set(iS1, 1.0f); in.set(iD1, 5.0f);                         // LFO1 1/4
            in.set(iS1 + 2, 1.0f); in.set(iD1 + 2, 1.0f);                 // LFO2 1/8T
            in.set(Nebula::kLfo1Shape, 3.0f);                             // Square
            in.set(Nebula::kM1Src, 1.0f); in.set(Nebula::kM1Dst, 6.0f); in.set(Nebula::kM1Amt, 100.0f);   // LFO1 -> Pan
            in.set(Nebula::kM2Src, 2.0f); in.set(Nebula::kM2Dst, 3.0f); in.set(Nebula::kM2Amt, 60.0f);    // LFO2 -> Cutoff
            in.chord();
            in.render(44100 * 20, &L[k]);
            ph[k] = in.n->mod_.state().lfo[0];
        }
        double md = 0.0;
        for (int k = 1; k < 3; ++k)
            for (size_t i = 0; i < L[0].size(); ++i) md = std::max(md, (double)std::fabs(L[0][i] - L[k][i]));
        const bool same = L[0] == L[1] && L[0] == L[2];
        printf("      20 s, LFO1 Square 1/4 -> Pan, LFO2 1/8T -> Cutoff: %s, max diff %.2e; phase %.12f %.12f %.12f\n",
               same ? "bit-identical" : "not bit-identical", md, ph[0], ph[1], ph[2]);
        CHECK(std::fabs(ph[0] - ph[1]) < 1e-9 && std::fabs(ph[0] - ph[2]) < 1e-9, "LFO phase identical for blocks 128 / 37 / 512");
        CHECK(md < 1e-4, "output for blocks 128 / 37 / 512 identical (max diff < 1e-4)");
    }

    // ---- tempo change while playing: no discontinuity ---------------------------------------
    {
        auto run = [&](double from, double to, double& stepAt, double& stepElse, bool& glided, float& audioAt, float& audioElse) {
            Inst in(kChunkS); in.playing = true; in.bpm = from;          // one tick per block
            in.set(iS1, 1.0f); in.set(iD1, 5.0f);                         // LFO1 Sine 1/4
            in.set(Nebula::kM1Src, 1.0f); in.set(Nebula::kM1Dst, 6.0f); in.set(Nebula::kM1Amt, 100.0f);
            in.chord();
            std::vector<float> L;
            in.render(44100 * 3, &L);
            stepAt = stepElse = 0.0; glided = false;
            float prev = mpc::dsp::fastSin01((float)(in.n->mod_.state().lfo[0] - std::floor(in.n->mod_.state().lfo[0])));
            const size_t change = (size_t)44100 * 6;
            for (int b = 0; b < 44100 * 6 / kChunkS; ++b)
            {
                if ((size_t)b * kChunkS + 44100 * 3 >= change && in.bpm != to) in.bpm = to;
                in.block(kChunkS, &L);
                const double c = in.n->mod_.state().lfo[0];
                const float v = mpc::dsp::fastSin01((float)(c - std::floor(c)));
                const double d = std::fabs(v - prev); prev = v;
                const double tS = (double)b * kChunkS + 44100 * 3;
                if (std::fabs(tS - (double)change) < 64) stepAt = std::max(stepAt, d);
                else stepElse = std::max(stepElse, d);   // steady steps at both tempos
                for (float o : in.n->mod_.modOff_) if (o != 0.0f) glided = true;
            }
            audioAt = audioElse = 0.0f;
            for (size_t i = 1; i < L.size(); ++i)
            {
                const float d = std::fabs(L[i] - L[i - 1]);
                if (i + 256 > change && i < change + 256) audioAt = std::max(audioAt, d);
                else if (i > (size_t)44100 * 4) audioElse = std::max(audioElse, d);
            }
        };
        const double pairs[3][2] = {{120.0, 128.0}, {90.0, 174.0}, {174.0, 90.0}};
        bool ok = true;
        for (auto& p : pairs)
        {
            double a, e; bool g; float aa, ae;
            run(p[0], p[1], a, e, g, aa, ae);
            printf("      %g -> %g BPM: LFO step at change %.4f (elsewhere max %.4f), glide %s, audio step %.4f (elsewhere %.4f)\n",
                   p[0], p[1], a, e, g ? "yes" : "no", aa, ae);
            ok = ok && a <= 1.05 * e + 1e-4 && !g && aa <= 1.5f * ae + 1e-4f;
        }
        CHECK(ok, "tempo change while playing: LFO continuous (step <= steady max), no glide, no click");
    }

    // ---- start / locate / stop ---------------------------------------------------------------
    {
        Inst in(kChunkS); in.playing = false; in.bpm = 120.0;
        in.set(iS1, 1.0f); in.set(iD1, 5.0f);
        in.set(Nebula::kM1Src, 1.0f); in.set(Nebula::kM1Dst, 6.0f); in.set(Nebula::kM1Amt, 100.0f);
        in.chord();
        in.render(88192);                                                // a multiple of 32: ticks at block starts
        const double inc = in.n->mod_.modInc_[0];
        // stop -> play at song position 7.3 beats: phase jumps to the song, destinations glide
        in.ppq = 7.3; in.playing = true;
        float pan0 = in.n->mod_.frame().cur[Move::kPan];
        in.block(kChunkS);
        const double expect = 7.3 / 1.0;                                 // LFO1 1/4 = 1 beat
        const bool locked = std::fabs(in.n->mod_.state().lfo[0] - expect) < 1e-9;
        const float panStep = std::fabs(in.n->mod_.frame().cur[Move::kPan] - pan0);
        bool glide = false; for (float o : in.n->mod_.modOff_) if (o != 0.0f) glide = true;
        printf("      start at ppq 7.3: phase %.6f (expected %.6f), Pan step %.4f, glide %s\n",
               in.n->mod_.state().lfo[0], expect, panStep, glide ? "yes" : "no");
        CHECK(locked && glide && panStep < 0.05f, "transport start: phase locks to the song position, the jump glides");
        // locate back to 0 while playing
        in.render(44096);
        in.ppq = 0.0; pan0 = in.n->mod_.frame().cur[Move::kPan];
        in.block(kChunkS);
        CHECK(std::fabs(in.n->mod_.state().lfo[0]) < 1e-12 && std::fabs(in.n->mod_.frame().cur[Move::kPan] - pan0) < 0.05f,
              "locate while playing: phase follows, no jump in the output");
        // stop: keeps running from the current phase at the synced rate, no jump
        in.render(44100);
        in.playing = false;
        const double before = in.n->mod_.state().lfo[0];
        in.block(kChunkS);
        const double after = in.n->mod_.state().lfo[0];
        in.render(44100 * 10);
        const double ten = in.n->mod_.state().lfo[0];
        printf("      stop: phase step %.6f (inc %.6f), 10 s later +%.4f cycles (expected 20)\n", after - before, inc, ten - after);
        CHECK(std::fabs((after - before) - inc) < 1e-9 && std::fabs((ten - after) - 20.0) < 0.01,
              "transport stop: LFO keeps running from where it is at the synced rate");
        // no host transport at all: 120 BPM fallback
        g_transport = false;
        Inst nt; nt.set(iS1, 1.0f); nt.set(iD1, 5.0f);
        nt.render(44100);
        const double c0 = nt.n->mod_.state().lfo[0];
        nt.render(44100 * 10);
        g_transport = true;
        CHECK(std::fabs(nt.n->mod_.state().lfo[0] - c0 - 20.0) < 0.01, "no transport from the host: synced LFO runs at 120 BPM");
    }

    // ---- Orbit Sync ---------------------------------------------------------------------------
    {
        Inst in; in.bpm = 90.0; in.playing = false;
        in.set(iOS, 1.0f); in.set(iOD, 3.0f);                          // 4 bars
        in.render(44100);
        const double t0 = in.n->mod_.frame().evo.t;
        in.render((int64_t)(SR * 64.0));
        const double seg = 4.0 * 4.0 * 60.0 / 90.0 * SR;               // samples per segment
        const double got = (in.n->mod_.frame().evo.t - t0) * seg;                   // samples advanced
        printf("      Orbit Sync 4 bars at 90 BPM, stopped: %.3f segments in 64 s (expected %.3f)\n",
               in.n->mod_.frame().evo.t - t0, SR * 64.0 / seg);
        CHECK(std::fabs(got - SR * 64.0) < 32.0 + 1.0, "Orbit Sync stopped: one evolution segment per Orbit Div bars of the tempo");
        Inst o; o.bpm = 120.0; o.playing = true;
        o.set(Nebula::kOrbit, 1.0f);                                    // Orbit Len 16 bars (default)
        o.set(iOS, 1.0f); o.set(iOD, 3.0f);
        o.render(44100 * 8);                                            // 4 bars at 120 BPM
        printf("      Orbit on + Sync 4 bars, Len 16: K = %d segments, t after 4 bars = %.4f\n", o.n->mod_.evo_.orbitK_, o.n->mod_.frame().evo.t);
        CHECK(o.n->mod_.evo_.orbitK_ == 4 && std::fabs(o.n->mod_.frame().evo.t - 1.0) < 2e-3, "Orbit on + Orbit Sync: a segment is exactly Orbit Div bars of the song");
        Inst f; f.bpm = 120.0;
        f.render(44100);
        const int k0 = f.n->mod_.evo_.orbitK_; const double st0 = f.n->mod_.evo_.evoStep_;
        f.set(iOD, 7.0f); f.render(128);
        CHECK(f.n->mod_.evo_.evoStep_ == st0 && f.n->mod_.evo_.orbitK_ == k0, "Orbit Div alone (Sync Off) changes nothing");
    }

    // ---- sound hash, programs, older projects -------------------------------------------------
    {
        Inst in; in.render(128);
        const uint32_t h0 = in.n->soundHash();
        in.set(iD1, 3.0f); in.set(iOD, 6.0f);
        const uint32_t h1 = in.n->soundHash();
        in.set(iS1, 1.0f);
        const uint32_t h2 = in.n->soundHash();
        CHECK(h0 == h1 && h1 != h2, "sound hash: a Div counts only while its Sync is on (old captures stay Exact)");

        in.set(iOS, 1.0f);
        in.prog(5); in.render(128);
        bool off = true;
        for (int i = iS1; i <= iOD; ++i) off = off && in.n->get(i) == in.n->param(i).def;
        CHECK(off, "program change: every Sync Off, Div at default (programs are free-running)");

        // A project saved with Sync on reloads with Sync on; the same project marked schema 12 loads Sync Off.
        Inst a; a.set(iS1, 1.0f); a.set(iD1, 8.0f); a.set(iOS, 1.0f); a.render(128);
        std::vector<unsigned char> c = a.chunk();
        Inst b; b.load(c); b.render(128);
        CHECK(b.n->get(iS1) == 1.0f && b.n->getInt(iD1) == 8 && b.n->get(iOS) == 1.0f, "project reload keeps Sync / Div");
        size_t at = 0; bool found = false;
        for (size_t i = 0; i + 8 <= c.size(); ++i)
            if (!std::memcmp(&c[i], "NEBX", 4)) { at = i + 4; found = true; }
        const uint32_t ver = found ? (uint32_t)c[at] | ((uint32_t)c[at + 1] << 8) : 0;
        CHECK(found && ver >= 13, "extra state schema >= 13");
        if (found) { c[at] = 12; c[at + 1] = 0; }
        Inst o; o.set(iS1, 1.0f); o.set(iOS, 1.0f); o.load(c); o.render(128);
        bool legacy = true;
        for (int i = iS1; i <= iOD; ++i) legacy = legacy && o.n->get(i) == o.n->param(i).def;
        CHECK(legacy, "schema-12 project loads Sync Off (Div at default)");
    }

    printf(fails ? "\nsynctest: %d FAIL\n" : "\nsynctest: all PASS\n", fails);
    return fails ? 1 : 0;
}
