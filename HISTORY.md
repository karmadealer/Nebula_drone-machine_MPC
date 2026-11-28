# Nebula — developer history

Technical notes per version, for whoever works on the code: what changed inside, what stayed bit for bit,
which tests prove it. What changed *for the player* is in [CHANGELOG.md](CHANGELOG.md); how each feature works
is in the [README](README.md); the test harnesses are described in [tests/README.md](tests/README.md).

## 1.48.0 — ease of use (roadmap phase 2)

- **Program order.** The 148 programs keep their definitions (and their order in `src/NebulaSetup.h`, the
  order they were added); `prog()` stages them and `orderPrograms()` adds them to the MPC list in the order of
  `kProgOrder`: Start Here (= Init Nebula, still program 0, so a new instance sounds the same), the core
  families (NEB, DRM, COS, MEL, FRZ, ABY, MOV, EXP: Start Here is their Init), then one family per engine
  stage, each opened by its Init (SHM, COL, GRN, SYM, TEX, WTR, STR, ARP, PLS, SUB, SBH, FLT, XFM, ENV, MAC,
  PRG, LOOP). Renamed: Init Nebula → Start Here, Soft Glow / Faded Memory / Shimmer Halo → NEB …, PLY Three
  Over Two / Five Four Harp → PLS … (they need Pulse). A program missing from the table is appended, never dropped.
- **Old projects.** The MPC restores the plugin chunk; Nebula stores the program number in it (v5) and Morph
  Target is a parameter holding a program number. Schema 38 marks the new order; a chunk with schema < 38 maps
  both through `legacyProg_` (old number → new): the program in `loadExtraState()` (then the chunk's own values
  are written back, as before), Morph Target in the staged apply on the audio thread (`stagedPreOrder_`), so a
  project saved again before any audio (which re-saves the loaded extra bytes, schema 37) is still mapped once.
  Not mapped: MPC automation of Morph Target recorded in a sequence (normalised value = program number).
- **Macros in every program.** A program that sets no macro route gets the standard set from its own values
  (`prog()`): Macro 1 Tone (Cutoff +50 % and Reso +20 % when Cutoff ≤ 4 kHz, else Cutoff −50 %), Macro 2
  Shine (Shimmer +60 %, Rev Send +25 %), Macro 3 Layer (Layer +40 %, Detune +30 % when Osc 2 is at least 15 %
  and differs from Osc 1) or Wide (Width +60 %, Detune +40 %), Macro 4 the program's own stage (Water Lvl +100 %,
  Tex Scan + Tex Mix, Grain Dens + Spray, Str Bright + Decay, Pulse, Strum, Vowel ±35 % towards the far end, Reso Mix), else
  Echo (Dly Fb +60 %, Rev Send +20 %) or Reverb (Rev Send +60 %, Width +30 %). Only stages the program already
  runs are routed: a route to Grain / Strings / Colour / Texture / Water opens that stage even at Macro 0 (CPU).
  MAC Init / Dawn Ritual / Storm Front keep their own macros. Macros start at 0 = no route, bit for bit (1.38).
- **Macro value texts.** `formatValue()` for Macro 1–4: the word of route A and the value ("Bright 40 %",
  "Dark", "Shine", "Layer", "Wide", "Echo", "Reverb", "Water", "Texture", "Grain", "Strings", "Pulse", "Strum",
  "Vowel", "Ring" …); without route A the plain "40 %".
- **Tests.** `tests/progmap.h`: the 1.47 program names and the renames; `nebProg(effect, oldNumber)` finds a
  program by its 1.47 number in any build. regress (now all 148 programs, was 25) and regressq map through it.
  New `tests/ordertest.cpp` (list, families, Inits, macros in every program, value texts, every macro
  audible / all four safe, 1.47 projects bit for bit, re-save before audio, 1.48 round trip).
  The older harnesses that address programs by number map them the same way. Results: regress 296 renders
  and regressq 899 runs bit-identical to 1.47 (by name), ordertest PASS, every other Nebula harness PASS,
  host_sim PASS, skins regenerate byte-identical, skin_check PASS; Nebula FX 1.10.0 unchanged, builds, host_sim PASS.
- **Docs.** CHANGELOG.md (short, for players) split from this file (the old README status paragraph);
  quick-start "first 5 minutes on the MPC Live III" in README, TUTORIAL and the Italian cheat sheet.

## 1.0 – 1.47

Feature list as it stood in 1.47: all phases complete (Phase 6: Constellation star voice) plus 1.7 Express (pad pressure and mod wheel) 1.8 Premium space (Lush reverb mode) 1.9 Quality (Eco / Normal / High), 1.10 Colour (formant filter + tuned resonator) 1.11 MUTATE + sound bank, 1.13 tempo sync, 1.14 Program Morph, 1.15 Grain (granular cloud), 1.16 Spectral Freeze, 1.18 Sympathetic strings, 1.19 Grain / Strings modulation 1.20 Texture source (WAV textures) 1.22 Water (drops, rain, cave, bubbles, ice, waves, abyss) 1.23 MUTATE undo / redo, 1.24 MUTATE locks, 1.25 Mono Bass, 1.26 Pulse, 1.27 Strum, 1.28 100 programs 1.29 a clearer touch screen, 1.30 a more telling one, 1.31 a multimode filter, 1.32 shimmer intervals for Classic, Shim Blend and Reverse / Swell shimmer, 1.33 subharmonics and polyrhythms, 1.34 cross FM between the voices, 1.35 a full amp envelope, 1.36 the gaps closed, 1.37 new mod sources, 1.38 four macros, 1.39 chord progressions, 1.40 a looper / resampler, 1.41 a binaural headphone space, 1.42 diatonic chord progressions, 1.43 a 64 s looper, 1.44 Chaos / Walk in CAPTURE / RECALL, 1.45 front / back in the binaural space, 1.46 housekeeping and 1.47 a new page map.

