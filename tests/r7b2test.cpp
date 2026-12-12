// r7b2test: Strum / Arp, the chord progression and the voice synthesis on their own (engine refactor R7b2).
// ChordProgression (NebulaVoiceProg.h) is included first and alone (it must need nothing else), then VoiceStrum
// (NebulaVoiceStrum.h), VoiceSynth (NebulaVoiceSynth.h) and the VoiceEngine for its voices: no plugin instance, the
// controls are a VoiceControls filled here, the rest of Nebula a test port.
//
//   $Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/r7b2test.cpp -o <tmp>/r7b2test.exe
//   r7b2test.exe
//
// Checks: the three classes are not polymorphic and the engine owns one of each; the progression: a new one at the
// root, Chord Prog I-IV steps on its free clock (IV = +5 semitones), Parallel moves the layers with the drone, the
// glide, a pattern change restarts the free clock, Off glides back; Diatonic: the layers stay, C moves to F and F to
// B (a scale step, not a parallel shift), a voice's targets; Strum: idle at Strum 0, the Amt glide, Up / Down step
// the chord tones low to high / high to low; the Arp: Arp Chance 0 plays nothing, Ratchet 100 % plays each step 3
// times, two strums given the same calls end the same, another variation seed plays another pattern; the synthesis:
// snap() and reso(), setEnv(), no voice = no output, a note sounds (finite) and two engines given the same
// calls render the same bits, a released note falls silent, the noise layer silent at Noise 0 or with no note,
// and the same bits from the same start.
#include "NebulaVoiceProg.h"     // must need nothing else
#include "NebulaVoiceStrum.h"
#include "NebulaVoiceSynth.h"
#include "NebulaVoiceEngine.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <type_traits>

static_assert(!std::is_polymorphic<ChordProgression>::value, "no virtual in the audio path");
static_assert(!std::is_polymorphic<VoiceStrum>::value, "no virtual in the audio path");
static_assert(!std::is_polymorphic<VoiceSynth>::value, "no virtual in the audio path");

static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

using V = VoiceEngine;
static constexpr float kSr = 48000.0f;
static constexpr int kChunk = VoiceSynth::kChunk;

static bool same(float a, float b) { uint32_t x, y; std::memcpy(&x, &a, 4); std::memcpy(&y, &b, 4); return x == y; }

// The rest of Nebula, as the synthesis sees it: no Black Hole, no DUO, no chord tones, no Swell In, no wow.
struct SynthTestPort
{
    nebula::TextureBank tb;
    float bhCents() const { return 0.0f; }
    template <class Vc> void bedGlide(Vc&) {}
    template <class Vc> float texKeyHz(const Vc&) const { return 220.0f; }
    template <class Vc> void assignTones(Vc&, bool) {}
    float swellMs() { return 0.0f; }
    VoiceClock clock() const { return {}; }
    float human() const { return 0.0f; }
    static float wowValue(float, float, float) { return 0.0f; }
    const nebula::TextureBank& bank() const { return tb; }
};

// One engine with its synthesis, as Nebula runs them: prepare, note on / off through the engine, a control tick on
// the chunk grid, then the voices and the noise.
struct Rig
{
    std::unique_ptr<V> e = std::make_unique<V>();
    SynthTestPort sp;
    VoiceControls vc;
    ModFrame mf;
    struct EnginePort
    {
        Rig& r;
        V::Hold hold() const { return {false, 0}; }
        int forced() const { return -1; }
        int limit() const { return 8; }
        template <class Vc> void sound(Vc& v, bool was) { r.e->synth().start(*r.e, r.sp, v, was, r.vc, r.mf); }
        template <class Vc> void release(Vc& v, bool fade) { r.e->synth().release(v, fade, r.vc); }
    };
    Rig()
    {
        vc.uniR1[0] = vc.uniR2[0] = 1.0f;
        vc.g1LT[0] = vc.g1RT[0] = 0.5f; vc.g2LT[0] = vc.g2RT[0] = 0.3f;
        vc.unison = 1;
        vc.ampAtk = 5.0f; vc.ampRel = 40.0f;
        for (auto& v : *e)
        {
            v.fl.setSampleRate(kSr); v.fr.setSampleRate(kSr); v.f2l.setSampleRate(kSr); v.f2r.setSampleRate(kSr);
            v.fw.setSampleRate(kSr); v.fwr.setSampleRate(kSr);
            v.env.setSampleRate(kSr);
            v.envAtk = v.envRel = -1.0f;
        }
        e->filter().invalidate(); e->filter().prepare(kSr, V::kMaxVoices); e->filter().reset(vc);
        e->synth().prepare(kSr);
        e->synth().snap(vc);
        e->synth().resetNoise();
        e->strum().reset(*e);
    }
    void on(int n) { EnginePort p{*this}; e->start(p, n, 100, false); }
    void off(int n) { EnginePort p{*this}; e->noteOff(p, n); }
    // n chunks into L / R (cleared first): the voices, then the noise layer if noise (the noise level follows the
    // voices' envelopes, which run in renderVoices()).
    void run(float* L, float* R, int chunks, bool noise)
    {
        std::memset(L, 0, sizeof(float) * (size_t)(chunks * kChunk)); std::memset(R, 0, sizeof(float) * (size_t)(chunks * kChunk));
        for (int c = 0; c < chunks; ++c)
        {
            e->synth().tick(*e, sp, vc, mf, 0.05f, (float)kChunk / (1.5f * kSr));
            e->synth().renderVoices(*e, sp, vc, L, R, c * kChunk, kChunk, 0);
            if (noise) e->synth().renderNoise(L, R, c * kChunk, kChunk);
        }
    }
};

