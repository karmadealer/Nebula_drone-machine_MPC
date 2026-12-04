# Nebula

An ambient drone machine for Akai MPC standalone hardware, by KD.

**Status: version 1.68.0** — 1.68.0: **DST**: twelve factory programs, warm brass in a rainy night city (pressure plays POWER; macros Swell / Water / Power / City), and eight new mod destinations (POWER, Amp Atk, Amp Rel, FEnv Atk, Drive, City Lvl, Evt Rate, Distance). 1.67.0: **city**: a night-city ambience layer (**ARP CITY** page, the ARP page's free slots): seven street scenes (Traffic, Crowd, Wind, Holo Hum, Plant, Neon Buzz, Rooftop) and four kinds of events (sparks, flames, sirens, metal) with Event Rate, Event Mix, Distance, City Tone and City Width; Mute City on MIXER, a City pad in Init Layer; 9 parameters appended (409–417), CITY off = 1.66 bit for bit. 1.66.0: **effects**: **Dly Mode** (FX: *Ping-Pong*, echoes bouncing left / right at 2 : 3, with Dly Sync too); **Dly Sat** (FX: saturation in the delay feedback, repeats that thicken and darken); **Ens Mode** (FX: *Vintage*, a slow sweep plus a flutter for the Ensemble); **Rev Mode Vast** (REVERB: the Lush reverb in a 2.4 × larger space, a longer decay at every size, about 30 s at Rev Size 100 %); 3 parameters appended (406–408), schema 48, everything at default = 1.65 bit for bit; FX page row 4 (Q-Links 1–3). 1.65.0: **brass voice**: **Sub Shape** (ENGINE: Sine / Parabola, a rounder sub); a per-voice **filter envelope** (OSC MOD, second column: Flt Env Amt ±5 oct, Flt Env Atk, Flt Env Fall, Flt Env Sus) with **Env Bite** (a short flash after the peak), **Vel Bright** (velocity opens the filter) and **Key Track** (the cutoff follows the note); **LP24 Warm** (a new Flt Mode: two 12 dB stages, the first fixed, the second resonant); **VLFO Delay** (MOVE: the Vox LFO vibrato grows in after each note); **POWER** (a new Press / Wheel Dest: cutoff, level, detune, tape drive and ensemble in one gesture); 9 parameters appended (397–405), schema 47, everything at default = 1.64 bit for bit; OSC MOD regrouped (both subs in column 1). 1.64.0: **extras**: **Mut Dir** (MUTATE: Random / Darker / Brighter / Wider / Calmer / Livelier, which way every MUTATE press leans); **Endless** (EVOLVE, third column: a Shepard-Risset rise or fall that never ends, Glide or Scale in the key); **Satellite** (STARS, fourth column: a slow melodic line walking the scale); a **Tide** mod source (1–60 min or 8–256 bars, Tide Time / Tide Bars on EVOLVE); 11 parameters appended (386–396), schema 46, everything off = 1.63 bit for bit; Resample → Texture postponed. 1.63.0: **UI pack**: **Init Layer** pads on MIXER (a tap resets one layer's settings: Water, Stars, Grain, Strings, Texture, Cosmos; parameter 385, no Q-Link); a module's switch / Mix is the top Q-Link of its column on every page (CLOUD: Grain Mix / Tex Mix, RESONATE: Formant Mix / Str Mix moved up); a **Try:** line under the panels of every page; live texts (mutes *Fading* / *Back in*, MUTATE / COLLAPSE *Next bar*); the **XY pad plays each family's own module** (WTR water, GRN grains, SYM strings, ARP strum …; at rest every program as before); six **TOUR** programs (162–167). 1.62.0: **Cosmos**: a new stage like Water, for space (**COSMOS** page, LAYERS, fifth page): **whistlers** that fall onto the key's notes, the magnetosphere's rising **chorus**, a **pulsar** that clicks at a steady rate (CP 1919, Vela, Crab …) or on an Euclidean pattern of the rhythm grid (**Euc Pulsar**), the **cosmic hiss** (tuned to the key by **Cosmos Key**) and **radio static**; a **Mute Cosmos** pad on MIXER (pad note +21); six **CSM** factory programs (156–161); 16 parameters appended (369–384), COSMOS Off = 1.61 bit for bit; 32 pages (the MPC maximum). 1.61.0: **rhythm**: three new pages at the end of MOTION: **RHYTHM** (a 16-step **Step Gate** with Swing, Step Chance and Human; **Euclid** layers that put the stars, the water drops and the Hawking sparks on even patterns, in key; **Duck**, the drone breathing on the beat), **STEPS** (the 16 step levels, also a new mod source *Steps* with Seq Glide) and **ARP** (Strum with patterns, Arp Chance, Ratchet, Accent); 35 parameters appended (334–368), all at rest = 1.60 bit for bit. 1.60.0: **live performance**: a **LIVE** page (PLAY, first page: MUTATE / COLLAPSE / FADE OUT / JOURNEY, the four macros, eight **scene** pads with STORE, the XY pad), scenes that glide (Scene Glide), a **JOURNEY** through four scenes over minutes (MOTION, fifth page), bar-quantized scenes / MUTATE / COLLAPSE, a **SET LIST** of eight favourite programs with a **Seamless** program change (PLAY, fifth page), a **MIXER** page with five layer mutes, Swell In, FADE OUT, a Safety guard, a pad-note map and an MPK knob CC map (LAYERS, fifth page); MACROS moved to the MOD key, HORIZON's second column is the macros again; 36 parameters appended (298–333), all at rest = 1.59 bit for bit. 1.59.0: a **Sparks** knob (HORIZON page, parameter 297) sets how many Hawking sparks the Black Hole throws out: *Off* / *Sparse* (50 %, the new default: from Horizon 60 %, at most ~1 a second) / *Shower* (100 % = the 1.58 density), and the sparks have a warmer 2:1 FM voice (celesta-like, chosen by ear); every factory program is Sparse except BHL Hawking Sparks (100 %), older projects load Sparse; Horizon 0 plays bit for bit as 1.58. 1.58.0: the Black Hole's **Hawking sparks** are quieter (half the level, and they follow the drone's envelope) and softer (a gentle swell, less metal, a twinkling tremolo), so they sit inside the darkened drone instead of over it; Horizon 0 and every factory program at rest play bit for bit as 1.57. 1.57.0: the **XY pad**: one finger moves two things at once on the HORIZON page (PLAY, second page, second column); two new parameters **XY X / XY Y** (295, 296) that are new mod-matrix sources, and every factory program routes them (BHL: X pulls the Black Hole's Horizon like Macro 1; the others: X brightness, Y space); at rest (0 %) every program and project plays as before; 1.56.0: **chords move the whole key**: with Chord Prog in Prog Mode Parallel the Constellation stars, Water's tuned drops, the sympathetic Strings and the Hawking sparks follow the chord with the drone (ringing stars and strings glide in Prog Glide, new drops start on the chord); every factory program and project plays as before (no factory program combines Chord Prog with those layers); 1.55.0: **more to move**: 14 new mod-matrix / macro / Express destinations (Cross FM, XFM Tone, Sub1 / Sub2 Lvl, Sub Div, Amp Sus, Atk / Rel Crv, Flt Mode, F2 Mode, F2 Ofs, Flt FM, Shm Blnd, Shm Mode) and MUTATE also moves Cross FM, the subharmonics, the filter modes / filter 2 / Flt FM, Shim Blend / Mode and the envelope's shape (each only while in use); same sound for every program and project; 1.54.0: the **BHL** family, 8 factory programs that play the Black Hole (BHL Init, Slow Fall, Accretion Disk, Hawking Sparks, White Hole, Spaghetti, Event Horizon, Singularity), each resting in tune with Macro 1 on Horizon; every other program unchanged; 1.53.0: the **Black Hole**: a HORIZON page (PLAY, second page) where
**Horizon** pulls the drone towards a black hole (time slows, the pitch falls, an accretion disk orbits
your head, Hawking sparks, the reverb freezes at the event horizon), **COLLAPSE** falls in over Fall Time
and bounces back out as a white hole, **Redshift** sets how far the pitch falls; Horizon is a mod
destination; MAC B-C moved to the FX key; Horizon 0 = the same sound bit for bit; 1.52.1: the first Loop On no longer leaves "Load" on the screen (it reads
"Loading" for a moment, then the normal status); Nebula FX 1.11.4: Ens Depth glides without zipper; same
sound; 1.52.0: more real Water: real rain (a CC0 recording) in Rain, a real cave in Cave (four drip points in a small reverberant space instead of the ping-pong echo), the Water bed no longer repeats every 14 s, one drop (the recorded-drop replica; Drop Source is gone); 1.51.2: clearer words: Chaos Rate says how fast it moves ("Slow 0.20 x"), same sound; 1.51.1: the looper's memory (about 11 MB) is taken only by instances that use the looper, so several Nebulas with the looper off leave that RAM to the MPC; same sound; 1.51.0: every factory program plays at the same loudness (−19.8 LUFS ±1 LU): 45 programs, mostly the oldest ones and the WTR waters, changed only their Master level; your projects are unchanged; 1.50.3: robustness: turning Rev Mix or Space slowly no longer makes a faint zipper, and a stress test plays every factory program in every Quality mode, block size and sample rate (same sound bit for bit); 1.50.2: sea waves without crackle; 1.50.1: what the Q-Links move is always on the screen (a switch's alternative not in use is dimmed, no longer hidden), and the page texts (subtitle, signal-flow names, column captions) show on the MPC again (empty boxes on the Live III before); same sound; 1.50.0: the knobs say what they do: "Warm 2.2 kHz", "Hall 45 %", "Seasick 80 %", and every column caption says what its block is for (same sound bit for bit); 1.49: lighter on the MPC and a **CPU Guard**; 148 factory programs in sound families with **Start Here** first, four ready macros in every program, a QUICK hub (23 pages, at most four per function key). What changed for you, version by version: [CHANGELOG.md](CHANGELOG.md); developer notes: [HISTORY.md](HISTORY.md). New to Nebula? Start with [the first 5 minutes](#the-first-5-minutes-mpc-live-iii). Being tested on an MPC Live III (1.50, from 2026-11-28).
Hold system that keeps the sound alive after you let go of the pads, a slow filter, a tape →
ensemble → delay → shimmer-reverb chain with Reverb Freeze (Classic loop or Spectral), a deterministic evolution engine
that moves the sound slowly and can recall a moment exactly or re-evolve it, drone chords with
scales, slow Harmonic Drift and Equal / Just / Cosmic tuning, two mixable moods (Dream and
Memory), a QUICK first page with the controls that matter most, a modulation matrix (4 LFOs, 8 slots), three slow "Gravity"
planets, a Doppler "Flyby", a "Constellation" voice that plays sparse bell-like stars in the
drone's key, a Colour stage (vowel formant filter and a resonator bank tuned to the notes you
play), a Grain stage (a granular cloud made from the drone itself), a bank of sympathetic strings
tuned to the key that the drone makes ring, a Texture source that plays WAV files (5 factory
textures or your own) pitched on every voice, a MUTATE button for instant
variations (with BACK / FWD through the last 8), Program Morph, a Water stage (soft water drops tuned to the key, rain, a cave, rising
bubbles, ice, sea waves and the abyss, all synthesised), and 156 factory programs in 27 sound families,
**Start Here** first, each with four macros ready on QUICK.

