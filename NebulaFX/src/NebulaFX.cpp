// Nebula FX - the Nebula space as an insert effect for any MPC track. By KD.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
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
// 1.10 FROM NEBULA 1.32-1.41 (48 late parameters appended after Str Detune; program values via lateProg_,
// all off in programs 0-30; Knob FX mapping unchanged): Shim Blend / Shim Mode (Normal / Reverse / Swell /
// Both: Swell ducks at every INPUT onset, swellDetect()), Shim Intvl now for Classic too (setShimmerExt;
// 1.9 Classic projects load +12, as Nebula 1.32 did); Macro 1-4 with 3 routes each, 4 mod slots with the
// Chaos / Walk / Follow sources (../../src/NebulaSources.h, Follow = the input level after Input), summed
// per 128-sample tick into modCur_ (slewed ~20 ms) and applied to the evolved targets (applyMod()); a wet
// Pan (after Width) that Binaural turns into a 3D azimuth (../../src/NebulaBinaural.h, Nebula's code).
// The sources are part of CAPTURE / RECALL and the project (extra state schema 8). Nothing routed, Blend
// 0, Normal, Classic at +12 and Binaural Off = the 1.9 path bit for bit (fxregress).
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
#include "../../src/NebulaReverb.h"
#include "../../src/NebulaEvolve.h"
#include "../../src/NebulaMove.h"
#include "../../src/NebulaMorph.h"
#include "../../src/NebulaGrain.h"
#include "../../src/NebulaSpectral.h"
#include "../../src/NebulaStrings.h"
#include "../../src/NebulaText.h"     // 1.8: talking value texts (formatValue only)
#include "../../src/NebulaBinaural.h" // 1.10: binaural space (shared with Nebula 1.41+)
#include "../../src/NebulaSources.h"  // 1.10: Chaos / Walk maths (shared with Nebula 1.37+)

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
        // ---- 1.10 "late" parameters (program values via lateProg_; defaults = off / 0: bit-exact 1.9) ----
        kShimBlend,   // % a second shimmer voice a fifth above the interval (Classic and Lush)
        kShimMode,    // Normal / Reverse / Swell (ducks at every input onset and blooms back) / Both
        kMacro1, kMacro2, kMacro3, kMacro4,   // % performance knobs (0 = no effect)
        kMac1DstA,    // Mac1 Dest A, Mac1 Amt A, Dest B, Amt B, Dest C, Amt C, then Mac2 .. Mac4 (6 each)
        kMacLast = kMac1DstA + 4 * 6 - 1,
        kChaosRate,   // speed of the Chaos source (a Lorenz attractor)
        kWalkRate,    // speed of the Walk source (a bounded random walk)
        kFollowTime,  // release of the Follow source (the input's level; attack = 1/4)
        kFollowGain,  // sensitivity of the Follow source (50 % = -60 .. -12 dBFS)
        kM1Src,       // Mod1 Src, Mod1 Dest, Mod1 Depth, then Mod2 .. Mod4 (3 each)
        kModLast = kM1Src + 4 * 3 - 1,
        kBinOn,       // Binaural: the wet signal's Pan (a mod / macro destination) becomes a 3D azimuth
        kBinDepth,    // % 3D Depth: strength of the interaural time / level differences
        kNumParams
    };
    static constexpr int kLateFirst = kShimBlend;
    static constexpr int kNumLate = kNumParams - kLateFirst;
    // 1.10 mod destinations (index in the Dest lists; Off = 0).
    enum Dest { kDOff = 0, kDSize, kDShim, kDBloom, kDRevMix, kDDamp, kDDlyMix, kDDlyFb, kDEnsMix, kDDrive,
                kDAir, kDLowCut, kDWidth, kDPan, kDDryWet, kDShimBlend, kDGrnMix, kDGrnSize, kDGrnDens,
                kDGrnSpray, kDStrMix, kDStrDecay, kDStrBright, kNumDest };
    enum Src { kSOff = 0, kSChaos, kSWalk, kSFollow, kNumSrc };
    static constexpr int kNumProg = kCapture;   // programs set indices 0 .. kEvoFreeze

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Nebula FX";
        i.vendor = "KD";
        i.uniqueId = MPC_FOURCC('K', 'A', 'E', '4');   // == "uid" in plugin.json (never Nebula's KVZT)
        i.version = 2300;                             // 1.13.0 (1*1000 + 13*100)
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
        addParam(choiceParam("shimint",  "Shim Intvl",  {"+12 st", "+7 st", "+19 st", "-12 st"}, 0));   // 1.11.3: "st" as in Nebula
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

        // 1.10 programs (31..): shimmer voices, the mod sources, macros and the binaural space;
        // level-matched like the 1.1 bank (fxtest section 7 / fxmodtest levels).
        prog("SYNTH Reverse Halo", {{kDryWet, 65}, {kRevMix, 55}, {kSize, 75}, {kShimmer, 25}, {kBloom, 55},
                                   {kRevPre, 40}, {kEnsMix, 35}, {kDlyMix, 10}, {kEvoDepth, 30}, {kEvoSpeed, 20},
                                   {kShimBlend, 30}, {kShimMode, 1}, {kOutput, -1.0f}});
        prog("VOX Ducked Bloom",  {{kDryWet, 45}, {kRevMix, 70}, {kSize, 70}, {kShimmer, 25}, {kBloom, 50},
                                   {kRevPre, 50}, {kLowCut, 110}, {kAir, 40}, {kDlyMix, 20}, {kDlyDiv, 10},
                                   {kEnsMix, 20}, {kEvoDepth, 20}, {kFollowTime, 450}, {kFollowGain, 55},
                                   {kM1Src, kSFollow}, {kM1Src + 1, kDRevMix}, {kM1Src + 2, -40},
                                   {kM1Src + 3, kSFollow}, {kM1Src + 4, kDDlyMix}, {kM1Src + 5, -30}, {kOutput, 1.4f}});
        prog("FX Chaos Orbit",    {{kDryWet, 65}, {kRevMix, 55}, {kSize, 75}, {kShimmer, 10}, {kBloom, 55},
                                   {kRevPre, 40}, {kEnsMix, 35}, {kDlyMix, 10}, {kEvoDepth, 30}, {kChaosRate, 0.5f}, {kWalkRate, 0.1f},
                                   {kM1Src, kSChaos}, {kM1Src + 1, kDPan}, {kM1Src + 2, 60},
                                   {kM1Src + 3, kSWalk}, {kM1Src + 4, kDWidth}, {kM1Src + 5, 30},
                                   {kM1Src + 6, kSChaos}, {kM1Src + 7, kDShim}, {kM1Src + 8, 15},
                                   {kBinOn, 1}, {kBinDepth, 70}, {kOutput, 0.0f}});
        prog("SYNTH Macro Space", {{kDryWet, 55}, {kRevMix, 50}, {kSize, 55}, {kShimmer, 15}, {kBloom, 40},
                                   {kEnsMix, 25}, {kDlyMix, 10}, {kEvoDepth, 25},
                                   {kMac1DstA, kDSize}, {kMac1DstA + 1, 45}, {kMac1DstA + 2, kDRevMix}, {kMac1DstA + 3, 40},
                                   {kMac1DstA + 4, kDShim}, {kMac1DstA + 5, 50},
                                   {kMac1DstA + 6, kDDlyMix}, {kMac1DstA + 7, 60}, {kMac1DstA + 8, kDDlyFb}, {kMac1DstA + 9, 40},
                                   {kMac1DstA + 10, kDWidth}, {kMac1DstA + 11, 25},
                                   {kMac1DstA + 12, kDGrnMix}, {kMac1DstA + 13, 60}, {kMac1DstA + 14, kDGrnDens}, {kMac1DstA + 15, 30},
                                   {kMac1DstA + 16, kDGrnSpray}, {kMac1DstA + 17, 50},
                                   {kMac1DstA + 18, kDAir}, {kMac1DstA + 19, -70}, {kMac1DstA + 20, kDDrive}, {kMac1DstA + 21, 50},
                                   {kMac1DstA + 22, kDLowCut}, {kMac1DstA + 23, 25}, {kOutput, 0.0f}});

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
        // 1.10 (appended; same ids, names and ranges as Nebula's; defaults = kLateDef: everything off).
        addParam(floatParam ("shimblend", "Shim Blend",   0.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("shimmode",  "Shim Mode",    {"Normal", "Reverse", "Swell", "Both"}, 0));
        const std::vector<std::string> dsts = {"Off", "Size", "Shimmer", "Bloom", "Rev Mix", "Rev Damp",
                                               "Dly Mix", "Dly Fdbk", "Ens Mix", "Tape", "Air", "Low Cut",
                                               "Width", "Pan", "Dry/Wet", "Shim Bld", "Grn Mix", "Grn Size",
                                               "Grn Dens", "Grn Spry", "Str Mix", "Str Dcy", "Str Brt"};
        for (int m = 1; m <= 4; ++m)
            addParam(floatParam(("macro" + std::to_string(m)).c_str(), ("Macro " + std::to_string(m)).c_str(), 0.0f, 100.0f, 0.0f, "%", 0));
        for (int m = 1; m <= 4; ++m)
            for (const char* r : {"A", "B", "C"})
            {
                const std::string n = std::to_string(m);
                addParam(choiceParam(("mac" + n + "dst" + r).c_str(), ("Mac" + n + " Dest " + r).c_str(), dsts, 0));
                addParam(floatParam (("mac" + n + "amt" + r).c_str(), ("Mac" + n + " Amt " + r).c_str(), -100.0f, 100.0f, 0.0f, "%", 0));
            }
        addParam(logParam   ("chaosrate", "Chaos Rate",   0.01f, 5.0f, 0.2f, "x", 2));
        addParam(logParam   ("walkrate",  "Walk Rate",    0.01f, 5.0f, 0.2f, "Hz", 2));
        addParam(logParam   ("followtime","Follow Time",  10.0f, 3000.0f, 300.0f, "ms", 0));
        addParam(floatParam ("followgain","Follow Gain",  0.0f, 100.0f, 50.0f, "%", 0));
        for (int i = 1; i <= 4; ++i)
        {
            const std::string n = std::to_string(i);
            addParam(choiceParam(("m" + n + "src").c_str(), ("Mod" + n + " Src").c_str(), {"Off", "Chaos", "Walk", "Follow"}, 0));
            addParam(choiceParam(("m" + n + "dst").c_str(), ("Mod" + n + " Dest").c_str(), dsts, 0));
            addParam(floatParam(("m" + n + "amt").c_str(), ("Mod" + n + " Depth").c_str(), -100.0f, 100.0f, 0.0f, "%", 0));
        }
        addParam(boolParam  ("binaural",  "Binaural",     false));
        addParam(floatParam ("bindepth",  "3D Depth",     0.0f, 100.0f, 70.0f, "%", 0));
        if (numParams() != kNumParams) mpc::log("Nebula FX: parameter count mismatch");
        for (int k = 0; k < kNumLate; ++k)
            if (kLateDef[k] != param(kLateFirst + k).def) mpc::log("Nebula FX: kLateDef mismatch");
        // Morphed: every continuous parameter a program sets. Not morphed (stay A): Freeze,
        // Rev Mode, Shim Intvl, Dly Sync, Dly Div, Orbit, Orbit Len, Evo Freeze, the buttons,
        // Quality, Evo Sync, Evo Div, the Morph parameters themselves, Grain Pitch, Grain Freeze,
        // Evo Grain, Root, Scale, Str Range (1.7). 1.10: Shim Blend, Macro 1-4, the source rates,
        // Follow Gain and 3D Depth morph; Shim Mode, the destinations, the route depths (Mac Amt /
        // Mod Depth: a depth only means something with its own destination) and Binaural stay A.
        morph_.init(*this, kNumParams, (int)progVals_.size());
        for (int g = 0; g < (int)progVals_.size(); ++g)
        {
            for (int i = 0; i < kNumProg; ++i) morph_.setValue(*this, g, i, progVals_[(size_t)g][(size_t)i]);
            for (int k = 0; k < kNumGrain; ++k) morph_.setValue(*this, g, kGrainMix + k, grainProg_[(size_t)g][(size_t)k]);
            for (int k = 0; k < kNumStr; ++k) morph_.setValue(*this, g, kStrMix + k, strProg_[(size_t)g][(size_t)k]);
            for (int k = 0; k < kNumLate; ++k) morph_.setValue(*this, g, kLateFirst + k, lateProg_[(size_t)g][(size_t)k]);   // 1.10
        }
        for (int i = 0; i < kNumParams; ++i)
            if ((i < kNumProg || i >= kGrainMix) && param(i).kind == mpc::Param::Kind::Float && !routeDepth(i)) morph_.morphParam(i);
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
        // 1.10: modulation slew (~20 ms per 128-sample tick), Swell onset envelopes.
        modSlew_ = 1.0f - std::exp(-(float)kTick / (0.02f * sr_));
        swAf_ = 1.0f - std::exp(-1.0f / (0.001f * sr_)); swRf_ = 1.0f - std::exp(-1.0f / (0.03f * sr_));
        swSc_ = 1.0f - std::exp(-1.0f / (0.3f * sr_));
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
            // 1.11.2: no ramp after a reset; the 1.11.1 steps until the post-load glide is done.
            revDry0_ = revDry_; revWet0_ = revWet_; width0_ = widthTick_ = ctl_.width;
            mixRamp_ = wRamp_ = false; mixLegacy_ = true; mixSettledPrev_ = false;
            ens0_ = ensTick_ = ctl_.ensDepth; ensRamp_ = false; ensLegacy_ = true; ensSettledPrev_ = false;   // 1.11.4
            delay_.snapTime(dlyTarget_);
            output_.snap(dbToGain(pv(kOutput)));
            dryWet_.snap(clamp(pv(kDryWet) * 0.01f, 0.0f, 1.0f));
            input_.snap(dbToGain(pv(kInput)));
            grain_.reset(); grain_.snap(clock_);   // 1.4: a project opens with its Grain Mix (no ramp)
            spec_.reset();
            strings_.reset(); strings_.snap(clock_);   // 1.7: a project opens with its Str Mix (no ramp)
            // 1.10: sources from their start (a staged project's below), slews at rest, ears at rest.
            src_ = SrcState(); follow_ = followAcc_ = 0.0f;
            for (auto& m : modCur_) m = 0.0f;
            pan0_ = pan1_ = 0.0f; bin_.enable();
            swF_ = swS_ = 0.0f; swHold_ = 0; swPend_ = false;
        }
        // A project load: the staged evolution state replaces the live one (lanes glide).
        if (stagePending_.exchange(false, std::memory_order_acquire))
        {
            evo_ = stage_.live;
            cap_ = stage_.cap;
            capValid_ = stage_.capValid;
            forceGlide_ = true;
            // 1.10: the sources go on from the project's (older projects: keep running, no captured ones).
            if (stage_.hasSrc) fromSave(stage_.src, src_);
            srcCapValid_ = stage_.srcCapValid;
            srcCap_ = SrcState();
            if (srcCapValid_) fromSave(stage_.srcCap, srcCap_);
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
                if (swPend_) { swPend_ = false; reverb_.swellTrigger(); }   // 1.10 Swell: an input onset
                modTick();   // 1.10: sources, routes and macros (nothing while unused)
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

        // 1.10: Follow (the input's level) and Swell's onset detector read the chain input after Input,
        // Low Cut and Air (no rumble); separate loops, so nothing extra runs per sample while unused.
        if (followOn_) for (int k = 0; k < m; ++k) followAcc_ += tL[k] * tL[k] + tR[k] * tR[k];
        if (shimMode_ & 2) for (int k = 0; k < m; ++k) swellDetect(tL[k], tR[k]);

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

        // Stage 3: the rest, one stage of the chain after the other over the segment (nothing feeds back from a later
        // stage to an earlier one: same values as sample by sample).
        // 1.10: the wet Pan / Binaural stage is compiled into its own copy of the loop (P = true), so the
        // default loop is the 1.9 one (no per-sample test, no extra registers in the hot path).
        if (binOn_ || pan0_ != 0.0f || pan1_ != 0.0f) stage3<true>(xL, xR, tL, tR, hc, L, R, m, c0);
        else stage3<false>(xL, xR, tL, tR, hc, L, R, m, c0);
    }

    // Stage 3 of processSegment(): the rest (P: with the 1.10 wet Pan / Binaural).
    template <bool P>
    void stage3(const float* xL, const float* xR, float* tL, float* tR, const float* hc, float* L, float* R, int m, uint64_t c0)
    {
        if (P && binOn_) bin_.begin((float)kTick);   // 1.10: ear delays ramp across the tick
        const float tick0 = (float)(c0 % (uint64_t)kTick), dp = (pan1_ - pan0_) / (float)kTick;
        for (int k = 0; k < m; ++k)
        {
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

            tL[k] = l; tR[k] = rr;
        }

        // Ensemble -> Delay -> Reverb -> Spectral Freeze.
        // 1.11.4: an Ens Depth move ramps across the tick as well (see fxTick()).
        float mixA[kTick], depth[kTick], wetL[kTick], wetR[kTick];
        for (int k = 0; k < m; ++k)
        {
            mixA[k] = ctl_.ensMix;
            depth[k] = ensRamp_ ? ens0_ + (ctl_.ensDepth - ens0_) * ((tick0 + (float)(k + 1)) * (1.0f / (float)kTick)) : ctl_.ensDepth;
        }
        ens_.run(tL, tR, mixA, depth, m);
        for (int k = 0; k < m; ++k) delay_.process(tL[k], tR[k], ctl_.dlyMix);
        reverb_.run(tL, tR, wetL, wetR, m);
        for (int k = 0; k < m && spec_.needsRun(); ++k) spec_.process(wetL[k], wetR[k]);   // 1.5 (idle: skipped)

        for (int k = 0; k < m; ++k)
        {
            const float xl = xL[k], xr = xR[k];
            float l = tL[k], rr = tR[k];
            const float wl = wetL[k], wr = wetR[k];
            // 1.11.2: a Rev Mix / Width knob glide ramps the dry / wet gains and the width across the
            // tick instead of stepping every 128 samples (zipper; see fxTick()).
            float gd = revDry_, gw = revWet_, wd = ctl_.width;
            if (mixRamp_ || wRamp_)
            {
                const float t = (tick0 + (float)(k + 1)) * (1.0f / (float)kTick);
                if (mixRamp_) { gd = revDry0_ + (revDry_ - revDry0_) * t; gw = revWet0_ + (revWet_ - revWet0_) * t; }
                if (wRamp_) wd = width0_ + (ctl_.width - width0_) * t;
            }
            l = l * gd + wl * gw;
            rr = rr * gd + wr * gw;

            // Width (M/S) and DC blocker on the wet path.
            const float mid = 0.5f * (l + rr), side = 0.5f * (l - rr) * wd;
            l = sanitize(dcL_.process(mid + side));
            rr = sanitize(dcR_.process(mid - side));
            // 1.10 wet pan (the Pan destination), ramped across the tick: Binaural = an azimuth through
            // the ear delays / head shadow (NebulaBinaural.h, as Nebula), else an equal-power balance.
            // Skipped while centred and Binaural is Off (the 1.9 path).
            if (P)
            {
                const float t = tick0 + (float)(k + 1);
                const float pm = 0.5f * (l + rr), ps = 0.5f * (l - rr);
                if (binOn_)
                {
                    float ear[2];
                    bin_.ear(pm, t, ear);
                    l = ear[0] + ps; rr = ear[1] - ps;
                }
                else
                {
                    const float pp = pan0_ + dp * t;
                    l = (pm + ps) * std::sqrt(1.0f - pp); rr = (pm - ps) * std::sqrt(1.0f + pp);
                }
            }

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
            for (int k = 0; k < kNumLate; ++k) set(kLateFirst + k, lateProg_[(size_t)pr][(size_t)k]);   // 1.10
        }
    }

    // 1.8 talking values (Nebula/src/NebulaText.h, shared with Nebula): what a switch / choice
    // does, and the unit of times, frequencies and levels (the MPC does not show the unit label).
    // UI thread only: no effect on the sound.
    // 1.11 telling values (as Nebula 1.50, NebulaText.h tell()): the 1.8-1.10 text, then for a
    // continuous parameter a word for what its value does to the sound before the number
    // ("Hall 65 %", "Echoes 40 %"). UI thread only: no effect on the sound.
    bool formatValue(int index, float plain, std::string& out) override
    {
        if (!formatPlain(index, plain, out)) return false;
        using namespace nebtext;
        static constexpr Word kWEvoSpd[4] = {{15.0f, "Glacial"}, {40.0f, "Slow"}, {70.0f, "Flowing"}, {0.0f, "Fast"}};
        static constexpr Word kWAmount[3] = {{25.0f, "Subtle"}, {60.0f, "Strong"}, {0.0f, "Wild"}};
        static constexpr Word kWVar[3]    = {{25.0f, "Close"}, {65.0f, "Varied"}, {0.0f, "New"}};
        static constexpr Word kWWide[3]   = {{60.0f, "Narrow"}, {110.0f, "Wide"}, {0.0f, "Huge"}};   // Width 0..150 %
        switch (index)
        {
            case kSize:       tell(kWRoom, plain, out); break;
            case kRevPre:     tell(kWPreDly, plain, out); break;
            case kRevDamp:    tell(kWDamp, plain, out); break;
            case kBloom:      tell(kWBloom, plain, out); break;
            case kShimmer:    tell(kWShimmer, plain, out); break;
            case kRevMix: case kDlyMix: case kGrainMix: case kStrMix: tell(kWMix, plain, out); break;
            case kDlyFb:      tell(kWDlyFb, plain, out); break;
            case kDlyTone:    tell(kWDlyTone, plain, out); break;
            case kDlyTime:    tell(kWDlyTime, plain, out); break;
            case kEnsMix:     tell(kWEns, plain, out); break;
            case kDrive:      tell(kWDrive, plain, out); break;
            case kAir:        tell(kWAir, plain, out); break;
            case kLowCut:     tell(kWLowCut, plain, out); break;
            case kWow:        tell(kWWow, plain, out); break;
            case kWidth:      tell(kWWide, plain, out); break;
            case kGrainSprd: case kStrSpread: tell(kWWidth, plain, out); break;
            case kEvoSpeed:   tell(kWEvoSpd, plain, out); break;
            case kEvoDepth:   tell(kWAmount, plain, out); break;
            case kVariation:  tell(kWVar, plain, out); break;
            case kGrainSize:  tell(kWGrainSize, plain, out); break;
            case kGrainDens:  tell(kWGrainDens, plain, out); break;
            case kGrainSpray: tell(kWSpray, plain, out); break;
            case kStrDecay:   tell(kWStrRing, plain, out); break;
            case kStrBright:  tell(kWBright, plain, out); break;
            case kStrDetune:  tell(kWStrDetune, plain, out); break;
            case kWalkRate:   tell(kWRateHz, plain, out); break;
            case kChaosRate:  tell(kWChaos, plain, out); break;    // 1.11.3
            case kDryWet:     tell(kWMix, plain, out); break;      // 1.11.3 ("Dry" / "Wet" at the ends stay)
            case kFollowTime: tell(kWFollow, plain, out); break;
            default: break;
        }
        return true;
    }

    bool formatPlain(int index, float plain, std::string& out)   // 1.11: the 1.8-1.10 texts
    {
        using namespace nebtext;
        // 1.9 status texts (as Nebula 1.29): CAPTURE "Stored" / RECALL "Ready" once a moment is
        // stored, RE-EVOLVE "Gen n" once re-evolved; before that "Tap" (1.13: every
        // press acts, Off / On means nothing). Read from the published evolution state (seqlock, no allocation);
        // the MPC asks for the text when it redraws the control.
        if (index == kCapture || index == kRecall || index == kReEvolve)
        {
            uint32_t w[kPubWords];
            readPub(w);
            if (index == kReEvolve)
            {
                if (w[3] == 0) { out = "Tap"; return true; }
                out = "Gen " + std::to_string(w[3] % 1000u);
                return true;
            }
            if (w[4] == 0) { out = "Tap"; return true; }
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
            case kShimBlend: case kMacro1: case kMacro2: case kMacro3: case kMacro4:   // 1.10
                return offAtZero(param(index), plain, out);
            case kBinOn:      return onOff(plain, "Off", "On: 3D", out);           // 1.10
            case kWidth: case kGrainSprd: case kStrSpread: return monoAtZero(param(index), plain, out);
            default: break;
        }
        return withUnit(param(index), plain, out);
    }

    // ---- state: the evolution position (live and captured) -------------------------------
    // Extra state: "NFX" u8 schema(8; 7 = before 1.10, 6 = before 1.7, 5 = before 1.6, 4 = before 1.5, 3 = before 1.4, 2 = before 1.3, 1 = before 1.2, same layout) | live {f64 t, u32 seed, u32 gen} | u8 capValid |
    //              captured {f64 t, u32 seed, u32 gen}   (little endian, 37 bytes)
    //              schema 8 (1.10): + u8 1 | live sources {f64 x, y, z, f32 walk, walkS, u32 walk counter} |
    //              u8 sources captured | captured sources   (74 bytes more)
    void saveExtraState(std::vector<uint8_t>& out) override
    {
        uint32_t w[kPubWords];
        if (stagePending_.load(std::memory_order_acquire))
        {
            // Loaded but not yet applied by the audio thread: save what was loaded.
            pack(stage_.live, w); w[4] = stage_.capValid ? 1u : 0u; pack(stage_.cap, w + 5);
            SrcState a, b; fromSave(stage_.src, a); fromSave(stage_.srcCap, b);
            packSrc(a, w + 9); packSrc(b, w + 18); w[27] = stage_.srcCapValid ? 1u : 0u;
        }
        else readPub(w);
        out.push_back('N'); out.push_back('F'); out.push_back('X'); out.push_back(kSchema);
        for (int i = 0; i < 4; ++i) putU32(out, w[i]);
        out.push_back((uint8_t)(w[4] ? 1 : 0));
        for (int i = 5; i < 9; ++i) putU32(out, w[i]);
        out.push_back(1);                                    // 1.10: the sources
        for (int i = 9; i < 18; ++i) putU32(out, w[i]);
        out.push_back((uint8_t)(w[27] ? 1 : 0));
        for (int i = 18; i < 27; ++i) putU32(out, w[i]);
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
        // Projects saved before 1.10 (schema < 8): every 1.10 parameter off / default, and Shim Intvl +12
        // where Rev Mode is Classic (Classic ignored it before 1.10: the same sound).
        if (!nfx || d[3] < 8)
        {
            for (int i = kLateFirst; i < kNumParams; ++i) set(i, param(i).def);
            if (getInt(kRevMode) == 0) set(kShimInt, 0.0f);
        }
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
        // 1.10 (schema 8): the sources, live and captured (ignored when out of range).
        if (d[3] >= 8 && size >= 37 + 74 && d[37] == 1)
        {
            s.hasSrc = readSrc(d + 38, s.src);
            s.srcCapValid = s.hasSrc && d[74] == 1 && readSrc(d + 75, s.srcCap);
        }
        stage_ = s;
        stagePending_.store(true, std::memory_order_release);
    }

