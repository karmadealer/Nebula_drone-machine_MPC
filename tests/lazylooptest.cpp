// Nebula 1.51.1 harness: the looper's take buffer (64 s of int16 stereo, ~11.3 MB at 44.1 kHz) is
// allocated only by instances that use the looper, by the looper's worker thread, never in process().
//
// Usage: lazylooptest <nebula.dll> [<1.51.0 reference dll> | -]
// Build: zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/lazylooptest.cpp
//
// (1) Memory, Loop Off: a new instance does not commit the buffer, not after 10 s of a held chord nor
//     after a program change; with the reference DLL: each 1.51.0 instance costs >= 10 MB more.
// (2) First use (raw parameter write, as the MPC's screen: no harness wait): Loop On reads "Loading"
//     ("Load" in 1.51.1-1.52.0), then exactly one display update (1.52.1: the MPC re-reads it), the
//     blocks rendered meanwhile add nothing (the take waits) and none takes longer than 2 ms (the
//     11 MB allocation + fill would; it happens on the worker), the buffer is there within 250 ms
//     wall clock, commits ~11.3 MB, then Rec -> Play and the take plays after note-off.
// (3) No new buffer while recording / playing: 20 s of takes of takes, the process' committed memory
//     stays within the harness's own slack (its render vectors share the heap).
// (4) LOOP REC first (Loop Off): the press waits for the buffer, then records (Rec, then Stop).
// (5) Project reload with Loop On: the buffer is requested by the load (ready <= 250 ms without a
//     block rendered); a prepare() with Loop On (new sample rate) allocates at once (never "Loading").
// (6) Many instances: 16 with Loop Off commit no buffer; 16 with Loop On all get one, all record and
//     play; destroying them returns the memory (worker threads joined, no hang).
// (7) With the reference: a looper session (first take, play, LOOP REC, Rev, project reload, new take)
//     renders bit for bit as 1.51.0, blocks 128 and 37.
#include "nebharness.h"
#include <psapi.h>

static double privMB()
{
    PROCESS_MEMORY_COUNTERS_EX pm = {};
    K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pm, sizeof pm);
    return (double)pm.PrivateUsage / (1024.0 * 1024.0);
}

static void dry(Inst& a)
{
    a.prog(0);
    a.set(P("Osc1 Wave"), 0.0f); a.set(P("Osc1 Morph"), 0.0f); a.set(P("Osc2 Level"), 0.0f);
    a.set(P("Unison"), 0.0f); a.set(P("Sub Level"), 0.0f); a.set(P("Noise Level"), 0.0f);
    a.set(P("Drift"), 0.0f); a.set(P("Wow"), 0.0f); a.set(P("Evo Depth"), 0.0f); a.set(P("Ensemble"), 0.0f);
    a.set(P("Dly Mix"), 0.0f); a.set(P("Rev Mix"), 0.0f); a.set(P("Tape Drive"), 0.0f); a.set(P("LFO Depth"), 0.0f);
    a.set(P("Amp Attack"), 0.0f); a.set(P("Amp Release"), 0.0f); a.set(P("Hold Mode"), 0.0f); a.set(P("Cutoff"), 1.0f);
    a.set(P("Loop Bars"), 0.0f);   // 1 bar = 2 s at 120 BPM
}

static double rmsOf(const std::vector<float>& L, size_t a, size_t b)
{
    double e = 0; size_t n = 0;
    for (size_t i = a; i < b && i < L.size(); ++i) { e += (double)L[i] * L[i]; ++n; }
    return std::sqrt(e / (double)std::max<size_t>(1, n));
}

static void rawSet(Inst& a, int i, float v) { a.e->setParameter(a.e, i, v); }   // no harness wait

// Wall-clock wait until the Loop text is not "Loading" ("Load" in 1.51.1-1.52.0); ms, or -1 after 5 s.
static bool loading(Inst& a, int iOn) { const std::string t = a.textNow(iOn); return t == "Load" || t == "Loading"; }

