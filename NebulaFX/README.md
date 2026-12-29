# Nebula FX

The Nebula space as an insert effect for any MPC track, by KD: tape, ensemble, delay and the
shimmer reverb (Classic / Lush, Shim Intvl, Bloom, Freeze) of the Nebula drone machine, moved
slowly by Nebula's evolution engine (Evo Depth / Speed or tempo-synced Evo Div, Orbit, CAPTURE /
RECALL / RE-EVOLVE).

**Status: 1.13.0 (1.13.0: a calmer, clearer skin as Nebula 1.83, CAPTURE / RECALL / RE-EVOLVE read Tap; same sound; 1.12.1: less CPU, the effects run stage by stage as in Nebula 1.82, and NEON on the 32-bit MPCs; same sound; 1.12.0: new metal knobs and faders with a white halo, as Nebula 1.72, and no two-ring mark; same sound; 1.11.4: Ens Depth glides without a zipper when a knob jumps or turns or a macro moves it — it stepped every 128 samples, audible on SYNTH Wide Ensemble — factory programs and projects as 1.11.3; 1.11.3: every column caption says what its block does, as in Nebula ("SPACE · ROOM & FREEZE", "3D · HEADPHONE SPACE"), Shim Intvl reads "+12 st", Dry/Wet and Chaos Rate get a word ("Blend 50 %", "Slow 0.20 x"); texts only, same sound, Q-Links and Knob FX mapping; 1.11.2: 1.11.2: Rev Mix and Width glide without a zipper when a knob jumps or turns — they stepped every 128 samples — and the Follow ducking of VOX Ducked Bloom is smoother; every other program and every project bit for bit as 1.11.1; stress-tested with Nebula 1.50.3; 1.11.1: the page texts — subtitle, signal-flow names, column captions — show on the MPC Live III again, they were empty boxes; same sound, same Q-Links; 1.11.0: telling values, as Nebula 1.50 — a continuous knob shows a word for what its value does before the number: Size "Room" / "Hall" / "Church" / "Cosmos", Dly Fdbk "Single" … "Endless", Tape Drive "Warm" / "Hot" / "Crushed", Grain Size "Dust" / "Grains" / "Smear", Width "Narrow" / "Wide" / "Huge" (bands in the Nebula README, "Telling values and captions"; the code is Nebula's `src/NebulaText.h`); texts only, every program bit for bit as 1.10, the same parameter kinds, Knob FX mapping unchanged; 1.10.0: Nebula's 1.32–1.41 features where they make sense for an effect — shimmer voices (Shim Blend, Shim Mode Reverse / Swell on input onsets, Shim Intvl now also for Classic), four macros with three routes each, the Chaos / Walk / Follow mod sources in four slots, a wet Pan and the binaural headphone space; 4 programs; 48 parameters appended, Knob FX mapping unchanged; every 1.9 program bit for bit; 1.9.0: the Nebula 1.29 / 1.30 screen — signal flow on every page, status texts, family-coloured knob arcs, icons, choice names inside the segments, talking values with units, dimmed controls while their stage is off, a colour per function key; same pages, Q-Links and sound; 1.8.3: MPC Sample Knob FX mapping, same sound; 1.8.2: menus open a list panel on touch (the MPC's own list opened empty), same sound; 1.8.1: text labels show again; 1.8.0: clearer controls — family colours, linked mark on shared controls, talking values, same sound; 1.7.2: switches respond to touch again, same sound; 1.7.1: same sound as 1.7.0, less CPU; 31 programs, evolution tempo sync, 1.3 Program Morph, 1.4 Grain cloud, 1.5
Spectral Freeze, 1.6 Evo Grain, 1.7 sympathetic Strings; Morph 0, Grain Mix 0, Freeze Mode Classic,
Evo Grain Off and Str Mix 0 = the 1.2.1 sound bit for bit).
Desktop tests pass (build, validate, host simulator, fxtest, fxsynctest, fxregress, fxgraintest,
morphtest, spectest, fxevotest, fxstringtest, soaktest). 1.0.0 passed the hardware tests on an MPC
Live III; the 1.1 programs, 1.2 Evo Sync, 1.2.1, 1.3 Morph, 1.4 Grain, 1.5 Spectral Freeze, 1.6 Evo
Grain and 1.7 Strings are not yet tested there.**

## Install (Nebula FX and Nebula)
1. MPC OS **3.10.1 or later**.
2. On the MPC: **Preferences → Enhancements (Beta) → Enable Enhancements** and
   **External Plugin Support**.
3. Copy `build/KD - VST - Nebula FX/` (the effect) and, if you want the instrument too,
   `plugins/Nebula/build/KD - VST - Nebula/` into a folder named **`VST2 Plugins`** on an MPC
   drive (SD card, USB drive or internal drive). Each plugin is its own folder; keep the names.
4. Nebula FX: in an insert effect slot choose **KD → Nebula FX**. Nebula: on a plugin track choose **External Plugins → KD → Nebula**.

### MPC Sample (Knob FX)
Nebula FX also runs on the **MPC Sample** (firmware **v1.4.0 or later**) as a Knob FX. Nebula, the
instrument, does not: the MPC Sample loads effects only.
1. On the MPC Sample: **MIDI Config → Dev Enhancements (Beta)**, turn on **Dev Enhancements (Beta)**
   and then **Custom Plug-In Support**.
2. Put a microSD card in it, connect it to the computer with USB and enter **SD Card Access** mode
   from the **Project** screen.
3. Copy `build/KD - VST - Nebula FX/` into **`VST2 Plugins`** at the top of the card, eject the
   card on the computer, then leave SD Card Access mode.
4. Nebula FX appears at the bottom of the **FX Select** list.

There is no edit screen on the MPC Sample: the three knobs are the whole UI.

| Knob | Normal | With SHIFT |
|---|---|---|
| 1 | Mix (Dry/Wet) | Delay (Dly Mix) |
| 2 | Size | Evolve (Evo Depth) |
| 3 | Shimmer | Tape (Tape Drive) |

Every other parameter stays at program 0 (*Nebula Space*). The mapping refers to parameter
indices, so it is as permanent as the parameter order.

Effects receive no MIDI on the MPC: everything in Nebula FX is a parameter, so it is played with
the Q-Links, the touch screen or track automation. Freeze is a latch switch.

## Signal flow
```
in ─┬──────────────────────────────────────────────────────────── dry ──┐
    └─ Input → Low Cut → Air → Grain → Strings → Tape → DC block → Wow   │
       → Ensemble                                                        │
       → Delay                                                           │
       → Shimmer reverb (Classic/Lush + Freeze) → Width → DC block
       → Pan / Binaural (1.10) ─────────────────────────────────── wet ─┴─ Dry/Wet
                                         → Output → limiter (−1.5 dBFS) → safety clip
  MOTION (1.10): Chaos / Walk / Follow (input level) → 4 mod slots ┐
                 Macro 1–4 → 3 routes each ──────────────────────┴→ Size, Shimmer, Bloom, Rev Mix,
                 Rev Damp, Dly Mix, Dly Fdbk, Ens Mix, Tape, Air, Low Cut, Width, Pan, Dry/Wet,
                 Shim Blend, Grain Mix / Size / Dens / Spray, Str Mix / Decay / Bright
```
- **Dry/Wet** blends your untouched input with the whole chain. At 0 % the input passes through
  bit-exactly (below the limiter threshold). The stages inside the chain have their own mixes
  (Rev Mix, Dly Mix, Ens Mix), exactly as on Nebula's bus.
- **Input** drives the chain (and the tape); **Output** is the master level (parameter 0).
- **Grain** (1.4) sits after Air and before the tape, like Nebula's Grain stage (before its tape):
  the grain cloud then goes through tape, wow, ensemble, delay and reverb like your input, so the
  space blurs it into a cloud. Grain Mix is a dry / cloud balance inside the chain (Dry/Wet still
  blends with your untouched input).
- **Strings** (1.7) come right after Grain, before the tape: the strings ring into tape, wow,
  ensemble, delay and the reverb (the space), so the reverb lengthens and softens them.

## Pages and Q-Links (12 pages on 6 function keys; 1.10: + MACROS, MACRO AMT, MOD, SOURCES)
| Page | Columns (Q-Link groups of four, top to bottom) |
|---|---|
| MAIN | Rev Mix · Size · Bloom · Freeze / Shimmer · Air · Low Cut · Tape Drive / Dly Mix · Dly Fdbk · Ens Mix · Input / Evo Depth · Evo Speed · Dry/Wet · Output |
| MORPH (1.3: press MAIN again) | Morph · Morph Target |
| MACROS (1.10: MAIN a third time) | MACRO 1–4: Macro n · Mac n Dest A · Dest B · Dest C (menus) |
| MACRO AMT (1.10: MAIN a fourth time) | MACRO 1–4: Macro n · Mac n Amt A · Amt B · Amt C (bipolar) |
| SPACE | Rev Mix · Size · Rev Pre · Rev Damp / Shimmer · Bloom · Shim Intvl · Rev Mode / Freeze · Width · Freeze Mode (1.5) / SHIM VOICES (1.10): Shim Blend · Shim Mode |
| ECHO | Dly Mix · Dly Fdbk · Dly Tone / Dly Sync · Dly Div (sync) or Dly Time (free) / Ens Mix · Ens Depth |
| TAPE | Tape Drive · Wow · Input · Output / Low Cut · Air · Width · Dry/Wet / Quality |
| EVOLVE | Evo Depth · Evo Speed (Sync Off) · Randomness · Variation / CAPTURE · RECALL · RE-EVOLVE · Evo Freeze / Orbit · Orbit Len / Evo Sync · Evo Div (Sync On) |
| MOD (1.10: EVOLVE again) | SLOT 1–4: Mod n Src (Off / Chaos / Walk / Follow) · Mod n Dest (menu) · Mod n Depth (bipolar) |
| SOURCES (1.10: EVOLVE a third time) | CHAOS: Chaos Rate / RANDOM WALK: Walk Rate / FOLLOWER: Follow Time · Follow Gain / 3D SPACE: Binaural · 3D Depth |
| GRAIN (1.4: function key 6) | CLOUD: Grain Size · Grain Dens · Grain Spray · Grain Mix (fader) / PLAY: Grain Pitch (menu) · Reverse · Grain Spread · Grain Freeze / EVOLVE (1.6): Evo Grain |
| STRINGS (1.7: press function key 6 again) | STRINGS: Str Range (1 / 2 / 3 Oct) · Str Decay · Str Bright · Str Mix (fader) / SPACE: Str Spread · Str Detune / KEY: Root (menu) · Scale (menu) |

The skin (1.0.1) uses Nebula's design: nebula background, a glass panel with a caption per
Q-Link column, metal knobs and faders, pads for buttons, segment buttons and value boxes
(`make_skins.py`, built by `plugins/Nebula/skin_build.py` / `skin_art.py`). Since 1.0.2 it
weighs about 3.3 MB instead of 9.1 MB with the same look (65-frame near-lossless strips, JPEG
backgrounds; see Nebula's README, Build).

Reading the skin (1.8, shared with Nebula 1.21; details in Nebula's README, "Reading the skin"):
- a **family colour** bar beside every name: gold = key (Root, Scale, Str Range, Grain Pitch, Shim
  Intvl), sky blue = space (reverb, Freeze, delay, ensemble, Width, spreads), mint = motion
  (evolution, Orbit, CAPTURE / RECALL / RE-EVOLVE, Morph, Wow), rose = levels (Output, Input,
  Dry/Wet, every Mix), orange = tone (Tape Drive, Air, Low Cut, Quality, the grain / string character);
- 17 controls are on two pages (no mark since 1.12): MAIN repeats
  Rev Mix, Size, Bloom, Freeze, Shimmer (SPACE), Dly Mix, Dly Fdbk, Ens Mix (ECHO), Air, Low Cut, Tape
  Drive, Input, Output, Dry/Wet (TAPE), Evo Depth, Evo Speed (EVOLVE); Width is on SPACE and TAPE.
  Same value on every page;
- **talking values**: Freeze On: frozen, Evo Freeze On: paused, Grain Freeze On: holds, Orbit On:
  loops, Evo Grain On: evolves, Dly Sync / Evo Sync Off: free / On: tempo, Rev Mode Lush: wide,
  Freeze Mode Classic: loop / Spectral: still, Quality Eco: low CPU / High: best; times,
  frequencies and levels with their unit ("450 ms", "3.5 kHz", "0.0 dB");
- column captions sit above the panels and segment captions belong to their control, so no text
  lies on a touch area (`plugins/Nebula/skin_check.py`, run by every skin build).

The Nebula 1.29 / 1.30 screen (1.9; same 8 pages, same Q-Links, same sound; details in Nebula's
README, "Pages and Q-Links"):
- **signal flow** top right of every page: MOTION, then IN → GRAIN → STRINGS → TAPE → ECHO →
  REVERB → OUT, the stages the page works on lit (IN = Input, Low Cut, Air; ECHO = wow, ensemble,
  delay; OUT = Width, Dry/Wet, Output; MOTION = evolution, Orbit, Morph);
- **status texts**, big and warm beside the name: CAPTURE "Stored" and RECALL "Ready" once a
  moment is stored, RE-EVOLVE "Gen n" (read from the published evolution state when the MPC
  redraws the control; before the first press the plain Off / On);
- **groups**: the subtitle names the function key's group (PLAY, SPACE, ECHO, TONE, MOTION,
  LAYERS) and the nebula leans to its colour (rose, sky blue, violet, orange, mint, gold). The
  pages themselves are unchanged: regrouping them as in Nebula 1.29 would move the screen Q-Links;
- knob arcs and fader fills in the **family colour**; **icons** on CAPTURE ◉, RECALL ↺, RE-EVOLVE ⟲;
  each choice's **name inside its segment** (Rev Mode, Freeze Mode, Str Range, Quality...);
- **talking values**: "40 %", Dry/Wet "Dry" at 0 and "Wet" at 100, "Off" where 0 turns a stage
  off (Shimmer, Dly Mix, Ens Mix, Tape Drive, Evo Depth, Wow, Morph, Grain Mix, Reverse, Str Mix),
  "Mono" at Width / Grain Spread / Str Spread 0, Randomness "Periodic" / "Random" at its ends;
- **dimmed controls** while their stage is off: Grain Mix 0 (the GRAIN page), Str Mix 0 (the
  STRINGS page with Root / Scale, which only tune the strings), Dly Mix 0 (Dly Fdbk, Sync, Div,
  Time, Tone), Ens Mix 0 (Ens Depth), Morph 0 (Morph Target). They still work (touch, Q-Link).
The skin grows from 4.2 to 5.3 MB.

**Program Mode Q-Links** (the 16 most performative controls, parameters 0–15): Output, Dry/Wet,
Input, Rev Mix, Size, Shimmer, Bloom, Freeze, Dly Mix, Dly Fdbk, Ens Mix, Tape Drive, Evo Depth,
Evo Speed, Air, Low Cut.

## Parameters
| # | Name | Range | Default | What it does |
|---|---|---|---|---|
| 0 | Output | −24..+6 dB | 0 | master level |
| 1 | Dry/Wet | 0–100 % | 50 | input vs processed chain |
| 2 | Input | −24..+12 dB | 0 | level into the chain (tape drive) |
| 3 | Rev Mix | 0–100 % | 60 | reverb inside the chain (equal power) |
| 4 | Size | 0–100 % | 65 | reverb size / decay 1.2–29 s |
| 5 | Shimmer | 0–100 % | 20 | pitch-shifted feedback in the reverb (≤ 45 % loop gain) |
| 6 | Bloom | 0–100 % | 40 | slow diffusion swell |
| 7 | Freeze | Off/On | Off | reverb holds its tail forever, no new input (300 ms crossfade) |
| 8 | Dly Mix | 0–100 % | 15 | delay |
| 9 | Dly Fdbk | 0–95 % | 40 | delay feedback (soft-limited) |
| 10 | Ens Mix | 0–100 % | 30 | 3-tap ensemble chorus |
| 11 | Tape Drive | 0–100 % | 10 | asymmetric tape saturation |
| 12 | Evo Depth | 0–100 % | 35 | how far the evolution moves the FX |
| 13 | Evo Speed | 0–100 % | 30 | segment length 120 s → 2 s |
| 14 | Air | 0–100 % | 30 | 5 kHz shelf 0..+8 dB |
| 15 | Low Cut | 20–500 Hz | 40 | high-pass at the chain input |
| 16 | Rev Pre | 0–250 ms | 25 | pre-delay |
| 17 | Rev Damp | 0–100 % | 35 | high damping in the reverb |
| 18 | Rev Mode | Classic/Lush | Lush | Lush = 8 modulated lines + 4-head shifter (Nebula 1.8) |
| 19 | Shim Intvl | +12/+7/+19/−12 | +12 | shimmer interval (Lush) |
| 20 | Dly Sync | Off/On | On | delay synced to the MPC tempo (120 BPM if none) |
| 21 | Dly Div | 1/64 … 2/1 | 1/8D | synced delay time |
| 22 | Dly Time | 10–2000 ms | 450 | free delay time |
| 23 | Dly Tone | 0.5–12 kHz | 3.5 k | low-pass in the delay feedback |
| 24 | Ens Depth | 0–100 % | 50 | ensemble modulation |
| 25 | Wow | 0–100 % | 0 | tape wow + flutter (pitch wobble, up to 4 ms) |
| 26 | Width | 0–150 % | 100 | stereo width of the wet signal |
| 27 | Randomness | 0–100 % | 50 | smooth periodic path ↔ random path |
| 28 | Variation | 0–100 % | 50 | how far RE-EVOLVE departs from the original path |
| 29 | Orbit | Off/On | Off | evolution locked to the song position while playing |
| 30 | Orbit Len | 4–64 bars | 8 | orbit length |
| 31 | Evo Freeze | Off/On | Off | stops the evolution clock |
| 32 | CAPTURE | button | | every press stores the evolution position |
| 33 | RECALL | button | | every press glides back to the stored position |
| 34 | RE-EVOLVE | button | | every press starts a new variation |
| 35 | Quality | Eco/Normal/High | Normal | Eco = Classic reverb; High = 2× oversampled tape |
| 36 | Evo Sync | Off/On | Off | 1.2: evolution segment = Evo Div bars of the MPC tempo (instead of Evo Speed) |
| 37 | Evo Div | 1/2 bar … 32 bars | 16 bars | 1.2: synced segment length (1/2, 1, 2, 4, 8, 16, 32 bars) |
| 38 | Morph Target | the 25 program names | Nebula Space | 1.3: the program Morph moves towards (B) |
| 39 | Morph | 0–100 % | 0 % | 1.3: from your settings (A) to the target program (B); 0 = off |
| 40 | Grain Mix | 0–100 % | 0 % | 1.4: dry / grain cloud balance (equal power); 0 = stage off |
| 41 | Grain Size | 20–500 ms | 120 ms | 1.4: grain length (±15 % per grain) |
| 42 | Grain Dens | 1–40 /s | 12 /s | 1.4: grains per second (±30 % jitter) |
| 43 | Grain Pitch | 0 / +12 / +7 / −12 st / Random | 0 st | 1.4: grain transposition (Random = one of the four per grain) |
| 44 | Grain Spray | 0–100 % | 20 % | 1.4: start position up to 1 s further back |
| 45 | Grain Spread | 0–100 % | 60 % | 1.4: random stereo position per grain |
| 46 | Reverse | 0–100 % | 0 % | 1.4: share of grains played backwards |
| 47 | Grain Freeze | Off/On | Off | 1.4: stop recording; the cloud keeps playing what it holds |
| 48 | Freeze Mode | Classic / Spectral | Classic | 1.5: what Freeze does (see Spectral Freeze) |
| 49 | Evo Grain | Off/On | Off | 1.6: the evolution moves Grain Mix / Spray (see Grain) |
| 50 | Root | C … B | C | 1.7: key of the strings (not a program value: a program change keeps it) |
| 51 | Scale | Free / Minor / Dorian / Phrygian / Lydian / Min Pent | Free | 1.7: scale of the strings (Free = root, 2nd, 4th, 5th; not a program value) |
| 52 | Str Mix | 0–100 % | 0 % | 1.7: dry / strings balance; 0 = off |
| 53 | Str Decay | 1–30 s | 8 s | 1.7: ring time (T60) of each string at its pitch |
| 54 | Str Bright | 0–100 % | 50 % | 1.7: dark (upper partials die fast) … bright |
| 55 | Str Spread | 0–100 % | 70 % | 1.7: stereo width of the bank (low strings left, high right) |
| 56 | Str Range | 1 / 2 / 3 Oct | 2 Oct | 1.7: octaves of strings from the root in octave 3 |
| 57 | Str Detune | 0–100 % | 15 % | 1.7: fixed mistuning per string, up to ±12 ct (slow beating) |
| 58 | Shim Blend | 0–100 % | 0 % | 1.10: a second shimmer voice a fifth above the interval (Classic and Lush) |
| 59 | Shim Mode | Normal / Reverse / Swell / Both | Normal | 1.10: Reverse = backwards shimmer; Swell = the space ducks at every input onset and blooms back |
| 60–63 | Macro 1–4 | 0–100 % | 0 % | 1.10: performance knobs, three routes each |
| 64–87 | Mac1–4 Dest A / Amt A / Dest B / Amt B / Dest C / Amt C | the 22 destinations, ±100 % | Off, 0 % | 1.10: Macro × Amt = how far the destination moves (100 % = its whole range) |
| 88–91 | Chaos Rate / Walk Rate / Follow Time / Follow Gain | 0.01–5, 0.01–5 Hz, 10 ms–3 s, 0–100 % | 0.2, 0.2 Hz, 300 ms, 50 % | 1.10: the sources (as Nebula 1.37; Follow = the input level after Input) |
| 92–103 | Mod1–4 Src / Dest / Depth | Off / Chaos / Walk / Follow, the 22 destinations, ±100 % | Off, Off, 0 % | 1.10: four mod slots |
| 104–105 | Binaural / 3D Depth | Off/On, 0–100 % | Off, 70 % | 1.10: the wet Pan as a 3D azimuth for headphones (as Nebula 1.41) |

Parameter ids and order are permanent (projects store them); new ones will be appended.

## Shimmer voices, macros, mod sources and 3D (1.10)
Nebula's 1.32–1.41 features where they make sense for an effect, with the same names, ids and ranges.
- **Shim Intvl** now sets the Classic shimmer too (it was Lush only); **Shim Blend** adds a second
  shimmer voice a fifth above the interval; **Shim Mode** Reverse plays the shimmer backwards, Swell
  ducks the reverb input and the shimmer at every *input onset* and lets them bloom back (an effect
  gets no notes: a fast and a slow envelope of the input, an onset = the fast one 8 dB over the slow
  one and above −60 dBFS, at most one per 150 ms, applied on the next 128-sample tick), Both = both.
  Swell suits sparse material (voice, chords); on a dense drum loop the space stays mostly ducked,
  which is why no factory program uses it. A 1.9 project with Rev Mode Classic loads Shim Intvl +12
  (Classic ignored the setting then): the same sound, except a trace of the opening Lush crossfade
  every instance does at load (measured −84 dBFS, `tests/fxmodtest.cpp`).
- **Four macros** (MACROS / MACRO AMT pages on function key 1): Macro 1–4, each moving three
  destinations by Amt (±100 % = the destination's whole range; Low Cut, Grain Size / Dens and Str
  Decay in octaves of their range). A macro at 0 = no route, bit for bit.
- **Mod sources** (MOD / SOURCES pages on function key 5): four slots, each a source — **Chaos** (a
  Lorenz attractor), **Walk** (a random walk) or **Follow** (the input's level: attack Follow Time / 4,
  release Follow Time; Follow Gain 50 % = −60…−12 dBFS; read after Input, Low Cut and Air) — a destination and a depth. Follow → Rev Mix
  with a negative depth is a ducking reverb: the space opens in the pauses. Nebula's LFOs, planets and
  Vox LFO are not here (the evolution is the effect's slow motion; there are no voices). The maths of
  Chaos / Walk is Nebula's own (`src/NebulaSources.h`, shared). CAPTURE / RECALL keep the Chaos and Walk
  state (exact replay, as Nebula 1.44) and the project saves it (extra state schema 8).
- **Destinations** (22): Size, Shimmer, Bloom, Rev Mix, Rev Damp, Dly Mix, Dly Fdbk, Ens Mix, Tape,
  Air, Low Cut, Width, Pan, Dry/Wet, Shim Bld, Grn Mix / Size / Dens / Spry, Str Mix / Dcy / Brt; slots
  and macros add up, slewed ~20 ms on the 128-sample grid, on top of the evolution (then the usual
  ~50 ms knob glide). A route to Grn Mix / Str Mix / Dry/Wet opens that stage from 0.
- **Pan and Binaural**: Pan is new on the wet signal (after Width): an equal-power balance, or with
  **Binaural** On a 3D azimuth for headphones — the interaural delay of a spherical head (up to
  0.66 ms), a head-shadow low-pass and level difference on the far ear, **3D Depth** — the same code as
  Nebula's (`src/NebulaBinaural.h`, shared). Centred, Binaural On = Off to float rounding.
- Late parameters: programs set them (1.9 programs: all off), Morph glides Shim Blend, the macros,
  the source rates, Follow Gain and 3D Depth (route depths and destinations stay A). Not in the
  evolution. Projects before 1.10 load everything off.
- Programs 31–34: SYNTH Reverse Halo (Reverse shimmer + Blend), VOX Ducked Bloom (Follow ducks reverb
  and delay), FX Chaos Orbit (Chaos → Pan in 3D, Walk → Width, Chaos → Shimmer; headphones), SYNTH
  Macro Space (1 Space, 2 Echo, 3 Grain, 4 Dark).
- Nothing runs while no route has a source / macro, a destination and a depth, Shim Blend is 0, Shim
  Mode Normal, Classic at +12 and Binaural Off: every 1.9 program bit for bit (`tests/fxregress.cpp`,
  775 runs). `tests/fxmodtest.cpp`.

## Program Morph (1.3, MORPH page)
**Morph Target** picks a factory program (B); **Morph** moves the effect from your current
settings (A, the values on screen) towards it: 0 % = A (exactly the 1.2.1 sound), 100 % = B (the
same as selecting B with your discrete settings kept; measured bit for bit). Morph never writes
parameters, so the knobs keep showing A and stay editable while morphing.
- Morphed (in their own domain: Low Cut, Dly Time, Dly Tone in log space): Output, Dry/Wet,
  Input, Rev Mix, Size, Shimmer, Bloom, Dly Mix, Dly Fdbk, Ens Mix, Tape Drive, Evo Depth, Evo
  Speed, Air, Low Cut, Rev Pre, Rev Damp, Dly Time, Dly Tone, Ens Depth, Wow, Width, Randomness,
  Variation. Not morphed (stay A): Freeze, Rev Mode, Shim Intvl, Dly Sync, Dly Div, Orbit, Orbit
  Len, Evo Freeze, the buttons, Quality, Evo Sync, Evo Div. 1.4: Grain Mix / Size / Dens / Spray
  / Spread / Reverse morph; Grain Pitch and Grain Freeze stay A. 1.5: Freeze Mode stays A. 1.6: Evo
  Grain stays A. 1.7: Str Mix / Decay / Bright / Spread / Detune morph; Str Range, Root and Scale
  stay A.
- Morph glides (0 → 100 % in 0.5 s) and is applied on the 128-sample control grid, so a fast
  Q-Link turn never clicks and the output does not depend on the MPC's block size (bit for bit);
  a new Morph Target while morphing crossfades in 0.5 s.
- Not part of the programs (a program change keeps Morph and its target); saved with the
  project; projects saved before 1.3 load Morph 0. Not a Program Mode Q-Link (those stay
  parameters 0–15). CPU: about +1 % of the effect's own load while Morph is above 0.

## Grain (1.4, GRAIN page = function key 6)
A granular cloud made from what comes in: the effect records its input (after Input / Low Cut /
Air, mono) into a 3 s ring and plays short overlapping slices of it (Hann window), each at its
own position, stereo place, direction and pitch. The engine is Nebula 1.15's (`plugins/Nebula/
src/NebulaGrain.h`, shared, not copied): same parameters, ids and ranges.
- **Grain Mix** 0 % = off (the stage is skipped: exactly the 1.3 sound). The cloud is level-
  normalised (1 / √(overlap)), so 100 % is about as loud as the input.
- **Size / Dens**: long and sparse = slow smeared swells; short and dense = a buzzing scatter.
  **Spray** reaches up to 1 s back (smears time), **Spread** places each grain in the stereo
  field, **Reverse** plays a share of the grains backwards, **Grain Pitch** transposes them
  (0, +12, +7, −12 st or Random among these).
- **Grain Freeze** stops recording: the cloud keeps playing the last ~3 s it heard, after the
  track goes silent (switching Freeze on / off never clicks: grains never read across the write
  point). The ring is recorded only while Grain Mix is above 0: turning Grain on starts a fresh
  recording.
- Pool by Quality: Eco 12 grains, Normal 32, High 48 (a full pool skips new grains). Settings
  latch on the 128-sample control grid and every random choice is a hash of the evolution seed
  and the grain number: same input, same cloud, whatever the MPC's block size (RE-EVOLVE gives
  a new variation of the cloud too).
- Programs 21–24 use it (below). A program change sets the Grain values of the program (Grain
  off for programs 0–20) and always starts Grain Freeze Off. Projects saved before 1.4 load
  Grain off. Not a Program Mode Q-Link (those stay parameters 0–15).
- **Evo Grain** (1.6, GRAIN page, third column; default Off): the evolution also moves the cloud,
  lightly: Grain Mix × (1 + 0.5 × lane × Evo Depth) (never below half the knob, never opens a cloud
  at Grain Mix 0) and Grain Spray ± 0.3 × Evo Depth, on two of the evolution's lanes (the ones that
  move Bloom and Air). Applied on the 128-sample control tick before the stage latches, so it is
  block-size independent and follows CAPTURE / RECALL / RE-EVOLVE / Orbit / Evo Sync / Evo Freeze
  like every evolved control. A program value: programs 0–24 set it Off, 25–27 On. Projects saved
  before 1.6 load Off. Not morphed (discrete).
- CPU: worst case (Size 500 ms, Dens 40, Random pitch) on the heaviest program ×1.21 in Normal
  (+0.13 % desktop ≈ +2–3 % of an MPC core), ×1.17 Eco, ×1.20 High (table under CPU).

## Strings (1.7, STRINGS page = function key 6 pressed again)
A bank of sympathetic strings tuned to a key: whatever comes in excites them, and the notes of the
input that meet a string make it ring and keep ringing after the input stops, like the free
strings of a sitar or of a piano with the sustain pedal down. The engine is Nebula 1.18's
(`plugins/Nebula/src/NebulaStrings.h`, shared, not copied): same parameters, ids and ranges.
- **Str Mix** 0 % = off (the stage is skipped: exactly the 1.6 sound). Out = dry × (1 − 0.3 × Mix)
  + strings × Mix (ramped over 128 samples: no click).
- **Root / Scale** set the key (Equal temperament): the strings sit on the notes of the scale (Free
  = root, 2nd, 4th, 5th: no third, fits major and minor) from the root in octave 3 (C3–B3) upwards
  over **Str Range** (1–3 octaves) plus the root on top. FX has no Harmony page, so these two
  live on the STRINGS page; they are the key of your song, not part of a program (a program change
  keeps them, like Quality). Changing them while the strings ring fades the moved strings out
  (60 ms) and starts them on the new notes: no click, no pitch glide through old content.
- **Str Decay** (1–30 s, ring time at the string's pitch), **Str Bright** (how long the upper
  partials last), **Str Spread** (stereo width), **Str Detune** (fixed per-string mistuning up to
  ±12 ct: a slow beating against the input).
- Strings by Quality: Eco 6, Normal 10, High 16 (Nebula Normal 12: the FX chain is lighter, so 12
  would cost more than the 20 % budget on the heaviest program; the 10 most consonant notes are
  kept: root, fifth, fourth, … lower octaves first). Delay lines are allocated in prepare(); settings
  latch on the 128-sample control grid (same output whatever the MPC's block size).
- Programs 28–30 use it (below). A program change sets the Str values of the program (Str Mix 0 for
  0–27). Projects saved before 1.7 load Strings off (Root C, Scale Free). Not moved by the
  evolution, not a Program Mode Q-Link (those stay parameters 0–15).
- Tested (fxstringtest): every string of three Root / Scale / Range sets rings within 0.01 ct of
  its note; Str Mix 0 bit-neutral; 40 s at every maximum below the limiter; block sizes
  bit-identical; no clicks at Mix / Root / Scale / Range jumps.

## Spectral Freeze (1.5, SPACE page, HOLD column)
**Freeze Mode** (under Width, in the HOLD column with Freeze) chooses what Freeze does:
- **Classic** (default): the reverb loop is held losslessly, as in 1.0-1.4 (bit for bit).
- **Spectral**: Freeze takes a "photo" of the reverb's sound (its spectrum over 0.37 s) and plays
  it back endlessly with slowly drifting random phases (FFT overlap-add, shared with Nebula 1.16:
  `../src/NebulaSpectral.h`). No loop, so no slow beat, no fade, no repeating pattern. The
  frozen layer glides in over ~0.6 s about half a second after the press; the input keeps passing
  dry and feeding the (hidden) live reverb. Freeze off: the live reverb glides back in 0.6 s and
  the frozen layer fades like a reverb tail (decay time from Size). Freeze on again while that
  tail sounds takes a new photo and moves to it smoothly.
- Not a program value (a program change keeps it, like Quality), not morphed. Projects saved
  before 1.5 (extra state schema < 5) load Classic. FFT 8192 at 44.1 / 48 kHz (16384 at 96 kHz),
  half in Eco; the work is spread evenly over the blocks; nothing runs unless Spectral is frozen
  or its tail still sounds.
- Measured (`plugins/Nebula/tests/spectest.cpp`, 60 s frozen, Dry/Wet 100, Evo Freeze on): short-
  term level (3 s) within ±0.38 dB on programs 0 / 6 / 16 / 20, Eco / High, 48 / 96 kHz; no line in
  the power-envelope spectrum (≤ 11 dB over its neighbourhood, Classic 29–42 dB); no clicks;
  release to silence; blocks 128 / 37 / 512 bit-identical; CPU per block flat (max 1.6× average).

## Evolution
Eight slow lanes from Nebula's `NebulaEvolve.h` move, around your knob values and scaled by
Evo Depth: Size (±15 %), Shimmer (×0.5–1.5), Bloom (±30 %), Ensemble depth (±35 %), Delay
feedback (±12 %, still ≤ 95 %), Air (±3 dB), Damping (±25 %), Width (×0.7–1.3). The lanes run on
an absolute 128-sample grid, so the result does not depend on the MPC's block size. CAPTURE /
RECALL / RE-EVOLVE work as in Nebula (every press acts, jumps glide over ~1.5 s); a program
change or a project load is never a press. The live and captured evolution positions are saved
with the project. While Freeze is on, the reverb size is held (moving line lengths would smear
the frozen tail); knob turns of Size apply when Freeze is released.

**Evo Sync (1.2).** Off (default) = Evo Speed, exactly as 1.1 (bit-identical). On = one evolution
segment lasts Evo Div bars of the MPC tempo (120 BPM if the host gives none). While the sequencer
plays, the evolution position *is* the song position divided by Evo Div: the same bar always gives
the same evolution, whatever the block size; play from the start, locate or a loop jump glide
there (~1.5 s); tempo changes are continuous. When stopped it keeps running at the synced rate
from where it is. RE-EVOLVE / RECALL still change the variation, but while playing synced the
position follows the song (as with Orbit). **Orbit keeps priority**: with Orbit on and the MPC
playing, the evolution wraps every Orbit Len bars, made of Orbit Len / Evo Div segments (at least
2). Evo Sync / Evo Div are not part of the programs (like Quality): a program change keeps them.
Projects saved before 1.2 load with Evo Sync Off.

## Programs (35)
**1.0 (0–7):** Nebula Space (init), Infinite Pad, Shimmer Halo, Frozen Hall, Tape Memory, Echo
Drift, Fifth Cathedral (+7 shimmer), Dark Abyss (−12 shimmer). Unchanged in 1.1.0 (bit-identical).

**1.1 sound bank (8–20), by use:**

| # | Program | What it is for |
|---|---------|----------------|
| 8 | DRUMS Room Glue | short dark room (Size 22 %, 30 % wet) that glues a kit |
| 9 | DRUMS Tape Crush | tape drive 60 % + wow, small room: dirty, compressed drums |
| 10 | DRUMS Shimmer Gate | short shimmer space (Size 30 %, pre-delay 40 ms), no bloom: "gated-ish" sparkle |
| 11 | VOX Plate | bright plate-like Lush space, 30 ms pre-delay, Low Cut 90 Hz |
| 12 | VOX Slapback | 110 ms free single echo, a touch of tape, small room |
| 13 | VOX Halo | +12 shimmer halo, 80 ms pre-delay, quarter-note echo |
| 14 | SYNTH Wide Ensemble | strong ensemble, Width 140 %, medium space |
| 15 | SYNTH Dub Delay | dark 1/4 echo, feedback 75 %, tape + wow |
| 16 | SYNTH Frozen Pad | Size 100 %, Bloom 90 %: an endless pad tail (press **Freeze** to hold it) |
| 17 | MASTER Subtle Air | 15 % wet: air shelf + small space, Low Cut 200 Hz on the wet path |
| 18 | MASTER Wide Tape | 25 % wet: light tape, ensemble, Width 130 % |
| 19 | FX Infinite Freeze | 85 % wet, +19 shimmer, Bloom 100 %: made to be frozen (press **Freeze**) |
| 20 | FX Evolving Drift | Evo Depth 70 %, Randomness 80 %, half-note echo, +7 shimmer, wow |

**1.4 Grain programs (21–24):**

| # | Program | What it is for |
|---|---------|----------------|
| 21 | DRUMS Grain Scatter | 60 ms grains, 24 /s, Spray 55 %, Spread 100 %, 25 % reversed: hits scattered across the stereo field over a small room |
| 22 | VOX Grain Choir | 220 ms grains an octave up (+12), Spray 35 %, Lush halo: a choir of the voice above it |
| 23 | SYNTH Grain Cloud | 300 ms grains, Spray 70 %, 30 % reversed, big Lush space: pads and leads into a drifting cloud |
| 24 | FX Reverse Grains | 420 ms grains an octave down (−12), 80 % reversed, −12 shimmer, Bloom 80 %: dark backwards swells (try Grain Freeze) |

**1.6 Evo Grain programs (25–27)** (Evo Grain On: the cloud breathes with the evolution):

| # | Program | What it is for |
|---|---------|----------------|
| 25 | SYNTH Breathing Grains | 240 ms grains, Evo Depth 70 %: a pad cloud that swells and thins, scattering more or less |
| 26 | VOX Drifting Grains | 180 ms grains a fifth up (+7), Evo Depth 60 %: a harmony cloud that drifts in and out of the voice |
| 27 | FX Grain Tides | 360 ms grains an octave down, half reversed, Evo Depth 85 %, Randomness 60 %: slow dark tides |

**1.7 Strings programs (28–30)** (sympathetic strings in the key you set with Root / Scale on the
STRINGS page; the program keeps your key):

| # | Program | What it is for |
|---|---------|----------------|
| 28 | DRUMS Ringing Strings | Str Mix 55 %, Decay 5 s, bright, 2 Oct, small room: hits make the strings ring in key |
| 29 | VOX String Halo | Str Mix 45 %, Decay 12 s, 2 Oct, Lush halo: a soft harp-like halo around the voice |
| 30 | SYNTH Sympathy | Str Mix 60 %, Decay 20 s, dark, 3 Oct, Detune 30 %: pads and chords bloom into a ringing bed |

**1.10 programs (31–34)** (shimmer voices, mod sources, macros, binaural):

| # | Program | What it is for |
|---|---------|----------------|
| 31 | SYNTH Reverse Halo | Lush, Shimmer 25 %, Shim Blend 30 %, Shim Mode Reverse: halos that rise backwards with a fifth in them |
| 32 | VOX Ducked Bloom | Follow → Rev Mix −40 %, Follow → Dly Mix −30 %: the space and the echoes open in the pauses of the voice |
| 33 | FX Chaos Orbit | Chaos → Pan 60 % with Binaural On (headphones), Walk → Width, Chaos → Shimmer: the space drifts around the head |
| 34 | SYNTH Macro Space | Macro 1 Space (Size, Rev Mix, Shimmer), 2 Echo (Dly Mix, Dly Fdbk, Width), 3 Grain (Grn Mix, Dens, Spray), 4 Dark (Air down, Tape, Low Cut) |

Programs set parameters 0–31: they never press CAPTURE / RECALL / RE-EVOLVE and keep the
instance's Quality and Evo Sync / Evo Div; every program starts with Freeze off (the "frozen" programs are set up so
that pressing Freeze holds a big tail). MASTER programs keep Dry/Wet ≤ 25 %. 1.4: Grain values come
with the program (Grain Mix 0 for 0–20), Grain Freeze always starts Off. 1.6: Evo Grain comes with the
program too (Off for 0–24). 1.7: Str values come with the program too (Str Mix 0 for 0–27); Root /
Scale do not. 1.10: the late values (Shim Blend … 3D Depth) come with the program too (all off for
0–30). Morph Target lists 35 programs: an automation lane of Morph Target recorded with an
older version (fewer choices, normalised) may land on a neighbouring program; saved projects keep
their target.

**Levels.** The 1.1, 1.4, 1.6, 1.7 and 1.10 programs are level-matched with Output trims (−6.5 … +1.7 dB) to Nebula Space
within ±1.5 dB (RMS, 5–20 s) on three test signals: pink-ish noise, a synthetic drum loop
(120 BPM) and a 220 Hz sine (fxtest section 7). The 1.0 programs were not changed, so their
spread stays as before (up to ±3.5 dB on the drum loop: long reverbs fill the gaps between hits).

## Safety
Delay feedback ≤ 95 % through a soft limiter; shimmer loop gain ≤ 45 % and off while frozen;
reverb loop gains < 1 except Freeze (lossless, no input); DC blockers after the tape and on the
wet path; stereo-linked limiter at −1.5 dBFS and a safety clip (linear to 0.9, never above 1.0);
non-finite samples are zeroed. 60 s of noise at Input +12 dB with every feedback, shimmer,
bloom, drive and mix at maximum, Freeze on for 25 s, in every reverb mode / interval / Quality:
no runaway (RMS 50–60 s within +0.7 dB of 10–20 s; the frozen tail holds within 0.5 dB over
15 s), peak ≤ 0.98.

## CPU
Desktop, % of real time of one core per instance (`tests/fxbench.cpp`: block 128, sine + noise
input, best of 5). The SDK estimates an MPC core at ×15–25 of this (Cortex-A17; the Live III's
Cortex-A55 is at least as fast):
| Case (1.2.1) | Eco | Normal | High | ≈ MPC core, Normal |
|---|---|---|---|---|
| Nebula Space (Lush) | 0.47 % | 0.59 % | 0.66 % | 9–15 % |
| Tape Memory (Classic) | 0.47 % | 0.48 % | 0.55 % | 7–12 % |
| Heaviest program (FX Evolving Drift) | 0.50 % | 0.62 % | 0.69 % | 9–16 % |
| Everything at max (Lush) | 0.51 % | 0.62 % | 0.69 % | 9–16 % |
| Mean of the 21 programs | 0.47 % | 0.58 % | 0.64 % | 9–15 % |

1.4 Grain on the heaviest program (FX Evolving Drift; `fxgraintest`, best of 5, desktop %):
| Case (1.4) | Eco | Normal | High |
|---|---|---|---|
| Grain off (= 1.3) | 0.50 % | 0.62 % | 0.70 % |
| Worst-case Grain (Size 500, Dens 40, Random) | 0.58 % (×1.17) | 0.76 % (×1.22) | 0.84 % (×1.20) |
| Grain programs 21 / 22 / 23 / 24 (Normal) | | 0.56 / 0.62 / 0.62 / 0.63 % | |

1.5 Spectral Freeze on the heaviest program (FX Evolving Drift, drum loop in; `spectest`, best of 5):
| Case (1.5) | Eco (FFT 4096) | Normal (FFT 8192) | High (FFT 8192) |
|---|---|---|---|
| Freeze off | 0.53 % | 0.65 % | 0.73 % |
| Spectral frozen | 0.63 % (×1.18) | 0.76 % (×1.17, budget ×1.20) | 0.84 % (×1.15) |

1.7 Strings on the heaviest program (FX Evolving Drift; `fxstringtest`, best of 5, desktop %):
| Case (1.7) | Eco (6 strings) | Normal (10) | High (16) |
|---|---|---|---|
| Strings off (= 1.6) | 0.46 % | 0.56 % | 0.66 % |
| Worst-case Strings (Mix 100, Decay 30 s, 3 Oct, Detune 100) | 0.52 % (×1.13) | 0.66 % (×1.18, budget ×1.20) | 0.80 % (×1.21) |
| Strings programs 28 / 29 / 30 (Normal) | | 0.57 / 0.62 / 0.63 % | |

Worst-case strings add about 0.1 % of a desktop core (≈ +1.5–2.5 % of an MPC core); 1.7 also made
the shared strings loop about a quarter cheaper (string by string, same output bit for bit), which
Nebula 1.19.1 gets too.

1.10.0: with every 1.10 feature off, fxbench (best of 5, interleaved, 1.9.0 vs 1.10.0) reads ×1.02 on
the mean of the programs in Eco / Normal / High (about +0.015 % of a desktop core): per-block reads of
the 48 new parameters and a per-tick check; nothing runs per sample (the Pan / Binaural stage is a separate
copy of the wet loop, Follow and Swell have their own loops, the sources' maths runs only when routed).
fxmodtest: program 0 with 4 routes, 4 macros and Binaural on ×1.06.

1.9.0: the Nebula 1.29 / 1.30 screen, skin and value texts only (shared `skin_build.py` /
`skin_art.py` / `skin_check.py` / `NebulaText.h` with Nebula 1.30.0): signal flow, status texts
(CAPTURE / RECALL / RE-EVOLVE, read with `readPub` in `formatValue`), group names and colours,
family-coloured arcs, icons, names inside the segments, % / Dry / Wet / Off / Mono value texts,
dimmed controls while their stage is off. Parameters, ids, order, defaults, programs, Q-Links and
the MPC Sample Knob FX mapping unchanged; `fxregress` 775 runs bit-identical vs 1.8.3.

1.8.0: clearer controls, skin and value texts only (shared `skin_build.py` / `NebulaText.h` with
Nebula 1.21.0, see Pages and Q-Links): family colours, linked marks, talking values and units,
touch-safe captions. Same output as 1.7.2 bit for bit (`fxregress` vs the 1.7.2 DLL); parameters,
ids, order, ranges and defaults unchanged.

1.7.2: touch fix, skin only (shared `skin_build.py` with Nebula 1.20.2). Pads and segment switches
(Freeze, Dly Sync, CAPTURE, RECALL, RE-EVOLVE, Evo Freeze, Orbit, Evo Sync, Evo Grain, Grain
Freeze, Rev Mode, Freeze Mode, Shim Intvl, Quality, Str Range) respond to touch and mouse again:
their text now sits above the button instead of on it (a label on a button takes the touch on the
MPC). Same output as 1.7.1 bit for bit; parameters unchanged.

1.7.1: same output as 1.7.0 bit for bit (`fxregress`, 775 runs, plain and FMA builds), shared with
Nebula 1.20.1: the reverb input diffusers run stage by stage over each 128-sample segment and the
sympathetic strings two at a time. Desktop performance core: within noise (mean −1 %); efficiency
core (closer to the MPC's in-order cores): −5…−8 %, strings programs −7…−9 % in Normal.

1.2.1 needs less CPU than 1.2.0 with exactly the same output (bit for bit, every program and
Quality mode): mean of the programs −2 % Eco, −17 % Normal, −25 % High (see PROGRESS.md). Eco
(Classic reverb) is still the cheapest mode; High now costs only ~10 % more than Normal.

## Latency
None reported to the host. Quality High adds 31 samples (0.7 ms) on the wet path; the dry path
is delayed by the same amount while High is on, so Dry/Wet stays phase-aligned.

## Not implemented
Nebula's synth engine, moods, Constellation and Colour (instrument only); of its mod matrix only
Chaos / Walk / Follow in four slots and the macros (1.10: no LFOs, planets, Flyby or Vox LFO; no
pressure / wheel: effects get no MIDI). Swell reacts to input onsets, not notes. The
evolution lanes move only Grain Mix / Spray, and only with Evo Grain On (1.6); they do not move
the Strings (1.7). Strings: Equal temperament only (Nebula's Just / Cosmic tuning needs its Harmony
page). No input
meter (the SDK has no meter widget). Hardware behaviour not yet verified (see PROGRESS.md).

## Build and test
```
python tools/build.py plugins/Nebula/NebulaFX
.sdk-tools/host_sim plugins/Nebula/NebulaFX/build/native/nebula-fx.dll test --wav plugins/Nebula/NebulaFX/build/test.wav
zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/NebulaFX/tests/fxtest.cpp -o <tmp>/fxtest.exe
<tmp>/fxtest.exe plugins/Nebula/NebulaFX/build/native/nebula-fx.dll          (add "levels" for section 7 only)
zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/NebulaFX/src plugins/Nebula/NebulaFX/tests/fxsynctest.cpp -o <tmp>/fxsynctest.exe
<tmp>/fxsynctest.exe                                                   (plugin built in, ~10 s)
zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/NebulaFX/tests/fxregress.cpp -o <tmp>/fxregress.exe
<tmp>/fxregress.exe <reference.dll> <new.dll>                          (~90 s)
zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/NebulaFX/tests/fxbench.cpp -o <tmp>/fxbench.exe
<tmp>/fxbench.exe <nebula-fx.dll> [reps] [other.dll]                  (CPU table, ~40 s)
```
`fxgraintest` (1.4: `zig c++ -O2 -std=c++17 -Iframework plugins/Nebula/NebulaFX/tests/fxgraintest.cpp`,
run `<nebula-fx.dll> [<1.3 dll>] [cpu]`, ~1 min): Grain params at 40–47 and defaults, Grain Mix 0
bit-neutral, level, 40 s at the extremes finite and below the limiter, same render twice and
blocks 128 / 37 / 512 / random bit-identical (also while morphing), Grain Freeze holds the cloud
after the input stops, state round trip, schema-3 and real 1.3 projects load Grain off, program
change applies / removes Grain and keeps Quality, Morph (continuous Grain params morph, Pitch
stays A) and the CPU table (worst case ≤ 1.25× in Normal). `soaktest` (shared, see
`plugins/Nebula/tests/README.md`) adds program 21 as a Grain case for FX 1.4.
`fxstringtest` (1.7: `zig c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src -Iplugins/Nebula/NebulaFX/src
plugins/Nebula/NebulaFX/tests/fxstringtest.cpp`, run `[<1.6 dll> new=<1.7 dll>] [cpu]`, ~2 min; NebulaFX.cpp
is compiled in): identity (50–57), Str Mix 0 bit-neutral, tuning of every string (soloed) within
0.5 ct, level, ring-out after the input, 40 s extremes, blocks 128 / 37 / 512 / random bit-identical
(also while morphing), no clicks at Mix / Root / Scale / Range jumps, state, schema-6 and real 1.6
projects load Strings off, programs / Root / Scale / Quality across program changes, Morph and the
CPU table (worst case ≤ 1.20× in Normal). `soaktest` adds program 30 as a Strings case for FX 1.7.
`spectest` (1.5, shared with Nebula: `plugins/Nebula/tests/spectest.cpp <nebula-fx.dll>
[<previous version's dll>]`, ~1.5 min) checks Spectral Freeze; `soaktest` adds Spectral cases
(program 6 x Eco / Normal / High x 3 rates in `full`, Init Normal in `quick`).
`morphtest` (1.3, shared with Nebula: `plugins/Nebula/tests/morphtest.cpp <nebula-fx.dll>
[<previous version's dll>]`) checks Program Morph; see `plugins/Nebula/tests/README.md`.
(`zig` = `.sdk-tools/zigenv/Lib/site-packages/ziglang/zig.exe` on Windows.) `fxtest` (Windows,
~15 s): identity, the 60 s max stress test in all modes, silence after the tail (also after
Freeze), Dry/Wet 0 % bit-transparent, block 128 vs 37 bit-identical on all programs, no click on
Freeze / Rev Mode / Quality / Shim Intvl / RE-EVOLVE / RECALL, evolution state save / load, and for
every program: Freeze Off, MASTER Dry/Wet ≤ 25 %, Quality kept, levels on noise / drum loop / sine
(new programs ±1.5 dB of Nebula Space) and the CPU table (~40 s in all). `fxsynctest`: Evo Sync /
Div layout and defaults, segment = division within 1 sample over 60 s at 90 / 120 / 174 BPM (all
divisions), blocks 128 / 37 / 512 identical, tempo changes while playing without a jump, stopped
runs on at the synced rate, locate glides, 120 BPM fallback, Orbit priority, Sync Off ignores Evo
Div, state round trip, 1.1 projects load Off, program change keeps it. `fxregress` (1.2.1: 525
runs): every program × Quality × blocks 128 / 37 × stopped / playing × Evo Sync Off / On, + Orbit,
bit-identical between two builds; the reference is the previous commit built in a temporary
`git worktree` with `.sdk-tools` copied in (copy its DLL under another file name). For a "same
sound" change also compare builds made with `-mcpu=x86_64_v3` (FMA, like arm64). `fxbench`:
CPU of every program and the all-max case in Eco / Normal / High; with a second DLL both are
timed interleaved and the ratio printed (`FXBENCH_PROGS=-1,0,20` limits the programs).

The touch UI is `skins/` (copied as-is by the build). After changing `ui.json` or parameters:
build once, run `python plugins/Nebula/NebulaFX/make_skins.py`, build again.

The source includes Nebula's DSP headers from `plugins/Nebula/src` (relative include), so build
it from this repository with the zig toolchain. Changes to those headers must keep Nebula
bit-exact (`plugins/Nebula/tests`).

## Credits and licences
**Licence.** © 2026 KD (Karma Dealer), [PolyForm Noncommercial License 1.0.0](../LICENSE): free for
any noncommercial use, not to be sold or used commercially (the SDK framework stays MIT, inMusic).

All DSP is original code by KD, shared with Nebula: Householder FDN (Jot 1991, Stautner &
Puckette 1982), Schroeder allpass diffusers (Schroeder 1962), delay-line pitch shifters,
polyphase halfband FIR (Kaiser window), "lowbias32" hash constants by Chris Wellons (public
domain), 1.5 Spectral Freeze: own radix-2 FFT and STFT overlap-add (Allen & Rabiner 1977), random-
phase resynthesis (own code), Xorshift32
(Marsaglia 2003). Built on the MPC Plugin SDK framework (MIT, inMusic).