private:
    static constexpr int kTick = 128;          // control interval (absolute sample grid)
    static constexpr int kHiLatency = 31;      // TapeHi latency in samples
    static constexpr uint8_t kSchema = 8;   // 2 = 1.2 (Evo Sync params exist), 3 = 1.3 (Morph), 4 = 1.4 (Grain), 5 = 1.5 (Freeze Mode), 6 = 1.6 (Evo Grain), 7 = 1.7 (Strings), 8 = 1.10 (late params, sources)
    static constexpr int kPubWords = 28;    // 0-8 evolution, 9-17 live sources, 18-26 captured, 27 captured flag (1.10)
    enum Quality { kQEco = 0, kQNormal, kQHigh };

    struct EvoState { double t = 0.0; uint32_t varSeed = EvoLanes::kBaseSeed, gen = 0; };
    struct SrcSave { double x = -6.0, y = -8.0, z = 22.0; float walk = 0.0f, walkS = 0.0f; uint32_t walkN = 0; };
    struct SrcState { double x = -6.0, y = -8.0, z = 22.0; float walk = 0.0f, walkS = 0.0f; uint32_t walkN = 0; };   // 1.10 (live)
    struct Staged { EvoState live, cap; bool capValid = false; bool hasSrc = false, srcCapValid = false; SrcSave src, srcCap; };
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
        std::vector<float> late(kLateDef, kLateDef + kNumLate);   // 1.10: late values (defaults: off)
        for (const auto& p : ov)
        {
            if (p.first >= kLateFirst) { late[(size_t)(p.first - kLateFirst)] = p.second; continue; }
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
        lateProg_.push_back(late);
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
        dwBase_ = clamp(pv(kDryWet) * 0.01f, 0.0f, 1.0f);
        dryWet_.setTarget(modCur_[kDDryWet] != 0.0f ? clamp(dwBase_ + modCur_[kDDryWet], 0.0f, 1.0f) : dwBase_);
        readLate(bpm);
        input_.setTarget(cached(cInGain_, clamp(pv(kInput), -24.0f, 12.0f), [](float v) { return dbToGain(v); }));
    }

    // 1.10 late parameters (per block): shimmer voices, routes, macros, sources, binaural.
    void readLate(double /*bpm*/)
    {
        shimMode_ = clamp(getInt(kShimMode), 0, 3);
        blendBase_ = clamp(pv(kShimBlend) * 0.01f, 0.0f, 1.0f);
        shimBlend_ = blendBase_;
        revClassic_ = getInt(kRevMode) == 0;
        grainSizeBase_ = grain_.sizeMsT; grainDensBase_ = grain_.densT;
        strMixBase_ = strings_.mixT; strDecayBase_ = strings_.decayT; strBrightBase_ = strings_.brightT;
        bool on = false, ch = false, wk = false, fl = false;
        for (int s = 0; s < 4; ++s)
        {
            slotSrc_[s] = clamp(getInt(kM1Src + 3 * s), 0, kNumSrc - 1);
            slotDst_[s] = clamp(getInt(kM1Src + 3 * s + 1), 0, kNumDest - 1);
            slotAmt_[s] = clamp(get(kM1Src + 3 * s + 2) * 0.01f, -1.0f, 1.0f);   // a route depth: not morphed
            if (slotSrc_[s] == kSOff || slotDst_[s] == kDOff || slotAmt_[s] == 0.0f) { slotAmt_[s] = 0.0f; continue; }
            on = true;
            ch = ch || slotSrc_[s] == kSChaos; wk = wk || slotSrc_[s] == kSWalk; fl = fl || slotSrc_[s] == kSFollow;
        }
        for (int m = 0; m < 4; ++m)
        {
            macroVal_[m] = clamp(pv(kMacro1 + m) * 0.01f, 0.0f, 1.0f);
            for (int r = 0; r < 3; ++r)
            {
                macroDst_[m][r] = clamp(getInt(kMac1DstA + 6 * m + 2 * r), 0, kNumDest - 1);
                macroAmt_[m][r] = clamp(get(kMac1DstA + 6 * m + 2 * r + 1) * 0.01f, -1.0f, 1.0f);
                if (macroDst_[m][r] == kDOff) macroAmt_[m][r] = 0.0f;
                on = on || macroAmt_[m][r] != 0.0f;
            }
        }
        modOn_ = on; chaosOn_ = ch; walkOn_ = wk;
        if (fl && !followOn_) followAcc_ = 0.0f;
        followOn_ = fl;
        if (!fl) follow_ = 0.0f;
        if (!wk) src_.walk = src_.walkS = 0.0f;
        // Source coefficients only for the sources a route uses (cached: the maths runs when a rate moves).
        const float tickSec = (float)kTick / sr_;
        if (ch) chaosDt_ = 0.5 * 0.4 * (double)clamp(pv(kChaosRate), 0.01f, 5.0f) * (32.0 / (double)sr_);   // 8 Heun steps per tick (= Nebula's 2 per 32 samples)
        if (wk)
        {
            const float wr = clamp(pv(kWalkRate), 0.01f, 5.0f);
            walkStep_ = cached(cWalkStep_, wr, [tickSec](float v) { return 1.7f * std::sqrt(v * tickSec); });
            walkCoef_ = cached(cWalkCoef_, wr, [tickSec](float v) { return 1.0f - std::exp(-6.2832f * v * 2.0f * tickSec); });
        }
        if (fl)
        {
            const float ft = clamp(pv(kFollowTime), 10.0f, 3000.0f) * 0.001f;
            followRel_ = cached(cFolRel_, ft, [tickSec](float v) { return 1.0f - std::exp(-tickSec / v); });
            followAtk_ = cached(cFolAtk_, ft, [tickSec](float v) { return 1.0f - std::exp(-tickSec / (0.25f * v)); });
            followShift_ = (clamp(pv(kFollowGain), 0.0f, 100.0f) - 50.0f) * 0.4f;   // +-20 dB
        }
        const bool bo = getBool(kBinOn);
        if (bo && !binOn_) bin_.enable();
        binOn_ = bo;
        binDepth_ = clamp(pv(kBinDepth) * 0.01f, 0.0f, 1.0f);
    }

    // 1.10 sources and routes, once per tick (before evolveTick(), which clears the CAPTURE / RECALL
    // requests): CAPTURE stores the sources, RECALL puts them back (exact replay, as in Nebula 1.44).
    void modTick()
    {
        if (captureReq_) { srcCap_ = src_; srcCapValid_ = true; }
        if (recallReq_ && (capValid_ || captureReq_) && srcCapValid_) src_ = srcCap_;
        pan0_ = pan1_;
        if (!modOn_ && !modActive_)   // idle: every destination at rest, only the binaural ramp moves on
        {
            bin_.tick(binOn_, pan1_, binDepth_, sr_);
            return;
        }
        float raw[kNumDest] = {};
        if (modOn_)
        {
            if (chaosOn_) nebula::Sources::lorenz(src_.x, src_.y, src_.z, chaosDt_, 8);
            if (walkOn_) nebula::Sources::walk(src_.walk, src_.walkS, src_.walkN, walkStep_, walkCoef_);
            if (followOn_)
            {
                const float ms = followAcc_ * (1.0f / (2.0f * (float)kTick));
                followAcc_ = 0.0f;
                const float db = 10.0f * std::log10(ms + 1.0e-12f);
                const float t = clamp((db + 60.0f + followShift_) * (1.0f / 48.0f), 0.0f, 1.0f);
                follow_ += (t > follow_ ? followAtk_ : followRel_) * (t - follow_);
                if (follow_ < 1.0e-6f) follow_ = 0.0f;
            }
            const float sv[kNumSrc] = {0.0f, chaosOn_ ? nebula::Sources::chaosValue(src_.x) : 0.0f, src_.walkS, follow_};
            for (int s = 0; s < 4; ++s)
                if (slotAmt_[s] != 0.0f) raw[slotDst_[s]] += sv[slotSrc_[s]] * slotAmt_[s];
            for (int m = 0; m < 4; ++m)
                for (int r = 0; r < 3; ++r)
                    if (macroAmt_[m][r] != 0.0f) raw[macroDst_[m][r]] += macroVal_[m] * macroAmt_[m][r];
        }
        bool any = false;
        for (int d = 1; d < kNumDest; ++d)
        {
            float& c = modCur_[d];
            if (c != raw[d]) { c += modSlew_ * (raw[d] - c); if (std::fabs(raw[d] - c) < 1.0e-6f) c = raw[d]; }
            any = any || c != 0.0f;
        }
        modActive_ = any;
        pan1_ = clamp(modCur_[kDPan], -1.0f, 1.0f);
        bin_.tick(binOn_, pan1_, binDepth_, sr_);
        if (modCur_[kDDryWet] != 0.0f) dryWet_.setTarget(clamp(dwBase_ + modCur_[kDDryWet], 0.0f, 1.0f));
        else if (lastDw_ != 0.0f) dryWet_.setTarget(dwBase_);
        lastDw_ = modCur_[kDDryWet];
    }

    // 1.10: the slewed route sums on the evolved targets (one unit = the destination's whole range;
    // Low Cut / Grain Size / Grain Dens / Str Decay in octaves of their log range). Only while a route
    // is (or was) active: else nothing is touched.
    void applyMod()
    {
        const float* o = modCur_;
        auto add01 = [&](float& x, int d) { if (o[d] != 0.0f) x = clamp(x + o[d], 0.0f, 1.0f); };
        add01(tgt_.size, kDSize); add01(tgt_.shim, kDShim); add01(tgt_.bloom, kDBloom); add01(tgt_.revMix, kDRevMix);
        add01(tgt_.damp, kDDamp); add01(tgt_.dlyMix, kDDlyMix); add01(tgt_.ensMix, kDEnsMix); add01(tgt_.drive, kDDrive);
        if (o[kDDlyFb] != 0.0f) tgt_.dlyFb = clamp(tgt_.dlyFb + 0.95f * o[kDDlyFb], 0.0f, 0.95f);
        if (o[kDAir] != 0.0f) tgt_.airDb = clamp(tgt_.airDb + 8.0f * o[kDAir], -3.0f, 11.0f);
        if (o[kDLowCut] != 0.0f) tgt_.lowCut = clamp(tgt_.lowCut * std::exp2(4.6439f * o[kDLowCut]), 20.0f, 500.0f);   // log2(25)
        if (o[kDWidth] != 0.0f) tgt_.width = clamp(tgt_.width + 1.5f * o[kDWidth], 0.0f, 1.5f);
        if (o[kDShimBlend] != 0.0f) shimBlend_ = clamp(blendBase_ + o[kDShimBlend], 0.0f, 1.0f);
        if (o[kDGrnMix] != 0.0f) grain_.mixT = clamp((evoGrain_ ? grain_.mixT : grainMixBase_) + o[kDGrnMix], 0.0f, 1.0f);
        if (o[kDGrnSpray] != 0.0f) grain_.sprayT = clamp((evoGrain_ ? grain_.sprayT : grainSprayBase_) + o[kDGrnSpray], 0.0f, 1.0f);
        if (o[kDGrnSize] != 0.0f) grain_.sizeMsT = clamp(grainSizeBase_ * std::exp2(4.6439f * o[kDGrnSize]), 20.0f, 500.0f);
        if (o[kDGrnDens] != 0.0f) grain_.densT = clamp(grainDensBase_ * std::exp2(5.3219f * o[kDGrnDens]), 1.0f, 40.0f);   // log2(40)
        if (o[kDStrMix] != 0.0f) strings_.mixT = clamp(strMixBase_ + o[kDStrMix], 0.0f, 1.0f);
        if (o[kDStrDecay] != 0.0f) strings_.decayT = clamp(strDecayBase_ * std::exp2(4.9069f * o[kDStrDecay]), 1.0f, 30.0f);   // log2(30)
        if (o[kDStrBright] != 0.0f) strings_.brightT = clamp(strBrightBase_ + o[kDStrBright], 0.0f, 1.0f);
    }

    // 1.10 Swell onsets, per input sample (only while Shim Mode has Swell).
    void swellDetect(float l, float r)
    {
        const float x = std::max(std::fabs(l), std::fabs(r));
        swF_ += (x > swF_ ? swAf_ : swRf_) * (x - swF_);
        swS_ += swSc_ * (x - swS_);
        if (swHold_ > 0) { --swHold_; return; }
        if (swF_ > 1.0e-3f && swF_ > 2.5f * swS_) { swPend_ = true; swHold_ = (int)(0.15f * sr_); }
    }

    static void fromSave(const SrcSave& a, SrcState& b)
    { b.x = a.x; b.y = a.y; b.z = a.z; b.walk = a.walk; b.walkS = a.walkS; b.walkN = a.walkN; }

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
        if (modActive_) applyMod();   // 1.10 routes and macros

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
        // 1.11.2: the previous tick's gains / width (stage3 ramps between them and this tick's).
        revDry0_ = revDry_; revWet0_ = revWet_; width0_ = widthTick_; widthTick_ = ctl_.width;
        ens0_ = ensTick_; ensTick_ = ctl_.ensDepth;   // 1.11.4
        freeze_ += (freezeT_ - freeze_) * freezeCoef_;
        if (std::fabs(freezeT_ - freeze_) < 1.0e-4f) freeze_ = freezeT_;
        delay_.set(dlyTarget_, ctl_.dlyFb, dlyTone_, true);
        reverb_.setLush(revLush_, shimInt_);
        // 1.10 shimmer voices (as Nebula 1.32): Shim Intvl drives the Classic shimmer too when Rev Mode is
        // Classic; Blend and Reverse / Swell in both modes. Never called until one of them is used (the
        // 1.9 path, bit for bit); then every tick (so a Blend / Reverse fades out properly).
        if (!extUsed_ && (shimBlend_ > 0.0f || shimMode_ != 0 || (revClassic_ && shimInt_ != 0))) extUsed_ = true;
        if (extUsed_) reverb_.setShimmerExt(revClassic_ ? shimInt_ : 0, shimBlend_, shimMode_);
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
        // 1.11.2: Rev Mix and Width glided (~50 ms, one-pole per tick) in steps of 128 samples: a knob
        // jump or turn made a zipper on the dry / wet gains and the M/S width (stresstest jumps: up to
        // 16 block-boundary clicks in 0.4 s). Now a per-tick move larger than 0.002 (gains) / 0.005
        // (width) ramps across the tick. Smaller moves (evolution, which moves the width by < 0.002 per
        // tick, the end of a glide) still step, and until the glide that follows a reset / program
        // change is done (both within 1e-3 of their targets, one tick later) the 1.11.1 steps stay
        // (mixLegacy_): every factory program and project renders bit for bit as 1.11.1.
        if (mixSettledPrev_) mixLegacy_ = false;
        mixSettledPrev_ = std::fabs(tgt_.revMix - ctl_.revMix) < 1.0e-3f && std::fabs(tgt_.width - ctl_.width) < 1.0e-3f;
        mixRamp_ = !mixLegacy_ && (std::fabs(revDry_ - revDry0_) > 0.002f || std::fabs(revWet_ - revWet0_) > 0.002f);
        wRamp_ = !mixLegacy_ && std::fabs(widthTick_ - width0_) > 0.005f;
        // 1.11.4: Ens Depth the same way (it stepped the chorus' delay sweep every tick: a jump 50 -> 100 %
        // moved the slow tap's excursion by ~0.75 ms at once, a click / pitch blip; FX program 14). A
        // per-tick move > 0.005 ramps (evolution moves it by < 0.005 per tick: it still steps); its own
        // legacy flag (not mixLegacy_, so the Rev Mix / Width ramps start exactly as in 1.11.3) keeps the
        // 1.11.3 steps until the glide after a reset / program change is done.
        if (ensSettledPrev_) ensLegacy_ = false;
        ensSettledPrev_ = std::fabs(tgt_.ensDepth - ctl_.ensDepth) < 1.0e-3f;
        ensRamp_ = !ensLegacy_ && std::fabs(ensTick_ - ens0_) > 0.005f;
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
        packSrc(src_, w + 9); packSrc(srcCap_, w + 18); w[27] = srcCapValid_ ? 1u : 0u;   // 1.10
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
    // 1.10 sources <-> 9 words / 36 bytes.
    static void packSrc(const SrcState& a, uint32_t* w)
    {
        const double v[3] = {a.x, a.y, a.z};
        for (int i = 0; i < 3; ++i) { uint64_t b; std::memcpy(&b, &v[i], 8); w[2 * i] = (uint32_t)b; w[2 * i + 1] = (uint32_t)(b >> 32); }
        std::memcpy(&w[6], &a.walk, 4); std::memcpy(&w[7], &a.walkS, 4); w[8] = a.walkN;
    }
    static bool readSrc(const uint8_t* p, SrcSave& a)
    {
        SrcSave t;
        double v[3];
        for (int i = 0; i < 3; ++i)
        {
            const uint64_t b = (uint64_t)getU32(p + 8 * i) | ((uint64_t)getU32(p + 8 * i + 4) << 32);
            std::memcpy(&v[i], &b, 8);
            if (!std::isfinite(v[i])) return false;
        }
        t.x = v[0]; t.y = v[1]; t.z = v[2];
        const uint32_t wa = getU32(p + 24), wb = getU32(p + 28);
        std::memcpy(&t.walk, &wa, 4); std::memcpy(&t.walkS, &wb, 4);
        t.walkN = getU32(p + 32);
        if (std::fabs(t.x) > 100.0 || std::fabs(t.y) > 100.0 || std::fabs(t.z) > 200.0 || !std::isfinite(t.walk) || !std::isfinite(t.walkS)
            || std::fabs(t.walk) > 1.0f || std::fabs(t.walkS) > 1.0f) return false;
        a = t;
        return true;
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
    float revDry0_ = 1.0f, revWet0_ = 0.0f;   // 1.11.2: gains of the previous tick
    float width0_ = 1.0f, widthTick_ = 1.0f;
    bool mixRamp_ = false, wRamp_ = false, mixLegacy_ = true, mixSettledPrev_ = false;
    float ens0_ = 0.5f, ensTick_ = 0.5f;   // 1.11.4: Ens Depth of the previous / this tick
    bool ensRamp_ = false, ensLegacy_ = true, ensSettledPrev_ = false;
    // 1.2.1 caches: f(x) recomputed only when x changed (bitwise compare).
    struct Cache1 { float x = 0.0f, y = 0.0f; bool valid = false; };
    template <class F> static float cached(Cache1& c, float x, F f)
    {
        if (!c.valid || !nebula::sameBits(x, c.x)) { c.valid = true; c.x = x; c.y = f(x); }
        return c.y;
    }
    Cache1 cSegLen_, cOutGain_, cInGain_;
    Cache1 cWalkStep_, cWalkCoef_, cFolRel_, cFolAtk_;   // 1.10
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

    // 1.10 late parameters: defaults (Shim Blend 0, Normal, macros 0 / routes Off, Chaos 0.2, Walk 0.2 Hz,
    // Follow 300 ms / 50 %, slots Off, Binaural Off, 3D Depth 70 %) and each program's values.
    static constexpr float kLateDef[kNumLate] = {0.0f, 0.0f,  0.0f, 0.0f, 0.0f, 0.0f,
                                                0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                                0.2f, 0.2f, 300.0f, 50.0f,
                                                0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                                0.0f, 70.0f};
    std::vector<std::vector<float>> lateProg_;
    static bool routeDepth(int i)   // Mac Amt / Mod Depth: not morphed (see the constructor)
    {
        return (i >= kMac1DstA && i <= kMacLast && ((i - kMac1DstA) & 1) == 1)
            || (i >= kM1Src && i <= kModLast && (i - kM1Src) % 3 == 2);
    }

    // 1.10 modulation: 4 slots (Chaos / Walk / Follow -> a destination) and 4 macros x 3 routes, summed
    // per 128-sample tick into modCur_ (slewed ~20 ms), applied to the evolved targets in evolveTick().
    // Nothing runs while no route has a source / macro, a destination and a depth (bit-exact 1.9).
    int slotSrc_[4] = {}, slotDst_[4] = {};
    float slotAmt_[4] = {};
    float macroVal_[4] = {}, macroAmt_[4][3] = {};
    int macroDst_[4][3] = {};
    bool modOn_ = false, chaosOn_ = false, walkOn_ = false, followOn_ = false, modActive_ = false, extUsed_ = false;
    float lastDw_ = 0.0f;
    float modCur_[kNumDest] = {}, modSlew_ = 0.1f;
    SrcState src_, srcCap_;
    bool srcCapValid_ = false;
    double chaosDt_ = 0.0;
    float walkStep_ = 0.0f, walkCoef_ = 0.0f;
    float follow_ = 0.0f, followAcc_ = 0.0f, followAtk_ = 0.1f, followRel_ = 0.01f, followShift_ = 0.0f;
    float dwBase_ = 0.5f, blendBase_ = 0.0f, shimBlend_ = 0.0f;
    float grainSizeBase_ = 120.0f, grainDensBase_ = 12.0f;
    float strMixBase_ = 0.0f, strDecayBase_ = 8.0f, strBrightBase_ = 0.5f;
    int shimMode_ = 0;
    bool revClassic_ = false;
    // 1.10 Swell on input onsets (an effect gets no notes): a fast and a slow envelope of the input;
    // an onset (fast > 2.5 x slow, above -60 dBFS, 150 ms apart) asks for a swell on the next tick.
    float swF_ = 0.0f, swS_ = 0.0f, swAf_ = 0.5f, swRf_ = 0.001f, swSc_ = 0.0001f;
    int swHold_ = 0;
    bool swPend_ = false;
    // 1.10 wet pan (the Pan destination) and the binaural space (NebulaBinaural.h, shared with Nebula).
    float pan0_ = 0.0f, pan1_ = 0.0f, binDepth_ = 0.7f;
    bool binOn_ = false;
    nebula::Binaural bin_;

    // UI-thread state load -> audio-thread reset().
    Staged stage_;
    std::atomic<bool> stagePending_{false};
    std::atomic<uint32_t> pubSeq_{0};
    std::atomic<uint32_t> pub_[kPubWords] = {};
};

MPC_PLUGIN_ENTRY(NebulaFX)
