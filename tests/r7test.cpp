// r7test: who plays the voices, on its own (engine refactor R7a). VoiceEngine (NebulaVoiceEngine.h) is included
// directly, without Nebula.cpp: no plugin instance; the engine reaches the rest of Nebula through a fake port that
// starts and releases a voice's envelope and counts what it is asked.
//
//   $Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/r7test.cpp -o <tmp>/r7test.exe
//   r7test.exe
//
// Checks: the header compiles on its own; the engine is not polymorphic; without HOLD a note starts a voice (gate,
// not held, its note, velocity curve, order) and its note-off releases it; the same note again reuses its voice;
// the Voices limit, then the steal order (oldest releasing, then oldest playing, then oldest held); HOLD Normal
// keeps a note after its key, Latch: a new chord replaces the held one, Drone: a held note played again goes,
// Layer: the first notes are captured, later ones play over them; at most 4 held notes (the oldest goes with Hold
// Fade); the block-start edges: HOLD on marks the keys down, HOLD off lets go what no key holds, RELEASE lets the
// held notes go, the transport stopping is All Notes Off (a drone HOLD keeps); the held notes published (notes,
// velocities, count); Express: Press Curve, the loudest pad, a pad up, mod wheel, pitch bend; a voice forced by
// DUO's BED keeps its role, a solo note on a BED voice clears it; the port is asked for HOLD at each note; two
// engines given the same calls end the same.
#include "NebulaVoiceEngine.h"   // must need nothing else

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <type_traits>

static_assert(!std::is_polymorphic<VoiceEngine>::value, "no virtual in the audio path");

static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

using V = VoiceEngine;

// ---- the rest of Nebula, as the engine sees it --------------------------------------------------------------------
struct FakePort
{
    bool on = false;
    int mode = V::kModeNormal, force = -1, lim = 8;
    int holdReads = 0, sounds = 0, releases = 0, fades = 0, fresh = 0;
    V::Hold hold() { ++holdReads; return {on, mode}; }
    int forced() const { return force; }
    int limit() const { return lim; }
    void sound(V::Voice& v, bool was)
    {
        ++sounds; if (!was) ++fresh;
        v.env.setSampleRate(48000.0);
        v.env.set(5.0f, 100.0f, 1.0f, 500.0f);
        v.env.noteOn();
    }
    void release(V::Voice& v, bool fade)
    {
        ++releases; if (fade) ++fades;
        v.gate = false; v.held = false; v.fadeRel = fade;
        v.env.noteOff();
    }
};

static int active(const V& e) { int c = 0; for (const auto& v : e) c += v.env.isActive(); return c; }
static int gated(const V& e) { int c = 0; for (const auto& v : e) c += v.env.isActive() && v.gate; return c; }
static const V::Voice* voiceOf(const V& e, int n)
{
    for (const auto& v : e) if (v.env.isActive() && v.note == n) return &v;
    return nullptr;
}
static bool sounding(const V& e, int n) { return voiceOf(e, n) != nullptr; }
static bool heldNote(const V& e, int n) { const V::Voice* v = voiceOf(e, n); return v && v->held; }
static bool releasing(const V& e, int n) { const V::Voice* v = voiceOf(e, n); return v && v->env.isReleasing(); }
static void silence(V& e, int n) { for (auto& v : e) if (v.note == n) v.env.reset(); }   // a release that has ended

static ParamSnapshot::Hold hs(bool hold, int mode, bool rel = false) { ParamSnapshot::Hold h{}; h.hold = hold; h.mode = mode; h.releaseBtn = rel; return h; }