- **1.47.0** — 23 pages, at most four per function key, a QUICK hub with the Moods and Macros, LOOPER on PLAY, RESONATE on the FX key, one Q-Link per parameter, a golden halo on a module that is off, same sound bit for bit.
- **1.46.0** — the Italian tutorial covers 1.31–1.46 and Nebula FX 1.10, the whole desktop test suite passes again, PRG Diatonic Minor re-trimmed −2.2 dB, every other program the same sound.
- **1.45.0** — Binaural puts Gravity's orbit and a receding Flyby behind your head with a pinna-like high-shelf cue, programs 143–144 now pass behind, everything else the same sound.
- **1.44.0** — CAPTURE / RECALL and the project keep the Chaos, Walk and Vox LFO sources, so a recalled moment replays them exactly; old projects load and sound the same.
- **1.43.0** — looper takes stored in 16 bits, up to 64 s (16 bars down to 60 BPM) in the memory 32 s took, same sound until a take plays.
- **1.42.0** — Prog Mode Diatonic, the chord quality follows the scale degree (voices, chord tones and Harm Drift move by scale steps, with glide), 3 PRG programs, Parallel = same sound.
- **1.41.0** — Binaural turns Gravity, Flyby and Pan routes into 3D movement for headphones (interaural time and level differences), 3D Depth, 2 programs, Off = same sound.
- **1.40.0** — Loop records 1–16 bars of the bus (on the bar while the MPC plays) and plays them back with varispeed, reverse and a send into the Grain cloud, a LOOPER page, 3 LOOP programs, Loop Off = same sound.
- **1.39.0** — Chord Prog moves the drone through scale degrees every 1–8 bars with a glide, locked to the MPC song position, a CHORDS page, 4 PRG programs, Off = same sound.
- **1.38.0** — Macro 1–4, three routes each to any mod destination, MACROS / MACRO AMT pages on the PLAY key, 3 MAC programs, same sound at Macro 0.
- **1.37.0** — four mod sources (Chaos, a Lorenz attractor; Walk, a random walk; Follow, the bus level; Vox LFO, one LFO per voice), a SOURCES page, 4 MOV programs, same sound until routed.
- **1.36.0** — Water Sync (the tuned water on a 1/4 … 1/16 grid, the same bar = the same water), the water in CAPTURE / RECALL and in the project, 8 new mod destinations (Vowel, Fmt Mix, Reso Mix, Tex Mix, Tex Scan, Wtr Lvl, Pulse, Strum), MUTATE over Texture, Water, Mono Bass, Pulse and Strum while they are on (with the locks), 4 programs, same sound until used.
- **1.35.0** — Amp Decay / Amp Sustain / Atk Curve / Rel Curve, a new AMP page, 5 ENV programs, Sustain 100 % + Natural curves = same sound.
- **1.34.0** — Cross FM, the voices phase-modulate each other in pairs, in a chain or Osc 2 → Osc 1 inside each voice, the drone modulates itself, 5 XFM programs, Cross FM 0 = same sound.
- **1.33.0** — a subharmonic of each oscillator (/ 2 … / 16, Subharmonicon-like), Pulse Poly / Strum Poly ratios (3:2, 4:3, 5:4 …), a new OSC MOD page, 5 SBH / PLY programs, levels 0 and 1:1 = same sound.
- **1.32.0** — Shim Intvl now also sets the Classic shimmer, Shim Blend adds a voice a fifth above, Shim Mode Reverse / Swell / Both, 5 SHM programs, defaults = same sound (1.31 projects with Classic load +12, which they played).
- **1.31.0** — the voice filter becomes LP / BP / HP / Notch / Comb with a second filter in series or parallel and audio-rate filter FM, 5 FLT programs, LP + Flt2 Off + Flt FM 0 = same sound.
- **1.30.0** — knob arcs in their family colour, icons on the momentary buttons, choice names inside the segments, values with units and names, dimmed controls while their module is off, a colour per group of pages, same sound.
- **1.29.0** — 20 pages in six groups with a QUICK first page, the signal flow on every page and bigger status texts, same sound.
- **1.28.0** — 41 more programs, 100 in all, an Init per family, the first 59 unchanged.
- **1.27.0** — Strum, a slow arpeggio of the chord tones over the drone, Strum 0 = same sound.
- **1.26.0** — Pulse, a tempo-synced gate / tremolo, Pulse 0 = same sound.
- **1.25.0** — Mono Bass / Mono Freq, lows of the master in mono, Off = same sound.
- **1.24.0** — Lock Osc / Filter / FX / Mod keep a family out of MUTATE, same sound.
- **1.23.0** — MUT BACK / MUT FWD, the last 8 mutations, same sound until used.
- **1.22.2** — same sound, less CPU — NEON on arm64.
- **1.22.1** — menus open a list panel on touch, same sound.
- **1.22.0** — Water, WATER off = same sound as 1.21.
- **1.21.0** — clearer controls — family colours, linked mark on shared controls, talking values, same sound.
- **1.20.2** — switches respond to touch again, same sound.
- **1.20.1** — same sound, less CPU.
- There is no 1.17: the planned A/B compare was stopped, see PROGRESS.md.

Before 1.20.1 the notes per phase are in the SDK repository's `PROGRESS.md` (phases 0–29).
