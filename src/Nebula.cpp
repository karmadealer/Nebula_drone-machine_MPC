// Nebula - ambient drone machine for the MPC, by KD.
//
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
//
// PHASE 1: core drone engine, Hold system, filter/envelope, FX chain, 4 starter programs.
// Parameter ids and order are PERMANENT; new parameters are appended at the end of the enum.
//
// Source layout (1.12.4): this file holds the class (parameters, member data, declarations) and
// prepare / reset / process; the other member functions are in NebulaSetup.h, NebulaState.h,
// NebulaControls.h, NebulaModulation.h and NebulaVoices.h, included at the end of this file.
//
// Signal flow
//   Voice (max 8, "Voices" limits how many sound):
//     Osc1 (morph Sine>Tri>Saw>Square, unison 1-7) + Osc2 (same) + Sub sine (-1 oct of Osc1)
//     pitch = note + octave/semi/fine + Drift (slow random walk per voice) + Wow (tape wobble)
//     -> stereo SVF low-pass (cutoff + slow filter LFO) -> amp ADSR x velocity (1.35: Decay /
//        Sustain and Atk / Rel Curve; the defaults are the 1.34 attack-release envelope)
//   Noise layer: white noise -> band-pass (Noise Tone) x level x sum of voice envelopes
//   Bus: Low Cut (high-pass 20-200 Hz) -> Air (high shelf) -> Colour (1.10, off by default)
//        -> Grain cloud (1.15, off by default) -> Sympathetic strings (1.18, off by default)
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
//
// 1.13 TEMPO SYNC (params appended after Out L / Out R): LFOn Sync On = one LFO cycle per LFOn
//   Div of the MPC tempo (120 BPM if none); while the transport plays the phase is the song
//   position over the division (modTick, 32-sample grid: block-size independent, the same bar
//   gives the same value), a start / locate / loop glides like a recall; stopped it runs on at
//   the tempo from where it is. Orbit Sync On = one evolution segment per Orbit Div bars (instead
//   of Evo Speed); with Orbit on, a whole number of segments per orbit. Every program sets Sync
//   Off (parameterChanged). All Off (default) = bit-exact 1.12.4. Schema < 13 loads Sync Off.
//
// 1.14 PROGRAM MORPH (NebulaMorph.h; params appended after Orbit Div): Morph Target = a factory
//   program (B), Morph = 0..100 % from the knob values (A, never written) towards it. Readers of
//   continuous parameters use pv() (= get() while Morph is 0: bit-exact 1.13.3); discrete ones
//   stay A. Morph glides on the 128 grid (0.5 s full range; a target change crossfades); while it
//   moves, process() runs the block in pieces that end on that grid. Not program values (a
//   program change keeps them). Schema < 14 loads Morph 0.
//
// 1.15 GRAIN (NebulaGrain.h; params appended after Morph): a granular cloud fed from the drone
//   itself. The bus after Colour is recorded (mono) into a >= 3 s circular buffer; grains (Hann
//   window, Grain Size 20-500 ms, Density 1-40 / s, Grain Pitch 0 / +12 / +7 / -12 st or a random
//   one of these, Spray = up to 1 s further back, Reverse = share played backwards, Grain Spread
//   = stereo pan) are mixed back equal-power by Grain Mix before the tape. Grain Freeze stops the
//   recording (the cloud keeps playing what is held). Pool: Eco 12, Normal 32, High 48 grains.
//   Skipped entirely while Grain Mix is 0 (default = bit-exact 1.14). Programs 40-43 (GRN) use it;
//   their Grain values are applied with the Colour ones. Not in MUTATE (1.19: mod destinations).
//   Continuous Grain params morph; Grain Pitch / Grain Freeze stay A. Schema < 15 loads Grain off.
//
// 1.16 SPECTRAL FREEZE (NebulaSpectral.h; Freeze Mode appended after Grain Freeze): Freeze Mode
//   Classic = the reverb freeze above (default, bit-exact 1.15). Spectral = Freeze captures the
//   magnitude spectrum of the reverb's wet output (3 frames, 0.37 s) and resynthesises it endlessly
//   with random phases (STFT overlap-add, FFT 8192 / Eco 4096 at 44.1-48 kHz): no loop, so no slow
//   beat or fade. The live reverb keeps running underneath (inputs keep entering it); the spectral
//   layer glides in over 0.6 s, and Freeze off glides the live reverb back while the spectral layer
//   decays like a tail (Rev Size decay time). Not a program value (like Quality: a program change
//   keeps it); not morphed (discrete); zero cost unless Spectral is frozen. Schema < 16 loads Classic.
//
// 1.18 SYMPATHETIC STRINGS (NebulaStrings.h; 6 params appended after Freeze Mode): a bank of
//   Karplus-Strong strings (Eco 6 / Normal 12 / High 16) tuned to the Harmony Root / Scale (Free =
//   root, 2nd, 4th, 5th) and tuning (Equal / Just / Cosmic), from the root in octave 3 up over Str
//   Range (1-3 octaves). The drone excites them through the bus (after Grain, before the tape): a
//   string rings only where the drone has energy at its pitch or a partial, and keeps ringing for
//   Str Decay (T60 1-30 s). Each loop: integer delay + Thiran fractional allpass + dispersion
//   allpass (stiff-string partials) + loss low-pass (Str Bright) + loop gain < 1. Str Spread =
//   stereo spread of the bank, Str Detune = fixed per-string mistuning up to +-12 ct.
//   Unlike the Colour Reso (6 combs in one octave on the pitch classes being PLAYED, decay <= 12 s),
//   the strings are fixed on the SCALE across octaves (they answer the drone sympathetically,
//   including notes nobody plays), stiff and longer-ringing, and spread in stereo.
//   Skipped entirely while Str Mix is 0 (default = bit-exact 1.16). Programs 44-46 (SYM) use it;
//   their values are applied with the Colour ones. Not in MUTATE (1.19: mod destinations).
//   Continuous Str params morph; Str Range stays A. Schema < 17 loads Strings off.
//
// 1.19 GRAIN / STRINGS MODULATION (no new parameter; schema stays 17): seven destinations appended
//   at the end of the mod-matrix / Express Dest lists (Move::kGrainMix .. kStrBright: Grn Mix / Size /
//   Dens / Spry, Str Mix / Dcy / Brt). Their slewed values (modCur_) are stored per FX tick in
//   grainRing_ / strRing_ (like colRing_) and read by the stages when they latch on the 128 grid:
//   Mix / Spray / Bright + 0.6 x mod, Size / Dens / Decay x 2^(2 x mod), clamped to the knob ranges.
//   No route = offsets 0 = the 1.18 arithmetic (bit-exact). A route to Grn Mix / Str Mix runs its
//   stage at Mix 0 (modOn). Old projects keep their plain index; soundHash() hashes the 1.18
//   normalisation of the slot destinations so captures stay Exact. Programs 47-49 use them.
//
// 1.20 TEXTURE SOURCE (NebulaTexture.h; 8 params appended after Str Detune): WAV textures from
//   Content/Textures/ (the first 8 by name = Texture slots 1-8; 5 factory ones rendered by
//   make_textures.py) played PER VOICE by two smoothly windowed read heads half a grain apart: pitched
//   to the key (Tex Pitch Key -12 / Key / Key +12 / Fixed), each grain (Tex Grain) starting at
//   Tex Pos + a scan position that moves at Tex Scan^2 x real time (0 = frozen texture) + a fixed
//   per-note offset + a small jitter. Mixed with the oscillators BEFORE the voice filter and amp
//   envelope (equal power: osc x sqrt(1 - Mix) + texture x sqrt(Mix)), so Cutoff, Attack / Release and Hold apply
//   to it. Tex Tone = tilt, Tex Width = stereo width (mono files: right channel read elsewhere in
//   the loop). Files are decoded / resampled / loop-crossfaded / level-matched in prepare() only;
//   empty slots and a project's missing file play a built-in generated texture. The state stores
//   the slot AND the file name (schema 18): a project finds its file again when the slots moved.
//   Per voice (not one bus layer) because a chord then plays the texture on every note, through
//   the same filter / envelope, for about the cost of one more oscillator pair per voice.
//   Skipped entirely while Tex Mix is 0 (default = bit-exact 1.19). Programs 50-52 (TEX) use it;
//   their values are applied with the Colour ones. Continuous Tex params morph; Texture and Tex
//   Pitch stay A. Not in MUTATE, not a mod destination. Schema < 18 loads Texture off.
//
// 1.23 MUTATE HISTORY (MUT BACK / MUT FWD, appended after Water Width): every MUTATE press that
//   changes something stores the normalised values of all parameters before and after it (last 8).
//   MUT BACK sets the parameters that press changed back to their values before it, MUT FWD sets
//   them to the values after it (the other parameters, and any later edit of an untouched one, stay).
//   A new MUTATE after BACK drops the redo steps. On the UI thread like MUTATE (thread-safe writes,
//   requestDisplayUpdate), in the same mutating_ guard. The press counter is not rewound: a MUTATE
//   after BACK continues the sequence (a new variation; FWD brings back the undone one), so the
//   saved counter still gives the same parameters after a reload. The history is saved with the
//   project (extra state v20); a program change clears it. Loading a project, a program or an old
//   project never counts as a press. Not in the sound: the sound only changes through the
//   parameters it writes.
//
// 1.24 MUTATE LOCKS (Lock Osc / Lock Filter / Lock FX / Lock Mod, appended after MUT FWD): a lock
//   that is On makes MUTATE skip that family (Mutate Harm still decides Root / Scale / Tuning /
//   Voicing / Chord Oct / Harm Drift). Every random number is a hash of (press, parameter, salt),
//   so a skipped family does not change what the other families get: with every lock Off a press
//   gives exactly the 1.23 parameters. Locks are user settings, not sound: not in programs (a
//   program change keeps them), not in CAPTURE, not in Morph; saved with the project.
//
// 1.25 MONO BASS (Mono Bass / Mono Freq, appended after the locks): mid / side on the master after
//   the reverb mix; the side goes through a 24 dB / oct high-pass at Mono Freq (NebulaMono.h), so
//   the lows are mono. On / Off crossfades in 20 ms; Off and faded out skips the stage (output bit
//   for bit 1.24). First of the "late" sound parameters (kLateFirst..): every factory program sets
//   them (lateProg_, default off), Morph glides Mono Freq, older projects load with them off.
//
// 1.26 PULSE (Pulse / Pulse Div / Pulse Shape / Pulse Width, late parameters): a tempo-synced gate
//   on the drone bus before the FX (NebulaPulse.h), so delay and reverb ring through the gaps.
//   Locked to the song position while the MPC plays, free at the MPC tempo (120 BPM if none) when
//   stopped. 2 ms gain glide, 20 ms Amt glide: no clicks. Pulse 0 and faded out skips the stage
//   (output bit for bit 1.25).
//
// 1.27 STRUM (Strum / Strum Mode / Strum Div / Strum Ring, late parameters): the chord tones of
//   Drone Voices play one at a time in a slow arpeggio (Up / Down / Up/Down / Random, sorted by
//   pitch) while the drone itself (Osc 1 / 2, sub, layers) keeps sounding. Each step restarts that
//   tone's envelope; it rings for Strum Ring (% of a step) and the others sit at 1 - Strum. Step
//   clock like Pulse: song position while the MPC plays, free at the MPC tempo when stopped.
//   Chunk-rate gains (the render already ramps them over each 32-sample chunk), 5 ms smoothing,
//   20 ms Strum glide. Strum 0 and faded out leaves the chord-tone gains untouched (bit for bit 1.26).
//
// 1.31 MULTIMODE FILTER (6 late parameters): Flt Mode LP / BP / HP / Notch / Comb for the voice
//   filter, a second filter (Flt2 Mode / Offset / Reso) in series or parallel (Flt Route), and Flt
//   FM (audio-rate cutoff modulation at the osc 1 pitch). LP + Flt2 Off + FM 0 = 1.30 bit for bit.
//
// 1.32 SHIMMER (Shim Blend / Shim Mode, late parameters): Shim Intvl now also sets the Classic
//   shimmer (when Rev Mode is Classic; before 1.32 Classic was always +12), Shim Blend adds a second
//   shimmer voice a fifth above the interval, Shim Mode Reverse reads the shimmer backwards (long
//   grains: reverse cascades), Swell ducks the reverb input and the shimmer at every new note and lets
//   them bloom back. Default (+12, 0, Normal) = 1.31 bit for bit; 1.31 projects with Classic load +12.
//
// 1.33 SUBHARMONICS + POLYRHYTHMS (6 late parameters): per voice a subharmonic of Osc 1 (Sub1 Div
//   / 2 .. / 16, Sub1 Level) and one of Osc 2 (Sub2 ...), in their oscillator's shape, mono into the
//   voice filter (Subharmonicon-like undertones; low divisions become rhythmic). Pulse Poly / Strum
//   Poly: N steps in the time of M divisions (3:2, 4:3, 5:4, ...), so Pulse, Strum and the stars can
//   run in polyrhythm. Levels 0 and 1:1 = 1.32 bit for bit.
//
// 1.34 CROSS FM (Cross FM / XFM Mode / XFM Tone, late parameters): the drone modulates itself, like
//   the cross-modulated voice pairs of an 8-voice drone organ. Each voice's oscillator sum (mono,
//   low-passed by XFM Tone) phase-modulates the unison oscillators of another voice, one 32-sample
//   chunk later (block-size independent): Pairs = voices sorted by pitch modulate each other two by
//   two, Chain = each voice is modulated by the next one up (the top by the lowest), Self = inside
//   every voice Osc 2 modulates Osc 1 (no delay). A voice without a partner modulates itself (Self).
//   Phase modulation is bounded (the oscillator levels never change), so even full feedback cannot
//   run away. Cross FM 0 = 1.33 bit for bit.
//
// 1.35 AMP ENVELOPE (Amp Decay / Sustain / Atk Curve / Rel Curve, NebulaEnv.h): defaults = 1.34.
//
// 1.36 THE GAPS CLOSED: Water Sync (late parameter; the tuned water events on a tempo grid, the
//   song position decides while playing), the water clock in CAPTURE / RECALL and the project
//   (schema 30, kPubWater), 8 mod / Express destinations appended (Move::kVowel .. kStrum, applied
//   by applyExtMod() on the control grid, Colour through Colour::Tick, Pulse through pulseRing_),
//   and MUTATE over Texture / Water / Mono Freq / Pulse / Strum while each is on (never switching
//   one on or off; Lock Osc / FX / FX / Mod / Mod). Off / unused = 1.35 bit for bit.
//
// 1.37 MOD SOURCES: Chaos (Lorenz x), Walk (reflected random walk), Follow (synth-bus envelope) and
//   Vox LFO (per voice for Pitch) appended to the Src lists (Move::kSrcChaos ..), six late settings;
//   sourceTick() runs each only while a route uses it. Unused = 1.36 bit for bit.
//
// 1.38 MACROS: Macro 1-4 (late, 0 by default) with three routes each to any mod destination
//   (Mac<n> Dest / Amt A-C), summed in modTick() like Express and slewed with the matrix. Macro 0 =
//   1.37 bit for bit, routes or not.
//
// 1.39 CHORD PROGRESSION (Chord Prog / Prog Bars / Prog Glide, late): progTick() steps through scale
//   degrees every Prog Bars (song position while playing, its own tempo clock when stopped) and
//   glides progCents_ (added to every voice's pitch, the Colour resonator follows). Off = 1.38.
//
// 1.40 LOOPER (NebulaLoop.h, after Colour, before Grain): LOOP REC / Loop On record 1-16 bars of the
//   bus (on the bar while playing) into a 32 s buffer (64 s since 1.43) allocated in prepare(), played back with
//   varispeed / reverse; Loop Grain opens the cloud while Loop is On. Loop / LOOP REC are kept on a
//   program change; the take is not saved. Off with no take = 1.39 bit for bit.
//
// 1.41 BINAURAL (Binaural / 3D Depth): the movement stage pans as azimuths for headphones (ITD from
//   Woodworth's spherical head, a head-shadow low-pass and level difference on the far ear; binTick()
//   per chunk, ramped in the render). Off = the 1.40 movement stage unchanged.
//
// 1.42 DIATONIC PROGRESSION (Prog Mode, late): Parallel (default) moves the whole drone by the degree's
//   interval (the 1.39 sound). Diatonic moves every tone - the played / held notes, the Drone Voices
//   chord tones and the Harmonic Drift tones - by the same number of SCALE steps, so the chord quality
//   follows the degree (I-vi in C major: C E G -> A C E). Notes outside the scale move with the scale
//   note below them. On top of progCents_ (the root's shift) each voice glides v.dia and each chord tone
//   s.dia in Prog Glide; a new note or tone starts at its target. With Just / Cosmic tuning the moved
//   notes are just to the Root again. Stars and water take the moved pitch classes. Parallel = 1.41.
//
// 1.43 LOOPER, LONGER: the take is stored as int16 (+-4.0 = full scale of the 16 bits, rounded, no
//   dither: NebulaLoop.h explains why), so 64 s fit in the memory 32 s of floats took. The buffer is
//   still allocated in prepare() for every instance (screen / Q-Link writes come on the audio thread;
//   the MPC wants no large allocations at run time). Off / no take = 1.42 bit for bit.
//
// 1.44 SOURCES IN CAPTURE / RECALL: the Lorenz point of Chaos, the Walk value, its smoothing and step
//   counter, and the Vox LFO phase (SrcState) are captured with the LFO phases and restored by RECALL,
//   so the moment replays exactly; the project keeps them live and captured (extra state v37). A
//   1.37-1.43 project has no SrcState: it loads as before and its RECALL leaves the sources running.
//   Follow has no state of its own (it follows the bus). Never captured / recalled = 1.43 bit for bit.
//
// 1.45 BINAURAL FRONT / BACK: Gravity's pan planet behind the listener on half of its orbit and a Flyby
//   receding after its closest point give a slewed rear amount (modTick, rearCur_); NebulaBinaural.h
//   turns it into a pinna-like high-shelf cut (6 -> 3 kHz, up to -9 dB x 3D Depth) on the mid signal.
//   Pan routes stay in front. Binaural Off, 3D Depth 0 or nothing behind = 1.44 bit for bit.
//
// 1.49 PERFORMANCE (CPU; every Quality mode bit for bit as 1.48): the multimode filter (1.31: BP / HP /
//   Notch, filter 2, route, Flt FM, the mode crossfade) runs all voices side by side like the low-pass
//   (renderFilterExtSb; the comb stays per voice); High runs the oversampled tape 128 samples at a time
//   (TapeHi::processBlock, vectorised across time) while Tape Drive is not ramping; the shimmer's
//   two-head shifters (Classic, Blend, Reverse) and the Lush heads read their lines without the clamps
//   their delays never reach. CPU GUARD (appended, default Off): the instance times its own process()
//   and, while the smoothed share of the block stays over the chosen budget (60 / 40 / 25 %), thins
//   itself one step at a time - Unison 5, 3, then Unison 2 + 6 voices, Unison 1 + 4 voices (new notes)
//   - through the same unison gain glide as Eco (no click); it steps back after the load has stayed
//   under half the budget for 4 s (8 s, 16 s ... if it had to thin again soon after). Off, or On and
//   never over budget = 1.48 bit for bit. Never saved: a project reloads unthinned.
//
// 1.53 BLACK HOLE (Horizon / COLLAPSE / Redshift / Fall Time, appended after CPU Guard; NebulaBlackHole.h,
//   bhTick / bhApply in NebulaControls.h): the effective horizon h = Horizon + mod routes (Move::kHorizon,
//   appended), pulled to 1 by COLLAPSE over Fall Time and bounced back by a second press, glided ~0.1 s on the
//   32-sample grid. readParams() keeps the values it read in bhBase_; bhApply() derives from them at every
//   control tick: time dilation (LFO / evolution / mod LFO / Gravity / Vox LFO / drift / wow / free star clock
//   x (1 - 0.96 h^2), echo time x (1 + h^2)), darkening (cutoff, Air, damping), spaghettification (Detune,
//   Spread, Grain spread / spray), the event horizon (Spectral Freeze from 90 %, wetter mix). bhCents_ (Redshift
//   x smoothstep(h), glided ~0.3 s) is added to every pitch (voices, chord tones, subs, texture, Colour
//   resonator, stars, new water notes, strings). The bus layers (darkening low-pass, accretion disk, Hawking
//   sparks) render after Water. h = 0 with nothing left: bhTick() is not called, no layer runs, every value is
//   readParams()'s own (multiplications by 1 / additions of 0 on the way out): the 1.52 sound bit for bit.
//
// 1.55 MORE TARGETS (no new parameter): 14 mod / macro / Express destinations appended after Horizon
//   (Move::kXfm .. kShimMd: Cross FM, XFM Tone, Sub1 / Sub2 Lvl, Sub Div, Amp Sus, Atk / Rel Crv, Flt Mode,
//   F2 Mode, F2 Ofs, Flt FM, Shm Blnd, Shm Mode), applied by apply155() (NebulaControls.h) from applyExtMod()
//   only while a route uses one (ext155_; else bit-exact 1.54); the stepped ones with hysteresis and only at
//   click-free moments. MUTATE moves Cross FM / subharmonics (Lock Osc), filter modes / filter 2 / Flt FM
//   (Lock Filter), Shim Blend / Mode (Lock FX) while in use, and the envelope's shape (Lock Mod).
//
// 1.56 CHORD PROG MOVES THE KEY LAYERS (no new parameter): with Prog Mode Parallel, progLay_ (glided like
//   progCents_, equal to it in Parallel) moves the Constellation stars (ringing ones glide with the drone,
//   new ones start on the glide), the sympathetic Strings (strings_.shiftT = redshift + progLay_: they glide
//   on their 128 grid, no restart while a 128-sample step stays under 30 ct) and the Hawking sparks; Water's
//   new tuned events take the chord's target (progLayT_), ringing ones keep their pitch. Diatonic: the layers
//   keep their 1.42 behaviour (stars / water take the moved pitch classes, the strings stay on the scale,
//   which holds every diatonic chord). Chord Prog Off, or stars / water / strings off = 1.55 bit for bit.
//
// 1.57 XY PAD (XY X / XY Y, appended after Fall Time; schema 41): two positions 0..100 % drawn as a touch pad
//   on the HORIZON page (column 2). They are mod-matrix sources 12 / 13 (appended: Move::kSrcXyX / kSrcXyY),
//   glided ~80 ms in modTick(); what they move is the program's mod routes: every factory program puts
//   XY X and XY Y in its last two free slots (prog(): BHL X -> Horizon at its Macro 1 amount, the others
//   X -> Cutoff in the direction of their Macro 1 tone, Y -> Rev Send). At rest (0 %, the default, a
//   program change, an old project) a route adds exactly 0 and Cutoff / Rev Send / Horizon routes open no
//   stage: 1.56 bit for bit. MUTATE leaves the positions and their routes alone.
//
// 1.59 SPARKS (appended after XY Y; schema 42): how many Hawking sparks the Black Hole throws out, 0..100 %.
//   bhTick(): a = Sparks; sparks start at Horizon 0.35 + 0.5 (1 - a) and reach 2.5 a^1.32 per second at the
//   horizon (50 % = from 60 %, up to 1 / s; 100 % = the 1.53..1.58 density, from 35 %, 2.5 / s, bit for bit);
//   their level x (0.8 + 0.2 a); the white-hole burst throws ceil(3 a) sparks (3 at 100 %, none at 0).
//   0 = no new spark. Default 50 %; every factory program 50 % except BHL Hawking Sparks (100 %); projects
//   saved before 1.59 load 50 %. A program value (morphs), not a mod destination; MUTATE leaves it alone.
//
// 1.68 DST (no new parameter; schema 50): one destination list for mod slots, macros and Express. POWER keeps
//   index 41 (the 1.65 Express choice) and becomes a mod-slot / macro destination too (modTick() adds the slewed
//   route sum to the gesture); then Amp Atk, Amp Rel, FEnv Atk (x 2^(4 m)), Drive, City Lvl, Evt Rate and Distance
//   (+0.6 m), applied by apply168() only while a route uses one (ext168_; else bit-exact 1.67). A scene and the
//   MUTATE history store normalised values: loadExtraState() maps a destination saved before schema 50 from the
//   41- (Express 42-) choice list. 12 DST programs (after TOUR) play the 1.65-1.67 brass voice, effects and City;
//   their macros are Swell / Rain / Power / City and their XY pad X swell, Y rain.
//
// 1.22.2 CPU (same output bit for bit, NebulaSimd.h): on arm64 the phase accumulators of the
//   oscillators (unison, chord tones, sub) run four per NEON register, several registers side by
//   side, and the voices' low-pass filters run after the voice loop two voices per register
//   (VoiceLP::run); a voice in Sustain computes its envelope gain once per chunk. arm32 keeps the
//   1.22.1 scalar code; NEBULA_SCALAR forces it anywhere.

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
#include "NebulaMorph.h"
#include "NebulaGrain.h"
#include "NebulaSpectral.h"
#include "NebulaStrings.h"
#include "NebulaTexture.h"
#include "NebulaWater.h"        // 1.22: Water stage
#include "NebulaMono.h"         // 1.25: Mono Bass
#include "NebulaPulse.h"        // 1.26: Pulse
#include "NebulaRhythm.h"       // 1.61: step gate, ducking, Euclidean layers, Steps source
#include "NebulaCosmos.h"       // 1.62: Cosmos stage (whistlers, chorus, pulsar, hiss, static)
#include "NebulaSky.h"          // 1.64: Endless (Shepard-Risset) and Satellite (slow melodic line)
#include "NebulaCity.h"         // 1.67: City stage (street beds and events)
#include "NebulaEnv.h"          // 1.35: amp envelope (Decay / Sustain / curves)
#include "NebulaLoop.h"         // 1.40: looper / resampler
#include "NebulaBinaural.h"     // 1.41 binaural space (1.44: a shared header)
#include "NebulaSources.h"      // 1.37 Chaos / Walk maths (1.44: a shared header)
#include "NebulaBlackHole.h"    // 1.53 Black Hole layers (darkening, accretion disk, Hawking sparks)
#include "NebulaSounds.h"       // 1.73: the SOUNDS page (programs by type)
#include "NebulaDuoLead.h"      // 1.75 DUO: progressions, Follow, pairs
#include "NebulaText.h"         // 1.21: talking value texts (formatValue only)

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <utility>

