// Nebula - the parameters: their ids (in addParam() order) and their definitions.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// The one file to touch to add a parameter (plus its field in ParamSnapshot, NebulaTypes.h, and the line
// that fills it, fillSnapshot() below). Ids are permanent: append only, never reorder or remove.
//
// Included twice by Nebula.cpp: before class Nebula for the ids (NebulaParamIds, a base of the class), and
// after it with NEBULA_PARAM_DEFS defined for the definitions (out-of-line members of class Nebula).
#ifndef NEBULA_PARAMS_IDS
#define NEBULA_PARAMS_IDS

struct NebulaParamIds
{
    // One entry per parameter, in addParam() order. Never reorder; append only.
    enum Params
    {
        kMaster,      // 0: master volume (host nudges param 0 on every load: harmless)
        kOsc1Wave,    // osc 1 base shape
        kAttack,      // amp attack, up to 20 s
        kRelease,     // amp release, up to 30 s
        kCutoff,      // low-pass cutoff
        kReso,        // low-pass resonance
        // ---- oscillators, voice, effects ----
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
        // ---- evolution ----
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
        // ---- harmony and tuning ----
        kDroneVox,    // chord tones added to every note (Off, 5th, Oct, ... Quartal)
        kVoicing,     // Close / Open / Wide
        kChordOct,    // octave shift of the chord tones (-1..+1)
        kChordLvl,    // level of the chord tones
        kRoot,        // tonic for Scale and Just tuning
        kScale,       // Free / Minor / Dorian / Phrygian / Lydian / Min Pent
        kHarmDrift,   // probability of a chord change at each harmony step
        kTuning,      // Equal / Just / Cosmic
        kPlanet,      // planetary tonic for Cosmic tuning
        // ---- macros and moods ----
        kDrone,       // macro: body / density (50 % = as programmed)
        kSpace,       // macro: reverb + delay amount and size (50 % = as programmed)
        kDream,       // mood: open, wide, floating (0 = off)
        kMemory,      // mood: dark, warm, worn tape, faint hiss/crackle (0 = off)
        // ---- movement: LFOs, mod matrix, Gravity, Flyby ----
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
        // ---- Constellation ----
        kStarOn,      // CONSTELL: the star voice plays (off = no stars)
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
        // ---- Express (all depths 0 by default: nothing changes until routed) ----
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
        // ---- reverb mode (default Classic) ----
        kRevMode,     // Classic / Lush (modulated FDN + 4-head shimmer)
        kShimInt,     // Lush shimmer interval: +12 / +7 / +19 / -12 st (Classic: always +12)
        // ---- Quality (default Normal) ----
        kQuality,     // Eco (unison <= 3, Classic reverb) / Normal / High (2x oversampled tape)
        // ---- Colour (default: both mixes 0 = stage off) ----
        kVowel,       // formant vowel morph A - E - I - O - U
        kVowelMove,   // slow vowel motion driven by the evolution clock (0 = static)
        kFmtShift,    // formant shift +-12 st
        kFmtMix,      // formant filter dry / wet (0 = off)
        kResoMix,     // tuned resonator amount (0 = off)
        kResoDecay,   // resonator ring time (T60)
        kResoBright,  // resonator brightness (loop low-pass)
        // ---- MUTATE (performance controls: never in programs, never in the sound) ----
        kMutate,      // MUTATE: every press moves the sound to a new variation (see mutate())
        kMutAmt,      // distance of a mutation from the current sound (0 = nothing changes)
        kMutHarm,     // Mutate Harm: also Root / Scale / Tuning / chord (off = harmony kept)
        // ---- reserved (read-only, not automatable, never in programs or the sound) ----
        // Out L / Out R once fed an output meter; the MPC does not redraw a skin widget from a value
        // the plugin changes itself, so the meter went. Kept (ids are permanent) and left at their
        // default; nothing reads them.
        kOutL,
        kOutR,
        // ---- tempo sync (default Off = free-running) ----
        kLfo1Sync, kLfo1Div,     // LFO n: Off = LFOn Rate in Hz / On = LFOn Div of the MPC tempo
        kLfo2Sync, kLfo2Div,
        kLfo3Sync, kLfo3Div,
        kLfo4Sync, kLfo4Div,
        kOrbSync,     // Orbit Sync: one evolution segment = Orbit Div bars of the tempo (not Evo Speed)
        kOrbDiv,      // 1 .. 16 bars
        // ---- Program Morph (not in programs; Morph 0 = off) ----
        kMorphTgt,    // factory program to morph towards (B)
        kMorph,       // % of the way from the current settings (A) to the target program (B)
        // ---- Grain (default Grain Mix 0 = stage off) ----
        kGrainMix,    // dry / grain cloud balance (equal power; 0 = off)
        kGrainSize,   // grain length 20-500 ms
        kGrainDens,   // grains per second 1-40
        kGrainPitch,  // 0 / +12 / +7 / -12 st / Random (one of these per grain)
        kGrainSpray,  // start position jitter: up to 1 s further back
        kGrainSprd,   // Grain Spread: random stereo position of each grain
        kGrainRev,    // Reverse: share of grains played backwards
        kGrainFrz,    // Grain Freeze: stop recording, the cloud plays what is held
        // ---- Spectral Freeze (default Classic) ----
        kFreezeMode,  // Freeze Mode: Classic (reverb loop) / Spectral (random-phase resynthesis)
        // ---- sympathetic strings (default Str Mix 0 = stage off) ----
        kStrMix,      // dry / strings balance (0 = off)
        kStrDecay,    // T60 of each string at its pitch, 1-30 s
        kStrBright,   // loss low-pass: dark (upper partials die fast) .. bright
        kStrSpread,   // stereo spread of the bank
        kStrRange,    // 1 / 2 / 3 octaves of strings from the root in octave 3
        kStrDetune,   // fixed per-string mistuning, up to +-12 ct
        // ---- Texture source (default Tex Mix 0 = stage off) ----
        kTexMix,      // oscillators / texture balance (0 = off)
        kTexSlot,     // Texture: slot 1-8 = Content/Textures/*.wav sorted by name
        kTexPitch,    // Key -12 / Key / Key +12 / Fixed (the file's own pitch)
        kTexScan,     // scan speed through the file (0 = frozen, 100 = real time)
        kTexPos,      // start position in the file
        kTexGrain,    // grain (window) length, 20-2000 ms
        kTexTone,     // tilt: dark .. bright (50 = flat)
        kTexWidth,    // stereo width of the texture
        // ---- Water (default WATER off = stage skipped) ----
        kWaterOn,     // WATER: water sounds play with the drone
        kWaterLvl,    // Water Level
        kWaterScene,  // Drops / Rain / Cave / Bubbles / Ice
        kWaterDepth,  // surface (0) .. abyss (100): surface fades, drops sink, Submerge cutoff, Abyss
        kDropSrc,     // Synth (soft sine drop) / Real (modal replica of a recorded drop)
        kDropDens,    // how often drops / bubbles / tinkles come
        kDropNotes,   // Free (untuned) / Scale / Chord (the drone's notes)
        kSceneAmt,    // the scene's own control (length, intensity, echo, train length, pews)
        kWaterBed,    // Off / Hiss (filtered noise stream) / Water (the looped recording)
        kBedLvl,      // bed level
        kWaves,       // sea waves amount (0 = none)
        kWavePer,     // seconds per wave
        kAbyss,       // deep rumble, pressure and sub (grows with Depth)
        kSonar,       // sonar pings and whale glides (0 = none)
        kSubmerge,    // low-pass on the whole drone + water bus, cutoff from Depth (0 = off)
        kWaterWidth,  // stereo width of the water
        // ---- MUTATE history (performance buttons: never in programs, never in the sound) ----
        kMutBack,     // MUT BACK: every press undoes the last mutation (history of 8)
        kMutFwd,      // MUT FWD: every press redoes the mutation undone last
        // ---- MUTATE locks (On = MUTATE leaves that family as it is; never in the sound) ----
        kLockOsc,     // Lock Osc: waves, morphs, levels, Osc2 pitch, Detune, Spread, Sub, Noise, Drone Voices, Chord Lvl
        kLockFlt,     // Lock Filter: Cutoff, Reso, filter LFO, Air, Colour (vowel, formants, resonator)
        kLockFx,      // Lock FX: Drive, Ensemble, Delay, Reverb, Bloom, Shimmer
        kLockMod,     // Lock Mod: mod-matrix LFO rates / shapes and the mod slots
        // ---- "late" sound parameters: every one from here on is set by every program
        // (ProgramBank::late(), default = off) and reset to default for older projects. No buttons here. ----
        kMonoBass,    // Mono Bass: Off / On (lows of the master in mono)
        kMonoFreq,    // Mono Freq: below this the master is mono (Hz)
        kPulseAmt,    // Pulse: depth of the tempo-synced gate (0 = off)
        kPulseDiv,    // Pulse Div: step length (note division of the MPC tempo)
        kPulseShape,  // Pulse Shape: Sine / Gate / Pluck / Pump
        kPulseWidth,  // Pulse Width: open part / dip position / decay / rise (% of a step)
        kStrumAmt,    // Strum: how far the chord tones play one at a time (0 = off)
        kStrumMode,   // Strum Mode: Up / Down / Up/Down / Random order of the chord tones
        kStrumDiv,    // Strum Div: time from one tone to the next (note division)
        kStrumRing,   // Strum Ring: how long a tone rings after its step (% of a step)
        kFltMode,     // Flt Mode: voice filter 1 LP / BP / HP / Notch / Comb / LP24 Warm
        kFlt2Mode,    // Flt2 Mode: second voice filter Off / LP / BP / HP / Notch
        kFlt2Oct,     // Flt2 Offset: filter 2 cutoff in octaves from filter 1's (moves with it)
        kFlt2Reso,    // Flt2 Reso: filter 2 resonance
        kFltRoute,    // Flt Route: filter 2 after filter 1 (Series) or beside it (Parallel)
        kFltFm,       // Flt FM: audio-rate cutoff modulation by a sine at the osc 1 pitch
        kShimBlend,   // Shim Blend: a second shimmer voice a fifth above Shim Intvl (0 = off)
        kShimMode,    // Shim Mode: Normal / Reverse (backwards cascade) / Swell (blooms in) / Both
        kSubh1Div,    // Sub1 Div: subharmonic of Osc 1, its frequency / 2 .. / 16
        kSubh1Lvl,    // Sub1 Level (0 = off)
        kSubh2Div,    // Sub2 Div: subharmonic of Osc 2, / 2 .. / 16
        kSubh2Lvl,    // Sub2 Level (0 = off)
        kPulsePoly,   // Pulse Poly: N pulses in the time of M Pulse Divs (1:1 = as before)
        kStrumPoly,   // Strum Poly: N strum steps in the time of M Strum Divs (1:1 = as before)
        kXfmAmt,      // Cross FM: the voices phase-modulate each other (0 = off)
        kXfmMode,     // XFM Mode: Pairs (neighbours by pitch) / Chain (each by the next) / Self (Osc 2 -> Osc 1)
        kXfmTone,     // XFM Tone: low-pass on the modulating signal (dark = smooth, bright = harsh)
        kAmpDecay,    // Amp Decay: time from the attack peak down to Amp Sustain
        kAmpSus,      // Amp Sustain: level held while the note (or the drone) is held (100 % = as before)
        kAtkCurve,    // Atk Curve: attack shape, punchy (-) .. natural (0) .. linear (+50) .. swell (+100)
        kRelCurve,    // Rel Curve: decay / release shape, fast fall (-) .. natural (0) .. straight fade (+)
        kWaterSync,   // Water Sync: Off (free, as before) / 1/4 / 1/8 / 1/16 / 1/8T grid for the tuned water events
        kChaosRate,   // Chaos Rate: speed of the Chaos source (a Lorenz attractor)
        kWalkRate,    // Walk Rate: speed of the Walk source (a bounded random walk)
        kFollowTime,  // Follow Time: release of the Follow source (bus envelope follower; attack = 1/4)
        kFollowGain,  // Follow Gain: sensitivity of the Follow source (50 % = -60 .. -12 dBFS)
        kVlfoRate,    // VLFO Rate: rate of the Vox LFO source (one LFO per voice, own phase per note)
        kVlfoShape,   // VLFO Shape: Sine / Triangle
        kMacro1, kMacro2, kMacro3, kMacro4,   // Macro 1-4: performance knobs (0 = no effect)
        kMac1DstA,    // Mac1 Dest A, Mac1 Amt A, Dest B, Amt B, Dest C, Amt C, then Mac2 .. Mac4 (6 each)
        kMacLast = kMac1DstA + 4 * 6 - 1,
        kProgPat,     // Chord Prog: Off / a progression of scale degrees the drone moves through
        kProgBars,    // Prog Bars: bars per chord (1 / 2 / 4 / 8)
        kProgGlide,   // Prog Glide: glide time to the next chord
        kLoopOn,      // Loop: plays the take (On with nothing recorded = records one first); performance
        kLoopRec,     // LOOP REC: every press records a new take (on the next bar while the MPC plays)
        kLoopBars,    // Loop Bars: take length 1 / 2 / 4 / 8 / 16 bars (at most 64 s)
        kLoopSpeed,   // Loop Speed: varispeed 25 .. 200 % (pitch moves with it, like tape)
        kLoopRev,     // Loop Rev: plays the take backwards
        kLoopLvl,     // Loop Level
        kLoopGrain,   // Loop Grain: opens the Grain cloud while the loop plays (the loop feeds it)
        kBinOn,       // Binaural: the movement pans (Gravity, Flyby, Pan routes) become 3D azimuths for headphones
        kBinDepth,    // 3D Depth: strength of the interaural time / level differences
        kProgMode,    // Prog Mode: Parallel (the whole drone moves) / Diatonic (every tone moves within the scale)
        kCpuGuard,    // CPU Guard: Off / 60 % / 40 % / 25 %: thins unison / voices while the instance's CPU stays over it
        kHorizon,     // Horizon: how close the drone is to the Black Hole (0 = off)
        kCollapse,    // COLLAPSE: every press falls in (Horizon to 100 % in Fall Time) or bounces back (white hole)
        kRedshift,    // Redshift: how far the pitch falls at the horizon (0 = only darker .. -12 st)
        kFallTime,    // Fall Time: how long a COLLAPSE takes to reach the horizon
        kXyX,         // XY X: the XY pad's horizontal position, a mod-matrix source (what it moves = the program's routes)
        kXyY,         // XY Y: the XY pad's vertical position, a mod-matrix source
        kSparks,      // Sparks: how many Hawking sparks the Black Hole throws out (0 = none)
        // ---- live performance (NebulaLive.h). Settings and performance controls: never in a program
        // (a program change keeps them), never morphed, never mutated, never captured (soundHash). Every
        // default is "off / at rest". ----
        kScene,       // Scene: tap 1..8 = glide to that scene (STORE armed: store it there); shows the scene playing
        kStore,       // STORE: arms storing; the next scene tap stores the sound there (then STORE turns itself off)
        kSceneGlide,  // Scene Glide: how long a scene tap glides (0 = Jump); also the journey's first glide
        kJourney,     // JOURNEY: plays scenes 1..4 on a slow timeline (legs of 1..20 min)
        kJrnyLoop,    // Jrny Loop: after the last scene, back to the first (Off: stops on the last)
        kLeg1Time, kLeg2Time, kLeg3Time, kLeg4Time,       // minutes from scene k to the next
        kLeg1Curve, kLeg2Curve, kLeg3Curve, kLeg4Curve,   // Linear / Smooth / Slow In / Slow Out / Hold
        kQuantize,    // Quantize: scene taps, set-list changes, COLLAPSE and MUTATE wait for the next 1/2/4/8 bars
        kMuteWater, kMuteStars, kMuteGrain, kMuteStr, kMuteTex,   // layer mutes (fade in Mute Fade)
        kMuteFade,    // Mute Fade: how long a layer mute / unmute fades
        kSwellIn,     // Swell In: the first note after silence fades in over this time (0 = Off)
        kFadeOut,     // FADE OUT: everything (tails too) fades to silence in Fade Time; Off swells back
        kFadeTime,    // Fade Time
        kSafety,      // Safety: catches sudden level jumps before the limiter (Off = none)
        kSeamless,    // Seamless: a program change glides over this time, tails and held notes go on (0 = Off)
        kSetList,     // Set List: tap 1..8 = change to that favourite program (seamless, quantized)
        kFav1, kFav2, kFav3, kFav4, kFav5, kFav6, kFav7, kFav8,   // the eight set-list programs
        kPadNotes,    // Pad Notes: a MIDI note range that plays scenes / favourites / mutes / actions (Off)
        kCcMap,       // CC Map: eight knob CCs (MPK mini K1..K8) to Macro 1-4, XY X / Y, Horizon, Space (Off)
        // ---- rhythm (NebulaRhythm.h). Sound parameters again (program values, kRhyFirst..kNumParams,
        // ProgramBank::tail(), default = off), after the live block. ----
        kStepGate,    // Step Gate: depth of the 16-step gate on the drone bus (0 = off)
        kStepDiv,     // Step Div: length of one step (note division of the MPC tempo); also the Euclid / Seq grid
        kSteps,       // Steps: pattern length 1..16 (gate, Euclid layers and the Steps mod source)
        kStepShape,   // Step Shape: Soft (swell and fade inside a step) / Hard (open, short gap)
        kSwing,       // Swing: 50 % = straight .. 75 % (MPC convention: where the even step lands in a pair)
        kStepChance,  // Step Chance: probability that a step (gate step, Euclid hit) plays (100 = always)
        kHuman,       // Human: looseness of timing and level of all the rhythm (gate, Euclid, Strum)
        kSeqGlide,    // Seq Glide: glide of the Steps mod source from step to step (% of a step)
        kEucStars,    // Euc Stars: Off / 1..16 hits: the Constellation plays on a Euclidean pattern
        kEucDrops,    // Euc Drops: Off / 1..16 hits: Water's tuned events on a Euclidean pattern
        kEucSparks,   // Euc Sparks: Off / 1..16 hits: the Hawking sparks on a Euclidean pattern
        kEucRotate,   // Euc Rotate: 0..15 steps: turns the three Euclidean patterns
        kDuck,        // Duck: tempo ducking depth (the drone breathes on the beat; 0 = off)
        kDuckDiv,     // Duck Div: 1/2 / 1/4 / 1/8 / 1/16
        kDuckShape,   // Duck Shape: Soft / Pump / Breath
        kArpPat,      // Arp Pattern: As Mode (Strum Mode) / Converge / Diverge / Thumb / Pinky / Skip
        kRatchet,     // Ratchet: chance that a Strum step repeats 2x (3x above 50 %) inside the step
        kArpChance,   // Arp Chance: probability that a Strum step plays (100 = always)
        kAccent,      // Accent: the first step of every beat louder than the others
        kStepLvl1,    // Step 1 .. Step 16: level of each step (gate and the Steps mod source)
        kStepLvlLast = kStepLvl1 + 15,
        // ---- Cosmos (NebulaCosmos.h). Sound parameters (program values in the tail, ProgramBank::tail()), default
        // COSMOS Off. ----
        kCosmosOn,    // COSMOS: the Cosmos stage plays with the drone (space radio in the key)
        kCosLvl,      // Cosmos Level
        kCosKey,      // Cosmos Key: how much of it lands on key notes (0 = free pitches)
        kCosWidth,    // Cosmos Width
        kWhistlers,   // Whistlers: how often a falling whistler tone passes (0 = none)
        kWhisFall,    // Whistle Fall: how long a whistler falls (s)
        kMagChorus,   // Mag Chorus: the magnetosphere's rising chirps (0 = none)
        kChorusRise,  // Chorus Rise: slow rises .. steep chirps
        kPulsar,      // Pulsar: level of the pulsar clicks (0 = none)
        kPulsarRate,  // Pulsar Rate: 0.25 Hz .. Crab (29.9 Hz)
        kEucPulsar,   // Euc Pulsar: Off / 1..16 hits: the clicks on the rhythm grid's Euclidean pattern
        kPulsarTone,  // Pulsar Tone: a low thump .. a glassy tick (the click rings a key note)
        kCosHiss,     // Cosmic Hiss: the background noise (part of it tuned by Cosmos Key)
        kCosStatic,   // Radio Static: crackle, a fading station, a heterodyne whistle
        kCosTone,     // Cosmos Tone: darker .. brighter (50 % = flat)
        kMuteCosmos,  // Mute Cosmos: a live layer mute (like the other mutes; never in a program or scene)
        kInitLayer,   // Init Layer: a pad row on MIXER; a tap resets one layer's settings (live, back to None)
        // ---- extras. Mut Dir is a MUTATE setting (like Mutate Amt: never in a program, never in a scene); the
        // rest are sound parameters (program values in the tail, ProgramBank::tail()), every default off. ----
        kMutDir,      // Mut Dir: Random / Darker / Brighter / Wider / Calmer / Livelier (which way MUTATE leans)
        kTideTime,    // Tide Time: one tide (the Tide mod source's cycle) in minutes, 1..60
        kTideBars,    // Tide Bars: Free (Tide Time) / 8..256 bars of the MPC tempo
        kEndless,     // Endless: level of the Shepard-Risset layer (0 = off)
        kEndDir,      // Endless Dir: Rise / Fall
        kEndTime,     // Endless Time: seconds per octave of the endless glide
        kEndMode,     // Endless Mode: Glide (Risset glissando) / Scale (Shepard steps in the key)
        kSatellite,   // Satellite: level of the slow melodic line (0 = off)
        kSatPace,     // Sat Pace: seconds per note
        kSatGlide,    // Sat Glide: how much of a note glides to the next (% of a note)
        kSatRange,    // Sat Range: 1 / 2 / 3 octaves the line wanders over
        // ---- brass voice. Sound parameters (program values: the program tail goes on), every default
        // off. ----
        kSubShape,    // Sub Shape: Sine (sin01) / Parabola (the raw parabola: a rounder, buzzier sub)
        kFenvAmt,     // Flt Env Amt: how far the filter envelope moves the cutoff, -5..+5 octaves (0 = off)
        kFenvAtk,     // Flt Env Atk: rise time of the filter envelope (ms)
        kFenvFall,    // Flt Env Fall: time from the peak down to Flt Env Sus (ms)
        kFenvSus,     // Flt Env Sus: where the filter envelope rests while the key is down (%)
        kEnvBite,     // Env Bite: overshoot of the attack above the peak, falling back fast (the brass "blip")
        kVelBright,   // Vel Bright: velocity moves the cutoff (harder = brighter), up to +-2 octaves
        kKeyTrack,    // Key Track: the cutoff follows the played note (100 % = one octave per octave)
        kVlfoDelay,   // VLFO Delay: the Vox LFO -> Pitch vibrato fades in over this time after each note-on
        // ---- effects. Sound parameters (program values: the program tail goes on), every default = the
        // plain effect. Rev Mode's third choice, Vast, needs no slot. ----
        kDlyMode,     // Dly Mode: Stereo / Ping-Pong (L / R at 2 : 3 of Dly Time or Dly Div)
        kDlySat,      // Dly Sat: saturation in the delay feedback (0 = clean): the repeats thicken and darken
        kEnsMode,     // Ens Mode: Normal / Vintage (0.55 Hz sweep, 6 Hz flutter, darker)
        // ---- City (NebulaCity.h). Sound parameters (program values: the program tail goes on), default
        // CITY Off. Mute City last (live, like Mute Cosmos). ----
        kCityOn,      // CITY: the City stage plays with the drone (a city at night around it)
        kCityLvl,     // City Level
        kCityScene,   // City Scene: the lead bed (Traffic / Crowd / Wind / Holo Hum / Plant / Neon Buzz / Rooftop)
        kCityTone,    // City Tone: darker .. brighter (50 % = flat)
        kEvtRate,     // Event Rate: how often an event happens (0 = none)
        kEvtMix,      // Event Mix: which events, from calm metal (clinks) over sparks and fire to sirens
        kCityDist,    // Distance: close .. far (low-pass, a little quieter, narrower, a street-canyon echo)
        kCityWidth,   // City Width
        kMuteCity,    // Mute City: a live layer mute (never in a program or scene)
        // ---- SOUNDS page (NebulaSounds.h). Live, like the set list: what the page shows, never the sound. Always
        // worked out again from the current program when a project opens, so their saved values do not matter. ----
        kSndType,     // Sound Type: which of the eight types the page lists (browsing: no program change)
        kSndPage,     // Sound Page: which twelve of them
        kSound,       // Sound: None / 1..36 in the type shown; a tap or a turn changes to that program
        // ---- DUO (NebulaDuo.h): a second engine, the BED, holds a chord under the SOLO. Live (never in a program,
        // a scene, MUTATE or the CAPTURE hash); saved with the project. Default DUO Off. ----
        kDuo,         // DUO: the BED plays
        kDuoChords,   // DUO Chords: Left (keys below DUO Split) / Pads (eight notes) / Auto / Follow
        kDuoSplit,    // DUO Split: the lowest note of the SOLO (Left Hand)
        kBedChord,    // BED Chord: Off / 1..7 of the key / Open; the chord that sounds (keys, pads and screen write it)
        kPedal,       // Pedal: the bass stays on the key's root
        kBedGlide,    // Chord Glide: how long the voices take to the next chord
        kDrama,       // Drama: dark and near .. wide, open, more notes (50 % = the program)
        kMakeRoom,    // Make Room: the BED steps back while the SOLO plays
        kBedVol,      // BED Volume
        kBedOct,      // BED Octave
        kBedProg,     // BED Sound: its factory program
        kSndFor,      // Sound For: the SOUNDS page chooses for the SOLO / the BED
        // ---- DUO leads itself (NebulaDuoLead.h); live like the rest of DUO. ----
        kDuoProg,     // Progression: the chords Auto walks through
        kDuoBars,     // Chord Bars: bars per chord (Auto), or Taps (1.81: NEW CHORD / Chord Pad step Auto's progression)
        kDuoPair,     // DUO Pair: None / a ready-made SOLO + BED with key, chords and feel
        // ---- modulation examples (NebulaExample.h); live: never in a program, a scene or MUTATE. ----
        kExample,     // Example: None / a ready-made movement on trial in a free mod slot
        kExIn,        // Example In: the slot it took (shown by the MOD pages, never set by hand)
        kExKeep,      // KEEP: the example becomes part of the sound
        // ---- DUO: the BED is any sound, and can be edited (NebulaDuo.h). Global (isGlobal()), live. ----
        kSetBed,      // SET AS BED: the SOLO's sound and the notes it holds go below and play on
        kEdit,        // EDIT: the pages, the Q-Links and the program list show the SOLO / the BED
        kNewChord,    // NEW CHORD: the next chord on the keyboard is the BED's
        kBedFrom,     // Chords By: As Played / Left Hand / Pads / Auto (takes over from DUO Chords)
        kDuoView,     // DUO View: Off / SOLO / BED, what the mark on every page shows (never set by hand)
        kChordPad,    // Chord Pad: Off / a MIDI note that taps NEW CHORD (that note never plays). Global, live
        // ---- 1.80 sound parameters (program values: the program tail's third part, ProgramBank::tail()). ----
        kPpRatio,     // PP Ratio: Ping-Pong's right echo time / left echo time (1.5 = 2 : 3, the 1.66 lilt; 1 = 1 : 1)
        kNumParams
    };
    static constexpr int kLateFirst = kMonoBass;
    static constexpr int kLiveFirst = kScene;   // the live parameters (never in a program, see above)
    static constexpr int kRhyFirst = kStepGate; // the rhythm parameters (program values again, ProgramBank::tail())
    static constexpr int kCosFirst = kCosmosOn; // the Cosmos parameters (program values, after the rhythm)
    static constexpr int kTailEnd = kMuteCosmos; // rhythm + Cosmos = the program values after the live block
    static constexpr int kNumRhy = kCosFirst - kRhyFirst;
    static constexpr int kNumCos = kTailEnd - kCosFirst;
    // the extras after Mut Dir (Tide, Endless, Satellite) are program values too: the tail continues there.
    static constexpr int kX3First = kTideTime;
    static constexpr int kX3End = kMuteCity;    // the tail stops before Mute City (live)
    static constexpr int kNumX3 = kX3End - kX3First;
    // 1.80: the sound parameters after the live block (PP Ratio ...) are program values too: the tail's third part.
    static constexpr int kX4First = kPpRatio;
    static constexpr int kNumX4 = kNumParams - kX4First;
    static constexpr int kNumTail = kTailEnd - kRhyFirst + kNumX3 + kNumX4;   // the program tail holds them all (rhythm, Cosmos, extras, 1.80)
    static constexpr int tailParam(int k)
    {
        return k < kTailEnd - kRhyFirst ? kRhyFirst + k
             : k < kTailEnd - kRhyFirst + kNumX3 ? kX3First + (k - (kTailEnd - kRhyFirst))
             : kX4First + (k - (kTailEnd - kRhyFirst) - kNumX3);
    }
    static constexpr bool isTail(int i) { return (i >= kRhyFirst && i < kTailEnd) || (i >= kX3First && i < kX3End) || i >= kX4First; }
    static constexpr int tailIdx(int i)
    {
        return i < kTailEnd ? i - kRhyFirst : i < kX3End ? (kTailEnd - kRhyFirst) + (i - kX3First) : (kTailEnd - kRhyFirst) + kNumX3 + (i - kX4First);
    }
    static bool isLive(int i) { return (i >= kLiveFirst && i < kRhyFirst) || i == kMuteCosmos || i == kInitLayer || (i >= kMuteCity && i < kX4First); }   // + Mute Cosmos, Init Layer, Mute City .. Chord Pad
    // DUO: one value for both engines, kept by the outer instance. Everything else belongs to each engine.
    static constexpr int kGlobals[10] = {kQuality, kFreezeMode, kCpuGuard, kQuantize, kFadeOut, kFadeTime, kSafety, kSeamless, kPadNotes, kCcMap};
    static bool isGlobal(int i)
    {
        if ((i >= kDuo && i <= kDuoPair) || (i >= kSetBed && i < kX4First)) return true;
        for (int g : kGlobals) if (g == i) return true;
        return false;
    }
    static constexpr int kNumLate = kLiveFirst - kLateFirst;   // program values: kLateFirst .. kSparks
    // the old-project resets of the Grain .. Water stages ("every param from X to the end") stop
    // here, so they never write a later button (a button write is a press, see parameterChanged).
    static constexpr int kStageEnd = kWaterWidth + 1;
    // the stages a program sets after Quality (their program values: ProgramBank)
    static constexpr int kNumColour = kResoBright + 1 - kVowel;   // the Mutate parameters are not program values
    static constexpr int kNumGrain = kGrainFrz + 1 - kGrainMix;
    static constexpr int kNumStr = kStrDetune + 1 - kStrMix;
    static constexpr int kNumTex = kTexWidth + 1 - kTexMix;
    static constexpr int kNumWater = kWaterWidth + 1 - kWaterOn;
};