static bool allZero(const float* x, int n) { for (int i = 0; i < n; ++i) if (!same(x[i], 0.0f)) return false; return true; }
static bool finiteAll(const float* x, int n) { for (int i = 0; i < n; ++i) if (!std::isfinite(x[i])) return false; return true; }
static float peak(const float* x, int n) { float p = 0.0f; for (int i = 0; i < n; ++i) p = std::max(p, std::fabs(x[i])); return p; }

// Strum test voice: sounding, three chord tones (offsets 0, 4, 7) in slots 2, 0, 1 (not in pitch order).
static void strumVoices(V& e)
{
    for (auto& v : e) { v.env.setSampleRate(kSr); v.env.set(1.0f, 1.0f, 1.0f, 500.0f); }
    auto& v = e[0];
    v.env.noteOn(); for (int i = 0; i < 64; ++i) v.env.process();
    v.note = 60;
    for (auto& s : v.slots) s.gT = 0.0f;
    v.slots[2].gT = 1.0f; v.slots[2].off = 0;
    v.slots[0].gT = 1.0f; v.slots[0].off = 4;
    v.slots[1].gT = 1.0f; v.slots[1].off = 7;
    for (int k = 0; k < V::kSlots; ++k) v.strumEnv[k] = v.strumLvl[k] = 0.0f;
}

// One strum tick; returns the slot that was hit (-1 = none) and counts the hits. An envelope only decays (x dec per
// tick, Strum Ring) unless hit: a hit (level >= 0.8 x dec, its envelope was <= dec) ends well above before x dec.
static int strumStep(VoiceStrum& s, V& e, const VoiceControls& vc, const VoiceClock& k, uint32_t seed, int* hits)
{
    const double stepSmp = vc.strumBeats / k.ppqPerSample;
    const double dec = std::exp(-6.9078 * kChunk / std::max(1.0, (double)vc.strumRing * stepSmp));
    float before[V::kSlots];
    for (int q = 0; q < V::kSlots; ++q) before[q] = e[0].strumEnv[q];
    s.tick(e, vc, k, 0.0f, seed, kSr);
    int hit = -1;
    for (int q = 0; q < V::kSlots; ++q) if (e[0].strumEnv[q] > 0.0f && (double)e[0].strumEnv[q] > 1.05 * dec * (double)before[q]) { hit = q; if (hits) ++*hits; }
    return hit;
}