using namespace mpc::dsp;
using namespace nebula;

// 1.12.2: the voice low-pass. The same arithmetic as mpc::dsp::SVF (set(), processAll(), the
// low-pass output, drive 1: voices never set a drive), but the coefficients can be computed
// once and copied: every voice and both channels get the same cutoff and resonance at a control
// tick, so the tan() runs once per tick instead of twice per voice. Bit-identical to SVF.
struct VoiceLPCoeffs { float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, g = 0.0f, k = 2.0f; };   // 1.31: + g, k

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
        c.g = g; c.k = k;   // 1.31: for the other outputs and Flt FM (the low-pass ignores them)
        return c;
    }
    void set(const VoiceLPCoeffs& c) { c_ = c; }
    const VoiceLPCoeffs& get() const { return c_; }
    void reset() { ic1eq_ = ic2eq_ = 0.0f; }
    // 1.49: the two integrator states (the side-by-side multimode run, Nebula::renderFilterExtSb).
    float s1() const { return ic1eq_; }
    float s2() const { return ic2eq_; }
    void setState(float a, float b) { ic1eq_ = a; ic2eq_ = b; }
    // 1.31 multimode: one step of the same SVF with the given coefficients (FM: per sample), band
    // (v1) and low (v2) out; high = x - k v1 - v2, notch = x - k v1, normalised band = k v1.
    void step(float x, float a1, float a2, float a3, float& v1, float& v2)
    {
        const float v3 = x - ic2eq_;
        v1 = a1 * ic1eq_ + a2 * v3;
        v2 = ic2eq_ + a2 * ic1eq_ + a3 * v3;
        ic1eq_ = 2.0f * v1 - ic1eq_;
        ic2eq_ = 2.0f * v2 - ic2eq_;
    }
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

#if NEBULA_SIMD
    // 1.22.2 (CPU; same output bit for bit): m filters side by side, x[j] filtered in place over n
    // samples (= n calls of f[j]->process()). Four filters share one vector register (NEON on
    // arm64) and two registers run interleaved, so the core overlaps 8 recurrences
    // (one voice alone is a chain of dependent multiply-adds that waits on its own latency).
    // n <= kMaxRun. Two registers (8 filters = 4 voices) at a time: 2 x (3 coefficients + 2
    // states + 4 samples) + temporaries fit the 32 NEON registers (three would spill to the stack).
    static constexpr int kMaxRun = 32;
    static void run(VoiceLP* const* f, float* const* x, int m, int n)
    {
        int j = 0;
        for (; m - j > 4; j += 8) runG<2>(f + j, x + j, m - j < 8 ? m - j : 8, n);
        if (m - j > 0) runG<1>(f + j, x + j, m - j, n);
    }
#endif

private:
#if NEBULA_SIMD
    template <int G>
    static void runG(VoiceLP* const* f, float* const* x, int m, int n)
    {
        using nebula::F4; using nebula::f4load; using nebula::f4store; using nebula::f4transpose;
        constexpr int L = 4 * G;
        alignas(16) float a1[L], a2[L], a3[L], s1[L], s2[L];
        // Unused lanes: a filter with a2 = a3 = 0 on a silent pad (it stays silent: no branches).
        float pad[kMaxRun] = {};
        float* xs[L];
        for (int j = 0; j < L; ++j)
        {
            const bool on = j < m;
            a1[j] = on ? f[j]->c_.a1 : 1.0f; a2[j] = on ? f[j]->c_.a2 : 0.0f; a3[j] = on ? f[j]->c_.a3 : 0.0f;
            s1[j] = on ? f[j]->ic1eq_ : 0.0f; s2[j] = on ? f[j]->ic2eq_ : 0.0f;
            xs[j] = on ? x[j] : pad;
        }
        F4 c1[G], c2[G], c3[G], ic1[G], ic2[G];
        for (int g = 0; g < G; ++g)
        {
            c1[g] = f4load(a1 + 4 * g); c2[g] = f4load(a2 + 4 * g); c3[g] = f4load(a3 + 4 * g);
            ic1[g] = f4load(s1 + 4 * g); ic2[g] = f4load(s2 + 4 * g);
        }
        int i = 0;
        for (; i + 4 <= n; i += 4)
        {
            F4 v[G][4];
            for (int g = 0; g < G; ++g)
            {
                for (int k = 0; k < 4; ++k) v[g][k] = f4load(xs[4 * g + k] + i);
                f4transpose(v[g][0], v[g][1], v[g][2], v[g][3]);   // v[g][k] = sample i + k of the 4 filters
            }
            for (int k = 0; k < 4; ++k)
                for (int g = 0; g < G; ++g)
                {
                    const F4 v3 = v[g][k] - ic2[g];
                    const F4 v1 = c1[g] * ic1[g] + c2[g] * v3;
                    const F4 v2 = ic2[g] + c2[g] * ic1[g] + c3[g] * v3;
                    ic1[g] = 2.0f * v1 - ic1[g];
                    ic2[g] = 2.0f * v2 - ic2[g];
                    v[g][k] = v2;
                }
            for (int g = 0; g < G; ++g)
            {
                f4transpose(v[g][0], v[g][1], v[g][2], v[g][3]);
                for (int k = 0; k < 4; ++k) f4store(xs[4 * g + k] + i, v[g][k]);
            }
        }
        for (; i < n; ++i)
        {
            alignas(16) float in[L];
            for (int j = 0; j < L; ++j) in[j] = xs[j][i];
            for (int g = 0; g < G; ++g)
            {
                const F4 v3 = f4load(in + 4 * g) - ic2[g];
                const F4 v1 = c1[g] * ic1[g] + c2[g] * v3;
                const F4 v2 = ic2[g] + c2[g] * ic1[g] + c3[g] * v3;
                ic1[g] = 2.0f * v1 - ic1[g];
                ic2[g] = 2.0f * v2 - ic2[g];
                f4store(in + 4 * g, v2);
            }
            for (int j = 0; j < m; ++j) xs[j][i] = in[j];
        }
        for (int g = 0; g < G; ++g) { f4store(s1 + 4 * g, ic1[g]); f4store(s2 + 4 * g, ic2[g]); }
        for (int j = 0; j < m; ++j) { f[j]->ic1eq_ = s1[j]; f[j]->ic2eq_ = s2[j]; }
    }
