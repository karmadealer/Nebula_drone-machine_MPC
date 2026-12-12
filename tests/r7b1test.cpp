// r7b1test: the voice filter on its own (engine refactor R7b1). VoiceFilter (NebulaVoiceFilter.h) is included first
// and alone (it must need nothing else), then the VoiceEngine for its voices: no plugin instance, the controls are a
// VoiceControls filled here.
//
//   $Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/r7b1test.cpp -o <tmp>/r7b1test.exe
//   r7b1test.exe
//
// Checks: the header compiles on its own; the filter is not polymorphic and the engine owns one; a new filter and
// the plain low-pass settled = not extended, comb off; the shared low-pass = VoiceLP::coeffs, cached while cutoff and resonance stay; a new
// configuration crossfades over 15 ms (extended, not settled, then settled) and back to LP ends extended once settled;
// the comb starts its lines silent and stops with its mode; renderExt() in plain LP = the plain low-pass loop (same
// bits); the side-by-side run (NEBULA_SIMD) = renderExt() voice by voice for BP + filter 2 + Flt FM + a crossfade
// (same bits); the filter envelope (attack to 1 with Bite on top, fall to Sustain, release to 0); a voice's own
// cutoff (Key Track: a high note brighter, a still input = no new coefficients); reset() and two filters given the
// same calls end the same.
#include "NebulaVoiceFilter.h"   // must need nothing else
#include "NebulaVoiceEngine.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <type_traits>

static_assert(!std::is_polymorphic<VoiceFilter>::value, "no virtual in the audio path");

static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("PASS  %s\n", msg); else { printf("FAIL  %s\n", msg); ++fails; } } while (0)

using V = VoiceEngine;
static constexpr float kSr = 48000.0f;
static constexpr int kChunk = VoiceFilter::kChunk;

static bool same(float a, float b) { uint32_t x, y; std::memcpy(&x, &a, 4); std::memcpy(&y, &b, 4); return x == y; }

// Every voice at the rate, its envelope in Sustain at 1 (gain = velocity x the voice gain from the first sample).
static void setup(V& e)
{
    for (auto& v : e)
    {
        v.fl.setSampleRate(kSr); v.fr.setSampleRate(kSr); v.f2l.setSampleRate(kSr); v.f2r.setSampleRate(kSr);
        v.fw.setSampleRate(kSr); v.fwr.setSampleRate(kSr);
        v.env.setSampleRate(kSr);
        v.env.set(0.01f, 1.0f, 1.0f, 500.0f);
        v.env.noteOn();
        for (int i = 0; i < 64; ++i) v.env.process();
        v.vel = 0.8f;
    }
}

static float sig(int vi, int ch, int i) { return 0.4f * std::sin(0.031f * (float)(i + 1) * (float)(vi + 2) + (float)ch) + 0.1f * (float)((i * 7 + vi) % 5 - 2); }

