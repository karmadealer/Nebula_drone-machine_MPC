// Nebula FX - the Nebula space as an insert effect for any MPC track. By KD.
//
// SPDX-License-Identifier: MIT
//
// Nebula FX reuses Nebula's own DSP blocks by including its headers from plugins/Nebula/src
// (NebulaFx.h: ensemble, delay, shimmer reverb Classic/Lush + Freeze, 2x tape, limiter;
// NebulaEvolve.h: deterministic evolution lanes; NebulaMove.h: LFO shapes). Nothing is copied
// or forked: a change there is a change to Nebula too (and must keep Nebula bit-exact).
//
// Signal flow (stereo in, stereo out; effects get no MIDI on the MPC):
//
//   in --+-------------------------------------------------------------- dry ---+
//        |                                                                      |
//        +-> Input gain -> Low Cut (HP 20-500 Hz) -> Air (5 kHz shelf)          |
//            -> [Grain] -> [Strings]                                              |
//            -> Tape (drive; Quality High = 2x oversampled) -> DC blocker      |
//            -> Wow (short modulated delay) -> Ensemble                         |
//            -> Delay (sync / free, filtered feedback)                          |
//            -> Shimmer reverb (Classic / Lush, Shim Intvl, Bloom, Freeze)      |
//            -> Width (M/S) -> DC blocker ------------------------------ wet --+-> Dry/Wet
//                                                       -> Output gain -> limiter -> safety clip
//
// Evolution engine (as in Nebula): 8 slow lanes (NebulaEvolve.h) move Size, Shimmer, Bloom,
// Ensemble depth, Delay feedback, Air, Damping and Width around their knob values, scaled by
// Evo Depth; Evo Speed sets the segment length (120 s .. 2 s); Randomness blends a smooth
// orbit with a random path; CAPTURE stores the evolution position, RECALL returns to it,
// RE-EVOLVE starts a new variation (blended by Variation); Orbit locks the evolution to the
// song position while the MPC plays; Evo Freeze stops the evolution clock. Every jump glides
// (~1.5 s). The evolution state is saved with the project (extra state).
//
// 1.2 EVO SYNC (params appended after Quality): Evo Sync On = one evolution segment per Evo Div
// bars of the MPC tempo (120 BPM if none) instead of Evo Speed. While the MPC plays, the
// evolution time IS the song position over the division (same bar = same evolution, whatever
// the block size; start / locate / loop glide, tempo changes are continuous); stopped, it runs
// on at the synced rate from where it is. RECALL / RE-EVOLVE still change the variation; while
// playing synced the position follows the song (as with Orbit). Orbit, when on and playing,
// keeps priority: it wraps the evolution into Orbit Len bars, with Orbit Len / Evo Div segments
// per orbit (at least 2). Evo Sync is not part of the programs (like Quality): a program change
// keeps it. Default Off = bit-exact 1.1.0; projects saved before 1.2 (extra state schema 1) load Off.
//
// 1.2.1 CPU (same output bit for bit as 1.2.0): the block runs in segments between control ticks,
// stage by stage (TapeHi vectorised across time in High), per-tick / per-block coefficient maths
// cached on bitwise-equal inputs, Lush line LFOs and shifter windows in vectorisable loops.
//
// 1.3 PROGRAM MORPH (../../Nebula/src/NebulaMorph.h; params appended after Evo Div): Morph Target =
// a factory program (B), Morph = 0..100 % from the knob values (A, never written) towards it.
// Continuous parameters are read through pv() (= get() while Morph is 0: bit-exact 1.2.1) and,
// while Morph moves or is above 0, again at every 128-sample tick (block-size independent).
// Discrete ones stay A. Not program values (a program change keeps them). Schema < 3 loads Morph 0.
//
// 1.4 GRAIN (../../Nebula/src/NebulaGrain.h, Nebula 1.15's GrainCloud, shared not forked; params
// appended after Morph, same ids as Nebula): a granular cloud fed from the effect input after
// Input / Low Cut / Air and before the tape, so the grains go through tape, wow, ensemble, delay
// and reverb like the input does (the space blurs them into a cloud; the same spot as in Nebula,
// before its tape). Grain Mix is an equal-power dry / cloud balance inside the wet chain.
// Grain Mix 0 (default, every 1.0-1.3 program) = stage skipped: bit-exact 1.3.0. The ring is
// recorded only while the stage runs; Grain Freeze stops recording (the cloud plays what it
// holds). Grain values of the programs are applied when a program change (an in-order write of
// params 0..Evo Freeze) reaches Evo Freeze (parameterChanged), as Nebula does with Colour /
// Grain. Morph: Grain Mix / Size / Dens / Spray / Spread / Reverse morph; Pitch / Freeze stay A.
// Schema < 4 (projects before 1.4) loads Grain off.
//
// 1.5 SPECTRAL FREEZE (../../Nebula/src/NebulaSpectral.h, shared with Nebula 1.16; Freeze Mode
// appended after Grain Freeze): Classic = the reverb freeze (default, bit-exact 1.4.0). Spectral =
// Freeze captures the magnitude spectrum of the reverb's wet output (0.37 s) and resynthesises it
// endlessly with random phases (STFT overlap-add): no loop, no slow beat, no fade. The live reverb
// keeps running underneath (the input keeps entering it); the spectral layer glides in over 0.6 s;
// Freeze off glides the live reverb back while the spectral layer decays like a tail (Size decay
// time). Not a program value (a program change keeps it), not morphed; zero cost unless frozen in
// Spectral. Schema < 5 (projects before 1.5) loads Classic.
//
// 1.6 EVO GRAIN (switch appended after Freeze Mode, default Off = bit-exact 1.5.0): the evolution
// moves the Grain stage lightly: Grain Mix x (1 + 0.5 x lane 3 x Evo Depth) (never opens a cloud
// at Grain Mix 0, never below half the knob) and Grain Spray + 0.3 x lane 6 x Evo Depth, set on
// the 128-sample control tick before the stage latches (block-size independent). A program value
// (programs 0-24 Off, 25-27 On; applied with the Grain values); not morphed (discrete).
// Schema < 6 (projects before 1.6) loads Off.
//
// 1.7 STRINGS (../../Nebula/src/NebulaStrings.h, Nebula 1.18's SympStrings, shared not forked; Root,
// Scale and the six Str params appended after Evo Grain, same ids / ranges as Nebula): a bank of
// sympathetic strings (Karplus-Strong loops, Eco 6 / Normal 10 / High 16) excited by the effect
// input after Input / Low Cut / Air / Grain and before the tape, so the strings ring into tape, wow,
// ensemble, delay and reverb (the space). Tuned to Root / Scale (Equal temperament; Free = root,
// 2nd, 4th, 5th) from octave 3 over Str Range. Str Mix 0 (default, every 1.0-1.6 program) = stage
// skipped: bit-exact 1.6.0. Str values are program values (strProg_, applied with the Grain ones);
// Root / Scale are NOT (the song key: a program change keeps it, like Quality). Morph: Str Mix /
// Decay / Bright / Spread / Detune morph; Str Range / Root / Scale stay A. Schema < 7 loads off.
//
// Safety: every feedback path is limited (delay <= 95 % with fbLimit, shimmer <= 45 % and off
// while frozen, reverb loop gains < 1 except Freeze = lossless with no input), DC blocker on
// the wet path, stereo-linked limiter at -1.5 dBFS and a final soft clip, non-finite samples
// zeroed. Dry/Wet 0 % passes the input unchanged (bit-exact below the limiter threshold).
//
// Quality (as in Nebula): Eco = Classic reverb (Lush crossfades out), Normal, High = tape run
// 2x oversampled (31 samples of latency on the wet path; the dry path is delayed by the same
// amount while High is on, crossfaded over 30 ms, so Dry/Wet stays phase-aligned).

#include "mpc_plugin.h"
#include "dsp/math.h"
#include "dsp/biquad.h"
#include "dsp/onepole.h"
#include "dsp/smoother.h"
#include "dsp/tempo.h"
#include "dsp/delay_line.h"

#include "../../src/NebulaFx.h"
#include "../../src/NebulaEvolve.h"
#include "../../src/NebulaMove.h"
#include "../../src/NebulaMorph.h"
#include "../../src/NebulaGrain.h"
#include "../../src/NebulaSpectral.h"
#include "../../src/NebulaStrings.h"
#include "../../src/NebulaText.h"     // 1.8: talking value texts (formatValue only)

#include <algorithm>
#include <array>
#include <atomic>
#include <initializer_list>
#include <utility>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace mpc::dsp;
using nebula::EvoLanes;
using nebula::Move;