#endif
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
        // ---- 1.13 Tempo sync (default Off = free-running, bit-exact) ----
        kLfo1Sync, kLfo1Div,     // LFO n: Off = LFOn Rate in Hz / On = LFOn Div of the MPC tempo
        kLfo2Sync, kLfo2Div,
        kLfo3Sync, kLfo3Div,
        kLfo4Sync, kLfo4Div,
        kOrbSync,     // Orbit Sync: one evolution segment = Orbit Div bars of the tempo (not Evo Speed)
        kOrbDiv,      // 1 .. 16 bars
        // ---- 1.14 Program Morph (not in programs; Morph 0 = bit-exact 1.13.3) ----
        kMorphTgt,    // factory program to morph towards (B)
        kMorph,       // % of the way from the current settings (A) to the target program (B)
        // ---- 1.15 Grain (default Grain Mix 0 = stage off, bit-exact) ----
        kGrainMix,    // dry / grain cloud balance (equal power; 0 = off)
        kGrainSize,   // grain length 20-500 ms
        kGrainDens,   // grains per second 1-40
        kGrainPitch,  // 0 / +12 / +7 / -12 st / Random (one of these per grain)
        kGrainSpray,  // start position jitter: up to 1 s further back
        kGrainSprd,   // Grain Spread: random stereo position of each grain
        kGrainRev,    // Reverse: share of grains played backwards
        kGrainFrz,    // Grain Freeze: stop recording, the cloud plays what is held
        // ---- 1.16 Spectral Freeze (default Classic = bit-exact) ----
        kFreezeMode,  // Freeze Mode: Classic (reverb loop) / Spectral (random-phase resynthesis)
        // ---- 1.18 Sympathetic strings (default Str Mix 0 = stage off, bit-exact) ----
        kStrMix,      // dry / strings balance (0 = off)
        kStrDecay,    // T60 of each string at its pitch, 1-30 s
        kStrBright,   // loss low-pass: dark (upper partials die fast) .. bright
        kStrSpread,   // stereo spread of the bank
        kStrRange,    // 1 / 2 / 3 octaves of strings from the root in octave 3
        kStrDetune,   // fixed per-string mistuning, up to +-12 ct
        // ---- 1.20 Texture source (default Tex Mix 0 = stage off, bit-exact) ----
        kTexMix,      // oscillators / texture balance (0 = off)
        kTexSlot,     // Texture: slot 1-8 = Content/Textures/*.wav sorted by name
        kTexPitch,    // Key -12 / Key / Key +12 / Fixed (the file's own pitch)
        kTexScan,     // scan speed through the file (0 = frozen, 100 = real time)
        kTexPos,      // start position in the file
        kTexGrain,    // grain (window) length, 20-2000 ms
        kTexTone,     // tilt: dark .. bright (50 = flat)
        kTexWidth,    // stereo width of the texture
        // ---- 1.22 Water (default WATER off = stage skipped, bit-exact) ----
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
        // ---- 1.23 MUTATE history (performance buttons: never in programs, never in the sound) ----
        kMutBack,     // MUT BACK: every press undoes the last mutation (history of 8)
        kMutFwd,      // MUT FWD: every press redoes the mutation undone last
        // ---- 1.24 MUTATE locks (On = MUTATE leaves that family as it is; never in the sound) ----
        kLockOsc,     // Lock Osc: waves, morphs, levels, Osc2 pitch, Detune, Spread, Sub, Noise, Drone Voices, Chord Lvl
        kLockFlt,     // Lock Filter: Cutoff, Reso, filter LFO, Air, Colour (vowel, formants, resonator)
        kLockFx,      // Lock FX: Drive, Ensemble, Delay, Reverb, Bloom, Shimmer
        kLockMod,     // Lock Mod: mod-matrix LFO rates / shapes and the mod slots
        // ---- 1.25+ "late" sound parameters: every one from here on is set by every program
        // (lateProg_, default = off) and reset to default for older projects. No buttons here. ----
        kMonoBass,    // 1.25 Mono Bass: Off / On (lows of the master in mono)
        kMonoFreq,    // 1.25 Mono Freq: below this the master is mono (Hz)
        kPulseAmt,    // 1.26 Pulse: depth of the tempo-synced gate (0 = off)
        kPulseDiv,    // 1.26 Pulse Div: step length (note division of the MPC tempo)
        kPulseShape,  // 1.26 Pulse Shape: Sine / Gate / Pluck / Pump
        kPulseWidth,  // 1.26 Pulse Width: open part / dip position / decay / rise (% of a step)
        kStrumAmt,    // 1.27 Strum: how far the chord tones play one at a time (0 = off)
        kStrumMode,   // 1.27 Strum Mode: Up / Down / Up/Down / Random order of the chord tones
        kStrumDiv,    // 1.27 Strum Div: time from one tone to the next (note division)
        kStrumRing,   // 1.27 Strum Ring: how long a tone rings after its step (% of a step)
        kFltMode,     // 1.31 Flt Mode: voice filter 1 LP / BP / HP / Notch / Comb (LP = the 1.30 filter); 1.65 + LP24 Warm
        kFlt2Mode,    // 1.31 Flt2 Mode: second voice filter Off / LP / BP / HP / Notch
        kFlt2Oct,     // 1.31 Flt2 Offset: filter 2 cutoff in octaves from filter 1's (moves with it)
        kFlt2Reso,    // 1.31 Flt2 Reso: filter 2 resonance
        kFltRoute,    // 1.31 Flt Route: filter 2 after filter 1 (Series) or beside it (Parallel)
        kFltFm,       // 1.31 Flt FM: audio-rate cutoff modulation by a sine at the osc 1 pitch
        kShimBlend,   // 1.32 Shim Blend: a second shimmer voice a fifth above Shim Intvl (0 = off)
        kShimMode,    // 1.32 Shim Mode: Normal / Reverse (backwards cascade) / Swell (blooms in) / Both
        kSubh1Div,    // 1.33 Sub1 Div: subharmonic of Osc 1, its frequency / 2 .. / 16
        kSubh1Lvl,    // 1.33 Sub1 Level (0 = off)
        kSubh2Div,    // 1.33 Sub2 Div: subharmonic of Osc 2, / 2 .. / 16
        kSubh2Lvl,    // 1.33 Sub2 Level (0 = off)
        kPulsePoly,   // 1.33 Pulse Poly: N pulses in the time of M Pulse Divs (1:1 = as before)
        kStrumPoly,   // 1.33 Strum Poly: N strum steps in the time of M Strum Divs (1:1 = as before)
        kXfmAmt,      // 1.34 Cross FM: the voices phase-modulate each other (0 = off)
        kXfmMode,     // 1.34 XFM Mode: Pairs (neighbours by pitch) / Chain (each by the next) / Self (Osc 2 -> Osc 1)
        kXfmTone,     // 1.34 XFM Tone: low-pass on the modulating signal (dark = smooth, bright = harsh)
        kAmpDecay,    // 1.35 Amp Decay: time from the attack peak down to Amp Sustain
        kAmpSus,      // 1.35 Amp Sustain: level held while the note (or the drone) is held (100 % = as before)
        kAtkCurve,    // 1.35 Atk Curve: attack shape, punchy (-) .. natural (0) .. linear (+50) .. swell (+100)
        kRelCurve,    // 1.35 Rel Curve: decay / release shape, fast fall (-) .. natural (0) .. straight fade (+)
        kWaterSync,   // 1.36 Water Sync: Off (free, as before) / 1/4 / 1/8 / 1/16 / 1/8T grid for the tuned water events
        kChaosRate,   // 1.37 Chaos Rate: speed of the Chaos source (a Lorenz attractor)
        kWalkRate,    // 1.37 Walk Rate: speed of the Walk source (a bounded random walk)
        kFollowTime,  // 1.37 Follow Time: release of the Follow source (bus envelope follower; attack = 1/4)
        kFollowGain,  // 1.37 Follow Gain: sensitivity of the Follow source (50 % = -60 .. -12 dBFS)
        kVlfoRate,    // 1.37 VLFO Rate: rate of the Vox LFO source (one LFO per voice, own phase per note)
        kVlfoShape,   // 1.37 VLFO Shape: Sine / Triangle
        kMacro1, kMacro2, kMacro3, kMacro4,   // 1.38 Macro 1-4: performance knobs (0 = no effect)
        kMac1DstA,    // 1.38 Mac1 Dest A, Mac1 Amt A, Dest B, Amt B, Dest C, Amt C, then Mac2 .. Mac4 (6 each)
        kMacLast = kMac1DstA + 4 * 6 - 1,
        kProgPat,     // 1.39 Chord Prog: Off / a progression of scale degrees the drone moves through
        kProgBars,    // 1.39 Prog Bars: bars per chord (1 / 2 / 4 / 8)
        kProgGlide,   // 1.39 Prog Glide: glide time to the next chord
        kLoopOn,      // 1.40 Loop: plays the take (On with nothing recorded = records one first); performance
        kLoopRec,     // 1.40 LOOP REC: every press records a new take (on the next bar while the MPC plays)
        kLoopBars,    // 1.40 Loop Bars: take length 1 / 2 / 4 / 8 / 16 bars (at most 64 s since 1.43; 32 s before)
        kLoopSpeed,   // 1.40 Loop Speed: varispeed 25 .. 200 % (pitch moves with it, like tape)
        kLoopRev,     // 1.40 Loop Rev: plays the take backwards
        kLoopLvl,     // 1.40 Loop Level
        kLoopGrain,   // 1.40 Loop Grain: opens the Grain cloud while the loop plays (the loop feeds it)
        kBinOn,       // 1.41 Binaural: the movement pans (Gravity, Flyby, Pan routes) become 3D azimuths for headphones
        kBinDepth,    // 1.41 3D Depth: strength of the interaural time / level differences
        kProgMode,    // 1.42 Prog Mode: Parallel (the whole drone moves) / Diatonic (every tone moves within the scale)
        kCpuGuard,    // 1.49 CPU Guard: Off / 60 % / 40 % / 25 %: thins unison / voices while the instance's CPU stays over it
        kHorizon,     // 1.53 Horizon: how close the drone is to the Black Hole (0 = off, the 1.52 sound)
        kCollapse,    // 1.53 COLLAPSE: every press falls in (Horizon to 100 % in Fall Time) or bounces back (white hole)
        kRedshift,    // 1.53 Redshift: how far the pitch falls at the horizon (0 = only darker .. -12 st)
        kFallTime,    // 1.53 Fall Time: how long a COLLAPSE takes to reach the horizon
        kXyX,         // 1.57 XY X: the XY pad's horizontal position, a mod-matrix source (what it moves = the program's routes)
        kXyY,         // 1.57 XY Y: the XY pad's vertical position, a mod-matrix source
        kSparks,      // 1.59 Sparks: how many Hawking sparks the Black Hole throws out (0 = none)
        // ---- 1.60 live performance (NebulaLive.h). Settings and performance controls: never in a program
        // (a program change keeps them), never morphed, never mutated, never captured (soundHash). Every
        // default is "off / at rest": the 1.59 sound bit for bit. ----
        kScene,       // 1.60 Scene: tap 1..8 = glide to that scene (STORE armed: store it there); shows the scene playing
        kStore,       // 1.60 STORE: arms storing; the next scene tap stores the sound there (then STORE turns itself off)
        kSceneGlide,  // 1.60 Scene Glide: how long a scene tap glides (0 = Jump); also the journey's first glide
        kJourney,     // 1.60 JOURNEY: plays scenes 1..4 on a slow timeline (legs of 1..20 min)
        kJrnyLoop,    // 1.60 Jrny Loop: after the last scene, back to the first (Off: stops on the last)
        kLeg1Time, kLeg2Time, kLeg3Time, kLeg4Time,       // 1.60 minutes from scene k to the next
        kLeg1Curve, kLeg2Curve, kLeg3Curve, kLeg4Curve,   // 1.60 Linear / Smooth / Slow In / Slow Out / Hold
        kQuantize,    // 1.60 Quantize: scene taps, set-list changes, COLLAPSE and MUTATE wait for the next 1/2/4/8 bars
        kMuteWater, kMuteStars, kMuteGrain, kMuteStr, kMuteTex,   // 1.60 layer mutes (fade in Mute Fade)
        kMuteFade,    // 1.60 Mute Fade: how long a layer mute / unmute fades
        kSwellIn,     // 1.60 Swell In: the first note after silence fades in over this time (0 = Off)
        kFadeOut,     // 1.60 FADE OUT: everything (tails too) fades to silence in Fade Time; Off swells back
        kFadeTime,    // 1.60 Fade Time
        kSafety,      // 1.60 Safety: catches sudden level jumps before the limiter (Off = the 1.59 output)
        kSeamless,    // 1.60 Seamless: a program change glides over this time, tails and held notes go on (0 = Off)
        kSetList,     // 1.60 Set List: tap 1..8 = change to that favourite program (seamless, quantized)
        kFav1, kFav2, kFav3, kFav4, kFav5, kFav6, kFav7, kFav8,   // 1.60 the eight set-list programs
        kPadNotes,    // 1.60 Pad Notes: a MIDI note range that plays scenes / favourites / mutes / actions (Off)
        kCcMap,       // 1.60 CC Map: eight knob CCs (MPK mini K1..K8) to Macro 1-4, XY X / Y, Horizon, Space (Off)
        // ---- 1.61 rhythm (NebulaRhythm.h). Sound parameters again (program values, kRhyFirst..kNumParams,
        // rhyProg_, default = off: the 1.60 sound bit for bit), after the live block. ----
        kStepGate,    // 1.61 Step Gate: depth of the 16-step gate on the drone bus (0 = off)
        kStepDiv,     // 1.61 Step Div: length of one step (note division of the MPC tempo); also the Euclid / Seq grid
        kSteps,       // 1.61 Steps: pattern length 1..16 (gate, Euclid layers and the Steps mod source)
        kStepShape,   // 1.61 Step Shape: Soft (swell and fade inside a step) / Hard (open, short gap)
        kSwing,       // 1.61 Swing: 50 % = straight .. 75 % (MPC convention: where the even step lands in a pair)
        kStepChance,  // 1.61 Step Chance: probability that a step (gate step, Euclid hit) plays (100 = always)
        kHuman,       // 1.61 Human: looseness of timing and level of all the rhythm (gate, Euclid, Strum)
        kSeqGlide,    // 1.61 Seq Glide: glide of the Steps mod source from step to step (% of a step)
        kEucStars,    // 1.61 Euc Stars: Off / 1..16 hits: the Constellation plays on a Euclidean pattern
        kEucDrops,    // 1.61 Euc Drops: Off / 1..16 hits: Water's tuned events on a Euclidean pattern
        kEucSparks,   // 1.61 Euc Sparks: Off / 1..16 hits: the Hawking sparks on a Euclidean pattern
        kEucRotate,   // 1.61 Euc Rotate: 0..15 steps: turns the three Euclidean patterns
        kDuck,        // 1.61 Duck: tempo ducking depth (the drone breathes on the beat; 0 = off)
        kDuckDiv,     // 1.61 Duck Div: 1/2 / 1/4 / 1/8 / 1/16
        kDuckShape,   // 1.61 Duck Shape: Soft / Pump / Breath
        kArpPat,      // 1.61 Arp Pattern: As Mode (Strum Mode) / Converge / Diverge / Thumb / Pinky / Skip
        kRatchet,     // 1.61 Ratchet: chance that a Strum step repeats 2x (3x above 50 %) inside the step
        kArpChance,   // 1.61 Arp Chance: probability that a Strum step plays (100 = always)
        kAccent,      // 1.61 Accent: the first step of every beat louder than the others
        kStepLvl1,    // 1.61 Step 1 .. Step 16: level of each step (gate and the Steps mod source)
        kStepLvlLast = kStepLvl1 + 15,
        // ---- 1.62 Cosmos (NebulaCosmos.h). Sound parameters (program values in the tail, rhyProg_), default
        // COSMOS Off: the 1.61 sound bit for bit. ----
        kCosmosOn,    // 1.62 COSMOS: the Cosmos stage plays with the drone (space radio in the key)
        kCosLvl,      // 1.62 Cosmos Level
        kCosKey,      // 1.62 Cosmos Key: how much of it lands on key notes (0 = free pitches)
        kCosWidth,    // 1.62 Cosmos Width
        kWhistlers,   // 1.62 Whistlers: how often a falling whistler tone passes (0 = none)
        kWhisFall,    // 1.62 Whistle Fall: how long a whistler falls (s)
        kMagChorus,   // 1.62 Mag Chorus: the magnetosphere's rising chirps (0 = none)
        kChorusRise,  // 1.62 Chorus Rise: slow rises .. steep chirps
        kPulsar,      // 1.62 Pulsar: level of the pulsar clicks (0 = none)
        kPulsarRate,  // 1.62 Pulsar Rate: 0.25 Hz .. Crab (29.9 Hz)
        kEucPulsar,   // 1.62 Euc Pulsar: Off / 1..16 hits: the clicks on the rhythm grid's Euclidean pattern
        kPulsarTone,  // 1.62 Pulsar Tone: a low thump .. a glassy tick (the click rings a key note)
        kCosHiss,     // 1.62 Cosmic Hiss: the background noise (part of it tuned by Cosmos Key)
        kCosStatic,   // 1.62 Radio Static: crackle, a fading station, a heterodyne whistle
        kCosTone,     // 1.62 Cosmos Tone: darker .. brighter (50 % = flat)
        kMuteCosmos,  // 1.62 Mute Cosmos: a live layer mute (like the 1.60 mutes; never in a program or scene)
        kInitLayer,   // 1.63 Init Layer: a pad row on MIXER; a tap resets one layer's settings (live, back to None)
        // ---- 1.64 extras (plan 2026-12-03, phase 3b). Mut Dir is a MUTATE setting (like Mutate Amt: never in a
        // program, never in a scene); the rest are sound parameters (program values in the tail, rhyProg_), every
        // default off: the 1.63 sound bit for bit. ----
        kMutDir,      // 1.64 Mut Dir: Random / Darker / Brighter / Wider / Calmer / Livelier (which way MUTATE leans)
        kTideTime,    // 1.64 Tide Time: one tide (the Tide mod source's cycle) in minutes, 1..60
        kTideBars,    // 1.64 Tide Bars: Free (Tide Time) / 8..256 bars of the MPC tempo
        kEndless,     // 1.64 Endless: level of the Shepard-Risset layer (0 = off)
        kEndDir,      // 1.64 Endless Dir: Rise / Fall
        kEndTime,     // 1.64 Endless Time: seconds per octave of the endless glide
        kEndMode,     // 1.64 Endless Mode: Glide (Risset glissando) / Scale (Shepard steps in the key)
        kSatellite,   // 1.64 Satellite: level of the slow melodic line (0 = off)
        kSatPace,     // 1.64 Sat Pace: seconds per note
        kSatGlide,    // 1.64 Sat Glide: how much of a note glides to the next (% of a note)
        kSatRange,    // 1.64 Sat Range: 1 / 2 / 3 octaves the line wanders over
        // ---- 1.65 brass voice (plan 2026-12-04, phase 1). Sound parameters (program values: the tail of
        // rhyProg_ goes on), every default = the 1.64 sound bit for bit. ----
        kSubShape,    // 1.65 Sub Shape: Sine (sin01, the 1.64 sub) / Parabola (the raw parabola: a rounder, buzzier sub)
        kFenvAmt,     // 1.65 Flt Env Amt: how far the filter envelope moves the cutoff, -5..+5 octaves (0 = off)
        kFenvAtk,     // 1.65 Flt Env Atk: rise time of the filter envelope (ms)
        kFenvFall,    // 1.65 Flt Env Fall: time from the peak down to Flt Env Sus (ms)
        kFenvSus,     // 1.65 Flt Env Sus: where the filter envelope rests while the key is down (%)
        kEnvBite,     // 1.65 Env Bite: overshoot of the attack above the peak, falling back fast (the brass "blip")
        kVelBright,   // 1.65 Vel Bright: velocity moves the cutoff (harder = brighter), up to +-2 octaves
        kKeyTrack,    // 1.65 Key Track: the cutoff follows the played note (100 % = one octave per octave)
        kVlfoDelay,   // 1.65 VLFO Delay: the Vox LFO -> Pitch vibrato fades in over this time after each note-on
        // ---- 1.66 effects (plan 2026-12-04, phase 2). Sound parameters (program values: the tail of rhyProg_ goes
        // on), every default = the 1.65 sound bit for bit. Rev Mode gains a third choice, Vast (no slot). ----
        kDlyMode,     // 1.66 Dly Mode: Stereo (the 1.65 delay) / Ping-Pong (L / R at 2 : 3 of Dly Time or Dly Div)
        kDlySat,      // 1.66 Dly Sat: saturation in the delay feedback (0 = clean): the repeats thicken and darken
        kEnsMode,     // 1.66 Ens Mode: Normal (the 1.65 ensemble) / Vintage (0.55 Hz sweep, 6 Hz flutter, darker)
        // ---- 1.67 City (plan 2026-12-04, phase 3; NebulaCity.h). Sound parameters (program values: the tail of
        // rhyProg_ goes on), default CITY Off: the 1.66 sound bit for bit. Mute City last (live, like Mute Cosmos). ----
        kCityOn,      // 1.67 CITY: the City stage plays with the drone (a city at night around it)
        kCityLvl,     // 1.67 City Level
        kCityScene,   // 1.67 City Scene: the lead bed (Traffic / Crowd / Wind / Holo Hum / Plant / Neon Buzz / Rooftop)
        kCityTone,    // 1.67 City Tone: darker .. brighter (50 % = flat)
        kEvtRate,     // 1.67 Event Rate: how often an event happens (0 = none)
        kEvtMix,      // 1.67 Event Mix: which events, from calm metal (clinks) over sparks and fire to sirens
        kCityDist,    // 1.67 Distance: close .. far (low-pass, a little quieter, narrower, a street-canyon echo)
        kCityWidth,   // 1.67 City Width
        kMuteCity,    // 1.67 Mute City: a live layer mute (never in a program or scene)
        // ---- 1.73 SOUNDS page (NebulaSounds.h). Live, like the set list: what the page shows, never the sound. Always
        // worked out again from the current program when a project opens, so their saved values do not matter. ----
        kSndType,     // 1.73 Sound Type: which of the eight types the page lists (browsing: no program change)
        kSndPage,     // 1.73 Sound Page: which twelve of them
        kSound,       // 1.73 Sound: None / 1..36 in the type shown; a tap or a turn changes to that program
        // ---- 1.74 DUO (NebulaDuo.h): a second engine, the BED, holds a chord under the SOLO. Live (never in a program,
        // a scene, MUTATE or the CAPTURE hash); saved with the project. DUO Off: the 1.73 sound bit for bit. ----
        kDuo,         // 1.74 DUO: the BED plays
        kDuoChords,   // 1.74 DUO Chords: Left (keys below DUO Split) / Pads (eight notes); 1.75: / Auto / Follow
        kDuoSplit,    // 1.74 DUO Split: the lowest note of the SOLO (Left Hand)
        kBedChord,    // 1.74 BED Chord: Off / 1..7 of the key / Open; the chord that sounds (keys, pads and screen write it)
        kPedal,       // 1.74 Pedal: the bass stays on the key's root
        kBedGlide,    // 1.74 Chord Glide: how long the voices take to the next chord
        kDrama,       // 1.74 Drama: dark and near .. wide, open, more notes (50 % = the program)
        kMakeRoom,    // 1.74 Make Room: the BED steps back while the SOLO plays
        kBedVol,      // 1.74 BED Volume
        kBedOct,      // 1.74 BED Octave
        kBedProg,     // 1.74 BED Sound: its factory program
        kSndFor,      // 1.74 Sound For: the SOUNDS page chooses for the SOLO / the BED
        // ---- 1.75 DUO leads itself (NebulaDuoLead.h); live like the rest of DUO. DUO Chords gains Auto and Follow. ----
        kDuoProg,     // 1.75 Progression: the chords Auto walks through
        kDuoBars,     // 1.75 Chord Bars: bars per chord (Auto); the shortest time a chord stays (Follow)
        kDuoPair,     // 1.75 DUO Pair: None / a ready-made SOLO + BED with key, chords and feel
        // ---- 1.76 modulation examples (NebulaExample.h); live: never in a program, a scene or MUTATE. ----
        kExample,     // 1.76 Example: None / a ready-made movement on trial in a free mod slot
        kExIn,        // 1.76 Example In: the slot it took (shown by the MOD pages, never set by hand)
        kExKeep,      // 1.76 KEEP: the example becomes part of the sound
        // ---- 1.77 DUO: the BED is any sound, and can be edited (NebulaDuo.h). Global (isGlobal()), live. ----
        kSetBed,      // 1.77 SET AS BED: the SOLO's sound and the notes it holds go below and play on
        kEdit,        // 1.77 EDIT: the pages, the Q-Links and the program list show the SOLO / the BED
        kNewChord,    // 1.77 NEW CHORD: the next chord on the keyboard is the BED's
        kBedFrom,     // 1.77 Chords By: As Played / Left Hand / Pads / Auto (takes over from DUO Chords)
        kDuoView,     // 1.77 DUO View: Off / SOLO / BED, what the mark on every page shows (never set by hand)
        kNumParams
    };
    static constexpr int kLateFirst = kMonoBass;
    static constexpr int kLiveFirst = kScene;   // 1.60: the live parameters (never in a program, see above)
    static constexpr int kRhyFirst = kStepGate; // 1.61: the rhythm parameters (program values again, rhyProg_)
    static constexpr int kCosFirst = kCosmosOn; // 1.62: the Cosmos parameters (program values, after the rhythm)
    static constexpr int kTailEnd = kMuteCosmos; // 1.62: rhythm + Cosmos = the program values after the live block
    static constexpr int kNumRhy = kCosFirst - kRhyFirst;
    static constexpr int kNumCos = kTailEnd - kCosFirst;
    // 1.64: the extras after Mut Dir (Tide, Endless, Satellite) are program values too: the tail continues there.
    static constexpr int kX3First = kTideTime;
    static constexpr int kX3End = kMuteCity;    // 1.67: the tail stops before Mute City (live)
    static constexpr int kNumX3 = kX3End - kX3First;
    static constexpr int kNumTail = kTailEnd - kRhyFirst + kNumX3;   // rhyProg_ holds them all (rhythm, Cosmos, 1.64 extras)
    static constexpr int tailParam(int k) { return k < kTailEnd - kRhyFirst ? kRhyFirst + k : kX3First + (k - (kTailEnd - kRhyFirst)); }
    static constexpr bool isTail(int i) { return (i >= kRhyFirst && i < kTailEnd) || (i >= kX3First && i < kX3End); }
    static constexpr int tailIdx(int i) { return i < kTailEnd ? i - kRhyFirst : (kTailEnd - kRhyFirst) + (i - kX3First); }
    static bool isLive(int i) { return (i >= kLiveFirst && i < kRhyFirst) || i == kMuteCosmos || i == kInitLayer || i >= kMuteCity; }   // 1.62: + Mute Cosmos (1.63: + Init Layer; 1.67: + Mute City; 1.73: + SOUNDS)
    // 1.77 DUO: one value for both engines, kept by the outer instance. Everything else belongs to each engine.
    static constexpr int kGlobals[10] = {kQuality, kFreezeMode, kCpuGuard, kQuantize, kFadeOut, kFadeTime, kSafety, kSeamless, kPadNotes, kCcMap};
    static bool isGlobal(int i)
    {
        if ((i >= kDuo && i <= kDuoPair) || i >= kSetBed) return true;
        for (int g : kGlobals) if (g == i) return true;
        return false;
    }
    static constexpr int kNumLate = kLiveFirst - kLateFirst;   // program values: kLateFirst .. kSparks
    // 1.23: the old-project resets of the 1.15-1.22 stages ("every param from X to the end") stop
    // here, so they never write a later button (a button write is a press, see parameterChanged).
    static constexpr int kStageEnd = kWaterWidth + 1;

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
    //      the 1.47 ones, mapped through legacyProg_).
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
    //      destinations normalised over 41, Express over 42: loadExtraState() maps them).
    // v51: same layout; marks the 1.69 destination lists (56 choices; older scenes / MUTATE history store the
    //      destinations normalised over 49 (schema 50) or 41 / 42 (older): loadExtraState() maps them).
    // v52: + u8 1, u8 6, 6 x u8 (the notes of the BED's chord, 255 = none): 1.74 DUO (older: DUO Off, its defaults).
    // v53: same layout; marks the 1.75 DUO parameters (Progression, Chord Bars, DUO Pair; older: their defaults).
    // v54: + u8 1, u8 slot (0 none), u8 LFO, 7 x f32 (1.76: the example on trial and what its slot and LFO held);
    //      marks the 1.76 destination lists (57 choices; older scenes / MUTATE history: over 56).
    // v55: same layout; marks the 1.77 DUO parameters (older: Chords By from DUO Chords, Follow = Pads). The BED itself
    //      follows the framework's chunk (hostSave(), NebulaDuo.h), where older versions do not look.
    static constexpr uint32_t kSchemaVersion = 55;

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Nebula";
        i.vendor = "KD";
        i.uniqueId = MPC_FOURCC('K', 'V', 'Z', 'T');   // must match "uid" in plugin.json
        i.version = 8700;   // 1.77.0 (1*1000 + 77*100 + 0, monotonic)
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    // Defined in NebulaSetup.h.
    explicit Nebula(Nebula* top = nullptr);   // 1.74: the second engine of DUO (top = the instance that owns it)
    ~Nebula() override;

    // 1.77: the host's calls (NebulaDuo.h): parameters, texts and programs go to the engine shown on the screen.
    static AEffect* create(audioMasterCallback host);

    // ----- lifecycle ----------------------------------------------------------
    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        std::unique_lock<std::mutex> lk(bedM_, std::defer_lock);
        if (!inner_) lk.lock();   // 1.77: the worker may be making an engine
        sr_ = (float)sampleRate;
        guardSet_ = guardLevel_ = 0; guardLevelSnap_.store(0, std::memory_order_relaxed);   // 1.49: unthinned
        busCache_ = lpValid_ = false; noiseToneSet_ = -1.0f;   // 1.12.2: rate-dependent caches
        flt2CutSet_ = -1.0f;                                      // 1.31: filter 2 coefficients
        for (auto& v : voices_)
        {
            v.fl.setSampleRate(sampleRate); v.fr.setSampleRate(sampleRate);
            v.env.setSampleRate(sampleRate);
            v.envAtk = v.envRel = -1.0f;    // coefficients depend on the rate: set() again
        }
        noiseFL_.setSampleRate(sampleRate); noiseFR_.setSampleRate(sampleRate);
        ens_.prepare(sampleRate);
        delay_.prepare(sampleRate, 3.05);    // 1.66: the right line holds Ping-Pong's 1.5 x 2 s
        reverb_.prepare(sampleRate, true);   // 1.66: the longer lines of Rev Mode Vast (allocated here, never in process())
        limiter_.prepare(sampleRate);
        tapeHi_.prepare(sampleRate);
        hiStep_ = 1.0f / (0.03f * sr_);                                  // ~30 ms Normal <-> High crossfade
        colour_.prepare(sr_);
        grain_.prepare(sr_);
        looper_.prepare(sr_, getBool(kLoopOn));   // 1.51.1: the take buffer only with Loop On, else on first use (worker; NebulaLoop.h)
        grain_.modRing = grainRing_; grain_.modMask = kRing - 1;      // 1.19 modulation
        strings_.modRing = strRing_; strings_.modMask = kRing - 1;
        spec_.prepare(sr_);   // 1.16: FFT / overlap-add buffers allocated here (never in process())
        strings_.prepare(sr_);   // 1.18: string delay lines allocated here
        // 1.20: Texture files decoded / resampled here (only when the rate changed), never in process().
        if (!inner_) texBank_.load(sr_);   // 1.74: the second engine plays the outer instance's files
        tex_.prepare(sr_);
        water_.prepare(sr_);   // 1.22: echo lines allocated here (never in process())
        mono_.prepare(sr_);    // 1.25
        pulse_.prepare(sr_);   // 1.26
        rhy_.prepare(sr_);     // 1.61
        cos_.prepare(sr_);     // 1.62
        sky_.prepare(sr_);     // 1.64
        city_.prepare(sr_);    // 1.67: the echo lines are allocated here (never in process())
        // 1.31 comb filter lines: longest delay = 1 / 30 Hz (+ FM swing), power of two per line.
        {
            int len = 1;
            while (len < (int)(sr_ / 30.0f * 1.6f) + 8) len <<= 1;
            combLen_ = len;
            combBuf_.assign((size_t)kMaxVoices * 2 * (size_t)len, 0.0f);
            combOn_ = false;
        }
        for (auto& v : voices_) { v.tx.h[0].d = nullptr; v.tx.h[1].d = nullptr; }
        dcL_.prepare(sampleRate); dcR_.prepare(sampleRate);
        master_.setTime(30.0f, sampleRate);
        ctrlCoef_ = 1.0f - std::exp(-(float)kChunk / (0.03f * sr_));    // ~30 ms glide at chunk rate
        driftCoef_ = 1.0f - std::exp(-(float)kChunk / (1.5f * sr_));    // ~1.5 s drift glide
        driftCoef0_ = driftCoef_;                                         // 1.53: Black Hole time dilation scales it
        bhCoef_ = 1.0f - std::exp(-(float)kChunk / (0.1f * sr_));       // 1.53: ~0.1 s horizon glide
        bhCentsCoef_ = 1.0f - std::exp(-(float)kChunk / (0.3f * sr_));  // 1.53: ~0.3 s redshift glide
        xyCoef_ = 1.0f - std::exp(-(float)kChunk / (0.08f * sr_));      // 1.57: ~80 ms XY pad glide
        bh_.prepare(sr_);
        glideDecay_ = std::exp(-(float)kChunk / (1.5f * sr_));          // ~1.5 s evolution glide
        fadeStep_ = (float)kChunk / (1.5f * sr_);
        tuneCoef_ = 1.0f - std::exp(-(float)kChunk / (0.3f * sr_));     // ~0.3 s tuning glide
        rearSlew_ = 1.0f - std::exp(-(float)kChunk / (0.05f * sr_));    // 1.45: ~50 ms front / back slew
        freezeCoef_ = clamp((float)kFxTick / (0.3f * sr_), 0.0f, 1.0f);  // ~300 ms Freeze crossfade
        modSlew_ = 1.0f - std::exp(-(float)kChunk / (0.010f * sr_));     // ~10 ms destination slew
        modSlewCut_ = 1.0f - std::exp(-(float)kChunk / (0.030f * sr_));  // ~30 ms for the cutoff
        flyDecay_ = std::exp(-(float)kChunk / (0.4f * sr_));            // ~0.4 s glide-out of a cut pass
        starKill_ = std::exp(-6.9078f / (0.025f * sr_));                // stolen star: -60 dB in 25 ms
        morph_.prepare(sr_, kFxTick);
        {   // 1.60 Safety: level follower 5 ms / 300 ms, reference rise 6 s / fall 2 s, gain 10 ms / 1.5 s
            auto pole = [&](float s) { return 1.0f - std::exp(-1.0f / (s * sr_)); };
            sfEnvA_ = pole(0.005f); sfEnvR_ = pole(0.3f); sfRefUp_ = pole(6.0f); sfRefDn_ = pole(2.0f);
            sfGA_ = pole(0.01f); sfGR_ = pole(1.5f);
        }
        hardResetPending_ = true;
        reset();
        if (!inner_) duoPrepare();   // 1.74
    }

    void reset() override
    {
        // A state load in progress (UI thread) re-arms the reset when it ends: wait for it, so a
        // program selected inside loadExtraState() is never mistaken for a program change.
        if (loadingState_.load(std::memory_order_acquire) && !hardResetPending_) return;
        // 1.77: the worker is making this engine anew (the outer instance resting under DUO): it resets it itself.
        if (!inner_ && !hardResetPending_ && making_.load(std::memory_order_acquire) == this) return;
        mixLegacy_ = true; macroSettledPrev_ = false;   // 1.50.3: see the mix ramps in process()
        const uint32_t seq = stagedSeq_.load(std::memory_order_acquire);
        const bool newState = seq != adoptedSeq_;
        const bool hardReset = hardResetPending_;   // 1.60 (liveReset below)
        if (newState) adoptEvoState();   // before targets are computed

        if (hardResetPending_)
        {
            hardResetPending_ = false;
            for (auto& v : voices_) { v.env.reset(); v.fl.reset(); v.fr.reset(); v.f2l.reset(); v.f2r.reset(); v.note = -1; v.gate = v.held = false; v.role = -1; v.gl = v.glLen = v.oc1 = v.oc2 = 0.0f; }
            std::memset(keyDown_, 0, sizeof(keyDown_)); keysDown_ = 0;
            clock_ = 0;
            morph_.snap(get(kMorph) * 0.01f, getInt(kMorphTgt), clock_);   // 1.14: no glide on open
            readParams(nullptr);   // targets first, so the FX resets below start at them
            lanesInit_ = false;
            for (auto& g : glide_) g = 0.0f;
            lfoOff_ = wowOff_ = 0.0f;
            flyOn_ = false; flyP_ = 0.0f; flyCount_ = 0; fly_ = Move::Fly();
            for (auto& o : flyOff_) o = 0.0f;
            modInit_ = false;
            for (auto& o : modOff_) o = 0.0f;
            // 1.37 sources from their start; 1.44: unless this reset adopted a project that saved them.
            if (!(newState && stagedHasSrc_)) setSrc(SrcState());
            followAcc_ = follow_ = 0.0f; vlfoPitch_ = vlfoPitchT_;
            progPos_ = 0.0; progStep_ = -1; progCents_ = progT_ = 0.0f;   // 1.39
            progLay_ = progLayT_ = 0.0f;                                  // 1.56
            progDeg_ = progSemis_ = progFold_ = 0; diaOn_ = false;        // 1.42
            for (auto& v : voices_) { v.dia = v.diaT = 0.0f; for (auto& s : v.slots) s.dia = s.diaT = 0.0f; }
            revSend0_ = revSend1_ = 1.0f; lastFbMod_ = 0.0f;
            volG0_ = volG1_ = 1.0f;
            mixSnap_ = true;
            for (auto& sv : stars_) sv = Stars::Voice();
            starLast_ = (int64_t)std::floor(star_.pos);
            starSrc_ = 0;
            starLvl_ = starLvlT_; starA0_ = starA1_ = starLvl_;
            modTick(false);
            bhState_ = kBhIdle; bhC_ = bhC0_ = bhP_ = 0.0f; bhPress_ = false; bh_.reset();   // 1.53
            bhStateSnap_.store(-1, std::memory_order_relaxed);
            bhTick(false);   // 1.53: the horizon at its value (no glide on open)
            evolveTick(false);
            layoutUnison();
            harmonyTick();
            snapControls();
            noiseFL_.reset(); noiseFR_.reset();
            dustRng_.reseed(0x2545F491u); dustLpL_ = dustLpR_ = crL_ = crR_ = 0.0f;
            hp_.reset(); air_.reset(); satL_.reset(); satR_.reset();
            ens_.reset(); delay_.reset(); reverb_.reset();
            if (!engOnly_) limiter_.reset();
            tapeHi_.reset(); hiCur_ = hiT_;
            colour_.reset(); colourSnapshot(colRing_[(clock_ / kFxTick) & (kRing - 1)]); colour_.snap();
            stageModSnapshot();   // 1.19: Grain / Strings modulation as it is now (modTick above)
            grain_.reset(); grain_.snap(clock_);
            strings_.reset(); strings_.snap(clock_);
            tex_.reset();   // 1.20: mix at its value (no glide on open), scan from 0
            water_.reset();   // 1.22: levels at their values, noise generators reseeded
            mono_.reset(pv(kMonoBass) >= 0.5f, pv(kMonoFreq));   // 1.25: at its value, no fade
            // 1.31 filter: at its settings, no crossfade; comb lines cleared.
            fltCur_ = fltPrev_ = fltT_; fltFade0_ = fltFade1_ = 1.0f; fltFm_ = fltFm0_ = fltFmT_;
            subStep_ = f1Step_ = f2Step_ = shStep_ = 0;   // 1.55 (the next control tick sets them from the routes)
            std::fill(combBuf_.begin(), combBuf_.end(), 0.0f); combOn_ = false;
            pulse_.reset();   // 1.26: fades in from 0 (20 ms), phase from the song position
            cos_.reset();   // 1.62: silent, the presence rises again with the next note
            sky_.reset();   // 1.64: likewise
            city_.reset();  // 1.67: likewise
            tidePh_ = 0.0; tideVal_ = 0.0f;   // 1.64
            rhy_.reset(); rhyFiredK_ = INT64_MIN; rhyFire_ = false; seqK_ = INT64_MIN; seqVal_ = seqT_ = 0.0f;   // 1.61
            strumDue_ = -1; ratN_ = ratDone_ = 1; for (auto& v : voices_) v.strumLast = -1;
            spec_.reset();
            dcL_.reset(); dcR_.reset();
            freeze_ = freezeT_;
            fxTick(fxMod_);
            ensJump_.update(ensDepthCur_, 0.0f, true);
            master_.snap(dbToGain(pv(kMaster)));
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
            // 1.74: with DUO on the key (Root, Scale, Tuning, Planet) is the player's, so SOLO and BED stay together.
            if (duoKeyOk_ && getBool(kDuo))
                for (int k = 0; k < 4; ++k) values_[(size_t)kDuoKey[k]]->store(duoKeyN_[k], std::memory_order_relaxed);
        }
        // Edge-triggered buttons: a program change or state load is not a press.
        lastRelBtn_ = getBool(kReleaseBtn);
        lastCapBtn_ = getBool(kCapture);
        lastRecBtn_ = getBool(kRecall);
        lastReEvoBtn_ = getBool(kReEvolve);
        lastFlyBtn_ = getBool(kFlyBtn);
        lastLoopBtn_ = getBool(kLoopRec);   // 1.40
        lastColBtn_ = getBool(kCollapse); bhPress_ = false;   // 1.53
        if (newState) { loopNoAuto_ = getBool(kLoopOn); loopPressPending_ = false; }   // a project's Loop On never records by itself
        captureReq_ = recallReq_ = reEvolveReq_ = flyReq_ = false;

        if (newState)
        {
            adoptedSeq_ = seq;
            const int mode = getInt(kHoldMode);
            if (!inner_ && setSt_.load(std::memory_order_acquire) == 3) soloE().bedRole(false);   // 1.77: a project in the middle of SET AS BED
            if (!under_ && getBool(kHold) && mode != kModeNormal && stagedCount_ > 0)
            {
                releaseHeld();
                for (int i = 0; i < stagedCount_; ++i) startVoice(stagedNotes_[i], stagedVels_[i], true);
                lastHold_ = true;
                lastMode_ = mode;
                layerCapturing_ = false;
            }
            publishHeld();
        }
        // 1.60: an opened instance / a loaded project starts still (no glide, journey or fade); a program
        // change stops the journey and, with Seamless, glides from the sound before it.
        {   // 1.77: a preset for one engine of DUO: the shared output stage goes on
            const bool was = engOnly_;
            if (newState && keepG_.exchange(false, std::memory_order_acq_rel)) engOnly_ = true;
            liveReset(hardReset || newState);
            engOnly_ = was;
        }
        publishEvo();
        // 1.13.1: the loaded state is now live; saveExtraState() reads the published snapshot again.
        if (newState && stagedSeq_.load(std::memory_order_acquire) == seq) loadedPending_.store(false, std::memory_order_release);
    }

    // Defined in NebulaState.h.
    void saveExtraState(std::vector<uint8_t>& out) override;

    void loadExtraState(const uint8_t* data, size_t size) override;

    void parameterChanged(int index, float plain) override;

    bool formatValue(int index, float plain, std::string& out) override;
    bool formatPlain(int index, float plain, std::string& out);   // 1.50: the texts before the telling words

    // ----- audio --------------------------------------------------------------
    void process(mpc::ProcessContext& ctx) override
    {
        // 1.49 CPU Guard: Off (and nothing thinned) = no timing, the 1.48 path.
        const int gs = clamp(getInt(kCpuGuard), 0, 3);
        if (gs == 0 && guardSet_ == 0) { processMorph(ctx); return; }
        const auto t0 = std::chrono::steady_clock::now();
        processMorph(ctx);
        const double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        guardUpdate(gs, dt, ctx.numFrames);
    }

    // The block (1.14 Morph pieces or whole), as process() before 1.49.
    void processMorph(mpc::ProcessContext& ctx)
    {
        // 1.14: while Morph glides (or its target crossfades) the block runs in pieces that end
        // on the absolute 128-sample grid, so the morphed values change at the same samples
        // whatever the host's block size (every parameter is read once per piece). Otherwise
        // (Morph still): the whole block at once, the 1.13.3 path (bit-exact at Morph 0).
        // 1.60: likewise while a scene / program glide, a journey, a mute fade or a bar-quantized action runs.
        // 1.74: likewise while DUO runs (duoPiece(): the engines render piece by piece).
        const bool duo = duoRuns();
        if (duo != duoRun_) { duoRun_ = duo; if (!duo) duoKey_ = duoKeyOk_ = false; }
        if (!duo) if ((!morph_.moving(get(kMorph) * 0.01f, getInt(kMorphTgt)) && !liveMoving()) || ctx.numFrames <= kFxTick - (int)(clock_ % kFxTick))
        { processBlock(ctx); return; }
        const int n = ctx.numFrames;
        const double ppqPerSample = ctx.transport.tempoValid && ctx.transport.bpm > 1.0 ? ctx.transport.bpm / 60.0 / ctx.sampleRate : 0.0;
        int e = 0;
        for (int o = 0; o < n; )
        {
            const int m = std::min(n - o, kFxTick - (int)((duo ? soloE().clock_ : clock_) % kFxTick));
            mpc::ProcessContext sub = ctx;
            float* outs[2] = {ctx.outputs[0] + o, ctx.numOutputs > 1 ? ctx.outputs[1] + o : ctx.outputs[0] + o};
            sub.outputs = outs;
            sub.inputs = nullptr; sub.numInputs = 0;   // instrument: no audio input
            sub.numFrames = m;
            int k = 0;
            while (e < ctx.numMidiEvents && (ctx.midi[e].sampleOffset < o + m || o + m >= n) && k < kMaxMidiEvents)
            {
                subMidi_[k] = ctx.midi[e];
                subMidi_[k].sampleOffset = std::max(0, std::min(m - 1, ctx.midi[e].sampleOffset - o));
                ++k; ++e;
            }
            sub.midi = subMidi_; sub.numMidiEvents = k;
            if (o > 0)
            {
                sub.transport.samplePos = ctx.transport.samplePos + (double)o;
                if (ctx.transport.ppqValid) sub.transport.ppqPos = ctx.transport.ppqPos + (double)o * ppqPerSample;
            }
            if (duo) duoPiece(sub); else processBlock(sub);
            o += m;
        }
    }

    // 1.20.1 (Phase 29, CPU; same output bit for bit): Low Cut then Air, L and R, run side by
    // side sample by sample (was: each filter over the whole block in turn). Every filter does the
    // same Biquad::process() on the same inputs in the same order; its state lives in a local copy
    // (registers), so the four recurrences overlap on an in-order core instead of running back to back.
    void busEq(float* L, float* R, int n)
    {
        Biquad hl = hp_.left(), hr = hp_.right(), al = air_.left(), ar = air_.right();
        for (int i = 0; i < n; ++i)
        {
            const float l = hl.process(L[i]), r = hr.process(R[i]);
            L[i] = al.process(l); R[i] = ar.process(r);
        }
        hp_.left() = hl; hp_.right() = hr; air_.left() = al; air_.right() = ar;
    }

    // One block, or one piece of a block while Morph moves (see process()).
    void processBlock(mpc::ProcessContext& ctx)
    {
        // 1.60 live performance first: glides write their values for this piece, bar-quantized actions fire.
        liveTick(ctx);
        // 1.14: the Morph amount / target follow their parameters on the 128-sample grid.
        morph_.advance(*this, get(kMorph) * 0.01f, getInt(kMorphTgt), clock_);
        readParams(&ctx);
        {   // 1.53 COLLAPSE: every press (a change of the switch) acts at the next control tick.
            // 1.60: with Quantize while the MPC plays, at the next bar line (liveTick()).
            const bool cb = getBool(kCollapse);
            if (cb != lastColBtn_) { lastColBtn_ = cb; if (liveWaits()) colPend_ = true; else bhPress_ = true; }
        }
        handleHoldControls(ctx);
        handleEvoControls();

        blockClock_ = clock_;
        rhyQ0_ = starSong_ ? blockPpq_ : rhyFree_;   // 1.61: the rhythm grid at this block's first sample
        int pos = 0;
        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            if (ev.sampleOffset > pos) { render(ctx, pos, ev.sampleOffset); pos = ev.sampleOffset; }
            evPos_ = ev.sampleOffset;   // 1.60 Swell In: where in the block a note starts
            handleMidi(ev);
        }
        render(ctx, pos, ctx.numFrames);

        float* L = ctx.outputs[0];
        float* R = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        const int n = ctx.numFrames;

        // Bus EQ: Low Cut, Air. 1.12.2: coefficients (and the tape / reverb mix values below)
        // are recomputed only when their input changed (pure functions: same input, same bits).
        // 1.13.3 (Phase 19): a jump of Low Cut (> 0.166 oct, 5 % of its range) or Air (> 0.4 dB,
        // 5 % of 0..8 dB) ramps over 128 samples (coefficients per 16-sample piece: Low Cut in
        // octaves, Air in dB) instead of stepping at the block boundary. Smaller per-block moves
        // (macro glides) take the unchanged path below, so factory sound stays bit-identical.
        const bool lcRamp = lcJump_.update(std::log2(lowCut_), 0.166f, mixSnap_);
        const bool airRamp = airJump_.update(airDb_, 0.4f, mixSnap_);
        if (!lcRamp && (!busCache_ || !sameBits(lowCut_, hpHz_))) { hpHz_ = lowCut_; hp_.setCoeffs(BiquadCoeffs::highpass(sr_, lowCut_, 0.7071f)); }
        if (!airRamp && (!busCache_ || !sameBits(airDb_, airDbSet_))) { airDbSet_ = airDb_; air_.setCoeffs(BiquadCoeffs::highShelf(sr_, 5000.0f, 0.7071f, airDb_)); }
        if (!lcRamp && !airRamp) { if (R != L) busEq(L, R, n); }
        else
        {
            int o = 0;
            while (o < n && (lcJump_.left > 0 || airJump_.left > 0))
            {
                const int m = std::min(kEqPiece, n - o);
                if (lcJump_.left > 0)
                {
                    lcJump_.advance(m);   // the last piece lands exactly on the target's coefficients
                    hpHz_ = lcJump_.left > 0 ? std::exp2(lcJump_.cur) : lowCut_;
                    hp_.setCoeffs(BiquadCoeffs::highpass(sr_, hpHz_, 0.7071f));
                }
                if (airJump_.left > 0)
                {
                    airJump_.advance(m);
                    airDbSet_ = airJump_.left > 0 ? airJump_.cur : airDb_;
                    air_.setCoeffs(BiquadCoeffs::highShelf(sr_, 5000.0f, 0.7071f, airDbSet_));
                }
                if (R != L) busEq(L + o, R + o, m);
                o += m;
            }
            if (o < n && R != L) busEq(L + o, R + o, n - o);
        }

        // 1.10 Colour: formant filter + tuned resonator, before the tape. Skipped entirely while
        // both mixes are 0 (default): the legacy path is untouched.
        // 1.20.1: per chunk piece (Colour::processRun = the same samples as process() one by one).
        if (colour_.needsRun() && R != L)
            for (int i = 0; i < n; )
            {
                const uint64_t c = blockClock_ + (uint64_t)i;
                const int ph = (int)(c % kChunk);
                if (ph == 0) colour_.tick(colRing_[(c / kFxTick) & (kRing - 1)], (c % kFxTick) == 0);
                const int len = std::min(n - i, kChunk - ph);
                colour_.processRun(L + i, R + i, len, ph);
                i += len;
            }

        // 1.40 Looper: records the bus here and plays the take back into it (before Grain, so the
        // loop goes through the cloud, the strings and the FX). Skipped entirely while idle.
        {
            const bool on = getBool(kLoopOn), btn = getBool(kLoopRec);
            looper_.set(on, clamp(pv(kLoopLvl) * 0.01f, 0.0f, 1.0f), clamp(pv(kLoopSpeed) * 0.01f, 0.25f, 2.0f), getBool(kLoopRev));
            const bool press = btn != lastLoopBtn_;
            if (!on) loopNoAuto_ = false;
            // Loop On with nothing recorded records a take first (not after a project load: the
            // take is not in the project; turn Loop off and on, or press LOOP REC).
            const bool first = on && !loopNoAuto_ && looper_.state() == Looper::kEmpty;
            lastLoopBtn_ = btn;
            // 1.51.1: the take buffer is made by the looper's worker on first use; here only a request
            // flag (atomic). A press waits for it ("Loading"), then records as before.
            if (press) { loopPressPending_ = true; looper_.retry(); }
            if (on || loopPressPending_) looper_.request();
            if (looper_.failed()) loopPressPending_ = false;
            if ((loopPressPending_ || first) && looper_.ready())
            {
                loopPressPending_ = false;
                static const int kBars[5] = {1, 2, 4, 8, 16};
                const double bpb = beatsPerBar_ > 0.0 ? beatsPerBar_ : 4.0;
                const double bpm = ppqPerSample_ > 0.0 ? ppqPerSample_ * 60.0 * (double)sr_ : 120.0;
                const double lenS = (double)kBars[clamp(getInt(kLoopBars), 0, 4)] * bpb * 60.0 / bpm * (double)sr_;
                int barIn = -1;
                if (starSong_ && ppqPerSample_ > 0.0)
                {
                    const double next = std::ceil(blockPpq_ / bpb - 1.0e-9) * bpb;
                    barIn = (int)std::lround((next - blockPpq_) / ppqPerSample_);
                }
                looper_.arm((int)std::lround(lenS), barIn);
            }
            if (looper_.needsRun() && R != L) looper_.process(L, R, n);
            loopStateSnap_.store(looper_.loading() && (loopPressPending_ || first) ? 5 : looper_.failed() && on ? 6 : (int)looper_.state(), std::memory_order_relaxed);
            // 1.52.1: the screen read "Loading" and the buffer is there (or failed): one display update
            // so the MPC re-reads the text (it does not by itself). One atomic load per block otherwise.
            if (loadShown_.load(std::memory_order_relaxed) && !looper_.loading()
                && loadShown_.exchange(false, std::memory_order_relaxed)) requestDisplayUpdate();
        }

        // 1.15 Grain cloud, after Colour and before the tape. Skipped entirely while Grain Mix is
        // 0 and its ramp has ended (default): the legacy path is untouched.
        if (grain_.needsRun() && R != L) grain_.process(L, R, n, blockClock_);

        // 1.18 Sympathetic strings, after Grain and before the tape. Skipped entirely while Str Mix
        // is 0 and its ramp has ended (default): the legacy path is untouched.
        if (strings_.needsRun() && R != L) strings_.process(L, R, n, blockClock_);

        // 1.13.3 (Phase 19): a Tape Drive jump > 0.05 ramps over 128 samples (gains per sample,
        // tape low-pass cutoffs per 16 samples); smaller moves step per block as before.
        const bool drvRamp = drvJump_.update(drive_, 0.05f, mixSnap_);
        const float drv0 = drvRamp ? drvJump_.cur : drive_;
        if (drvRamp) satDrive_ = -1.0f;   // tape cutoffs are mid-ramp: recompute once it ends
        float satMix = clamp(drv0 * 3.0f, 0.0f, 1.0f);
        float pre = 1.0f + 5.0f * drv0, bias = 0.15f * drv0;
        float comp = 1.0f / (1.0f + 4.0f * drv0), biasOut = fastTanh(bias);
        if (!drvRamp && (!busCache_ || !sameBits(drive_, satDrive_)))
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
        // 1.13.2: a jump (> 0.05) of the delay / ensemble mix or the reverb dry / wet gain (knob
        // jump, program change, automation) ramps over 128 samples instead of stepping at the
        // block boundary. Smaller per-block moves (evolution, macros) apply at once, as before
        // (every factory program and Quality mode stays bit-identical to 1.13.1).
        // 1.50.3: every change ramps over 128 samples, small ones too. A slow Rev Mix turn (a new
        // value each block) or the Space / Dream macro glides stepped the dry / wet gains at each
        // block boundary (zipper: stresstest jumps, ABY Dark Matter, 16 boundary clicks in 0.4 s),
        // and a ramp nearing its end with blocks < 128 snapped its last <= 0.05. Values that do not
        // change are untouched. While the Mood macros settle after a reset / program change (their
        // ~60 ms glide from the previous program's values) the 1.13.2 rule stays (mixLegacy_), so
        // every factory program and every project renders bit for bit as 1.50.2.
        const float mixT[4] = {dlyMix_, ensMix_, revDry_, revWet_};
        bool mixRamp = false;
        for (int k = 0; k < 4; ++k)
        {
            const bool snap = mixSnap_ || (mixLegacy_ ? std::fabs(mixT[k] - mixCur_[k]) <= 0.05f
                                                      : mixLeft_[k] == 0 && mixT[k] == mixCur_[k]);
            if (snap) { mixCur_[k] = mixT[k]; mixLeft_[k] = 0; }
            else if (mixLeft_[k] == 0 || mixT[k] != mixTgt_[k])
            {
                mixStep_[k] = (mixT[k] - mixCur_[k]) * (1.0f / kFxTick); mixLeft_[k] = kFxTick;
            }
            mixTgt_[k] = mixT[k];
            mixRamp = mixRamp || mixLeft_[k] > 0;
        }
        mixSnap_ = false;
        float dlyMix = mixCur_[0], ensMix = mixCur_[1], revDry = mixCur_[2], revWet = mixCur_[3];
        // 1.9 Quality High: oversampled tape, crossfaded with the 1x stage (Normal / Eco skip it).
        const bool hiRun = hiT_ > 0.0f || hiCur_ > 0.0f;
        if (hiRun) tapeHi_.setCutoff(20000.0f - 12000.0f * drv0);
        // 1.25 Mono Bass: skipped entirely while Off and faded out (bit-identical to 1.24).
        const bool monoRun = mono_.begin(pv(kMonoBass) >= 0.5f, pv(kMonoFreq), n);
        // 1.61 Step Gate / Duck (NebulaRhythm.h), on the bus before Pulse and the tape: skipped entirely
        // while both are 0 and faded out (the 1.60 output bit for bit). Then the grid runs on.
        {
            const double qps = ppqPerSample_ > 0.0 ? ppqPerSample_ : 2.0 / (double)sr_;
            static const float kDuckBeats[4] = {2.0f, 1.0f, 0.5f, 0.25f};
            if (rhy_.begin(rhyQ0_, qps, rhyBeats_, pv(kStepGate) * 0.01f, getInt(kStepShape) == 1,
                           pv(kDuck) * 0.01f, kDuckBeats[clamp(getInt(kDuckDiv), 0, 3)], getInt(kDuckShape)))
            {
                if (R != L) for (int i = 0; i < n; ++i) { const float g = rhy_.next(); L[i] *= g; R[i] *= g; }
                else for (int i = 0; i < n; ++i) L[i] *= rhy_.next();
            }
            rhyFree_ = rhyQ0_ + (double)n * qps;
            if (rhyFree_ >= 1.0e9) rhyFree_ -= 1.0e9;
        }
        // 1.26 Pulse: skipped entirely while Pulse is 0 and faded out (bit-identical to 1.25).
        float pulseBeats = mpc::dsp::divisionBeats(getInt(kPulseDiv));
        {   // 1.33 Pulse Poly: N pulses in the time of M divisions (1:1 leaves the value as it was)
            const int pp = clamp(getInt(kPulsePoly), 0, kPolys - 1);
            if (pp != 0) pulseBeats = pulseBeats * kPolyM[pp] / kPolyN[pp];
        }
        // 1.36: a mod route to Pulse adds to the amount per 32-sample chunk (pulseRing_, written by
        // applyExtMod() at the chunk's control tick); no route: the 1.35 value, untouched.
        const float pulseBase = pv(kPulseAmt) * 0.01f;
        auto pulseAt = [&](uint64_t c) { return clamp(pulseBase + pulseRing_[(c / (uint64_t)kChunk) & (uint64_t)(kRing - 1)], 0.0f, 1.0f); };
        const float pulseAmt = pulseExt_ ? pulseAt(blockClock_) : pulseBase;
        const bool pulseRun = pulse_.begin(pulseAmt, pulseBeats,
                                           getInt(kPulseShape), pv(kPulseWidth) * 0.01f,
                                           starSong_ ? blockPpq_ : -1.0,
                                           ppqPerSample_ > 0.0 ? ppqPerSample_ : 2.0 / (double)sr_, pulseExt_);

        // 1.49 (CPU; same output bit for bit): High with constant tape settings (no Drive ramp in
        // this block) runs the oversampled tape TapeHi::kMaxBlock samples at a time
        // (TapeHi::processBlock: its FIR sums vectorised across time, bit-identical to process()
        // per sample with the same parameters; nothing between Pulse and the tape depends on the
        // samples before). The Pulse gain is applied in the same pass, in the same order.
        const bool hiBlock = hiRun && !drvRamp;
        float hiBuf[2][TapeHi::kMaxBlock], puBuf[2][TapeHi::kMaxBlock];
        int hiAt = 0, hiEnd = 0;
        for (int i = 0; i < n; ++i)
        {
            // FX parameters (incl. evolved ones) change only on the absolute 128-sample grid.
            const uint64_t c = blockClock_ + (uint64_t)i;
            if ((c % kFxTick) == 0)
            {
                revSend0_ = revSend1_; volG0_ = volG1_;
                fxTick(fxRing_[(c / kFxTick) & (kRing - 1)]);   // sets revSend1_
                // 1.13.3: an Ens Depth jump > 0.05 (knob, program change) glides over the next
                // 128 samples (the ensemble delay times stepped); evolution moves stay per tick.
                ensJump_.update(ensDepthCur_, 0.05f, false);
                // 1.16 Spectral Freeze: Freeze (Mode Spectral) latched on the same grid.
                // 1.66: the tail of Rev Mode Vast decays in its own (longer) time.
                spec_.tick(specOn_, quality_ == kQEco, revVast_ ? ShimmerReverb::vastDecay(revSize_) : 1.2f + 28.0f * revSize_ * revSize_);
            }
            // 1.20.1: reverb input diffusion for the samples up to the next tick (or block end).
            if (i == 0 || (c % kFxTick) == 0) reverb_.beginRun(std::min(n - i, kFxTick - (int)(c % kFxTick)));

            if (drvRamp && drvJump_.left > 0)
            {
                drvJump_.advance(1);   // the last step uses drive_ itself: same values as the block path
                const float d = drvJump_.left > 0 ? drvJump_.cur : drive_;
                satMix = clamp(d * 3.0f, 0.0f, 1.0f);
                pre = 1.0f + 5.0f * d; bias = 0.15f * d;
                comp = 1.0f / (1.0f + 4.0f * d); biasOut = fastTanh(bias);
                if ((drvJump_.left & (kEqPiece - 1)) == 0)
                {
                    satL_.setCutoff(20000.0f - 12000.0f * d, sr_); satR_.setCutoff(20000.0f - 12000.0f * d, sr_);
                    if (hiRun) tapeHi_.setCutoff(20000.0f - 12000.0f * d);
                    if (drvJump_.left == 0) satDrive_ = drive_;
                }
            }

            float l, r, hl = 0.0f, hr = 0.0f;
            if (hiBlock)
            {
                if (i == hiEnd)
                {
                    hiAt = i; hiEnd = std::min(n, i + TapeHi::kMaxBlock);
                    for (int k = i; k < hiEnd; ++k)
                    {
                        float a = L[k], b = R[k];
                        if (pulseRun)   // 1.26 Pulse (as below)
                        {
                            const uint64_t ck = blockClock_ + (uint64_t)k;
                            if (pulseExt_ && (ck % (uint64_t)kChunk) == 0) pulse_.setAmt(pulseAt(ck));
                            const float pg = pulse_.next(); a *= pg; b *= pg;
                        }
                        puBuf[0][k - i] = hiBuf[0][k - i] = a;
                        puBuf[1][k - i] = hiBuf[1][k - i] = b;
                    }
                    tapeHi_.processBlock(hiBuf[0], hiBuf[1], hiEnd - i, pre, bias, biasOut, comp, satMix);
                }
                l = puBuf[0][i - hiAt]; r = puBuf[1][i - hiAt];
                hl = hiBuf[0][i - hiAt]; hr = hiBuf[1][i - hiAt];
            }
            else
            {
                l = L[i]; r = R[i];
                if (pulseRun)   // 1.26 Pulse
                {
                    if (pulseExt_ && (c % (uint64_t)kChunk) == 0) pulse_.setAmt(pulseAt(c));   // 1.36 route
                    const float pg = pulse_.next(); l *= pg; r *= pg;
                }
            }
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
                if (!hiBlock) { hl = l; hr = r; tapeHi_.process(hl, hr, pre, bias, biasOut, comp, satMix); }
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
            if (mixRamp)
            {
                for (int k = 0; k < 4; ++k)
                    if (mixLeft_[k] > 0) mixCur_[k] = --mixLeft_[k] == 0 ? mixTgt_[k] : mixCur_[k] + mixStep_[k];
                dlyMix = mixCur_[0]; ensMix = mixCur_[1]; revDry = mixCur_[2]; revWet = mixCur_[3];
            }
            if (ensJump_.left > 0) ensJump_.advance(1);
            ens_.process(l, r, ensMix, ensJump_.cur);
            delay_.process(l, r, dlyMix);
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
            if (spec_.needsRun()) spec_.process(wl, wr);   // 1.16: Spectral Freeze (idle: skipped)
            l = l * revDry + wl * revWet;
            r = r * revDry + wr * revWet;
            if (monoRun) mono_.process(l, r);   // 1.25: lows of the master in mono

            // Output safety: DC blocker, master gain, limiter, soft clip.
            const float g = master_.process();
            l = sanitize(dcL_.process(l)) * g;
            r = sanitize(dcR_.process(r)) * g;
            if (volG0_ != 1.0f || volG1_ != 1.0f)   // 1.76 Volume routes (the SOLO's: before the BED joins)
            {
                const float vg = volG0_ + (volG1_ - volG0_) * ((float)((c % kFxTick) + 1) * (1.0f / kFxTick));
                l *= vg; r *= vg;
            }
            if (bare_) { L[i] = l; R[i] = r; continue; }   // 1.77 DUO: the two engines meet before the one output stage (duoOut())
            if (liveOut_) liveOutSample(l, r);   // 1.60 FADE OUT, Safety (skipped while both are off)
            limiter_.process(l, r);
            L[i] = softClip(l);
            if (R != L) R[i] = softClip(r);
        }
        if (liveOut_ && !bare_) liveOutEnd();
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
    static constexpr int kPubWater = 40;       // 1.36: words 40..41 live Water clock, 42..43 captured
    static constexpr int kPubSrc = 44;         // 1.44: words 44..54 live SrcState, 55..65 captured, 66 captured flag
    static constexpr int kSrcWords = 11;
    static constexpr int kPubWords = 67;
    static constexpr size_t kSrcBytes = 44;    // one SrcState in the extra state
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
    struct FxMod { float ens = 0.5f, bloom = 0.5f, shim = 0.15f, rev = 0.0f, fb = 0.0f, vol = 0.0f; };
    // Constellation step clock (steps): everything needed to replay the stars.
    struct StarState { double pos = 0.0; };
    // Phase 5 modulator phases (cycles): everything needed to replay the LFOs and Gravity.
    struct ModState { double lfo[Move::kLfos] = {0, 0, 0, 0}; double grav = 0.0; };
    // 1.44 the state of the 1.37 sources that CAPTURE / RECALL and the project keep: the Lorenz point
    // of Chaos, the Walk value / its smoothed value / its step counter, the Vox LFO phase. (Follow is
    // the bus level: it follows the sound, so it has no state of its own to recall.)
    struct SrcState { double x = -6.0, y = -8.0, z = 22.0, vlfo = 0.0; float walk = 0.0f, walkS = 0.0f; uint32_t walkN = 0; };

    // One chord tone of a voice: a stereo pair of oscillators that crossfades in and out.
    struct Slot
    {
        MorphOsc oL, oR;
        int off = 0;                     // semitones from the played note
        float c = 0.0f, cT = 0.0f;       // pitch offset in cents (glides on tuning changes)
        float g = 0.0f, gT = 0.0f;       // gain and its target (0 = fading out / free)
        float a0 = 0.0f, a1 = 0.0f;      // output gain at the start / end of the current chunk
        float expC = 0.0f, expV = 1.0f;  // 1.12.2: last exp2(c / 1200) and its input (exp2(0) = 1)
        float dia = 0.0f, diaT = 0.0f;   // 1.42 Diatonic progression: cents on top of c (glides in Prog Glide)
    };

    struct Voice
    {
        MorphOsc o1[kMaxUni], o2[kMaxUni];
        Slot slots[kSlots];
        float tune = 0.0f, tuneT = 0.0f; // tuning offset of the played note in cents
        float dia = 0.0f, diaT = 0.0f;   // 1.42 Diatonic progression: this note's cents beyond progCents_
        float subPh = 0.0f, subInc = 0.0f;
        VoiceLP fl, fr;                  // 1.12.2: SVF low-pass with shared coefficients
        AmpEnv env;                      // 1.35 (was ADSR: same output at the default curves)
        float envAtk = -1.0f, envRel = -1.0f;   // 1.12.2: last env.set() arguments (-1 = none)
        float envDec = -1.0f, envSus = -1.0f, envAc = 0.0f, envRc = 0.0f;   // 1.35
        int note = -1;
        float vel = 1.0f, baseHz = 440.0f;
        bool gate = false;       // key (or capture) still down
        bool held = false;       // owned by the Hold system
        bool fadeRel = false;    // released by the Hold system: use Hold Fade
        uint32_t order = 0;
        float strumEnv[kSlots] = {}, strumLvl[kSlots] = {};   // 1.27 Strum: per chord-tone envelope
        int strumLast = -1;              // 1.61: the chord tone the last strum step played (Ratchet repeats it)
        float swellMs = 0.0f;            // 1.60 Swell In: this note's attack is stretched to the swell's end (0 = none)
        VoiceLP f2l, f2r;                // 1.31 filter 2 (own state, coefficients per control tick)
        VoiceLP fw, fwr;                 // 1.65 LP24 Warm: the fixed-Q (0.707) stage after filter 1 (own state)
        // 1.65 filter envelope (control rate): fenv = the envelope (0..1), fenvBite = the Bite overshoot still on top,
        // fenvStage 0 attack, 1 fall / sustain, 2 release; age = control ticks since the note-on (VLFO Delay);
        // cutOfs = this voice's cutoff offset in octaves (envelope x Flt Env Amt + velocity + key).
        float fenv = 0.0f, fenvBite = 0.0f, fenvRelCoef = 0.0f, cutOfs = 0.0f;
        float cutSet = -1.0f, resSet = -1.0f;   // the cutoff / resonance its coefficients were made for (-1 = shared)
        int fenvStage = 2;
        uint32_t age = 0;
        MorphOsc sh1, sh2;               // 1.33 subharmonics of Osc 1 / Osc 2 (mono, centre)
        // 1.34 Cross FM: this voice's oscillator sum (mono, low-passed) of the current chunk and of
        // the previous one (what the other voices read), modulator low-pass states.
        float xfmCur[kChunk] = {}, xfmPrev[kChunk] = {};
        float xfmLp = 0.0f, xfmLpU[kMaxUni] = {};
        float xfmEg = 0.0f;              // envelope x velocity at the chunk start (latched in xfmTick)
        float combLp[2] = {0, 0};        // 1.31 comb: loop damping state (buffer in combBuf_)
        int combW = 0;                   // 1.31 comb write position
        float drift[2] = {0, 0}, driftT[2] = {0, 0};
        int driftCnt[2] = {0, 0};
        Xorshift32 rng;
        TexVoice tx;                     // 1.20 Texture heads (own random generator)
        // 1.74 the BED (NebulaDuo.h; all 0 in the SOLO): the glide to the note (cents, counted in control ticks), the
        // oscillators' snap to the chord (cents), the note the vibrato phase belongs to, the voice's part in the chord.
        float gl = 0.0f, glFrom = 0.0f, glT = 0.0f, glLen = 0.0f, oc1 = 0.0f, oc2 = 0.0f;
        int vibNote = 0, role = -1;
    };

    // Defined in NebulaSetup.h.
    void prog(const char* name, const std::vector<std::pair<int, float>>& ov);
    // 1.68: the brace lists of the programs go through the vector form (DST programs build theirs from a shared base).
    void prog(const char* name, std::initializer_list<std::pair<int, float>> ov) { prog(name, std::vector<std::pair<int, float>>(ov)); }
    void orderPrograms();   // 1.48: the MPC's list in sound families (NebulaSetup.h)

    static uint32_t mutHash(uint32_t x);
    float mutRnd(uint32_t press, int what, int salt) const;
    void mutF(uint32_t n, float a, int i, float lo, float hi);
    void mutC(uint32_t n, float a, float p, int i, std::initializer_list<int> set_);
    void mutLean(uint32_t n, float full, int dir, const float* prev);   // 1.64 Mut Dir
    static float shapeGain(float p);
    void mutate();
    // 1.23 MUTATE history (NebulaSetup.h). UI thread, inside the mutating_ guard.
    void histApply(int step, bool forward);
    void histClear();
    void histPublish();
    bool histLock();   // spin on mutating_ (never the audio thread); false = gave up

    // Defined in NebulaControls.h.
    void readParams(const mpc::ProcessContext* ctx);

    void applyMacros(int frames);

    void layoutUnison();

    void fxTick(const FxMod& m);

    // Defined in NebulaModulation.h.
    void handleEvoControls();

    uint32_t soundHash() const;
    uint32_t soundHashCached();

    static float wowValue(float wow, float wowPh, float flPh);

    void evolveTick(bool advance);

    // Defined in NebulaState.h.
    void publishEvo();
    void readPub(uint32_t* w) const;
    static void packEvo(const EvoState& e, uint32_t* w);
    static void packMod(const ModState& m, uint32_t* w);
    static void packF64(double d, uint32_t* w);
    static double readF64(const uint8_t* p);
    static void readMod(const uint8_t* p, ModState& m);
    static void packSrc(const SrcState& s, uint32_t* w);   // 1.44: kSrcWords words (also the extra state)
    static bool readSrc(const uint8_t* p, SrcState& s);
    SrcState getSrc() const;
    void setSrc(const SrcState& s);
    static void put32(std::vector<uint8_t>& out, uint32_t v);
    static uint32_t get32(const uint8_t* p);
    static float getF(const uint8_t* p, float lo, float hi);
    static void readEvo(const uint8_t* p, EvoState& e);

    void adoptEvoState();

    // Defined in NebulaModulation.h.
    void modTick(bool advance);

    void flyTick();

    void starTick();

    void starTrigger(int64_t k, float lvl = 1.0f, bool euc = false);   // 1.61: + level, Euclid hit (no Star Density)

    void renderStars(float* outL, float* outR, int from, int n, int phase);

    void waterTick();

    void harmonyTick();

    void colourSnapshot(Colour::Tick& t);

    void assignTones(Voice& v, bool snapNow);

    void snapControls();

    // Defined in NebulaVoices.h.
    void handleHoldControls(const mpc::ProcessContext& ctx);

    void handleMidi(const mpc::MidiEvent& ev);

    void handleExpress(const mpc::MidiEvent& ev);

    void updatePolyMax();

    float pressureTarget() const;

    void noteOn(int n, int vel);

    void noteOff(int n);

    void allNotesOff();

    Voice* findVoice(int n, bool includeHeld);

    int allocVoice(int n, bool held);

    void startVoice(int n, int vel, bool held);

    void releaseVoice(Voice& v, bool fade);

    void releaseHeld();

    int heldCount() const;

    void enforceHeldMax();

    void publishHeld();

    void setEnv(Voice& v, float rel);
    float voiceReso() const;

    void updateVoiceControl(Voice& v, const VoiceLPCoeffs* lp = nullptr);
    void fenvTick(Voice& v);   // 1.65 filter envelope, per control tick
    void voiceCut(Voice& v);   // 1.65 the voice's own cutoff and filter coefficients

    void controlTick();

    void render(mpc::ProcessContext& ctx, int from, int to);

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
    float ampDec_ = 2000.0f, ampSus_ = 1.0f, atkCurve_ = 0.0f, relCurve_ = 0.0f;   // 1.35
    float lowCut_ = 40.0f, airDb_ = 0.0f, drive_ = 0.0f, ensMix_ = 0.0f, ensDepthCur_ = 0.5f;
    float dlyMix_ = 0.0f, dlyTarget_ = 20000.0f, dlyFb_ = 0.4f, dlyTone_ = 3500.0f, revMix_ = 0.4f;
    float freeze_ = 0.0f, freezeT_ = 0.0f, freezeCoef_ = 0.01f;
    float revSize_ = 0.7f, revPre_ = 40.0f, revDamp_ = 0.4f;
    bool revLush_ = false; int shimInt_ = 0;   // 1.8 Rev Mode / Shim Interval
    // 1.66 effects: Rev Mode Vast (revLush_ is on with it, except in Eco), Dly Mode Ping-Pong, Dly Sat 0..1, Ens Mode
    // Vintage; applied in fxTick() (NebulaFx.h: setVast / setExt / setVintage).
    bool revVast_ = false, dlyPP_ = false, ensVintage_ = false;
    float dlySat_ = 0.0f;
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
    // 1.65 brass voice (NebulaVoices.h). fenvOn_ = a voice's cutoff can differ from cutHz_ (Flt Env Amt, Vel Bright or
    // Key Track set, or an envelope offset still gliding back to 0): every voice then gets its own coefficients at
    // the control tick (cutOfs + the shared log cutoff); otherwise the shared 1.64 coefficients, bit for bit.
    int subShape_ = 0;
    bool fenvOn_ = false;
    float fenvAmt_ = 0.0f, fenvSus_ = 0.6f, fenvBite_ = 0.0f, velBright_ = 0.0f, keyTrack_ = 0.0f;
    float fenvAtkStep_ = 1.0f, fenvFallCoef_ = 1.0f, fenvBiteCoef_ = 1.0f;
    float cutLogNow_ = 11.0f;   // log2 of the cutoff before its clamp (controlTick): the base of every voice's cutoff
    // 1.65 LP24 Warm (Flt Mode 5): a second, fixed-Q (Q 0.707, k = sqrt 2) stage after filter 1 per voice (states
    // fw / fwr; coefficients from the voice's own g). Linear stages commute: the same response as fixed-Q first.
    static constexpr float kWarmK = 1.41421356f;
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
    uint32_t hashNorm_[kNumParams] = {}, hashVal_ = 0;   // 1.20.1: soundHashCached() inputs / result
    int hashNotes_[kMaxHeld] = {}, hashNoteN_ = -1;
    bool hashValid_ = false;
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
    GrainCloud grain_;                                     // 1.15 Grain stage
    static constexpr int kNumGrain = kGrainFrz + 1 - kGrainMix;
    SpectralFreeze spec_;                                  // 1.16 Spectral Freeze
    bool specOn_ = false;                                  // Freeze on with Freeze Mode Spectral
    std::vector<std::array<float, kNumGrain>> grainProg_;  // Grain values of each factory program
    // Grain defaults (Mix, Size ms, Dens /s, Pitch, Spray, Spread, Reverse, Freeze).
    static constexpr float kGrainDef[kNumGrain] = {0.0f, 120.0f, 12.0f, 0.0f, 20.0f, 60.0f, 0.0f, 0.0f};
    SympStrings strings_;                                  // 1.18 Sympathetic strings
    static constexpr int kNumStr = kStrDetune + 1 - kStrMix;
    std::vector<std::array<float, kNumStr>> strProg_;      // Strings values of each factory program
    // 1.19 (Phase 26): mod-matrix / Express values of the Grain and Strings destinations, one
    // entry per FX tick (like colRing_); the stages read them when they latch on the 128 grid.
    GrainCloud::Mod grainRing_[kRing];
    SympStrings::Mod strRing_[kRing];
    void stageModSnapshot();
    // Strings defaults (Mix %, Decay s, Bright %, Spread %, Range, Detune %).
    static constexpr float kStrDef[kNumStr] = {0.0f, 8.0f, 50.0f, 70.0f, 1.0f, 15.0f};
    TextureBank texBank_;                                  // 1.20 Texture files (constructor / prepare)
    TexturePlayer tex_;                                    // 1.20 Texture player (audio thread)
    static constexpr int kNumTex = kTexWidth + 1 - kTexMix;
    std::vector<std::array<float, kNumTex>> texProg_;      // Texture values of each factory program
    // Texture defaults (Mix %, slot, Pitch, Scan %, Pos %, Grain ms, Tone %, Width %).
    static constexpr float kTexDef[kNumTex] = {0.0f, 0.0f, 1.0f, 20.0f, 0.0f, 300.0f, 50.0f, 60.0f};
    Water water_;                                          // 1.22 Water stage
    MonoBass mono_;                                        // 1.25 Mono Bass (master)
    Pulse pulse_;                                          // 1.26 Pulse (drone bus, before the FX)
    // 1.27 Strum (chunk rate, audio thread): Amt and its glide, step clock in steps, settings.
    float strumAmt_ = 0.0f, strumAmtT_ = 0.0f, strumRing_ = 2.0f;
    double strumPh_ = 0.0, strumBeats_ = 1.0;
    int64_t strumStep_ = -1;
    int strumMode_ = 0;
    void strumTick();   // once per chunk, before the chord-tone gains (NebulaVoices.h)
    // 1.61 rhythm (NebulaRhythm.h; audio thread). rhy_ = the step gate / Duck bus stage and the grid
    // settings; rhyFree_ = the grid's position (quarter notes) while the MPC is stopped; rhyQ0_ = the
    // position at this block's first sample. rhythmTick() (per chunk, only while an Euclid layer or the
    // Steps source runs): the swung step under the chunk, a new step "fires" (after its Human delay).
    Rhythm rhy_;
    double rhyFree_ = 0.0, rhyQ0_ = 0.0;
    float rhyBeats_ = 0.25f;
    int eucStars_ = 0, eucDrops_ = 0, eucSparks_ = 0, eucRot_ = 0;
    bool rhyTickOn_ = false;           // an Euclid layer or the Steps source needs rhythmTick()
    int64_t rhyK_ = 0, rhyFiredK_ = INT64_MIN;
    bool rhyFire_ = false;             // this chunk: step rhyK_ fires (Euclid layers test their pattern)
    float rhyFireLvl_ = 1.0f;          // its level (Human)
    bool seqOn_ = false;               // a mod slot uses the Steps source
    float seqVal_ = 0.0f, seqGlide_ = 0.2f;
    int64_t seqK_ = INT64_MIN;
    float seqT_ = 0.0f;
    void rhythmTick();
    // 1.62 Cosmos (NebulaCosmos.h; audio thread). cosTick() once per chunk after waterTick(), only while
    // COSMOS is on or the stage still sounds; cosHz_ = Hz of the key's notes (0 = not in the key), rebuilt
    // when the key changes (cosSig_), cosGen_ counts the rebuilds.
    Cosmos cos_;
    float cosHz_[128] = {};
    uint64_t cosSig_ = ~0ull;
    int cosGen_ = 0;
    int eucPulsar_ = 0;
    void cosTick();
    bool keyTable();               // 1.64: rebuilds cosHz_ when the key changes (Cosmos, Endless, Satellite); true if it did
    bool keyDrone_ = false;        // 1.64: keyTable(): a note sounds (gate or Hold)
    // 1.67 City (NebulaCity.h; audio thread). cityTick() once per chunk after skyTick(), only while CITY is on or
    // the stage still sounds; it shares the key table (keyTable()) and the root.
    City city_;
    void cityTick();
    // 1.64 Endless + Satellite (NebulaSky.h; audio thread). skyTick() once per chunk after cosTick(), only
    // while one of them is on or still sounds.
    Sky sky_;
    void skyTick();
    // 1.64 Tide mod source: one slow sine per Tide Time (or Tide Bars of the song position while the MPC plays).
    bool tideOn_ = false, tideSync_ = false;
    double tidePh_ = 0.0, tideInc_ = 0.0, tideBeats_ = 32.0;
    float tideVal_ = 0.0f;
    // 1.61 Strum upgrades (Arp Pattern, Ratchet, Arp Chance, Accent, Human); at their defaults the
    // 1.60 strum runs unchanged.
    int arpPat_ = 0;
    float ratchet_ = 0.0f, arpChance_ = 1.0f, accent_ = 0.0f;
    bool arpExt_ = false;              // any of them (or Human) away from its default
    int64_t strumDue_ = -1;            // a step waiting for its Human delay
    float strumDueAt_ = 0.0f;
    int ratN_ = 1, ratDone_ = 1;       // the current step's ratchet count and hits played
    float ratLvl_ = 1.0f;
    std::vector<std::vector<float>> rhyProg_;              // 1.61: rhythm values of each factory program (1.62: + Cosmos)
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
    // rhyProg_ holds the tail: kRhyDef, then these.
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
    static float tailDef(int k) { return k < kNumRhy ? kRhyDef[k] : k < kNumRhy + kNumCos ? kCosDef[k - kNumRhy] : kX3Def[k - kNumRhy - kNumCos]; }
    // 1.31 multimode filter (audio thread). A config = filter 1 mode, filter 2 mode, route; a
    // change crossfades from the previous config (15 ms). fltExt_ = this chunk needs the extended
    // voice filter (anything but the plain low-pass): else the 1.30 render runs untouched.
    struct FltCfg { int m1 = 0, m2 = 0, route = 0; bool operator!=(const FltCfg& o) const { return m1 != o.m1 || m2 != o.m2 || route != o.route; } };
    FltCfg fltT_, fltCur_, fltPrev_;
    float fltFade0_ = 1.0f, fltFade1_ = 1.0f;          // crossfade prev -> cur over this chunk
    float fltFm_ = 0.0f, fltFmT_ = 0.0f, fltFm0_ = 0.0f;  // Flt FM depth (chunk glide; 0 = off)
    float flt2Oct_ = 0.0f, flt2Reso_ = 0.0f, flt2CutSet_ = -1.0f, flt2ResSet_ = -1.0f, flt2OctSet_ = 99.0f, flt2Mul_ = 2.0f;
    VoiceLPCoeffs lp2C_;
    bool fltExt_ = false, combOn_ = false;
    float combD0_ = 100.0f, combD1_ = 100.0f, combFb_ = 0.5f, combNorm_ = 1.0f;
    std::vector<float> combBuf_;                           // kMaxVoices x 2 x combLen_ (prepare())
    int combLen_ = 0;
    void fltTick();                                        // per chunk, in controlTick()
    void renderFilterExt(Voice& v, int vi, const float* bl, const float* br, const float* sp,
                         float* oL, float* oR, int n, int phase);
