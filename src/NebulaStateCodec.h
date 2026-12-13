// Nebula - StateCodec: the NEBX extra-state format (schema number, byte helpers, migrations of older projects).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// The byte layout of the extra state is written by Nebula::saveExtraState() and read by Nebula::loadExtraState()
// (NebulaState.h), each part by its owner through StateWriter and the read helpers below (the MUTATE history:
// Mutator). Everything that depends on the schema a project was saved with lives here: kSchemaVersion, the tables
// of the parameters an older project does not have (set to their defaults when it loads) and the mapping of
// destinations stored over shorter choice lists. Includes no engine (NebulaParamIds comes first, from NebulaParams.h).
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>
#include "dsp/math.h"
#include "NebulaMove.h"

// Little-endian writer of the extra state.
struct StateWriter
{
    std::vector<uint8_t>& out;
    void u8(uint32_t v) { out.push_back((uint8_t)v); }
    void u16(uint32_t v) { out.push_back((uint8_t)(v & 0xFF)); out.push_back((uint8_t)(v >> 8)); }
    void u32(uint32_t v) { for (int b = 0; b < 4; ++b) out.push_back((uint8_t)(v >> (8 * b))); }
    void f32(float f) { uint32_t b; std::memcpy(&b, &f, 4); u32(b); }
    void bytes(const void* p, size_t n) { const uint8_t* q = static_cast<const uint8_t*>(p); out.insert(out.end(), q, q + n); }
};

