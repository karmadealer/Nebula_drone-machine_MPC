# Nebula — developer history

Technical notes per version, for whoever works on the code: what changed inside, what stayed bit for bit,
which tests prove it. What changed *for the player* is in [CHANGELOG.md](CHANGELOG.md); how each feature works
is in the [README](README.md); the test harnesses are described in [tests/README.md](tests/README.md).

## 1.83.0 / Nebula FX 1.13.0 — skin review: contrast, switches, Tap

Version 9300 (FX 2300); parameters, programs and schema as 1.82.1. No DSP change: against
1.82.1 regress (209 programs x 2 block sizes) and stateregress (1168 checks) are bit-identical, fxregress (875 runs) too.
- **Contrast** (measured on the desktop previews): the chosen segment's name was under a violet glass at 50 % and read
  worse than the others (3.3:1 against 9.9:1); skin_art.over_name() puts the light at the top and bottom edges (also the
  SOUNDS buttons and SOLO / BED). The try line fell to 1.0:1 on RHYTHM and STEPS. skin_build.calm() (values in
  skin_theme.CALM) presses the nebula's highlights down, frosts it under the panels (less on HOR LOOP: frost_art
  keeps the black hole), darkens the strips behind the subtitle and the try line.
  After: chosen segment 9.9:1 or more, try line 9.7:1 or more on the 11 pages measured, dimmed names 3.7:1 (2.3:1).
- **Tints**: SOUND ff8848 and LAYERS ffc850, GROUP_TINT_W up to 0.92 (both keys came out brown).
- **Switches**: a plain pad carries a power symbol; every radio title is on the left; STATUS_INK is white (gold only for
  the call twins).
- **Tap**: buttons that act at every press (make_skins.py ACTIONS) read Tap (MUT BACK / FWD with no history: None; STORE
  armed: Tap a scene) in formatPlain() AND in the skin's replacementStrings. docs/ui-reference.md says the strings win over
  the plugin's text, but 1.51.1 showed "Load" on a Live III with Off / On strings in its skin: which one wins is **to be
  checked on the MPC**. If the strings win, the live states (Exact, Gen 3, 2 steps, Held 2, Fading 0:12) do not show.
  host_sim now infers "float" for these buttons: BOOLS makes them switches again.
- **STEPS**: faders. **MAC B-C** moves from FX to MOD, after MACROS (ui.json order, GROUPS). Chord Bars keeps 1.82.1's
  five buttons.
- Tests: undotest, locktest, livetest, bhtest expect the new texts. Tried on an MPC Live III (MPC OS 3.11), 2026-12-29.

## 1.82.1 — compact TUI.json, the BED's own program, the looper's worker

Version 9201; parameters, programs and schema as 1.82.0. No DSP change. Nebula FX stays 1.12.1 (it has neither file).
- **TUI.json** (skin_build.compact_json()): written without spaces and indents, 16.6 -> 4.6 MB; the same tokens in the
  same order (checked on 1.82.0's skin, duplicate keys included). A line break after the commas of the outer four
  levels, so a diff names the component. Nebula FX's skin gets it when it is next generated. The effect on the time the
  MPC takes to open the plugin has not been measured.
- **BED program** (known since 1.80): NebulaDuo.h stashLoad() named the BED after BED Sound, but the BED's chunk has its
  own program (loadExtraState() selects it). Now BED Sound follows the chunk. They differ in a project saved while SET AS
  BED works (soaktest quick case 0) or while a new BED Sound waits for the bar line (that wait is not saved: the BED that
  sounded opens).
- **BED Sound chosen while DUO rests**: bedMake() starts the program chosen, but only if no project had brought a BED
  (stash_), and a save kept the old one. bedPicked() decides for both: the old BED is neither used nor saved. In older
  projects saved like that the old BED still wins, now under its own name.
- **The first SET AS BED ever**, saved before the second engine exists (~10 ms): the BED was missing from the project;
  hostSave() now takes the sound that plays.
- **Looper worker** (NebulaLoop.h): when pthread_create() failed for the job's thread, run() tried again without its
  10 ms wait: a core at 100 % while memory was short. Now it waits; a failed pthread_attr_init() tries again too (DUO
  stayed at "asked for"). With a stand-in pthread that fails for 2 s: 104 million tries / 1.95 s of CPU -> 121 / 0.02 s,
  and the job runs once memory is back. Not provoked on an MPC.
- **Chord Bars** (DUO): five choices since 1.81, but the committed skin had four buttons in a group of four and four
  replacementStrings, so by the format's rules (docs/ui-reference.md) step k of 4 landed on k/3: "4 Bars" set 8 Bars,
  "8 Bars" set Taps (read from the files, not seen on an MPC). skin_build: up to five segments (MAX_SEGMENTS; it raises
  gen_ui's limit of four, on which make_skins.py stopped), CHOICE_CAPTIONS (1, 2, 4, 8, Taps: 48 px a button). New
  images segt5_*.png. Skin against 1.82.0's: that cell, its dimmed twin and its strings differ, nothing else.
- **Tests**: duotest (+ projects saved during SET AS BED, the first and a later one; a BED Sound chosen with DUO off,
  before and after opening a project; one waiting for the bar line). soaktest: a project with DUO's BED is compared from
  the second save on, as in stateregress. freezetest and r4test had not compiled since 1.82.0 (RunLine::buf_;
  NebulaColour.h did not include NebulaSimd.h, fixed there, same arm binaries).
- **Results** (against 1.82.0): regress (209 programs x 2), regressq (1265 runs), scenregress (66) and stateregress (1651
  checks) bit-identical. The whole suite (75 harnesses, five at a time) PASS, the CPU-timing ones rerun alone: perftest
  x0.98-1.01; spectest's "block flat" check fails now and then on both versions (five alternating runs: 1.82.0 3 times,
  1.82.1 once; about 38 us a block on both when the computer is quiet). build.py native / arm32 / arm64: 0 errors, 0
  warnings; host_sim seeds 1234 and 7 no FAIL; skin_check and ui_audit PASS. **Not tried on an MPC yet.**

## 1.82.0 / Nebula FX 1.12.1 — effects in runs, NEON on arm32, low strings in tune

Version 9200 (FX 2201); parameters, programs and schema as 1.81 (446, 209, 57). Four commits: two of CPU only, the
vector code on arm32, one bug fix.
- **Effects in runs** (NebulaReverb.h and NebulaRunLine.h new; the reverb, its allpasses and shifters leave NebulaFx.h):
  ShimmerReverb::run() works on up to 128 samples stage by stage. Every line of its network is longer than a run
  (setRun() shortens the run where one is not), so what the lines give for a run was written before it: line outputs ->
  damping -> Lush / Vast allpasses -> wet sum and shimmer -> pre-delay and diffusion -> the lines' input. It replaces
  beginRun() + process(). RunLine: a power-of-two line written and read a run at a time (one delay, or a delay per
  sample). Ensemble::run(): its taps move every 8 samples, so 8 samples share them; at mix 0 the taps are not read.
  EffectsEngine::process() and Nebula FX's stage3() run the chain stage by stage over pieces that end on the 128 grid.
  shimbench: 0.36-0.69 of the reverb's time (0.75-0.87 with runs of random length).
- **NEON on arm32** (NebulaSimd.h, a commit of its own: reverting it, or NEBULA_SCALAR, gives the scalar path back):
  NEBULA_SIMD is on for clang on arm32, and NEBULA_VEC (`#pragma clang loop vectorize(enable)`) marks the sample loops
  arm64 vectorises unasked. clang leaves float loops scalar on arm32 because NEON flushes denormals; the framework sets
  FPSCR.FZ around process(), so the scalar unit does too and the values are the same. F4 is 8-byte aligned there (AAPCS),
  so objects from operator new are safe. **Compiled and inspected, not yet run on a 32-bit MPC.**
- **Scalar = vector**: the scalar fallback of Endless (NebulaSky.h) summed its 16 components in another order (found in
  1.78.9, programs 183-185, 190, since 1.81 also 201, 203, 205, 207). Now regress, regressq and scenregress are
  bit-identical between the two builds; with FMA only City still differs in rounding (its fallback's operators are
  functions, which clang does not fuse).
- **Snapshot**: fillSnapshot() reads choices and switches through iv() / bv() (the memory of getA()): half the time.
- **Bug fix, Strings**: the strings' lines were sized for ~100 Hz (they ended at ~86 Hz), but the redshift (-12 st since
  1.53) and a Parallel progression (1.56) ask the lowest ones for less: at -12 st C3 rang +475 ct sharp at 44.1 kHz,
  +622 ct at 48 kHz. Now down to 48 Hz (1024 samples instead of 512). Only strings below ~86 Hz change: regress differs
  on program 155 (BHL), scenregress on 0 and 126 (their COLLAPSE); with the old size both are bit-identical to 1.81.
- **Known, not changed**: soaktest quick, case 0 (since 1.80): a BED whose own program is not the one of BED Sound comes
  back under the name of BED Sound (its sound is the saved one; stashLoad()).
- **Tests**: shimbench (more cases, both kinds of reverb), stringtest (the bank at -12 and -17 st); rhythmtest, skytest,
  livetest wrote destinations by the old count (41 of 64), uitest and xytest did not know ORB.
- **Results** (against 1.81.0): without the Strings fix regress (209 programs x 2), regressq (1265 runs), scenregress (66)
  and stateregress (1651 checks) bit-identical, the first three also with -mcpu=x86_64_v3; Nebula FX fxregress
  bit-identical plain, FMA and scalar, its other tests PASS (fxgraintest's limit for the worst-case Grain is 40 % instead
  of 25 %: the Grain costs what it did, the plugin around it a third less: x1.234 -> x1.349); fxbench 0.60-0.74. bench
  (BENCH_CPU=2, best of 3), new / 1.81.0: Init 0.76-0.78, programs 21 / 25 / 39 0.76-0.82, worst case 0.88-0.90; the
  desktop stand-in for arm32 (tests/README.md): 0.51-0.64. UBSan build of 1.81.0: regress and scenregress clean.
  build.py native / arm32 / arm64, Nebula and Nebula FX: 0 errors, 0 warnings; host_sim seeds 1234 and 7 no FAIL.
  The whole suite (74 harnesses, five at a time) PASS, the CPU-timing ones rerun alone; what remains is the Strings fix
  (regress 155, scenregress 0 and 126, stateregress 3 of 1651, skyprogtest BHL Singularity: with the old line size all
  four PASS) and soaktest quick case 0 (above). UBSan build of 1.82.0: regress and scenregress clean, same bits.

## 1.81.0 — Chord Bars Taps, NEW CHORD in a project, the ORB family

Version 9100; no parameter added (446, as 1.80), schema 57, eight programs appended (209). A feature commit; every
factory program and project sounds as in 1.80.0 (results below).
- **Chord Bars Taps** (DUO, Auto): the Chord Bars choice list gains "Taps" (`nebduo::kTaps = 4`), instead of a new
  parameter: every page is full (32-page limit) and the DUO page has no free cell in Auto. AutoWalk::In gains
  `taps` / `next` (NebulaDuoLead.h): with taps the song position and the stopped clock leave pos_ alone; next moves one
  step at once (off_ = steps on top of the position, reset with the progression, fresh and a song start). duoPiece
  turns NEW CHORD into a step in Auto + Taps (switched off at once, leadNext_ in DuoState); chordPadTap does the same;
  duoText says "Next chord". With taps / next false the walk is the 1.80 walk (f181test: a copy, 100000 random ticks).
- **NEW CHORD in a project** (host_sim seed 7: saved 1, loaded 0): schema 57 restores NEW CHORD waiting for a chord
  while DUO is on (NebulaDuo.h load path); duoMidi lets it wait while the BED is being made (it ends only when DUO is
  off or bedSt_ == 3; the note-on branch needs the BED). Older schemas open with it off, as before.