static double waitReady(Inst& a, int iOn)
{
    const auto t0 = std::chrono::steady_clock::now();
    while (loading(a, iOn))
    {
        if (std::chrono::steady_clock::now() - t0 > std::chrono::seconds(5)) return -1.0;
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

int main(int argc, char** argv)
{
    loadDlls(argc, argv, "lazylooptest <nebula.dll> [<1.51.0 reference dll> | -]");
    const int iOn = P("Loop"), iRec = P("LOOP REC");
    const double bufMB = (double)((int)(64.0 * 44100.0) + 1) * 4.0 / (1024.0 * 1024.0);   // 10.8 MiB = 11.3 MB
    double refCost = -1.0;   // MiB of one 1.51.0 instance (section 1, with the reference DLL)

    // (1) Loop Off: no buffer.
    {
        Inst warm; warm.chord(); warm.run(44100);   // first-instance costs (tables, textures) out of the way
        const double m0 = privMB();
        Inst a; a.chord(); a.run(B);
        const double d = privMB() - m0;
        a.run(10 * 44100); a.prog(21); a.run(44100);
        const double g = privMB() - m0 - d;
        printf("      one instance, Loop Off: +%.2f MB (buffer %.2f MiB); 11 s of play + a program change: %+.2f MB\n", d, bufMB, g);
        CHECK(std::fabs(g) < bufMB * 0.5, "Loop Off: playing and a program change do not allocate the take buffer");
        CHECK(a.textNow(iOn) == "Off", "Loop Off reads Off");
        if (g_ref)
        {
            const double r0 = privMB();
            { Inst r(g_ref); r.chord(); r.run(44100);
              const double dr = privMB() - r0;
              printf("      1.51.0 instance: +%.2f MB\n", dr);
              refCost = dr;
              CHECK(dr - d > bufMB * 0.8, "Loop Off: an instance costs about one take buffer less than in 1.51.0"); }
        }
    }

    // (2) First use, as the MPC screen writes it (no harness wait).
    {
        Inst a; dry(a);
        a.chord(); a.run(44100);
        const double m0 = privMB();
        rawSet(a, iOn, 1.0f);
        const std::string t0 = a.textNow(iOn);
        CHECK(t0 == "Loading", "Loop On (first use): the status reads Loading until the buffer is there");
        const int upd0 = g_dispUpd;
        // Render while it is being made, timing every block.
        std::vector<float> L, R; double worst = 0.0; int blocks = 0;
        const auto w0 = std::chrono::steady_clock::now();
        while (loading(a, iOn) && std::chrono::steady_clock::now() - w0 < std::chrono::seconds(5))
        {
            const auto b0 = std::chrono::steady_clock::now();
            a.render(B, L, R);
            worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - b0).count());
            ++blocks;
            std::this_thread::sleep_for(std::chrono::microseconds(1000));   // roughly real time (128 frames = 2.9 ms)
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - w0).count();
        printf("      buffer ready after %.1f ms wall clock, %d blocks rendered meanwhile, slowest block %.3f ms\n", ms, blocks, worst);
        CHECK(!loading(a, iOn) && ms < 250.0, "the worker makes the buffer within 250 ms");
        CHECK(worst < 2.0, "no block takes longer than 2 ms while the buffer is made (it is not allocated in process())");
        const double d = privMB() - m0;
        printf("      committed by first use: +%.2f MB\n", d);
        CHECK(d > bufMB * 0.9 && d < bufMB * 1.2, "first use commits the take buffer (~11.3 MB)");
        // The take: Rec, then Play; after note-off the loop plays the sine.
        a.run(B);
        CHECK(g_dispUpd - upd0 == 1, "1.52.1: the screen that read Loading gets one display update when the buffer is there");
        CHECK(a.textNow(iOn) == "Rec", "then it records (Rec)");
        const int upd1 = g_dispUpd;
        a.run(2 * 44100 + 4410);
        CHECK(a.textNow(iOn) == "Play", "then it plays (Play)");
        a.chordOff(); a.run(22050);
        std::vector<float> L2, R2; a.render(44100, L2, R2);
        const double r = rmsOf(L2, 0, L2.size());
        printf("      after note-off: rms %.4f\n", r);
        CHECK(r > 0.01, "the take plays after note-off");
        CHECK(g_dispUpd == upd1, "no further display updates once the buffer is there");

        // (3) No allocation while recording / playing: committed memory does not move.
        const double p0 = privMB();
        rawSet(a, iRec, 1.0f); a.run(4 * 44100); rawSet(a, iRec, 0.0f); a.run(4 * 44100);
        a.chord(); rawSet(a, iRec, 1.0f); a.run(6 * 44100); a.chordOff(); a.run(6 * 44100);
        const double dp = privMB() - p0;
        printf("      20 s of takes of takes: %+.3f MB\n", dp);
        // (The harness's own render vectors come and go in the same heap: a few MB of slack.)
        CHECK(std::fabs(dp) < bufMB * 0.4, "recording / playing allocates no new take buffer (committed memory within the harness's slack)");
    }

    // (4) LOOP REC first, Loop Off: the press waits, then records and stops (Loop Off keeps the take).
    {
        Inst a; dry(a); a.chord(); a.run(B);
        rawSet(a, iRec, 1.0f);
        CHECK(a.textNow(iOn) == "Loading", "LOOP REC first (Loop Off): Loading");
        a.run(B);   // the press is seen; the buffer is not there yet
        CHECK(waitReady(a, iOn) >= 0.0, "the buffer comes");
        a.run(B);
        CHECK(a.textNow(iOn) == "Rec", "the waiting press records as soon as the buffer is there");
        a.run(2 * 44100 + 4410);
        CHECK(a.textNow(iOn) == "Off", "and stops with Loop Off (take kept)");
        a.chordOff(); a.run(22050);
        a.set(iOn, 1.0f); std::vector<float> L, R; a.render(44100, L, R);
        CHECK(rmsOf(L, 0, L.size()) > 0.01, "Loop On plays the take recorded after the wait");
    }

    // (5) Project reload with Loop On; prepare() with Loop On.
    {
        std::vector<unsigned char> c;
        { Inst a; dry(a); a.set(iOn, 1.0f); a.chord(); a.run(3 * 44100); c = a.chunk(); }
        const double m0 = privMB();
        Inst b; b.e->dispatcher(b.e, effSetChunk, 0, (VstIntPtr)c.size(), c.data(), 0);   // raw: no harness wait
        const double ms = waitReady(b, iOn);
        printf("      project with Loop On: buffer ready %.1f ms after the load (no block rendered)\n", ms);
        CHECK(ms >= 0.0 && ms < 250.0, "a project with Loop On requests the buffer at load");
        CHECK(privMB() - m0 > bufMB * 0.9, "and it is committed");
        b.run(B);
        CHECK(b.textNow(iOn) == "On", "the project keeps Loop On without a take and does not record by itself");
        rawSet(b, iRec, 1.0f); b.run(B);
        CHECK(b.textNow(iOn) == "Rec", "LOOP REC records at once (no Loading)");
        // A new sample rate: prepare() frees and, Loop On, allocates at once.
        b.e->dispatcher(b.e, effMainsChanged, 0, 0, nullptr, 0);
        b.e->dispatcher(b.e, effSetSampleRate, 0, 0, nullptr, 48000.0f);
        b.e->dispatcher(b.e, effMainsChanged, 0, 1, nullptr, 0);
        CHECK(!loading(b, iOn), "prepare() with Loop On allocates at once (48 kHz)");
        Inst o; o.e->dispatcher(o.e, effMainsChanged, 0, 0, nullptr, 0);
        o.e->dispatcher(o.e, effSetSampleRate, 0, 0, nullptr, 48000.0f);
        const double m1 = privMB();
        o.e->dispatcher(o.e, effMainsChanged, 0, 1, nullptr, 0);
        CHECK(privMB() - m1 < bufMB * 0.5, "prepare() with Loop Off allocates nothing");
    }

    // (7) With the reference: a looper session (first take, play, LOOP REC, Rev, off / on, a project
    // reload with Loop On and a new take) renders bit for bit as 1.51.0 (blocks 128 and 37).
    if (g_ref)
    {
        bool same = true;
        for (int bs : {128, 37})
        {
            std::vector<float> out[2][2];
            std::vector<unsigned char> c;
            for (int w = 0; w < 2; ++w)
            {
                Inst a(w ? g_ref : g_main); dry(a); a.prog(140);
                a.chord(); a.render(22050, out[w][0], out[w][1], bs);
                a.set(iOn, 1.0f); a.render(3 * 44100, out[w][0], out[w][1], bs);
                a.chordOff(); a.render(44100, out[w][0], out[w][1], bs);
                a.set(iRec, 1.0f); a.render(3 * 44100, out[w][0], out[w][1], bs);
                a.set(P("Loop Rev"), 1.0f); a.set(iOn, 0.0f); a.render(22050, out[w][0], out[w][1], bs);
                a.set(iOn, 1.0f); a.render(44100, out[w][0], out[w][1], bs);
                std::vector<unsigned char> ch = a.chunk();
                Inst b(w ? g_ref : g_main); b.load(ch); b.chord(); b.render(22050, out[w][0], out[w][1], bs);
                b.set(iRec, 1.0f); b.render(3 * 44100, out[w][0], out[w][1], bs);
            }
            same = same && out[0][0] == out[1][0] && out[0][1] == out[1][1];
        }
        CHECK(same, "a looper session renders bit for bit as 1.51.0 (blocks 128 / 37)");
    }

    // (6) Many instances.
    {
        const int N = 16;
        const double m0 = privMB();
        std::vector<Inst*> v;
        for (int k = 0; k < N; ++k) { v.push_back(new Inst); v.back()->set(P("Loop Bars"), 0.0f); v.back()->chord(); v.back()->run(B); }
        const double off = privMB() - m0;
        printf("      %d instances, Loop Off: +%.1f MB (%.2f MB each)\n", N, off, off / N);
        for (Inst* a : v) rawSet(*a, iOn, 1.0f);
        bool allReady = true;
        for (Inst* a : v) allReady = allReady && waitReady(*a, iOn) >= 0.0;
        CHECK(allReady, "16 instances with Loop On: every buffer is made");
        const double on = privMB() - m0 - off;
        printf("      Loop On in all: +%.1f MB (%.2f MB each)\n", on, on / N);
        CHECK(on > N * bufMB * 0.9 && on < N * bufMB * 1.2, "each instance with Loop On commits one buffer");
        bool rec = true, play = true;
        for (Inst* a : v) { a->run(B); rec = rec && a->textNow(iOn) == "Rec"; }
        for (Inst* a : v) { a->run(2 * 44100 + 4410); play = play && a->textNow(iOn) == "Play"; }
        CHECK(rec && play, "all record, then play");
        if (refCost > 0.0)
            CHECK(off / N < refCost - bufMB * 0.8, "16 instances with Loop Off: each about one take buffer under a 1.51.0 instance");
        const auto t0 = std::chrono::steady_clock::now();
        for (Inst* a : v) delete a;
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const double after = privMB() - m0;
        printf("      destroyed in %.1f ms, %+.1f MB left\n", ms, after);
        CHECK(after < bufMB, "destroying them returns the buffers");
        CHECK(ms < 1000.0, "and does not hang (worker threads joined)");
    }

    return finish();
}