class StateCodec : private NebulaParamIds
{
public:
    // Version of the extra-state block. v1: magic + version. v2: + held notes.
    // v3: + evolution state (live and captured). v4: same layout; marks that the project has
    // the Phase 3 harmony parameters (older ones load with harmony neutral). v5: same layout;
    // marks the Phase 4 mood macros (older projects load with the macros neutral). v6: + LFO and
    // Gravity phases (live and captured); older projects load with the Phase 5 params neutral.
    // v7: + Constellation step clock (live and captured); older projects load with it off.
    // v8: same layout; marks the 1.7 Express parameters (older projects load with them neutral).
    // v9: same layout; marks the 1.8 Rev Mode / Shim Interval (older projects load Classic, +12).
    // v10: same layout; marks the 1.9 Quality parameter (older projects load Normal).
    // v11: same layout; marks the 1.10 Colour parameters (older projects load Colour off).
    // v12: + u8 1, u32 MUTATE press counter (older projects: 0, Mutate Amt / Harm at default).
    // v13: same layout; marks the 1.13 tempo-sync parameters (older projects load Sync Off).
    // v14: same layout; marks the 1.14 Morph parameters (older projects load Morph 0).
    // v15: same layout; marks the 1.15 Grain parameters (older projects load Grain off).
    // v16: same layout; marks the 1.16 Freeze Mode parameter (older projects load Classic).
    // v17: same layout; marks the 1.18 Strings parameters (older projects load Strings off).
    // v18: + u8 1, u8 length, Texture file name (the slot is found again by name on load).
    // v19: same layout; marks the 1.22 Water parameters (older projects load with Water off).
    // v20: + u8 1, MUTATE history (1.23; older projects load with an empty history).
    // v21: same layout; marks the 1.24 MUTATE locks (older projects load with every lock off).
    // v22: same layout; marks the 1.25 Mono Bass parameters (older projects load with it off).
    // v23: same layout; marks the 1.26 Pulse parameters (older projects load with Pulse 0).
    // v24: same layout; marks the 1.27 Strum parameters (older projects load with Strum 0).
    // v25: same layout; marks the 1.31 filter parameters (older projects load LP, filter 2 off).
    // v26: same layout; marks the 1.32 shimmer parameters (older projects: Shim Blend 0, Normal, and
    //      Shim Intvl +12 when Rev Mode is Classic, where it did nothing before 1.32).
    // v27: same layout; marks the 1.33 subharmonics / polyrhythm parameters (older: off, 1:1).
    // v28: same layout; marks the 1.34 Cross FM parameters (older projects load with Cross FM 0).
    // v29: same layout; marks the 1.35 amp envelope parameters (older: Sustain 100 %, curves 0).
    // v30: + u8 1, f64 live Water clock, f64 captured Water clock (32-sample ticks; 1.36).
    // v31: same layout; marks the 1.37 source parameters (older: defaults).
    // v32: same layout; marks the 1.38 macros (older: Macro 0, routes Off).
    // v33: same layout; marks the 1.39 chord progression (older: Off).
    // v34: same layout; marks the 1.40 looper (older: Loop Off; the take itself is never saved).
    // v35: same layout; marks the 1.41 binaural space (older: Off).
    // v38: same layout; marks the 1.48 program order (older: program and Morph Target numbers are
    //      the 1.47 ones, mapped through progs_.legacy()).
    // v39: same layout; marks the 1.49 CPU Guard (older: Off).
    // v40: same layout; marks the 1.53 Black Hole (older: Horizon 0, every Black Hole value at default).
    // v41: same layout; marks the 1.57 XY pad (older: XY X / XY Y at rest, 0 %).
    // v42: same layout; marks the 1.59 Sparks amount (older: Sparks at its default, 50 %).
    // v43: + u8 1, u8 8, u16 parameter count, 8 x {u8 stored, [count x f32 normalised]}: the 1.60 scenes
    //      (older: no scenes, every live parameter at its default).
    // v44: same layout; marks the 1.61 rhythm parameters (older: every rhythm parameter at its default, off).
    // v45: same layout; marks the 1.62 Cosmos parameters (older: every Cosmos parameter at its default, Off).
    // v46: same layout; marks the 1.64 extras (older: Mut Dir Random, Tide / Endless / Satellite at their defaults, off).
    // v47: same layout; marks the 1.65 brass voice (older: Sub Shape Sine, filter envelope / Vel Bright / Key Track /
    //      VLFO Delay at their defaults, off).
    // v48: same layout; marks the 1.66 effects (older: Dly Mode Stereo, Dly Sat 0, Ens Mode Normal).
    // v49: same layout; marks the 1.67 City (older: every City parameter at its default, Off, not muted).
    // v50: same layout; marks the 1.68 destination lists (49 choices; older scenes / MUTATE history store the
    //      destinations normalised over 41, Express over 42: oldDest() maps them).
    // v51: same layout; marks the 1.69 destination lists (56 choices; older scenes / MUTATE history store the
    //      destinations normalised over 49 (schema 50) or 41 / 42 (older): oldDest() maps them).
    // v52: + u8 1, u8 6, 6 x u8 (the notes of the BED's chord, 255 = none): 1.74 DUO (older: DUO Off, its defaults).
    // v53: same layout; marks the 1.75 DUO parameters (Progression, Chord Bars, DUO Pair; older: their defaults).
    // v54: + u8 1, u8 slot (0 none), u8 LFO, 7 x f32 (1.76: the example on trial and what its slot and LFO held);
    //      marks the 1.76 destination lists (57 choices; older scenes / MUTATE history: over 56).
    // v55: same layout; marks the 1.77 DUO parameters (older: Chords By from DUO Chords, Follow = Pads). The BED itself
    //      follows the framework's chunk (hostSave(), NebulaDuo.h), where older versions do not look.
    // v56: same layout; marks the 1.80 destination lists (64 choices; older scenes / MUTATE history / the example's backup:
    //      over 57) and PP Ratio (older: 1.5, the 1.66 2 : 3).
    // v57: same layout; NEW CHORD waiting for a chord is restored by a load (older projects: NEW CHORD off, as they
    //      opened before). Chord Bars' list grew by Taps and the program lists by ORB (209): the plain values stored
    //      need nothing; a scene or MUTATE history step saved before holds them normalised over 4 / 201: oldDest()
    //      maps them.
    static constexpr uint32_t kSchemaVersion = 57;

    // Schemas a migration below or in Nebula::adoptEvoState() looks at.
    static constexpr uint32_t kSchemaEvo = 3;      // older: no evolution (Evo Depth 0, as they sounded)
    static constexpr uint32_t kSchemaShim = 26;    // older: Classic ignored Shim Intvl (set to +12 there)
    static constexpr uint32_t kSchemaOrder = 38;   // older: program and Morph Target numbers in the 1.47 order
    static constexpr uint32_t kSchemaVast = 48;    // older: Rev Mode had two choices (a scene stores it normalised)
    static constexpr int kProgs180 = 201;          // 1.81: the factory programs before ORB (schema < 57 program lists)

