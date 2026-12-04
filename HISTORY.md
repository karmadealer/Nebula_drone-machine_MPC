# Nebula — developer history

Technical notes per version, for whoever works on the code: what changed inside, what stayed bit for bit,
which tests prove it. What changed *for the player* is in [CHANGELOG.md](CHANGELOG.md); how each feature works
is in the [README](README.md); the test harnesses are described in [tests/README.md](tests/README.md).

## 1.68.0 — DST programs (plan 2026-12-04 "Distopia", phase 4)

No new parameter (still 418), schema 50, version 7800. Twelve factory programs and eight appended mod destinations.
The plan's reference instrument was only an idea of the sound: no code, data or names taken from it.
- **Destinations**: `Move::Dest` gets `kPower, kAmpAtk, kAmpRel, kFenvAtkD, kDriveD, kCityLvlD, kEvtRateD, kCityDistD`
  (41–48) after Shm Mode; `kDest167 = kPower`, `kFirst168Dest = kAmpAtk`. One list of 49 choices for Mod1–8 Dest,
  Mac1–4 Dest A/B/C and Press / Wheel Dest 1–2 (`exDsts = dsts`): POWER keeps index 41 in the Express lists, where it
  was the 42nd choice since 1.65, and is new in the mod-slot / macro lists. Projects store plain values, so every
  stored index keeps its meaning. Two places store normalised values and are remapped on load (NebulaState.h
  `oldDest`): LIVE scenes and MUTATE history entries (from schema 41) saved before schema 50 are read through their
  old list (Mod / Mac Dest 41 choices, Press / Wheel Dest 41, from schema 47 42).
- **POWER** as a mod destination: `modCur_[kPower]` adds to the pressure / wheel POWER amount before its clamp.
- **The other seven** (`apply168()`, NebulaControls.h): bases captured in readParams (`Base168`: Attack, Release,
  Flt Env Atk, Tape Drive, City Level, Event Rate, Distance) and applied per block and per control tick through
  `applyExtMod()` only while a route uses one of them (`ext168_`), so a program without such a route is 1.67 bit for
  bit. Amp Atk / Amp Rel / FEnv Atk: time × 2^(4 m) in 1/24-octave steps (m clamped ±1.5; Attack 1 ms–20 s, Release
  10 ms–30 s); the envelopes are set again only when a value changes. Drive, City Lvl (× the Mute City gain), Evt Rate,
  Distance: base + 0.6 m, clamped 0–1. A City route never switches CITY on.
- **Macro value texts**: *Power*, *Swell* (Amp Atk, FEnv Atk; a negative Amp Atk *Snap*), *Tail*, *Drive*, *City*,
  *Events*, *Far* (negative *Near*).
- **Programs**: the **DST** family, 168–179, appended after TOUR in `kProgOrder` (no Init, like TOUR). One shared base
  (two saws, Sub Shape Parabola, LP24 Warm at 1100 Hz, the filter envelope with Bite, Vel Bright, Key Track, Vox LFO
  vibrato with VLFO Delay, Ens Vintage, Ping-Pong 1/4 dotted with Dly Sat, Rev Vast, WATER Rain, CITY, Press Dest 1
  POWER 60 %) plus a few overrides per program (scene, key, cutoff, envelope, levels). Macros: M1 Amp Atk 60 / FEnv Atk
  60 / Amp Rel 50, M2 Water Level 100 / Rev Send 20, M3 POWER 70 / Drive 40, M4 City Lvl 60 / Evt Rate 50 /
  Distance −60. XY (prog(), family DST): X → Amp Atk 60, FEnv Atk 60, Amp Rel 50 (three free slots), Y → Water
  Level 100. Master −7.0 … −10.7 dB: loudtest −19.74 … −19.85 LUFS (tests/loudness-1.51.md).
- **Skin**: the destination lists have 49 choices: the list card is 5 columns × 10 rows (`listcard_1263x601`,
  `listcard_1256x578` replace the 9-row cards). No page changed; still 32. Previews in `design/preview-1.68/`
  (MACROS with the DST macros). Italian cheat sheet: the DST family, the new destinations.
- **Tests**: new **`tests/dsttest.cpp`** (see tests/README.md; `ear` prints a band / share table, `wav <folder>`
  renders each program). Harnesses that count the destination choices (41 / 42 → 49) or the programs (168 → 180)
  updated: gaptest, macrotest, srctest, srccaptest, xytest (DST: X Swell, Y Water), ordertest, bintest, reartest,
  bhtest, tgttest, brasstest (POWER at 41 in every list), uitest. regress (148 programs × 2 blocks) and regressq
  (1019 runs) bit-identical vs 1.67.0, the `-DNEBULA_SCALAR` builds too; Nebula FX fxregress 875 runs bit-identical;
  dsttest PASS with the 1.67 DLL and the scalar build; uitest, xytest, brasstest, citytest, cosmostest, efxtest,
  livetest, skytest, ordertest, muttest, macrotest, progtest, locktest, undotest, watertest, graintest, gaptest,
  srctest, srccaptest, bintest, reartest, bhtest, tgttest PASS; skin_check, ui_audit, validate PASS (0 warnings).
  host_sim: seed 7 PASS; seed 1234 fails only on JOURNEY / FADE OUT not restored, exactly as 1.67.0 (the 1.60
  live-latch design).
- **CPU** (dsttest `cpu`, desktop, 3-note chord, 10 s; vector = the arm64 path, `-DNEBULA_SCALAR` = the arm32 path):
  Start Here 1.7 % of real time on both; the DST programs ×1.47–1.60 of it (vector) and ×1.47–1.60 (scalar), the
  most Neon Tower / Pyramid Hall (brass, two effects, Water and City at once), the least Frozen Rain. A route to a
  1.68 destination costs one small function per control tick. Not measured on the device.

## 1.67.0 — city (plan 2026-12-04 "Distopia", phase 3)

