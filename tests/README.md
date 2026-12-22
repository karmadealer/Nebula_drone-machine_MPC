# Nebula test harnesses (desktop, no MPC needed)

Compiled with the SDK's zig, run against `build/native/nebula.dll` (Windows).

```
Z=.sdk-tools/zigenv/Lib/site-packages/ziglang/zig.exe
$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/regress.cpp -o <tmp>/regress.exe
$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/exprtest.cpp -o <tmp>/exprtest.exe
$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/lushtest.cpp -o <tmp>/lushtest.exe
$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/qualtest.cpp -o <tmp>/qualtest.exe
$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/coltest.cpp -o <tmp>/coltest.exe
$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/muttest.cpp -o <tmp>/muttest.exe
```

- **regress.exe `<reference.dll>` `<new.dll>`**: renders all 25 factory programs (3-note chord,
  2 s on + 2 s release, blocks 128 and 37) with both builds and requires bit-identical output.
  Reference = the previous commit built in a temporary worktree:
  `git worktree add -f <tmp>/ref <commit>`, copy `.sdk-tools` into it,
  `python tools/build.py plugins/Nebula` there, copy its `nebula.dll` to `<tmp>/nebula_ref.dll`
  (different file name!), then `git worktree remove --force <tmp>/ref`.
  If a phase intentionally changes the default sound of factory programs, run it with the new
  feature switched to its "legacy" setting, or adapt the harness to force that setting.
- **exprtest.exe `<new.dll>`**: 1.7 Express checks (pressure / wheel change the sound, depth 0 is
  bit-neutral, no stuck pressure, no clipping at max routes, schema-7 projects load neutral).
  Parameter indices 129–138 are hard-coded (Express params).
- **lushtest.exe `<new.dll>`**: 1.8 Rev Mode checks (Classic ignores Shim Intvl, Lush changes the
  sound at a similar level, 60 s at max Size/Shimmer/Bloom/Feedback finite and unclipped for every
  interval, Freeze on/off and Classic <-> Lush switches without click, Freeze holds the Lush tail,
  schema-8 projects load Classic, Lush CPU <= 1.3x Classic on the heaviest program) and a direct
  measurement of the two shimmer shifters (440 Hz sine, +12 st: comb crest of grain sidebands).
  Finds parameters by name; takes ~15 s.

- **qualtest.exe `<new.dll>`**: 1.9 Quality checks (appended at 141, default Normal, Normal
  bit-identical to default, Eco / High change the sound at a similar level, Eco worst case
  >= 30 % cheaper, High <= 1.25x, High at Drive 100 finite and unclipped on every program, Quality
  switches without click, program change keeps Quality, schema-9 projects load Normal), the CPU
  profile table of the README, and a direct measurement of the tape stage (5 kHz saw, Drive 100:
  alias power of the 1x stage vs TapeHi; TapeHi at Drive 0 = 31-sample delay). Build like
  lushtest (`-Iplugins/Nebula/src`); takes ~1 min.

- **coltest.exe `<new.dll>`**: 1.10 Colour checks (params appended at 142-148, both mixes 0 =
  bit-neutral whatever the other Colour settings, formant / resonator change the sound at a
  similar level, vowel sweep moves the F1 / F2 band energies and Fmt Shift +12 moves them an
  octave, resonator peaks within 2 ct of the expected pitch classes in Equal / Just / Cosmic and
  with the loop low-pass, 60 s at all levels max finite / unclipped / no runaway, on / off without
  click, COL programs 25-27, program change applies the program's Colour and keeps Quality,
  schema-10 projects load Colour off, block size 128 vs 37 bit-identical, CPU on / off / Eco).
  Build like lushtest (`-Iplugins/Nebula/src`); takes ~10 s.
- regress.exe still compares the first 25 programs (the 1.10 COL programs are 25-27).
  coltest now accepts >= 149 params, >= 28 programs, schema >= 11. Its "Colour cheaper in Eco"
  CPU check compares two ~0.1 % timings and can fail on a busy machine: re-run it.
- **muttest.exe `<new.dll>`**: 1.11 MUTATE checks (params appended at 149-151, Mutate Amt / Harm
  alone bit-neutral, Amt 0 changes nothing, Amt = distance, kept parameters, Harm on changes
  Root / Scale, 100 presses at Amt 100 with Harm off and on: finite, unclipped, peak within
  +-6 dB of Init (settled 4 s window peaks vs Init's own 4 s window peak range over 2 min), no
  click at a press, silence 45 s after note-off; same presses after a project reload = same
  parameters; loading a project with MUTATE on / a program change is not a press; schema 12;
  schema-11 projects load Mutate Amt / Harm at default and the counter from 0), and the sound
  bank (40 programs, names <= 24 chars in a family, programs 28-39: 30 s finite / unclipped,
  RMS within +-2 dB of Init: prints the loudness / CPU table). Takes ~15 s.

- **regressq.exe `<reference.dll>` `<new.dll>`** (1.12.2): bit-exact check for changes that must
  not alter the sound in any Quality mode: every program (40) x Eco / Normal / High (set after
  the program) x blocks 128 / 37, the README worst case x 3 modes x blocks 128 / 37 / 512, and
  Quality switched while playing (Normal -> High -> Eco -> Normal on program 21). 251 runs,
  like-for-like (same block size on both sides), ~40 s. Build like regress (`-Iframework`).
  For the ARM64 build (which fuses a * b + c into one FMA instruction, the x86 baseline does not)
  also build both DLLs with `-mcpu=x86_64_v3` (FMA) and compare those: a change that reorders
  arithmetic shows up there even when the plain x86 builds agree.
- **bench.exe `<nebula.dll>` `[reps]` `[other.dll]`** (1.12.2): CPU of Init, programs 21 / 25 /
  39 and the worst case in each Quality mode (8 s at block 128, best of reps, default 5); with
  a second DLL it times both interleaved and prints the ratio. Build like regress.
  1.20.1: `BENCH_PROGS=all` times every factory program + the worst case (or a list such as
  `BENCH_PROGS=-1,0,25`, -1 = worst case); `BENCH_CPU=<n>` pins the run to logical CPU n. Pin it on
  hybrid desktop CPUs (performance + efficiency cores): unpinned, a run that moves between core
  types jumps by 30 % or more. On the i7-1355U used here CPU 2 is a performance core, CPU 6 an
  efficiency core (narrower, closer to the in-order Cortex-A55; Phase 29 reports both).
  `fxbench` (Nebula FX) takes `BENCH_CPU` too.
- qualtest 1.12.2: the "Eco worst case cheaper than Normal" threshold is 20 % (was 30 %): 1.12.2
  made Normal (unison 7) cheaper by more than Eco (unison 3); Eco is cheaper in absolute terms.

- **synctest.exe** (1.13, no argument): tempo sync of LFO1-4 and Orbit. Compiles Nebula.cpp
  in (private members opened with `#define private public`) and drives it through the VST2 ABI
  with a host that reports tempo / song position / playing. Checks: params at 154-163 with Sync
  Off defaults and value texts; at 90 / 120 / 174 BPM and 1/16, 1/8T, 1/4, 4/1 the LFO period =
  the division within 1 sample over 60 s, playing (phase = song position) and stopped (free at
  the tempo); blocks 128 / 37 / 512 same phase (< 1e-9 cycles) and output (< 1e-4; not bit for
  bit: the song position is sampled per block); tempo changes 120->128, 90->174, 174->90 while
  playing: continuous, no glide, no click; transport start / locate glide, stop keeps running,
  no host transport = 120 BPM; Orbit Sync stopped (segment = Orbit Div bars) and with Orbit
  (K = Len / Div); Div ignored by the sound hash while Sync is off; program change = Sync Off;
  project reload keeps Sync; schema-12 projects load Sync Off. ~10 s.
  `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/synctest.cpp -o <tmp>/synctest.exe`
- muttest 1.13: "saved with schema >= 12" (was == 12).

- **morphtest.exe `<nebula.dll | nebula-fx.dll>` `[<previous version's dll>]`** (Phase 20, both
  plugins; the mode comes from the DLL, parameters by name). Program Morph checks: (1) Morph
  Target / Morph are the last two parameters, the target choices are the program names, Morph
  default 0, a program change keeps both; (2) Morph 0 with any target = bit-identical; (3) Morph
  100 % = the target program with A's discrete settings (routed depths whose route differs set
  to 0): Nebula 9 pairs, FX 7 pairs, Eco / Normal / High, max diff <= 1e-5 (measured: all
  bit-identical); (4) Morph jumps every 0.4-3 s (incl. 0 / 100 %) + Morph Target
  changes, random blocks 32..512, 40 s x 4 cases: block-boundary click outliers (soaktest's
  detector) <= 10 + 3 x expected per case, <= 1.5 x expected + 5 overall; (5) constant Morph 60 %:
  blocks 128 / 37 / 512 bit-identical; a Morph sweep sent at multiples of 512 samples with blocks
  128 / 64 / 512: FX bit-identical, Nebula RMS envelope (50 ms) within 1 dB or 1.5 x a "manual
  morph" of the same knobs (its Mood macros smooth per block); (6) project round trip: chunk ->
  two fresh instances (loaded before resume, like the MPC) render identically and differ from the
  same project at Morph 0, the chunk round-trips; with the previous version's DLL its project
  loads Morph 0 into an instance that had Morph 50 and sounds as with that version; (7) the
  engine's CPU: Morph 50 % vs the same mid-point settings by hand <= 1.10x. ~2 min Nebula, ~1 min FX.
  `$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/morphtest.cpp -o <tmp>/morphtest.exe`

Keep harnesses here; never put build outputs in this folder.

- **freezetest.exe** (Phase 14, Nebula 1.13.0, no argument, built like synctest: Nebula.cpp compiled in):
  does a frozen tail fade at high Tape Drive? 10 cases x Normal / High x Drive 0 / 100 (Rev Mix
  100, Freeze 25 s): fade over 15 s, tape share (Drive 100 - Drive 0), DC share of the reverb loop.
  RESULT FAIL if the tape share exceeds 1 dB in any case. ~10 s.
  Phase 19: ABY Sunken Choir's Drive-0 "fade" (-1.7 dB) is a slow beat of the lossless frozen
  loop (output swings 0..-3 dB over ~45 s while the loop energy stays flat) plus the loop safety
  limiter on its hot loop in the first seconds; the 15 s window lands on a trough. Not a bug.

- **soaktest.exe `<nebula.dll | nebula-fx.dll>` `[quick|full]` `[sr=<Hz>]` `[prog=<n>]` `[q=<0..2>]` `[verbose]`**
  (Phase 18, both plugins: the mode comes from the DLL). Endurance test in simulated time, random
  blocks 32..512. Per case: 60 s base program (Nebula: drone C2+G2 held + a note every 2-6 s;
  FX: drum loop), then chaos (tempo 60-180 BPM, transport start / stop / locate, program changes,
  toggles of every switch incl. Freeze / HOLD / CAPTURE / RECALL / RE-EVOLVE / MUTATE / FLYBY,
  choice switches except Quality, slow ramps of every float parameter over its whole range;
  Nebula: pressure + CC1; FX input drum loop / noise / sine / silence), the last 2 min with the
  base restored, then a silent tail (notes off / no input). Checks: finite, peak <= +6 dBFS,
  |DC| per 10 s window <= 0.01, block-boundary click rate (2nd-difference outliers vs the rest of
  the signal; detector self-test at start), loudness last 50 s vs 20-60 s within -12..+6 dB and
  above -60 dBFS, CPU per 10 s window flat (no 2 windows > 3x the median, tail <= 3x: denormals;
  the framework sets FTZ / DAZ in process()), and a state check at T/2 (chunk saved, loaded into
  two fresh instances: round-trips byte for byte, 20 s bit-identical, same chunk after; the
  running instance loads it too, which keeps its tails by design).
  `quick` (default, routine use): 3 cases, 5 min + 1 min tail, ~25 s Nebula / ~15 s FX.
  `full` (phase acceptance): 5 programs (Nebula 0, 21, 25, 31, 39; FX 0, 6, 9, 15, 20) x Eco /
  Normal / High x 44100 / 48000 / 96000 Hz, 10 min + 2 min tail = 45 cases per plugin; split over
  processes with `sr=` (one per rate: ~6 min Nebula, ~3 min FX on 12 cores, run in parallel).
  `$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/soaktest.cpp -o <tmp>/soaktest.exe`
  Click criterion: per case at most 10 + 3 x the expected share (gross steps), and over all the
  cases of one run at most 1.5 x expected (outliers cluster in resonant / modulated passages, so
  small per-case counts are not Poisson). `verbose` prints every 10 s window, every parameter
  ramp and the time of each block-boundary outlier.
  Findings: 1.13.1 (a save right after a load returned the pre-load extra state) and 1.13.2 (a
  Dly Mix / Ensemble / Rev Mix jump stepped the mix at the block boundary; found by ramping one
  float parameter at a time from its program value in random blocks and counting the
  boundary outliers, Dly Mix 3.5 vs 0.5 expected -> 1 vs 0.4 after the fix).

- **graintest.exe `<nebula.dll>` `[levels]`** (Phase 21, Nebula 1.15): the Grain stage and the GRN
  programs. Checks: Grain params at 166-173 after Morph (174 params), defaults and value texts;
  Grain Mix 0 bit-neutral whatever the other Grain settings; Grain Mix 100 / 50 within 3 dB of the
  dry level; 60 s at the extremes (every Pitch, Reverse, Size / Dens min / max, Eco / High) finite,
  peak < 0.999, RMS -30..+6 dB vs Grain off; same render twice and blocks 128 / 37 / 512 / random
  bit-identical; Mix / Freeze jumps at random block starts without click outliers; Grain Freeze
  keeps the cloud playing 21-26 s after note-off (and without it: silence); project round trip,
  schema-14 projects load Grain off; program change applies / removes Grain and keeps Quality;
  Program Morph (Morph 100 % = the target program when only Grain Mix / Spray / Size differ, Grain
  Pitch stays A, Morph 50 % moves the sound); CPU (heaviest factory program in Normal, worst-case
  Grain on <= 1.25x, Eco adds less than Normal; table for Eco / Normal / High) and the GRN level
  table (30 s, RMS within +-1.5 dB of Init). `levels` = the level table only. Takes ~30 s. Its
  CPU checks compare timings: run it on an idle machine (not beside a soak).
  `$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/graintest.cpp -o <tmp>/graintest.exe`
- 1.15: soaktest adds a Grain program (43 GRN Glitter Rain) when the DLL has it: full = 54 cases
  for Nebula (6 programs), quick = 4 (+ Grain Normal 44.1 kHz); the chaos ramps / toggles the
  Grain params like every other. morphtest: Morph Target / Morph must be at 164 / 165 in Nebula
  (the Grain params follow); muttest accepts >= 40 programs.
- 1.4 FX (Phase 22): soaktest adds program 21 DRUMS Grain Scatter as the FX Grain case when the DLL
  has it (full = 54 cases for FX too, quick = 4). morphtest: FX Morph Target / Morph must be at
  38 / 39 (the Grain params 40-47 follow). The FX Grain harness is
  `plugins/Nebula/NebulaFX/tests/fxgraintest.cpp` (see plugins/Nebula/NebulaFX/README.md, Build and test).