    // ---- bytes --------------------------------------------------------------------------
    static void put32(std::vector<uint8_t>& out, uint32_t v) { StateWriter{out}.u32(v); }
    static uint32_t get32(const uint8_t* p)
    {
        return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    }
    // A stored float, clamped to [lo, hi] (not finite: lo).
    static float getF(const uint8_t* p, float lo, float hi)
    {
        const uint32_t b = get32(p);
        float f; std::memcpy(&f, &b, 4);
        return std::isfinite(f) ? mpc::dsp::clamp(f, lo, hi) : lo;
    }
    static void packF64(double d, uint32_t* w)
    {
        uint64_t b; std::memcpy(&b, &d, 8);
        w[0] = (uint32_t)b; w[1] = (uint32_t)(b >> 32);
    }
    // A stored double (not finite or beyond 1e12: 0).
    static double readF64(const uint8_t* p)
    {
        const uint64_t b = (uint64_t)get32(p) | ((uint64_t)get32(p + 4) << 32);
        double d; std::memcpy(&d, &b, 8);
        return (std::isfinite(d) && std::fabs(d) < 1.0e12) ? d : 0.0;
    }

    // ---- migrations ---------------------------------------------------------------------
    // A project older than `schema` sets the parameters [from, to) to their defaults.
    struct Reset { uint32_t schema; int from, to; };

    // Each applies on its own, in this order.
    static constexpr Reset kResets[] = {
        {4, kDroneVox, kMutate},         // Phase 3 harmony: neutral
        {5, kDrone, kMutate},            // Phase 4 mood macros: neutral
        {6, kLfo1Shape, kMutate},        // Phase 5 movement: neutral
        {7, kStarOn, kMutate},           // Phase 6 Constellation: off
        {8, kPrsDst1, kMutate},          // Express routes: neutral
        {9, kRevMode, kMutate},          // Rev Mode Classic, Shim Intvl +12
        {10, kQuality, kMutate},         // Quality Normal
        {11, kVowel, kMutate},           // Colour off
        {12, kMutAmt, kMutHarm + 1},     // Mutate Amt / Harm (never MUTATE itself: writing the button is a press)
        {13, kLfo1Sync, kOrbDiv + 1},    // tempo sync Off
        {14, kMorphTgt, kMorph + 1},     // Morph 0, its target at default
        {15, kGrainMix, kStageEnd},      // Grain off
        {16, kFreezeMode, kFreezeMode + 1},   // Freeze Mode Classic
        {17, kStrMix, kStageEnd},        // Strings off
        {18, kTexMix, kStageEnd},        // Texture off
        {19, kWaterOn, kStageEnd},       // Water off
        {21, kLockOsc, kLockMod + 1},    // every MUTATE lock off
    };
    // The parameters added later, to the last one: only the oldest entry the project predates applies
    // (its range covers every later one).
    static constexpr Reset kLateResets[] = {
        {22, kLateFirst, kNumParams},    // Mono Bass off
        {23, kPulseAmt, kNumParams},     // Pulse 0
        {24, kStrumAmt, kNumParams},     // Strum 0
        {25, kFltMode, kNumParams},      // filter LP, filter 2 off
        {26, kShimBlend, kNumParams},    // Shim Blend 0, Normal
        {27, kSubh1Div, kNumParams},     // subharmonics off, Poly 1:1
        {28, kXfmAmt, kNumParams},       // Cross FM 0
        {29, kAmpDecay, kNumParams},     // Sustain 100 %, curves 0
        {30, kWaterSync, kNumParams},    // Water Sync Off
        {31, kChaosRate, kNumParams},    // source settings at default
        {32, kMacro1, kNumParams},       // macros at 0, routes Off
        {33, kProgPat, kNumParams},      // Chord Prog Off
        {34, kLoopOn, kNumParams},       // Loop Off
        {35, kBinOn, kNumParams},        // Binaural Off
        {36, kProgMode, kNumParams},     // Prog Mode Parallel
        {39, kCpuGuard, kNumParams},     // CPU Guard Off
        {40, kHorizon, kNumParams},      // Black Hole off
        {41, kXyX, kNumParams},          // the XY pad at rest (its routes are the project's own slots)
        {42, kSparks, kNumParams},       // Sparks at its default (50 %)
        {43, kLiveFirst, kNumParams},    // every live control at its default (no scene, Off)
        {44, kRhyFirst, kNumParams},     // every rhythm parameter off
        {45, kCosFirst, kNumParams},     // COSMOS Off, not muted
        {46, kMutDir, kNumParams},       // Mut Dir Random, Tide / Endless / Satellite off
        {47, kSubShape, kNumParams},     // Sub Shape Sine, filter envelope / Vel Bright / Key Track / VLFO Delay off
        {48, kDlyMode, kNumParams},      // Dly Mode Stereo, Dly Sat 0, Ens Mode Normal
        {49, kCityOn, kNumParams},       // CITY Off, not muted
        {52, kDuo, kNumParams},          // DUO Off, everything of it at its default
        {56, kPpRatio, kNumParams},      // PP Ratio 2 : 3 (the 1.66 Ping-Pong)
    };