#if NEBULA_SIMD
    // 1.49 (CPU; same output bit for bit): renderFilterExt()'s filters for every voice side by side
    // (NEON on arm64), in place in the voices' buffers; stereo, comb off.
    void renderFilterExtSb(const int* fv, int nfv, float (*vb)[2][kChunk], const float (*subP)[kChunk], int n, int phase);
    template <int G>
    void filterExtRunG(VoiceLP* const* f1, VoiceLP* const* f2, VoiceLP* const* f3, const VoiceLPCoeffs* const* k1,
                       float* const* xs, const float* const* sps, int m, int n, int phase);
#endif
    std::vector<std::vector<float>> lateProg_;             // 1.25+: late values of each factory program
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
    static constexpr int kNumWater = kWaterWidth + 1 - kWaterOn;
    std::vector<std::array<float, kNumWater>> waterProg_;  // Water values of each factory program
    // Water defaults (WATER, Level %, Scene, Depth %, Drop Source, Density %, Notes, Scene Amt %,
    // Bed, Bed Level %, Waves %, Wave Period s, Abyss %, Sonar %, Submerge %, Width %).
    static constexpr float kWaterDef[kNumWater] = {0.0f, 70.0f, 0.0f, 0.0f, 1.0f, 35.0f, 1.0f, 50.0f,
                                                   1.0f, 40.0f, 0.0f, 9.0f, 0.0f, 0.0f, 0.0f, 70.0f};
    std::atomic<int> texMissing_{-1};                      // slot whose project file is missing (-1 none)
    std::string texMissingName_;                           // its name (UI thread: kept in the state)
    float texKeyHz(const Voice& v) const
    {
        float c = wowCents_ + bendCents_ + v.tune + modCents_ + progCents_ + v.dia;
        if (bhCents_ != 0.0f) c += bhCents_;   // 1.53 redshift
        if (v.gl != 0.0f) c += v.gl;           // 1.74 BED
        return v.baseHz * std::exp2(c / 1200.0f);
    }
    int texSlotOf(const char* file) const { const int i = texBank_.find(file); return i < 0 ? 0 : i; }
    std::atomic<int> writeRun_{-1};
    std::atomic<uint32_t> mutCount_{0};                    // 1.11: MUTATE presses (extra state v12)
    std::atomic<bool> lastMutBtn_{false}, mutating_{false};                        // in-order parameter writes seen (see parameterChanged)
    // 1.23 MUTATE history: the normalised values of every parameter before / after each of the
    // last kHist mutations that changed something (oldest first). histPos_ = steps that can be
    // undone; entries from histPos_ to histN_ can be redone. Owned by the thread holding mutating_.
    static constexpr int kHist = 8;
    struct MutStep { float before[kNumParams]; float after[kNumParams]; };
    MutStep hist_[kHist];
    int histN_ = 0, histPos_ = 0;
    // For the value texts: histPublish() writes the pending pair, the audio thread copies it to the
    // shown pair once per block (handleEvoControls), like the CAPTURE status. So a host that probes
    // the buttons' texts without running audio (the SDK's parameter dump) sees plain Off / On.
    std::atomic<int> histPosPend_{0}, histNPend_{0}, histPosSnap_{0}, histNSnap_{0};
    std::atomic<bool> lastBackBtn_{false}, lastFwdBtn_{false};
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
    // 1.13.1: extra state loaded but not yet adopted by the audio thread (reset()): a save in
    // between returns these bytes, not the stale published snapshot. UI / host thread only.
    std::vector<uint8_t> loadedExtra_;
    std::atomic<bool> loadedPending_{false};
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
    // 1.44 sources in CAPTURE / RECALL: srcCapValid_ = a capture made since 1.44 (a 1.37-1.43 project's
    // capture has none: RECALL leaves the sources running, as it did then).
    SrcState srcCap_, stagedSrc_, stagedSrcCap_;
    bool srcCapValid_ = false, stagedHasSrc_ = false, stagedSrcCapValid_ = false;
    bool stagedHasMod_ = false, stagedPreMove_ = false, modInit_ = false;
    int modShape_[Move::kLfos] = {}, slotSrc_[Move::kSlots] = {}, slotDst_[Move::kSlots] = {};
    double modInc_[Move::kLfos] = {}, gravInc_ = 0.0;
    float modEdge_[Move::kLfos] = {}, slotAmt_[Move::kSlots] = {}, gravity_ = 0.0f;
    // 1.13 tempo sync: LFO n synced, its division (quarter notes), Orbit Sync bars per segment.
    bool lfoSync_[Move::kLfos] = {};
    double lfoBeats_[Move::kLfos] = {4.0, 4.0, 4.0, 4.0};
    // LFO Div table (names in NebulaSetup.h), in quarter notes: 1/16 .. 16/1, dotted and triplets.
    static constexpr int kLfoDivs = 15, kLfoDivDef = 10;   // default 1/1 (one 4/4 bar)
    static constexpr double kLfoDivBeats[kLfoDivs] = {
        0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 4.0 / 3.0, 2.0, 3.0, 4.0, 8.0, 16.0, 32.0, 64.0};
    // Orbit Div table: bars of the MPC time signature.
    static constexpr int kOrbDivs = 8, kOrbDivDef = 3;     // default 4 bars
    static constexpr int kOrbDivBars[kOrbDivs] = {1, 2, 3, 4, 6, 8, 12, 16};
    float modCur_[kModN] = {}, modOff_[kModN] = {}, modPrev_[kModN] = {};
    float modSlew_ = 0.07f, modSlewCut_ = 0.03f, modCents_ = 0.0f, modDetMul_ = 1.0f, modCut_ = 0.0f, modReso_ = 0.0f;
    float busPan0_ = 0.0f, busPan1_ = 0.0f, busWid0_ = 1.0f, busWid1_ = 1.0f, busGain0_ = 1.0f, busGain1_ = 1.0f;
    float lastFbMod_ = 0.0f;
    float revSend0_ = 1.0f, revSend1_ = 1.0f;   // reverb send gain at the previous / current FX tick
    float volG0_ = 1.0f, volG1_ = 1.0f;         // 1.76: the Volume destination, likewise
    // 1.13.2: delay mix, ensemble mix, reverb dry, reverb wet: value used, target, ramp step / samples left.
    float mixCur_[4] = {0.0f, 0.0f, 1.0f, 0.0f}, mixTgt_[4] = {0.0f, 0.0f, 1.0f, 0.0f}, mixStep_[4] = {};
    int mixLeft_[4] = {};
    bool mixSnap_ = true;
    bool mixLegacy_ = true, macroSettledPrev_ = false;   // 1.50.3: 1.13.2 mix rule until the macros settle
    // 1.13.3 (Phase 19): jump ramps of Low Cut (log2 Hz), Air (dB), Tape Drive and Ens Depth (0..1).
    // update(): a move > thr starts (or retargets) a 128-sample linear ramp; a smaller one (or a
    // snap after reset) jumps there at once, exactly as before. advance(k): k samples on.
    struct JumpRamp
    {
        float cur = 0.0f, tgt = 0.0f, step = 0.0f;
        int left = 0;
        bool update(float t, float thr, bool snap)
        {
            if (snap || std::fabs(t - cur) <= thr) { cur = t; left = 0; }
            else if (left == 0 || t != tgt) { step = (t - cur) * (1.0f / kFxTick); left = kFxTick; }
            tgt = t;
            return left > 0;
        }
        void advance(int k)
        {
            if (k >= left) { left = 0; cur = tgt; }
            else { left -= k; cur += step * (float)k; }
        }
    };
    static constexpr int kEqPiece = 16;        // samples per coefficient update during a ramp
    JumpRamp lcJump_, airJump_, drvJump_, ensJump_;
    int flySrc_ = 0, flyNote_ = 36;
    uint32_t flyCount_ = 0;
    bool flyOn_ = false, flyReq_ = false, lastFlyBtn_ = false;
    float flyP_ = 0.0f, flyInc_ = 0.0f, flyD_ = 0.5f, flyDist01_ = 0.4f, flyBeta_ = 0.05f, flyDir_ = 1.0f;
    float flyDecay_ = 0.99f, flyOff_[4] = {};
    Move::Fly fly_;

    // Constellation (Phase 6): step clock (live, captured, staged), voices, settings.
    StarState star_, starCap_;
    double stagedStar_ = 0.0, stagedStarCap_ = 0.0;
    // 1.36 Water clock (32-sample ticks): k = clock_ / 32 + waterOff_ (free) or the song position
    // (Water Sync on, transport playing); CAPTURE stores it, RECALL rewinds the water to it.
    int64_t waterOff_ = 0, waterK_ = 0, waterCap_ = 0, waterLoadK_ = 0;
    bool waterLoadPending_ = false;
    double stagedWater_ = 0.0, stagedWaterCap_ = 0.0;
    bool stagedHasWater_ = false, stagedPreWsync_ = false, stagedPreSrc_ = false, stagedPreMacro_ = false;
    // 1.38 macros: knob value and three routes each (read per block, summed in modTick like Express).
    float macroVal_[4] = {}, macroAmt_[4][3] = {};
    int macroDst_[4][3] = {};
    bool macroOn_ = false;
    // 1.39 chord progression: the drone moves through scale degrees (progTick(), 32-sample grid).
    bool stagedPreProg_ = false;
    int progPat_ = 0, progBars_ = 2;
    double progPos_ = 0.0, progStepPerChunk_ = 0.0;
    int64_t progStep_ = -1;
    float progCents_ = 0.0f, progT_ = 0.0f, progCoef_ = 1.0f;
    // 1.56: the Parallel shift of the stars, Water's tuned events, the Strings and the Hawking sparks
    // (progLayT_ = the chord's interval in Parallel, 0 in Diatonic / Off; progLay_ glides there like progCents_).
    float progLay_ = 0.0f, progLayT_ = 0.0f;
    void progTick();
    // 1.42 Diatonic: the step's degree in the implied 7-note scale (progPcs_, Free = major, Min Pent =
    // natural minor), the parallel shift in semitones (progSemis_) and the fold (-12 when the degree's
    // root lies above the tritone). diaShift(pitch) = how far that pitch moves (semitones).
    bool progDia_ = false;      // Prog Mode Diatonic (the setting)
    // 1.49 CPU Guard (runtime only, never saved; NebulaControls.h guardUpdate()). Level 0 = no cap.
    static constexpr int kGuardMax = 4;
    static constexpr int kGuardUni[kGuardMax + 1] = {kMaxUni, 5, 3, 2, 1};
    static constexpr int kGuardVox[kGuardMax + 1] = {kMaxVoices, kMaxVoices, kMaxVoices, 6, 4};
    int guardSet_ = 0, guardLevel_ = 0;     // setting the state belongs to, thinning step
    float guardLoad_ = 0.0f;                // smoothed share of the block time used (1 = all of it)
    float guardT_ = 0.0f, guardSinceDown_ = 1.0e9f, guardWait_ = 4.0f;   // seconds
    float guardScale_ = 1.0f;               // tests only: scales the measured time (a slower CPU)
    std::atomic<int> guardLevelSnap_{0};    // for the value text (UI thread)
    void guardUpdate(int setting, double seconds, int frames);
    bool guardBites(int level) const;
    bool diaOn_ = false;        // Diatonic and a step is playing: the voices get their own shifts
    int progDeg_ = 0, progSemis_ = 0, progFold_ = 0;
    int progPcs_[7] = {0, 2, 4, 5, 7, 9, 11}, progIdx_[12] = {};
    void progScale();
    int diaShift(int pitch) const;
    int progPc(int pitch) const { return diaOn_ ? pitch + diaShift(pitch) : pitch; }
    void diaTargets(Voice& v, bool snapNow);
    // 1.40 looper (NebulaLoop.h): state for the Loop status text, edge detection of the buttons.
    Looper looper_;   // 1.74: built in the constructor's list (its worker also makes the BED)
    bool stagedPreLoop_ = false, lastLoopBtn_ = false, loopNoAuto_ = false, loopPressPending_ = false;   // 1.51.1: press waiting for the buffer
    std::atomic<int> loopStateSnap_{0};
    std::atomic<bool> loadShown_{false};   // 1.52.1: the Loop text was read as "Loading" (formatValue, UI thread)
    // 1.41 binaural space (binTick() per chunk after modTick; the render ramps across the chunk).
    bool stagedPreBin_ = false, binOn_ = false;
    bool stagedPreDia_ = false;   // 1.42
    bool stagedPreOrder_ = false; // 1.48: program numbers of 1.47 (Morph Target mapped)
    bool stagedPreGuard_ = false; // 1.49: CPU Guard Off
    bool stagedPreBh_ = false;    // 1.53: Black Hole off
    bool stagedPreXy_ = false;    // 1.57: XY pad at rest
    bool stagedPreSparks_ = false; // 1.59: Sparks at default
    bool stagedPreLive_ = false;   // 1.60: every live control at default, no scenes
    bool stagedPreRhy_ = false;    // 1.61: every rhythm parameter at default (off)
    bool stagedPreCos_ = false;    // 1.62: every Cosmos parameter at default (COSMOS Off)
    bool stagedPreX3_ = false;     // 1.64: Mut Dir and every extra (Tide, Endless, Satellite) at default
    bool stagedPreX4_ = false;     // 1.65: every brass-voice parameter at default (Sub Shape Sine, filter envelope off ...)
    bool stagedPreX5_ = false;     // 1.66: every effects parameter at default (Dly Mode Stereo, Dly Sat 0, Ens Mode Normal)
    bool stagedPreDuo_ = false;    // 1.74: DUO Off, its parameters at their defaults
    bool stagedPreCity_ = false;   // 1.67: every City parameter at default (CITY Off, not muted)
    float binDepth_ = 0.7f;
    nebula::Binaural bin_;             // ear delays / head shadow (NebulaBinaural.h, shared with Nebula FX)
    float rearCur_ = 0.0f, rearSlew_ = 0.05f;   // 1.45: behind-the-head amount (slewed), its coefficient
    void binTick();
    // 1.37 sources (modTick, 32-sample grid). Not part of CAPTURE / RECALL: they run on.
    bool chaosOn_ = false, walkOn_ = false, followOn_ = false, vlfoOn_ = false;
    double lzX_ = -6.0, lzY_ = -8.0, lzZ_ = 22.0, chaosDt_ = 0.0;
    float walk_ = 0.0f, walkS_ = 0.0f, walkStep_ = 0.0f, walkCoef_ = 0.0f;
    uint32_t walkN_ = 0;
    float followAcc_ = 0.0f, follow_ = 0.0f, followAtk_ = 0.0f, followRel_ = 0.0f, followShift_ = 0.0f;
    double vlfoPh_ = 0.0, vlfoInc_ = 0.0;
    int vlfoShape_ = 0;
    float vlfoPitchT_ = 0.0f, vlfoPitch_ = 0.0f;   // depth of the Vox LFO -> Pitch routes (per voice)
    float vlfoDelayTicks_ = 0.0f;                  // 1.65 VLFO Delay in control ticks (0 = the vibrato is there at once)
    float vlfoValue(double ph) const
    {
        const float p = (float)(ph - std::floor(ph));
        return vlfoShape_ == 0 ? mpc::dsp::fastSin01(p) : 4.0f * std::fabs(p - 0.5f) - 1.0f;
    }
    int waterSync_ = 0;
    double waterDivBeats_ = 1.0, waterBpm_ = 120.0;
    // 1.36 mod-matrix / Express routes to the Colour, Texture, Water, Pulse and Strum destinations.
    bool extMod_ = false, pulseExt_ = false;
    float extBase_[7] = {};
    float pulseRing_[kRing] = {};   // 1.36 Pulse route per 32-sample chunk (kRing chunks = 1024 samples >= a block)
    void applyExtMod();
    void sourceTick();   // 1.37
    bool stagedHasStar_ = false, stagedPreStar_ = false;

    // Express (1.7): live pad pressure and mod wheel. Targets are set by MIDI, smoothed on the
    // 32-sample grid. Routes: 0-1 pressure, 2-3 wheel.
    bool stagedPreExpr_ = false;
    bool stagedPreRev_ = false;
    bool stagedPreQual_ = false;
    bool stagedPreCol_ = false, stagedPreMut_ = false, stagedPreSync_ = false, stagedPreMorph_ = false;
    bool stagedPreGrain_ = false, stagedPreSpec_ = false, stagedPreStr_ = false, stagedPreTex_ = false;
    bool stagedPreWater_ = false, stagedPreLock_ = false, stagedPreMono_ = false, stagedPrePulse_ = false, stagedPreStrum_ = false;
    bool stagedPreFilt_ = false, stagedPreShim_ = false, stagedPreSubh_ = false, stagedPreXfm_ = false;
    bool stagedPreAmp_ = false;   // 1.35
    // 1.34 Cross FM (audio thread): depth glide (chunk rate, ramped per sample), mode, modulator
    // low-pass coefficient, the modulator of each voice this chunk (-1 = itself, Osc 2 -> Osc 1).
    float xfm_ = 0.0f, xfm0_ = 0.0f, xfmT_ = 0.0f, xfmTone_ = 0.6f, xfmToneSet_ = -1.0f, xfmLpA_ = 1.0f;
    int xfmMode_ = 0;
    bool xfmOn_ = false;
    int xfmSrc_[kMaxVoices] = {};
    void xfmTick();   // per chunk, in controlTick()
    // 1.33 subharmonics: levels (chunk glide like the sub) and divisors; polyrhythm ratios.
    float subh1_ = 0.0f, subh1T_ = 0.0f, subh2_ = 0.0f, subh2T_ = 0.0f;
    int subh1Div_ = 3, subh2Div_ = 4;
    static constexpr int kPolys = 9;
    static constexpr float kPolyN[kPolys] = {1, 3, 4, 5, 5, 7, 2, 3, 4};   // N steps ...
    static constexpr float kPolyM[kPolys] = {1, 2, 3, 4, 3, 4, 3, 4, 5};   // ... in the time of M divisions
    float shimBlend_ = 0.0f;   // 1.32 (readParams -> fxTick)
    int shimMode_ = 0;
    // 1.55 routes to the Cross FM / subharmonic / envelope / filter / shimmer destinations (Move::kXfm ..
    // kShimMd): the values readParams() read (bases) and the step offsets of the stepped ones (hysteresis).
    struct Base155
    {
        float xfm = 0, xfmTone = 0, sub1 = 0, sub2 = 0, sus = 1, ac = 0, rc = 0, f2oct = 0, fm = 0, bl = 0;
        int div1 = 3, div2 = 4, m1 = 0, m2 = 0, route = 0, shMode = 0;
    };
    bool ext155_ = false;
    Base155 b155_;
    int subStep_ = 0, f1Step_ = 0, f2Step_ = 0, shStep_ = 0;
    void apply155();
    // 1.68 routes to Amp Atk / Amp Rel / FEnv Atk / Drive / City Lvl / Evt Rate / Distance (Move::kAmpAtk ..
    // kCityDistD): the values readParams() read (bases).
    struct Base168
    {
        float atk = 2500, rel = 6000, fatk = 10, drive = 0, city = 0, rate = 0, dist = 0;
    };
    bool ext168_ = false;
    Base168 b168_;
    void apply168();
    // 1.69 routes to the Cosmos (Move::kCosLvlD .. kCosToneD): the values readParams() read (bases).
    struct Base169
    {
        float lvl = 0, whis = 0, chorus = 0, pulsar = 0, hiss = 0, stat = 0, tone = 0.5f;
    };
    bool ext169_ = false;
    Base169 b169_;
    void apply169();
    // 1.14 Program Morph: program names / values (constructor) and the morph engine (audio thread).
    std::vector<std::string> progNames_;
    std::vector<std::vector<float>> progVals_;
    std::vector<int> legacyProg_;   // 1.48: program number of 1.47 and older -> number in the list
    ProgramMorph morph_;
    mpc::MidiEvent subMidi_[kMaxMidiEvents];   // MIDI of one piece of a block (process())
    // A continuous parameter as the engine uses it: the knob value (A) while Morph is 0 (get()
    // itself: bit-exact 1.13.3), else morphed towards the target program (B).
    float pv(int i) const { return morph_.active() ? morph_.value(*this, i) : getA(i); }
    // 1.20.1 (Phase 29, CPU): get() with the last plain value remembered per parameter (same
    // normalised bits -> same toPlain() result; saves a pow() per log parameter per block). Audio
    // thread (and prepare / reset while the audio is stopped) only: readParams() via pv().
    float getA(int i) const
    {
        const float v = getNormalised(i);
        uint32_t b; std::memcpy(&b, &v, 4);
        PlainMemo& m = memo_[i];
        if (b != m.bits) { m.bits = b; m.plain = param(i).toPlain(v); }
        return m.plain;
    }
    struct PlainMemo { uint32_t bits = 0xFFFFFFFFu; float plain = 0.0f; };   // NaN bits: never a value
    mutable PlainMemo memo_[kNumParams];
    float polyPress_[128] = {};
    float chanPress_ = 0.0f, polyMax_ = 0.0f, wheelT_ = 0.0f, prsCur_ = 0.0f, whlCur_ = 0.0f;
    float exAmt_[4] = {}, exCoef_ = 0.25f;
    float exPow_[4] = {}, powerCur_ = 0.0f;   // 1.65 POWER: depth of each Express route set to POWER; the gesture now
    int exDst_[4] = {}, prsCurve_ = 1;
    Stars::Voice stars_[Stars::kPool];
    int64_t starLast_ = 0;
    int starSrc_ = 0;   // step clock source: 0 free, 1 song position, 2 Orbit
    bool starOn_ = false, starSync_ = true, starSong_ = false, starChord_ = false, starsActive_ = false;
    float starLvlT_ = 0.0f, starLvl_ = 0.0f, starA0_ = 0.0f, starA1_ = 0.0f;
    float starDens_ = 0.35f, starLen_ = 3.0f, starTone_ = 0.35f, starWidth_ = 0.6f, starKill_ = 0.99f;
    double starBeats_ = 2.0, starSec_ = 1.0;
    int starRange_ = 2, starOct_ = 0;

    // 1.53 Black Hole (NebulaControls.h bhTick / bhApply, layers in NebulaBlackHole.h).
    enum BhState { kBhIdle = 0, kBhFall, kBhInside, kBhBounce };
    void bhTick(bool advance);   // control grid, right after modTick()
    void bhApply();              // the effect on the values readParams() read (from bhBase_)
    void bhSpark(int64_t k, float vel, float lv);
    struct BhBase
    {
        float det = 0.0f, spr = 0.0f, lfoInc = 0.0f, cutLog = 0.0f, air = 0.0f, revDamp = 0.0f, revMix = 0.0f;
        float dly = 0.0f, grainSpread = 0.0f, grainSpray = 0.0f;
        double evoStep = 0.0, modInc[Move::kLfos] = {0, 0, 0, 0}, grav = 0.0, vlfo = 0.0, starSec = 1.0;
        bool spec = false;
    } bhBase_;
    BlackHole bh_;
    float bhKnob_ = 0.0f, bhRed_ = -12.0f, bhFall_ = 20.0f;   // Horizon 0..1, Redshift st, Fall Time s (per block)
    float bhSparks_ = 0.5f;          // 1.59 Sparks 0..1 (per block)
    float bhH_ = 0.0f;               // effective horizon 0..1 (knob + mod + collapse, glided ~0.1 s)
    float bhC_ = 0.0f, bhC0_ = 0.0f; // collapse amount 0..1 and its value when the fall / bounce began
    float bhP_ = 0.0f;               // fall / bounce progress 0..1
    float bhCents_ = 0.0f;           // redshift in cents (glided ~0.3 s), added to every pitch
    float bhTf_ = 1.0f;              // time factor (1 = normal time) for wow / flutter
    float bhCoef_ = 0.3f, bhCentsCoef_ = 0.1f, driftCoef0_ = 0.001f;
    float bhEnv_ = 0.0f;             // the drone's envelope sum (0..1) of the last control tick
    int bhState_ = kBhIdle;
    bool bhOn_ = false;              // the effect is applied (else every value is readParams()'s own)
    bool bhSpec_ = false;            // event horizon: Spectral Freeze held (hysteresis 0.85 / 0.9)
    bool lastColBtn_ = false, bhPress_ = false;
    std::atomic<int> bhStateSnap_{-1}; // for the COLLAPSE value text (UI thread); -1 = never pressed

    // 1.57 XY pad (XY X / XY Y, mod-matrix sources Move::kSrcXyX / kSrcXyY): the positions 0..1 read per
    // block, glided ~80 ms on the control grid in modTick() (snapped on reset / load). At rest (0) every
    // route from them adds exactly 0.
    float xyT_[2] = {0.0f, 0.0f}, xyCur_[2] = {0.0f, 0.0f}, xyCoef_ = 0.3f;

    // ---- 1.60 live performance (NebulaLive.h) ----
    void liveInit();
    void quiet(int i, float plain);
    float liveCurve(int c, float p) const;
    void storeScene(int s);
    void glideTo(const float* to, const uint8_t* set, float sec, int curve, uint64_t start);
    void glideStep(uint64_t gc);
    int64_t liveBarIn(const mpc::ProcessContext& ctx) const;
    bool liveWaits() const;
    void journeyStop(bool done);
    void journeyStart(uint64_t gc);
    void journeyNext(uint64_t gc);
    void favGo(int f, uint64_t start);
    void progGo(int pr, uint64_t start);   // 1.73: the set list's and the SOUNDS page's program change
    // 1.73 SOUNDS page
    void soundInit();
    void soundView(int type);              // the page shows this type (and the sound playing, when it is one of its)
    void soundSync(int pr);                // the page goes to program pr
    int sndProg_[nebsounds::kTypes][nebsounds::kSndSlots] = {}, sndN_[nebsounds::kTypes] = {};
    std::vector<int> sndType_, sndSlot_;   // per program: its type (-1 = on no page), its slot 1..36
    std::vector<const char*> sndLabel_;    // per program: its name on the page
    std::atomic<int> sndCur_{0}, sndReq_{0};   // the program chosen last; a tapped program + 1 (0 = none)
    int pendSnd_ = 0;
    void sceneGo(int s, uint64_t start);
    void liveTick(const mpc::ProcessContext& ctx);
    bool liveMoving() const;
    void liveReset(bool fresh);
    void liveParamChanged(int index, float plain, bool inRun);
    void liveEdited(int index);
    bool livePad(const mpc::MidiEvent& ev);
    bool liveCc(const mpc::MidiEvent& ev);
    float swellMs(bool newPhrase);
    void liveOutSample(float& l, float& r);
    void liveOutEnd();
    bool liveText(int index, float plain, std::string& out);
    void initLayer(int k);   // 1.63 Init Layer (NebulaLive.h)
    int padBaseNow() const   // the first note of Pad Notes (-1 = Off)
    {
        static const int kPadBase[6] = {-1, 0, 12, 24, 36, 48};
        return kPadBase[clamp(getInt(kPadNotes), 0, 5)];
    }

    // ---- 1.74 / 1.77 DUO (NebulaDuo.h) ----
    static constexpr int kRoles = 6;                 // bass, three of the triad, colour, top
    static constexpr int kDuoKey[4] = {kRoot, kScale, kTuning, kPlanet};
    static uint16_t duoScale(int scale);
    static void duoChordPcs(uint16_t mask, int c, int* o);
    std::string chordName(int c) const;
    int sndShown() const { return sndCur_.load(std::memory_order_relaxed); }

    // The outer instance: it owns the second engine and everything the two share. Which engine is the SOLO changes with
    // SET AS BED; nobody else may assume that the outer instance is the one being played.
    enum Job { kJobResume = 0, kJobClone };
    enum View { kSoloTwo = 1, kEditBed = 2 };        // view_
    enum Msg { kMsgNone = 0, kMsgHold, kMsgIsBed, kMsgDone, kMsgBusy, kMsgNoRam };
    struct Note { uint8_t note = 0, vel = 0; };
    struct Over { int i; float n; };                 // a normalised value that wins over the one in a chunk
    static constexpr int kQueue = 32;
    const bool inner_;                               // made by top_
    Nebula* const top_;                              // the outer instance (itself, if it is the one)
    Nebula* two_ = nullptr;
    std::atomic<int> view_{0};
    Nebula& engine(bool bed) { return bed != ((view_.load(std::memory_order_acquire) & kSoloTwo) != 0) ? *two_ : *this; }
    Nebula& soloE() { return engine(false); }
    Nebula& bedE() { return engine(true); }
    Nebula& shown(int i);
    bool duoRuns() const
    {
        return !inner_ && (bedSt_.load(std::memory_order_relaxed) != 0 || view_.load(std::memory_order_relaxed) != 0 || getBool(kDuo)
                           || setReq_.load(std::memory_order_relaxed) || setSt_.load(std::memory_order_relaxed) != 0 || msgLeft_ > 0);
    }
    // Host calls (NebulaDuo.h).
    static VstIntPtr hostCall(AEffect* e, VstInt32 op, VstInt32 index, VstIntPtr value, void* ptr, float opt);
    static void hostSet(AEffect* e, VstInt32 index, float value);
    static float hostGet(AEffect* e, VstInt32 index);
    VstIntPtr hostSave(void** out);
    bool hostLoad(const uint8_t* data, size_t size);
    static bool chunkScan(const uint8_t* data, size_t size, size_t& end, std::vector<std::pair<std::string, size_t>>& at);
    void chunkLoad(Nebula& e, const uint8_t* data, size_t size, const std::vector<Over>& over);
    void overGlobals(std::vector<Over>& o) const;
    void stashLoad(Nebula& e);
    static int fromChords(int lead) { return lead == 3 ? 2 : lead + 1; }   // DUO Chords -> Chords By (Follow: the chord stays, on Pads)
    std::vector<uint8_t> chunkOut_, stash_;          // stash_: the BED of a project that DUO has not used yet (bedM_)
    Note stashNt_[kMaxVoices];
    int stashN_ = 0;
    std::atomic<bool> played_{false};
    uint8_t globalAt_[kNumParams] = {};
    // Making engines (bedM_ held, never the audio thread).
    bool bedMake(int job);
    void engineFresh(Nebula& e);
    static void bedJob(void* self);
    void duoPrepare();
    std::mutex bedM_;
    std::atomic<int> bedSt_{0};                      // 0 off, 1 asked for, 2 ready (the audio thread's), 3 no memory
    std::atomic<int> job_{kJobResume};
    std::atomic<const Nebula*> making_{nullptr};
    double bedRate_ = 0.0;
    bool bedHas_ = false;                            // the resting BED has a sound of its own (bedM_)
    uint8_t bedLoad_[kRoles] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};    // a loaded project's voicing (bedM_)
    // Audio thread.
    void duoPiece(mpc::ProcessContext& ctx);
    void duoMidi(mpc::ProcessContext& ctx, Nebula& s, Nebula* b, bool want);
    bool duoTakes(const mpc::MidiEvent& ev, Nebula& s, bool ready);
    void duoOut(float* L, float* R, int n, bool mix);
    void duoDisplay(int n);
    void duoMode(Nebula& b, bool fresh);
    void duoSend(int chord, int vel, int at);
    int duoDegree(int note);
    int duoLead(const mpc::ProcessContext& ctx, int chord, bool tap, bool fresh);
    void setTick(Nebula& s);
    void setSwap();
    void newChordEnd();
    void say(int msg);
    bool editTo(bool bed);
    void viewShow();
    void pairInit();
    void pairGo(int p, uint64_t start);
    void pairCheck();
    nebduo::AutoWalk duoAuto_;
    int leadMode_ = 0, leadVel_ = 90;
    bool leadTap_ = false;
    std::atomic<int> pairReq_{0};
    int pendPair_ = 0;
    int pairSolo_[nebduo::kNumPairs] = {}, pairBed_[nebduo::kNumPairs] = {};   // program numbers
    std::atomic<bool> setReq_{false}, pairNow_{false};   // pairNow_: the BED changes with the pair, no second wait
    std::atomic<int> setSt_{0}, setProg_{-1}, msg_{0};   // SET AS BED: 0 idle, 1 the old BED fades, 2 the new SOLO is being made, 3 called off by a load, 4 the two change places
    int msgLeft_ = 0;
    float setG_ = 1.0f;
    mpc::MidiEvent queue_[kQueue];                   // keys pressed meanwhile: the new SOLO's
    int queueN_ = 0, ncKeys_ = 0;
    bool ncDown_[128] = {};                          // NEW CHORD: the keys that play it
    uint64_t shellClk_ = 0, shellDisp_ = 0, shellTick_ = 0;
    std::atomic<int> editGuard_{0};                  // samples left in which a late knob value of the other sound is dropped
    std::atomic<int> bedProgCur_{0};
    int bedGen_ = 0, duoGen_ = 0;
    int duoChord_ = 0, duoLast_ = 1, duoShown_ = 0;
    bool duoRun_ = false, duoFd_ = false;
    float duoG_ = 0.0f, duoG0_ = 0.0f, duoG1_ = 0.0f, room_ = 0.0f, roomAtk_ = 0.02f, roomRel_ = 0.002f;
    float duoBuf_[2][kFxTick] = {};
    mpc::MidiEvent bedMidi_[kMaxMidiEvents];
    int bedMidiN_ = 0;
    std::atomic<bool> duoWait_{false};               // BED Sound waits for the bar line (text)
    std::atomic<uint32_t> duoPub_[2] = {{0xFFFFFFFFu}, {0xFFFFFFFFu}};   // the notes of the roles (project)

    // 1.76 modulation examples (NebulaExample.h).
    static constexpr int kExSlots = 6, kExNoRoom = 7, kExVals = 7, kExKeepReq = 100;
    std::atomic<int> exReq_{-1}, exSlot_{0}, exLfo_{0}, exOn_{0};
    std::atomic<float> exBak_[kExVals] = {};
    std::atomic<bool> exGlide_{false};
    static void exParams(int slot, int lfo, int* p);
    void exDrop();
    void exOff();
    void exGo(int e);
    void exTick();
    void exChanged(int index, float plain);
    void exReset();
    void exSave(std::vector<uint8_t>& out) const;
    void exLoad(const uint8_t* d, size_t size);

    // Either engine.
    void outTick();
    void duoKeepKey();
    bool duoKey_ = false, duoKeyOk_ = false;         // DUO is on: programs leave the key alone
    float duoKeyN_[4] = {};
    bool bare_ = false, engOnly_ = false;            // no output stage / a reset that leaves the shared output stage alone
    bool dispMove_ = false;
    std::atomic<bool> keepG_{false};                 // a preset for this engine only: the shared values stay
    std::atomic<bool> adopting_{false};
    uint8_t loadVoicing_[kRoles] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    const TextureBank* texShare_ = nullptr;
    // This engine is the BED (under_). As Played: an ordinary Nebula that holds its chord (chord_); else isBed_: six
    // voices play the chords of the key.
    bool under_ = false, isBed_ = false;
    void bedRole(bool bed);
    bool chordTake();
    void chordStart();
    void chordStop(bool fade);
    void chordPut(int note, int vel);
    void chordPublish();
    void bedHold();
    float seamSec() const { return under_ && bedSounds() ? std::max(2.0f, get(kSeamless)) : get(kSeamless); }
    Note chord_[kMaxVoices];
    int chordN_ = 0;
    std::atomic<uint32_t> chordPub_[5] = {};         // count, then note | vel << 8, two a word
    std::atomic<bool> chordNew_{false};              // a project's chord waits in chordIn_
    std::atomic<uint32_t> chordIn_[5] = {};
    void bedEvent(const mpc::MidiEvent& ev);
    void bedTick();
    void bedVoices(bool hit);
    void bedSet(int r, int note, bool hit);
    void bedGlide(Voice& v);
    void bedMod(float* raw) const;
    float bedOscSnap(int note, int semi) const;
    bool bedSounds() const;
    int role_[kRoles] = {-1, -1, -1, -1, -1, -1};    // the voice of each role (-1 = silent)
    uint8_t bedSaved_[kRoles] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};   // a project's voicing for the first chord
    int bedChord_ = 0, bedUp_ = 0, bedAlloc_ = -1;
    uint16_t bedMask_ = 0, bkMask_ = 0x05AD;         // the chord / the scale, above the key's root
    int bkRoot_ = 0, bkTuning_ = 0, bkPlanet_ = 0, bkOct_ = 0;
    bool bkPedal_ = true;
    float bkGlide_ = 1500.0f, drama_ = 0.5f, dramaT_ = 0.5f, bloom_ = 0.0f, bloomT_ = 0.0f, roomDark_ = 0.0f;
    uint32_t bedSig_ = 0;

    uint8_t scnSet_[kNumParams] = {};    // 1 = the sound: what a scene stores and a glide moves
    uint8_t progSet_[kNumParams] = {};   // 1 = also what a program change writes (set list, Seamless)
    int16_t rt0_[kNumParams] = {}, rt1_[kNumParams] = {};   // a routed depth's route parameters (-1 = none)
    std::atomic<float> scn_[8][kNumParams];   // the scenes (normalised); any thread
    std::atomic<bool> scnHas_[8];
    // The glide (audio thread).
    float glFrom_[kNumParams] = {}, glTo_[kNumParams] = {}, glLast_[kNumParams] = {};
    uint8_t glKind_[kNumParams] = {};    // 0 = left the glide, 1 continuous, 2 discrete (half-way), 3 V depth
    int16_t glIdx_[kNumParams] = {};
    int glN_ = 0, glCurve_ = 1;
    bool glActive_ = false;
    uint64_t glStart_ = 0;
    double glLen_ = 1.0;
    float glP_ = 0.0f, glHoldF_ = 0.2f;
    // Journey.
    bool jRun_ = false, jLast_ = false;
    int jSeq_[4] = {0, 1, 2, 3}, jN_ = 0, jPos_ = -1, jFrom_ = 0, jTo_ = 1;
    std::atomic<int> jState_{0}, jLeg_{0}, jSecs_{0};   // texts: 0 off, 1 running, 2 needs scenes, 3 done
    // Requests (UI thread / pads) and bar-quantized actions.
    std::atomic<int> sceneReq_{0}, favReq_{0}, sceneShown_{0}, sceneSnap_{0};
    std::atomic<bool> mutReq_{false}, songPlaying_{false}, dispReq_{false};
    int pendScene_ = 0, pendFav_ = 0, lastSetList_ = 0, liveProg_ = 0;
    bool pendMut_ = false, colPend_ = false, pendWait_ = false;
    uint64_t dispNext_ = 0, dispTick_ = 0;
    // Seamless: the sound before a program change.
    float prevNorm_[kNumParams] = {};
    bool prevValid_ = false;
    // Mutes (Water, Stars, Grain, Strings, Texture), Swell In, FADE OUT, Safety.
    static constexpr int kMutes = 7;   // 1.67: Water, Stars, Grain, Strings, Texture, Cosmos, City
    float muteG_[kMutes] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};   // 1.62: [5] = Mute Cosmos (1.67: [6] = Mute City)
    std::atomic<int> muteSnap_{0}, barSnap_{0}, initShown_{0};   // 1.63 texts: mutes fading (bits), MUTATE / COLLAPSE wait, last Init Layer
    static int muteParam(int k) { return k < 5 ? kMuteWater + k : (k == 5 ? kMuteCosmos : kMuteCity); }   // 1.62: the layer mutes (1.67: + City)
    uint64_t muteClock_ = 0, swEnd_ = 0;
    bool muteMoving_ = false;
    int evPos_ = 0;
    bool fadeLast_ = false, fdRun_ = false, fdDone_ = false, safetyOn_ = false, liveOut_ = false;
    float fdU_ = 0.0f, fdRate_ = 0.0f;
    std::atomic<int> fadeSnap_{0}, sfSnap_{0};
    float sfEnv_ = 0.0f, sfRef_ = 1.0f, sfG_ = 1.0f;
    float sfEnvA_ = 0.01f, sfEnvR_ = 0.001f, sfRefUp_ = 1.0e-5f, sfRefDn_ = 1.0e-5f, sfGA_ = 0.002f, sfGR_ = 1.0e-5f;
    // MIDI: pad notes, knob CCs (soft takeover).
    int padBase_ = -1, ccBase_ = -1;
    bool ccLive_[8] = {};
    float ccLast_[8] = {-1, -1, -1, -1, -1, -1, -1, -1}, ccSent_[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
};