int main()
{
    // ---- prepare: the comb lines -------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>();
        VoiceFilter& f = e->filter();
        f.prepare(kSr, V::kMaxVoices);
        f.invalidate();
        VoiceControls vc;
        f.reset(vc);
        CHECK(!f.ext() && !f.combOn() && f.settled(), "a new filter: plain low-pass, settled, comb off");
        setup(*e);
        f.tick(*e, vc, 2000.0f, 0.3f, 0.05f, kSr);
        CHECK(!f.ext() && !f.combOn(), "plain LP settled: not extended");
    }

    // ---- the shared low-pass -------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); setup(*e);
        VoiceFilter& f = e->filter(); f.prepare(kSr, V::kMaxVoices); f.invalidate();
        const VoiceLPCoeffs a = f.shared((*e)[0].fl, 1500.0f, 0.4f), b = (*e)[0].fl.coeffs(1500.0f, 0.4f);
        CHECK(same(a.a1, b.a1) && same(a.a2, b.a2) && same(a.a3, b.a3) && same(a.g, b.g) && same(a.k, b.k), "shared() = VoiceLP::coeffs");
        const VoiceLPCoeffs* p1 = &f.shared((*e)[0].fl, 1500.0f, 0.4f);
        const VoiceLPCoeffs c = f.shared((*e)[0].fl, 900.0f, 0.4f);
        CHECK(p1 == &f.shared((*e)[0].fl, 900.0f, 0.4f) && !same(c.a2, a.a2), "a new cutoff: new coefficients (cached in one place)");
    }

    // ---- configuration crossfade ---------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); setup(*e);
        VoiceFilter& f = e->filter(); f.prepare(kSr, V::kMaxVoices); f.invalidate();
        VoiceControls vc; f.reset(vc);
        vc.fltT.m1 = 1;   // BP
        f.tick(*e, vc, 2000.0f, 0.3f, 0.05f, kSr);
        CHECK(f.ext() && !f.settled(), "a new mode: extended and crossfading");
        int ticks = 1;
        while (!f.settled() && ticks < 100) { f.tick(*e, vc, 2000.0f, 0.3f, 0.05f, kSr); ++ticks; }
        const int want = (int)std::ceil(0.015f * kSr / (float)kChunk);
        CHECK(ticks == want, "the crossfade takes 15 ms");
        vc.fltT.m1 = 0;
        for (int k = 0; k < 2 * want + 2; ++k) f.tick(*e, vc, 2000.0f, 0.3f, 0.05f, kSr);
        CHECK(!f.ext() && f.settled(), "back to LP: plain again once settled");
        vc.fltFmT = 0.5f; f.tick(*e, vc, 2000.0f, 0.3f, 0.05f, kSr);
        CHECK(f.ext(), "Flt FM: extended");
    }

    // ---- comb ----------------------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); setup(*e);
        VoiceFilter& f = e->filter(); f.prepare(kSr, V::kMaxVoices); f.invalidate();
        VoiceControls vc; f.reset(vc);
        (*e)[2].combW = 17; (*e)[2].combLp[0] = 0.5f;
        vc.fltT.m1 = 4;
        f.tick(*e, vc, 400.0f, 0.5f, 0.05f, kSr);
        CHECK(f.combOn() && (*e)[2].combW == 0 && (*e)[2].combLp[0] == 0.0f, "Comb: on, the voices' comb states from rest");
        // An impulse through voice 0: the first echo lands one delay (sr / cutoff) later.
        float bl[kChunk] = {}, br[kChunk] = {}, sp[kChunk] = {}, oL[8 * kChunk] = {}, oR[8 * kChunk] = {};
        for (int k = 0; k < 8; ++k)
        {
            if (k == 0) { bl[0] = br[0] = 1.0f; } else { bl[0] = br[0] = 0.0f; }
            if (k > 0) f.tick(*e, vc, 400.0f, 0.5f, 0.05f, kSr);
            f.renderExt((*e)[0], 0, bl, br, sp, oL + k * kChunk, oR + k * kChunk, kChunk, 0);
        }
        int peak = 1; for (int i = 2; i < 8 * kChunk; ++i) if (std::fabs(oL[i]) > std::fabs(oL[peak])) peak = i;
        CHECK(std::abs(peak - (int)(kSr / 400.0f)) <= 2, "Comb: the first echo one delay (sr / cutoff) later");
        vc.fltT.m1 = 1;
        for (int k = 0; k < 40; ++k) f.tick(*e, vc, 400.0f, 0.5f, 0.05f, kSr);
        CHECK(!f.combOn(), "another mode: the comb stops");
    }

    // ---- renderExt in plain LP = the plain loop -----------------------------------------------------------------------
    {
        auto a = std::make_unique<V>(); setup(*a);
        auto b = std::make_unique<V>(); setup(*b);
        VoiceFilter& f = a->filter(); f.prepare(kSr, V::kMaxVoices); f.invalidate();
        VoiceControls vc; f.reset(vc);
        const VoiceLPCoeffs c = (*a)[0].fl.coeffs(1200.0f, 0.5f);
        (*a)[0].fl.set(c); (*a)[0].fr.set(c); (*b)[0].fl.set(c); (*b)[0].fr.set(c);
        float bl[kChunk], br[kChunk], sp[kChunk] = {}, oL[kChunk] = {}, oR[kChunk] = {}, pL[kChunk] = {}, pR[kChunk] = {};
        for (int i = 0; i < kChunk; ++i) { bl[i] = sig(0, 0, i); br[i] = sig(0, 1, i); }
        f.renderExt((*a)[0], 0, bl, br, sp, oL, oR, kChunk, 0);
        auto& v = (*b)[0];
        for (int i = 0; i < kChunk; ++i)
        {
            const float g = v.env.process() * v.vel * VoiceControls::kVoiceGain;
            pL[i] += v.fl.process(bl[i]) * g;
            pR[i] += v.fr.process(br[i]) * g;
        }
        bool ok = true; for (int i = 0; i < kChunk; ++i) ok = ok && same(oL[i], pL[i]) && same(oR[i], pR[i]);
        CHECK(ok, "renderExt() in plain LP = the plain low-pass loop (same bits)");
    }