Nine parameters appended after Ens Mode (409–417), schema 49, version 7700. A new stage, `src/NebulaCity.h`
(`struct City`), written from scratch (no outside code; the plan's reference instrument was only an idea of the sound).
- **Layout**: `kCityOn, kCityLvl, kCityScene, kCityTone, kEvtRate, kEvtMix, kCityDist, kCityWidth` are program values
  (the tail of `rhyProg_` continues, `kX3Def[]` + 8); `kMuteCity` is live (`isLive`, `scnSet_` 0) and stays outside the
  tail (`kX3End = kMuteCity`). Schema 49: `stagedPreCity_` → adoptEvoState() puts everything from CITY on to its
  default for an older project. Init Layer gets an 8th choice *City* (resets kCityScene … kCityWidth, keeps CITY and
  City Level); the layer mutes become 7 (`kMutes`, `muteParam(6) = kMuteCity`). Mute City has no pad note (the map's
  28 notes are taken).
- **Stage**: like Cosmos, a 32-sample chunk tick (`cityTick()` in NebulaModulation.h: key table, Black Hole / program
  layer pitch multiplier, seed `Stars::seed(varSeed) ^ 'CITY'`) and `render()` into the synth bus after the sky
  layers, before the Black Hole. Seven beds weighted by `kScene[7][7]` (the lead plus one to three neighbours,
  0.5 s smoothing; a bed at 0 is skipped and cleared), four events (Zap ×2, Flame ×1, Siren ×1, Clink ×2 voices)
  spawned at 0.6 × rate^1.6 per second, Event Mix as four triangular weights. Hums on the root in MIDI 31–42 (log
  glide); Holo / Neon blend root and 50 Hz mains by Cosmos Key; zap, siren and clink pitches on key notes with
  probability Cosmos Key. Bus: Distance → 12 dB/oct low-pass 16 kHz … 1.1 kHz, gain 1 − 0.35 d, crossed echo 97 /
  141 ms (fb 0.28) send 0.45 d^1.5, width × (1 − 0.5 d); City Tone tilt at 900 Hz; M/S width; level × CITY (50 ms) ×
  drone presence (0.5 s in, 1.5 s out) × Mute City. Randomness `hashRnd(seed, lane, chunk)`; ramps by absolute position,
  so any block size renders the same. `needsRun()` false while the level is 0: CITY off = 1.66 bit for bit.
- **SIMD**: talkers, cars and clink modes run as 4 lanes (`C4` = `F4`, NEON on arm64 / SSE on the desktop; a scalar
  struct with the same operations under `-DNEBULA_SCALAR` / arm32). Scalar vs vector < −200 dB.
- **Memory**: the echo lines, 2 × 8192 floats (64 KB) at 44.1 / 48 kHz, allocated in prepare().
- **MUTATE**: Lock FX, while CITY is on: City Tone 30–70, Distance 20–80, City Width 50–90, Event Rate 10–60 (only if
  > 0). Mut Dir: Darker / Brighter → City Tone 15 / 85 and Distance 85 / 10; Wider → City Width 100; Calmer /
  Livelier → Event Rate 5 / 70 (only if > 0). Not a mod-matrix destination (same deferral as Cosmos).
- **Skin**: ARP → **ARP CITY** (8 characters; files `bg_arpcity.jpg`, `dim_arpcity_*`, `call_arpcity_*`; the old `*_arp*`
  files removed). Column 4: CITY, City Scene (menu), City Level, City Tone; column 2 under Accent: Event Rate, Event
  Mix, Distance; City Width in COSMOS' empty slot 15, Mute City on MIXER slot 14 (under Mute Cosmos, `mute` icon),
  Init Layer pad *City*. Captions *ACCENT & CITY EVENTS*, *CITY · AMBIENCE LAYER*, *HISS, TONE, CITY WIDTH*, *MUTE ·
  MORE LAYERS*; subtitle *Arp & City Ambience*; FLOW lights LAYERS on ARP CITY; DIMS / CALLS: CITY; FAMILIES: CITY,
  City Level, Mute City level, City Scene / City Tone / Event Mix tone, Event Rate motion, Distance / City Width
  space. Value texts *On: alive*, *Traffic: street* … *Rooftop: above*, *Rare / Some / Busy / Riot*, *Metal / Sparks /
  Mixed / Fire / Alarm*, *Close / Street / Block / Far*. Still 32 pages. Previews in `design/preview-1.67/`. Italian
  cheat sheet: the 9 controls, the ARP CITY page, Init Layer and MIXER.
- **Tests**: new **`tests/citytest.cpp`** (see tests/README.md; `wav <folder>` renders each bed and event to listen
  to). uitest: Init Layer by index of 8, + the City case; efxtest / brasstest check their layout with `>=`. regress
  (148 programs × 2 blocks) and regressq (1019 runs) bit-identical vs 1.66.0, and regressq of the `-DNEBULA_SCALAR`
  builds (1.67 vs 1.66) too; Nebula FX fxregress 875 runs bit-identical; perftest PASS vs 1.66; citytest PASS with
  the 1.66 DLL and the scalar build; uitest, cosmostest, livetest, skytest, efxtest, brasstest, ordertest, muttest,
  macrotest, progtest, locktest, undotest, watertest PASS; skin_check, validate PASS, build 0 warnings. host_sim: 418
  parameters, seed 7 PASS, Nebula FX PASS; seed 1 fails only on STORE saved on and not restored (the 1.60 live-latch
  design: 1.66 fails the same way on seeds 2, 8, 10–12 with STORE / JOURNEY / FADE OUT).
- **CPU** (citytest `cpu`, desktop i7-1355U pinned to CPU 2, Init with 8 notes, 10 s, best of 7 interleaved, two runs;
  vector = the arm64 path, `-DNEBULA_SCALAR` = the arm32 path): plain Init 2.3–2.5 % / 2.5–2.6 % of real time;
  Traffic ×1.07–1.12 / ×1.12, Crowd ×1.10–1.15 / ×1.13–1.15, Wind ×1.03–1.07 / ×1.04–1.06, Holo Hum ×1.10–1.11 /
  ×1.10–1.11, Plant ×1.10–1.12 / ×1.10–1.11, Neon Buzz ×1.07–1.10 / ×1.08–1.09, Rooftop ×1.03–1.08 / ×1.02–1.04,
  Traffic + events ×1.10–1.11 / ×1.09–1.12, Crowd + events Far ×1.14–1.16 / ×1.13–1.15. Defaults: bench vs 1.66.0
  (both DLL orders, and the scalar builds) ×1.00 ± noise. Not measured on the device: host_sim runs the native build
  only.

## 1.66.0 — effects (plan 2026-12-04 "Distopia", phase 2)

Three parameters appended after VLFO Delay (406–408), schema 48, version 7600; Rev Mode gets a third choice. Written
from scratch (no outside code). All the DSP is in `NebulaFx.h`, shared with Nebula FX, which never calls the new
setters and keeps its buffer sizes (the new `prepare()` arguments default to the old ones).
- **Layout**: `kDlyMode, kDlySat, kEnsMode` are program values: the tail of `rhyProg_` continues (`kX3Def[]` + 3,
  the static_assert holds). Schema 48: `stagedPreX5_` → adoptEvoState() sets every parameter from Dly Mode on to its
  default for an older project. Rev Mode *Classic / Lush / Vast*: an appended choice, so stored plain values keep
  their meaning; two places store it normalised and convert: a LIVE scene saved before schema 48 (loadExtraState():
  ≥ 0.5 → Lush) and the capture hash (soundHash() reads Rev Mode as its index, the 1.65 normalisation, so captures
  stay Exact). MUTATE never touches Rev Mode.
- **Dly Mode / Dly Sat** (`StereoDelay::setExt()`, per FX tick before `set()`): both off = the 1.65 `process()`;
  otherwise `processExt()`. Ping-Pong: the mono input sum enters the left line, the left repeats (× feedback) feed the
  right line read at 1.5 × the delay time (2 : 3, synced too), the right repeats feed the left again; a switch blends
  the right tap, the feedback sources and the line inputs over 50 ms (`ppCur_`), so ringing echoes re-route without
  a click. Sat: an offset tanh per repeat before the tone filters, unity gain at low level (the 70 Hz high-pass removes
  the offset), blended by the amount gliding like the feedback; it also lowers the tone low-pass by up to 1.2 octaves.
  The right line is prepared for 3.05 s (Ping-Pong at Dly Time 2 s reads 3 s).
- **Ens Mode** (`Ensemble::setVintage()`): Vintage moves the sweep 0.45 → 0.55 Hz, the flutter 5.3 → 6 Hz and 1.5 ×
  deeper, and rolls the wet taps off at 7 kHz (one pole per side), all blended by `vin_` over 50 ms. Normal runs the
  1.65 loop unchanged; Vintage (or its fade) runs its own out-of-line copy (`processVintage()`): with the Vintage
  branches inside the one loop the whole plugin measured 2–6 % slower than 1.65 at the defaults (bench pinned, both
  DLL orders; isolated by building 1.66 with the 1.65 Ensemble / StereoDelay / ShimmerReverb classes in turn: only the
  Ensemble mattered, the larger buffers and the reverb dispatch did not). After the split: ×1.00 ± noise.
- **Rev Mode Vast** (`ShimmerReverb::setVast()`, after `setLush()`; `revLush_` stays on with Vast except in Eco):
  measured first, Classic 29.2 s / Lush 29.6 s at Rev Size 100 %, so the maximum stays ~30 s and Vast lengthens the
  smaller sizes. The 8 FDN lines × 2.4 (`kVastScale`, the `scale` of `set()` × 2^(log2 2.4 × vastCur_)), decay
  `vastDecay()` = 2.9 + 26.1 s^1.5 (vs 1.2 + 28 s²), the Lush line modulation (1 + vastCur_) × as deep and a second
  in-loop allpass per line (`vap_`, primes 163…509 × sr/44.1k) blended by a × vastCur_; the wet × √(2.4 × Classic
  decay / Vast decay) keeps a held sound at Lush's level. A switch moves the line lengths geometrically over 1.5 s
  (the tail bends ≤ ~1.5 st), and waits while Freeze holds the loop. `processLush<V>` is a template (V = false: the
  1.65 Lush expressions); the Classic loop moved out of `process()` unchanged (`processClassic()`, also Vast's loop in
  Eco). Spectral Freeze takes the Vast decay time.
- **Memory**: +~0.75 MB per instance at 44.1 / 48 kHz, allocated in prepare() (never in process()): the Vast lines
  +210 KB (`DelayLine` rounds to powers of two) and the Ping-Pong right line +512 KB (2^18 instead of 2^17 floats);
  twice that at 96 kHz. Nebula FX unchanged.
- **Skin**: FX page row 4 (was empty): Ens Mode (column 1, Q-Link 1, switch), Dly Sat (column 2, Q-Link 2, knob),
  Dly Mode (column 3, Q-Link 3, switch); column 4 stays empty. Captions *DELAY · ECHOES & SAT*, *ECHO TIME ·
  PING-PONG*; DIMS: Dly Sat / Dly Mode dim with Dly Mix, Ens Mode with Ensemble (`dim_fx_03/13/23.jpg` new); try lines
  for FX and REVERB; FAMILIES: Dly Mode / Ens Mode space, Dly Sat tone. Value texts: Dly Sat *Off* / *Warm* / *Thick* /
  *Dark*, *Stereo: wide* / *Ping-Pong: 2:3*, *Normal: smooth* / *Vintage: warble*, *Vast: endless*. Still 32 pages.
  Previews in `design/preview-1.66/`. Italian cheat sheet: the 3 controls, Vast under Rev Mode, page notes, *Prova:*.
- **Tests**: new **`tests/efxtest.cpp`** (see tests/README.md; its `cpu` mode pins to `BENCH_CPU` and repeats
  `BENCH_REPS` times). bench, perftest, regressq, freezetest, guardtest, lushtest, offtest, qualtest, shimtest,
  texturetest, tgttest: Lush is now set by index / 0.5 (Rev Mode has 3 choices). regress (148 programs × 2 blocks),
  regressq (1019 runs) bit-identical vs 1.65.0 (with MPC_PLUGIN_FOLDER), Nebula FX fxregress 875 runs bit-identical vs
  1.65.0's FX build; efxtest PASS with the 1.65 DLL and a `-DNEBULA_SCALAR` build; freezetest, guardtest, lushtest,
  qualtest, shimtest, texturetest, tgttest PASS; offtest PASS (its CPU-flat check failed once per run under load on
  a different case each time, PASS rerun alone with BENCH_CPU=2); skin_check, validate PASS, build 0 warnings.
  host_sim: 409 parameters, seeds 1 and 7 PASS, Nebula FX PASS; seeds 1234 / 11 fail only on FADE OUT saved on and
  not restored (the 1.60 design; 1.65 passed them only because its random draw differed).
- **CPU** (efxtest `cpu`, desktop i7-1355U pinned to CPU 2, Init with 8 notes, 10 s, best of 7 interleaved, two runs;
  vector build = the arm64 path, `-DNEBULA_SCALAR` = the arm32 path): Init 2.23 % (vector) / 2.32–2.37 % (scalar) of
  real time; Ping-Pong ×1.00–1.01 / ×1.01–1.02, Dly Sat 70 % ×1.03–1.05 / ×1.02–1.04, Ping-Pong + Sat ×1.02–1.03 /
  ×1.02–1.04, Vintage ×1.01–1.04 / ×1.03–1.04, Vast ×1.08–1.09 / ×1.10–1.13 (re Lush ×1.02–1.03 / ×1.03–1.04),
  everything ×1.15–1.16 / ×1.14–1.21. Defaults: bench vs 1.65.0 (both DLL orders) ×1.00 ± noise. Not measured on the
  device: host_sim runs the native build only.

## 1.65.0 — brass voice (plan 2026-12-04 "Distopia", phase 1)

Nine parameters appended after Sat Range (397–405), schema 47, version 7500. Written from scratch (no outside code;
the plan's reference instrument was only an idea of the sound).
- **Layout**: `kSubShape, kFenvAmt, kFenvAtk, kFenvFall, kFenvSus, kEnvBite, kVelBright, kKeyTrack, kVlfoDelay` are
  program values: the tail of `rhyProg_` continues (`kX3Def[]` extended, `x4Def()` for NebulaSetup, the
  static_assert holds). Schema 47: `stagedPreX4_` → adoptEvoState() sets every parameter from Sub Shape on to its
  default for an older project. Flt Mode gets a sixth choice (*LP24 Warm*), Press / Wheel Dest a 42nd (*POWER*,
  `Move::kNumDest`): appended choices, so stored plain values keep their meaning.
- **Sub Shape**: `par01()` (NebulaFx.h) = sin01() without its refinement line (a parabola per half cycle, 3rd
  harmonic ≈ −28 dB) and `f4par01()` (NebulaSimd.h, NEON / SSE / scalar fallback); the sub loop takes the Sine
  path unchanged when Sub Shape is Sine.
- **Filter envelope** (per voice, per 32-sample control tick): `fenvTick()` = linear attack (Flt Env Atk), then an
  exponential fall to Sus (three time constants per Flt Env Fall), release with the amp release time (Hold Fade
  while a HOLD fades); Bite = an extra term that follows the attack peak and decays in 40 ms. `voiceCut()` adds
  Amt × (env + bite) + Vel Bright × ±2 oct (velocity 0.55 = centre) + Key Track × (note − 60) / 12 to `cutLogNow_`
  (the shared log cutoff after LFO and matrix, now kept per tick) and sets the voice's own SVF coefficients only
  when its cutoff or resonance changed (`cutSet` / `resSet`). `fenvOn_` false (Amt, Vel Bright and Key Track 0) =
  the 1.64 shared-coefficient path, bit for bit.
- **LP24 Warm**: two SVFs in series. The resonant stage is the existing filter state (so a crossfade between modes
  shares it as before); a second state pair per voice (`fw` / `fwr`) with a fixed k = √2 (Q 0.707) follows it;
  linear stages commute, so the order does not change the response. Scalar `renderFilterExt()` and the SIMD
  `filterExtRunG<G>()` (new `f3` state array); reset when the mode is entered.
- **VLFO Delay**: each voice counts control ticks since its note-on (`age`); the Vox LFO → Pitch vibrato is scaled
  by smoothstep(age / delay) until the delay has passed.
- **POWER**: an Express route set to POWER is no matrix route (`exDst_ = 0`, `exAmt_ = 0`, its depth in `exPow_`),
  so everything that reads the routes sees 1.64. modTick() sums pressure / wheel × depth (clamped −1…1.5) into
  cutoff (+0.5 = 1.5 oct), detune (+0.5) and the bus gain (+0.25, ≈ +1.9 dB) through the usual route slew;
  readParams() adds 0.30 × POWER to Tape Drive and 0.35 to Ensemble mix (per block). 0 adds nothing.
- **Skin**: ENGINE column 4 row 4 Sub Shape (switch, Q-Link 4); OSC MOD regrouped: column 1 Sub1 Level / Sub1 Div /
  Sub2 Level / Sub2 Div (MIX_TOP_EXCEPT for Sub2 Level), column 2 Flt Env Amt / Atk / Fall / Sus (Q-Links 14 / 10 /
  6 / 2), column 3 Cross FM / XFM Mode / XFM Tone / Env Bite (Bite Q-Link 3), column 4 LFO Depth / LFO Rate / Vel
  Bright / Key Track (8 / 4); MOVE column 4 row 3 VLFO Delay (Q-Link 8). Captions *OSC 2 PITCH · SUB WAVE*, *SUBS ·
  OCTAVES BELOW*, *FLT ENV · OPEN & FALL*, *CROSS FM & ENV BITE*, *CUTOFF · LFO, VEL, KEY*, *DIRECTION · VIBRATO*;
  subtitles *Subs, Filter Env, FM & LFO*, *Movement, 3D & Vibrato*; DIMS Sub Level → Sub Shape; try lines for
  ENGINE, FILTER, OSC MOD, MOVE, EXPRESS. FAMILIES: the filter controls and Sub Shape tone, VLFO Delay motion.
  Still 32 pages. Previews in `design/preview-1.65/`. Italian cheat sheet: the 9 controls, LP24 Warm, POWER, page
  notes and *Prova:* lines.
- **Tests**: new **`tests/brasstest.cpp`** (see tests/README.md). flttest: Flt Mode has 6 choices (`kModes`), the
  extremes and the no-click sequence include LP24 Warm; gaptest: Press Dest has one more choice; tgttest reads Flt
  Mode × 5. modnewtest: the Press / Wheel lists may have one more choice than the slots. Whole suite PASS (48 harnesses
  incl. brasstest, perftest vs 1.64.0; soaktest quick; regress 148 programs × 2 blocks and regressq 1019 runs bit-identical vs 1.64.0, with
  MPC_PLUGIN_FOLDER so both DLLs load the textures; graintest, coltest and offtest CPU checks rerun alone with
  BENCH_CPU=2 after failing under load), ui_audit, skin_check, validate PASS, build 0 warnings. host_sim: 406
  parameters, seeds 1 and 11 PASS; seed 7 fails only on JOURNEY saved on and not restored (the 1.60 design, as other
  seeds in 1.64).
- **CPU** (brasstest `cpu`, desktop i7-1355U pinned to CPU 2, Init with 8 notes, 10 s, best of 7 interleaved; the
  vector build = the arm64 path, a `-DNEBULA_SCALAR` build = the arm32 path): Init 1.61 % (vector) / 2.13 % (scalar) of
  real time; LP24 Warm ×1.07 / ×1.07, filter envelope + Bite + Vel Bright + Key Track ×1.04 / ×0.95 (within the noise),
  everything on ×1.11 / ×1.08, Parabola vs Sine sub (50 %) ×1.02 / ×1.01. Unpinned runs scattered by ±20 %, so brasstest
  pins and keeps loose bounds. The per-voice coefficients cost one exp2 + tan per voice per 32 samples only while that
  voice's cutoff moves. Not measured on the device: host_sim runs the native build only.

## 1.64.0 — extras (plan 2026-12-03, phase 3b)

Eleven parameters appended after Init Layer (386–396), schema 46, version 7400. Night runner session (phase 3b; the
first 04:36 session stalled at 04:54 with the engine written and uncommitted, the runner resumed it at 06:40: line
endings of the touched files put back as committed, the rest finished here).
- **Layout**: `kMutDir` (386) is a MUTATE setting like Mutate Amt (`scnSet_[kMutDir] = 0`, never in a program: it
  sits between `kInitLayer` and the tail). `kTideTime … kSatRange` (387–396) are program values: the tail of
  `rhyProg_` continues there (`kX3First`, `kNumX3`, `tailParam(k)`, `tailIdx(i)`, `isTail(i)`; `kNumTail` = rhythm +
  Cosmos + extras; `kX3Def[]` with a static_assert). `isLive()` now names Mute Cosmos and Init Layer explicitly (it
  was `i >= kMuteCosmos`). prog(), parameterChanged() (program change) and the Program Morph setup use the
  tail helpers. Schema 46: `stagedPreX3_` → adoptEvoState() sets every parameter from Mut Dir on to its default for
  an older project.
- **Mut Dir** (NebulaSetup.h `mutLean()`): Random = the 1.63 press bit for bit (skytest with the 1.63 DLL: five
  presses, same parameters). A direction halves the random part (`a = 0.5 × Mutate Amt`) and then moves that
  direction's parameters from their value before the press towards a target, `f = Amt × (0.5 + 0.5 u)` of the way
  (log parameters in log steps; `u` from mutRnd(press, param, 9), so a reload repeats it). Locks hold their
  families, a stage's parameters move only while it plays. Darker / Brighter: Cutoff, Air, Reso Bright, Rev Damp,
  Dly Tone, Shimmer, Str Bright, Cosmos Tone, Noise Tone, Tex Tone. Wider: Spread, Detune, Tex Width, Ens Mix / Depth,
  Rev Size / Mix, Str Spread, Water / Cosmos / Star Width. Calmer / Livelier: LFO Rate / Depth, Vowel Move, Dly
  Feedbk, Drive, Drop Density, the four matrix LFO rates, Evo Speed, Movement, Pulse, Star Density. The history
  (MUT BACK) records it like any press.
- **Tide** (mod source 15, appended; Move::kSources 16): `tideVal_` = sine of `tidePh_`, advanced per control tick by
  `kChunk / (sr × Tide Time × 60)`, or with Tide Bars (8–256) the song position / (bars × beats per bar) while the
  MPC plays (a synced LFO: same bar, same value). Only while a route uses it (`tideOn_`); otherwise 0 and the phase
  at the start. Tide Time's text reads *Free: 10 min* while Tide Bars is synced (like Star Rate). New unit "min" in
  withUnit().
- **NebulaSky.h** (new): `Sky` = Endless + Satellite. Endless: 8 octave components + a fifth above each (⅓ level),
  bell sin²(πx/8) over the octaves, the place q glides one octave per Endless Time; at a wrap the components shift
  one slot with their phases / ramps, the new one enters at 0 (no click: skytest's largest step at a wrap is below
  the step a quarter second earlier). Scale mode holds on each key step and glides in the last quarter. The 16
  components render four at a time (F4: NEON on the MPC, SSE on the desktop). Satellite: one voice (sine + 2nd /
  3rd harmonic, vibrato growing over the note, 23 s pan drift) walking the key notes from D4 over 1–3 octaves, a new
  note every Sat Pace on the absolute clock, choices from EvoLanes::hashRnd(seed, lane, note) (deterministic), a
  rest one note in seven, Sat Glide = the pitch's one-pole time. Both × the drone's presence (0.25 s in, 1.2 s out)
  and their level (50 ms); `needsRun()` false while both are 0 and silent: skyTick() and render() are not called
  (the 1.63 path). keyTable() split out of cosTick() (shared key table: Cosmos, Endless, Satellite). Satellite is
  muted by Mute Stars (`muteG_[1]`). Gains: Endless 100 % ≈ −17 dB re the drone (Water −20 dB), Satellite ≈ −14 dB.
- **Skin**: ui.json — MUTATE column 3 row 2 Mut Dir (menu knob, Q-Link 11); STARS column 4 Satellite / Sat Pace /
  Sat Glide / Sat Range (Q-Links 16 / 12 / 8 / 4); EVOLVE column 3 Endless / Endless Dir / Endless Time / Endless
  Mode (15 / 11 / 7 / 3), column 2 rows 3–4 Tide Time (visibleWhen Tide Bars Free) / Tide Bars (6 / 2). make_skins:
  captions *SATELLITE · SLOW LINE*, *STEADY · TIDE SOURCE*, *ENDLESS · RISE FOREVER*, *KEY & WHICH WAY*; subtitles
  *Constellation & Satellite*, *Evolution, Tide & Endless*; EVOLVE's flow lights LAYERS; CALLS + Endless, Satellite
  (golden halo while 0; both top of their column); DIMS Endless → Dir / Time / Mode, Satellite → Pace / Glide /
  Range; try lines for STARS, EVOLVE, MUTATE. skin_build FAMILIES: Endless / Satellite level; Sat Range / Endless
  Mode key; the rest motion. Still 32 pages. Previews in `design/preview-1.64/` (+ STARS / EVOLVE `_on`). Italian
  cheat sheet: the 11 controls, STARS / EVOLVE / MUTATE notes and *Prova:* lines.
- **Tests**: new **`tests/skytest.cpp`** (see tests/README.md; 27 checks PASS with the 1.63 DLL as reference). Twelve
  harnesses chose a mod source by `chN(k, 15)` / `k / 14` / `nSrc = 15`: now 16 (bhtest, bintest, gaptest, livetest,
  modnewtest, qualtest, reartest, rhythmtest, srccaptest, srctest, tgttest, xytest); uitest no longer requires Init
  Layer to be the last parameter. Whole suite PASS (52 harnesses incl. skytest; soaktest quick; regress 148 programs
  × 2 blocks and regressq 1019 runs bit-identical vs 1.63.0; perftest vs 1.63.0; coltest's Eco CPU check rerun
  alone), ui_audit, skin_check, validate PASS, build 0 warnings.
- **host_sim**: 397 parameters; seeds 1, 7, 11 PASS; other seeds (1234, 99, 2, 3, 5) fail only on STORE / JOURNEY /
  FADE OUT saved on and never restored on (the 1.60 design; 1.63 at seed 99 passes only because the random draw
  differs with 386 parameters).
- **Deferred: Resample → Texture.** The Texture engine plays WAV files decoded in prepare(); taking the looper's
  take as a texture needs a buffer shared between the two stages, a state format that stores up to 20 s of audio
  in the project (the looper's take is not saved today) and a memory check on the Live III. Not safe for an
  unattended run; the looper's own resampling is unchanged.

## 1.63.0 — UI pack (plan 2026-12-03, phase 3a)

One parameter appended after Mute Cosmos, schema still 45 (Init Layer holds no state: it always rests at None, an
older project simply has it at its default), version 7300. Night runner session (phase 3a).
- **Parameter 385 Init Layer** (`kInitLayer`, choice None / Water / Stars / Grain / Strings / Texture / Cosmos,
  live): `isLive(i)` is now `kLiveFirst <= i < kRhyFirst || i >= kMuteCosmos`; `scnSet_[kInitLayer] = 0` (so not in
  progSet_ either), never in a program (it is after `kTailEnd`). `liveParamChanged()` → `initLayer(k)` on the
  thread that wrote it (the MPC's UI thread, like MUTATE): `set(i, param(i).def)` for every parameter of the layer
  that is not already at its default (a hand edit: parameterChanged → liveEdited, the MPC shows the values), except
  the kept ones (Water: WATER, Water Level; Stars: CONSTELL, Star Level; Grain Mix; Str Mix; Tex Mix and the Texture
  slot; Cosmos: COSMOS, Cosmos Level; the mutes are other parameters). Ranges: `kWaterOn + kNumWater`, `kStarOn ..
  kStarWidth`, `kGrainMix + kNumGrain`, `kStrMix + kNumStr`, `kTexMix + kNumTex`, `kCosFirst .. kTailEnd`. Then
  `quiet(kInitLayer, 0)` + `requestDisplayUpdate()` (the same pad acts again) and `initShown_` for the text
  (*Water reset*; at rest *Tap a layer*). Layers at their defaults: nothing written, bit-identical output (uitest).
- **Live texts**: `muteSnap_` (bit k = mute k still fading, set in liveTick() after the mute ramp; a change sets
  `dispReq_`): the mute pads read *Fading* (on, fading out) / *Back in* (off, fading in), else *On* / *Off*.
  `barSnap_` (bit 0 = MUTATE, bit 1 = COLLAPSE waiting for the Quantize bar line, from `pendMut_` / `colPend_` and
  `pendWait_`): formatPlain() answers *Next bar* for them before their own texts. Atomics only; nothing per sample.
- **XY per family** (`prog()`, NebulaSetup.h): the two XY routes in the last free mod slots now depend on the name's
  family prefix, always to a stage the program already runs (else the 1.57 pair): WTR X → Wtr Lvl +60; GRN X →
  Grain Dens +50, Y → Grain Spray +50; TEX X → Tex Scan +60; SYM X → Str Bright +50, Y → Str Decay +40; PLS X →
  Pulse +40; ARP X → Strum +40; SHM X → Shimmer +60; COL X → Vowel ±35 (formant on) or Reso Mix +40; FLT Y → Reso
  +30; MOV Y → Width +60; TOUR X → its own stage in the Macro 4 order (water, texture, grain + Y spray, strings +
  Y decay, pulse, strum). BHL's Macro 1 → Horizon rule still comes first (TOUR Black Hole uses it). At rest (XY 0 %)
  a route adds exactly 0: **regress vs 1.62.0 PASS (148 programs × 2 block sizes) and regressq PASS (983 runs, all
  162 programs of 1.62)**, i.e. the changed routes are inaudible until the pad moves. (A first draft also routed
  TEX Y → Tex Mix: XY X and Y both read *Texture*, dropped for Rev Send.)
- **TOUR programs** 162–167 after CSM (`kProgOrder`): TOUR Gate and Duck, Euclid Sky, Cosmos Radio, Arp Steps,
  Black Hole (Sparks 70 %, Euc Sparks 5, explicit macros with Macro 1 → Horizon 30), Step Cloud (slot 1 Steps →
  Cutoff 35, Seq Glide 40); the others take the standard macros. Levels (`loudtest prog=162-167`; first pass at
  guessed Masters −27.9 … −18.9 LUFS): −19.80 … −19.85 LUFS, true peaks −7.8 … −8.8 dBFS. Masters: Gate and Duck
  +0.1, Euclid Sky −9.9, Cosmos Radio −7.5, Arp Steps −5.3, Black Hole −8.6, Step Cloud −7.9. ("&" avoided in names.)
  Closes the 1.61 deferral "factory programs using the rhythm".
- **Skin**: CLOUD columns 1 / 3 and RESONATE columns 1 / 3 reordered so the module Mix is row 1 (the rest of each
  column one row down; same parameters, so only those Q-Link numbers moved). `make_skins.check_mix_top()` fails the
  build if a CALLS switch is not row 1 (exceptions: FX Ensemble under Tape Drive, MOVE Binaural under Gravity).
  `TRY` (make_skins) → `skin_build.TRIES`: a Text label (TEXT_REMAP: Data → Parameter 0, so the Live III draws it)
  at y 604–626 across the four columns, 15 px muted, ≤ 110 characters; every page must have one. MIXER column 4
  rows 3–4: pad row for Init Layer with **named pads** (PADROWS 4th element; pads past the names not drawn,
  13 px upper-case captions); caption *MIDI · INIT A LAYER*. `NO_QLINK` (skin_build `no_qlink`): Init Layer's
  Q-Link entry is −1 on every page (a turn would reset at every step). FAMILIES: Init Layer = level. Previews in
  `design/preview-1.63/` (+ MIXER `_on`: *Water reset*, Mute Water *Fading*). Italian cheat sheet: Init Layer,
  XY X / Y per family, MIXER / CLOUD / RESONATE notes, a *Prova:* line per page (make_cheatsheet renders the new
  `prova` key), the six TOUR programs and a TOUR paragraph.
- **Tests**: new **`tests/uitest.cpp`** (see tests/README.md). bhtest's Sparks check allows TOUR Black Hole 70 %;
  xytest accepts the family destinations (X: Cutoff / Horizon / the family module, Y: Rev Send / Grain Spray / Str
  Decay / Reso / Width) and checks every program's texts against its routes; ordertest expects 168 programs and lets
  TOUR open without an Init. Whole suite PASS (47 harnesses incl. uitest, soaktest quick; regress / regressq /
  perftest vs 1.62.0 built in place), ui_audit (Init Layer allowed without a Q-Link: `TAP_ONLY`), skin_check,
  validate PASS, build 0 warnings.
- **host_sim**: as 1.62 — seeds 7 and 99 PASS (386 parameters restored); the default seed 1234 fails only on STORE /
  FADE OUT saved on and, by design, never restored on.

## 1.62.0 — Cosmos (plan 2026-12-03, phase 2)

16 parameters appended after Step 16, schema 45, version 7200. Night runner session (phase 2).
- **Parameters 369–384**: COSMOS (bool), Cosmos Level (70), Cosmos Key (80), Cosmos Width (70), Whistlers (40),
  Whistle Fall (0.5–6 s, 2), Mag Chorus (30), Chorus Rise (50), Pulsar (0), Pulsar Rate (choice: 0.25 Hz, 0.5 Hz,
  CP 1919 = 0.748 Hz, 1, 2, 4 Hz, Vela 11.19 Hz, Crab 29.95 Hz; default CP 1919), Euc Pulsar (Off, 1–16 hits),
  Pulsar Tone (50), Cosmic Hiss (25), Radio Static (0), Cosmos Tone (50 = flat), then **Mute Cosmos** (live).
  `kCosFirst = kCosmosOn`, `kTailEnd = kMuteCosmos`: the program values after the live block are now the *tail*
  `kRhyFirst..kTailEnd` (rhythm + Cosmos): `rhyProg_` holds `kNumTail` values (`tailDef(k)` = `kRhyDef`, then
  `kCosDef`), so prog(), orderPrograms(), the program change, morph targets / morph params, progSet_ and scnSet_ take
  Cosmos with no new vector. `isLive(i)` = the 1.60 block **or `kMuteCosmos`** (scnSet_ 0, liveText, never in a
  program; soundHash skips it). `stagedPreCos_` (schema < 45): every parameter from kCosFirst at its default.
- **`src/NebulaCosmos.h`** (new): `Cosmos`, rendered per chunk piece after Water and before the Black Hole layers
  (`NebulaVoices.h`), ticked by `Nebula::cosTick()` after `waterTick()` (NebulaModulation.h) only while COSMOS is on
  or the stage still sounds. Five layers: whistlers (4 sine sweeps falling ~3 octaves onto key notes G3–G4 on the
  dispersion curve log f = end + (start − end)(1 − x)²), magnetosphere chorus (6 rising chirps, key note C5–E6 up
  5–12 st onto a key note, density on an 11 s swell), pulsar (a 1.5 ms noise burst into a TPT band-pass on the key
  note nearest C2 + 48 st × Tone, Q 12–30; free clock with sample-accurate onset inside the chunk, or Euc Pulsar on
  `rhyFire_ && Rhythm::euclid(rhyK_, eucPulsar_, steps, rotate)`), cosmic hiss (150 Hz–6 kHz noise band breathing on
  17 s, plus three Q-45 band-passes on key notes in D5–D7, share = Cosmos Key), radio static (crackle 40/s at full,
  a 1.8 kHz noise band gated by 0.6 s station segments, a heterodyne sine gliding 0.4 s to a key note G5–C7 every
  2.5 s). Tone = tilt around a 900 Hz one-pole (2 × Tone: 50 % = flat), Width = M/S. Gain = Cosmos Level × Mute
  Cosmos (`muteG_[5]`) × COSMOS (50 ms) × presence (drone gate / Hold: 0.25 s in, 1.2 s out); 0 → `clear()` and
  `needsRun()` false. Every choice = `EvoLanes::hashRnd(seed ^ "COSM", lane, chunk)`; sweeps / gains / increments
  ramp by absolute chunk position; the pulsar's run flag is decided per chunk from the state at its start and its
  burst snaps to 0 per sample (a per-piece snap made blocks 128 / 37 differ at −80 dB in the first draft).
  The key table `cosHz_[128]` (mask from Scale, or the held notes' pitch classes with Scale Free; Just / Cosmic cents
  like bhSpark) is rebuilt only when its signature changes; new events × 2^(cents/1200) of the redshift + Parallel
  progression (like the water's tuned events).
- **Euc Pulsar** joins the rhythm grid: `eucPulsar_` (0 unless COSMOS on and Pulsar > 0) is part of `rhyTickOn_`.
- **Mute Cosmos**: `muteG_[6]`, `muteParam(k)` (k < 5: kMuteWater + k, 5: kMuteCosmos); the mute fade loops run over
  six layers; pad note +21 (was reserved) toggles it; liveText "On" / "Off".
- **Texts**: COSMOS *On: listens*; Cosmos Key *Free* / *Loose* / *In key*; Whistlers *Rare* … *Storm*; Whistle Fall
  *Fast* / *Falling* / *Slow*; Mag Chorus *Distant* / *Dawn* / *Storm*; Chorus Rise *Slow* / *Rising* / *Chirps*;
  Pulsar Tone *Thump* / *Tick* / *Glass*; Hiss / Static *Faint* …; Pulsar Rate *Vela 11 Hz*, *Crab 30 Hz*; Cosmos
  Tone *Darker 40 %* / *Flat* / *Brighter 40 %*; Width *Mono* at 0.
- **Programs**: CSM Init, Whistler Night, Dawn Chorus, Pulsar Clock (Euc Pulsar 5/16), Deep Field, Shortwave Ghosts,
  appended after BHL (`kProgOrder`): numbers 156–161, every older number unchanged. Macros explicit (Macro 1 = Rev
  Send + Width). Levels (`loudtest prog=156-161`; first pass at the guessed Masters −16.1 … −19.7 LUFS):
  −19.78 … −19.82 LUFS, true peaks −8.2 … −9.9 dBFS. Masters: Init −6.1, Whistler Night −9.3, Dawn Chorus −11.1,
  Pulsar Clock −10.1, Deep Field −11.7, Shortwave Ghosts −9.8.
- **Skin**: COSMOS after WATER on LAYERS (32 pages = the MPC limit; MIXER LAYERS' sixth page). Columns: stage
  (COSMOS, Level, Key, Width), whistlers & chorus, pulsar (Rate / Euc as menus), hiss & static & tone (row 4 empty).
  Mute Cosmos = MIXER column 3 row 3 (caption *MUTE · TEX, COSMOS*). FAMILIES (level: COSMOS, Level, the five layer
  amounts, Mute Cosmos; key: Cosmos Key; space: Cosmos Width; motion: Whistle Fall, Chorus Rise, Pulsar Rate, Euc
  Pulsar; tone: Pulsar Tone, Cosmos Tone), DIMS (COSMOS dims the page; Pulsar dims Rate / Euc / Tone), CALLS +
  COSMOS, BOOLS + Mute Cosmos, icon *mute*, FLOW LAYERS, seed 514. Previews in `design/preview-1.62/` (+ COSMOS /
  MIXER `_on`). Italian cheat sheet: page, 15 controls, Mute Cosmos, the six CSM programs.
- **Tests**: new **`tests/cosmostest.cpp`** (see tests/README.md). regress vs 1.61.0 PASS (148 programs × 2 block
  sizes bit-identical), regressq PASS (947 runs; the reference has 156 programs, so both compare the unchanged
  ones). rhythmtest's layout check accepts parameters after Step 16; ordertest expects 162 programs; perftest's
  "CPU Guard is the last parameter" (stale since 1.53, failed on 1.61 too) now checks its permanent id 290. Whole
  suite PASS (45 harnesses; looptest / stringtest failed only their CPU-ratio checks while make_skins ran beside
  them, PASS alone; ordertest / rhythmtest / perftest rerun after the updates above), soaktest quick PASS, ui_audit,
  skin_check, validate PASS, build 0 warnings. CPU (desktop, cosmostest): every layer at full
  ×1.14–1.16 of the plain drone. Mute Cosmos: once faded the stage is silent, but the bus stages that heard it
  (reverb-free, Rev / Dly Mix 0) keep a −84 dB re drone trace for a few seconds (checked < −75 dB).
- **host_sim**: as 1.61 — every check PASS except the state round trip at the default seed 1234 (JOURNEY saved on,
  by design never restored on); seeds 7 and 99 PASS.

## 1.61.0 — rhythm (plan 2026-12-03, phase 1b)

35 parameters appended after CC Map, schema 44, version 7100.
- **Parameters 334–368** (`kRhyFirst = kStepGate`; `isLive(i)` = `kLiveFirst <= i < kRhyFirst`, so the live block
  stays where it was and the rhythm after it is **sound** again): Step Gate (0–100 %), Step Div (division list,
  default 1/16), Steps (1–16), Step Shape (Soft / Hard), Swing (50–75 %), Step Chance (100 %), Human, Seq Glide
  (20 %), Euc Stars / Drops / Sparks (Off, 1–16 hits), Euc Rotate (0–15), Duck, Duck Div (1/2–1/16, default 1/4),
  Duck Shape (Soft / Pump / Breath), Arp Pattern (As Mode / Converge / Diverge / Thumb / Pinky / Skip), Ratchet,
  Arp Chance (100 %), Accent, Step 1–16 (levels; default an accented two-bar groove, `kRhyDef`). Program values
  (`rhyProg_`, permuted with the others in `orderPrograms()`; `prog()` takes them by index, default `kRhyDef`),
  in `progSet_` and `scnSet_` (scenes and Seamless glide them), morph targets (`morph_.setValue`), excluded from
  `soundHash()`'s live skip only; not mod destinations; MUTATE does not touch them (explicit list).
  `stagedPreRhy_` (schema < 44): every rhythm parameter at its default.
- **`src/NebulaRhythm.h`** (new): `Rhythm` holds the grid settings and the bus stage. One grid: step = Step Div
  quarter notes; position = song ppq while the MPC plays (`starSong_`), else `rhyFree_` runs on at the tempo
  (2 / sr quarter notes per sample = 120 BPM without a host tempo). `swung()` maps the unswung step position to
  the swung step and its phase (MPC convention: the second step of a pair starts at Swing of the pair). Every
  random choice (Step Chance, Human delay / level, Arp Chance, Ratchet) is `rnd(seed, lane, step)`, seed from the
  evolution seed: block-size independent, the same bar plays the same after a reload, RE-EVOLVE gives a new feel.
  **Step Gate / Duck** run per sample in `processBlock()` on the bus before Pulse and the tape (tails ring
  through the gaps), only while `begin()` says one of them is on or still fading (amount glide 20 ms; gate
  smoothing Soft 6 ms / Hard 1.5 ms, duck 3 ms): idle = the stage is skipped, the 1.60 bits.
- **`rhythmTick()`** (per 32-sample chunk, first in `binTick()`, only while an Euclid layer or a Steps route is
  on): the swung step under the chunk; a new step fires after its Human delay (≤ 30 ms, ≤ ¼ step) unless Step
  Chance skips it. **Euc Stars**: `starTick()` triggers a star on each hit (`starTrigger(k, lvl, euc)`, Star
  Density bypassed; the free star clock keeps running for CAPTURE / RECALL). **Euc Drops**: `Water::euc*` — the
  tuned events start only on a hit with probability rate × step × steps / hits (≥ 35 % for the main lane), the
  hit seeds the tick; Free drop notes forced to Scale while on (always in key). **Euc Sparks**: `bhTick()` lets a
  spark fly only on a hit (30 % at the threshold … 100 % at the horizon). `Rhythm::euclid()` = Bresenham
  distribution with a hit on step 0, turned by Euc Rotate.
- **Steps mod source** (`Move::kSrcSteps` = 14, appended: 15 sources, "Steps" last in every Src list): unipolar
  0..1, the step level, one-pole glide over Seq Glide of a step (`seqVal_`); 0 and idle while no slot uses it.
- **Strum upgrades** (`strumTick()`, `arpExt_` = any of Arp Pattern / Ratchet / Arp Chance / Accent / Human away
  from default; otherwise the 1.60 code path runs untouched): pattern positions over the sorted chord tones,
  Ratchet 2× (3× above 50 %) repeats of the step's tone at 0.8 level, Accent = the off-beat steps at
  1 − 0.6 Accent (unit = a beat, or a bar for steps of a beat or longer), Human delay / level as above.
- **Skin**: pages RHYTHM, STEPS, ARP close MOTION (31 pages; MOTION has 8 sub-tabs, the MPC maximum; one tab
  left under the 32 limit). ARP's Strum column = ORBIT's column 3, Human = RHYTHM's column 1 row 4 (`fixed=True`).
  FAMILIES (motion: all 35), DIMS (Strum → the Arp controls; Step Gate → Step Shape; Duck → Div / Shape), CALLS
  + Step Gate, Duck, captions, subtitles, flow, seeds. ARP's column 4 empty (Strum Poly stays on ORBIT: a lone
  control in row 2 made validate.py warn about an uneven Q-Link rectangle). No new icons (no new switches).
  Previews in `design/preview-1.61/` (+ RHYTHM / ARP `_on`). Italian cheat sheet: pages and controls, Mod Src
  list updated (XY X, XY Y, Steps).
- Tests: **`tests/rhythmtest.cpp`** (new, 29 checks; see tests/README.md). regress vs 1.60.0 PASS (148 programs
  × 2 block sizes bit-identical), regressq PASS (947 runs). Harnesses that address mod sources by
  `chN(k, 14)` / `/ 13` now use 15 sources (bhtest, bintest, gaptest, livetest, reartest, tgttest, modnewtest,
  qualtest, srctest, srccaptest, xytest); livetest's layout check allows parameters after CC Map. Whole suite
  PASS (CPU-ratio checks rerun alone, see below; gaptest's 1.36 level check must run on the DLL in
  `build/native/`, next to its Content folder: from a copy elsewhere TEX Scan Drift loads no WAV and reads
  −2.02 dB). CPU (desktop, rhythmtest): gate + duck + Euclid stars + a Steps route ×1.18 of the plain drone.
- **host_sim**: its state round trip randomises every parameter, saves, reloads; STORE, JOURNEY and FADE OUT
  are by design (1.60) never restored on, so seeds that leave one of them on report a FAIL (1.60 too: seed 42
  fails on JOURNEY with the 1.60 DLL; 1.61's extra parameters move the default seed 1234 onto JOURNEY / FADE
  OUT). Kept as designed (a project must never load mid-fade or mid-journey); host_sim seeds 7 and 99 PASS, all
  other checks PASS.

## 1.60.0 — live performance (plan 2026-12-03, phase 1)

36 parameters appended after Sparks, schema 43, version 7000.
- **Parameters 298–333** (`kLiveFirst = kScene`, so `kNumLate` stops at Sparks): Scene (None, 1–8), STORE,
  Scene Glide (0–60 s, skew 0.5, 0 = *Jump*), JOURNEY, Jrny Loop (Once / Loop, default Loop), Leg1–4 Time (1–20 min,
  skew 0.6), Leg1–4 Curve (Linear / Smooth / Slow In / Slow Out / Hold), Quantize (Off / 1 / 2 / 4 / 8 Bars),
  Mute Water / Stars / Grain / Strings / Texture, Mute Fade (log 0.1–10 s), Swell In (0–60 s), FADE OUT, Fade Time
  (log 5–120 s), Safety, Seamless (0–30 s), Set List (None, 1–8), Fav 1–8 (program lists), Pad Notes, CC Map. None
  is a program value (programs never write them: `progSet_` excludes them) nor a mod destination.
  `stagedPreLive_` (schema < 43): every live parameter at its default, no scenes. JOURNEY and FADE OUT never load on.
- **`src/NebulaLive.h`** (new; out-of-line members of `Nebula`). **Glide engine** shared by scenes, the set list and
  the seamless change: `scnSet_` = the sound (everything but the Hold system, the performance buttons, MUTATE
  settings, locks, Morph, Quality / Freeze Mode / CPU Guard, looper, COLLAPSE and the live parameters); moves in the
  normalised domain; discrete parameters switch at s = 0.5; a routed depth (mod slot depth by its source and
  destination `rt0_ / rt1_`, Express amount by its destination, macro amount by its destination) whose route
  changes takes a V through 0 and the route switches at half-way. Writes are "quiet" (`values_` atomics, no
  `parameterChanged()`) on the absolute 128-sample grid: `processMorph()` splits a block into grid pieces while
  `liveMoving()`, so a glide is block-size independent. Takeover: a parameter whose value is not the one the glide
  last wrote (`glLast_`) leaves the glide.
- **Scenes**: `scn_[8][kNumParams]` atomics + `scnHas_`, stored by STORE + tap (`parameterChanged` of Scene, or a pad),
  saved in the chunk after the existing state (absent in older chunks = no scenes). `liveEdited()` clears Scene
  when a sound parameter is touched by hand (not by the program / state runs: `writeRun_`).
- **Journey**: scenes 1–4 with content, at least two; a first glide in Scene Glide, then legs of Leg n Time on
  Leg n Curve (Hold = still for the first 1 − `glHoldF_` of the leg, then smoothstep); `jState_ / jLeg_ / jSecs_`
  feed the value text (*To 1 0:04*, *1>3 2:10*, *Need 2 scenes*, *Done*); stopped by a scene tap, a program change,
  a state load, JOURNEY off.
- **Seamless / Set List**: `liveReset(false)` on a program change: when Seamless > 0 the previous values (taken
  each block, `prevNorm_`) are written back and the glide goes to the program's values; voices, tails and HOLD are
  untouched. `favGo()` targets `morph_.progNorm` of the favourite and sets `currentProgram_` (the MPC's list
  follows), with or without Seamless.
- **Quantize**: `liveBarIn()` from `ctx.transport` (ppq position, N bars × num × 4 / den); a request waits in
  `pendScene_ / pendFav_ / pendMut_ / colPend_` and fires on the bar line; transport stopped: at once.
- **Mutes**: `muteG_[5]` one-pole gains (Mute Fade) multiplied into Water level, Star level, Grain mix, Strings mix
  and Tex mix at their existing control-rate points (× 1.0 when unmuted: the same bits).
- **Swell In** (`swellMs()`): a note that starts while no voice sounds opens a swell; voices started until it
  ends stretch their attack to its end. **FADE OUT / Safety** (`liveOutSample()`, only while one of them is on,
  `liveOut_`): fade gain (1 − u)³ over Fade Time, then `liveOutEnd()` releases the held notes when silent;
  Safety: a peak envelope (5 ms / 300 ms) against a slow reference (rise 6 s, fall 2 s), threshold
  max(2 × ref, 0.25), gain 10 ms down / 1.5 s up.
- **Pad Notes / CC Map** (`livePad()`, `liveCc()`): 28 notes from the base (scenes, favourites, mutes, COLLAPSE,
  MUTATE, FADE OUT, JOURNEY, STORE, HOLD) are consumed; eight CCs (70 / 20 / 102 + k) to Macro 1–4, XY X / Y,
  Horizon, Space with soft takeover.
- **Value texts**: Scene *None* / *Scene 3* / *To 3 40%* / *Scene 3 bar*; Scene Glide *Jump* / s; Leg times *5.0 min*;
  Swell *Off* / *Swell 10 s*; FADE OUT *Fading 0:12* / *Silent* / *Back 0:02*; Safety *Caught -3 dB*; Seamless
  *Glide 4.0 s*; Set List *2 Velvet Sky*. Switches read Off / On at rest (the skin dump classifies them as bools).
  `requestDisplayUpdate()` throttled: 0.1 s after a request, 1 s while something moves.
- **Skin**: pages LIVE (PLAY 1), SET LIST (PLAY 5), MIXER (LAYERS 5), JOURNEY (MOTION 5); MACROS moved to MOD 1;
  HORIZON column 2 = Macro 1–4 again; XY pad on LIVE column 4 (28 pages; the MPC allows 8 sub-tabs a key and 32
  tabs). `skin_build.py`: **pad rows** (`padrows`, `pad_row_def`): a None / 1–8 choice in row 3 of a column drawn as
  its name / value row plus eight radio pads over rows 3–4 (row 4 empty in ui.json); `bools` (switches whose
  running state text would make the dump call them a choice); `program_lists` (Morph Target and Fav 1–8 take
  `params.json` "programs": **fixes Morph Target's list, which since 1.48 had the prog() call order, not the MPC's**);
  FAMILIES (motion: the scene / journey / set-list / MIDI controls; level: mutes, Swell, FADE OUT, Safety); STATUS
  + JOURNEY, FADE OUT, Safety; icons journey, fadeout, store, safety, mute (`skin_art.py`). Previews in
  `design/preview-1.60/`.
- Tests: **`tests/livetest.cpp`** (new, 56 checks; see tests/README.md); regress vs 1.59.0 PASS (148 programs × 2
  block sizes bit-identical) and regressq PASS (947 runs bit-identical): with every live control at rest the
  1.59 path runs; bhtest's layout check now allows parameters after Sparks; the whole suite (43 harnesses) PASS
  (CPU-ratio checks of bintest / graintest / morphtest / qualtest / texturetest rerun alone: they fail only under
  the parallel run's load); host_sim PASS (the known evolving-chunk warning, as in 1.59), ui_audit and skin_check
  PASS. CPU (desktop, livetest): a 60 s scene glide ×1.15 of the still sound.

## 1.59.0 — Sparks (Hawking spark amount)

One parameter appended, schema 42.
- **Parameter 297 Sparks** (`sparks`, float 0-100 %, default 50; a late parameter, so a program value that
  morphs; not a mod destination: the destination lists and every harness that counts them are unchanged).
  `readParams()` -> `bhSparks_` (0..1). `bhTick()`: with a = Sparks, the Hawking sparks start at
  h = 0.35 + 0.5 (1 - a) and reach 2.5 a^1.32 per second at the horizon (p per chunk = rate x x^2 x dt,
  x = (h - th) / (1 - th)); a = 0.5: from 60 %, 1 / s; a = 1 takes the 1.58 literals (0.35, 0.65, 2.5), so it
  triggers exactly the 1.58 sparks (same times, notes, velocities). Level x (0.8 + 0.2 a) via a new `lv` argument of `bhSpark()` / `BlackHole::spark()` (gain
  x 1 at a = 1). The white-hole burst throws ceil(3 a) sparks (3 at 100 %, 2 at 50 %, none at 0) at the same
  level. a = 0: no new spark (ringing ones finish).
- Factory programs: 50 % (`kLateDef`), BHL Hawking Sparks 100 %. `stagedPreSparks_` (schema < 42): Sparks at
  its default (50 %), so a 1.58 project of BHL Hawking Sparks plays sparser than in 1.58 (as asked).
- Value texts: offAtZero + words *Rare* (<= 25) / *Sparse* (<= 60) / *Often* (<= 85) / *Shower*.
- Skin: HORIZON column 3 = Master, HOLD, RELEASE, **Sparks** (Hold Mode left it; it stays on QUICK at the same
  place), caption "HOLD & HAWKING SPARKS"; family motion (like Star / Drop Density); Q-Link 3 of the page = 297.
- **Spark voice: FM ratio 2:1** (`BlackHole::tick21`, a copy of `Stars::tick` with the modulator at 2x the
  carrier; the Constellation keeps 3:1): harmonic partials (f, 3f, 5f...) instead of the 3:1 clang, `sparkGain`
  0.27 -> 0.2 (level-matched). Chosen by the user by ear ("C - armonica") among six level-matched renders (spark
  layer -22.8 dB re the drone; ARP Init, chord C-G-E, COLLAPSE at 3 s, 33 s, Sparks 100 %): A 1.58, B FM only at
  the onset, C ratio 2:1, D 60 ms swell + 4-7 Hz deeper tremolo, E a second carrier +8 ct, F 3.5 kHz low-pass;
  in `design/sparks-1.59/` (local, not in git) with the prototype header and the render harness.
- Tests: regress vs 1.58.0 PASS (148 programs x 2 block sizes bit-identical; both DLLs must sit in the same kind
  of folder: a DLL next to `Content` loads the texture / water files, one elsewhere uses the built-in ones, and
  TEX / WTR / SYM / ARP / GRN programs then differ); bhtest PASS with a new section (J): texts, program values,
  Sparks 100 adds sparks at the 1.58 level (+-1.5 dB) at Horizon 100 and through a collapse / bounce, Horizon 55 % Sparks 50 = Sparks 0
  bit for bit, the sparks add -22.5 dB (50 %) / -18.3 dB (100 %) re the drone at Horizon 100, the bounce burst,
  project round trip, an older project loads 50 %, MUTATE leaves it; xytest (now >= 297 params), gaptest,
  ordertest, morphtest (vs 1.58), muttest, coltest, modnewtest, srctest, tgttest, soaktest quick PASS; skin_check
  PASS. regressq vs 1.58: 911 of 947 runs bit-identical; the 36 that differ are exactly the six BHL programs with
  Horizon > 0 and Sparks 50 % (Init, Slow Fall, Accretion Disk, Spaghetti, Event Horizon, Singularity) x 3 Quality
  x 2 block sizes, as intended (Hawking Sparks at 100 % and White Hole at Horizon 0 are identical).
- Commit check (2026-12-03): the whole `tests/` suite (42 harnesses) PASS on the 1.59.0 build (the CPU-ratio
  checks of looptest / graintest / stringtest / qualtest / spectest run alone: they fail only under the parallel
  run's load, as noted before); bhtest's new printf had lost its `
` escape (a literal line break: did not
  compile), fixed; host_sim PASS (the known evolving-chunk warning), ui_audit and skin_check PASS.

## 1.58.0 — softer Hawking sparks

No new parameter, schema unchanged.

- **`BlackHole::sparkGain` 0.6 -> 0.3**, and the spark sum is multiplied by the drone's envelope sum (`env`
  of `tick()`, i.e. `bhEnv_`, the same follower as the accretion disk), ramped linearly across the chunk by
  absolute position (`sp0_` / `sp1_`), so it is block-size independent. Reason: the sparks are added after the
  darkening low-pass at a fixed gain, so inside a COLLAPSE they stood well over the darkened drone, and on
  ARP Init the 1/4D delay and the shimmer reverb multiplied them.
- Measured (ARP Init, chord, Horizon 100, 5-30 s): band above 2.5 kHz -48.1 -> -53.8 dB RMS, 20 ms peak
  -34.7 -> -40.3 dB; whole signal -24.7 -> -24.9 dB.
- **Softer spark voice** (the user found them "a strike on crystal"; chosen by ear from rendered WAVs in
  `design/sparks-1.58/` (local, not in git): a soft bell an octave down, drone grains, tuned noise and two sine twinkles all
  vanished or lost the character, so the 1.53 bell was softened in steps): attack 3 -> 25 ms (30 ms on a
  stolen slot), FM index 0.55 -> 0.36, a per-spark one-pole low-pass at 6 kHz, and a tremolo 1 - 0.35 x
  (0.5 + 0.5 sin) at 8-13 Hz with random phase (own `sparkRng_`, reseeded in `reset()`, so the accretion
  noise is untouched). `sparkGain` 0.3 -> 0.27 level-matches it (spark layer vs drone -19.7 dB RMS, was -19.8;
  loudest 50 ms -12.5 dB, was -10.1; share above 2.5 kHz 6 % -> 1 %).
- Tests (after the voice change too): regress vs 1.57.0 PASS (148 programs x 2 block sizes bit-identical: Horizon 0 runs nothing);
  bhtest PASS (no click, peak <= 0 dBFS through sweeps / collapse / bounce).

## 1.57.0 — the XY pad (XY X / XY Y)

Night 2026-12-01 phase 6 (the last). Two parameters appended, schema 41.

- **Parameters 295 XY X, 296 XY Y** (`xyx`, `xyy`, float 0-100 %, default 0; late parameters, so a program
  selects their late default 0 = rest, and Morph moves them like the macros). Schema 41 (`stagedPreXy_`): an
  older project loads them at default; its mod slots are its own (no XY route is added).
- **Sources** (NebulaMove.h): `kSrcXyX = 12`, `kSrcXyY = 13`, `kSources` 12 -> 14, names "XY X" / "XY Y" appended
  to the Src lists. soundHash keeps hashing sources with the 1.36 normalisation (index / 7), so captures stay
  Exact. readParams() reads the targets into `xyT_`; modTick() glides `xyCur_` with `xyCoef_` (~80 ms on the
  32-sample grid, snap under 1e-5, snapped when not advancing: reset / state load) and puts them in `src[]`
  (unipolar 0..1). They set no "source in use" flag (nothing extra runs).
- **Program routes** (prog(), NebulaSetup.h, after the 1.48 standard macros): the last two slots whose Src / Dest /
  Depth are all 0, searched from slot 8 down (every one of the 156 programs has two). X: if Macro 1 route A goes to
  Horizon, X -> Horizon at the same depth (BHL: +50 / +44.43 / +40 / +25 / +100 / +55.58 / +14 / -100 %); else X ->
  Cutoff +40 % (-40 % when the program's Cutoff > 4 kHz, the standard Macro 1 rule). Y -> Rev Send +50 %. At rest the
  route adds `0 x depth` to `raw[dst]` (exact), and Cutoff / Rev Send / Horizon open no stage: the 1.19 Grain / Str
  Mix opening and the 1.36 / 1.55 ext flags see the same set as before (BHL already route Horizon from Macro 1).
- **Value texts** (formatPlain): the macro rule extended: XY X / XY Y say the word of the first slot routed from
  them and the position ("Horizon 40 %", "Bright" / "Dark", "Reverb"); no route: "40 %".
- **MUTATE** (mutate()): a slot whose Src is XY X / XY Y is skipped and not counted in `routed`, and never gets a
  new route; the positions are not MUTATE targets. MUT BACK / FWD only write what a step changed (never them).
- **Skin**: `skin_build.build(xypads=...)` / `XYPADS = {"HORIZON": (1, "XY X", "XY Y")}` (make_skins.py): HORIZON
  column 2 (it repeated QUICK's macros) = XY X / XY Y knobs in rows 1-2 (Q-Links 2 / 6) and an `XYPad` widget
  (docs/ui-reference.md 6.14: `xPositionHandle` / `yPositionHandle` = Parameter 295 / 296, puck `xy_puck.png`,
  44 px, skin_art.render_xy_puck) over rows 3-4, the full column width to the panel's bottom (validate.py's
  even-gap rule for the Q-Link rectangle), on a well painted into bg_horizon.jpg (skin_art.draw_xy_well: darker
  glass, 4 x 4 grid, mint rim, rest ring bottom left) under a hint label "Touch: X across, Y up" (bound to
  Parameter 0). Column caption "XY PAD · THIS PROGRAM", subtitle "Black Hole & XY Pad". skin_check already counted
  XYPad as a touch widget; skin_preview.py draws the puck (assumed centred on the position, Y up).
  **Untested on hardware**: see the night report's Live III checklist; fallback below.
- **Fallback** if the Live III does not draw or drive the XYPad: delete the two entries (`xy pad`, `xy hint`) from
  the HORIZON tab, i.e. `XYPADS = {}` in make_skins.py, and put Macro 3 / Macro 4 back in rows 3-4 of column 2
  (ui.json): the two XY knobs already work alone. Second fallback (the backlog's): a 4 x 4 grid of
  switches writing fixed X / Y pairs (stepped).
- Tests: new **tests/xytest.cpp** (16 checks: layout, every program's routes, BHL = Macro 1 amounts, value texts,
  bit-neutral at rest on 8 programs x 2 block sizes, X / Y move the sound, glide without a click, blocks 128 / 37 /
  300 bit-identical, project / program change / 30 MUTATE presses, a 1.56 project). srctest, srccaptest, bintest,
  reartest, tgttest use n = 14 sources; gaptest, modnewtest, qualtest keep the sources their normalised values
  meant with 12. regress (148 x 2) and regressq (947 runs) bit-identical vs 71809e7; Nebula FX includes
  NebulaMove.h (LFO maths only, its own source list): rebuilt, unchanged.

## 1.56.0 — Chord Prog moves the stars, Water and Strings

Night 2026-12-01 phase 5. No parameter, id, order, schema or destination change.

- **progLay_ / progLayT_** (Nebula.cpp, progTick() in NebulaVoices.h): the Parallel shift of the key layers.
  Target `progLayT_ = diaOn_ ? 0 : progT_` (Off: progT_ = 0); glided with the same `progCoef_` and the same
  0.01-cent snap as progCents_, so in Parallel the two are equal sample for sample. Diatonic: 0 (the layers
  already take the moved pitch classes through progPc(), 1.42); switching Parallel -> Diatonic glides it back.
  Reset with progCents_ (prepare / reset).
- **Stars** (starTick): `c += progLay_` next to the redshift for every ringing star (`v.inc = hz x 2^(c/1200)`),
  so ringing stars glide with the drone and a new star starts where the drone is. starTrigger unchanged
  (note choice from the unmoved pitch classes, shifted as a block).
- **Water** (waterTick): `key.shift += progLayT_` (the target, not the glide): a new tuned event sits on the
  chord it lands in; ringing ones keep their pitch (Water::noteHz is read at the event's start, as for the
  1.53 redshift). Untuned events (patter, bed) have no pitch.
- **Strings**: `SympStrings::Mod` gains `prog`; stageModSnapshot() writes progLay_ into strRing_ on the
  128 grid and latch() adds it to shiftT (= bhCents_). Through the ring because strings_.process() runs once
  per host block: a value written per chunk (as shiftT is) would be latched as the block's last chunk's value,
  i.e. depend on the host block size (progkeytest: 0.15 max difference between blocks 128 / 37 before this).
  A per-tick step <= 30 ct glides (SympStrings::control, 0.35 per tick, tune() per moving string); larger
  steps (Prog Glide under ~150 ms on a fourth or more) fade and re-begin the string at the new note.
  **Open (pre-existing, not changed for bit-identity of the BHL programs)**: the 1.53 redshift still reaches
  the strings through shiftT written per chunk, so at Horizon > 0 the strings are not bit-identical across
  host block sizes (the README already lists the Black Hole's FX side as per block).
- **Hawking sparks**: bh_.spark() / bh_.tick() get `bhCents_ + progLay_` (only when progLay_ != 0).
- **Bit-identity**: every new term is guarded (`!= 0.0f` -> added, else the 1.55 arithmetic), so Chord Prog Off,
  Diatonic, and Parallel without stars / water / strings / sparks are 1.55 bit for bit. Factory programs: the
  only ones with Chord Prog are PRG Init / Pop Drone / Minor Saga / Circle Bells (Parallel) and the three PRG
  Diatonic (Diatonic); none switches on CONSTELL, WATER or Str Mix and none uses the Black Hole, so **none
  changes**: regress / regressq vs bdb4e4b bit-identical. Projects change only if they combine Parallel Chord
  Prog with those layers (intended).
- **Strings range**: the delay lines hold ~94 Hz at 48 kHz (C3 - 5.6 st); the fold keeps a Parallel move within
  -5 st, so a C-rooted bank stays in tune; a deep Redshift on top hits the clamp (pre-existing, README "Not
  implemented yet").
- **Harness**: new tests/progkeytest.cpp (`<dll> [<1.55 ref> | -]`): stars / drops / strings move to the chord
  (pitch-class energies; the reference shows they did not), glides without steps or level dips, Diatonic / Off /
  no layers / the PRG programs bit-identical to 1.55, block sizes 128 / 37 / 512 / random bit-identical.

## 1.55.0 — more MUTATE / mod-matrix targets

Night 2026-12-01 phase 4. No parameter, id, order or schema change; the destination list grew (append-only).

- **Move::Dest** (NebulaMove.h): 14 appended after kHorizon: kXfm, kXfmTone, kSub1Lvl, kSub2Lvl, kSubDiv,
  kEnvSus, kAtkCrv, kRelCrv, kFlt1Mode, kFlt2Md, kFlt2Ofs, kFltFmD, kShimBl, kShimMd (27-40); kNumDest 41;
  `kFirst155Dest = kXfm`. Choice texts (NebulaSetup.h `dsts`, <= 8 chars) and macro words (NebulaState.h) appended.
  kModGain (= kNumDest) moved from 27 to 41: internal only (modCur_ / modOff_ / modPrev_ are not saved).
- **Applied** in `apply155()` (NebulaControls.h), called from applyExtMod() only while `ext155_` (a slot / macro /
  Express route with a destination >= kFirst155Dest and a depth): per block in readParams() (bases in `b155_`,
  read after applyMacros) and after every modTick() on the control grid. No such route = apply155() never runs =
  every value as readParams() read it (bit-exact 1.54). Levels: xfmT_ +0.6 m, xfmTone_ +0.5 m, subh1T_ / subh2T_
  +0.3 m (of 0..0.5), fltFmT_ +0.6 m, flt2Oct_ +3 m oct, shimBlend_ +0.6 m (the engines' own chunk glides).
  Stepped: hysteresis `|x - step| > 0.75` (x = route x steps): Sub Div +-3 ladder steps of {2,3,4,6,8,12,16} from
  the knob's division (at or under it), phase-continuous (setInc only); Flt Mode / F2 Mode +-4 (clamped) and only
  while `fltFade1_ >= 1` (fltTick's 15 ms crossfade finished); F2 Mode recomputes the route (Off = Series);
  Shim Mode +-3 (the reverb's 50 ms Reverse crossfade / 20 ms Blend glide). Envelope: Sustain +0.6 m quantised to
  0.5 %, never under min(knob, 2 %); curves +m quantised to 1 %; on a change setEnv() for every voice (AmpEnv
  glides a held Sustain at the Decay rate). m == 0 on a destination leaves its base bit for bit.
- **soundHash**: unchanged. The mod-slot destinations already hash their 1.18 normalisation (index / 10) and the
  macro destinations their 1.52 one (index / 25), both from the plain index; Express routes are not hashed. So
  captures stay Exact although every destination's normalised value moved again (26 -> 40 steps).
- **Harnesses that set destinations by normalised value**: n = 27 -> 41 in gaptest, macrotest, srctest,
  srccaptest, ordertest, bintest, reartest, bhtest (regressq / bench / exprtest use choiceNorm(), which counts).
  locktest's families gain the new MUTATE targets.
- **MUTATE** (NebulaSetup.h): Lock Osc + Cross FM 15-60 %, XFM Tone 30-80 %, XFM Mode (p 0.3) while Cross FM > 0;
  Sub1 / Sub2 Level 25-70 % and Div {/2,/3,/4,/6,/8} (p 0.3) while that level > 0. Lock Filter + Flt Mode among
  {BP, HP, Notch} (p 0.3) only when it is one of them; Flt2 Mode {LP..Notch}, Offset -2..2, Reso 0-50, Route while
  Flt2 Mode != Off; Flt FM 10-60 while > 0. Lock FX + Shim Blend 15-50 while > 0, Shim Mode {Reverse, Swell, Both}
  while not Normal. Lock Mod + Atk / Rel Curve -20..+60 every press, Amp Sustain 40-90 and Amp Decay 0.8-6 s while
  Sustain < 100. Every random number is still mutRnd(press, parameter, salt): the other parameters get exactly the
  1.54 values; the route picks are unchanged (Detune / Cutoff / Layer / Shimmer).
- **UI**: no page lists destinations by hand; the Dest menus come from the choice list (make_skins.py regenerated:
  the 41-choice list cards, new listcard / listrow images).
- **Tests** (vs fce7629 = 1.54.0): regress (148 programs x 2 block sizes) and regressq bit-identical. New
  `tests/tgttest.cpp`: the list (41, Horizon 26, names), depth 0 = no route bit for bit, each destination moves the
  sound with no click (square LFO 1.5 Hz; second-difference peak within 1.5x of the destination held at both ends
  by a macro), routes open modules at 0, Amp Sus never ends the drone, MUTATE moves every target / keeps them off
  in Init / keeps Attack and Release. Whole suite: see the phase 4 note in design/night-plan-2026-12-01.md.
- Version 1.55.0 (6500).

## 1.54.0 — the BHL family

Night 2026-12-01 phase 3. Eight factory programs appended (definitions after PRG Diatonic Circle, `kProgOrder`
entries after LOOP Reverse Tide): program numbers 148-155, every existing program keeps its number and its sound.
No parameter, id, order, schema or engine change.

- **Programs** (NebulaSetup.h, "1.54"): BHL Init (Start Here + Horizon 50 %, Redshift 0), Slow Fall, Accretion
  Disk, Hawking Sparks, White Hole, Spaghetti, Event Horizon, Singularity. Horizon / Redshift / Fall Time are late
  program values (`{kHorizon, x}`); all four macros routed explicitly (`mac(m, r)` = kMac1DstA + 6 m + 2 r),
  Macro 1 route A = Move::kHorizon in every one (Singularity: -100 %, pulling out of Horizon 100).
- **In tune at rest**: Redshift x smoothstep(h) must be a whole interval or 0. Redshift 0 (Init, Accretion,
  Hawking, Event Horizon), or Redshift -12 at h = 44.42 % (s = 5/12: -5.0 st), 55.57 % (s = 7/12: -7.0 st,
  within 0.5 ct), 100 % (-12 st), or Horizon 0 (White Hole: COLLAPSE gesture). Macro 1 amounts land on 100 %
  (44.43, 55.58, 14, 25, 40, 50, 100) or 0 (Singularity).
- **Levels** (`tests/loudtest prog=148-155`, at each program's Horizon; first pass at Master -8 dB measured
  -19.3 .. -27.0 LUFS, the Masters then moved by the difference): -19.75 .. -19.82 LUFS, true peaks -7.6 .. -9.0
  dBFS. Singularity needs Master -0.8 dB (the darkening low-pass and the frozen reverb at h = 1; the adaptive
  make-up gives back at most +9 dB); its Macro 1 (out of the hole) is +6.1 dB, all four macros +7.4 dB (ordertest
  limit +8 dB). Masters: Init -6.5, Slow Fall -8.0, Accretion -7.4, Hawking -10.7, White Hole -10.5, Spaghetti
  -11.2, Event Horizon -9.6, Singularity -0.8.
- **Tests** (vs a7302ff = 1.53.0): regress (148 programs x 2 block sizes) and regressq bit-identical (the reference
  has 148 programs, so both compare exactly the unchanged ones). ordertest: 156 programs, 27 families, BHL opens
  with BHL Init, every BHL macro audible, all four safe. Whole suite PASS (bintest, coltest, morphtest and
  graintest failed only their CPU-ratio checks under suite load, PASS alone; graintest checked against 1.53 too);
  host_sim PASS (the usual chunk warning); full build (native, arm32, arm64, UI) clean.
- Version 1.54.0 (6400).

## 1.53.0 — the Black Hole

Night 2026-12-01 phase 2. Four parameters appended (291 Horizon, 292 COLLAPSE, 293 Redshift, 294 Fall Time;
late parameters, schema 40: older projects load Horizon 0 / Redshift -12 / Fall Time 20 s), one mod destination
appended (Move::kHorizon, 27th choice of the slot / Express / macro destination lists), no program changed.

- **Effective horizon** (`bhTick()`, NebulaControls.h, called from `controlTick()` right after `modTick()` only
  while `bhOn_`, Horizon > 0, a press is pending, a collapse runs or `modCur_[kHorizon] != 0`): base = Horizon +
  modCur_[kHorizon] (clamped 0..1); COLLAPSE state machine Idle -> Fall (c = c0 + (1 - c0) smoothstep(p), p linear
  over Fall Time) -> Inside (c = 1) -> Bounce (c = c0 (1 - q)^2 over max(1.5 s, Fall Time / 6), 3 sparks) -> Idle;
  target = base + (1 - base) c, one-pole ~0.1 s on the 32 grid (`bhH_`). Redshift `bhCents_` = Redshift x 100 x
  smoothstep(h), one-pole ~0.3 s. Presses: `processBlock()` compares the switch with `lastColBtn_` (re-armed in
  reset(): a program / state load is never a press); the program writes and Morph skip kCollapse (like Loop /
  LOOP REC); the state is not saved. Each state change stores `bhStateSnap_` and calls `requestDisplayUpdate()`
  once (from inside process(), like the 1.52.1 looper fix: **check on the Live III** that the COLLAPSE pad
  re-reads Falling / Inside / Bounce / Ready).
- **The effect on existing values** (`bhApply()`): `readParams()` stores what it read (after the Mood macros) in
  `bhBase_` (det_, spr_, lfoInc_, cutLogBase_, airDb_, revDamp_, revMix_, dlyTarget_, grain spread / spray,
  evoStep_, modInc_[], gravInc_, vlfoInc_, starSec_, specOn_) and re-applies while `bhOn_`; every control tick
  derives the values from them: time factor tf = 1 - 0.96 h^2 on lfoInc_ / evoStep_ / modInc_ / gravInc_ /
  vlfoInc_ / driftCoef_ (`driftCoef0_` = prepare's) / wow and flutter increments (`bhTf_` in evolveTick) and
  starSec_ / tf; dlyTarget_ x (1 + h^2) (<= 1.98 s); cutLogBase_ - 2 h^2 oct; airDb_ - 6 h^2; revDamp_ + 0.4 h^2;
  det_ x (1 + 3 h^2) (<= max(base, 90 ct)); spr_ + 0.6 h^2; grain spread + 0.5 h, spray + 0.3 h; event horizon:
  `bhSpec_` on at h >= 0.9, off under 0.85, OR-ed into specOn_ (the 1.16 Spectral Freeze of the reverb's wet
  output, its own FFT buffers already allocated in prepare()), revMix_ + (1 - revMix_) x 0.5 x smoothstep((h -
  0.86) / 0.1). All of it is x 1 / + 0 at h = 0 (and the clamped ones take the base at h = 0), so the last call on
  the way out (h = 0, cents 0, layers silent: `bhOn_` cleared) leaves every value exactly as readParams() read it.
- **Pitch** (`bhCents_`, added only when != 0 so the 1.52 arithmetic is untouched at 0): updateVoiceControl()
  (voices, chord tones, subharmonics, sub sine), texKeyHz(), colourSnapshot() (Colour resonator), starTick()
  (ringing and new stars), Water::Key::shift -> noteHz() (new tuned events; ringing ones keep their pitch),
  SympStrings::shiftT -> targetCents() (strings glide like a Just retune; a > 30 ct move per 128-sample tick
  would restart a string: the 0.3 s glide keeps a full -12 st knob jump at ~11 ct per tick). Not shifted: the
  looper take, the Grain buffer (both record the shifted bus), noise / dust.
- **Layers** (NebulaBlackHole.h, `bh_.render()` after Water in render(), per chunk piece, gains / orbit ramped
  by absolute chunk position: block-size independent): darkening 12 dB/oct TPT low-pass 18 kHz x 2^(-4.2 h^2)
  (coefficients once per chunk), wet amount min(1, 20 h), adaptive make-up gain (energy in / out of the low-pass per
  chunk, smoothed ~0.4 s, given back up to +9 dB x the wet amount) x (1 + 0.8 e) at the event horizon (e = smoothstep((h - 0.86) / 0.1):
  the frozen reverb is quieter than the live one); without them Start Here lost ~10 dB at the horizon; accretion disk: Xorshift noise -> TPT band-pass
  (200 Hz x 2^(2 h), k 0.85, normalised) -> one-pole low-pass at 2x the centre, x 0.6 smoothstep((h - 0.08) / 0.6) x drone envelope, orbit 0.04 +
  0.55 h^3 rev/s (angle per chunk, sin / cos / exp per chunk), equal-power pan 0.85 sin, ITD up to 0.6 ms (64-
  sample line, linear read), one-pole rear low-pass 20 kHz x 2^(-3 back); Hawking sparks: Stars::Voice x 4 (the
  Constellation's PM bell), C6-B7 notes of the scale (Scale Free: the drone's pitch classes, Diatonic-moved),
  0.25-0.9 s, idx 0.55, rate 2.5 ((h - 0.35) / 0.65)^2 per second, decisions hashed from (seed "HAWK" / "SPRK",
  chunk index), so CAPTURE / RE-EVOLVE give the same / a new sky; ringing sparks follow bhCents_.
- **Mod destination**: `Move::kHorizon` appended before kNumDest (kModGain = kNumDest moves up: internal). The
  choice lists grew 26 -> 27, which moves every destination's normalised value: soundHash() hashes the macro
  destinations as index / 25 (`Move::kDest152`), as 1.19 did for the slots (index / 10), so captures of 1.52
  projects with macro routes stay Exact. MPC automation recorded on a destination choice reads its new
  normalisation (as with 1.19 / 1.36). MUTATE skips a slot routed to Horizon (`continue` before its hashes:
  the other slots get exactly the 1.52 numbers); macro / Express value word "Horizon".
- **UI**: new page HORIZON (the Black Hole: a tab name has at most 8 characters; subtitle "Black Hole", caption "BLACK HOLE · FALL IN"), PLAY's second tab: col 1 Horizon,
  COLLAPSE, Fall Time, Redshift; cols 2-4 as on QUICK (Macro 1-4, HOLD, MOMENT; same cells, fixed check). MAC
  B-C moves to the FX key's fourth tab (24 pages, 4 per key: **phase 6's XY page needs a slot**, see the night
  plan note). Families: Horizon space, COLLAPSE / Fall Time motion, Redshift key; COLLAPSE is a status pad with
  a new icon (`collapse`: a spiral into a ring, skin_art.draw_icon); Horizon is a call twin (golden halo at 0);
  background: `paint_black_hole()` (shadow, photon ring, tilted accretion disk lensed over the top) behind the
  page; flow lit VOICES, FILTER, LAYERS, FX, REVERB, MOTION. COLLAPSE reads Off / On before the first press (the
  SDK's host_sim infers a bool from the Off / On pair, like CAPTURE), then Ready / Falling / Inside / Bounce.
- **Tests** (vs a4335ae = 1.52.1): regress (148 programs x 2 block sizes) and regressq (899 runs) bit-identical;
  Nebula FX (unchanged, shares NebulaMove.h / NebulaStrings.h) fxregress 875 runs bit-identical. New
  `tests/bhtest.cpp` PASS (Horizon 0 bit for bit incl. Redshift / Fall Time moved and a depth-0 route; 6 programs and a
  1.52 project bit for bit as 1.52; texts; a sine drone an octave down at the horizon; COLLAPSE states with one display
  update each; Start Here level -18.2 / -17.6 / -19.0 / -21.7 dB at Horizon 0 / 50 / 80 / 100; MUTATE; routes;
  projects; event horizon holds the reverb; Q-Link sweeps / jumps / collapse without click runs). CPU (desktop, Start
  Here chord): Horizon 0 0.85 %, 50 % 0.94 % (x1.10), 100 % 1.08 % (x1.27). gaptest, macrotest, srctest,
  srccaptest, ordertest, bintest, reartest: their destination lists now have 27 choices (normalised values).
  Whole suite PASS (stringtest's "Strings cheaper in Eco" CPU check failed once under suite load, PASS alone);
  soaktest quick, host_sim PASS (the usual chunk warning), ui_audit PASS, skin_check PASS (Nebula, FX).
- Version 1.53.0 (6300).

## 1.52.1 — first Loop On reads right; FX Ens Depth ramps (Nebula FX 1.11.4)

Night 2026-12-01 phase 1: two fixes; no parameter, id, order, program or state change.

- **Loop status "Load" stuck on the Live III** (since 1.51.1). Cause: the MPC reads a value text when the
  parameter is written (and again only on a redraw: docs/host-contract.md, "re-read when the plugin asks for a
  display update"). Loop On / LOOP REC on first use raises the buffer request in `parameterChanged()`, so that
  read always found `looper_.loading()` true and showed "Load"; the worker publishes the buffer 10-40 ms later
  but nothing asked the MPC to read again. Now (src/NebulaState.h `formatValue`, src/Nebula.cpp looper block):
  the text is **"Loading"** and formatValue sets `loadShown_` (atomic) when it returns it; process(), after the
  looper's status snapshot, calls `requestDisplayUpdate()` once when `loadShown_` is set and the looper is no
  longer loading (ready or failed: then "No RAM" is shown), clearing the flag with an exchange (exactly one
  request per "Loading" episode; a race with the UI thread only delays it by one block). Cost while idle: one
  relaxed atomic load per block. The display update is the same host call MUTATE / MUT BACK make once per
  press (on the audio thread, tested on the Live III); here it comes from inside process() — **check on the
  Live III** that the first Loop On shows Loading → On / Wait / Rec without a hitch. Audio unchanged.
- **Nebula FX: Ens Depth ramps across the control tick** (NebulaFX.cpp `fxTick()` / `stage3()`), as 1.11.2 did for
  Rev Mix / Width: the ~50 ms knob glide runs per 128-sample tick, so a jump or a turn stepped the ensemble's
  delay sweep every tick (50 -> 100 % moves the slow tap's excursion by ~0.8 ms at once). A per-tick move
  > 0.005 now ramps linearly across the tick (`ens0_` -> `ctl_.ensDepth`); smaller moves (evolution: lane x 0.35
  x Evo Depth, < 0.005 per tick) still step. Own legacy flag (`ensLegacy_` / `ensSettledPrev_`, cleared one tick
  after the post-reset glide is within 1e-3), so the Rev Mix / Width ramps start at the same tick as in 1.11.3.
- **Tests** (vs 6ae295f = 1.52.0 / FX 1.11.3): regress (148 programs x 2 blocks) and regressq (899 runs) bit-identical;
  fxregress 875 runs bit-identical (no factory program or project moves Ens Depth by > 0.005 per tick after its
  glide). stresstest `jumps prog=14-14` (FX): 1.11.3 12-15 block-boundary outliers per Ens Depth jump at block 128
  (and 5 on a glide), 1.11.4 none in Eco / Normal / High, blocks 128 / 333. lazylooptest: Loading then exactly one
  display update, none afterwards; a looper session bit for bit as 1.52.0 (its two memory checks are meant for a
  1.51.0 reference). Whole suite PASS (diatest / looptest CPU checks failed once under load, PASS re-run alone);
  soaktest quick (both), host_sim PASS (Nebula, FX; the usual chunk warning), ui_audit PASS (both).
- Versions: Nebula 1.52.1 (6201), Nebula FX 1.11.4 (2104).

## 1.52.0 — Water rework: measured drops, a real cave, recorded rain

Phase 1 (design/water/analyse_refs.py, refs in design/water/refs/, analysis only): real drop = 2.5-4 ms
impact (centroid 4-9 kHz, -12..+4 dB vs the bubble) + bubble with sigma ~ 0.065 f (Q ~ 48; 15 ms at 1 kHz),
pitch rise 1-3 %, 40-85 % of drops make a bubble; caves RT60 1.0-1.6 s, ~flat, first echoes 25-95 ms; rain on
a puddle ~60 hits/s, 97 % without a tone, spectrum peaking at 8 kHz, 1-2.3 dB gusts over 1-3 s. Note: van den
Doel's damping 0.13/r + 0.0072 r^-1.5 is in radius; in f (r = 3/f) it is 0.043 f + 0.0014 f^1.5.
Phase 2 (water_demo_v5/v6/v7.py, A/B by ear on the user's side): physical synthetic drops (v5) rang
("rain on an aluminium sheet": identical 1 ms noise ticks, 1.8-7 kHz pings, a short 4-line FDN); v6 granular
splashes / real CC0 splash grains were still less natural than the 1.51 Real replica, which was kept; v7
(the Real drop in an 8-line FDN cave, over the recorded rain) was approved for Cave and Rain.

- `NebulaWater.h`: Drop Source ignored (`src` member and its readParams line removed; the parameter keeps its
  id / order / default); `drop()` always plays the modal replica (Drops scene base an octave up, as Real
  was). `real()` takes a distance (gain 1 / (1 + 2d), one-pole LP 12 kHz x 2^-3.3d, send (0.3 + 0.7 d)
  split near / far).
- Cave: four drip points (period ratios 1 : 1.6 : 2.6 : 4.2, together the 1.51 rate 0.1 + 1.2 Density;
  drip index = floor((clock + hashed phase) / period), 0-12 % late jitter, note kept for 8 drips, distances
  0.1-0.7 rotated by seed, sides 0.2 / -0.35 / 0.35 / -0.35 mirrored by seed: the channels stay within ~1 dB).
  Water Sync: grid draws as before, from a random drip point. kCaveCal 1.32.
- Cave space replaces the 0.43 s ping-pong: 8-line Hadamard FDN (29.3-79.3 ms x 1.3), loop one-pole LP
  6 kHz + HP 200 Hz, RT60 0.8 + 1.6 Scene Amt (gains per tick when it moves), pre-delays near 16 ms / far
  3 ms, two Schroeder all-passes per side (g 0.6), wet 0.9, runs before the scene low-pass (as v7); ends and
  clears its lines like the old echo. Memory: 8 x 8192 floats at 48 kHz.
- Rain: `Content/Water/rain_bed.wav` (make_water.py rain_bed(): BigSoundBank 1290, CC0, 22 s, HP 80 Hz,
  -24 dBFS rms), loaded as int16 (2.1 MB per instance). `SegPlay`: segments S (whole chunks) from a hashed
  start, S + X samples, equal-power crossfade (Stars::sine), every sample's place a function of the clock
  (seekable, block-size independent). Rain: 2 streams (3.0 / 3.4 s, 0.5 s xf) + 2 more for heavy rain
  (smooth((I - 0.3) / 0.6) x 0.8); level 0.02 / 0.063 x (0.12 + 0.88 I)^0.8 x gust (knots every 2.5 s,
  +-1.5 dB) x kRainCal 2.25. The synthetic patter and wash only play when the file is missing.
- Water bed: SegPlay too (4 s, 0.8 s xf, sides 2 s apart) instead of two heads half a loop apart.
- UI: Drop Source off the WATER page (Drop Density / Drop Notes / Scene Amt move up, the slot under them is
  empty); make_skins / skin_build lists updated; ui_audit.py: Drop Source allowed on no page (RESERVED).
- Tests: watertest 117 PASS (A: WATER off bit-identical to 1.21 for the 53 old programs; C: Drop Source
  Synth == Real bit for bit in every scene x notes; D: new layers cave space / cave sync / light rain
  bit-identical at block 128 / random / 37), host_sim PASS (usual chunk warning), ui_audit PASS. Water level
  (on - off rms) vs 1.51.2: Raindrops / Sync Drops / Abyssal / Ice Lake identical, Rain Garden 0.0 dB,
  Cave Drips 0.0 dB, Shoreline -2.8 dB (its Synth drops are now Real).
- Version 1.52.0 (6200). No parameter added, removed or reordered; no state / schema change.

## 1.51.2 — UI audit and the text gaps it found (Nebula FX 1.11.3)
- New `tests/ui_audit.py`: loads the built DLL (ctypes, VST2 ABI) and checks the generated skin against it:
  every binding / enabling handle names an existing parameter, every image exists, every Label is bound
  (Live III), no mojibake, Q-Link maps match the controls of each page, every parameter is on a page,
  no value text is only a bare number (except `BARE_OK`: Osc Semi, Unison, Voices). Both plugins PASS.
- Fixes it found: Chaos Rate (unit "x", which the MPC does not append) showed "0.20": `withUnit()` now
  writes " x" and `kWChaos` adds Still / Slow / Wave / Fast (Nebula and FX). Nebula FX: Shim Intvl choice
  names "+12 st" ... (were "+12"; fxmodtest updated), Dry/Wet `tell(kWMix)`, column captions
  "NAME · WHAT IT DOES" with the CAP_MAX 22 check of Nebula's make_skins.py.
- skin_build.py: since 1.51.1 host_sim's dump sees Loop as "float" (it reads "Load" while the take buffer is
  made), so make_skins.py stopped with a gen_ui error; Loop is forced back to an Off / On switch. The
  regenerated Nebula skin is identical to 1.51.1's.
- Tests: regressq 899 runs bit-identical vs 1.51.1 (one earlier run showed 42 differing runs on programs
  50-54 / 61 / 99 / 127; three reruns of the same two DLLs were identical: timing-dependent, likely the CPU
  Guard on a busy machine), fxregress 875 runs identical vs 1.11.2, fxmodtest / fxtest PASS, host_sim PASS
  (the usual chunk warning), skin_check PASS.
- Versions: Nebula 1.51.2 (6102), Nebula FX 1.11.3 (2103). No parameter, id, order, program or state change.

## 1.51.1 — looper take buffer on first use

Night phase C: memory only; no DSP, parameter, id, order or program changed; Nebula FX unchanged (1.11.2).

- **Before**: `Looper::prepare()` allocated the take buffer (64 s int16 stereo: 2,822,401 frames x 4 bytes =
  10.8 MiB at 44.1 kHz, 11.7 MiB at 48 kHz) for every instance. Measured (lazylooptest, Windows commit
  charge): a 1.51.0 instance +23.0 MiB, a 1.51.1 instance with Loop Off +12.9 MiB.
- **Now** (src/NebulaLoop.h): the buffer is an `std::atomic<int16_t*>`, null until used. Audio thread and
  `parameterChanged()` (Loop On written, by hand or by a state load; LOOP REC pressed outside an in-order
  run) only call `Looper::request()` (one atomic store). A worker thread per instance (Linux: pthread with a
  128 KB stack, since the MPC locks process memory and the default 8 MB stack would be locked too; Windows:
  std::thread), asleep on a condition variable with a 10 ms timeout, allocates with `new (std::nothrow)`,
  memsets it (every page touched off the audio thread) and publishes with a release store. process() loads
  the pointer once per block (acquire); `arm()` refuses without it. Nebula::process keeps a pending LOOP REC
  press (`loopPressPending_`) and the Loop-On-first-take condition until `ready()`, then arms exactly as
  before (bar sync computed at that block). Status text: **Load** while requested and not ready (read live
  from the looper), **No RAM** after a failed allocation while Loop is On; a new press retries.
- **Freeing**: only in `prepare()` when the frame count changes (new rate; the request is cleared, so an
  unused looper stays without buffer) and in the destructor (worker joined first). `prepare()` with Loop On
  allocates synchronously as 1.51.0 did (also the fallback when the thread cannot be created); the worker
  and prepare() share one mutex, never taken by process() (except the framework's lazy prepare inside
  process(), which already allocated there before).
- **Wait**: desktop 25-36 ms from the request to ready (up to one 10 ms poll + the fill); expected tens of
  ms on the MPC, i.e. within the first bar of a take that waits for the bar; an "at once" take (MPC
  stopped) starts that much later on first use only.
- **Tests**: new tests/lazylooptest.cpp (memory with Loop Off vs 1.51.0, first use: Load, blocks during the
  wait <= 2 ms (worst 0.06 ms), ready <= 250 ms, ~10.8 MiB committed, Rec -> Play; takes of takes allocate
  nothing; LOOP REC first waits then records; a project with Loop On gets the buffer at load with no block
  rendered; prepare() at 48 kHz with Loop On allocates at once, with Loop Off not; 16 instances Off / On,
  destruction returns the memory and joins the threads in ~25 ms; with the 1.51.0 DLL a whole looper
  session, incl. a project reload, renders bit for bit, blocks 128 / 37). tests/nebharness.h: `Inst::set()`
  of Loop / LOOP REC and `Inst::load()` wait (wall clock, no audio) while the status reads Load, so every
  harness sees the take start at the same sample as before (looptest PASS, incl. blocks 128/37/512/random
  bit-identical). looptest's CPU check now times only the 8 s render (it timed the instance's construction
  too, and so the harness's ~20 ms wait for the worker: x1.17 instead of x1.02). regress / regressq /
  fxregress vs 54940ba bit-identical, stresstest chunks (148 projects of 1.51.0 bit for bit, 284 damaged
  chunks) PASS; full suite PASS (the CPU-timing checks re-run alone, as usual); host_sim PASS (Nebula, FX).
- Not done: the Italian cheat sheet PDF (manual/Nebula-scheda.pdf) was not regenerated (reportlab not
  installed in the night session); manual/texts_it.json has the new "Load" line.

## 1.51.0 — program loudness matching

Night phase B: factory program levels only (`kMaster` in the 45 `prog()` entries of src/NebulaSetup.h); no DSP,
parameter default, id or order changed; Nebula FX unchanged.

- **Method** (tests/loudtest.cpp, new): every program, C3 / G3 / E4 velocity 100 held 30 s, transport at 120 BPM,
  44.1 kHz, block 128; integrated loudness ITU-R BS.1770-4 (K-weighting from the analog prototypes, 400 ms /
  75 % blocks, gates -70 LUFS / -10 LU) over 8-30 s, short-term max, sample and 4x true peak over the whole
  render. Rendered at Master -20 dB and given back at the program's Master (limiter / soft clip out of the
  measurement).
- **Before**: median -19.76 LUFS (Start Here -19.74; the 1.11-1.50 programs had been RMS-matched to Init Nebula),
  range -21.55 (WTR Rain Garden) ... -13.10 (FRZ Ice Cathedral). The 1.0-1.10 programs at the default Master
  -6 dB were 2-7 LU too loud, the WTR levels (1.22 "first estimates") -1.8 ... +4.1 LU off.
- **Target -19.8 LUFS, tolerance +-1 LU**; programs outside got Master += (target - LUFS), rounded to 0.1 dB:
  39 quieter (-1.0 ... -6.7 dB), 6 louder (+1.0 ... +1.8: ABY Sonar Pulse, ABY Deep Strum, TEX Choir Steps, WTR Rain
  Garden, SUB Deep Floor, SUB Club Drone). No program kept an own target (the Inits are all within tolerance;
  the pluck-like programs sustain or repeat under HOLD). **After**: median -19.82, range -20.72 ... -18.80 LUFS;
  each changed program moved by exactly its Master step (+-0.05 LU); highest true peak before the limiter
  -2.13 dBFS (ENV Pluck Harp, unchanged), the raised programs <= -8.3 dBFS: no new limiting. Table:
  [tests/loudness-1.51.md](tests/loudness-1.51.md).
- **Only the level changed**: regress / regressq got a `level` mode (the new build plays each program at the
  reference's Master): vs 1.50.3 (f6d76fe) regress 296 renders and regressq 899 runs bit-identical, 45 programs
  listed at another Master; plain regress differs on exactly those 45 x 2 block sizes.
- **Nebula FX** measured with fxtest `levels` (RMS vs input on noise / drums / sine): every program within its
  existing rule, none clearly off; unchanged (Tape Memory -2.4 / -2.4 / -2.7 dB is the candidate for an Output
  trim by ear, see tests/loudness-1.51.md).
- **Tests**: the whole suite passes (37 harnesses, soaktest quick; regress / regressq in `level` mode; host_sim
  PASS). Two RMS level checks were widened from +-2 to +-3 dB, because they measure a short early window
  unweighted while the bank is now matched by loudness over 8-30 s: macrotest (MAC Storm Front, bright,
  -2.5 dB RMS at 3-6 s) and srctest (MOV Wandering Choir, still evolving in, -2.9 dB RMS at 3-8 s).
- Version 6100 (1.51.0); README Programs: the level-matching paragraph rewritten (the TEX Organ Memory / WTR
  exceptions are gone).

## 1.50.3 — robustness pass (Nebula FX 1.11.2)

Night phase A: a stress test of both plugins, two zipper fixes, no other sound change.

- **tests/stresstest.cpp** (new, both plugins; tests/README.md): `matrix` (every program x Eco / Normal / High
  x blocks 32 / 64 / 128 / 333 / 512 / variable x 44.1 / 48 kHz with HOLD, program change mid-note, MUTATE,
  random parameter jumps: NaN / Inf, peaks, DC, gross steps, block-boundary clicks, denormals), `tail` (90 s
  release tails: silent CPU, denormals, DC), `jumps` (every float parameter jumped and glided per block),
  `long` (3 min HOLD per program: level growth), `hold30` (30 min of the heaviest program, Nebula 58),
  `chunks` (round trip, projects of 1.12.3 / 1.16 / 1.22.2 / 1.30 / 1.40 / 1.46 / 1.50.1 and FX 1.8.3 ... 1.11.1
  built in worktrees, 284 damaged chunks).
- **Nebula: FX mix gains ramp on every change** (Nebula.cpp, mix ramps before the FX loop). Since 1.13.2 a
  Dly Mix / Ens Mix / Rev dry / wet change > 0.05 per block ramped over 128 samples, a smaller one applied at
  the block boundary. A slow Rev Mix turn (a value per block) or the Space / Dream macro glide (~60 ms, per
  block) therefore stepped the dry / wet gains every block: ABY Dark Matter, Space 40 -> 100 %, 16 boundary
  clicks in 0.4 s (stresstest `jumps`; the matrix run total was 3x the expected share). Also a 128-sample ramp
  nearing its end with blocks < 128 snapped its last <= 0.05. Now any change starts a 128-sample ramp from the
  current value. While the Mood macros settle after a `reset()` (program change, project load: their glide from
  the previous program's values) the 1.13.2 rule stays (`mixLegacy_`, cleared one block after the macros reach
  their targets in `applyMacros()`), so the factory programs render bit for bit as 1.50.2: regress (296
  renders) and regressq (899 runs) against f2f33ac bit-identical. After: 0 boundary clicks on every Nebula
  float parameter, jumped and glided (`jumps q=1`, blocks 128 / 333, 48 kHz, every 8th program: 19).
  Projects of every older version still load bit for bit as in that version.
- **Nebula FX 1.11.2: Rev Mix and Width ramp across the control tick** (NebulaFX.cpp `fxTick()` / `stage3()`).
  The knob glide (one-pole, ~50 ms) runs per 128-sample tick, so a Rev Mix or Width jump stepped the dry / wet
  gains and the M/S width every tick (up to 15 boundary clicks in 0.4 s at block 128). A per-tick move > 0.002
  (gains) / > 0.005 (width) now ramps linearly across the tick; smaller moves (evolution moves the width by
  < 0.002 per tick, the end of a glide) still step. Until the glide after a reset / program change is done (both
  within 1e-3 of their targets, one tick later) the 1.11.1 steps stay. fxregress against 1.11.1: 850 of 875 runs
  bit-identical; the 25 others are VOX Ducked Bloom (program 32), whose Follow route ducks Rev Mix by up to 40 %:
  its ducking stepped every tick and now ramps (difference -84 dB, from ~1.5 s). That is the affected case.
- **Checked, nothing to fix**: no NaN / Inf, peak > 0 dBFS, DC, gross step, denormal output, tail CPU rise or
  level growth anywhere in the matrix, tails, long renders and the 30 min HOLD (Nebula 58: -13.4 dB median
  20-60 s, loudest window after 60 s -12.8 dB, peak -1.3 dB, CPU flat). Projects: every older version's project
  of every program loads and plays bit for bit as in that version, except WTR Shoreline saved by 1.50.1 (the
  intended 1.50.2 waves) and FX VOX Ducked Bloom (the ramped ducking); every chunk round-trips byte for byte and
  two fresh loads render bit-identically. A project is not the same as selecting its program (by design, the same
  in 1.50.2: a project restores the evolution and the free-running generators and snaps the knobs, a select
  restarts them and glides the knobs): saved before any audio, 128 programs match within -40 dB, 20 (MOV, WTR,
  ARP Rain, PLS Ice Stutter, TEX Scan Drift, STR Night Bells, ABY Sonar Pulse) differ up to +4 dB because the
  generators' state is published only by the first process() (never the case on the MPC, where audio runs
  first). Damaged chunks: 0 problems in 284.
- Left (minor, for later): FX Ens Depth jumps step the ensemble depth per tick (FX program 14 at block 128; a
  fix would change evolving programs). WTR Shoreline shows more 2nd-difference outliers at blocks 32 / 64 / 128
  than elsewhere: its fizz events start on the 32-sample control grid (block-size independent, bit for bit), so
  the matrix's run total counts blocks 333 / variable only.
- Versions: Nebula 1.50.3 (6003), Nebula FX 1.11.2 (2102). No parameter, program or state change.

## 1.50.2 — waves back to the prototype

NebulaWater.h only; WATER off, Waves 0 and every other layer unchanged in sound.

- **Foam**: the port had a 1-pole 1.6 kHz high-pass + 1-pole 6 kHz low-pass on one mono noise, against the
  prototype's 2-pole band on two decorrelated noises (design/water/ocean_demo.py `waves()`). Measured on the waves
  alone (40 s, Waves 100 %): energy above 8 kHz 9.1 % (prototype 0.5 %), above 10 kHz 7.2 % (0.26 %), centroid
  2.3 kHz (1.0 kHz). Now: Svf 2-pole high-pass 1.6 kHz + low-pass 6 kHz at the crest closing to 3.5 kHz with the
  foam envelope, noise per side mixed 0.8 / 0.2 (L/R correlation 0.57, as the prototype): above 8 kHz 0.2 %,
  centroid 0.8 kHz. `Svf` gains `k` and `hp()`.
- **Crackle**: grains u² (was u·u) and scaled by 0.4 (was ×4 then clamped at 1: saturated almost all the time);
  0.4 puts the mean where the prototype's normalised crackle sits (~0.15).
- **Fizz** (the prototype's stream of tiny bubbles, missing in the port): 160 / s at the crest fading over a
  quarter period, 1.5–5 kHz log-uniform, rise 0.25–0.7, 3–25 ms, as `kSyn` events in the patter pool (lanes
  50–67), through the scene low-pass.
- **40 Hz / 50 Hz high-passes** on the wave body and the far surf (as the prototype: no sub mud; 0–40 Hz share
  5.6 % → 1.0 %).
- **Three wave slots** (was two): a wave lives 2.3 periods and a new one starts every period, so the third start
  cut the first wave's tail (at ~2.5 % of its level).
- **Scene low-pass run / rest decided per chunk in tick()** (`sceneRun_`, was per render call): a host block
  ending inside a chunk could stop it a few samples earlier. Latent since 1.22; the fizz's short events exposed it
  (watertest D "waves", 37-frame blocks: max diff 2.0e-5 → 0).
- Tests: build 0 warnings; host_sim PASS (the usual state round-trip WARN); watertest PASS (0 failures). CPU WTR
  Shoreline 1.02 → 1.08 % of real time (desktop). Listening files: build/water/onde_1_prima.wav (1.50.1),
  onde_2_dopo.wav (1.50.2), onde_3_prototipo.wav (the prototype), the waves alone at the same peak.

## 1.50.1 — unused twins

Skin and value texts only: `process()` untouched (Tests below).

- **skin_build.py, unused twins**: every ui.json `visibleWhen` control (16: Star Div / Rate, Dly Div / Time, LFO1–4
  Rate / Div, Orbit Len, Orbit Div, Mono Freq, Planet) gets a dimmed copy in its cell for each other step of its
  switch (`IndexedEnabling/k/n/<switch>`, k != the visible step; Planet: two, Tuning has 3 steps), with the dim
  twin's design and opaque crop. Found on the Live III: Star Rate's Q-Link moved a knob that was not on the screen.
  A check of 1.50.0 showed every user parameter (289; Out L / R are meters) on a page and a Q-Link, and the 16
  conditional ones as the only screen / Q-Link mismatch. skin_check accepts the twins (same bounds and parameter).
- **formatValue**: Star Rate, Dly Time and LFO1–4 Rate read "Free: <value>" (instead of the 1.50 word) while their
  Sync switch is On (within kTellMax / kTellWidth, else the plain value). Choice parameters keep their texts: they
  are their lists in params.json and the skin. params.json kinds unchanged (Star Rate / Dly Time stay float).
- **Page-level Text labels bound to parameter 0** (`TEXT_REMAP` in skin_build.py, Nebula and Nebula FX 1.11.1):
  on the Live III the subtitle, flow pills and column captions were empty while every label inside a cell
  (Name, Value and the segment choice names, Text too) showed. The cell labels map Data through the cell to a
  parameter; the page ones mapped nothing (1.21: "Invalid", hidden; 1.21.1–1.50.0: unmapped "Data", also not
  drawn, despite showWhenDataModelInvalid "Show"). Not yet confirmed on the device when written.
- Previews: design/preview-1.50.1/ (STARS Sync / Free, LFO mixed, FX, ORBIT, REVERB, HARMONY).

## 1.50.0 — telling values (Nebula FX 1.11.0)

Value texts and skin captions only: `process()` is untouched, every program in every Quality mode renders
bit for bit as 1.49 (Tests below).

- **`nebtext::tell()`** (src/NebulaText.h, shared with Nebula FX): puts a word for the value's band before a
  numeric text ("2.2 kHz" -> "Warm 2.2 kHz"). Bands are `Word {below, word}` tables (`kWCutoff`, `kWRoom`,
  ... ; Nebula-only ones in `NebulaState.h`), thresholds in the parameter's own unit; a non-numeric text
  ("Off", "Mono", wave names, landmarks) is left alone; the whole text stays <= `kTellMax` (13) characters
  or the word is left out. `Nebula::formatValue()` = the 1.21-1.49 texts (now `formatPlain()`) + the word;
  Nebula FX the same (its 1.8-1.10 texts are `formatPlain()`). UI thread only; the tables are `constexpr`.
- **The number always stays.** host_sim infers a parameter's kind from its texts (32 / 64 / 128 probes);
  word-only texts would turn a knob into a menu in params.json and in the skin. params.json 1.49 -> 1.50 and
  FX 1.10 -> 1.11: the same kinds and choices for every parameter, only the default texts differ (66 in
  Nebula, 28 in FX). Integer and choice parameters keep their texts for the same reason.
- **Landmarks**: Drone / Space "As set" at exactly 50 % (the program unchanged), Loop Speed Half / Normal /
  Double at 50 / 100 / 200 %.
- **Captions** (make_skins.py): "NAME · WHAT IT DOES", at most `CAP_MAX` = 22 characters (checked: the
  caption pill must stay in its 292 px column). The page subtitles stay short (the room between logo and
  signal-flow strip is ~26 characters).
- **Not possible**: a division's musical length with the MPC tempo: the skin shows a choice's fixed
  `replacementStrings` from the build, not `formatValue()`.
- Versions: Nebula 1.50.0 (`version` 6000), Nebula FX 1.11.0 (2100). Previews `design/preview-1.50/`.
- **Width check**: besides 13 characters, `tellWidth()` estimates the text's width in the value font (m / w wide,
  i / l / t / . / space narrow) and drops the word over 11.5 (measured on the previews: "Grains 120 ms" fits,
  "Smooth 120 ms" ran past the value line, so Follow Time / Press Glide read "Soft" in the middle band).

**Tests (2026-11-28, all run here).** Reference = 1.49.0 (a15c09a) built in a temporary worktree *in place*
(a reference DLL copied away from its project folder does not find `Content/` and its texture programs
differ: 14 false DIFFs). `regress` 148 programs x 2 block sizes and `regressq` bit-identical to 1.49;
`fxregress` bit-identical to FX 1.10; exprtest, lushtest, qualtest, coltest, muttest, graintest, stringtest,
spectest, morphtest, modnewtest, texturetest, watertest, undotest, locktest, monotest, pulsetest, strumtest,
flttest, shimtest, subtest, xfmtest, envtest, gaptest, srctest, macrotest, progtest, looptest, bintest, diatest,
srccaptest, reartest, ordertest, perftest, freezetest, synctest, offtest, guardtest, soaktest (quick); FX:
fxtest, fxsynctest, fxevotest, fxgraintest, fxstringtest, fxmodtest, spectest, morphtest, soaktest (quick):
all PASS. Seven harnesses compared default value texts ("120 ms", "60 %", "2.0 s", "300 ms", "1.5 s",
"100 %"): they now strip the 1.50 word first (`bare()`) and check the same number; looptest expects Loop
Speed "Normal". fxgraintest's CPU check (Grain worst case <= x1.25) read x1.264 once while the suite loaded the
machine, x1.215 / x1.223 re-run alone (texts do not reach `process()`). host_sim: Nebula and FX PASS (the
usual chunk WARN). skin_check PASS (Nebula, FX).

## 1.49.0 — performance (roadmap phase 3)

Every factory program in every Quality mode renders bit for bit as 1.48 (the proof is listed under Tests).
The before / after CPU table is in the [manual](docs/MANUAL.md#cpu) (1.49 performance).

- **Multimode filter side by side** (`renderFilterExtSb` / `filterExtRunG`, NebulaVoices.h). Until 1.48 only
  the plain low-pass ran all voices side by side (`VoiceLP::run`, 1.22.2); as soon as a voice used the 1.31
  filter (BP / HP / Notch, filter 2, route, Flt FM or the 15 ms mode crossfade) every voice went through
  `renderFilterExt()` one sample at a time. Now the voices' buffers stay in `vb` / `vg` as for the low-pass and
  the filters run after the voice loop, 4 voice channels per vector register (NEON on arm64), two registers
  interleaved: lane-major copies of the chunk (4 x 4 transposes), per lane the scalar code's operations in its
  order (`VoiceLP::step`, the mode selection, filter 2, the route, the crossfade, the Flt FM coefficients with
  the same division; `f4sin01` in NebulaSimd.h is `sin01` per lane), the result written back in place and
  added with the envelope gain voice by voice by the existing loop. The comb (a delay line per voice) and mono
  output stay on `renderFilterExt()`. FLT programs: 10-11 % less CPU for the whole program in Normal, 17 % in High (desktop, both core types).
- **High: the oversampled tape 128 samples at a time.** Nebula ran `TapeHi::process()` per sample inside the
  bus loop; Nebula FX already used `TapeHi::processBlock()` (1.2.1: the FIR sums vectorised across time,
  bit-identical to per-sample calls with the same parameters). The bus loop now fills up to 128 samples of
  Pulse-gained input, runs `processBlock()` and reads the result, whenever Tape Drive is not ramping in that
  block (`drvRamp`: per-sample tape parameters, the per-sample path as before). Nothing between Pulse and the
  tape reads earlier samples of the loop (fxTick touches neither). High's extra cost over Normal falls by about
  half; no change to the filter, so the sound is the same in High too (no alias measurement needed: the bits
  are those of 1.48).
- **Shimmer heads.** `OctaveUp`, `ReverseShift` and `LushShift` read their lines through `HeadLine::readIn()`:
  `DelayLine::readLinear()` without the two clamps, which their delays provably never reach (phase in [0, 1],
  delays in [1, window + 1] inside the line), and `sin01h()` (the windows' `sin01` without the wrap that only a
  phase >= 1 needs). Same values bit for bit; 3-6 % less for the reverb with Blend / Reverse. There was no
  per-sample transcendental to remove (`sin01` is a polynomial, the glides' `exp` run in `prepare()`), and the
  extensions already cost nothing when off (`extOn_`, `swellOn_`). Tried and dropped: running the up to 8 heads
  of the Classic / Blend / Reverse shifters side by side in vector registers (bit-identical, but 30-50 % slower
  on the desktop: packing the lanes stalls on store forwarding).
- **CPU Guard** (param 290, appended; schema 39, older projects load Off; `guardUpdate()` in
  NebulaControls.h). `process()` times itself (`std::chrono::steady_clock`, a vDSO clock read on the MPC's
  Linux, no system call) only while the guard is on or still thinned; Off = the 1.48 path without a clock read.
  The share of the block time used is averaged over ~0.25 s (the average restarts at each step, so it measures
  the current level only). Over the budget (60 / 40 / 25 %) 0.5 s or more after the last step: one step thinner,
  skipping a step that would cap nothing in this program: Unison 5, 3, then Unison 2 + 6 voices, Unison 1 + 4
  voices. The caps act in `readParams()` exactly like Eco's (the unison gain glide fades the extra oscillators;
  the voice cap applies to new notes, the sounding ones keep playing). Under half the budget for `guardWait_`:
  one step back; the wait is 4 s, doubled (up to 64 s) each time the guard had to thin again within 10 s of a
  step back, reset after a calm minute. A setting change starts unthinned; prepare() too. Never saved (a project
  reloads unthinned); kept on a program change and never morphed (like Quality); not in the sound hash. Value
  text: "Off: never thins" / "60 %: thins late" / "40 %: thins" / "25 %: thins early" (the skin's segments show
  the part before ':'); a host's own parameter view also sees what it has capped ("40 %: Uni 3"). TEXTURE page,
  fourth column (CPU), first row: a four-segment switch, the tone family.
- **Denormals / disabled modules.** No new state that can go subnormal (the new code runs the same filters and
  lines as before; FTZ is set around `process()` on every CPU). offtest (Colour / Grain / Strings at mix 0 cost
  what they cost before they were ever on; dying tails keep the CPU flat, no subnormal output) passes.
- **Tests.** New `tests/perftest.cpp` (the new paths vs 1.48: High with Drive ramps + Pulse, the multimode
  filter with mode / comb switching, the shimmer modes, mono and stereo, random blocks; the CPU Guard parameter
  rules; CPU new / 1.48), `tests/guardtest.cpp` (thinning, no click, recovery, hysteresis and back-off, Off,
  block sizes, with a simulated slow CPU), `tests/shimbench.cpp` (ShimmerReverb vs a reference tree, bit for bit
  and time). Results: regress 296 renders and regressq 899 runs bit-identical to 1.48, plain and FMA
  (`-mcpu=x86_64_v3`), also with `-DNEBULA_SCALAR` (the scalar fallback = the generic-vector code = 1.48);
  Nebula FX fxregress 875 runs bit-identical to FX 1.10 (plain and FMA; FX shares NebulaFx.h); perftest,
  guardtest, shimbench PASS; the whole harness suite PASS (see tests/README.md); host_sim PASS (the known
  state-chunk WARN); builds native / arm32 / arm64 with 0 warnings.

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