- **spectest.exe `<nebula.dll | nebula-fx.dll>` `[<previous version's dll>]`** (Phase 23, Nebula
  1.16 / FX 1.5, both plugins; parameters by name): Spectral Freeze. (1) Freeze Mode is the last
  parameter (Nebula 174, FX 48), Classic / Spectral, default Classic, a program change keeps it;
  (2) Spectral with Freeze off = Classic, bit for bit; (3) 60 s frozen (Rev Mix / Dry/Wet 100,
  Evo Freeze on in both modes; Nebula chord, FX drum loop + pad until 8 s, Freeze at 6 s): 3 s
  RMS windows within +-0.5 dB of their mean (1 s windows printed), power-envelope spectrum
  0.05-40 Hz without a line more than 16 dB above the median of its +-1.5 Hz neighbourhood
  (Classic printed), level within +-3 dB of the live tail before Freeze; programs (Nebula 0 / 21
  / 25 / 31, FX 0 / 6 / 16 / 20) x Normal, Init Eco / High / 48 / 96 kHz; (4) clicks (peak |2nd
  difference| in 2 ms / its RMS over 100 ms <= 8) at Freeze on / off, on again in the spectral
  tail, quick off / on, Mode and Quality switches while frozen; the release decays to silence;
  the new capture after a re-engage holds within +-0.5 dB (3 s); (5) blocks 128 / 37 / 512
  bit-identical; (6) CPU per 128-sample block (min of 5 runs per block) <= 2x the average while
  the FFT runs, heaviest program Spectral frozen <= 1.20x Freeze off in Normal (Eco / High
  printed); (7) project round trip keeps Spectral, older projects load Classic. ~1.5 min.
  `hold` as the last argument stops after section 3.
  `$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/spectest.cpp -o <tmp>/spectest.exe`
- 1.16 / FX 1.5: soaktest adds Spectral Freeze cases ("S" after the program number: Freeze Mode
  Spectral in the base, Freeze toggled every 6-20 s during the chaos): full = program 21 (FX 6) x
  Eco / Normal / High x 3 rates more (63 cases per plugin), quick = + Init Normal 44.1k (5).
  graintest / fxgraintest accept >= 174 / >= 48 params (Freeze Mode follows the Grain params).