int main()
{
    // ---- no HOLD ------------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); FakePort p;
        e->noteOn(p, 60, 127);
        const V::Voice* v = voiceOf(*e, 60);
        CHECK(v && v->gate && !v->held && v->order == 1 && e->order() == 1 && p.sounds == 1 && p.fresh == 1, "a note starts a voice: gate on, not held, order 1, a fresh sound");
        CHECK(v && std::fabs(v->vel - 1.0f) < 1e-6f && std::fabs(v->baseHz - 261.6256f) < 0.01f && e->keyDown(60) && e->keysDown() == 1, "velocity 127 = 1.0, note 60 = 261.63 Hz, the key is down");
        e->noteOn(p, 62, 1);
        CHECK(std::fabs(voiceOf(*e, 62)->vel - (0.55f + 0.45f / 127.0f)) < 1e-6f, "velocity 1 = 0.55 + 0.45 / 127");
        e->noteOff(p, 60);
        CHECK(p.releases == 1 && p.fades == 0 && releasing(*e, 60) && !e->keyDown(60) && e->keysDown() == 1, "its note-off releases it (the amp release, not Hold Fade)");
        const int idx = e->index(*voiceOf(*e, 60));
        e->noteOn(p, 60, 100);
        CHECK(e->index(*voiceOf(*e, 60)) == idx && p.fresh == 2 && p.sounds == 3, "the same note again reuses its (releasing) voice: not a fresh sound");
        CHECK(active(*e) == 2, "two voices sound");
    }
    // ---- the limit and the steal order -----------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); FakePort p; p.lim = 3;
        for (int n : {60, 62, 64}) e->noteOn(p, n, 100);
        e->noteOn(p, 65, 100);
        CHECK(active(*e) == 3 && !sounding(*e, 60) && sounding(*e, 65), "at the Voices limit the oldest playing note goes");
        e->noteOff(p, 64);
        e->noteOn(p, 67, 100);
        CHECK(active(*e) == 3 && !sounding(*e, 64) && sounding(*e, 62) && sounding(*e, 67), "a releasing note goes before an older playing one");
        p.lim = 8;
        e->noteOn(p, 69, 100);
        CHECK(active(*e) == 4, "a higher limit: a free voice");
        auto f = std::make_unique<V>(); FakePort q; q.on = true; q.mode = V::kModeNormal;
        for (int n = 0; n < 8; ++n) { f->noteOn(q, 40 + n, 100); f->noteOff(q, 40 + n); }
        // 4 held at most: the 4 newest stay
        q.on = false;
        f->noteOn(q, 70, 100); f->noteOn(q, 71, 100); f->noteOn(q, 72, 100); f->noteOn(q, 73, 100);
        f->noteOn(q, 74, 100);
        CHECK(active(*f) == 8 && !sounding(*f, 70) && sounding(*f, 44) && sounding(*f, 47) && sounding(*f, 74), "the releasing notes went first; then the oldest playing goes before any held note");
    }
    // ---- HOLD Normal -----------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); FakePort p; p.on = true; p.mode = V::kModeNormal;
        e->noteOn(p, 60, 100); e->noteOn(p, 64, 100);
        e->noteOff(p, 60); e->noteOff(p, 64);
        CHECK(heldNote(*e, 60) && heldNote(*e, 64) && gated(*e) == 0 && p.releases == 0, "Normal: the notes stay after their keys (held, gate off)");
        for (int n : {67, 71, 74}) e->noteOn(p, n, 100);
        CHECK(e->heldCount() == 4 && !sounding(*e, 60) == false && releasing(*e, 60) && p.fades == 1, "a fifth held note: the oldest goes, with Hold Fade (4 held at most)");
        CHECK(p.holdReads >= 5, "HOLD is read through the port at each note");
    }
    // ---- HOLD Latch ------------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); FakePort p; p.on = true; p.mode = V::kModeLatch;
        e->noteOn(p, 60, 100); e->noteOn(p, 64, 100);
        e->noteOff(p, 60); e->noteOff(p, 64);
        e->noteOn(p, 67, 100);
        CHECK(releasing(*e, 60) && releasing(*e, 64) && heldNote(*e, 67) && p.fades == 2, "Latch: the first key of a new chord lets the held one go (Hold Fade)");
        e->noteOn(p, 71, 100);
        CHECK(heldNote(*e, 67) && heldNote(*e, 71), "a second key while one is down adds to the chord");
    }
    // ---- HOLD Drone ------------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); FakePort p; p.on = true; p.mode = V::kModeDrone;
        e->noteOn(p, 60, 100); e->noteOff(p, 60);
        e->noteOn(p, 64, 100); e->noteOff(p, 64);
        CHECK(heldNote(*e, 60) && heldNote(*e, 64), "Drone: notes pile up");
        e->noteOn(p, 60, 100);
        CHECK(releasing(*e, 60) && heldNote(*e, 64) && p.fades == 1 && p.sounds == 2, "a held note played again goes (no new sound)");
    }
    // ---- HOLD Layer ------------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); FakePort p; p.on = true; p.mode = V::kModeLayer;
        e->holdControls(p, hs(true, V::kModeLayer), false);
        e->noteOn(p, 48, 100); e->noteOn(p, 55, 100);
        e->noteOff(p, 48); e->noteOff(p, 55);
        CHECK(heldNote(*e, 48) && heldNote(*e, 55), "Layer: the first chord is captured");
        e->noteOn(p, 72, 100);
        CHECK(sounding(*e, 72) && !heldNote(*e, 72), "later notes play over it, not held");
        e->noteOff(p, 72);
        CHECK(releasing(*e, 72) && heldNote(*e, 48), "and go with their keys; the layer stays");
        e->noteOn(p, 48, 100);
        CHECK(heldNote(*e, 48) && active(*e) == 4, "the layer's own note played over it gets a voice of its own");
    }
    // ---- the block-start edges ----------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); FakePort p;
        e->holdControls(p, hs(false, V::kModeNormal), false);
        e->noteOn(p, 60, 100); e->noteOn(p, 64, 100);
        p.on = true;
        e->holdControls(p, hs(true, V::kModeNormal), false);
        CHECK(heldNote(*e, 60) && heldNote(*e, 64) && e->holdLatched(), "HOLD on: the keys down become held");
        e->noteOff(p, 64);
        p.on = false;
        e->holdControls(p, hs(false, V::kModeNormal), false);
        CHECK(sounding(*e, 60) && !heldNote(*e, 60) && releasing(*e, 64) && p.fades == 1, "HOLD off: a key still down plays on unheld, the others go with Hold Fade");
        e->noteOff(p, 60); silence(*e, 60); silence(*e, 64);
        p.on = true;
        e->holdControls(p, hs(true, V::kModeNormal), false);
        e->noteOn(p, 67, 100); e->noteOff(p, 67);
        e->holdControls(p, hs(true, V::kModeNormal, true), false);
        CHECK(releasing(*e, 67) && p.fades == 2, "RELEASE (a change of the switch) lets the held notes go");
        e->holdControls(p, hs(true, V::kModeNormal, true), false);
        CHECK(p.fades == 2, "the same RELEASE value again is not a press");
        silence(*e, 67);
        p.mode = V::kModeDrone;
        e->holdControls(p, hs(true, V::kModeDrone, true), true);
        e->noteOn(p, 60, 100); e->noteOff(p, 60); e->noteOn(p, 72, 100);
        e->holdControls(p, hs(true, V::kModeDrone, true), false);
        CHECK(heldNote(*e, 60) && heldNote(*e, 72) && gated(*e) == 0 && e->keysDown() == 0 && p.fades == 2, "transport stop: every key up, a drone HOLD keeps its notes");
        p.mode = V::kModeNormal;
        e->holdControls(p, hs(true, V::kModeNormal, true), true);
        e->holdControls(p, hs(true, V::kModeNormal, true), false);
        CHECK(releasing(*e, 60), "with HOLD Normal the stop lets them go too");
    }
    // ---- publish, edges for DUO and the state ---------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); FakePort p; p.on = true; p.mode = V::kModeDrone;
        CHECK(e->heldNotes() == 0xFFFFFFFFu && e->heldShown() == 0, "nothing held published at first");
        e->noteOn(p, 50, 127); e->noteOn(p, 57, 64); e->noteOff(p, 50); e->noteOff(p, 57);
        e->publishHeld();
        const uint32_t nt = e->heldNotes(), vl = e->heldVels();
        CHECK((nt & 0xFFu) == 50 && ((nt >> 8) & 0xFFu) == 57 && (nt >> 16) == 0xFFFFu && (vl & 0xFFu) == 127 && ((vl >> 8) & 0xFFu) == 64 && e->heldShown() == 2,
              "published: notes 50 57, velocities 127 64, 2 held");
        CHECK(e->releaseEdge(true) && !e->releaseEdge(true) && e->holdEdge(true) && !e->holdEdge(true), "the edges DUO's BED runs: a change once");
        e->resetHold(true, V::kModeLayer);
        CHECK(e->holdLatched() && e->holdModeSeen() == V::kModeLayer, "resetHold: the edges at the parameters");
        e->adoptHeld(V::kModeLatch);
        CHECK(e->holdLatched() && e->holdModeSeen() == V::kModeLatch, "adoptHeld: HOLD on in the project's mode");
        e->noteOn(p, 62, 100); e->polyPressure(62, 100);
        e->handOver();
        CHECK(e->keysDown() == 0 && !e->keyDown(62) && e->pressure(1) == 0.0f && e->holdLatched(), "handOver: no key down, no pressure, HOLD on");
    }
    // ---- Express -------------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); FakePort p;
        e->chanPressure(64);
        const float x = 64.0f * (1.0f / 127.0f);   // the engine's expression
        CHECK(e->pressure(1) == x && e->pressure(0) == x * (2.0f - x) && e->pressure(2) == x * x, "Press Curve: Linear, Soft, Hard");
        e->chanPressure(0); e->polyPressure(60, 30); e->polyPressure(64, 90); e->polyPressure(0x80 | 67, 200);
        CHECK(e->pressure(1) == 90.0f * (1.0f / 127.0f), "poly aftertouch: the loudest pad (note and value 7 bits: 200 -> 72 on note 67)");
        e->padUp(64);
        CHECK(e->pressure(1) == 72.0f * (1.0f / 127.0f), "a pad up: its pressure goes, the next loudest remains");
        e->polyPressure(60, 0); e->padUp(67);
        CHECK(e->pressure(1) == 0.0f, "every pad up: no pressure");
        e->noteOn(p, 60, 100); e->chanPressure(100); e->polyPressure(61, 50);
        e->allNotesOff(p);
        CHECK(e->pressure(1) == 0.0f, "All Notes Off: no stuck pressure");
        e->modWheel(127); e->pitchBend(8191);
        CHECK(e->wheel() == 1.0f && std::fabs(e->bend() - 8191.0f / 8192.0f * 200.0f) < 1e-6f, "mod wheel 127 = 1, bend up = +200 ct");
        e->pitchBend(-8192);
        CHECK(e->bend() == -200.0f, "bend down = -200 ct");
    }
    // ---- DUO's BED ------------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); FakePort p;
        (*e)[5].role = 2; (*e)[5].gl = 30.0f;
        p.force = 5;
        e->noteOn(p, 52, 100);
        CHECK((*e)[5].note == 52 && (*e)[5].role == 2 && (*e)[5].gl == 30.0f && p.holdReads == 1, "a voice forced by the BED: that voice, its role kept, HOLD read once (no allocation)");
        p.force = -1;
        e->noteOn(p, 52, 100);
        CHECK((*e)[5].note == 52 && (*e)[5].role == -1 && (*e)[5].gl == 0.0f, "a solo note on a BED voice clears its role and glide");
    }
    // ---- determinism ----------------------------------------------------------------------------------------------
    {
        auto a = std::make_unique<V>(); auto b = std::make_unique<V>(); FakePort pa, pb;
        auto play = [](V& e, FakePort& p) {
            p.on = true; p.mode = V::kModeLayer; p.lim = 5;
            e.holdControls(p, hs(true, V::kModeLayer), true);
            for (int k = 0; k < 40; ++k) { e.noteOn(p, 40 + (k * 7) % 30, 1 + (k * 13) % 127); if (k % 3) e.noteOff(p, 40 + (k * 11) % 30); }
            e.holdControls(p, hs(true, V::kModeDrone, true), false);
            e.publishHeld();
        };
        play(*a, pa); play(*b, pb);
        bool same = a->heldNotes() == b->heldNotes() && a->heldVels() == b->heldVels() && a->order() == b->order();
        for (int i = 0; i < V::kMaxVoices; ++i)
            same = same && (*a)[i].note == (*b)[i].note && (*a)[i].held == (*b)[i].held && (*a)[i].gate == (*b)[i].gate && (*a)[i].order == (*b)[i].order;
        CHECK(same && pa.releases == pb.releases, "two engines given the same calls end the same");
    }

    printf(fails ? "\nr7test: %d FAILED\n" : "\nr7test: all passed\n", fails);
    return fails ? 1 : 0;
}