## Requirements
- MPC OS 3.10.1 or later.
- Preferences → Enhancements (Beta) → Enable Enhancements and External Plugin Support.
- Copy `build/KD - VST - Nebula/` into a `VST2 Plugins` folder on an MPC drive.
- **Nebula FX** (the effect version of Nebula's space, `plugins/Nebula/NebulaFX`): copy
  `plugins/Nebula/NebulaFX/build/KD - VST - Nebula FX/` into the same `VST2 Plugins` folder and pick
  **KD → Nebula FX** in an insert effect slot. Both plugins can be installed side by side (own
  uid each); see `plugins/Nebula/NebulaFX/README.md`.
- Nebula is an instrument: it does not run on the MPC Sample (Nebula FX does, as Knob FX).

## The first 5 minutes (MPC Live III)
1. **Load it.** On a plugin track choose **External Plugins → KD → Nebula**. It opens on the **LIVE**
   page (function key 1, 1.60) with the preset **Start Here**; press function key 1 once more for **QUICK**.
2. **Make a drone.** Turn **HOLD** on (third column of QUICK), play a low pad and its fifth, then let go:
   the sound keeps going. Play a held note again to take it out, a new one to add it (up to 4).
   **RELEASE** fades everything out.
3. **Give it character** with the first two columns of QUICK (each column is one Q-Link group of four):
   the **Moods** (Drone = body, Space = reverb, Dream = wide and floating, Memory = old tape) and the
   **Macros**, which every preset sets up: **Macro 1** brighter (Dark on a bright preset), **Macro 2**
   Shine (shimmer), **Macro 3** Layer (towards the second oscillator) or Wide, **Macro 4** the preset's
   own module (Water, Texture, Grain, Strings, Pulse, Strum, Vowel) or Echo. The value says what it does:
   "Bright 40 %".
4. **Try the presets** while the drone holds (it glides to the new sound). The list goes by family:
   Start Here and the NEB classics, then the moods DRM (dreamy), COS (cosmic), MEL (melancholic), FRZ
   (frozen), ABY (dark), MOV (moving), EXP (play with pad pressure and the mod wheel), then one family
   per module, each starting with its **Init** (Start Here plus only that module switched on).
5. **Keep a moment.** Nebula evolves slowly by itself: press **CAPTURE** (fourth column) when you like
   it, **RECALL** to go back to it, **RE-EVOLVE** for a new path (**Variation** = how far it departs).
   Record the result with the MPC's Resample or Bounce.

Next: the [Italian tutorial](TUTORIAL.md) and the printable [cheat sheet](manual/Nebula-scheda.pdf).

## Signal flow
Voice (up to 8): Osc 1 + Osc 2 (each morphs Sine → Triangle → Saw → Square, unison 1–7 with
Detune and Spread) + Sub sine one octave under Osc 1 + (1.33) a subharmonic of Osc 1 and of Osc 2
(/ 2 … / 16, off by default), crossfaded with a WAV Texture (1.20; off by
default) → stereo resonant filter (slow filter LFO; 1.31: LP / BP / HP / Notch / Comb, + a second
filter in series or parallel, + audio-rate filter FM; default the low-pass alone) → amp envelope
(1.35: Attack / Decay / Sustain / Release with adjustable attack and release curves; default Sustain 100 %, Natural curves = the 1.34 attack-release envelope). Pitch drifts slowly per voice (Drift) and wobbles like tape (Wow).
(1.34) Cross FM: the voices' oscillator sums phase-modulate each other's unison oscillators (off by default).
Noise layer: band-pass noise that follows the playing notes.
Bus: Low Cut → Air shelf → Colour (formant filter, tuned resonator; off by default) → Grain
(granular cloud from the bus itself; off by default) → Sympathetic strings (off by default) → Tape Drive → Ensemble → Stereo Delay → Shimmer Reverb (+ Freeze)
→ DC blocker → Master → limiter → soft clip.
Movement (MOVE pages) modulates the voices (pitch, detune, cutoff, resonance, osc balance), a
pan / width / level stage on the synth bus, the reverb send, delay feedback and shimmer.
Constellation (STARS page) adds its notes to the synth bus before the movement stage and the FX,
so the stars go through tape, ensemble, delay and the shimmer reverb like the drone.

## Hold system
HOLD (switch) keeps notes sounding; RELEASE (switch) ends the held drone **every time it is
pressed** (its On/Off look has no meaning) and leaves HOLD armed. Hold Fade sets how long the
drone takes to fade when released or replaced. Up to 4 held notes; a 5th replaces the oldest.

| Mode | What HOLD does | Transport stop / All Notes Off |
|---|---|---|
| Normal | Works like a sustain pedal | Releases everything |
| Latch | Keeps the last chord; a new chord (after all keys are up) crossfades in | Drone kept |
| Drone | Each note is added to the drone; playing a held note again removes it | Drone kept |
| Layer | The first chord after HOLD becomes the drone; later notes play normally on top | Drone kept |

- Turning HOLD off releases held notes whose keys are up (with Hold Fade).
- Transport play does not change anything.
- Program change keeps HOLD, its mode and the drone; the sound glides to the new program.
- Saving and reopening a project restores the held notes (Latch, Drone, Layer) and the drone
  fades back in with the amp attack.
- The HOLD value text reads Off / Armed / Held n (the MPC refreshes it when it redraws the page).

## Evolution (EVOLVE page)
Eight slow "lanes" move the sound: filter cutoff (±1.25 oct), Osc1 / Osc2 morph, Osc1/Osc2
balance (scaled by **Evo Depth**); unison detune and Osc2 pitch (±9 cents) (scaled by Depth and
by 100 % − **Stability**); stereo spread, shimmer, ensemble depth, bloom and noise (scaled by
Depth and **Movement**). Everything stays inside the preset: offsets are added to your settings
and clamped to the parameter ranges; feedback limits are unchanged.

- **Evo Speed**: one evolution segment lasts 120 s at 0 % down to 2 s at 100 % (40 % ≈ 23 s).
- **Randomness**: 0 % = a smooth, periodic orbit; 100 % = a smooth random path.
- **Evo Freeze**: the evolution stops where it is; the sound (filter LFO, wow, voices) continues.
  This is not Reverb Freeze.
- **Orbit** + **Orbit Len** (4–64 bars): while the MPC transport plays, the evolution and the
  filter LFO follow the song position, looping every Orbit Len bars: the same bar gives the same
  evolution state. Stopped transport: the evolution runs free. Locating or looping glides (~1.5 s).
- **Orbit Sync** + **Orbit Div** (1.13; ORBIT page, key 5, second page): Orbit Sync On makes
  one evolution segment last Orbit Div bars (1–16) of the MPC tempo instead of Evo Speed
  (120 BPM when the MPC reports no tempo), so the sound changes in step with the music, stopped
  or playing. With Orbit on as well, an orbit holds a whole number of segments (Orbit Len / Orbit
  Div, at least 2): with Orbit Len 16 and Orbit Div 4 every 4 bars of the song start a segment.
  Orbit Sync alone does not lock the evolution to the song position (Orbit does), so CAPTURE /
  RECALL / RE-EVOLVE and Evo Freeze work as before. Off (default) = Evo Speed, as in 1.12.
- **CAPTURE** (press): stores the evolution moment (seed, generation, evolution clock, filter-LFO
  and wow phases) plus a fingerprint of all sound parameters and the held notes. Saved with the
  project. Its value text reads **Exact** when a recall will reproduce the moment fully, or
  **Approx** when a sound parameter, macro or the held chord has changed since the capture.
- **RECALL** (press): returns to the captured moment and replays the same trajectory from there.
  The jump glides over ~1.5 s, then the evolved values are bit-identical to the original.
- **RE-EVOLVE** (press): a new seed – same preset, same settings, a different trajectory. Value
  text Gen n. **Variation** sets how far the new path departs from the preset's original one
  (0 % = the original, 100 % = completely new).

Like RELEASE, the three buttons act on **every** press; their On/Off look has no meaning.
Program changes keep the evolution running. Projects saved with Phase 1 load with Evo Depth 0,
so they sound as before.

### MUTATE (MUTATE page, function key 5, third page, first column; 1.11)
RE-EVOLVE keeps the sound and changes its path; **MUTATE** changes the sound itself. Every press
moves a musical subset of the parameters to a new variation inside safe ranges:
oscillator shapes, morphs and levels (levels are compensated for the shape, so a square does not
jump out), Osc 2 octave (−1/0/+1), interval (unison, 5th, 4th below, octave) and fine tune,
detune, spread, sub, noise, air; cutoff (900 Hz–4.5 kHz), resonance, filter LFO; tape, ensemble,
delay and reverb amounts; Drone Voices (open chords: 5th, Oct, Sus2, Sus4, Oct down) and chord
level; LFO 1–4 rates and gentle shapes; the mod slots (an active route may change depth or
destination or switch off; while fewer than three are active a free slot may get a gentle route
to Detune, Cutoff, Layer or Shimmer); and the Colour stage. Since 1.55, only while each is in use:
Cross FM (amount 15–60 %, tone, mode), the subharmonics (levels 25–70 %, divisions / 2 / 3 / 4 / 6 / 8),
Flt Mode (among BP / HP / Notch when it is one of them; LP and Comb stay), filter 2 (mode, offset ±2 oct,
reso, route) and Flt FM, Shim Blend and Shim Mode (Reverse / Swell / Both when not Normal), and the
envelope's shape: Atk / Rel Curve (−20…+60 %) always, Amp Decay / Sustain while Sustain is under 100 %
(details in [More targets](#more-targets-mutate-and-mod-matrix-155)).
- **Mutate Amt** (0–100 %, default 40 %): the distance from the current sound. Each value moves
  that fraction of the way towards a random point of its safe range; a switch-like value
  (wave, octave, chord, route) changes with a probability that grows with Amt. 0 % = nothing
  changes; small values make gentle variations you can stack press after press.
- **Mutate Harm** (default Off): also mutates Root, Scale, Tuning (Equal / Just, never Cosmic),
  Voicing, Chord Oct, Harm Drift and allows every chord type. Off = the harmony stays as it is.
- Never touched: Master, HOLD / Hold Mode / Hold Fade, the envelope times (Amp Attack / Release), Unison / Voices / Quality
  and Rev Mode (CPU), the evolution and mood controls, Orbit, Gravity / Flyby, Constellation,
  the Express routes, Osc 1 pitch (the drone stays in its register) and any Pitch route.
- Deterministic: the random numbers are a hash of a press counter saved with the project (data
  schema 12), so after reloading a project the same presses give exactly the same sounds.
  To go back, use MUT BACK (1.23, below).
- Every jump glides like a program change (no clicks, measured). Like the other buttons, every
  press counts. Not part of the programs: a program change keeps Mutate Amt / Harm.
- Technical: the MPC writes the switch from its UI thread; Nebula applies the mutation there with
  the framework's thread-safe parameter writes (never from the audio thread) and asks the MPC
  once to refresh the page (`requestDisplayUpdate`). A project load writes the switch too but is
  recognised (parameters arrive in order) and never mutates.

### MUTATE locks (MUTATE page, function key 5, third page, second column; 1.24)
Four switches that keep a whole family out of MUTATE. Off (default) = MUTATE as before.
- **Lock Osc**: Osc1 / Osc2 Wave, Morph and Level, Osc2 Oct / Semi / Fine, Detune, Spread, Sub Level,
  Noise Level / Tone, Drone Voices, Chord Level (1.36: + Texture; 1.55: + Cross FM / XFM Tone / XFM Mode,
  Sub1 / Sub2 Level and Div).
- **Lock Filter**: Cutoff, Resonance, LFO Rate / Depth (the filter LFO), Air, and the Colour page
  (Vowel, Vowel Move, Fmt Shift, Formant Mix, Reso Mix / Decay / Bright) (1.55: + Flt Mode, Flt2 Mode /
  Offset / Reso, Flt Route, Flt FM).
- **Lock FX**: Tape Drive, Ensemble / Ens Depth, Dly Feedbk / Tone / Mix, Rev Size, Damping, Bloom,
  Shimmer, Rev Mix (1.36: + Water, Mono Freq; 1.55: + Shim Blend / Shim Mode).
- **Lock Mod**: LFO1–4 Rate / Shape and the eight mod slots (Src, Dest, Depth) (1.36: + Pulse, Strum;
  1.55: + Atk Curve, Rel Curve, Amp Decay, Amp Sustain).
- Mutate Harm still decides Root / Scale / Tuning / Voicing / Chord Oct / Harm Drift on its own.
  With all four locks on and Mutate Harm off, MUTATE changes nothing (and adds no undo step).
- A locked family does not shift the others: the unlocked parameters get exactly what they would
  get with no lock (every random number depends only on the press and the parameter).
- Locks are your settings, not part of the sound: a program change keeps them, CAPTURE ignores
  them, MUT BACK / FWD leave them alone; saved with the project (projects saved before 1.24 load
  with every lock off).

### Mut Dir (MUTATE page, function key 5, third page, third column under Mutate Harm, Q-Link 11; 1.64)
Which way MUTATE leans: **Random** (MUTATE as before, bit for bit), **Darker**, **Brighter**, **Wider**,
**Calmer**, **Livelier**. With a direction the random part of a press goes half as far and the direction's own
parameters step towards that end (50–100 % of Mutate Amt of the way from where they are; two or three presses
arrive): Darker / Brighter move the filter, Air, damping, delay / noise / layer tones and Shimmer; Wider the spread,
detune, ensemble, room and the layers' widths; Calmer / Livelier the filter LFO, vowel motion, delay feedback,
drive, the four LFO rates, Evo Speed, Movement, Pulse and the drop / star density. Locks keep their families; a
layer's parameters move only while it plays; MUT BACK undoes. A MUTATE setting: programs and scenes never change
it; projects saved before 1.64 load Random.

### MUT BACK / MUT FWD (MUTATE page, function key 5, third page; 1.23)
Undo and redo for MUTATE. Nebula remembers the last **8** presses of MUTATE that changed
something (a press at Mutate Amt 0 changes nothing and is not stored).
- **MUT BACK** (every press): the parameters the last mutation changed go back to their values
  before it. Press again to go back further, up to 8 steps.
- **MUT FWD** (every press): redoes the step undone last, up to where you were.
- Only what the mutation changed is written back: a knob MUTATE never touches (Amp Attack, say)
  keeps any edit you made after the mutation. A parameter that MUTATE did change goes back to its
  value before the mutation, even if you edited it afterwards (BACK is a snapshot of that press).
- MUTATE after BACK starts a new branch: the redo steps are dropped and the press is a **new**
  variation (the press counter keeps counting; FWD is how to get the undone one back). This
  keeps MUTATE deterministic: the counter saved with the project still gives the same sounds for
  the same presses after a reload.
- The value field reads how far each button can go ("3 steps", "1 step", "None"; plain Off / On
  until there is a history). CAPTURE / RECALL see the parameters as usual: going BACK to the
  parameters of a capture makes it Exact again.
- Saved with the project (data schema 20): reopen it and BACK / FWD continue from where you were.
  A program change starts an empty history; projects saved before 1.23 load with an empty one.
  Loading a project, a program or a preset is never a press.
- Jumps glide like a MUTATE press (no click, measured); a mod route that changes is switched at
  depth 0 first. Like MUTATE it runs on the MPC's UI thread with thread-safe parameter writes and
  asks the MPC once to refresh the page; the sound itself is untouched (same sound bit for bit
  while the buttons are not pressed).

How "exact" is exact: the evolution is a pure function of seed and evolution clock, advanced by
sample count (never wall time), and all control work runs on an absolute 32/128-sample grid, so
rendering does not depend on how the MPC splits blocks (a reopen + RECALL with 128-frame blocks
and with irregular 33–512-frame blocks gives bit-identical audio). Compared with the original
session, the recalled drone's brightness trajectory matches as closely as two renders of a static
drone do (measured: 0.52 dB vs 0.47 dB mean difference in 1-s windows). Not captured, by design:
oscillator phases and per-voice drift (they restart when notes start; changing them live would
click) and the reverb/delay tail content (the 15 s tail of the default reverb carries the old
sound for a moment after a recall).

## Harmony & tuning (HARMONY page)
- **Drone Voices** adds chord tones to every sounding note: Off, 5th, Oct, 5th+Oct, Sus2, Sus4,
  Oct down, Minor, m7, min9, maj7, add9, Quartal. **Voicing**: Close (as listed), Open (the lowest
  added tone up an octave), Wide (every other added tone up an octave). **Chord Oct** shifts the
  added tones by −1..+1 octave; **Chord Level** sets their level. Each chord tone is a light
  stereo oscillator pair (Osc 1 shape, Detune and Spread widen it) that goes through the voice's
  filter and envelope, so a chord costs much less than extra voices.
- **Root** + **Scale** (Free/atonal, Minor, Dorian, Phrygian, Lydian, Min Pent): with a scale,
  chord tones move to the nearest scale note (ties go to the more consonant interval), so a
  Minor chord over a Lydian root becomes major. Played notes are never changed.
- **Harm Drift**: every 2 evolution segments (Evo Speed 40 % ≈ 46 s, 100 % = 4 s) a "harmony
  step" may change the chord (probability = Harm Drift): one tone is replaced by another or moved
  by an octave, or one tone is added; the played note and the other tones stay. Tones crossfade
  in ~1.5 s (common tones keep sounding). The steps come from the evolution clock and seed, so
  drift follows RE-EVOLVE, Orbit, Evo Freeze and is restored exactly by RECALL.
  **Stability** limits how dissonant a drifted tone may be: 100 % = only fifths and octaves (and
  no semitone clusters above 50 %), 0 % = anything in the scale. Your chosen chord itself is
  never changed by Stability.
- **Tuning**: *Equal* (12-TET, A4 = 440 Hz). *Just*: played notes are tuned to 5-limit ratios
  over the Root (1/1, 16/15, 9/8, 6/5, 5/4, 4/3, 45/32, 3/2, 8/5, 5/3, 9/5, 15/8, 2/1), and the
  chord tones are pure intervals over their own note, so a 5th is exactly 3/2 on every note.
  Unison Detune, Drift and Osc2 Fine are added on top, so the drone still beats. *Cosmic*: like
  Just, but the tonic is a planetary tone from Hans Cousto's "Cosmic Octave": the orbital period
  T (seconds) is transposed up by octaves into the audible range, **f = 2ⁿ / T**. The tonic is the
  note nearest to f, retuned by its cent offset; Root still sets the scale. **Planet**: Earth Yr
  (tropical year 365.242 d → 136.10 Hz, C# −31 ct), Earth Dy (mean solar day → 194.18 Hz,
  G −16 ct), Moon (synodic month 29.531 d → 210.42 Hz), Platonic (25 920 years → 172.06 Hz),
  Mercury (87.969 d), Venus (224.701 d), Mars (686.98 d), Jupiter (4332.59 d), Saturn (10759.22 d),
  Uranus (30685.4 d), Neptune (60189 d), Pluto (90560 d). Tuning, Root and Planet changes glide
  (~0.3 s); nothing jumps.
- Projects saved before Phase 3 load with harmony neutral (Drone Voices Off, Equal, drift 0).

## Moods and macros (QUICK page, first two columns)
Four macros sit on top of the parameters (they move several of them at once and glide ~60 ms):
- **Drone** (50 % = as programmed): more sub, chord tones and noise, longer release and Hold
  Fade, lower Low Cut; below 50 % thinner and shorter.
- **Space** (50 % = as programmed): reverb mix and size, pre-delay, delay mix and width.
- **Dream** (0 = off): open, wide and floating: unison spread and detune, wow, chorus (Ensemble),
  reverb size, Bloom, air, a slightly brighter filter.
- **Memory** (0 = off): dark and worn: darker filter, tape saturation, wow/flutter and drift,
  reverb damping, less shimmer and air, and a faint tape hiss with sparse crackle (~7 per
  second) that follows the playing voices (silent when nothing plays).
- Dream and Memory high together = a distant, dreamy memory (wide but dark).
At their defaults the macros change nothing: Phase 1–3 programs sound exactly as before.

## Movement (MOVE page, function key 5, fourth page; LFO / MOD pages, function key 6)
- **LFO 1–4**: Sine, Triangle, Saw, Square, S&H (new random value each cycle) or Smooth (random
  walk joined by smooth curves); 0.002–5 Hz (slow rates show as a period: "40 s", "8.3 min").
  Saw, Square and S&H edges are softened (~50 ms) so they never click.
- **Matrix, 8 slots** (MOD 1-4, MOD 5-8): Source (LFO 1–4, Grav 1–3), Dest, Depth ±100 %.
  Depth 100 % means: Pitch ±200 ct · Detune ×2^±1.5 · Cutoff ±3 oct · Reso ±50 % · Layer
  (equal-power Osc1 ↔ Osc2, + = Osc2) · Pan ±100 % · Width 0–200 % · Rev Send (gain into the
  reverb ×0–×2: the reverb turns it into a swell; nothing happens at Rev Mix 0) · Dly Fdbk ±50 %
  (still capped at 95 %) · Shimmer ±60 % · 1.19: Grn Mix ±60 % · Grn Size ×2^±2 (±2 octaves) ·
  Grn Dens ×2^±2 · Grn Spry ±60 % · Str Mix ±60 % · Str Dcy ×2^±2 · Str Brt ±60 % (each clamped
  to its knob's range). Slots on the same destination add up. Destinations
  glide ~10 ms (cutoff ~30 ms), so even all 8 slots at full depth do not click.
- **Grain / Strings destinations (1.19)**: Grn Mix, Grn Size, Grn Dens, Grn Spry (Grain Spray),
  Str Mix, Str Dcy (Str Decay), Str Brt (Str Bright), appended at the end of every Dest list
  (mod matrix and Express). They act on top of the GRAIN / STRINGS knobs and reach the stage on
  its 128-sample grid (block-size independent, no clicks: the mixes ramp over 128 samples, Size /
  Density act on the next grains, Decay / Bright retune the loop filters). A route to Grn Mix or
  Str Mix opens the stage even when its knob is at 0 (e.g. pressure → Grn Mix: the cloud appears
  only while you press). Spectral Freeze has no continuous control, so it has no destination.
  Not part of MUTATE (mutations stay exactly as in 1.18).
- **Automation caveat (1.19)**: the Dest lists grew from 11 to 18 choices. Saved projects and
  presets keep their destination (the stored plain index wins), and CAPTURE stays Exact. A
  sequencer automation lane recorded on a **Dest** parameter with 1.18 or earlier stores a
  normalised value and may now point to a different destination: re-record it.
- **Gravity** (amount) and **Grav Period** (5 s–5 min): three slow planets with period ratios
  1 : 1.88 : 11.86 (Earth, Mars, Jupiter) on slightly elliptical orbits. Gravity > 0 lets
  planet 1 move cutoff and detune, planet 2 pan and width, planet 3 (slowest) reverb send and
  shimmer. Grav 1–3 are also matrix sources (they always run).
- **Flyby**: FLYBY (every press) or a MIDI note flies the drone past you like a comet: Doppler
  pitch up while approaching and down while leaving, a pan sweep, a level swell and a swell
  into the reverb. Fly Speed = pass length 30 s … 3 s (faster = stronger Doppler, up to ~2 st);
  Fly Dist = closest distance (near: strong, loud, wide; far: subtle and reverberant); Fly Dir
  L>R / R>L / Altern / Random; Fly Source Button / Note / Both and Fly Note (default C1 = MIDI
  36): that note triggers a pass and is not played. A new trigger during a pass starts a new
  one while the old one glides out. Nebula cannot send MIDI, so a "comet" can only be
  triggered by incoming notes (pads, sequence) or the button.
- LFO and Gravity phases are part of CAPTURE / RECALL (exact) and are saved with the project.
- **LFOn Sync** + **LFOn Div** (1.13, LFO page): Sync Off (default) = LFOn Rate in Hz, free
  running as before. Sync On = one cycle per LFOn Div of the MPC tempo (1/16 … 16/1 whole notes,
  with dotted D and triplet T values; 4/1 = 4 bars of 4/4; 120 BPM if the MPC reports no tempo).
  While the transport plays the LFO phase follows the song position (the same bar gives the
  same LFO value, also for S&H and Smooth); starting, locating or looping glides (~1.5 s, like a
  RECALL); tempo changes stay smooth. Stopped, the LFO keeps running at the tempo from where it
  is. The knob not in use (Rate while Sync is on, Div while it is off) is drawn dimmed (1.50.1; hidden before), and Rate then reads "Free: 0.25 Hz". With every Phase 5 parameter at its default the
  sound is bit-identical to 1.4.0; projects saved before 1.5.0 load with movement off.

## Brass voice (OSC MOD, ENGINE, FILTER, MOVE, EXPRESS; 1.65)
Five additions that let Nebula play a swelling brass-like voice; at their defaults every program and project plays
as 1.64, bit for bit.
- **Filter envelope** (OSC MOD page, function key 2, fourth page, second column, Q-Links 14 / 10 / 6 / 2): every
  voice gets its own envelope on the cutoff. **Flt Env Amt** how far it moves the cutoff at the peak, −5 … +5
  octaves (*Off* at 0; negative closes an open filter instead), **Flt Env Atk** the rise, 1 ms – 20 s (*Snap* /
  *Brass* / *Swell* / *Slow*, default 300 ms), **Flt Env Fall** the way down to the sustain, 10 ms – 20 s (default
  1.5 s), **Flt Env Sus** where it rests while the key is down, 0 % (back to the Cutoff knob) … 100 % (stays at the
  peak), default 60 %. On release it closes with the amp's release time (Hold Fade while a HOLD fades). Cutoff,
  the filter LFO, the mod matrix and Express still move the base it starts from.
- **Env Bite** (third column under XFM Tone, Q-Link 3): an extra flash of brightness right after the peak, gone in
  about a tenth of a second: the "blip" at the start of a brass note. Only with Flt Env Amt on.
- **Vel Bright** and **Key Track** (fourth column under the filter LFO, Q-Links 8 / 4): velocity opens (hard) or
  closes (soft) each voice's filter by up to ±2 octaves; Key Track moves the cutoff with the note from middle C
  (100 % = an octave per octave, so high notes do not go dull; 50 % is a good brass setting). Both work without
  the envelope; a lone middle C with Key Track alone sounds as before.
- **Sub Shape** (ENGINE page, column 4 row 4, Q-Link 4): the sub's wave, *Sine* (as before) or *Parabola*, rounder,
  with a little third harmonic (about −28 dB), the same level and fundamental. Dimmed while Sub Level is 0.
- **LP24 Warm** (FILTER page, Flt Mode's sixth choice): a 24 dB low-pass made of two 12 dB stages in series, one
  with a fixed gentle Q, the other with the Resonance knob: about 20 dB more cut two octaves above the cutoff than
  LP, the same pass band. Flt FM, Flt2 and the filter envelope work as with LP.
- **VLFO Delay** (MOVE page, column 4 row 3, Q-Link 8): 0–2 s. With a Vox LFO → Pitch route (MOD 1-4 / MOD 5-8)
  every note starts straight and its vibrato fades in over this time (the vibrato of a brass or string player).
  *Off* = as before.
- **POWER** (EXPRESS page: the last choice of Press Dest 1/2 and Wheel Dest 1/2): one gesture for the swell of a
  brass section. At 100 % depth and full pressure: cutoff +1.5 octaves, level +1.9 dB on the voice bus, detune ×1.7,
  Tape Drive +30 and Ensemble +35 (through the usual Press Glide); a negative depth goes the other way. With the
  depth at 0, or no pressure / wheel, nothing changes.
- **CPU** (desktop, one core pinned, Init with 8 notes, best of 7): LP24 Warm +7 %, the filter envelope with Bite,
  Vel Bright and Key Track +0–4 %, everything on +8–11 %, Parabola sub +1–2 %, on both the vector (arm64) and the
  scalar (arm32) build. The envelope recalculates each voice's filter only when its cutoff moves (every 32 samples
  at most).

## Effects: Ping-Pong, Dly Sat, Ens Mode, Rev Mode Vast (FX, REVERB; 1.66)
Four additions to the delay, the ensemble and the reverb; at their defaults every program and project plays as
1.65, bit for bit.
- **Dly Mode** (FX page, function key 4, first page, column 3 row 4, Q-Link 3): *Stereo* (as before: the left
  and right repeats together, slightly offset) or *Ping-Pong*: the echoes bounce left and right. The first repeat
  comes on the left after Dly Time, the next one on the right 1.5 × Dly Time later, then left again: left / right
  times in the ratio 2 : 3, a lilting bounce rather than a metronome. With Dly Sync on the left follows Dly Div and
  the right is its dotted value (1/4 left, 1/4D right). Each bounce takes Dly Feedbk once. Switching crossfades in
  50 ms: the echoes already ringing re-route, no click. The right line is 3 s long (Ping-Pong reads it at up to
  1.5 × 2 s).
- **Dly Sat** (FX page, column 2 row 4, Q-Link 2): saturation inside the delay's feedback (0–100 %, *Off* at 0;
  the value says *Warm* / *Thick* / *Dark*). Every repeat passes a soft, slightly asymmetric saturation before the
  tone filters, and Dly Tone is lowered by up to 1.2 octaves: loud repeats round off, thicken (even harmonics) and
  darken as they fade, quiet ones decay as before. It stays bounded at Dly Feedbk 95 %.
- **Ens Mode** (FX page, column 1 row 4, Q-Link 1): *Normal* (as before) or *Vintage*: the three-tap Ensemble
  swept the way old bucket-brigade string ensembles were: a slow ~0.55 Hz sweep plus a ~6 Hz flutter, a little
  deeper, the wet taps softened above ~7 kHz. Switching glides in 50 ms. Only audible with Ensemble up.
- **Rev Mode Vast** (REVERB page, function key 4, second page, Rev Mode's third choice; the value says *Vast:
  endless*): the Lush reverb in a space 2.4 × larger: longer lines, gently modulated (twice the Lush depth), a
  second allpass in every line for denser echoes, and a longer decay at every Rev Size: Rev Size 0 % about 3.7 s
  (Lush 1.4 s), 50 % about 13 s (Lush 8.7 s), 100 % about 30 s (measured through the plugin, Damping 0). The
  level is matched to Lush on broadband sound. The longest tail does not grow: Classic and Lush already reach
  about 29–30 s at Rev Size 100 % (measured: Classic 29.2 s, Lush 29.6 s on the reverb alone), so Vast makes the
  space bigger and every size longer rather than the maximum. Switching to or from Vast glides the size in 1.5 s
  (no click); while Freeze (Classic or Spectral) holds the tail, a switch waits until it is released. Shimmer and
  Bloom work as with Lush. In Quality Eco Vast runs on the Classic loop (longer lines and decay, no modulation).
- **Memory**: allocated when the plugin loads, never on the audio thread: Vast's longer lines add about 210 KB
  per instance at 44.1 / 48 kHz (the reverb's lines grow from about 200 KB to 416 KB), the Ping-Pong right line
  about 512 KB (1 MB instead of 512 KB); twice that at 96 kHz. Nebula FX keeps its old buffers.
- **CPU** (desktop, Init with 8 voices, pinned; the arm64 / arm32 code paths): Ping-Pong about +1 %, Dly Sat +2–5 %,
  Ens Mode Vintage +1–4 %, Rev Mode Vast +8–13 % over Classic (+2–4 % over Lush), all four on +14–21 %. With every new
  control at its default the plugin costs what 1.65 cost. Not yet measured on the MPC itself.
- **Nebula FX** shares this delay, ensemble and reverb code but does not expose the new options yet (they are off
  there, its sound is bit-identical); exposing them later needs three appended parameters and the larger buffers.

## City (ARP CITY page, function key 5, eighth page; 1.67)
A night city around the drone: a street that keeps going, plus things that happen in it. Off by default; with
CITY off every program and project plays exactly as before and the City costs nothing.
- **CITY** (column 4, top, Q-Link 16) switches it on, **City Level** (Q-Link 8) sets its volume. Like Water and
  Cosmos it plays while the drone has a note and fades out a couple of seconds after the last one is released.
- **City Scene** (Q-Link 12) picks the street; each one also brings a little of its neighbours, and changing scene
  crossfades in about 1.5 s:
  *Traffic* (road rumble, cars passing left to right), *Crowd* (a market: a murmur and voices whose words never
  come through), *Wind* (gusts between the towers, a whistle in the strong ones), *Holo Hum* (the hum of a giant
  projected sign), *Plant* (a refinery: pumps, metal clacks, steam), *Neon Buzz* (signs buzzing and flickering),
  *Rooftop* (the city far below, a roof fan).
- **City Tone** (Q-Link 4): darker … brighter (*Flat* at 50 %).
- **Event Rate** (column 2, Q-Link 10): how often something happens (*Off* at 0, *Rare*, *Some*, *Busy*, *Riot*).
  **Event Mix** (Q-Link 6) chooses what: from *Metal* (struck metal, a dropped bolt bouncing) through *Sparks*
  (electric arcs) and *Fire* (gas flares) to *Alarm* (distant sirens).
- **Distance** (Q-Link 2): *Close* … *Street* … *Block* … *Far*. Farther away the city gets darker, quieter and
  narrower, and echoes between the buildings.
- **City Width** (COSMOS page, column 4 row 4, beside Cosmos Width): stereo width (*Mono* at 0).
- **Mute City** (MIXER page, under Mute Cosmos): fades the City out and in. It has no pad note: the pad map is full.
- In key: the machine and sign hums follow the drone's Root (for Holo Hum and Neon Buzz, Cosmos Key sets how much is
  on the Root and how much on the 50 Hz mains); sparks, sirens and metal land on notes of the scale.
- Already in Nebula, so not part of the City: flying cars are FLYBY (MOVE), radio static is Radio Static (COSMOS),
  rain and thunder are WATER.
- Programs and scenes store the City (a program without it switches it off); MUTATE Lock FX moves its tone,
  distance, width and event rate while it is on, and Mut Dir leans it darker / brighter, wider, calmer / livelier.
  Init Layer has a CITY pad. Not a mod-matrix destination yet.
- **CPU** (desktop, Init with 8 voices; the arm64 / arm32 code paths): +2 to +16 % depending on the scene, events
  included. Not yet measured on the MPC itself.

## Endless and the Tide (EVOLVE page, function key 5, first page; 1.64)
- **Endless** (third column, Q-Links 15 / 11 / 7 / 3): a Shepard-Risset layer, eight octaves of the key's root (each
  with a soft fifth) under a bell of loudness, gliding together: the top fades out as a new one fades in at the
  bottom, so the rise (or fall) never ends. **Endless** = level (Off … *Huge*), **Endless Dir** Rise / Fall,
  **Endless Time** 4–120 s per octave, **Endless Mode** *Glide* (continuous) or *Scale* (it holds on each note of
  the key and slides to the next: an endless scale). It sounds with the drone (a held pad or HOLD) and fades 1–2 s
  after the release. A program value (scenes recall it); every factory program has it Off.
- **Tide** (second column under Stability, Q-Links 6 / 2): a mod source (*Tide* on MOD 1-4 / MOD 5-8), one slow sine
  per **Tide Time** (1–60 min, *Swell* / *Tide* / *Deep tide*) or, with **Tide Bars** 8–256, per that many bars of
  the MPC's tempo, following the song position while the MPC plays. It starts at 0 and does nothing until a route
  uses it.

## Satellite (STARS page, fourth column, Q-Links 16 / 12 / 8 / 4; 1.64)
A slow melodic line over the drone: one soft voice (a sine with a little 2nd and 3rd harmonic, a vibrato that grows
over each note, a slow pan drift) that walks the notes of the key from D4 up: mostly one or two scale steps, now
and then a leap, one note in seven a rest. **Satellite** = level (Off … *Near*), **Sat Pace** 1–30 s a note, **Sat
Glide** how much of a note slides into the next (*Steps* … 100 %), **Sat Range** 1 / 2 / 3 octaves. Like the stars
it plays while the drone sounds, and **Mute Stars** (MIXER) mutes it too. Independent of CONSTELL. A program value;
every factory program has it Off.

## Constellation (STARS page, function key 3, second page)
The MPC does not accept MIDI from plugins (it discards it), so Nebula cannot play another track.
Constellation is an internal voice instead: sparse, slow notes ("stars") in the drone's key,
mixed into Nebula's own output.
- **CONSTELL** switches it on (off by default: with it off the sound is bit-identical to 1.5.0,
  and projects saved before 1.6.0 load with it off). **Star Level** sets its volume.
- **Notes**: Star Notes = Scale plays any note of Root + Scale; with Scale Free it uses the
  notes the drone is sounding (played notes and Drone Voices chord tones). Star Notes = Chord
  plays only the drone's pitch classes. **Star Range** (1–4 octaves) up from the Root in octave
  4, shifted by **Star Oct** (±2). Just and Cosmic tuning apply to the stars exactly like to the
  drone (same pure ratios against the same tonic). Stars play only while the drone has a note on
  (pad held or Hold); ringing stars follow the drone's wow, pitch bend, pitch modulation and the
  Flyby Doppler.
- **Rhythm**: the step clock is **Star Sync** = Sync: one step every **Star Div** of the MPC
  tempo. With the transport playing the step comes from the song position (step boundaries on
  the beat grid, same bar = same stars; play from bar 1 = the same stars again); stopped, it
  runs on at the tempo, so a held drone keeps twinkling. Free: one step every **Star Rate**
  (0.25–30 s). With Orbit on and the transport playing the steps follow the position inside the
  orbit, so the stars repeat with the orbit. **Star Density** is the probability that a step
  plays a star (0 % = none, 100 % = every step).
- **Sound**: a soft two-operator FM voice, its brightness falling faster than its level.
  **Star Tone** 0 % = soft sine pluck (30 ms attack, suits dark/Memory sounds), 100 % = glassy
  bell (5 ms attack). **Star Length** = decay time to -60 dB (0.2–12 s). **Star Width** = random
  pan spread. Up to 4 stars ring at once; a 5th takes over the quietest one with a 25 ms fade.
- **Deterministic**: whether a step plays, its note, velocity and pan are a fixed function of the
  evolution seed and the step number. CAPTURE / RECALL return the star clock too (the same
  stars follow), RE-EVOLVE gives a new sky, the clock is saved with the project (data schema 7).
- **Never stuck**: every star decays to silence by itself within Star Length. Transport stop,
  RELEASE, program change, CONSTELL off or a project load only stop new stars; ringing ones fade
  out naturally. Evo Freeze does not stop the stars.

## Express (EXPRESS page, function key 6, fifth page)
Pad pressure and the mod wheel shape the drone while you play.
- **Pressure** = the MIDI aftertouch the track receives: channel aftertouch, or poly aftertouch
  (the hardest-pressed pad wins). A pad's poly pressure goes back to 0 when the pad is released;
  transport stop / All Notes Off clears all pressure, so nothing stays stuck.
- **Mod wheel** = MIDI CC 1. It keeps its last value (like a real wheel).
- Each source has two routes: **Press Dest 1/2** + **Press Amt 1/2**, **Wheel Dest 1/2** +
  **Wheel Amt 1/2** (±100 %). The destinations are the mod-matrix ones (Pitch, Detune, Cutoff,
  Reso, Layer, Pan, Width, Rev Send, Dly Fdbk, Shimmer; 1.19: Grn Mix, Grn Size, Grn Dens,
  Grn Spry, Str Mix, Str Dcy, Str Brt), with the same scaling and safety limits
  as a matrix slot at the same depth; they add to the matrix, Gravity and Flyby.
- **Press Glide** (10 ms–3 s) smooths both sources: short = direct, long = the sound "breathes"
  in and out. **Press Curve**: Soft (responds to light touch), Linear, Hard (needs a firm press).
- Every factory program: pressure → Cutoff +35 % and Rev Send +25 %, wheel → Shimmer +50 % and
  Width +30 %. Parameter defaults are 0 %, and projects saved before 1.7.0 load with the routes
  off (data schema 8), so they sound exactly as before.
- Pressure and wheel are live performance input: they are not part of CAPTURE / RECALL, and
  changing the routes does not turn a capture into Approx. With no pressure and no wheel the
  sound is bit-identical to 1.6.0.

## Premium space (REVERB page, function key 4, second page)
**Rev Mode** chooses the reverb algorithm:
- **Classic** (default): the 1.7 shimmer reverb, unchanged. Projects saved before 1.8.0 (data
  schema < 9) and all 25 factory programs use it and sound bit-identical to 1.7.0.
- **Lush**: all 8 reverb lines are slowly modulated (8 incommensurate rates 0.11–0.47 Hz, 7–12
  samples: a wider, less ringy tail), each line gets an extra short allpass (denser echoes), and
  the shimmer uses a 4-head pitch shifter whose grain windows (61/71/79/89 ms) are randomly
  varied ±12 % per grain by a fixed-seed generator (no repeating grain pattern, so no metallic
  buzz; same result every time), with a low-pass before the shift so re-pitched highs do not pile
  up. **Shim Intvl**: +12 st (octave), +7 (fifth), +19 (octave + fifth), −12 (octave down);
  Lush only until 1.31, both modes since 1.32 (see Shimmer voices).
- **Vast** (1.66): the Lush reverb in a 2.4 × larger space with a longer decay at every size (see "Effects"
  above).
- Switching Classic ↔ Lush crossfades in about 100 ms (no click). Freeze holds the Lush tail the
  same way; the feedback limits are unchanged. Lush costs about 1.1× Classic on the heaviest
  factory program (host-sim timing). Changing Rev Mode / Shim Intvl from their defaults makes a
  capture Approx, like any sound parameter.

## Binaural space (MOVE page, function key 5, fourth page, first column; 1.41)
For headphones: the movement stage places the drone around your head instead of between two speakers.
- **Binaural** (Off / On, default Off = the stereo pan of before): every movement pan (Gravity's
  second planet, a Flyby pass, a Pan route of the matrix, a macro or Express) becomes an **azimuth**
  (pan × 1.6: Gravity's swing reaches about ±50°, a Pan route at ±63 % the side). The mid of the bus
  reaches the far ear later (Woodworth's spherical head, radius 8.75 cm: up to 0.66 ms at the side)
  and through a head-shadow low-pass (from no filtering in front down to ~1.8 kHz at the side), a
  little quieter; the near ear a little louder. Width and the Flyby swell work as before; the side
  signal (the stereo spread of the drone itself) is kept.
- **3D Depth** (0–100 %, default 70 %): strength of those cues (time difference and shadow).
- Centred (no movement) it sounds the same as Off (float rounding only). The cues ramp across each
  32-sample chunk, so passes and orbits glide without zipper noise; block-size exact.
- **Front / back** (1.45): time and level differences are the same for a source in front and its
  mirror image behind (the "cone of confusion"); the outer ear tells them apart by shadowing the
  highs of what comes from behind. Nebula imitates that cheaply, without measured head data: while the
  drone is behind, its mid signal goes through a one-pole high shelf whose corner moves from 6 kHz down
  to 3 kHz as it goes round, up to −9 dB × 3D Depth, before the ear delays (both ears hear it). What is
  behind: Gravity's second planet on the half of its orbit where its quarter-turn axis points away (an
  orbit now really circles the head) and a Flyby after its closest point (it flies away behind you).
  Pan routes, macros and Express stay in front (a pan carries no depth). Slewed ~50 ms: no zipper.
  Binaural Off, 3D Depth 0 or nothing behind = the 1.44 sound bit for bit. `tests/reartest.cpp`.
- Not a full HRTF: no elevation, and front / back only through that spectral cue (no measured head
  data in the plugin); on speakers it sounds like a softer, wider pan. Not in MUTATE, not a mod
  destination. Nebula FX 1.10 shares the code; its Pan destination stays in front (no orbit there).
- Programs: MOV Binaural Orbit (strong slow Gravity orbiting the head, Lush), MOV Headphone
  Flyby (Flyby on the button and on notes, alternating sides, with Gravity). Use headphones.
- Off = the 1.40 sound bit for bit; On about +1–3 % CPU (desktop). `tests/bintest.cpp`.

## Rhythm (RHYTHM, STEPS, ARP CITY pages, function key 5, pages 6–8; 1.61)
Three pages that put the drone in time with the MPC, 35 parameters appended after CC Map (334–368). At rest
(Step Gate, Duck, Euclid, Ratchet, Accent, Human off; Step / Arp Chance *Always*; Arp Pattern *As Mode*) every
factory program and project plays exactly as 1.60 (bit for bit) and the rhythm costs nothing.

**One grid for everything**: a step lasts **Step Div** (a note value of the MPC tempo, default 1/16), the pattern
is **Steps** long (1–16). While the MPC plays, the steps follow the song position (the same bar = the same
steps); stopped, the grid runs on at the tempo (120 BPM when the host gives none). **Swing** (50 % *Straight* …
75 %, MPC convention: where the second step of each pair lands; 66 % = triplet feel), **Step Chance** (a step,
gate or Euclid hit, may skip) and **Human** (each step up to 30 ms late, and up to −3.7 dB) shape it. Every
random choice depends only on the step's place in the song and the evolution seed: the same bar plays the same
after a reload, RE-EVOLVE gives a new feel.

**RHYTHM** page (Q-Links top → bottom):

| Column | Contents |
|---|---|
| GATE · CHOPS THE DRONE | **Step Gate** (Q13; 0 *Off* … *Subtle*, *Gated*, *Chopped*): how deep the 16-step gate cuts the drone bus (before Pulse and the tape: delay and reverb ring through the gaps) · **Step Shape** (Q9) Soft (a 12 % swell, then a fade inside the step) / Hard (open for 92 % of the step, 1.5 ms edges, no click) · **Step Chance** (Q5) · **Human** (Q1) |
| GRID · STEP & SWING | **Step Div** (Q14) · **Steps** (Q10) · **Swing** (Q6) · **Seq Glide** (Q2; 0 = *Steps*: the Steps source jumps; 100 % glides over the whole step) |
| EUCLID · HITS IN KEY | **Euc Stars** (Q15), **Euc Drops** (Q11), **Euc Sparks** (Q7): Off or 1–16 hits spread evenly over Steps (a hit on step 1). Stars: a star of the Constellation on every hit (Star Density is not used; CONSTELL must be on). Drops: Water's tuned drops start only on hits, about as many as the scene would play, always in key (WATER on). Sparks: the Hawking sparks fly only on hits (Horizon above the spark threshold) · **Euc Rotate** (Q3; *None*, +1 … +15) turns the three patterns |
| DUCK · BREATHE ON BEAT | **Duck** (Q16; *Breathe*, *Duck*, *Pump*): the drone dips on the beat and comes back, like a sidechain · **Duck Div** (Q12) 1/2, 1/4, 1/8, 1/16 · **Duck Shape** (Q8) Soft (back in 70 % of the beat), Pump (back in 30 %), Breath (low on the beat, full half-way) |

**STEPS** page: the 16 step levels (0 = *Rest*, *Soft*, *Mid*, *Full*), four per column (Step 1–4 in the first
column, top to bottom). Default: an accented two-bar groove (100 0 60 0 100 0 60 30 100 0 60 0 100 40 80 20).
The **Step Gate** plays them, and so does the **Steps** mod source: the last entry of every Mod Src list (MOD 1-4,
MOD 5-8), unipolar 0…1, gliding over Seq Glide (Steps → Cutoff = a filter sequence; → Rev Send = echoes on the
accents). It runs only while a slot uses it.

**ARP CITY** page (the arpeggio needs Strum on, ORBIT's Strum column is repeated here in the same place; the City is in [City](#city-arp-city-page-function-key-5-eighth-page-167)):
- **Arp Pattern** (Q13): *As Mode* (Strum Mode's Up / Down / Up/Down / Random), **Converge** (outside in: low,
  high, 2nd low …), **Diverge** (inside out), **Thumb** (the lowest tone between every other), **Pinky** (the
  highest between every other), **Skip** (every second tone, then the ones between).
- **Arp Chance** (Q9): the chance that a step plays. **Ratchet** (Q5): the chance that a step repeats its tone
  twice inside the step (three times above 50 %), each repeat a little softer. **Human** (Q1): as on RHYTHM.
- **Accent** (Q14): the first step of every beat (of every bar when a step is a beat or longer) louder; the others
  drop by up to 60 %.

Part of the sound: every program sets them (factory programs: at rest), scenes and Seamless glide them, Program
Morph switches the choices at the end, projects keep them; MUTATE leaves them alone. Projects saved before 1.61
load at rest. CPU (desktop): gate + duck + Euclid stars + a Steps route ×1.18 of the plain drone; nothing while
off. `tests/rhythmtest.cpp`.

## Live performance (LIVE, SET LIST, MIXER, JOURNEY pages; 1.60)
Four pages for playing Nebula on stage, 36 parameters appended after Sparks (298–333). All of them rest at
Off / None, and then Nebula plays every factory program and every project exactly as 1.59 (bit for bit).

**LIVE** (function key 1, first page; Nebula opens on it). One screen for a set, its Q-Links fixed:

| Column (Q-Links top → bottom) | Contents |
|---|---|
| 1 · ACTION · ON THE BAR (1, 5, 9, 13) | **MUTATE**, **COLLAPSE**, **FADE OUT**, **JOURNEY** |
| 2 · MACROS · THIS PROGRAM (2, 6, 10, 14) | Macro 1–4 (as on QUICK and HORIZON) |
| 3 · SCENES · TAP TO GLIDE (3, 7, 11) | **STORE**, HOLD, **Scene**, then the eight scene pads 1–8 |
| 4 · XY PAD · THIS PROGRAM (4, 8) | XY X, XY Y, then the XY pad (it moved here from HORIZON) |

**Scenes.** Eight snapshots of the sound per project. To save one: **STORE** on, then tap a scene pad (STORE
turns itself off). To play one: tap its pad; the sound glides there in **Scene Glide** (JOURNEY page; 0 =
*Jump*, up to 60 s, default 4 s) on the smooth curve. A scene holds everything that is the sound (oscillators,
filter, FX, layers, mod routes, macros, XY…), not the performance buttons (HOLD, MUTATE, CAPTURE…), Quality /
CPU Guard, the looper, nor the live controls themselves. The value says where you are: *Scene 3*, *To 3 40%*
while gliding, *None* once you turn a knob by hand. A knob you turn during a glide is yours (it leaves the
glide; the rest arrives). A mod / macro / Express depth whose route changes goes to zero, the route switches,
then the new depth grows: never a full depth on the wrong destination. An empty scene does nothing. The scenes
are saved with the project (a 1.59 project has none).

**JOURNEY** (function key 5, fifth page): a slow trip through scenes 1 → 2 → 3 → 4 by itself. Each leg has a
time (**Leg1–4 Time**, 1–20 min, default 5) and a curve (**Leg1–4 Curve**: *Linear*, *Smooth*, *Slow In*,
*Slow Out*, *Hold* = stay, then move at the end). Empty scenes are skipped; it needs two. **JOURNEY** on: a
first glide (Scene Glide) to the first scene, then the legs; **Jrny Loop** *Loop* (default) goes on from the
last back to the first, *Once* stops there (*Done*). The value is the map: *To 1 0:04*, *1>3 2:10* (from scene
1 to 3, 2 min 10 s left). A scene tap, a program change or JOURNEY off stops it; a project never opens with it
running.

**Quantize** (JOURNEY page): *Off*, *1 Bar*, *2 Bars*, *4 Bars*, *8 Bars*. With the MPC playing, a scene tap,
MUTATE and COLLAPSE wait for the next bar line of that length (the value says it: *Scene 3 bar*); stopped,
they act at once.

**SET LIST** (function key 1, fifth page): eight favourite programs (**Fav 1–8**, any factory program; the
defaults are a ready set: Soft Glow, Velvet Sky, Deep Space Drone, Rainy Window, Still Aurora, Abyssal Tide,
Breathing Cloud, Event Horizon) and eight pads: tap one and Nebula changes to that program (the MPC's
program follows; the value reads *2 Velvet Sky*). **Seamless** (0–30 s, Off by default): any program
change, from the set list or from the MPC's list, glides from the sound you hear to the new program over that
time, instead of jumping; held notes, reverb and delay tails carry on. HOLD and MOMENT are on the page too.

**MIXER** (function key 3, fifth page):
- **Mute Water / Stars / Grain / Strings / Texture**: take a layer out and back, fading over **Mute Fade**
  (0.1–10 s, default 2 s); no click. A muted layer sounds like its level at 0.
- **Swell In** (0–60 s): after silence, the first notes fade in over that time (a drone is born slowly).
- **FADE OUT** with **Fade Time** (5–120 s, default 30 s): everything, tails included, fades to silence on a
  cubic curve, then the held notes let go (*Fading 0:12*, *Silent*). Turn it off and the sound comes back.
- **Safety**: a gentle output guard: a sudden jump (a COLLAPSE, a MUTATE, a big macro move) is caught for a
  moment, then the new level is let in over a few seconds (*Caught -3 dB*); a steady sound passes unchanged
  (within 0.5 dB). It is not a limiter for loudness: Nebula's own limiter is still at the end.
- **Pad Notes** and **CC Map**: the MIDI maps below.
- **Init Layer** (1.63, fourth column under them): seven pads, **WATER**, **STARS**, **GRAIN**, **STRINGS**,
  **TEXTURE**, **COSMOS**, **CITY** (1.67). A tap puts that layer's settings back to their defaults (as if turned by hand: the MPC
  shows the new values, a scene that played is left): every parameter of the layer except its switch / level
  (WATER + Water Level, CONSTELL + Star Level, Grain Mix, Str Mix, Tex Mix + the Texture file, COSMOS + Cosmos
  Level, CITY + City Level) and its mute. Then the pads go back to none (the value says *Water reset*), so the same pad acts again.
  No Q-Link (a turn would reset at every step), not saved in programs or scenes.
- 1.63 live texts: a mute pad says *Fading* / *Back in* while its fade runs (then *On* / *Off*); MUTATE and
  COLLAPSE pressed with Quantize on while the MPC plays say *Next bar* until they act.

### Pad map (Pad Notes; 1.60)
Pad Notes picks the first of 28 notes (*Off*, *C-2 (0)*, *C-1 (12)*, *C0 (24)*, *C1 (36)*, *C2 (48)*). Those
notes no longer play the drone: they press Nebula's live buttons. Notes outside the range play as usual.

| Note (from the base) | Action |
|---|---|
| +0 … +7 | Scene 1–8 (with STORE on: store it) |
| +8 … +15 | Set List 1–8 |
| +16 … +20 | Mute Water, Stars, Grain, Strings, Texture (on / off) |
| +21 | Mute Cosmos (on / off; 1.62; Mute City has no note: the map is full) |
| +22 | COLLAPSE (on / off) |
| +23 | MUTATE |
| +24 | FADE OUT (on / off) |
| +25 | JOURNEY (on / off) |
| +26 | STORE (on / off) |
| +27 | HOLD (on / off) |

With Pad Notes *C1 (36)* and a pad bank that sends 36 upwards, bank A's 16 pads are the scenes and the set
list, bank B's first 12 the mutes and buttons; check which notes your pads send (MPC: the track's pad / note
settings) and pick the base that matches.

### MPK CC map (CC Map; 1.60)
Eight knob CCs, besides the Q-Links. *MPK 70-77* is the factory setting of the Akai MPK mini knobs K1–K8;
*CC 20-27* and *CC 102-109* are free CC ranges for other controllers.

| Knob | MPK 70-77 | CC 20-27 | CC 102-109 | Moves |
|---|---|---|---|---|
| K1 | CC 70 | CC 20 | CC 102 | Macro 1 |
| K2 | CC 71 | CC 21 | CC 103 | Macro 2 |
| K3 | CC 72 | CC 22 | CC 104 | Macro 3 |
| K4 | CC 73 | CC 23 | CC 105 | Macro 4 |
| K5 | CC 74 | CC 24 | CC 106 | XY X |
| K6 | CC 75 | CC 25 | CC 107 | XY Y |
| K7 | CC 76 | CC 26 | CC 108 | Horizon (the Black Hole) |
| K8 | CC 77 | CC 27 | CC 109 | Space |

Soft takeover: a knob moves its parameter only once it reaches (or crosses) the value the parameter has, so
nothing jumps. The MPK must send on the track's MIDI channel (or the MPC must route it to the Nebula track).

**Saved with the project**: every live setting, the eight scenes, the favourites. Not saved running: JOURNEY
and FADE OUT always open Off. **CPU**: nothing runs while every live control is at rest; a scene glide
writes the parameters every 128 samples (desktop: ×1.15 during a glide, `tests/livetest.cpp`); Safety and
the mutes cost a few multiplications per sample while on.

## Black Hole (HORIZON page, function key 1, third page; 1.53)
Fall into a black hole with the drone. Everything grows with the effective **horizon** h (0–100 %): the
**Horizon** knob, plus any mod route to it (mod slots, macros, Express: Horizon is the 27th destination of 41,
±100 % at full depth), pulled to 100 % by COLLAPSE. h glides (~0.1 s); at h = 0 nothing of it runs and the
sound is the 1.52 sound bit for bit. Built from the stages Nebula already has (cheap), plus three small layers:
- **Time dilation**: the filter LFO, the evolution clock, the mod LFOs, Gravity, the Vox LFO, Drift, Wow /
  flutter and the free-running star clock run at 1 − 0.96 h² of their speed (4 % at the horizon); the echo
  time grows × (1 + h²) (the delay glides: the echoes bend down like tape). Song-locked clocks (Orbit, Sync
  LFOs / stars while the MPC plays) stay on the song.
- **Redshift**: every pitch glides down by **Redshift** × smoothstep(h) (−12 st at the horizon by default;
  0 = only darker), all together: the voices, chord tones, subs and sub sine, the Texture, the Colour
  resonator, the ringing and new Constellation stars, the new tuned Water notes and the sympathetic
  strings (they glide like a Just retune). The sound darkens: voice filter −2 oct × h², Air −6 dB × h², more
  reverb damping, and a 12 dB / oct low-pass on the bus from 18 kHz down to about 1 kHz at the horizon.
- **Accretion disk**: band-passed noise (200 → 800 Hz, darkened above: a whoosh) orbiting the listener (pan, interaural delay up
  to 0.6 ms, darker behind), from 8 % on, at 0.04 → 0.6 turns per second near the horizon; it follows the
  drone's envelope. Headphones show it best. A running Grain cloud sprays and spreads wider.
- **Spaghettification**: unison Detune × (1 + 3 h²) (up to 90 ct), Spread + 0.6 h².
- **Hawking radiation**: rare short glassy sparks (the Constellation's bell voice) on high notes of the key
  (C6–B7); how many is **Sparks** (1.59): at 100 % from Horizon 35 % on, up to ~2.5 per second at the horizon;
  at 50 % (the default) from 60 %, up to ~1 per second; 0 = none (from Horizon 0.35 + 0.5 × (1 − Sparks), up to
  2.5 × Sparks^1.32 per second; level × (0.8 + 0.2 × Sparks)); deterministic from the evolution seed.
  Their level follows the drone's envelope (1.58; like the accretion disk) and they are mixed after the
  darkening low-pass, so they stay audible but under the drone. 1.59 voice: FM with the modulator at 2× the
  carrier (harmonic partials, a celesta rather than glass; 1.53–1.58: 3×), a 25 ms swell, a third less FM,
  a 6 kHz one-pole low-pass and a tremolo (8–13 Hz, 35 %, random per spark): a twinkle rather than a clink.
- **Event horizon**: from 90 % (until it falls under 85 %) the reverb is held by the Spectral Freeze and
  the mix leans wet: the sound is trapped. Pulling back out lets it fade like a Freeze tail.

**COLLAPSE** (every press acts, icon: a spiral into a ring): the first press falls in, the horizon slides from
where it is to 100 % in **Fall Time** (5–60 s, smoothstep); the next press is a **white hole**: it bounces
back to the Horizon knob (+ routes) in Fall Time / 6 (at least 1.5 s), fast first, with a burst of up to three
sparks (Sparks 100 %: three, 50 %: two, Off: none). Its pad reads **Falling**, **Inside**, **Bounce**, then **Ready** (Off / On before the first press,
like CAPTURE); Nebula asks the MPC to redraw it at each change. A program change keeps a fall going (a
performance gesture, like Loop); a project does not save it (it reloads at the knob value).
**Redshift** −12..0 st (−12), **Fall Time** 5–60 s (20 s), **Sparks** 0–100 % (50 %; 1.59, column 3 of the page,
bottom). Horizon, Redshift, Fall Time and Sparks are program values (every factory program but the BHL family:
Horizon 0; every program Sparks 50 % but BHL Hawking Sparks, 100 %) and morph; MUTATE never touches them,
COLLAPSE or a route to Horizon. Sparks is not a mod destination.
Value texts: Horizon *Off* / *Pull* / *Slow* / *Stretch* / *Falling* / *Trapped* %, Redshift *Darker* (0) /
*Dip* / *Fall* / *Deep* st, Fall Time *Fast* / *Slow* / *Glacial* s, Sparks *Off* / *Rare* / *Sparse* / *Often* /
*Shower* %.

## XY pad (LIVE page, function key 1, first page, fourth column; 1.57, on LIVE since 1.60)
One finger moves two things at once: drag across for **XY X**, up for **XY Y** (0–100 % each, rest = 0 % at
the bottom left). The pad fills the lower half of LIVE's fourth column (1.57–1.59: HORIZON's second column); above it XY X and XY Y are also
ordinary knobs (Q-Links 4 and 8 of the page), which show the exact values and work even where the pad does
not. XY X and XY Y are **mod-matrix sources** (12 and 13 of the Src lists, after Vox LFO; unipolar 0..1, glided
~80 ms on the 32-sample grid, so a jump of the finger never clicks). What they move is the program's choice:
every factory program routes them from its last two free mod slots (slots 8 and 7; MOD 5-8 page), so you see
and can change the routes like any other:
- **BHL programs** (and TOUR Black Hole): XY X → **Horizon** at the program's Macro 1 amount (into the hole;
  Singularity: out of it).
- **1.63: by family**, always a module the program already plays: **WTR** X → Wtr Lvl +60 %; **GRN** X → Grain
  Dens +50 %, Y → Grain Spray +50 %; **TEX** X → Tex Scan +60 %; **SYM** X → Str Bright +50 %, Y → Str Decay +40 %;
  **PLS** X → Pulse +40 %; **ARP** X → Strum +40 %; **SHM** X → Shimmer +60 %; **COL** X → Vowel ±35 % (formant)
  or Reso Mix +40 %; **FLT** Y → Reso +30 %; **MOV** Y → Width +60 %; **TOUR** X → the program's own module (water,
  texture, grain (+ Y spray), strings (+ Y decay), pulse or strum).