- **Program lists and Chord Bars in old scenes**: a scene (and a MUTATE history step) holds normalised values, so a
  1.80 scene's Morph Target / Fav 1-8 / BED Sound (over 201 programs) and Chord Bars (over 4) would read as other
  choices over 209 / 5. StateCodec::oldDest() maps them for schema < 57 (kProgs180 = 201; projects older than 1.78
  read over 201 as 1.80 did), LiveEngine::readScenes() applies it for v < 57. Found by stateregress.
- **ORB** (programs 201-208, after NOR; NebulaPrograms.h on kSkyPad / kDstBase; ProgramBank: the own stage, as TOUR;
  NebulaSounds.h rows): Brass Horizon, Lighthouse Tide, Falling Choir, Static Moon, Endless Strings, Deep Orbit, Tidal
  Fall, Dust Comet. Endless or Satellite leads; a mod slot with Src Tide moves the program's own module. loudtest
  -19.78 .. -19.85 LUFS (true peaks -6.3 .. -8.9 dBFS); CPU vs DST Colony Brass 0.77-1.06 (limit 1.3).
- **Known change**: MPC automation recorded on Chord Bars (k/3 -> k/4) or on Morph Target / Fav 1-8 / BED Sound
  (k/200 -> k/208) before 1.81 maps to other values. Projects, presets and scenes keep theirs (plain values; scenes
  through oldDest).