int main()
{
    // ---- the progression -------------------------------------------------------------------------------------------
    {
        MusicContext m;   // C, Scale Free (major), Equal
        VoiceClock k;     // free clock
        ChordProgression p; p.reset();
        CHECK(p.cents() == 0.0f && p.lay() == 0.0f && !p.dia(), "a new progression: at the root, not Diatonic");
        VoiceControls vc; vc.progPat = 1; vc.progStepPerChunk = 0.5; vc.progCoef = 1.0f;   // I - IV, a step every 2 ticks
        p.tick(vc, m, k);
        const float c0 = p.cents();
        p.tick(vc, m, k);
        const float c1 = p.cents();
        p.tick(vc, m, k);
        CHECK(c0 == 0.0f && c1 == 0.0f && p.cents() == 500.0f, "I - IV on the free clock: the root, then +5 semitones");
        CHECK(p.lay() == p.cents() && p.layT() == 500.0f && !p.dia(), "Parallel: the layers move with the drone");
        vc.progCoef = 0.5f;
        p.patternChange(true);
        p.tick(vc, m, k);
        CHECK(p.cents() == 250.0f && p.lay() == 250.0f, "a pattern change restarts the free clock (back to I, gliding)");
        vc.progPat = 0;
        for (int i = 0; i < 40; ++i) p.tick(vc, m, k);
        CHECK(p.cents() == 0.0f && p.lay() == 0.0f, "Chord Prog Off: back to the root, settled exactly");
    }
    {
        MusicContext m; VoiceClock k;
        ChordProgression p; p.reset();
        VoiceControls vc; vc.progPat = 1; vc.progStepPerChunk = 0.5; vc.progCoef = 1.0f; vc.progDia = true;
        for (int i = 0; i < 3; ++i) p.tick(vc, m, k);   // step 1: IV
        CHECK(p.dia() && p.lay() == 0.0f && p.cents() == 500.0f, "Diatonic: a step is playing, the layers stay");
        CHECK(p.pc(60, m) == 65 && p.pc(65, m) == 71 && p.pc(64, m) == 69, "Diatonic IV: C -> F, F -> B (a scale step), E -> A");
        V::Voice v;
        v.note = 65;
        for (auto& s : v.slots) s.gT = 0.0f;
        v.slots[0].gT = 1.0f; v.slots[0].off = 7;   // C over F: moves to F over B, a tritone above (+600 - 700)
        p.targets(v, true, m);
        CHECK(v.diaT == 100.0f && v.dia == 100.0f && v.slots[0].diaT == -100.0f, "Diatonic targets: F one semitone above the parallel shift, its fifth a tritone");
    }

    // ---- Strum ---------------------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); strumVoices(*e);
        VoiceStrum s; s.reset(*e);
        VoiceControls vc;
        VoiceClock k; k.ppqPerSample = 1.0 / (4.0 * kChunk);   // a beat every 4 chunks
        strumStep(s, *e, vc, k, 0, nullptr);
        CHECK(s.amt() == 0.0f && (*e)[0].strumEnv[0] == 0.0f && (*e)[0].strumEnv[1] == 0.0f && (*e)[0].strumEnv[2] == 0.0f, "Strum 0: idle, no envelope touched");
        vc.strumAmtT = 1.0f; vc.strumBeats = 1.0;
        int up[6], n = 0;
        for (int t = 0; t < 24; ++t) { const int h = strumStep(s, *e, vc, k, 0, nullptr); if (h >= 0 && n < 6) up[n++] = h; }
        const float glide = (float)kChunk / (0.020f * kSr);
        CHECK(n == 6 && up[0] == 2 && up[1] == 0 && up[2] == 1 && up[3] == 2 && up[4] == 0 && up[5] == 1, "Strum Up: low to high, one tone a step");
        const float mid = s.amt();
        for (int t = 0; t < 10; ++t) strumStep(s, *e, vc, k, 0, nullptr);
        CHECK(std::fabs(mid - 24.0f * glide) < 1.0e-4f && s.amt() == 1.0f, "the Strum Amt glides (20 ms) to its target");
        auto e2 = std::make_unique<V>(); strumVoices(*e2);
        VoiceStrum s2; s2.reset(*e2);
        vc.strumMode = 1;
        n = 0;
        for (int t = 0; t < 12; ++t) { const int h = strumStep(s2, *e2, vc, k, 0, nullptr); if (h >= 0 && n < 3) up[n++] = h; }
        CHECK(n == 3 && up[0] == 1 && up[1] == 0 && up[2] == 2, "Strum Down: high to low");
    }
    {
        VoiceControls vc; vc.strumAmtT = 1.0f; vc.strumBeats = 1.0; vc.arpExt = true;
        VoiceClock k; k.ppqPerSample = 1.0 / (4.0 * kChunk);
        auto e = std::make_unique<V>(); strumVoices(*e);
        VoiceStrum s; s.reset(*e);
        vc.arpChance = 0.0f;
        int j = 0;
        for (int t = 0; t < 40; ++t) strumStep(s, *e, vc, k, 7, &j);
        CHECK(j == 0, "Arp Chance 0: no step plays");
        vc.arpChance = 1.0f; vc.ratchet = 1.0f;
        auto e2 = std::make_unique<V>(); strumVoices(*e2);
        VoiceStrum s2; s2.reset(*e2);
        j = 0;
        for (int t = 0; t < 39; ++t) strumStep(s2, *e2, vc, k, 7, &j);
        CHECK(j == 30, "Ratchet 100 %: every step plays 3 times (10 steps)");
        // Determinism and the variation seed: Chance 50 %, Ratchet 50 %, Human, Accent.
        vc.arpChance = 0.5f; vc.ratchet = 0.5f; vc.accent = 0.7f; vc.arpPat = 2;
        auto a = std::make_unique<V>(); strumVoices(*a);
        auto b = std::make_unique<V>(); strumVoices(*b);
        auto c = std::make_unique<V>(); strumVoices(*c);
        VoiceStrum sa, sb, sc; sa.reset(*a); sb.reset(*b); sc.reset(*c);
        bool eq = true, diff = false;
        for (int t = 0; t < 400; ++t)
        {
            sa.tick(*a, vc, k, 0.6f, 11, kSr); sb.tick(*b, vc, k, 0.6f, 11, kSr); sc.tick(*c, vc, k, 0.6f, 12, kSr);
            for (int q = 0; q < V::kSlots; ++q)
            {
                if (!same((*a)[0].strumEnv[q], (*b)[0].strumEnv[q]) || !same((*a)[0].strumLvl[q], (*b)[0].strumLvl[q])) eq = false;
                if (!same((*a)[0].strumEnv[q], (*c)[0].strumEnv[q])) diff = true;
            }
        }
        CHECK(eq, "the Arp: two strums given the same calls end the same (bits)");
        CHECK(diff, "the Arp: another variation seed plays another pattern");
    }

    // ---- the synthesis -------------------------------------------------------------------------------------------------
    {
        VoiceControls vc; vc.chordLvlT = 0.37f; vc.reso = 0.5f;
        VoiceSynth s; s.snap(vc);
        ModFrame mf; mf.reso = 0.6f;
        CHECK(s.chordLvl() == 0.37f && VoiceSynth::reso(vc, mf) == 0.9f, "snap(): the controls at their targets; reso() clamps at 0.9");
        V::Voice v;
        v.env.setSampleRate(kSr); v.envAtk = v.envRel = -1.0f;
        VoiceSynth::setEnv(v, 300.0f, vc);
        const bool set1 = v.envRel == 300.0f && v.envAtk == vc.ampAtk && v.envDec == vc.ampDec && v.envSus == vc.ampSus;
        vc.ampDec = 777.0f;
        VoiceSynth::setEnv(v, 300.0f, vc);
        CHECK(set1, "setEnv(): the envelope at the controls (its cache filled)");
        CHECK(v.envDec == 777.0f && v.envAtk == vc.ampAtk, "setEnv(): a new setting sets the envelope again");
    }
    {
        constexpr int kCh = 200, kN = kCh * kChunk;
        static float L[kN], R[kN], L2[kN], R2[kN];
        Rig a, b;
        a.run(L, R, 20, false);
        CHECK(allZero(L, 20 * kChunk) && allZero(R, 20 * kChunk), "no voice sounding: renderVoices() adds nothing");
        a.on(48); a.on(55); b.on(48); b.on(55);
        a.run(L, R, kCh, false); b.run(L2, R2, kCh, false);
        CHECK(finiteAll(L, kN) && finiteAll(R, kN) && peak(L, kN) > 0.01f && peak(R, kN) > 0.01f, "two notes sound (finite, both channels)");
        CHECK(std::memcmp(L, L2, sizeof L) == 0 && std::memcmp(R, R2, sizeof R) == 0, "two engines given the same calls render the same bits");
        a.off(48); a.off(55);
        a.run(L, R, kCh, false); a.run(L, R, kCh, false);
        bool anyActive = false; for (auto& v : *a.e) if (v.env.isActive()) anyActive = true;
        CHECK(!anyActive && allZero(L + kN - kChunk, kChunk), "released notes fall silent (no voice active, no output)");
    }
    {
        constexpr int kN = 40 * kChunk;
        static float L[kN], R[kN], L2[kN], R2[kN], L3[kN], R3[kN];
        Rig a, a2; a.on(48); a2.on(48); a.run(L, R, 40, true); a2.run(L2, R2, 40, false);
        CHECK(std::memcmp(L, L2, sizeof L) == 0 && std::memcmp(R, R2, sizeof R) == 0, "Noise 0: the noise layer adds nothing");
        Rig q; q.vc.noiseT = 0.5f; q.e->synth().snap(q.vc); q.run(L, R, 40, true);
        CHECK(allZero(L, kN) && allZero(R, kN), "the noise layer follows the voices: silent with no note");
        Rig b, c; b.vc.noiseT = 0.5f; c.vc.noiseT = 0.5f; b.e->synth().snap(b.vc); c.e->synth().snap(c.vc);
        b.on(48); c.on(48);
        Rig d; d.on(48);
        b.run(L, R, 40, true); c.run(L2, R2, 40, true); d.run(L3, R3, 40, false);
        CHECK(finiteAll(L, kN) && std::memcmp(L, L3, sizeof L) != 0 && std::memcmp(L, L2, sizeof L) == 0 && std::memcmp(R, R2, sizeof R) == 0,
              "the noise layer: sounds, and the same bits from the same start");
    }

    printf(fails ? "\n%d FAILED\n" : "\nALL PASS\n", fails);
    return fails ? 1 : 0;
}
