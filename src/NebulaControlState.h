// Nebula - the state of the host-level control code: Stars, Black Hole, the rhythm grid, the Water clock, the
// bases of the mod-matrix routes.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// Plain data members of class Nebula (Nebula.cpp), declared before it. The code that uses them is Nebula's own
// control code (NebulaControls.h, NebulaControlBh.h, NebulaControlTicks.h, NebulaState.h): it needs the snapshot,
// the ModFrame, the MusicContext and several engines at once, so it stays at the host level (rule 19); only its
// state is grouped here. Audio thread, unless a field says otherwise.
#pragma once

#include "NebulaStars.h"
#include "NebulaRhythm.h"
#include "NebulaModulation.h"

#include <atomic>
#include <cstdint>

// The Constellation (starTick(), starTrigger(), renderStars()): its step clock, its voices and the settings
// readParams() reads every block.
struct StarState { double pos = 0.0; };
struct StarField
{
    StarState clock, clockCap;                   // the step clock: live, captured (CAPTURE / RECALL)
    double staged = 0.0, stagedCap = 0.0;        // a loaded project's clocks, until reset() adopts them
    bool stagedHas = false;
    nebula::Stars::Voice voices[nebula::Stars::kPool];
    int64_t last = 0;
    int src = 0;   // step clock source: 0 free, 1 song position, 2 Orbit
    bool on = false, sync = true, chord = false, active = false;
    float lvlT = 0.0f, lvl = 0.0f, a0 = 0.0f, a1 = 0.0f;
    float dens = 0.35f, len = 3.0f, tone = 0.35f, width = 0.6f, kill = 0.99f;
    double beats = 2.0, sec = 1.0;
    int range = 2, oct = 0;
};

// 1.53 Black Hole (bhTick() / bhApply() / bhSpark(), NebulaControlBh.h; the layers: NebulaBlackHole.h).
struct BhControl
{
    enum State { kIdle = 0, kFall, kInside, kBounce };
    // The values readParams() read, which bhApply() works from.
    struct Base
    {
        float det = 0.0f, spr = 0.0f, lfoInc = 0.0f, cutLog = 0.0f, air = 0.0f, revDamp = 0.0f, revMix = 0.0f;
        float dly = 0.0f, grainSpread = 0.0f, grainSpray = 0.0f;
        double starSec = 1.0;
        ModulationEngine::Rates mod;   // the evolution clock, the LFO, Gravity and Vox LFO rates
        bool spec = false;
    } base;
    float knob = 0.0f, red = -12.0f, fall = 20.0f;   // Horizon 0..1, Redshift st, Fall Time s (per block)
    float sparks = 0.5f;          // 1.59 Sparks 0..1 (per block)
    float h = 0.0f;               // effective horizon 0..1 (knob + mod + collapse, glided ~0.1 s)
    float c = 0.0f, c0 = 0.0f;    // collapse amount 0..1 and its value when the fall / bounce began
    float p = 0.0f;               // fall / bounce progress 0..1
    float cents = 0.0f;           // redshift in cents (glided ~0.3 s), added to every pitch
    float tf = 1.0f;              // time factor (1 = normal time) for wow / flutter
    float coef = 0.3f, centsCoef = 0.1f;
    float driftCoef0 = 0.001f;    // the drift glide as prepare() set it (time dilation scales it)
    int state = kIdle;
    bool on = false;              // the effect is applied (else every value is readParams()'s own)
    bool spec = false;            // event horizon: Spectral Freeze held (hysteresis 0.85 / 0.9)
    bool lastBtn = false, press = false;   // COLLAPSE: the switch as last seen, a press waiting for the control tick
    std::atomic<int> stateSnap{-1};        // for the COLLAPSE value text (UI thread); -1 = never pressed
};

// 1.61 rhythm (NebulaRhythm.h). grid = the grid settings (the step gate / Duck on the bus is the EffectsEngine's,
// which copies them every block); freePos = the grid's position (quarter notes) while the MPC is stopped; q0 = the
// position at this block's first sample. rhythmTick() (per chunk, only while an Euclid layer or the Steps source
// runs): the swung step under the chunk, a new step "fires" (after its Human delay).
struct RhythmClock
{
    nebula::Rhythm grid;
    double freePos = 0.0, q0 = 0.0;
    float beats = 0.25f;
    int eucStars = 0, eucDrops = 0, eucSparks = 0, eucRot = 0;
    int eucPulsar = 0;                 // 1.62
    bool tickOn = false;               // an Euclid layer or the Steps source needs rhythmTick()
    int64_t k = 0, firedK = INT64_MIN;
    bool fire = false;                 // this chunk: step k fires (Euclid layers test their pattern)
    float fireLvl = 1.0f;              // its level (Human)
    bool seqOn = false;                // a mod slot uses the Steps source
    float seqVal = 0.0f, seqGlide = 0.2f;
    int64_t seqK = INT64_MIN;
    float seqT = 0.0f;
};

// 1.36 Water clock (32-sample ticks): k = clock_ / 32 + off (free) or the song position (Water Sync on, transport
// playing); CAPTURE stores it, RECALL rewinds the water to it.
struct WaterClock
{
    int64_t off = 0, k = 0, cap = 0, loadK = 0;
    bool loadPending = false;
    double staged = 0.0, stagedCap = 0.0;        // a loaded project's clocks, until reset() adopts them
    bool stagedHas = false;
    int sync = 0;
    double divBeats = 1.0, bpm = 120.0;
};

// 1.55 routes to the Cross FM / subharmonic / envelope / filter / shimmer destinations (Move::kXfm .. kShimMd): the
// values readParams() read (bases).
struct Base155
{
    float xfm = 0, xfmTone = 0, sub1 = 0, sub2 = 0, sus = 1, ac = 0, rc = 0, f2oct = 0, fm = 0, bl = 0;
    int div1 = 3, div2 = 4, m1 = 0, m2 = 0, route = 0, shMode = 0;
};
// 1.68 routes to Amp Atk / Amp Rel / FEnv Atk / Drive / City Lvl / Evt Rate / Distance (Move::kAmpAtk ..
// kCityDistD): the values readParams() read (bases).
struct Base168
{
    float atk = 2500, rel = 6000, fatk = 10, drive = 0, city = 0, rate = 0, dist = 0;
};
// 1.69 routes to the Cosmos (Move::kCosLvlD .. kCosToneD): the values readParams() read (bases).
struct Base169
{
    float lvl = 0, whis = 0, chorus = 0, pulsar = 0, hiss = 0, stat = 0, tone = 0.5f;
};
// 1.80 routes to Cosmos Key / Width, City Scene / Tone and the effect modes (Move::kCosKeyD .. kRevModeD): the values
// readParams() read (bases). revMode: the knob's Rev Mode (0 Classic, 1 Lush, 2 Vast).
struct Base180
{
    float cosKey = 0.8f, cosWid = 0.7f, cityTone = 0.5f;
    int scene = 0, dly = 0, ens = 0, revMode = 0;
};
