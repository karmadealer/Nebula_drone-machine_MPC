// Nebula - ambient drone machine for the MPC, by KD.
//
// SPDX-License-Identifier: MIT
//
// PHASE 1: core drone engine, Hold system, filter/envelope, FX chain, 4 starter programs.
// Parameter ids and order are PERMANENT; new parameters are appended at the end of the enum.
//
// Signal flow
//   Voice (max 8, "Voices" limits how many sound):
//     Osc1 (morph Sine>Tri>Saw>Square, unison 1-7) + Osc2 (same) + Sub sine (-1 oct of Osc1)
//     pitch = note + octave/semi/fine + Drift (slow random walk per voice) + Wow (tape wobble)
//     -> stereo SVF low-pass (cutoff + slow filter LFO) -> amp ADSR x velocity
//   Noise layer: white noise -> band-pass (Noise Tone) x level x sum of voice envelopes
//   Bus: Low Cut (high-pass 20-200 Hz) -> Air (high shelf) -> Colour (1.10, off by default)
//        -> Tape saturation -> Ensemble
//        -> Stereo delay (sync, feedback, tone) -> Shimmer reverb (size, pre-delay, damping,
//        Bloom, shimmer, Freeze) -> DC blocker -> Master -> limiter -> soft clip
//
// Hold system (separate from Reverb Freeze), max 4 held notes:
//   Normal : HOLD works like a sustain pedal.
//   Latch  : HOLD keeps the last chord; a new chord (after all keys up) replaces it (crossfade).
//   Drone  : notes are added to the drone; playing a held note again removes it.
//   Layer  : the first chord after HOLD becomes the drone; later notes play normally on top.
//   HOLD off releases the held notes with Hold Fade; RELEASE (every press) does too and keeps
//   HOLD armed. Transport stop / All Notes Off: Normal releases everything; Latch, Drone and
//   Layer keep the drone and release only notes that were not held. Program change keeps HOLD,
//   its mode and the drone; the sound glides to the new program. Project reload restores the
//   held notes (Latch/Drone/Layer) from the extra state.
//
// PHASE 2: Evolution & Recall.
//   Evolution engine: 8 slow "lanes", each a pure function of (seed, lane, evolution clock t):
//     raw = mix(slow sine orbit, smoothstep-interpolated counter-hash random, Randomness)
//   so the trajectory is fully deterministic: no wall time, no call counting. t advances by
//   sample count (Evo Speed = segment length 120 s .. 2 s) or, with Orbit on and the transport
//   playing, is derived from the song position (Orbit Len bars, periodic: same bar = same sound).
//   Control work runs at ticks aligned to an absolute sample clock (32 samples; layout/FX every
//   128), so the result does not depend on the host's block size.
//   Lanes -> targets:  0 cutoff (+-1.25 oct)   1 osc1 morph   2 osc2 morph   3 osc1/osc2 balance
//     [x Evo Depth]    4 unison detune (x0.5..x2)  5 osc2 pitch (+-9 ct)   [x Depth x (1-Stability)]
//                      6 stereo spread + shimmer   7 ensemble depth + bloom + noise [x Depth x Movement]
//   Discontinuities (Recall, Re-Evolve, Orbit on/off, locate, knob jumps) are absorbed by a glide
//   offset that decays in ~1.5 s, so nothing jumps; the underlying trajectory stays exact.
//   Evo Freeze stops the clock (the sound continues; different from Reverb Freeze).
//   CAPTURE stores seed, generation, clock, filter-LFO and wow phases + a hash of the sound
//   parameters and held notes; RECALL returns to it (glides, then replays the same trajectory);
//   RE-EVOLVE picks a new seed: Variation blends the new random path with the preset's original
//   one. CAPTURE's value text shows Empty / Exact (recall is fully reproducible) / Approx.
//
// PHASE 3: Harmony & tuning (tables and pure functions in NebulaHarmony.h).
//   Drone Voices: every sounding note gets up to 4 chord tones (5th, Oct, ..., Quartal) with
//   Voicing (Close/Open/Wide) and Chord Oct. Each tone is a stereo pair of light oscillators
//   (osc 1 shape) in a per-voice "slot" that sums into the voice filter, so a chord costs far
//   less than extra voices. Slots crossfade (~1.5 s): a chord change keeps the common tones
//   and fades only the ones that change. Root + Scale move chord tones onto the scale.
//   Harmonic Drift: at harmony steps (every 2 evolution segments, from the evolution clock, so
//   deterministic, recallable, Orbit-locked and stopped by Evo Freeze) one tone may be
//   replaced or added; Stability limits how dissonant it may be (100 % = fifths/octaves only).
//   Tuning: Equal / Just (played notes 5-limit just relative to Root, chord tones pure over
//   their note; unison detune and drift still beat) / Cosmic (Just on a planetary tonic).
//   Pitch changes from tuning glide (~0.3 s). Everything runs on the 32/128-sample grid.
//
// PHASE 4: Mood macros (applied in readParams() on top of the parameters; every macro is
//   smoothed ~60 ms and is bit-exact neutral at its default, so old programs sound identical):
//   Drone  (50 = neutral): body - sub, chord level, noise, release/Hold Fade, lower Low Cut.
//   Space  (50 = neutral): reverb mix/size/pre-delay, delay mix, width.
//   Dream  (0 = off): unison spread + detune, wow, chorus, reverb size, Bloom, air.
//   Memory (0 = off): darker filter, tape saturation, wow/flutter + drift, reverb damping, less
//     shimmer/air, and a faint "dust" layer (tape hiss + sparse crackle) that follows the voices.
//   Both Dream and Memory high = a distant, dreamy memory.
//
// PHASE 5: Movement (shape math in NebulaMove.h; everything on the 32-sample grid).
//   Mod matrix: 4 LFOs (Sine, Triangle, Saw, Square, S&H, Smooth random walk; 0.002-5 Hz, i.e.
//   periods up to ~8 min) and 3 Gravity planets feed 8 slots (Source, Dest, Depth +-100 %).
//   Destinations (at 100 %): Pitch +-200 ct, Detune x2^+-1.5, Cutoff +-3 oct, Reso +-0.5,
//   Layer (equal-power osc1 <-> osc2, + = osc2), Pan, Width (bus M/S), Rev Send (gain into the
//   reverb x0..x2), Dly Fdbk +-0.5 (hard max 0.95), Shimmer +-60 %. Saw/Square/S&H have ~50 ms
//   soft edges, destinations are slewed (~10 ms; cutoff ~30 ms and rate-limited), so even all 8
//   slots at full depth do not click. Bus pan/width/level and the reverb send ramp per sample.
//   Gravity: three slow planets with period ratios 1 : 1.88 : 11.86 (Grav Period = planet 1);
//   Gravity > 0 routes them to cutoff + detune (1), pan + width (2), reverb send + shimmer (3).
//   They are also matrix sources (always running). LFO and Gravity phases are part of
//   CAPTURE / RECALL (exact) and of the project (extra state v6).
//   Flyby: FLYBY (every press) or a MIDI note (Fly Source, Fly Note; that note is consumed)
//   flies the drone past like a comet: Doppler pitch up then down, pan sweep, level swell and a
//   swell into the reverb. Fly Speed = pass length (30 s .. 3 s) and Doppler strength, Fly Dist =
//   closest distance (near: strong and loud; far: subtle and reverberant), Fly Dir L>R / R>L /
//   alternate / random. A new trigger during a pass starts a new one; the old one glides out.
//   With every Phase 5 parameter at its default the output is bit-identical to Phase 4.
//
// PHASE 6: Constellation (voice and step math in NebulaStars.h). The MPC discards plugin MIDI
//   out, so the "stars" are an internal voice: sparse, slow notes in the drone's key, mixed
//   into the synth bus before the FX (they go through tape, delay, shimmer reverb, movement).
//   Notes: Root + Scale (Notes = Scale; with Scale Free the drone's own notes and chord tones),
//   or only the pitch classes the drone is sounding (Notes = Chord); Star Range octaves up from
//   the Root in octave 4 + Star Oct; Just / Cosmic tuning like the drone. Stars fire only while
//   the drone has a note on (key or Hold). Step clock: Sync = Star Div of the MPC tempo (with
//   the transport playing the step comes from the song position, so the same bar plays the
//   same stars; stopped it runs on at the tempo); Free = one step every Star Rate seconds. With
//   Orbit on and the transport playing, the step comes from the position inside the orbit.
//   Each step: fire with probability Star Density; note / velocity / pan are a pure function of
//   (evolution seed, step), so CAPTURE / RECALL / RE-EVOLVE / Orbit / project reload replay it.
//   Voice: FM bell/pluck, 4 notes at once (a 5th steals the quietest with a 25 ms fade), every
//   note decays by itself to -60 dB in Star Length: no note can hang, and transport stop,
//   program change or CONSTELL off only stop new stars (ringing ones fade out naturally).
//   With CONSTELL off (default) the output is bit-identical to Phase 5.
//
// 1.8 PREMIUM SPACE: Rev Mode Classic (default) runs the 1.7 shimmer reverb unchanged
//   (bit-exact). Lush modulates all 8 FDN lines (8 slow incommensurate LFOs, 7-12 samples),
//   adds a short allpass inside each line (denser, smoother tail) and replaces the 2-head
//   octave shifter with a 4-head shifter (jittered 61-89 ms windows, low-pass before shifting)
//   at Shim Intvl +12 / +7 / +19 / -12 st. Mode changes crossfade in ~100 ms; Freeze and the
//   feedback limits are the same as Classic. Projects older than schema 9 load Classic.
//
// 1.9 QUALITY: Normal (default) = the 1.8 code path, bit-exact. Eco caps unison at 3 (extra
//   oscillators fade out through the unison gain glide) and forces the Classic reverb (Lush
//   crossfades out). High runs the tape saturation 2x oversampled (TapeHi, NebulaFx.h; 31
//   samples latency), crossfaded with the 1x stage over ~30 ms. Factory programs do not contain
//   Quality, so a program change keeps it. Projects older than schema 10 load Normal.
//
// 1.10 COLOUR (NebulaColour.h): formant filter (3 band-passes per channel, vowel morph A-E-I-O-U,
//   Vowel Move from evolution lane 4, Fmt Shift) and 6 comb resonators tuned to the sounding
//   pitch classes (snapshot every 128 samples, colRing_, so the output does not depend on the
//   block size). Skipped entirely while Formant Mix and Reso Mix are 0 (default = bit-exact).
//   Eco: 2 formants, 4 resonators. Programs stop before Quality; the Colour values of a program
//   (after Quality) are applied by parameterChanged() at the end of the program's writes.
//   Not a mod-matrix destination (new choices would change every stored destination value).
//   Projects older than schema 11 load Colour off.
//
// 1.11 MUTATE (mutate()): every press of MUTATE moves a musical subset of the parameters towards
//   a random point of safe ranges (Mutate Amt = distance, Mutate Harm = also the harmony), on the
//   thread that writes the switch; deterministic from a press counter in the extra state (v12).
//   Never pressed = bit-exact 1.10. Programs 28-39 (1.11 bank, EXP = Express family) appended.

#include "mpc_plugin.h"
#include "dsp/math.h"
#include "dsp/svf.h"
#include "dsp/adsr.h"
#include "dsp/smoother.h"
#include "dsp/onepole.h"
#include "dsp/biquad.h"
#include "dsp/lfo.h"
#include "dsp/noise.h"
#include "dsp/tempo.h"
#include "NebulaFx.h"
#include "NebulaEvolve.h"
#include "NebulaHarmony.h"
#include "NebulaMove.h"
#include "NebulaStars.h"
#include "NebulaColour.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>

using namespace mpc::dsp;
using namespace nebula;

// 1.12.2: the voice low-pass. The same arithmetic as mpc::dsp::SVF (set(), processAll(), the
// low-pass output, drive 1: voices never set a drive), but the coefficients can be computed
// once and copied: every voice and both channels get the same cutoff and resonance at a control
// tick, so the tan() runs once per tick instead of twice per voice. Bit-identical to SVF.
struct VoiceLPCoeffs { float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f; };