#if NEBULA_SIMD
    // ---- side by side = voice by voice ---------------------------------------------------------------------------------
    {
        auto a = std::make_unique<V>(); setup(*a);
        auto b = std::make_unique<V>(); setup(*b);
        VoiceFilter& fa = a->filter(); fa.prepare(kSr, V::kMaxVoices); fa.invalidate();
        VoiceFilter& fb = b->filter(); fb.prepare(kSr, V::kMaxVoices); fb.invalidate();
        VoiceControls vc; fa.reset(vc); fb.reset(vc);
        vc.fltT.m1 = 1; vc.fltT.m2 = 1; vc.fltT.route = 1; vc.fltFmT = 0.6f; vc.flt2Oct = 1.0f; vc.flt2Reso = 0.3f;
        const int fv[5] = {0, 2, 3, 5, 6};
        bool ok = true;
        for (int k = 0; k < 6; ++k)
        {
            if (k == 3) vc.fltT.m1 = 5;   // LP24 Warm mid-way: a crossfade
            fa.tick(*a, vc, 1800.0f, 0.4f, 0.05f, kSr); fb.tick(*b, vc, 1800.0f, 0.4f, 0.05f, kSr);
            for (int q = 0; q < 5; ++q)
            {
                const VoiceLPCoeffs c = (*a)[fv[q]].fl.coeffs(900.0f + 300.0f * (float)q, 0.4f);
                (*a)[fv[q]].fl.set(c); (*a)[fv[q]].fr.set(c); (*b)[fv[q]].fl.set(c); (*b)[fv[q]].fr.set(c);
            }
            float vb[V::kMaxVoices][2][kChunk], vg[V::kMaxVoices][kChunk], subP[V::kMaxVoices][kChunk];
            float oL[kChunk] = {}, oR[kChunk] = {}, pL[kChunk] = {}, pR[kChunk] = {};
            for (int q = 0; q < 5; ++q)
                for (int i = 0; i < kChunk; ++i)
                {
                    vb[fv[q]][0][i] = sig(fv[q], 0, i + k * kChunk); vb[fv[q]][1][i] = sig(fv[q], 1, i + k * kChunk);
                    subP[fv[q]][i] = std::fmod(0.013f * (float)(i + k * kChunk) * (float)(q + 1), 1.0f);
                }
            for (int q = 0; q < 5; ++q)
            {
                float bl[kChunk], br[kChunk];
                std::memcpy(bl, vb[fv[q]][0], sizeof bl); std::memcpy(br, vb[fv[q]][1], sizeof br);
                fb.renderExt((*b)[fv[q]], fv[q], bl, br, subP[fv[q]], pL, pR, kChunk, 0);
                auto& v = (*a)[fv[q]];
                for (int i = 0; i < kChunk; ++i) vg[fv[q]][i] = v.env.process() * v.vel * VoiceControls::kVoiceGain;
            }
            fa.renderExtSb(*a, fv, 5, vb, subP, kChunk, 0);
            for (int q = 0; q < 5; ++q)
                for (int i = 0; i < kChunk; ++i) { oL[i] += vb[fv[q]][0][i] * vg[fv[q]][i]; oR[i] += vb[fv[q]][1][i] * vg[fv[q]][i]; }
            for (int i = 0; i < kChunk; ++i) ok = ok && same(oL[i], pL[i]) && same(oR[i], pR[i]);
        }
        CHECK(ok, "side by side = voice by voice: BP + filter 2 parallel + Flt FM, a crossfade to LP24 Warm (same bits)");
    }
#else
    printf("SKIP  side by side (scalar build)\n");