- **Every other program**: XY X → **Cutoff** (+40 %, brighter; −40 %, darker, for a bright program, like the
  standard Macro 1), XY Y → **Rev Send** +50 % (more space). At rest (0 %) none of these routes changes the
  sound: every program plays as in 1.62 bit for bit.
Route XY X / XY Y anywhere else (any of the 41 destinations, ±100 %) for your own gestures: diagonal = both.
Their value texts say what they move, from the first slot routed from them: *Horizon 40 %*, *Bright 40 %*,
*Dark 40 %*, *Reverb 40 %* (no route: *40 %*). Saved with the project; a program change brings the pad back
to rest (both 0 %, like the macros); MUTATE never moves them nor their routes, and never puts a route in
their slots. At rest every route from them adds exactly 0: every factory program and every project plays as
in 1.56 bit for bit (a 1.56 project keeps its own slots, so there the pad moves nothing until you route it).
CPU: two one-pole glides per 32 samples (×1.00).

## Looper / resampler (LOOPER page, function key 1, fourth page; 1.40, 1.53)
Nebula records itself and plays the take back under what you play next.
- **Loop** (Off / On; a performance switch like HOLD: a program change keeps it): plays the take.
  Turned On with nothing recorded, it records one first. Its status shows **Wait** (for the bar),
  **Rec** or **Play**; **Loading** for a moment the first time an instance uses the looper (its
  memory is being made, a few tens of milliseconds; a press waits and then records; 1.52.1: the
  screen then shows the normal status again by itself, in 1.51.1–1.52.0 it kept reading "Load"),
  **No RAM** if the MPC has no memory left for it (the next press tries again).
- **LOOP REC** (every press acts, icon ⟲●): records a new take. While the MPC plays, the take starts
  on the next bar; stopped, at once. The old take fades out (20 ms) while the new one records; at
  the end the new one plays if Loop is On, else it waits (Loop On plays it without recording again).
- **Loop Bars** (1 / 2 / 4 / 8 / 16, default 4) at the MPC tempo (120 BPM without one); at most 64 s
  since 1.43 (16 bars need 60 BPM or faster in 4/4; longer takes are cut to 64 s; 1.40–1.42: 32 s).
- **Loop Speed** (25–200 %, default 100 %): varispeed like tape (50 % = an octave down and twice as
  long), glided; **Loop Rev**: backwards. **Loop Level** (default 70 %).
- **Loop Grain** (0–100 %, default 0): while Loop is On the loop feeds the Grain cloud and opens it by
  this much (Grain Mix + Loop Grain), so a take becomes a granular cloud of itself.
- What a take holds: the synth bus after Colour, before Grain (drone, stars, water and the previous
  take: a resampler). The loop plays into the same point, so it goes through Grain, the strings,
  tape, delay and the shimmer reverb like the drone. The last 10 ms of a take are folded into its
  start: the seam does not click.
- The take is audio in memory: 64 s stereo in 16 bits (1.43; 32 s of 32-bit floats before, the same
  about 11.3 MB at 44.1 kHz, 12.3 MB at 48 kHz). 1.51.1: only instances that use the looper have it. 16 bits with 12 dB of headroom (±4.0 = full scale: the bus before the Master can go
  over 1.0), rounded without dither: the error sits about 89 dB under full scale (`tests/looptest.cpp`:
  a take plays back 66 dB under a quiet sine), recorded silence stays silent and takes of takes do not
  pile up dither noise. Screen and Q-Link writes reach the plugin on the audio thread
  (`docs/host-contract.md`), so the buffer is never allocated there: the first Loop On / LOOP REC only
  raises a flag, and the looper's own worker thread (one per instance, 128 KB stack, asleep otherwise)
  allocates it, fills it with zeros (every page touched off the audio thread) and hands it over
  through an atomic pointer; until then the status reads **Loading** and nothing records. The MPC
  reads a value text when it is touched and again only on a redraw, so once the screen has read
  "Loading" process() asks for one display update when the buffer is there (1.52.1). A project or a
  prepare with Loop On allocates at load, so it is ready as before. Freed only when the sample rate
  changes (prepare) and when the plugin is removed (`src/NebulaLoop.h`, `tests/lazylooptest.cpp`).
  Before 1.51.1 every instance had it, looper used or not. The take is **not saved** with the project or a preset, and not part
  of CAPTURE / RECALL. A project with Loop On comes back with Loop On and no take (it never records by
  itself: turn Loop off and on, or press LOOP REC).
- Programs: LOOP Init (2-bar takes), LOOP Half Cloud (half speed into the Grain cloud, Lush),
  LOOP Reverse Tide (8 bars backwards). They set how a take plays; Loop itself stays yours.
- Loop Off with no take = the 1.39 sound bit for bit, nothing runs; recording and playing cost about
  3–4 % of the plugin (desktop). `tests/looptest.cpp`.

## Chord progressions (HARMONY page, function key 3, first page, fourth column; 1.39, 1.56)
The drone walks through a progression of scale degrees by itself, in time with the MPC.
- **Chord Prog**: Off (default: the drone stays on what you play) / I-IV / I-V / I-vi-IV-V /
  I-IV-vi-V / i-VI-III-VII / ii-V-I / Circle (I-IV-vii-iii-vi-ii-V-I) / Drift (I, IV, V or vi, chosen
  per step from a hash: unpredictable, but the same bar always gives the same chord). The degrees are taken from the current **Scale** and **Root** (Free = major,
  Min Pent = natural minor): in C minor, i-VI-III-VII plays C, Ab, Eb, Bb.
- The whole drone (every voice, its chord tones, subharmonics, texture; the Colour resonator follows)
  is transposed by the degree's interval from the root, folded to −5…+6 semitones so it stays in its
  register (V = a fourth down). Since 1.56 the layers that play the key move with it: the
  **Constellation stars** (a ringing star glides with the drone in Prog Glide, a new one starts where
  the drone is), the **sympathetic Strings** (the whole bank glides to the chord on its 128-sample grid
  without restarting; only a jump of more than 30 cents per 3 ms, i.e. Prog Glide under ~150 ms on a fourth or more, fades a
  string out and back in at its new note, as a key change always did), **Water's tuned events** (a new
  tuned drop takes the chord it lands in; one already ringing keeps its pitch, like a real
  drop) and the Black Hole's **Hawking sparks**. They add to the Black Hole's Redshift (1.53): both move
  the same layers. Before 1.56 they kept the key.
- **Prog Mode** (1.42): **Parallel** (default, the 1.39 behaviour above: the chord keeps its shape, so
  I-vi in C plays C major then A major) or **Diatonic**: every tone — the notes you play or hold, the
  Drone Voices chord tones and the Harmonic Drift tones — moves by the same number of *scale steps*, so
  the chord quality follows the degree: in C major I-vi-IV-V turns Cmaj7 into Am7, Fmaj7, G7; ii is
  minor, V a dominant 7th. Notes outside the scale move with the scale note below them (a chromatic
  colour stays a semitone away). Each tone glides in Prog Glide from where it is (the root's move and
  each tone's own ±1–2 semitones together, no jump); a note played during a chord, or a tone Harm
  Drift adds, starts on its moved pitch. With Just / Cosmic tuning the moved notes are just to the
  Root again and the chord tones pure over them. The Constellation stars and Water take the moved
  chord's pitch classes (Star Notes / Drop Notes Chord; with Scale they keep the scale, which holds
  every diatonic chord); the Strings stay on the scale (they already ring every note of every diatonic
  chord: moving them would only rotate the same pitch classes). Unchanged in 1.56. A Root / Scale change applies at once (Parallel
  waits for the next chord, as in 1.39). Set a Scale for the full effect: with Scale Free the
  progression assumes the major scale (Min Pent: natural minor), so a Free chord with a minor third
  keeps it on every degree.
- **Prog Bars** (1 / 2 / 4 / 8 bars per chord, default 2) and **Prog Glide** (10 ms–8 s, default
  1.5 s: the time to reach the next chord; a portamento of the whole drone).
- While the MPC plays, the chord comes from the song position (bar 3 of I-vi-IV-V is always IV, after a
  locate or a loop); stopped, its own clock runs at the tempo (120 BPM without one) from the first chord.
- Programs: PRG Init (I-V every 2 bars), PRG Pop Drone (I-vi-IV-V, sus2 saw pad, Lush),
  PRG Minor Saga (i-VI-III-VII in A minor, 4 bars, slow glide), PRG Circle Bells (the circle of
  fifths in D Lydian on bells, 1 bar). 1.42, Diatonic: PRG Diatonic Keys (maj7
  saw pad in C on I-vi-IV-V: play C), PRG Diatonic Minor (m7 in A natural minor on i-VI-III-VII:
  play A), PRG Diatonic Circle (add9 around the diatonic circle of fifths with Harm Drift).
- Late parameters (programs set them; CAPTURE sees them; Morph switches Chord Prog at the end). Not in
  MUTATE, not a mod destination. Off = the 1.38 sound bit for bit; one step per 32 samples while on.
  `tests/progtest.cpp`; 1.42 Prog Mode: `tests/diatest.cpp` (Parallel = 1.41 bit for bit; Diatonic
  costs the same CPU); 1.56 layers: `tests/progkeytest.cpp` (stars / drops / strings move to the chord,
  glide without clicks, block-size independent; Diatonic, Off and Parallel without those layers = 1.55
  bit for bit). CPU: one more glide per 32 samples while a Parallel chord moves; the strings recompute
  their tuning every 128 samples while they glide (as for a Just retune or the redshift), nothing once
  the chord is reached.

## Macros (QUICK page, second column; MACROS page, function key 6, first page; MAC B-C, function key 4, fourth page; 1.38, 1.53)
Four performance knobs, each driving three destinations at once: one turn opens the space, darkens
the filter, brings in the grains.
- **Macro 1–4** (0–100 %, default 0 = no effect): the second column of QUICK and of MACROS (1.47; the first
  row of MACROS / MACRO AMT in 1.38–1.46). A macro without a route A is drawn dimmed.
- **Mac1–4 Dest A / B / C**: any of the 41 mod destinations (Pitch … Strum, Horizon since 1.53, Cross FM … Shm Mode since 1.55; Off = unused).
  **Mac1–4 Amt A / B / C** (±100 %): depth of each route; Macro 100 % × Amt 100 % = one full unit of
  the destination, as a mod slot at 100 % depth.
- The routes add to the matrix like Express (slewed ~10 ms: no click when a macro jumps); a route to
  Grain Mix / Str Mix / Fmt Mix / Reso Mix / Tex Mix opens its stage from 0.