- **Tests**: f181test (new); regress also renders the new build's programs past the reference's count;
  scenario.h REGRESS_PROGS / REGRESS_BARS (with the same parameter count the new build is the one with more programs;
  a scene block is the new build's when its NEBX schema word is); stateregress REGRESS_VERBOSE prints where two
  chunks differ; duotest Chord Bars over 5; soundstest Brass 15; program counts 209 (ordertest, skyprogtest).
- **Results** (nebula_g5 vs 1.80.0 = nebula_f2, plain and -mcpu=x86_64_v3): regress (201 programs x 2 block
  sizes bit-identical; programs 201-208 repeatable, finite, audible, peak < 0 dBFS) and regressq (1217 runs) PASS;
  scenregress (64 runs) and stateregress (1607 checks, with the 1.70 / 1.75 / 1.77.1 references) PASS with
  `REGRESS_SCENE_PARAMS=446 REGRESS_SCHEMA=56,57 REGRESS_PROGS=201,209 REGRESS_BARS=4,5`; r2-r8, snaptest, synctest,
  duotest x 3, livetest, soundstest, f180test, f181test, ordertest, skyprogtest, nortest PASS; offtest and guardtest
  PASS, each alone; bench (BENCH_CPU=2, best of 5) 0.999-1.004; host_sim seeds 1234 and 7 PASS (one WARN, the
  re-saved chunk size, as before); full build native / arm32 / arm64: 0 errors, 0 warnings; skin_check PASS,
  ui_audit 0 FAIL. WAVs of the ORB programs: build/orb-wav (24 s chord + 8 s release, peaks -6.5 .. -9.7 dBFS).

## 1.80.0 — More destinations, MUTATE over the Cosmos, PP Ratio

Version 9000; one parameter appended (445 PP Ratio, 446 in all), schema 56, programs unchanged. A feature commit; every
program and project sounds as in 1.79.0 until a new destination, PP Ratio or a MUTATE press with COSMOS on is used
(results below).
- **Destinations** (Move.h: kCosKeyD .. kRevModeD after kVolume; kDest179 = 57 choices before; modDests() names,
  macro texts In Key / Free, Wide, Scene, Glow / Dim, Ping, Vintage, Space). One list for mod slots, macros and
  Press / Wheel; LFOs and the other sources reach them through the slots, the evolution lanes have fixed targets.
  readRoutes() sets ext180_ / revRouted_ and the bases (Base180, NebulaControlState.h); apply180() (NebulaControls.h)
  from applyExtMod(). Continuous: Cos Key (cosmos + city keyAmt), Cos Wid, CityTone, knob + 0.6 m. Stepped with the
  quarter-step hysteresis: City Scn +-6, Dly / Ens Mode +-1, Rev Mode +-2; each effect steps only when its last mode
  crossfade has finished (EffectsEngine::dlySettled / ensSettled / revSettled -> StereoDelay / Ensemble /
  ShimmerReverb::modeSettled(), new const accessors in NebulaFx.h: Nebula FX unchanged). Rev Mode: Lush / Vast by
  readEffects()'s rules (Lush = Classic in Eco); processBlock() sets snap_.bus.revMode to the mode played after
  fillBus() (the Classic shimmer interval). No route = apply180() not called: bit for bit 1.79.
- **Schema 56**: StateCodec::oldDest() maps schema 54 / 55 destinations over 57 choices (scenes: LiveEngine::readScenes
  now for v < 56; MUTATE history; the example's backup exBak_[1] after exLoad()). kLateResets {56, kPpRatio}.
- **MUTATE + Cosmos** (Mutator::press(), Lock FX, while COSMOS is on): Cos Key 40-100, Width 50-90, Tone 30-70; Whistlers
  15-60 + Whistle Fall 1-4 s, Mag Chorus 15-60 + Chorus Rise 20-80, Pulsar 20-60 + Pulsar Tone 20-80, Hiss 10-45,
  Static 5-35, each only while above 0; Cosmos Level, Pulsar Rate, Euc Pulsar kept. leanTo(): Calmer / Livelier lean
  Whistlers / Mag Chorus (Darker / Brighter and Wider already leaned Cos Tone / Width). The random numbers are hashes of
  (press, parameter, salt), so the other parameters get exactly their 1.79 values.
- **PP Ratio** (id `ppratio`, 0.5-2, default 1.5): the program tail gets a third part (kX4First = kPpRatio .. kNumParams;
  tailParam / isTail / tailIdx, kX4Def), isLive() / isGlobal() stop before it, LiveEngine scenes store it.
  FxControls::dlyRatio = ppRatio() (snaps within 0.02 onto 2:1 3:2 4:3 1:1 3:4 2:3 1:2, NebulaTypes.h PpRatio);
  StereoDelay::setExt(pp, sat, ratio) reads the right line at time_ * ratio_ in Ping-Pong (1.5f = the 1.66 code bit for
  bit), ratio_ glides with timeCoef_ (snapped while Ping-Pong is silent); right line prepared for 4.05 s (same
  power-of-two buffer as 3.05 s, maxDelay larger). Value text L:R (`1:1.20` between). Dly Mode's text Ping-Pong: L-R.
  UI: FX column 4 row 1 (a lone control at the column top, as CPU Guard on TEXTURE: a column's panel and Q-Link
  rectangle grow from row 1), caption PING-PONG · L:R, visibleWhen Dly Mode Ping-Pong, family space, FX try line.
  The Dest menus (64 choices > 60) now use the compact list rows of Morph Target (5 columns x 13 rows of 32 px).
- Known change: the destination parameters are choice parameters, whose 0..1 position is index / (choices - 1); with 64 choices every destination sits at a new position (the list grew the same way in 1.68, 1.69 and 1.76). Projects, presets, scenes, the MUTATE history and the examples keep their destinations by name (plain values, oldDest()). Automation recorded on a Dest parameter (a Mod / Mac / Press / Wheel Dest lane in an MPC sequence) before 1.80 replays its old 0..1 values and can land on another destination: re-record it, or pick the destination by hand. A Q-Link turned on a Dest parameter steps through the list from where it is (unaffected).
  Checked by name: f180test (8) loads a 1.79 project with all 24 destination parameters at choices 33-56 and finds the same
  names; soundstest compares a 1.72 project's Dest parameters by text; stateregress (with REGRESS_DEST, below) compares
  every destination of every saved, loaded and re-saved project as a choice number against 1.79 (and audio).
- Tests: new f180test (see tests/README); the destination-index tests moved to 64 choices; r2test's oldDest reference.
  scenario.h (scenregress, stateregress): "PP Ratio" joins the jumps' skip list; `REGRESS_DEST=57,64` compares the 24
  destination parameters as choice numbers (chunk entries, scene blocks, MUTATE history, checkpoints; the jumps write
  the same choice to both builds); `REGRESS_SCHEMA=55,56` the NEBX schema word; a chunk DIFF names the checkpoint and
  byte. Without them the first run differed only there: scenregress in the jumps (the pool and the destinations'
  0..1 values), stateregress in chunk bytes (no audio difference anywhere).
- **Results** (vs 1.79.0, 5919294 = nebula_u1): regress 201 x 2 and regressq 1217 runs bit-identical, plain and FMA
  (-mcpu=x86_64_v3); scenregress 64 runs PASS (audio, parameters, chunks) and stateregress 1607 checks PASS (every
  chunk byte, every render; references 1.70 / 1.75 / 1.77.1), plain and FMA, with `REGRESS_SKIP=ppratio
  REGRESS_SCENE_PARAMS=445 REGRESS_DEST=57,64 REGRESS_SCHEMA=55,56`. f180test PASS (23 checks: layout, a silent route
  bit for bit, every new destination audible, the stepped ones click-free under a square LFO (worst step after a switch
  0.81-1.01 x the step before, limit 1.5), PP Ratio echo times, MUTATE + Cosmos, blocks 128 / 37, projects by name).
  r2-r8 tests, snaptest, synctest, duotest x3, livetest, soundstest (1.72 reference), offtest and guardtest
  (each alone, BENCH_CPU=2) PASS. bench BENCH_CPU=2 best of 5: new / 1.79 = 0.996-1.009 (Init, programs 21 / 25 /
  39, worst case, Eco / Normal / High). build.py native / arm32 / arm64: 0 errors, 0 warnings (no generic slider);
  skin_check and tests/ui_audit.py PASS (446 parameters, 32 pages). host_sim seed 1234 no FAIL (one WARN as in 1.79:
  re-saved chunk). host_sim seed 7: one FAIL, NEW CHORD saved as 1 comes back 0. That is 1.79.0's behaviour too
  (reproduced with the harness on nebula_u1: DUO on, NEW CHORD waiting for "Play a chord" is not restored by a load);
  the 446th parameter only changes host_sim's random sweep, which now turns DUO on. Not changed here.

## 1.79.0 — Usability: PERFORM, page counter, set-up page last, Chord Pad, Sound Type on load

Version 8900; one parameter appended (444 Chord Pad, 445 in all), schema 55 (unchanged), programs unchanged. A feature
commit after the refactor; the sound of every program and project is unchanged (results below).
- **PERFORM** replaces LIVE (PLAY sub-tab 1). The MPC allows 32 tabs and Nebula has 32, and LIVE already held the
  live controls (bar actions, macros, STORE / HOLD / scene pads, XY), so the page took LIVE's place instead of
  pushing one out. Columns 1-3 as LIVE; column 4: SET AS BED, NEW CHORD (DUO's big pads), then the XY pad over rows
  3-4, whose cells in ui.json are now XY X / XY Y: their Q-Links (8, 4), drawn as the pad only (skin_build skips the
  cells under an XY pad). `build(fixed_except=...)`: SET AS BED and NEW CHORD sit in column 4 on PERFORM and column 1
  on DUO (MUTATE / JOURNEY hold those cells on PERFORM); every other shared control keeps its cell.
- **Page counter** (`build(counter=True)`): a Text label right of the try line on every page, "KEY n/m · n/32".
- **MIXER** (Safety, Pad Notes, CC Map, the mutes, Init Layer) moved from LAYERS' end to MOD's end, the last page;
  only the page order changed (ui.json page order + GROUPS). CPU Guard stays on TEXTURE, beside Voices and Unison,
  which it caps (MIXER has no free cell).
- **Chord Pad** (id `chordpad`, int -1..127, -1 = Off; isLive and isGlobal by position, outside the snapshot like
  NEW CHORD): duoMidi() takes its note on as a tap of NEW CHORD (`chordPadTap()`: arms it while the BED runs; a
  second tap before a key disarms it), its note off / poly pressure too, ahead of the NEW CHORD capture, Pad Notes
  and Chords By; the SET AS BED queue drops it. handleMidi() drops the note before Pad Notes, so it never plays with
  DUO off either. Value text "C1 (36)" (MPC names, C3 = 60). DUO page column 4 row 4; the As Played help card is
  three rows high. snaptest's kNotInSnapshot and scenario.h's not-jumpable list gain it.
- **Sound Type in host_sim**: the state round trip failed on 418 Sound Type because a loaded project's fresh reset
  moved the SOUNDS page to the program's type (`soundSync()`). Now `LiveEngine::reset(p, fresh, keepView)` with
  keepView = a loaded project of schema 52 on (1.74+, which all saved the page) calls `SoundsPage::keep()`: the saved
  type and page (clamped), Sound = the program's slot when it is in that type. An opened instance, a program change
  and older projects follow the program as before. Browsing only: nothing audible changes.
- **ui.json lists**: the 41 `"widget": "slider"` cells (Nebula's list boxes, never the MPC's generic slider) are
  `"knob"` with the menu overlay, so the SDK's gen_ui no longer warns; make_skins LISTS / skin_build LIST_BOXES draw
  them as list boxes exactly as before (same components).
- **Tests**: scenario.h `REGRESS_SKIP=id,...` (scenregress, stateregress): chunks compared without those entries, a
  new build may append parameters (checkpoint values compared over the reference's count).
  soundstest's project check follows the new rule (a 1.79 project: the page it was saved on; a 1.72 one: its program).
- **Results** (vs 1.78.12, nebula_r8b): regress 201 and regressq 1217 PASS bit for bit, plain and FMA; scenregress
  (`REGRESS_SKIP=chordpad`) 64 runs PASS, audio, parameters and chunks, plain and FMA; stateregress
  (`REGRESS_SKIP=chordpad,sndtype,sndpage,sound`, references 1.70 / 1.75 / 1.77.1) 1607 checks PASS, plain and FMA,
  no audio difference anywhere (chunks differ only by the appended Chord Pad, the scene blocks' extra float and, for a
  chunk saved before any audio, the SOUNDS page kept on load). duotest x3 (with the Chord Pad checks), livetest,
  soundstest (with the 1.72 reference), snaptest, synctest, r2-r8 tests PASS; skin_check and tests/ui_audit.py PASS
  (445 parameters, 32 pages); build.py native / arm32 / arm64 0 errors 0 warnings (no generic-slider warning);
  host_sim seeds 1234 and 7 no FAIL (Sound Type round trip fixed), one WARN as in 1.78.12 (re-saved chunk size).
  Not run here: offtest, guardtest; the hardware test is the user's.

## 1.78.12 — Engine refactor R8b: the control code, DUO and the examples; the refactor is complete

Version 8812; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R8b, the
last of the engine refactor (`design/claude/plan-refactor-engines.md`): moves and renames only, no arithmetic touched.
Nebula.cpp is now the class (engines, ports, life cycle declarations, the block's order) and nothing else.
- **readParams()** (~420 lines) split into one function per owner, called in the same order: readQuality,
  readColourGrain, readVoice, readEffects, readHarmony, readInserts, readWater, readSpace, readBrass, the mood macros
  and POWER, readMovement, readRoutes, readStars, readTransport, readBlackHole (each under 80 lines). What one part
  leaves for a later one (the tempo, the evolution's segment length, DUO's chords flag, the context) travels in a
  small `BlockRead`. The Black Hole's control code (bhTick / bhApply / bhSpark) moved to **NebulaControlBh.h**;
  NebulaControls.h 851 → 766 lines.
- **NebulaControlState.h** (new): the control code's state in small structs, members of Nebula: `StarField stars_`
  (the star clock, captured / staged clocks, the voices, the settings), `BhControl bh_` (horizon, collapse, redshift,
  the bases it acts on, COLLAPSE's button and text state), `RhythmClock rhythm_` (the grid, its free position, the
  Euclid layers, the Steps source), `WaterClock water_`; the bases of the 1.55 / 1.68 / 1.69 routes. The ~80 fields
  were renamed to them (e.g. `bhCents_` → `bh_.cents`, `rhy_` → `rhythm_.grid`); `starSong_` (the transport flag)
  stays Nebula's.
- **NebulaDuoState.h** (new): `DuoState` (DUO's ~90 fields) and `ExampleState` (the examples'), private bases of
  Nebula, so DUO's code reads them unchanged on either instance (`top_->…`, `two_->…`); `inner_` / `top_` are set by
  the DuoState constructor. **NebulaStateStage.h** (new): `StateStage`, the state exchanged between the threads (a
  loaded project waiting for reset(), the published evolution snapshot and its word layout), a private base.
  **NebulaParamDefaults.h** (new): the program defaults (kGrainDef … kWaterDef, tailDef(), x4Def()) as
  `NebulaParamDefaults : NebulaParamIds`, the public base that replaces NebulaParamIds.
- **NebulaDuo.h** (1306 lines) split: NebulaDuo.h (host calls, projects, making engines, the screen, the key, SET AS
  BED, As Played, and now the live / DUO / example parameter routing liveParamChanged() / liveText()) and
  **NebulaDuoPlay.h** (new: the outer instance on the audio thread, Auto and the pairs, the BED, the value texts).
- **NebulaPorts.h** (new, included right after the class): MutPort, VoicePort, SynthPort, ModPort, LivePort, the thin
  wrappers that hand them over (liveTick(), progGo(), startVoice(), …) and guardBites(); GuardPort stays in the class
  (process() uses it). prepare() / reset() moved to NebulaSetup.h; loopStage() and texKeyHz() to NebulaVoices.h;
  soundHash() / soundHashCached() to NebulaControlTicks.h. Nebula.cpp's include list names the engines and what
  Nebula's own code uses (the layers' and effects' blocks come through their engines). Nebula.cpp 1334 → 599 lines.
- ARCHITECTURE.md: the table of Nebula's own code and where its data lives.
- Results: regress (201 x 2), regressq (1217), scenregress (64), stateregress (1607) bit-identical against 1.78.11,
  plain and FMA (`-mcpu=x86_64_v3`); the scalar build (`-DNEBULA_SCALAR`) bit-identical against scalar 1.78.11
  (regress + regressq, plain and FMA); r2test-r7b2test, r8test, snaptest, synctest, duotest (3 runs), livetest PASS;
  offtest and guardtest (alone) PASS; full build (native, arm32, arm64) and Nebula FX 0 warnings.
- Bench (BENCH_CPU=2, best of 5, reference / new): 0.998-1.018 (a first run had Init Normal at 1.028, the first case
  timed; the rest 0.998-1.013).

## 1.78.11 — Engine refactor R8a: CPU Guard, Live texts, Nebula.cpp's header, ARCHITECTURE.md

Version 8811; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R8a of the
engine refactor (`design/claude/plan-refactor-engines.md`): R8, the closing phase, is split in two like R7 (R8a here,
R8b = the control code, DUO and the examples, Nebula.cpp as a thin orchestrator). Moves only, no arithmetic touched.
- **NebulaCpuGuard.h** (new): `class CpuGuard` (member `guard_`), the CPU Guard's timing: the smoothed load, the
  budget per setting, one step thinner / back, the back-off, the level for the value text (`shown()`). Was
  guardUpdate() and 7 fields of Nebula. Which level would cap anything is asked through a port (`Nebula::GuardPort`,
  `bites(level)` = `Nebula::guardBites()`, now in Nebula.cpp): Unison and Voices are read live after the block, the
  same moment as before (the block's events may have written them), and DUO's second engine is asked too. Nebula
  keeps kGuardMax / kGuardUni / kGuardVox (what a level caps) and applies the level in readParams(); DUO's second
  engine follows the first with `guard_.follow()`.
- **NebulaLiveText.h** (new, included at the end of NebulaLive.h): LiveEngine's value texts, `text()` (scenes,
  Journey, legs) and `outText()` (mutes, Init Layer, Swell In, FADE OUT, Safety, Seamless, set list, the sound
  playing), with `secsText()` / `clockText()` for the old lambdas (same strings). NebulaLive.h 859 → 769 lines.
- **Nebula.cpp**: the 395-line feature notes that opened the file (signal flow, Hold system, evolution, harmony, one
  paragraph per feature since 1.8) moved verbatim to **docs/engine-notes.md**; the file now opens with the engine
  figure. `duoText()` (DUO's value texts) moved to NebulaDuo.h. 1779 → 1334 lines.
- **ARCHITECTURE.md** (new): the engines, what each owns and where, the order of a block, the rules in short.
  **CLAUDE.md** (new): points agents at ARCHITECTURE.md and the refactoring checks.
- Tests: **r8test** (new, 15 checks: CpuGuard alone with a test port); guardtest reads the guard through
  `guard_.level()` / `setting()` / `setScale()`.
- Results: regress (201 x 2), regressq (1217), scenregress (64), stateregress (1607) bit-identical against 1.78.10,
  plain and FMA (`-mcpu=x86_64_v3`); the scalar build (`-DNEBULA_SCALAR`) bit-identical against scalar 1.78.10
  (regress + regressq, plain and FMA); r2test-r7b2test, r8test, snaptest, synctest, duotest (3 runs), livetest PASS;
  offtest and guardtest (alone) PASS; full build (native, arm32, arm64) and Nebula FX clean.
- Bench (BENCH_CPU=2, best of 5, reference / new): 1.001-1.014.

## 1.78.10 — Engine refactor R7b2: Strum / Arp, the progression and the voice synthesis

Version 8810; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R7b2 of the
engine refactor (`design/claude/plan-refactor-engines.md`), the end of R7: moves and renames only, no arithmetic
touched. `controlTick()` and `render()` stay in Nebula as the orchestrators, calling the classes in the same order.
- **NebulaVoiceStrum.h** (new): `class VoiceStrum` (`vox_.strum()`): the Strum Amt glide, the step clock, Strum
  Up / Down / Up-Down / Random and the Arp (patterns, Arp Chance, Human, Accent, Ratchet). Was strumTick() and 8 fields.
- **NebulaVoiceProg.h** (new): `class ChordProgression` (`vox_.prog()`): the Chord Prog steps (free clock or song
  position), the Parallel shift of the drone and the layers (`cents()`, `lay()`), Diatonic (`pc()`, `shift()`, the
  voices' targets `targets()`). Was progTick, progScale, diaShift, diaTargets and 12 fields.
- **NebulaTypes.h**: `struct VoiceClock` (song, ppq per sample, block ppq, beats per bar, clock, block clock), the
  step clock the strum and the progression read (`Nebula::voiceClock()`).
- **NebulaVoiceSynth.h** (new): `class VoiceSynth` (`vox_.synth()`), the sound of the voices: `start()` / `release()`
  (was startSound / releaseVoice), `setEnv()`, `voiceControl()` (was updateVoiceControl), `tick()` (the control
  tick's glides of the oscillator controls, Strum, Cross FM, chord-tone detune and spread, the filter LFO and the
  shared cutoff, the voice filter's tick, wow / flutter, noise tone, every sounding voice, noise and dust levels,
  Texture), `renderVoices()` (sub phases, unison oscillators, chord tones, subharmonics, Cross FM, Texture, the voice
  filter and the envelope), `renderNoise()` (the noise layer and the Memory dust), and the `TexturePlayer`. Templates
  on the voice container and a port (`Nebula::SynthPort`: Black Hole redshift, DUO's glide, Texture pitch, chord
  tones, Swell In, the step clock, Rhythm Human, wow, the Texture files). 43 fields moved out of Nebula (glided
  oscillator controls, unison gains, chord level / detune / spread, cutoff, wow, noise and dust generators, Cross FM,
  subharmonics, the tuning glide, the Texture player); bhEnv_ is now `vox_.synth().drone()`. Nebula keeps thin
  startSound / releaseVoice / setEnv for the engine's port and the control code.
- **Decisions** (rule 9, in the plan): progPos_ and progStep_ belong to the ChordProgression; the control code's
  write on a Chord Prog change goes through `patternChange()` at the same moment as before. progLay_ and progCents_
  belong to it too, read through `lay()` / `cents()` (Stars, Strings, Black Hole, Texture pitch). The glided controls
  the control code snapped (snapControls) are written through `VoiceSynth::snap()`.
- **tests/r7b2test.cpp** (new, rule 18): progression, Strum / Arp and the synthesis without the plugin (26 checks,
  see tests/README.md); duobed.h reads the progression's degree through `vox_.prog().deg()`.
- **Results**, 1.78.10 against 1.78.9 (2440f23): regress 201 x 2 and regressq 1217 runs bit-identical, scenregress 64
  runs and stateregress 1607 checks identical; the same with both DLLs built with `-mcpu=x86_64_v3`. `-DNEBULA_SCALAR`
  builds (the arm32 path) against the scalar 1.78.8 (equal to scalar 1.78.9): regress and regressq bit-identical,
  plain and FMA. r7b2test, r7b1test, r7test, r6test, r5test, r4test, r3test, r2test, snaptest, synctest, duotest (3 runs),
  livetest, offtest, guardtest PASS. bench pinned to CPU 2, best of 5: reference / new 0.989-1.004. Builds native /
  arm32 / arm64 and Nebula FX: 0 errors, 0 warnings, validate PASS; the final sources (version, comments) rebuilt: regress
  bit-identical, plain and FMA.
- **Still open** (as in 1.78.9): the vector and scalar builds of one version differ on programs 183, 184, 185, 190;
  duotest's single crash under load in 1.78.9 did not come back here.

## 1.78.9 — Engine refactor R7b1: the voices' controls and the voice filter

Version 8809; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R7b1 of the
engine refactor (`design/claude/plan-refactor-engines.md`; R7b is split in turn: R7b1 the controls and the filter,
R7b2 Strum / Arp, the progression, the oscillators, noise, dust and Texture): moves and renames only, no arithmetic
touched.
- **NebulaTypes.h**: `struct VoiceControls` (member `vc_` of `Nebula`), the synthesis controls the control code makes of
  the parameters (amp envelope, the oscillators' targets, unison ratios and gains, Detune / Spread, Drift / Wow,
  Resonance, filter LFO depth, noise tone, Memory dust, Sub Shape, subharmonics, VLFO Delay, the filter envelope and
  Vel Bright / Key Track, the filter configuration, Flt FM and filter 2, Cross FM, Strum / Arp / Ratchet / Accent and
  the progression's settings) and the voice gain `kVoiceGain`; `struct FltCfg` (was nested in Nebula). 67 members
  `x_` became `vc_.x` (a mechanical rename); the control code (NebulaControls.h, NebulaControlTicks.h, NebulaDuo.h)
  writes them, the synthesis reads them. The values the synthesis glides itself (pos1_, cents1_, the unison gains,
  sub_, noise_, cutLog_, chordLvl_, subh1_ / subh2_, strumAmt_, xfm_ ...) stay synthesis state.
- **NebulaVoiceFilter.h** (new): `class VoiceFilter`, a support class of the VoiceEngine (owned by it, reached as
  `vox_.filter()`; templates on the voice and the voice container, so the header needs no engine): the shared
  low-pass coefficients of a control tick (`shared()`, the old lpC_ cache), the filter envelope (`envTick()`) and a
  voice's own cutoff (`voiceCut()`), the multimode filter's chunk tick (`tick()`: configuration crossfade, Flt FM
  glide, filter 2's coefficients, the comb's delay and feedback), `renderExt()` (one voice through the extended filter)
  and `renderExtSb()` (NEBULA_SIMD: every voice side by side), the comb lines (`prepare()`, the only allocation,
  `clearComb()`). Removed from Nebula: fenvTick, voiceCut, fltTick, renderFilterExt, renderFilterExtSb,
  filterExtRunG, kWarmK and their 23 fields.
- **Decision** (rule 9, in the plan): the configuration crossfade (`fltFade1_`) belongs to the filter; the mod
  routes' mode step reads it through `VoiceFilter::settled()` at the same moment as before. The other fields both
  sides wrote (progPos_, progStep_, progLay_, progCents_) are R7b2's.
- **tests/r7b1test.cpp** (new, rule 18): the VoiceFilter without the plugin (20 checks, see tests/README.md);
  duotest, duobed.h and guardtest read the renamed controls through `vc_`.
- **Results**, 1.78.9 against 1.78.8 (01a7c2b): regress 201 x 2 and regressq 1217 runs bit-identical, scenregress 64
  runs and stateregress 1607 checks identical; the same with both DLLs built with `-mcpu=x86_64_v3`; step a (the
  rename alone) checked the same way before step b. `-DNEBULA_SCALAR` builds of both (the arm32 path): regress and
  regressq bit-identical, plain and FMA. r7b1test, r7test, r6test, r5test, r4test, r3test, r2test, snaptest, synctest,
  duotest, livetest, offtest, guardtest PASS. bench pinned to CPU 2, best of 5: reference / new 0.995-1.011. Builds native /
  arm32 / arm64 and Nebula FX: 0 errors, 0 warnings, validate PASS.
- **Found, not changed** (1.78.8 does the same): the vector build (SSE on x86-64, NEON on arm64) and the scalar
  build (arm32) of the same version differ in regressq on programs 183, 184, 185 and 190 (24 runs plain, 30 with
  FMA); the README claims the two paths are bit-identical. Worth a look outside the refactor. duotest crashed once
  (segfault in the SET AS BED section) while other tests loaded the machine, then passed 7 runs in a row (the 1.78.8
  build 3 of 3): an intermittent fault, cause unknown.

## 1.78.8 — Engine refactor R7a: the voice engine (who plays the voices)

Version 8808; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R7a of the
engine refactor (`design/claude/plan-refactor-engines.md`; R7 is split as the plan allows: R7a hold + allocation,
R7b synthesis + filter): moves only, no arithmetic touched.
- **NebulaVoiceEngine.h** (new): `class VoiceEngine` (member `vox_`) owns the eight voices (`Voice` and `Slot`, moved
  from the class `Nebula`: data the synthesis fills), the keys that are down and the note order, the HOLD system
  (Normal / Latch / Drone / Layer, the Layer capture, at most four held notes, the HOLD / RELEASE / Hold Mode edges of
  the block start, the transport stop = All Notes Off), the allocation (the same note again, a free voice under the
  Voices limit, else the steal: oldest releasing, oldest playing, oldest held), the held-note snapshot for the state
  save and the HOLD text, and the Express input (channel / poly aftertouch, the loudest pad, pad up, mod wheel, pitch
  bend; `pressure(curve)` with Press Curve). Interface: `holdControls()`, `noteOn()`, `noteOff()`, `allNotesOff()`,
  `start()`, `releaseHeld()`, `publishHeld()`, the Express setters, iteration over the voices (`begin()` / `end()` /
  `operator[]` / `index()`), and the edges DUO's BED and `reset()` need (`holdLatched()`, `latch()`, `holdEdge()`,
  `releaseEdge()`, `seeMode()`, `seeRelease()`, `resetHold()`, `adoptHeld()`, `handOver()`, `clearKeys()`).
- The engine reaches the rest of Nebula through a port (`Nebula::VoicePort`): HOLD and Hold Mode read live at the
  note (Pad Notes, the CC map and DUO may have written them earlier in the block: the moment of the read is the old
  one, so they stay in snaptest's `kNotInSnapshot`; R1 had left this read to R7), DUO's chosen voice (`bedAlloc_`), the
  Voices limit, and the synthesis start / release of a note (`Nebula::startSound()`, the rest of the old
  `startVoice()`; `Nebula::releaseVoice()`).
- **NebulaVoiceLP.h** (new): `VoiceLP` / `VoiceLPCoeffs`, the voice low-pass, moved from Nebula.cpp.
- **NebulaVoices.h**: the MIDI of a block is decoded there (Flyby trigger note, Shim Swell, Pad Notes / CC map, DUO's
  BED first) and handed to the engine; the synthesis (control tick, Strum, Cross FM, the multimode filter, the
  progression, render) stays a part of `Nebula` until R7b, reading the voices through `vox_`.
- **Decisions** (rule 9, in the plan): Texture (rendered per voice inside the voice loop) goes with the synthesis in
  R7b; the code that writes the layers' targets and the layer mutes (NebulaControlTicks.h / NebulaControls.h) is
  control code, not voice code: R8 (with `readParams()`), not R7.
- **tests/r7test.cpp** (new, rule 18): the VoiceEngine without the plugin (43 checks, see tests/README.md). duotest
  and duobed.h read the moved state through `vox_`.
- **Results**, 1.78.8 against 1.78.7 (c4ca31f): regress 201 x 2 and regressq 1217 runs bit-identical, scenregress 64
  runs (audio, parameters, chunks) and stateregress 1607 checks identical; the same with both DLLs built with
  `-mcpu=x86_64_v3`; r7test, r6test, r5test, r4test, r3test, r2test, snaptest, synctest, duotest, livetest, offtest,
  guardtest PASS. bench pinned to CPU 2, best of 5: reference / new 0.994-1.011. Builds native / arm32 / arm64 and
  Nebula FX: 0 errors, 0 warnings, validate PASS.

## 1.78.7 — Engine refactor R6: the modulation engine

Version 8807; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R6 of the
engine refactor (`design/claude/plan-refactor-engines.md`): moves only, no arithmetic touched.
- **NebulaModulation.h** (rewritten): `class ModulationEngine` (member `mod_`) owns the movement that was spread over
  `Nebula`: the four LFOs and their sync, the eight mod slots and the example on trial, Gravity, the XY pad, the
  sources (Chaos, Walk, Follow, Vox LFO, Tide), Express (pressure / wheel, POWER), the macros, Flyby, the destination
  slews and the recall / load glide, the front / back amount, CAPTURE / RECALL of the LFO phases and the sources, and
  the ModState / SrcState blocks of the extra state (`packMod` / `readMod` / `packSrc` / `readSrc`, same bytes).
  Interface: `prepare()`, `readRoutes()` / `readSources()` / `readEvolution()` / `readOrbit()` (per block, from the
  snapshot's `mod` and `evo` structs), `tick()` (the 32-sample grid), `evolve()`, `follow()`, `hardReset()`,
  `resetTide()`, `resetLanes()`, the requests (`requestCapture/Recall/ReEvolve/Fly()`, `dropRequests()`),
  `rates()` / `dilate()` (the Black Hole), `usesSource()`, `forEachRoute()`, the state accessors, and `frame()`.
- **ModFrame** (NebulaTypes.h, with `EvoState` and `MusicContext`): what the movement gives the rest of Nebula each
  tick (the slewed destinations, cents, detune factor, cutoff, reso, pan / width / gain, rear, POWER, the Vox LFO,
  the evolution state, the eight lanes and the recall offsets). The frame is the engine's live state, not a copy, so
  every reader sees the value at the moment it read it before.
- **NebulaEvolution.h** (new): `class Evolution`, the engine's support class: the eight lanes and their clock (Evo
  Speed, Orbit, Orbit Sync), the filter LFO / wow / flutter phases, CAPTURE / RECALL / RE-EVOLVE of the trajectory and
  the evolution block of the state (`adopt()`).
- The engine reads the parameters through the snapshot, and what Nebula owns through a port (`Nebula::ModPort`): the
  pressure, DUO's BED (`bedMod()`), and the three Flyby settings, read when a pass starts (Pad Notes and the CC map
  may have written them earlier in the block; the moment of the read is the old one).
- **NebulaControlTicks.h** (new, the rest of the old NebulaModulation.h): the Nebula members that tick on the same grid
  and are not the movement: the CAPTURE / RECALL / RE-EVOLVE / FLYBY buttons, the evolution's voice targets, Stars,
  Water, the rhythm, the harmony steps and the snapshots of colour and stage (R7 / R8). `modTick()` and
  `evolveTick()` there fill the engine's `Tick` / `EvoTick`.
- **Decisions** (rule 9, in the plan): the CAPTURE hash (`soundHash()`, it reads the whole parameter set, like the
  state codec) is host-level and moved into Nebula.cpp; `MusicContext` (root, tuning, scale, centre) is filled by
  Nebula in `readParams()`, because DUO's BED shares it; the evolved voice targets stay with the voice code (R7); the
  mood macros stay in `readParams()`; the control code that writes the layers' targets and the layer mutes (planned
  for R6 in R4's notes) is not movement and stays with Nebula's control ticks (R7 / R8).
- **tests/r6test.cpp** (new, rule 18): the ModulationEngine without the plugin (53 checks, see tests/README.md).
  synctest and duotest read the moved state through `mod_`.
- **Results**, 1.78.7 against 1.78.6 (5d8a123): regress 201 x 2 and regressq 1217 runs bit-identical, scenregress 64
  runs (audio, parameters, chunks) and stateregress 1607 checks identical; the same with both DLLs built with
  `-mcpu=x86_64_v3`; r6test, r5test, r4test, r3test, r2test, snaptest, synctest, freezetest, duotest, livetest,
  modnewtest, offtest, guardtest PASS. bench pinned to CPU 2, best of 5: reference / new 0.991-1.008. Builds native /
  arm32 / arm64 and Nebula FX: 0 errors, 0 warnings, validate PASS.

## 1.78.6 — Engine refactor R5: the live engine

Version 8806; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R5 of the
engine refactor (`design/claude/plan-refactor-engines.md`): moves only, no arithmetic touched.
- **NebulaLive.h** (rewritten): `class LiveEngine` (member `live_`) owns the live performance that was ~25 member
  functions and ~80 fields of `Nebula`: scenes (store, recall, the scene / program sets), Journey, the set list,
  bar Quantize and the requests waiting for it, Seamless, the layer mutes, Init Layer, Swell In, FADE OUT, Safety,
  Pad Notes, the CC map, their value texts and the scene block of the extra state (v43: `saveScenes()` /
  `readScenes()`, same bytes; the parser's layout thresholds stay in `loadExtraState()`). Interface: `init()`,
  `prepare()`, `tick()` (start of every block / piece), `outTick()`, `outSample()` / `outEnd()` (the output stage),
  `reset()`, `progGo()`, `pad()`, `cc()`, `swellMs()`, `paramChanged()`, `soundChanged()`, `edited()`, `text()`, and
  read-only accessors (`mute(k)`, `outRuns()`, `fading()`, `gliding()`, ...).
- Two support classes: **NebulaLiveGlide.h** (`LiveGlide`: the glide every scene / favourite / leg / program change
  uses, with the routed-depth V) and **NebulaLiveSounds.h** (`SoundsPage`: the SOUNDS page's programs, browsing,
  the tapped-sound request).
- The engine reads and writes the parameters live through a port (`Nebula::LivePort`), like the Mutator: tick() runs
  before readParams() and writes the values the block then reads, the parameter / text calls run on the UI thread,
  and it rereads what it has just written. Everything that belongs to the rest of Nebula (the program number, MUTATE,
  COLLAPSE, the modulation examples, DUO's pairs and SET AS BED, the held notes, the redraw request) it asks for
  through the port: the engine touches no other engine's state.
- Nebula keeps thin wrappers with the old names (`liveTick`, `liveReset`, `livePad`, `swellMs`, `progGo`, ...), the
  MPC redraw throttle (after `live_.tick()`), `quiet()`, `dispReq_` and `evPos_`. `liveParamChanged()` routes the live
  parameters to the engine and keeps DUO's and the examples' branches; the DUO value texts moved verbatim into
  `Nebula::duoText()`. The control code reads the mute gains as `live_.mute(k)`; DUO, the examples and the state code
  use the accessors.
- **Decision** (rule 9, in the plan): DUO (NebulaDuo.h: the host of the second engine, its host calls, MIDI and shared
  values) and the modulation examples (NebulaExample.h: presets written into free mod slots) are host-level code of
  Nebula, not engines: their direct parameter reads stay, as Nebula.cpp's; R8 decides on their files.
- **tests/r5test.cpp** (new, rule 18): the LiveEngine without the plugin (51 checks, see tests/README.md). duotest /
  duobed.h read the glide and the program set through `live_`.
- **Results**, 1.78.6 against 1.78.5 (393deed): regress 201 x 2 and regressq 1217 runs bit-identical, scenregress 64
  runs (audio, parameters, chunks; Live, looper and DUO included) and stateregress 1607 checks identical; the same with
  both DLLs built with `-mcpu=x86_64_v3`; r5test, r4test, r3test, r2test, snaptest, duotest, livetest, freezetest,
  synctest, offtest PASS. bench pinned to CPU 2, best of 5: reference / new 0.986-1.015. Builds native / arm32 /
  arm64 and Nebula FX: 0 errors, 0 warnings, validate PASS.

## 1.78.5 — Engine refactor R4: the layer engine

Version 8805; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R4 of the
engine refactor (`design/claude/plan-refactor-engines.md`): moves only, no arithmetic touched.
- **NebulaLayers.h** (new): `class LayerEngine` (member `layers_`) owns the bus generators Water, Cosmos, Sky (Endless,
  Satellite), City and Black Hole and the inserts Colour, Grain and Strings (the stage objects that were Nebula's
  `water_`, `cos_`, `sky_`, `city_`, `bh_`, `colour_`, `grain_`, `strings_`). `prepare()` (every allocation of the
  layers, the Grain / Strings modulation rings attached), `resetGenerators()` (Water, Cosmos, Sky, City, at the place
  of the hard reset where they were reset), `forEachGenerator()` (a template over the fixed list, in render order, no
  virtual), `renderGenerators()` (called from `render()` where the five `if (x.needsRun()) x.render(...)` lines were,
  after the voices, Stars, noise and dust), `inserts()` (Colour per chunk piece -> loop hook -> Grain -> Strings, called
  from `processBlock()` between `effects_.eq()` and `effects_.process()`). Each layer is still skipped entirely while
  idle (`needsRun()`). Adding a layer = its class + a member + one line in `forEachGenerator()` or `inserts()`.
- The **looper** stays Nebula's (its worker also makes DUO's BED; its take / arm logic reads the transport and the live
  state): its block moved verbatim into `Nebula::loopStage()`, which `inserts()` calls through the hook between Colour
  and Grain, as before. processBlock() now reads: voices / generators -> `fillBus()` -> `effects_.eq()` ->
  `layers_.inserts()` -> `effects_.process()`.
- The control code (readParams, the mood macros, the 1.55 / 1.68 routes, the Black Hole / Water / Cosmos / Sky / City
  ticks) still writes the layers' targets, now through `layers_.water()` etc. (mechanical rename, ~200 sites); it moves
  with the ModulationEngine (R6). The layer mutes (`muteG_`) stay in that control code (R5 / R6). Texture (rendered
  per voice inside the voice loop) and Stars (a voice pool triggered by the step clock and the harmony) stay with the
  voices and the modulation until R7 / R6; Spectral Freeze is already in the EffectsEngine (R3). Decision recorded in
  the plan.
- NebulaCosmos.h, NebulaCity.h, NebulaBlackHole.h call `mpc::dsp::flushDenormal` by its full name (they needed
  Nebula.cpp's `using namespace mpc::dsp` before them): the same function, now the headers compile on their own.
- **tests/r4test.cpp** (new, rule 18): the LayerEngine without the plugin (see tests/README.md). modnewtest and
  offtest read the stages through `layers_`.
- **Results**, 1.78.5 against 1.78.4 (0c9f240): regress 201 x 2 and regressq 1217 runs bit-identical, scenregress 64
  runs (audio, parameters, chunks; looper and DUO included) and stateregress 1607 checks identical; the same with both
  DLLs built with `-mcpu=x86_64_v3`; r4test, r3test, r2test, snaptest, freezetest PASS; offtest A (Colour / Grain /
  Strings switched off cost nothing) and B PASS; modnewtest builds. The final DLL differs from the tested one only in
  its timestamp and the version number (the flushDenormal qualification compiles to the same code). bench pinned to CPU
  2, best of 5: reference / new 0.987-1.009. Builds native / arm32 / arm64 and Nebula FX: 0 errors, 0 warnings,
  validate PASS.

## 1.78.4 — Engine refactor R3: the effects engine

Version 8804; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R3 of the
engine refactor (`design/claude/plan-refactor-engines.md`): moves only, no arithmetic touched.
- **NebulaEffects.h** (new): `class EffectsEngine` (member `effects_`), the bus effects that were inline in
  `processBlock()` and `fxTick()`: `eq()` = Low Cut, Air (with their jump ramps and coefficient caches); `process()` =
  Step Gate / Duck, Pulse (Poly, the route ring), tape 1x / 2x (Quality High crossfade, Drive ramp), the mix ramps,
  Ensemble, Delay, Reverb (send ramp), Spectral Freeze, dry / wet, Mono Bass, DC blocker, Master, the Volume route,
  the limiter and the soft clip; `fxTick()` on the 128-sample grid; `prepare()`, `hardReset()`; `limit()` for DUO's
  shared output stage (`duoOut()`), `swellTrigger()` for the note-on. `processBlock()` now reads: voices / layers ->
  `effects_.eq()` -> Colour, looper, Grain, Strings -> `effects_.process()`; the inline stages stay between the two
  calls (R4). FADE OUT / Safety run through an output hook (a lambda Nebula passes, inlined), so the engine knows
  nothing of the live code; `Block::bare` replaces `bare_` inside the loop. The engine owns its own `Rhythm` for the
  step gate and copies the grid settings (Steps, Swing, Chance, Human, levels, seed) from Nebula's `rhy_` every block;
  `rhyFree_` advances in Nebula. Header includes only NebulaTypes.h and shared DSP headers; no virtual.
- **NebulaTypes.h**: `NebulaGrid` (kChunk / kFxTick / kRing, Nebula's constants now point there), `PolyRatios` (the
  Pulse / Strum Poly tables), `FxMod` (moved out of class Nebula), `FxControls` (the effects' controls of one block:
  every former `lowCut_` .. `ensVintage_`, `shimBlend_`, `shimMode_`, `specOn_`, `hiT_`, `mixLegacy_`, plus the master
  gain and Eco), written by readParams(), the mood macros, POWER, the Black Hole and the 1.55 / 1.68 routes as before
  (member `fxc_`). `ParamSnapshot` gains `buttons.collapse` and the **bus group** (`bus`: Mono Bass / Freq, Pulse and
  its Div / Shape / Width / Poly, Step Gate / Shape, Duck / Div / Shape, Rev Mode, the looper's Loop / LOOP REC / Level /
  Speed / Rev / Bars). The bus group is filled at the block start and again after the block's events
  (`Nebula::fillBus()`), the moment these parameters were read before (Pad Notes / CC Map can write them mid-block):
  decision recorded in the plan. Morph and Morph Target stay read directly in Nebula.cpp (they drive the morphed values
  the snapshot reads); CPU Guard's `guardBites()` stays for R8.
- **tests/r3test.cpp** (new, rule 18): the EffectsEngine without the plugin (see tests/README.md). snaptest: 83
  parameters outside the snapshot (18 fewer), the bus group checked; freezetest reads `effects_.reverb_`.
- **Results**, 1.78.4 against 1.78.3 (a23cee8): regress 201 x 2 and regressq 1217 runs bit-identical, scenregress 64
  runs (audio, parameters, chunks) and stateregress 1607 checks identical; the same with both DLLs built with
  `-mcpu=x86_64_v3`; r3test, snaptest and r2test PASS; freezetest PASS and the six harnesses that compile Nebula.cpp
  build. The final DLL differs from the tested one only in its timestamp and the version number. bench pinned to CPU
  2, best of 5: reference / new 0.995-1.006. Builds native / arm32 / arm64 and Nebula FX: 0 errors, 0 warnings,
  validate PASS.
- Found, not changed (NebulaFx.h, shared with Nebula FX): `ShimmerReverb::reset()` puts the line lengths and the
  pre-delay at the targets of its last `set()`, and the `set()` that follows glides them (2 % per block) to the new
  ones; a new reverb starts from its constructor's values. So a hard reset after other settings (a project load over
  another sound) glides the reverb's lengths for a moment instead of jumping, and a reset engine is not bit for bit a
  fresh one. The lines themselves are cleared (r3test).

## 1.78.3 — Engine refactor R2: state codec, factory programs, MUTATE

Version 8803; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R2 of the
engine refactor (`design/claude/plan-refactor-engines.md`): moves only, no arithmetic touched. NebulaSetup.h now holds
only the constructor.
- **NebulaPrograms.h** (new, data only): the 201 factory programs as tables (`nebprog::Factory::kPrograms`, in
  definition order, and `kOrder`, the MPC's list order), with the shared lists of the DST / SKY / NOR families and the
  Texture files by name. No logic.
- **NebulaProgramBank.h** (new): `class ProgramBank`, what `prog()` and `orderPrograms()` did: builds every program from
  the parameters' defaults and its table, then puts them in list order; accessors for the values before Quality and the
  stages after it (Colour, Grain, Strings, Texture, Water, late, tail) and the pre-1.48 number map (`legacy()`). The
  constructor builds it (`progs_`) and adds the programs from it; `kNumColour` .. `kNumWater` moved to NebulaParamIds.
- **NebulaMutator.h** (new): `class Mutator`, MUTATE (press, Mut Dir lean, locks), its history (MUT BACK / FWD, save /
  read / adopt of the v20 block), the press guard (enter / lock / leave), the press counter and the MUT BACK / FWD text
  latch. It reads and writes the parameters live through a port (`Nebula::MutPort`), not through the snapshot: a press
  runs on the pressing thread (or the audio thread at a quantized bar line) and rereads what it has just written
  (decision recorded in the plan). `Mutator::hash` replaces `Nebula::mutHash` (the voices' Random strum and the chord
  walk).
- **NebulaStateCodec.h** (new): the NEBX format notes and `kSchemaVersion` (moved out of class Nebula), `StateWriter`
  (saveExtraState() now writes through it, the same bytes), the read helpers (`get32`, `getF`, `readF64`, `packF64`),
  and the migrations: the 46 `stagedLegacy_` / `stagedPre…_` flags are one `stagedSchema_`, and the resets of older
  projects are two tables in schema order (`kResets`, each on its own; `kLateResets`, only the oldest applies) run by `resetOlder()`;
  `oldDest()` (destinations stored over shorter lists) and `loadDefaults()` (the 1.75 DUO parameters and the example
  of older projects) moved there too. In adoptEvoState() the mod / source adoption now runs before the resets (it
  touches no parameter; parameterChanged() never reads it).
- **tests/r2test.cpp** (new, rule 18): the three classes without the plugin. `resetOlder()` against a copy of the
  1.78.2 flag chain for every schema 0..56 (same parameters, same order), `loadDefaults()` / `oldDest()` against their
  1.78.2 code, StateWriter bytes, the Mutator on a fake parameter set (deterministic, Amt 0, locks, back / forward
  exact, 8 steps, save / read / adopt byte-identical, damaged blocks), 201 programs.
- **Results**, 1.78.3 against 1.78.2 (6aec2f2): regress 201 x 2 and regressq 1217 runs bit-identical, scenregress 64 runs (audio,
  parameters, chunks) and stateregress 1607 checks (older projects from 1.70.0 / 1.75.0 / 1.77.1) identical; the same with
  both DLLs built with `-mcpu=x86_64_v3`; r2test 38 checks and snaptest PASS; the six harnesses that compile Nebula.cpp in
  build. The final DLL differs from the tested one only in its timestamp and the version number. bench pinned to CPU 2,
  best of 5: reference / new 0.992-1.006. Builds native / arm32 / arm64 and Nebula FX: 0 errors, 0 warnings, validate PASS.

## 1.78.2 — Engine refactor R1: parameters and the snapshot

Version 8802; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R1 of the
engine refactor (`design/claude/plan-refactor-engines.md`): moves only, no arithmetic touched.
- **NebulaParams.h** (new): the parameter ids (`enum Params`, `kNumParams`, the layout constants `kLateFirst` ..
  `kStageEnd`, `isLive()` / `isGlobal()` / the tail helpers) moved out of class Nebula into `struct NebulaParamIds`,
  a public base of the class (so `Nebula::kCutoff` and every unqualified use still resolve); and every `addParam()`
  moved out of the constructor (NebulaSetup.h) into `defineParams()` (before the factory programs, which read the
  defaults) and `defineLateParams()` (after them: Morph Target, BED Sound, the favourites list the program names),
  in the same order. The mod destination list is `modDests()` (used by the mod slots and the macros); `pairInit()`
  moved to the constructor right after `defineLateParams()` (it never touched a parameter). Included twice by
  Nebula.cpp: the ids before the class, the definitions after it (`NEBULA_PARAM_DEFS`). Version tags dropped from the
  moved comments (rule 14); a comment-free token comparison of the moved code against the original shows only those
  structural changes.
- **NebulaTypes.h** (new, includes nothing): `ParamSnapshot`, the raw values (pv() / getInt() / getBool(), plain units)
  of the 343 parameters the per-block control code reads, in named groups (`snap.water.level`, `snap.mod.slotAmt[s]`,
  ...), plus the modulation example on trial (slot, LFO, its depth and rate without Morph).
- **fillSnapshot()** (NebulaParams.h) fills it at the start of readParams(), the moment readParams() read the host
  before; readParams(), applyMacros(), handleHoldControls() and handleEvoControls() (both run right after readParams(),
  before any MIDI event of the block) now read only the snapshot. Pure reads: same values, same order of the derived
  arithmetic, so the same bits.
- **Not moved yet** (they read at another moment than the start of the block, where the block's MIDI can already have
  written a parameter through Pad Notes / CC Map): processBlock() (Morph, COLLAPSE, the looper, Pulse / Step Gate /
  Duck / Mono Bass), CPU Guard's guardBites(), fxTick()'s Rev Mode, the Flyby pass, the CAPTURE hash, the note-on HOLD
  reads, and the live / DUO / example / MUTATE / state code, which read and write parameters at events. Each moves with
  its engine (R2-R7); the plan's R1 row lists them.
- **tests/snaptest.cpp** (new, rule 18): NebulaTypes.h compiles on its own, the fill is pure and deterministic, every
  parameter's snapshot footprint is disjoint from every other, the 101 parameters outside the snapshot are exactly the
  expected ones, every unwritten byte is padding, the example on trial reads get(), spot checks of named fields.
- **Results**, 1.78.2 against 1.78.1 (ddafc29): regress 201 x 2 and regressq 1217 runs bit-identical, scenregress 64
  runs and stateregress 1607 checks (older projects from 1.70.0 / 1.75.0 / 1.77.1) identical; the same with both DLLs
  built with `-mcpu=x86_64_v3`; snaptest PASS. bench pinned to CPU 2, best of 5: new / reference 0.990-1.007.
  Builds native / arm32 / arm64 and Nebula FX: 0 errors, 0 warnings, validate PASS.

## 1.78.1 — Engine refactor R0: the safety net

Version 8801; no change to the sound, the parameters, the programs or the project format (schema 55). Phase R0 of the
engine refactor (`design/claude/plan-refactor-engines.md`): tests only, `src/` untouched but for the version number.
- **regress** renders every program of the reference: 201 x blocks 128 / 37 (it stopped at the 148 of 1.47; the first
  148 are still found by their 1.47 names, the later ones were appended since 1.48 and go by number). regressq already
  covered every program (checked: its 1.47-name mapping plus 148-200 reaches all 201 once).
- **tests/scenario.h + scenregress**: a scripted performance of about 40 s per program (expression, HOLD, XY, scenes,
  JOURNEY, bar Quantize with MUTATE / MUT BACK / FWD, every layer and its mute, Morph, rhythm, Horizon + COLLAPSE,
  FADE OUT, Safety, Swell In, Seamless, Set List, 24 seeded random jumps, RELEASE), the looper (a take, played reversed,
  slower, grained) and DUO (the BED made while playing, EDIT to the BED and back, off). Two builds must agree on the
  audio, every parameter's value and the project chunk at 14 checkpoints. Deterministic: seeded block sizes (128 / 37 /
  random 1..512), CPU Guard never on, the worker-thread jobs waited for without rendering.
- **stateregress**: projects byte for byte between the reference and the new build: every program both ways, played
  projects (script, looper, DUO), and older versions' projects (1.70.0, 1.75.0, 1.77.1 here), each followed by the same
  render and the same chunk after it.
- **Found, not changed** (1.78.0 behaviour, kept bit for bit by the refactor): a project with DUO on, loaded and saved
  again, differs in 4 bytes near the end of the BED's own state (a float, about 0.73, saved as `ff ff ff ff`); stable
  from the second save on. stateregress checks that stability for DUO and exact equality everywhere else.
- **Reference**: 1.78.0 (255ee43) built in a temporary worktree, kept as `build/native/nebula_ref178.dll` and
  `nebula_ref178fma.dll` (`-mcpu=x86_64_v3`); each new harness passes the reference against a copy of itself.
- **Results**, 1.78.1 against 1.78.0: regress 201 x 2 and regressq 1217 runs bit-identical, scenregress 64 runs and
  stateregress 1607 checks (older projects from 1.70.0 / 1.75.0 / 1.77.1) identical; the same with both DLLs built with
  `-mcpu=x86_64_v3` (stateregress 1286 checks with 1.77.1). bench pinned to CPU 2, best of 5: new / reference 0.991-1.005.
  Builds native / arm32 / arm64 and Nebula FX: 0 errors, 0 warnings, validate PASS.

## 1.78.0 — NOR: night scenes

Version 8800; no new parameter, schema unchanged. Ten factory programs appended (191-200, 201 in all), after SKY in
`kProgOrder`; every older program is bit for bit 1.77.1 (regress, regressq; nortest compares the 191 by name).
- **NebulaSetup.h**: one shared `base` (the DST brass voice with Dly Mix 14, Rev Size 88, Redshift -12 st, Sparks 0)
  and parts appended in order (`nor()`, later pairs win). Macros: 1 Swell (Amp Atk, FEnv Atk D, Amp Rel), 2 Space
  (Rev Send, Width), 3 Power (POWER, Drive), 4 Fall (Horizon +60 %). Press Dest 1 POWER +60 %; Alley Sax also Press
  Dest 2 Pitch +12 % (Press Glide 40). The struck sounds (Glass Chimes, Far Bells, Night Keys): Amp Sus 0, Macro 1 also
  Env Sus +50 % (Far Bells +40 %: all four macros stay within +8 dB of the strike), no vibrato slot; the bass drones have no vibrato slot either.
- **prog() XY branch "NOR"**: X copies Macro 1's three routes (slots fs[3..1]), Y is Horizon +50 %, or Rev Send +50 % on
  the programs whose Horizon knob is above 0 (they fall by themselves).
- **The sinking pads** (Slow Descent, Last Ember): mod slots 2-4 Follow -> Horizon at -100 % over Horizon 80 %, Follow
  Gain 0, Follow Time 300 ms, Vel Bright 0 (the fall must not depend on velocity); slot 1 cleared so that an EX example
  has a free slot (extest). Their internal levels are lowered (oscillators / chord about 0.55-0.58 of the brass voice)
  and Master raised, so a held chord or one soft note keeps Follow above the Horizon; Release 17 s with Rel Curve 30 lets
  the horizon open a few seconds into the release (-11 st at the bottom). Macro 4 there: two routes (+100 / +60).
- **SOUNDS** (NebulaSounds.h): the ten rows appended at the end of their types (Pads, Drones, Brass, Arp & Pulse,
  Water & Texture), so every older button keeps its place; skins regenerated (the list cards grew narrower: new PNGs).
- **Tests**: nortest (new): order, family settings, levels, the sink (dry: chord and soft A3 hold within 0.15 st, the
  release falls >= 2 st within 14 s), the struck decays, the sax pressure (+15..40 ct), pulse swing, macros / XY, the
  191 older programs by name. loudtest `pre=<s>`: silence before the chord, so the Master's glide has settled before a
  struck attack. bhtest: NOR Sparks 0 %. graintest, stringtest: the three struck NOR sounds are skipped in the held-chord level
  match (their level is the ST max of the strike); ordertest: their all-macros rise is measured against the strike.
  xytest: the NOR rule (X Swell, Y Horizon / Rev Send). soundstest: Brass has two pages now (no type has one), and the
  1.72 project compares Fav 1-8 by program name (they are a program number over the program count). Program counts
  201 in ordertest, skyprogtest, uitest, extest. nortest measures the sinking pads' Macro 4 (a whole octave at the
  horizon) by the energy centroid.
- Not yet tried on the MPC Live III.

## 1.77.1 — A caption that follows Chords By

Version 8701; same parameters, schema and sound.
- **Skin**: `DUO["caps"]`: a column caption switched by Chords By (both texts share one plate, so they are equally long).
- **duobed.h**: in As Played the five chord controls off the screen (Progression, Chord Bars, BED Chord, Chord Glide, Pedal)
  keep their Q-Links; turning them does not change the sound.
- Manual: Q-Links of LIVE, MIXER is the sixth page, what Texture, Water and Colour offer to the mod matrix, LP24 Warm.

## 1.77.0 — DUO: two equal engines

Five live parameters appended (439 SET AS BED, 440 EDIT, 441 NEW CHORD, 442 Chords By, 443 DUO View; 444 in all), schema 55,
version 8700. DUO Chords writes through to Chords By, Sound For does nothing, both stay for old projects.
- **No parameter exchange.** The outer instance owns the second engine (`two_`); `view_` says which one is the SOLO and which
  one the host sees. `Nebula::create()` puts its own dispatcher / setParameter / getParameter in the AEffect and `shown()`
  picks the engine, so EDIT is one atomic bit and a display update. For 80 ms after it the host's values are dropped: they
  may be late turns meant for the other sound. `isGlobal()` values live in the outer instance and are mirrored.
- **SET AS BED swaps roles.** The engine that plays keeps playing and becomes the BED; the looper's worker makes the other
  one a copy of its sound, which becomes the SOLO. Keys and a program chosen meanwhile wait for it (`queue_`, `setProg_`).
- **One output stage** for the sum (`duoOut()`): FADE OUT, Safety, limiter, soft clip. 1.74-1.76 clipped the BED twice, so
  DUO on differs from them by about -55 dB.
- **State**: the framework's chunk of the SOLO, then "NDUO" with the BED's notes and its own chunk (older versions ignore
  it). `hostLoad()` sends a chunk without DUO to the engine on the screen while DUO plays.
- **As Played**: the BED is an ordinary engine that holds `chord_`, with its own Chord Prog and arp. The six role voices of
  1.74 play Left, Pads and Auto. The Follow class is gone.
- **Skin**: the mark and frame on every page (DUO View), cells shown by a step of Chords By, `skin_check` knows that two
  cells at different steps of one parameter never meet.
- **Tests**: duotest / duobed.h. SET AS BED against the same drone left alone: -135 dB; EDIT: no difference at all; 352
  values a side intact after 200 switches; projects of 1.71 and 1.73-1.76; host calls from a second thread; no allocation
  while playing. DUO off is bit for bit 1.76 (regress, regressq).
- Not yet tried on the MPC Live III.

## 1.76.0 — Modulation examples

Three live parameters appended (436 Example, 437 Example In, 438 KEEP; 439 in all), schema 54, version 8600.
- **NebulaExample.h** (new): the table of the eight examples and their life. `exGo()` runs on the audio thread between
  blocks: first free slot of 1-6, highest free LFO, the seven normalised values they held kept in `exBak_` (saved with the
  project), so OFF restores every bit. A program, scene or journey drops the example (`exDrop`), MUTATE and its history
  take it off first (`exOff`), KEEP leaves it in the sound. A tap during a Seamless or scene glide waits for its end.
- **Volume** (`Move::kVolume`, 56): a gain after Master and before the BED and the limiter, ramped over the FX tick. The
  destination lists grew from 56 to 57. Scenes and the MUTATE history of schemas 51-53 are mapped to the new list.
- **Skin**: the strip, the golden tag on the slot in use (`ex_tag.png`), the hint over each cell (`HINTS`). All texts are
  fixed and switched by IndexedEnabling. Still 32 pages; KEEP has no Q-Link.
- **Room**: 190 of the 191 factory programs can take an example; MOV Tidal Pulse uses all four LFOs.
- **Tests**: extest (new). With no example chosen the output is bit for bit 1.75 (regress, regressq).
  Whole suite, skin_check, ui_audit, validate PASS (not run in full: shimbench, stresstest, bench, as in 1.75).
- Not yet tried on the MPC Live III.

## 1.75.0 — DUO: Auto, Follow, pairs

Three live parameters appended (433 Progression, 434 Chord Bars, 435 DUO Pair; 436 in all), schema 53, version 8500.
- **NebulaDuoLead.h** (new): pure logic without engine or allocation, so it can be tested alone. `AutoWalk` gives the
  chord from the song position, or from its own clock when the host is stopped. `Follow` chooses a chord from the SOLO's
  held notes. Tables of the progressions and the pairs.
- **NebulaDuo.h**: `duoLead()` runs once per 128-sample tick, so the result does not depend on the block size.
  `pairGo()` loads a pair on the audio thread through the same paths as SOUNDS (Seamless, Quantize).
- **State**: DUO Chords grew from two choices to four. The framework reads the plain value when the normalised one
  disagrees, so a 1.74 project keeps Left Hand or Pads by itself. Schema 53 only gives the three new parameters their
  defaults.
- **Pages**: still 32. DUO Split and BED Octave moved to the two free cells of HARMONY's second column.
- **Tests**: duotest extended (Auto on locate, loop, tempo change and stop; Follow; every pair; a 1.74 project opened
  through the 1.74 DLL). DUO off, Left Hand and Pads are bit for bit 1.74.
  Whole suite, skin_check, ui_audit, validate PASS (not run: shimbench, stresstest, bench, loudtest, as in 1.74).
- **host_sim**: the state round-trip reports STORE, JOURNEY and FADE OUT, which always open Off by design (its test values
  change with the number of parameters; with 1.74 they left the last two Off).
- Not yet tried on the MPC Live III.

## 1.74.0 — DUO: two engines, chords under one finger

Twelve live parameters appended (421–432, 433 in all), schema 52 (six voicing bytes after the 1.69 block), version 8400.
- **Two engines** (NebulaDuo.h, new): the BED is a second `Nebula` object (`Nebula(bool isBed)`), so nothing is shared but
  read-only tables and the texture audio. It is built by the looper's worker thread when DUO is first turned on, or in
  prepare() / loadExtraState(). `bedSt_`: 0 off, 1 asked for, 2 ready (from then on the audio thread's alone), 3 no
  memory. No allocation, lock or parsing in process().
- **One grid**: while DUO runs, processMorph() cuts the block on the 128-sample grid, and `duoPiece()` runs both engines
  and mixes the BED after the SOLO's Master and before FADE OUT, Safety, the limiter and the soft clip. The output does
  not depend on the block size. With DUO off (and its 1.5 s fade over) none of this runs.
- **Chords**: `duoTakes()` claims the Left Hand keys or the eight pad notes; `duoChordPcs()` gives the pitch classes;
  `bedSet()` picks the voicing with the smallest total movement and the voices glide there. Chords reach the BED as
  internal events, never as notes, so a glide does not retrigger. The
  voicing is saved with the project as six bytes.
- **Key**: the SOLO's Root / Scale / Tuning feed the BED. `progGo()` and the host's program change keep them while DUO
  is on (`duoKeepKey()`). Redshift stays 0 in the BED.
- **Pages**: still 32. HORIZON and LOOPER are one, HOR LOOP (a tab name has at most 8 characters). Sparks and Loop
  Level / Loop Grain have new cells. Sound For has no Q-Link (`NO_QLINK`).
- **Tests**: new `tests/duotest.cpp`. regress and regressq bit-identical vs 1.73.0 with DUO off. Whole suite, skin_check,
  ui_audit, validate PASS (not run: shimbench, which needs two reverb headers; stresstest, bench and loudtest, which
  only measure). ui_audit knows Sound For has no Q-Link. coltest's Eco timing check failed once under load, then passed
  three times out of three.
- **host_sim**: its state round-trip now reports STORE, which always opens Off. By design; the rest passes.
- Desktop figures, one core, DUO off → on: COS Deep Space Drone 1.09 → 2.36 %, DST Colony Brass 1.31 → 2.89 %, MAC
  Storm Front 1.04 → 2.39 %. Ready in 20–28 ms, 6.1 MB without the content files.
- Not yet tried on the MPC Live III.

## 1.73.0 — SOUNDS page

Three parameters appended (418 Sound Type, 419 Sound Page, 420 Sound; 421 in all), schema 51 (unchanged), version 8300.
- **NebulaSounds.h** (new): the 191 factory programs by type, {type, program, name on the page}. Read by the engine
  (`soundInit()`, by program name) and by skin_build.py (`sound_lists()`, the button texts).
- **Engine** (NebulaLive.h): the three are live parameters (`isLive`: never in a program, scene, Morph, MUTATE or the
  sound hash). Type and page only browse. Sound (None, 1–36 in the type shown) asks the audio thread for a program
  change through `progGo()`, split out of `favGo()`: same Seamless glide, same Quantize wait; the last tap wins.
  `liveReset()` puts the page on the current program after a project load or a change from the MPC's list, so saved
  values of the three are never used and no schema step is needed. Sound's default is None because the old-project
  resets write defaults and None never changes the program.
- **Skin**: every button text is fixed. One group of buttons per (type, page), 19 in all, is shown by IndexedEnabling on
  Sound Type and Sound Page, so the page does not need the MPC to read a button text again. Only *Now playing* is a
  live value text. Four Q-Links in column 1, their rectangle is the whole page. Without the eight Fav lists TUI.json
  goes from 19.4 to 14.6 MB.
- **Set List, Fav 1–8**: on no page; parameters, projects and Pad Notes +8..+15 as before.
- **Tests**: new `tests/soundstest.cpp`; regress and regressq bit-identical vs 1.72.0. citytest, cosdtest and dsttest
  accept more than 418 parameters, undotest compares the first 418. `histApply()` never writes the three. Whole suite, skin_check, ui_audit, validate PASS (not run: shimbench,
  which needs two reverb headers).
- **host_sim**: its state round-trip reports Sound Type, which follows the program on load, as it reports JOURNEY and
  FADE OUT (always opened Off) on 1.72. By design; the rest passes.
- Not yet tried on the MPC Live III. The types were chosen from names and descriptions, not by ear.

## 1.72.0 / Nebula FX 1.12.0 — metal knobs, one theme file

Skin only: no new parameter, schema 51, version 8200 (FX 2200), engine untouched.
- **skin_theme.py** (new): every family colour, flat colour, text ink, light, halo and knob / fader material.
- **skin_knobs.py** (new): knobs and faders as height fields lit by a small studio, 4x supersampled; same sizes and
  65 frames as before. The metal is static, only notch, arc and halo change per frame. Dim strips have no halo.
- **skin_art.py**: planet, old fader and link drawings removed; `fresh_cache()` empties build/skin_art when a drawing
  source changes (no more deleting it by hand).
- **skin_build.py**: the linked mark is gone (`link_mark`, `shared_params`, the `linked` argument); the value boxes
  that made room for it end at the pad's right edge (x 274). A knob over names longer than 16 characters (Fav 1-8) uses a 19 pt value; knob definitions are no longer
  one per column. Pages, cells, Q-Links and touch areas unchanged.
- **Checks**: skin_check, ui_audit (both plugins), validate PASS (0 warnings); page backgrounds, pads and segments byte for byte
  as 1.71. host_sim: seed 7 PASS, seed 1234 fails only on JOURNEY / FADE OUT not restored (by design, 1.60); FX PASS.
  Not seen on the Live III yet.

## 1.71.0 — DST, the brass alone

No new parameter (still 418), schema 51 (unchanged), version 8100. Factory programs only.
- **DST** (NebulaSetup.h): the shared base loses WATER (Rain) and CITY. Macro 2 Water → *Reverb* (Rev Send +45 %,
  Width +30 %), Macro 4 City → *Echo* (Dly Feedback +60 %, Rev Send +20 %); Macro 1 Swell, Macro 3 Power and Press
  Dest 1 POWER unchanged. XY (prog()): the DST rule no longer needs WATER; Y = Rev Send +50 % (was Water Level), X's
  Amp Atk route takes Macro 1's amount (60 %; Polar Bells 100 %). Seven programs keep their voice (Colony Brass, Neon
  Tower, Pyramid Hall, Last Sunrise, Skyline, Deep Sector, Acid Sky; loudtest within 0.1 LU of 1.70, Masters kept).
  Five that only differed by their surroundings were rewritten and renamed in place (numbers 175–179): Rooftop Rain →
  Soft Horns, Frozen Rain → Frozen Glass (same voice), Night Flyby → Midnight Reed (square + breath, no chord tones,
  VLFO depth 6, delay 0.6 s), Neon Market → Ghost Voices (Formant Mix 75, Vowel 80 moving), Refinery Flame → Polar
  Bells (self cross-FM sines, Amp Attack 10 ms; Macro 1 Amp Atk / FEnv Atk +100 % and Cross FM −40 % in place of Amp
  Rel: the struck bell turns bowed). Final Flight's Macro 1 Amp Atk / FEnv Atk +100 % (ordertest: a 30 ms attack at
  +60 % changed too little over 2–6 s). Three appended to the family: Memory
  Strings, Final Flight, Cathedral Voices (180–182), so SKY moves to 183–190 (`kProgOrder`). Projects store their
  values, so a project saved on a DST program keeps its own sound.
- **Levels**: loudtest −19.73 … −19.88 LUFS (table in tests/loudness-1.51.md).
- **Known (since 1.65)**: the drive / ensemble share of POWER is read once per block in readParams() (powerCur_
  from the last modTick), so with Macro 3 / pressure on POWER the output depends very slightly on the block size
  (−76 dB on Midnight Reed with random blocks, −82 dB on Colony Brass, same in 1.70). dsttest's random-block limit
  is −75 dB; moving that share onto the control grid is left for the engine refactor.
- **Tests**: dsttest counts 15 DST programs and checks no CITY / WATER, macros Swell / Reverb / Power / Echo, XY Swell
  / Reverb (the attack window is 50 ms on programs with Amp Attack < 100 ms); skyprogtest: SKY at 183–190, programs
  every program of the 1.70 reference except DST bit for bit, found by name (176 programs); ordertest 191; uitest
  6 + 15 + 8 after CSM. regress (148 × 2) bit-identical vs 1.70; regressq compares by number, so it reports exactly the
  DST programs (168–182) and the SKY programs at their new numbers (183–187 vs 1.70's 180–187), nothing else. Whole
  suite, skin_check, ui_audit, validate PASS.

## 1.70.0 — SKY programs

No new parameter (still 418), schema 51 (unchanged), version 8000. Eight factory programs, nothing else in the
engine: the 1.64 extras (Endless, Satellite, the Tide mod source) had no program that used them.
- **Programs** (NebulaSetup.h, a `sky()` helper over one shared calm pad, like `dst()`): SKY Endless Rise, Endless
  Fall, Shepard Stairs (Endless 100 %, Rise / Fall, Glide / Scale; Osc1 Level 30, Osc2 12, Chord Level 20 so the
  layer leads), Satellite, Night Orbit (Satellite 95 %, Osc1 Level 55; Night Orbit + CONSTELL at 30 %), Tide Swell
  (Tide Bars 8, Mod1 Tide → Cutoff +45 %, Mod2 Tide → Rev Send +30 %), Long Tide (Tide Time 3 min, Tide → Cutoff +50 %,
  → Width +40 %), Ascension (Endless 85 %, Satellite 80 %, Tide Bars 16 → Cutoff +40 %). Appended after DST in
  `kProgOrder` (180–187); the family has no Init (ordertest exempts SKY like TOUR / DST). Macros: the standard set
  from prog() (Endless / Satellite are not mod destinations); XY: the generic pair (Cutoff, Rev Send).
- **Levels**: loudtest −19.75 … −19.84 LUFS (table in tests/loudness-1.51.md); Masters −1.1 … −8.0 dB (the Endless
  programs need more gain: a quiet pad under a −16 dB layer).
- **Skin**: only the Morph Target list grows (188 rows, `listrow_84x32`); still 32 pages. Previews
  `design/preview-1.70/`. Italian cheat sheet: the SKY family and its eight programs.
- **Tests**: new **`tests/skyprogtest.cpp`** (list and order; each program runs its feature and no other; the
  feature is heard: the render minus the same render with it off ≥ −12 dB, Tide ≥ −20 dB; finite, peak, levels within
  3 dB of the family median, tail −40 dB in 30 s; the Tide Swell's 2–8 kHz share moves ≥ 3 dB over 16 s; with the
  1.69 DLL, programs 0–179 bit for bit; `wav <folder>`). ordertest counts 188. regress (148 × 2) bit-identical vs
  1.69.0.

## 1.69.0 — Cosmos in the mod

No new parameter (still 418), schema 51, version 7900. The Cosmos becomes a modulation destination (deferred in 1.62 /
1.63 because it touches every Dest list), following the 1.68 pattern.
- **Destinations**: `Move::Dest` gets `kCosLvlD, kWhisD, kChorusD, kPulsarD, kHissD, kStaticD, kCosToneD` (49–55) after
  Distance; `kDest168 = kFirst169Dest = kCosLvlD`. Choice names *Cos Lvl*, *Whistler*, *Mag Chor*, *Pulsar*,
  *Cos Hiss*, *Static*, *Cos Tone* (≤ 8 characters). One list of 56 for Mod1–8, Mac1–4 A/B/C, Press / Wheel 1–2.
  Projects store plain values (unchanged); LIVE scenes and MUTATE history entries (normalised) saved at schema 50 are
  read through the 49-choice list, older ones through the 41 / 42 lists as in 1.68 (`oldDest`, NebulaState.h).
  Kept short on purpose: Cosmos Key, Width, Whistle Fall, Chorus Rise, Pulsar Rate / Tone and Euc Pulsar are not
  destinations.
- **`apply169()`** (NebulaControls.h): bases captured in readParams after the Cosmos block (`Base169`: Cosmos Level
  already × Mute Cosmos, Whistlers, Mag Chorus, Pulsar, Cosmic Hiss, Radio Static, Cosmos Tone), applied per block and
  after every control tick through `applyExtMod()` only while a route uses one (`ext169_`; the 1.68 test now excludes
  49+ so `apply168()` stays off for Cosmos-only routes). Each: base + 0.6 m, clamped 0–1; m == 0 returns the base
  itself, so an XY / macro route at rest is bit-exact. Cos Lvl × the Mute Cosmos gain, like City Lvl. Smoothness: the
  route slew (~10 ms) then the stage's own 20 ms glides of level / pulsar / hiss / static / tone; Whistler and Mag Chor
  are spawn rates. A route never sets `onT`: with COSMOS off `cosTick()` / `render()` are still skipped (no cost). A
  Pulsar route with the Pulsar knob at 0 turns on the Euc Pulsar pattern as the knob would (`eucPulsar_`,
  `rhyTickOn_`). Seven more `modCur_` slews per 32 samples (no measurable cost).
- **Macro value texts**: *Cosmos*, *Whistle*, *Chirps*, *Pulsar*, *Hiss*, *Static*, *Glow* (negative Cos Tone *Dim*).
- **XY (prog())**: CSM and TOUR Cosmos Radio used to keep X = Cutoff. Decision: the routes sit in free mod slots and add
  exactly 0 at rest, so the factory programs could change without breaking bit-identity (regressq covers all 180
  programs and stays bit-identical; cosdtest renders the seven against 1.68). CSM: X = more events, Mag Chor +50 %
  where the chirps lead (strongest Cosmos layer ≥ 50 %: Dawn Chorus), else Whistler +50 % (Whistler Night, Pulsar
  Clock, CSM Init); Cos Tone +60 % where hiss or static lead (Deep Field, Shortwave Ghosts: on noise the tone is what
  the ear follows; the levels sit near the top already). TOUR's own-stage rule: COSMOS on → Cos Tone +60 % (TOUR
  Cosmos Radio). Y unchanged (Rev Send). A Cos Lvl / Pulsar / Hiss X was tried first: +3 dB at most from 70 %, too
  little to play (cosdtest's "XY X changes the sound" check failed at −37 … −43 dB). Projects saved earlier keep their
  own routes (X *Bright*).
- **Skin**: the destination list card is now 6 × 10 (`listcard_1262x601`, rows `listrow_197x50`); still 32 pages.
  Previews `design/preview-1.69/` (MACROS / MOD 1-4 / MOD 5-8 / EXPRESS / LIVE, `_cosmos` with Cosmos routes).
  Italian cheat sheet: the new destinations and the CSM XY.
- **Manual**: new *Cosmos destinations* section; destination counts 56; XY pad, Express, Macros and Not implemented
  yet updated. The Reference *CPU* section's measurements moved to the end of this file (*CPU measurements (from the
  manual)*); the manual keeps a short player note. The Parameters table (a reference appendix) keeps its ids and gets
  the missing 385–396 rows (Init Layer, 1.64 extras).
- **Tests**: new **`tests/cosdtest.cpp`** (layout, at rest bit for bit, each destination, smoothing of a macro jump,
  XY texts, block sizes, scene remap from 1.68, scalar build, `cpu`). Harnesses counting 49 choices now count 56:
  gaptest, macrotest, srctest, srccaptest, xytest (CSM / TOUR Cosmos Radio X = Whistler / Mag Chor / Cos Tone),
  ordertest, bintest, reartest, bhtest, tgttest, brasstest, dsttest. regress (148 × 2) and regressq (1091 runs, all
  180 programs) bit-identical vs 1.68.0, the `-DNEBULA_SCALAR` builds too; Nebula FX untouched (no file of it or of
  NebulaFx.h changed). cosdtest PASS (with the 1.68 DLL, the scalar build and `cpu`); uitest, brasstest, citytest,
  cosmostest, efxtest, skytest, ordertest, xytest, livetest, muttest, macrotest, progtest, locktest, undotest,
  watertest, graintest, gaptest, srctest, srccaptest, bintest, reartest, bhtest, tgttest, dsttest, perftest PASS;
  skin_check, ui_audit, validate PASS (0 warnings). host_sim seed 7 PASS; seed 1234 only JOURNEY / FADE OUT not
  restored, identical on the 1.68 DLL (the 1.60 live-latch design).
- **CPU** (desktop, pinned, 3-note chord, 10 s): Start Here 1.6 % RT; an LFO → Cos Lvl route with COSMOS off ×1.003
  (vector and scalar); CSM Pulsar Clock 1.9 % RT, with every Cosmos destination modulated ×1.022 (vector) / ×1.032
  (scalar). bench 1.69 vs 1.68 interleaved (Init, CSM Init, CSM Pulsar Clock, worst case × 3 Quality modes): ×1.00
  (0.999–1.010). Not measured on the device.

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

Eleven parameters appended after Init Layer (386–396), schema 46, version 7400. (phase 3b).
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
older project simply has it at its default), version 7300 (phase 3a).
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

16 parameters appended after Step 16, schema 45, version 7200 (phase 2).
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
  0.27 -> 0.2 (level-matched). Chosen by ear among six level-matched renders (spark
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
- **Softer spark voice** (they sounded like "a strike on crystal"; chosen by ear from rendered WAVs in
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
  in Init / keeps Attack and Release.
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
Phase 2 (water_demo_v5/v6/v7.py, A/B by ear): physical synthetic drops (v5) rang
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

## CPU measurements (from the manual)

Moved here from docs/MANUAL.md (Reference > CPU) in 1.69.0: the desktop measurements of each version, as they
were written then (newest first where they were added at the top). The manual keeps a short, player-facing
CPU note.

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
| Worst case (above) | 5.12 → 2.80 % (42–70 %) | 3.21 → 2.07 % (31–52 %) | 5.42 → 3.00 % (45–75 %) |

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
15–25× per core), the worst case (8 voices × unison 7, chords, Lush, Constellation …) with the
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

1.47.0: UI & navigation (phase 1 of the 1.47+ plan). 27 pages → 23,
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