class NebulaFX : public mpc::Plugin
{
public:
    // Parameter ids and order are PERMANENT; append new parameters at the end.
    // The first 16 are the Program Mode Q-Links (the most performative controls).
    enum Params
    {
        kOutput = 0,  // dB, master output (parameter 0: harmless, nudged by the host)
        kDryWet,      // % processed signal
        kInput,       // dB into the effect chain (drives the tape)
        kRevMix,      // % reverb inside the chain (equal power)
        kSize,        // % reverb size / decay (1.2 .. 29 s)
        kShimmer,     // % shimmer (pitch-shifted feedback in the reverb)
        kBloom,       // % slow diffusion swell
        kFreeze,      // latch: reverb holds its tail forever, no new input
        kDlyMix,      // % delay
        kDlyFb,       // % delay feedback (<= 95 %, soft-limited)
        kEnsMix,      // % ensemble chorus
        kDrive,       // % tape saturation
        kEvoDepth,    // % how far the evolution moves the FX
        kEvoSpeed,    // % evolution speed (segment 120 s .. 2 s)
        kAir,         // % 5 kHz high shelf (0 .. +8 dB)
        kLowCut,      // Hz high-pass at the chain input
        // ---- detail ----
        kRevPre,      // ms reverb pre-delay
        kRevDamp,     // % reverb high damping
        kRevMode,     // Classic / Lush
        kShimInt,     // shimmer interval +12 / +7 / +19 / -12 (Lush only)
        kDlySync,     // delay tempo sync
        kDlyDiv,      // delay note division (sync on)
        kDlyTime,     // ms delay time (sync off)
        kDlyTone,     // Hz low-pass in the delay feedback
        kEnsDepth,    // % ensemble modulation depth
        kWow,         // % tape wow + flutter (pitch wobble)
        kWidth,       // % stereo width of the wet signal
        kRandomness,  // % 0 = smooth periodic orbit, 100 = random path
        kVariation,   // % how far RE-EVOLVE moves from the original path
        kOrbit,       // lock the evolution to the song position while playing
        kOrbitLen,    // orbit length in bars
        kEvoFreeze,   // stop the evolution clock
        // ---- not in programs (performance buttons, CPU setting) ----
        kCapture,     // every press: store the evolution position
        kRecall,      // every press: return to the stored position
        kReEvolve,    // every press: new variation of the evolution path
        kQuality,     // Eco / Normal / High
        // ---- 1.2 evolution tempo sync (not in programs; default Off = free-running, bit-exact) ----
        kEvoSync,     // Off = Evo Speed / On = one segment per Evo Div bars of the MPC tempo
        kEvoDiv,      // segment length in bars when synced
        // ---- 1.3 Program Morph (not in programs; Morph 0 = bit-exact 1.2.1) ----
        kMorphTgt,    // factory program to morph towards (B)
        kMorph,       // % of the way from the current settings (A) to the target program (B)
        // ---- 1.4 Grain (program values via grainProg_; Grain Mix 0 = stage off, bit-exact 1.3) ----
        kGrainMix,    // % dry / grain cloud balance (equal power; 0 = off)
        kGrainSize,   // ms grain length 20-500
        kGrainDens,   // grains per second 1-40
        kGrainPitch,  // 0 / +12 / +7 / -12 st / Random (one of these per grain)
        kGrainSpray,  // % start position jitter: up to 1 s further back
        kGrainSprd,   // % Grain Spread: random stereo position of each grain
        kGrainRev,    // % Reverse: share of grains played backwards
        kGrainFrz,    // Grain Freeze: stop recording, the cloud plays what it holds
        // ---- 1.5 Spectral Freeze (not in programs; default Classic = bit-exact 1.4) ----
        kFreezeMode,  // Freeze Mode: Classic (reverb loop) / Spectral (random-phase resynthesis)
        // ---- 1.6 (program value via evoGrainProg_; default Off = bit-exact 1.5) ----
        kEvoGrain,    // the evolution moves Grain Mix / Spray
        // ---- 1.7 Strings (Str values via strProg_; Root / Scale not in programs; Str Mix 0 = off) ----
        kRoot,        // key of the strings: C .. B (not a program value)
        kScale,       // Free / Minor / Dorian / Phrygian / Lydian / Min Pent (not a program value)
        kStrMix,      // % dry / strings balance (0 = off)
        kStrDecay,    // s T60 of each string at its pitch, 1-30
        kStrBright,   // % loss low-pass: dark .. bright
        kStrSpread,   // % stereo spread of the bank
        kStrRange,    // 1 / 2 / 3 octaves of strings from the root in octave 3
        kStrDetune,   // % fixed per-string mistuning, up to +-12 ct
        kNumParams
    };
    static constexpr int kNumProg = kCapture;   // programs set indices 0 .. kEvoFreeze

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Nebula FX";
        i.vendor = "KD";
        i.uniqueId = MPC_FOURCC('K', 'A', 'E', '4');   // == "uid" in plugin.json (never Nebula's KVZT)
        i.version = 1900;                             // 1.9.0
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.tailSamples = 0;                            // unknown: up to ~30 s, Freeze = endless
        return i;
    }

    NebulaFX() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        addParam(floatParam ("output",   "Output",      -24.0f, 6.0f, 0.0f, "dB", 1));
        addParam(floatParam ("drywet",   "Dry/Wet",     0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("input",    "Input",       -24.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam ("revmix",   "Rev Mix",     0.0f, 100.0f, 60.0f, "%", 0));
        addParam(floatParam ("size",     "Size",        0.0f, 100.0f, 65.0f, "%", 0));
        addParam(floatParam ("shimmer",  "Shimmer",     0.0f, 100.0f, 20.0f, "%", 0));
        addParam(floatParam ("bloom",    "Bloom",       0.0f, 100.0f, 40.0f, "%", 0));
        addParam(boolParam  ("freeze",   "Freeze",      false));
        addParam(floatParam ("dlymix",   "Dly Mix",     0.0f, 100.0f, 15.0f, "%", 0));
        addParam(floatParam ("dlyfb",    "Dly Fdbk",    0.0f, 95.0f, 40.0f, "%", 0));
        addParam(floatParam ("ensmix",   "Ens Mix",     0.0f, 100.0f, 30.0f, "%", 0));
        addParam(floatParam ("drive",    "Tape Drive",  0.0f, 100.0f, 10.0f, "%", 0));
        addParam(floatParam ("evodepth", "Evo Depth",   0.0f, 100.0f, 35.0f, "%", 0));
        addParam(floatParam ("evospeed", "Evo Speed",   0.0f, 100.0f, 30.0f, "%", 0));
        addParam(floatParam ("air",      "Air",         0.0f, 100.0f, 30.0f, "%", 0));
        addParam(logParam   ("lowcut",   "Low Cut",     20.0f, 500.0f, 40.0f, "Hz", 0));
        addParam(floatParam ("revpre",   "Rev Pre",     0.0f, 250.0f, 25.0f, "ms", 0));
        addParam(floatParam ("revdamp",  "Rev Damp",    0.0f, 100.0f, 35.0f, "%", 0));
        addParam(choiceParam("revmode",  "Rev Mode",    {"Classic", "Lush"}, 1));
        addParam(choiceParam("shimint",  "Shim Intvl",  {"+12", "+7", "+19", "-12"}, 0));
        addParam(boolParam  ("dlysync",  "Dly Sync",    true));
        addParam(choiceParam("dlydiv",   "Dly Div",     divisionNames(), 9));   // 1/8D
        addParam(logParam   ("dlytime",  "Dly Time",    10.0f, 2000.0f, 450.0f, "ms", 0));
        addParam(logParam   ("dlytone",  "Dly Tone",    500.0f, 12000.0f, 3500.0f, "Hz", 0));
        addParam(floatParam ("ensdepth", "Ens Depth",   0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("wow",      "Wow",         0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("width",    "Width",       0.0f, 150.0f, 100.0f, "%", 0));
        addParam(floatParam ("random",   "Randomness",  0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("variation","Variation",   0.0f, 100.0f, 50.0f, "%", 0));
        addParam(boolParam  ("orbit",    "Orbit",       false));
        addParam(choiceParam("orbitlen", "Orbit Len",   {"4 bars", "8 bars", "12 bars", "16 bars",
                                                         "24 bars", "32 bars", "48 bars", "64 bars"}, 1));
        addParam(boolParam  ("evofreeze","Evo Freeze",  false));
        addParam(boolParam  ("capture",  "CAPTURE",     false));
        addParam(boolParam  ("recall",   "RECALL",      false));
        addParam(boolParam  ("reevolve", "RE-EVOLVE",   false));
        addParam(choiceParam("quality",  "Quality",     {"Eco", "Normal", "High"}, kQNormal));
        addParam(boolParam  ("evosync",  "Evo Sync",    false));
        addParam(choiceParam("evodiv",   "Evo Div",     {"1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars",
                                                         "16 bars", "32 bars"}, 5));   // 16 bars ~ Evo Speed 30 %
        // Factory programs: indices 0 .. kEvoFreeze only, so a program change never presses
        // CAPTURE / RECALL / RE-EVOLVE and keeps the instance's Quality. Freeze is part of the
        // program range and every program sets it Off (a new program starts unfrozen).
        prog("Nebula Space", {});
        prog("Infinite Pad", {{kDryWet, 70}, {kRevMix, 75}, {kSize, 90}, {kShimmer, 30}, {kBloom, 70},
                              {kEnsMix, 50}, {kEvoDepth, 40}, {kEvoSpeed, 20}, {kRevDamp, 30}, {kRevPre, 60},
                              {kDlyMix, 10}, {kOutput, -1.5f}});
        prog("Shimmer Halo", {{kDryWet, 55}, {kRevMix, 65}, {kSize, 80}, {kShimmer, 70}, {kBloom, 60},
                              {kAir, 50}, {kLowCut, 120}, {kEvoDepth, 45}, {kOutput, -1.0f}});
        prog("Frozen Hall",  {{kDryWet, 65}, {kRevMix, 80}, {kSize, 100}, {kShimmer, 10}, {kBloom, 80},
                              {kRevDamp, 50}, {kRevPre, 80}, {kEvoDepth, 20}, {kDlyMix, 0}, {kOutput, -2.0f}});
        prog("Tape Memory",  {{kDryWet, 55}, {kDrive, 50}, {kWow, 40}, {kAir, 0}, {kRevDamp, 65},
                              {kRevMix, 40}, {kSize, 50}, {kShimmer, 0}, {kDlyMix, 25}, {kDlyFb, 45},
                              {kDlyTone, 2000}, {kEnsMix, 20}, {kRevMode, 0}});
        prog("Echo Drift",   {{kDryWet, 45}, {kDlyMix, 45}, {kDlyFb, 65}, {kDlyDiv, 12}, {kDlyTone, 3000},
                              {kRevMix, 35}, {kSize, 55}, {kShimmer, 10}, {kEnsMix, 30}, {kEvoDepth, 50},
                              {kEvoSpeed, 40}});
        prog("Fifth Cathedral", {{kDryWet, 60}, {kShimInt, 1}, {kShimmer, 55}, {kSize, 95}, {kBloom, 70},
                              {kRevMix, 70}, {kRevPre, 100}, {kAir, 40}, {kEvoDepth, 30}, {kOutput, -1.5f}});
        prog("Dark Abyss",   {{kDryWet, 60}, {kShimInt, 3}, {kShimmer, 45}, {kRevDamp, 70}, {kAir, 0},
                              {kLowCut, 30}, {kSize, 85}, {kDrive, 25}, {kRevMix, 70}, {kEnsMix, 20},
                              {kOutput, -1.0f}});

        // 1.1.0 sound bank: programs 8.. by use (DRUMS / VOX / SYNTH / MASTER / FX). Appended only:
        // programs 0-7 above are unchanged. Output trims level-match each one to "Nebula Space"
        // (fxtest: drum loop, pink noise, 220 Hz sine within +-1.5 dB). MASTER keeps Dry/Wet <= 25 %.
        //   DRUMS: short spaces that glue a kit without washing it out.
        prog("DRUMS Room Glue",   {{kDryWet, 30}, {kRevMix, 55}, {kSize, 22}, {kShimmer, 0}, {kBloom, 10},
                                   {kRevPre, 8}, {kRevDamp, 50}, {kDlyMix, 0}, {kEnsMix, 0}, {kDrive, 20},
                                   {kAir, 20}, {kLowCut, 90}, {kEvoDepth, 10}, {kWidth, 110}, {kOutput, 1.0f}});
        prog("DRUMS Tape Crush",  {{kDryWet, 50}, {kInput, 0}, {kDrive, 60}, {kWow, 12}, {kRevMix, 30},
                                   {kSize, 18}, {kShimmer, 0}, {kBloom, 0}, {kRevDamp, 70}, {kDlyMix, 0},
                                   {kEnsMix, 0}, {kAir, 0}, {kLowCut, 50}, {kEvoDepth, 10}, {kOutput, 1.7f}});
        prog("DRUMS Shimmer Gate",{{kDryWet, 40}, {kRevMix, 60}, {kSize, 30}, {kShimmer, 50}, {kBloom, 0},
                                   {kRevPre, 40}, {kRevDamp, 30}, {kLowCut, 120}, {kAir, 40}, {kDlyMix, 0},
                                   {kEnsMix, 10}, {kEvoDepth, 20}, {kOutput, 1.7f}});
        //   VOX: plate-like, slapback, halo.
        prog("VOX Plate",         {{kDryWet, 35}, {kRevMix, 60}, {kSize, 45}, {kShimmer, 0}, {kBloom, 20},
                                   {kRevPre, 30}, {kRevDamp, 25}, {kAir, 40}, {kLowCut, 90}, {kDlyMix, 8},
                                   {kEnsMix, 15}, {kDrive, 5}, {kEvoDepth, 15}, {kOutput, 1.5f}});
        prog("VOX Slapback",      {{kDryWet, 40}, {kDlyMix, 50}, {kDlyFb, 15}, {kDlySync, 0}, {kDlyTime, 110},
                                   {kDlyTone, 4000}, {kRevMix, 25}, {kSize, 30}, {kShimmer, 0}, {kBloom, 0},
                                   {kDrive, 20}, {kWow, 10}, {kEnsMix, 0}, {kLowCut, 70}, {kEvoDepth, 10}, {kOutput, 2.0f}});
        prog("VOX Halo",          {{kDryWet, 45}, {kRevMix, 65}, {kSize, 75}, {kShimmer, 40}, {kBloom, 50},
                                   {kRevPre, 80}, {kLowCut, 100}, {kAir, 45}, {kDlyMix, 25}, {kDlyDiv, 10},
                                   {kEnsMix, 25}, {kEvoDepth, 30}, {kOutput, 1.5f}});
        //   SYNTH: wide ensemble, dub delay, frozen pad (press Freeze to hold it).
        prog("SYNTH Wide Ensemble",{{kDryWet, 60}, {kEnsMix, 80}, {kEnsDepth, 70}, {kWidth, 140}, {kRevMix, 35},
                                   {kSize, 50}, {kShimmer, 0}, {kBloom, 30}, {kDlyMix, 10}, {kAir, 30},
                                   {kEvoDepth, 40}, {kEvoSpeed, 25}});
        prog("SYNTH Dub Delay",   {{kDryWet, 50}, {kDlyMix, 60}, {kDlyFb, 75}, {kDlyDiv, 10}, {kDlyTone, 1500},
                                   {kDrive, 35}, {kWow, 20}, {kRevMix, 30}, {kSize, 60}, {kShimmer, 0},
                                   {kLowCut, 40}, {kAir, 0}, {kEvoDepth, 45}, {kEnsMix, 10}, {kOutput, 1.5f}});
        prog("SYNTH Frozen Pad",  {{kDryWet, 75}, {kRevMix, 85}, {kSize, 100}, {kShimmer, 25}, {kBloom, 90},
                                   {kRevDamp, 45}, {kRevPre, 50}, {kEnsMix, 40}, {kEvoDepth, 35},
                                   {kEvoSpeed, 15}, {kDlyMix, 5}, {kOutput, -5.3f}});
        //   MASTER: subtle, mostly dry (Dry/Wet <= 25 %).
        prog("MASTER Subtle Air", {{kDryWet, 15}, {kAir, 60}, {kRevMix, 20}, {kSize, 30}, {kShimmer, 0},
                                   {kBloom, 10}, {kDlyMix, 0}, {kEnsMix, 0}, {kDrive, 5}, {kLowCut, 200},
                                   {kEvoDepth, 5}, {kWidth, 110}, {kOutput, 0.4f}});
        prog("MASTER Wide Tape",  {{kDryWet, 25}, {kDrive, 35}, {kWow, 5}, {kWidth, 130}, {kEnsMix, 30},
                                   {kEnsDepth, 25}, {kRevMix, 15}, {kSize, 25}, {kShimmer, 0}, {kBloom, 0},
                                   {kDlyMix, 0}, {kAir, 25}, {kLowCut, 80}, {kEvoDepth, 5}, {kOutput, 1.0f}});
        //   FX: made to be frozen / to drift.
        prog("FX Infinite Freeze",{{kDryWet, 85}, {kRevMix, 100}, {kSize, 100}, {kShimmer, 40}, {kShimInt, 2},
                                   {kBloom, 100}, {kRevPre, 0}, {kRevDamp, 40}, {kDlyMix, 0}, {kEnsMix, 30},
                                   {kEvoDepth, 50}, {kAir, 35}, {kOutput, -6.5f}});
        prog("FX Evolving Drift", {{kDryWet, 60}, {kEvoDepth, 70}, {kEvoSpeed, 60}, {kRandomness, 80},
                                   {kVariation, 70}, {kDlyMix, 10}, {kDlyFb, 35}, {kDlyDiv, 13}, {kWow, 20},
                                   {kEnsMix, 40}, {kShimmer, 20}, {kShimInt, 1}, {kRevMix, 50}, {kSize, 70}, {kOutput, -0.5f}});

        // 1.4 Grain programs (21..): appended, level-matched like the 1.1 bank (fxtest section 7).
        // Grain values (indices >= kGrainMix) go to grainProg_; every program starts Grain Freeze Off.
        prog("DRUMS Grain Scatter",{{kDryWet, 45}, {kRevMix, 40}, {kSize, 30}, {kShimmer, 0}, {kBloom, 10},
                                   {kRevPre, 15}, {kRevDamp, 45}, {kDlyMix, 0}, {kEnsMix, 10}, {kDrive, 15},
                                   {kLowCut, 80}, {kAir, 30}, {kEvoDepth, 15}, {kWidth, 120},
                                   {kGrainMix, 50}, {kGrainSize, 60}, {kGrainDens, 24}, {kGrainPitch, 0},
                                   {kGrainSpray, 55}, {kGrainSprd, 100}, {kGrainRev, 25}, {kOutput, 1.2f}});
        prog("VOX Grain Choir",   {{kDryWet, 45}, {kRevMix, 60}, {kSize, 70}, {kShimmer, 15}, {kBloom, 50},
                                   {kRevPre, 60}, {kLowCut, 110}, {kAir, 40}, {kDlyMix, 10}, {kEnsMix, 35},
                                   {kEvoDepth, 30},
                                   {kGrainMix, 40}, {kGrainSize, 220}, {kGrainDens, 12}, {kGrainPitch, 1},
                                   {kGrainSpray, 35}, {kGrainSprd, 85}, {kGrainRev, 0}, {kOutput, 1.6f}});
        prog("SYNTH Grain Cloud", {{kDryWet, 65}, {kRevMix, 55}, {kSize, 70}, {kShimmer, 20}, {kBloom, 50},
                                   {kRevPre, 40}, {kEnsMix, 40}, {kDlyMix, 10}, {kEvoDepth, 40}, {kEvoSpeed, 20},
                                   {kGrainMix, 50}, {kGrainSize, 300}, {kGrainDens, 10}, {kGrainPitch, 0},
                                   {kGrainSpray, 70}, {kGrainSprd, 90}, {kGrainRev, 30}, {kOutput, -0.5f}});
        prog("FX Reverse Grains", {{kDryWet, 70}, {kRevMix, 75}, {kSize, 90}, {kShimmer, 25}, {kShimInt, 3},
                                   {kBloom, 80}, {kRevDamp, 50}, {kDlyMix, 0}, {kEnsMix, 30}, {kAir, 20},
                                   {kEvoDepth, 45},
                                   {kGrainMix, 55}, {kGrainSize, 420}, {kGrainDens, 6}, {kGrainPitch, 3},
                                   {kGrainSpray, 60}, {kGrainSprd, 75}, {kGrainRev, 80}, {kOutput, -4.1f}});
        // 1.6 Evo Grain programs (25..): the evolution moves Grain Mix / Spray; level-matched.
        prog("SYNTH Breathing Grains", {{kDryWet, 65}, {kRevMix, 55}, {kSize, 75}, {kShimmer, 15}, {kBloom, 55},
                                   {kRevPre, 40}, {kEnsMix, 35}, {kDlyMix, 10}, {kEvoDepth, 70}, {kEvoSpeed, 35},
                                   {kGrainMix, 45}, {kGrainSize, 240}, {kGrainDens, 12}, {kGrainPitch, 0},
                                   {kGrainSpray, 50}, {kGrainSprd, 90}, {kGrainRev, 20}, {kEvoGrain, 1}, {kOutput, -0.5f}});
        prog("VOX Drifting Grains", {{kDryWet, 45}, {kRevMix, 60}, {kSize, 65}, {kShimmer, 10}, {kBloom, 45},
                                   {kRevPre, 60}, {kLowCut, 110}, {kAir, 35}, {kDlyMix, 10}, {kEnsMix, 30},
                                   {kEvoDepth, 60}, {kEvoSpeed, 25},
                                   {kGrainMix, 40}, {kGrainSize, 180}, {kGrainDens, 14}, {kGrainPitch, 2},
                                   {kGrainSpray, 40}, {kGrainSprd, 80}, {kGrainRev, 10}, {kEvoGrain, 1}, {kOutput, 1.5f}});
        prog("FX Grain Tides",    {{kDryWet, 70}, {kRevMix, 70}, {kSize, 85}, {kShimmer, 20}, {kBloom, 70},
                                   {kRevDamp, 45}, {kDlyMix, 0}, {kEnsMix, 30}, {kAir, 20}, {kEvoDepth, 85},
                                   {kEvoSpeed, 45}, {kRandomness, 60},
                                   {kGrainMix, 55}, {kGrainSize, 360}, {kGrainDens, 8}, {kGrainPitch, 3},
                                   {kGrainSpray, 55}, {kGrainSprd, 80}, {kGrainRev, 50}, {kEvoGrain, 1}, {kOutput, -3.0f}});
        // 1.7 Strings programs (28..): sympathetic strings in the key set by Root / Scale (kept across
        // program changes); level-matched like the 1.1 bank (fxtest section 7).
        prog("DRUMS Ringing Strings", {{kDryWet, 40}, {kRevMix, 45}, {kSize, 35}, {kShimmer, 0}, {kBloom, 15},
                                   {kRevPre, 15}, {kRevDamp, 45}, {kDlyMix, 0}, {kEnsMix, 10}, {kDrive, 15},
                                   {kLowCut, 70}, {kAir, 30}, {kEvoDepth, 15}, {kWidth, 115},
                                   {kStrMix, 55}, {kStrDecay, 5.0f}, {kStrBright, 75}, {kStrSpread, 90}, {kStrRange, 1},
                                   {kStrDetune, 10}, {kOutput, 1.4f}});
        prog("VOX String Halo",   {{kDryWet, 45}, {kRevMix, 60}, {kSize, 70}, {kShimmer, 15}, {kBloom, 50},
                                   {kRevPre, 60}, {kLowCut, 110}, {kAir, 40}, {kDlyMix, 10}, {kEnsMix, 30},
                                   {kEvoDepth, 30},
                                   {kStrMix, 45}, {kStrDecay, 12.0f}, {kStrBright, 60}, {kStrSpread, 80}, {kStrRange, 1},
                                   {kStrDetune, 20}, {kOutput, 2.0f}});
        prog("SYNTH Sympathy",    {{kDryWet, 65}, {kRevMix, 55}, {kSize, 75}, {kShimmer, 10}, {kBloom, 55},
                                   {kRevPre, 40}, {kEnsMix, 35}, {kDlyMix, 10}, {kEvoDepth, 35}, {kEvoSpeed, 20},
                                   {kStrMix, 60}, {kStrDecay, 20.0f}, {kStrBright, 40}, {kStrSpread, 70}, {kStrRange, 2},
                                   {kStrDetune, 30}, {kOutput, 0.0f}});

        // 1.3 Program Morph (appended after the programs were defined: the target choices are
        // their names). Not program values: a program change keeps Morph and its target.
        addParam(choiceParam("morphtgt", "Morph Target", progNames_, 0));
        addParam(floatParam ("morph",    "Morph",       0.0f, 100.0f, 0.0f, "%", 0));
        // 1.4 Grain (appended after Morph; same ids and ranges as Nebula 1.15). Defaults = kGrainDef.
        addParam(floatParam ("grainmix",  "Grain Mix",   0.0f, 100.0f, kGrainDef[0], "%", 0));
        addParam(logParam   ("grainsize", "Grain Size",  20.0f, 500.0f, kGrainDef[1], "ms", 0));
        addParam(logParam   ("graindens", "Grain Dens",  1.0f, 40.0f, kGrainDef[2], "/s", 1));
        addParam(choiceParam("grainpitch","Grain Pitch", {"0 st", "+12 st", "+7 st", "-12 st", "Random"}, (int)kGrainDef[3]));
        addParam(floatParam ("grainspray","Grain Spray", 0.0f, 100.0f, kGrainDef[4], "%", 0));
        addParam(floatParam ("grainsprd", "Grain Spread", 0.0f, 100.0f, kGrainDef[5], "%", 0));
        addParam(floatParam ("grainrev",  "Reverse",     0.0f, 100.0f, kGrainDef[6], "%", 0));
        addParam(boolParam  ("grainfrz",  "Grain Freeze", kGrainDef[7] != 0.0f));
        // 1.5 Freeze Mode (appended after Grain; not a program value, like Quality).
        addParam(choiceParam("freezemode", "Freeze Mode", {"Classic", "Spectral"}, 0));
        // 1.6 Evo Grain (appended; Off = bit-exact 1.5). Program value (evoGrainProg_), not morphed.
        addParam(boolParam  ("evograin",  "Evo Grain",   false));
        // 1.7 Strings (appended; same ids / ranges / choice lists as Nebula 1.18). Defaults = kStrDef:
        // Str Mix 0 = off (bit-exact 1.6). Root / Scale: the key, not program values.
        addParam(choiceParam("root",      "Root",        {"C", "C#", "D", "D#", "E", "F", "F#", "G",
                                                          "G#", "A", "A#", "B"}, 0));
        addParam(choiceParam("scale",     "Scale",       {"Free", "Minor", "Dorian", "Phrygian",
                                                          "Lydian", "Min Pent"}, 0));
        addParam(floatParam ("strmix",    "Str Mix",     0.0f, 100.0f, kStrDef[0], "%", 0));
        addParam(logParam   ("strdecay",  "Str Decay",   1.0f, 30.0f, kStrDef[1], "s", 1));
        addParam(floatParam ("strbright", "Str Bright",  0.0f, 100.0f, kStrDef[2], "%", 0));
        addParam(floatParam ("strspread", "Str Spread",  0.0f, 100.0f, kStrDef[3], "%", 0));
        addParam(choiceParam("strrange",  "Str Range",   {"1 Oct", "2 Oct", "3 Oct"}, (int)kStrDef[4]));
        addParam(floatParam ("strdetune", "Str Detune",  0.0f, 100.0f, kStrDef[5], "%", 0));
        if (numParams() != kNumParams) mpc::log("Nebula FX: parameter count mismatch");
        // Morphed: every continuous parameter a program sets. Not morphed (stay A): Freeze,
        // Rev Mode, Shim Intvl, Dly Sync, Dly Div, Orbit, Orbit Len, Evo Freeze, the buttons,
        // Quality, Evo Sync, Evo Div, the Morph parameters themselves, Grain Pitch, Grain Freeze,
        // Evo Grain, Root, Scale, Str Range (1.7).
        morph_.init(*this, kNumParams, (int)progVals_.size());
        for (int g = 0; g < (int)progVals_.size(); ++g)
        {
            for (int i = 0; i < kNumProg; ++i) morph_.setValue(*this, g, i, progVals_[(size_t)g][(size_t)i]);
            for (int k = 0; k < kNumGrain; ++k) morph_.setValue(*this, g, kGrainMix + k, grainProg_[(size_t)g][(size_t)k]);
            for (int k = 0; k < kNumStr; ++k) morph_.setValue(*this, g, kStrMix + k, strProg_[(size_t)g][(size_t)k]);
        }
        for (int i = 0; i < kNumParams; ++i)
            if ((i < kNumProg || i >= kGrainMix) && param(i).kind == mpc::Param::Kind::Float) morph_.morphParam(i);
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        sr_ = (float)sampleRate;
        coefValid_ = satValid_ = hiCutValid_ = false;   // 1.2.1 caches: new rate, new filters
        ens_.prepare(sampleRate);
        delay_.prepare(sampleRate);
        reverb_.prepare(sampleRate);
        limiter_.prepare(sampleRate);
        tapeHi_.prepare(sampleRate);
        dcL_.prepare(sampleRate); dcR_.prepare(sampleRate);
        tapeDcL_.prepare(sampleRate); tapeDcR_.prepare(sampleRate);
        wowL_.prepare((int)(0.012 * sampleRate) + 4); wowR_.prepare((int)(0.012 * sampleRate) + 4);
        dryDL_.prepare(64); dryDR_.prepare(64);
        hiStep_ = 1.0f / (0.03f * sr_);                                  // ~30 ms Normal <-> High
        glideDecay_ = std::exp(-(float)kTick / (1.5f * sr_));          // ~1.5 s evolution glide
        freezeCoef_ = clamp((float)kTick / (0.3f * sr_), 0.0f, 1.0f);  // ~300 ms Freeze crossfade
        ctlCoef_ = 1.0f - std::exp(-(float)kTick / (0.05f * sr_));     // ~50 ms knob glide (per tick)
        output_.setTime(30.0f, sampleRate); dryWet_.setTime(30.0f, sampleRate); input_.setTime(30.0f, sampleRate);
        morph_.prepare(sr_, kTick);
        grain_.prepare(sr_);   // 1.4: ring buffer allocated here (never in process())
        spec_.prepare(sr_);    // 1.5: FFT / overlap-add buffers allocated here
        strings_.prepare(sr_); // 1.7: string delay lines allocated here
        hard_ = true;
    }

    void reset() override
    {
        if (hard_)
        {
            hard_ = false;
            clock_ = 0;
            morph_.snap(get(kMorph) * 0.01f, getInt(kMorphTgt), clock_);
            readParams(nullptr);
            ctlInit_ = false;
            lanesInit_ = false;
            for (auto& g : glide_) g = 0.0f;
            hp_.reset(); air_.reset(); satL_.reset(); satR_.reset();
            ens_.reset(); delay_.reset(); reverb_.reset(); limiter_.reset(); tapeHi_.reset(); hiCutValid_ = false;
            dcL_.reset(); dcR_.reset(); tapeDcL_.reset(); tapeDcR_.reset(); wowL_.reset(); wowR_.reset(); dryDL_.reset(); dryDR_.reset();
            hiCur_ = hiT_;
            wowPh_ = flPh_ = 0.0f;
            freeze_ = freezeT_;
            evolveTick(false);
            sizeHeld_ = ctl_.size;
            fxTick();
            delay_.snapTime(dlyTarget_);
            output_.snap(dbToGain(pv(kOutput)));
            dryWet_.snap(clamp(pv(kDryWet) * 0.01f, 0.0f, 1.0f));
            input_.snap(dbToGain(pv(kInput)));
            grain_.reset(); grain_.snap(clock_);   // 1.4: a project opens with its Grain Mix (no ramp)
            spec_.reset();
            strings_.reset(); strings_.snap(clock_);   // 1.7: a project opens with its Str Mix (no ramp)
        }
        // A project load: the staged evolution state replaces the live one (lanes glide).
        if (stagePending_.exchange(false, std::memory_order_acquire))
        {
            evo_ = stage_.live;
            cap_ = stage_.cap;
            capValid_ = stage_.capValid;
            forceGlide_ = true;
        }
        // Edge-triggered buttons: a program change or state load is not a press.
        lastCap_ = getBool(kCapture); lastRec_ = getBool(kRecall); lastReEvo_ = getBool(kReEvolve);
        captureReq_ = recallReq_ = reEvolveReq_ = false;
        publish();
    }

    void process(mpc::ProcessContext& ctx) override
    {
        // 1.3: the Morph amount / target follow their parameters on the 128-sample grid (below).
        morphAmt_ = get(kMorph) * 0.01f; morphSel_ = getInt(kMorphTgt);
        readParams(&ctx);
        const bool c = getBool(kCapture), r = getBool(kRecall), e = getBool(kReEvolve);
        if (c != lastCap_) { lastCap_ = c; captureReq_ = true; }
        if (r != lastRec_) { lastRec_ = r; recallReq_ = true; }
        if (e != lastReEvo_) { lastReEvo_ = e; reEvolveReq_ = true; }

        const float* inL = ctx.inputs ? ctx.inputs[0] : nullptr;
        const float* inR = ctx.inputs && ctx.numInputs > 1 ? ctx.inputs[1] : inL;
        float* L = ctx.outputs[0];
        float* R = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        const int n = ctx.numFrames;
        blockClock_ = clock_;

        // 1.2.1 (CPU, same output bit for bit): the block runs in segments that end on the
        // absolute 128-sample control grid. Within a segment every control value is constant,
        // so the stages run one after the other over the whole segment (each keeps its own
        // state and time order, so the result is the same as sample by sample): input + Low Cut
        // + Air, then the tape (High: TapeHi::processBlock, vectorised across time), then the
        // rest sample by sample. All inputs of a segment are read before any of its outputs is
        // written (in-place buffers).
        for (int i = 0; i < n; )
        {
            // Control tick on the absolute 128-sample grid (block-size independent).
            if ((clock_ % kTick) == 0)
            {
                // 1.3: while Morph moves (or is above 0) the continuous parameters are read again
                // at every tick, so the morphed values do not depend on the block size. Morph 0
                // and not moving: nothing here (the 1.2.1 path, bit-exact).
                const bool was = morph_.active();
                morph_.advance(*this, morphAmt_, morphSel_, clock_);
                if (was || morph_.active()) readParams(&ctx);
                evolveTick(true); fxTick(); setTapeFilters();
                grain_.seedT = evo_.varSeed;   // 1.4: a RE-EVOLVE reaches the grains on this tick
                // 1.5 Spectral Freeze: Freeze (Mode Spectral) latched on the same grid.
                spec_.tick(specOn_, quality_ == kQEco, 1.2f + 28.0f * sizeHeld_ * sizeHeld_);

            }
            const int m = std::min(n - i, kTick - (int)(clock_ % kTick));
            const uint64_t c0 = clock_;
            clock_ += (uint64_t)m;
            processSegment(inL ? inL + i : nullptr, inR ? inR + i : nullptr, L + i, R != L ? R + i : nullptr, m, c0);
            i += m;
        }
        if (hiT_ == 0.0f && hiCur_ == 0.0f && hiWasOn_) { tapeHi_.reset(); hiCutValid_ = false; hiWasOn_ = false; }
        if (hiT_ > 0.0f) hiWasOn_ = true;
        publish();
    }

    // One run of m (<= kTick) samples between control ticks, starting at absolute sample c0.
    // R null = mono output (only L).
    void processSegment(const float* inL, const float* inR, float* L, float* R, int m, uint64_t c0)
    {
        float xL[kTick], xR[kTick], tL[kTick], tR[kTick], hc[kTick];

        // Stage 1: input (sanitised; also the dry signal), Input gain, Low Cut, Air.
        for (int k = 0; k < m; ++k)
        {
            const float xl = sanitize(inL ? inL[k] : 0.0f), xr = sanitize(inR ? inR[k] : 0.0f);
            xL[k] = xl; xR[k] = xr;
            const float ig = input_.process();
            float l = xl * ig, rr = xr * ig;
            hp_.process(l, rr);
            air_.process(l, rr);
            tL[k] = l; tR[k] = rr;
        }

        // Stage 1b (1.4): Grain cloud, in place on the chain signal (skipped while Grain Mix and
        // its ramp are 0: the 1.3 path, bit-exact). The segment never crosses a 128 tick, so the
        // stage latches its settings on the same grid as the FX controls.
        if (grain_.needsRun()) grain_.process(tL, tR, m, c0);

        // Stage 1c (1.7): sympathetic strings, in place (skipped while Str Mix and its ramp are 0:
        // the 1.6 path, bit-exact). They ring into tape, ensemble, delay and reverb.
        if (strings_.needsRun()) strings_.process(tL, tR, m, c0);

        // Stage 2: Tape (1x, or 2x oversampled in High, crossfaded). The oversampled stage runs
        // on the samples where it ran before (hiRun; once off it stays off within a block, as
        // hiT_ is constant per block), all at once; hc = hiCur_ after each sample (dry path).
        float hl[kTick], hr[kTick];
        int nHi = 0;
        {
            float c = hiCur_;
            while (nHi < m && (hiT_ > 0.0f || c > 0.0f))
            {
                if (c < hiT_) c = std::min(hiT_, c + hiStep_);
                else if (c > hiT_) c = std::max(hiT_, c - hiStep_);
                ++nHi;
            }
        }
        if (nHi > 0)
        {
            std::memcpy(hl, tL, sizeof(float) * (size_t)nHi); std::memcpy(hr, tR, sizeof(float) * (size_t)nHi);
            tapeHi_.processBlock(hl, hr, nHi, pre_, bias_, biasOut_, comp_, satMix_);
        }
        for (int k = 0; k < m; ++k)
        {
            float l = tL[k], rr = tR[k];
            if (k >= nHi) tape1x(l, rr);
            else
            {
                if (hiCur_ < 1.0f) { tape1x(l, rr); l += hiCur_ * (hl[k] - l); rr += hiCur_ * (hr[k] - rr); }
                else { l = hl[k]; rr = hr[k]; }
                if (hiCur_ < hiT_) hiCur_ = std::min(hiT_, hiCur_ + hiStep_);
                else if (hiCur_ > hiT_) hiCur_ = std::max(hiT_, hiCur_ - hiStep_);
            }
            tL[k] = l; tR[k] = rr; hc[k] = hiCur_;
        }

        // Stage 3: the rest, sample by sample. 1.7.1 (CPU): the reverb's input diffusion for the
        // whole segment first when its pre-delay allows it (ShimmerReverb::beginRun; same values).
        reverb_.beginRun(m);
        for (int k = 0; k < m; ++k)
        {
            const float xl = xL[k], xr = xR[k];
            float l = tL[k], rr = tR[k];

            // DC blocker after the tape: its bias makes the saturation asymmetric, and DC inside the
            // long reverb loop would push the loop's feedback limiter into its knee (a frozen tail
            // then fades at high drive).
            l = tapeDcL_.process(l); rr = tapeDcR_.process(rr);

            // Wow + flutter: short modulated delay; exactly transparent at Wow 0 (tap 1 = now).
            wowL_.write(l); wowR_.write(rr);
            if (wowCur_ > 0.0f || wowT_ > 0.0f)
            {
                wowCur_ += 0.0005f * (wowT_ - wowCur_);
                if (std::fabs(wowT_ - wowCur_) < 1.0e-5f) wowCur_ = wowT_;
                // 1.2.1: fastSin01(phase) directly = Move::lfo(kSine) for a phase in [0, 1)
                // (its double floor() is 0 there, so f == phase): same value, no double maths.
                const float wm = 0.5f * (1.0f + 0.8f * fastSin01(wowPh_) + 0.2f * fastSin01(flPh_));
                const float d = 1.0f + wowCur_ * wm;
                l = wowL_.readLinear(d); rr = wowR_.readLinear(d * 0.97f + 0.03f);
                wowPh_ += 0.55f / sr_; if (wowPh_ >= 1.0f) wowPh_ -= 1.0f;
                flPh_ += 6.3f / sr_; if (flPh_ >= 1.0f) flPh_ -= 1.0f;
            }

            ens_.process(l, rr, ctl_.ensMix, ctl_.ensDepth);
            delay_.process(l, rr, ctl_.dlyMix);
            float wl, wr;
            reverb_.process(l, rr, wl, wr);
            if (spec_.needsRun()) spec_.process(wl, wr);   // 1.5: Spectral Freeze (idle: skipped)
            l = l * revDry_ + wl * revWet_;
            rr = rr * revDry_ + wr * revWet_;

            // Width (M/S) and DC blocker on the wet path.
            const float mid = 0.5f * (l + rr), side = 0.5f * (l - rr) * ctl_.width;
            l = sanitize(dcL_.process(mid + side));
            rr = sanitize(dcR_.process(mid - side));

            // Dry path: delayed by the oversampled tape's latency while High is on.
            dryDL_.write(xl); dryDR_.write(xr);
            float dl = xl, dr = xr;
            if (hc[k] > 0.0f)
            {
                const float ol = dryDL_.readInt(kHiLatency + 1), orr = dryDR_.readInt(kHiLatency + 1);
                dl += hc[k] * (ol - dl); dr += hc[k] * (orr - dr);
            }

            const float mix = dryWet_.process(), g = output_.process();
            float ol = (dl + (l - dl) * mix) * g, orr = (dr + (rr - dr) * mix) * g;
            limiter_.process(ol, orr);
            L[k] = safeClip(sanitize(ol));
            if (R) R[k] = safeClip(sanitize(orr));
        }
    }

    // 1.4: a factory program writes params 0..kEvoFreeze in order (the framework's setProgram).
    // When such a complete in-order run reaches Evo Freeze, the Grain values of the current
    // program follow (they come after Morph, which programs never touch). A state load writes
    // every parameter in order too: its own Grain values come later and win (schema < 4: Grain
    // off in loadExtraState). Parameter 0 (nudged by the host on every load) only starts a run.
    void parameterChanged(int index, float /*plain*/) override
    {
        const int seq = writeRun_.load(std::memory_order_relaxed);
        if (index == 0) { writeRun_.store(1, std::memory_order_relaxed); return; }
        const bool inRun = index == seq;
        writeRun_.store(inRun ? seq + 1 : -1, std::memory_order_relaxed);
        if (!inRun || index != kEvoFreeze) return;
        writeRun_.store(-1, std::memory_order_relaxed);   // the Grain writes below are not a run
        const int pr = currentProgram();
        if (pr >= 0 && pr < (int)grainProg_.size())
        {
            for (int k = 0; k < kNumGrain; ++k) set(kGrainMix + k, grainProg_[(size_t)pr][(size_t)k]);
            set(kEvoGrain, evoGrainProg_[(size_t)pr]);   // 1.6
            for (int k = 0; k < kNumStr; ++k) set(kStrMix + k, strProg_[(size_t)pr][(size_t)k]);   // 1.7
        }
    }

    // 1.8 talking values (Nebula/src/NebulaText.h, shared with Nebula): what a switch / choice
    // does, and the unit of times, frequencies and levels (the MPC does not show the unit label).
    // UI thread only: no effect on the sound.
    bool formatValue(int index, float plain, std::string& out) override
    {
        using namespace nebtext;
        // 1.9 status texts (as Nebula 1.29): CAPTURE "Stored" / RECALL "Ready" once a moment is
        // stored, RE-EVOLVE "Gen n" once re-evolved; before that the default Off / On, so tools still
        // see plain switches. Read from the published evolution state (seqlock, no allocation);
        // the MPC asks for the text when it redraws the control.
        if (index == kCapture || index == kRecall || index == kReEvolve)
        {
            uint32_t w[kPubWords];
            readPub(w);
            if (index == kReEvolve)
            {
                if (w[3] == 0) return false;
                out = "Gen " + std::to_string(w[3] % 1000u);
                return true;
            }
            if (w[4] == 0) return false;
            out = index == kCapture ? "Stored" : "Ready";
            return true;
        }
        switch (index)
        {
            case kFreeze:     return onOff(plain, "Off", "On: frozen", out);
            case kEvoFreeze:  return onOff(plain, "Off", "On: paused", out);
            case kGrainFrz:   return onOff(plain, "Off", "On: holds", out);
            case kOrbit:      return onOff(plain, "Off", "On: loops", out);
            case kEvoGrain:   return onOff(plain, "Off", "On: evolves", out);
            case kDlySync: case kEvoSync: return sync(plain, out);
            case kQuality:    return pick(kQualityText, plain, out);
            case kFreezeMode: return pick(kFreezeModeText, plain, out);
            case kRevMode:    return pick(kRevModeText, plain, out);
            // 1.9 talking values (NebulaText.h): "Dry" / "Wet" at the ends of Dry/Wet, "Off"
            // where 0 switches a stage off, "Mono" at Width 0, Randomness's two ends.
            case kDryWet:
            {
                const int v = (int)std::lround(plain);
                if (v <= 0) { out = "Dry"; return true; }
                if (v >= 100) { out = "Wet"; return true; }
                return withUnit(param(index), plain, out);
            }
            case kRandomness: return randomness(param(index), plain, out);
            case kShimmer: case kDlyMix: case kEnsMix: case kDrive: case kEvoDepth: case kWow:
            case kMorph: case kGrainMix: case kGrainRev: case kStrMix:
                return offAtZero(param(index), plain, out);
            case kWidth: case kGrainSprd: case kStrSpread: return monoAtZero(param(index), plain, out);
            default: break;
        }
        return withUnit(param(index), plain, out);
    }

    // ---- state: the evolution position (live and captured) -------------------------------
    // Extra state: "NFX" u8 schema(7; 6 = before 1.7, 5 = before 1.6, 4 = before 1.5, 3 = before 1.4, 2 = before 1.3, 1 = before 1.2, same layout) | live {f64 t, u32 seed, u32 gen} | u8 capValid |
    //              captured {f64 t, u32 seed, u32 gen}   (little endian, 37 bytes)
    void saveExtraState(std::vector<uint8_t>& out) override
    {
        uint32_t w[kPubWords];
        if (stagePending_.load(std::memory_order_acquire))
        {
            // Loaded but not yet applied by the audio thread: save what was loaded.
            pack(stage_.live, w); w[4] = stage_.capValid ? 1u : 0u; pack(stage_.cap, w + 5);
        }
        else readPub(w);
        out.push_back('N'); out.push_back('F'); out.push_back('X'); out.push_back(kSchema);
        for (int i = 0; i < 4; ++i) putU32(out, w[i]);
        out.push_back((uint8_t)(w[4] ? 1 : 0));
        for (int i = 5; i < 9; ++i) putU32(out, w[i]);
    }
    void loadExtraState(const uint8_t* d, size_t size) override
    {
        // Projects saved before 1.2 (schema < 2) have no Evo Sync / Evo Div: free-running (Off).
        // (Missing ids in the framework chunk would otherwise keep the instance's current values.)
        const bool nfx = size >= 4 && d[0] == 'N' && d[1] == 'F' && d[2] == 'X';
        if (!nfx || d[3] < 2)
        {
            set(kEvoSync, param(kEvoSync).def);
            set(kEvoDiv, param(kEvoDiv).def);
        }
        // Projects saved before 1.3 (schema < 3) have no Morph: Morph 0 (target at default).
        if (!nfx || d[3] < 3)
        {
            set(kMorphTgt, param(kMorphTgt).def);
            set(kMorph, param(kMorph).def);
        }
        // Projects saved before 1.4 (schema < 4) have no Grain: Grain off (every Grain param default).
        if (!nfx || d[3] < 4)
            for (int i = kGrainMix; i < kNumParams; ++i) set(i, param(i).def);
        // Projects saved before 1.5 (schema < 5) have no Freeze Mode: Classic.
        if (!nfx || d[3] < 5) set(kFreezeMode, param(kFreezeMode).def);
        // Projects saved before 1.6 (schema < 6) have no Evo Grain: Off.
        if (!nfx || d[3] < 6) set(kEvoGrain, param(kEvoGrain).def);
        // Projects saved before 1.7 (schema < 7) have no Strings: off (Root C, Scale Free, Str defaults).
        if (!nfx || d[3] < 7)
            for (int i = kRoot; i <= kStrDetune; ++i) set(i, param(i).def);
        if (size < 37 || d[0] != 'N' || d[1] != 'F' || d[2] != 'X' || d[3] < 1) return;
        uint32_t w[9];
        for (int i = 0; i < 4; ++i) w[i] = getU32(d + 4 + 4 * i);
        w[4] = d[20];
        for (int i = 5; i < 9; ++i) w[i] = getU32(d + 21 + 4 * (i - 5));
        Staged s;
        unpack(w, s.live);
        s.capValid = w[4] != 0;
        unpack(w + 5, s.cap);
        if (!std::isfinite(s.live.t) || !std::isfinite(s.cap.t)) return;
        stage_ = s;
        stagePending_.store(true, std::memory_order_release);
    }

private:
    static constexpr int kTick = 128;          // control interval (absolute sample grid)
    static constexpr int kHiLatency = 31;      // TapeHi latency in samples
    static constexpr uint8_t kSchema = 7;   // 2 = 1.2 (Evo Sync params exist), 3 = 1.3 (Morph), 4 = 1.4 (Grain), 5 = 1.5 (Freeze Mode), 6 = 1.6 (Evo Grain), 7 = 1.7 (Strings)
    static constexpr int kPubWords = 9;
    enum Quality { kQEco = 0, kQNormal, kQHigh };

    struct EvoState { double t = 0.0; uint32_t varSeed = EvoLanes::kBaseSeed, gen = 0; };
    struct Staged { EvoState live, cap; bool capValid = false; };
    // Smoothed / evolved FX controls (per tick).
    struct Ctl
    {
        float size = 0.65f, shim = 0.2f, bloom = 0.4f, ensMix = 0.3f, ensDepth = 0.5f, dlyMix = 0.15f;
        float dlyFb = 0.4f, airDb = 2.4f, damp = 0.35f, width = 1.0f, revMix = 0.6f, drive = 0.1f;
        float lowCut = 40.0f, pre = 25.0f;
    };

    void prog(const char* name, std::initializer_list<std::pair<int, float>> ov)
    {
        std::vector<float> v((size_t)kNumProg);
        for (int i = 0; i < kNumProg; ++i) v[(size_t)i] = param(i).def;
        std::array<float, kNumGrain> grn;   // 1.4: Grain values (params added after the programs)
        for (int k = 0; k < kNumGrain; ++k) grn[(size_t)k] = kGrainDef[k];
        float eg = 0.0f;                    // 1.6 Evo Grain (Off unless the program sets it)
        std::array<float, kNumStr> str;     // 1.7: Strings values (defaults: off)
        for (int k = 0; k < kNumStr; ++k) str[(size_t)k] = kStrDef[k];
        for (const auto& p : ov)
        {
            if (p.first < kNumProg) v[(size_t)p.first] = p.second;
            else if (p.first >= kGrainMix && p.first < kGrainMix + kNumGrain) grn[(size_t)(p.first - kGrainMix)] = p.second;
            else if (p.first == kEvoGrain) eg = p.second;
            else if (p.first >= kStrMix && p.first < kStrMix + kNumStr) str[(size_t)(p.first - kStrMix)] = p.second;
        }
        progNames_.push_back(name);
        progVals_.push_back(v);
        grainProg_.push_back(grn);
        evoGrainProg_.push_back(eg);
        strProg_.push_back(str);
        addProgram(name, v);
    }

    // 1.3: a continuous parameter as the engine uses it: the knob value (A) while Morph is 0
    // (get() itself: bit-exact 1.2.1), else morphed towards the target program (B).
    float pv(int i) const { return morph_.active() ? morph_.value(*this, i) : get(i); }

    // Per-block parameter read (ctx null in reset()): knob values -> base targets.
    void readParams(const mpc::ProcessContext* ctx)
    {
        quality_ = clamp(getInt(kQuality), 0, 2);
        hiT_ = quality_ == kQHigh ? 1.0f : 0.0f;
        base_.revMix = clamp(pv(kRevMix) * 0.01f, 0.0f, 1.0f);
        base_.size = clamp(pv(kSize) * 0.01f, 0.0f, 1.0f);
        base_.shim = clamp(pv(kShimmer) * 0.01f, 0.0f, 1.0f);
        base_.bloom = clamp(pv(kBloom) * 0.01f, 0.0f, 1.0f);
        base_.dlyMix = clamp(pv(kDlyMix) * 0.01f, 0.0f, 1.0f);
        base_.dlyFb = clamp(pv(kDlyFb) * 0.01f, 0.0f, 0.95f);
        base_.ensMix = clamp(pv(kEnsMix) * 0.01f, 0.0f, 1.0f);
        base_.ensDepth = clamp(pv(kEnsDepth) * 0.01f, 0.0f, 1.0f);
        base_.drive = clamp(pv(kDrive) * 0.01f, 0.0f, 1.0f);
        base_.airDb = clamp(pv(kAir) * 0.01f, 0.0f, 1.0f) * 8.0f;
        base_.lowCut = clamp(pv(kLowCut), 20.0f, 500.0f);
        base_.pre = clamp(pv(kRevPre), 0.0f, 250.0f);
        base_.damp = clamp(pv(kRevDamp) * 0.01f, 0.0f, 1.0f);
        base_.width = clamp(pv(kWidth) * 0.01f, 0.0f, 1.5f);
        // 1.5: Freeze Mode Classic = the reverb loop freeze; Spectral = NebulaSpectral.h (the
        // reverb then runs unfrozen underneath).
        const bool spectral = getInt(kFreezeMode) == 1;
        freezeT_ = getBool(kFreeze) && !spectral ? 1.0f : 0.0f;
        specOn_ = getBool(kFreeze) && spectral;
        revLush_ = getInt(kRevMode) == 1 && quality_ != kQEco;
        shimInt_ = clamp(getInt(kShimInt), 0, 3);
        dlyTone_ = clamp(pv(kDlyTone), 500.0f, 12000.0f);
        wowT_ = clamp(pv(kWow) * 0.01f, 0.0f, 1.0f) * 0.004f * sr_;   // up to 4 ms of sweep

        // 1.4 Grain targets (latched by the stage on the 128 grid). Pitch / Freeze are discrete.
        grain_.mixT = clamp(pv(kGrainMix) * 0.01f, 0.0f, 1.0f);
        grainMixBase_ = grain_.mixT;   // 1.6 Evo Grain: knob values the evolution moves around
        grain_.sizeMsT = clamp(pv(kGrainSize), 20.0f, 500.0f);
        grain_.densT = clamp(pv(kGrainDens), 1.0f, 40.0f);
        grain_.pitchT = clamp(getInt(kGrainPitch), 0, 4);
        grain_.sprayT = clamp(pv(kGrainSpray) * 0.01f, 0.0f, 1.0f);
        grainSprayBase_ = grain_.sprayT;
        evoGrain_ = getBool(kEvoGrain);
        grain_.spreadT = clamp(pv(kGrainSprd) * 0.01f, 0.0f, 1.0f);
        grain_.revT = clamp(pv(kGrainRev) * 0.01f, 0.0f, 1.0f);
        grain_.freezeT = getBool(kGrainFrz);
        grain_.poolT = quality_ == kQEco ? nebula::GrainCloud::kPoolEco
                     : (quality_ == kQHigh ? nebula::GrainCloud::kPoolHigh : nebula::GrainCloud::kPoolNormal);
        grain_.seedT = evo_.varSeed;

        // 1.7 Strings targets (latched by the stage on its 128 grid). Equal temperament: the tonic
        // of the (unused) Just / Cosmic retune is the root itself.
        strings_.mixT = clamp(pv(kStrMix) * 0.01f, 0.0f, 1.0f);
        strings_.decayT = clamp(pv(kStrDecay), 1.0f, 30.0f);
        strings_.brightT = clamp(pv(kStrBright) * 0.01f, 0.0f, 1.0f);
        strings_.spreadT = clamp(pv(kStrSpread) * 0.01f, 0.0f, 1.0f);
        strings_.rangeT = clamp(getInt(kStrRange), 0, 2);
        strings_.detuneT = clamp(pv(kStrDetune) * 0.01f, 0.0f, 1.0f);
        // Strings per Quality: Eco 6 / Normal 10 / High 16 (Nebula Normal 12: the FX chain is lighter,
        // so 12 strings would cost > 20 % of the heaviest FX program; the 10 most consonant are kept).
        strings_.countT = quality_ == kQEco ? nebula::SympStrings::kEco
                        : (quality_ == kQHigh ? nebula::SympStrings::kHigh : kStrNormal);
        strings_.rootT = clamp(getInt(kRoot), 0, 11);
        strings_.maskT = nebula::Harmony::scaleMask(clamp(getInt(kScale), 0, 5));
        strings_.tuningT = 0;
        strings_.centerPcT = strings_.rootT; strings_.centerCentsT = 0.0f;

        double bpm = 120.0;
        if (ctx && ctx->transport.tempoValid && ctx->transport.bpm > 1.0) bpm = ctx->transport.bpm;
        dlyTarget_ = getBool(kDlySync) ? beatsToSamples(divisionBeats(getInt(kDlyDiv)), bpm, sr_)
                                       : clamp(pv(kDlyTime), 10.0f, 2000.0f) * 0.001f * sr_;

        // 1.2.1: per-block pow / exp / sqrt only when their input changed (bitwise; same values).
        const float segLen = cached(cSegLen_, pv(kEvoSpeed),
                                    [](float v) { return 120.0f * std::pow(60.0f, -clamp(v * 0.01f, 0.0f, 1.0f)); });   // s
        evoStep_ = (double)kTick / ((double)segLen * (double)sr_);
        depth_ = clamp(pv(kEvoDepth) * 0.01f, 0.0f, 1.0f);
        lanes_.randomness = clamp(pv(kRandomness) * 0.01f, 0.0f, 1.0f);
        {
            const float var = clamp(pv(kVariation) * 0.01f, 0.0f, 1.0f);
            if (!varValid_ || !nebula::sameBits(var, lanes_.variation)) { varValid_ = true; lanes_.setVariation(var); }
        }
        evoFreeze_ = getBool(kEvoFreeze);

        static const int kBars[8] = {4, 8, 12, 16, 24, 32, 48, 64};
        orbitBars_ = kBars[clamp(getInt(kOrbitLen), 0, 7)];
        orbitK_ = (int)std::lround((double)orbitBars_ * 2.0 / (double)segLen);   // 2 s = one bar at 120 BPM
        if (orbitK_ < 2) orbitK_ = 2;
        bool orbit = false;
        evoSongLock_ = false;
        if (ctx)
        {
            const mpc::Transport& tr = ctx->transport;
            orbit = getBool(kOrbit) && tr.valid && tr.playing && tr.ppqValid;
            blockPpq_ = tr.ppqPos;
            ppqPerSample_ = bpm / 60.0 / (double)sr_;
            const int num = tr.timeSigNumerator > 0 ? tr.timeSigNumerator : 4;
            const int den = tr.timeSigDenominator > 0 ? tr.timeSigDenominator : 4;
            beatsPerBar_ = (double)num * 4.0 / (double)den;
            evoSongLock_ = tr.valid && tr.playing && tr.ppqValid;
        }
        // 1.2 Evo Sync: one segment = Evo Div bars of the tempo instead of Evo Speed; with Orbit,
        // a whole number of segments per orbit (at least 2, like the free orbit). Off: untouched.
        evoSync_ = getBool(kEvoSync);
        if (evoSync_)
        {
            static const double kDivBars[7] = {0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0};
            evoSegBeats_ = kDivBars[clamp(getInt(kEvoDiv), 0, 6)] * beatsPerBar_;
            evoStep_ = (double)kTick * bpm / (60.0 * evoSegBeats_ * (double)sr_);
            orbitK_ = (int)std::lround((double)orbitBars_ * beatsPerBar_ / evoSegBeats_);
            if (orbitK_ < 2) orbitK_ = 2;
        }
        if (orbit != orbitActive_) forceGlide_ = true;
        orbitActive_ = orbit;

        output_.setTarget(cached(cOutGain_, clamp(pv(kOutput), -24.0f, 6.0f), [](float v) { return dbToGain(v); }));
        dryWet_.setTarget(clamp(pv(kDryWet) * 0.01f, 0.0f, 1.0f));
        input_.setTarget(cached(cInGain_, clamp(pv(kInput), -24.0f, 12.0f), [](float v) { return dbToGain(v); }));
    }

    // One evolution step (every kTick samples). advance = false only in reset().
    void evolveTick(bool advance)
    {
        bool jump = forceGlide_;
        forceGlide_ = false;
        if (advance)
        {
            if (captureReq_) { captureReq_ = false; cap_ = evo_; capValid_ = true; }
            if (recallReq_) { recallReq_ = false; if (capValid_) { evo_ = cap_; jump = true; } }
            if (reEvolveReq_)
            {
                reEvolveReq_ = false;
                ++evo_.gen;
                evo_.varSeed = EvoLanes::nextSeed(evo_.varSeed, evo_.gen);
                jump = true;
            }
            if (!evoFreeze_)
            {
                if (orbitActive_)
                {
                    const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
                    const double cyc = ppq / (beatsPerBar_ * (double)orbitBars_);
                    evo_.t = (cyc - std::floor(cyc)) * (double)orbitK_;
                }
                else if (evoSync_ && evoSongLock_ && ppqPerSample_ > 0.0)
                {
                    // 1.2 Evo Sync, transport playing: evolution time = song position / segment
                    // (deterministic, block-size independent). Start / locate / loop: glide.
                    const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
                    const double t = ppq / evoSegBeats_;
                    if (std::fabs(t - (evo_.t + evoStep_)) > 0.01) jump = true;
                    evo_.t = t;
                }
                else evo_.t += evoStep_;
            }
        }
        const int K = orbitActive_ ? orbitK_ : 0;
        if (K != lastK_) { jump = true; lastK_ = K; }
        lanes_.varSeed = evo_.varSeed; lanes_.gen = evo_.gen;
        for (int l = 0; l < EvoLanes::kLanes; ++l)
        {
            const float raw = lanes_.raw(l, evo_.t, K);
            if (!lanesInit_) prevRaw_[l] = raw;
            float g = glide_[l] * glideDecay_;
            const float d = raw - prevRaw_[l];
            if (jump || std::fabs(d) > 0.024f) g -= d;   // natural motion < ~0.012 per 128-sample tick
            if (std::fabs(g) < 1.0e-6f) g = 0.0f;
            glide_[l] = g;
            prevRaw_[l] = raw;
            lane_[l] = clamp(raw + g, -1.0f, 1.0f);
        }
        lanesInit_ = true;

        // Evolved targets around the knob values.
        const float dep = depth_;
        tgt_ = base_;
        tgt_.size = clamp(base_.size + 0.15f * lane_[0] * dep, 0.0f, 1.0f);
        tgt_.shim = clamp(base_.shim * (1.0f + 0.5f * lane_[1] * dep), 0.0f, 1.0f);
        tgt_.bloom = clamp(base_.bloom + 0.3f * lane_[2] * dep, 0.0f, 1.0f);
        tgt_.ensDepth = clamp(base_.ensDepth + 0.35f * lane_[3] * dep, 0.0f, 1.0f);
        tgt_.dlyFb = clamp(base_.dlyFb + 0.12f * lane_[4] * dep, 0.0f, 0.95f);
        tgt_.airDb = clamp(base_.airDb + 3.0f * lane_[5] * dep, -3.0f, 11.0f);
        tgt_.damp = clamp(base_.damp + 0.25f * lane_[6] * dep, 0.0f, 1.0f);
        tgt_.width = clamp(base_.width * (1.0f + 0.3f * lane_[7] * dep), 0.0f, 1.5f);
        // 1.6 Evo Grain: the stage latches these on this tick (Off: the knob values, untouched).
        if (evoGrain_)
        {
            grain_.mixT = clamp(grainMixBase_ * std::max(0.5f, 1.0f + 0.5f * lane_[2] * dep), 0.0f, 1.0f);
            grain_.sprayT = clamp(grainSprayBase_ + 0.3f * lane_[5] * dep, 0.0f, 1.0f);
        }

        // Knob glide (~50 ms) so Q-Link turns never step the FX.
        if (!ctlInit_) { ctl_ = tgt_; ctlInit_ = true; }
        const float k = advance ? ctlCoef_ : 1.0f;
        float* c = &ctl_.size;
        const float* t = &tgt_.size;
        for (int i = 0; i < (int)(sizeof(Ctl) / sizeof(float)); ++i)
        {
            c[i] += k * (t[i] - c[i]);
            if (std::fabs(t[i] - c[i]) < 1.0e-5f * std::max(1.0f, std::fabs(t[i]))) c[i] = t[i];
        }
    }

    // FX settings from the smoothed controls (every tick).
    void fxTick()
    {
        freeze_ += (freezeT_ - freeze_) * freezeCoef_;
        if (std::fabs(freezeT_ - freeze_) < 1.0e-4f) freeze_ = freezeT_;
        delay_.set(dlyTarget_, ctl_.dlyFb, dlyTone_, true);
        reverb_.setLush(revLush_, shimInt_);
        // While frozen the reverb size is held: moving line lengths (evolution, Size knob) would
        // smear the lossless loop through the fractional reads and the held tail would fade.
        if (freezeT_ == 0.0f && freeze_ == 0.0f) sizeHeld_ = ctl_.size;
        reverb_.set(sizeHeld_, ctl_.pre, ctl_.damp, ctl_.bloom, ctl_.shim, freeze_);
        // 1.2.1: the coefficient maths (cos / sin / pow / exp) only when its input changed
        // (bitwise compare: same input, same coefficients). Low Cut, Rev Mix and Drive are not
        // evolved, so they are usually computed once; Air moves with the evolution.
        if (!coefValid_ || !nebula::sameBits(ctl_.revMix, cRevMix_))
        {
            cRevMix_ = ctl_.revMix;
            revDry_ = std::cos(ctl_.revMix * kHalfPi);
            revWet_ = std::sin(ctl_.revMix * kHalfPi);
        }
        if (!coefValid_ || !nebula::sameBits(ctl_.lowCut, cLowCut_))
        { cLowCut_ = ctl_.lowCut; hp_.setCoeffs(BiquadCoeffs::highpass(sr_, ctl_.lowCut, 0.7071f)); }
        if (!coefValid_ || !nebula::sameBits(ctl_.airDb, cAirDb_))
        { cAirDb_ = ctl_.airDb; air_.setCoeffs(BiquadCoeffs::highShelf(sr_, 5000.0f, 0.7071f, ctl_.airDb)); }
        coefValid_ = true;
    }

    void setTapeFilters()
    {
        const float dr = ctl_.drive;
        satMix_ = clamp(dr * 3.0f, 0.0f, 1.0f);
        pre_ = 1.0f + 5.0f * dr; bias_ = 0.15f * dr;
        comp_ = 1.0f / (1.0f + 4.0f * dr); biasOut_ = fastTanh(bias_);
        // 1.2.1: the cutoff exps only when Drive changed (TapeHi::reset() clears its filters,
        // so its cache is dropped at every reset of the stage).
        if (!satValid_ || !nebula::sameBits(dr, cSatDr_))
        { satValid_ = true; cSatDr_ = dr; satL_.setCutoff(20000.0f - 12000.0f * dr, sr_); satR_.setCutoff(20000.0f - 12000.0f * dr, sr_); }
        if ((hiT_ > 0.0f || hiCur_ > 0.0f) && (!hiCutValid_ || !nebula::sameBits(dr, cHiDr_)))
        { hiCutValid_ = true; cHiDr_ = dr; tapeHi_.setCutoff(20000.0f - 12000.0f * dr); }
    }

    // Final safety clip: exactly linear up to 0.9 (the limiter holds -1.5 dBFS), then a smooth
    // knee (continuous slope) that never exceeds 1.0. Unlike a cubic soft clip it leaves the dry
    // signal untouched, so Dry/Wet 0 % is bit-transparent below the limiter threshold.
    static float safeClip(float x)
    {
        const float a = std::fabs(x);
        if (a <= 0.9f) return x;
        const float e = a - 0.9f, y = 0.9f + e / (1.0f + e * 10.0f);
        return x < 0.0f ? -y : y;
    }

    // Tape saturation at 1x: asymmetric tanh + gentle top roll-off (as Nebula's bus).
    void tape1x(float& l, float& r)
    {
        if (satMix_ <= 0.0f) return;
        const float sl = satL_.process((fastTanh(pre_ * l + bias_) - biasOut_) * comp_);
        const float sr = satR_.process((fastTanh(pre_ * r + bias_) - biasOut_) * comp_);
        l += satMix_ * (sl - l); r += satMix_ * (sr - r);
    }

    // ---- evolution state publish (audio thread) / read (UI thread): seqlock ---------------
    void publish()
    {
        uint32_t w[kPubWords];
        pack(evo_, w);
        w[4] = capValid_ ? 1u : 0u;
        pack(cap_, w + 5);
        const uint32_t s = pubSeq_.load(std::memory_order_relaxed);
        pubSeq_.store(s + 1, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        for (int i = 0; i < kPubWords; ++i) pub_[i].store(w[i], std::memory_order_relaxed);
        pubSeq_.store(s + 2, std::memory_order_release);
    }
    void readPub(uint32_t* w) const
    {
        for (int tries = 0; tries < 10000; ++tries)
        {
            const uint32_t s1 = pubSeq_.load(std::memory_order_acquire);
            if (s1 & 1u) continue;
            for (int i = 0; i < kPubWords; ++i) w[i] = pub_[i].load(std::memory_order_relaxed);
            std::atomic_thread_fence(std::memory_order_acquire);
            if (pubSeq_.load(std::memory_order_relaxed) == s1) return;
        }
    }
    static void pack(const EvoState& e, uint32_t* w)
    {
        uint64_t b; std::memcpy(&b, &e.t, 8);
        w[0] = (uint32_t)b; w[1] = (uint32_t)(b >> 32); w[2] = e.varSeed; w[3] = e.gen;
    }
    static void unpack(const uint32_t* w, EvoState& e)
    {
        const uint64_t b = (uint64_t)w[0] | ((uint64_t)w[1] << 32);
        std::memcpy(&e.t, &b, 8); e.varSeed = w[2]; e.gen = w[3];
    }
    static void putU32(std::vector<uint8_t>& o, uint32_t v) { for (int i = 0; i < 4; ++i) o.push_back((uint8_t)(v >> (8 * i))); }
    static uint32_t getU32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

    static constexpr float kHalfPi = 1.57079632679f;

    // DSP (Nebula's blocks).
    nebula::Ensemble ens_;
    nebula::StereoDelay delay_;
    nebula::ShimmerReverb reverb_;
    nebula::TapeHi tapeHi_;
    nebula::Limiter limiter_;
    StereoBiquad hp_, air_;
    OnePoleLP satL_, satR_;
    DCBlocker dcL_, dcR_, tapeDcL_, tapeDcR_;
    DelayLine wowL_, wowR_, dryDL_, dryDR_;
    Smoother output_, dryWet_, input_;

    float sr_ = 44100.0f;
    uint64_t clock_ = 0, blockClock_ = 0;
    bool hard_ = true;
    int quality_ = kQNormal;
    float hiCur_ = 0.0f, hiT_ = 0.0f, hiStep_ = 1.0f / 1323.0f;
    bool hiWasOn_ = false;
    float satMix_ = 0.0f, pre_ = 1.0f, bias_ = 0.0f, biasOut_ = 0.0f, comp_ = 1.0f;
    float wowCur_ = 0.0f, wowT_ = 0.0f, wowPh_ = 0.0f, flPh_ = 0.0f;
    float freeze_ = 0.0f, freezeT_ = 0.0f, freezeCoef_ = 0.01f;
    bool revLush_ = true;
    int shimInt_ = 0;
    float dlyTone_ = 3500.0f, dlyTarget_ = 10000.0f;
    float revDry_ = 1.0f, revWet_ = 0.0f, sizeHeld_ = 0.65f;
    // 1.2.1 caches: f(x) recomputed only when x changed (bitwise compare).
    struct Cache1 { float x = 0.0f, y = 0.0f; bool valid = false; };
    template <class F> static float cached(Cache1& c, float x, F f)
    {
        if (!c.valid || !nebula::sameBits(x, c.x)) { c.valid = true; c.x = x; c.y = f(x); }
        return c.y;
    }
    Cache1 cSegLen_, cOutGain_, cInGain_;
    bool varValid_ = false;
    // 1.2.1 coefficient caches (inputs of the last computation).
    bool coefValid_ = false, satValid_ = false, hiCutValid_ = false;
    float cRevMix_ = 0.0f, cLowCut_ = 0.0f, cAirDb_ = 0.0f, cSatDr_ = 0.0f, cHiDr_ = 0.0f;
    Ctl base_, tgt_, ctl_;
    bool ctlInit_ = false;
    float ctlCoef_ = 0.1f;

    // Evolution.
    EvoLanes lanes_;
    EvoState evo_, cap_;
    bool capValid_ = false;
    float lane_[EvoLanes::kLanes] = {}, prevRaw_[EvoLanes::kLanes] = {}, glide_[EvoLanes::kLanes] = {};
    bool lanesInit_ = false, forceGlide_ = false, evoFreeze_ = false;
    float depth_ = 0.35f, glideDecay_ = 0.999f;
    double evoStep_ = 0.0;
    bool orbitActive_ = false;
    bool evoSync_ = false, evoSongLock_ = false;   // 1.2: Evo Sync on / transport playing with ppq
    double evoSegBeats_ = 64.0;                   // 1.2: synced segment length in quarter notes
    int orbitBars_ = 8, orbitK_ = 2, lastK_ = 0;
    double blockPpq_ = 0.0, ppqPerSample_ = 0.0, beatsPerBar_ = 4.0;
    bool lastCap_ = false, lastRec_ = false, lastReEvo_ = false;
    bool captureReq_ = false, recallReq_ = false, reEvolveReq_ = false;

    // 1.3 Program Morph: program values (constructor) and the morph engine (audio thread).
    std::vector<std::string> progNames_;
    std::vector<std::vector<float>> progVals_;
    nebula::ProgramMorph morph_;
    float morphAmt_ = 0.0f;   // Morph parameter (0..1) and target, read per block
    int morphSel_ = 0;

    // 1.4 Grain: the stage (shared with Nebula), program values, in-order write detector.
    static constexpr int kNumGrain = kGrainFrz + 1 - kGrainMix;
    nebula::SpectralFreeze spec_;   // 1.5 Spectral Freeze
    bool specOn_ = false;           // Freeze on with Freeze Mode Spectral
    static constexpr float kGrainDef[kNumGrain] = {0.0f, 120.0f, 12.0f, 0.0f, 20.0f, 60.0f, 0.0f, 0.0f};   // = Nebula's
    nebula::GrainCloud grain_;
    std::vector<std::array<float, kNumGrain>> grainProg_;
    std::vector<float> evoGrainProg_;                  // 1.6 Evo Grain of each factory program
    float grainMixBase_ = 0.0f, grainSprayBase_ = 0.2f;
    bool evoGrain_ = false;
    std::atomic<int> writeRun_{-1};

    // 1.7 Strings: the stage (shared with Nebula 1.18) and the Str values of each program.
    static constexpr int kNumStr = kStrDetune + 1 - kStrMix;
    static constexpr int kStrNormal = 10;   // strings in Quality Normal (Nebula: 12)
    static constexpr float kStrDef[kNumStr] = {0.0f, 8.0f, 50.0f, 70.0f, 1.0f, 15.0f};   // = Nebula's
    nebula::SympStrings strings_;
    std::vector<std::array<float, kNumStr>> strProg_;

    // UI-thread state load -> audio-thread reset().
    Staged stage_;
    std::atomic<bool> stagePending_{false};
    std::atomic<uint32_t> pubSeq_{0};
    std::atomic<uint32_t> pub_[kPubWords] = {};
};

MPC_PLUGIN_ENTRY(NebulaFX)