#endif // NEBULA_PARAMS_IDS

#if defined(NEBULA_PARAM_DEFS) && !defined(NEBULA_PARAMS_DEFS)
#define NEBULA_PARAMS_DEFS

// The mod destination names: the mod slots, the macros and Express (value texts <= 8 characters). Appended only.
inline std::vector<std::string> Nebula::modDests()
{
    return {"Off", "Pitch", "Detune", "Cutoff", "Reso", "Layer", "Pan",
            "Width", "Rev Send", "Dly Fdbk", "Shimmer",
            // appended (Move::kGrainMix ...); value text <= 8 chars
            "Grn Mix", "Grn Size", "Grn Dens", "Grn Spry",
            "Str Mix", "Str Dcy", "Str Brt",
            // appended (Move::kVowel ...)
            "Vowel", "Fmt Mix", "Reso Mix", "Tex Mix", "Tex Scan",
            "Wtr Lvl", "Pulse", "Strum",
            // appended (Move::kHorizon)
            "Horizon",
            // appended (Move::kXfm ...)
            "Cross FM", "XFM Tone", "Sub1 Lvl", "Sub2 Lvl", "Sub Div",
            "Amp Sus", "Atk Crv", "Rel Crv", "Flt Mode", "F2 Mode",
            "F2 Ofs", "Flt FM", "Shm Blnd", "Shm Mode",
            // appended (Move::kPower ...; POWER was already 41 in Express)
            "POWER", "Amp Atk", "Amp Rel", "FEnv Atk", "Drive",
            "City Lvl", "Evt Rate", "Distance",
            // appended (Move::kCosLvlD ...): the Cosmos
            "Cos Lvl", "Whistler", "Mag Chor", "Pulsar", "Cos Hiss",
            "Static", "Cos Tone",
            // appended (Move::kVolume)
            "Volume",
            // appended (Move::kCosKeyD ...): 1.80
            "Cos Key", "Cos Wid", "City Scn", "CityTone", "Dly Mode",
            "Ens Mode", "Rev Mode"};
}