    // Applies both tables to a project of schema v: setDefault(i) puts parameter i at its default.
    template <class SetDefault>
    static void resetOlder(uint32_t v, SetDefault&& setDefault)
    {
        for (const Reset& r : kResets)
            if (v < r.schema)
                for (int i = r.from; i < r.to; ++i) setDefault(i);
        for (const Reset& r : kLateResets)
            if (v < r.schema)
            {
                for (int i = r.from; i < r.to; ++i) setDefault(i);
                break;
            }
    }

    // The parameters a project of schema v does not have, set quietly (never a press, never a scene edit) when it
    // loads, once per load. quietDefault(i) puts parameter i at its default. Returns the schema the stored copy of
    // the project becomes (v when unchanged): a 1.74 project (52) gets the 1.75 parameters, same layout, so 53.
    // DUO Chords needs nothing although its list grew: the framework also stores the plain value and goes by it
    // when the two no longer agree. Older than 54: no modulation example (the copy keeps its schema: its scenes
    // use the 56-choice lists). keepShared: a preset for one engine of DUO (the shared values stay).
    template <class QuietDefault>
    static uint32_t loadDefaults(uint32_t v, bool keepShared, QuietDefault&& quietDefault)
    {
        uint32_t to = v;
        if (v == 52 && !keepShared)
        {
            for (int i = kDuoProg; i < kExample; ++i) quietDefault(i);
            to = 53;
        }
        if (v < 54) for (int i = kExample; i <= kExKeep; ++i) quietDefault(i);
        return to;
    }

    // A normalised value o of parameter i stored at schema v, as the normalised value of today's list. The
    // destination lists grew 41 -> 49 choices at schema 50 (Express 42 -> 49, POWER kept at 41), 49 -> 56 at 51
    // 56 -> 57 (Volume) at 54 and 57 -> 64 at 56 (1.80): a scene, a MUTATE history step or the example's backup saved
    // before is read through its old list.
    // 1.81 (schema 57): the program lists (Morph Target, Fav 1-8, BED Sound) grew from 201 to 209 programs and Chord
    // Bars from 4 to 5 choices: a scene saved before is read over the old count (older projects too: as 1.80 read them).
    // toNormalised(i, plain) = parameter i's normalised value of a plain one.
    template <class ToNormalised>
    static float oldDest(uint32_t v, int i, float o, ToNormalised&& toNormalised)
    {
        using nebula::Move;
        using mpc::dsp::clamp;
        if (v >= 57) return o;
        int n = 0;
        if (i == kMorphTgt || i == kBedProg || (i >= kFav1 && i <= kFav8)) n = kProgs180;
        else if (i == kDuoBars) n = 4;
        if (v >= 56 && n == 0) return o;
        const int mod = v >= 54 ? Move::kDest179 : v >= 51 ? Move::kDest175 : v >= 50 ? Move::kDest168 : Move::kDest167;
        const int ex = v >= 50 ? mod : Move::kDest167 + (v >= 47 ? 1 : 0);
        if (i >= kM1Src && i < kM1Src + 3 * Move::kSlots && (i - kM1Src) % 3 == 1) n = mod;
        else if (i >= kMac1DstA && i <= kMacLast && ((i - kMac1DstA) & 1) == 0) n = mod;
        else if (i >= kPrsDst1 && i < kPrsDst1 + 8 && ((i - kPrsDst1) & 1) == 0) n = ex;
        if (n == 0) return o;
        const int idx = clamp((int)std::lround(clamp(o, 0.0f, 1.0f) * (float)(n - 1)), 0, n - 1);   // the same choice
        return toNormalised(i, (float)idx);
    }
};