// Member function definitions, by responsibility (Phase 12 split; pure move, 1.12.4).
#include "NebulaExample.h"      // 1.76 modulation examples
#include "NebulaSetup.h"        // constructor: parameters, factory programs; MUTATE
#include "NebulaState.h"        // extra state save / load, parameterChanged, formatValue
#include "NebulaControls.h"     // readParams, mood macros, unison layout, FX tick
#include "NebulaModulation.h"   // evolution, movement (LFOs, Gravity, Flyby), stars, harmony
#include "NebulaVoices.h"       // Hold system, MIDI, voice allocation, synthesis, render
#include "NebulaLive.h"         // 1.60 scenes, journey, set list, quantize, mutes, swell / fade, safety, pads
#include "NebulaDuo.h"          // 1.74 DUO: the second engine and its chords

// 1.77: MPC_PLUGIN_ENTRY with Nebula's own host calls on top (Nebula::create(), NebulaDuo.h).
extern "C" MPC_EXPORT AEffect* VSTPluginMain(audioMasterCallback host)
{
    if (host != nullptr && host(nullptr, audioMasterVersion, 0, 0, nullptr, 0.0f) == 0) return nullptr;
    return Nebula::create(host);
}
#if defined(__APPLE__)
extern "C" MPC_EXPORT AEffect* main_macho(audioMasterCallback host) { return VSTPluginMain(host); }
#endif