class VoiceLP
{
public:
    void setSampleRate(double sr) { sr_ = (float)sr; nyq_ = 0.49f * sr_; }
    // = SVF::set() (k is not needed by the low-pass output).
    VoiceLPCoeffs coeffs(float cutoffHz, float resonance) const
    {
        cutoffHz = clamp(cutoffHz, 5.0f, nyq_);
        resonance = clamp(resonance, 0.0f, 1.0f);
        const float g = std::tan(kPi * cutoffHz / sr_);
        const float k = 2.0f - 1.98f * resonance;
        VoiceLPCoeffs c;
        c.a1 = 1.0f / (1.0f + g * (g + k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }
    void set(const VoiceLPCoeffs& c) { c_ = c; }
    void reset() { ic1eq_ = ic2eq_ = 0.0f; }
    // = SVF::process(x, Lowpass).
    float process(float x)
    {
        const float v3 = x - ic2eq_;
        const float v1 = c_.a1 * ic1eq_ + c_.a2 * v3;
        const float v2 = ic2eq_ + c_.a2 * ic1eq_ + c_.a3 * v3;
        ic1eq_ = 2.0f * v1 - ic1eq_;
        ic2eq_ = 2.0f * v2 - ic2eq_;
        return v2;
    }

private:
    float sr_ = 44100.0f, nyq_ = 21609.0f;
    VoiceLPCoeffs c_;
    float ic1eq_ = 0.0f, ic2eq_ = 0.0f;
};

class Nebula : public mpc::Plugin
{
public:
    // One entry per parameter, in addParam() order. Never reorder; append only.
    enum Params
    {
        kMaster,      // 0: master volume (host nudges param 0 on every load: harmless)
        kOsc1Wave,    // osc 1 base shape
        kAttack,      // amp attack, up to 20 s
        kRelease,     // amp release, up to 30 s
        kCutoff,      // low-pass cutoff
        kReso,        // low-pass resonance
        // ---- Phase 1 ----
        kOsc1Morph,   // crossfade from the base shape towards the next one
        kOsc1Level,
        kOsc1Oct,
        kOsc1Semi,
        kOsc1Fine,
        kOsc1Pan,
        kOsc2Wave,
        kOsc2Morph,
        kOsc2Level,
        kOsc2Oct,
        kOsc2Semi,
        kOsc2Fine,
        kOsc2Pan,
        kUnison,      // 1-7 oscillators per osc
        kDetune,      // unison spread in cents
        kSpread,      // unison stereo spread
        kSubLevel,    // sine one octave below osc 1
        kNoiseLevel,
        kNoiseTone,   // noise band-pass centre
        kAir,         // high shelf on the synth bus
        kDrift,       // slow random pitch per voice
        kWow,         // tape wow + flutter
        kHoldMode,    // Normal / Latch / Drone / Layer
        kHold,        // HOLD switch
        kReleaseBtn,  // RELEASE: every press releases the held drone
        kHoldFade,    // release time of held notes (crossfade)
        kLowCut,      // high-pass 20-200 Hz
        kLfoRate,     // slow filter LFO
        kLfoDepth,
        kDrive,       // tape saturation
        kEnsMix,      // ensemble / chorus
        kEnsDepth,
        kDlySync,
        kDlyDiv,
        kDlyTime,
        kDlyFb,
        kDlyTone,
        kDlyMix,
        kRevSize,
        kRevPre,
        kRevDamp,
        kBloom,
        kShimmer,
        kRevMix,
        kFreeze,      // Reverb Freeze: holds the reverb tail
        kVoices,      // CPU limit: voices that may sound at once
        // ---- Phase 2 ----
        kEvoSpeed,    // evolution segment length 120 s (0 %) .. 2 s (100 %)
        kEvoDepth,    // overall amount of evolution
        kRandomness,  // 0 = smooth periodic orbit, 100 = random path
        kStability,   // harmonic stability: 100 % = no pitch/detune evolution
        kMovement,    // amount of spatial evolution (stereo, ensemble, reverb, noise)
        kEvoFreeze,   // stop evolving (the sound continues)
        kOrbit,       // lock evolution to the song position while playing
        kOrbitLen,    // orbit length in bars
        kCapture,     // every press: capture the evolution state
        kRecall,      // every press: recall the captured state
        kReEvolve,    // every press: new seed (trajectory), same preset
        kVariation,   // how far a re-evolved path departs from the original
        // ---- Phase 3 ----
        kDroneVox,    // chord tones added to every note (Off, 5th, Oct, ... Quartal)
        kVoicing,     // Close / Open / Wide
        kChordOct,    // octave shift of the chord tones (-1..+1)
        kChordLvl,    // level of the chord tones
        kRoot,        // tonic for Scale and Just tuning
        kScale,       // Free / Minor / Dorian / Phrygian / Lydian / Min Pent
        kHarmDrift,   // probability of a chord change at each harmony step
        kTuning,      // Equal / Just / Cosmic
        kPlanet,      // planetary tonic for Cosmic tuning
        // ---- Phase 4 ----
        kDrone,       // macro: body / density (50 % = as programmed)
        kSpace,       // macro: reverb + delay amount and size (50 % = as programmed)
        kDream,       // mood: open, wide, floating (0 = off)
        kMemory,      // mood: dark, warm, worn tape, faint hiss/crackle (0 = off)
        // ---- Phase 5 ----
        kLfo1Shape, kLfo1Rate,   // LFO n: shape and rate (pairs, LFO 1..4)
        kLfo2Shape, kLfo2Rate,
        kLfo3Shape, kLfo3Rate,
        kLfo4Shape, kLfo4Rate,
        kM1Src, kM1Dst, kM1Amt,  // matrix slot n: source, destination, depth (triples, slot 1..8)
        kM2Src, kM2Dst, kM2Amt,
        kM3Src, kM3Dst, kM3Amt,
        kM4Src, kM4Dst, kM4Amt,
        kM5Src, kM5Dst, kM5Amt,
        kM6Src, kM6Dst, kM6Amt,
        kM7Src, kM7Dst, kM7Amt,
        kM8Src, kM8Dst, kM8Amt,
        kGravity,     // amount of the built-in Gravity routing (0 = off)
        kGravRate,    // period of planet 1 (the others: x1.88, x11.86)
        kFlyBtn,      // FLYBY: every press starts a pass
        kFlySpeed,    // pass length and Doppler strength
        kFlyDist,     // closest distance: near = strong, far = subtle + reverb
        kFlyDir,      // L>R / R>L / alternate / random
        kFlySrc,      // trigger: Button / Note / Both
        kFlyNote,     // MIDI note that triggers a pass (Fly Source Note or Both)
        // ---- Phase 6 ----
        kStarOn,      // CONSTELL: the star voice plays (off = bit-identical to Phase 5)
        kStarLvl,     // star level
        kStarDens,    // probability that a step plays a star
        kStarLen,     // decay time of a star (to -60 dB)
        kStarSync,    // Free (Star Rate) / Sync (Star Div of the MPC tempo)
        kStarDiv,     // step length when synced
        kStarRate,    // step length when free, in seconds
        kStarMode,    // Scale: all scale notes / Chord: only the drone's pitch classes
        kStarRange,   // octaves the stars spread over
        kStarOct,     // octave of the lowest star (Root in octave 4 = 0)
        kStarTone,    // soft sine pluck (0) .. glassy bell (100)
        kStarWidth,   // stereo spread of the stars
        // ---- 1.7 Express (all depths 0 by default: nothing changes until routed) ----
        kPrsDst1,     // pad pressure (channel or poly aftertouch) -> destination 1
        kPrsAmt1,     //   depth 1 (-100..100 %)
        kPrsDst2,     // pad pressure -> destination 2
        kPrsAmt2,     //   depth 2
        kWhlDst1,     // mod wheel (CC 1) -> destination 1
        kWhlAmt1,     //   depth 1
        kWhlDst2,     // mod wheel -> destination 2
        kWhlAmt2,     //   depth 2
        kPrsGlide,    // smoothing of pressure and wheel (time to ~63 %), slow = "breathing"
        kPrsCurve,    // pressure response: Soft / Linear / Hard
        // ---- 1.8 Premium space (default Classic = the 1.7 reverb, bit-exact) ----
        kRevMode,     // Classic (1.7 algorithm) / Lush (modulated FDN + 4-head shimmer)
        kShimInt,     // Lush shimmer interval: +12 / +7 / +19 / -12 st (Classic: always +12)
        // ---- 1.9 Quality (default Normal = the 1.8 sound, bit-exact) ----
        kQuality,     // Eco (unison <= 3, Classic reverb) / Normal / High (2x oversampled tape)
        // ---- 1.10 Colour (default: both mixes 0 = stage off, bit-exact) ----
        kVowel,       // formant vowel morph A - E - I - O - U
        kVowelMove,   // slow vowel motion driven by the evolution clock (0 = static)
        kFmtShift,    // formant shift +-12 st
        kFmtMix,      // formant filter dry / wet (0 = off)
        kResoMix,     // tuned resonator amount (0 = off)
        kResoDecay,   // resonator ring time (T60)
        kResoBright,  // resonator brightness (loop low-pass)
        // ---- 1.11 Mutate (performance controls: never in programs, never in the sound) ----
        kMutate,      // MUTATE: every press moves the sound to a new variation (see mutate())
        kMutAmt,      // distance of a mutation from the current sound (0 = nothing changes)
        kMutHarm,     // Mutate Harm: also Root / Scale / Tuning / chord (off = harmony kept)
        // ---- 1.12 reserved (read-only, not automatable, never in programs or the sound) ----
        // Out L / Out R fed an output meter in 1.12.0; the MPC does not redraw a skin widget from
        // a value the plugin changes itself, so 1.12.1 removed the meter. Kept (ids are permanent)
        // and left at their default; nothing reads them.
        kOutL,
        kOutR,
        kNumParams
    };

    enum HoldMode { kModeNormal = 0, kModeLatch, kModeDrone, kModeLayer };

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
    static constexpr uint32_t kSchemaVersion = 12;

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Nebula";
        i.vendor = "KD";
        i.uniqueId = MPC_FOURCC('K', 'V', 'Z', 'T');   // must match "uid" in plugin.json
        i.version = 2203;   // 1.12.3 (1*1000 + 12*100 + 3, monotonic)
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    Nebula() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        const std::vector<std::string> waves = {"Sine", "Triangle", "Saw", "Square"};
        addParam(floatParam ("vol",       "Master",      -40.0f, 6.0f, -6.0f, "dB", 1));
        addParam(choiceParam("osc1wave",  "Osc1 Wave",   waves, 2));
        addParam(logParam   ("atk",       "Amp Attack",  1.0f, 20000.0f, 2500.0f, "ms", 0));
        addParam(logParam   ("rel",       "Amp Release", 10.0f, 30000.0f, 6000.0f, "ms", 0));
        addParam(logParam   ("cutoff",    "Cutoff",      40.0f, 18000.0f, 2200.0f, "Hz", 0));
        addParam(floatParam ("reso",      "Resonance",   0.0f, 90.0f, 15.0f, "%", 0));

        addParam(floatParam ("osc1morph", "Osc1 Morph",  0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("osc1lvl",   "Osc1 Level",  0.0f, 100.0f, 75.0f, "%", 0));
        addParam(intParam   ("osc1oct",   "Osc1 Oct",    -2, 2, 0));
        addParam(intParam   ("osc1semi",  "Osc1 Semi",   -12, 12, 0, "st"));
        addParam(floatParam ("osc1fine",  "Osc1 Fine",   -50.0f, 50.0f, 0.0f, "ct", 0));
        addParam(floatParam ("osc1pan",   "Osc1 Pan",    -100.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("osc2wave",  "Osc2 Wave",   waves, 1));
        addParam(floatParam ("osc2morph", "Osc2 Morph",  0.0f, 100.0f, 40.0f, "%", 0));
        addParam(floatParam ("osc2lvl",   "Osc2 Level",  0.0f, 100.0f, 50.0f, "%", 0));
        addParam(intParam   ("osc2oct",   "Osc2 Oct",    -2, 2, 0));
        addParam(intParam   ("osc2semi",  "Osc2 Semi",   -12, 12, 7, "st"));
        addParam(floatParam ("osc2fine",  "Osc2 Fine",   -50.0f, 50.0f, 4.0f, "ct", 0));
        addParam(floatParam ("osc2pan",   "Osc2 Pan",    -100.0f, 100.0f, 0.0f, "%", 0));
        addParam(intParam   ("unison",    "Unison",      1, kMaxUni, 3));
        addParam(floatParam ("detune",    "Detune",      0.0f, 50.0f, 12.0f, "ct", 1));
        addParam(floatParam ("spread",    "Spread",      0.0f, 100.0f, 70.0f, "%", 0));
        addParam(floatParam ("sublvl",    "Sub Level",   0.0f, 100.0f, 20.0f, "%", 0));
        addParam(floatParam ("noiselvl",  "Noise Level", 0.0f, 100.0f, 6.0f, "%", 0));
        addParam(logParam   ("noisetone", "Noise Tone",  200.0f, 8000.0f, 2500.0f, "Hz", 0));
        addParam(floatParam ("air",       "Air",         0.0f, 100.0f, 35.0f, "%", 0));
        addParam(floatParam ("drift",     "Drift",       0.0f, 100.0f, 30.0f, "%", 0));
        addParam(floatParam ("wow",       "Wow",         0.0f, 100.0f, 12.0f, "%", 0));
        addParam(choiceParam("holdmode",  "Hold Mode",   {"Normal", "Latch", "Drone", "Layer"}, kModeDrone));
        addParam(boolParam  ("hold",      "HOLD",        false));
        addParam(boolParam  ("relbtn",    "RELEASE",     false));
        addParam(logParam   ("holdfade",  "Hold Fade",   100.0f, 30000.0f, 8000.0f, "ms", 0));
        addParam(logParam   ("lowcut",    "Low Cut",     20.0f, 200.0f, 40.0f, "Hz", 0));
        addParam(logParam   ("lforate",   "LFO Rate",    0.01f, 2.0f, 0.07f, "Hz", 2));
        addParam(floatParam ("lfodepth",  "LFO Depth",   0.0f, 100.0f, 25.0f, "%", 0));
        addParam(floatParam ("drive",     "Tape Drive",  0.0f, 100.0f, 15.0f, "%", 0));
        addParam(floatParam ("ensmix",    "Ensemble",    0.0f, 100.0f, 35.0f, "%", 0));
        addParam(floatParam ("ensdepth",  "Ens Depth",   0.0f, 100.0f, 50.0f, "%", 0));
        addParam(boolParam  ("dlysync",   "Dly Sync",    true));
        addParam(choiceParam("dlydiv",    "Dly Div",     divisionNames(), 12));
        addParam(logParam   ("dlytime",   "Dly Time",    20.0f, 2000.0f, 450.0f, "ms", 0));
        addParam(floatParam ("dlyfb",     "Dly Feedbk",  0.0f, 95.0f, 40.0f, "%", 0));
        addParam(logParam   ("dlytone",   "Dly Tone",    500.0f, 12000.0f, 3500.0f, "Hz", 0));
        addParam(floatParam ("dlymix",    "Dly Mix",     0.0f, 100.0f, 18.0f, "%", 0));
        addParam(floatParam ("revsize",   "Rev Size",    0.0f, 100.0f, 70.0f, "%", 0));
        addParam(floatParam ("revpre",    "Pre-Delay",   0.0f, 250.0f, 40.0f, "ms", 0));
        addParam(floatParam ("revdamp",   "Damping",     0.0f, 100.0f, 40.0f, "%", 0));
        addParam(floatParam ("bloom",     "Bloom",       0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("shimmer",   "Shimmer",     0.0f, 100.0f, 15.0f, "%", 0));
        addParam(floatParam ("revmix",    "Rev Mix",     0.0f, 100.0f, 45.0f, "%", 0));
        addParam(boolParam  ("freeze",    "Freeze",      false));
        addParam(intParam   ("voices",    "Voices",      2, kMaxVoices, 8));
        // Phase 2
        addParam(floatParam ("evospeed",  "Evo Speed",   0.0f, 100.0f, 40.0f, "%", 0));
        addParam(floatParam ("evodepth",  "Evo Depth",   0.0f, 100.0f, 30.0f, "%", 0));
        addParam(floatParam ("evorand",   "Randomness",  0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("harmstab",  "Stability",   0.0f, 100.0f, 75.0f, "%", 0));
        addParam(floatParam ("movement",  "Movement",    0.0f, 100.0f, 40.0f, "%", 0));
        addParam(boolParam  ("evofreeze", "Evo Freeze",  false));
        addParam(boolParam  ("orbit",     "Orbit",       false));
        addParam(choiceParam("orbitlen",  "Orbit Len",   {"4 bars", "8 bars", "12 bars", "16 bars",
                                                          "24 bars", "32 bars", "48 bars", "64 bars"}, 3));
        addParam(boolParam  ("capture",   "CAPTURE",     false));
        addParam(boolParam  ("recall",    "RECALL",      false));
        addParam(boolParam  ("reevolve",  "RE-EVOLVE",   false));
        addParam(floatParam ("variation", "Variation",   0.0f, 100.0f, 50.0f, "%", 0));
        // Phase 3
        addParam(choiceParam("dronevox",  "Drone Voices", {"Off", "5th", "Oct", "5th+Oct", "Sus2", "Sus4",
                                                           "Oct down", "Minor", "m7", "min9", "maj7",
                                                           "add9", "Quartal"}, 0));
        addParam(choiceParam("voicing",   "Voicing",     {"Close", "Open", "Wide"}, 0));
        addParam(intParam   ("chordoct",  "Chord Oct",   -1, 1, 0));
        addParam(floatParam ("chordlvl",  "Chord Level", 0.0f, 100.0f, 60.0f, "%", 0));
        addParam(choiceParam("root",      "Root",        {"C", "C#", "D", "D#", "E", "F", "F#", "G",
                                                          "G#", "A", "A#", "B"}, 0));
        addParam(choiceParam("scale",     "Scale",       {"Free", "Minor", "Dorian", "Phrygian",
                                                          "Lydian", "Min Pent"}, 0));
        addParam(floatParam ("harmdrift", "Harm Drift",  0.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("tuning",    "Tuning",      {"Equal", "Just", "Cosmic"}, 0));
        addParam(choiceParam("planet",    "Planet",      {"Earth Yr", "Earth Dy", "Moon", "Platonic",
                                                          "Mercury", "Venus", "Mars", "Jupiter",
                                                          "Saturn", "Uranus", "Neptune", "Pluto"}, 0));
        // Phase 4
        addParam(floatParam ("drone",     "Drone",       0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("space",     "Space",       0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("dream",     "Dream",       0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("memory",    "Memory",      0.0f, 100.0f, 0.0f, "%", 0));
        // Phase 5 (all neutral at default: slots Off, Gravity 0, no pass until triggered)
        const std::vector<std::string> shapes = {"Sine", "Triangle", "Saw", "Square", "S&H", "Smooth"};
        const float lfoRates[Move::kLfos] = {0.1f, 0.03f, 0.008f, 0.25f};
        const int lfoShapes[Move::kLfos] = {0, 1, 5, 0};
        for (int i = 0; i < Move::kLfos; ++i)
        {
            const std::string n = std::to_string(i + 1);
            addParam(choiceParam(("lfo" + n + "shape").c_str(), ("LFO" + n + " Shape").c_str(), shapes, lfoShapes[i]));
            addParam(logParam(("lfo" + n + "rate").c_str(), ("LFO" + n + " Rate").c_str(), 0.002f, 5.0f, lfoRates[i], "Hz", 3));
        }
        const std::vector<std::string> srcs = {"Off", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Grav 1", "Grav 2", "Grav 3"};
        const std::vector<std::string> dsts = {"Off", "Pitch", "Detune", "Cutoff", "Reso", "Layer", "Pan",
                                               "Width", "Rev Send", "Dly Fdbk", "Shimmer"};
        for (int i = 0; i < Move::kSlots; ++i)
        {
            const std::string n = std::to_string(i + 1);
            addParam(choiceParam(("m" + n + "src").c_str(), ("Mod" + n + " Src").c_str(), srcs, 0));
            addParam(choiceParam(("m" + n + "dst").c_str(), ("Mod" + n + " Dest").c_str(), dsts, 0));
            addParam(floatParam(("m" + n + "amt").c_str(), ("Mod" + n + " Depth").c_str(), -100.0f, 100.0f, 0.0f, "%", 0));
        }
        addParam(floatParam ("gravity",   "Gravity",     0.0f, 100.0f, 0.0f, "%", 0));
        addParam(logParam   ("gravrate",  "Grav Period", 5.0f, 300.0f, 40.0f, "s", 0));
        addParam(boolParam  ("flyby",     "FLYBY",       false));
        addParam(floatParam ("flyspeed",  "Fly Speed",   0.0f, 100.0f, 40.0f, "%", 0));
        addParam(floatParam ("flydist",   "Fly Dist",    0.0f, 100.0f, 40.0f, "%", 0));
        addParam(choiceParam("flydir",    "Fly Dir",     {"L>R", "R>L", "Altern", "Random"}, 0));
        addParam(choiceParam("flysrc",    "Fly Source",  {"Button", "Note", "Both"}, 0));
        addParam(intParam   ("flynote",   "Fly Note",    0, 127, 36));
        // Phase 6 (CONSTELL off by default: nothing changes until it is switched on)
        addParam(boolParam  ("staron",    "CONSTELL",    false));
        addParam(floatParam ("starlvl",   "Star Level",  0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("stardens",  "Star Density", 0.0f, 100.0f, 35.0f, "%", 0));
        addParam(logParam   ("starlen",   "Star Length", 0.2f, 12.0f, 3.0f, "s", 1));
        addParam(choiceParam("starsync",  "Star Sync",   {"Free", "Sync"}, 1));
        addParam(choiceParam("stardiv",   "Star Div",    divisionNames(), 13));
        addParam(logParam   ("starrate",  "Star Rate",   0.25f, 30.0f, 2.0f, "s", 1));
        addParam(choiceParam("starmode",  "Star Notes",  {"Scale", "Chord"}, 0));
        addParam(intParam   ("starrange", "Star Range",  1, 4, 2));
        addParam(intParam   ("staroct",   "Star Oct",    -2, 2, 0));
        addParam(floatParam ("startone",  "Star Tone",   0.0f, 100.0f, 35.0f, "%", 0));
        addParam(floatParam ("starwidth", "Star Width",  0.0f, 100.0f, 60.0f, "%", 0));
        // 1.7 Express: pad pressure and mod wheel as performance modulation sources.
        addParam(choiceParam("prsdst1",   "Press Dest 1", dsts, Move::kCutoff));
        addParam(floatParam ("prsamt1",   "Press Amt 1", -100.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("prsdst2",   "Press Dest 2", dsts, Move::kRevSend));
        addParam(floatParam ("prsamt2",   "Press Amt 2", -100.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("whldst1",   "Wheel Dest 1", dsts, Move::kShimmer));
        addParam(floatParam ("whlamt1",   "Wheel Amt 1", -100.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("whldst2",   "Wheel Dest 2", dsts, Move::kWidth));
        addParam(floatParam ("whlamt2",   "Wheel Amt 2", -100.0f, 100.0f, 0.0f, "%", 0));
        addParam(logParam   ("prsglide",  "Press Glide", 10.0f, 3000.0f, 120.0f, "ms", 0));
        addParam(choiceParam("prscurve",  "Press Curve", {"Soft", "Linear", "Hard"}, 1));
        // 1.8 Premium space.
        addParam(choiceParam("revmode",   "Rev Mode",    {"Classic", "Lush"}, 0));
        addParam(choiceParam("shimint",   "Shim Intvl",  {"+12 st", "+7 st", "+19 st", "-12 st"}, 0));
        // 1.9 Quality (appended; default Normal).
        addParam(choiceParam("quality",   "Quality",     {"Eco", "Normal", "High"}, kQNormal));
        // 1.10 Colour (appended; both mixes 0 = off).
        addParam(floatParam ("vowel",     "Vowel",       0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("vowelmove", "Vowel Move",  0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("fmtshift",  "Fmt Shift",   -12.0f, 12.0f, 0.0f, "st", 1));
        addParam(floatParam ("fmtmix",    "Formant Mix", 0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("resomix",   "Reso Mix",    0.0f, 100.0f, 0.0f, "%", 0));
        addParam(logParam   ("resodecay", "Reso Decay",  0.2f, 12.0f, 3.0f, "s", 1));
        addParam(floatParam ("resobright","Reso Bright", 0.0f, 100.0f, 50.0f, "%", 0));
        // 1.11 Mutate (appended; nothing changes until MUTATE is pressed).
        addParam(boolParam  ("mutate",    "MUTATE",      false));
        addParam(floatParam ("mutamt",    "Mutate Amt",  0.0f, 100.0f, 40.0f, "%", 0));
        addParam(boolParam  ("mutharm",   "Mutate Harm", false));
        // 1.12 reserved parameters (former output meter, see the enum): not automatable, unused.
        static const char* const kMeterIds[2][2] = { { "outl", "Out L" }, { "outr", "Out R" } };
        for (const auto& m : kMeterIds)
        {
            mpc::Param mp = floatParam(m[0], m[1], -60.0f, 0.0f, -60.0f, "dB", 1);
            mp.automatable = false;
            addParam(mp);
        }

        if (numParams() != kNumParams) mpc::log("Nebula: parameter count mismatch");
        WavetableSine::lookup(0.0f);   // build the shared sine table here, not on the audio thread

        // Programs: defaults plus overrides. Program 0 and 1 keep their Phase 0 names.
        prog("Init Nebula", {});
        prog("Soft Glow", {{kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Morph, 0},
                           {kOsc2Oct, 1}, {kOsc2Semi, 0}, {kOsc2Level, 40}, {kUnison, 5}, {kDetune, 8},
                           {kCutoff, 1500}, {kAttack, 4000}, {kRelease, 9000}, {kAir, 50},
                           {kDrift, 20}, {kWow, 5}, {kDlyMix, 12}, {kRevSize, 80}, {kRevMix, 55},
                           {kShimmer, 30}, {kBloom, 70}, {kEvoSpeed, 30}, {kEvoDepth, 25},
                           {kRandomness, 35}, {kStability, 90}, {kMovement, 50}});
        prog("Faded Memory", {{kOsc1Morph, 60}, {kOsc2Wave, 2}, {kOsc2Morph, 0}, {kOsc2Oct, -1},
                              {kOsc2Semi, 0}, {kOsc2Fine, -6}, {kOsc2Level, 45}, {kUnison, 4},
                              {kDetune, 18}, {kSubLevel, 35}, {kNoiseLevel, 14}, {kNoiseTone, 900},
                              {kAir, 0}, {kDrift, 55}, {kWow, 45}, {kCutoff, 900}, {kReso, 25},
                              {kLfoRate, 0.04f}, {kLfoDepth, 35}, {kDrive, 45}, {kEnsMix, 55},
                              {kDlyDiv, 13}, {kDlyFb, 55}, {kDlyTone, 1800}, {kDlyMix, 25},
                              {kRevSize, 60}, {kRevDamp, 75}, {kBloom, 40}, {kShimmer, 0},
                              {kRevMix, 40}, {kLowCut, 30}, {kEvoSpeed, 35},
                              {kEvoDepth, 45}, {kRandomness, 65}, {kStability, 55}, {kMovement, 35}});
        prog("Shimmer Halo", {{kOsc1Wave, 0}, {kOsc1Morph, 50}, {kOsc2Wave, 1}, {kOsc2Morph, 0},
                              {kOsc2Oct, 1}, {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 7},
                              {kDetune, 10}, {kSpread, 100}, {kSubLevel, 10}, {kNoiseLevel, 10},
                              {kNoiseTone, 6000}, {kAir, 70}, {kDrift, 25}, {kWow, 8},
                              {kCutoff, 5000}, {kReso, 10}, {kAttack, 6000}, {kRelease, 15000},
                              {kLowCut, 120}, {kDrive, 5}, {kEnsMix, 40}, {kDlyDiv, 9},
                              {kDlyFb, 55}, {kDlyTone, 6000}, {kDlyMix, 22}, {kRevSize, 95},
                              {kRevPre, 120}, {kRevDamp, 20}, {kBloom, 90}, {kShimmer, 55},
                              {kRevMix, 60}, {kVoices, 6}, {kEvoSpeed, 25},
                              {kEvoDepth, 35}, {kRandomness, 40}, {kStability, 85}, {kMovement, 75}});

        // Phase 4 factory programs, 3 per family. Tags: COS Cosmic, DRM Dream, MEL Melancholy,
        // ABY Abyss, FRZ Frozen (names <= 24 characters, the VST2 limit). Appended after the
        // Phase 1 programs so program numbers saved in old projects keep their meaning.
        // Choice indices: Drone Voices 0 Off 1 5th 2 Oct 3 5th+Oct 4 Sus2 5 Sus4 6 Oct down 7 Minor
        // 8 m7 9 min9 10 maj7 11 add9 12 Quartal; Scale 0 Free 1 Minor 2 Dorian 3 Phrygian 4 Lydian
        // 5 Min Pent; Tuning 0 Equal 1 Just 2 Cosmic; Root 0 = C .. 9 = A.
        prog("COS Deep Space Drone", {{kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 0}, {kOsc2Oct, -1},
                              {kOsc2Semi, 0}, {kOsc2Level, 45}, {kSubLevel, 45}, {kUnison, 4}, {kDetune, 9},
                              {kCutoff, 1100}, {kReso, 20}, {kAttack, 6000}, {kRelease, 15000},
                              {kDroneVox, 3}, {kVoicing, 1}, {kChordLvl, 45}, {kTuning, 2}, {kPlanet, 0},
                              {kHarmDrift, 20}, {kStability, 90}, {kRevSize, 95}, {kRevDamp, 45},
                              {kRevMix, 55}, {kBloom, 75}, {kShimmer, 20}, {kEvoSpeed, 15}, {kEvoDepth, 40},
                              {kDrone, 70}, {kSpace, 65}, {kDream, 25}, {kMemory, 10}, {kVoices, 6}});
        prog("COS Event Horizon", {{kOsc1Wave, 2}, {kOsc1Morph, 70}, {kOsc2Wave, 3}, {kOsc2Morph, 30},
                              {kOsc2Oct, -1}, {kOsc2Semi, 0}, {kOsc2Fine, -9}, {kOsc2Level, 55},
                              {kSubLevel, 55}, {kUnison, 4}, {kDetune, 16}, {kCutoff, 700}, {kReso, 45},
                              {kLfoRate, 0.03f}, {kLfoDepth, 50}, {kDrive, 35}, {kNoiseLevel, 10},
                              {kNoiseTone, 500}, {kDroneVox, 6}, {kChordLvl, 55}, {kTuning, 2}, {kPlanet, 10},
                              {kHarmDrift, 35}, {kStability, 60}, {kRevSize, 90}, {kRevDamp, 65},
                              {kRevMix, 50}, {kShimmer, 0}, {kDlyMix, 10}, {kEvoSpeed, 25}, {kEvoDepth, 60},
                              {kRandomness, 60}, {kMovement, 55}, {kDrone, 85}, {kSpace, 60}, {kMemory, 35},
                              {kVoices, 6}});
        prog("COS Cosmic Choir", {{kOsc1Wave, 1}, {kOsc1Morph, 60}, {kOsc2Wave, 2}, {kOsc2Morph, 0},
                              {kOsc2Oct, 0}, {kOsc2Semi, 0}, {kOsc2Fine, 7}, {kOsc2Level, 40}, {kUnison, 4},
                              {kDetune, 14}, {kSpread, 90}, {kCutoff, 2600}, {kReso, 30}, {kLfoRate, 0.11f},
                              {kLfoDepth, 30}, {kEnsMix, 60}, {kEnsDepth, 65}, {kAttack, 5000},
                              {kRelease, 12000}, {kDroneVox, 4}, {kVoicing, 2}, {kChordLvl, 60}, {kRoot, 9},
                              {kScale, 2}, {kHarmDrift, 40}, {kStability, 70}, {kTuning, 1}, {kRevSize, 90},
                              {kRevMix, 55}, {kBloom, 80}, {kShimmer, 45}, {kEvoSpeed, 30}, {kEvoDepth, 45},
                              {kMovement, 60}, {kSpace, 60}, {kDream, 45}, {kVoices, 6}});
        prog("DRM Orbit Pad", {{kOsc1Wave, 2}, {kOsc1Morph, 35}, {kOsc2Wave, 1}, {kOsc2Morph, 50},
                              {kOsc2Oct, 1}, {kOsc2Semi, 0}, {kOsc2Level, 40}, {kUnison, 5}, {kDetune, 12},
                              {kCutoff, 2400}, {kReso, 15}, {kAttack, 3500}, {kRelease, 9000},
                              {kDroneVox, 1}, {kChordLvl, 50}, {kOrbit, 1}, {kOrbitLen, 1}, {kEvoSpeed, 45},
                              {kEvoDepth, 55}, {kRandomness, 30}, {kMovement, 60}, {kRevSize, 80},
                              {kRevMix, 50}, {kBloom, 65}, {kShimmer, 25}, {kDlyDiv, 9}, {kDlyMix, 20},
                              {kDream, 60}, {kVoices, 6}});
        prog("DRM Glass Nebula", {{kOsc1Wave, 0}, {kOsc1Morph, 80}, {kOsc2Wave, 0}, {kOsc2Morph, 30},
                              {kOsc2Oct, 2}, {kOsc2Semi, 0}, {kOsc2Fine, 3}, {kOsc2Level, 30}, {kUnison, 3},
                              {kDetune, 6}, {kSubLevel, 5}, {kCutoff, 7000}, {kReso, 25}, {kAir, 70},
                              {kLowCut, 90}, {kNoiseLevel, 4}, {kNoiseTone, 7000}, {kDroneVox, 10},
                              {kVoicing, 1}, {kChordOct, 1}, {kChordLvl, 45}, {kRoot, 2}, {kScale, 4},
                              {kTuning, 1}, {kHarmDrift, 25}, {kStability, 80}, {kRevSize, 95}, {kRevPre, 90},
                              {kRevDamp, 15}, {kRevMix, 60}, {kBloom, 85}, {kShimmer, 60}, {kEvoSpeed, 35},
                              {kEvoDepth, 35}, {kSpace, 70}, {kDream, 70}, {kVoices, 6}});
        prog("DRM Stardust Pluck", {{kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                              {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 8}, {kAttack, 5},
                              {kRelease, 4500}, {kCutoff, 4500}, {kReso, 20}, {kAir, 55}, {kLfoDepth, 10},
                              {kDroneVox, 2}, {kChordOct, 1}, {kChordLvl, 40}, {kScale, 5}, {kDlyDiv, 7},
                              {kDlyFb, 60}, {kDlyTone, 6000}, {kDlyMix, 35}, {kRevSize, 85}, {kRevMix, 50},
                              {kBloom, 40}, {kShimmer, 45}, {kEvoSpeed, 50}, {kEvoDepth, 25}, {kHoldFade, 4000},
                              {kSpace, 60}, {kDream, 50}, {kDrone, 35}});
        prog("MEL Lost Signal", {{kOsc1Wave, 3}, {kOsc1Morph, 0}, {kOsc2Wave, 2}, {kOsc2Oct, 0},
                              {kOsc2Semi, 0}, {kOsc2Fine, -12}, {kOsc2Level, 45}, {kUnison, 3}, {kDetune, 20},
                              {kCutoff, 1400}, {kReso, 40}, {kLfoRate, 0.05f}, {kLfoDepth, 45},
                              {kNoiseLevel, 12}, {kNoiseTone, 1500}, {kDroneVox, 7}, {kVoicing, 1},
                              {kChordLvl, 45}, {kRoot, 9}, {kScale, 1}, {kHarmDrift, 30}, {kStability, 65},
                              {kDlyDiv, 12}, {kDlyFb, 65}, {kDlyTone, 1500}, {kDlyMix, 30}, {kRevSize, 70},
                              {kRevMix, 45}, {kShimmer, 0}, {kEvoSpeed, 35}, {kEvoDepth, 50},
                              {kRandomness, 70}, {kMemory, 70}, {kVoices, 6}});
        prog("MEL Faded Postcard", {{kOsc1Wave, 2}, {kOsc1Morph, 50}, {kOsc2Wave, 1}, {kOsc2Morph, 20},
                              {kOsc2Oct, 0}, {kOsc2Semi, 0}, {kOsc2Fine, 8}, {kOsc2Level, 50}, {kUnison, 4},
                              {kDetune, 15}, {kSubLevel, 25}, {kCutoff, 1800}, {kReso, 20}, {kEnsMix, 55},
                              {kAttack, 3000}, {kRelease, 10000}, {kDroneVox, 8}, {kChordLvl, 50},
                              {kRoot, 4}, {kScale, 2}, {kTuning, 1}, {kHarmDrift, 20}, {kStability, 75},
                              {kRevSize, 75}, {kRevMix, 50}, {kBloom, 55}, {kShimmer, 10}, {kEvoSpeed, 30},
                              {kEvoDepth, 40}, {kDream, 45}, {kMemory, 60}, {kVoices, 6}});
        prog("MEL Old Observatory", {{kOsc1Wave, 0}, {kOsc1Morph, 90}, {kOsc2Wave, 2}, {kOsc2Morph, 0},
                              {kOsc2Oct, -1}, {kOsc2Semi, 0}, {kOsc2Fine, -4}, {kOsc2Level, 35},
                              {kSubLevel, 30}, {kUnison, 3}, {kDetune, 10}, {kCutoff, 1200}, {kReso, 30},
                              {kDrive, 30}, {kNoiseLevel, 8}, {kNoiseTone, 1200}, {kDroneVox, 9},
                              {kVoicing, 2}, {kChordOct, -1}, {kChordLvl, 40}, {kRoot, 2}, {kScale, 3},
                              {kHarmDrift, 35}, {kStability, 80}, {kTuning, 2}, {kPlanet, 8},
                              {kRevSize, 85}, {kRevDamp, 70}, {kRevMix, 55}, {kBloom, 60}, {kShimmer, 0},
                              {kEvoSpeed, 20}, {kEvoDepth, 45}, {kDrone, 65}, {kSpace, 60}, {kDream, 30},
                              {kMemory, 50}, {kVoices, 6}});
        prog("ABY Solar Wind", {{kOsc1Wave, 2}, {kOsc1Morph, 80}, {kOsc2Wave, 3}, {kOsc2Morph, 50},
                              {kOsc2Oct, 0}, {kOsc2Semi, 6}, {kOsc2Fine, 23}, {kOsc2Level, 50},
                              {kSubLevel, 70}, {kUnison, 4}, {kDetune, 30}, {kNoiseLevel, 45},
                              {kNoiseTone, 700}, {kCutoff, 600}, {kReso, 55}, {kLfoRate, 0.02f},
                              {kLfoDepth, 60}, {kDrive, 50}, {kAir, 0}, {kLowCut, 25}, {kDroneVox, 12},
                              {kChordOct, -1}, {kChordLvl, 35}, {kHarmDrift, 50}, {kStability, 30},
                              {kTuning, 2}, {kPlanet, 6}, {kRevSize, 80}, {kRevDamp, 80}, {kRevMix, 45},
                              {kShimmer, 0}, {kEvoSpeed, 40}, {kEvoDepth, 70}, {kRandomness, 80},
                              {kMovement, 70}, {kDrone, 90}, {kMemory, 40}, {kVoices, 6}});
        prog("ABY Dark Matter", {{kOsc1Wave, 0}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Morph, 0},
                              {kOsc2Oct, -2}, {kOsc2Semi, 0}, {kOsc2Fine, 5}, {kOsc2Level, 40},
                              {kSubLevel, 80}, {kUnison, 3}, {kDetune, 18}, {kCutoff, 450}, {kReso, 35},
                              {kDrive, 40}, {kNoiseLevel, 15}, {kNoiseTone, 300}, {kAir, 0},
                              {kDroneVox, 1}, {kChordOct, -1}, {kChordLvl, 50}, {kStability, 85},
                              {kDlyMix, 8}, {kRevSize, 70}, {kRevDamp, 85}, {kRevMix, 40}, {kShimmer, 0},
                              {kBloom, 30}, {kEvoSpeed, 20}, {kEvoDepth, 50}, {kDrone, 80}, {kSpace, 40},
                              {kMemory, 55}, {kVoices, 6}});
        prog("ABY Abyssal Tide", {{kOsc1Wave, 2}, {kOsc1Morph, 0}, {kOsc2Wave, 2}, {kOsc2Oct, 0},
                              {kOsc2Semi, 1}, {kOsc2Fine, -30}, {kOsc2Level, 55}, {kSubLevel, 50},
                              {kUnison, 5}, {kDetune, 25}, {kCutoff, 800}, {kReso, 60}, {kLfoRate, 0.06f},
                              {kLfoDepth, 70}, {kNoiseLevel, 25}, {kNoiseTone, 400}, {kDrive, 30},
                              {kDroneVox, 6}, {kChordLvl, 50}, {kScale, 3}, {kHarmDrift, 30},
                              {kStability, 50}, {kDlyDiv, 14}, {kDlyFb, 70}, {kDlyTone, 1000},
                              {kDlyMix, 25}, {kRevSize, 85}, {kRevDamp, 75}, {kRevMix, 50}, {kShimmer, 0},
                              {kEvoSpeed, 45}, {kEvoDepth, 65}, {kRandomness, 70}, {kMovement, 65},
                              {kDrone, 75}, {kSpace, 55}, {kMemory, 30}, {kVoices, 6}});
        prog("FRZ Frozen Moon", {{kOsc1Wave, 0}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Morph, 0},
                              {kOsc2Oct, 1}, {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 5},
                              {kSpread, 100}, {kCutoff, 6000}, {kReso, 10}, {kAir, 75}, {kLowCut, 150},
                              {kNoiseLevel, 6}, {kNoiseTone, 7500}, {kAttack, 8000}, {kRelease, 20000},
                              {kDroneVox, 3}, {kVoicing, 2}, {kChordOct, 1}, {kChordLvl, 40}, {kTuning, 2},
                              {kPlanet, 2}, {kStability, 100}, {kRevSize, 100}, {kRevPre, 150},
                              {kRevDamp, 10}, {kRevMix, 65}, {kBloom, 95}, {kShimmer, 50}, {kEvoSpeed, 8},
                              {kEvoDepth, 20}, {kRandomness, 20}, {kMovement, 40}, {kSpace, 75},
                              {kDream, 35}, {kVoices, 6}});
        prog("FRZ Ice Cathedral", {{kOsc1Wave, 1}, {kOsc1Morph, 70}, {kOsc2Wave, 0}, {kOsc2Morph, 40},
                              {kOsc2Oct, 1}, {kOsc2Semi, 0}, {kOsc2Fine, 2}, {kOsc2Level, 40}, {kUnison, 3},
                              {kDetune, 7}, {kSpread, 95}, {kCutoff, 4500}, {kAir, 60}, {kLowCut, 110},
                              {kAttack, 7000}, {kRelease, 18000}, {kDroneVox, 11}, {kVoicing, 1},
                              {kChordLvl, 55}, {kScale, 4}, {kTuning, 1}, {kHarmDrift, 15},
                              {kStability, 95}, {kRevSize, 100}, {kRevPre, 60}, {kRevDamp, 20},
                              {kRevMix, 65}, {kBloom, 90}, {kShimmer, 65}, {kEvoSpeed, 12}, {kEvoDepth, 25},
                              {kSpace, 70}, {kDream, 40}, {kVoices, 6}});
        prog("FRZ Still Aurora", {{kOsc1Wave, 0}, {kOsc1Morph, 20}, {kOsc2Wave, 1}, {kOsc2Morph, 0},
                              {kOsc2Oct, 0}, {kOsc2Semi, 7}, {kOsc2Fine, 3}, {kOsc2Level, 45}, {kUnison, 3},
                              {kDetune, 6}, {kSpread, 85}, {kCutoff, 3000}, {kReso, 15}, {kAir, 50},
                              {kWow, 3}, {kDrift, 15}, {kAttack, 9000}, {kRelease, 20000}, {kDroneVox, 4},
                              {kChordOct, 1}, {kChordLvl, 45}, {kRoot, 7}, {kScale, 4}, {kTuning, 1},
                              {kStability, 100}, {kRevSize, 95}, {kRevDamp, 30}, {kRevMix, 60},
                              {kBloom, 85}, {kShimmer, 35}, {kEvoSpeed, 5}, {kEvoDepth, 30},
                              {kRandomness, 15}, {kMovement, 30}, {kSpace, 65}, {kDream, 20}, {kVoices, 6}});
        // Phase 5 programs (MOV = movement). Sources: 1-4 LFO 1-4, 5-7 Grav 1-3. Dest: 1 Pitch
        // 2 Detune 3 Cutoff 4 Reso 5 Layer 6 Pan 7 Width 8 Rev Send 9 Dly Fdbk 10 Shimmer.
        // LFO shapes: 0 Sine 1 Triangle 2 Saw 3 Square 4 S&H 5 Smooth.
        prog("MOV Gravity Well", {{kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Oct, -1},
                              {kOsc2Semi, 0}, {kOsc2Level, 45}, {kSubLevel, 35}, {kUnison, 4}, {kDetune, 10},
                              {kCutoff, 1300}, {kReso, 25}, {kAttack, 5000}, {kRelease, 14000},
                              {kDroneVox, 3}, {kVoicing, 1}, {kChordLvl, 45}, {kStability, 90},
                              {kRevSize, 90}, {kRevMix, 55}, {kBloom, 75}, {kShimmer, 20}, {kEvoSpeed, 20},
                              {kEvoDepth, 25}, {kGravity, 75}, {kGravRate, 25}, {kLfo3Rate, 0.02f},
                              {kM1Src, 3}, {kM1Dst, 3}, {kM1Amt, 30}, {kM2Src, 6}, {kM2Dst, 4}, {kM2Amt, 30},
                              {kDrone, 65}, {kVoices, 6}});
        prog("MOV Comet Trail", {{kOsc1Wave, 0}, {kOsc1Morph, 60}, {kOsc2Wave, 1}, {kOsc2Morph, 20},
                              {kOsc2Oct, 1}, {kOsc2Semi, 7}, {kOsc2Level, 40}, {kUnison, 5}, {kDetune, 8},
                              {kSpread, 90}, {kCutoff, 3500}, {kAir, 60}, {kAttack, 4000}, {kRelease, 15000},
                              {kDroneVox, 1}, {kChordLvl, 50}, {kDlyMix, 22}, {kDlyFb, 50}, {kRevSize, 95},
                              {kRevMix, 55}, {kBloom, 85}, {kShimmer, 45}, {kFlySpeed, 35}, {kFlyDist, 25},
                              {kFlyDir, 2}, {kLfo1Rate, 0.05f}, {kM1Src, 1}, {kM1Dst, 7}, {kM1Amt, 45},
                              {kLfo2Shape, 5}, {kLfo2Rate, 0.02f}, {kM2Src, 2}, {kM2Dst, 10}, {kM2Amt, 40},
                              {kSpace, 65}, {kDream, 30}, {kVoices, 6}});
        prog("MOV Tidal Pulse", {{kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Morph, 10},
                              {kOsc2Semi, 0}, {kOsc2Fine, -5}, {kOsc2Level, 50}, {kUnison, 4}, {kDetune, 12},
                              {kCutoff, 1600}, {kReso, 35}, {kAttack, 3000}, {kRelease, 12000},
                              {kDroneVox, 8}, {kVoicing, 1}, {kChordLvl, 40}, {kScale, 2}, {kStability, 85},
                              {kDlyMix, 25}, {kDlyFb, 45}, {kRevMix, 50}, {kGravity, 40}, {kGravRate, 60},
                              {kLfo4Rate, 0.2f}, {kM1Src, 4}, {kM1Dst, 3}, {kM1Amt, 30},
                              {kLfo3Shape, 4}, {kLfo3Rate, 0.06f}, {kM2Src, 3}, {kM2Dst, 5}, {kM2Amt, 45},
                              {kLfo2Shape, 5}, {kM3Src, 2}, {kM3Dst, 1}, {kM3Amt, 4},
                              {kM4Src, 1}, {kM4Dst, 9}, {kM4Amt, 25}, {kMemory, 35}, {kVoices, 6}});
        // Phase 6 programs (STR = Constellation). Star Div: 13 = 1/2, 15 = 1/1, 16 = 2/1.
        prog("STR Constellation", {{kOsc1Wave, 1}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                              {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 4}, {kDetune, 8}, {kSpread, 85},
                              {kCutoff, 2600}, {kAir, 55}, {kAttack, 5000}, {kRelease, 14000},
                              {kDroneVox, 3}, {kVoicing, 1}, {kChordLvl, 40}, {kRoot, 2}, {kScale, 4},
                              {kTuning, 1}, {kStability, 95}, {kDlyDiv, 13}, {kDlyFb, 45}, {kDlyMix, 18},
                              {kRevSize, 95}, {kRevMix, 58}, {kBloom, 85}, {kShimmer, 45}, {kEvoSpeed, 20},
                              {kEvoDepth, 25}, {kSpace, 65}, {kDream, 45}, {kVoices, 6},
                              {kStarOn, 1}, {kStarLvl, 55}, {kStarDens, 40}, {kStarLen, 4.5f},
                              {kStarSync, 1}, {kStarDiv, 13}, {kStarRange, 2}, {kStarOct, 1},
                              {kStarTone, 55}, {kStarWidth, 75}});
        prog("STR Distant Lights", {{kOsc1Wave, 0}, {kOsc1Morph, 60}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                              {kOsc2Semi, 0}, {kOsc2Fine, -6}, {kOsc2Level, 40}, {kSubLevel, 35}, {kUnison, 3},
                              {kDetune, 14}, {kCutoff, 1100}, {kReso, 25}, {kDrive, 25}, {kAttack, 4000},
                              {kRelease, 12000}, {kDroneVox, 7}, {kChordOct, -1}, {kChordLvl, 45},
                              {kRoot, 9}, {kScale, 1}, {kHarmDrift, 20}, {kStability, 80}, {kRevSize, 85},
                              {kRevDamp, 65}, {kRevMix, 55}, {kBloom, 60}, {kShimmer, 0}, {kEvoSpeed, 25},
                              {kEvoDepth, 40}, {kDrone, 65}, {kMemory, 60}, {kVoices, 6},
                              {kStarOn, 1}, {kStarLvl, 50}, {kStarDens, 45}, {kStarLen, 7.0f},
                              {kStarSync, 0}, {kStarRate, 3.5f}, {kStarMode, 1}, {kStarRange, 2},
                              {kStarOct, 0}, {kStarTone, 15}, {kStarWidth, 50}});
        prog("STR Night Bells", {{kOsc1Wave, 1}, {kOsc1Morph, 20}, {kOsc2Wave, 0}, {kOsc2Oct, 0},
                              {kOsc2Semi, 0}, {kOsc2Fine, 4}, {kOsc2Level, 45}, {kUnison, 3}, {kDetune, 6},
                              {kSpread, 90}, {kCutoff, 1800}, {kAttack, 7000}, {kRelease, 18000},
                              {kDroneVox, 1}, {kChordLvl, 45}, {kRoot, 7}, {kScale, 5}, {kTuning, 2},
                              {kPlanet, 2}, {kStability, 100}, {kDlyDiv, 15}, {kDlyFb, 55}, {kDlyTone, 2500},
                              {kDlyMix, 22}, {kRevSize, 100}, {kRevDamp, 35}, {kRevMix, 62}, {kBloom, 90},
                              {kShimmer, 30}, {kEvoSpeed, 10}, {kEvoDepth, 20}, {kSpace, 70}, {kDream, 30},
                              {kMemory, 25}, {kVoices, 6}, {kGravity, 35},
                              {kStarOn, 1}, {kStarLvl, 60}, {kStarDens, 30}, {kStarLen, 9.0f},
                              {kStarSync, 1}, {kStarDiv, 15}, {kStarRange, 3}, {kStarOct, 0},
                              {kStarTone, 75}, {kStarWidth, 90}});
        // 1.10 Colour programs (appended; COL = formant filter / tuned resonator).
        prog("COL Cosmic Choir", {{kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 2}, {kOsc2Oct, 0},
                              {kOsc2Semi, 0}, {kOsc2Fine, 7}, {kOsc2Level, 60}, {kUnison, 5}, {kDetune, 16},
                              {kSpread, 85}, {kCutoff, 5000}, {kReso, 10}, {kAttack, 5000}, {kRelease, 12000},
                              {kNoiseLevel, 10}, {kNoiseTone, 3000}, {kDroneVox, 3}, {kVoicing, 1},
                              {kChordLvl, 45}, {kTuning, 1}, {kStability, 85}, {kRevMode, 1}, {kRevSize, 90},
                              {kRevMix, 55}, {kBloom, 75}, {kShimmer, 25}, {kEvoSpeed, 25}, {kEvoDepth, 25},
                              {kDream, 35}, {kVoices, 6},
                              {kVowel, 0}, {kVowelMove, 70}, {kFmtShift, 0}, {kFmtMix, 85},
                              {kResoMix, 20}, {kResoDecay, 2.5f}, {kResoBright, 40}});
        prog("COL Glass Resonance", {{kOsc1Wave, 1}, {kOsc1Morph, 40}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                              {kOsc2Semi, 0}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 6}, {kSpread, 80},
                              {kCutoff, 3500}, {kAttack, 3000}, {kRelease, 15000}, {kNoiseLevel, 18},
                              {kNoiseTone, 5000}, {kDroneVox, 1}, {kChordLvl, 40}, {kTuning, 1},
                              {kStability, 95}, {kRevSize, 85}, {kRevDamp, 30}, {kRevMix, 50}, {kBloom, 70},
                              {kShimmer, 20}, {kEvoSpeed, 15}, {kEvoDepth, 20}, {kSpace, 65}, {kVoices, 6},
                              {kResoMix, 70}, {kResoDecay, 8.0f}, {kResoBright, 85}});
        prog("COL Vowel Dusk", {{kOsc1Wave, 2}, {kOsc1Morph, 50}, {kOsc2Wave, 3}, {kOsc2Morph, 30},
                              {kOsc2Oct, -1}, {kOsc2Semi, 0}, {kOsc2Fine, -5}, {kOsc2Level, 50}, {kUnison, 4},
                              {kDetune, 14}, {kSubLevel, 30}, {kCutoff, 2600}, {kReso, 20}, {kAttack, 4500},
                              {kRelease, 14000}, {kDroneVox, 7}, {kChordLvl, 40}, {kRoot, 2}, {kScale, 1},
                              {kDrive, 35}, {kEnsMix, 50}, {kRevSize, 75}, {kRevDamp, 65}, {kRevMix, 50},
                              {kShimmer, 0}, {kEvoSpeed, 20}, {kEvoDepth, 35}, {kMemory, 45}, {kVoices, 6},
                              {kVowel, 80}, {kVowelMove, 40}, {kFmtShift, -3}, {kFmtMix, 70},
                              {kResoMix, 35}, {kResoDecay, 4.0f}, {kResoBright, 25}});
        // 1.11 sound bank (appended, 28-39): the families again with Lush / Colour, plus EXP
        // (Express: made to be played with pad pressure and the mod wheel). Rev Mode 1 = Lush,
        // Shim Intvl 0 +12, 1 +7, 2 +19, 3 -12. Express dests: 1 Pitch 2 Detune 3 Cutoff 4 Reso
        // 5 Layer 6 Pan 7 Width 8 Rev Send 9 Dly Fdbk 10 Shimmer. Master trims match Init's level.
        prog("COS Lush Horizon", {{kMaster, -12.4f}, {kOsc1Wave, 2}, {kOsc1Morph, 30}, {kOsc2Wave, 1}, {kOsc2Morph, 20},
                              {kOsc2Oct, -1}, {kOsc2Semi, 0}, {kOsc2Level, 45}, {kSubLevel, 30}, {kUnison, 4},
                              {kDetune, 10}, {kSpread, 85}, {kCutoff, 1800}, {kReso, 15}, {kAttack, 6000},
                              {kRelease, 16000}, {kDroneVox, 3}, {kVoicing, 2}, {kChordLvl, 40},
                              {kTuning, 2}, {kPlanet, 7}, {kStability, 95}, {kRevMode, 1}, {kShimInt, 1},
                              {kRevSize, 95}, {kRevMix, 58}, {kBloom, 85}, {kShimmer, 35}, {kEvoSpeed, 10},
                              {kEvoDepth, 30}, {kSpace, 65}, {kDream, 35}, {kVoices, 6}});
        prog("DRM Velvet Sky", {{kMaster, -10.0f}, {kOsc1Wave, 1}, {kOsc1Morph, 50}, {kOsc2Wave, 0}, {kOsc2Morph, 40},
                              {kOsc2Oct, 1}, {kOsc2Semi, 0}, {kOsc2Fine, 5}, {kOsc2Level, 40}, {kUnison, 5},
                              {kDetune, 9}, {kSpread, 90}, {kCutoff, 3200}, {kAir, 55}, {kAttack, 4000},
                              {kRelease, 12000}, {kDroneVox, 4}, {kChordLvl, 40}, {kRoot, 5}, {kScale, 4},
                              {kStability, 90}, {kEnsMix, 45}, {kDlyMix, 15}, {kRevMode, 1}, {kRevSize, 85},
                              {kRevMix, 52}, {kBloom, 75}, {kShimmer, 30}, {kEvoSpeed, 30}, {kEvoDepth, 30},
                              {kDream, 55}, {kVoices, 6}});
        prog("MEL Rainy Window", {{kMaster, -4.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 60}, {kOsc2Wave, 1}, {kOsc2Morph, 30},
                              {kOsc2Semi, 0}, {kOsc2Fine, -7}, {kOsc2Level, 45}, {kUnison, 3}, {kDetune, 15},
                              {kCutoff, 1400}, {kReso, 20}, {kDrive, 30}, {kAttack, 3500}, {kRelease, 11000},
                              {kNoiseLevel, 12}, {kNoiseTone, 1800}, {kDroneVox, 7}, {kChordLvl, 40},
                              {kRoot, 9}, {kScale, 1}, {kHarmDrift, 15}, {kStability, 80}, {kEnsMix, 45},
                              {kRevSize, 75}, {kRevDamp, 70}, {kRevMix, 48}, {kShimmer, 0}, {kEvoSpeed, 25},
                              {kEvoDepth, 35}, {kMemory, 70}, {kVoices, 6},
                              {kVowel, 60}, {kVowelMove, 25}, {kFmtMix, 35}});
        prog("ABY Sunken Choir", {{kMaster, -13.8f}, {kOsc1Wave, 2}, {kOsc1Morph, 10}, {kOsc2Wave, 2}, {kOsc2Oct, -1},
                              {kOsc2Semi, 0}, {kOsc2Fine, 6}, {kOsc2Level, 55}, {kSubLevel, 40}, {kUnison, 4},
                              {kDetune, 14}, {kCutoff, 1500}, {kReso, 20}, {kAttack, 7000}, {kRelease, 18000},
                              {kDroneVox, 6}, {kChordLvl, 45}, {kScale, 3}, {kTuning, 1}, {kStability, 90},
                              {kRevMode, 1}, {kShimInt, 3}, {kRevSize, 95}, {kRevDamp, 60}, {kRevMix, 58},
                              {kBloom, 80}, {kShimmer, 30}, {kEvoSpeed, 10}, {kEvoDepth, 30}, {kDrone, 70},
                              {kMemory, 30}, {kVoices, 6},
                              {kVowel, 85}, {kVowelMove, 40}, {kFmtShift, -5}, {kFmtMix, 75}});
        prog("FRZ Glacier Hymn", {{kMaster, -13.4f}, {kOsc1Wave, 0}, {kOsc1Morph, 70}, {kOsc2Wave, 0}, {kOsc2Morph, 20},
                              {kOsc2Oct, 1}, {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 6},
                              {kSpread, 90}, {kCutoff, 4000}, {kAir, 60}, {kWow, 4}, {kDrift, 15},
                              {kAttack, 9000}, {kRelease, 22000}, {kDroneVox, 5}, {kChordOct, 1},
                              {kChordLvl, 40}, {kRoot, 4}, {kScale, 4}, {kTuning, 1}, {kStability, 100},
                              {kRevMode, 1}, {kShimInt, 2}, {kRevSize, 100}, {kRevDamp, 25}, {kRevMix, 62},
                              {kBloom, 90}, {kShimmer, 40}, {kEvoSpeed, 5}, {kEvoDepth, 25}, {kRandomness, 20},
                              {kSpace, 70}, {kDream, 30}, {kVoices, 6}});
        prog("MOV Drifting Moons", {{kMaster, -10.3f}, {kOsc1Wave, 1}, {kOsc1Morph, 30}, {kOsc2Wave, 2}, {kOsc2Morph, 20},
                              {kOsc2Semi, 7}, {kOsc2Level, 45}, {kUnison, 4}, {kDetune, 10}, {kSpread, 80},
                              {kCutoff, 2000}, {kReso, 25}, {kAttack, 5000}, {kRelease, 14000},
                              {kDroneVox, 1}, {kChordLvl, 45}, {kRoot, 2}, {kScale, 2}, {kStability, 90},
                              {kDlyMix, 20}, {kDlyFb, 45}, {kRevMode, 1}, {kRevSize, 90}, {kRevMix, 55},
                              {kBloom, 80}, {kShimmer, 25}, {kGravity, 60}, {kGravRate, 45},
                              {kLfo1Shape, 5}, {kLfo1Rate, 0.03f}, {kM1Src, 1}, {kM1Dst, 5}, {kM1Amt, 50},
                              {kLfo2Rate, 0.011f}, {kM2Src, 2}, {kM2Dst, 3}, {kM2Amt, 30},
                              {kM3Src, 7}, {kM3Dst, 10}, {kM3Amt, 35}, {kSpace, 60}, {kDream, 25}, {kVoices, 6}});
        prog("STR Lush Starfield", {{kMaster, -12.2f}, {kOsc1Wave, 0}, {kOsc1Morph, 50}, {kOsc2Wave, 1}, {kOsc2Oct, 1},
                              {kOsc2Semi, 0}, {kOsc2Level, 35}, {kUnison, 3}, {kDetune, 7}, {kSpread, 85},
                              {kCutoff, 2400}, {kAir, 50}, {kAttack, 6000}, {kRelease, 16000},
                              {kDroneVox, 3}, {kVoicing, 1}, {kChordLvl, 40}, {kRoot, 4}, {kScale, 5},
                              {kTuning, 1}, {kStability, 100}, {kDlyDiv, 13}, {kDlyFb, 50}, {kDlyMix, 18},
                              {kRevMode, 1}, {kShimInt, 1}, {kRevSize, 95}, {kRevMix, 58}, {kBloom, 85},
                              {kShimmer, 35}, {kEvoSpeed, 15}, {kEvoDepth, 20}, {kSpace, 65}, {kDream, 35},
                              {kVoices, 6}, {kStarOn, 1}, {kStarLvl, 55}, {kStarDens, 35}, {kStarLen, 6.0f},
                              {kStarSync, 1}, {kStarDiv, 13}, {kStarRange, 3}, {kStarOct, 0},
                              {kStarTone, 60}, {kStarWidth, 85}});
        prog("COL Singing Bowls", {{kMaster, -13.3f}, {kOsc1Wave, 0}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                              {kOsc2Semi, 7}, {kOsc2Level, 30}, {kUnison, 2}, {kDetune, 5}, {kSpread, 70},
                              {kCutoff, 2500}, {kAttack, 2500}, {kRelease, 14000}, {kNoiseLevel, 14},
                              {kNoiseTone, 3500}, {kDroneVox, 2}, {kChordLvl, 40}, {kRoot, 7}, {kScale, 5},
                              {kTuning, 2}, {kPlanet, 3}, {kStability, 100}, {kRevSize, 90}, {kRevDamp, 35},
                              {kRevMix, 55}, {kBloom, 75}, {kShimmer, 15}, {kEvoSpeed, 10}, {kEvoDepth, 20},
                              {kSpace, 60}, {kVoices, 6},
                              {kResoMix, 60}, {kResoDecay, 10.0f}, {kResoBright, 60}});
        // EXP: press harder = opens and blooms, wheel = shimmer / formant sweep feel.
        prog("EXP Breath Pad", {{kMaster, -8.2f}, {kOsc1Wave, 2}, {kOsc1Morph, 20}, {kOsc2Wave, 1}, {kOsc2Morph, 40},
                              {kOsc2Semi, 0}, {kOsc2Fine, 6}, {kOsc2Level, 50}, {kUnison, 4}, {kDetune, 11},
                              {kCutoff, 700}, {kReso, 25}, {kAttack, 1500}, {kRelease, 9000},
                              {kNoiseLevel, 12}, {kNoiseTone, 2500}, {kDroneVox, 1}, {kChordLvl, 40},
                              {kRevSize, 80}, {kRevMix, 48}, {kBloom, 70}, {kShimmer, 10}, {kEvoDepth, 20},
                              {kVoices, 6}, {kPrsDst1, 3}, {kPrsAmt1, 80}, {kPrsDst2, 8}, {kPrsAmt2, 50},
                              {kWhlDst1, 10}, {kWhlAmt1, 70}, {kWhlDst2, 2}, {kWhlAmt2, 40},
                              {kPrsGlide, 450}, {kPrsCurve, 0}});
        prog("EXP Swell Choir", {{kMaster, -11.6f}, {kOsc1Wave, 2}, {kOsc1Morph, 40}, {kOsc2Wave, 2}, {kOsc2Oct, 0},
                              {kOsc2Semi, 0}, {kOsc2Fine, -8}, {kOsc2Level, 55}, {kUnison, 4}, {kDetune, 14},
                              {kCutoff, 3000}, {kAttack, 2500}, {kRelease, 10000}, {kDroneVox, 3},
                              {kChordLvl, 40}, {kRoot, 2}, {kScale, 1}, {kTuning, 1}, {kStability, 90},
                              {kRevMode, 1}, {kRevSize, 90}, {kRevMix, 52}, {kBloom, 80}, {kShimmer, 20},
                              {kEvoDepth, 25}, {kVoices, 6}, {kPrsDst1, 5}, {kPrsAmt1, 70}, {kPrsDst2, 8},
                              {kPrsAmt2, 60}, {kWhlDst1, 10}, {kWhlAmt1, 80}, {kWhlDst2, 7}, {kWhlAmt2, 50},
                              {kPrsGlide, 300},
                              {kVowel, 20}, {kVowelMove, 30}, {kFmtMix, 70}});
        prog("EXP Wind Organ", {{kMaster, -10.3f}, {kOsc1Wave, 3}, {kOsc1Morph, 30}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                              {kOsc2Semi, 0}, {kOsc2Level, 40}, {kSubLevel, 30}, {kUnison, 3}, {kDetune, 6},
                              {kCutoff, 1200}, {kReso, 30}, {kAttack, 800}, {kRelease, 7000},
                              {kNoiseLevel, 20}, {kNoiseTone, 1500}, {kDroneVox, 2}, {kChordLvl, 45},
                              {kStability, 95}, {kEnsMix, 50}, {kDlyMix, 12}, {kRevSize, 75}, {kRevMix, 45},
                              {kBloom, 60}, {kShimmer, 5}, {kEvoDepth, 20}, {kMemory, 25}, {kVoices, 6},
                              {kPrsDst1, 3}, {kPrsAmt1, 70}, {kPrsDst2, 2}, {kPrsAmt2, 40},
                              {kWhlDst1, 9}, {kWhlAmt1, 50}, {kWhlDst2, 8}, {kWhlAmt2, 60},
                              {kPrsGlide, 200}, {kPrsCurve, 2}});
        prog("EXP Pressure Glow", {{kMaster, -11.4f}, {kOsc1Wave, 1}, {kOsc1Morph, 60}, {kOsc2Wave, 0}, {kOsc2Oct, 1},
                              {kOsc2Semi, 7}, {kOsc2Level, 35}, {kUnison, 5}, {kDetune, 8}, {kSpread, 90},
                              {kCutoff, 1600}, {kAir, 50}, {kAttack, 3000}, {kRelease, 14000},
                              {kDroneVox, 4}, {kChordLvl, 40}, {kRoot, 7}, {kScale, 4}, {kStability, 95},
                              {kRevMode, 1}, {kShimInt, 2}, {kRevSize, 95}, {kRevMix, 55}, {kBloom, 85},
                              {kShimmer, 15}, {kEvoSpeed, 20}, {kEvoDepth, 25}, {kDream, 40}, {kVoices, 6},
                              {kPrsDst1, 10}, {kPrsAmt1, 80}, {kPrsDst2, 3}, {kPrsAmt2, 50},
                              {kWhlDst1, 7}, {kWhlAmt1, 60}, {kWhlDst2, 8}, {kWhlAmt2, 50},
                              {kPrsGlide, 800},
                              {kResoMix, 25}, {kResoDecay, 4.0f}, {kResoBright, 70}});
    }

    // ----- lifecycle ----------------------------------------------------------
    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        sr_ = (float)sampleRate;
        busCache_ = lpValid_ = false; noiseToneSet_ = -1.0f;   // 1.12.2: rate-dependent caches
        for (auto& v : voices_)
        {
            v.fl.setSampleRate(sampleRate); v.fr.setSampleRate(sampleRate);
            v.env.setSampleRate(sampleRate);
            v.envAtk = v.envRel = -1.0f;    // coefficients depend on the rate: set() again
        }
        noiseFL_.setSampleRate(sampleRate); noiseFR_.setSampleRate(sampleRate);
        ens_.prepare(sampleRate);
        delay_.prepare(sampleRate);
        reverb_.prepare(sampleRate);
        limiter_.prepare(sampleRate);
        tapeHi_.prepare(sampleRate);
        hiStep_ = 1.0f / (0.03f * sr_);                                  // ~30 ms Normal <-> High crossfade
        colour_.prepare(sr_);
        dcL_.prepare(sampleRate); dcR_.prepare(sampleRate);
        master_.setTime(30.0f, sampleRate);
        ctrlCoef_ = 1.0f - std::exp(-(float)kChunk / (0.03f * sr_));    // ~30 ms glide at chunk rate
        driftCoef_ = 1.0f - std::exp(-(float)kChunk / (1.5f * sr_));    // ~1.5 s drift glide
        glideDecay_ = std::exp(-(float)kChunk / (1.5f * sr_));          // ~1.5 s evolution glide
        fadeStep_ = (float)kChunk / (1.5f * sr_);
        tuneCoef_ = 1.0f - std::exp(-(float)kChunk / (0.3f * sr_));     // ~0.3 s tuning glide
        freezeCoef_ = clamp((float)kFxTick / (0.3f * sr_), 0.0f, 1.0f);  // ~300 ms Freeze crossfade
        modSlew_ = 1.0f - std::exp(-(float)kChunk / (0.010f * sr_));     // ~10 ms destination slew
        modSlewCut_ = 1.0f - std::exp(-(float)kChunk / (0.030f * sr_));  // ~30 ms for the cutoff
        flyDecay_ = std::exp(-(float)kChunk / (0.4f * sr_));            // ~0.4 s glide-out of a cut pass
        starKill_ = std::exp(-6.9078f / (0.025f * sr_));                // stolen star: -60 dB in 25 ms
        hardResetPending_ = true;
        reset();
    }

    void reset() override
    {
        // A state load in progress (UI thread) re-arms the reset when it ends: wait for it, so a
        // program selected inside loadExtraState() is never mistaken for a program change.
        if (loadingState_.load(std::memory_order_acquire) && !hardResetPending_) return;
        const uint32_t seq = stagedSeq_.load(std::memory_order_acquire);
        const bool newState = seq != adoptedSeq_;
        if (newState) adoptEvoState();   // before targets are computed

        if (hardResetPending_)
        {
            hardResetPending_ = false;
            for (auto& v : voices_) { v.env.reset(); v.fl.reset(); v.fr.reset(); v.note = -1; v.gate = v.held = false; }
            std::memset(keyDown_, 0, sizeof(keyDown_)); keysDown_ = 0;
            clock_ = 0;
            readParams(nullptr);   // targets first, so the FX resets below start at them
            lanesInit_ = false;
            for (auto& g : glide_) g = 0.0f;
            lfoOff_ = wowOff_ = 0.0f;
            flyOn_ = false; flyP_ = 0.0f; flyCount_ = 0; fly_ = Move::Fly();
            for (auto& o : flyOff_) o = 0.0f;
            modInit_ = false;
            for (auto& o : modOff_) o = 0.0f;
            revSend0_ = revSend1_ = 1.0f; lastFbMod_ = 0.0f;
            for (auto& sv : stars_) sv = Stars::Voice();
            starLast_ = (int64_t)std::floor(star_.pos);
            starSrc_ = 0;
            starLvl_ = starLvlT_; starA0_ = starA1_ = starLvl_;
            modTick(false);
            evolveTick(false);
            layoutUnison();
            harmonyTick();
            snapControls();
            noiseFL_.reset(); noiseFR_.reset();
            dustRng_.reseed(0x2545F491u); dustLpL_ = dustLpR_ = crL_ = crR_ = 0.0f;
            hp_.reset(); air_.reset(); satL_.reset(); satR_.reset();
            ens_.reset(); delay_.reset(); reverb_.reset(); limiter_.reset();
            tapeHi_.reset(); hiCur_ = hiT_;
            colour_.reset(); colourSnapshot(colRing_[(clock_ / kFxTick) & (kRing - 1)]); colour_.snap();
            dcL_.reset(); dcR_.reset();
            freeze_ = freezeT_;
            fxTick(fxMod_);
            master_.snap(dbToGain(get(kMaster)));
            delay_.snapTime(dlyTarget_);
            lastHold_ = getBool(kHold);
            lastMode_ = getInt(kHoldMode);
            layerCapturing_ = true;
            lastPlaying_ = false;
        }
        else if (!newState)
        {
            // Program change: keep HOLD, its mode and the drone; everything else glides.
            set(kHold, lastHold_ ? 1.0f : 0.0f);
            set(kHoldMode, (float)lastMode_);
        }
        // Edge-triggered buttons: a program change or state load is not a press.
        lastRelBtn_ = getBool(kReleaseBtn);
        lastCapBtn_ = getBool(kCapture);
        lastRecBtn_ = getBool(kRecall);
        lastReEvoBtn_ = getBool(kReEvolve);
        lastFlyBtn_ = getBool(kFlyBtn);
        captureReq_ = recallReq_ = reEvolveReq_ = flyReq_ = false;

        if (newState)
        {
            adoptedSeq_ = seq;
            const int mode = getInt(kHoldMode);
            if (getBool(kHold) && mode != kModeNormal && stagedCount_ > 0)
            {
                releaseHeld();
                for (int i = 0; i < stagedCount_; ++i) startVoice(stagedNotes_[i], stagedVels_[i], true);
                lastHold_ = true;
                lastMode_ = mode;
                layerCapturing_ = false;
            }
            publishHeld();
        }
        publishEvo();
    }

    // ----- state --------------------------------------------------------------
    // Layout (little endian): "NEBX", u32 schema version,
    //   v2: u8 count, count x {u8 note, u8 velocity}
    //   v3: u8 1, live EvoState {u32 varSeed, u32 gen, f64 t, f32 filtPh, f32 wowPh, f32 flPh},
    //       u8 captured (0/1), [captured EvoState, u32 hash]
    //   v5: + u16 current program (so the preset name comes back with the project)
    //   v6: + u8 1, live ModState {f64 lfo[4], f64 gravity} (cycles), captured ModState (zeros
    //       when nothing is captured)
    //   v7: + u8 1, f64 live Constellation step clock, f64 captured one (steps)
    //   v12: + u8 1, u32 MUTATE press counter
    void saveExtraState(std::vector<uint8_t>& out) override
    {
        const char magic[4] = {'N', 'E', 'B', 'X'};
        out.insert(out.end(), magic, magic + 4);
        put32(out, kSchemaVersion);
        const uint32_t notes = heldNotesSnap_.load(std::memory_order_acquire);
        const uint32_t vels = heldVelsSnap_.load(std::memory_order_acquire);
        uint8_t n[kMaxHeld], vl[kMaxHeld];
        int count = 0;
        for (int i = 0; i < kMaxHeld; ++i)
        {
            const uint8_t note = (uint8_t)(notes >> (8 * i));
            if (note == 0xFF) continue;
            n[count] = note; vl[count] = (uint8_t)(vels >> (8 * i)); ++count;
        }
        out.push_back((uint8_t)count);
        for (int i = 0; i < count; ++i) { out.push_back(n[i]); out.push_back(vl[i]); }

        uint32_t w[kPubWords];
        readPub(w);
        out.push_back(1);
        for (int i = 0; i < 7; ++i) put32(out, w[i]);
        out.push_back((uint8_t)(w[7] ? 1 : 0));
        if (w[7]) for (int i = 8; i < kPubMod; ++i) put32(out, w[i]);
        const int prog = currentProgram();
        out.push_back((uint8_t)(prog & 0xFF)); out.push_back((uint8_t)(prog >> 8));
        out.push_back(1);
        for (int i = kPubMod; i < kPubStar; ++i) put32(out, w[i]);
        out.push_back(1);
        for (int i = kPubStar; i < kPubWords; ++i) put32(out, w[i]);
        out.push_back(1);
        put32(out, mutCount_.load(std::memory_order_relaxed));
    }

    void loadExtraState(const uint8_t* data, size_t size) override
    {
        if (size < 8 || std::memcmp(data, "NEBX", 4) != 0) return;
        loadingState_.store(true, std::memory_order_release);
        const uint32_t v = get32(data + 4);
        int count = 0;
        size_t pos = 8;
        if (v >= 2 && size >= 9)
        {
            count = data[8] > kMaxHeld ? kMaxHeld : data[8];
            if (size < 9 + (size_t)count * 2) count = (int)((size - 9) / 2);
            for (int i = 0; i < count; ++i)
            {
                stagedNotes_[i] = data[9 + 2 * i] & 0x7F;
                stagedVels_[i] = clamp((int)data[10 + 2 * i], 1, 127);
            }
            pos = 9 + (size_t)count * 2;
        }
        stagedCount_ = count;
        uint32_t mutLoaded = 0;
        stagedHasEvo_ = false; stagedCapValid_ = false; stagedHasMod_ = false; stagedHasStar_ = false;
        if (v >= 3 && size >= pos + 1 + 28 && data[pos] == 1)
        {
            readEvo(data + pos + 1, stagedEvo_);
            stagedHasEvo_ = true;
            pos += 1 + 28;
            if (size >= pos + 1 && data[pos] == 1 && size >= pos + 1 + 32)
            {
                readEvo(data + pos + 1, stagedCap_);
                stagedCapHash_ = get32(data + pos + 1 + 28);
                stagedCapValid_ = true;
                pos += 1 + 32;
            }
            else pos += 1;
            // v5: the program the project was using. Select it so the MPC shows its name, then
            // put back the parameter values just loaded from the chunk (the user's edits win).
            if (v >= 5 && size >= pos + 2)
            {
                const int prog = (int)data[pos] | ((int)data[pos + 1] << 8);
                if (prog != currentProgram() && prog >= 0 && prog < numPrograms())
                {
                    float vals[kNumParams];
                    for (int i = 0; i < kNumParams; ++i) vals[i] = getNormalised(i);
                    setProgram(prog);
                    for (int i = 0; i < kNumParams; ++i) setNormalised(i, vals[i]);
                }
                pos += 2;
            }
            // v6: LFO and Gravity phases, live and captured.
            if (v >= 6 && size >= pos + 1 + 2 * kModBytes && data[pos] == 1)
            {
                readMod(data + pos + 1, stagedMod_);
                readMod(data + pos + 1 + kModBytes, stagedModCap_);
                stagedHasMod_ = true;
                pos += 1 + 2 * kModBytes;
                // v7: Constellation step clock, live and captured.
                if (v >= 7 && size >= pos + 17 && data[pos] == 1)
                {
                    stagedStar_ = readF64(data + pos + 1);
                    stagedStarCap_ = readF64(data + pos + 9);
                    stagedHasStar_ = true;
                    pos += 17;
                    // v12: MUTATE press counter (the next press continues the same sequence).
                    if (v >= 12 && size >= pos + 5 && data[pos] == 1) mutLoaded = get32(data + pos + 1);
                }
            }
        }
        stagedLegacy_ = v < 3;
        stagedPreHarm_ = v < 4;
        stagedPreMood_ = v < 5;
        stagedPreMove_ = v < 6;
        stagedPreStar_ = v < 7;
        stagedPreExpr_ = v < 8;
        stagedPreRev_ = v < 9;
        stagedPreQual_ = v < 10;
        stagedPreCol_ = v < 11;
        stagedPreMut_ = v < 12;
        // The counter is used only by mutate(), on the thread that presses MUTATE: set it here.
        mutCount_.store(mutLoaded, std::memory_order_relaxed);
        lastMutBtn_.store(getBool(kMutate), std::memory_order_relaxed);
        stagedSeq_.fetch_add(1, std::memory_order_acq_rel);
        loadingState_.store(false, std::memory_order_release);
    }

    // 1.10: the framework's setProgram() writes a program's values in parameter order, 0 to the
    // last value it has (Shim Intvl, just before Quality), synchronously. When such a complete
    // in-order run reaches Shim Intvl, apply the Colour values of the current program (they come
    // after Quality, which a program never changes). A state load writes every parameter in order
    // too: its own Colour values follow and win. No other side effects (parameter 0 is nudged
    // by the host on every load: it only starts a run).
    //
    // 1.11 MUTATE: a write of the MUTATE switch that changes its value and is NOT part of such an
    // in-order run (state load, program restore) is a press: mutate() runs right here, on the
    // thread that wrote the switch (the MPC's UI thread for a touch or a Q-Link). The framework
    // allows set() from any thread (atomics); process() never writes parameters.
    void parameterChanged(int index, float plain) override
    {
        const int seq = writeRun_.load(std::memory_order_relaxed);
        if (index == 0) { writeRun_.store(1, std::memory_order_relaxed); return; }
        const bool inRun = index == seq;
        writeRun_.store(inRun ? seq + 1 : -1, std::memory_order_relaxed);
        if (index == kMutate)
        {
            const bool on = plain >= 0.5f;
            const bool was = lastMutBtn_.exchange(on, std::memory_order_relaxed);
            if (!inRun && on != was && !mutating_.exchange(true, std::memory_order_acquire))
            {
                mutate();
                mutating_.store(false, std::memory_order_release);
            }
            return;
        }
        if (!inRun || index != kQuality - 1) return;
        const int pr = currentProgram();
        if (pr < 0 || pr >= (int)colProg_.size()) return;
        writeRun_.store(-1, std::memory_order_relaxed);   // the Colour writes below are not a run
        for (int k = 0; k < kNumColour; ++k) set(kVowel + k, colProg_[(size_t)pr][(size_t)k]);
        // 1.11: resume the run, so the rest of a state load (Quality, Colour, Mutate) still counts
        // as in-order writes and its MUTATE value is never taken for a press.
        writeRun_.store(kQuality, std::memory_order_relaxed);
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        // 1.12 reserved parameters (former output meter): no value to show.
        if (index == kOutL || index == kOutR) { out = "-"; return true; }
        if (index == kHold)
        {
            const int n = heldCountSnap_.load(std::memory_order_relaxed);
            if (plain < 0.5f) out = "Off";
            else if (n > 0) { out = "Held "; out += (char)('0' + n); }
            else out = "Armed";
            return true;
        }
        // Button value texts show the recall status once there is something to show
        // (before that the default Off/On, so tools still see plain switches).
        if (index == kCapture || index == kRecall)
        {
            const int st = statusSnap_.load(std::memory_order_relaxed);
            if (st == 0) return false;
            out = index == kRecall ? "Ready" : (st == 1 ? "Exact" : "Approx");
            return true;
        }
        if (index == kReEvolve)
        {
            const uint32_t g = genSnap_.load(std::memory_order_relaxed);
            if (g == 0) return false;
            out = "Gen "; out += std::to_string(g % 1000u);
            return true;
        }
        if (index == kLfo1Rate || index == kLfo2Rate || index == kLfo3Rate || index == kLfo4Rate
            || index == kGravRate)
        {
            // Slow rates read better as a period: "0.25 Hz", "40 s", "6.5 min".
            const float sec = index == kGravRate ? plain : 1.0f / std::max(plain, 1.0e-4f);
            char b[16];
            if (index != kGravRate && plain >= 0.1f) std::snprintf(b, sizeof b, "%.2f Hz", plain);
            else if (sec < 60.0f) std::snprintf(b, sizeof b, "%.0f s", sec);
            else std::snprintf(b, sizeof b, "%.1f min", sec / 60.0f);
            out = b;
            return true;
        }
        if (index == kFlyNote)
        {
            static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            const int n = clamp((int)std::lround(plain), 0, 127);
            out = names[n % 12]; out += std::to_string(n / 12 - 2);   // MPC naming: note 36 = C1
            return true;
        }
        if (index == kVowel)
        {
            // "A", "E", ... at the vowels, "A-E 40" in between (40 % of the way to E).
            static const char v[5] = {'A', 'E', 'I', 'O', 'U'};
            const float p = clamp(plain * 0.04f, 0.0f, 4.0f);
            const int i = std::min(3, (int)p);
            const int pct = (int)std::lround((p - (float)i) * 100.0f);
            if (pct <= 2) out = std::string(1, v[i]);
            else if (pct >= 98) out = std::string(1, v[i + 1]);
            else { out = std::string(1, v[i]) + "-" + v[i + 1] + " " + std::to_string(pct); }
            return true;
        }
        if (index == kStarRange)
        {
            out = std::to_string((int)std::lround(plain)); out += " oct";
            return true;
        }
        if (index == kOsc1Oct || index == kOsc2Oct || index == kChordOct || index == kStarOct)
        {
            const int o = (int)std::lround(plain);
            out = o > 0 ? "+" : ""; out += std::to_string(o); out += " oct";
            return true;
        }
        return false;
    }

    // ----- audio --------------------------------------------------------------
    void process(mpc::ProcessContext& ctx) override
    {
        readParams(&ctx);
        handleHoldControls(ctx);
        handleEvoControls();

        blockClock_ = clock_;
        int pos = 0;
        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            if (ev.sampleOffset > pos) { render(ctx, pos, ev.sampleOffset); pos = ev.sampleOffset; }
            handleMidi(ev);
        }
        render(ctx, pos, ctx.numFrames);

        float* L = ctx.outputs[0];
        float* R = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        const int n = ctx.numFrames;

        // Bus EQ: Low Cut, Air. 1.12.2: coefficients (and the tape / reverb mix values below)
        // are recomputed only when their input changed (pure functions: same input, same bits).
        if (!busCache_ || !sameBits(lowCut_, hpHz_)) { hpHz_ = lowCut_; hp_.setCoeffs(BiquadCoeffs::highpass(sr_, lowCut_, 0.7071f)); }
        if (!busCache_ || !sameBits(airDb_, airDbSet_)) { airDbSet_ = airDb_; air_.setCoeffs(BiquadCoeffs::highShelf(sr_, 5000.0f, 0.7071f, airDb_)); }
        if (R != L) { hp_.processBlock(L, R, n); air_.processBlock(L, R, n); }

        // 1.10 Colour: formant filter + tuned resonator, before the tape. Skipped entirely while
        // both mixes are 0 (default): the legacy path is untouched.
        if (colour_.needsRun() && R != L)
            for (int i = 0; i < n; ++i)
            {
                const uint64_t c = blockClock_ + (uint64_t)i;
                const int ph = (int)(c % kChunk);
                if (ph == 0) colour_.tick(colRing_[(c / kFxTick) & (kRing - 1)], (c % kFxTick) == 0);
                colour_.process(L[i], R[i], ph);
            }

        const float satMix = clamp(drive_ * 3.0f, 0.0f, 1.0f);
        const float pre = 1.0f + 5.0f * drive_, bias = 0.15f * drive_;
        const float comp = 1.0f / (1.0f + 4.0f * drive_), biasOut = fastTanh(bias);
        if (!busCache_ || !sameBits(drive_, satDrive_))
        {
            satDrive_ = drive_;
            satL_.setCutoff(20000.0f - 12000.0f * drive_, sr_); satR_.setCutoff(20000.0f - 12000.0f * drive_, sr_);
        }
        if (!busCache_ || !sameBits(revMix_, revMixSet_))
        {
            revMixSet_ = revMix_;
            revDry_ = std::cos(revMix_ * kHalfPi); revWet_ = std::sin(revMix_ * kHalfPi);
        }
        busCache_ = true;
        const float revDry = revDry_, revWet = revWet_;
        // 1.9 Quality High: oversampled tape, crossfaded with the 1x stage (Normal / Eco skip it).
        const bool hiRun = hiT_ > 0.0f || hiCur_ > 0.0f;
        if (hiRun) tapeHi_.setCutoff(20000.0f - 12000.0f * drive_);

        for (int i = 0; i < n; ++i)
        {
            // FX parameters (incl. evolved ones) change only on the absolute 128-sample grid.
            const uint64_t c = blockClock_ + (uint64_t)i;
            if ((c % kFxTick) == 0)
            {
                revSend0_ = revSend1_;
                fxTick(fxRing_[(c / kFxTick) & (kRing - 1)]);   // sets revSend1_
            }

            float l = L[i], r = R[i];
            // Tape saturation (asymmetric tanh + gentle top roll-off).
            if (!hiRun)
            {
                if (satMix > 0.0f)
                {
                    const float sl = satL_.process((fastTanh(pre * l + bias) - biasOut) * comp);
                    const float sr = satR_.process((fastTanh(pre * r + bias) - biasOut) * comp);
                    l += satMix * (sl - l); r += satMix * (sr - r);
                }
            }
            else
            {
                float hl = l, hr = r;
                tapeHi_.process(hl, hr, pre, bias, biasOut, comp, satMix);
                if (hiCur_ < 1.0f)
                {
                    if (satMix > 0.0f)
                    {
                        const float sl = satL_.process((fastTanh(pre * l + bias) - biasOut) * comp);
                        const float sr = satR_.process((fastTanh(pre * r + bias) - biasOut) * comp);
                        l += satMix * (sl - l); r += satMix * (sr - r);
                    }
                    l += hiCur_ * (hl - l); r += hiCur_ * (hr - r);
                }
                else { l = hl; r = hr; }
                if (hiCur_ < hiT_) hiCur_ = std::min(hiT_, hiCur_ + hiStep_);
                else if (hiCur_ > hiT_) hiCur_ = std::max(hiT_, hiCur_ - hiStep_);
            }
            ens_.process(l, r, ensMix_, ensDepthCur_);
            delay_.process(l, r, dlyMix_);
            float wl, wr;
            // Reverb send modulation (mod matrix, Gravity, Flyby): gain into the reverb, ramped
            // sample by sample between FX ticks; the reverb itself smooths it into a swell.
            if (revSend0_ != 1.0f || revSend1_ != 1.0f)
            {
                const float t = (float)((c % kFxTick) + 1) * (1.0f / kFxTick);
                const float sg = revSend0_ + (revSend1_ - revSend0_) * t;
                reverb_.process(l * sg, r * sg, wl, wr);
            }
            else reverb_.process(l, r, wl, wr);
            l = l * revDry + wl * revWet;
            r = r * revDry + wr * revWet;

            // Output safety: DC blocker, master gain, limiter, soft clip.
            const float g = master_.process();
            l = sanitize(dcL_.process(l)) * g;
            r = sanitize(dcR_.process(r)) * g;
            limiter_.process(l, r);
            L[i] = softClip(l);
            if (R != L) R[i] = softClip(r);
        }
        if (hiRun && hiCur_ == 0.0f && hiT_ == 0.0f) tapeHi_.reset();   // left High: start clean next time
        publishEvo();
    }

private:
    static constexpr int kMaxVoices = 8;
    static constexpr int kMaxUni = 7;
    static constexpr int kEcoUni = 3;          // 1.9 Quality Eco: unison cap
    enum Quality { kQEco = 0, kQNormal, kQHigh };
    static constexpr int kMaxHeld = 4;
    static constexpr int kChunk = 32;          // control-rate interval in samples (absolute grid)
    static constexpr int kFxTick = 128;        // unison layout + FX update interval (absolute grid)
    static constexpr int kRing = 32;           // FX ticks remembered within a block (4096 samples)
    static constexpr int kLanes = 8;
    static constexpr int kPubMod = 16;         // publish words 16..25 live ModState, 26..35 captured
    static constexpr int kPubStar = 36;        // words 36..37 live star clock, 38..39 captured
    static constexpr int kPubWords = 40;
    static constexpr size_t kModBytes = 40;    // one ModState in the extra state
    static constexpr int kModGain = Move::kNumDest;   // extra destination: Flyby level swell
    static constexpr int kModN = Move::kNumDest + 1;
    static constexpr uint32_t kBaseSeed = EvoLanes::kBaseSeed;
    static constexpr float kVoiceGain = 0.22f;
    static constexpr float kStarGain = 0.3f;   // star level at Star Level 100 %
    static constexpr int kSlots = 6;           // chord-tone slots per voice (4 sounding + 2 fading)
    static constexpr double kHarmSeg = 2.0;    // harmony step length in evolution segments

    // Evolution state: everything needed to replay the trajectory exactly.
    struct EvoState
    {
        uint32_t varSeed = kBaseSeed;   // seed of the re-evolved path (== base until RE-EVOLVE)
        uint32_t gen = 0;               // number of RE-EVOLVE presses
        double t = 0.0;                 // evolution clock in segments
        float filtPh = 0.0f, wowPh = 0.0f, flPh = 0.0f;   // filter LFO, wow, flutter phases
    };
    // Evolved FX values, stored per 128-sample tick so the FX loop sees them at the right sample.
    // rev / fb: mod matrix offsets of the reverb send and delay feedback (0 = none).
    struct FxMod { float ens = 0.5f, bloom = 0.5f, shim = 0.15f, rev = 0.0f, fb = 0.0f; };
    // Constellation step clock (steps): everything needed to replay the stars.
    struct StarState { double pos = 0.0; };
    // Phase 5 modulator phases (cycles): everything needed to replay the LFOs and Gravity.
    struct ModState { double lfo[Move::kLfos] = {0, 0, 0, 0}; double grav = 0.0; };

    // One chord tone of a voice: a stereo pair of oscillators that crossfades in and out.
    struct Slot
    {
        MorphOsc oL, oR;
        int off = 0;                     // semitones from the played note
        float c = 0.0f, cT = 0.0f;       // pitch offset in cents (glides on tuning changes)
        float g = 0.0f, gT = 0.0f;       // gain and its target (0 = fading out / free)
        float a0 = 0.0f, a1 = 0.0f;      // output gain at the start / end of the current chunk
        float expC = 0.0f, expV = 1.0f;  // 1.12.2: last exp2(c / 1200) and its input (exp2(0) = 1)
    };

    struct Voice
    {
        MorphOsc o1[kMaxUni], o2[kMaxUni];
        Slot slots[kSlots];
        float tune = 0.0f, tuneT = 0.0f; // tuning offset of the played note in cents
        float subPh = 0.0f, subInc = 0.0f;
        VoiceLP fl, fr;                  // 1.12.2: SVF low-pass with shared coefficients
        ADSR env;
        float envAtk = -1.0f, envRel = -1.0f;   // 1.12.2: last env.set() arguments (-1 = none)
        int note = -1;
        float vel = 1.0f, baseHz = 440.0f;
        bool gate = false;       // key (or capture) still down
        bool held = false;       // owned by the Hold system
        bool fadeRel = false;    // released by the Hold system: use Hold Fade
        uint32_t order = 0;
        float drift[2] = {0, 0}, driftT[2] = {0, 0};
        int driftCnt[2] = {0, 0};
        Xorshift32 rng;
    };

    // ---- helpers -------------------------------------------------------------
    void prog(const char* name, std::initializer_list<std::pair<int, float>> ov)
    {
        // 1.9: programs stop before Quality, so selecting a program never changes the Quality of
        // the instance (the framework sets only the values a program has). 1.10: the Colour
        // parameters come after Quality; their program values live in colProg_ and
        // parameterChanged() applies them at the end of the program's writes (every program has
        // them: default = Colour off).
        std::vector<float> v((size_t)kQuality);
        for (int i = 0; i < kQuality; ++i) v[(size_t)i] = param(i).def;
        std::array<float, kNumColour> col;
        for (int k = 0; k < kNumColour; ++k) col[(size_t)k] = param(kVowel + k).def;
        // 1.7 Express, same in every factory program (a program may override them):
        // press harder = brighter and wetter; wheel up = more shimmer and width.
        v[(size_t)kPrsAmt1] = 35.0f;   // -> Cutoff
        v[(size_t)kPrsAmt2] = 25.0f;   // -> Rev Send
        v[(size_t)kWhlAmt1] = 50.0f;   // -> Shimmer
        v[(size_t)kWhlAmt2] = 30.0f;   // -> Width
        for (const auto& p : ov)
        {
            if (p.first < kQuality) v[(size_t)p.first] = p.second;
            else if (p.first >= kVowel && p.first < kVowel + kNumColour) col[(size_t)(p.first - kVowel)] = p.second;
        }
        addProgram(name, v);
        colProg_.push_back(col);
    }

    // ---- 1.11 MUTATE -------------------------------------------------------------------
    // One press moves a musical subset of the sound towards a random point inside "safe" ranges.
    // Mutate Amt = how far: each continuous parameter goes Amt of the way (in normalised units)
    // from its current value to a random target in its safe range; a discrete one (wave, octave,
    // chord, mod routing) changes with probability ~Amt to a value from its safe set. Amt 0 = no
    // change. Kept: Master, HOLD / Hold Mode / Fade, envelopes, Unison / Voices / Quality (CPU),
    // evolution, moods, movement switches, stars, Express routes, Rev Mode, Osc1 pitch and, unless
    // Mutate Harm is on, Root / Scale / Tuning / Voicing / Chord Oct (and only open chords).
    // Deterministic: every random number is a hash of (press counter, parameter, salt); the
    // counter is saved in the project (extra state v12), so after a reload the same presses give
    // the same parameters. Jumps glide like a program change (30 ms control glide, evolution
    // glide offset, chord slot crossfades), so nothing clicks.
    static uint32_t mutHash(uint32_t x)
    {
        x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
        return x;
    }
    float mutRnd(uint32_t press, int what, int salt) const
    {
        const uint32_t h = mutHash(press * 0x9E3779B9u ^ mutHash((uint32_t)what * 0x85EBCA6Bu + (uint32_t)salt * 0xC2B2AE35u + 0x6A09E667u));
        return (float)(h >> 8) * (1.0f / 16777216.0f);   // [0, 1)
    }
    // Continuous: Amt of the way to a random target in [lo, hi] (plain units, any mapping).
    void mutF(uint32_t n, float a, int i, float lo, float hi)
    {
        const float nlo = param(i).toNormalised(lo), nhi = param(i).toNormalised(hi);
        const float target = nlo + mutRnd(n, i, 1) * (nhi - nlo);
        const float cur = getNormalised(i);
        setNormalised(i, cur + a * (target - cur));
    }
    // Discrete: with probability a * p, one value of the safe set.
    void mutC(uint32_t n, float a, float p, int i, std::initializer_list<int> set_)
    {
        if (mutRnd(n, i, 2) >= a * p) return;
        const int k = std::min((int)set_.size() - 1, (int)(mutRnd(n, i, 3) * (float)set_.size()));
        set(i, (float)*(set_.begin() + k));
    }
    // Relative output peak of an oscillator shape position (wave + morph, 0..4; measured on Init
    // through the filter: sine +0.8, triangle -0.8, saw 0, square +3.5 dB), as a gain.
    static float shapeGain(float p)
    {
        static const float t[9] = {0.8f, 0.1f, -0.8f, -0.6f, 0.0f, 2.3f, 3.5f, 2.1f, 0.8f};
        const float x = clamp(p, 0.0f, 4.0f) * 2.0f;
        const int i = std::min(7, (int)x);
        return dbToGain(t[i] + (x - (float)i) * (t[i + 1] - t[i]));
    }
    void mutate()
    {
        const uint32_t n = mutCount_.load(std::memory_order_relaxed) + 1;
        mutCount_.store(n, std::memory_order_relaxed);
        const float a = clamp(get(kMutAmt) * 0.01f, 0.0f, 1.0f);
        const bool harm = getBool(kMutHarm);
        if (a > 0.0f)
        {
            // Oscillators (Osc1 pitch kept: the drone stays in its register). The level is mutated
            // as an "effective" level (level x shape gain), so a new wave keeps the loudness in range.
            const float e1 = get(kOsc1Level) * shapeGain((float)getInt(kOsc1Wave) + get(kOsc1Morph) * 0.01f);
            const float e2 = get(kOsc2Level) * shapeGain((float)getInt(kOsc2Wave) + get(kOsc2Morph) * 0.01f);
            mutC(n, a, 0.5f, kOsc1Wave, {0, 1, 2, 3});
            mutC(n, a, 0.5f, kOsc2Wave, {0, 1, 2, 3});
            mutF(n, a, kOsc1Morph, 0.0f, 100.0f);
            mutF(n, a, kOsc2Morph, 0.0f, 100.0f);
            const float t1 = 50.0f + 20.0f * mutRnd(n, kOsc1Level, 1), t2 = 20.0f + 25.0f * mutRnd(n, kOsc2Level, 1);
            set(kOsc1Level, clamp((e1 + a * (t1 - e1)) / shapeGain((float)getInt(kOsc1Wave) + get(kOsc1Morph) * 0.01f), 20.0f, 100.0f));
            set(kOsc2Level, clamp((e2 + a * (t2 - e2)) / shapeGain((float)getInt(kOsc2Wave) + get(kOsc2Morph) * 0.01f), 0.0f, 100.0f));
            mutC(n, a, 0.5f, kOsc2Oct, {-1, 0, 1});
            mutC(n, a, 0.5f, kOsc2Semi, {0, 7, -5, 12});
            // Osc2 Fine: +-3..8 ct, never ~0 (an osc2 locked in phase with another note would give a
            // static, random peak level instead of a gentle beat).
            mutF(n, a, kOsc2Fine, mutRnd(n, kOsc2Fine, 4) < 0.5f ? -8.0f : 3.0f, mutRnd(n, kOsc2Fine, 4) < 0.5f ? -3.0f : 8.0f);
            mutF(n, a, kDetune, 4.0f, 20.0f);
            mutF(n, a, kSpread, 50.0f, 95.0f);
            mutF(n, a, kSubLevel, 0.0f, 25.0f);
            mutF(n, a, kNoiseLevel, 0.0f, 14.0f);
            mutF(n, a, kNoiseTone, 1000.0f, 6000.0f);
            mutF(n, a, kAir, 20.0f, 60.0f);
            // Filter.
            mutF(n, a, kCutoff, 900.0f, 4500.0f);
            mutF(n, a, kReso, 0.0f, 30.0f);
            mutF(n, a, kLfoRate, 0.02f, 0.3f);
            mutF(n, a, kLfoDepth, 10.0f, 45.0f);
            // FX amounts (Rev Mode kept: CPU).
            mutF(n, a, kDrive, 5.0f, 25.0f);
            mutF(n, a, kEnsMix, 20.0f, 50.0f);
            mutF(n, a, kEnsDepth, 30.0f, 70.0f);
            mutF(n, a, kDlyFb, 25.0f, 50.0f);
            mutF(n, a, kDlyTone, 2000.0f, 6000.0f);
            mutF(n, a, kDlyMix, 10.0f, 22.0f);
            mutF(n, a, kRevSize, 60.0f, 85.0f);
            mutF(n, a, kRevDamp, 20.0f, 70.0f);
            mutF(n, a, kBloom, 35.0f, 65.0f);
            mutF(n, a, kShimmer, 5.0f, 30.0f);
            mutF(n, a, kRevMix, 40.0f, 50.0f);
            // Drone Voices: open chords only, unless Mutate Harm (then any chord + the harmony).
            if (harm) mutC(n, a, 0.5f, kDroneVox, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
            else mutC(n, a, 0.5f, kDroneVox, {0, 1, 2, 3, 4, 5, 6});
            mutF(n, a, kChordLvl, 20.0f, 30.0f);
            if (harm)
            {
                mutC(n, a, 0.5f, kRoot, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11});
                mutC(n, a, 0.5f, kScale, {0, 1, 2, 3, 4, 5});
                mutC(n, a, 0.3f, kTuning, {0, 1});          // Cosmic moves the tonic: never
                mutC(n, a, 0.5f, kVoicing, {0, 1, 2});
                mutC(n, a, 0.3f, kChordOct, {-1, 0, 1});
                mutF(n, a, kHarmDrift, 0.0f, 35.0f);
            }
            // LFO rates (and gentle shapes) of the mod matrix.
            for (int l = 0; l < Move::kLfos; ++l)
            {
                mutF(n, a, kLfo1Rate + 2 * l, 0.005f, 0.3f);
                mutC(n, a, 0.3f, kLfo1Shape + 2 * l, {0, 1, 5});
            }
            // Mod slots: active ones change depth (and maybe destination) or switch off; empty
            // ones may get a gentle route while fewer than 3 are active (stacked routes would
            // swing the level too much). Only level-neutral destinations (Detune, Cutoff,
            // Layer, Shimmer): never Pitch, Reso, Pan, Width, Rev Send or Dly Fdbk.
            int routed = 0;
            for (int m = 0; m < Move::kSlots; ++m)
                if (getInt(kM1Src + 3 * m) != 0 && getInt(kM1Dst + 3 * m) != Move::kOff) ++routed;
            for (int m = 0; m < Move::kSlots; ++m)
            {
                const int src = kM1Src + 3 * m, dst = src + 1, amt = src + 2;
                const bool active = getInt(src) != 0 && getInt(dst) != Move::kOff;
                if (active)
                {
                    if (mutRnd(n, src, 4) < a * 0.25f) { set(amt, 0.0f); set(src, 0.0f); set(dst, 0.0f); --routed; continue; }
                    if (getInt(dst) == Move::kPitch) continue;   // a program's vibrato stays as it is
                    mutC(n, a, 0.4f, dst, {Move::kDetune, Move::kCutoff, Move::kLayer, Move::kShimmer});
                    mutF(n, a, amt, -25.0f, 25.0f);
                }
                else if (routed < 3 && mutRnd(n, src, 5) < a * 0.3f)
                {
                    const int s = 1 + std::min(6, (int)(mutRnd(n, src, 6) * 7.0f));
                    static const int dsts[4] = {Move::kDetune, Move::kCutoff, Move::kLayer, Move::kShimmer};
                    const int d = dsts[std::min(3, (int)(mutRnd(n, dst, 6) * 4.0f))];
                    const float r = mutRnd(n, amt, 6);
                    const float depth = (10.0f + 15.0f * r) * (mutRnd(n, amt, 7) < 0.5f ? -1.0f : 1.0f);
                    set(amt, 0.0f);            // route first at depth 0, then the depth: no jump
                    set(src, (float)s); set(dst, (float)d);
                    set(amt, depth * a);
                    ++routed;
                }
            }
            // Colour.
            mutF(n, a, kVowel, 0.0f, 100.0f);
            mutF(n, a, kVowelMove, 0.0f, 60.0f);
            mutF(n, a, kFmtShift, -3.0f, 3.0f);
            mutF(n, a, kFmtMix, 0.0f, 35.0f);
            mutF(n, a, kResoMix, 0.0f, 20.0f);
            mutF(n, a, kResoDecay, 1.0f, 6.0f);
            mutF(n, a, kResoBright, 20.0f, 80.0f);
        }
        requestDisplayUpdate();   // documented: the host re-reads names / values (once per press)
    }

    // Per-block parameter read (ctx may be null in reset()). Evolved targets are computed at
    // the control ticks from the bases read here.
    void readParams(const mpc::ProcessContext* ctx)
    {
        voiceLimit_ = clamp(getInt(kVoices), 2, kMaxVoices);
        unison_ = clamp(getInt(kUnison), 1, kMaxUni);
        // 1.9 Quality: Eco caps the unison (the extra oscillators fade out through the unison
        // gain glide) and runs the Classic reverb (Lush crossfades out); High oversamples the tape.
        quality_ = clamp(getInt(kQuality), 0, 2);
        if (quality_ == kQEco && unison_ > kEcoUni) unison_ = kEcoUni;
        hiT_ = quality_ == kQHigh ? 1.0f : 0.0f;
        // 1.10 Colour (stage skipped while both mixes are 0).
        colour_.fmMixT = clamp(get(kFmtMix) * 0.01f, 0.0f, 1.0f);
        colour_.vowelT = clamp(get(kVowel) * 0.04f, 0.0f, 4.0f);
        colour_.shiftT = clamp(get(kFmtShift), -12.0f, 12.0f);
        colour_.rsMixT = clamp(get(kResoMix) * 0.01f, 0.0f, 1.0f);
        colour_.decayS = clamp(get(kResoDecay), 0.2f, 12.0f);
        colour_.bright = clamp(get(kResoBright) * 0.01f, 0.0f, 1.0f);
        colour_.eco = quality_ == kQEco;
        vowelMove_ = clamp(get(kVowelMove) * 0.01f, 0.0f, 1.0f);
        wave1_ = (float)getInt(kOsc1Wave); morph1_ = get(kOsc1Morph) * 0.01f;
        wave2_ = (float)getInt(kOsc2Wave); morph2_ = get(kOsc2Morph) * 0.01f;
        cents1Base_ = getInt(kOsc1Oct) * 1200.0f + getInt(kOsc1Semi) * 100.0f + get(kOsc1Fine);
        cents2Base_ = getInt(kOsc2Oct) * 1200.0f + getInt(kOsc2Semi) * 100.0f + get(kOsc2Fine);
        subT_ = get(kSubLevel) * 0.01f * 0.8f;
        noiseBase_ = get(kNoiseLevel) * 0.01f * 0.5f;
        noiseTone_ = clamp(get(kNoiseTone), 200.0f, 8000.0f);
        cutLogBase_ = std::log2(clamp(get(kCutoff), 40.0f, 18000.0f));
        reso_ = clamp(get(kReso) * 0.01f, 0.0f, 0.9f);
        lfoDepth_ = get(kLfoDepth) * 0.01f * 1.5f;   // octaves
        lfoInc_ = clamp(get(kLfoRate), 0.01f, 2.0f) * (float)kChunk / sr_;
        drift_ = get(kDrift) * 0.01f;
        wow_ = get(kWow) * 0.01f;
        ampAtk_ = get(kAttack); ampRel_ = get(kRelease); holdFade_ = get(kHoldFade);
        lowCut_ = clamp(get(kLowCut), 20.0f, 200.0f);
        airDb_ = get(kAir) * 0.01f * 8.0f;
        drive_ = get(kDrive) * 0.01f;
        ensMix_ = get(kEnsMix) * 0.01f; ensDepthBase_ = get(kEnsDepth) * 0.01f;
        dlyMix_ = get(kDlyMix) * 0.01f;
        revMix_ = clamp(get(kRevMix) * 0.01f, 0.0f, 1.0f);
        master_.setTarget(dbToGain(get(kMaster)));
        det_ = get(kDetune); spr_ = get(kSpread) * 0.01f;
        pan1_ = get(kOsc1Pan) * 0.01f; pan2_ = get(kOsc2Pan) * 0.01f;
        lvl1_ = get(kOsc1Level) * 0.01f; lvl2_ = get(kOsc2Level) * 0.01f;

        // Delay time: synced to the MPC tempo (120 BPM if none) or free.
        double bpm = 120.0;
        if (ctx && ctx->transport.tempoValid && ctx->transport.bpm > 1.0) bpm = ctx->transport.bpm;
        dlyTarget_ = getBool(kDlySync) ? beatsToSamples(divisionBeats(getInt(kDlyDiv)), bpm, sr_)
                                       : get(kDlyTime) * 0.001f * sr_;
        dlyFb_ = get(kDlyFb) * 0.01f; dlyTone_ = get(kDlyTone);
        freezeT_ = getBool(kFreeze) ? 1.0f : 0.0f;
        revSize_ = get(kRevSize) * 0.01f; revPre_ = get(kRevPre); revDamp_ = get(kRevDamp) * 0.01f;
        bloomBase_ = get(kBloom) * 0.01f; shimBase_ = get(kShimmer) * 0.01f;
        revLush_ = getInt(kRevMode) == 1 && quality_ != kQEco; shimInt_ = getInt(kShimInt);

        // Evolution macros.
        const float segLen = 120.0f * std::pow(60.0f, -clamp(get(kEvoSpeed) * 0.01f, 0.0f, 1.0f));   // s
        evoStep_ = (double)kChunk / ((double)segLen * (double)sr_);
        depth_ = clamp(get(kEvoDepth) * 0.01f, 0.0f, 1.0f);
        lanes_.randomness = clamp(get(kRandomness) * 0.01f, 0.0f, 1.0f);
        stab_ = clamp(get(kStability) * 0.01f, 0.0f, 1.0f);
        movement_ = clamp(get(kMovement) * 0.01f, 0.0f, 1.0f);
        lanes_.setVariation(clamp(get(kVariation) * 0.01f, 0.0f, 1.0f));
        evoFreeze_ = getBool(kEvoFreeze);

        // Harmony & tuning.
        chordIdx_ = clamp(getInt(kDroneVox), 0, Harmony::kNumChords - 1);
        voicing_ = clamp(getInt(kVoicing), 0, 2);
        chordOct_ = clamp(getInt(kChordOct), -1, 1);
        chordLvlT_ = clamp(get(kChordLvl) * 0.01f, 0.0f, 1.0f);
        root_ = clamp(getInt(kRoot), 0, 11);
        scaleMask_ = Harmony::scaleMask(getInt(kScale));
        harmDrift_ = clamp(get(kHarmDrift) * 0.01f, 0.0f, 1.0f);
        tuning_ = clamp(getInt(kTuning), 0, 2);
        if (tuning_ == 2) Harmony::planet(getInt(kPlanet), centerPc_, centerCents_);
        else { centerPc_ = root_; centerCents_ = 0.0f; }

        applyMacros(ctx ? ctx->numFrames : 0);

        // Movement: LFO rates/shapes, matrix slots, Gravity, Flyby settings.
        for (int i = 0; i < Move::kLfos; ++i)
        {
            const float hz = clamp(get(kLfo1Shape + 2 * i + 1), 0.002f, 5.0f);
            modShape_[i] = clamp(getInt(kLfo1Shape + 2 * i), 0, 5);
            modInc_[i] = (double)hz * (double)kChunk / (double)sr_;
            modEdge_[i] = hz * 0.05f;   // ~50 ms soft edges
        }
        for (int s = 0; s < Move::kSlots; ++s)
        {
            slotSrc_[s] = clamp(getInt(kM1Src + 3 * s), 0, Move::kSources - 1);
            slotDst_[s] = clamp(getInt(kM1Src + 3 * s + 1), 0, Move::kNumDest - 1);
            slotAmt_[s] = clamp(get(kM1Src + 3 * s + 2) * 0.01f, -1.0f, 1.0f);
        }
        gravity_ = clamp(get(kGravity) * 0.01f, 0.0f, 1.0f);
        gravInc_ = (double)kChunk / ((double)clamp(get(kGravRate), 5.0f, 300.0f) * (double)sr_);
        flySrc_ = clamp(getInt(kFlySrc), 0, 2);
        flyNote_ = clamp(getInt(kFlyNote), 0, 127);

        // Express (1.7): routes and smoothing of pad pressure / mod wheel.
        for (int r = 0; r < 4; ++r)
        {
            exDst_[r] = clamp(getInt(kPrsDst1 + 2 * r), 0, Move::kNumDest - 1);
            exAmt_[r] = clamp(get(kPrsDst1 + 2 * r + 1) * 0.01f, -1.0f, 1.0f);
        }
        exCoef_ = 1.0f - std::exp(-(float)kChunk / (clamp(get(kPrsGlide), 10.0f, 3000.0f) * 0.001f * sr_));
        prsCurve_ = clamp(getInt(kPrsCurve), 0, 2);

        // Constellation.
        starOn_ = getBool(kStarOn);
        starLvlT_ = clamp(get(kStarLvl) * 0.01f, 0.0f, 1.0f) * kStarGain;
        starDens_ = clamp(get(kStarDens) * 0.01f, 0.0f, 1.0f);
        starLen_ = clamp(get(kStarLen), 0.2f, 12.0f);
        starSync_ = getInt(kStarSync) == 1;
        starBeats_ = (double)divisionBeats(clamp(getInt(kStarDiv), 0, 16));
        starSec_ = starSync_ ? starBeats_ * 60.0 / bpm : (double)clamp(get(kStarRate), 0.25f, 30.0f);
        starChord_ = getInt(kStarMode) == 1;
        starRange_ = clamp(getInt(kStarRange), 1, 4);
        starOct_ = clamp(getInt(kStarOct), -2, 2);
        starTone_ = clamp(get(kStarTone) * 0.01f, 0.0f, 1.0f);
        starWidth_ = clamp(get(kStarWidth) * 0.01f, 0.0f, 1.0f);

        // Orbit: evolution clock from the song position while the transport plays.
        static const int kBars[8] = {4, 8, 12, 16, 24, 32, 48, 64};
        orbitBars_ = kBars[clamp(getInt(kOrbitLen), 0, 7)];
        orbitK_ = (int)std::lround((double)orbitBars_ * 2.0 / (double)segLen);   // 2 s = one 4/4 bar at 120 BPM
        if (orbitK_ < 2) orbitK_ = 2;
        bool orbit = false;
        if (ctx)
        {
            const mpc::Transport& tr = ctx->transport;
            orbit = getBool(kOrbit) && tr.valid && tr.playing && tr.ppqValid;
            starSong_ = tr.valid && tr.playing && tr.ppqValid;
            blockPpq_ = tr.ppqPos;
            ppqPerSample_ = bpm / 60.0 / (double)sr_;
            const int num = tr.timeSigNumerator > 0 ? tr.timeSigNumerator : 4;
            const int den = tr.timeSigDenominator > 0 ? tr.timeSigDenominator : 4;
            beatsPerBar_ = (double)num * 4.0 / (double)den;
        }
        if (orbit != orbitActive_) forceGlide_ = true;
        orbitActive_ = orbit;

        for (auto& v : voices_) setEnv(v, v.fadeRel ? holdFade_ : ampRel_);
    }

    // Mood macros on top of the values readParams() just read. The macros glide (~60 ms, per
    // block; snapped in reset()). Each one is skipped at its neutral value, so a program that
    // leaves them at default renders bit-identically to Phase 3.
    void applyMacros(int frames)
    {
        const float t[4] = {get(kDrone) * 0.01f, get(kSpace) * 0.01f, get(kDream) * 0.01f, get(kMemory) * 0.01f};
        const float k = frames > 0 ? 1.0f - std::exp(-(float)frames / (0.06f * sr_)) : 1.0f;
        for (int i = 0; i < 4; ++i)
        {
            const float tt = clamp(t[i], 0.0f, 1.0f);
            macro_[i] += k * (tt - macro_[i]);
            if (std::fabs(tt - macro_[i]) < 1.0e-4f) macro_[i] = tt;
        }
        const float dn = (macro_[0] - 0.5f) * 2.0f, sp = (macro_[1] - 0.5f) * 2.0f;
        const float dr = macro_[2], me = macro_[3];
        if (dn != 0.0f)   // DRONE: body and length
        {
            subT_ = clamp(subT_ * (1.0f + 0.8f * dn), 0.0f, 0.8f);
            chordLvlT_ = clamp(chordLvlT_ * (1.0f + 0.5f * dn), 0.0f, 1.0f);
            noiseBase_ *= 1.0f + 0.5f * dn;
            holdFade_ = clamp(holdFade_ * std::exp2(dn), 100.0f, 30000.0f);
            ampRel_ = clamp(ampRel_ * std::exp2(0.5f * dn), 10.0f, 30000.0f);
            lowCut_ = clamp(lowCut_ * std::exp2(-0.6f * dn), 20.0f, 200.0f);
        }
        if (sp != 0.0f)   // SPACE: reverb / delay amount and size, width
        {
            revMix_ = clamp(revMix_ + 0.3f * sp, 0.0f, 1.0f);
            revSize_ = clamp(revSize_ + 0.3f * sp, 0.0f, 1.0f);
            revPre_ = clamp(revPre_ * (1.0f + 0.6f * sp), 0.0f, 250.0f);
            dlyMix_ = clamp(dlyMix_ * (1.0f + sp), 0.0f, 1.0f);
            spr_ = clamp(spr_ + 0.15f * sp, 0.0f, 1.0f);
        }
        if (dr != 0.0f)   // DREAM: wide, floating, open
        {
            spr_ = clamp(spr_ + 0.35f * dr, 0.0f, 1.0f);
            det_ = clamp(det_ * (1.0f + 0.6f * dr), 0.0f, 50.0f);
            wow_ += 0.12f * dr;
            ensMix_ = clamp(ensMix_ + 0.35f * dr, 0.0f, 1.0f);
            ensDepthBase_ = clamp(ensDepthBase_ + 0.25f * dr, 0.0f, 1.0f);
            revSize_ = clamp(revSize_ + 0.25f * dr, 0.0f, 1.0f);
            revPre_ = clamp(revPre_ + 40.0f * dr, 0.0f, 250.0f);
            bloomBase_ = clamp(bloomBase_ + 0.35f * dr, 0.0f, 1.0f);
            airDb_ += 2.5f * dr;
            cutLogBase_ += 0.3f * dr;
        }
        if (me != 0.0f)   // MEMORY: dark, warm, worn
        {
            cutLogBase_ -= 1.4f * me;
            drive_ = clamp(drive_ + 0.45f * me, 0.0f, 1.0f);
            wow_ += 0.3f * me;
            drift_ += 0.25f * me;
            revDamp_ = clamp(revDamp_ + 0.45f * me, 0.0f, 1.0f);
            shimBase_ *= 1.0f - 0.6f * me;
            airDb_ -= 4.0f * me;
            dlyTone_ = clamp(dlyTone_ * (1.0f - 0.5f * me), 500.0f, 12000.0f);
        }
        wow_ = clamp(wow_, 0.0f, 1.3f);
        drift_ = clamp(drift_, 0.0f, 1.3f);
        cutLogBase_ = clamp(cutLogBase_, 5.3f, 14.2f);
        dust_ = me;
    }

    // Unison layout: detune ratios and pan/level gains per slot (on the 128-sample grid).
    void layoutUnison()
    {
        const float dep = depth_, harm = depth_ * (1.0f - stab_), mov = depth_ * movement_;
        const float det = det_ * std::exp2(lane_[4] * harm) * modDetMul_;
        const float spr = clamp(spr_ + lane_[6] * 0.5f * mov, 0.0f, 1.0f);
        const float bal = lane_[3] * 0.35f * dep;
        // Layer (mod matrix): equal-power crossfade osc1 <-> osc2 on top of the evolved balance.
        const float lay = clamp(modCur_[Move::kLayer], -1.0f, 1.0f);
        const float l1 = lvl1_ * (1.0f + bal) * std::sqrt(1.0f - lay), l2 = lvl2_ * (1.0f - bal) * std::sqrt(1.0f + lay);
        const float norm = 1.0f / std::sqrt((float)unison_);
        // 1.12.2: the 14 detune ratios only when the detune or the unison count changed.
        const bool newRatios = !uniValid_ || !sameBits(det, uniDet_) || unison_ != uniN_;
        uniValid_ = true; uniDet_ = det; uniN_ = unison_;
        for (int k = 0; k < kMaxUni; ++k)
        {
            const float d = unison_ == 1 ? 0.0f : -1.0f + 2.0f * (float)k / (float)(unison_ - 1);
            if (newRatios)
            {
                uniR1_[k] = std::exp2(d * det / 1200.0f);
                uniR2_[k] = std::exp2(-d * det * 0.83f / 1200.0f);
            }
            const bool on = k < unison_;
            float gl, gr;
            equalPowerPan(clamp(pan1_ + d * spr, -1.0f, 1.0f), gl, gr);
            g1LT_[k] = on ? gl * l1 * norm : 0.0f; g1RT_[k] = on ? gr * l1 * norm : 0.0f;
            equalPowerPan(clamp(pan2_ - d * spr, -1.0f, 1.0f), gl, gr);
            g2LT_[k] = on ? gl * l2 * norm : 0.0f; g2RT_[k] = on ? gr * l2 * norm : 0.0f;
        }
        fxMod_.ens = clamp(ensDepthBase_ + lane_[7] * 0.35f * mov, 0.0f, 1.0f);
        fxMod_.bloom = clamp(bloomBase_ * (1.0f + 0.5f * lane_[7] * mov), 0.0f, 1.0f);
        fxMod_.shim = clamp(shimBase_ * (1.0f + 0.5f * lane_[6] * mov) + modCur_[Move::kShimmer] * 0.6f, 0.0f, 1.0f);
        fxMod_.rev = modCur_[Move::kRevSend];
        fxMod_.fb = modCur_[Move::kDlyFb] * 0.5f;
    }

    // FX parameters, on the absolute 128-sample grid.
    void fxTick(const FxMod& m)
    {
        freeze_ += (freezeT_ - freeze_) * freezeCoef_;
        if (std::fabs(freezeT_ - freeze_) < 1.0e-4f) freeze_ = freezeT_;
        // Feedback glides only while the matrix modulates it (else bit-exact with 1.4.0).
        delay_.set(dlyTarget_, dlyFb_ + m.fb, dlyTone_, m.fb != 0.0f || lastFbMod_ != 0.0f);   // clamped 0..0.95
        lastFbMod_ = m.fb;
        reverb_.setLush(revLush_, shimInt_);
        reverb_.set(revSize_, revPre_, revDamp_, m.bloom, m.shim, freeze_);
        ensDepthCur_ = m.ens;
        revSend1_ = clamp(1.0f + m.rev, 0.0f, 2.5f);
    }

    // ---- evolution engine (lane math in NebulaEvolve.h) ---------------------------
    // Edge-triggered CAPTURE / RECALL / RE-EVOLVE (every press acts) and the recall status.
    void handleEvoControls()
    {
        const bool c = getBool(kCapture), r = getBool(kRecall), e = getBool(kReEvolve);
        if (c != lastCapBtn_) { lastCapBtn_ = c; captureReq_ = true; }
        if (r != lastRecBtn_) { lastRecBtn_ = r; recallReq_ = true; }
        if (e != lastReEvoBtn_) { lastReEvoBtn_ = e; reEvolveReq_ = true; }
        const bool f = getBool(kFlyBtn);
        if (f != lastFlyBtn_) { lastFlyBtn_ = f; if (flySrc_ != 1) flyReq_ = true; }
        curHash_ = soundHash();
        const int status = !capValid_ ? 0 : (curHash_ == capHash_ ? 1 : 2);
        statusSnap_.store(status, std::memory_order_relaxed);
    }

    // Hash of everything that shapes the sound (parameters except performance switches,
    // plus the held notes): equal hash at recall time = fully reproducible.
    uint32_t soundHash() const
    {
        uint32_t h = 2166136261u;
        for (int i = 0; i < kNumParams; ++i)
        {
            if (i == kHold || i == kReleaseBtn || i == kHoldMode || i == kEvoFreeze
                || i == kCapture || i == kRecall || i == kReEvolve
                || i == kFlyBtn || i == kFlySrc || i == kFlyNote) continue;
            // 1.7 Express routes act only on live pressure / wheel (never captured): performance.
            if (i >= kPrsDst1 && i <= kPrsCurve) continue;
            // 1.11 Mutate controls do not shape the sound (their results are ordinary parameters).
            if (i >= kMutate) continue;
            // 1.8 Rev Mode / Shim Interval: count only when not at default (old captures stay Exact).
            if (i >= kRevMode && get(i) == param(i).def) continue;
            // Phase 3 parameters count only when used, so captures made before them stay Exact.
            if (i >= kDroneVox && i < kLfo1Shape && get(i) == param(i).def) continue;
            // Phase 5 parameters: "at default" with a tolerance, because a log parameter reset to
            // its default (old projects) does not round-trip bit-exactly through normalised.
            if (i >= kLfo1Shape && std::fabs(get(i) - param(i).def) <= 1.0e-4f * std::max(1.0f, std::fabs(param(i).def))) continue;
            const float v = getNormalised(i);
            uint32_t b; std::memcpy(&b, &v, 4);
            h = (h ^ b) * 16777619u;
        }
        int notes[kMaxHeld], c = 0;
        for (const auto& v : voices_)
            if (v.held && v.env.isActive() && c < kMaxHeld) notes[c++] = v.note;
        for (int i = 1; i < c; ++i)
            for (int j = i; j > 0 && notes[j - 1] > notes[j]; --j) std::swap(notes[j - 1], notes[j]);
        for (int i = 0; i < c; ++i) h = (h ^ (uint32_t)(notes[i] + 1)) * 16777619u;
        return h;
    }

    static float wowValue(float wow, float wowPh, float flPh)
    {
        return wow * (14.0f * fastSin01(wowPh) + 2.5f * fastSin01(flPh));
    }

    // One evolution step on the 32-sample grid. advance = false only in reset().
    void evolveTick(bool advance)
    {
        bool jump = forceGlide_;
        forceGlide_ = false;
        if (advance)
        {
            if (captureReq_)
            {
                captureReq_ = false;
                cap_ = evo_; capHash_ = curHash_; capValid_ = true;
                statusSnap_.store(1, std::memory_order_relaxed);
            }
            if (recallReq_)
            {
                recallReq_ = false;
                if (capValid_)
                {
                    // Phases jump to the captured ones; offsets keep the outputs continuous.
                    lfoOff_ += fastSin01(evo_.filtPh) - fastSin01(cap_.filtPh);
                    wowOff_ += wowValue(wow_, evo_.wowPh, evo_.flPh) - wowValue(wow_, cap_.wowPh, cap_.flPh);
                    evo_ = cap_;
                    jump = true;
                }
            }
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
                else evo_.t += evoStep_;
            }
            if (orbitActive_)
            {
                // Orbit: the filter LFO phase also follows the song position within the orbit.
                const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
                const double len = beatsPerBar_ * (double)orbitBars_;
                const double sec = (ppq - std::floor(ppq / len) * len) / (ppqPerSample_ * (double)sr_);
                const double cyc = sec * (double)lfoInc_ * (double)sr_ / (double)kChunk;
                const float ph = (float)(cyc - std::floor(cyc));
                float expect = evo_.filtPh + lfoInc_; if (expect >= 1.0f) expect -= 1.0f;
                float dph = std::fabs(ph - expect); if (dph > 0.5f) dph = 1.0f - dph;
                if (dph > 1.0e-3f) lfoOff_ += fastSin01(evo_.filtPh) - fastSin01(ph);   // locate / wrap: glide
                evo_.filtPh = ph < 1.0f ? ph : 0.0f;
            }
            else { evo_.filtPh += lfoInc_; if (evo_.filtPh >= 1.0f) evo_.filtPh -= 1.0f; }
            evo_.wowPh += 0.55f * (float)kChunk / sr_; if (evo_.wowPh >= 1.0f) evo_.wowPh -= 1.0f;
            evo_.flPh += 6.3f * (float)kChunk / sr_; if (evo_.flPh >= 1.0f) evo_.flPh -= 1.0f;
            lfoOff_ *= glideDecay_; if (std::fabs(lfoOff_) < 1.0e-6f) lfoOff_ = 0.0f;
            wowOff_ *= glideDecay_; if (std::fabs(wowOff_) < 1.0e-5f) wowOff_ = 0.0f;
        }
        const int K = orbitActive_ ? orbitK_ : 0;
        if (K != lastK_) { jump = true; lastK_ = K; }
        lanes_.varSeed = evo_.varSeed; lanes_.gen = evo_.gen;
        for (int l = 0; l < kLanes; ++l)
        {
            const float raw = lanes_.raw(l, evo_.t, K);
            if (!lanesInit_) prevRaw_[l] = raw;
            float g = glide_[l] * glideDecay_;
            const float d = raw - prevRaw_[l];
            // Natural motion is < 0.003 per tick; anything bigger is a jump: glide over it.
            if (jump || std::fabs(d) > 0.006f) g -= d;
            if (std::fabs(g) < 1.0e-6f) g = 0.0f;
            glide_[l] = g;
            prevRaw_[l] = raw;
            lane_[l] = clamp(raw + g, -1.0f, 1.0f);
        }
        lanesInit_ = true;

        // Targets that follow the lanes (smoothed again at chunk rate in controlTick).
        const float dep = depth_, harm = depth_ * (1.0f - stab_), mov = depth_ * movement_;
        cutLogT_ = clamp(cutLogBase_ + lane_[0] * 1.25f * dep, 4.9f, 14.2f);
        pos1T_ = wave1_ + clamp(morph1_ + lane_[1] * 0.6f * dep, 0.0f, 1.0f);
        pos2T_ = wave2_ + clamp(morph2_ + lane_[2] * 0.6f * dep, 0.0f, 1.0f);
        cents1T_ = cents1Base_;
        cents2T_ = cents2Base_ + lane_[5] * 9.0f * harm;
        noiseT_ = noiseBase_ * clamp(1.0f + 0.6f * lane_[7] * mov, 0.0f, 2.0f);
    }

    // Snapshot of the evolution state for saveExtraState() (seqlock: audio writes, UI reads).
    void publishEvo()
    {
        uint32_t w[kPubWords];
        packEvo(evo_, w);
        w[7] = capValid_ ? 1u : 0u;
        packEvo(cap_, w + 8);
        w[15] = capHash_;
        packMod(mod_, w + kPubMod);
        packMod(modCap_, w + kPubMod + 10);
        packF64(star_.pos, w + kPubStar);
        packF64(starCap_.pos, w + kPubStar + 2);
        const uint32_t s = pubSeq_.load(std::memory_order_relaxed);
        pubSeq_.store(s + 1, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        for (int i = 0; i < kPubWords; ++i) pub_[i].store(w[i], std::memory_order_relaxed);
        pubSeq_.store(s + 2, std::memory_order_release);
        genSnap_.store(evo_.gen, std::memory_order_relaxed);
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
    static void packEvo(const EvoState& e, uint32_t* w)
    {
        uint64_t t; std::memcpy(&t, &e.t, 8);
        w[0] = e.varSeed; w[1] = e.gen; w[2] = (uint32_t)t; w[3] = (uint32_t)(t >> 32);
        std::memcpy(&w[4], &e.filtPh, 4); std::memcpy(&w[5], &e.wowPh, 4); std::memcpy(&w[6], &e.flPh, 4);
    }
    static void packMod(const ModState& m, uint32_t* w)
    {
        for (int i = 0; i < 5; ++i)
        {
            const double d = i < Move::kLfos ? m.lfo[i] : m.grav;
            uint64_t b; std::memcpy(&b, &d, 8);
            w[2 * i] = (uint32_t)b; w[2 * i + 1] = (uint32_t)(b >> 32);
        }
    }
    static void packF64(double d, uint32_t* w)
    {
        uint64_t b; std::memcpy(&b, &d, 8);
        w[0] = (uint32_t)b; w[1] = (uint32_t)(b >> 32);
    }
    static double readF64(const uint8_t* p)
    {
        const uint64_t b = (uint64_t)get32(p) | ((uint64_t)get32(p + 4) << 32);
        double d; std::memcpy(&d, &b, 8);
        return (std::isfinite(d) && std::fabs(d) < 1.0e12) ? d : 0.0;
    }
    static void readMod(const uint8_t* p, ModState& m)
    {
        for (int i = 0; i < 5; ++i)
        {
            const uint64_t b = (uint64_t)get32(p + 8 * i) | ((uint64_t)get32(p + 8 * i + 4) << 32);
            double d; std::memcpy(&d, &b, 8);
            if (!std::isfinite(d) || d < 0.0 || d > 1.0e9) d = 0.0;
            (i < Move::kLfos ? m.lfo[i] : m.grav) = d;
        }
    }
    static void put32(std::vector<uint8_t>& out, uint32_t v)
    {
        for (int b = 0; b < 4; ++b) out.push_back((uint8_t)(v >> (8 * b)));
    }
    static uint32_t get32(const uint8_t* p)
    {
        return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    }
    static float getF(const uint8_t* p, float lo, float hi)
    {
        const uint32_t b = get32(p);
        float f; std::memcpy(&f, &b, 4);
        return std::isfinite(f) ? clamp(f, lo, hi) : lo;
    }
    static void readEvo(const uint8_t* p, EvoState& e)
    {
        e.varSeed = get32(p); e.gen = get32(p + 4);
        const uint64_t t = (uint64_t)get32(p + 8) | ((uint64_t)get32(p + 12) << 32);
        std::memcpy(&e.t, &t, 8);
        if (!std::isfinite(e.t) || e.t < 0.0 || e.t > 1.0e12) e.t = 0.0;
        e.filtPh = getF(p + 16, 0.0f, 0.999999f);
        e.wowPh = getF(p + 20, 0.0f, 0.999999f);
        e.flPh = getF(p + 24, 0.0f, 0.999999f);
        if (e.gen == 0) e.varSeed = kBaseSeed;
    }

    // Adopt a loaded state (audio thread, from reset()). v1/v2 projects predate evolution:
    // Evo Depth goes to 0 so they sound as they did.
    void adoptEvoState()
    {
        if (stagedHasEvo_)
        {
            evo_ = stagedEvo_;
            capValid_ = stagedCapValid_;
            if (capValid_) { cap_ = stagedCap_; capHash_ = stagedCapHash_; }
        }
        else
        {
            evo_ = EvoState();
            capValid_ = false;
            if (stagedLegacy_) set(kEvoDepth, 0.0f);
        }
        // Projects saved before Phase 3 (schema < 4) have no harmony parameters: make them neutral.
        if (stagedPreHarm_)
            for (int i = kDroneVox; i < kMutate; ++i) set(i, param(i).def);
        // Projects saved before Phase 4 (schema < 5): mood macros neutral.
        if (stagedPreMood_)
            for (int i = kDrone; i < kMutate; ++i) set(i, param(i).def);
        // Projects saved before Phase 5 (schema < 6): movement neutral, phases from zero.
        if (stagedPreMove_)
            for (int i = kLfo1Shape; i < kMutate; ++i) set(i, param(i).def);
        if (stagedHasMod_) { mod_ = stagedMod_; modCap_ = stagedModCap_; }
        else { mod_ = ModState(); modCap_ = ModState(); }
        // Projects saved before Phase 6 (schema < 7): Constellation off, clock from zero.
        if (stagedPreStar_)
            for (int i = kStarOn; i < kMutate; ++i) set(i, param(i).def);
        // Projects saved before 1.7 (schema < 8): Express routes neutral.
        if (stagedPreExpr_)
            for (int i = kPrsDst1; i < kMutate; ++i) set(i, param(i).def);
        // Projects saved before 1.8 (schema < 9): Rev Mode Classic, Shim Interval +12.
        if (stagedPreRev_)
            for (int i = kRevMode; i < kMutate; ++i) set(i, param(i).def);
        // Projects saved before 1.9 (schema < 10): Quality Normal.
        if (stagedPreQual_)
            for (int i = kQuality; i < kMutate; ++i) set(i, param(i).def);
        // Projects saved before 1.10 (schema < 11): Colour off.
        if (stagedPreCol_)
            for (int i = kVowel; i < kMutate; ++i) set(i, param(i).def);
        // Projects saved before 1.11 (schema < 12): Mutate Amt / Harm at default. Never MUTATE itself
        // (writing the button is a press, see parameterChanged); its counter is reset in loadExtraState().
        if (stagedPreMut_) { set(kMutAmt, param(kMutAmt).def); set(kMutHarm, param(kMutHarm).def); }
        if (stagedHasStar_) { star_.pos = stagedStar_; starCap_.pos = stagedStarCap_; }
        else { star_ = StarState(); starCap_ = StarState(); }
        starLast_ = (int64_t)std::floor(star_.pos);   // the step being loaded has already played
        lastFlyBtn_ = getBool(kFlyBtn);
        forceGlide_ = true;
    }

    // ---- movement (shape math in NebulaMove.h) --------------------------------------------
    // Mod matrix, Gravity and Flyby on the 32-sample grid. advance = false only in reset(): the
    // destinations are computed from the current phases and the slews snap to them.
    // Runs before evolveTick(), which clears the CAPTURE / RECALL requests and forceGlide_.
    void modTick(bool advance)
    {
        bool jump = forceGlide_;                      // state load
        if (advance)
        {
            if (captureReq_) modCap_ = mod_;
            if (recallReq_ && (capValid_ || captureReq_)) { mod_ = modCap_; jump = true; }
            for (int i = 0; i < Move::kLfos; ++i)
            {
                mod_.lfo[i] += modInc_[i];
                if (mod_.lfo[i] >= 1.0e9) mod_.lfo[i] -= 1.0e9;
            }
            mod_.grav += gravInc_;
            if (mod_.grav >= 1.0e9) mod_.grav -= 1.0e9;
            flyTick();
        }

        float src[Move::kSources];
        src[0] = 0.0f;
        for (int i = 0; i < Move::kLfos; ++i) src[1 + i] = Move::lfo(i, modShape_[i], mod_.lfo[i], modEdge_[i]);
        Move::gravity(mod_.grav, src + 1 + Move::kLfos);
        float raw[kModN] = {};
        for (int s = 0; s < Move::kSlots; ++s)
            if (slotSrc_[s] != 0 && slotDst_[s] != 0 && slotAmt_[s] != 0.0f)
                raw[slotDst_[s]] += src[slotSrc_[s]] * slotAmt_[s];
        // Express (1.7): live pressure / wheel, smoothed (Press Glide). Unipolar 0..1 sources.
        if (advance)
        {
            prsCur_ += exCoef_ * (pressureTarget() - prsCur_);
            whlCur_ += exCoef_ * (wheelT_ - whlCur_);
            if (prsCur_ < 1.0e-6f) prsCur_ = 0.0f;
            if (whlCur_ < 1.0e-6f) whlCur_ = 0.0f;
        }
        for (int r = 0; r < 4; ++r)
        {
            const float v = r < 2 ? prsCur_ : whlCur_;
            if (exDst_[r] != 0 && exAmt_[r] != 0.0f && v != 0.0f) raw[exDst_[r]] += v * exAmt_[r];
        }
        if (gravity_ > 0.0f)
        {
            // Built-in Gravity routing: planet 1 -> cutoff + detune, 2 -> pan + width,
            // 3 (slowest) -> reverb send + shimmer.
            const float* g = src + 1 + Move::kLfos;
            raw[Move::kCutoff] += g[0] * 0.25f * gravity_;
            raw[Move::kDetune] += g[0] * 0.2f * gravity_;
            raw[Move::kPan] += g[1] * 0.35f * gravity_;
            raw[Move::kWidth] += g[1] * 0.25f * gravity_;
            raw[Move::kRevSend] += g[2] * 0.3f * gravity_;
            raw[Move::kShimmer] += g[2] * 0.3f * gravity_;
        }
        // Flyby (a cut pass glides out through flyOff_).
        raw[Move::kPitch] += (fly_.cents + flyOff_[0]) * (1.0f / 200.0f);
        raw[Move::kPan] += fly_.pan + flyOff_[1];
        raw[kModGain] += fly_.swell + flyOff_[2];
        raw[Move::kRevSend] += (fly_.rev + flyOff_[3]) * 2.0f;

        // Recall / state load: glide over the phase jump (~1.5 s); then a ~10 ms slew.
        for (int k = 1; k < kModN; ++k)
        {
            float o = modOff_[k] * glideDecay_;
            if (jump && modInit_) o += modPrev_[k] - raw[k];
            if (std::fabs(o) < 1.0e-6f) o = 0.0f;
            modOff_[k] = o;
            modPrev_[k] = raw[k];
            const float t = raw[k] + o;
            const float sl = k == Move::kCutoff ? modSlewCut_ : modSlew_;
            float c = advance ? modCur_[k] + sl * (t - modCur_[k]) : t;
            if (std::fabs(t - c) < 1.0e-6f) c = t;
            modCur_[k] = c;
        }
        modInit_ = true;

        modCents_ = clamp(modCur_[Move::kPitch] * 200.0f, -1200.0f, 1200.0f);
        modDetMul_ = modCur_[Move::kDetune] != 0.0f ? std::exp2(clamp(modCur_[Move::kDetune] * 1.5f, -3.0f, 3.0f)) : 1.0f;
        // Cutoff: also rate-limited (0.05 oct per 32 samples, 6 oct in ~0.1 s), because the voice
        // filters are retuned once per 32-sample chunk and big steps there would click.
        const float cutT = clamp(modCur_[Move::kCutoff] * 3.0f, -6.0f, 6.0f);
        modCut_ = advance ? clamp(cutT, modCut_ - 0.05f, modCut_ + 0.05f) : cutT;
        modReso_ = modCur_[Move::kReso] * 0.5f;
        busPan0_ = busPan1_; busWid0_ = busWid1_; busGain0_ = busGain1_;
        busPan1_ = clamp(modCur_[Move::kPan], -1.0f, 1.0f);
        busWid1_ = clamp(1.0f + modCur_[Move::kWidth], 0.0f, 2.0f);
        busGain1_ = clamp(1.0f + modCur_[kModGain], 0.1f, 2.0f);
        if (!advance) { busPan0_ = busPan1_; busWid0_ = busWid1_; busGain0_ = busGain1_; }
    }

    // Flyby pass: progress on the 32-sample grid; settings are taken at the trigger.
    void flyTick()
    {
        for (auto& o : flyOff_) { o *= flyDecay_; if (std::fabs(o) < 1.0e-6f) o = 0.0f; }
        if (flyReq_)
        {
            flyReq_ = false;
            if (flyOn_)
            {
                flyOff_[0] += fly_.cents; flyOff_[1] += fly_.pan;
                flyOff_[2] += fly_.swell; flyOff_[3] += fly_.rev;
            }
            const float sp = clamp(get(kFlySpeed) * 0.01f, 0.0f, 1.0f);
            const float di = clamp(get(kFlyDist) * 0.01f, 0.0f, 1.0f);
            const float dur = 30.0f * std::pow(0.1f, sp);           // 30 s .. 3 s
            flyInc_ = (float)kChunk / (dur * sr_);
            flyP_ = 0.0f;
            flyOn_ = true;
            flyD_ = 0.12f + 0.88f * di;
            flyDist01_ = di;
            flyBeta_ = 0.025f + 0.1f * sp;                         // up to ~2 semitones
            switch (clamp(getInt(kFlyDir), 0, 3))
            {
                case 0: flyDir_ = 1.0f; break;
                case 1: flyDir_ = -1.0f; break;
                case 2: flyDir_ = (flyCount_ & 1u) ? -1.0f : 1.0f; break;
                default: flyDir_ = (EvoLanes::mix32(flyCount_ * 0x9E3779B9u + 0x464C59u) & 1u) ? -1.0f : 1.0f; break;
            }
            ++flyCount_;
        }
        if (flyOn_)
        {
            flyP_ += flyInc_;
            if (flyP_ >= 1.0f) { flyOn_ = false; flyP_ = 0.0f; }
        }
        fly_ = flyOn_ ? Move::flyby(flyP_, flyD_, flyBeta_, flyDir_, flyDist01_) : Move::Fly();
    }

    // ---- Constellation (voice and step math in NebulaStars.h) ------------------------------
    // Step clock and star triggers on the 32-sample grid. Runs before evolveTick(), which
    // clears the CAPTURE / RECALL requests. Touches no audio and no shared state, so with
    // CONSTELL off and no star ringing the output is exactly that of Phase 5.
    void starTick()
    {
        if (captureReq_) starCap_ = star_;
        if (recallReq_ && (capValid_ || captureReq_))
        {
            star_ = starCap_;
            starLast_ = (int64_t)std::floor(star_.pos);   // the recalled step has already played
        }
        const double stepSmp = std::max(starSec_ * (double)sr_, (double)kChunk);
        const int src = (orbitActive_ || (starSync_ && starSong_)) && ppqPerSample_ > 0.0 ? (orbitActive_ ? 2 : 1) : 0;
        if (src != 0)
        {
            // From the song position: the same bar (or orbit position) plays the same stars.
            // The tiny offset keeps a step boundary that falls exactly on a 32-sample tick on
            // the same side whatever the host's block size (the position is summed per block).
            const double ppq = blockPpq_ + (double)(clock_ - blockClock_) * ppqPerSample_;
            if (src == 2)
            {
                const double len = beatsPerBar_ * (double)orbitBars_;
                const double in = ppq - std::floor(ppq / len) * len;
                star_.pos = (starSync_ ? in / starBeats_ : in / (ppqPerSample_ * stepSmp)) + 1.0e-7;
            }
            else star_.pos = ppq / starBeats_ + 1.0e-7;
        }
        else
        {
            star_.pos += (double)kChunk / stepSmp;
            if (star_.pos >= 1.0e11) star_.pos -= 1.0e11;
        }
        const int64_t k = (int64_t)std::floor(star_.pos);
        if (src != starSrc_)
        {
            // The clock now follows the song (play pressed, Orbit on): a step that has just
            // begun (play from a bar start) still plays; one already under way waits.
            if (src != 0)
            {
                const double chunkSteps = src == 2 && !starSync_ ? (double)kChunk / stepSmp
                                                                 : (double)kChunk * ppqPerSample_ / starBeats_;
                starLast_ = (star_.pos - (double)k) < 1.5 * chunkSteps ? k - 1 : k;
            }
            starSrc_ = src;
        }
        if (k != starLast_)
        {
            starLast_ = k;
            if (starOn_) starTrigger(k);
        }

        // Level: ~30 ms glide, then a linear ramp across the chunk in the render.
        starLvl_ += ctrlCoef_ * (starLvlT_ - starLvl_);
        if (std::fabs(starLvlT_ - starLvl_) < 1.0e-7f) starLvl_ = starLvlT_;
        starA0_ = starA1_; starA1_ = starLvl_;
        // Ringing stars follow the drone's common pitch movement (wow, bend, pitch mod, Doppler).
        bool any = false;
        float mul = 0.0f;
        for (auto& v : stars_)
        {
            if (!v.on) continue;
            if (!any) { mul = std::exp2((wowCents_ + bendCents_ + modCents_) / 1200.0f) / sr_; any = true; }
            v.inc = clamp(v.hz * mul, 0.0f, 0.12f);   // modulator runs at 3x: stays below Nyquist
        }
        starsActive_ = any;
    }

    // Step k: fire with probability Star Density; note, velocity and pan from (seed, k).
    void starTrigger(int64_t k)
    {
        float u[5];
        Stars::step(Stars::seed(evo_.varSeed), k, u);
        if (u[0] >= starDens_) return;
        // Stars shine only while the drone has a note on; they take its pitch classes.
        uint16_t mask = 0;
        bool drone = false;
        for (const auto& v : voices_)
            if (v.env.isActive() && (v.gate || v.held) && v.note >= 0)
            {
                drone = true;
                mask |= (uint16_t)(1u << Harmony::pc(v.note));
                for (const auto& sl : v.slots)
                    if (sl.gT > 0.0f) mask |= (uint16_t)(1u << Harmony::pc(v.note + sl.off));
            }
        if (!drone) return;
        if (!starChord_ && scaleMask_ != 0)
        {
            mask = 0;
            for (int p = 0; p < 12; ++p)
                if (Harmony::inScale(scaleMask_, root_, p)) mask |= (uint16_t)(1u << p);
        }
        const int base = 60 + root_ + 12 * starOct_;
        int cand[Stars::kMaxCand], nc = 0;
        for (int n = base; n <= base + 12 * starRange_ && nc < Stars::kMaxCand; ++n)
            if (n >= 12 && n <= 120 && ((mask >> Harmony::pc(n)) & 1u)) cand[nc++] = n;
        if (nc == 0) return;
        const int note = cand[std::min(nc - 1, (int)(0.5f * (u[1] + u[2]) * (float)nc))];   // favours the middle
        const float cents = tuning_ != 0 ? centerCents_ + Harmony::justDev(note - centerPc_) : 0.0f;

        // Four notes at most: a fifth steals the quietest (25 ms fade-out), never cuts it.
        int live = 0, quiet = -1;
        float qa = 1.0e9f;
        for (int i = 0; i < Stars::kPool; ++i)
        {
            const Stars::Voice& v = stars_[i];
            if (!v.on || v.dying) continue;
            ++live;
            const float a = v.amp + (v.atkLeft > 0 ? 1.0f : 0.0f);
            if (a < qa) { qa = a; quiet = i; }
        }
        if (live >= Stars::kLive && quiet >= 0)
        {
            Stars::Voice& q = stars_[quiet];
            q.dying = true;
            q.dec = starKill_;
            if (q.atkLeft > 0) q.atkLeft = 0;
        }
        int slot = -1;
        for (int i = 0; i < Stars::kPool; ++i) if (!stars_[i].on) { slot = i; break; }
        if (slot < 0) return;

        Stars::Voice& v = stars_[slot];
        v = Stars::Voice();
        v.on = true;
        v.hz = 440.0f * std::exp2(((float)(note - 69) * 100.0f + cents) / 1200.0f);
        const float vel = 0.55f + 0.45f * u[3];
        const float pan = (2.0f * u[4] - 1.0f) * starWidth_;
        v.gL = vel * std::sqrt(0.5f * (1.0f - pan));
        v.gR = vel * std::sqrt(0.5f * (1.0f + pan));
        const float atkMs = 30.0f - 25.0f * starTone_;             // soft (30 ms) .. struck (5 ms)
        v.atkLeft = std::max(1, (int)(atkMs * 0.001f * sr_));
        v.atkStep = 1.0f / (float)v.atkLeft;
        v.dec = std::exp(-6.9078f / (starLen_ * sr_));             // -60 dB after Star Length
        v.idx = (0.03f + 0.45f * starTone_) * (0.6f + 0.4f * vel); // brightness (cycles of PM)
        v.idxDec = std::exp(-2.3026f / (std::max(0.05f, 0.3f * starLen_) * sr_));   // -20 dB at 30 %
    }

    // Stars into the synth bus (before the movement stage and the FX). The level ramps by
    // absolute position in the chunk, so a split chunk renders the same samples.
    void renderStars(float* outL, float* outR, int from, int n, int phase)
    {
        const float d = (starA1_ - starA0_) / (float)kChunk;
        bool any = false;
        for (auto& v : stars_)
        {
            if (!v.on) continue;
            for (int i = 0; i < n; ++i)
            {
                const float s = Stars::tick(v) * (starA0_ + d * (float)(phase + 1 + i));
                outL[from + i] += s * v.gL;
                if (outR != outL) outR[from + i] += s * v.gR;
                if (!v.on) break;
            }
            any = any || v.on;
        }
        starsActive_ = any;
    }

    // ---- harmony (tables in NebulaHarmony.h) -------------------------------------------
    // Harmony step on the 128-sample grid: the step's random numbers come from the evolution
    // clock (seeded like the lanes), then every sounding voice updates its chord-tone slots.
    void harmonyTick()
    {
        const double tt = evo_.t / kHarmSeg;
        const int64_t j = (int64_t)std::floor(tt);
        auto u = [&](int lane) { return clamp(0.5f * (lanes_.seedRnd(lane, j) + 1.0f), 0.0f, 0.9999f); };
        hU_[0] = u(8); hU_[1] = u(9); hU_[2] = u(10);
        for (auto& v : voices_) if (v.env.isActive()) assignTones(v, false);
    }

    // 1.10 Colour: the sounding pitch classes (strongest first) and the vowel motion, on the
    // 128-sample grid. Pitch = note + oscillator offset + tuning (Just / Cosmic) + chord-tone
    // offsets + pitch bend / mod-matrix pitch; weights = envelope x velocity x level.
    void colourSnapshot(Colour::Tick& t)
    {
        t.vowelMod = vowelMove_ * 2.0f * lane_[4];
        float pc[24], w[24]; int m = 0;
        auto add = [&](float cents, float wt)
        {
            if (wt <= 1.0e-4f) return;
            const float p = cents - 1200.0f * std::floor(cents / 1200.0f);
            for (int i = 0; i < m; ++i)
            {
                float d = std::fabs(p - pc[i]); d = std::min(d, 1200.0f - d);
                if (d < 15.0f) { w[i] += wt; return; }
            }
            if (m < 24) { pc[m] = p; w[m] = wt; ++m; }
        };
        const float common = bendCents_ + modCents_;
        for (const auto& v : voices_)
        {
            if (!v.env.isActive() || v.note < 0) continue;
            const float vw = v.env.level() * v.vel;
            const float b = 100.0f * (float)v.note + v.tuneT + common;
            add(b + cents1Base_, vw * (0.25f + lvl1_));
            add(b + cents2Base_, vw * lvl2_);
            for (const auto& s : v.slots)
                if (s.gT > 0.0f) add(b + cents1Base_ + s.cT, vw * s.gT * chordLvlT_);
        }
        // Strongest first (stable: equal weights keep their order).
        int idx[24];
        for (int i = 0; i < m; ++i) idx[i] = i;
        for (int i = 1; i < m; ++i)
            for (int j = i; j > 0 && w[idx[j - 1]] < w[idx[j]]; --j) std::swap(idx[j - 1], idx[j]);
        t.n = std::min(m, Colour::kCombs);
        for (int i = 0; i < t.n; ++i) t.pc[i] = pc[idx[i]];
    }

    // Target tone set of a voice -> slots: common tones stay, new ones fade in, others fade out.
    void assignTones(Voice& v, bool snapNow)
    {
        int t[Harmony::kMaxTones + 1];
        const int n = Harmony::tones(v.note, chordIdx_, voicing_, chordOct_, scaleMask_, root_,
                                     harmDrift_, stab_, hU_[0], hU_[1], hU_[2], t);
        const float gain = n > 0 ? 1.0f / std::sqrt((float)n) : 0.0f;
        const bool just = tuning_ != 0;
        v.tuneT = just ? centerCents_ + Harmony::justDev(v.note - centerPc_) : 0.0f;
        bool keep[kSlots] = {};
        bool placed[Harmony::kMaxTones + 1] = {};
        for (int i = 0; i < n; ++i)
            for (int k = 0; k < kSlots; ++k)
            {
                Slot& s = v.slots[k];
                if (keep[k] || s.gT <= 0.0f || s.off != t[i]) continue;
                keep[k] = true; placed[i] = true;
                s.gT = gain;
                s.cT = 100.0f * (float)t[i] + (just ? Harmony::justDev(t[i]) : 0.0f);
                break;
            }
        for (int k = 0; k < kSlots; ++k) if (!keep[k]) v.slots[k].gT = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            if (placed[i]) continue;
            // Only a silent slot is taken (never cut a fading tone); otherwise the tone waits
            // for the next harmony tick.
            int best = -1;
            for (int k = 0; k < kSlots; ++k)
                if (!keep[k] && v.slots[k].g <= 0.0f) { best = k; break; }
            if (best < 0) break;
            Slot& s = v.slots[best];
            keep[best] = true;
            s.off = t[i];
            s.cT = s.c = 100.0f * (float)t[i] + (just ? Harmony::justDev(t[i]) : 0.0f);
            s.gT = gain;
            s.g = snapNow ? gain : 0.0f;
            s.a0 = s.a1 = s.g * chordLvl_ * 0.5f;
            const uint32_t h = EvoLanes::mix32((uint32_t)(v.note * 131 + t[i] + 64) ^ (orderCounter_ * 0x9E3779B9u));
            s.oL.setPhase((float)(h >> 8) * (1.0f / 16777216.0f));
            s.oR.setPhase((float)(EvoLanes::mix32(h) >> 8) * (1.0f / 16777216.0f));
        }
        if (snapNow) v.tune = v.tuneT;
    }

    void snapControls()
    {
        for (int k = 0; k < kMaxUni; ++k) { g1L_[k] = g1LT_[k]; g1R_[k] = g1RT_[k]; g2L_[k] = g2LT_[k]; g2R_[k] = g2RT_[k]; }
        pos1_ = pos1T_; pos2_ = pos2T_; cents1_ = cents1T_; cents2_ = cents2T_; chordLvl_ = chordLvlT_;
        sub_ = subT_; noise_ = noiseT_; cutLog_ = cutLogT_;
    }

    // ---- Hold system -----------------------------------------------------------
    void handleHoldControls(const mpc::ProcessContext& ctx)
    {
        const bool hold = getBool(kHold);
        const int mode = getInt(kHoldMode);
        const bool relBtn = getBool(kReleaseBtn);

        if (mode != lastMode_)
        {
            lastMode_ = mode;
            if (mode == kModeLayer) layerCapturing_ = heldCount() == 0;
        }
        if (hold && !lastHold_)
        {
            int marked = 0;
            for (auto& v : voices_)
                if (v.env.isActive() && v.gate && !v.held) { v.held = true; ++marked; }
            layerCapturing_ = (mode == kModeLayer) && marked == 0;
            enforceHeldMax();
        }
        else if (!hold && lastHold_)
        {
            for (auto& v : voices_)
                if (v.held) { if (v.gate) v.held = false; else releaseVoice(v, true); }
        }
        lastHold_ = hold;

        if (relBtn != lastRelBtn_)
        {
            lastRelBtn_ = relBtn;
            releaseHeld();
            if (mode == kModeLayer) layerCapturing_ = true;
        }

        const bool playing = ctx.transport.valid && ctx.transport.playing;
        if (lastPlaying_ && !playing) allNotesOff();
        lastPlaying_ = playing;
        publishHeld();
    }

    void handleMidi(const mpc::MidiEvent& ev)
    {
        if (ev.isNoteOn()) noteOn(ev.note() & 0x7F, ev.velocity());
        else if (ev.isNoteOff())
        {
            const int n = ev.note() & 0x7F;
            if (polyPress_[n] != 0.0f) { polyPress_[n] = 0.0f; updatePolyMax(); }   // pad up: no stuck pressure
            noteOff(n);
        }
        else if (ev.isAllNotesOff()) allNotesOff();
        else if (ev.isPitchBend()) bendCents_ = (float)ev.pitchBend() / 8192.0f * 200.0f;
        else
        {
            handleExpress(ev);
            return;
        }
        publishHeld();
    }

    // Express (1.7): channel aftertouch (0xD0), poly aftertouch (0xA0, the loudest pressed pad
    // wins) and CC 1 (mod wheel). Values only set targets; modTick smooths them.
    void handleExpress(const mpc::MidiEvent& ev)
    {
        if (ev.isAftertouch()) chanPress_ = (float)(ev.data[1] & 0x7F) * (1.0f / 127.0f);
        else if (ev.status() == 0xA0)
        {
            polyPress_[ev.data[1] & 0x7F] = (float)(ev.data[2] & 0x7F) * (1.0f / 127.0f);
            updatePolyMax();
        }
        else if (ev.isController() && ev.controller() == 1)
            wheelT_ = (float)(ev.controllerValue() & 0x7F) * (1.0f / 127.0f);
    }

    void updatePolyMax()
    {
        float m = 0.0f;
        for (float p : polyPress_) m = std::max(m, p);
        polyMax_ = m;
    }

    float pressureTarget() const
    {
        const float x = clamp(std::max(chanPress_, polyMax_), 0.0f, 1.0f);
        if (prsCurve_ == 0) return x * (2.0f - x);   // Soft: responds early
        if (prsCurve_ == 2) return x * x;            // Hard: needs a firm press
        return x;
    }

    void noteOn(int n, int vel)
    {
        if (flySrc_ != 0 && n == flyNote_) { flyReq_ = true; return; }   // Flyby trigger note
        if (!keyDown_[n]) { keyDown_[n] = true; ++keysDown_; }
        const bool hold = getBool(kHold);
        if (!hold) { startVoice(n, vel, false); return; }
        switch (getInt(kHoldMode))
        {
            case kModeNormal:
                startVoice(n, vel, true);
                break;
            case kModeLatch:
                if (keysDown_ == 1) releaseHeld();          // new chord replaces the held one
                startVoice(n, vel, true);
                break;
            case kModeDrone:
            {
                Voice* h = findVoice(n, true);
                if (h && h->held) releaseVoice(*h, true);    // play a held note again: remove it
                else startVoice(n, vel, true);
                break;
            }
            case kModeLayer:
            default:
                startVoice(n, vel, layerCapturing_);
                break;
        }
        enforceHeldMax();
    }

    void noteOff(int n)
    {
        if (flySrc_ != 0 && n == flyNote_ && !keyDown_[n]) return;   // Flyby trigger note
        if (keyDown_[n]) { keyDown_[n] = false; --keysDown_; }
        for (auto& v : voices_)
        {
            if (v.note != n || !v.gate || !v.env.isActive()) continue;
            if (v.held) v.gate = false;
            else releaseVoice(v, false);
        }
        if (layerCapturing_ && keysDown_ == 0 && heldCount() > 0) layerCapturing_ = false;
    }

    // Transport stop, All Notes Off / All Sound Off.
    void allNotesOff()
    {
        std::memset(keyDown_, 0, sizeof(keyDown_)); keysDown_ = 0;
        std::memset(polyPress_, 0, sizeof(polyPress_)); polyMax_ = 0.0f; chanPress_ = 0.0f;   // no stuck pressure
        const bool keepDrone = getBool(kHold) && getInt(kHoldMode) != kModeNormal;
        for (auto& v : voices_)
        {
            if (!v.env.isActive()) continue;
            if (v.held && keepDrone) { v.gate = false; continue; }
            if (v.gate || v.held) releaseVoice(v, v.held);
        }
        if (layerCapturing_ && heldCount() > 0) layerCapturing_ = false;
    }

    Voice* findVoice(int n, bool includeHeld)
    {
        for (auto& v : voices_)
            if (v.env.isActive() && v.note == n && (includeHeld || !v.held)) return &v;
        return nullptr;
    }

    int allocVoice(int n, bool held)
    {
        // Same note already sounding (and not part of a drone we must keep): reuse it.
        const bool layerDrone = getBool(kHold) && getInt(kHoldMode) == kModeLayer && !held;
        if (Voice* v = findVoice(n, !layerDrone)) return (int)(v - voices_);
        int active = 0, freeIdx = -1;
        for (int i = 0; i < kMaxVoices; ++i)
        {
            if (voices_[i].env.isActive()) ++active;
            else if (freeIdx < 0) freeIdx = i;
        }
        if (freeIdx >= 0 && active < voiceLimit_) return freeIdx;
        // Steal: oldest releasing, then oldest playing, then oldest held.
        int best = -1;
        for (int pass = 0; pass < 3 && best < 0; ++pass)
            for (int i = 0; i < kMaxVoices; ++i)
            {
                const Voice& v = voices_[i];
                if (!v.env.isActive()) continue;
                const bool ok = pass == 0 ? (!v.gate && !v.held) : (pass == 1 ? !v.held : true);
                if (ok && (best < 0 || v.order < voices_[best].order)) best = i;
            }
        return best >= 0 ? best : 0;
    }

    void startVoice(int n, int vel, bool held)
    {
        Voice& v = voices_[allocVoice(n, held)];
        const bool wasSounding = v.env.isActive();
        v.note = n;
        v.baseHz = midiToHz((float)n);
        v.vel = 0.55f + 0.45f * (float)clamp(vel, 1, 127) / 127.0f;
        v.gate = true;
        v.held = held;
        v.fadeRel = false;
        v.order = ++orderCounter_;
        if (!wasSounding)
        {
            v.rng.reseed(0x9E3779B9u ^ (uint32_t)(n * 7919 + orderCounter_ * 104729));
            for (int k = 0; k < kMaxUni; ++k) { v.o1[k].setPhase(v.rng.nextFloat()); v.o2[k].setPhase(v.rng.nextFloat()); }
            v.subPh = 0.0f;
            v.fl.reset(); v.fr.reset();
            for (int j = 0; j < 2; ++j) { v.drift[j] = v.driftT[j] = 0.0f; v.driftCnt[j] = 0; }
            for (auto& s : v.slots) { s.g = s.gT = s.a0 = s.a1 = 0.0f; }
            assignTones(v, true);    // chord tones start with the note (the amp envelope fades them in)
        }
        else assignTones(v, false);
        setEnv(v, ampRel_);
        v.env.noteOn();
        updateVoiceControl(v);
    }

    void releaseVoice(Voice& v, bool fade)
    {
        v.gate = false; v.held = false; v.fadeRel = fade;
        setEnv(v, fade ? holdFade_ : ampRel_);
        v.env.noteOff();
    }

    void releaseHeld()
    {
        for (auto& v : voices_) if (v.held && v.env.isActive()) releaseVoice(v, true);
    }

    int heldCount() const
    {
        int c = 0;
        for (const auto& v : voices_) if (v.held && v.env.isActive()) ++c;
        return c;
    }

    void enforceHeldMax()
    {
        while (heldCount() > kMaxHeld)
        {
            Voice* oldest = nullptr;
            for (auto& v : voices_)
                if (v.held && v.env.isActive() && (!oldest || v.order < oldest->order)) oldest = &v;
            if (!oldest) break;
            releaseVoice(*oldest, true);
        }
    }

    // Snapshot of the held notes for saveExtraState() and the HOLD value text.
    void publishHeld()
    {
        uint32_t notes = 0xFFFFFFFFu, vels = 0;
        int c = 0;
        for (const auto& v : voices_)
        {
            if (!(v.held && v.env.isActive()) || c >= kMaxHeld) continue;
            const int vel = clamp((int)std::lround((v.vel - 0.55f) / 0.45f * 127.0f), 1, 127);
            notes &= ~(0xFFu << (8 * c)); notes |= (uint32_t)v.note << (8 * c);
            vels |= (uint32_t)vel << (8 * c);
            ++c;
        }
        heldNotesSnap_.store(notes, std::memory_order_release);
        heldVelsSnap_.store(vels, std::memory_order_release);
        heldCountSnap_.store(c, std::memory_order_relaxed);
    }

    // ---- synthesis ---------------------------------------------------------------
    // 1.12.2: ADSR::set() (3 exp per call) only when its arguments change; set() is a pure
    // function of them (decay and sustain are fixed here), so skipping a repeat is exact.
    void setEnv(Voice& v, float rel)
    {
        if (sameBits(ampAtk_, v.envAtk) && sameBits(rel, v.envRel)) return;
        v.envAtk = ampAtk_; v.envRel = rel;
        v.env.set(ampAtk_, 500.0f, 1.0f, rel);
    }
    float voiceReso() const { return clamp(reso_ + modReso_, 0.0f, 0.9f); }

    // Per-voice control: pitch (drift, wow, bend), oscillator increments, filter.
    void updateVoiceControl(Voice& v, const VoiceLPCoeffs* lp = nullptr)
    {
        for (int j = 0; j < 2; ++j)
        {
            if (--v.driftCnt[j] <= 0)
            {
                v.driftT[j] = v.rng.nextBipolar();
                v.driftCnt[j] = (int)((1.0f + 3.0f * v.rng.nextFloat()) * sr_ / kChunk);   // new target every 1-4 s
            }
            v.drift[j] += driftCoef_ * (v.driftT[j] - v.drift[j]);
        }
        const float common = wowCents_ + bendCents_ + v.tune + modCents_;
        const float f1 = v.baseHz * std::exp2((cents1_ + common + v.drift[0] * drift_ * 18.0f) / 1200.0f);
        const float f2 = v.baseHz * std::exp2((cents2_ + common + v.drift[1] * drift_ * 18.0f) / 1200.0f);
        const float inv = 1.0f / sr_;
        for (int k = 0; k < nUni_; ++k)
        {
            v.o1[k].setInc(f1 * uniR1_[k] * inv);
            v.o2[k].setInc(f2 * uniR2_[k] * inv);
        }
        v.subInc = clamp(f1 * 0.5f * inv, 0.0f, 0.45f);
        for (auto& s : v.slots)
        {
            if (s.g <= 0.0f && s.gT <= 0.0f) continue;
            // exp2 only when the pitch offset moved (it is constant once a tone has glided in).
            if (!sameBits(s.c, s.expC)) { s.expC = s.c; s.expV = std::exp2(s.c / 1200.0f); }
            const float fs = f1 * s.expV * inv;
            s.oL.setInc(fs * chordDet_);
            s.oR.setInc(fs / chordDet_);
        }
        if (lp) { v.fl.set(*lp); v.fr.set(*lp); }   // control tick: computed once for all voices
        else
        {
            const VoiceLPCoeffs c = v.fl.coeffs(cutHz_, voiceReso());
            v.fl.set(c); v.fr.set(c);
        }
    }

    // Control tick on the absolute 32-sample grid: evolution, smoothing, filter LFO, wow,
    // noise filter, per-voice control. Every 4th tick also the unison layout and FX values.
    void controlTick()
    {
        modTick(true);
        starTick();
        evolveTick(true);
        if ((clock_ % kFxTick) == 0)
        {
            layoutUnison();
            harmonyTick();
            fxRing_[(clock_ / kFxTick) & (kRing - 1)] = fxMod_;
            colourSnapshot(colRing_[(clock_ / kFxTick) & (kRing - 1)]);
        }
        const float c = ctrlCoef_;
        int nu = 0;
        for (int k = 0; k < kMaxUni; ++k)
        {
            g1L_[k] += c * (g1LT_[k] - g1L_[k]); g1R_[k] += c * (g1RT_[k] - g1R_[k]);
            g2L_[k] += c * (g2LT_[k] - g2L_[k]); g2R_[k] += c * (g2RT_[k] - g2R_[k]);
            if (g1L_[k] + g1R_[k] + g2L_[k] + g2R_[k] > 1.0e-4f) nu = k + 1;
        }
        nUni_ = nu > unison_ ? nu : unison_;
        pos1_ += c * (pos1T_ - pos1_); pos2_ += c * (pos2T_ - pos2_);
        cents1_ += c * (cents1T_ - cents1_); cents2_ += c * (cents2T_ - cents2_);
        sub_ += c * (subT_ - sub_); noise_ += c * (noiseT_ - noise_);
        cutLog_ += c * (cutLogT_ - cutLog_);
        chordLvl_ += c * (chordLvlT_ - chordLvl_);
        {
            const float x = det_ * modDetMul_ * 0.3f / 1200.0f;
            if (!sameBits(x, chordDetX_)) { chordDetX_ = x; chordDet_ = std::exp2(x); }   // exp2(0) = 1 = initial
        }
        const float w = clamp(spr_, 0.0f, 1.0f);
        slotNear_ = std::sqrt(0.5f + 0.5f * w); slotFar_ = std::sqrt(0.5f - 0.5f * w);

        // Filter LFO (sine) and wow (slow) + flutter (fast); phases live in evo_ (captured).
        const float lfo = fastSin01(evo_.filtPh) + lfoOff_;
        cutHz_ = clamp(std::exp2(cutLog_ + lfo * lfoDepth_ + modCut_), 30.0f, 19000.0f);
        wowCents_ = wowValue(wow_, evo_.wowPh, evo_.flPh) + wowOff_;

        if (!sameBits(noiseTone_, noiseToneSet_))
        {
            noiseToneSet_ = noiseTone_;
            noiseFL_.set(noiseTone_, 0.35f); noiseFR_.set(noiseTone_ * 1.07f, 0.35f);
        }
        // Noise layer follows the voices that are sounding (level fixed per tick).
        float envSum = 0.0f;
        bool lpSet = false;
        VoiceLPCoeffs lp;
        for (auto& v : voices_)
            if (v.env.isActive())
            {
                if (!lpSet)
                {
                    const float reso = voiceReso();
                    if (!lpValid_ || !sameBits(cutHz_, lpCut_) || !sameBits(reso, lpRes_))
                    { lpValid_ = true; lpCut_ = cutHz_; lpRes_ = reso; lpC_ = v.fl.coeffs(cutHz_, reso); }
                    lp = lpC_; lpSet = true;
                }
                // Tuning glide and chord-tone crossfades (~1.5 s).
                v.tune += tuneCoef_ * (v.tuneT - v.tune);
                for (auto& s : v.slots)
                {
                    s.c += tuneCoef_ * (s.cT - s.c);
                    // Linear crossfade: a full-level tone takes ~1.5 s, then the slot is free.
                    if (s.g < s.gT) s.g = std::min(s.gT, s.g + fadeStep_);
                    else if (s.g > s.gT) s.g = std::max(s.gT, s.g - fadeStep_);
                    // The render ramps a0 -> a1 sample by sample (no gain steps at chunk edges).
                    s.a0 = s.a1;
                    s.a1 = s.g * chordLvl_ * 0.5f;
                }
                updateVoiceControl(v, &lp);
                envSum += v.env.level() * v.vel;
            }
        noiseAmt_ = noise_ * clamp(envSum, 0.0f, 1.5f) * kVoiceGain;
        dustAmt_ = dust_ * clamp(envSum, 0.0f, 1.0f) * kVoiceGain;   // Memory: hiss + crackle
    }

    void render(mpc::ProcessContext& ctx, int from, int to)
    {
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        while (from < to)
        {
            const int phase = (int)(clock_ % (uint64_t)kChunk);
            if (phase == 0) controlTick();
            int n = kChunk - phase;
            if (n > to - from) n = to - from;
            const int w1 = ((int)pos1_) & 3, w2 = ((int)pos2_) & 3;
            const float f1 = pos1_ - std::floor(pos1_), f2 = pos2_ - std::floor(pos2_);

            for (int vi = 0; vi < kMaxVoices; ++vi)
            {
                Voice& v = voices_[vi];
                if (!v.env.isActive()) continue;
                // Chord-tone slots sounding in this chunk (gains fixed per chunk, like unison).
                // Gains ramp linearly over the chunk by absolute position, so a split chunk
                // renders the same samples.
                Slot* act[kSlots]; float g0[kSlots], gd[kSlots]; int na = 0;
                for (auto& s : v.slots)
                    if (s.a0 > 0.0f || s.a1 > 0.0f)
                    {
                        const float d = (s.a1 - s.a0) / (float)kChunk;
                        act[na] = &s; g0[na] = s.a0; gd[na] = d; ++na;
                    }
                // 1.12.2: the chunk is rendered oscillator by oscillator into bl / br (same sums
                // in the same order per sample as the 1.12.1 sample-by-sample loop: unison 0..n,
                // then chord tones, then the sub), then the envelope and filter run per sample.
                // Phases of every oscillator of the voice first (unison osc 1 / osc 2, then the
                // chord-tone pairs), side by side; then the shapes, oscillator by oscillator.
                constexpr int kOscs = 2 * kMaxUni + 2 * kSlots;
                MorphOsc* oscs[kOscs]; int no = 0;
                for (int k = 0; k < nUni_; ++k) { oscs[no++] = &v.o1[k]; oscs[no++] = &v.o2[k]; }
                for (int k = 0; k < na; ++k) { oscs[no++] = &act[k]->oL; oscs[no++] = &act[k]->oR; }
                float ph[kOscs][kChunk];
                MorphOsc::advance(oscs, no, &ph[0][0], n);
                float bl[kChunk], br[kChunk], ya[kChunk], yb[kChunk];
                for (int i = 0; i < n; ++i) { bl[i] = 0.0f; br[i] = 0.0f; }
                for (int k = 0; k < nUni_; ++k)
                {
                    v.o1[k].renderFrom(w1, f1, ph[2 * k], ya, n);
                    v.o2[k].renderFrom(w2, f2, ph[2 * k + 1], yb, n);
                    const float gl1 = g1L_[k], gl2 = g2L_[k], gr1 = g1R_[k], gr2 = g2R_[k];
                    for (int i = 0; i < n; ++i)
                    {
                        const float a = ya[i], b = yb[i];
                        bl[i] += a * gl1 + b * gl2;
                        br[i] += a * gr1 + b * gr2;
                    }
                }
                const float sn = slotNear_, sf = slotFar_;
                for (int k = 0; k < na; ++k)
                {
                    act[k]->oL.renderFrom(w1, f1, ph[2 * nUni_ + 2 * k], ya, n);
                    act[k]->oR.renderFrom(w1, f1, ph[2 * nUni_ + 2 * k + 1], yb, n);
                    const float gk0 = g0[k], gkd = gd[k];
                    for (int i = 0; i < n; ++i)
                    {
                        const float gs = gk0 + gkd * (float)(phase + 1 + i);   // same value however the chunk is split
                        const float a = ya[i] * gs, b = yb[i] * gs;
                        bl[i] += a * sn + b * sf;
                        br[i] += a * sf + b * sn;
                    }
                }
                {
                    float sp[kChunk];
                    for (int i = 0; i < n; ++i) { sp[i] = v.subPh; v.subPh += v.subInc; if (v.subPh >= 1.0f) v.subPh -= 1.0f; }
                    const float sb = sub_;
                    for (int i = 0; i < n; ++i)
                    {
                        const float s = sin01(sp[i]) * sb;
                        bl[i] += s; br[i] += s;
                    }
                }
                for (int i = 0; i < n; ++i)
                {
                    const float g = v.env.process() * v.vel * kVoiceGain;
                    outL[from + i] += v.fl.process(bl[i]) * g;
                    if (outR != outL) outR[from + i] += v.fr.process(br[i]) * g;
                }
                if (!v.env.isActive()) { v.held = false; v.gate = false; v.note = -1; }
            }

            if (starsActive_) renderStars(outL, outR, from, n, phase);

            const float nAmt = noiseAmt_;
            if (nAmt > 1.0e-6f)
                for (int i = 0; i < n; ++i)
                {
                    outL[from + i] += noiseFL_.process(noiseL_.process(), 1) * nAmt;
                    if (outR != outL) outR[from + i] += noiseFR_.process(noiseR_.process(), 1) * nAmt;
                }

            // Memory dust: high-passed tape hiss + sparse crackle (~7 ticks/s), very quiet.
            const float dAmt = dustAmt_;
            if (dAmt > 1.0e-6f)
                for (int i = 0; i < n; ++i)
                {
                    const float wl = dustRng_.nextBipolar(), wr = dustRng_.nextBipolar();
                    dustLpL_ += 0.45f * (wl - dustLpL_); dustLpR_ += 0.45f * (wr - dustLpR_);
                    if (dustRng_.next() < kCrackleThr)
                    {
                        const float a = 0.25f + 0.75f * dustRng_.nextFloat(), p = dustRng_.nextFloat();
                        const float sgn = (dustRng_.next() & 1u) ? 1.0f : -1.0f;
                        crL_ += sgn * a * (1.0f - 0.6f * p); crR_ += sgn * a * (0.4f + 0.6f * p);
                    }
                    outL[from + i] += ((wl - dustLpL_) * 0.03f + crL_ * 0.45f) * dAmt;
                    if (outR != outL) outR[from + i] += ((wr - dustLpR_) * 0.03f + crR_ * 0.45f) * dAmt;
                    crL_ *= 0.55f; crR_ *= 0.55f;
                }

            // Movement bus stage: pan, width (M/S) and the Flyby level swell, ramped per sample
            // by absolute position in the chunk. Skipped entirely when neutral.
            if (busPan0_ != 0.0f || busPan1_ != 0.0f || busWid0_ != 1.0f || busWid1_ != 1.0f
                || busGain0_ != 1.0f || busGain1_ != 1.0f)
            {
                const float dp = (busPan1_ - busPan0_) / (float)kChunk, dw = (busWid1_ - busWid0_) / (float)kChunk;
                const float dg = (busGain1_ - busGain0_) / (float)kChunk;
                for (int i = 0; i < n; ++i)
                {
                    const float t = (float)(phase + 1 + i);
                    const float p = busPan0_ + dp * t, w = busWid0_ + dw * t, g = busGain0_ + dg * t;
                    if (outR == outL) { outL[from + i] *= g; continue; }
                    const float l = outL[from + i], r = outR[from + i];
                    const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * w;
                    outL[from + i] = (m + sd) * std::sqrt(1.0f - p) * g;
                    outR[from + i] = (m - sd) * std::sqrt(1.0f + p) * g;
                }
            }
            from += n;
            clock_ += (uint64_t)n;
        }
    }

    // ---- state -----------------------------------------------------------------
    float sr_ = 44100.0f;
    Voice voices_[kMaxVoices];
    uint32_t orderCounter_ = 0;
    bool keyDown_[128] = {};
    int keysDown_ = 0;
    bool lastHold_ = false, lastRelBtn_ = false, lastPlaying_ = false, layerCapturing_ = true;
    int lastMode_ = kModeDrone;
    bool hardResetPending_ = true;

    // Per-block values and control-rate state.
    int voiceLimit_ = 8, unison_ = 3, nUni_ = 3;
    float pos1T_ = 2, pos2T_ = 1, cents1T_ = 0, cents2T_ = 0, subT_ = 0, noiseT_ = 0, cutLogT_ = 11;
    float pos1_ = 2, pos2_ = 1, cents1_ = 0, cents2_ = 0, sub_ = 0, noise_ = 0, cutLog_ = 11, cutHz_ = 2000;
    float uniR1_[kMaxUni] = {}, uniR2_[kMaxUni] = {};
    float g1LT_[kMaxUni] = {}, g1RT_[kMaxUni] = {}, g2LT_[kMaxUni] = {}, g2RT_[kMaxUni] = {};
    float g1L_[kMaxUni] = {}, g1R_[kMaxUni] = {}, g2L_[kMaxUni] = {}, g2R_[kMaxUni] = {};
    float reso_ = 0.15f, lfoDepth_ = 0.0f, lfoInc_ = 0.0f, drift_ = 0.0f, wow_ = 0.0f, noiseTone_ = 2500.0f;
    float ampAtk_ = 2500.0f, ampRel_ = 6000.0f, holdFade_ = 8000.0f;
    float lowCut_ = 40.0f, airDb_ = 0.0f, drive_ = 0.0f, ensMix_ = 0.0f, ensDepthCur_ = 0.5f;
    float dlyMix_ = 0.0f, dlyTarget_ = 20000.0f, dlyFb_ = 0.4f, dlyTone_ = 3500.0f, revMix_ = 0.4f;
    float freeze_ = 0.0f, freezeT_ = 0.0f, freezeCoef_ = 0.01f;
    float revSize_ = 0.7f, revPre_ = 40.0f, revDamp_ = 0.4f;
    bool revLush_ = false; int shimInt_ = 0;   // 1.8 Rev Mode / Shim Interval
    float ctrlCoef_ = 0.05f, driftCoef_ = 0.001f;
    float wowCents_ = 0.0f, bendCents_ = 0.0f, noiseAmt_ = 0.0f;
    // Harmony & tuning.
    int chordIdx_ = 0, voicing_ = 0, chordOct_ = 0, root_ = 0, tuning_ = 0, centerPc_ = 0;
    uint16_t scaleMask_ = 0;
    float harmDrift_ = 0.0f, centerCents_ = 0.0f, chordLvl_ = 0.6f, chordLvlT_ = 0.6f;
    float chordDet_ = 1.0f, slotNear_ = 0.9f, slotFar_ = 0.4f, tuneCoef_ = 0.01f, fadeStep_ = 0.0005f;
    // 1.12.2 caches: the last input of a coefficient computation and its result (see where used).
    // prepare() invalidates the ones that depend on the sample rate.
    bool busCache_ = false, uniValid_ = false, lpValid_ = false;
    float hpHz_ = 0.0f, airDbSet_ = 0.0f, satDrive_ = 0.0f, revMixSet_ = 0.0f, revDry_ = 1.0f, revWet_ = 0.0f;
    float uniDet_ = 0.0f, chordDetX_ = 0.0f, noiseToneSet_ = -1.0f, lpCut_ = 0.0f, lpRes_ = 0.0f;
    int uniN_ = 0;
    VoiceLPCoeffs lpC_;
    float hU_[3] = {1.0f, 0.0f, 0.0f};
    // Mood macros (smoothed Drone, Space, Dream, Memory) and the Memory dust layer.
    float macro_[4] = {0.5f, 0.5f, 0.0f, 0.0f};
    float dust_ = 0.0f, dustAmt_ = 0.0f, dustLpL_ = 0.0f, dustLpR_ = 0.0f, crL_ = 0.0f, crR_ = 0.0f;
    Xorshift32 dustRng_{0x2545F491u};
    static constexpr uint32_t kCrackleThr = 682000u;   // 2^32 * 7 / 44100: ~7 crackles per second
    // Bases the evolution modulates.
    float wave1_ = 2, morph1_ = 0, wave2_ = 1, morph2_ = 0.4f, cents1Base_ = 0, cents2Base_ = 0;
    float cutLogBase_ = 11, noiseBase_ = 0, ensDepthBase_ = 0.5f, bloomBase_ = 0.5f, shimBase_ = 0.15f;
    float det_ = 12, spr_ = 0.7f, pan1_ = 0, pan2_ = 0, lvl1_ = 0.75f, lvl2_ = 0.5f;

    // Evolution engine.
    uint64_t clock_ = 0, blockClock_ = 0;      // absolute sample clock (grid for all control work)
    EvoState evo_, cap_;
    bool capValid_ = false;
    uint32_t capHash_ = 0, curHash_ = 0;
    double evoStep_ = 0.0, blockPpq_ = 0.0, ppqPerSample_ = 0.0, beatsPerBar_ = 4.0;
    float depth_ = 0, stab_ = 0.75f, movement_ = 0.4f;
    EvoLanes lanes_;
    bool evoFreeze_ = false, orbitActive_ = false, forceGlide_ = false, lanesInit_ = false;
    int orbitBars_ = 16, orbitK_ = 16, lastK_ = 0;
    float lane_[kLanes] = {}, prevRaw_[kLanes] = {}, glide_[kLanes] = {};
    float glideDecay_ = 0.999f, lfoOff_ = 0.0f, wowOff_ = 0.0f;
    bool lastCapBtn_ = false, lastRecBtn_ = false, lastReEvoBtn_ = false;
    bool captureReq_ = false, recallReq_ = false, reEvolveReq_ = false;
    FxMod fxMod_, fxRing_[kRing];

    // DSP.
    WhiteNoise noiseL_{0x1234567u}, noiseR_{0x7654321u};
    SVF noiseFL_, noiseFR_;
    StereoBiquad hp_, air_;
    OnePoleLP satL_, satR_;
    TapeHi tapeHi_;                                     // 1.9 Quality High (2x tape)
    Colour colour_;                                     // 1.10 Colour stage (formant + resonator)
    Colour::Tick colRing_[kRing];                       // pitch classes / vowel motion per FX tick
    float vowelMove_ = 0.0f;
    static constexpr int kNumColour = kResoBright + 1 - kVowel;   // 1.11: Mutate params are not program values
    std::vector<std::array<float, kNumColour>> colProg_;   // Colour values of each factory program
    std::atomic<int> writeRun_{-1};
    std::atomic<uint32_t> mutCount_{0};                    // 1.11: MUTATE presses (extra state v12)
    std::atomic<bool> lastMutBtn_{false}, mutating_{false};                        // in-order parameter writes seen (see parameterChanged)
    int quality_ = kQNormal;
    float hiCur_ = 0.0f, hiT_ = 0.0f, hiStep_ = 1.0f / 1323.0f;
    Ensemble ens_;
    StereoDelay delay_;
    ShimmerReverb reverb_;
    Limiter limiter_;
    Smoother master_;
    DCBlocker dcL_, dcR_;

    // Held-note snapshot (audio thread -> UI thread) and staged state (UI -> audio thread).
    std::atomic<uint32_t> heldNotesSnap_{0xFFFFFFFFu}, heldVelsSnap_{0};
    std::atomic<int> heldCountSnap_{0};
    std::atomic<uint32_t> stagedSeq_{0};
    std::atomic<bool> loadingState_{false};
    uint32_t adoptedSeq_ = 0;
    int stagedNotes_[kMaxHeld] = {}, stagedVels_[kMaxHeld] = {}, stagedCount_ = 0;
    // Evolution snapshot (seqlock) and status for the value texts; staged evolution state.
    std::atomic<uint32_t> pubSeq_{0};
    std::atomic<uint32_t> pub_[kPubWords] = {};
    std::atomic<int> statusSnap_{0};
    std::atomic<uint32_t> genSnap_{0};
    EvoState stagedEvo_, stagedCap_;
    uint32_t stagedCapHash_ = 0;
    bool stagedHasEvo_ = false, stagedCapValid_ = false, stagedLegacy_ = false, stagedPreHarm_ = false;
    bool stagedPreMood_ = false;

    // Movement (Phase 5): modulator phases, matrix settings, slewed destinations, Flyby.
    ModState mod_, modCap_, stagedMod_, stagedModCap_;
    bool stagedHasMod_ = false, stagedPreMove_ = false, modInit_ = false;
    int modShape_[Move::kLfos] = {}, slotSrc_[Move::kSlots] = {}, slotDst_[Move::kSlots] = {};
    double modInc_[Move::kLfos] = {}, gravInc_ = 0.0;
    float modEdge_[Move::kLfos] = {}, slotAmt_[Move::kSlots] = {}, gravity_ = 0.0f;
    float modCur_[kModN] = {}, modOff_[kModN] = {}, modPrev_[kModN] = {};
    float modSlew_ = 0.07f, modSlewCut_ = 0.03f, modCents_ = 0.0f, modDetMul_ = 1.0f, modCut_ = 0.0f, modReso_ = 0.0f;
    float busPan0_ = 0.0f, busPan1_ = 0.0f, busWid0_ = 1.0f, busWid1_ = 1.0f, busGain0_ = 1.0f, busGain1_ = 1.0f;
    float lastFbMod_ = 0.0f;
    float revSend0_ = 1.0f, revSend1_ = 1.0f;   // reverb send gain at the previous / current FX tick
    int flySrc_ = 0, flyNote_ = 36;
    uint32_t flyCount_ = 0;
    bool flyOn_ = false, flyReq_ = false, lastFlyBtn_ = false;
    float flyP_ = 0.0f, flyInc_ = 0.0f, flyD_ = 0.5f, flyDist01_ = 0.4f, flyBeta_ = 0.05f, flyDir_ = 1.0f;
    float flyDecay_ = 0.99f, flyOff_[4] = {};
    Move::Fly fly_;

    // Constellation (Phase 6): step clock (live, captured, staged), voices, settings.
    StarState star_, starCap_;
    double stagedStar_ = 0.0, stagedStarCap_ = 0.0;
    bool stagedHasStar_ = false, stagedPreStar_ = false;

    // Express (1.7): live pad pressure and mod wheel. Targets are set by MIDI, smoothed on the
    // 32-sample grid. Routes: 0-1 pressure, 2-3 wheel.
    bool stagedPreExpr_ = false;
    bool stagedPreRev_ = false;
    bool stagedPreQual_ = false;
    bool stagedPreCol_ = false, stagedPreMut_ = false;
    float polyPress_[128] = {};
    float chanPress_ = 0.0f, polyMax_ = 0.0f, wheelT_ = 0.0f, prsCur_ = 0.0f, whlCur_ = 0.0f;
    float exAmt_[4] = {}, exCoef_ = 0.25f;
    int exDst_[4] = {}, prsCurve_ = 1;
    Stars::Voice stars_[Stars::kPool];
    int64_t starLast_ = 0;
    int starSrc_ = 0;   // step clock source: 0 free, 1 song position, 2 Orbit
    bool starOn_ = false, starSync_ = true, starSong_ = false, starChord_ = false, starsActive_ = false;
    float starLvlT_ = 0.0f, starLvl_ = 0.0f, starA0_ = 0.0f, starA1_ = 0.0f;
    float starDens_ = 0.35f, starLen_ = 3.0f, starTone_ = 0.35f, starWidth_ = 0.6f, starKill_ = 0.99f;
    double starBeats_ = 2.0, starSec_ = 1.0;
    int starRange_ = 2, starOct_ = 0;
};

MPC_PLUGIN_ENTRY(Nebula)