// The parameters defined before the factory programs (prog() reads their defaults).
inline void Nebula::defineParams()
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
    // 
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
    // 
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
    // 
    addParam(floatParam ("drone",     "Drone",       0.0f, 100.0f, 50.0f, "%", 0));
    addParam(floatParam ("space",     "Space",       0.0f, 100.0f, 50.0f, "%", 0));
    addParam(floatParam ("dream",     "Dream",       0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("memory",    "Memory",      0.0f, 100.0f, 0.0f, "%", 0));
    // (all neutral at default: slots Off, Gravity 0, no pass until triggered)
    const std::vector<std::string> shapes = {"Sine", "Triangle", "Saw", "Square", "S&H", "Smooth"};
    const float lfoRates[Move::kLfos] = {0.1f, 0.03f, 0.008f, 0.25f};
    const int lfoShapes[Move::kLfos] = {0, 1, 5, 0};
    for (int i = 0; i < Move::kLfos; ++i)
    {
        const std::string n = std::to_string(i + 1);
        addParam(choiceParam(("lfo" + n + "shape").c_str(), ("LFO" + n + " Shape").c_str(), shapes, lfoShapes[i]));
        addParam(logParam(("lfo" + n + "rate").c_str(), ("LFO" + n + " Rate").c_str(), 0.002f, 5.0f, lfoRates[i], "Hz", 3));
    }
    const std::vector<std::string> srcs = {"Off", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Grav 1", "Grav 2", "Grav 3",
                                           "Chaos", "Walk", "Follow", "Vox LFO",    // appended
                                           "XY X", "XY Y",                          // appended (the XY pad)
                                           "Steps",                                 // appended (step sequence)
                                           "Tide"};                                 // appended (the slow tide)
    const std::vector<std::string> dsts = modDests();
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
    // (CONSTELL off by default: nothing changes until it is switched on)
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
    // Express: pad pressure and mod wheel as performance modulation sources.
    // Their lists end with POWER (index 41): one gesture that opens the cutoff and raises level, detune, drive
    // and ensemble; the same list as the mod slots and macros (POWER stays 41, the later destinations follow).
    const std::vector<std::string>& exDsts = dsts;
    addParam(choiceParam("prsdst1",   "Press Dest 1", exDsts, Move::kCutoff));
    addParam(floatParam ("prsamt1",   "Press Amt 1", -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("prsdst2",   "Press Dest 2", exDsts, Move::kRevSend));
    addParam(floatParam ("prsamt2",   "Press Amt 2", -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("whldst1",   "Wheel Dest 1", exDsts, Move::kShimmer));
    addParam(floatParam ("whlamt1",   "Wheel Amt 1", -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("whldst2",   "Wheel Dest 2", exDsts, Move::kWidth));
    addParam(floatParam ("whlamt2",   "Wheel Amt 2", -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(logParam   ("prsglide",  "Press Glide", 10.0f, 3000.0f, 120.0f, "ms", 0));
    addParam(choiceParam("prscurve",  "Press Curve", {"Soft", "Linear", "Hard"}, 1));
    // Premium space.
    addParam(choiceParam("revmode",   "Rev Mode",    {"Classic", "Lush", "Vast"}, 0));   // + Vast
    addParam(choiceParam("shimint",   "Shim Intvl",  {"+12 st", "+7 st", "+19 st", "-12 st"}, 0));
    // Quality (appended; default Normal).
    addParam(choiceParam("quality",   "Quality",     {"Eco", "Normal", "High"}, kQNormal));
    // Colour (appended; both mixes 0 = off).
    addParam(floatParam ("vowel",     "Vowel",       0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("vowelmove", "Vowel Move",  0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("fmtshift",  "Fmt Shift",   -12.0f, 12.0f, 0.0f, "st", 1));
    addParam(floatParam ("fmtmix",    "Formant Mix", 0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("resomix",   "Reso Mix",    0.0f, 100.0f, 0.0f, "%", 0));
    addParam(logParam   ("resodecay", "Reso Decay",  0.2f, 12.0f, 3.0f, "s", 1));
    addParam(floatParam ("resobright","Reso Bright", 0.0f, 100.0f, 50.0f, "%", 0));
    // Mutate (appended; nothing changes until MUTATE is pressed).
    addParam(boolParam  ("mutate",    "MUTATE",      false));
    addParam(floatParam ("mutamt",    "Mutate Amt",  0.0f, 100.0f, 40.0f, "%", 0));
    addParam(boolParam  ("mutharm",   "Mutate Harm", false));
    // reserved parameters (former output meter, see the enum): not automatable, unused.
    static const char* const kMeterIds[2][2] = { { "outl", "Out L" }, { "outr", "Out R" } };
    for (const auto& m : kMeterIds)
    {
        mpc::Param mp = floatParam(m[0], m[1], -60.0f, 0.0f, -60.0f, "dB", 1);
        mp.automatable = false;
        addParam(mp);
    }

    // tempo sync (appended; Sync Off = free-running).
    const std::vector<std::string> lfoDivs = {"1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D",
                                              "1/2T", "1/2", "1/2D", "1/1", "2/1", "4/1", "8/1", "16/1"};
    for (int i = 0; i < Move::kLfos; ++i)
    {
        const std::string n = std::to_string(i + 1);
        addParam(boolParam(("lfo" + n + "sync").c_str(), ("LFO" + n + " Sync").c_str(), false));
        addParam(choiceParam(("lfo" + n + "div").c_str(), ("LFO" + n + " Div").c_str(), lfoDivs, kLfoDivDef));
    }
    addParam(boolParam  ("orbsync",   "Orbit Sync",  false));
    addParam(choiceParam("orbdiv",    "Orbit Div",   {"1 bar", "2 bars", "3 bars", "4 bars", "6 bars",
                                                      "8 bars", "12 bars", "16 bars"}, kOrbDivDef));
}

// The parameters appended after the factory programs (Morph Target and the program choices list their names).
inline void Nebula::defineLateParams()
{
    using namespace mpc;
    // Program Morph (appended after the programs were defined: the target choices are their
    // names). Not program values: a program change keeps Morph and its target.
    addParam(choiceParam("morphtgt",  "Morph Target", progs_.names(), 0));
    addParam(floatParam ("morph",     "Morph",       0.0f, 100.0f, 0.0f, "%", 0));
    // Grain (appended after Morph; Grain Mix 0 = stage off). Defaults = kGrainDef (prog()).
    addParam(floatParam ("grainmix",  "Grain Mix",   0.0f, 100.0f, kGrainDef[0], "%", 0));
    addParam(logParam   ("grainsize", "Grain Size",  20.0f, 500.0f, kGrainDef[1], "ms", 0));
    addParam(logParam   ("graindens", "Grain Dens",  1.0f, 40.0f, kGrainDef[2], "/s", 1));
    addParam(choiceParam("grainpitch","Grain Pitch", {"0 st", "+12 st", "+7 st", "-12 st", "Random"}, (int)kGrainDef[3]));
    addParam(floatParam ("grainspray","Grain Spray", 0.0f, 100.0f, kGrainDef[4], "%", 0));
    addParam(floatParam ("grainsprd", "Grain Spread", 0.0f, 100.0f, kGrainDef[5], "%", 0));
    addParam(floatParam ("grainrev",  "Reverse",     0.0f, 100.0f, kGrainDef[6], "%", 0));
    addParam(boolParam  ("grainfrz",  "Grain Freeze", kGrainDef[7] != 0.0f));
    // Freeze Mode (appended after Grain; not a program value, like Quality).
    addParam(choiceParam("freezemode", "Freeze Mode", {"Classic", "Spectral"}, 0));
    // Sympathetic strings (appended after Freeze Mode; Str Mix 0 = stage off). Defaults = kStrDef.
    addParam(floatParam ("strmix",    "Str Mix",     0.0f, 100.0f, kStrDef[0], "%", 0));
    addParam(logParam   ("strdecay",  "Str Decay",   1.0f, 30.0f, kStrDef[1], "s", 1));
    addParam(floatParam ("strbright", "Str Bright",  0.0f, 100.0f, kStrDef[2], "%", 0));
    addParam(floatParam ("strspread", "Str Spread",  0.0f, 100.0f, kStrDef[3], "%", 0));
    addParam(choiceParam("strrange",  "Str Range",   {"1 Oct", "2 Oct", "3 Oct"}, (int)kStrDef[4]));
    addParam(floatParam ("strdetune", "Str Detune",  0.0f, 100.0f, kStrDef[5], "%", 0));
    // Texture source (appended after Str Detune; Tex Mix 0 = stage off). Defaults = kTexDef.
    // Texture choices = the slot labels found by scan() (8 entries always: "Empty" = built-in texture).
    {
        std::vector<std::string> slots;
        for (int i = 0; i < TextureBank::kSlots; ++i) slots.push_back(texBank_.label[i]);
        addParam(floatParam ("texmix",    "Tex Mix",     0.0f, 100.0f, kTexDef[0], "%", 0));
        addParam(choiceParam("texslot",   "Texture",     slots, (int)kTexDef[1]));
        addParam(choiceParam("texpitch",  "Tex Pitch",   {"Key -12", "Key", "Key +12", "Fixed"}, (int)kTexDef[2]));
        addParam(floatParam ("texscan",   "Tex Scan",    0.0f, 100.0f, kTexDef[3], "%", 0));
        addParam(floatParam ("texpos",    "Tex Pos",     0.0f, 100.0f, kTexDef[4], "%", 0));
        addParam(logParam   ("texgrain",  "Tex Grain",   20.0f, 2000.0f, kTexDef[5], "ms", 0));
        addParam(floatParam ("textone",   "Tex Tone",    0.0f, 100.0f, kTexDef[6], "%", 0));
        addParam(floatParam ("texwidth",  "Tex Width",   0.0f, 100.0f, kTexDef[7], "%", 0));
    }
    // Water (appended after Tex Width; WATER off = stage skipped). Defaults = kWaterDef.
    addParam(boolParam  ("wateron",   "WATER",        kWaterDef[0] != 0.0f));
    addParam(floatParam ("waterlvl",  "Water Level",  0.0f, 100.0f, kWaterDef[1], "%", 0));
    addParam(choiceParam("waterscene","Water Scene",  {"Drops", "Rain", "Cave", "Bubbles", "Ice"}, (int)kWaterDef[2]));
    addParam(floatParam ("waterdepth","Water Depth",  0.0f, 100.0f, kWaterDef[3], "%", 0));
    addParam(choiceParam("dropsrc",   "Drop Source",  {"Synth", "Real"}, (int)kWaterDef[4]));
    addParam(floatParam ("dropdens",  "Drop Density", 0.0f, 100.0f, kWaterDef[5], "%", 0));
    addParam(choiceParam("dropnotes", "Drop Notes",   {"Free", "Scale", "Chord"}, (int)kWaterDef[6]));
    addParam(floatParam ("sceneamt",  "Scene Amt",    0.0f, 100.0f, kWaterDef[7], "%", 0));
    addParam(choiceParam("waterbed",  "Bed",          {"Off", "Hiss", "Water"}, (int)kWaterDef[8]));
    addParam(floatParam ("bedlvl",    "Bed Level",    0.0f, 100.0f, kWaterDef[9], "%", 0));
    addParam(floatParam ("waves",     "Waves",        0.0f, 100.0f, kWaterDef[10], "%", 0));
    addParam(logParam   ("waveper",   "Wave Period",  4.0f, 16.0f, kWaterDef[11], "s", 1));
    addParam(floatParam ("abyss",     "Abyss",        0.0f, 100.0f, kWaterDef[12], "%", 0));
    addParam(floatParam ("sonar",     "Sonar",        0.0f, 100.0f, kWaterDef[13], "%", 0));
    addParam(floatParam ("submerge",  "Submerge",     0.0f, 100.0f, kWaterDef[14], "%", 0));
    addParam(floatParam ("waterwidth","Water Width",  0.0f, 100.0f, kWaterDef[15], "%", 0));
    // MUTATE history (performance buttons: every press acts, never in programs or the sound).
    addParam(boolParam  ("mutback",   "MUT BACK",     false));
    addParam(boolParam  ("mutfwd",    "MUT FWD",      false));
    // MUTATE locks (appended; Off = MUTATE changes that family too).
    addParam(boolParam  ("mutlkosc",  "Lock Osc",     false));
    addParam(boolParam  ("mutlkflt",  "Lock Filter",  false));
    addParam(boolParam  ("mutlkfx",   "Lock FX",      false));
    addParam(boolParam  ("mutlkmod",  "Lock Mod",     false));
    // Mono Bass (appended; default Off).
    addParam(boolParam  ("monobass",  "Mono Bass",    false));
    addParam(logParam   ("monofreq",  "Mono Freq",    40.0f, 400.0f, 120.0f, "Hz", 0));
    // Pulse (appended; Pulse 0 = off).
    addParam(floatParam ("pulseamt",  "Pulse",        0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("pulsediv",  "Pulse Div",    divisionNames(), 7));
    addParam(choiceParam("pulseshape","Pulse Shape",  {"Sine", "Gate", "Pluck", "Pump"}, 0));
    addParam(floatParam ("pulsewidth","Pulse Width",  5.0f, 95.0f, 50.0f, "%", 0));
    // Strum (appended; Strum 0 = off).
    addParam(floatParam ("strumamt",  "Strum",        0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("strummode", "Strum Mode",   {"Up", "Down", "Up/Down", "Random"}, 0));
    addParam(choiceParam("strumdiv",  "Strum Div",    divisionNames(), 10));
    addParam(floatParam ("strumring", "Strum Ring",   10.0f, 800.0f, 200.0f, "%", 0));
    // multimode filter (appended; LP + Flt2 Off + Flt FM 0 = the plain low-pass).
    addParam(choiceParam("fltmode",   "Flt Mode",     {"LP", "BP", "HP", "Notch", "Comb", "LP24 Warm"}, 0));   // + LP24 Warm
    addParam(choiceParam("flt2mode",  "Flt2 Mode",    {"Off", "LP", "BP", "HP", "Notch"}, 0));
    addParam(floatParam ("flt2oct",   "Flt2 Offset",  -4.0f, 4.0f, 1.0f, "oct", 1));
    addParam(floatParam ("flt2reso",  "Flt2 Reso",    0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("fltroute",  "Flt Route",    {"Series", "Parallel"}, 0));
    addParam(floatParam ("fltfm",     "Flt FM",       0.0f, 100.0f, 0.0f, "%", 0));
    // shimmer (appended; Shim Blend 0 + Normal = the plain shimmer).
    addParam(floatParam ("shimblend", "Shim Blend",   0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("shimmode",  "Shim Mode",    {"Normal", "Reverse", "Swell", "Both"}, 0));
    // subharmonics and polyrhythms (appended; levels 0 and 1:1 = off).
    {
        std::vector<std::string> divs;
        for (int d = 2; d <= 16; ++d) divs.push_back("1/" + std::to_string(d));
        const std::vector<std::string> polys = {"1:1", "3:2", "4:3", "5:4", "5:3", "7:4", "2:3", "3:4", "4:5"};
        addParam(choiceParam("subh1div",  "Sub1 Div",     divs, 1));
        addParam(floatParam ("subh1lvl",  "Sub1 Level",   0.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("subh2div",  "Sub2 Div",     divs, 2));
        addParam(floatParam ("subh2lvl",  "Sub2 Level",   0.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("pulsepoly", "Pulse Poly",   polys, 0));
        addParam(choiceParam("strumpoly", "Strum Poly",   polys, 0));
    }
    // Cross FM (appended; Cross FM 0 = off).
    addParam(floatParam ("xfmamt",    "Cross FM",     0.0f, 100.0f, 0.0f, "%", 0));
    addParam(choiceParam("xfmmode",   "XFM Mode",     {"Pairs", "Chain", "Self"}, 0));
    addParam(floatParam ("xfmtone",   "XFM Tone",     0.0f, 100.0f, 60.0f, "%", 0));
    // amp envelope (appended; Sustain 100 % + curves 0 = a plain attack-release envelope).
    addParam(logParam   ("ampdec",    "Amp Decay",    10.0f, 30000.0f, 2000.0f, "ms", 0));
    addParam(floatParam ("ampsus",    "Amp Sustain",  0.0f, 100.0f, 100.0f, "%", 0));
    addParam(floatParam ("atkcurve",  "Atk Curve",    -100.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("relcurve",  "Rel Curve",    -100.0f, 100.0f, 0.0f, "%", 0));
    // Water Sync (appended; Off = free-running water).
    addParam(choiceParam("watersync", "Water Sync",   {"Off", "1/4", "1/8", "1/16", "1/8T"}, 0));
    // mod sources (appended; used only by a route that picks Chaos / Walk / Follow / Vox LFO).
    addParam(logParam   ("chaosrate", "Chaos Rate",   0.01f, 5.0f, 0.2f, "x", 2));
    addParam(logParam   ("walkrate",  "Walk Rate",    0.01f, 5.0f, 0.2f, "Hz", 2));
    addParam(logParam   ("followtime","Follow Time",  10.0f, 3000.0f, 300.0f, "ms", 0));
    addParam(floatParam ("followgain","Follow Gain",  0.0f, 100.0f, 50.0f, "%", 0));
    addParam(logParam   ("vlforate",  "VLFO Rate",    0.02f, 10.0f, 0.8f, "Hz", 2));
    addParam(choiceParam("vlfoshape", "VLFO Shape",   {"Sine", "Triangle"}, 0));
    // macros (appended): four knobs, three routes each to any mod destination (Off / 0 % = none).
    const std::vector<std::string> dsts = modDests();
    for (int m = 1; m <= 4; ++m)
        addParam(floatParam(("macro" + std::to_string(m)).c_str(), ("Macro " + std::to_string(m)).c_str(), 0.0f, 100.0f, 0.0f, "%", 0));
    for (int m = 1; m <= 4; ++m)
        for (const char* r : {"A", "B", "C"})
        {
            const std::string n = std::to_string(m);
            addParam(choiceParam(("mac" + n + "dst" + r).c_str(), ("Mac" + n + " Dest " + r).c_str(), dsts, 0));
            addParam(floatParam (("mac" + n + "amt" + r).c_str(), ("Mac" + n + " Amt " + r).c_str(), -100.0f, 100.0f, 0.0f, "%", 0));
        }
    // chord progression (appended; Off = the drone stays on the notes you play).
    addParam(choiceParam("progpat",   "Chord Prog",   {"Off", "I-IV", "I-V", "I-vi-IV-V", "I-IV-vi-V", "i-VI-III-VII",
                                                       "ii-V-I", "Circle", "Drift"}, 0));
    addParam(choiceParam("progbars",  "Prog Bars",    {"1 bar", "2 bars", "4 bars", "8 bars"}, 1));
    addParam(logParam   ("progglide", "Prog Glide",   10.0f, 8000.0f, 1500.0f, "ms", 0));
    // looper (appended; Loop Off and no take = nothing runs). Loop / LOOP REC are performance
    // controls: a program change keeps them (see the late loop in parameterChanged).
    addParam(boolParam  ("loopon",    "Loop",         false));
    addParam(boolParam  ("looprec",   "LOOP REC",     false));
    addParam(choiceParam("loopbars",  "Loop Bars",    {"1 bar", "2 bars", "4 bars", "8 bars", "16 bars"}, 2));
    addParam(logParam   ("loopspeed", "Loop Speed",   25.0f, 200.0f, 100.0f, "%", 0));
    addParam(boolParam  ("looprev",   "Loop Rev",     false));
    addParam(floatParam ("looplvl",   "Loop Level",   0.0f, 100.0f, 70.0f, "%", 0));
    addParam(floatParam ("loopgrain", "Loop Grain",   0.0f, 100.0f, 0.0f, "%", 0));
    // binaural space (appended; Off = the plain stereo pan of before).
    addParam(boolParam  ("binaural",  "Binaural",     false));
    addParam(floatParam ("bindepth",  "3D Depth",     0.0f, 100.0f, 70.0f, "%", 0));
    // (appended; Parallel = the whole drone moves by the degree's interval).
    addParam(choiceParam("progmode",  "Prog Mode",    {"Parallel", "Diatonic"}, 0));
    // (appended; default Off): the instance's CPU budget (share of the audio block time) above which
    // it thins its unison / voices. A setting like Quality: kept on a program change, never morphed.
    addParam(choiceParam("cpuguard",  "CPU Guard",    {"Off", "60 %", "40 %", "25 %"}, 0));
    // Black Hole (appended; Horizon 0 = nothing runs). COLLAPSE is a performance
    // button (every press acts; a program change keeps it), Horizon is also a mod destination.
    addParam(floatParam ("horizon",   "Horizon",      0.0f, 100.0f, 0.0f, "%", 0));
    addParam(boolParam  ("collapse",  "COLLAPSE",     false));
    addParam(floatParam ("redshift",  "Redshift",     -12.0f, 0.0f, -12.0f, "st", 1));
    addParam(logParam   ("falltime",  "Fall Time",    5.0f, 60.0f, 20.0f, "s", 1));
    // XY pad (appended; 0 % = at rest, every route from them adds 0): mod-matrix sources XY X / XY Y.
    // Performance positions: saved with the project, a program change brings them back to rest (late
    // program values, 0), MUTATE never moves them.
    addParam(floatParam ("xyx",       "XY X",         0.0f, 100.0f, 0.0f, "%", 0));
    addParam(floatParam ("xyy",       "XY Y",         0.0f, 100.0f, 0.0f, "%", 0));
    // Sparks (appended; a program value, default 50 % = sparse): how many Hawking sparks the Black
    // Hole throws out (bhTick). 0 = none, 100 % = the densest. Not a mod destination.
    addParam(floatParam ("sparks",    "Sparks",       0.0f, 100.0f, 50.0f, "%", 0));
    // live performance (appended; NebulaLive.h). Never program values (kNumLate stops before them):
    // a program change, Morph and MUTATE leave them alone. Every default is off / at rest.
    {
        const std::vector<std::string> slots = {"None", "1", "2", "3", "4", "5", "6", "7", "8"};
        const std::vector<std::string> curves = {"Linear", "Smooth", "Slow In", "Slow Out", "Hold"};
        addParam(choiceParam("scene",     "Scene",        slots, 0));
        addParam(boolParam  ("scenestore","STORE",        false));
        addParam(floatParam ("sceneglide","Scene Glide",  0.0f, 60.0f, 4.0f, "s", 1, 0.5f));
        addParam(boolParam  ("journey",   "JOURNEY",      false));
        addParam(boolParam  ("jrnyloop",  "Jrny Loop",    true));
        for (int k = 1; k <= 4; ++k)
            addParam(floatParam(("leg" + std::to_string(k) + "time").c_str(), ("Leg" + std::to_string(k) + " Time").c_str(),
                                1.0f, 20.0f, 5.0f, "min", 1, 0.6f));
        for (int k = 1; k <= 4; ++k)
            addParam(choiceParam(("leg" + std::to_string(k) + "curve").c_str(), ("Leg" + std::to_string(k) + " Curve").c_str(), curves, 1));
        addParam(choiceParam("quantize",  "Quantize",     {"Off", "1 Bar", "2 Bars", "4 Bars", "8 Bars"}, 0));
        addParam(boolParam  ("mutewater", "Mute Water",   false));
        addParam(boolParam  ("mutestars", "Mute Stars",   false));
        addParam(boolParam  ("mutegrain", "Mute Grain",   false));
        addParam(boolParam  ("mutestr",   "Mute Strings", false));
        addParam(boolParam  ("mutetex",   "Mute Texture", false));
        addParam(logParam   ("mutefade",  "Mute Fade",    0.1f, 10.0f, 2.0f, "s", 1));
        addParam(floatParam ("swellin",   "Swell In",     0.0f, 60.0f, 0.0f, "s", 0, 0.6f));
        addParam(boolParam  ("fadeout",   "FADE OUT",     false));
        addParam(logParam   ("fadetime",  "Fade Time",    5.0f, 120.0f, 30.0f, "s", 0));
        addParam(boolParam  ("safety",    "Safety",       false));
        addParam(floatParam ("seamless",  "Seamless",     0.0f, 30.0f, 0.0f, "s", 1, 0.5f));
        addParam(choiceParam("setlist",   "Set List",     slots, 0));
        // The eight favourites: a starting set across the families (any program can go in any slot).
        auto progAt = [&](const char* nm) {
            for (size_t i = 0; i < progs_.names().size(); ++i) if (progs_.names()[i] == nm) return (int)i;
            return 0;
        };
        const char* favs[8] = {"NEB Soft Glow", "DRM Velvet Sky", "COS Deep Space Drone", "MEL Rainy Window",
                               "FRZ Still Aurora", "ABY Abyssal Tide", "MOV Breathing Cloud", "COS Event Horizon"};
        for (int k = 0; k < 8; ++k)
            addParam(choiceParam(("fav" + std::to_string(k + 1)).c_str(), ("Fav " + std::to_string(k + 1)).c_str(), progs_.names(), progAt(favs[k])));
        addParam(choiceParam("padnotes",  "Pad Notes",    {"Off", "C-2 (0)", "C-1 (12)", "C0 (24)", "C1 (36)", "C2 (48)"}, 0));
        addParam(choiceParam("ccmap",     "CC Map",       {"Off", "MPK 70-77", "CC 20-27", "CC 102-109"}, 0));
    }
    // rhythm (appended; NebulaRhythm.h). Program values (ProgramBank::tail()), every default off.
    {
        std::vector<std::string> hits = {"Off"};
        for (int k = 1; k <= 16; ++k) hits.push_back(std::to_string(k));
        addParam(floatParam ("stepgate",  "Step Gate",    0.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("stepdiv",   "Step Div",     divisionNames(), 4));
        addParam(intParam   ("steps",     "Steps",        1, 16, 16));
        addParam(choiceParam("stepshape", "Step Shape",   {"Soft", "Hard"}, 0));
        addParam(floatParam ("swing",     "Swing",        50.0f, 75.0f, 50.0f, "%", 0));
        addParam(floatParam ("stepchance","Step Chance",  0.0f, 100.0f, 100.0f, "%", 0));
        addParam(floatParam ("human",     "Human",        0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("seqglide",  "Seq Glide",    0.0f, 100.0f, 20.0f, "%", 0));
        addParam(choiceParam("eucstars",  "Euc Stars",    hits, 0));
        addParam(choiceParam("eucdrops",  "Euc Drops",    hits, 0));
        addParam(choiceParam("eucsparks", "Euc Sparks",   hits, 0));
        addParam(intParam   ("eucrot",    "Euc Rotate",   0, 15, 0));
        addParam(floatParam ("duck",      "Duck",         0.0f, 100.0f, 0.0f, "%", 0));
        addParam(choiceParam("duckdiv",   "Duck Div",     {"1/2", "1/4", "1/8", "1/16"}, 1));
        addParam(choiceParam("duckshape", "Duck Shape",   {"Soft", "Pump", "Breath"}, 0));
        addParam(choiceParam("arppat",    "Arp Pattern",  {"As Mode", "Converge", "Diverge", "Thumb", "Pinky", "Skip"}, 0));
        addParam(floatParam ("ratchet",   "Ratchet",      0.0f, 100.0f, 0.0f, "%", 0));
        addParam(floatParam ("arpchance", "Arp Chance",   0.0f, 100.0f, 100.0f, "%", 0));
        addParam(floatParam ("accent",    "Accent",       0.0f, 100.0f, 0.0f, "%", 0));
        for (int k = 0; k < 16; ++k)
            addParam(floatParam(("step" + std::to_string(k + 1)).c_str(), ("Step " + std::to_string(k + 1)).c_str(),
                                0.0f, 100.0f, kRhyDef[kStepLvl1 - kRhyFirst + k], "%", 0));
    }
    // Cosmos (appended; NebulaCosmos.h). Program values (the program tail), COSMOS Off.
    {
        std::vector<std::string> hits = {"Off"};
        for (int k = 1; k <= 16; ++k) hits.push_back(std::to_string(k));
        addParam(boolParam  ("cosmos",    "COSMOS",       false));
        addParam(floatParam ("coslvl",    "Cosmos Level", 0.0f, 100.0f, kCosDef[1], "%", 0));
        addParam(floatParam ("coskey",    "Cosmos Key",   0.0f, 100.0f, kCosDef[2], "%", 0));
        addParam(floatParam ("coswidth",  "Cosmos Width", 0.0f, 100.0f, kCosDef[3], "%", 0));
        addParam(floatParam ("whistlers", "Whistlers",    0.0f, 100.0f, kCosDef[4], "%", 0));
        addParam(floatParam ("whisfall",  "Whistle Fall", 0.5f, 6.0f, kCosDef[5], "s", 1));
        addParam(floatParam ("magchorus", "Mag Chorus",   0.0f, 100.0f, kCosDef[6], "%", 0));
        addParam(floatParam ("chorusrise","Chorus Rise",  0.0f, 100.0f, kCosDef[7], "%", 0));
        addParam(floatParam ("pulsar",    "Pulsar",       0.0f, 100.0f, kCosDef[8], "%", 0));
        addParam(choiceParam("pulsarrate","Pulsar Rate",  {"0.25 Hz", "0.5 Hz", "CP 1919", "1 Hz", "2 Hz", "4 Hz", "Vela", "Crab"}, 2));
        addParam(choiceParam("eucpulsar", "Euc Pulsar",   hits, 0));
        addParam(floatParam ("pulsartone","Pulsar Tone",  0.0f, 100.0f, kCosDef[11], "%", 0));
        addParam(floatParam ("coshiss",   "Cosmic Hiss",  0.0f, 100.0f, kCosDef[12], "%", 0));
        addParam(floatParam ("cosstatic", "Radio Static", 0.0f, 100.0f, kCosDef[13], "%", 0));
        addParam(floatParam ("costone",   "Cosmos Tone",  0.0f, 100.0f, kCosDef[14], "%", 0));
        addParam(boolParam  ("mutecosmos","Mute Cosmos",  false));   // live (isLive): never in a program or scene
        // Init Layer (live): a tap on a MIXER pad resets that layer's settings to their defaults (its
        // switch / level and its mute stay), then the parameter goes back to None (NebulaLive.h).
        addParam(choiceParam("initlayer", "Init Layer",   {"None", "Water", "Stars", "Grain", "Strings", "Texture", "Cosmos", "City"}, 0));   // + City
    }
    // extras. Mut Dir: a MUTATE setting (never in a program or a scene).
    // Tide / Endless / Satellite: program values (the program tail), every default off.
    {
        addParam(choiceParam("mutdir",    "Mut Dir",      {"Random", "Darker", "Brighter", "Wider", "Calmer", "Livelier"}, 0));
        addParam(logParam   ("tidetime",  "Tide Time",    1.0f, 60.0f, kX3Def[0], "min", 0));
        addParam(choiceParam("tidebars",  "Tide Bars",    {"Free", "8 Bars", "16 Bars", "32 Bars", "64 Bars", "128 Bars", "256 Bars"}, (int)kX3Def[1]));
        addParam(floatParam ("endless",   "Endless",      0.0f, 100.0f, kX3Def[2], "%", 0));
        addParam(choiceParam("enddir",    "Endless Dir",  {"Rise", "Fall"}, (int)kX3Def[3]));
        addParam(logParam   ("endtime",   "Endless Time", 4.0f, 120.0f, kX3Def[4], "s", 0));
        addParam(choiceParam("endmode",   "Endless Mode", {"Glide", "Scale"}, (int)kX3Def[5]));
        addParam(floatParam ("satellite", "Satellite",    0.0f, 100.0f, kX3Def[6], "%", 0));
        addParam(logParam   ("satpace",   "Sat Pace",     1.0f, 30.0f, kX3Def[7], "s", 1));
        addParam(floatParam ("satglide",  "Sat Glide",    0.0f, 100.0f, kX3Def[8], "%", 0));
        addParam(choiceParam("satrange",  "Sat Range",    {"1 Oct", "2 Oct", "3 Oct"}, (int)kX3Def[9]));
    }
    // brass voice. Program values (the program tail goes on), every default off: Sub Shape Sine, Flt Env Amt 0 (the envelope moves nothing), Vel Bright 0, Key Track 0, VLFO Delay 0.
    {
        addParam(choiceParam("subshape",  "Sub Shape",    {"Sine", "Parabola"}, (int)x4Def(kSubShape)));
        addParam(floatParam ("fenvamt",   "Flt Env Amt",  -5.0f, 5.0f, x4Def(kFenvAmt), "oct", 1));
        addParam(logParam   ("fenvatk",   "Flt Env Atk",  1.0f, 20000.0f, x4Def(kFenvAtk), "ms", 0));
        addParam(logParam   ("fenvfall",  "Flt Env Fall", 10.0f, 20000.0f, x4Def(kFenvFall), "ms", 0));
        addParam(floatParam ("fenvsus",   "Flt Env Sus",  0.0f, 100.0f, x4Def(kFenvSus), "%", 0));
        addParam(floatParam ("envbite",   "Env Bite",     0.0f, 100.0f, x4Def(kEnvBite), "%", 0));
        addParam(floatParam ("velbright", "Vel Bright",   0.0f, 100.0f, x4Def(kVelBright), "%", 0));
        addParam(floatParam ("keytrack",  "Key Track",    0.0f, 100.0f, x4Def(kKeyTrack), "%", 0));
        addParam(floatParam ("vlfodelay", "VLFO Delay",   0.0f, 2.0f, x4Def(kVlfoDelay), "s", 2));
    }
    // effects. Program values (the program tail goes on), every default = the plain effect: Dly Mode Stereo, Dly Sat 0 (clean repeats), Ens Mode Normal. Rev Mode's third choice (Vast) is above.
    {
        addParam(choiceParam("dlymode",   "Dly Mode",     {"Stereo", "Ping-Pong"}, (int)x4Def(kDlyMode)));
        addParam(floatParam ("dlysat",    "Dly Sat",      0.0f, 100.0f, x4Def(kDlySat), "%", 0));
        addParam(choiceParam("ensmode",   "Ens Mode",     {"Normal", "Vintage"}, (int)x4Def(kEnsMode)));
    }
    // City (NebulaCity.h). Program values (the program tail goes on), CITY Off. The flying car is FLYBY, the static Radio Static, rain and thunder WATER: not rebuilt here.
    {
        addParam(boolParam  ("city",      "CITY",         false));
        addParam(floatParam ("citylvl",   "City Level",   0.0f, 100.0f, x4Def(kCityLvl), "%", 0));
        addParam(choiceParam("cityscene", "City Scene",   {"Traffic", "Crowd", "Wind", "Holo Hum", "Plant", "Neon Buzz", "Rooftop"},
                             (int)x4Def(kCityScene)));
        addParam(floatParam ("citytone",  "City Tone",    0.0f, 100.0f, x4Def(kCityTone), "%", 0));
        addParam(floatParam ("evtrate",   "Event Rate",   0.0f, 100.0f, x4Def(kEvtRate), "%", 0));
        addParam(floatParam ("evtmix",    "Event Mix",    0.0f, 100.0f, x4Def(kEvtMix), "%", 0));
        addParam(floatParam ("citydist",  "Distance",     0.0f, 100.0f, x4Def(kCityDist), "%", 0));
        addParam(floatParam ("citywidth", "City Width",   0.0f, 100.0f, x4Def(kCityWidth), "%", 0));
        addParam(boolParam  ("mutecity",  "Mute City",    false));   // live (isLive): never in a program or scene
    }
    // SOUNDS page (appended; live). Sound's default is None on purpose: the old-project resets write defaults,
    // and None never changes the program.
    {
        std::vector<std::string> types(nebsounds::kTypeNames, nebsounds::kTypeNames + nebsounds::kTypes), slots = {"None"};
        for (int k = 1; k <= nebsounds::kSndSlots; ++k) slots.push_back(std::to_string(k));
        addParam(choiceParam("sndtype",   "Sound Type",   types, nebsounds::kTypes - 1));   // where Start Here is
        addParam(choiceParam("sndpage",   "Sound Page",   {"Page 1", "Page 2", "Page 3"}, 0));
        addParam(choiceParam("sound",     "Sound",        slots, 0));
    }
    // DUO (appended; live).
    {
        int deep = 0;
        for (size_t i = 0; i < progs_.names().size(); ++i) if (progs_.names()[i] == "COS Deep Space Drone") deep = (int)i;
        addParam(boolParam  ("duo",       "DUO",          false));
        addParam(choiceParam("duochords", "DUO Chords",   {"Left Hand", "Pads", "Auto", "Follow"}, 0));   // + Auto, Follow
        addParam(intParam   ("duosplit",  "DUO Split",    36, 84, 60));
        addParam(choiceParam("bedchord",  "BED Chord",    {"Off", "1", "2", "3", "4", "5", "6", "7", "Open"}, 1));
        addParam(boolParam  ("pedal",     "Pedal",        true));
        addParam(logParam   ("bedglide",  "Chord Glide",  50.0f, 10000.0f, 1500.0f, "ms", 0));
        addParam(floatParam ("drama",     "Drama",        0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("makeroom",  "Make Room",    0.0f, 100.0f, 40.0f, "%", 0));
        addParam(floatParam ("bedvol",    "BED Volume",   -40.0f, 6.0f, -4.0f, "dB", 1));
        addParam(intParam   ("bedoct",    "BED Octave",   -1, 1, 0));
        addParam(choiceParam("bedprog",   "BED Sound",    progs_.names(), deep));
        addParam(choiceParam("sndfor",    "Sound For",    {"SOLO", "BED"}, 0));
    }
    // DUO leads itself (appended; live).
    {
        std::vector<std::string> progs, pairs{"None"};
        for (const auto& p : nebduo::kProgressions) progs.push_back(p.name);
        for (const auto& p : nebduo::kPairs) pairs.push_back(p.name);
        addParam(choiceParam("duoprog",   "Progression",  progs, 0));
        // 1.81: + Taps (appended): Auto's chords move only on a tap of NEW CHORD or of Chord Pad.
        addParam(choiceParam("duobars",   "Chord Bars",   {"1 Bar", "2 Bars", "4 Bars", "8 Bars", "Taps"}, 1));
        addParam(choiceParam("duopair",   "DUO Pair",     pairs, 0));
    }
    // modulation examples (appended; live).
    {
        std::vector<std::string> ex{"None"};
        for (const auto& x : nebex::kEx) ex.push_back(x.name);
        addParam(choiceParam("modex",     "Example",      ex, 0));
        addParam(choiceParam("modexin",   "Example In",   {"None", "Mod 1", "Mod 2", "Mod 3", "Mod 4", "Mod 5", "Mod 6", "No room"}, 0));
        addParam(boolParam  ("modexkeep", "KEEP",         false));
    }
    // DUO: SET AS BED, EDIT (appended; live).
    addParam(boolParam  ("setbed",    "SET AS BED",   false));
    addParam(choiceParam("duoedit",   "EDIT",         {"SOLO", "BED"}, 0));
    addParam(boolParam  ("newchord",  "NEW CHORD",    false));
    addParam(choiceParam("bedfrom",   "Chords By",    {"As Played", "Left Hand", "Pads", "Auto"}, 0));
    addParam(choiceParam("duoview",   "DUO View",     {"Off", "SOLO", "BED"}, 0));
    // 1.79: NEW CHORD from a pad or a key (appended; live, global).
    addParam(intParam   ("chordpad",  "Chord Pad",    -1, 127, -1));
    // 1.80: Ping-Pong's L / R ratio (appended; a program value, the program tail's third part). Default 2 : 3 = 1.66.
    addParam(floatParam ("ppratio",   "PP Ratio",     0.5f, 2.0f, kX4Def[0], "", 2));
}

// The snapshot of one block (readParams(), at the start of every block or Morph piece; reset() too): every
// parameter value the control code reads, exactly as pv() (continuous values, morphed), getInt() and getBool()
// give it, and the example slot's own values without Morph (get()). Pure reads: no state changes.
inline void Nebula::fillSnapshot(ParamSnapshot& s) const
{
    static_assert(ParamSnapshot::kLfos == Move::kLfos && ParamSnapshot::kSlots == Move::kSlots, "snapshot sizes");
    static_assert(ParamSnapshot::kSteps == Rhythm::kMaxSteps && kExSlots <= Move::kSlots, "snapshot sizes");
    s.global.voices = getInt(kVoices); s.global.unison = getInt(kUnison); s.global.quality = getInt(kQuality);
    s.global.master = pv(kMaster);
    {
        ParamSnapshot::Colour& c = s.colour;
        c.fmtMix = pv(kFmtMix); c.vowel = pv(kVowel); c.fmtShift = pv(kFmtShift); c.resoMix = pv(kResoMix);
        c.resoDecay = pv(kResoDecay); c.resoBright = pv(kResoBright); c.vowelMove = pv(kVowelMove);
    }
    {
        ParamSnapshot::Grain& g = s.grain;
        g.mix = pv(kGrainMix); g.size = pv(kGrainSize); g.dens = pv(kGrainDens); g.pitch = getInt(kGrainPitch);
        g.spray = pv(kGrainSpray); g.spread = pv(kGrainSprd); g.rev = pv(kGrainRev); g.freeze = getBool(kGrainFrz);
    }
    s.loop.on = getBool(kLoopOn); s.loop.grain = pv(kLoopGrain);
    {
        ParamSnapshot::Osc& o = s.osc;
        o.wave1 = getInt(kOsc1Wave); o.morph1 = pv(kOsc1Morph); o.wave2 = getInt(kOsc2Wave); o.morph2 = pv(kOsc2Morph);
        o.oct1 = getInt(kOsc1Oct); o.semi1 = getInt(kOsc1Semi); o.fine1 = pv(kOsc1Fine);
        o.oct2 = getInt(kOsc2Oct); o.semi2 = getInt(kOsc2Semi); o.fine2 = pv(kOsc2Fine);
        o.sub = pv(kSubLevel); o.noise = pv(kNoiseLevel); o.noiseTone = pv(kNoiseTone);
        o.drift = pv(kDrift); o.wow = pv(kWow);
        o.detune = pv(kDetune); o.spread = pv(kSpread);
        o.pan1 = pv(kOsc1Pan); o.pan2 = pv(kOsc2Pan); o.level1 = pv(kOsc1Level); o.level2 = pv(kOsc2Level);
        o.subShape = getInt(kSubShape);
    }
    s.filter.cutoff = pv(kCutoff); s.filter.reso = pv(kReso);
    s.filter.lfoDepth = pv(kLfoDepth); s.filter.lfoRate = pv(kLfoRate);
    {
        ParamSnapshot::Amp& a = s.amp;
        a.attack = pv(kAttack); a.release = pv(kRelease); a.holdFade = pv(kHoldFade);
        a.decay = pv(kAmpDecay); a.sustain = pv(kAmpSus); a.atkCurve = pv(kAtkCurve); a.relCurve = pv(kRelCurve);
    }
    {
        ParamSnapshot::Fx& f = s.fx;
        f.lowCut = pv(kLowCut); f.air = pv(kAir); f.drive = pv(kDrive);
        f.ensMix = pv(kEnsMix); f.ensDepth = pv(kEnsDepth); f.dlyMix = pv(kDlyMix); f.revMix = pv(kRevMix);
        f.shimBlend = pv(kShimBlend); f.shimMode = getInt(kShimMode);
        f.dlySync = getBool(kDlySync); f.dlyDiv = getInt(kDlyDiv); f.dlyTime = pv(kDlyTime);
        f.dlyFb = pv(kDlyFb); f.dlyTone = pv(kDlyTone);
        f.freezeMode = getInt(kFreezeMode); f.freeze = getBool(kFreeze);
        f.revSize = pv(kRevSize); f.revPre = pv(kRevPre); f.revDamp = pv(kRevDamp);
        f.bloom = pv(kBloom); f.shimmer = pv(kShimmer);
        f.revMode = getInt(kRevMode); f.shimInt = getInt(kShimInt);
        f.dlyMode = getInt(kDlyMode); f.dlySat = pv(kDlySat); f.ensMode = getInt(kEnsMode);
        f.ppRatio = pv(kPpRatio);   // 1.80
    }
    s.strum.amt = pv(kStrumAmt); s.strum.mode = getInt(kStrumMode); s.strum.div = getInt(kStrumDiv);
    s.strum.poly = getInt(kStrumPoly); s.strum.ring = pv(kStrumRing);
    s.subh.div1 = getInt(kSubh1Div); s.subh.div2 = getInt(kSubh2Div); s.subh.lvl1 = pv(kSubh1Lvl); s.subh.lvl2 = pv(kSubh2Lvl);
    s.xfm.amt = pv(kXfmAmt); s.xfm.mode = getInt(kXfmMode); s.xfm.tone = pv(kXfmTone);
    s.filter.mode1 = getInt(kFltMode); s.filter.mode2 = getInt(kFlt2Mode); s.filter.route = getInt(kFltRoute);
    s.filter.f2Oct = pv(kFlt2Oct); s.filter.f2Reso = pv(kFlt2Reso); s.filter.fm = pv(kFltFm);
    {
        ParamSnapshot::Evo& e = s.evo;
        e.speed = pv(kEvoSpeed); e.depth = pv(kEvoDepth); e.randomness = pv(kRandomness);
        e.stability = pv(kStability); e.movement = pv(kMovement); e.variation = pv(kVariation);
        e.freeze = getBool(kEvoFreeze);
        e.orbitLen = getInt(kOrbitLen); e.orbit = getBool(kOrbit); e.orbSync = getBool(kOrbSync); e.orbDiv = getInt(kOrbDiv);
    }
    {
        ParamSnapshot::Harmony& h = s.harm;
        h.droneVox = getInt(kDroneVox); h.voicing = getInt(kVoicing); h.chordOct = getInt(kChordOct);
        h.chordLvl = pv(kChordLvl); h.root = getInt(kRoot); h.scale = getInt(kScale); h.harmDrift = pv(kHarmDrift);
        h.tuning = getInt(kTuning); h.planet = getInt(kPlanet); h.bedFrom = getInt(kBedFrom);
    }
    {
        ParamSnapshot::Strings& t = s.strings;
        t.mix = pv(kStrMix); t.decay = pv(kStrDecay); t.bright = pv(kStrBright); t.spread = pv(kStrSpread);
        t.range = getInt(kStrRange); t.detune = pv(kStrDetune);
    }
    {
        ParamSnapshot::Texture& t = s.tex;
        t.mix = pv(kTexMix); t.slot = getInt(kTexSlot); t.pitch = getInt(kTexPitch); t.scan = pv(kTexScan);
        t.pos = pv(kTexPos); t.grain = pv(kTexGrain); t.tone = pv(kTexTone); t.width = pv(kTexWidth);
    }
    {
        ParamSnapshot::Water& w = s.water;
        w.on = getBool(kWaterOn); w.level = pv(kWaterLvl); w.scene = getInt(kWaterScene); w.depth = pv(kWaterDepth);
        w.dropDens = pv(kDropDens); w.dropNotes = getInt(kDropNotes); w.sceneAmt = pv(kSceneAmt);
        w.bed = getInt(kWaterBed); w.bedLvl = pv(kBedLvl); w.waves = pv(kWaves); w.wavePer = pv(kWavePer);
        w.sync = getInt(kWaterSync);
        w.abyss = pv(kAbyss); w.sonar = pv(kSonar); w.submerge = pv(kSubmerge); w.width = pv(kWaterWidth);
    }
    {
        ParamSnapshot::Cosmos& c = s.cosmos;
        c.on = getBool(kCosmosOn); c.level = pv(kCosLvl); c.key = pv(kCosKey); c.width = pv(kCosWidth);
        c.whistlers = pv(kWhistlers); c.whisFall = pv(kWhisFall); c.magChorus = pv(kMagChorus);
        c.chorusRise = pv(kChorusRise); c.pulsar = pv(kPulsar); c.pulsarRate = getInt(kPulsarRate);
        c.pulsarTone = pv(kPulsarTone); c.hiss = pv(kCosHiss); c.stat = pv(kCosStatic); c.tone = pv(kCosTone);
    }
    {
        ParamSnapshot::City& c = s.city;
        c.on = getBool(kCityOn); c.level = pv(kCityLvl); c.scene = getInt(kCityScene); c.tone = pv(kCityTone);
        c.evtRate = pv(kEvtRate); c.evtMix = pv(kEvtMix); c.dist = pv(kCityDist); c.width = pv(kCityWidth);
    }
    {
        ParamSnapshot::Sky& k = s.sky;
        k.endless = pv(kEndless); k.endDir = getInt(kEndDir); k.endTime = pv(kEndTime); k.endMode = getInt(kEndMode);
        k.satellite = pv(kSatellite); k.satPace = pv(kSatPace); k.satGlide = pv(kSatGlide); k.satRange = getInt(kSatRange);
    }
    {
        ParamSnapshot::FiltEnv& f = s.fenv;
        f.amt = pv(kFenvAmt); f.sus = pv(kFenvSus); f.bite = pv(kEnvBite); f.velBright = pv(kVelBright);
        f.keyTrack = pv(kKeyTrack); f.atk = pv(kFenvAtk); f.fall = pv(kFenvFall); f.vlfoDelay = pv(kVlfoDelay);
    }
    s.mood.drone = pv(kDrone); s.mood.space = pv(kSpace); s.mood.dream = pv(kDream); s.mood.memory = pv(kMemory);
    {
        ParamSnapshot::Mod& m = s.mod;
        for (int i = 0; i < Move::kLfos; ++i)
        {
            m.lfoShape[i] = getInt(kLfo1Shape + 2 * i);
            m.lfoSync[i] = getBool(kLfo1Sync + 2 * i);
            m.lfoRate[i] = pv(kLfo1Shape + 2 * i + 1);
            m.lfoDiv[i] = getInt(kLfo1Div + 2 * i);
        }
        for (int k = 0; k < Move::kSlots; ++k)
        {
            m.slotSrc[k] = getInt(kM1Src + 3 * k);
            m.slotDst[k] = getInt(kM1Src + 3 * k + 1);
            m.slotAmt[k] = pv(kM1Src + 3 * k + 2);
        }
        m.exSlot = exSlot_.load(std::memory_order_relaxed);
        m.exLfo = 0; m.exAmt = 0.0f; m.exRate = 0.0f;
        if (m.exSlot >= 1 && m.exSlot <= kExSlots)
        {
            m.exLfo = exLfo_.load(std::memory_order_relaxed);
            m.exAmt = get(kM1Src + 3 * m.exSlot - 1);
            m.exRate = get(kLfo1Shape + 2 * m.exLfo + 1);
        }
        m.xyX = pv(kXyX); m.xyY = pv(kXyY);
        m.tideBars = getInt(kTideBars); m.tideTime = pv(kTideTime);
        m.chaosRate = pv(kChaosRate); m.walkRate = pv(kWalkRate); m.followTime = pv(kFollowTime);
        m.followGain = pv(kFollowGain); m.vlfoRate = pv(kVlfoRate); m.vlfoShape = getInt(kVlfoShape);
        m.gravity = pv(kGravity); m.gravRate = pv(kGravRate); m.flySrc = getInt(kFlySrc); m.flyNote = getInt(kFlyNote);
        for (int r = 0; r < 4; ++r) { m.exDst[r] = getInt(kPrsDst1 + 2 * r); m.exDepth[r] = pv(kPrsDst1 + 2 * r + 1); }
        for (int k = 0; k < 4; ++k)
        {
            m.macro[k] = pv(kMacro1 + k);
            for (int r = 0; r < 3; ++r)
            {
                m.macDst[k][r] = getInt(kMac1DstA + 6 * k + 2 * r);
                m.macAmt[k][r] = pv(kMac1DstA + 6 * k + 2 * r + 1);
            }
        }
        m.prsGlide = pv(kPrsGlide); m.prsCurve = getInt(kPrsCurve);
    }
    s.bin.on = getBool(kBinOn); s.bin.depth = pv(kBinDepth);
    s.prog.pat = getInt(kProgPat); s.prog.mode = getInt(kProgMode); s.prog.bars = getInt(kProgBars); s.prog.glide = pv(kProgGlide);
    {
        ParamSnapshot::Rhythm& r = s.rhythm;
        r.stepDiv = getInt(kStepDiv); r.steps = getInt(kSteps);
        r.swing = pv(kSwing); r.chance = pv(kStepChance); r.human = pv(kHuman);
        for (int k = 0; k < Rhythm::kMaxSteps; ++k) r.lvl[k] = pv(kStepLvl1 + k);
        r.eucStars = getInt(kEucStars); r.eucDrops = getInt(kEucDrops); r.eucSparks = getInt(kEucSparks);
        r.eucRotate = getInt(kEucRotate); r.seqGlide = pv(kSeqGlide); r.eucPulsar = getInt(kEucPulsar);
        r.arpPat = getInt(kArpPat); r.ratchet = pv(kRatchet); r.arpChance = pv(kArpChance); r.accent = pv(kAccent);
    }
    {
        ParamSnapshot::Stars& t = s.stars;
        t.on = getBool(kStarOn); t.level = pv(kStarLvl); t.dens = pv(kStarDens); t.len = pv(kStarLen);
        t.sync = getInt(kStarSync); t.div = getInt(kStarDiv); t.rate = pv(kStarRate); t.mode = getInt(kStarMode);
        t.range = getInt(kStarRange); t.oct = getInt(kStarOct); t.tone = pv(kStarTone); t.width = pv(kStarWidth);
    }
    s.bh.horizon = pv(kHorizon); s.bh.redshift = pv(kRedshift); s.bh.fallTime = pv(kFallTime); s.bh.sparks = pv(kSparks);
    s.hold.hold = getBool(kHold); s.hold.mode = getInt(kHoldMode); s.hold.releaseBtn = getBool(kReleaseBtn);
    s.buttons.capture = getBool(kCapture); s.buttons.recall = getBool(kRecall); s.buttons.reEvolve = getBool(kReEvolve);
    s.buttons.fly = getBool(kFlyBtn); s.buttons.collapse = getBool(kCollapse);
    fillBus(s.bus);
}

// The bus group alone: at the start of the block (fillSnapshot()) and again after the block's events (processBlock(),
// reset()), where the bus stages act.
inline void Nebula::fillBus(ParamSnapshot::Bus& b) const
{
    b.monoBass = pv(kMonoBass); b.monoFreq = pv(kMonoFreq);
    b.pulse = pv(kPulseAmt); b.pulseWidth = pv(kPulseWidth);
    b.pulseDiv = getInt(kPulseDiv); b.pulseShape = getInt(kPulseShape); b.pulsePoly = getInt(kPulsePoly);
    b.stepGate = pv(kStepGate); b.duck = pv(kDuck);
    b.stepShape = getInt(kStepShape); b.duckDiv = getInt(kDuckDiv); b.duckShape = getInt(kDuckShape);
    b.revMode = getInt(kRevMode);
    b.loopLvl = pv(kLoopLvl); b.loopSpeed = pv(kLoopSpeed); b.loopBars = getInt(kLoopBars);
    b.loopOn = getBool(kLoopOn); b.loopRec = getBool(kLoopRec); b.loopRev = getBool(kLoopRev);
}

#endif // NEBULA_PARAMS_DEFS