- **stringtest.exe `<nebula.dll>` `[levels|stage]`** (Phase 25, Nebula 1.18): the sympathetic strings.
  (A) the stage itself (`NebulaStrings.h` compiled in, no DLL needed for `stage`): bank layout =
  scale notes from the root in octave 3 over Str Range + the root on top (most consonant first
  when the scale has more notes than strings), every string alone (`solo` test hook) rings within
  2 ct of its note (peak of the tail's DTFT; Equal / Just / Cosmic, 8 keys, 44.1 / 48 / 96 kHz),
  stiffness printed (partials vs exact multiples), T60 at the string's pitch within +-20 % of Str
  Decay (2 / 8 / 20 s, low / mid / high strings), 60 s full-scale noise + square at the extremes
  finite and bounded; (B) the DLL (parameters by name): Str params at 175-180 after Freeze Mode,
  defaults / value texts, SYM programs 44-46 and Morph Target lists them; Str Mix 0 bit-neutral
  whatever the other Str settings; Mix 100 / 50 within 3 dB of dry; 60 s extremes finite and
  < 0.999; same render twice and blocks 128 / 37 / 512 / random bit-identical; Mix / Scale /
  Range jumps without click outliers; project round trip, schema-16 projects load Strings off;
  program change applies / removes Strings and keeps Quality; Program Morph (continuous Str params
  morph, Str Range stays A); the difference from the Colour Reso on the same drone (ring-out,
  L/R correlation, energy on unplayed notes in the tail, log-spectral distance); CPU (heaviest
  program, worst-case strings <= +20 % in Normal, Eco cheaper; table) and the SYM level table
  (30 s, RMS within +-1.5 dB of Init). `levels` = the level table only. ~30 s; run its CPU part on
  an idle machine.
  `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/stringtest.cpp -o <tmp>/stringtest.exe`
- 1.18: soaktest adds Strings cases (program 45 SYM Glass Harp, 3 octaves of strings) when the DLL
  has them: full + 45 x Eco / Normal / High x 3 rates (72 cases for Nebula), quick + 45 Normal
  44.1k (6). graintest's GRN level table now also lists programs 44-46 (they are level-matched too).
- **modnewtest.exe `<nebula.dll>` `[<1.18 nebula.dll>]` `[levels]`** (Phase 26, Nebula 1.19): the Grain /
  Strings mod-matrix / Express destinations (appended at 11-17 of every Dest list). Compiles
  Nebula.cpp in (private members opened) to read what the stages latch. Checks: 18 choices in
  every Dest list, old texts unchanged, 7 new texts; each new destination moves its own target
  over its range (LFO 1 Hz +-100 %) and nothing else; depth 0 / Src Off routes bit-identical to no
  route; a route to Grn Mix / Str Mix opens a stage at Mix 0; Express pressure / wheel reach them
  and return; clicks (square LFO 2 Hz, random blocks; Shimmer and Grn Mix 40 % printed as a
  reference); blocks 128 / 37 / 512 / random bit-identical (7 routes, programs 47-49); state;
  with the 1.18 DLL: a real 1.18 project keeps its destinations, sound (bit for bit) and CAPTURE
  "Exact"; Morph Target 50 choices; EXP Cloud Breath reacts to pressure / wheel; programs 47-49
  levels vs Init (+-1.5 dB, table; `levels` = only this).
  `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/modnewtest.cpp -o <tmp>/modnewtest.exe`
- 1.19: the Dest lists grew (11 -> 18 choices), so a normalised value k / 10 no longer selects
  index k. regressq, bench, qualtest and exprtest now set destinations with `choiceNorm()`, which
  finds the list length from the value texts: the same harness drives 1.18 and 1.19 DLLs alike.
- Nebula FX 1.6: **fxevotest.exe** (no argument; compiles NebulaFX.cpp in) checks the Evo Grain
  switch (param 49): Off = knob values, On = Grain Mix / Spray follow the documented formula on
  every tick, Depth 0 still, Mix 0 stays off, programs 25-27 On / others Off, blocks bit-identical,
  no clicks at block starts, state + schema-5 chunks load Off.
  `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src -Iplugins/Nebula/NebulaFX/src plugins/Nebula/NebulaFX/tests/fxevotest.cpp -o <tmp>/fxevotest.exe`
  fxgraintest / spectest accept >= 25 FX programs / >= 49 FX params.
- 1.20: **texturetest.exe `<nebula.dll>` `[<1.19 reference dll>]` `[levels|cpu]`** (run from the
  repository root; compiles NebulaTexture.h in). Writes fixture folders to %TEMP% (a 220 Hz sine
  "1 Sine_A2", a 48 kHz stereo noise, a corrupt / too short / silent file, a 30 s file, a C2 sine
  without a note in its name, `._` and .txt junk; a second folder with a file added in front and the
  noise removed; an empty plugin folder) and loads one copy of the DLL per folder
  (MPC_PLUGIN_FOLDER is read once per library). (A) bank: note names / labels / sorting, bad files
  -> built-in texture, 20 s cap, unit-RMS level, resampling keeps 220 Hz (22.05-96 kHz), loop wrap
  click-free (factory, sine, built-in), memory and load time. (B) plugin: params 181-188 and their
  texts, Tex Mix 0 bit-neutral (and = the reference DLL), level of every texture at Mix 100 / 50,
  pitch within 2 ct (Key / Key -12 / Key +12 / Fixed, default root C2: periods measured where one
  head sounds alone, Grain 2000 ms), blocks 128 / 37 / 512 / random bit-identical (Eco / Normal /
  High), no click outliers at loop wraps / grain restarts / Texture / Tex Pos / Tex Grain / Tex Mix
  jumps, bad files and no folder play the built-in texture, state round trip, missing file ->
  "Missing" + built-in + name kept, moved slot found by name, schema-17 chunk and a real 1.19
  project (reference DLL) load Texture off and sound bit-identical, programs 50-52 / Quality kept /
  Morph (Texture stays A), CPU (worst case + texture on 8 voices <= x1.20 in Normal, off / on
  interleaved best of 5: run it on an idle machine) and the TEX level table (+-1.5 dB vs Init).
  `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/texturetest.cpp -o <tmp>/texturetest.exe`
- 1.20: soaktest adds Texture cases (program 50 TEX Choir Veil) when the DLL has them: full = 81
  cases, quick = 7. The DLL must find Content/Textures (build/native/nebula.dll does: plugin.json is
  two folders up); otherwise the case plays the built-in texture.
- 1.21 / FX 1.8: **skin touch check** (Python, no DLL): `python plugins/Nebula/skin_check.py
  plugins/Nebula/skins/TUI.json plugins/Nebula/NebulaFX/skins/TUI.json`. FAIL if a Label / Image overlaps a
  Button / Knob or a control cell it does not belong to, or an entry lies outside its parent; the
  skin build (`skin_build.build`) runs the same check and stops. The 2b6241a skin fails it (labels on
  the switch buttons), so does 9b99703 (segment and column captions over the cells).
  Value texts changed in 1.21 (talking values, units): spectest compares the Freeze Mode prefix
  ("Classic: loop"), graintest / stringtest the number before the unit ("120 ms", "8.0 s").

- **watertest.exe `<new.dll>` [`<1.21 reference dll>`|`-`] [`<wav folder>`]** (1.22 Water; build like
  the others with `-Iplugins/Nebula/src`, run with `MPC_PLUGIN_FOLDER` set to the built plugin
  folder so both DLLs find `Content/`): WATER off bit-identical to 1.21 for every factory program
  and for a 1.21 project (loads with WATER off); the six WTR programs finite, unclipped, water
  audible, CPU; every scene x Drop Notes, and (1.52) Drop Source Synth == Real bit for bit (the
  parameter is ignored); each Water layer (1.52: + cave space, cave sync, light rain) bit-identical at block
  128 / random / 37 frames (the WTR programs as a whole differ slightly between block sizes with or
  without Water because the Dream / Memory macro glide runs per block, as since 1.4); WATER off
  returns to the sound of an instance without water. With a wav folder it writes each WTR program.

- **offtest.exe `[a|b]`** (1.22.2, no DLL argument: compiles Nebula.cpp in, private members opened;
  `BENCH_CPU=<n>` pins it; ~2.5 min). (A) Colour / Grain / Strings: never run at mix 0, stop running
  after their mix goes to 0 (Colour 0.28 s glide, Grain / Strings one 128-sample ramp), and an
  instance that had the stage on (4 s, longest decays) costs what an instance that never had it on
  costs (8 s interleaved, best of 5, ratio < 1.04). (B) dying tails (Init reverb, Rev Size / Mix 100
  + Shimmer, Lush, Classic / Spectral Freeze released, Colour Reso 12 s + Formant, Strings 30 s,
  Grain, delay feedback + Ensemble + Tape, programs 25 / 45): 3 s chord, release, 150 s in 1 s
  windows; FTZ on (processReplacing, as on the MPC): CPU flat (max 10 s window / first < 1.5), no
  subnormal output, the second at which the output is exactly silent; then the same with
  Nebula::process() called directly and FTZ / DAZ cleared (printed only: shows which tails rely on
  the framework's flush; 1.22.2: Freeze released -> a subnormal limit cycle in the shimmer / FDN
  loop, ~3x CPU).
  `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/offtest.cpp -o <tmp>/offtest.exe`
- 1.22.2: the voice render uses `src/NebulaSimd.h` (NEON on arm64, SSE on the x86-64 test build).
  For a regressq A/B of the vector code against the scalar fallback build a DLL with
  `-DNEBULA_SCALAR` (same flags otherwise); both must be bit-identical to the previous version,
  plain and with `-mcpu=x86_64_v3` (FMA).

- **undotest.exe `<new.dll>` `[<1.22 reference dll>]`** (1.23, build like muttest with `-Iframework`;
  ~10 s): MUT BACK / MUT FWD. Params appended after Water Width, plain Off / On texts while the
  history is empty; empty history: BACK / FWD change nothing, Amt 0 adds no step; 3 presses then
  BACK x4 / FWD x4 land bit-exactly on the stored parameter sets; MUTATE after BACK drops the redo
  steps and is a new variation, same sequence in a fresh instance = same parameters; 10 presses
  keep 8 steps; an edit of a parameter MUTATE never touches survives BACK; project round trip
  (history and position restored, BACK / FWD / next MUTATE = the original instance's, a save right
  after a load = the loaded chunk, buttons saved On are no press); program change clears the
  history; CAPTURE status Exact -> Approx -> Exact after BACK; no click outliers at MUTATE / BACK /
  FWD while playing; with the reference DLL a 1.22 project loads with an empty history and its
  next MUTATE equals 1.22's. Value texts are read after one block (the audio thread publishes them).
- **locktest.exe `<new.dll>` `[<1.23 reference dll>]`** (1.24, build like muttest with `-Iframework`):
  Lock Osc / Filter / FX / Mod appended after MUT FWD, Off by default; with every lock off the same
  presses give the 1.23 parameters bit for bit (7 programs x Amt 100 / 40 % x Harm Off / On x 12
  presses); MUTATE writes nothing outside the four families (+ harmony with Mutate Harm); each lock
  (and combinations) keeps its family at every press while the other parameters equal an unlocked
  instance's; all locked: no change, no history step (Harm On: only the harmony moves); BACK / FWD
  after a locked press; program change and project keep the locks; CAPTURE stays Exact; same sound
  with locks on / off; a 1.23 project loads with every lock off.
- **monotest.exe `<new.dll>` `[<1.24 reference dll>]`** (1.25, build like muttest with `-Iframework`):
  Mono Bass / Mono Freq appended after Lock Mod (Off, 120 Hz); Off = 1.24 bit for bit (7 programs x
  3 s, Mono Freq moved while Off); On at 80 / 120 / 250 Hz: side below fc/2 down >= 20 dB, side
  above 4 fc within 0.5 dB, mid change < -40 dB (8th-order measuring filters); no click at On /
  Off / Mono Freq jumps (largest step vs the same render without events); project keeps it, a
  program change sets the program's value, a 1.24 project loads Off; rough CPU On vs Off.
- **pulsetest.exe `<new.dll>` `[<1.25 reference dll>]`** (1.26, build like muttest with `-Iframework`;
  the host callback gives a transport): Pulse / Div / Shape / Width appended after Mono Freq
  (0 %, 1/8, Sine, 50 %); Pulse 0 = 1.25 bit for bit (5 programs x stopped / playing, settings
  moved while 0); Gate 1/4 while playing opens on the beat at 120 BPM from ppq 0 and 97 BPM from
  ppq 3.3 (closed >= 40 dB down); stopped it free-runs at the host tempo / 120 BPM (openings
  counted); 50 % = about -6 dB; every shape moves the level >= 20 dB; no click at gate edges or
  Pulse jumps; project / program / 1.25 project; rough CPU.
- **strumtest.exe `<new.dll>` `[<1.26 reference dll>]`** (1.27, build like muttest with `-Iframework`;
  host transport): Strum / Mode / Div / Ring appended after Pulse Width (0 %, Up, 1/4, 200 %);
  Strum 0 = 1.26 bit for bit (6 programs with a chord x stopped / playing, settings moved while
  0); maj7 on C3, chord tones only, 1/4 at 120 BPM playing: the loudest tone per step follows Up /
  Down / Up/Down (Random: every tone used), >= 20 dB above the others (Goertzel, Hann); the
  played note's fundamental is unchanged by Strum; stopped it free-runs at the host tempo; no
  click at steps or Strum jumps; project / program / 1.26 project; rough CPU.
- 1.28: the level tables of **graintest** / **stringtest** (`levels`) cover every program from 40 / 44
  up (now to 99): +-1.5 dB vs Init Nebula, except TEX Organ Memory (51) and WTR 53-58, which keep
  their 1.20 / 1.22 trims for bit-identity and are allowed -2..+5 dB. stringtest builds with
  `-Iframework -Iplugins/Nebula/src`.

- **nebharness.h** (1.31): shared helpers of the 1.31+ harnesses (VST2 host with a transport,
  parameters by name, plain-value setters `linN` / `logN` / `chN`, Goertzel tone / band energies,
  peak / finite / largest-step checks, random block sizes with `render(.., -1)`).
- **flttest.exe `<new.dll>` [`<1.30 reference dll>`|`-`] [`levels`]** (1.31, build like muttest with
  `-Iframework`; ~20 s): the multimode filter. Params appended after Strum Ring with their texts;
  LP / Flt2 Off / Flt FM 0 = 1.30 bit for bit (9 programs x stopped / playing, 4 s, filter 2 knobs
  moved while Off) and an LP -> HP + FM -> LP excursion comes back to the 1.30 level; band
  energies of a C2 saw through 1 kHz in every mode (HP / BP / Notch shapes, levels -15..+3 dB of
  LP); Comb peaks at the Cutoff's multiples (harmonic 4 vs 2 at 261.6 Hz); Series / Parallel filter
  2; Flt2 Reso; Flt FM brightens at a similar level; 30 extreme cases x 20 s finite and < 1.0; no
  click at Flt Mode / Flt2 Mode / Route changes (largest step vs steady renders); blocks 128 / 37 /
  512 / random bit-identical with every feature on (program 0: program 21's Dream / Memory macros
  glide per block, as since 1.4); project / program / 1.30 project; FLT program levels (+-1.5 dB vs
  Init, `levels` = only this); rough CPU.
- **shimtest.exe `<new.dll>` [`<1.31 reference dll>`|`-`] [`levels`]** (1.32, build like flttest; ~1 min):
  Shim Blend / Shim Mode appended after Flt FM, texts; defaults = 1.31 bit for bit (9 programs incl.
  Lush +7 / +19 / -12 and Eco, stopped / playing, 5 s); a 1.31 project with Classic + Shim Intvl +7
  loads +12 and sounds as in 1.31, a Lush one keeps +7; intervals in Classic (new) and Lush: the
  +-35 Hz band at 440 x ratio >= 10 dB over the same band at +12 (a two-head shifter's output is a
  comb of grain-rate lines, so a single Goertzel bin is not a measure); Blend adds the fifth above
  (>= 10 dB); Reverse at the interval, level +-6 dB; Swell 50-400 ms after a note >= 10 dB down, 5-7
  s within 3 dB; 32 extremes x 40 s (Freeze from 20 s) finite and < 1.0; no click at Mode / Blend /
  interval changes; blocks bit-identical; project / program; SHM levels; rough CPU.
- lushtest (1.32): "Classic ignores Shim Intvl" became "Classic plays Shim Intvl" (+19 differs).
- **subtest.exe `<new.dll>` [`<1.32 reference dll>`|`-`] [`levels`]** (1.33, build like flttest; ~1 min):
  Sub1 / Sub2 Div and Level, Pulse Poly, Strum Poly appended after Shim Mode, texts; levels 0 / 1:1 =
  1.32 bit for bit (10 programs incl. Pulse / Strum ones x stopped / playing, divisions and Poly
  moved while inaudible); each subharmonic's line at Osc / d (d = 2, 3, 5, 7, 11, 16) >= 25 dB over
  the same render without it; it takes its oscillator's shape (sine / saw harmonic ratio); no click
  at level / division changes; Pulse Poly openings (Gate 1/4 at 120 BPM, 16 beats: 16 / 24 / 20 / 10
  for 1:1 / 3:2 / 5:4 / 2:3) and Strum Poly onsets (16 / 21 / 12 for 1:1 / 4:3 / 3:4); blocks
  bit-identical; extremes; project / program / 1.32 project; SBH / PLY levels; rough CPU.
- **xfmtest.exe `<new.dll>` [`<1.33 reference dll>`|`-`] [`levels`]** (1.34, build like flttest; ~1 min):
  Cross FM / XFM Mode / XFM Tone appended after Strum Poly, texts; Cross FM 0 = 1.33 bit for bit (9
  programs x stopped / playing, Mode / Tone moved while 0); Pairs: sum / difference tones of C3 + G3
  >= 20 dB up; Chain differs from Pairs; Self adds the note's 3rd harmonic >= 20 dB; XFM Tone darkens;
  6 extremes x 60 s (100 %, 8 voices, saw) finite, < 1.0, no level growth; no click at depth / mode
  changes; blocks 128 / 37 / 512 / random bit-identical (the modulator's envelope scale is latched
  per chunk); project / program / 1.33 project; XFM levels; rough CPU.
- **envtest.exe `<new.dll>` [`<1.34 reference dll>`|`-`] [`levels`]** (1.35, build like flttest; ~20 s):
  Amp Decay / Amp Sustain / Atk Curve / Rel Curve appended after XFM Tone, defaults and texts
  (Natural / Linear / Swell / Punchy / Straight / One-shot); defaults = 1.34 bit for bit (programs x
  stopped / playing); Sustain 50 % = −6 dB; Sustain 0 decays to silence with the key down; the
  attack curves are ordered (Punchy > Natural > Linear > Swell at 25 % of Attack) and Linear / Swell
  follow t / t²; every curve reaches the same level; the release curves are ordered and end in
  silence; no click when the envelope moves while playing; blocks 128 / 37 / 512 / random
  bit-identical; project / program change; ENV programs 120–124 within ±1.5 dB of Init.
- **gaptest.exe `<new.dll>` [`<1.35 reference dll>`|`-`] [`levels`]** (1.36, build like flttest; ~10 s):
  Water Sync appended after Rel Curve (last), choices; 8 destinations appended after Str Brt (Mod /
  Press / Wheel Dest); with the 1.35 DLL: 14 renders x 6 s (CAPTURE pressed) bit-identical, 20 MUTATE
  presses on programs whose new modules are off bit-identical, a 1.35 project loads Water Sync Off and
  keeps its Str Brt route; every new destination changes the sound (Fmt Mix opens Colour at 0); MUTATE
  moves Water / Texture / Pulse / Strum / Mono Freq / Colour while on and their locks keep them, 30
  presses never switch a module on; Water Sync 1/16: >= 85 % of the drop onsets on the grid (free:
  ~20 %); synced and playing, bar 5 plays the same water after different pasts; RECALL replays the
  captured water (>= 80 % of onsets), also after a project reload; blocks 128 / 37 / 512 / random within
  1e-6 (Dream and Pulse Gate are set aside: not block-exact since 1.26 / Phase 4); 60 s with every new
  route at 100 % finite and unclipped; programs 125-128 within +-2 dB of Init.
- 1.36 updates: **locktest** counts the 1.36 MUTATE parameters in their families (Texture: Osc; Water
  and Mono Freq: FX; Pulse and Strum: Mod); **modnewtest** accepts the longer destination lists (the
  first 18 unchanged).
- **srctest.exe `<new.dll>` [`<1.36 reference dll>`|`-`] [`levels`]** (1.37, build like flttest; ~15 s):
  the six source settings appended after Water Sync, defaults; sources 8-11 = Chaos, Walk, Follow,
  Vox LFO; with the 1.36 DLL: 12 renders x 5 s bit-identical, a 1.36 project keeps its Grav 3 route;
  each source -> Pan swings the stereo image (Follow with the chord's attack), Chaos never repeats
  like an LFO (best self-match over 2-18 s lags > 0.3 dB), Follow: louder or more Gain = more; Vox LFO
  -> Pitch differs from LFO 1 -> Pitch (own phase per voice); blocks 128 / 37 / 512 / random
  bit-identical; project round trip; 60 s with 8 routes at +-100 % and fastest rates finite and
  unclipped; programs 129-132 within +-2 dB of Init.
- **macrotest.exe `<new.dll>` [`<1.37 reference dll>`|`-`] [`levels`]** (1.38, build like flttest; ~20 s):
  Macro 1-4 and Mac1-4 Dest / Amt A-C appended after VLFO Shape, defaults; with the 1.37 DLL: defaults
  and routes at Macro 0 bit-identical (10 renders); Macro -> Cutoff brighter with the knob, darker with
  a negative depth, the other routes act at once; a macro opens Grain and Colour from 0; no click at a
  0 -> 100 % jump; blocks 128 / 37 / 512 / random bit-identical; project keeps / program sets the
  macros; 60 s with 12 routes at +-100 % finite and unclipped; programs 133-135 level-matched at Macro 0
  and every macro audible.
- 1.37 **regressq**: the worst case sets Mod Src by index (`choiceNorm`), like Dest (the source list grew).
- **progtest.exe `<new.dll>` [`<1.38 reference dll>`|`-`] [`levels`]** (1.39, build like flttest; ~15 s):
  Chord Prog / Prog Bars / Prog Glide appended after Mac4 Amt C, defaults, names; Off = 1.38 bit for bit
  (8 renders, Bars / Glide moved); on a plain sine at 120 BPM: I-V plays C, G below, C on bars 1-3;
  i-VI-III-VII in C minor plays C, Ab, Eb, Bb; a 2 s glide is between the chords 0.2 s after the bar and
  there 1.6 s after; synced: bar 3 of I-vi-IV-V is IV after different stopped pasts; blocks 128 / 37 /
  512 / random bit-identical; project round trip; 60 s Drift at 300 BPM finite and unclipped; programs
  136-139 within +-2 dB of Init.
- **looptest.exe `<new.dll>` [`<1.39 reference dll>`|`-`] [`levels`]** (1.40, build like flttest; ~20 s):
  the seven looper parameters appended after Prog Glide, defaults; Loop Off = 1.39 bit for bit (8
  renders, settings moved); on a dry 440 Hz sine: Loop On records (Rec) then plays (Play), the take
  plays at Loop Level after note-off, repeats every bar, keeps its pitch, no click at the seam; Speed
  50 % = an octave down; Rev plays a swell backwards; LOOP REC at ppq 0.5 waits for the bar (Wait ->
  Rec); Loop Off keeps a new take, Loop On plays it; a program change keeps Loop and the take; a
  project keeps Loop On without a take and never records by itself; Loop Grain opens the cloud; blocks
  128 / 37 / 512 / random bit-identical; 60 s of takes of takes with full FX finite and unclipped;
  CPU while recording + playing < 1.15x; programs 140-142 within +-2 dB of Init.
- **srccaptest.exe `<new.dll>` [`<1.43 reference dll>`|`-`]** (1.44, build like flttest; ~30 s): Chaos /
  Walk / Vox LFO in CAPTURE / RECALL and the project. On a dry centred sine with the source -> Pan at
  100 %: CAPTURE after 3 s, 15 s, RECALL, 15 s; the balance traces (L - R) / (L + R), 0.1 s windows, from
  9 s on (past RECALL's ~1.5 s glide) agree within 1 % of their swing (1.43: they differ by 70-100 %);
  a project continues the live sources and keeps the captured ones (reload + RECALL); with the 1.43 DLL:
  routes never captured, and CAPTURE / RECALL with an LFO route, bit-identical; a 1.43 project with
  Chaos / Walk and a capture loads and recalls bit for bit as in 1.43; a corrupt source block is
  ignored. (A dB pan ratio and the Init sound were not usable: Init's own stereo motion and a hard pan's
  near-silent channel swamp the measure.)
- **reartest.exe `<new.dll>` [`<1.44 reference dll>`|`-`] [`levels`]** (1.45, build like flttest; ~40 s; most
  checks need the reference): Binaural Off, 3D Depth 0 (programs 143-144 with FLYBY pressed) and an LFO ->
  Pan route with Binaural On bit-identical to 1.44 (5 renders); a bright dry saw on a 10 s Gravity orbit
  at Depth 100 %: 30-70 % of the 0.09 s windows have the highs (6-12 kHz) more than 1 dB under 1.44's
  (behind), the rest within 0.3 dB (in front; not bit for bit once the drone has been behind: the ear
  filters keep a trace), down to -5 dB or more, the lows (< 1 kHz) within 1 dB; the largest sample step no
  larger than 1.44's; a Flyby is bit for bit 1.44 until its closest point, then its highs fall (>= 2.5 dB);
  blocks 128 / 37 / 512 / random bit-identical; 60 s of orbits and flybys finite and unclipped; programs
  143-144 within +-2 dB of Init over 20 s; CPU (rendering only: an instance of the built DLL loads the WAV
  textures when it opens, a copied reference does not, so creation is outside the timing) < 1.05x.
- 1.45 regressq: programs 143-144 differ from 1.44 on purpose (the only differences).
- **1.46 housekeeping: the whole suite passes again.** Four harnesses had failed since before 1.35 on
  checks written for older versions, not on the sound; each check now tests what it meant to:
  - **graintest** / **stringtest** "defaults": they compared plain value texts ("0", "20", "50"). Since
    1.21 the texts carry their unit ("20 %") and since 1.30 a 0 that switches a stage off reads "Off".
    They now accept "0" / "Off" for Grain Mix, Reverse and Str Mix and compare the number before the unit
    for Spray, Spread, Bright and Detune (as they already did for Size, Dens and Decay).
  - **graintest** / **stringtest** level table (programs 40+, 10-30 s): PRG Diatonic Minor (146) measured
    +2.4 dB over 10-30 s (diatest had measured 3-8 s); it is re-trimmed by -2.2 dB (Master -9.8 dB, now
    +0.2 dB) and **diatest** measures 10-30 s too, like these tables.
  - **texturetest**: it required exactly 189 parameters and 53 programs (1.20's counts; now >=), Tex Mix
    "0" (now also "Off") and a chunk that *ends* with the texture's file name: since 1.23 the MUTATE
    history, the Water clock (1.36) and the sources (1.44) follow it, so it now looks for the
    length-prefixed name inside the chunk.
  - **watertest**: it took every program from the first "WTR" one to the last as the six 1.22 Water
    programs (true in 1.22, 53-58; since 1.25 other families follow): it now takes the run of six "WTR"
    programs (53-58) and checks them; part A (1.21 reference) is unchanged.
  Full run 2026-11-28, Nebula 1.46.0 / Nebula FX 1.10.0: exprtest, lushtest, qualtest, coltest, muttest,
  graintest, stringtest, spectest, morphtest, modnewtest, texturetest, watertest, undotest, locktest,
  monotest, pulsetest, strumtest, flttest, shimtest, subtest, xfmtest, envtest, gaptest, srctest,
  macrotest, progtest, looptest, bintest, diatest, srccaptest, reartest, freezetest, synctest, soaktest
  (quick), offtest, and for Nebula FX spectest, morphtest, fxtest, fxsynctest, fxevotest, fxgraintest,
  fxstringtest, fxmodtest, soaktest (quick): all PASS (reference-DLL parts run with the previous
  version where noted above; regressq 1.45 -> 1.46: only program 146 differs, by its trim).
- Nebula FX 1.10: **fxmodtest.exe `<nebula-fx.dll>` [`<FX 1.9 reference dll>`|`-`]** (build like fxtest with
  `-Iframework`; ~5 s): 48 parameters appended after Str Detune, defaults off, the Knob FX parameters
  (1 / 4 / 5 / 8 / 12 / 11) unchanged, 23 destinations; with the 1.9 DLL: rates, depth-0 slots and Macro-0
  routes bit-identical (4 programs x 6 s) and a 1.9 project with Classic + Shim Intvl +7 loads +12 and
  differs from 1.9 by < -80 dBFS (only the opening Lush crossfade every instance does at load ran at
  +7 in 1.9; measured -84); Shim Blend adds the fifth above the octave (>= 10 dB), Classic plays Shim
  Intvl (+7: 660 Hz >= 10 dB), Reverse plays within 6 dB, Swell ducks >= 6 dB 140-400 ms after an input
  burst; Chaos -> Pan swings the balance, Follow -> Pan follows the input level (-60 dBFS: centre,
  -15 dBFS: right), a macro at 0 = no route bit for bit, Macro 50 % x Amt 100 % = Pan +0.5 (3-6.5 dB), a
  macro opens Dry/Wet and Grain Mix from 0, a macro jump clicks no more than the same knob jump;
  Binaural at Pan +1: the left ear 20-34 samples later and its highs >= 6 dB down, centred = Off within
  1e-4; blocks 128 / 37 / 512 / random bit-identical with everything on; project keeps routes / macros /
  Binaural; RECALL replays Chaos (mono input: the balance is then a function of the pan alone); 60 s
  extremes finite and <= 0 dBFS; CPU of 4 routes + 4 macros + Binaural < 1.15x program 0. The 1.10
  programs (31-34) are level-matched by `fxtest levels` (section 7).
- FX 1.10 harness updates: the extra state is no longer the last 37 bytes of the chunk (schema 8 appends
  the sources), so fxtest, fxsynctest, fxevotest, fxgraintest and fxstringtest find the "NFX" block with
  `nfxAt()`; fxstringtest accepts >= 58 parameters / >= 31 programs and Morph Target = every program;
  fxgraintest accepts Grain Mix's 1.9 talking value "Off" (that check had failed since FX 1.9).
- 1.43 **looptest** (4b): 16-bit takes up to 64 s. 16 bars at 60 BPM: A4 for 40 s then E5; after the
  note-off the take plays E5 at its 50th second and A4 a whole take later (a 32 s buffer could not);
  the playback of 2 s of a quiet A4 equals the live signal to 66 dB (16-bit rounding; the take's start
  is searched over +-300 samples).
- **bintest.exe `<new.dll>` [`<1.40 reference dll>`|`-`] [`levels`]** (1.41, build like flttest; ~15 s):
  Binaural / 3D Depth appended after Loop Grain, defaults; Off = 1.40 bit for bit (10 renders with
  Gravity / Flyby, Depth moved); centred, On = Off within 1e-4 (float rounding through the tape); a
  source at 90 degrees (wheel -> Pan): the left ear 20-34 samples later, its highs 8+ dB down and its
  lows within 4 dB; Depth 30 % gives a smaller delay; a Flyby pass in 3D without clicks; blocks 128 /
  37 / 512 / random bit-identical; 60 s at Depth 100 % with a 5 Hz pan, Gravity and Flybys finite and
  unclipped; CPU < 1.10x; programs 143-144 within +-2 dB of Init.
- **diatest.exe `<new.dll>` [`<1.41 reference dll>`|`-`] [`levels`]** (1.42, build like flttest; ~10 s):
  Prog Mode appended after 3D Depth (last), Parallel by default; with the 1.41 DLL: Parallel (PRG
  programs) and Diatonic with Chord Prog Off bit-identical (8 renders), a 1.41 project loads Parallel;
  on a sine with maj7 tones (C E G B), ii-V-I: ii plays D F A C (F over F# >= 20 dB; Parallel D F# A C#),
  V plays G B D F, I returns; A minor + Minor tones, i-VI-III-VII: VI = F A C (Parallel F Ab C) and no
  out-of-scale pitch class within 30 dB on any chord (energies per channel: a chord tone's detuned L / R
  pair beats in L + R; 32768-point windows so neighbouring semitones of octave 2 do not leak); Harm
  Drift 100 % for 40 s stays in the scale; a 2 s glide never steps more than 1.5x the steady chord; a
  note played inside ii starts on its moved pitch (E -> F); Just: vi lands on 5/3 of the Root (218.0 Hz,
  Parallel 220); blocks 128 / 37 / 512 / random bit-identical; project / program; 60 s extremes;
  programs 145-147 within +-2 dB of Init; CPU Diatonic / Parallel < 1.05.
- **1.48: the program list in sound families.** Program numbers changed (Start Here, then the families;
  `src/NebulaSetup.h` kProgOrder). **`progmap.h`** has the 1.47 list (`kProg147`) and the renames
  (`kRenamed148`); `nebProg(effect, oldNumber)` returns the number, in the DLL at hand, of the program that
  was `oldNumber` in 1.47 (found by name; with a 1.47 DLL it returns `oldNumber`), so one harness runs the
  same programs on both sides. **regress** now renders all 148 programs (was the first 25) and
  **regressq** maps every program, the worst case (program 0) and the Quality switch (old 21) through it.
  The harnesses that pick programs by their old number go through it too: the `prog()` / `progName()` of
  coltest, graintest, stringtest, muttest, modnewtest, morphtest, spectest, watertest and texturetest, the
  Morph Target choices of graintest / stringtest / texturetest / morphtest, strumtest's program 8 and
  gaptest's names (Init Nebula -> Start Here); macrotest expects the 1.48 macro texts ("Texture 40 %") and
  Start Here's macros. Full run 2026-11-28, Nebula 1.48.0 (reference parts that need an older DLL skipped,
  regress / regressq / ordertest against 1.47): every Nebula harness PASS (coltest's ~0.1 % Eco CPU
  comparison needed a second run, as noted above).
- **ordertest.exe `<new.dll>` [`<1.47 reference dll>`|`-`] [`levels`]** (1.48, build like flttest; ~5 min
  with `levels`; `ORDER_ONLY=<program name>` runs part 4 on one program): the list (148 programs, program 0
  Start Here, names 1-24 characters and unique, each family in one run, core families NEB DRM COS MEL FRZ
  ABY MOV EXP first, every other family opened by its Init); Macro 1-4 at 0 with route A in every program;
  value texts (Start Here "Bright 0 %" / "Bright 40 %", "Shine", MAC Init's "Dark", no route = "40 %");
  every macro of every program changes the sound (difference >= -32 dB re the program, 2-6 s of a 3-note
  chord; quietest: the Water macro, -30 dB, sparse drops), all four at 100 % finite, <= 0 dBFS and <= +8 dB
  (loudest +6.8 dB, COL Cosmic Choir); with the 1.47 DLL: 8 projects (program p, Morph Target t, Morph 50 %;
  renamed and moved programs) load as the same program and target and render bit for bit as in 1.47, a
  project saved again before any audio still loads right, and 1.48 projects round-trip.
- **1.49 performance (roadmap phase 3): every Quality mode bit for bit as 1.48.** Proof, all run 2026-11-28:
  regress (296 renders) and regressq (899 runs) against the 1.48 DLL (commit 90db368, built in a worktree with
  `git -C plugins/Nebula worktree add -f <tmp>/ref 90db368` + `python tools/build.py <tmp>/ref`), plain and
  with `-mcpu=x86_64_v3` (FMA, both sides); the same two comparisons with a `-DNEBULA_SCALAR` build (the
  scalar fallback that arm32 runs); Nebula FX `NebulaFX/tests/fxregress.cpp` against FX 1.10 (875 runs, plain
  and FMA). **NEON**: the side-by-side code (NebulaSimd.h `F4`, `VoiceLP::run`, `renderFilterExtSb`) is written
  with the compiler's generic vector types, so the x86-64 test build runs the very source the arm64 build
  turns into NEON (SSE there): the generic-vector build and the scalar build both equal 1.48 bit for bit,
  and with FMA contraction too (arm64 fuses `a * b + c`; clang forms the fused operation from the source
  expression, which is written the same way in both paths, so both fuse alike). No ULP-level difference
  was found anywhere; none is allowed by the tests.
- **perftest.exe `<new.dll>` `<1.48 reference dll>`** (1.49, build like regress with `-Iframework`; ~1 min,
  `BENCH_CPU=<n>` pins it): the 1.49 paths regressq does not reach, against 1.48 bit for bit: High with Tape
  Drive jumps (ramped blocks run TapeHi per sample, the others `processBlock()` 128 at a time) with Pulse in
  front, stereo and mono output (R == L); the multimode filter side by side (FLT Init, 8 voices x Unison 7,
  Flt Mode LP / BP / HP / Notch / Comb moved while playing so the run switches between the side-by-side and
  the per-voice comb path, Flt2 Mode, Route, Flt FM, a voice released), stereo and mono; the shimmer (Rev
  Mode Classic / Lush x Shim Mode x Blend x Shim Intvl x Normal / High); random blocks 1-512 everywhere. Then
  CPU Guard 25 % on the worst case (never over budget on a desktop) = 1.48; the parameter (last, default Off,
  value texts, kept on a program change, a 1.48 project loads Off and sounds as in 1.48, a 1.49 project keeps
  it); CPU new / 1.48 of four cases (FLT U7 x 8, SHM Undertow, Start Here High, worst case High), none
  slower than 1.04x.
- **guardtest.exe** (1.49, no argument: compiles Nebula.cpp in like offtest, `-Iframework -Iplugins/Nebula/src`;
  ~1 min). A desktop core never reaches the budgets, so it scales the measured time (`guardScale_`, "a CPU N
  times slower"); the rest is the plugin's own code. (A) worst case, Guard 40 % on a 60x slower CPU: one step
  every 0.5 s to the last level (Unison 1, 4 voices for new notes), value text "40 %: Uni 1, 4 vx", finite,
  real CPU < 0.80x (the 8 voices already sounding keep playing); (B) a still drone thinned step by step: the
  largest second difference per 5 ms stays within 1.5x of the unthinned drone's (measured 1.00x); (C) CPU fast
  again: one step back every >= 4 s to Unison 7 / 8 voices; (D) a simulated load 10 % over budget unthinned and
  90 % of it at level 1 (set block by block, so it does not depend on the core the thread runs on): thins once
  and stays (<= 3 changes in 60 s); a load that flaps: the wait before a step back doubles (4, 8, 16, 32 s); (E) Off while thinned:
  unthinned at the next block, a new setting starts unthinned; (F) blocks 32 / 128 / 512: the same steps at
  the same times.
- **shimbench.exe** (1.49, see its header for the build line: it includes the reverb's header of a reference tree
  and of the working tree): ShimmerReverb Classic / Lush x plain / Blend / Reverse / both / Swell, the two
  versions sample for sample (bit-identical) and their time. 1.82: also Vast (and in Eco), the modes switched, Freeze,
  Rev Size and Pre-delay on the move, Pre-delay 0, runs of changing length; the reference may be the per-sample reverb
  of 1.81 and before (NebulaFx.h) or a run one (NebulaReverb.h).
- **What arm32 vectorises, on the desktop** (1.82): build the DLL with `-DNEBULA_VEC_HINTS -fno-vectorize
  -fno-slp-vectorize`: only the F4 code and the loops marked NEBULA_VEC use vectors, as clang does for the Cortex-A17.
  Its reference is the version before with `-DNEBULA_SCALAR -fno-vectorize -fno-slp-vectorize`. A stand-in for a ratio in
  `bench`, not a measurement of a 32-bit MPC.
- 1.49 **diatest**: "Prog Mode appended after 3D Depth" no longer requires it to be the last parameter (CPU
  Guard, 290, follows it).
- Running the whole suite in one loop (1.49 note): pass `-` as the reference only to the harnesses whose usage
  says `[<ref dll> | -]`; locktest, monotest, pulsetest, spectest, strumtest, texturetest, undotest, morphtest and
  modnewtest take the reference DLL as an optional argument and try to load a literal `-` (they then fail on
  "cannot load -"): run them with the DLL alone. texturetest finds the factory textures by a path relative to the
  repository root: run it from there. 2026-11-28, Nebula 1.49.0: every Nebula harness PASS this way (regress /
  regressq / perftest against 1.48, ordertest without its 1.47 part), soaktest quick PASS; Nebula FX 1.10.0 (shared
  NebulaFx.h): fxregress vs FX 1.10 bit-identical, fxtest, fxsynctest, fxevotest, fxgraintest, fxstringtest,
  fxmodtest, spectest, morphtest, soaktest quick, host_sim PASS.
- 1.49 **guardtest** (A), made reliable: it failed about 1 run in 5 unpinned ("real CPU thinned / full = 0.88").
  The CPU check now times a second, unthinned instance of the same worst case against the thinned one, 1 s each,
  alternately, best of 5, on one core (BENCH_CPU=<n>, as bench / perftest; without it the core the thread is on
  is pinned for that measurement only). Measured: 0.67x on the efficiency cores, 0.70-0.74x on the performance
  cores (a genuine difference between the core types, not noise), so the limit is 0.80x (was 0.75x, which only
  the efficiency cores met reliably). 2026-11-28: 10 of 10 runs unpinned PASS
  (0.69-0.75x) and 5 of 5 with BENCH_CPU=6 PASS (0.67-0.68x).
- **1.50 (FX 1.11) telling values**: continuous parameters read "word number" ("Grains 120 ms"). graintest,
  stringtest, xfmtest, envtest, srctest and progtest strip the word with `bare()` before comparing a default
  text; looptest expects Loop Speed "Normal" (100 %). Reference DLLs must stay in their built project folder
  (`build/native/` beside `Content/`): a copy elsewhere does not load the WAV textures and regress reports
  DIFFs on the texture programs. Full run 2026-11-28, Nebula 1.50.0 / FX 1.11.0 vs 1.49.0 / 1.10.0: all PASS
  (regress, regressq, fxregress bit for bit; list in HISTORY.md).

- **stresstest.exe `<nebula.dll | nebula-fx.dll>` `<mode>` `[sr=<Hz>] [q=<0..2>] [prog=<a>-<b>] [mins=<n>] [verbose]`**
  (1.50.3 / FX 1.11.2, night phase A; both plugins, the kind comes from the DLL; build like regress with
  `-Iframework`). Modes (details in the file header):
  `matrix`: every program x Eco / Normal / High x blocks 32 / 64 / 128 / 333 / 512 / variable x 44.1 / 48 kHz
  (Nebula 5328 cases, FX 1260), 10 s with HOLD, a program change mid-note and back, MUTATE, 8 random parameter
  jumps, then a 6 s tail: finite, peak <= +6 dBFS (<= 0 dBFS outside the jump phase), |DC| per 2 s <= 0.01, no
  gross step outside the 50 ms after an event, block-boundary click outliers (soaktest's detector, outside the
  jump phase and event windows) per case, and per run over blocks 333 / variable only (blocks 32 / 64 / 128 sit on
  the plugins' control grids, where WTR Shoreline starts its fizz events: more outliers there, block-size
  independent bit for bit, so not block clicks), no denormal output. Split one process per rate x Quality
  (`sr=` `q=`): ~8 min each on 11 parallel jobs. `tail`: every program x 3 modes, chord, release, up to 90 s:
  finite, no denormals, CPU of the silent seconds <= 3x the playing ones, no DC left (~3 min for Nebula in two
  halves). `jumps`: every float parameter jumped to 0 / 1 and glided over 0.25 s with a value per block (a Q-Link
  turn), blocks 128 / 333, 48 kHz: no run of block-boundary clicks (`q=1` ~2 min per Nebula program; the whole
  bank takes hours on a loaded machine: the 1.50.3 run used every 8th program). `long`: HOLD on a 6-note chord (FX: the drum loop throughout, so a level change is the plugin's) for
  `mins` (3) per program: finite, peak <= 0 dBFS, no growth after 60 s (> +6 dB over the 20-60 s median), DC, CPU
  flat. `hold30`: the heaviest program (timed: Nebula 58) for 30 min. `chunks [<old dll> ...]`: round trip of
  every program (byte for byte, two fresh loads render bit-identically), info only: a project saved before any
  audio vs the program selected (not equal by design: a project restores the evolution and the free-running
  generators and snaps the knobs, a select restarts them and glides; 20 Nebula programs (MOV, WTR, ARP Rain ...)
  and FX 27 differ by more than -40 dB, the same in 1.50.2 / FX 1.11.1), the projects of
  older versions' DLLs load and play bit for bit as in that version, 284 damaged chunks (truncations, bit flips,
  garbage) load into a fresh and a playing instance without crash, finite, <= +6 dBFS.
  Old versions are built in worktrees of this repository (`git worktree add -f <tmp>/oldNNN <commit>`, then
  `python tools/build.py <tmp>/oldNNN --target native --no-ui --no-validate`, same for `<tmp>/oldNNN/NebulaFX`):
  1.12.3 24ff7ac, 1.16.0 ca0c7be, 1.22.2 57599f0, 1.30.0 bbb2830, 1.40 8c5be87, 1.46.0 1e3a072, 1.50.1 e60f57f
  (FX 1.8.3, 1.9.0, 1.9.0, 1.10.0, 1.11.1 from the same commits; 1.12.3 / 1.16.0 have no FX folder).
  2026-11-29 results: Nebula matrix / tail / long (148 x 3 min) / hold30 PASS, chunks: every old project
  bit-identical except WTR Shoreline from 1.50.1 (the intended 1.50.2 waves), damaged chunks 0 bad, `jumps` on
  every 8th program (19) PASS; FX matrix / tail / long / jumps (all 35) PASS but for Ens Depth, every old project
  bit-identical except VOX Ducked Bloom (its ducking now ramps, FX 1.11.2). Found: the Rev Mix / Space zipper
  (Nebula) and the Rev Mix / Width per-tick steps (FX), fixed in 1.50.3 / FX 1.11.2, `jumps` is their
  regression check. Not fixed (minor): FX Ens Depth jumps step the ensemble depth per tick (FX program 14 at
  block 128: up to 15 boundary outliers in 0.4 s; the ensemble delay times move, a fix changes evolving programs).

- **loudtest.exe `<nebula.dll>` `[prog=a-b] [secs=30] [from=8] [off=20] [sr=44100]`** (1.51.0, night phase B; build
  like regress with `-Iframework`, ~80 s for the bank): loudness of every factory program as it is played: a
  C3 / G3 / E4 chord (velocity 100) held `secs` with the transport running at 120 BPM. Prints per program (tab
  separated) the Master, integrated loudness (ITU-R BS.1770-4: K-weighting re-derived for the rate, 400 ms
  blocks / 75 % overlap, gates -70 LUFS and -10 LU) over [`from`, `secs`), the short-term (3 s) maximum, sample
  peak and 4x oversampled true peak over the whole render. The program plays with its Master `off` dB lower and
  the figures are given back at its own Master, so they are free of the output limiter (-1.5 dBFS) and the soft
  clip. Info only (no PASS / FAIL); the 1.51 bank sits at -19.8 LUFS +-1 LU, table in
  tests/loudness-1.51.md.
- 1.51 **regress / regressq `level`** (third argument): the new build plays each program at the reference
  build's Master (set before any audio), so a change of program levels alone stays bit-identical; regress lists
  the programs whose Master differs (`LEVEL program N: Master a -> b dB`), regressq counts them. 1.51.0 vs
  1.50.3 (f6d76fe): 45 programs at another Master, regress 296 renders and regressq 899 runs bit-identical;
  without `level` regress differs on exactly those 45 programs x 2 block sizes.
- 1.51 **macrotest** / **srctest**: their program level checks (unweighted RMS of an early 3 s / 5 s window vs
  Start Here) allow +-3 dB (was +-2): MAC Storm Front reads -2.5 dB, MOV Wandering Choir -2.9 dB at the bank's
  BS.1770 loudness. Full run 2026-11-29, Nebula 1.51.0: every Nebula harness PASS (as in the 1.49 note).

- **lazylooptest.exe `<new.dll>` [`<1.51.0 reference dll>`|`-`]** (1.51.1, build like flttest; ~15 s): the
  looper's take buffer only in instances that use it (worker thread, never in process()): commit charge of
  an instance with Loop Off vs 1.51.0 (about one 10.8 MiB buffer less), first use as the MPC screen writes
  it (Load, slow blocks, ready time, Rec -> Play), no new buffer while recording, LOOP REC first, project
  reload with Loop On, prepare() at another rate, 16 instances. Since 1.51.1 `Inst::set()` in nebharness.h
  waits (wall clock) while Loop reads "Load", so takes start at the same sample as in 1.51.0.
- **ui_audit.py `<project>` `<dll>`** (1.51.2, Python, no compile): checks a generated skin against the built
  plugin, for Nebula and Nebula FX alike: bindings and enabling handles to existing parameters, images
  present, every Label bound (the Live III hides unbound ones), no broken characters, Q-Link maps that match
  each page's controls, every parameter on a page, no value text that is only a bare number (the MPC shows
  no unit label). Prints INFO lists (number + unit with no word, texts over 14 characters). Exit 1 on a FAIL.
  `python plugins/Nebula/tests/ui_audit.py plugins/Nebula plugins/Nebula/build/native/nebula.dll`
  `python plugins/Nebula/tests/ui_audit.py plugins/Nebula/NebulaFX plugins/Nebula/NebulaFX/build/native/nebula-fx.dll`
- 1.52.1 **lazylooptest** / **nebharness.h**: the first-use status is "Loading" (1.51.1-1.52.0: "Load"; both are
  waited on, so a 1.51.x / 1.52.0 reference still works). nebharness.h counts `audioMasterUpdateDisplay` requests
  (`g_dispUpd`); lazylooptest (2) checks exactly one after the buffer is there and none afterwards.
- **bhtest.exe `<new.dll>` [`<1.52.x reference dll>`|`-`] [`cpu`]** (1.53, build like flttest with `-Iframework`;
  ~1 min, with `cpu` ~2 min): the Black Hole. (A) Horizon 0: Redshift / Fall Time moved and an LFO -> Horizon route
  at depth 0 bit for bit as the defaults; with a reference: programs 0 / 7 / 30 / 60 / 100 / 140 at block 37 and a
  1.52 project (loads with Horizon 0) bit for bit as 1.52. (B) value texts (Horizon Off / "Slow 40 %" / "Trapped
  95 %", Redshift "Darker" / "Fall -7.0 st", Fall Time "Slow 20.0 s", COLLAPSE Off before a press). (C) a sine
  drone at A4: Horizon 100 + Redshift -12 sits at 220 Hz, Redshift 0 keeps 440 Hz. (D) COLLAPSE Falling -> Inside
  (after Fall Time 5 s) -> Bounce -> Ready, exactly one display update per change, 3-12 kHz energy much lower
  inside and back after the bounce. (E) a route LFO 1 -> Horizon opens the Black Hole at Horizon 0; MUTATE x30
  (Amt 100, Harm on) leaves Horizon / Redshift / Fall Time / COLLAPSE and the route. (F) project round trip; a
  program change keeps a fall. (G) event horizon: Horizon 100 holds the reverb 12-14 s after the notes (Spectral
  Freeze), back to 0 it fades. (H) programs 0 and 58: Horizon swept by a Q-Link, jumped 0 <-> 100, collapse and
  bounce: finite, peak <= 0 dBFS, no block-boundary click run. (I) `cpu`: Start Here at Horizon 0 / 50 / 100 and
  collapsed, best of 5.
- 1.53: the mod / macro / Express destination lists have **27** choices (Horizon appended): gaptest, macrotest,
  srctest, srccaptest, ordertest, bintest and reartest set destinations by normalised value with n = 27.

- **1.54 (night 2026-12-01 phase 3)**: 8 BHL programs appended (148-155). ordertest expects 156 programs (27
  families); regress / regressq take the program count from the reference, so against 1.53 (148) they compare
  exactly the unchanged programs. Levels of the BHL family: `loudtest prog=148-155` (rows added to
  loudness-1.51.md).

- **1.55 (night 2026-12-01 phase 4)**: the destination lists have **41** choices (14 appended after Horizon:
  Cross FM, XFM Tone, Sub1 Lvl, Sub2 Lvl, Sub Div, Amp Sus, Atk Crv, Rel Crv, Flt Mode, F2 Mode, F2 Ofs, Flt FM,
  Shm Blnd, Shm Mode): gaptest, macrotest, srctest, srccaptest, ordertest, bintest, reartest and bhtest now use
  n = 41. locktest's families include the new MUTATE targets (Osc: Cross FM / XFM Tone / XFM Mode / Sub1-2 Level
  and Div; Filter: Flt Mode / Flt2 Mode / Offset / Reso / Flt Route / Flt FM; FX: Shim Blend / Mode; Mod: Atk /
  Rel Curve, Amp Sustain / Decay).
- **progkeytest.exe `<new.dll>` [`<1.55 reference dll>`|`-`]** (1.56, build like flttest; ~10 s): a sine C4 on
  I-IV Parallel (Prog Bars 1 = 2 s): the stars (Star Notes Chord) and Water's tuned drops (Drop Notes Chord) sit on
  C in I and F in IV (pitch-class energy, octaves 5-7, > 10-15 dB), the strings leave C4 / D4 in IV and ring F3
  (their part = render with Str Mix 100 % minus Str Mix 0); with the reference, 1.55 kept all three in C. A 1.5 s
  glide: no sample step beyond the steady chords, no level dip (stars and strings). With the reference: Diatonic
  I-IV and ii-V-I, Chord Prog Off (all layers on), Parallel without layers and four PRG programs bit-identical.
  Parallel with every layer bit-identical across blocks 128 / 37 / 512 / random.
- **xytest.exe `<new.dll>` [`<1.56 reference dll>`|`-`]** (1.57, build like flttest; ~30 s): XY X / XY Y at 295 / 296
  (default 0), sources 12 / 13 named XY X / XY Y; every program routes both from free slots (BHL: X -> Horizon at the
  Macro 1 depth; others X -> Cutoff, Y -> Rev Send) and their value texts say so; at rest 8 programs x blocks
  128 / 37 render bit-identically to the same program with its XY slots cleared; X / Y change the sound, jumps
  0 <-> 100 % glide (largest sample step within 1.6x the program's own), blocks 128 / 37 / 300 bit-identical at
  70 / 30 %; saved with the project, a program change rests the pad, 30 MUTATE presses leave the pad and its slots
  alone; with the reference: a 1.56 project loads with the pad at rest and its own slots.
- **1.57**: the source lists have **14** choices (XY X, XY Y appended): srctest, srccaptest, bintest, reartest and
  tgttest use n = 14; gaptest, modnewtest and qualtest set the sources their old normalised values gave with 12.
- **tgttest.exe `<new.dll>`** (1.55, build like flttest with `-Iframework`, ~1 min): the 41-choice list (Horizon
  still 26), a macro's text on Cross FM, depth 0 = no route bit for bit, each new destination under a square LFO
  (1.5 Hz) changes the sound, stays finite and clicks no more than the same destination held at both ends by a
  macro (second-difference peak within 1.5x; the envelope ones replay the chord), routes open Cross FM / Sub1 /
  Flt FM / Shim Blend from 0, an Amp Sus route never ends the drone, MUTATE (30 presses at Amt 100) moves every new
  target on a program that uses them, keeps them off on Init and keeps Amp Attack / Release.
- **1.59**: Sparks appended at **297** (298 parameters, schema 42; not a mod destination, so no list count
  changes). bhtest (J): value texts (Off / "Rare 20 %" / "Sparse 50 %" / "Often 75 %" / "Shower 100 %"), every
  program at 50 % but BHL Hawking Sparks (100 %); Horizon 100 with Start Here: what the sparks add (render minus the
  Sparks 0 render) rises from 50 % to 100 % and stays under the drone; Horizon 55 %: Sparks 50 = Sparks 0 bit for bit
  (the threshold is 60 %); with a 1.58 reference: Sparks 100 % (the 1.58 density, the new 2:1 voice) adds the sparks at the
  1.58 level within 1.5 dB at Horizon 100 through a collapse and bounce, and a 1.58 project loads Sparks 50 %; the bounce burst at 100 %; project round trip; MUTATE
  x30 leaves it. xytest accepts >= 297 parameters.
- **livetest.exe `<new.dll>` [`<1.59 reference dll>`|`-`]** (1.60, build like flttest with `-Iframework
  -Iplugins/Nebula/src`; ~25 s; 56 checks): (1) layout: the 36 live parameters appended after Sparks (298–333),
  defaults and value texts; (2) scenes: STORE + tap stores and turns STORE off, a knob by hand shows *None*, an
  empty scene does nothing, a 2 s glide is half-way at 1 s (*To 1 50%*) and exact at the end, Jump, takeover (a knob
  moved during the glide keeps its value), a routed depth takes a V through 0, block-size independence (blocks
  128 / 37 / 300 differ no more while gliding than still at either scene), no click (largest sample step within
  1.6× the still sound's); (3) JOURNEY: *Need 2 scenes*, the first glide, the status texts, leg 1 (Linear, 1 min)
  half-way at 30 s, Once stops (*Done*), a scene tap and a program change stop it; (4) Seamless: the change glides
  from the old values to the new program, no drop or click in the tails; Set List with and without Seamless (the
  MPC's program follows); (5) Quantize 1 Bar with the transport playing: scene, MUTATE and COLLAPSE wait for the
  bar line, stopped = at once; (6) each mute sounds like its layer at 0, all five on and off while playing without
  click; (7) Swell In, FADE OUT (silence, held notes released, back), Safety (catches a +30 dB jump, then lets it
  in; a steady sound within 0.5 dB); (8) project round trip of the settings and scenes, never opens running /
  faded, a 1.59 project loads every live control at default; (9) Pad Notes and CC Map (soft takeover);
  (10) CPU: a 60 s glide at most ×1.35 the still sound (desktop). With the 1.59 reference: its project loads into
  1.60 at rest.
- **1.60**: 334 parameters (schema 43). bhtest's layout check accepts parameters after Sparks.
- **rhythmtest.exe `<new.dll>` [`<1.60 reference dll>`|`-`]** (1.61, build like flttest with `-Iframework
  -Iplugins/Nebula/src`; ~30 s): (1) layout: the 35 rhythm parameters appended after CC Map (334–368), defaults
  (every feature off), value texts, "Steps" the last of 15 mod sources; (2) at rest the grid settings alone change
  nothing, bit for bit; (3) Step Gate [100, 0]: rest steps > 20 dB down, Hard / Soft without click (largest sample
  step within 1.6× the plain drone's), Step Chance 0 silences every step, Swing 75 % moves the second step of a
  pair, Human varies the step levels (within −3.7 dB); (4) Duck Soft / Pump / Breath dip on the beat without
  click; (5) Steps → Cutoff follows the levels, Seq Glide smooths the jump; (6) Euc Stars / Drops / Sparks start
  on the hits (≥ 6 / 6 / 3 dB over the other steps), deterministic; (7) Strum 100 % with Arp Chance 0 = the
  render with Chord Level 0 (no step plays), each Arp Pattern / Ratchet / Accent / Human changes the strum,
  finite, unclipped; (8) program change, scenes, project round trip, a 1.60 project loads at rest; (9) free grid
  block-size independent (< −80 dB), CPU everything on ≤ ×1.25 (desktop).
- **1.61**: 369 parameters (schema 44), 15 mod sources (Steps appended): harnesses that select a source by
  `chN(k, 14)` / `k / 13` / `nSrc = 14` now use 15. livetest accepts parameters after CC Map. gaptest's
  "1.36 programs" level check needs the DLL in `build/native/` (TEX Scan Drift reads a WAV from Content/).
- **regress / regressq: put both DLLs in the same kind of folder.** A DLL next to the plugin's `Content` folder
  (e.g. `build/native/nebula.dll`) loads the texture / water / impulse files, a copy elsewhere uses the built-in
  fallbacks, and the TEX / WTR / SYM / ARP / GRN programs then differ even between two copies of the same build.
  Copy the new DLL next to the reference (both in `<tmp>`).
- **cosmostest.exe `<new.dll>` [`<1.61 reference dll>`|`-`]** (1.62, build like flttest with `-Iframework
  -Iplugins/Nebula/src`; ~10 s): (1) layout: 15 Cosmos parameters appended after Step 16 (369–383), Mute Cosmos
  (384), defaults (COSMOS Off) and value texts; (2) COSMOS Off: every Cosmos setting and Mute Cosmos change nothing,
  bit for bit; (3) each layer alone (Whistlers, Mag Chorus, Pulsar, Cosmic Hiss, Radio Static) adds sound, finite,
  unclipped; the default mix within 8 dB of the Water stage's; two runs equal; (4) Cosmos Key 100: the hiss rings on
  the key notes (C minor pentatonic: Eb5, Eb6, C7 ≥ 8 dB over the semitone above, band energies); (5) Pulsar Rate
  4 Hz = 16 clicks in 4 s; Euc Pulsar 4/16 on the song grid: hit steps ≥ 10 dB over the others; (6) after the
  release the stage fades (≥ 40 dB in 6 s); (7) Mute Cosmos fades (no click) to < −60 dB re the drone 1 s after
  Mute Fade (what remains, < −75 dB, is the bus stages' memory of it), pad note +21 toggles it, a scene recalls
  COSMOS but not the mute; (8) the CSM programs 156–161 after BHL, each plays COSMOS, finite, unclipped; a program
  change sets Cosmos; project round trip; a 1.61 project loads every Cosmos parameter at default; (9) blocks 128 /
  37 / random bit-identical (< −80 dB), COSMOS on / off without click, CPU every layer ≤ ×1.25 (desktop).
- **1.62**: 385 parameters (schema 45), 162 programs (ordertest: + 6 CSM). rhythmtest's layout check accepts
  parameters after Step 16.
- **uitest.exe `<new.dll>`** (1.63 UI pack, build like flttest with `-Iframework -Iplugins/Nebula/src`; ~40 s):
  (1) Init Layer appended after Mute Cosmos (the last parameter, 385), default None, *Tap a layer*; (2) each of the
  six pads puts a changed setting of its layer back to the default and keeps the layer's switch / level (Texture:
  the file too), another layer's setting and Cutoff untouched, the pad row back to None, *Water reset* …; taps on
  layers at their defaults = bit-identical output; a program change leaves it at None; (3) live texts: Mute Water
  *Fading* → *On*, *Back in* → *Off* (Mute Fade 2 s); MUTATE / COLLAPSE pressed mid-bar with Quantize 1 Bar while
  playing say *Next bar*, then their own texts; (4) XY per family: XY X / XY Y texts of 15 programs (COS, WTR, GRN,
  TEX, SYM, PLS, ARP, SHM, FLT, MOV, BHL, four TOUR) name the expected destinations; TOUR Euclid Sky with XY X
  100 % sounds different; (5) six TOUR programs right after CSM Shortwave Ghosts (162–167, the last ones), each 6 s
  with the transport running: finite, peak < 0.95, level > −45 dB.
- **1.63**: 386 parameters (schema 45), 168 programs (ordertest: + 6 TOUR). bhtest: TOUR Black Hole plays Sparks
  70 %. The whole-suite loop of this night run passes `-` to every harness with `[<ref> | -]` in its usage plus
  ordertest, the DLL alone to the others, the 1.62 reference to regress / regressq / perftest, `quick` to soaktest.
- **skytest.exe `<new.dll>` [`<1.63 reference dll>`|`-`]** (1.64 extras, build like flttest with `-Iframework
  -Iplugins/Nebula/src`; ~7 s): (1) layout: 11 parameters appended after Init Layer (386–396: Mut Dir, Tide Time,
  Tide Bars, Endless, Endless Dir, Endless Time, Endless Mode, Satellite, Sat Pace, Sat Glide, Sat Range), defaults
  (all off) and value texts; 16 mod sources, *Tide* the last; (2) at rest (Endless / Satellite 0 with their other
  settings changed, Tide settings without a route, Mut Dir alone) bit for bit; (3) Endless: level near the Water
  stage, Rise / Fall move the bell an octave per Endless Time, Scale holds on key notes, no click at the octave
  wraps, deterministic; (4) Satellite: key notes (≥ 90 %), a new note every Sat Pace, Mute Stars mutes it, fades
  after the release; (5) Tide → Cutoff: 0 at the start, the largest change a quarter tide later; Tide Bars on the
  song position block-size independent; (6) Mut Dir: each direction leans its parameters, Darker / Brighter move the
  spectrum ≥ 10 dB apart, Lock Filter holds, MUT BACK undoes, Random = the 1.63 press (with the reference);
  (7) programs set Endless / Satellite / Tide and keep Mut Dir, scenes recall Endless but not Mut Dir, project round
  trip, a 1.63 project loads them at default; (8) blocks 128 / 37 / random < −80 dB, on / off without click, CPU
  both on ≤ ×1.25 (desktop).
- **1.64**: 397 parameters (schema 46), 16 mod sources (Tide appended). The whole-suite loop of this night run is
  the 1.63 one with the 1.63 reference for regress / regressq / perftest.
- **brasstest.exe `<new.dll>` [`<1.64 reference dll>`|`-`] [`<scalar dll>`|`-`] [`cpu`]** (1.65 brass voice, build
  like flttest with `-Iframework -Iplugins/Nebula/src`; ~10 s, with `cpu` ~1 min): (1) layout: 9 parameters appended
  after Sat Range (397–405: Sub Shape, Flt Env Amt / Atk / Fall / Sus, Env Bite, Vel Bright, Key Track, VLFO Delay),
  defaults (all off) and value texts; Flt Mode ends with *LP24 Warm*, Press / Wheel Dest end with *POWER* (the
  mod-slot lists do not); (2) at rest (envelope times / Sus / Bite with Amt 0, VLFO Delay without a route, POWER at
  depth 0 with pressure, POWER 100 % without pressure, Key Track on a lone note 60) bit for bit; (3) Sub Shape
  Parabola: the sub's 3rd harmonic near −28 dB (Sine below −45 dB), the same fundamental; (4) filter envelope: +3 oct
  opens a dark filter at the attack and falls back to Sus, Sus 50 % holds it open and the release closes it, −3 oct
  closes an open one, Env Bite a flash right after the peak (gone later); (5) Vel Bright: velocity 127 ≥ 6 dB
  brighter than 30 only with it; (6) Key Track: note 84 brighter, note 36 darker; (7) LP24 Warm vs LP at 1 kHz:
  ≥ 15 dB less at 4 kHz, pass band within 2 dB, finite at Resonance 85 %, LP ↔ Warm without click; (8) VLFO Delay
  1 s: the Vox LFO → Pitch vibrato (zero-crossing pitch of the sub) almost absent in the first 0.2 s, full after;
  (9) POWER by pressure and by the wheel: brighter and louder, a negative depth darker; (10) program change, scene,
  project round trip, a 1.64 project loads them at default (with the reference); (11) everything on: blocks 128 /
  37 / random < −80 dB; with a `-DNEBULA_SCALAR` build (`tools/build.py <copy of the project> --target native
  --define NEBULA_SCALAR=1`, renamed) the scalar path (arm32) renders what the vector path renders; `cpu`: LP24 Warm,
  filter envelope, everything on, Parabola sub against plain Init (8 notes, 10 s, best of `BENCH_CPU` = 7
  interleaved rounds, pinned to CPU 2), loose bounds (×1.5 / ×1.5 / ×1.7) on both builds.
- **1.65**: 406 parameters (schema 47). Flt Mode has 6 choices (flttest: `kModes`; tgttest reads it × 5), Press /
  Wheel Dest 42 (gaptest: `nDst + 1` for Press Dest; the mod-slot lists keep 41). A DLL copied
  outside its project finds no `Content/`: set `MPC_PLUGIN_FOLDER` to the project folder for reference DLLs kept
  elsewhere (regress / regressq then compare the texture programs too).
- **efxtest.exe `<new.dll>` [`<1.65 reference dll>`|`-`] [`<scalar dll>`|`-`] [`cpu`]** (1.66 effects, build like
  brasstest with `-Iframework -Iplugins/Nebula/src`; ~20 s, with `cpu` ~2 min): (1) layout: 3 parameters appended
  after VLFO Delay (406–408: Dly Mode, Dly Sat, Ens Mode), defaults and value texts, Rev Mode ends with *Vast* (its
  text *Vast: endless*); (2) at rest bit for bit: the three at default set explicitly, Ping-Pong / Sat with Dly Mix 0,
  Vintage with Ensemble 0, Vast with Rev Mix 0; (3) Ping-Pong 300 ms: echo 1 left at 300 ms, echo 2 right at 750 ms,
  echo 3 left at 1050 ms (≥ 15 dB apart, nothing on the right in between), Stereo's first echo on both sides; Dly
  Sync 1/4 at 120 BPM: left 500 ms, right 1250 ms (the burst waits 2 s first: Dly Time glides with a 250 ms time
  constant); (4) Stereo ↔ Ping-Pong and Dly Sat 0 ↔ 100 % while the echoes ring: no click (largest step after a
  switch ≤ 1.5 × before); (5) Dly Sat: the 3rd repeat of a pure sub tone gets a 2nd harmonic (> −40 dB; clean
  < −55 dB), a saw burst's repeats lose ≥ 3 dB in 2–8 kHz, feedback 95 % + Sat 100 % + Ping-Pong for 20 s finite and
  bounded; (6) Ens Mode Vintage: same level, darker top, no click; (7) Rev Mode Vast: T60 through the plugin
  (Schroeder T30) at Rev Size 100 % for Classic / Lush / Vast (26–34 s each, Vast ≥ Classic), Vast ≥ 1.3 × Lush at
  50 % and ≥ 2 × at 0 %; level of a held broadband drone (the Noise oscillator) within 1.5 dB of Lush (a 3-note
  chord is printed only: pure tones fall on or between the modes, any two modes differ by several dB); Classic ↔
  Vast and Lush ↔ Vast without click; Freeze holds Vast; switching to Vast while frozen is bit for bit until the
  release; Spectral Freeze, Quality Eco and 60 s at Size / Shimmer / Bloom 100 % finite, bounded; (8) program
  change (Init: Stereo / Off / Normal / Classic), scene recall, project round trip, a 1.65 project loads them at
  default and a 1.65 scene with Rev Mode Lush recalls Lush (with the reference); (9) everything on: blocks 128 / 37 /
  random < −80 dB; the scalar build (arm32 path) within −80 dB of the vector one; `cpu`: Lush, Vast, Ping-Pong + Sat,
  Sat, Ping-Pong alone, Vintage, everything against plain Init (8 notes, 10 s, best of `BENCH_REPS` = 7 interleaved
  rounds, pinned to CPU `BENCH_CPU` = 2), loose bounds (Vast ≤ ×1.4 Lush, Ping-Pong + Sat / Vintage ≤ ×1.3, everything ≤ ×1.7) on both builds.
- **1.66**: 409 parameters (schema 48). Rev Mode has 3 choices (Classic / Lush / Vast): a scene stores it
  normalised, so a scene saved before schema 48 converts it on load (Lush stays Lush; MUTATE never changes Rev
  Mode, so its history holds none); the capture hash reads it as its index. Nebula FX shares `NebulaFx.h`: fxregress against the previous FX build stays
  bit-identical (the new options are never called there and its buffers keep their sizes).
- **citytest.exe `<new.dll>` [`<1.66 reference dll>`|`-`] [`<scalar dll>`|`-`] [`cpu`] [`wav <folder>`]** (1.67 City,
  build like efxtest; ~1 min, with `cpu` ~4 min): (1) layout: 9 parameters appended after Ens Mode (409–417: CITY,
  City Level, City Scene, City Tone, Event Rate, Event Mix, Distance, City Width, Mute City), defaults and value
  texts, Init Layer ends with City; (2) every City setting with CITY off: bit for bit; (3) each City Scene alone adds
  sound (> −45 dB re the drone), finite, unclipped, the seven differ (≥ 3 dB in some band), the default within 8 dB
  of the Water stage, two runs equal; (4) events: Event Rate 0 adds nothing; at 100 every part of Event Mix (Metal,
  Sparks, Fire, Alarm) adds sound; Event Rate 100 ≥ 3 dB over 30 (Sparks); (5) Holo Hum on the root at Cosmos Key
  100, on the 50 Hz mains at 0; (6) Distance Far ≥ 10 dB darker than Close, City Tone 100 ≥ 6 dB brighter than 0,
  City Width 0 mono (side ≥ 25 dB below Width 100: the difference of two renders also carries the tape stage);
  (7) ≥ 40 dB down 8 s after the release; (8) Mute City fades without click, a scene recalls CITY but not Mute City,
  Init Layer City resets the City (CITY, City Level kept); (9) program change (Init: Off), project round trip, a 1.66
  project loads City at its defaults (with the reference), MUTATE Mut Dir Darker leans City Tone only while CITY is
  on; (10) every scene with events: blocks 128 / 37 / random < −80 dB, the scalar build within −80 dB of the vector
  one, CITY on / off and a scene change without click; `cpu`: each scene, Traffic + events, Crowd + events Far
  against plain Init (8 notes, 10 s, best of `BENCH_REPS` = 7 interleaved rounds, pinned to `BENCH_CPU` = 2), ≤ ×1.3
  on both builds. `wav <folder>`: 12 s of each bed and 30 s of each event alone (the render minus the same render
  without them), Close / Far, and Init with the City defaults, to listen to.
- **1.67**: 418 parameters (schema 49). Init Layer has 8 choices (+ City): uitest sets it by index of 8. ARP is now
  ARP CITY (skins `bg_arpcity.jpg`). efxtest / brasstest check their parameters with `>=` (City follows them).
- **dsttest.exe `<new.dll>` [`<1.67 reference dll>`|`-`] [`<scalar dll>`|`-`] [`cpu`] [`ear`] [`wav <folder>`]** (1.68
  DST programs and destinations, build like citytest; ~2 min, with the reference, the scalar build and `cpu` ~6 min):
  (1) layout: still 418 parameters; Mod / Mac / Press / Wheel Dest have 49 choices, POWER at 41 in all of them, then
  Amp Atk, Amp Rel, FEnv Atk, Drive, City Lvl, Evt Rate, Distance; the 12 DST programs right after TOUR (168–179);
  (2) at rest bit for bit: a macro at 0 or an LFO route at depth 0 to each new destination, a City route with CITY off
  (Start Here and a DST program); (3) each destination does what it says (POWER from a macro and an LFO slot, a slower /
  faster attack, a longer tail, a later filter envelope, Drive = the knob at +60 %, the City louder, events from Event
  Rate 0, a negative Distance brighter) and the macro value texts; (4) every DST program: the brass voice, Ping-Pong,
  Ens Vintage, Rev Vast, CITY, WATER Rain, Press Dest 1 POWER, macros Swell / Water / Power / City, XY Swell / Water;
  12 s finite, no subnormal, peak < 0.9, level within 3 dB of the family's median; each macro and XY at 100 % moves
  the sound; the tail falls 50 dB within 30 s; (5) blocks 128 / 37 / random < −80 dB with every macro and XY moved;
  (6) project round trip; with the reference: a 1.67 project keeps its routes, a 1.67 scene (normalised over 41 / 42
  choices) recalls Shm Mode / Horizon / POWER; (7) the scalar build within −80 dB of the vector one. `cpu`: each DST
  program against Start Here (3-note chord, 10 s, best of 7 interleaved rounds, pinned), ≤ ×3 on both builds. `ear`:
  only (1) and the program table (6 bands, side / mid, City and Water share, tail time). `wav <folder>`: one render
  per program (chord 14 s, release 8 s) at its real level.
- **1.68**: still 418 parameters (schema 50); the destination lists have 49 choices (Press / Wheel 42 → 49, POWER
  still 41) and there are 180 programs. gaptest, macrotest, srctest, srccaptest, xytest, ordertest, bintest, reartest,
  bhtest, tgttest and brasstest count 49 choices; ordertest 180 programs (DST, like TOUR, has no Init); uitest: 12 DST
  after the six TOUR; xytest: DST's X is Swell (Amp Atk / Amp Rel / FEnv Atk), Y Water.
- **cosdtest.exe `<new.dll>` [`<1.68 reference dll>`|`-`] [`<scalar dll>`|`-`] [`cpu`]** (1.69 Cosmos destinations,
  build like dsttest; ~3 min, with `cpu` ~6 min): (1) layout: still 418 parameters; Mod / Mac / Press / Wheel Dest have
  56 choices, Distance 48, then Cos Lvl, Whistler, Mag Chor, Pulsar, Cos Hiss, Static, Cos Tone (49–55), POWER still 41;
  (2) at rest bit for bit: a macro at 0 and an XY X route (pad at rest) to each new destination, and with COSMOS off a
  macro at 100 to each; with the reference: the six CSM programs and TOUR Cosmos Radio (new XY routes) render the 1.68
  output; (3) each destination works, measured on the Cosmos part (the render minus the same render with COSMOS off):
  Cos Lvl 30 → 90 % ≥ +7 dB, each layer from a knob at 0 ≥ 20 dB over the knob alone, a Pulsar route plays the Euc
  Pulsar pattern, a negative Cos Hiss route ≥ 10 dB down, Cos Tone +100 ≥ 2 × the high-pass energy share of −100;
  macro value texts (Cosmos / Whistle / Chirps / Pulsar / Hiss / Static / Glow, Dim); (4) smoothing: Macro 1 → Cos Lvl
  jumped 0 → 100 % with the reverb, echo and ensemble off: the gain (2 ms windows, the jump render over the render
  without it) climbs ≤ 1 dB per window and reaches +8 dB within 0.3 s; a Cos Tone route jumped −100 → +100 %: largest
  sample step ≤ 1.5 × the second before; (5) XY texts of the CSM programs and TOUR Cosmos Radio (*Whistle*, *Chirps*,
  else *Glow*; Y *Reverb*), XY X 100 % changes each; (6) blocks 128 / 37 / random < −80 dB with Cosmos routes
  moving; (7) project round trip; with the reference: a 1.68 scene (normalised over 49) recalls Distance / City Lvl /
  POWER, a 1.68 project keeps its routes and a 1.68 CSM project its own XY (*Bright*); (8) the scalar build within
  −80 dB. `cpu`: Start Here with an LFO → Cos Lvl route while COSMOS is off (≤ ×1.03) and CSM Pulsar Clock with every
  Cosmos destination modulated (≤ ×1.10), vector and scalar builds.
- **1.71 dsttest**: 15 DST programs (168–182), no CITY / WATER, macros Swell / Reverb / Power / Echo, XY Swell /
  Reverb; the Swell attack window is 50 ms on programs with Amp Attack < 100 ms; random blocks < −75 dB (POWER's drive /
  ensemble share is read per block since 1.65). skyprogtest: SKY 183–190; with the reference every program except
  DST, found by name, bit for bit; ordertest 191 programs; uitest 6 TOUR + 15 DST + 8 SKY after CSM.
- **skyprogtest.exe `<new.dll>` [`<1.69 reference dll>`|`-`] [`wav <folder>`]** (1.70 SKY programs, build like
  dsttest; ~2 min, with the reference ~4 min): (1) 188 programs, the eight SKY programs 180–187 right after DST;
  (2) each runs its feature (Endless / Satellite / Tide routes) and no other; (3) the feature is heard: the render
  minus the same render with the feature off (Endless 0, Satellite 0, Tide routes at depth 0) ≥ −12 dB (Tide ≥ −20 dB);
  (4) 30 s finite, peak < 0.9, levels within 3 dB of the family median, the tail falls 40 dB within 30 s; (5) SKY Tide
  Swell: the 2–8 kHz share moves ≥ 3 dB over one 8-bar wave; (6) with the reference: programs 0–179 bit for bit.
  `wav <folder>`: one render per SKY program (chord 30 s, release 8 s). ordertest counts 188 programs.
- **1.69**: still 418 parameters (schema 51); the destination lists have 56 choices. gaptest, macrotest, srctest,
  srccaptest, xytest, ordertest, bintest, reartest, bhtest, tgttest, brasstest and dsttest count 56; xytest: the CSM
  programs and TOUR Cosmos Radio route X to Whistler, Mag Chor or Cos Tone.
- **soundstest.exe `<new.dll>` [`<1.72 reference dll>`|`-`]** (1.73 SOUNDS page, build with `-Iframework
  -Iplugins/Nebula/src`; a few seconds): every factory program on the page once, names all different; every button
  loads its program with the values of the MPC's list; browsing is bit for bit silent in the sound; the ends of a list;
  the MPC's list and the set list move the page; Seamless, Quantize (*Next:*); projects of 1.73 and (reference) 1.72 (1.79: a 1.74+ project opens the page it was
  saved on, a 1.72 one its program's page).
- **duotest.exe [`cpu`] [`<older dll> ...`]** (1.74-1.77 DUO, with duobed.h; the plugin is built in, build with `-Iframework
  -Iplugins/Nebula/src`; about a minute, longer with `cpu`): starting; Left Hand, Pads, Auto and the pairs; voicings in 12
  keys and six scales; pedal, glide, Drama, Make Room; what stops the BED; block sizes; no allocation on the audio thread;
  all 191 programs as a BED (levels to duo_levels.txt). 1.77: SET AS BED against the same drone left alone, EDIT and every
  value of both sounds, NEW CHORD, notes and programs chosen while SET works, save / load of both sounds, presets into one
  engine, host calls from another thread. With older DLLs: their projects open and sound the same. `cpu`: DUO off / on.
- **1.74**: 433 parameters (schema 52). soundstest accepts more than 421.
- **1.75**: 436 parameters (schema 53).
- **extest.exe `<new.dll>` [`<1.75 reference dll>`|`-`] [`levels`]** (1.76 modulation examples, build like duotest; about a
  minute): every example on every program takes a free slot 1-6 and a free LFO and nothing else, slots 7 / 8 untouched,
  OFF puts back every bit; KEEP, no room, MUTATE, scenes, Seamless, Morph, project round trip, a 1.75 project and scene,
  480 taps without a click (against the same render without taps), block sizes, DUO, the Volume destination. `levels`:
  how far each example moves the sound on all programs and whether the mean level shifts (a table, ~10 min).
- **1.77**: 444 parameters (schema 55). DUO on is no longer bit for bit 1.74 (one output stage for both engines).
- **1.76**: 439 parameters (schema 54); the destination lists have 57 choices, and the tests that set one count 57.
- **nortest.exe `<new.dll>` [`<1.77 reference dll>`|`-`] [`cpu`] [`ear`] [`wav <folder>`]** (1.78 NOR programs, build like
  dsttest; ~3 min, with the reference ~5 min): (1) 201 programs, the ten NOR programs 191–200 right after SKY; (2) the family
  (Press Dest 1 POWER, macros Swell / Space / Power / Fall = Amp Atk / Rev Send / POWER / Horizon, XY X Amp Atk and Y
  Horizon (Rev Send on the sinking pads), Redshift −12, Sparks 0) and each program's own stage (WATER Rain + CITY, the
  Follow → Horizon routes, Amp Sustain 0 + Cross FM, the sax's Press Dest 2 Pitch, Pulse + Mono Bass); (3) 20 s chord +
  30 s release: finite, no subnormal, peak < 0.9, the sustained programs within 3 dB of their median, tails −40 dB in 30 s;
  (4) Slow Descent / Last Ember, dry: in tune while a chord or a soft single note sounds (shift ≤ 15 ct vs Horizon 0), the
  pitch falls ≥ 2 st within 14 s of the release (log-spectrum shift 60–500 Hz; dry because the hall keeps the chord's own
  pitch ringing over the fall); (5) the struck sounds, dry, fall ≥ 15 dB by 6 s with the key held, Night Keys stops
  ≥ 30 dB within 1.5 s of the key going up; (6) Alley Sax: full pressure +15–40 ct; (7) the bass drones' 50 ms RMS swings
  ≥ 4 dB; (8) each macro and XY at 100 % changes the sound, Macro 4 / XY Y lower the pitch ≥ 2 st (the sinking pads' Macro 4 reaches the horizon, a whole octave, which the
  shift estimator cannot see: there the energy centroid); (9) with the reference:
  every reference program, by name and at the same number, bit for bit. `ear`: the tables only; `cpu`: each NOR program
  against Start Here and DST Colony Brass; `wav <folder>`: one render per program. ordertest 201 programs (NOR has no
  Init), skyprogtest 201, uitest 6 + 15 + 8 + 10 after CSM.
- **loudtest** 1.78: `pre=<s>` renders that much silence before the chord (not measured), so the Master's glide has settled
  before a fast attack; the struck NOR programs are matched with `secs=8 from=0 pre=3` (their ST max, see
  loudness-1.51.md).
- **1.78 other tests**: bhtest NOR Sparks 0 %; graintest / stringtest skip the struck NOR sounds in the held-chord level
  match; ordertest measures their all-macros rise against the strike (0–1 s); xytest knows NOR (X Swell, Y Horizon or Rev
  Send); soundstest: Brass has two pages (no type has one any more), the 1.72 project's Fav 1–8 compared by name.
- **Refactor safety net (1.78.1, engine refactor phase R0; plan in `design/claude/plan-refactor-engines.md`).** Every
  phase of the refactor must leave these bit for bit / byte for byte against the commit before it (reference built in a
  temporary worktree as above, under another file name, kept in `build/native/` beside `Content/`), plain and with both
  DLLs built with `-mcpu=x86_64_v3` (FMA). Run each new harness reference against itself (a copy under another name) once
  when it changes: they pass that way at 1.78.0.
  - **regress** renders every program of the reference (was the 148 of 1.47; the first 148 still by their 1.47 names,
    the ones appended since 1.48 by number): 201 x blocks 128 / 37. regressq already took every program.
  - **scenregress.exe `<reference.dll>` `<new.dll>` [`all`] [`plan=<0|1|2>`] [`prog=<a>-<b>`] [`verbose`]** (build like
    lushtest, `-Iplugins/Nebula/src`; ~1.5 min, `all` ~20 min): the scripted performance of **`scenario.h`**, about 40 s per
    program: chord with bend / wheel / pressure, HOLD with notes added, the XY pad moved, two scenes stored and glided
    between, JOURNEY, transport at 118 BPM with bar Quantize (a scene tap, MUTATE with and without Harm, MUT BACK / FWD),
    every layer on and each mute in turn, Program Morph, the rhythm section, Horizon + COLLAPSE, Safety, FADE OUT and back,
    Swell In, a Seamless program change with notes held, a Set List favourite, 24 seeded random parameter jumps, RELEASE
    and the tail. Plus the looper (a take over the bar line, played reversed / slower / grained) and DUO (the BED made
    while playing, both hands, EDIT to the BED and back, off) on three programs. Both builds must agree on the audio, on
    every parameter's value and on the project chunk at 14 checkpoints. Default: every 9th program (23) x blocks 128 /
    seeded random 1..512, looper and DUO x blocks 128 / 37 / random (64 runs); `all`: every program x the three plans.
    Deterministic by design: seeded block sizes, CPU Guard Off and never jumped (it reads the clock), the two worker
    thread jobs (take buffer, DUO's BED) waited for without rendering, a sleep after EDIT (its 80 ms guard); the random
    jumps skip Master, CPU Guard, the looper, DUO and the BED parameters. `verbose` prints per checkpoint the level, how
    many parameters changed and the status texts (Scene, JOURNEY, HOLD, Loop, DUO, EDIT, Morph): the evidence that each
    part of the script really runs.
  - **stateregress.exe `<reference.dll>` `<new.dll>` [`<older nebula dll>` ...]** (build like scenregress; ~2.5 min with three
    older DLLs): (1) every factory program before any audio: the reference's project loaded by the new build and saved
    again = the same bytes, the new build saves the program as the reference does, and the other way round; both loaded
    instances then play a chord bit-identically and save the same after it; (2) played projects saved by the reference
    (the scenario script on every 9th program, the looper with a take, DUO with the BED playing): loaded into a fresh
    reference and a fresh new build, saved again = new and reference alike and = the project loaded (DUO: stable after
    one load, see below), then the same audio and the same chunk after it; (3) each older DLL's projects (every 4th
    program, six with 40 seeded random parameter values after 0.5 s of audio) load into both builds alike: same chunk,
    same audio, same chunk after it. R0 run: `nebula_ref170.dll` (1.70.0), `nebula_ref175.dll` (1.75.0) and
    `nebula_ref1771.dll` (1.77.1) as the older versions.
  - **`REGRESS_SKIP=id,id,...`** (1.79, scenregress and stateregress, scenario.h): the project chunks are recorded and
    compared without those parameters' entries, and the new build may have more parameters than the reference (an
    appended one; the checkpoints then compare the reference's count). 1.79.0 vs 1.78.12: `REGRESS_SKIP=chordpad`
    (the appended Chord Pad), and for stateregress also `sndtype,sndpage,sound`: a chunk saved right after a load,
    before any audio, still holds the SOUNDS page it was saved with (1.79 keeps it on a project load; 1.78 moved it to
    the program's type). The scene blocks in the NEBX extra hold one float per parameter, so they are trimmed to the
    reference's count (`REGRESS_SCENE_PARAMS=444`, set with the skip); DUO's nested BED chunk is stripped the same way.
    Audio is compared as always. Result for 1.79.0: scenregress and stateregress PASS, plain and FMA.
    1.80.0 vs 1.79.0: `REGRESS_SKIP=ppratio REGRESS_SCENE_PARAMS=445 REGRESS_DEST=57,64 REGRESS_SCHEMA=55,56`.
  - **`REGRESS_DEST=r,n`** (1.80, needs `REGRESS_SCENE_PARAMS`): the destination list grew from r to n choices, so
    every destination's normalised value moved (choice k: k/(r-1) before, k/(n-1) now). The 24 destination parameters
    (ids with `dst`, names with ` Dest`) are compared as choice numbers: in the chunk entries (normalised := plain), in
    the scene blocks, in the MUTATE history of the NEBX state and in the checkpoint values; the random jumps write the
    same choice, round(v*(r-1)), to both builds. "PP Ratio" joins the jumps' skip list (appended last).
    **`REGRESS_SCHEMA=r,n`**: the NEBX schema word n of the new build is compared as r. A chunk difference is
    reported with the checkpoint and the first differing byte.
- **f180test.exe `<nebula.dll>` `[<1.79 nebula_ref.dll> | -]`** (1.80; `$Z c++ -O2 -std=c++17 -Iframework
  -Iplugins/Nebula/src plugins/Nebula/tests/f180test.cpp`; ~1 min): the seven destinations appended after Volume (64
  choices in the four lists, names, macro texts), a macro at 0 routed to each = bit for bit no route, each changes the
  sound, LFOs switching Dly Mode / Ens Mode / Rev Mode / City Scene without a click (largest sample step of the routed
  render within 1.5 x that of the renders with the knob at each mode, the efxtest detector), PP Ratio (texts, snapping,
  the right echo PP Ratio x Dly Time after the left one), MUTATE over the Cosmos (moves key / width / tone / sounding
  voices, never a voice at 0 or Cosmos Level, COSMOS off and Lock FX keep it, every other parameter as with COSMOS off,
  Mut Dir Livelier), blocks 128 / 37, projects (round trip; with the 1.79 reference: PP Ratio 2:3, a 1.79 scene's
  Volume / Cos Tone destinations read over 57 choices, Ping-Pong 2:3 = 1.79 bit for bit).
  The tests that set destinations by index were moved to the 64-choice list (bhtest, bintest, brasstest, cosdtest,
  dsttest, extest, gaptest, macrotest, ordertest, reartest, srccaptest, srctest, tgttest, xytest); r2test's oldDest
  reference reads schemas 54 / 55 over 57 choices.
- **f181test.exe `[cpu]` `[wav <folder>]`** (1.81; compiled in: `$Z c++ -O2 -std=c++17 -Iframework
  -Iplugins/Nebula/src plugins/Nebula/tests/f181test.cpp`; ~2 min): 446 parameters as in 1.80, Chord Bars' five
  choices (Taps appended), 209 programs with ORB at 201-208; AutoWalk with 1-8 Bars = a copy of the 1.80 walk over
  100000 random ticks; Taps (chords stand still, NEW CHORD / Chord Pad step at once, wrap, a tapped pad stays until the
  next step, a step wakes a silent BED); Bars and Taps outside Auto keep NEW CHORD waiting for a chord; projects (NEW
  CHORD waiting comes back with DUO on, a schema-56 copy opens with it off, DUO off: off); ORB (lead on, Tide route and
  its destination, 20 s finite, peak, the lead and the Tide each change the sound, blocks 37 / 128 within -60 dB,
  -30 dB on Tidal Fall whose Black Hole follows a moving horizon once per block, levels within 3 dB). `cpu`: each ORB
  program against DST Colony Brass, at most x1.3. `wav`: one render per ORB program.
  1.81.0 vs 1.80.0 for scenregress / stateregress: `REGRESS_SCENE_PARAMS=446 REGRESS_SCHEMA=56,57
  REGRESS_PROGS=201,209 REGRESS_BARS=4,5`. **`REGRESS_PROGS=r,n`**: the program-list parameters (Morph Target, Fav 1-8,
  BED Sound) are compared as choice numbers like REGRESS_DEST's; with the same parameter count the new build is the one
  with n programs, and a scene block is the new build's when its NEBX schema word is. **`REGRESS_BARS=r,n`**: Chord Bars
  the same way. regress also renders the new build's programs past the reference's count (twice per block size:
  repeatable, finite, peak 1e-3 .. 1).
  - **snaptest.exe** `[verbose]` (engine refactor R1; build like scenregress, `-Iplugins/Nebula/src`; < 1 s): the parameter
    snapshot without the audio path (NebulaTypes.h included first, on its own; Nebula.cpp compiled in). The fill is pure
    and deterministic; each parameter's footprint (snapshot bytes that change between normalised 0 and 1) is disjoint
    from every other; the parameters outside the snapshot are exactly its `kNotInSnapshot` list (101 at 1.78.2, 83 at
    1.78.4: a later phase that moves a reader into the snapshot takes its parameters off the list); every byte the fill leaves alone is
    padding after a bool; the example on trial is read with get(); spot checks of named fields. `verbose` prints the
    parameters outside the snapshot.
  - **r2test.exe** (engine refactor R2; `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src
    plugins/Nebula/tests/r2test.cpp`; < 1 s): StateCodec, Mutator and ProgramBank on their own (their headers after the
    parameter ids only, no Nebula.cpp). StateWriter's little-endian bytes and the read helpers' clamps; the migration
    tables in schema order and range, `resetOlder()` = the 1.78.2 flag chain (same parameters, same order) for every
    schema 0..56, `loadDefaults()` and `oldDest()` = their 1.78.2 code; the Mutator on a fake parameter set:
    deterministic, Amt 0 changes nothing, Lock Osc keeps its family, MUT BACK / FWD restore the exact values, the last 8
    steps kept, save -> read -> adopt -> save byte-identical, damaged / cut history blocks rejected, the guard;
    `Mutator::hash` = `nebula::Sources::hash`; 201 programs with unique names, the pre-1.48 numbers distinct.
  - **r3test.exe** (engine refactor R3; `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src
    plugins/Nebula/tests/r3test.cpp`; ~2 s): the EffectsEngine (NebulaEffects.h, included first, no Nebula.cpp) on a
    deterministic noise bus. Not polymorphic; silence in = silence out; two engines give the same bits; a hard reset
    clears every line (silence after a loud run with long tails; a reset engine is not bit for bit a fresh one: the
    reverb starts its line lengths and pre-delay at its last settings, a new one at its constructor's); the output hook runs once per sample before the limiter, never with `bare`, and
    bare + `limit()` + soft clip = the whole chain bit for bit; Step Gate / Duck / Pulse / Mono Bass at 0 / Off leave the
    default bits whatever their other settings, and each stage switched on changes the output; mixes 0 and Drive 0 =
    Low Cut, Air and the DC blocker only (< 1e-5); a ring entry acts from its own 128-sample tick (blocks of 37); every
    setting at its maximum for 20 s, then frozen: finite, sounding, within the soft clip's bound. snaptest also checks
    the bus group (`fillBus()` = the bus part of `fillSnapshot()`).
  - **r4test.exe** (engine refactor R4; `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src
    plugins/Nebula/tests/r4test.cpp`; ~1 s): the LayerEngine (NebulaLayers.h, included first, no Nebula.cpp) on a
    deterministic noise bus. Not polymorphic; `forEachGenerator()` visits Water, Cosmos, Sky, City, Black Hole once each
    in that order; a prepared engine has every layer idle and idle layers leave the bus bit for bit (generators and
    inserts, stereo and mono); the loop hook runs once per `inserts()` call with the block's pointers, also in mono where
    the inserts are skipped; the hook sees the bus after Colour (= a Colour-only engine), and a hook that mutes with every
    insert on = Grain and Strings on silence (they come after it); each insert switched on changes the bus; two engines
    give the same bits, blocks of 37 = blocks of 128; the Black Hole ticked darkens the bus; every insert at its maximum
    on a loud bus for 20 s: finite.
  - **r5test.exe** (engine refactor R5; `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src
    plugins/Nebula/tests/r5test.cpp`; < 1 s): the LiveEngine (NebulaLive.h with LiveGlide and SoundsPage, after the
    parameter ids only, no Nebula.cpp) on a fake parameter set, through a fake port that counts what the engine asks of
    the rest of Nebula. Not polymorphic; the program set holds no live parameter and a scene recalled leaves them alone;
    at rest a tick writes nothing and asks for nothing, needs no pieces, the output stage off, every mute gain exactly 1;
    a scene glide (continuous values in between, a switch at half-way, the exact values at the end), Jump, a knob taking
    a parameter over, an edit showing Scene None; Quantize (the bar line from the transport, a favourite, COLLAPSE and
    MUTATE waiting for it, then firing on it); a mute fading in Mute Fade; FADE OUT silent after Fade Time, the notes let
    go once, back in 2 s; Safety bit for bit on a quiet signal, catching a loud one; Pad Notes and the CC Map's soft
    takeover; Swell In; the scene block saves -> reads -> saves byte for byte; two engines on a journey write the same
    values.
  - **r6test.exe** (engine refactor R6; `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src
    plugins/Nebula/tests/r6test.cpp`; < 1 s): the ModulationEngine (NebulaModulation.h with Evolution, after the
    parameter ids only, no Nebula.cpp) on snapshot structs filled by the test, through a fake port that counts what the
    engine asks of the rest of Nebula (pressure, DUO's BED, the Flyby settings). Not polymorphic; at rest every
    destination 0 (detune x1, width and gain 1), the Flyby settings never read; a macro route's slew (the first step
    exactly, the target exactly, advance = false snaps); the cutoff's 0.05 oct per tick; an LFO route, usesSource() /
    forEachRoute(); the Black Hole's dilate() on every clock and back; Express pressure into a destination and into
    POWER; Flyby: the settings read once when a pass starts (a knob turned during the pass changes nothing), the end at
    rest, a cut pass gliding out, dropRequests(); CAPTURE / RECALL: the LFO phases, the sources and the evolution clock
    back bit for bit, the output gliding over the jump, no RECALL without a capture; RE-EVOLVE (new generation and
    seed, the lanes glide); Evo Freeze; Orbit and Orbit Sync; Follow; hardReset(); the ModState / SrcState blocks pack
    -> read back bit for bit, bad values refused; two engines given the same calls give the same frames.
  - **r7test.exe** (engine refactor R7a; `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src
    plugins/Nebula/tests/r7test.cpp`; < 1 s): the VoiceEngine (NebulaVoiceEngine.h alone, no Nebula.cpp) through a
    fake port that starts and releases a voice's envelope and counts what the engine asks (HOLD, DUO's voice, the
    Voices limit). Not polymorphic; a note (gate, not held, velocity curve, pitch, order) and its note-off; the same
    note reuses its voice; the Voices limit and the steal order (releasing, then playing, then held); HOLD Normal,
    Latch (a new chord replaces the held one), Drone (a held note played again goes), Layer (capture, then notes over
    it); 4 held at most (the oldest goes with Hold Fade); the block-start edges (HOLD on / off, RELEASE, a repeat is
    not a press, the transport stopping keeps a drone and lets HOLD Normal go); the published held notes; the edges
    DUO's BED runs, resetHold / adoptHeld / handOver; Express (Press Curve, the loudest pad, pad up, All Notes Off
    clears the pressure, wheel, bend); a voice forced by the BED keeps its role, a solo note on it clears it; two
    engines given the same calls end the same (43 checks).
  - **r7b1test.exe** (engine refactor R7b1; `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src
    plugins/Nebula/tests/r7b1test.cpp`; < 1 s): the VoiceFilter (NebulaVoiceFilter.h included first and alone, then
    the VoiceEngine for its voices; no Nebula.cpp; the controls a VoiceControls filled by the test). Not polymorphic;
    a new filter and the settled plain low-pass are not extended; the shared low-pass = VoiceLP::coeffs, cached; a
    new mode crossfades over 15 ms, back to LP ends plain once settled, Flt FM is extended; the comb starts its lines
    from rest, its first echo one delay (sr / cutoff) later, another mode stops it; renderExt() in plain LP = the plain
    low-pass loop and the side-by-side run (NEBULA_SIMD: skipped in a scalar build) = renderExt() voice by voice
    (BP + filter 2 parallel + Flt FM, a crossfade to LP24 Warm), same bits; the filter envelope (attack with Bite,
    fall to Sustain, release); Key Track in voiceCut(), a still input makes no new coefficients; two filters given
    the same calls end the same; reset() (20 checks).
  - **r7b2test.exe** (engine refactor R7b2; `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src
    plugins/Nebula/tests/r7b2test.cpp`; < 1 s): the ChordProgression (NebulaVoiceProg.h included first and alone), the
    VoiceStrum and the VoiceSynth, with the VoiceEngine for the voices; no Nebula.cpp; the controls a VoiceControls,
    the rest of Nebula a test port. Not polymorphic; the progression at the root when new, I - IV on the free clock
    (+5 semitones), Parallel moves the layers with the drone, the glide, a pattern change restarts the free clock, Off
    glides back exactly; Diatonic keeps the layers, moves C to F and F to B, a voice's targets; Strum idle at 0, the
    Amt glide, Up / Down order; the Arp: Chance 0 plays nothing, Ratchet 100 % plays each step 3 times, the same
    calls end the same bits, another variation seed plays another pattern; the synthesis: snap(), reso(), setEnv(),
    no voice = no output, two notes sound and two engines render the same bits, released notes fall silent, the
    noise layer (silent at Noise 0 or with no note; the same bits from the same start) (26 checks).
  - **r8test.exe** (engine refactor R8a; `$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src
    plugins/Nebula/tests/r8test.cpp`; < 1 s): the CPU Guard's timing (CpuGuard, NebulaCpuGuard.h, included alone)
    with a test port and made-up block times; no plugin. Not polymorphic; idle while Off; no step before 0.5 s over
    the budget, one after; levels that cap nothing are skipped, never past kMax, nothing to cap = no step; steps back
    one level at a time, 4 s apart; a new setting starts unthinned; the back-off doubles (8 s) when it thins again
    soon after a step back; setScale(), follow() (DUO), reset() (15 checks).
  - Found by stateregress, 1.78.0 behaviour (not changed by the refactor): a project with DUO on, loaded and saved
    again, differs in 4 bytes near the end of the BED's own state (a float, about 0.73, comes back as `ff ff ff ff`); from
    then on it saves the same.
  - Reference DLLs of the refactor: `build/native/nebula_ref178.dll` (1.78.0, 255ee43, plain) and
    `nebula_ref178fma.dll` (the same with `-mcpu=x86_64_v3`, built with tools/build.py's native flags).
  - 2026-12-12, 1.78.1 (R0) vs 1.78.0: regress 201 x 2, regressq 1217, scenregress 64, stateregress 1607 checks (with 1.70.0 /
    1.75.0 / 1.77.1 projects), plain and FMA: all PASS; bench (BENCH_CPU=2, best of 5) new / reference <= 1.005.