#endif

    // ---- filter envelope -----------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); setup(*e);
        auto& v = (*e)[0];
        VoiceControls vc;
        vc.fenvAmt = 2.0f; vc.fenvSus = 0.4f; vc.fenvBite = 0.5f; vc.fenvAtkStep = 0.25f; vc.fenvFallCoef = 0.8f; vc.fenvBiteCoef = 0.9f;
        v.fenv = 0.0f; v.fenvBite = 0.0f; v.fenvStage = 0;
        for (int k = 0; k < 4; ++k) VoiceFilter::envTick(v, vc);
        CHECK(v.fenvStage == 1 && v.fenv == 1.0f && v.fenvBite == 0.5f, "attack: 1 after Atk, the Bite on top");
        for (int k = 0; k < 200; ++k) VoiceFilter::envTick(v, vc);
        CHECK(std::fabs(v.fenv - 0.4f) < 1.0e-4f && v.fenvBite == 0.0f, "falls to Sustain, the Bite gone");
        v.fenvStage = 2; v.fenvRelCoef = 0.7f;
        for (int k = 0; k < 200; ++k) VoiceFilter::envTick(v, vc);
        CHECK(v.fenv == 0.0f, "release: to 0");
    }

    // ---- a voice's own cutoff ------------------------------------------------------------------------------------------
    {
        auto e = std::make_unique<V>(); setup(*e);
        VoiceControls vc; vc.keyTrack = 1.0f;
        auto& hi = (*e)[0]; auto& lo = (*e)[1];
        hi.note = 84; lo.note = 36;
        VoiceFilter::voiceCut(hi, vc, 10.0f, 0.3f); VoiceFilter::voiceCut(lo, vc, 10.0f, 0.3f);
        CHECK(hi.cutSet > 2.0f * 1024.0f * 1.9f && lo.cutSet < 1024.0f / 2.0f * 1.1f && hi.fl.get().g > lo.fl.get().g, "Key Track: a high note brighter, a low one darker");
        hi.fl.set(VoiceLPCoeffs{});
        VoiceFilter::voiceCut(hi, vc, 10.0f, 0.3f);
        CHECK(hi.fl.get().g == 0.0f, "a still cutoff and resonance: no new coefficients");
    }

    // ---- reset and determinism ----------------------------------------------------------------------------------------
    {
        auto a = std::make_unique<V>(); setup(*a);
        auto b = std::make_unique<V>(); setup(*b);
        VoiceFilter& fa = a->filter(); fa.prepare(kSr, V::kMaxVoices); fa.invalidate();
        VoiceFilter& fb = b->filter(); fb.prepare(kSr, V::kMaxVoices); fb.invalidate();
        VoiceControls vc; fa.reset(vc); fb.reset(vc);
        float oa[kChunk] = {}, ob[kChunk] = {}, sp[kChunk] = {};
        for (int k = 0; k < 30; ++k)
        {
            vc.fltT.m1 = (k / 5) % 6; vc.fltT.m2 = (k / 7) % 5; vc.fltFmT = (k % 3) * 0.2f;
            fa.tick(*a, vc, 600.0f + 50.0f * (float)k, 0.5f, 0.05f, kSr); fb.tick(*b, vc, 600.0f + 50.0f * (float)k, 0.5f, 0.05f, kSr);
            float bl[kChunk], br[kChunk];
            for (int i = 0; i < kChunk; ++i) { bl[i] = sig(1, 0, i + k * kChunk); br[i] = sig(1, 1, i + k * kChunk); }
            if (fa.ext()) fa.renderExt((*a)[1], 1, bl, br, sp, oa, oa, kChunk, 0);
            if (fb.ext()) fb.renderExt((*b)[1], 1, bl, br, sp, ob, ob, kChunk, 0);
        }
        bool ok = fa.ext() == fb.ext() && fa.combOn() == fb.combOn();
        for (int i = 0; i < kChunk; ++i) ok = ok && same(oa[i], ob[i]) && std::isfinite(oa[i]);
        CHECK(ok, "two filters given the same calls end the same (every mode, mono)");
        fa.reset(VoiceControls{}); fa.clearComb();
        CHECK(fa.settled() && !fa.combOn(), "reset(): settled at the controls, the comb off");
    }

    printf(fails ? "\nr7b1test: %d FAILED\n" : "\nr7b1test: all passed\n", fails);
    return fails ? 1 : 0;
}
