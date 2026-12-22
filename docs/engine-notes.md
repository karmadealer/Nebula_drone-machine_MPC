# Nebula — engine notes

The design notes that used to open `src/Nebula.cpp`, kept as they were written, feature by feature (the version
tags say when each feature arrived; [HISTORY.md](../HISTORY.md) has the details per version). They describe what the
code does; where the code lives now (which engine owns what) is in [ARCHITECTURE.md](../ARCHITECTURE.md).
A few notes name functions by their old names (strumTick(), progTick(), startVoice(), …): the engine refactor
(1.78.1–1.78.12) moved them into the engines without changing what they do.

```text
PHASE 1: core drone engine, Hold system, filter/envelope, FX chain, 4 starter programs.
Parameter ids and order are PERMANENT; new parameters are appended at the end of the enum.

Source layout (1.12.4): this file holds the class (parameters, member data, declarations) and
prepare / reset / process; the other member functions are in NebulaSetup.h, NebulaState.h,
NebulaControls.h, NebulaModulation.h and NebulaVoices.h, included at the end of this file.

Signal flow
  Voice (max 8, "Voices" limits how many sound):
    Osc1 (morph Sine>Tri>Saw>Square, unison 1-7) + Osc2 (same) + Sub sine (-1 oct of Osc1)
    pitch = note + octave/semi/fine + Drift (slow random walk per voice) + Wow (tape wobble)
    -> stereo SVF low-pass (cutoff + slow filter LFO) -> amp ADSR x velocity (1.35: Decay /
       Sustain and Atk / Rel Curve; the defaults are the 1.34 attack-release envelope)
  Noise layer: white noise -> band-pass (Noise Tone) x level x sum of voice envelopes
  Bus: Low Cut (high-pass 20-200 Hz) -> Air (high shelf) -> Colour (1.10, off by default)
       -> Grain cloud (1.15, off by default) -> Sympathetic strings (1.18, off by default)
       -> Tape saturation -> Ensemble
       -> Stereo delay (sync, feedback, tone) -> Shimmer reverb (size, pre-delay, damping,
       Bloom, shimmer, Freeze) -> DC blocker -> Master -> limiter -> soft clip

Hold system (separate from Reverb Freeze), max 4 held notes:
  Normal : HOLD works like a sustain pedal.
  Latch  : HOLD keeps the last chord; a new chord (after all keys up) replaces it (crossfade).
  Drone  : notes are added to the drone; playing a held note again removes it.
  Layer  : the first chord after HOLD becomes the drone; later notes play normally on top.
  HOLD off releases the held notes with Hold Fade; RELEASE (every press) does too and keeps
  HOLD armed. Transport stop / All Notes Off: Normal releases everything; Latch, Drone and
  Layer keep the drone and release only notes that were not held. Program change keeps HOLD,
  its mode and the drone; the sound glides to the new program. Project reload restores the
  held notes (Latch/Drone/Layer) from the extra state.

PHASE 2: Evolution & Recall.
  Evolution engine: 8 slow "lanes", each a pure function of (seed, lane, evolution clock t):
    raw = mix(slow sine orbit, smoothstep-interpolated counter-hash random, Randomness)
  so the trajectory is fully deterministic: no wall time, no call counting. t advances by
  sample count (Evo Speed = segment length 120 s .. 2 s) or, with Orbit on and the transport
  playing, is derived from the song position (Orbit Len bars, periodic: same bar = same sound).
  Control work runs at ticks aligned to an absolute sample clock (32 samples; layout/FX every
  128), so the result does not depend on the host's block size.
  Lanes -> targets:  0 cutoff (+-1.25 oct)   1 osc1 morph   2 osc2 morph   3 osc1/osc2 balance
    [x Evo Depth]    4 unison detune (x0.5..x2)  5 osc2 pitch (+-9 ct)   [x Depth x (1-Stability)]
                     6 stereo spread + shimmer   7 ensemble depth + bloom + noise [x Depth x Movement]
  Discontinuities (Recall, Re-Evolve, Orbit on/off, locate, knob jumps) are absorbed by a glide
  offset that decays in ~1.5 s, so nothing jumps; the underlying trajectory stays exact.
  Evo Freeze stops the clock (the sound continues; different from Reverb Freeze).
  CAPTURE stores seed, generation, clock, filter-LFO and wow phases + a hash of the sound
  parameters and held notes; RECALL returns to it (glides, then replays the same trajectory);
  RE-EVOLVE picks a new seed: Variation blends the new random path with the preset's original
  one. CAPTURE's value text shows Empty / Exact (recall is fully reproducible) / Approx.

PHASE 3: Harmony & tuning (tables and pure functions in NebulaHarmony.h).
  Drone Voices: every sounding note gets up to 4 chord tones (5th, Oct, ..., Quartal) with
  Voicing (Close/Open/Wide) and Chord Oct. Each tone is a stereo pair of light oscillators
  (osc 1 shape) in a per-voice "slot" that sums into the voice filter, so a chord costs far
  less than extra voices. Slots crossfade (~1.5 s): a chord change keeps the common tones
  and fades only the ones that change. Root + Scale move chord tones onto the scale.
  Harmonic Drift: at harmony steps (every 2 evolution segments, from the evolution clock, so
  deterministic, recallable, Orbit-locked and stopped by Evo Freeze) one tone may be
  replaced or added; Stability limits how dissonant it may be (100 % = fifths/octaves only).
  Tuning: Equal / Just (played notes 5-limit just relative to Root, chord tones pure over
  their note; unison detune and drift still beat) / Cosmic (Just on a planetary tonic).
  Pitch changes from tuning glide (~0.3 s). Everything runs on the 32/128-sample grid.

PHASE 4: Mood macros (applied in readParams() on top of the parameters; every macro is
  smoothed ~60 ms and is bit-exact neutral at its default, so old programs sound identical):
  Drone  (50 = neutral): body - sub, chord level, noise, release/Hold Fade, lower Low Cut.
  Space  (50 = neutral): reverb mix/size/pre-delay, delay mix, width.
  Dream  (0 = off): unison spread + detune, wow, chorus, reverb size, Bloom, air.
  Memory (0 = off): darker filter, tape saturation, wow/flutter + drift, reverb damping, less
    shimmer/air, and a faint "dust" layer (tape hiss + sparse crackle) that follows the voices.
  Both Dream and Memory high = a distant, dreamy memory.

PHASE 5: Movement (shape math in NebulaMove.h; everything on the 32-sample grid).
  Mod matrix: 4 LFOs (Sine, Triangle, Saw, Square, S&H, Smooth random walk; 0.002-5 Hz, i.e.
  periods up to ~8 min) and 3 Gravity planets feed 8 slots (Source, Dest, Depth +-100 %).
  Destinations (at 100 %): Pitch +-200 ct, Detune x2^+-1.5, Cutoff +-3 oct, Reso +-0.5,
  Layer (equal-power osc1 <-> osc2, + = osc2), Pan, Width (bus M/S), Rev Send (gain into the
  reverb x0..x2), Dly Fdbk +-0.5 (hard max 0.95), Shimmer +-60 %. Saw/Square/S&H have ~50 ms
  soft edges, destinations are slewed (~10 ms; cutoff ~30 ms and rate-limited), so even all 8
  slots at full depth do not click. Bus pan/width/level and the reverb send ramp per sample.
  Gravity: three slow planets with period ratios 1 : 1.88 : 11.86 (Grav Period = planet 1);
  Gravity > 0 routes them to cutoff + detune (1), pan + width (2), reverb send + shimmer (3).
  They are also matrix sources (always running). LFO and Gravity phases are part of
  CAPTURE / RECALL (exact) and of the project (extra state v6).
  Flyby: FLYBY (every press) or a MIDI note (Fly Source, Fly Note; that note is consumed)
  flies the drone past like a comet: Doppler pitch up then down, pan sweep, level swell and a
  swell into the reverb. Fly Speed = pass length (30 s .. 3 s) and Doppler strength, Fly Dist =
  closest distance (near: strong and loud; far: subtle and reverberant), Fly Dir L>R / R>L /
  alternate / random. A new trigger during a pass starts a new one; the old one glides out.
  With every Phase 5 parameter at its default the output is bit-identical to Phase 4.

PHASE 6: Constellation (voice and step math in NebulaStars.h). The MPC discards plugin MIDI
  out, so the "stars" are an internal voice: sparse, slow notes in the drone's key, mixed
  into the synth bus before the FX (they go through tape, delay, shimmer reverb, movement).
  Notes: Root + Scale (Notes = Scale; with Scale Free the drone's own notes and chord tones),
  or only the pitch classes the drone is sounding (Notes = Chord); Star Range octaves up from
  the Root in octave 4 + Star Oct; Just / Cosmic tuning like the drone. Stars fire only while
  the drone has a note on (key or Hold). Step clock: Sync = Star Div of the MPC tempo (with
  the transport playing the step comes from the song position, so the same bar plays the
  same stars; stopped it runs on at the tempo); Free = one step every Star Rate seconds. With
  Orbit on and the transport playing, the step comes from the position inside the orbit.
  Each step: fire with probability Star Density; note / velocity / pan are a pure function of
  (evolution seed, step), so CAPTURE / RECALL / RE-EVOLVE / Orbit / project reload replay it.
  Voice: FM bell/pluck, 4 notes at once (a 5th steals the quietest with a 25 ms fade), every
  note decays by itself to -60 dB in Star Length: no note can hang, and transport stop,
  program change or CONSTELL off only stop new stars (ringing ones fade out naturally).
  With CONSTELL off (default) the output is bit-identical to Phase 5.

1.8 PREMIUM SPACE: Rev Mode Classic (default) runs the 1.7 shimmer reverb unchanged
  (bit-exact). Lush modulates all 8 FDN lines (8 slow incommensurate LFOs, 7-12 samples),
  adds a short allpass inside each line (denser, smoother tail) and replaces the 2-head
  octave shifter with a 4-head shifter (jittered 61-89 ms windows, low-pass before shifting)
  at Shim Intvl +12 / +7 / +19 / -12 st. Mode changes crossfade in ~100 ms; Freeze and the
  feedback limits are the same as Classic. Projects older than schema 9 load Classic.

1.9 QUALITY: Normal (default) = the 1.8 code path, bit-exact. Eco caps unison at 3 (extra
  oscillators fade out through the unison gain glide) and forces the Classic reverb (Lush
  crossfades out). High runs the tape saturation 2x oversampled (TapeHi, NebulaFx.h; 31
  samples latency), crossfaded with the 1x stage over ~30 ms. Factory programs do not contain
  Quality, so a program change keeps it. Projects older than schema 10 load Normal.

1.10 COLOUR (NebulaColour.h): formant filter (3 band-passes per channel, vowel morph A-E-I-O-U,
  Vowel Move from evolution lane 4, Fmt Shift) and 6 comb resonators tuned to the sounding
  pitch classes (snapshot every 128 samples, colRing_, so the output does not depend on the
  block size). Skipped entirely while Formant Mix and Reso Mix are 0 (default = bit-exact).
  Eco: 2 formants, 4 resonators. Programs stop before Quality; the Colour values of a program
  (after Quality) are applied by parameterChanged() at the end of the program's writes.
  Not a mod-matrix destination (new choices would change every stored destination value).
  Projects older than schema 11 load Colour off.

1.11 MUTATE (mutate()): every press of MUTATE moves a musical subset of the parameters towards
  a random point of safe ranges (Mutate Amt = distance, Mutate Harm = also the harmony), on the
  thread that writes the switch; deterministic from a press counter in the extra state (v12).
  Never pressed = bit-exact 1.10. Programs 28-39 (1.11 bank, EXP = Express family) appended.

1.13 TEMPO SYNC (params appended after Out L / Out R): LFOn Sync On = one LFO cycle per LFOn
  Div of the MPC tempo (120 BPM if none); while the transport plays the phase is the song
  position over the division (modTick, 32-sample grid: block-size independent, the same bar
  gives the same value), a start / locate / loop glides like a recall; stopped it runs on at
  the tempo from where it is. Orbit Sync On = one evolution segment per Orbit Div bars (instead
  of Evo Speed); with Orbit on, a whole number of segments per orbit. Every program sets Sync
  Off (parameterChanged). All Off (default) = bit-exact 1.12.4. Schema < 13 loads Sync Off.

1.14 PROGRAM MORPH (NebulaMorph.h; params appended after Orbit Div): Morph Target = a factory
  program (B), Morph = 0..100 % from the knob values (A, never written) towards it. Readers of
  continuous parameters use pv() (= get() while Morph is 0: bit-exact 1.13.3); discrete ones
  stay A. Morph glides on the 128 grid (0.5 s full range; a target change crossfades); while it
  moves, process() runs the block in pieces that end on that grid. Not program values (a
  program change keeps them). Schema < 14 loads Morph 0.

1.15 GRAIN (NebulaGrain.h; params appended after Morph): a granular cloud fed from the drone
  itself. The bus after Colour is recorded (mono) into a >= 3 s circular buffer; grains (Hann
  window, Grain Size 20-500 ms, Density 1-40 / s, Grain Pitch 0 / +12 / +7 / -12 st or a random
  one of these, Spray = up to 1 s further back, Reverse = share played backwards, Grain Spread
  = stereo pan) are mixed back equal-power by Grain Mix before the tape. Grain Freeze stops the
  recording (the cloud keeps playing what is held). Pool: Eco 12, Normal 32, High 48 grains.
  Skipped entirely while Grain Mix is 0 (default = bit-exact 1.14). Programs 40-43 (GRN) use it;
  their Grain values are applied with the Colour ones. Not in MUTATE (1.19: mod destinations).
  Continuous Grain params morph; Grain Pitch / Grain Freeze stay A. Schema < 15 loads Grain off.

1.16 SPECTRAL FREEZE (NebulaSpectral.h; Freeze Mode appended after Grain Freeze): Freeze Mode
  Classic = the reverb freeze above (default, bit-exact 1.15). Spectral = Freeze captures the
  magnitude spectrum of the reverb's wet output (3 frames, 0.37 s) and resynthesises it endlessly
  with random phases (STFT overlap-add, FFT 8192 / Eco 4096 at 44.1-48 kHz): no loop, so no slow
  beat or fade. The live reverb keeps running underneath (inputs keep entering it); the spectral
  layer glides in over 0.6 s, and Freeze off glides the live reverb back while the spectral layer
  decays like a tail (Rev Size decay time). Not a program value (like Quality: a program change
  keeps it); not morphed (discrete); zero cost unless Spectral is frozen. Schema < 16 loads Classic.

1.18 SYMPATHETIC STRINGS (NebulaStrings.h; 6 params appended after Freeze Mode): a bank of
  Karplus-Strong strings (Eco 6 / Normal 12 / High 16) tuned to the Harmony Root / Scale (Free =
  root, 2nd, 4th, 5th) and tuning (Equal / Just / Cosmic), from the root in octave 3 up over Str
  Range (1-3 octaves). The drone excites them through the bus (after Grain, before the tape): a
  string rings only where the drone has energy at its pitch or a partial, and keeps ringing for
  Str Decay (T60 1-30 s). Each loop: integer delay + Thiran fractional allpass + dispersion
  allpass (stiff-string partials) + loss low-pass (Str Bright) + loop gain < 1. Str Spread =
  stereo spread of the bank, Str Detune = fixed per-string mistuning up to +-12 ct.
  Unlike the Colour Reso (6 combs in one octave on the pitch classes being PLAYED, decay <= 12 s),
  the strings are fixed on the SCALE across octaves (they answer the drone sympathetically,
  including notes nobody plays), stiff and longer-ringing, and spread in stereo.
  Skipped entirely while Str Mix is 0 (default = bit-exact 1.16). Programs 44-46 (SYM) use it;
  their values are applied with the Colour ones. Not in MUTATE (1.19: mod destinations).
  Continuous Str params morph; Str Range stays A. Schema < 17 loads Strings off.

1.19 GRAIN / STRINGS MODULATION (no new parameter; schema stays 17): seven destinations appended
  at the end of the mod-matrix / Express Dest lists (Move::kGrainMix .. kStrBright: Grn Mix / Size /
  Dens / Spry, Str Mix / Dcy / Brt). Their slewed values (modCur_) are stored per FX tick in
  grainRing_ / strRing_ (like colRing_) and read by the stages when they latch on the 128 grid:
  Mix / Spray / Bright + 0.6 x mod, Size / Dens / Decay x 2^(2 x mod), clamped to the knob ranges.
  No route = offsets 0 = the 1.18 arithmetic (bit-exact). A route to Grn Mix / Str Mix runs its
  stage at Mix 0 (modOn). Old projects keep their plain index; soundHash() hashes the 1.18
  normalisation of the slot destinations so captures stay Exact. Programs 47-49 use them.

1.20 TEXTURE SOURCE (NebulaTexture.h; 8 params appended after Str Detune): WAV textures from
  Content/Textures/ (the first 8 by name = Texture slots 1-8; 5 factory ones rendered by
  make_textures.py) played PER VOICE by two smoothly windowed read heads half a grain apart: pitched
  to the key (Tex Pitch Key -12 / Key / Key +12 / Fixed), each grain (Tex Grain) starting at
  Tex Pos + a scan position that moves at Tex Scan^2 x real time (0 = frozen texture) + a fixed
  per-note offset + a small jitter. Mixed with the oscillators BEFORE the voice filter and amp
  envelope (equal power: osc x sqrt(1 - Mix) + texture x sqrt(Mix)), so Cutoff, Attack / Release and Hold apply
  to it. Tex Tone = tilt, Tex Width = stereo width (mono files: right channel read elsewhere in
  the loop). Files are decoded / resampled / loop-crossfaded / level-matched in prepare() only;
  empty slots and a project's missing file play a built-in generated texture. The state stores
  the slot AND the file name (schema 18): a project finds its file again when the slots moved.
  Per voice (not one bus layer) because a chord then plays the texture on every note, through
  the same filter / envelope, for about the cost of one more oscillator pair per voice.
  Skipped entirely while Tex Mix is 0 (default = bit-exact 1.19). Programs 50-52 (TEX) use it;
  their values are applied with the Colour ones. Continuous Tex params morph; Texture and Tex
  Pitch stay A. Not in MUTATE, not a mod destination. Schema < 18 loads Texture off.

1.23 MUTATE HISTORY (MUT BACK / MUT FWD, appended after Water Width): every MUTATE press that
  changes something stores the normalised values of all parameters before and after it (last 8).
  MUT BACK sets the parameters that press changed back to their values before it, MUT FWD sets
  them to the values after it (the other parameters, and any later edit of an untouched one, stay).
  A new MUTATE after BACK drops the redo steps. On the UI thread like MUTATE (thread-safe writes,
  requestDisplayUpdate), in the same mutating_ guard. The press counter is not rewound: a MUTATE
  after BACK continues the sequence (a new variation; FWD brings back the undone one), so the
  saved counter still gives the same parameters after a reload. The history is saved with the
  project (extra state v20); a program change clears it. Loading a project, a program or an old
  project never counts as a press. Not in the sound: the sound only changes through the
  parameters it writes.

1.24 MUTATE LOCKS (Lock Osc / Lock Filter / Lock FX / Lock Mod, appended after MUT FWD): a lock
  that is On makes MUTATE skip that family (Mutate Harm still decides Root / Scale / Tuning /
  Voicing / Chord Oct / Harm Drift). Every random number is a hash of (press, parameter, salt),
  so a skipped family does not change what the other families get: with every lock Off a press
  gives exactly the 1.23 parameters. Locks are user settings, not sound: not in programs (a
  program change keeps them), not in CAPTURE, not in Morph; saved with the project.

1.25 MONO BASS (Mono Bass / Mono Freq, appended after the locks): mid / side on the master after
  the reverb mix; the side goes through a 24 dB / oct high-pass at Mono Freq (NebulaMono.h), so
  the lows are mono. On / Off crossfades in 20 ms; Off and faded out skips the stage (output bit
  for bit 1.24). First of the "late" sound parameters (kLateFirst..): every factory program sets
  them (ProgramBank::late(), default off), Morph glides Mono Freq, older projects load with them off.

1.26 PULSE (Pulse / Pulse Div / Pulse Shape / Pulse Width, late parameters): a tempo-synced gate
  on the drone bus before the FX (NebulaPulse.h), so delay and reverb ring through the gaps.
  Locked to the song position while the MPC plays, free at the MPC tempo (120 BPM if none) when
  stopped. 2 ms gain glide, 20 ms Amt glide: no clicks. Pulse 0 and faded out skips the stage
  (output bit for bit 1.25).

1.27 STRUM (Strum / Strum Mode / Strum Div / Strum Ring, late parameters): the chord tones of
  Drone Voices play one at a time in a slow arpeggio (Up / Down / Up/Down / Random, sorted by
  pitch) while the drone itself (Osc 1 / 2, sub, layers) keeps sounding. Each step restarts that
  tone's envelope; it rings for Strum Ring (% of a step) and the others sit at 1 - Strum. Step
  clock like Pulse: song position while the MPC plays, free at the MPC tempo when stopped.
  Chunk-rate gains (the render already ramps them over each 32-sample chunk), 5 ms smoothing,
  20 ms Strum glide. Strum 0 and faded out leaves the chord-tone gains untouched (bit for bit 1.26).

1.31 MULTIMODE FILTER (6 late parameters): Flt Mode LP / BP / HP / Notch / Comb for the voice
  filter, a second filter (Flt2 Mode / Offset / Reso) in series or parallel (Flt Route), and Flt
  FM (audio-rate cutoff modulation at the osc 1 pitch). LP + Flt2 Off + FM 0 = 1.30 bit for bit.

1.32 SHIMMER (Shim Blend / Shim Mode, late parameters): Shim Intvl now also sets the Classic
  shimmer (when Rev Mode is Classic; before 1.32 Classic was always +12), Shim Blend adds a second
  shimmer voice a fifth above the interval, Shim Mode Reverse reads the shimmer backwards (long
  grains: reverse cascades), Swell ducks the reverb input and the shimmer at every new note and lets
  them bloom back. Default (+12, 0, Normal) = 1.31 bit for bit; 1.31 projects with Classic load +12.

1.33 SUBHARMONICS + POLYRHYTHMS (6 late parameters): per voice a subharmonic of Osc 1 (Sub1 Div
  / 2 .. / 16, Sub1 Level) and one of Osc 2 (Sub2 ...), in their oscillator's shape, mono into the
  voice filter (Subharmonicon-like undertones; low divisions become rhythmic). Pulse Poly / Strum
  Poly: N steps in the time of M divisions (3:2, 4:3, 5:4, ...), so Pulse, Strum and the stars can
  run in polyrhythm. Levels 0 and 1:1 = 1.32 bit for bit.

1.34 CROSS FM (Cross FM / XFM Mode / XFM Tone, late parameters): the drone modulates itself, like
  the cross-modulated voice pairs of an 8-voice drone organ. Each voice's oscillator sum (mono,
  low-passed by XFM Tone) phase-modulates the unison oscillators of another voice, one 32-sample
  chunk later (block-size independent): Pairs = voices sorted by pitch modulate each other two by
  two, Chain = each voice is modulated by the next one up (the top by the lowest), Self = inside
  every voice Osc 2 modulates Osc 1 (no delay). A voice without a partner modulates itself (Self).
  Phase modulation is bounded (the oscillator levels never change), so even full feedback cannot
  run away. Cross FM 0 = 1.33 bit for bit.

1.35 AMP ENVELOPE (Amp Decay / Sustain / Atk Curve / Rel Curve, NebulaEnv.h): defaults = 1.34.

1.36 THE GAPS CLOSED: Water Sync (late parameter; the tuned water events on a tempo grid, the
  song position decides while playing), the water clock in CAPTURE / RECALL and the project
  (schema 30, kPubWater), 8 mod / Express destinations appended (Move::kVowel .. kStrum, applied
  by applyExtMod() on the control grid, Colour through Colour::Tick, Pulse through pulseRing_),
  and MUTATE over Texture / Water / Mono Freq / Pulse / Strum while each is on (never switching
  one on or off; Lock Osc / FX / FX / Mod / Mod). Off / unused = 1.35 bit for bit.

1.37 MOD SOURCES: Chaos (Lorenz x), Walk (reflected random walk), Follow (synth-bus envelope) and
  Vox LFO (per voice for Pitch) appended to the Src lists (Move::kSrcChaos ..), six late settings;
  sourceTick() runs each only while a route uses it. Unused = 1.36 bit for bit.

1.38 MACROS: Macro 1-4 (late, 0 by default) with three routes each to any mod destination
  (Mac<n> Dest / Amt A-C), summed in modTick() like Express and slewed with the matrix. Macro 0 =
  1.37 bit for bit, routes or not.

1.39 CHORD PROGRESSION (Chord Prog / Prog Bars / Prog Glide, late): ChordProgression::tick() steps through scale
  degrees every Prog Bars (song position while playing, its own tempo clock when stopped) and
  glides ChordProgression::cents() (added to every voice's pitch, the Colour resonator follows). Off = 1.38.

1.40 LOOPER (NebulaLoop.h, after Colour, before Grain): LOOP REC / Loop On record 1-16 bars of the
  bus (on the bar while playing) into a 32 s buffer (64 s since 1.43) allocated in prepare(), played back with
  varispeed / reverse; Loop Grain opens the cloud while Loop is On. Loop / LOOP REC are kept on a
  program change; the take is not saved. Off with no take = 1.39 bit for bit.

1.41 BINAURAL (Binaural / 3D Depth): the movement stage pans as azimuths for headphones (ITD from
  Woodworth's spherical head, a head-shadow low-pass and level difference on the far ear; binTick()
  per chunk, ramped in the render). Off = the 1.40 movement stage unchanged.

1.42 DIATONIC PROGRESSION (Prog Mode, late): Parallel (default) moves the whole drone by the degree's
  interval (the 1.39 sound). Diatonic moves every tone - the played / held notes, the Drone Voices
  chord tones and the Harmonic Drift tones - by the same number of SCALE steps, so the chord quality
  follows the degree (I-vi in C major: C E G -> A C E). Notes outside the scale move with the scale
  note below them. On top of ChordProgression::cents() (the root's shift) each voice glides v.dia and each chord tone
  s.dia in Prog Glide; a new note or tone starts at its target. With Just / Cosmic tuning the moved
  notes are just to the Root again. Stars and water take the moved pitch classes. Parallel = 1.41.

1.43 LOOPER, LONGER: the take is stored as int16 (+-4.0 = full scale of the 16 bits, rounded, no
  dither: NebulaLoop.h explains why), so 64 s fit in the memory 32 s of floats took. The buffer is
  still allocated in prepare() for every instance (screen / Q-Link writes come on the audio thread;
  the MPC wants no large allocations at run time). Off / no take = 1.42 bit for bit.

1.44 SOURCES IN CAPTURE / RECALL: the Lorenz point of Chaos, the Walk value, its smoothing and step
  counter, and the Vox LFO phase (SrcState) are captured with the LFO phases and restored by RECALL,
  so the moment replays exactly; the project keeps them live and captured (extra state v37). A
  1.37-1.43 project has no SrcState: it loads as before and its RECALL leaves the sources running.
  Follow has no state of its own (it follows the bus). Never captured / recalled = 1.43 bit for bit.

1.45 BINAURAL FRONT / BACK: Gravity's pan planet behind the listener on half of its orbit and a Flyby
  receding after its closest point give a slewed rear amount (modTick, rearCur_); NebulaBinaural.h
  turns it into a pinna-like high-shelf cut (6 -> 3 kHz, up to -9 dB x 3D Depth) on the mid signal.
  Pan routes stay in front. Binaural Off, 3D Depth 0 or nothing behind = 1.44 bit for bit.

1.49 PERFORMANCE (CPU; every Quality mode bit for bit as 1.48): the multimode filter (1.31: BP / HP /
  Notch, filter 2, route, Flt FM, the mode crossfade) runs all voices side by side like the low-pass
  (VoiceFilter::renderExtSb; the comb stays per voice); High runs the oversampled tape 128 samples at a time
  (TapeHi::processBlock, vectorised across time) while Tape Drive is not ramping; the shimmer's
  two-head shifters (Classic, Blend, Reverse) and the Lush heads read their lines without the clamps
  their delays never reach. CPU GUARD (appended, default Off): the instance times its own process()
  and, while the smoothed share of the block stays over the chosen budget (60 / 40 / 25 %), thins
  itself one step at a time - Unison 5, 3, then Unison 2 + 6 voices, Unison 1 + 4 voices (new notes)
  - through the same unison gain glide as Eco (no click); it steps back after the load has stayed
  under half the budget for 4 s (8 s, 16 s ... if it had to thin again soon after). Off, or On and
  never over budget = 1.48 bit for bit. Never saved: a project reloads unthinned.

1.53 BLACK HOLE (Horizon / COLLAPSE / Redshift / Fall Time, appended after CPU Guard; NebulaBlackHole.h,
  bhTick / bhApply in NebulaControls.h): the effective horizon h = Horizon + mod routes (Move::kHorizon,
  appended), pulled to 1 by COLLAPSE over Fall Time and bounced back by a second press, glided ~0.1 s on the
  32-sample grid. readParams() keeps the values it read in bhBase_; bhApply() derives from them at every
  control tick: time dilation (LFO / evolution / mod LFO / Gravity / Vox LFO / drift / wow / free star clock
  x (1 - 0.96 h^2), echo time x (1 + h^2)), darkening (cutoff, Air, damping), spaghettification (Detune,
  Spread, Grain spread / spray), the event horizon (Spectral Freeze from 90 %, wetter mix). bhCents_ (Redshift
  x smoothstep(h), glided ~0.3 s) is added to every pitch (voices, chord tones, subs, texture, Colour
  resonator, stars, new water notes, strings). The bus layers (darkening low-pass, accretion disk, Hawking
  sparks) render after Water. h = 0 with nothing left: bhTick() is not called, no layer runs, every value is
  readParams()'s own (multiplications by 1 / additions of 0 on the way out): the 1.52 sound bit for bit.

1.55 MORE TARGETS (no new parameter): 14 mod / macro / Express destinations appended after Horizon
  (Move::kXfm .. kShimMd: Cross FM, XFM Tone, Sub1 / Sub2 Lvl, Sub Div, Amp Sus, Atk / Rel Crv, Flt Mode,
  F2 Mode, F2 Ofs, Flt FM, Shm Blnd, Shm Mode), applied by apply155() (NebulaControls.h) from applyExtMod()
  only while a route uses one (ext155_; else bit-exact 1.54); the stepped ones with hysteresis and only at
  click-free moments. MUTATE moves Cross FM / subharmonics (Lock Osc), filter modes / filter 2 / Flt FM
  (Lock Filter), Shim Blend / Mode (Lock FX) while in use, and the envelope's shape (Lock Mod).

1.56 CHORD PROG MOVES THE KEY LAYERS (no new parameter): with Prog Mode Parallel, ChordProgression::lay() (glided like
  ChordProgression::cents(), equal to it in Parallel) moves the Constellation stars (ringing ones glide with the drone,
  new ones start on the glide), the sympathetic Strings (strings_.shiftT = redshift + ChordProgression::lay(): they glide
  on their 128 grid, no restart while a 128-sample step stays under 30 ct) and the Hawking sparks; Water's
  new tuned events take the chord's target (ChordProgression::layT()), ringing ones keep their pitch. Diatonic: the layers
  keep their 1.42 behaviour (stars / water take the moved pitch classes, the strings stay on the scale,
  which holds every diatonic chord). Chord Prog Off, or stars / water / strings off = 1.55 bit for bit.

1.57 XY PAD (XY X / XY Y, appended after Fall Time; schema 41): two positions 0..100 % drawn as a touch pad
  on the HORIZON page (column 2). They are mod-matrix sources 12 / 13 (appended: Move::kSrcXyX / kSrcXyY),
  glided ~80 ms in modTick(); what they move is the program's mod routes: every factory program puts
  XY X and XY Y in its last two free slots (prog(): BHL X -> Horizon at its Macro 1 amount, the others
  X -> Cutoff in the direction of their Macro 1 tone, Y -> Rev Send). At rest (0 %, the default, a
  program change, an old project) a route adds exactly 0 and Cutoff / Rev Send / Horizon routes open no
  stage: 1.56 bit for bit. MUTATE leaves the positions and their routes alone.

1.59 SPARKS (appended after XY Y; schema 42): how many Hawking sparks the Black Hole throws out, 0..100 %.
  bhTick(): a = Sparks; sparks start at Horizon 0.35 + 0.5 (1 - a) and reach 2.5 a^1.32 per second at the
  horizon (50 % = from 60 %, up to 1 / s; 100 % = the 1.53..1.58 density, from 35 %, 2.5 / s, bit for bit);
  their level x (0.8 + 0.2 a); the white-hole burst throws ceil(3 a) sparks (3 at 100 %, none at 0).
  0 = no new spark. Default 50 %; every factory program 50 % except BHL Hawking Sparks (100 %); projects
  saved before 1.59 load 50 %. A program value (morphs), not a mod destination; MUTATE leaves it alone.

1.68 DST (no new parameter; schema 50): one destination list for mod slots, macros and Express. POWER keeps
  index 41 (the 1.65 Express choice) and becomes a mod-slot / macro destination too (modTick() adds the slewed
  route sum to the gesture); then Amp Atk, Amp Rel, FEnv Atk (x 2^(4 m)), Drive, City Lvl, Evt Rate and Distance
  (+0.6 m), applied by apply168() only while a route uses one (ext168_; else bit-exact 1.67). A scene and the
  MUTATE history store normalised values: loadExtraState() maps a destination saved before schema 50 from the
  41- (Express 42-) choice list. 12 DST programs (after TOUR) play the 1.65-1.67 brass voice, effects and City;
  their macros are Swell / Rain / Power / City and their XY pad X swell, Y rain.

1.80 MORE DESTINATIONS, COSMOS MUTATE, PP RATIO (PP Ratio appended at 445; schema 56): seven destinations appended
  after Volume (Move::kCosKeyD .. kRevModeD: Cos Key, Cos Wid, City Scn, CityTone, Dly Mode, Ens Mode, Rev Mode; 64
  choices), applied by apply180() (NebulaControls.h) from applyExtMod() only while a route uses one (ext180_; else
  bit-exact 1.79). Cos Key (cosmos and city keyAmt, as the knob), Cos Wid, CityTone: knob + 0.6 m. Stepped, with the
  quarter-step hysteresis of apply155(): City Scn +-6 (the beds glide 1.5 s), Dly / Ens Mode +-1, Rev Mode +-2; an
  effect mode takes a new step only when that effect's last mode crossfade has finished (EffectsEngine::dlySettled /
  ensSettled / revSettled: StereoDelay / Ensemble / ShimmerReverb::modeSettled()), so a switch is always one whole
  50 / 100 ms crossfade; Rev Mode keeps readEffects()'s Lush-in-Eco rule and processBlock() hands the bus revMode the
  mode played (the Classic shimmer interval). Routed effect values reach the bus at the block's end, like every
  routed effect value. Schema 56: oldDest() reads a scene, MUTATE history step or the example's backup (exBak_[1])
  saved before over 57 choices. MUTATE (Lock FX, while COSMOS is on): Cosmos Key / Width / Tone, and Whistlers +
  Whistle Fall, Mag Chorus + Chorus Rise, Pulsar + Pulsar Tone, Hiss, Static each only while above 0; Cosmos Level,
  Pulsar Rate, Euc Pulsar kept; Mut Dir Calmer / Livelier leans Whistlers / Mag Chorus. Its random numbers are hashes
  of (press, parameter, salt): every other parameter gets the 1.79 value. PP Ratio (the program tail's third part,
  kX4First; not live, not global, in scenes): StereoDelay::setExt(pp, sat, ratio) reads the right line at ratio x the
  left time in Ping-Pong (1.5 = the 1.66 `time_ * 1.5f`, bit for bit), the ratio gliding with the delay time's
  coefficient (snapped when Ping-Pong is silent); Nebula snaps it onto 2:1 3:2 4:3 1:1 3:4 2:3 1:2 within 0.02
  (PpRatio, NebulaTypes.h); the right line is prepared for 4.05 s (the same power-of-two buffer as 3.05 s).

1.81 CHORD BARS TAPS, NEW CHORD IN A PROJECT, ORB (no new parameter; schema 57): Chord Bars (kDuoBars) gains a fifth
  choice, Taps (nebduo::kTaps = 4). AutoWalk::In gets taps / next: with taps the song position and the stopped clock no
  longer move pos_ (follow = playing && !taps), and a next request (leadNext_, DuoState) moves one step at once (off_,
  the steps taken on top of the position; reset with the progression, fresh, and a song start). NEW CHORD in Auto + Taps
  is a step, switched off at once (duoPiece); a Chord Pad tap is one too (chordPadTap). With taps / next false the walk
  is the 1.80 walk (f181test compares it with a copy, 100000 random ticks). The bars of Taps read kBarsOf[3] (8), unused.
  NEW CHORD waiting for a chord (DUO on) is restored by a load of schema 57+ and waits while the BED is made
  (duoMidi: it ends only when DUO is off or bedSt_ == 3); older projects open with it off (NebulaDuo.h load path).
  Scenes and MUTATE history steps of schema < 57 hold Morph Target / Fav 1-8 / BED Sound normalised over 201 programs
  and Chord Bars over 4: StateCodec::oldDest() maps them (readScenes for v < 57).
  ORB (programs 201-208, kSkyPad / kDstBase bases, ProgramBank own stage) after NOR.

1.22.2 CPU (same output bit for bit, NebulaSimd.h): on arm64 the phase accumulators of the
  oscillators (unison, chord tones, sub) run four per NEON register, several registers side by
  side, and the voices' low-pass filters run after the voice loop two voices per register
  (VoiceLP::run); a voice in Sustain computes its envelope gain once per chunk. arm32 kept the
  1.22.1 scalar code up to 1.81 and runs the same vector code since 1.82; NEBULA_SCALAR forces the scalar code anywhere.
```