- Every program sets the routes (1.48: all four macros, see Programs) and starts the macros at 0 (the
  program's own sound); the value reads what route A does ("Bright 40 %", "Shine", "Layer"). Late parameters:
  CAPTURE sees them, Morph glides them. Not in MUTATE.
- Programs: MAC Init (1 = Bloom: send, shimmer, a little cutoff; 2 = Dark: cutoff down,
  resonance up; 3 = Wide: detune and width; 4 = Voice: formant, vowel and grains), MAC Dawn Ritual
  (1 = Sunrise: cutoff, shimmer, send; 2 = Strings; 3 = Texture; 4 = Pulse and echo), MAC Storm Front
  (1 = Snarl: cutoff, resonance, detune; 2 = Echoes: delay feedback and send; 3 = Hail: dense grains;
  4 = Sink: pitch down, very wide).
- Same sound at Macro 0 (routes or not), bit for bit; no CPU while every macro is at 0 or unrouted.
  `tests/macrotest.cpp`.

## Mod sources (EXPRESS page, function key 6, fifth page, third and fourth column; 1.37)
Four sources appended to every Mod Src list (after Grav 3; old projects keep theirs). Each runs only
while a route uses it, once per 32-sample chunk (no CPU otherwise). Since 1.44 Chaos, Walk and Vox LFO
are part of CAPTURE / RECALL (exact, like the LFOs and planets): CAPTURE stores the Lorenz point, the
walk (its value, its smoothing and the step counter that decides every future step) and the Vox LFO
phase; RECALL puts them back, so the moment replays exactly after the usual ~1.5 s recall glide. The
project keeps them too (live and captured): a reloaded project goes on from where they were. A project
saved by 1.37–1.43 has none: it loads as before, and its RECALL leaves the sources running, as then.
Follow has no state of its own (it follows the bus: it replays when the sound does). `tests/srccaptest.cpp`.
- **Chaos** (Chaos Rate 0.01–5, default 0.2): the x of a Lorenz attractor (σ 10, ρ 28, β 8/3),
  scaled to ±1: smooth, bounded and never repeating, between a slow LFO and a random source. Rate
  scales its time (0.2 ≈ a swing every 10–20 s).
- **Walk** (Walk Rate 0.01–5 Hz, default 0.2): a random walk reflected at ±1 and smoothed at the
  same rate: it wanders and never jumps (S&H without steps).
- **Follow** (Follow Time 10 ms–3 s, default 300 ms; Follow Gain 0–100 %, default 50 %): an envelope
  follower on the synth bus (drone, stars, water, before the FX), 0…1 from −60 to −12 dBFS at 50 %
  (Gain shifts the window ±20 dB), attack a quarter of Follow Time, release Follow Time. Unipolar: a
  route opens what you play harder (Follow → Rev Send = louder chords bloom).
- **Vox LFO** (VLFO Rate 0.02–10 Hz, default 0.8; VLFO Shape Sine / Triangle): one LFO per voice.
  Routed to **Pitch**, every voice moves at its own phase (note × golden ratio), so a chord shimmers
  instead of bending as one (±200 ct per unit of depth, like Pitch); routed elsewhere it acts as an
  LFO at the global phase.
- Programs: MOV Strange Attractor (Chaos → Cutoff and Pan on a resonant saw pad), MOV Wandering
  Choir (Walk → Detune and Shimmer, a little Vox LFO vibrato, Lush), MOV Breathing Space (Follow →
  Rev Send and Shimmer: the space opens as the chord swells), MOV Voice Swarm (slow triangle Vox LFO
  → Pitch on a sus chord: each note drifts on its own).
- Six late parameters (programs set them; factory defaults as above). Not in MUTATE (MUTATE still
  picks LFO / Gravity sources only). Default and unused = the 1.36 sound bit for bit.
  `tests/srctest.cpp`.

## More targets: MUTATE and mod matrix (1.55)
Five modules that came after the mod matrix (1.31–1.35) can now be moved by an LFO, a planet, a macro,
pad pressure or the wheel, and MUTATE varies them.
- **14 destinations appended** to every Dest list (Mod1–8, Mac1–4 A / B / C, Press 1–2, Wheel 1–2;
  41 choices, every older one keeps its index, so saved routes keep their meaning):
  **Cross FM** (+0.6 per unit of the 0–100 % range), **XFM Tone** (+0.5), **Sub1 Lvl** / **Sub2 Lvl**
  (+0.6 of the level range), **Sub Div** (stepped: both subharmonics move along / 2 / 3 / 4 / 6 / 8 / 12 / 16,
  ±3 steps from the knob's division), **Amp Sus** (+0.6 of the range; a route never takes Sustain under
  2 %, so held notes never end), **Atk Crv** / **Rel Crv** (±100 %: the shape of the next attack / decay /
  release), **Flt Mode** (stepped, LP BP HP Notch Comb, ±4 steps), **F2 Mode** (stepped, Off LP BP HP Notch,
  ±4 steps: a route can open filter 2), **F2 Ofs** (±3 oct of Flt2 Offset), **Flt FM** (+0.6), **Shm Blnd**
  (+0.6 of Shim Blend), **Shm Mode** (stepped, Normal Reverse Swell Both, ±3 steps). A route to a level
  opens its module at 0 (Cross FM, a subharmonic, Flt FM, Shim Blend). A macro on one says what it does
  ("Cross FM 50 %", "Filter 2 40 %").
- **Stepped destinations never click**: a step needs the route a quarter step past the middle (a slow
  LFO does not chatter between two modes), a filter mode step waits until the last one has crossfaded
  (15 ms each), Shim Mode's Reverse crossfades in 50 ms, and Sub Div keeps the subharmonic's phase (its
  pitch steps, the wave does not jump). The levels glide like their knobs (chunk glides of 1.31–1.34).
  Amp Sus / the curves are quantised (0.5 % / 1 %), so the voices' envelopes are recomputed only when a
  value really changes; a Sustain that moves while a note holds glides there at the Decay rate.
- **MUTATE**: Cross FM, XFM Tone, XFM Mode and the subharmonics (Lock Osc), Flt Mode among BP / HP / Notch,
  filter 2 and Flt FM (Lock Filter), Shim Blend and Shim Mode (Lock FX), each **only while in use** (it never
  switches a module on: Cross FM, a Sub level, Flt FM, Shim Blend above 0; Flt Mode BP / HP / Notch; Flt2 Mode
  not Off; Shim Mode not Normal); the envelope's shape (Lock Mod): Atk / Rel Curve (−20…+60 %) on every press,
  Amp Decay (0.8–6 s) and Sustain (40–90 %) only while Sustain is under 100 %. Amp Attack / Release stay.
- Same sound until used: every factory program bit-identical to 1.54 (`tests/regress.cpp`,
  `tests/regressq.cpp` vs fce7629); with no route to them the new destinations cost nothing (the code runs
  only while a route uses one). `tests/tgttest.cpp`: every destination moves the sound with no click (a
  square LFO at 1.5 Hz on each, compared with the destination held at both ends), depth 0 = no route bit
  for bit, routes open modules at 0, Amp Sus never ends the drone, MUTATE moves each target and keeps them
  off in Init.

## The gaps closed (1.36)
- **Water Sync** (ORBIT page, function key 5, second page, TEMPO & WATER column; Off / 1/4 / 1/8 /
  1/16 / 1/8T, default Off = the free water of 1.22–1.35): the tuned water events (Drops, Rain's big
  drops, Cave drops, bubble trains, ice tinkles, sonar pings) start only on a step of the grid, with
  the probability that keeps their density (rate × step, at most one per step); the waves last whole
  bars; rain patter, pews, creaks, thunder and whales stay free (texture). While the MPC plays, the
  water follows the song position and every step draws its random numbers from its own index: the
  same bar plays the same water, whatever came before or the block size. Stopped, the grid runs at
  the MPC tempo (120 BPM without one).
- **Water in CAPTURE / RECALL and in the project**: the water's clock is captured with the moment
  and RECALL rewinds it, so the drops of the captured moment come back (`tests/gaptest.cpp`: 10 of 10
  onsets); the project stores the live and the captured clock (schema 30), so RECALL works after a
  reload too. What was ringing keeps ringing (no audio is stored). Synced and playing, the song
  position decides instead (like the Constellation).
- **8 new mod-matrix / Express destinations**, appended to every Dest list (Mod1–8, Press 1–2,
  Wheel 1–2; old projects keep their index): **Vowel** (+2 vowels per unit), **Fmt Mix**, **Reso Mix**,
  **Tex Mix**, **Wtr Lvl**, **Pulse**, **Strum** (+0.6 per unit of mix / amount) and **Tex Scan**
  (+0.5). A route to a mix opens its stage even at 0 (an LFO can breathe the formant or the texture
  in and out). Colour takes its routes with its 128-sample tick, Pulse per 32-sample chunk, the others
  on the control grid: block-size independent (to float rounding, < 1e-7).
- **MUTATE** now also moves, **only while the module is on** (it never switches one on or off): the
  Texture (Tex Mix 20–60 %, Scan, Pos, Tone; Lock Osc), the Water (Drop Density, Scene Amt, Depth
  0–40 %, Width, Drop Notes Scale / Chord; Lock FX), Mono Freq (80–200 Hz; Lock FX), Pulse (amount
  30–80 %, Shape, Width; Lock Mod) and Strum (amount 50–100 %, Mode, Ring; Lock Mod). Colour was
  already in MUTATE (Lock Filter). Presses on a sound whose modules are off give exactly the 1.35
  results (`tests/gaptest.cpp`, 20 presses on three programs).
- Programs: WTR Sync Drops (Real drops on 1/8 in C minor pentatonic with a little delay),
  MOV Vowel Tide (LFOs move the vowel and the formant mix of a saw choir), TEX Scan Drift (LFOs scan
  the Choir texture and breathe it in and out), PLS Breathing Gate (an LFO deepens and opens a
  half-note gate).
- Same sound until used: every factory program bit-identical to 1.35 (`tests/regressq.cpp`), no
  CPU while Water Sync is Off and no route uses the new destinations (bench ×0.99–1.01).

## Amp envelope (FILTER page, function key 2, third page, last two columns; 1.35)
The voice amp envelope becomes a full ADSR with shaped curves. The defaults (Sustain 100 %, both
curves Natural) are the attack-release envelope of every earlier version, bit for bit.
- **Amp Attack / Amp Release**: as before (parameters 2 and 3; Release still follows Hold Fade for held notes).
- **Amp Decay** (10 ms–30 s, default 2 s): time from the attack peak down to Amp Sustain. Inaudible at
  Sustain 100 %.
- **Amp Sustain** (0–100 %, default 100 %): level held while the key (or HOLD) holds the note.
  **0 % = One-shot**: the note decays to silence with the key still down and frees its voice, so a
  held drone becomes a plucked / struck sound (good with Strum and Pulse). Moved while a note holds,
  the level glides to the new value at the Decay rate (no jump).
- **Atk Curve** (−100…+100 %, default 0 = **Natural**, the fast-start curve of 1.34): negative =
  **Punchy** (reaches most of the level almost at once), +50 % = **Linear**, +100 % = **Swell** (a slow
  start that blooms, t²). The curve changes the shape, never the time: the peak arrives after Attack.
- **Rel Curve** (−100…+100 %, default 0 = Natural): shapes Decay and Release together; negative =
  **Fast** (falls quickly, then a long quiet tail), positive up to **Straight** (+100 %: holds the
  level and fades almost linearly, a long audible release).
- Late parameters (programs set them: factory Sustain 100 % / Natural; CAPTURE sees them; Morph glides
  them). 1.55: the curves, Decay and Sustain are in MUTATE (Lock Mod) and Sustain / the curves are mod
  destinations (Amp Sus, Atk Crv, Rel Crv). Projects saved before 1.35 load with the 1.34 envelope.
- Programs: ENV Init (Decay 3 s to 60 %), ENV Swell Choir (Swell attack, Straight-ish release),
  ENV Bowed Glass (soft attack, decay to 55 %, Lush), ENV Pluck Harp (Punchy, Strum in eighths),
  ENV Breath Fade (slow swell, 20 s Straight release).
- Same CPU (one extra compare per sample in the decay; 1.35 vs 1.34 bench ×0.99–1.02).
  `tests/envtest.cpp`.

## Cross FM (OSC MOD page, function key 2, fourth page, third column; 1.34)
The drone modulates itself, after the cross-modulated voice pairs of eight-voice drone organs: every
held note is a voice, and the voices bend each other's waveforms.
- **Cross FM** (0–100 %, default 0 = off): depth of the phase modulation (up to ±0.45 cycle per unit
  of modulator at 100 %, squared curve: the first half of the knob is subtle, the top is chaotic).
- **XFM Mode**: **Pairs** (the sounding voices, sorted by pitch, modulate each other two by two:
  lowest ↔ second, third ↔ fourth …), **Chain** (each voice is modulated by the next one up, the top
  one by the lowest: a ring through the chord), **Self** (inside every voice Osc 2 modulates Osc 1 of
  the same unison pair, at once: classic two-operator FM, with Osc 2's Oct / Semi as the ratio and
  its Wave as the modulator's shape; Osc 2 Level 0 still modulates). In Pairs / Chain a voice without
  a partner (a single note, the odd one out) runs Self.
- **XFM Tone** (0–100 %, default 60 %): a one-pole low-pass on the modulating signal, 150 Hz … 19 kHz:
  dark = smooth, vocal sidebands; bright = metallic, noisy ones.
- The modulator is the voice's oscillator sum (both oscillators, chord tones, subs, texture), mono,
  scaled by its envelope (a fading voice modulates less), read one 32-sample chunk (0.7 ms) later by
  its partner, so the result does not depend on the MPC's block size and pairs can feed back on each
  other. Phase modulation never changes an oscillator's level, so even 100 % with full feedback stays
  bounded (60 s at every extreme: finite, below 0 dBFS, no level growth; `tests/xfmtest.cpp`). The
  unison oscillators are modulated (both Osc 1 and Osc 2 in Pairs / Chain, Osc 1 in Self); chord
  tones, subharmonics and the sub sine are not. Glide ~30 ms; no click at depth / mode changes.
- Cross FM 0 = the 1.33 sound bit for bit (`tests/xfmtest.cpp`, `tests/regressq.cpp`). CPU, 8 voices:
  Pairs ×1.17, Self ×1.29 of the whole plugin (desktop); nothing runs at 0.
- Late parameters (programs set them: factory 0 / Pairs / 60 %; CAPTURE sees them; Morph glides
  Cross FM and XFM Tone, XFM Mode switches at the end). 1.55: in MUTATE while on (Lock Osc), and Cross FM /
  XFM Tone are mod destinations.
  Projects saved before 1.34 load with Cross FM 0.
- Programs: XFM Init (Pairs 35 %), XFM Lyra Storm (two triangles per voice in pairs,
  driven, with delay: play two or four notes), XFM Chain Drone (a saw/triangle chord as a ring),
  XFM Self Bells (sine + a sine an octave and a fifth up as two-operator bells), XFM Iron Choir
  (dark, heavy pairs under a long reverb).

## Subharmonics and polyrhythms (OSC MOD page, function key 2, fourth page; ORBIT page; 1.33)
Inspired by the subharmonic synths (oscillators divided down, rhythms divided against each other).
- **Sub1 Div** / **Sub1 Level**: a subharmonic of **Osc 1**: its frequency / 2, / 3 … / 16 (default
  1/3), in Osc 1's shape (Wave + Morph), mono in the middle of the voice, before the voice filter
  and the amp envelope. **Sub2 Div** / **Sub2 Level**: the same for **Osc 2** (it follows Osc 2's
  octave / semitone / fine; default 1/4). Level 0 (default) = off. Small divisions (/ 2 … / 6) add
  undertones (a / 3 or / 5 under a saw gives the minor / "utonal" colour of the subharmonic
  series); large ones on low notes fall under 20 Hz and turn into a rhythmic pulse of the waveform
  (a saw at 8 Hz ticks), which the filter and Drive shape. Unlike **Sub Level** (a fixed sine an
  octave under Osc 1, unchanged) they keep their oscillator's shape. Drift, Wow, pitch bend, the mod
  matrix Pitch / Detune and Just / Cosmic tuning move them with their oscillator. Glide ~30 ms.
- **Pulse Poly** / **Strum Poly** (ORBIT page, first column, under Orbit): **N:M** = N steps in the
  time of M divisions: 1:1 (default, as before), 3:2, 4:3, 5:4, 5:3, 7:4 (faster) and 2:3, 3:4, 4:5
  (slower). Pulse at 1/8 with 3:2 = three gates against two eighths; with Strum at 1/4 1:1 (or 5:4)
  Pulse, Strum and the stars play polyrhythms against the bar. Still locked to the song position
  while the MPC plays (the pattern repeats every M divisions), free at the tempo when stopped.
- Levels 0 and 1:1 = the 1.32 sound bit for bit (`tests/subtest.cpp`, `tests/regressq.cpp`). CPU:
  both subharmonics on 8 voices ×1.07 of the whole plugin (desktop; their phases run with the other
  oscillators, NEON on arm64); nothing runs while the levels are 0.
- Late parameters (programs set them: factory off / 1:1, CAPTURE sees them, Morph glides the
  levels, the divisions and ratios switch at the end). 1.55: levels and divisions in MUTATE while on (Lock
  Osc); Sub1 Lvl, Sub2 Lvl and Sub Div are mod destinations (the polyrhythm ratios are not).
  Projects saved before 1.33 load with the subharmonics off and 1:1.
- Programs: SBH Init (/ 3 and / 4 under Init Nebula), SBH Undertone Choir (two saws with
  / 3 and / 5 undertones), SBH Rhythm Divider (/ 12 and / 16: a ticking rhythm under a driven bass
  drone), PLY Three Over Two (Pulse 1/8 at 3:2 against a 1/4 strum), PLY Five Four Harp (Strum 1/8
  ping-pong at 5:4 over a slow quarter-note pulse).

## Shimmer voices (REVERB page, function key 4, second page, second column; 1.32)
The SHIMMER column: **Shimmer** (amount), **Shim Intvl**, **Shim Blend**, **Shim Mode**.
- **Shim Intvl** now sets the **Classic** shimmer too (its two-head shifter sweeps at the interval's
  speed; the delay stays continuous when the interval changes, so steps do not click). Rev Mode
  Lush runs its own 4-head shifter at the interval as since 1.8; Rev Mode Lush in Eco (which runs
  the Classic reverb) stays at +12 as before. Projects saved before 1.32 with Rev Mode Classic load
  with Shim Intvl +12 (what they played: Classic ignored the knob until 1.31), Lush projects keep
  theirs, so every old project sounds as before.
- **Shim Blend** (0–100 %, default 0 = off): a second shimmer voice a fifth above the interval
  (+12 → +19, +7 → +14, +19 → +26, −12 → −5), mixed in up to an equal share (both voices at
  −3 dB); in both Rev Modes (Lush: a second 4-head shifter). Glides (~20 ms).
- **Shim Mode**: **Normal** (rising cascades), **Reverse** (the shimmer read backwards: two long
  grain heads play the last 0.5 s / (1 + ratio) of the tail in reverse at the interval, so each
  cascade swells towards its attack; 50 ms crossfade from / to Normal), **Swell** (every new note
  ducks the reverb input in ~5 ms for 30 ms, then the input blooms back in ~0.9 s and the shimmer
  in ~2.5 s, squared curves: the space opens after the note like a reversed reverb; the tail
  already in the reverb rings on), **Both** (Reverse + Swell). Swell works at Shimmer 0 too (it
  shapes the reverb input); Reverse and Blend need some Shimmer.
- Default (Shim Intvl +12, Blend 0, Normal) = the 1.31 sound bit for bit (`tests/shimtest.cpp`,
  `tests/regressq.cpp`); the shimmer stays inside the same 45 % feedback cap and soft limiter (60
  s at every extreme finite and below 0 dBFS). CPU: Blend ×1.05–1.08, Reverse + Blend ×1.15–1.30
  of the whole plugin on program 0 (desktop); nothing runs while they are off.
- Late parameters: every program sets them (factory 0 / Normal), CAPTURE sees them, Morph glides
  Shim Blend (Shim Mode switches at the end). 1.55: Shim Blend / Shim Mode in MUTATE while in use (Lock FX)
  and mod destinations (Shm Blnd, Shm Mode); Shim Intvl is neither. Nebula FX has none of this (its reverb code is shared and unchanged in sound:
  `NebulaFX/tests/fxregress.cpp` 775 runs bit-identical to FX 1.9.0).
- Programs: SHM Init (Blend 50 %, Shimmer 35 %), SHM Fifth Heaven (Classic +7),
  SHM Reverse Cathedral (Classic Reverse), SHM Swell Choir (Lush +19, Blend, Swell), SHM Undertow
  (Classic −12, Blend, Both).

## Multimode filter (FILTER page, function key 2, third page; 1.31)
The voice filter (one per voice, stereo, before the amp envelope) gets modes, a second filter and
filter FM. With Flt Mode LP, Flt2 Mode Off and Flt FM 0 (the defaults, every program before 1.31)
it is the 1.30 low-pass, bit for bit (`tests/flttest.cpp`, `tests/regressq.cpp`).
- **Flt Mode** (filter 1): **LP** (the 12 dB state-variable low-pass), **BP** (band-pass, peak at
  unity: Resonance narrows it), **HP** (high-pass), **Notch** (a hole at the cutoff), **Comb** (a
  feedback comb tuned to Cutoff: peaks at the Cutoff frequency and its multiples, Resonance =
  feedback 0.35–0.95, a damped loop, level-compensated; low Cutoff values = a pitched, metallic
  resonance; the filter LFO, evolution and mod matrix sweep it like a flanger). All modes come from
  the same state-variable filter, so the cutoff modulation (LFO, evolution lane 0, mod matrix,
  Memory / Dream) moves every mode.
- **Flt2 Mode** (filter 2: **Off** / LP / BP / HP / Notch), **Flt2 Offset** (−4…+4 oct from filter
  1's cutoff, default +1: filter 2 follows every movement of filter 1), **Flt2 Reso** (0–100 %).
- **Flt Route**: **Series** (filter 1 → filter 2: e.g. LP + HP = a band, LP + Notch = a moving
  hole) or **Parallel** (both from the oscillators, mixed at −3 dB each: BP + BP = two formant
  peaks, LP + HP = a scooped middle).
- **Flt FM** (0–100 %): audio-rate cutoff modulation by a sine at the pitch of Osc 1 (from the
  sub oscillator's phase, no extra oscillator): the cutoff swings up to ±2.8 octaves per cycle
  (g → g (1 + m) / (1 − m)), which adds bright sidebands and growl at the note's own pitch; on the
  Comb it vibrates the comb delay. Glides (~30 ms).
- Mode, Flt2 Mode and Route changes crossfade over 15 ms (no click, measured); the comb lines
  are cleared when the comb starts and on every new note.
- CPU: the plain low-pass keeps the NEON path; anything else runs a per-voice scalar loop
  (desktop, 8 voices: BP + filter 2 + Flt FM ×1.6 of the voice section's time, Comb ×1.2). See CPU.
- Part of the sound: late parameters (every program sets them, factory LP / Off / 0), CAPTURE
  sees them, Morph glides Flt2 Offset / Flt2 Reso / Flt FM (the modes and Route switch at the
  end). 1.55: in MUTATE (Lock Filter: Flt Mode among BP / HP / Notch, filter 2 while on, Flt FM while above
  0) and mod destinations (Flt Mode, F2 Mode, F2 Ofs, Flt FM; Flt2 Reso and Flt Route are not; the
  Cutoff / Reso destinations still move filter 1, and filter 2 through Flt2 Offset). Projects saved before 1.31 load with LP, Flt2 Off.
- Programs: FLT Init (BP filter 2 an octave up, parallel), FLT Comb Cathedral,
  FLT Vowel Twins, FLT Notch Drift, FLT FM Growl.

## Strum (ORBIT page, function key 5, second page, third column; 1.27)
The chord tones of **Drone Voices** play one at a time in a slow arpeggio while the drone itself
(Osc 1 / 2, sub, noise, layers) keeps sounding underneath. Needs a Drone Voices chord (Off = no
chord tones = nothing to strum).
- **Strum** (0–100 %, default 0 = off): 100 % = only the stepped tone sounds, the others wait;
  50 % = the others stay at half level and the stepped tone stands out.
- **Strum Mode**: **Up**, **Down** (by pitch), **Up/Down** (ping-pong), **Random** (deterministic:
  the same song position gives the same tone).
- **Strum Div** (1/64 … 2/1, default 1/4): time from one tone to the next, a note value of the
  MPC tempo. Slow strums: 1/2 or 1/1; arpeggios: 1/8 or 1/16.
- **Strum Ring** (10–800 %, default 200 %): how long each tone rings after its step (the time to
  fall 60 dB, in steps): short = plucked arpeggio, long = the tones overlap like a strummed harp.
- Clock like Pulse: song position while the MPC plays (a step on every Strum Div of the bar),
  free at the MPC tempo (120 BPM when the host gives none) when stopped.
- No clicks (5 ms rise, measured); Strum 0 = the same sound bit for bit as 1.26; CPU unchanged.
- Part of the sound: every program sets it (factory: 0, Up, 1/4, 200 %), CAPTURE sees it, Morph
  glides Strum and Strum Ring (Mode and Div switch at the end), MUTATE leaves it alone. Projects
  saved before 1.27 load with Strum 0.

## Pulse (ORBIT page, function key 5, second page, second column; 1.26)
A rhythmic gate / tremolo on the drone, locked to the MPC tempo.
- **Pulse** (0–100 %, default 0 = off): how deep the level dips (100 % = silence in the gaps,
  50 % = about −6 dB).
- **Pulse Div** (1/64 … 2/1, default 1/8): length of one step, a note value of the MPC tempo.
- **Pulse Shape**: **Sine** (smooth tremolo), **Gate** (on / off), **Pluck** (full at each step,
  then falls: a plucked, sequenced drone), **Pump** (ducks at each step and rises again, like a
  sidechain).
- **Pulse Width** (5–95 %, default 50 %): Gate = open part of the step, Sine = where the dip is,
  Pluck = how long it falls, Pump = how long it rises.
- Clock: while the MPC plays, the steps follow the song position (the gate opens on the beat,
  measured at 97 and 120 BPM); stopped, it runs on at the MPC tempo (120 BPM when the host gives
  none), so it pulses in time while you audition.
- It sits on the drone bus before tape, ensemble, delay and reverb: echoes and the reverb tail
  ring through the gaps (turn Rev Mix / Dly Mix down for a hard chop).
- No clicks: the gain glides in 2 ms, Pulse itself in 20 ms (measured). Pulse 0 = the same sound
  bit for bit as 1.25 (the stage is skipped); on, about +5 % of the instance (desktop).
- Part of the sound: every program sets it (factory: 0, 1/8, Sine, 50 %), CAPTURE sees it, Morph
  glides Pulse and Pulse Width (Div and Shape switch at the end), MUTATE leaves it alone.
  Projects saved before 1.26 load with Pulse 0.

## Mono Bass (REVERB page, function key 4, second page, fourth column; 1.25)
- **Mono Bass** (Off / On, default Off): below **Mono Freq** both outputs carry the same signal.
  Use it when the drone goes to a club system, a mono sub, a vinyl cut, or when wide, detuned
  low notes make the low end smear. Above Mono Freq the stereo image is untouched.
- **Mono Freq** (40–400 Hz, default 120 Hz; shown while Mono Bass is On).
- How: mid / side on the master after the reverb, the side through a 24 dB / octave high-pass
  at Mono Freq; the mid (and so the mono sum) is not changed. On / Off fades in 20 ms and Mono
  Freq glides (about 50 ms): no click (measured).
- Off = the same sound bit for bit as 1.24 (the stage is skipped). On costs two filters per
  sample (desktop: about +5 % of the instance with Mono Bass On, nothing when Off).
- Part of the sound: every program sets it (the factory programs: Off, 120 Hz), CAPTURE and
  Morph see it (Mono Freq glides, Mono Bass switches at the end), MUTATE leaves it alone.
  Projects saved before 1.25 load with Mono Bass Off.

## Spectral Freeze (REVERB page, function key 4, second page; 1.16)
**Freeze Mode** (third column, under Freeze; 1.32 layout) chooses what Freeze does:
- **Classic** (default): the reverb loop is held losslessly, as before 1.16 (bit-identical to
  1.15.0). Its level can swell and dip slowly by a dB or two (a beat between the frozen loop's
  resonances, e.g. ABY Sunken Choir).
- **Spectral**: Freeze takes a "photo" of the reverb's sound (its spectrum over 0.37 s) and plays
  it back endlessly, resynthesised with slowly drifting random phases (FFT overlap-add). No loop,
  so no slow beat, no fade and no repeating pattern: a smooth, still, airy pad with the colour of
  the moment you froze. The spectral layer glides in over about 0.6 s, about half a second after
  you press Freeze (the time to listen); new notes keep sounding dry and feed the (hidden) live
  reverb. Freeze off: the live reverb glides back in 0.6 s and the frozen layer fades like a
  reverb tail (its decay time follows Rev Size). Freeze on again while that tail still sounds
  takes a new photo of the current reverb and moves to it smoothly.
- Freeze Mode is not part of the programs (like Quality: a program change keeps it) and not
  morphed (discrete). Projects saved before 1.16.0 (data schema < 16) load Classic. Switching the
  mode while frozen crossfades (Classic → Spectral photographs the held tail).
- FFT 8192 points (186 ms) at 44.1 / 48 kHz, 16384 at 88.2 / 96 kHz; Quality Eco uses half. The
  FFT work is spread evenly over the audio blocks (no CPU spikes); nothing runs unless Spectral
  is frozen or its tail is still sounding.

## Quality and CPU (TEXTURE page, function key 2, second page)
**Quality** sets how hard Nebula works:
- **Normal** (default): the 1.8 sound, bit-identical. Projects saved before 1.9.0 (data schema
  < 10) load Normal.
- **Eco**: at most 3 unison oscillators per osc (the extra ones fade out through the unison
  gain glide) and the Classic reverb even when Rev Mode is Lush (Lush crossfades out in ~100 ms;
  the Rev Mode value is kept and comes back in Normal / High). Worst case about 26 % cheaper
  than Normal (37 % before 1.12.2, which made the unison oscillators cheaper in every mode, so
  Normal gained more than Eco; Eco itself is about 35 % cheaper than in 1.12.1).
  Eco does not change the control rate (the 32-sample grid carries the deterministic evolution
  and the stars, so it stays the same in every mode).
- **High**: the tape saturation runs at 2× the sample rate (63-tap halfband FIR up and down,
  coefficients computed at load, no allocation while playing). Aliasing of a 5 kHz saw at Tape
  Drive 100: −17.9 dB (Normal) → −32.3 dB (High) re total power. High adds 31 samples (0.7 ms)
  of latency to the whole bus and costs about +6 % (worst case) to +20 % (Init) CPU; since 1.49
  about half of that (the tape runs 128 samples at a time, same output bit for bit).
- Switching crossfades (~30 ms Normal ↔ High, unison gain glide / 100 ms reverb crossfade for
  Eco): no click. Selecting a program does not change Quality (it is an instance setting; the
  factory programs stop before it). Changing it from Normal makes a capture Approx (Eco and High
  sound slightly different).

**CPU Guard** (1.49, fourth column, CPU) protects the MPC from an overload caused by this instance:
- **Off** (default): nothing is measured, nothing changes (1.48 bit for bit). Projects saved before 1.49
  (data schema < 39) load Off.
- **60 % / 40 % / 25 %**: the budget, the share of each audio block's time this Nebula may use. The
  instance times its own processing (a clock read per block); while the average over ~0.25 s stays over the
  budget it thins itself one step at a time, at least 0.5 s apart: **Unison 5**, **Unison 3**, **Unison 2 +
  6 voices**, **Unison 1 + 4 voices** (a step that would change nothing in the program is skipped). The
  unison steps fade like Eco's (unison gain glide: no click); the voice limit applies to new notes, the
  ones already sounding keep playing. Once the load has stayed under half the budget for 4 s it steps back
  one step at a time (if it had to thin again within 10 s of a step back, the wait doubles, up to 64 s, so it
  never flaps). Turning it Off unthins at the next block.
- Value text: the budget ("40 %: thins"); a host's own parameter view also shows what is capped while it
  thins ("40 %: Uni 3"). Like Quality, a program change keeps it, Morph and MUTATE never touch it, and it is
  not part of a capture. The thinning itself is never saved: a project reloads unthinned. While it thins,
  the sound depends on the CPU load (that is its job); not thinning = bit for bit.
- Desktop tests simulate a slow CPU (`tests/guardtest.cpp`); on a desktop core Nebula never comes near the
  budgets (worst case ~4.5 %). On the MPC Live III it matters with many instances or very heavy programs.

## Colour (RESONATE page, function key 4, third page, first two columns)
A timbre stage on the synth bus, after Low Cut / Air and before the tape. Off by default (both
mixes 0: the stage does not run at all and the sound is bit-identical to 1.9). Projects saved
before 1.10.0 (data schema < 11) load Colour off.
- **Formant filter**: three parallel band-pass filters per channel (F1–F3) that morph through
  the vowels A – E – I – O – U. **Vowel** picks the position (the value reads "A", "E", … or
  "A-E 40" in between), **Vowel Move** lets it wander slowly with the evolution clock (so
  Evo Freeze holds it and CAPTURE / RECALL / Orbit replay it), **Fmt Shift** moves all formants
  by ±12 semitones (a smaller or bigger "throat"), **Formant Mix** blends it in (0 = off).
- **Resonator**: six comb resonators (four in Eco) tuned to the pitch classes that are sounding
  — the notes you play, Osc 2's interval, the Drone Voices chord tones — following Just and
  Cosmic tuning, pitch bend and the mod-matrix pitch. They sit in the octave C3–C4, so their
  harmonics line up with the drone: it rings in key like sympathetic strings or glass.
  **Reso Mix** (0 = off), **Reso Decay** (ring time 0.2–12 s), **Reso Bright** (dark → glassy).
  When a note stops sounding its resonator stops being fed and rings out; a resonator is
  re-tuned to a new note only after a 60 ms fade, so chord changes never sweep through pitch.
  Measured in tune to better than 0.1 cent (Equal, Just, Cosmic).
- Safe at any setting: the resonator feedback is limited (decay ≤ 12 s, gain ≤ 0.9985), its
  input is power-normalised and its output soft-clipped; 60 s with every level at maximum stays
  below 0 dBFS with no build-up. Turning either mix on or off glides in ~30 ms (no click).
- Not in the mod matrix / Express destinations (adding choices would change the stored value of
  every existing destination and invalidate saved captures). Vowel Move is the built-in motion.
- Selecting a program sets its Colour (the older programs turn it off); Quality is still kept.

## Grain (CLOUD page, function key 3, third page, first two columns; 1.15)
A granular cloud made from the drone itself, on the synth bus after Colour and before the tape
(so the grains go through tape, ensemble, delay and the shimmer reverb). Off by default (Grain
Mix 0: the stage does not run at all and the sound is bit-identical to 1.14). Projects saved
before 1.15.0 (data schema < 15) load Grain off.
- The bus (mono sum, after Low Cut / Air / Colour) is recorded into a ~3 s loop. Grains are
  short windowed (Hann) slices of it, read back at a pitch and mixed in stereo.
- **Grain Mix**: dry ↔ cloud, equal power (50 % = both, 100 % = only the cloud). Turning it on
  or off glides over 3 ms (no click).
- **Grain Size** 20–500 ms (each grain ±15 %), **Grain Dens** 1–40 grains per second (timing
  ±30 %, so the cloud never buzzes): short + dense = shimmering dust, long + sparse = slow swells.
- **Grain Pitch**: 0 st, +12 st, +7 st, −12 st, or **Random** (each grain picks one of these).
- **Grain Spray**: how far back the grains start (0 = just behind the live sound, 100 % = up to
  1 s further back: a smeared, timeless cloud). **Reverse**: the share of grains played
  backwards. **Grain Spread**: random stereo position of each grain (0 = centre).
- **Grain Freeze**: stops the recording. The cloud keeps playing what is in the loop, also after
  you release the notes (measured: 25 s after note-off it is as loud as while playing); off
  resumes recording without a click. It holds what was recorded while Grain Mix was on (when
  Grain is switched on, the loop starts empty). Different from the reverb Freeze, which holds the
  reverb tail; both can be used together.
- Level: each grain is scaled by the overlap (Density × Size), so the cloud stays close to the
  dry level (Grain Mix 100 % with the defaults: −0.9 dB; sparse settings are quieter by design).
  A grain never reads across the loop's write point (no clicks with any Pitch / Reverse / Freeze).
- Deterministic: grain times, positions, pitches and pans come from a hash of the evolution
  seed and the grain number, so the same settings render the same cloud (RE-EVOLVE gives a new
  one); the result does not depend on the MPC's block size.
- Pool (max grains sounding): Eco 12, Normal 32, High 48. The settings reach at most ~25 grains
  at once, so Normal and High never drop grains; Eco may.
- Selecting a program sets its Grain values (the older programs turn it off); Quality is kept.
  Program Morph morphs Grain Mix / Size / Dens / Spray / Spread / Reverse; Grain Pitch and Grain
  Freeze are discrete and stay A. Not in MUTATE (a mutation never turns Grain on). Since 1.19
  Grain Mix / Size / Dens / Spray are mod-matrix / Express destinations (Grn ..., see Movement).

## Sympathetic strings (RESONATE page, function key 4, third page, last two columns; 1.18)
A bank of strings tuned to the Harmony key that nobody plucks: the drone makes them ring, like
the sympathetic strings of a sitar, sarangi or viola d'amore. On the synth bus after Grain and
before the tape (the strings go through tape, ensemble, delay and reverb). Off by default (Str
Mix 0: the stage does not run at all and the sound is bit-identical to 1.16). Projects saved
before 1.18.0 (data schema < 17) load the strings off.
- **Tuning**: one string per note of the Harmony **Root / Scale** (Free = root, 2nd, 4th, 5th),
  from the root in octave 3 (C3–B3) up over **Str Range** (1 / 2 / 3 octaves), plus the root on
  top. Equal / Just / Cosmic **Tuning** as the drone. Strings: Eco 6, Normal 12, High 16; when the
  scale has more notes, the most consonant ones win (roots, fifths, fourths, …, low octaves first).
  Measured: every string within 0.01 ct of its note (98 strings, 8 keys / tunings, 44.1–96 kHz).
- How it sounds: a string rings only where the drone has energy at its pitch or at one of its
  partials, so strings on notes you do not play still answer (a G3 drone's third partial wakes
  the D4 string, its own second partial is D5). The ring builds up slowly while you hold (a
  bloom) and keeps going after the notes stop.
- **Str Decay** 1–30 s: ring time (T60) at each string's pitch (measured within 4 %). **Str
  Bright**: how long the upper partials ring (dark = only the fundamental survives; with Bright
  0 a very long Decay is shortened, about 10 s at C3). **Str Spread**: stereo width of the bank
  (low strings left, high right, neighbours on opposite sides). **Str Detune**: a fixed
  mistuning per string, up to ±12 ct at 100 % (slow beating against the drone; default 15 %).
  **Str Mix**: 0 = off; the strings are added on top of the dry sound (dry × (1 − 0.3 × Mix) +
  strings × Mix), so 100 % is about +1 dB with the defaults. On / off glides over 3 ms.
- Each string is a Karplus-Strong / waveguide loop: delay line + Thiran fractional allpass
  (tuning) + dispersion allpass (a stiff string: upper partials slightly sharp, +1.4 / +5 ct at
  the 4th / 8th partial of a C5 string) + loss low-pass (Bright) + loop gain < 1 (hard limit
  0.9995). Changing Root / Scale / Range / Quality restrings: a string fades out in 60 ms and
  starts on its new note (no pitch sweeps); a Just / Cosmic retune glides.
- **Not the Colour Reso.** The Colour resonator (RESONATE page, second column) is 6 combs in one octave (C3–C4)
  that follow the pitch classes you *play*; the strings are fixed on the *scale* across up to 3
  octaves and answer sympathetically, stiff, longer (up to 30 s vs 12 s) and spread in stereo.
  Measured on the same C–E–G drone (`tests/stringtest.cpp`): in the ringing tail 32 % of the
  strings' energy is on notes nobody plays (Reso 7 %); ring-out with the defaults 4.9 s vs 1.9 s;
  L/R correlation 0.68 vs 0.75; log-spectral distance of the tails 20.8 dB. They can be used
  together (Colour comes first).
- The strings follow Root, Scale, Tuning (and Planet when Cosmic) of the HARMONY page. Up to 1.28
  the STRINGS page repeated them; since 1.29 the strings share the RESONATE page with Colour and
  the key is set on HARMONY (or STARS).
- Selecting a program sets its Strings values (the older programs turn them off); Quality is
  kept. Program Morph morphs Str Mix / Decay / Bright / Spread / Detune; Str Range is discrete
  and stays A. Not in MUTATE (a mutation never turns the strings on). Since 1.19 Str Mix /
  Decay / Bright are mod-matrix / Express destinations (Str ..., see Movement).
- Deterministic and block-size independent (settings change on the 128-sample grid).
- 1.19.1 (Phase 27, shared with Nebula FX 1.7): the strings loop runs string by string over each
  128-sample segment (state in registers, ramp tests hoisted): same output bit for bit (regressq vs
  1.19.0, plain and FMA builds), worst-case strings about a quarter cheaper on the desktop.

## Water (WATER page, function key 3, fourth page; 1.22)
Water sounds in the drone's key, mixed into Nebula's synth bus like Constellation (so they go
through tape, ensemble, delay and the reverb). Everything is synthesised except two recordings that
ship in `Content/Water/`: the "Water" bed and, since 1.52, the rain of the Rain scene.
- **WATER** switches it on (off by default: with it off the sound is bit-identical to 1.21, and
  projects saved before 1.22 load with it off). **Water Level** sets its volume. Water plays while
  the drone has a note on (pad held or Hold) and fades out over ~1.5 s when the drone stops.
- **Water Scene** chooses what falls: **Drops** (single drops in the key), **Rain** (1.52: real rain
  on a puddle, a CC0 recording played as random crossfaded pieces with slow gusts, a few big tuned
  drops, a far thunder when it pours), **Cave** (1.52: four drip points, each with its own pace, note,
  distance and side, in a small cave: a reverb measured on real caves, about 1.0-2.4 s, first echoes
  after 30-90 ms; far drips are softer, darker and wetter), **Bubbles** (short trains of bubbles that
  climb the scale, heard from under water), **Ice** (glassy tinkles in the scale, the falling "pew" of
  lake ice, low creaks). **Scene Amt** is the scene's own control: Drops = how long each drop rings,
  Rain = intensity (heavier rain is denser; thunder above 60 %), Cave = the cave's size (reverb time
  0.8-2.4 s), Bubbles = train length, Ice = pews and creaks. **Drop Density** = how often drops /
  trains / tinkles come (Cave: how often the four points drip, together).
- **The drop** (Drops, Rain's big drops, Cave's drips) is a synth replica of two recorded drops:
  each resonance of the recording was measured once (amplitude and pitch curve, 2 ms steps,
  `src/NebulaWaterTables.h`) and is replayed by sine oscillators, so the drop is retuned freely
  and no sample is played. 1.52: it is the only drop; the **Drop Source** parameter (Synth / Real,
  1.22-1.51) stays in the parameter list for old projects and does nothing (it is on no page). An
  A/B against measured real drops (design/water/) kept this drop as the most natural one.
  **Drop Notes**: Free (untuned, natural pitches), Scale (Root + Scale), Chord (the drone's notes).
  Just and Cosmic tuning apply like for the stars.
- **Bed**: Off / **Hiss** (a soft filtered-noise stream) / **Water** (a recording of running water,
  darkened to 2.5 kHz and levelled; 1.52: each side plays random 4 s pieces of it joined by 0.8 s
  crossfades, so the 14 s recording is no longer heard coming round).
  **Bed Level** sets it. **Waves**: sea waves (a slow swell of filtered noise that opens at the
  crest, a short foam that darkens as the wash retreats, tiny bubbles fizzing in it, a far surf
  underneath) every **Wave Period** seconds (± 15 %), passing from side to side.
- **Water Depth** goes from the surface (0) to the abyss (100): the surface layers fade (down to
  30 %), drops sink an octave below 50 %, the Abyss grows. **Abyss**: deep rumble, pressure and a
  sub on the Root. **Sonar**: pings on the fifth (sometimes the second) with three echoes, and slow
  whale-like glides through the scale. **Submerge** puts a low-pass on the whole bus (drone and
  water): its cutoff follows Depth (6 kHz at the surface to 380 Hz in the abyss), Submerge sets how
  far towards it (0 = no filter). Abyss, sonar and whales are added after that filter.
  **Water Width** = stereo width of the water.
- Soft by design: every event sound has a rounded attack and the scene has its own gentle
  low-pass (2.2–5 kHz). The one bright layer is the recorded rain (1.52), which is as bright as
  real rain on water.
- Deterministic: every decision (when, which note, how loud, where) is a hash of the evolution
  seed (RE-EVOLVE gives new water) and the 32-sample tick; noise generators are seeded on reset.
  The two recordings play pieces whose places are a hash of the seed and the sample clock too.
  Each layer is bit-identical at any block size (`tests/watertest.cpp`). The water's position is
  the sample clock since the instance started, so CAPTURE / RECALL do not replay it.
- Programs set Water like Colour / Grain / Strings / Texture (a program without Water switches it
  off). Program Morph morphs the continuous Water parameters (Level, Depth, Density, Scene Amt,
  Bed Level, Waves, Wave Period, Abyss, Sonar, Submerge, Width); the switches and choices stay A.
  Not in MUTATE, not a mod-matrix destination.
- Licences: the drop tables are measurements of "two drops" by freesound_community (Pixabay ID
  87977) and the bed is a processed copy of "water" by mayankchawda (Pixabay ID 333590), both
  royalty free under the Pixabay Content License; the rain is 22 s of "rain on puddle" from
  BigSoundBank (sound 1290), CC0 (see Credits). `make_water.py` regenerates all three from
  `design/water/`.

## Cosmos (COSMOS page, function key 3, fifth page; 1.62)
A stage like Water, for space: the sounds radio receivers and radio telescopes hear, made musical and tuned to the
drone's key. Mixed into the synth bus after Water (so the tape, ensemble, delay, reverb and the Black Hole act on
it). Everything is synthesised (no recordings).
- **COSMOS** switches it on (off by default: with it off the sound is bit-identical to 1.61, and projects saved
  before 1.62 load with it off). **Cosmos Level** sets its volume. Like Water it plays while the drone has a note
  on (pad held or Hold): it rises in ~0.25 s and fades ~1.2 s after the notes stop.
- **Whistlers**: a lightning stroke's radio burst, stretched by the magnetosphere into a falling whistle. Each one
  starts high (G6–G7) and falls about three octaves onto a note of the key (G3–G4), fast at first, slow at the
  end, so you hear where it lands. The knob = how often (*Rare* … *Storm*, about one a second at 100 %);
  **Whistle Fall** = how long a fall takes (0.5–6 s, ± 25 %).
- **Mag Chorus**: the magnetosphere's "dawn chorus", short rising chirps like birds, from a key note (C5–E6) up a
  fourth to an octave onto another key note, in slow storms (an 11 s swell). **Chorus Rise**: *Slow* (long rises)
  … *Chirps* (short, steep).
- **Pulsar**: a neutron star's clock: a click that rings a key note. **Pulsar Rate**: 0.25 / 0.5 Hz, **CP 1919**
  (the first pulsar found, one click every 1.337 s, the default), 1 / 2 / 4 Hz, **Vela** (11.2 Hz), **Crab**
  (29.9 Hz, a buzz). **Euc Pulsar** (Off, 1–16 hits) puts the clicks on an Euclidean pattern of the rhythm grid
  instead (RHYTHM page: Step Div, Steps, Swing, Step Chance, Human, Euc Rotate; on the MPC's tempo when it
  plays). **Pulsar Tone**: *Thump* (a low key note, C2) … *Tick* … *Glass* (C6). Each click is a little louder or
  softer than the last (70–100 %). The pulsar is off by default (0).
- **Cosmic Hiss**: the background of the sky, a soft band of noise that breathes (a 17 s swell). **Radio Static**:
  crackle, a distant station fading in and out, and a heterodyne whistle that glides between notes of the key.
- **Cosmos Key**: how much of it is in the key: the chance that a whistler / chirp / static whistle lands on key
  notes (otherwise a free pitch) and how much of the hiss rings on three key notes (a tuned wind). *Free* at 0,
  *In key* at 80 % (default) and up. The key is Root + Scale (Scale Free: the notes you hold), tuned like the drone
  (Just / Cosmic); the Black Hole's redshift and a Parallel chord progression move new events with the drone.
- **Cosmos Tone**: darker … brighter (*Flat* at 50 %). **Cosmos Width**: stereo width (*Mono* at 0).
- **Mute Cosmos** (MIXER page, third column; pad note +21 with Pad Notes): fades the stage out and in over Mute
  Fade, like the 1.60 layer mutes; a live control, not part of a program or a scene.
- Deterministic: every choice (when, which note, how loud, where) is a hash of the evolution seed (RE-EVOLVE gives
  a new sky) and the 32-sample tick; bit-identical at any block size (`tests/cosmostest.cpp`). CPU: every layer at
  full adds ~15 % to the plain drone on the desktop; nothing runs while COSMOS is off or the drone is silent.
- Programs set Cosmos (a program without it switches it off); scenes and Program Morph include it (the continuous
  controls morph; COSMOS, Pulsar Rate and Euc Pulsar stay A). Not in MUTATE, not a mod-matrix destination.
- **CSM programs** (156–161): CSM Init (Start Here + COSMOS), Whistler Night, Dawn Chorus, Pulsar Clock (Euc Pulsar
  5 of 16), Deep Field, Shortwave Ghosts (see Programs).

## Texture source (CLOUD page, function key 3, third page, last two columns; 1.20)
A WAV file played by every voice as a slowly scanned, looped, pitched layer: a choir, glass,
wind, an organ, bells, or your own recordings. Off by default (Tex Mix 0: nothing runs and the
sound is bit-identical to 1.19). Projects saved before 1.20.0 (data schema < 18) load it off.
- **Where it sits**: inside each voice, mixed with the oscillators *before* the voice filter and
  amp envelope, so Cutoff / Resonance, Amp Attack / Release, HOLD and the whole bus (Colour,
  Grain, Strings, tape, delay, reverb) apply to it like to the oscillators. **Tex Mix** is an
  equal-power crossfade: 0 = oscillators only (off), 50 % = both, 100 % = texture only.
  Every texture is level-matched when it is loaded, so switching textures keeps the loudness
  (factory textures at Tex Mix 100 are within −3 … +1 dB of the oscillators on Init).
- **Texture**: slot 1–8 = the WAV files in `Content/Textures/` sorted by name; the Texture knob
  shows the file name (8 characters, the leading number and a note suffix left out). Factory: Choir,
  Glass, Wind, Organ, Bells (slots 1–5); slots 6–8 are yours ("Empty" = the built-in texture).
- **Tex Pitch**: Key (the texture follows the note you play, with tuning, bend and wow), Key −12,
  Key +12, or Fixed (the file's own pitch on every note). Measured within 0.2 ct of the expected
  pitch (Key / ±12 / Fixed, 98–440 Hz). Very high or low notes fold by octaves (the read speed
  stays between 1/8 and 4× the file).
- **Tex Scan** 0–100 %: how fast the playback moves through the file (Scan² × real time: 0 =
  frozen on one spot, 30 % ≈ a tenth of real time, 100 % = real time); it loops at the end.
  **Tex Pos**: where in the file it starts. **Tex Grain** 20–2000 ms: the length of the two
  overlapping windows that read the file (short = grainy / animated, long = smooth, closer to
  the original). Each window starts at Pos + the scan position + a small random offset (a fixed
  offset per note, so the notes of a chord never play the same spot), so the pitch and the
  speed are independent (the texture can freeze without stopping the sound).
- **Tex Tone**: tilt around 700 Hz (50 % = flat, lower = darker, higher = brighter). **Tex Width**:
  stereo width (mono files: the right channel is read elsewhere in the loop; 0 % = mono).
- Changing Texture or Tex Pos never clicks: the next windows read the new file / position and
  the old ones fade out (half a grain). Loops are crossfaded when the file is loaded
  (equal power, 0.5 s), so the wrap is click-free (measured on every factory file and a sine).
- Quality: Eco = linear interpolation, mono read (mono files play in mono); Normal = linear,
  stereo; High = 4-point Hermite interpolation.
- Selecting a program sets its Texture values (the older programs turn it off); Quality is kept.
  Program Morph morphs Tex Mix / Scan / Pos / Grain / Tone / Width; Texture and Tex Pitch are
  discrete and stay A. Not in MUTATE and not a mod-matrix / Express destination.
- Deterministic and block-size independent (settings change on the 32-sample grid).

### Adding your own WAVs (on the MPC's drive)
1. On the drive where Nebula is installed, open the plugin folder and its `Content/Textures`
   folder: **`VST2 Plugins/KD - VST - Nebula/Content/Textures/`** (on the external SSD of the Live
   III for example `MPClive3SSD/VST2 Plugins/KD - VST - Nebula/Content/Textures/`). Copy your
   `.wav` files there (from a computer with the drive connected, or with the MPC's own file
   browser / Computer mode).
2. **Format**: WAV, PCM 8 / 16 / 24 / 32-bit or 32-bit float, mono or stereo (more channels: the
   first two), any sample rate (resampled once when loaded). **At most 20 s** is used (the rest of
   a longer file is ignored) and **at most 8 files** (sorted by name, upper / lower case ignored:
   the first 8 are slots 1–8). The 5 factory files are named `01 …` – `05 …`, so files starting
   with a letter come after them (slots 6–8); start a name with a number to put it first, or
   delete factory files you do not use. Names starting with `.` are ignored (the `._…` files a
   Mac leaves on exFAT drives).
3. **Pitch**: Nebula takes a texture to be in **C2** (as the MPC names notes: MIDI 48, 130.81 Hz),
   unless the name ends with a note after a space, `_` or `-`, e.g. `Cello_A1.wav` (A1 = MIDI 45,
   110 Hz), `Pad-F#2.wav`, `Hum Eb1.wav` (MPC names: C3 = MIDI 60; octaves 0–8). For noises and
   ambiences without a pitch use Tex Pitch Fixed (or any key, it just moves).
4. **Reload**: the folder is read when a Nebula instance is created: add a new Nebula, reload the
   project, or restart the MPC to see new files (an open instance keeps its list).
5. Memory: each instance keeps its textures in RAM as 16-bit loops: the 5 factory textures take
   5.3 MB (44.1 kHz); 8 stereo files of 20 s would take 27 MB per instance. Loading happens when the
   plugin starts (about 60 ms for the factory set on a desktop; longer on the MPC), never while it
   plays.
6. A file that cannot be read (not a WAV, shorter than ~50 ms, silent) leaves its slot on the
   built-in texture (a soft generated drone on C2), so the sound never drops out.
7. **Projects remember the file name**, not only the slot: if you add or remove files and the
   slots move, a project finds its file again. If the file is gone, the project still loads, the
   Texture knob shows **Missing** and the built-in texture plays; put the file back (same name)
   and reload, or choose another texture. Re-saving keeps the missing name.
8. **Updates replace the plugin folder.** Installing a new Nebula version (copying a new
   `KD - VST - Nebula` folder over the old one, or `tools/mpc_remote.py … update`) replaces
   `Content/` too: keep a copy of your WAVs and copy them back after an update.

## Program Morph (MUTATE page, function key 5, third page, fourth column; 1.14)
**Morph Target** picks a factory program (B); **Morph** (0–100 %) moves the sound from your
current settings (A: the values on screen) towards it. Morph never writes parameters: the knobs
keep showing A, so you can keep editing A while morphing, and automating Morph is smooth.
- Every continuous parameter is morphed in its own domain (Cutoff, times and rates in log space,
  levels and % linearly), including Master, the moods / macros, Colour, Star and Fly settings.
  Discrete settings are **not** morphed and stay A: waves, octaves / semitones, Unison, Voices,
  HOLD / Hold Mode, Dly Sync / Div, Freeze, Evo Freeze, Orbit / Orbit Len, harmony choices
  (Drone Voices, Voicing, Chord Oct, Root, Scale, Tuning, Planet), LFO shapes, mod sources /
  destinations, Fly Dir / Source / Note, CONSTELL and the star switches / divisions, Express
  destinations, Press Curve, Rev Mode, Shim Intvl, Quality, MUTATE, the Sync switches / divisions,
  Grain Pitch and Grain Freeze (1.15; the other Grain parameters morph), Freeze Mode (1.16),
  Str Range (1.18; the other Strings parameters morph).
- Mod-matrix and Express depths morph to B's depth only where A and B use the same source and
  destination; otherwise A's depth fades to 0 (B's route is not there: no "phantom" routing).
- At 100 % the sound equals selecting the target program with A's discrete settings (measured
  bit-identical). Morph 0 = exactly 1.13.3 (every program and Quality bit for bit).
- Smooth: Morph glides on the 128-sample grid (0 → 100 % in 0.5 s, so a fast Q-Link turn never
  clicks); a new Morph Target while morphing crossfades in 0.5 s. With Morph still, the sound
  does not depend on the MPC's block size; while it glides Nebula runs the block in 128-sample
  pieces so the glide lands on the same samples too (the Mood macros still smooth per block, as
  for any knob).
- Morph and Morph Target are not part of the programs: a program change keeps them (only A
  changes). They are saved with the project; projects saved before 1.14 load Morph 0.
- CPU: the morphed values are computed once per block (or 128-sample piece), about +1–2 % of
  Nebula's own load while Morph is above 0 (desktop measurement). A morphed sound can of course
  cost more than A if B turns on something A had off (Colour, Lush, more stars).
- Not a Program Mode Q-Link: the 16 Program Mode Q-Links stay as they were (adding Morph would
  have moved them). Morph is on the MUTATE page, fourth column (Q-Link 16; Morph Target on Q-Link 12).

## Pages and Q-Links
Six function keys, one group each; press a key again for its next page (sub-tabs). Every page is
laid out in columns of four, one Q-Link column each. 1.29 reorganised the 23 pages into 20; 1.33–1.40
added pages up to 27 (six presses of LAYERS to reach LOOPER). **1.47 (UI phase 1,
`design/ui-phase1-map.md`)** regroups them into 23, **at most four per key**, with the live
pages first (QUICK, LOOPER, HARMONY with the chords); 1.53 adds HORIZON (the Black Hole) as PLAY's second page and moves MAC B-C to the FX key (24 pages, four per key); 1.57 puts the XY pad in HORIZON's second column. **1.60** adds LIVE (PLAY, first page; the XY pad moves there and HORIZON's second column is the macros again), SET LIST (PLAY, fifth), MIXER (LAYERS, fifth) and JOURNEY (MOTION, fifth), and MACROS moves to the front of MOD: 28 pages, up to five per key (the MPC allows eight sub-tabs a key, 32 tabs). **1.61** adds RHYTHM, STEPS and ARP at the end of MOTION (31 pages; MOTION holds eight). **1.62** adds COSMOS on LAYERS after WATER (32 pages, the MPC maximum; MIXER is LAYERS' sixth page). **1.63** puts every module's switch / Mix on the top row of its column (CLOUD: Grain Mix, Tex Mix; RESONATE: Formant Mix, Str Mix moved up from the bottom row), adds a *Try:* line under the panels of every page and the Init Layer pads on MIXER (column 4, rows 3–4). **1.67** renames ARP to ARP CITY: the City fills its free slots (still 32 pages). Every parameter, its id and its order are
unchanged, and so are the programs, the Program Mode Q-Links and the sound (bit for bit), so
projects and automation are not affected.

| Key | Group | Pages (presses 1 → 4) | Contents (columns left to right · Q-Links top to bottom) |
|---|---|---|---|
| 1 | PLAY | LIVE / QUICK / HORIZON / LOOPER / SET LIST | LIVE (1.60): ACTION MUTATE, COLLAPSE, FADE OUT, JOURNEY · MACROS Macro 1–4 · SCENES STORE, HOLD, Scene + 8 pads · XY PAD XY X, XY Y, then the pad over rows 3–4. SET LIST (1.60): Fav 1–4 · Fav 5–8 · Seamless, HOLD, Set List + 8 pads · MOMENT. HORIZON (1.53, the Black Hole): BLACK HOLE Horizon, COLLAPSE, Fall Time, Redshift · MACROS Macro 1–4 (1.57–1.59: the XY pad) · HOLD & HAWKING SPARKS Master, HOLD, RELEASE, Sparks (1.59; Hold Mode is on QUICK) · MOMENT (as on QUICK). QUICK: MOODS Drone, Space, Dream, Memory · MACROS Macro 1–4 · HOLD Master, HOLD, RELEASE, Hold Mode · MOMENT Variation, CAPTURE, RECALL, RE-EVOLVE. LOOPER: LOOP Loop, LOOP REC, Loop Bars, Loop Level · PLAYBACK Loop Speed, Loop Rev, Loop Grain · HOLD · MOMENT (as on QUICK) |
| 2 | SOUND | ENGINE / TEXTURE / FILTER / OSC MOD | ENGINE: OSC 1 Wave, Morph, Level, Pan · OSC 1 PITCH Oct, Semi, Fine, Sub Level · OSC 2 · OSC 2 PITCH. TEXTURE: VOICES Voices, Unison, Detune, Quality · ANALOG Drift, Wow, Noise Level, Noise Tone · AIR & WIDTH Air, Low Cut, Spread · CPU CPU Guard (1.49). FILTER: FILTER 1 Cutoff, Resonance, Flt Mode, Flt FM · FILTER 2 Flt2 Mode, Flt2 Offset, Flt2 Reso, Flt Route · ENVELOPE Amp Attack, Decay, Sustain, Release · CURVES & FADE Atk Curve, Rel Curve, Hold Fade. OSC MOD (1.65): SUBS Sub1 Level, Sub1 Div, Sub2 Level, Sub2 Div · FLT ENV Flt Env Amt, Flt Env Atk, Flt Env Fall, Flt Env Sus · CROSS FM & ENV BITE Cross FM, XFM Mode, XFM Tone, Env Bite · CUTOFF LFO Depth, LFO Rate, Vel Bright, Key Track. ENGINE's OSC 2 PITCH column ends with Sub Shape (1.65) |
| 3 | LAYERS | HARMONY / STARS / CLOUD / WATER / COSMOS / MIXER | COSMOS (1.62): COSMOS COSMOS, Cosmos Level, Cosmos Key, Cosmos Width · WHISTLERS & CHORUS Whistlers, Whistle Fall, Mag Chorus, Chorus Rise · PULSAR Pulsar, Pulsar Rate, Euc Pulsar, Pulsar Tone · HISS, TONE, CITY WIDTH Cosmic Hiss, Radio Static, Cosmos Tone, City Width (1.67). MIXER (1.60): OUT Swell In, Fade Time, FADE OUT, Safety · MUTE Water, Stars, Grain, Strings · Mute Texture, Mute Fade, Mute Cosmos (1.62), Mute City (1.67) · MIDI Pad Notes, CC Map. HARMONY: KEY Root, Scale, Tuning, Planet (Cosmic) · DRIFT Harm Drift, Stability · CHORD Drone Voices, Voicing, Chord Oct, Chord Level · PROGRESSION Chord Prog, Prog Bars, Prog Glide, Prog Mode. STARS: STARS CONSTELL, Star Level, Star Tone, Star Width · RHYTHM Star Sync, Star Div (Sync), Star Rate (Free), Star Density · NOTES Star Notes, Star Range, Star Oct, Star Length. CLOUD: Grain Size, Grain Dens, Grain Spray, Grain Mix · Grain Pitch, Reverse, Grain Spread, Grain Freeze · Texture, Tex Pitch, Tex Pos, Tex Mix · Tex Scan, Tex Grain, Tex Tone, Tex Width. WATER: WATER, Water Level, Water Scene, Water Depth · Drop Density, Drop Notes, Scene Amt (1.52: Drop Source gone, fourth knob free) · Bed, Bed Level, Waves, Wave Period · Abyss, Sonar, Submerge, Water Width |
| 4 | FX | FX / REVERB / RESONATE / MAC B-C | MAC B-C (1.53: moved here from PLAY): TARGET B · DEPTH B · TARGET C · DEPTH C. FX: TAPE & ENSEMBLE Tape Drive, Ensemble, Ens Depth, Ens Mode (1.66) · DELAY Dly Mix, Dly Feedbk, Dly Tone, Dly Sat (1.66) · DELAY TIME Dly Sync, Dly Div (On) or Dly Time (Off), Dly Mode (1.66). REVERB: ROOM Rev Size, Damping, Pre-Delay, Rev Mode · SHIMMER Shimmer, Shim Intvl, Shim Blend, Shim Mode · BLOOM & FREEZE Bloom, Freeze, Freeze Mode · SEND & MONO Rev Mix, Mono Bass, Mono Freq (On). RESONATE: Vowel, Vowel Move, Fmt Shift, Formant Mix · Reso Mix, Reso Decay, Reso Bright · Str Range, Str Decay, Str Bright, Str Mix · Str Spread, Str Detune |
| 5 | MOTION | EVOLVE / ORBIT / MUTATE / MOVE / JOURNEY / RHYTHM / STEPS / ARP CITY | RHYTHM (1.61): GATE Step Gate, Step Shape, Step Chance, Human · GRID Step Div, Steps, Swing, Seq Glide · EUCLID Euc Stars, Euc Drops, Euc Sparks, Euc Rotate · DUCK Duck, Duck Div, Duck Shape. STEPS (1.61): Step 1–4 · 5–8 · 9–12 · 13–16. ARP CITY (1.61, City 1.67): Arp Pattern, Arp Chance, Ratchet, Human · Accent, Event Rate, Event Mix, Distance · STRUM (as on ORBIT) · CITY CITY, City Scene, City Level, City Tone. JOURNEY (1.60): Scene Glide, Quantize, Jrny Loop, JOURNEY · Leg1–4 Time · STORE, HOLD, Scene + 8 pads · Leg1–4 Curve. EVOLVE: EVOLUTION Evo Speed, Evo Depth, Movement, Randomness · STEADY Evo Freeze, Stability · MOMENT (as on QUICK). ORBIT: ORBIT Orbit, Orbit Len (On), Orbit Sync, Orbit Div (Sync On) · PULSE Pulse, Pulse Div, Pulse Shape, Pulse Width · STRUM Strum, Strum Mode, Strum Div, Strum Ring · POLY & WATER Pulse Poly, Strum Poly, Water Sync. MUTATE: MUTATE, MUT BACK, MUT FWD, Mutate Amt · Lock Osc, Lock Filter, Lock FX, Lock Mod · Mutate Harm · Morph, Morph Target. MOVE: Gravity, Grav Period, Binaural, 3D Depth · FLYBY, Fly Source · Fly Speed, Fly Dist · Fly Dir, Fly Note, VLFO Delay (1.65) |
| 6 | MOD | MACROS / LFO / MOD 1-4 / MOD 5-8 / EXPRESS | MACROS (on PLAY until 1.59), one row per macro: MOODS · MACRO · TARGET A Mac1–4 Dest A · DEPTH A Mac1–4 Amt A. One column per LFO (Shape, Sync, Rate (Sync Off) or Div (Sync On)); one column per slot (Src, Dest, Depth); EXPRESS: PRESSURE Press Dest 1, Press Amt 1, Press Dest 2, Press Amt 2 · WHEEL (the same for the wheel) · FREE SOURCES Chaos Rate, Walk Rate, VLFO Rate, VLFO Shape · RESPONSE Press Glide, Press Curve, Follow Time, Follow Gain |

**Where things went in 1.47 (old → new).**

| 1.46 (key · page) | 1.47 |
|---|---|
| PLAY · QUICK | PLAY · QUICK (Moods + Macros + HOLD + MOMENT; Osc1 Morph → ENGINE, Cutoff → FILTER, Shimmer → REVERB, Evo Depth → EVOLVE) |
| PLAY · PERFORM | removed: the 16 Program Mode Q-Links are unchanged; every control stays on its own page |
| PLAY · MACROS + MACRO AMT | PLAY · MACROS (route A, with Moods and Macros) and PLAY · MAC B-C (routes B and C) |
| SOUND · ENGINE | SOUND · ENGINE (unchanged) |
| SOUND · TEXTURE | SOUND · TEXTURE (columns redone; Drone, Dream, Memory → QUICK; Low Cut from FILTER) |
| SOUND · FILTER | SOUND · FILTER (Filter 1 / 2 + amp envelope); Filter LFO → OSC MOD; Low Cut → TEXTURE |
| SOUND · AMP | SOUND · FILTER (ENVELOPE, CURVES & FADE); Hold Mode → QUICK |
| SOUND · RESONATE | FX · RESONATE (unchanged) |
| SOUND · OSC MOD | SOUND · OSC MOD (+ FILTER LFO; Level above Div) |
| LAYERS · HARMONY + CHORDS | LAYERS · HARMONY (one page) |
| LAYERS · STARS | LAYERS · STARS (without the copies of Root, Scale, Space, Master) |
| LAYERS · CLOUD, WATER | LAYERS · CLOUD, WATER (unchanged) |
| LAYERS · LOOPER | PLAY · LOOPER (+ HOLD and MOMENT) |
| SPACE · FX | FX · FX (columns redone) |
| SPACE · REVERB | FX · REVERB (without the copy of Space) |
| MOTION · EVOLVE | MOTION · EVOLVE (MOMENT in the same cells as on QUICK; without the copies of Orbit, MUTATE, Master) |
| MOTION · ORBIT | MOTION · ORBIT (without Evo Speed: with Orbit Sync Off the rhythm is Evo Speed, EVOLVE page) |
| MOTION · MUTATE, MOVE | MOTION · MUTATE, MOVE (unchanged) |
| MOD · LFO, MOD 1-4, MOD 5-8 | MOD · LFO, MOD 1-4, MOD 5-8 (unchanged) |
| MOD · EXPRESS + SOURCES | MOD · EXPRESS (one page) |

**One parameter, one Q-Link (1.47).** A parameter on more than one page sits in the same column
and row (so on the same Q-Link) on every page: Master, HOLD, RELEASE, Hold Mode on QUICK and
LOOPER; Variation, CAPTURE, RECALL, RE-EVOLVE on QUICK, LOOPER and EVOLVE; the Moods and Macros on
QUICK and MACROS; Stability on HARMONY and EVOLVE. 1.60: the Macros also on LIVE and HORIZON; HOLD on LIVE, SET LIST and JOURNEY (where QUICK has it); MOMENT also on SET LIST; STORE and Scene on LIVE and JOURNEY; FADE OUT, MUTATE, COLLAPSE, JOURNEY each in one place per page they share. `skin_build.build(fixed=True)` stops the skin
build if that is ever not true. The Moods now live only on QUICK / MACROS (1.46 also had Drone,
Dream, Memory on TEXTURE and Space on STARS and REVERB, in other places).

**A golden halo on a module that is off (1.47).** Besides its dimmed controls (1.30), the switch
of a module that is off carries a golden halo around its cell and its value ("Off") in gold: this
module is off, turn it on here. Real modules only: WATER, CONSTELL, Grain / Tex / Str / Formant /
Reso Mix, Pulse, Strum, Sub1 / Sub2 Level, Cross FM, Gravity, Flt2 Mode, Shimmer, Drone Voices,
Dly Mix, Ensemble, Morph, Chord Prog, Loop, Binaural (not each mod-matrix / macro / Express route,
which would light 8–12 cells on a page). How: a "call twin", a second copy of the switch (same
parameter, same actions) over it with the halo cut into its opaque background, shown only while
the switch is at its first step (`IndexedEnabling`, the dim-twin mechanism); no extra text and no
cell taken. A macro whose route A is Off (Mac Dest A) is drawn dimmed on QUICK and MACROS: since
1.48 every factory program sets all four (see Programs), so the dimmed look means you cleared a route.

**Telling values and captions (1.50).** A value says what it does to the sound, not only a number:
a continuous control shows a word for its band of values before the number ("Warm 2.2 kHz", "Peaky
15 %", "Hall 45 %", "Echoes 40 %", "Seasick 80 %", "Glacial 10 %", "Wave 0.25 Hz"). The number stays
(it is the precise part); "Off", "Mono", the wave names and landmarks stay as before; Drone and Space
read "As set" at 50 % (the program as it is), Loop Speed "Half" / "Normal" / "Double". The words and
their bands:

| Controls | Words (each up to the next limit) |
|---|---|
| Cutoff | Dull < 300 Hz · Dark < 900 · Warm < 3 k · Open < 8 k · Airy |
| Resonance | Smooth < 12 % · Peaky < 45 · Ringing < 75 · Whistle |
| Low Cut · Air | Full < 35 Hz · Clean < 70 · Lean < 130 · Thin · Plain < 15 % · Silky < 45 · Bright < 75 · Airy |
| Noise Level · Noise Tone | Breath < 10 % · Hiss < 35 · Rush < 70 · Storm · Deep < 700 Hz · Soft < 2 k · Hiss < 5 k · Fizz |
| Detune · Drift · Wow | Clean < 4 ct · Lush < 14 · Wide < 28 · Swarm · Steady < 15 % · Analog < 40 · Loose < 70 · Seasick · Tape < 20 · Warble < 50 · Warped < 80 · Seasick |
| Spread and every Width (Mono at 0) | Narrow < 35 % · Wide < 75 · Huge |
| Rev / Dly / Grain / Tex / Str / Formant / Reso Mix | Touch < 25 % · Blend < 60 · Rich < 90 · Full |
| Tape Drive · Ensemble · Shimmer | Warm < 30 % · Hot < 65 · Crushed · Subtle < 30 · Chorus < 70 · Deep · Glint < 30 · Shine < 65 · Halo |
| Rev Size · Pre-Delay · Damping · Bloom | Room < 25 % · Hall < 55 · Church < 85 · Cosmos · Tight < 12 ms · Close < 50 · Apart < 120 · Slap · Bright < 25 % · Warm < 60 · Dark · Quick < 25 · Soft < 65 · Slow |
| Dly Feedbk · Dly Tone · Dly Time | Single < 20 % · Echoes < 50 · Long < 80 · Endless · Dark < 1.5 kHz · Tape < 5 k · Clear · Double < 60 ms · Slap < 150 · Echo < 600 · Long |
| Amp Attack · Decay · Release | Snap < 30 ms · Soft < 0.4 s · Slow < 3 s · Glacial · Short < 0.3 s · Medium < 3 s · Long · Short < 0.2 s · Tail < 2 s · Long < 8 s · Endless |
| Reso Decay, Star Length · Str Decay | Short < 1 s · Ring < 5 · Long · Short < 4 s · Ring < 12 · Long |
| Bright / Tone (Reso, Str, Star, Tex) · Str Detune | Dark < 30 % · Mellow < 70 · Bright · Pure < 20 · Beating < 60 · Sour |
| Cross FM, Flt FM · XFM Tone | Edge < 25 % · Growl < 60 · Chaos · Smooth < 35 · Edgy < 70 · Harsh |
| Grain Size · Dens · Spray | Dust < 45 ms · Grains < 150 · Smear · Sparse < 4/s · Rain < 15 · Wash · Tight < 20 % · Loose < 60 · Wild |
| Drop / Star Density | Sparse < 30 % · Rain < 70 · Storm |
| Every rate in Hz (LFO, LFO 1–4, Walk, Voice LFO) | Still (slower than a minute) · Slow < 0.1 Hz · Wave < 1 · Pulse < 5 · Flutter |
| Follow Time, Press Glide · Prog Glide | Fast < 80 ms · Soft < 600 · Slow · Snap < 0.1 s · Glide < 1 s · Melt |
| Evo Speed · Evo Depth · Movement | Glacial < 15 % · Slow < 40 · Flowing < 70 · Fast · Subtle < 25 · Strong < 60 · Wild · Calm < 25 · Lively < 60 · Restless |
| Stability · Variation · Harm Drift | Free < 40 % · Tonal < 90 · Pure · Close < 25 · Varied < 65 · New · Rare < 25 · Some < 60 · Often |
| LFO Depth · Mutate Amt · Gravity | Gentle < 25 % · Wobble < 60 · Wild · Nudge < 25 · Change < 60 · Wild · Light < 30 · Strong < 70 · Heavy |
| Fly Speed · Fly Dist | Slow < 30 % · Pass < 70 · Whoosh · Close < 30 · Mid < 70 · Far |
| Dream · Memory (Off at 0) | Hazy < 35 % · Dreamy < 70 · Afloat · Faded < 35 · Worn < 70 · Ancient |

Every column caption now says what its block is for, "NAME · WHAT IT DOES" ("FILTER 2 · 2ND COLOUR",
"CROSS FM · VOICES RING", "AUTO SOURCES · RATES", "MOMENT · SAVE & RETURN"), which also explains the terse
control names under it. Only texts change: parameters (names, ids, order, ranges), programs, projects and
the sound are as in 1.49 (`regress` / `regressq` bit for bit). A text is at most 13 characters and fits the knob's value
line (an estimated width, measured on the previews; a word that would not fit is left out); the number always stays, so the MPC and host_sim still
treat every knob as a continuous control. Not done: the musical length of a division ("1/4 · 0.5 s"), because
the skin shows a choice's fixed texts written into the skin at build time, not the plugin's live text; and
longer page subtitles, which have no room between the logo and the signal-flow strip. Nebula FX 1.11 uses
the same words for the parameters it shares (`src/NebulaText.h`).

**Signal flow on every page (1.29).** Top right, every page shows Nebula's chain as a row of pills:
MOTION, then VOICES → FILTER → COLOUR → GRAIN → STRINGS → LAYERS → FX → REVERB → OUT. The stages
the page works on are lit (RESONATE lights COLOUR and STRINGS, CLOUD lights VOICES and GRAIN, the
motion and modulation pages light MOTION and the line under the chain, because they act on every
stage; QUICK, LOOPER and MACROS light the stages their controls reach). VOICES = oscillators, sub, noise,
harmony tones and the texture source (played per voice); FILTER = voice filter and envelope, Low
Cut, Air; LAYERS = stars and water, mixed in before the FX; OUT = Master, Mono Bass, limiter.
The strip is drawn in the page background and its names are labels above the column captions:
nothing in it takes a touch.

**Status texts (1.29).** The switches whose value is a state show it big, in a warm colour, beside
their name: HOLD (Off / Armed / Held n), CAPTURE (Exact / Approx: whether RECALL reproduces the
moment exactly), RECALL (Ready), RE-EVOLVE (Gen n, the evolution's generation) and MUT BACK /
MUT FWD (how many steps of the MUTATE history are left: n steps / None). The texts are the same as
before (`formatValue`); the MPC asks for them when it redraws the control: after a press, a turn,
a page change. They are never pushed from the audio thread (1.12 showed that the MPC does not
re-read values written there), so "Held n" can lag behind notes you play until the next redraw.

**A more telling screen (1.30).** Same pages, same Q-Links, same sound; the skin says more:

- **Knob arcs in the family colour**: the lit arc, the scale ticks, the pointer notch and the glow
  of every knob are in the control's family colour (the bar beside its name, see "Reading the
  skin"): orange tone, sky-blue space, mint motion, rose levels, gold key. Faders fill in it too.
  The planets themselves are one violet for every column.
- **Icons on the momentary buttons** (every press acts; their On / Off look means nothing):
  CAPTURE ◉, RECALL ↺, RE-EVOLVE ⟲, RELEASE ■, MUT BACK |◀, MUT FWD ▶|, MUTATE ✦, FLYBY (a comet).
  The icon is part of the pad image (no text on a button, see the touch rule below).
- **Choice names inside the segments**: Hold Mode (Normal / Latch / Drone / Layer), HOLD (Off /
  Armed), the waves, Rev Mode, Freeze Mode and every other 2–4 way switch show each choice's name
  in its own segment, which is taller (66 px) and lit when chosen. The name is a label drawn
  UNDER a see-through button (the same arrangement as the 1.22.1 list rows), so the touch still
  reaches the button.
- **Talking values everywhere**: % and cents carry their unit ("40 %", "+4 ct", "0.0 st"), bipolar
  depths their sign ("-35 %", "+35 %"); Osc1 / Osc2 Morph name the waves ("Saw" at 0, "Saw>Sqr 40%"
  on the way, "Square" at 100: the morph goes from the Osc Wave towards the next one); pans read
  "L 40" / "C" / "R 40"; Randomness "Periodic" at 0 and "Random" at 100; a stereo width reads
  "Mono" at 0; an amount whose 0 switches its layer off reads "Off" there (Dream, Memory, Harm
  Drift, Gravity, Vowel Move, Formant / Reso / Grain / Str / Tex Mix, Pulse, Strum, Water Depth,
  Waves, Abyss, Sonar, Submerge, Reverse, Morph, Shimmer, Ensemble, Dly Mix, Noise / Sub Level,
  Tape Drive, Drift, Wow, Evo Depth, Mutate Amt, LFO Depth, Chord Level). Only the text changes:
  parameters, ranges and stored values are the same. Osc Morph reads its Osc Wave, so after a
  wave change its text updates when the MPC redraws it (a touch, a page change).
- **Dimmed controls while their module is off**: the controls of Water (WATER Off), Constellation
  (CONSTELL Off), Grain (Grain Mix 0), Texture (Tex Mix 0), Strings (Str Mix 0), the formant
  (Formant Mix 0) and resonator (Reso Mix 0), Pulse (Pulse 0), Strum (Strum 0), Gravity (Grav
  Period), the chord (Drone Voices Off: Voicing, Chord Oct, Chord Level), the delay (Dly Mix 0),
  the ensemble (Ens Depth), Morph Target (Morph 0), a mod slot (Src Off: Dest, Depth) and an Express
  route (Dest Off: Amt) are drawn grey and dark, on every page they are on. They still work (touch,
  Q-Link, data wheel): you can set a module up before you turn it on. How: a second, dimmed copy of
  the control (same parameter, same actions) lies over it with an opaque background cut from the
  page, shown only while the switch is at its first step (`IndexedEnabling`, the mechanism that
  showed / hid Dly Div, Star Rate, Mono Freq until 1.50.0; a 0..100 % amount counts as off at exactly
  0). If a firmware ignored it, the copy would stay hidden and the control would simply look as in
  1.29, never vanish. As with every value, the MPC applies it when it redraws the page.
- **1.50.1: nothing disappears any more.** The alternatives a switch picks between (Star Rate / Star Div,
  Dly Time / Dly Div, LFO 1–4 Rate / Div, Orbit Div, Orbit Len, Mono Freq, Planet) used to vanish from the
  screen while not in use, although their Q-Link still turned them. Now the one not in use stays in its cell,
  dimmed like a module that is off, so the screen always shows what the 16 Q-Links move. A free time or rate
  not in use says when it applies: Star Rate, Dly Time and LFO n Rate read "Free: 2.0 s" while their Sync is
  On. Texts and skin only: the same sound.
- **1.50.1: page texts on the MPC.** The subtitle, the signal-flow names and the column captions are fixed-text
  Labels of the page. On the MPC Live III (MPC 3.10.1) a Label whose handle maps to nothing is not drawn
  (1.21–1.50.0 showed empty boxes there; the texts inside a control were fine): they are now bound to parameter 0
  (Master), which a Text label ignores. Nebula FX 1.11.1 the same.
- **A colour per group**: the nebula of each page leans to its function-key group's colour: PLAY
  rose, SOUND orange, LAYERS gold, FX (SPACE until 1.46) sky blue, MOTION mint; MOD keeps Nebula's violet. The
  subtitle names the group ("SOUND · ENGINE").

The plugin's 16 Program Mode Q-Links (the PERFORM page of 1.29–1.46; 1.47 keeps them and removed the
page, a mere copy), columns top to bottom:
Drift, Wow, Evo Speed, Evo Depth · Osc1 Morph, Unison, Cutoff, Resonance · Shimmer, Bloom,
Space, Spread (width) · Dream, Memory, Variation, Master. HOLD, RELEASE, FREEZE and RE-EVOLVE
are buttons (QUICK page; FREEZE on REVERB); like every parameter they can also be mapped to pads/notes with the
MPC's own MIDI learn / automation.

Limits of the MPC skin format: there is no preset-name display or output meter widget, so the
program name is the one the MPC shows in its own preset field, and the clip indicator is not
available (the limiter and soft clip keep the output below 0 dBFS). The HOLD switch lights while
held; its value text (Off / Armed / Held n) shows on the generic parameter list.
The skin is `skins/` (generated by `make_skins.py` from `ui.json`; see Build). Since 1.11.1 it uses
the design agreed in `design/index.html` ("Proposta A"): a nebula background per page with
the NEBULA logo, one glass panel per Q-Link column with a caption (the MPC's focus rectangle is the
panel), planet knobs (a violet hue per column until 1.29, one violet and a family-coloured arc since 1.30; a knurled bezel with a pointer notch, an 11-tick
scale and a satellite on a 270° orbit; the planet brightens with the value), glowing faders, big
performance pads for buttons, segment buttons for 2-4 way choices and a value box for menus.
Since 1.22.1 a touch on a menu opens its list panel over the page: every choice as a button (the
current one lit), a touch on a choice selects it, a touch elsewhere on the panel closes it; Enter /
the data-wheel push opens the knob overlay. The MPC's own list (MenuOverlay) opens empty for VST
plugins on MPC OS 3.10.1, so 1.11.1–1.22.0 menus worked only with the Q-Links and the data wheel.
1.22.1 changes only the skin, the sound is the same bit for bit.
Since 1.20.2 no text is drawn on a button: a pad has its name and value in a row above it, a
segment switch had its choice names in a row above the segments (since 1.30 they lie under the
see-through segments, which take the touch: drawn below, not on top). On the MPC a label lying on a
button takes the touch and the button never gets it, so in 1.11.1–1.20.1 the pads and segments
ignored touch and mouse (the Q-Links worked); 1.20.2 changes only the skin, the sound is the same
bit for bit.

### Reading the skin (1.21)
The MPC skin has no tooltips, so 1.21 makes every control say a little more about itself:

- **Family colour**: a small coloured bar beside each control's name tells what kind of control
  it is. Gold = **key & notes** (Root, Scale, Tuning, Planet, chords, octaves, semitones, Grain /
  Tex Pitch, Shim Intvl); sky blue = **space** (Space, Dream, reverb, Freeze, delay, ensemble,
  spread / width / pan); mint = **motion** (evolution, Orbit, CAPTURE / RECALL / RE-EVOLVE, MUTATE,
  LFOs, mod matrix, Gravity / Flyby, Drift, Wow, Morph, Express, star rhythm); rose = **levels**
  (Master, every Mix / Level, Amp Attack / Release, HOLD, RELEASE, Hold Mode, Hold Fade, CONSTELL);
  orange = **tone** (filter, Low Cut, Air, Tape Drive, waves, Unison, Colour, the grain / string /
  texture character, Memory, Drone, Quality, Voices). Rule of thumb: how much of a layer you hear
  is a level; its colour is tone, its place in the stereo field is space, its pitch is key.
  The table is `FAMILIES` in `skin_build.py`; a new parameter must be added there (the skin build
  stops otherwise).
- **Linked mark** (two rings, top right of the control): the same parameter is on more than one
  page. It is **one value**, not a copy: turn Stability on HARMONY and Stability on EVOLVE moves
  too. Nebula's linked controls (1.47, always in the same cell): Drone, Space, Dream, Memory, Macro
  1–4 (QUICK + MACROS), Master, HOLD, RELEASE, Hold Mode (QUICK + LOOPER), Variation, CAPTURE,
  RECALL, RE-EVOLVE (QUICK + LOOPER + EVOLVE), Stability (HARMONY + EVOLVE). The list is worked out
  from `ui.json` on every skin build.
- **Talking values**: some switches and choices say what they do in their value field ("Choice:
  meaning", the part before ':' is the old name): Hold Mode Normal: pedal / Latch: holds / Drone:
  adds / Layer: on top; Freeze On: frozen; Evo Freeze On: paused; Grain Freeze On: holds; Orbit
  On: loops; Mutate Harm On: key too; Dly Sync, LFO1-4 Sync, Orbit Sync Off: free / On: tempo; Star
  Notes Scale: any / Chord: drone; Press Curve Soft: light / Hard: firm; Tuning Just: pure /
  Cosmic: planet; Rev Mode Lush: wide / Vast: endless; Dly Mode Stereo: wide / Ping-Pong: 2:3; Ens Mode
  Normal: smooth / Vintage: warble; Freeze Mode Classic: loop / Spectral: still; Quality Eco:
  low CPU / High: best. Times, frequencies and levels carry their unit (the MPC does not show the
  unit label): "450 ms", "2.5 s", "2.2 kHz", "-6.0 dB", "12.0/s". Since 1.30 % and cents too (see
  "A more telling screen"); integer semitones (Osc Semi) stay bare: with 25 steps the skin
  generator would read named steps as a menu.
  The texts are in `src/NebulaText.h` / `formatValue` (UI only: the sound is the same bit for bit).
  Switches and segment switches show the value in the row above the button; segment names keep
  the short names (inside the segments since 1.30).
- **Touch check**: `skin_check.py` fails the skin build if any Label or Image overlaps a button, a
  knob or a control cell (unless it is that cell's own text, 1.30: a label drawn under a button of
  the same control, or a control's dimmed copy). 1.21 also moved the column captions
  just above the panels (they covered the top 11 px of the first row) and made the segment captions
  part of their control. Run it by hand with
  `python plugins/Nebula/skin_check.py plugins/Nebula/skins/TUI.json plugins/Nebula/NebulaFX/skins/TUI.json`.
The live visualisers of the mock-up (output meter, evolution plotter, star / held-note lamps) are
not built. 1.12.0 tried the OUT meter (SDK Meter widget fed by read-only parameters Out L / Out R
written by process()): on the MPC Live III it stayed dark, because the MPC only re-reads parameter
values it changed itself or was notified about. Notifying it 15 times a second from the audio
thread was judged too risky (glitches, automation recording), so 1.12.1 removed the meter; the two
parameters stay reserved (ids are permanent).

## Parameters
| # | Name | Range | Default |
|---|------|-------|---------|
| 0 | Master | -40..+6 dB | -6 dB |
| 1 | Osc1 Wave | Sine / Triangle / Saw / Square | Saw |
| 2 | Amp Attack | 1 ms..20 s | 2.5 s |
| 3 | Amp Release | 10 ms..30 s | 6 s |
| 4 | Cutoff | 40 Hz..18 kHz | 2.2 kHz |
| 5 | Resonance | 0..90 % | 15 % |
| 6–11 | Osc1 Morph / Level / Oct / Semi / Fine / Pan | 0–100 %, 0–100 %, ±2, ±12 st, ±50 ct, ±100 % | 0, 75, 0, 0, 0, 0 |
| 12–18 | Osc2 Wave / Morph / Level / Oct / Semi / Fine / Pan | as Osc1 | Triangle, 40, 50, 0, +7, +4, 0 |
| 19–21 | Unison / Detune / Spread | 1–7, 0–50 ct, 0–100 % | 3, 12 ct, 70 % |
| 22 | Sub Level | 0–100 % | 20 % |
| 23–24 | Noise Level / Noise Tone | 0–100 %, 200 Hz–8 kHz | 6 %, 2.5 kHz |
| 25 | Air | 0–100 % (0..+8 dB shelf at 5 kHz) | 35 % |
| 26–27 | Drift / Wow | 0–100 % | 30 %, 12 % |
| 28–31 | Hold Mode / HOLD / RELEASE / Hold Fade | modes, on/off, press, 0.1–30 s | Drone, Off, -, 8 s |
| 32 | Low Cut | 20–200 Hz | 40 Hz |
| 33–34 | LFO Rate / LFO Depth (filter) | 0.01–2 Hz, 0–100 % (±1.5 oct) | 0.07 Hz, 25 % |
| 35 | Tape Drive | 0–100 % | 15 % |
| 36–37 | Ensemble / Ens Depth | 0–100 % | 35 %, 50 % |
| 38–43 | Dly Sync / Dly Div / Dly Time / Dly Feedbk / Dly Tone / Dly Mix | on/off, 1/64–2/1, 20 ms–2 s, 0–95 %, 0.5–12 kHz, 0–100 % | On, 1/4D, 450 ms, 40 %, 3.5 kHz, 18 % |
| 44–49 | Rev Size / Pre-Delay / Damping / Bloom / Shimmer / Rev Mix | 0–100 %, 0–250 ms, 0–100 % ×4 | 70, 40 ms, 40, 50, 15, 45 |
| 50 | Freeze | on/off (holds the reverb tail, 0.3 s crossfade) | Off |
| 51 | Voices | 2–8 (CPU limit) | 8 |
| 52–56 | Evo Speed / Evo Depth / Randomness / Stability / Movement | 0–100 % | 40, 30, 50, 75, 40 |
| 57 | Evo Freeze | on/off | Off |
| 58–59 | Orbit / Orbit Len | on/off, 4/8/12/16/24/32/48/64 bars | Off, 16 bars |
| 60–62 | CAPTURE / RECALL / RE-EVOLVE | press | - |
| 63 | Variation | 0–100 % | 50 % |
| 64 | Drone Voices | Off / 5th / Oct / 5th+Oct / Sus2 / Sus4 / Oct down / Minor / m7 / min9 / maj7 / add9 / Quartal | Off |
| 65–67 | Voicing / Chord Oct / Chord Level | Close/Open/Wide, −1..+1 oct, 0–100 % | Close, 0, 60 % |
| 68–69 | Root / Scale | C..B, Free/Minor/Dorian/Phrygian/Lydian/Min Pent | C, Free |
| 70 | Harm Drift | 0–100 % | 0 % |
| 71–72 | Tuning / Planet | Equal/Just/Cosmic, 12 planetary tones | Equal, Earth Yr |
| 73–74 | Drone / Space | 0–100 % (50 % = as programmed) | 50 %, 50 % |
| 75–76 | Dream / Memory | 0–100 % | 0 %, 0 % |
| 77–84 | LFO1–4 Shape / Rate (pairs) | Sine/Triangle/Saw/Square/S&H/Smooth, 0.002–5 Hz | Sine 0.1 Hz, Triangle 0.03 Hz, Smooth 0.008 Hz, Sine 0.25 Hz |
| 85–108 | Mod1–8 Src / Dest / Depth (triples) | Off, LFO 1–4, Grav 1–3, (1.37) Chaos, Walk, Follow, Vox LFO, (1.57) XY X, XY Y · Off, Pitch, Detune, Cutoff, Reso, Layer, Pan, Width, Rev Send, Dly Fdbk, Shimmer, (1.19) Grn Mix, Grn Size, Grn Dens, Grn Spry, Str Mix, Str Dcy, Str Brt, (1.36) Vowel, Fmt Mix, Reso Mix, Tex Mix, Tex Scan, Wtr Lvl, Pulse, Strum, (1.53) Horizon, (1.55) Cross FM, XFM Tone, Sub1 Lvl, Sub2 Lvl, Sub Div, Amp Sus, Atk Crv, Rel Crv, Flt Mode, F2 Mode, F2 Ofs, Flt FM, Shm Blnd, Shm Mode · ±100 % | Off, Off, 0 % |
| 109–110 | Gravity / Grav Period | 0–100 %, 5–300 s | 0 %, 40 s |
| 111 | FLYBY | press | - |
| 112–116 | Fly Speed / Fly Dist / Fly Dir / Fly Source / Fly Note | 0–100 %, 0–100 %, L>R/R>L/Altern/Random, Button/Note/Both, MIDI 0–127 | 40 %, 40 %, L>R, Button, C1 (36) |
| 117–120 | CONSTELL / Star Level / Star Density / Star Length | Off/On, 0–100 %, 0–100 %, 0.2–12 s | Off, 50 %, 35 %, 3.0 s |
| 121–124 | Star Sync / Star Div / Star Rate / Star Notes | Free/Sync, 1/64–2/1, 0.25–30 s, Scale/Chord | Sync, 1/2, 2.0 s, Scale |
| 125–128 | Star Range / Star Oct / Star Tone / Star Width | 1–4 oct, -2..+2 oct, 0–100 %, 0–100 % | 2 oct, 0 oct, 35 %, 60 % |
| 129–132 | Press Dest 1 / Press Amt 1 / Press Dest 2 / Press Amt 2 | matrix destinations, ±100 % | Cutoff, 0 %, Rev Send, 0 % |
| 133–136 | Wheel Dest 1 / Wheel Amt 1 / Wheel Dest 2 / Wheel Amt 2 | matrix destinations, ±100 % | Shimmer, 0 %, Width, 0 % |
| 137–138 | Press Glide / Press Curve | 10 ms–3 s, Soft/Linear/Hard | 120 ms, Linear |
| 139–140 | Rev Mode / Shim Intvl | Classic/Lush/Vast (Vast 1.66), +12/+7/+19/−12 st (Classic too since 1.32) | Classic, +12 st |
| 141 | Quality | Eco/Normal/High | Normal |
| 142–145 | Vowel / Vowel Move / Fmt Shift / Formant Mix | A–U (0–100 %), 0–100 %, ±12 st, 0–100 % | A, 0 %, 0 st, 0 % (off) |
| 146–148 | Reso Mix / Reso Decay / Reso Bright | 0–100 %, 0.2–12 s, 0–100 % | 0 % (off), 3.0 s, 50 % |
| 149–151 | MUTATE / Mutate Amt / Mutate Harm | press, 0–100 %, Off/On | -, 40 %, Off |
| 152–153 | Out L / Out R | reserved (former output meter, 1.12.0); not automatable, unused, text "-" | −60 dB |
| 154–161 | LFO1–4 Sync / Div (pairs) | Off/On, 1/16, 1/8T, 1/8, 1/8D, 1/4T, 1/4, 1/4D, 1/2T, 1/2, 1/2D, 1/1, 2/1, 4/1, 8/1, 16/1 | Off, 1/1 |
| 162–163 | Orbit Sync / Orbit Div | Off/On, 1/2/3/4/6/8/12/16 bars | Off, 4 bars |
| 164–165 | Morph Target / Morph | the 53 program names, 0–100 % | Init Nebula, 0 % (off) |
| 166–169 | Grain Mix / Grain Size / Grain Dens / Grain Pitch | 0–100 %, 20–500 ms, 1–40 /s, 0 / +12 / +7 / −12 st / Random | 0 % (off), 120 ms, 12 /s, 0 st |
| 170–173 | Grain Spray / Grain Spread / Reverse / Grain Freeze | 0–100 %, 0–100 %, 0–100 %, Off/On | 20 %, 60 %, 0 %, Off |
| 174 | Freeze Mode | Classic / Spectral | Classic |
| 175–177 | Str Mix / Str Decay / Str Bright | 0–100 %, 1–30 s, 0–100 % | 0 % (off), 8.0 s, 50 % |
| 178–180 | Str Spread / Str Range / Str Detune | 0–100 %, 1 / 2 / 3 Oct, 0–100 % (±12 ct) | 70 %, 2 Oct, 15 % |
| 181–184 | Tex Mix / Texture / Tex Pitch / Tex Scan | 0–100 %, slot 1–8 (file names), Key −12 / Key / Key +12 / Fixed, 0–100 % | 0 % (off), slot 1, Key, 20 % |
| 185–188 | Tex Pos / Tex Grain / Tex Tone / Tex Width | 0–100 %, 20–2000 ms, 0–100 % (50 = flat), 0–100 % | 0 %, 300 ms, 50 %, 60 % |
| 189–192 | WATER / Water Level / Water Scene / Water Depth | Off/On, 0–100 %, Drops / Rain / Cave / Bubbles / Ice, 0–100 % | Off, 70 %, Drops, 0 % |
| 193–196 | Drop Source / Drop Density / Drop Notes / Scene Amt | Synth / Real (1.52: ignored, on no page), 0–100 %, Free / Scale / Chord, 0–100 % | Real, 35 %, Scale, 50 % |
| 197–200 | Bed / Bed Level / Waves / Wave Period | Off / Hiss / Water, 0–100 %, 0–100 %, 4–16 s | Hiss, 40 %, 0 %, 9.0 s |
| 201–204 | Abyss / Sonar / Submerge / Water Width | 0–100 % each | 0 %, 0 %, 0 %, 70 % |
| 205–206 | MUT BACK / MUT FWD | press (every press acts) | - |
| 207–210 | Lock Osc / Lock Filter / Lock FX / Lock Mod | Off/On each | Off |
| 211–212 | Mono Bass / Mono Freq | Off/On, 40–400 Hz | Off, 120 Hz |
| 213–216 | Pulse / Pulse Div / Pulse Shape / Pulse Width | 0–100 %, 1/64…2/1, Sine / Gate / Pluck / Pump, 5–95 % | 0 %, 1/8, Sine, 50 % |
| 217–220 | Strum / Strum Mode / Strum Div / Strum Ring | 0–100 %, Up / Down / Up/Down / Random, 1/64…2/1, 10–800 % | 0 %, Up, 1/4, 200 % |
| 221–223 | Flt Mode / Flt2 Mode / Flt2 Offset | LP / BP / HP / Notch / Comb, Off / LP / BP / HP / Notch, −4…+4 oct | LP, Off, +1.0 oct |
| 224–226 | Flt2 Reso / Flt Route / Flt FM | 0–100 %, Series / Parallel, 0–100 % | 0 %, Series, 0 % |
| 227–228 | Shim Blend / Shim Mode | 0–100 %, Normal / Reverse / Swell / Both | 0 %, Normal |
| 229–232 | Sub1 Div / Sub1 Level / Sub2 Div / Sub2 Level | 1/2…1/16, 0–100 %, 1/2…1/16, 0–100 % | 1/3, 0 %, 1/4, 0 % |
| 233–234 | Pulse Poly / Strum Poly | 1:1, 3:2, 4:3, 5:4, 5:3, 7:4, 2:3, 3:4, 4:5 | 1:1, 1:1 |
| 235–237 | Cross FM / XFM Mode / XFM Tone | 0–100 %, Pairs / Chain / Self, 0–100 % | 0 %, Pairs, 60 % |
| 238–241 | Amp Decay / Amp Sustain / Atk Curve / Rel Curve | 10 ms–30 s, 0–100 % (0 = One-shot), −100…+100 % (Punchy … Natural … Linear … Swell), −100…+100 % (Fast … Natural … Straight) | 2 s, 100 %, 0 (Natural), 0 (Natural) |
| 242 | Water Sync | Off / 1/4 / 1/8 / 1/16 / 1/8T | Off |
| 243–248 | Chaos Rate / Walk Rate / Follow Time / Follow Gain / VLFO Rate / VLFO Shape | 0.01–5, 0.01–5 Hz, 10 ms–3 s, 0–100 %, 0.02–10 Hz, Sine / Triangle | 0.2, 0.2 Hz, 300 ms, 50 %, 0.8 Hz, Sine |
| 249–252 | Macro 1–4 | 0–100 % | 0 % |
| 253–276 | Mac1–4 Dest A / Amt A / Dest B / Amt B / Dest C / Amt C | the 41 mod destinations (1.53: + Horizon; 1.55: + Cross FM … Shm Mode), ±100 % | Off, 0 % |
| 277–279 | Chord Prog / Prog Bars / Prog Glide | Off, I-IV, I-V, I-vi-IV-V, I-IV-vi-V, i-VI-III-VII, ii-V-I, Circle, Drift · 1 / 2 / 4 / 8 bars · 10 ms–8 s | Off, 2 bars, 1.5 s |
| 280–286 | Loop / LOOP REC / Loop Bars / Loop Speed / Loop Rev / Loop Level / Loop Grain | Off/On, press, 1–16 bars, 25–200 %, Off/On, 0–100 %, 0–100 % | Off, -, 4 bars, 100 %, Off, 70 %, 0 % |
| 287–288 | Binaural / 3D Depth | Off/On, 0–100 % | Off, 70 % |
| 289 | Prog Mode | Parallel / Diatonic | Parallel |
| 290 | CPU Guard | Off / 60 % / 40 % / 25 % | Off |
| 291–294 | Horizon / COLLAPSE / Redshift / Fall Time | 0–100 %, press, −12..0 st, 5–60 s | 0 %, -, −12 st, 20 s |
| 295–296 | XY X / XY Y (1.57, the XY pad; mod sources) | 0–100 % | 0 %, 0 % |
| 297 | Sparks (1.59, how many Hawking sparks) | 0–100 % | 50 % |
| 298–300 | Scene / STORE / Scene Glide (1.60) | None, 1–8 · Off/On · 0 (Jump)–60 s | None, Off, 4 s |
| 301–310 | JOURNEY / Jrny Loop / Leg1–4 Time / Leg1–4 Curve | Off/On · Once/Loop · 1–20 min · Linear, Smooth, Slow In, Slow Out, Hold | Off, Loop, 5 min, Smooth |
| 311 | Quantize | Off / 1 / 2 / 4 / 8 Bars | Off |
| 312–317 | Mute Water / Stars / Grain / Strings / Texture / Mute Fade | Off/On · 0.1–10 s | Off, 2 s |
| 318–321 | Swell In / FADE OUT / Fade Time / Safety | 0 (Off)–60 s · Off/On · 5–120 s · Off/On | Off, Off, 30 s, Off |
| 322–331 | Seamless / Set List / Fav 1–8 | 0 (Off)–30 s · None, 1–8 · the factory programs | Off, None, the set in *Live performance* |
| 332–333 | Pad Notes / CC Map | Off, C-2 (0) … C2 (48) · Off, MPK 70-77, CC 20-27, CC 102-109 | Off, Off |
| 334–341 | Step Gate / Step Div / Steps / Step Shape / Swing / Step Chance / Human / Seq Glide (1.61) | 0–100 % · note values · 1–16 · Soft, Hard · 50–75 % · 0–100 % · 0–100 % · 0–100 % | Off, 1/16, 16, Soft, Straight, Always, Off, 20 % |
| 342–345 | Euc Stars / Euc Drops / Euc Sparks / Euc Rotate | Off, 1–16 hits · 0–15 | Off, None |
| 346–348 | Duck / Duck Div / Duck Shape | 0–100 % · 1/2, 1/4, 1/8, 1/16 · Soft, Pump, Breath | Off, 1/4, Soft |
| 349–352 | Arp Pattern / Ratchet / Arp Chance / Accent | As Mode, Converge, Diverge, Thumb, Pinky, Skip · 0–100 % · 0–100 % · 0–100 % | As Mode, Off, Always, Off |
| 353–368 | Step 1 … Step 16 | 0 (Rest)–100 % | the groove in *Rhythm* |
| 369–372 | COSMOS / Cosmos Level / Cosmos Key / Cosmos Width (1.62) | Off/On · 0–100 % · 0 (Free)–100 % · 0 (Mono)–100 % | Off, 70 %, 80 %, 70 % |
| 373–376 | Whistlers / Whistle Fall / Mag Chorus / Chorus Rise | 0–100 % · 0.5–6 s · 0–100 % · 0–100 % | 40 %, 2 s, 30 %, 50 % |
| 377–380 | Pulsar / Pulsar Rate / Euc Pulsar / Pulsar Tone | 0–100 % · 0.25 Hz, 0.5 Hz, CP 1919, 1 Hz, 2 Hz, 4 Hz, Vela, Crab · Off, 1–16 hits · 0–100 % | Off, CP 1919, Off, 50 % |
| 381–383 | Cosmic Hiss / Radio Static / Cosmos Tone | 0–100 % · 0–100 % · 0–100 % (Flat at 50) | 25 %, Off, Flat |
| 384 | Mute Cosmos (live: never in a program or scene) | Off/On | Off |
| 397 | Sub Shape (1.65) | Sine / Parabola | Sine |
| 398–401 | Flt Env Amt / Flt Env Atk / Flt Env Fall / Flt Env Sus | −5…+5 oct · 1 ms–20 s · 10 ms–20 s · 0–100 % | Off (0), 300 ms, 1.5 s, 60 % |
| 402–404 | Env Bite / Vel Bright / Key Track | 0–100 % · 0–100 % · 0–100 % | Off, Off, Off |
| 405 | VLFO Delay | 0 (Off)–2 s | Off |
| 406–408 | Dly Mode / Dly Sat / Ens Mode (1.66) | Stereo/Ping-Pong · 0 (Off)–100 % · Normal/Vintage | Stereo, Off, Normal |
| 409–412 | CITY / City Level / City Scene / City Tone (1.67) | Off/On · 0 (Off)–100 % · Traffic … Rooftop · 0–100 % (Flat at 50) | Off, 70 %, Traffic, Flat |
| 413–416 | Event Rate / Event Mix / Distance / City Width | 0 (Off)–100 % · Metal … Alarm · Close … Far · 0 (Mono)–100 % | 30 %, Mixed, 40 %, 70 % |
| 417 | Mute City (live: never in a program or scene) | Off/On | Off |

Delay, Constellation, LFO and Orbit sync follow the MPC tempo (120 BPM when the host reports none).
Every factory program sets the 1.13 Sync parameters Off (a program change turns them off).

## Programs
Factory programs are built in (the MPC preset list); your own presets are saved with the MPC's
preset Save (they live in the MPC's `Plugin Presets` folder, separate from the factory list).
Every saved preset / project stores Nebula's state with a data-schema version (currently 38);
older ones load with the newer features neutral. (Schema 40 since 1.53; 45 since 1.62.)

**1.48: the list goes by sound family.** **Start Here** first, then the core families (NEB, the moods DRM / COS /
MEL / FRZ / ABY, MOV movement, EXP expression: Start Here is their Init), then one family per module, each opened
by its **Init** (Start Here with only that module switched on at plain settings). Every program sounds as in 1.47;
only the order and five names changed (Init Nebula → Start Here, Soft Glow / Faded Memory / Shimmer Halo → NEB …,
PLY Three Over Two / Five Four Harp → PLS …). Projects and presets saved by 1.47 or older come back with the same
program and the same Morph Target (the old numbers are mapped; the 1.47 list is in `tests/progmap.h`). MPC
automation of Morph Target recorded in a sequence is not mapped (it stores the old number).

**TOUR (1.63, programs 162–167).** Six guided tours, each with one part of the instrument already on, the page to
open in its name; standard macros, XY X on the program's own module, levels −19.8 LUFS like every family:
**TOUR Gate and Duck** (RHYTHM / STEPS: the 16-step gate with swing and Duck on 1/4; play with the MPC running),
**TOUR Euclid Sky** (Euc Stars 5 and Euc Drops 3 of 16, rotated 2), **TOUR Cosmos Radio** (every Cosmos layer,
pulsar on 7 of 16), **TOUR Arp Steps** (Strum 70 %, Converge, Ratchet 30 %, Accent 50 %), **TOUR Black Hole**
(Horizon 45 %, Macro 1 / XY X → Horizon, Euc Sparks 5), **TOUR Step Cloud** (a grain cloud, Steps → Cutoff in
slot 1, Seq Glide 40 %).

**Macros in every program (1.48).** Each program sets Macro 1–4 (routes A and B) and starts them at 0, its own
sound: **1** Bright (Cutoff +50 %, Reso +20 %; Dark = Cutoff −50 % when the program's Cutoff is above 4 kHz),
**2** Shine (Shimmer +60 %, Rev Send +25 %), **3** Layer (towards Osc 2 +40 %, Detune +30 %, when Osc 2 adds its own
colour) or Wide (Width +60 %, Detune +40 %), **4** the program's own module: Water (Wtr Lvl +100 %), Texture (Tex
Scan +60 %, Tex Mix +30 %), Grain (Grain Dens +50 %, Spray +40 %), Strings (Str Bright +50 %, Decay +40 %), Pulse
(+40 %), Strum (+40 %), Vowel (±35 %, towards the far end of the vowels) or Ring (Reso Mix +40 %), else Echo (Dly Fb +60 %, Rev Send +20 %) or Reverb.
Only modules the program already runs are routed (a route opens its module, which would cost CPU at Macro 0).
The MAC programs keep their own designed macros.

| # | Name | Character |
|---|------|-----------|
| 0 | Start Here | The classic Nebula pad (Init Nebula until 1.47): the Init of the core families |
| 1–3 | NEB Soft Glow, NEB Faded Memory, NEB Shimmer Halo | The first Nebula sounds: soft glow, worn tape memory, bright shimmer halo |
| 4–9 | DRM Orbit Pad, Glass Nebula, Stardust Pluck, Velvet Sky, Lullaby Arp, Pulse Clouds | Dream: Orbit-locked pad, glassy maj7 in D Lydian, fast-attack sparkle, Lush velvet pad, a lullaby strum, pulsing clouds |
| 10–15 | COS Deep Space Drone, Event Horizon, Cosmic Choir, Lush Horizon, Pulsar, Quasar Arp | Cosmic: planetary tuning, deep sub, wide choir, Jupiter-tuned Lush horizon, a pulsar gate, a quasar strum |
| 16–21 | MEL Lost Signal, Faded Postcard, Old Observatory, Rainy Window, Broken Radio, Strummed Letter | Melancholy: A minor, worn tape, E Dorian m7, Saturn-tuned D Phrygian min9, rain on the window, a broken radio, a strummed letter |
| 22–27 | FRZ Frozen Moon, Ice Cathedral, Still Aurora, Glacier Hymn, Crystal Arp, Frozen Pulse | Frozen: very slow evolution, huge bright reverb, Stability 95–100 %; a crystal strum and a frozen pulse |
| 28–33 | ABY Solar Wind, Dark Matter, Abyssal Tide, Sunken Choir, Sonar Pulse, Deep Strum | Abyss: dark sub and noise, inharmonic tides, a sunken choir, a sonar pulse, a deep strum |
| 34–46 | MOV Gravity Well, Comet Trail, Tidal Pulse, Drifting Moons, Breathing Cloud, Tidal Strings, Vowel Tide, Strange Attractor, Wandering Choir, Breathing Space, Voice Swarm, Binaural Orbit, Headphone Flyby | Movement: Gravity, Flyby, LFOs on the grains, strings and vowels, the Chaos / Walk / Follow / Vox LFO sources, and the binaural space (headphones) |
| 47–51 | EXP Breath Pad, Swell Choir, Wind Organ, Pressure Glow, Cloud Breath | Express: play them with pad pressure and the mod wheel |
| 52–56 | SHM Init, Fifth Heaven, Reverse Cathedral, Swell Choir, Undertow | Shimmer voices (1.32): a fifth blended in, Classic intervals, Reverse / Swell shimmer |
| 57–61 | COL Init, Cosmic Choir, Glass Resonance, Vowel Dusk, Singing Bowls | Colour (1.10): singing vowels and tuned resonators |
| 62–67 | GRN Init, Stardust Cloud, Octave Halo, Reverse Tides, Glitter Rain, Pulse Grain | Grain (1.15): clouds made from the drone's own grains |
| 68–71 | SYM Init, Taraf Dawn, Glass Harp, Dusk Strings | Sympathetic strings (1.18) ringing along with the drone |
| 72–77 | TEX Init, Choir Veil, Organ Memory, Bell Garden, Choir Steps, Scan Drift | Texture (1.20): the WAV textures played on every voice |
| 78–85 | WTR Init, Raindrops, Shoreline, Rain Garden, Cave Drips, Abyssal, Ice Lake, Sync Drops | Water (1.22): drops, waves, a cave, ice and the abyss, tuned to the key; Sync Drops on the tempo |
| 86–90 | STR Init, Constellation, Distant Lights, Night Bells, Lush Starfield | Stars: the Constellation voice playing sparse bells in the key |
| 91–99 | ARP Init, Harp of Saturn, Slow Strum, Music Box, Random Stars, Glass Steps, Dark Pluck, Rain Arp, Strings Harp | Strum (1.27): slow arpeggios of the chord over the drone |
| 100–110 | PLS Init, Heartbeat Nebula, Tape Gate, Pluck Sequence, Pump Horizon, Slow Breath, Ice Stutter, Dub Chord, Breathing Gate, Three Over Two, Five Four Harp | Pulse (1.26): tempo-synced gates and tremolos; Three Over Two and Five Four Harp (PLY until 1.47) play Pulse / Strum polyrhythms |
| 111–116 | SUB Init, Deep Floor, Club Drone, Vinyl Night, Pressure Wave, Earth Choir | Mono Bass (1.25): low drones that stay mono below 90–200 Hz |
| 117–119 | SBH Init, Undertone Choir, Rhythm Divider | Subharmonics (1.33): undertones of each oscillator |
| 120–124 | FLT Init, Comb Cathedral, Vowel Twins, Notch Drift, FM Growl | Multimode filter (1.31): band-pass, comb, notch, filter FM |
| 125–129 | XFM Init, Lyra Storm, Chain Drone, Self Bells, Iron Choir | Cross FM (1.34): the voices modulate each other |
| 130–134 | ENV Init, Swell Choir, Bowed Glass, Pluck Harp, Breath Fade | Amp envelope (1.35): decays, swells, a true pluck |
| 135–137 | MAC Init, Dawn Ritual, Storm Front | Macros (1.38) with their own designed routes (see Macros) |
| 138–144 | PRG Init, Pop Drone, Minor Saga, Circle Bells, Diatonic Keys, Diatonic Minor, Diatonic Circle | Chord progressions (1.39, 1.42): play one chord, Nebula walks the progression |
| 145–147 | LOOP Init, Half Cloud, Reverse Tide | Looper (1.40): press LOOP REC or turn Loop on |
| 148–155 | BHL Init, Slow Fall, Accretion Disk, Hawking Sparks, White Hole, Spaghetti, Event Horizon, Singularity | Black Hole (1.54): each plays at its own Horizon; Macro 1 moves Horizon, COLLAPSE falls in (see below) |
| 156–161 | CSM Init, Whistler Night, Dawn Chorus, Pulsar Clock, Deep Field, Shortwave Ghosts | Cosmos (1.62): the space-radio stage over each drone (see below) |

**Loudness (1.51).** Every factory program plays at −19.8 LUFS ±1 LU (integrated, ITU-R BS.1770, a 3-note chord
held 30 s with the transport running; measured by `tests/loudtest.cpp`, table in
[tests/loudness-1.51.md](tests/loudness-1.51.md)), so switching programs no longer jumps in level.
1.51 moved only the Master of the 45 programs that were outside ±1 LU (most of the 1.0–1.10 programs, which
played at the default −6 dB and were 3–7 LU louder, the WTR programs and a few quiet ones); the rest of their
sound is bit for bit as before. No program clips into the output limiter (highest true peak before the limiter
−2.1 dBFS). Your projects keep the Master they were saved with. Lush programs cost about 1.1× their Classic equivalent; in Eco they run the Classic
reverb (see Quality).

**BHL, the Black Hole family (1.54).** Eight programs that play the Black Hole (see Black Hole), each at its own
Horizon, matched to −19.8 LUFS there. They **rest in tune**: either Redshift 0 (the hole only darkens and slows
the sound, no pitch fall) or a Horizon / Redshift pair whose fall is a whole interval (Redshift −12 st ×
smoothstep(Horizon): 44.42 % = a fourth down, 55.57 % = a fifth down, 100 % = an octave down), so a chord you play
fits the key; moving Horizon (Macro 1, COLLAPSE, a route) glides the pitch between them. **Macro 1 is always
Horizon**; the other three are designed per program.

| Program | Horizon / Redshift / Fall Time | Sound | Macros 1–4 |
|---|---|---|---|
| BHL Init | 50 % / 0 / 20 s | Start Here near the hole: darker, slower, the accretion disk starting, a few sparks | Horizon +50 (to the event horizon) · Bright · Wide · Reverb (Rev Send, Shimmer) |
| BHL Slow Fall | 55.57 % / −12 / 60 s | Dark D minor pad a fifth down; COLLAPSE sinks it to the octave over a minute | Horizon +44 (octave down, frozen) · Bright · Spread (Detune, Width) · Echo |
| BHL Accretion Disk | 60 % / 0 / 25 s | Grain-dusted A Dorian choir, the noise disk orbiting your head (headphones) | Horizon +40 · Grain (Dens, Spray) · Wide · Shine |
| BHL Hawking Sparks | 75 % / 0 / 15 s | Glassy E Lydian drone in the dark with bright sparks flying out (Sparks 100 %, the only one) | Horizon +25 (freeze, more sparks) · Shine · Echo · Dark |
| BHL White Hole | 0 % / −12 / 8 s | Bright G Lydian shimmer choir outside the hole: COLLAPSE falls an octave in 8 s, press again to bounce out | Horizon +100 (fall in) · Shine · Wide · Dark |
| BHL Spaghetti | 44.42 % / −12 / 20 s | Wide detuned saw stack a fourth down; the unison stretches apart towards the horizon | Horizon +56 (octave down) · Stretch (Detune, Width) · Bright · Reverb |
| BHL Event Horizon | 86 % / 0 / 30 s | Deep F Phrygian subharmonic drone hovering just outside the horizon | Horizon +14 (over the edge: frozen) · Bright · Spread · Reverb (Rev Send, Echo) |
| BHL Singularity | 100 % / −12 / 40 s | Inside: an octave down, time stopped, the reverb frozen, sympathetic strings ringing | Horizon −100 (pulls you out: back to pitch, +6 dB) · Strings (Mix, Bright) · Wide · Bright |

**CSM, the Cosmos family (1.62).** Six programs (156–161, after BHL; every older number unchanged) that play the
Cosmos stage (see Cosmos) over their own drone, levelled like the others (−19.8 LUFS). Macro 1 opens the space
(Rev Send, Width) in every one.

| Program | Cosmos | Sound | Macros 1 · 2 · 3 · 4 |
|---|---|---|---|
| CSM Init | the defaults | Start Here with the Cosmos stage on (whistlers, chorus, hiss) | Space · Bright · Layer · Shine |
| CSM Whistler Night | Whistlers 65 %, Fall 3 s, Hiss 30 %, Key 90 % | Dark D Phrygian pad; whistlers fall onto its notes | Space · Bright · Spread · Shine / Echo |
| CSM Dawn Chorus | Chorus 70 % (Rise 65 %), Whistlers 20 %, Key 100 % | Bright G Lydian shimmer with rising chirps in slow storms | Space · Shine · Dark · Echo |
| CSM Pulsar Clock | Pulsar 70 % on Euc Pulsar 5 of 16, Tone 35 % | Deep A minor drone keeping time with a pulsar (the MPC tempo) | Space · Bright · Echo · Shine |
| CSM Deep Field | Hiss 70 % at Key 100 %, Width 100 %, a few whistlers and chirps | Wide still E chord in the tuned background hiss of the sky | Space · Bright / Shine · Layer · Shine / Echo |
| CSM Shortwave Ghosts | Static 60 %, Whistlers 30 %, Tone 35 % | Worn tape choir between stations: static, a heterodyne whistle | Space · Bright · Spread · Echo |

Program change keeps HOLD and the drone and glides to the new sound. Stardust Pluck is a fast
attack on the sustained engine (kept as in 1.34); since 1.35 the amp envelope has Decay / Sustain
(ENV Pluck Harp is a true pluck).

## Safety
Every parameter is smoothed or glides (oscillator shapes, pitch offsets, unison changes,
reverb size (line lengths ramp sample by sample since 1.4.0), delay time). Delay feedback is capped at 95 %, shimmer feedback at 45 % and both
loops have soft ceilings; Freeze mutes the reverb input while the loop is held. The master has
a DC blocker, a peak limiter (-1.5 dBFS) and a soft clip. With every parameter at maximum and 8
notes held the output stays below 0 dBFS and does not grow.

## CPU
**1.53 Black Hole** (`tests/bhtest.cpp cpu`: Start Here, 3-note chord, 10 s at block 128 after 1 s, best of 5,
desktop i7-1355U, % of real time on one core): Horizon 0 **0.85 %** (nothing of it runs: the 1.52 path), Horizon 50 %
**0.94 %** (×1.10: the bus low-pass, the accretion disk, retuning), Horizon 100 % **1.08 %** (×1.27: + the Spectral
Freeze of the event horizon, its FFT resynthesis, and the Hawking sparks); inside a COLLAPSE the same ×1.27.
The control part (time dilation, redshift, spaghettification) runs once per 32 samples and costs nothing
measurable; the strings, when on, retune every 128 samples while the redshift moves. Expect the same ratios
on the MPC (+10 % at mid Horizon, about +25-30 % of a program at the horizon).

**1.49 performance (roadmap phase 3): less CPU, every program and Quality mode bit for bit as 1.48.**
`tests/bench.cpp`, `BENCH_PROGS=all` (all 148 programs + the worst case, 3-note chord, 8 s at block 128 after
1 s, best of 3, 1.48 and 1.49 timed interleaved), pinned to a performance core (CPU 2) and an efficiency core
(CPU 6: narrower, closer to the Live III's ARM cores) of the desktop's i7-1355U; % of real time on one core:

| Case | P core 1.48 | P core 1.49 | E core 1.48 | E core 1.49 | change |
|---|---|---|---|---|---|
| Mean of the 148 programs, Eco | 1.02 % | 1.01 % | 1.68 % | 1.67 % | −1 % |
| Mean of the 148 programs, Normal | 1.09 % | 1.08 % | 1.79 % | 1.78 % | −1 % |
| Mean of the 148 programs, High | 1.29 % | 1.17 % | 2.15 % | 1.94 % | −10 % |
| FLT programs (5), Normal | 1.18 % | 1.06 % | 1.74 % | 1.55 % | −10 / −11 % |
| FLT programs (5), High | 1.38 % | 1.15 % | 2.05 % | 1.69 % | −17 % |
| SHM programs (5), High | 1.27 % | 1.14 % | 2.28 % | 2.05 % | −10 % |
| Start Here, Normal | 0.84 % | 0.85 % | 1.53 % | 1.54 % | = |
| Start Here, High | 1.05 % | 0.94 % | 1.92 % | 1.72 % | −10 % |
| Worst case, Normal | 2.73 % | 2.76 % | 4.09 % | 4.08 % | = |
| Worst case, High | 2.94 % | 2.84 % | 4.41 % | 4.25 % | −3 / −4 % |

Best single cases: FLT FM Growl High ×0.79, FLT Init High ×0.80; with 8 voices × Unison 7 the FLT Init program
costs ×0.83 (`tests/perftest.cpp`). Programs that use none of the changed paths measure ×0.98–1.02 (timing noise;
every output is the same bit for bit). What changed: the multimode filter runs all
voices side by side (NEON on arm64, as the low-pass already did), High runs the oversampled tape 128 samples at a
time (High's extra cost over Normal halves: Start Here +0.21 → +0.10 % on the P core), the shimmer's two-head
shifters and Lush heads skip clamps they never need (3–6 % of the reverb with Blend / Reverse,
`tests/shimbench.cpp`). Not measured on the MPC yet: the in-order Cortex-A55-class cores of the Live III should
gain at least as much (the side-by-side code exists for them). The **CPU Guard** (Quality and CPU, above) is the
safety net on top.

Host-sim on a desktop CPU: about 1.1–1.5 % of a 128-frame block with a 4-note chord at the
default settings (unison 3); the evolution engine runs every 32 samples and costs well under
0.1 %. A 4-note chord with min9 Drone Voices (16 extra tones) and Harm Drift: about 2.5 % (vs 1.6 % with Drone Voices Off, same run). The reverb is about a third of that, the voices most of the rest.
On the MPC Live III this should be a few percent of a core per instance. On older MPCs
(Cortex-A17) expect roughly 15–25× the desktop figure: lower Voices and Unison there.
Not yet measured on hardware. Phase 4 measurements (desktop, same run, this machine ~3× slower
than the figures above): Init 4.4 %, the heaviest factory program 6.7 % (MEL Faded Postcard);
Dream + Memory at 100 % with a min9 chord 1.7× Init. The mood macros themselves cost nothing
measurable; the Memory dust layer is a few multiplies per sample while notes sound.
Phase 5: the mod matrix, Gravity and Flyby run every 32 samples and cost almost nothing (all 8
slots + Gravity + Flyby measure ~1.0× Init in the same run; the heaviest program with the full
matrix 1.4× Init).
Phase 6: Constellation costs about 7 % on top of a program (STR Constellation 1.78 % → 1.91 % of
real time on this desktop with 4 stars ringing all the time); with CONSTELL off nothing runs per
sample.
1.22: Water costs little: the six WTR programs run at 0.9–1.3 % of real time on the desktop
(`tests/watertest.cpp`, 3-note chord, 24 s), about the same as the TEX programs; with WATER off
nothing runs per sample. The heaviest layers are the Rain patter (up to ~30 short sines) and
two waves overlapping (four filters + foam). 1.50.2: up to three waves overlap, the foam has four
2-pole filters and the fizz a few short sines: WTR Shoreline 1.02 → 1.08 % on the desktop.
1.22.2: less CPU, same sound (see the 1.22.2 note below): about 5 % less (each program 2–9 %) on
the desktop (mean of the 59 programs, Normal: 1.02 → 0.97 %; worst case Normal 2.62 → 2.48 %),
more expected on the in-order Cortex-A55 of the Live III (not yet measured on hardware). Colour,
Grain and Strings switched off cost exactly what they cost before they were ever on (measured:
ratio 1.00), and a dying tail (reverb, Lush, Classic / Spectral Freeze released, resonators,
strings, grain, delay feedback) keeps the CPU flat until it is silent (`tests/offtest.cpp`).
1.8: Rev Mode Lush costs 1.11–1.12× Classic on the heaviest factory program (8 s render, best
of 3); Classic runs exactly the 1.7 code.

1.9 profile (`tests/qualtest.cpp`: 3-note chord, 8 s render after 1 s settling, best of 3,
desktop timing; Cortex-A17 estimate = 15–25× the desktop figure, see SDK notes):

| Case | Normal | Eco | High |
|---|---|---|---|
| Init Nebula | 1.15 % → A17 17–29 % | 1.15 % → 17–29 % | 1.37 % → 21–34 % |
| Heaviest program (21 MOV Tidal Pulse) | 1.92 % → 29–48 % | 1.79 % → 27–45 % | 2.12 % → 32–53 % |
| Worst case (8 notes × unison 7, min9 chord voices, Lush, 8 mod slots, Gravity, Flyby, CONSTELL max density) | 5.28 % → 79–132 % | 3.35 % → 50–84 % | 5.59 % → 84–140 % |

Percentages are of one core per instance (% of real time). The worst case does not fit one A17
core in Normal or High: on older MPCs use Eco and fewer Voices for heavy patches. **Goal: two
instances of the heaviest factory program in Normal on an MPC Live III** (its cores are much
faster than the A17; to be confirmed on hardware).

1.10 Colour (`tests/coltest.cpp`, same method): formant + resonator both at 100 % add about
+0.15 % of a desktop core in Normal (Init 1.20 → 1.35 %, A17 ≈ +2–4 %), +0.09 % in Eco (2
formants, 4 resonators), +0.18 % on the heaviest program (1.98 → 2.17 %). With both mixes at 0
nothing runs per sample.

1.11: MUTATE costs nothing on the audio thread (it only writes parameters, once per press);
a mutated sound costs what its settings cost (it never raises Unison, Voices or Quality and
adds at most 3 mod routes, so typically within ±0.3 % desktop of the sound it came from). The
1.11 programs measure 1.3–2.2 % desktop in Normal (A17 ≈ 20–56 %; the heaviest, EXP Pressure
Glow and DRM Velvet Sky, about the level of program 21).

1.12.2: same sound, less CPU. Every Quality mode renders bit-identical output to 1.12.1 (all 40
programs and the worst case, Eco / Normal / High, blocks 128 / 37 / 512, also checked in a build
with fused multiply-add as on the ARM64 MPCs; `tests/regressq.cpp`). What changed: each voice
renders its oscillators chunk by chunk (phases of four oscillators advanced side by side, then
branch-free shape loops the compiler vectorises for NEON, the rare PolyBLEP samples next to a
step patched with the original formula), the voice filter coefficients are computed once per
control tick for all voices, coefficients and envelope rates are recomputed only when their
input changes, and the reverb input diffusers and the High-mode oversampling filters run left
and right side by side. `tests/bench.cpp`, desktop, best of 5, 1.12.1 → 1.12.2 (Live III
estimate = ×15–25):

| Case | Normal | Eco | High |
|---|---|---|---|
| Init Nebula | 1.07 → 0.87 % (Live III 13–22 %) | 1.07 → 0.87 % | 1.29 → 1.04 % |
| Program 21 MOV Tidal Pulse | 1.79 → 1.08 % (16–27 %) | 1.66 → 1.04 % | 2.01 → 1.25 % |
| Program 39 (heaviest in 1.12.1) | 2.06 → 1.32 % (20–33 %) | 1.54 → 1.00 % | 2.27 → 1.53 % |
| Program 25 COL (heaviest now: Colour stage) | 2.02 → 1.54 % (23–39 %) | 1.51 → 1.17 % | 2.28 → 1.71 % |
| Worst case (README above) | 5.12 → 2.80 % (42–70 %) | 3.21 → 2.07 % (31–52 %) | 5.42 → 3.00 % (45–75 %) |

The worst case drops by 45 %, a heavy program by 35–40 %, Init by about 20 % (there the fixed
cost of the FX bus dominates). Most of the work removed is serial dependency chains, which
cost the in-order Cortex-A55 more than a desktop core, so the gain on the MPC should be at
least as large: to be confirmed on the Live III.

1.12.3: lighter skin, same look and layout. The touch-screen images went from about 20 MB to
6.9 MB: knob and fader strips have 65 frames instead of 101 (frame 32 is still the exact centre
of the bipolar knobs) and are stored near-lossless, page backgrounds are JPEG, small images
are lossless PNG. Sound and parameters are unchanged.

1.12.4: source code split into several files (see Build), no change at all: same sound in every
program and Quality mode, same parameters, projects and presets.

1.13.0: tempo sync. LFO1–4 Sync / Div (LFO page) and Orbit Sync / Div (new ORBIT page, key 5).
All Sync Off (default, every factory program, projects saved before 1.13) = exactly the 1.12.4
sound. With a synced LFO the result is the same for any block size to within −100 dB (the song
position is sampled per block), not bit for bit.

1.13.1: fix found by the endurance test (Phase 18): saving the project (or a preset) right
after loading one, before the next audio block, saved the previous evolution / capture / HOLD
notes instead of the loaded ones (an MPC that does not process an idle track could hit this).
The loaded state is now saved back unchanged until the audio thread applies it, as Nebula FX
already did. No change to the sound: every program and Quality mode bit-identical to 1.13.0.

1.13.2: second endurance-test fix: a jump of Dly Mix, Ensemble or Rev Mix (fast knob turn,
program change, automation) stepped the mix at a block boundary (a small click); a jump larger
than 5 % now ramps over 128 samples (3 ms). Slower moves are applied as before, so every
factory program and Quality mode is still bit-identical to 1.13.0 / 1.13.1.

1.13.3: audio polish. The same jump ramp now covers Air (> 0.4 dB), Low Cut (> 1/6 octave),
Tape Drive (> 5 %) and Ens Depth (> 5 %): a fast knob turn or a program change glides over
128 samples instead of stepping (Air and Tape Drive jumps clicked faintly before). Slower moves
are applied as before: every factory program and Quality mode bit-identical to 1.13.2.
Known, by design: a Space macro jump still moves the reverb mix in per-block steps of up to 5 %
while the macro glides (~60 ms). Freeze note: a frozen tail is held losslessly, but its level
can swell and dip slowly by a dB or two (a beat between the frozen reverb's resonances, most
audible on ABY Sunken Choir with its −12 shimmer), and a very hot loop is trimmed by the
feedback safety limiter in the first seconds.

1.14.0: Program Morph (see "Program Morph"): Morph Target + Morph appended at 164–165, extra
state schema 14 (older projects load Morph 0). Morph 0 renders every program and Quality mode
bit-identically to 1.13.3 (regressq 251 runs plain + FMA, regress 25 × 2).

1.15.0: Grain (see "Grain"): Grain Mix, Size, Dens, Pitch, Spray, Spread, Reverse, Freeze
appended at 166–173, extra state schema 15 (older projects load Grain off), programs 40–43
(GRN). Grain Mix 0 renders every program and Quality mode bit-identically to 1.14.0 (regressq
251 runs plain + FMA, regress 25 × 2). Morph Target lists 44 programs now: a saved Morph Target
keeps its program (stored as a plain index); a Morph Target automation lane recorded with 1.14
(normalised values) may point one program off.
CPU (`tests/graintest.cpp`: heaviest factory program 25 COL Cosmic Choir, 3-note chord, 6 s
after 1 s settling, best of 5, desktop % of real time; Live III ≈ 15–25× per core), worst-case
Grain = Mix 100, Size 500 ms, Dens 40 /s, Random pitch, Spray / Spread 100, Reverse 50 (~20–25
grains sounding):

| Quality | Grain off | worst-case Grain on | added |
|---|---|---|---|
| Eco (pool 12) | 1.18 % | 1.27 % | +0.09 (+7 %) |
| Normal (pool 32) | 1.44 % | 1.58 % | +0.15 (+10 %; budget ≤ +25 %) |
| High (pool 48) | 1.61 % | 1.75 % | +0.14 (+9 %) |

GRN programs (Normal, 3-note chord, 30 s): 0.90–1.18 % vs Init 0.89 %. With Grain Mix 0 nothing
runs per sample (bit-exact 1.14).

1.16.0: Spectral Freeze (see "Spectral Freeze"): Freeze Mode appended at 174, extra state schema
16 (older projects load Classic). Classic renders every program and Quality mode bit-identically
to 1.15.0 (regressq 275 runs plain + FMA, regress 25 × 2). Measured (`tests/spectest.cpp`, 60 s
frozen, Rev Mix 100, Evo Freeze on in both modes): Spectral short-term level (3 s windows) within
±0.33 dB on programs 0 / 21 / 25 / 31 and Eco / High / 48 / 96 kHz (Classic on 31 ABY Sunken
Choir: +1.49 / −1.13 dB); power-envelope spectrum without lines (largest peak 10–12 dB over its
±1.5 Hz neighbourhood, Classic 30–38 dB); no click at Freeze on / off / on again in the tail /
mode or Quality switches; release decays to silence; blocks 128 / 37 / 512 bit-identical; CPU
per 128-sample block flat (max 1.3× the average). CPU (heaviest program 25, chord held, desktop
% of real time, best of 5; Live III ≈ 15–25× per core):

| Quality | Freeze off | Spectral frozen | ratio |
|---|---|---|---|
| Eco (FFT 4096) | 1.33 % | 1.42 % | ×1.07 |
| Normal (FFT 8192) | 1.63 % | 1.70 % | ×1.05 (budget ≤ ×1.20) |
| High (FFT 8192) | 1.78 % | 1.88 % | ×1.06 |

1.18.0: Sympathetic strings (see "Sympathetic strings"): Str Mix, Decay, Bright, Spread, Range,
Detune appended at 175–180, extra state schema 17 (older projects load the strings off), programs
44–46 (SYM). Str Mix 0 renders every program and Quality mode bit-identically to 1.16.0 (regressq
275 runs plain + FMA, regress 25 × 2). Morph Target lists 47 programs now: a saved Morph Target
keeps its program (stored as a plain index); a Morph Target automation lane recorded with 1.16
(normalised values) may point to a neighbouring program. CPU (`tests/stringtest.cpp`: heaviest
factory program 25 COL Cosmic Choir, 3-note chord, best of 5, desktop % of real time; Live III ≈
15–25× per core), worst-case strings = Str Mix 100, Decay 30 s, Range 3 Oct, Detune 100:

| Quality | Strings off | worst-case strings on | added |
|---|---|---|---|
| Eco (6 strings) | 1.19 % | 1.29 % | +0.10 (+9 %) |
| Normal (12 strings) | 1.44 % | 1.62 % | +0.17 (+12 %; budget ≤ +20 %) |
| High (16 strings) | 1.62 % | 1.78 % | +0.16 (+10 %) |

SYM programs (Normal, 3-note chord, 30 s): 1.12–1.17 % vs Init 0.88 %. With Str Mix 0 nothing runs per
sample (bit-exact 1.16).

1.20.0: Texture source (see "Texture source"): Tex Mix, Texture, Tex Pitch, Tex Scan, Tex Pos,
Tex Grain, Tex Tone, Tex Width appended at 181–188, extra state schema 18 (+ the texture's file
name; older projects load Texture off), programs 50–52 (TEX), 5 factory textures in
`Content/Textures/` (rendered by `make_textures.py`). Tex Mix 0 renders every program and Quality
mode bit-identically to 1.19.1 (regressq 311 runs plain + FMA, regress 25 × 2). Morph Target lists
53 programs now: a saved Morph Target keeps its program (plain index); a Morph Target automation
lane recorded with 1.19 (normalised values) may point to a neighbouring program. CPU
(`tests/texturetest.cpp`, desktop % of real time, off / on interleaved, best of 5; Live III ≈
15–25× per core), README worst case (8 voices × unison 7, chords, Lush, Constellation …) with the
texture on every voice (Tex Mix 100, Grain 80 ms, Scan 50 %, Width 100 %):

| Quality | Texture off | texture on | ratio |
|---|---|---|---|
| Eco | 2.00 % | 2.24 % | ×1.12 |
| Normal | 2.76 % | 3.09 % | ×1.12 (budget ≤ ×1.20) |
| High | 4.15 % | 4.51 % | ×1.09 |

Heaviest program 25 with the texture on: ×1.10. TEX programs (Normal, 3-note chord, 30 s): 1.2–1.4 %
desktop (Init ≈ 0.9 %). Memory: 5.3 MB per instance for the factory textures (44.1 kHz).

1.22.2: same sound, less CPU (aimed at the MPC Live III, arm64). Every program and Quality mode
renders bit-identical output to 1.22.1 (`tests/regressq.cpp` 365 runs, also in a fused
multiply-add build as on arm64 and with the vector code switched off; `regress` 25 × 2); build
flags, parameters, ids, order, ranges and defaults unchanged. What changed (`src/NebulaSimd.h`):
- the phase accumulators of the oscillators (unison Osc 1 / Osc 2, the chord-tone pairs and the
  sub) run four per NEON register with several registers side by side (the same add / compare /
  subtract per lane as the scalar loop);
- the voices' low-pass filters run after the voice loop, two voices (L + R) per register and two
  registers side by side, instead of one voice at a time (one voice's filter is a chain of
  dependent multiply-adds that waits on its own latency on an in-order core);
- a voice in its Sustain stage computes its envelope gain once per 32-sample chunk.
The 32-bit MPCs (arm32) run the 1.22.1 scalar code unchanged. Checked and left as they are:
Colour, Grain and Strings already skip all per-sample work at mix 0 and stop 0.3 s / 3 ms after
their mix reaches 0 (`tests/offtest.cpp`, section A); denormals: the framework sets flush-to-zero
around every process() call on arm64, arm32 and x86, and with it every tail decays to exact
silence at flat CPU (section B). Without flush-to-zero (process() called directly on x86, a case
that does not happen on the MPC) a released Freeze ends in a subnormal limit cycle in the shimmer /
FDN loop at about 3× the CPU, so Nebula relies on the framework's flush there; a per-sample flush
in the loop would cost CPU on the MPC for nothing.
CPU, desktop, % of real time, 1.22.1 → 1.22.2 interleaved, best of 3 (`tests/bench.cpp`; MPC core
≈ ×15–25):

| Case | performance core, Normal | efficiency core: Normal | Eco | High |
|---|---|---|---|---|
| Init | 0.78 → 0.75 % | 1.45 → 1.38 % | 1.45 → 1.38 % | 1.76 → 1.69 % |
| Prog 21 | 1.05 → 0.98 % | 1.82 → 1.70 % | 1.73 → 1.62 % | 2.13 → 2.01 % |
| Prog 25 | 1.38 → 1.32 % | 2.44 → 2.30 % | 1.94 → 1.84 % | 2.66 → 2.53 % |
| Prog 39 | 1.17 → 1.10 % | 2.08 → 1.94 % | 1.66 → 1.55 % | 2.38 → 2.25 % |
| Worst case | 2.62 → 2.48 % | 4.49 → 4.17 % | 3.38 → 3.08 % | 4.80 → 4.46 % |

Mean of the 59 programs, performance core: Eco −5.3 %, Normal −5.2 %, High −4.3 % (every program
between −2 % and −9 %). The desktop cores reorder instructions themselves, so they gain less than
the in-order A55 should; the arm64 gain is to be measured on the Live III.

1.47.0: UI & navigation (phase 1 of the 1.47+ plan, `design/ui-phase1-map.md`). 27 pages → 23,
at most four per function key (was up to six presses: LOOPER was the sixth page of LAYERS): PLAY
QUICK / LOOPER / MACROS / MAC B-C, SOUND ENGINE / TEXTURE / FILTER / OSC MOD, LAYERS HARMONY / STARS
/ CLOUD / WATER, FX (was SPACE) FX / REVERB / RESONATE, MOTION EVOLVE / ORBIT / MUTATE / MOVE, MOD LFO
/ MOD 1-4 / MOD 5-8 / EXPRESS. PERFORM removed (the Program Mode Q-Links are unchanged); AMP joined
FILTER, CHORDS joined HARMONY, SOURCES joined EXPRESS, the Filter LFO OSC MOD, Low Cut TEXTURE;
MACROS by rows (macro, its Target A and Depth A side by side), MAC B-C for routes B and C. QUICK =
Moods + Macros + HOLD + MOMENT (HOLD and MOMENT in the same cells as in 1.46). A parameter on several
pages is on the same Q-Link everywhere (checked by the skin build), a module that is off shows a
golden halo on its switch, a macro without route A is dimmed. Skin only: parameters (ids, order,
ranges, defaults), programs and state unchanged; `tests/regress.cpp` 50 runs and `tests/regressq.cpp`
899 runs bit-identical to 1.46. `skin_preview.py` now draws the components' background images (the
dim / call twins' cell crops). Page previews in `design/preview-1.47/`. Old → new page table in
"Pages and Q-Links".

1.46.0: housekeeping. `TUTORIAL.md` (Italian) gains sections 6n–6t for 1.35–1.45 (amp envelope, the gaps
closed, mod sources, macros, chord progressions with Prog Mode, looper, binaural front / back), the page
table and the sub-tab counts shifted by AMP / CHORDS, and Nebula FX 1.10. The four harnesses that had
failed since before 1.35 on checks written for older versions (graintest / stringtest defaults,
texturetest, watertest) test what they meant to again (tests/README.md, 1.46), and the whole suite passes.
PRG Diatonic Minor (146) is re-trimmed −2.2 dB after the 10–30 s level table measured +2.4 dB: the only
difference from 1.45 (`tests/regressq.cpp`: 6 of 899 runs, all program 146). CPU unchanged.
CPU 1.41.0 → 1.46.0 with every new feature off (`tests/bench.cpp`, best of 5, interleaved, % of one
desktop core per instance, Normal): Init 0.86 → 0.86 %, program 21 1.07 → 1.08 %, program 25 1.45 →
1.46 %, program 39 1.23 → 1.22 %, worst case 2.65 → 2.66 % (all cases and Quality modes ×0.99–1.04, the
bench's own noise). With the features on: Diatonic ×1.00 (diatest), the looper ×1.00 (looptest), the rear
cue ×1.015 (reartest); Nebula FX 1.10 ×1.02 with everything off, ×1.06 with 4 routes, 4 macros and
Binaural (fxbench / fxmodtest).

1.45.0: binaural front / back (see Binaural space): no new parameter, schema 37. Every factory program
bit-identical to 1.44 except 143–144, the two binaural programs (`tests/regressq.cpp`: 12 of 899 runs
differ: their orbit / flybys now pass behind the head); Binaural Off, 3D Depth 0 and pan routes alone bit
for bit (`tests/reartest.cpp`). CPU: one multiply-add per sample while behind, one exp per 32 samples:
×1.015 on MOV Binaural Orbit at its fastest orbit; bench ×0.96–1.05 (noise) elsewhere. Nebula FX output
unchanged (875 runs bit-identical to FX 1.10.0).

1.44.0: Chaos / Walk / Vox LFO in CAPTURE / RECALL (see Mod sources): no new parameter; extra state v37
(schema 37: + the sources live and captured, 88 bytes); publish words 44–66. Every factory program
bit-identical to 1.43 (`tests/regressq.cpp`, 899 runs); never captured, and CAPTURE / RECALL without
source routes, bit for bit; a 1.43 project loads and recalls bit for bit as in 1.43. CPU: a copy of 7
values at a press (×1.00).

1.43.0: the looper's take in 16 bits (see Looper / resampler): 64 s in the same memory, no new
parameter, schema 36. Every factory program bit-identical to 1.42 (`tests/regressq.cpp`: no take);
recording and playing cost the same (×1.00, `tests/looptest.cpp`: int16 ↔ float conversions replace
float loads).

1.42.0: diatonic progressions (see Chord progressions): Prog Mode appended after 3D Depth (289), on the
CHORDS page (PROGRESSION column; Harm Drift joins the VOICES column), 3 programs (145–147); schema 36.
Every factory program bit-identical to 1.41 (`tests/regressq.cpp`, 881 runs); Parallel touches nothing
new. Diatonic: a few integer steps per voice every 128 samples and two extra glides per tone per
32-sample chunk while they move: ×1.00 (`tests/diatest.cpp`).

1.41.0: binaural space (see Binaural space): Binaural / 3D Depth appended after Loop Grain (287–288),
on the MOVE page (GRAVITY & 3D column), 2 programs (143–144); schema 35. Every factory program
bit-identical to 1.40 (`tests/regressq.cpp`); Off runs the old movement stage unchanged. Also: four
programs added tonight were re-trimmed after graintest / stringtest measured them over 10–30 s (MOV
Wandering Choir −1.5 dB, MAC Dawn Ritual −0.4, MAC Storm Front −1.9, PRG Minor Saga −1.2): the only
differences from 1.40.

1.40.0: looper / resampler (see Looper / resampler): seven parameters appended after Prog Glide
(280–286; Loop and LOOP REC are performance controls a program change keeps), NebulaLoop.h (32 s stereo
buffer allocated in prepare()), the LOOPER page (LAYERS key, sixth page: 27 pages; new LOOP REC icon),
3 LOOP programs (140–142); schema 34. Every factory program bit-identical to 1.39 (`tests/regressq.cpp`).

1.39.0: chord progressions (see Chord progressions): Chord Prog / Prog Bars / Prog Glide appended
after Mac4 Amt C (277–279), the CHORDS page (LAYERS key, second page: 26 pages), 4 PRG programs
(136–139); schema 33. Every factory program bit-identical to 1.38 (`tests/regressq.cpp`); Off adds
nothing per sample.

1.38.0: macros (see Macros): Macro 1–4 and 24 route parameters appended after VLFO Shape (249–276),
MACROS and MACRO AMT pages (PLAY key, third and fourth page: 25 pages), 3 MAC programs (133–135);
schema 32. Every factory program bit-identical to 1.37 (`tests/regressq.cpp`); routes at Macro 0 too.

1.37.0: mod sources (see Mod sources): six late parameters appended after Water Sync (243–248), 4
sources appended to the Src lists (8 → 12 choices; the capture hash keeps the 1.36 normalisation, so
old captures stay Exact), the SOURCES page (MOD key, fifth page: 23 pages), 4 MOV programs (129–132);
schema 31. Every factory program bit-identical to 1.36 (`tests/regressq.cpp`); each source costs one
small update per 32 samples only while routed (Chaos: 2 Heun steps of the Lorenz system; Follow: a
multiply-add per sample on the bus while routed).

1.36.0: the gaps closed (see The gaps closed): Water Sync appended after Rel Curve (242), 8 mod
destinations appended (Dest lists 18 → 26 choices), the water clock in CAPTURE / RECALL and the project
(schema 30), MUTATE over Texture / Water / Mono / Pulse / Strum while on, 4 programs (125–128), Water
Sync on the ORBIT page. Every factory program bit-identical to 1.35 (`tests/regressq.cpp`), MUTATE on
modules that are off = 1.35 (`tests/gaptest.cpp`); the new work runs only while Water Sync is on or a
route uses a new destination (one clamp per stage per chunk).

1.35.0: amp envelope (see Amp envelope): four late parameters appended after XFM Tone (238–241), the
AMP page (SOUND key, fourth page: 22 pages), 5 ENV programs (120–124); data schema 29. Defaults = the
1.34 sound bit for bit (`tests/regressq.cpp` 731 runs vs 1.34.0, `tests/envtest.cpp` 18 renders);
`tests/bench.cpp` 1.35 vs 1.34 interleaved, pinned: ×0.99–1.02 (no cost).

1.34.0: Cross FM (see Cross FM): three late parameters appended after Strum Poly (235–237), the
CROSS FM column of the OSC MOD page, 5 XFM programs (115–119); data schema 28. Cross FM 0 = the same
sound bit for bit (`tests/regressq.cpp` vs 1.33.0, `tests/xfmtest.cpp` 18 renders vs 1.33.0); the
per-chunk work (voice map by pitch, modulator buffers) and the per-sample phase offsets run only
while Cross FM is up: 8 voices Pairs ×1.17, Self ×1.29 (desktop, program 0). Phase A as a whole
(1.31–1.34) with every new feature off: `tests/bench.cpp` 1.34.0 vs 1.30.0 interleaved, pinned
(performance core): ×0.98–1.01 on Init, programs 21 / 25 / 39 and the worst case in Eco / Normal /
High, i.e. no cost while off. Skin previews of the changed pages (FILTER, REVERB, OSC MOD, ORBIT) by
`skin_preview.py`; the Italian cheat sheet (`manual/`) covers the 1.31–1.34 controls and programs.

1.33.0: subharmonics and polyrhythms (see Subharmonics and polyrhythms): six late parameters
appended after Shim Mode (229–234), new OSC MOD page (SOUND key, fifth page: 21 pages), Pulse Poly
/ Strum Poly in the ORBIT page's first column, 5 SBH / PLY programs (110–114); data schema 27.
Levels 0 / 1:1 = the same sound bit for bit (`tests/regressq.cpp` vs 1.32.0, `tests/subtest.cpp`
20 renders vs 1.32.0). Both subharmonics on 8 voices: ×1.07 (desktop, program 0).

1.32.0: shimmer voices (see Shimmer voices): Shim Blend / Shim Mode appended after Flt FM
(227–228), Shim Intvl drives the Classic shimmer, SHIMMER column on the REVERB page, 5 SHM
programs (105–109); data schema 26 (1.31 projects with Classic load Shim Intvl +12). Defaults =
the same sound bit for bit (`tests/regressq.cpp` 641 runs vs 1.31.0, `tests/shimtest.cpp`);
Nebula FX shares the reverb code and is bit-identical to FX 1.9.0 (`fxregress` 775 runs). The
1.31 path runs while Blend / Reverse / Swell are off; Blend ×1.05–1.08, Reverse + Blend
×1.15–1.30 of the whole plugin on program 0 (desktop, Classic / Lush).

1.31.0: multimode filter (see Multimode filter): six late parameters appended after Strum Ring
(221–226), FILTER page rearranged (FILTER 1 / FILTER 2 / FILTER LFO / AMP), 5 FLT programs
(100–104); data schema 25. LP + Flt2 Off + Flt FM 0 = the same sound bit for bit
(`tests/regressq.cpp` 611 runs vs 1.30.0, `tests/flttest.cpp` 18 renders vs 1.30.0). The plain
low-pass keeps the 1.22.2 NEON path (unchanged CPU); the extended filter runs per voice in scalar
code: desktop, 8 voices, program 0: BP + filter 2 + Flt FM ×1.59, Comb ×1.19 of the plain
low-pass render (whole plugin). Flt FM costs one division per sample per voice.

1.30.0: a more telling touch screen, skin and value texts only (see "A more telling screen" under
Pages and Q-Links): knob arcs and fader fills in the family colour, icons on the momentary pads,
choice names inside taller segment buttons, % / cents / names in the value texts (`NebulaText.h`,
`formatValue`), dimmed copies of a module's controls while it is off, a nebula colour per
function-key group and the group name in the subtitle. Parameters, ids, order, ranges, defaults,
programs and Q-Links (screen and Program Mode) unchanged; params.json differs only in the display
texts (and "int" -> "float" for the parameters that now carry "%", which nothing reads); the sound
is the same bit for bit (`tests/regress.cpp` 25 x 2, `tests/regressq.cpp` 611 runs vs 1.29.0). The
skin grows from 11.4 to 15 MB (one planet strip per family plus a dimmed one, 87 cell backgrounds
for the dimmed copies). `skin_build.py` gained `dims=`, `tints=`, `group_names=`; `skin_check.py`
the two exceptions above. Nebula FX 1.9.0 uses all of it.

1.29.0: clearer touch screen, skin only (see Pages and Q-Links). The 23 pages become 20 in six
groups on the function keys (PLAY / SOUND / LAYERS / SPACE / MOTION / MOD): MAIN becomes QUICK
(the eight controls that shape the drone, then HOLD and the MOMENT buttons), COLOUR + STRINGS =
RESONATE, GRAIN + SAMPLE = CLOUD, MORPH moves into MUTATE; EXPRESS moves to key 6, MOVE to key 5.
Every page shows the signal flow with its own stages lit; HOLD, CAPTURE, RECALL, RE-EVOLVE and MUT
BACK / FWD show their state big beside their name. Parameters, ids, order, defaults, programs and
Program Mode Q-Links unchanged; the engine is the 1.28.0 code (only the version number changes), so
the sound is the same bit for bit (`tests/regress.cpp`, `tests/regressq.cpp` vs 1.28.0). The
skin build gained `flow=` and `status=` in `skin_build.py` (Nebula FX does not use them and its
skin is unchanged).

1.28.0: 41 more programs (59 → 100; see Programs): an Init per family (GRN, SYM, TEX, WTR, COL,
STR, PLS, ARP, SUB), the new PLS (Pulse), ARP (Strum) and SUB (Mono Bass) families and twelve mood
programs that use them. Programs 0–58 are unchanged (`tests/regressq.cpp` 365 runs bit-identical
vs 1.22.2). The new ones are level-matched to Init Nebula within 0.1 dB and run 30 s finite and
unclipped (`tests/graintest.cpp levels`); the level tables of `graintest` / `stringtest` now allow
TEX Organ Memory and WTR 53–58 their known offsets (−2 … +5 dB) and keep ±1.5 dB for all others.
Morph Target lists 100 programs: the skin build takes the names from the source (host_sim's dump
only recognises up to 64 choices) and draws lists longer than 60 entries with compact rows
(7 columns). No code change in the engine.

1.27.0: Strum (see Strum): four late parameters appended after Pulse Width (217–220; nothing
else changed), fourth column of the ORBIT page (now "Tempo, Pulse & Strum"); data schema 24
(older projects load with Strum 0). Strum 0 = the same sound bit for bit (`tests/strumtest.cpp`:
6 programs with a chord x stopped / playing x 3 s vs 1.26.0, settings moved while 0;
`tests/regressq.cpp` 365 runs vs 1.22.2). `tests/strumtest.cpp` also checks the tone order of
every mode (loudest tone 21–38 dB above the others), that the drone's own note is untouched
(< 0.1 dB), the free clock when stopped, clicks (none), programs, projects and 1.26 projects.
CPU: `tests/bench.cpp` vs 1.26.0 ×0.97–1.02 (noise); Strum on: unchanged (chunk-rate gains).

1.26.0: Pulse (see Pulse): four late parameters appended after Mono Freq (213–216; nothing else
changed), third column of the ORBIT page; data schema 23 (older projects load with Pulse 0).
Pulse 0 = the same sound bit for bit (`tests/pulsetest.cpp`: 5 programs x stopped / playing x
3 s vs 1.25.0, with Div / Shape / Width moved; `tests/regressq.cpp` 365 runs vs 1.22.2).
`tests/pulsetest.cpp` also checks the song-position lock (97 / 120 BPM, offset start), the free
clock when stopped (host tempo and 120 BPM without one), depth (50 % ≈ −6 dB), every shape,
clicks (none), programs, projects and 1.25 projects. CPU with Pulse 0: `tests/bench.cpp` vs
1.25.0 ×0.98–1.02 (noise); on, about +5 % of the instance (desktop).

1.25.0: Mono Bass (see Mono Bass): two parameters appended after Lock Mod (211–212; nothing
else changed), on the REVERB page (fourth column, SPACE & MONO); data schema 22 (older projects
load with Mono Bass Off). They are the first "late" sound parameters: every program sets them
(factory: Off, 120 Hz). Off = the same sound bit for bit (`tests/monotest.cpp`: 7 programs x 3 s
vs 1.24.0; `tests/regressq.cpp` 365 runs vs 1.22.2). `tests/monotest.cpp` also measures On at
80 / 120 / 250 Hz (side below Mono Freq / 2 down 23–32 dB, side above 4 x Mono Freq within
0.1 dB, mid changed by less than −60 dB), clicks at On / Off / Freq jumps (none), program change,
project round trip and 1.24 projects. CPU with Mono Bass Off: `tests/bench.cpp` vs 1.24.0
×0.97–1.04 (noise); On: about +5 % of the instance (desktop).

1.24.0: MUTATE locks (see MUTATE locks): four switches appended after MUT FWD (parameters
207–210; nothing else changed), in the free column of the MUTATE page; data schema 21 (marks that
the project has them; older projects load with every lock off). With every lock off MUTATE gives
the 1.23 parameters bit for bit (`tests/locktest.cpp`, 28 runs x 12 presses vs 1.23.0) and the
sound is the same bit for bit (`tests/regressq.cpp` 365 runs vs 1.22.2). `tests/locktest.cpp`
also checks that each lock keeps its family at every press while the other parameters get what an
unlocked press gives, that MUTATE writes nothing outside the families, BACK / FWD, program change,
project round trip, CAPTURE and 1.23 projects. No audio-path work (`tests/bench.cpp` vs 1.23.0:
×1.000–1.021, i.e. noise).

1.23.0: MUTATE undo / redo (see MUT BACK / MUT FWD): two buttons appended after Water Width
(parameters 205–206; ids, order, ranges and defaults of every other parameter unchanged), a new
MUTATE page (function key 5, fourth page), data schema 20 (the history is saved with the project).
Same sound bit for bit while the buttons are not pressed (`tests/regressq.cpp` 365 runs vs 1.22.2);
`tests/undotest.cpp` checks the undo / redo walk, the 8-step limit, the new branch after BACK,
determinism, project round trip, old projects, program change, CAPTURE status and clicks. No
work in the audio path (the history lives on the UI thread; the audio thread copies two
integers per block for the value texts; `tests/bench.cpp` vs 1.22.2: ×0.995–1.009, i.e. unchanged). The skin build now also runs with SDK 1.1's `gen_ui`.

1.21.0: clearer controls, skin and value texts only (see Pages and Q-Links, Reading the skin): a
family colour bar beside every control's name, a linked mark on the 29 controls that appear on more
than one page, talking values on 18 switches / choices and units on times, frequencies and levels,
column captions above the panels and segment captions inside their control (touch check
`skin_check.py`, run by every skin build). Same sound as 1.20.2 bit for bit (`regressq` and
`regress` vs the 1.20.2 DLL); parameters, ids, order, ranges and defaults unchanged.

1.20.2: touch fix, skin only. Pads (bool switches) and segment switches (2-4 choices) on every page
respond to touch and mouse again: their name, value and choice captions no longer lie on the
button (they sat on top of it and took the touch since the 1.11.1 skin). Same sound as 1.20.1 bit
for bit; parameters, ids and order unchanged.

1.20.1: same sound, less CPU (Phase 29, aimed at the in-order Cortex-A55 of the Live III). Every
program and Quality mode renders bit-identical output to 1.20.0 (`tests/regressq.cpp`, 329 runs, also
in a fused multiply-add build as on arm64); build flags unchanged. Bus EQ filters and the voice
envelope / filter loops keep their state in registers, the sound hash and plain parameter values
are cached, sub-oscillator phases, sympathetic strings and the reverb input diffusers run side by
side or stage by stage, the Colour stage runs filter by filter and comb by comb. Mean of the 53
programs (`tests/bench.cpp`, `BENCH_PROGS=all`, desktop, pinned): performance core Eco −12 %,
Normal −11 %, High −9 %; efficiency core (narrower, closer to the A55) −14 / −13 / −12 %. Examples,
performance core, Normal: Init 0.95 → 0.83 %, program 25 1.57 → 1.45 %, program 44 1.39 → 1.16 %,
worst case 3.40 → 3.17 % (MPC core ≈ ×15–25). Full table in PROGRESS.md.

## Not implemented yet
1.66 effects: Ping-Pong's ratio is fixed at 2 : 3 (no 1 : 1 or free right time); Dly Sat, Dly Mode, Ens Mode and Rev Mode Vast are not mod-matrix / macro / MUTATE destinations (Rev Mode was a choice MUTATE leaves alone already); the longest reverb tail stays about 30 s (Vast lengthens the smaller sizes, not the maximum); Nebula FX does not expose the new options yet; not yet tested on the MPC Live III.
1.62 Cosmos: not a mod-matrix / macro / XY destination yet (the CSM macros move the drone and the space); not in MUTATE; the hiss resonances are three fixed key notes (D5–D7), not a chord that follows the progression; the stage is synthesised (no recorded VLF sounds); not yet tested on the MPC Live III.
1.61 rhythm: one grid (Step Div / Steps / Swing) for the gate, the Euclid layers (1.62: and Euc Pulsar) and the Steps source (no separate length per layer); no factory programs use the rhythm yet; the Duck follows the grid, not an external sidechain input (an instrument has none); Arp Pattern orders the chord tones of one voice (each held note arpeggiates its own chord); not yet tested on the MPC Live III.
1.60 live performance: eight scenes per project (no scene library across projects); the journey runs
through scenes 1–4 only (5–8 are for pads); Quantize needs the MPC's transport playing (stopped: at once)
and counts bars from the song's start; the set list holds factory programs only (not your own MPC presets,
which the plugin cannot see); a Seamless change glides the values, so a change of oscillator wave or a module
switch happens at half-way (no crossfade of two engines); Pad Notes takes a fixed block of 28 notes; the CC
map's eight destinations are fixed; Safety is a slow guard, not a brick-wall limiter; the scene and set-list
pads and the XY pad were checked in previews only, not yet on the MPC Live III.
1.57 XY pad: the MPC's `XYPad` widget is "less tested" in the skin format and was not yet tried on the MPC
Live III (its knobs XY X / XY Y work in any case); one pad, two axes (no third axis, no pressure); a 1.56
project's slots are its own, so the pad moves nothing there until you route it; a program change brings the
pad back to rest (no "keep the pad" option); MUTATE never routes from the pad; the pad has no snap-back.
1.56 chord progressions and the key layers: ringing Water notes keep their pitch (new ones take the chord);
Grain, the Texture source and the looper's take are not transposed (they follow by playing the drone);
Diatonic leaves the Strings on the scale (see Chord progressions); a Prog Glide under ~150 ms re-strikes
the strings instead of gliding them; with a deep Redshift and a progression that folds down (e.g. V = -5
semitones) the lowest strings can reach the bottom of their delay line (about 94 Hz at 48 kHz) and stop
going lower (they stay in their own tune, no noise).
1.55 targets: XFM Mode, Flt2 Reso, Flt Route, Shim Intvl, the polyrhythm ratios and the envelope times
(Attack / Decay / Release) are not mod destinations; Sub Div moves both subharmonics together (one route,
the same number of ladder steps); the stepped destinations clamp at the ends of their lists (no wrap); Amp
Sus / Atk Crv / Rel Crv act on every voice alike (no per-voice route; the Vox LFO moves only Pitch per
voice); MUTATE never routes a slot to the new destinations (its gentle routes stay Detune / Cutoff / Layer /
Shimmer) and moves Flt Mode only among BP / HP / Notch.
1.53 Black Hole: not in Nebula FX; the BHL programs (1.54) are the only factory programs that use it; the
looper's take, Grain's buffer and the noise / dust layers are not pitch-shifted (they follow by recording
the redshifted drone, or have no pitch); ringing Water notes keep their pitch (new ones take the redshift);
the delay-time stretch, darker Air and the wet event horizon act on the FX side per block like the Mood
macros (not bit for bit across host block sizes at Horizon > 0; at Horizon 0 nothing changes); song-locked
clocks (Orbit, synced LFOs and stars while the MPC plays) do not slow down; a collapse is not saved with
the project; the accretion disk is a stereo / ITD orbit, not a measured HRTF (Binaural is separate).
1.37–1.44: Follow is not part of CAPTURE / RECALL (it follows the bus; Chaos, Walk and Vox LFO are since
1.44) and Vox LFO is per voice only for Pitch; MUTATE picks LFO / Gravity sources only and leaves the macros,
the chord progression, the looper and Binaural alone; Chord Prog Parallel transposes the drone as a
block (with the stars, water and strings since 1.56; Diatonic, 1.42, moves every tone within the
scale; with Scale Free it assumes major, so a Free chord with a non-diatonic tone keeps it); the
looper's take is not saved with the project (64 s of audio) and is capped at 64 s (1.43); Binaural has no elevation, and front / back is a spectral cue for Gravity and Flyby only (1.45; not a
measured HRTF, Pan routes stay in front).
Nebula FX 1.10 has the shimmer voices, the macros, Chaos / Walk / Follow in four slots and the binaural
space (shared headers `src/NebulaSources.h` / `src/NebulaBinaural.h`); not the LFOs, planets, Flyby, Vox LFO,
chord progressions, looper or the voice features (no voices in an effect).
Water (1.22) is not in Nebula FX; Water Level is not in MUTATE (a level), Water Sync quantises only
the tuned events (rain patter, pews, creaks, thunder and whales stay free), and RECALL rewinds the
water's events, not what is ringing. The WTR program levels are matched since 1.51 (see Programs).
Mono Bass / Mono Freq is not a mod destination (a moving crossover only makes the low end pump;
MUTATE moves Mono Freq). Fmt Shift, Reso Decay / Bright, Tex Pos / Grain / Tone / Width, Pulse Div /
Shape / Width and the Strum Div / Mode / Ring are not destinations (the 8 that move the sound most
are). The 1.36 destinations are applied per 32-sample chunk (Colour per 128): block-size independent
to float rounding (< 1e-7), not bit for bit. Known since earlier versions: Dream (Phase 4) and the
Pulse Gate / Pluck shapes while the MPC plays (1.26, programs 69–70) are not bit-identical between
host block sizes (differences up to ~1e-3, inaudible; found by `tests/gaptest.cpp`, kept for
bit-identity with the existing sound).
The 1.35 envelope parameters are not in MUTATE and not mod destinations; Rel Curve shapes Decay and
Release together (no separate decay curve); the Constellation stars, Water and Strings keep their own
envelopes.
Cross FM (1.34) is not in MUTATE and not a mod destination; it modulates the unison oscillators
only (not the chord tones, subharmonics or the sub sine); between voices it acts with a 0.7 ms delay
(one control chunk), so it is not sample-accurate FM (Self is); not in Nebula FX (no voices there).
The 1.33 subharmonics and Poly ratios are not in MUTATE and not mod destinations; a subharmonic
starts at phase 0 with its note (not phase-locked to its oscillator's cycles); Poly does not apply
to the Constellation stars (their own Star Div).
The 1.32 Shim Blend / Shim Mode are not in MUTATE, not mod destinations and not in Nebula FX;
Swell triggers on note-ons only (a Strum step or a Hold re-start does not swell).
The 1.31 filter modes, filter 2 and Flt FM are not in MUTATE and not mod-matrix destinations (a
route to Cutoff / Reso moves them through filter 1); the Comb is tuned by Cutoff, not by the
note (no key tracking); Nebula FX has no multimode filter.
Strum steps start on the 32-sample control grid (up to 0.7 ms after the exact beat).
The sympathetic strings are not in Nebula FX (possible later step). Grain and Strings parameters
are not part of MUTATE (1.19 makes Grain Mix / Size / Dens / Spray and Str Mix / Decay / Bright
mod-matrix / Express destinations; Grain Pitch / Spread / Reverse / Freeze and Str Spread / Range /
Detune are not). The Texture (1.20) is not in Nebula FX; there is no file browser (textures are chosen from the 8
slots; the MPC skin format has no file dialog), and the texture's scan position is not part of
CAPTURE / RECALL (a recalled moment replays the texture from wherever the scan is).
MIDI output is not possible on the MPC (the host discards plugin
MIDI), so Flyby cannot send notes (it can only be triggered by incoming ones) and Constellation
plays inside Nebula instead of on another track. Stars start on the 32-sample control grid
(up to 0.7 ms after the exact beat). No preset-name display or level meter on the QUICK page
(no such widget in the MPC skin format).

## Build
This repository holds only the plugin. It builds inside the MPC Plugin SDK
(MIT licence, inMusic Brands): get the SDK, then put this repository in its `plugins/Nebula` folder.
```
git clone https://github.com/inmusic-software/mpc-plugin-builder-sdk.git
cd mpc-plugin-builder-sdk
git clone https://github.com/karmadealer/Nebula_drone-machine_MPC.git plugins/Nebula
```
Then, from the SDK folder:
```
python tools/build.py plugins/Nebula
.sdk-tools/host_sim plugins/Nebula/build/native/nebula.dll test --wav plugins/Nebula/build/test.wav
python tools/build.py plugins/Nebula/NebulaFX
.sdk-tools/host_sim plugins/Nebula/NebulaFX/build/native/nebula-fx.dll test --wav plugins/Nebula/NebulaFX/build/test.wav
```
Nebula FX (the effect) lives in `NebulaFX/` in this repository and includes Nebula's DSP headers
from `src/`, so the two always build from the same code.

**Tests.** `tests/` holds the desktop harnesses (described in [tests/README.md](tests/README.md)):
`regress` / `regressq` compare every factory program in every Quality mode bit for bit with a reference
build, one harness per feature checks that feature, `soaktest` is an endurance run, and (1.50.3)
`stresstest` plays every factory program x Eco / Normal / High x blocks 32 / 64 / 128 / 333 / 512 /
variable x 44.1 / 48 kHz with HOLD, program changes mid-note, MUTATE and random parameter jumps
(NaN / Inf, peaks, DC, clicks, denormals, CPU in the tails), scans every knob jumped and turned for
block-boundary clicks, renders long HOLDs (3 min per program, 30 min of the heaviest) for level growth,
and loads projects saved by Nebula 1.12 to 1.50.1 and damaged projects. Nebula FX shares the harnesses
that take either DLL (`soaktest`, `stresstest`, `morphtest`, `spectest`) and has its own in `NebulaFX/tests/`.
Source files (`plugins/Nebula/src/`; the build compiles `Nebula.cpp`, which includes the rest):
- `Nebula.cpp`: signal-flow comment, the `Nebula` class (parameter enum, member data, function
  declarations), `prepare()`, `reset()`, `process()`; includes the member-function headers below.
- `NebulaSetup.h`: constructor (every parameter in `addParam()` order, factory programs), MUTATE.
- `NebulaState.h`: extra state save / load, evolution publish / staging, `parameterChanged()`,
  `formatValue()`.
- `NebulaControls.h`: per-block parameter read, mood macros, unison layout, FX tick.
- `NebulaModulation.h`: evolution engine, movement (LFOs, Gravity, Flyby), Constellation, harmony.
- `NebulaVoices.h`: Hold system, MIDI / Express, voice allocation, synthesis and render.
- Standalone DSP headers: `NebulaFx.h` (bus effects, reverbs, TapeHi), `NebulaEvolve.h`,
  `NebulaMove.h` (also used by Nebula FX through `../../src/`), `NebulaHarmony.h`,
  `NebulaStars.h`, `NebulaColour.h`, `NebulaGrain.h`, `NebulaSpectral.h`, `NebulaStrings.h`,
  `NebulaSimd.h` (1.22.2: 4-lane NEON helpers for the voice render, scalar fallback).
The five member-function headers are not standalone: `Nebula.cpp` includes them after the class.

The touch UI is `skins/` (copied as-is by the build). After changing `ui.json` or parameters:
build once (writes `build/params.json`), run `python plugins/Nebula/make_skins.py`, build again.
`make_skins.py` reads `ui.json` through the SDK's `tools/gen_ui.py`, then `skin_build.py` lays the
pages out in the Nebula design (artwork rendered by `skin_art.py` with numpy, cached in
`build/skin_art/`; delete that folder after changing `skin_art.py`), puts them on function keys /
sub-tabs and sets the Program Mode Q-Links (both documented in `docs/ui-reference.md`). The skin
is about 6.9 MB (1.12.3; it was about 20 MB): eight 65-frame planet strips (about 0.6 MB each,
written near-lossless, every channel within 2/255) and one JPEG background per page (about 85 KB,
quality 90); `skin_codec.py` writes them with numpy alone. The look is the same as 1.12.2; the
strips decode to 36 % less memory on the MPC. Nebula FX uses the same modules
(`plugins/Nebula/NebulaFX/make_skins.py`, skin about 3.3 MB).

The `design/` folder (browser mock-ups, water sound studies and their source recordings) is kept
only on the author's computer and is not in this repository. Its results, `Content/Water/water_bed.wav`
and `src/NebulaWaterTables.h`, are included, so building does not need it. Only
re-running `make_water.py` does.


**Skin previews** (1.34): `python plugins/Nebula/skin_preview.py <out_dir> [PAGE ...] [--set "Param=index"]`
renders pages of the generated skin (skins/TUI.json + build/params.json, at the parameter defaults,
dimmed twins and visibleWhen evaluated) to HTML and, with Edge / Chrome installed, PNG (headless
screenshot), e.g. `design/preview-1.34/`. A desktop approximation for checking layouts, not the MPC.
## Printing the drone
Internal WAV export is not planned. On the MPC use the track menu Bounce to Sample /
Bounce to Audio Track, or the Sampler with Resample source.

## Credits and licences
**Licence.** Nebula and Nebula FX are © 2026 KD (Karma Dealer) and licensed under the
[PolyForm Noncommercial License 1.0.0](LICENSE): free to use, study, change and share for any
noncommercial purpose; they may not be sold or used commercially. That licence covers KD's own
work only; the third-party parts below keep their own licences.

- MPC Plugin SDK framework and DSP blocks: MIT, © 2026 inMusic Brands, Inc.
- Harmony & tuning (`src/NebulaHarmony.h`): original code by KD. Just ratios are the
  classic 5-limit set; the planetary tones follow Hans Cousto's published method ("Die
  Kosmische Oktave", 1984: f = 2ⁿ / T); the periods are standard astronomical values.
- Evolution lanes (`src/NebulaEvolve.h`): original code by KD; the integer hash uses the
  public-domain "lowbias32" constants by Chris Wellons.
- Constellation (`src/NebulaStars.h`): original code by KD; two-operator phase modulation
  (Chowning 1973), step decisions from the same lowbias32 hash as the evolution lanes.
- Mood macros and the Memory dust layer (hiss = high-passed white noise, crackle = random
  impulses): original code by KD.
- Grain cloud (`src/NebulaGrain.h`): original code by KD; textbook granular synthesis
  (Hann-windowed grains, linear interpolation), random numbers from the lowbias32 hash above.
- Spectral Freeze (`src/NebulaSpectral.h`): original code by KD; own radix-2 FFT
  (decimation in time, precomputed twiddles, two real channels packed in one complex FFT) and
  STFT overlap-add (Allen & Rabiner 1977); the random-phase resynthesis is
  the textbook phase-randomising technique; Xorshift32 (Marsaglia 2003).
- Nebula DSP (`src/NebulaFx.h`: morph oscillator, ensemble, delay, shimmer reverb, limiter):
  original code by KD. Built from textbook techniques, no third-party code copied:
  PolyBLEP (Välimäki & Huovilainen), Schroeder allpass diffusers (Schroeder 1962), feedback
  delay network with Householder matrix (Stautner & Puckette 1982; Jot 1991), delay-line
  pitch shifting with crossfaded read heads. 1.8 Lush mode: modulated FDN lines (Jot; Dattorro
  1997 "Effect Design" idea of modulated reverb delays), Schroeder allpasses inside the loop,
  4-head granular delay-line shifter with jittered windows, Xorshift PRNG (Marsaglia 2003);
  all implemented from scratch. 1.9 Quality High: 2× oversampling with a halfband FIR designed
  in code (windowed sinc with a Kaiser window, Kaiser 1974; Bessel I0 by its power series),
  polyphase up/down; original code by KD.
- 4-lane helpers (`src/NebulaSimd.h`, 1.22.2): original code by KD; compiler vector types
  (GCC / Clang vector extensions) that become NEON on arm64, no third-party code.
- Sympathetic strings (`src/NebulaStrings.h`): original code by KD. Karplus & Strong
  (1983) plucked-string loop, extended as in Jaffe & Smith (1983): first-order allpass
  interpolation for the fractional delay (Thiran 1971), an allpass for string stiffness and a
  one-pole loss filter whose gain / phase at the string's pitch is compensated. No code copied.
- Texture source (`src/NebulaTexture.h`): original code by KD; overlap-add granular
  time-stretch with two crossfaded read heads (textbook technique, e.g. Roads, "Microsound",
  2001), smoothstep windows, Hermite interpolation, Butterworth biquad (RBJ cookbook formulas).
  WAV reading: the SDK's `dsp/wav.h` (MIT). **Factory textures** (`Content/Textures/*.wav`):
  synthesised by `make_textures.py` (sine partials, filtered noise, fixed seeds; original by KD,
  part of Nebula), no third-party samples.
- Colour (`src/NebulaColour.h`): original code by KD. Formant frequencies: Peterson &
  Barney (1952), "Control methods used in a study of the vowels", J. Acoust. Soc. Am. 24(2),
  average F1–F3 of adult male speakers (published measurement data). Band-passes are the SDK's
  SVF (Simper); the resonators are feedback comb filters (Karplus & Strong 1983; loop low-pass
  tuned by subtracting its phase delay, Jaffe & Smith 1983).
- Water (`src/NebulaWater.h`, 1.22): original code by KD. Bubble sines after K. van den Doel,
  "Physically based models for liquid sounds" (2005: a sine whose pitch rises as the bubble
  shrinks, exponential decay); TPT state-variable filters (Simper), one-pole filters, xorshift
  noise (Marsaglia 2003); 1.52 cave: an 8-line feedback delay network with a Hadamard matrix
  (Jot & Chaigne 1991) and Schroeder all-passes, written from the textbook structure; no code
  copied. Prototype and measurement scripts in `design/water/` (by KD).
  1.52: "rain on puddle", BigSoundBank / LaSonotheque sound 1290 (bigsoundbank.com), CC0: 22 s
  shipped as `Content/Water/rain_bed.wav` (high-passed 80 Hz, levelled). Recordings used only to
  measure real drops, caves and rain (not shipped): BigSoundBank 1046, 1386, 1445 (CC0), Freesound
  816060 / 816061 (iainmccurdy, CC BY 4.0), 237265, 199515, 243572 (klankbeeld, CC BY 4.0), 828915
  and 257349 (CC0).
  Sound sources from Pixabay, royalty free, Pixabay Content License:
  - "two drops", by freesound_community, Pixabay ID 87977: only measured (`make_water.py` writes
    the amplitude / pitch tables of its resonances to `src/NebulaWaterTables.h`); no audio from it
    is shipped.
  - "water", by mayankchawda, Pixabay ID 333590: shipped processed as
    `Content/Water/water_bed.wav` (low-passed 2.5 kHz, high-passed 120 Hz, levelled, declicked,
    looped; not the original file). The originals are in `design/water/samples_src/`.
