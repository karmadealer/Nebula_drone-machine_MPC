// Nebula - the defaults of the parameters added after the first programs, which the factory programs are built
// from (the parameter definitions in NebulaParams.h take them too).
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// A base of class Nebula (Nebula.cpp), like the ids it extends. Data only; NebulaSetup.h fills the programs' tails
// from these tables (tailDef()).
#pragma once

#include "NebulaParams.h"

#include <cstddef>

struct NebulaParamDefaults : NebulaParamIds
{
    // Grain defaults (Mix, Size ms, Dens /s, Pitch, Spray, Spread, Reverse, Freeze).
    static constexpr float kGrainDef[kNumGrain] = {0.0f, 120.0f, 12.0f, 0.0f, 20.0f, 60.0f, 0.0f, 0.0f};
    // Strings defaults (Mix %, Decay s, Bright %, Spread %, Range, Detune %).
    static constexpr float kStrDef[kNumStr] = {0.0f, 8.0f, 50.0f, 70.0f, 1.0f, 15.0f};
    // Texture defaults (Mix %, slot, Pitch, Scan %, Pos %, Grain ms, Tone %, Width %).
    static constexpr float kTexDef[kNumTex] = {0.0f, 0.0f, 1.0f, 20.0f, 0.0f, 300.0f, 50.0f, 60.0f};
    // 1.61 Strum upgrades (Arp Pattern, Ratchet, Arp Chance, Accent, Human); at their defaults the
    // 1.60 strum runs unchanged.
    // Rhythm defaults (Step Gate 0, 1/16, 16 steps, Soft, Swing 50, Chance 100, Human 0, Seq Glide 20,
    // Euclid Off x3, Rotate 0, Duck 0, 1/4, Soft, Arp As Mode, Ratchet 0, Arp Chance 100, Accent 0,
    // Step 1..16 levels: an accented two-bar groove).
    static constexpr float kRhyDef[] = {0.0f, 4.0f, 16.0f, 0.0f, 50.0f, 100.0f, 0.0f, 20.0f,
                                        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                                        0.0f, 0.0f, 100.0f, 0.0f,
                                        100.0f, 0.0f, 60.0f, 0.0f, 100.0f, 0.0f, 60.0f, 30.0f,
                                        100.0f, 0.0f, 60.0f, 0.0f, 100.0f, 40.0f, 80.0f, 20.0f};
    static_assert(sizeof(kRhyDef) / sizeof(kRhyDef[0]) == (size_t)kNumRhy, "one default per rhythm parameter");
    // 1.62 Cosmos defaults (COSMOS Off, Level 70, Key 80, Width 70, Whistlers 40, Whistle Fall 2 s, Mag Chorus 30,
    // Chorus Rise 50, Pulsar 0, Pulsar Rate CP 1919, Euc Pulsar Off, Pulsar Tone 50, Hiss 25, Static 0, Tone 50).
    // the program tail holds: kRhyDef, then these.
    static constexpr float kCosDef[] = {0.0f, 70.0f, 80.0f, 70.0f, 40.0f, 2.0f, 30.0f, 50.0f,
                                        0.0f, 2.0f, 0.0f, 50.0f, 25.0f, 0.0f, 50.0f};
    static_assert(sizeof(kCosDef) / sizeof(kCosDef[0]) == (size_t)kNumCos, "one default per Cosmos parameter");
    // 1.64 extras defaults (Tide 10 min, Free; Endless 0, Rise, 20 s per octave, Glide; Satellite 0, 6 s, 40 %, 2 Oct).
    // 1.65 brass voice defaults (Sub Shape Sine; Flt Env Amt 0, Atk 300 ms, Fall 1.5 s, Sus 60 %, Bite 0; Vel Bright 0,
    // Key Track 0; VLFO Delay 0 s): appended to the same table (the tail goes on after the 1.64 extras).
    // 1.66 effects defaults (Dly Mode Stereo, Dly Sat 0, Ens Mode Normal): appended too.
    // 1.67 City defaults (CITY Off, Level 70, Scene Traffic, Tone 50, Event Rate 30, Event Mix 50, Distance 40,
    // Width 70): appended too (Mute City, live, is not in the tail).
    static constexpr float kX3Def[] = {10.0f, 0.0f, 0.0f, 0.0f, 20.0f, 0.0f, 0.0f, 6.0f, 40.0f, 1.0f,
                                       0.0f, 0.0f, 300.0f, 1500.0f, 60.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                       0.0f, 0.0f, 0.0f,
                                       0.0f, 70.0f, 0.0f, 50.0f, 30.0f, 50.0f, 40.0f, 70.0f};
    static_assert(sizeof(kX3Def) / sizeof(kX3Def[0]) == (size_t)kNumX3, "one default per 1.64 extra / 1.65 / 1.66 / 1.67 parameter");
    static constexpr float x4Def(int i) { return kX3Def[i - kX3First]; }   // 1.65: default of a brass-voice parameter (1.66: + effects)
    // 1.80 defaults (PP Ratio 1.5 = 2 : 3): the tail's third part.
    static constexpr float kX4Def[] = {1.5f};
    static_assert(sizeof(kX4Def) / sizeof(kX4Def[0]) == (size_t)kNumX4, "one default per 1.80 parameter");
    static float tailDef(int k)
    {
        return k < kNumRhy ? kRhyDef[k] : k < kNumRhy + kNumCos ? kCosDef[k - kNumRhy]
             : k < kNumRhy + kNumCos + kNumX3 ? kX3Def[k - kNumRhy - kNumCos] : kX4Def[k - kNumRhy - kNumCos - kNumX3];
    }
    // Late defaults (the programs are built before these parameters exist): Mono Bass Off, 120 Hz;
    // Pulse 0 %, 1/8, Sine, 50 %; Strum 0 %, Up, 1/4, 200 %; 1.31 filter LP, Flt2 Off, +1 oct, 0 %,
    // Series, Flt FM 0 %.
    static constexpr float kLateDef[] = {0.0f, 120.0f, 0.0f, 7.0f, 0.0f, 50.0f, 0.0f, 0.0f, 10.0f, 200.0f,
                                         0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                                         0.0f, 0.0f,    // 1.32 Shim Blend 0 %, Shim Mode Normal
                                         1.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.0f,    // 1.33 1/3 off, 1/4 off, 1:1, 1:1
                                         0.0f, 0.0f, 60.0f,    // 1.34 Cross FM 0 %, Pairs, Tone 60 %
                                         2000.0f, 100.0f, 0.0f, 0.0f,   // 1.35 Decay 2 s, Sustain 100 %, curves 0
                                         0.0f,     // 1.36 Water Sync Off
                                         0.2f, 0.2f, 300.0f, 50.0f, 0.8f, 0.0f,    // 1.37 sources
                                         0.0f, 0.0f, 0.0f, 0.0f,                   // 1.38 Macro 1-4 at 0
                                         0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,       // 1.38 macro routes Off / 0 %
                                         0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                         0.0f, 1.0f, 1500.0f,    // 1.39 Chord Prog Off, 2 bars, 1.5 s
                                         0.0f, 0.0f, 2.0f, 100.0f, 0.0f, 70.0f, 0.0f,    // 1.40 looper
                                         0.0f, 70.0f,    // 1.41 Binaural Off, 3D Depth 70 %
                                         0.0f,           // 1.42 Prog Mode Parallel
                                         0.0f,           // 1.49 CPU Guard Off
                                         0.0f, 0.0f, -12.0f, 20.0f,    // 1.53 Horizon 0 %, COLLAPSE, Redshift -12 st, Fall Time 20 s
                                         0.0f, 0.0f,                   // 1.57 XY X / XY Y at rest (0 %: no route moves)
                                         50.0f};                       // 1.59 Sparks 50 % (sparse)
    static_assert(sizeof(kLateDef) / sizeof(kLateDef[0]) == (size_t)kNumLate, "one default per late parameter");
    // Water defaults (WATER, Level %, Scene, Depth %, Drop Source, Density %, Notes, Scene Amt %,
    // Bed, Bed Level %, Waves %, Wave Period s, Abyss %, Sonar %, Submerge %, Width %).
    static constexpr float kWaterDef[kNumWater] = {0.0f, 70.0f, 0.0f, 0.0f, 1.0f, 35.0f, 1.0f, 50.0f,
                                                   1.0f, 40.0f, 0.0f, 9.0f, 0.0f, 0.0f, 0.0f, 70.0f};
};
