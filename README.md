# Nebula FX

The Nebula space as an insert effect for any MPC track, by KD: tape, ensemble, delay and the
shimmer reverb (Classic / Lush, Shim Intvl, Bloom, Freeze) of the Nebula drone machine, moved
slowly by Nebula's evolution engine (Evo Depth / Speed or tempo-synced Evo Div, Orbit, CAPTURE /
RECALL / RE-EVOLVE).

**Status: 1.3.0 (21 programs, evolution tempo sync, 1.3 Program Morph; Morph 0 = the 1.2.1 sound
bit for bit). Desktop tests pass (build, validate, host simulator, fxtest, fxsynctest, fxregress,
morphtest). 1.0.0 passed the hardware tests on an MPC Live III; the 1.1 programs, 1.2 Evo Sync,
1.2.1 and 1.3 Morph are not yet tested there.**

## Install (Nebula FX and Nebula)
1. MPC OS **3.10.1 or later**.
2. On the MPC: **Preferences → Enhancements (Beta) → Enable Enhancements** and
   **External Plugin Support**.
3. Copy `build/KD - VST - Nebula FX/` (the effect) and, if you want the instrument too,
   `plugins/Nebula/build/KD - VST - Nebula/` into a folder named **`VST2 Plugins`** on an MPC
   drive (SD card, USB drive or internal drive). Each plugin is its own folder; keep the names.
4. Nebula FX: in an insert effect slot choose **KD → Nebula FX**. Nebula: on a plugin track choose **External Plugins → KD → Nebula**.

Effects receive no MIDI on the MPC: everything in Nebula FX is a parameter, so it is played with
the Q-Links, the touch screen or track automation. Freeze is a latch switch.

## Signal flow
```
in ─┬──────────────────────────────────────────────────────────── dry ──┐
    └─ Input → Low Cut → Air → Tape → DC block → Wow → Ensemble → Delay  │
       → Shimmer reverb (Classic/Lush + Freeze) → Width → DC block ─ wet ─┴─ Dry/Wet
                                         → Output → limiter (−1.5 dBFS) → safety clip
```
- **Dry/Wet** blends your untouched input with the whole chain. At 0 % the input passes through
  bit-exactly (below the limiter threshold). The stages inside the chain have their own mixes
  (Rev Mix, Dly Mix, Ens Mix), exactly as on Nebula's bus.
- **Input** drives the chain (and the tape); **Output** is the master level (parameter 0).

## Pages and Q-Links (6 pages on 5 function keys)
| Page | Columns (Q-Link groups of four, top to bottom) |
|---|---|
| MAIN | Rev Mix · Size · Bloom · Freeze / Shimmer · Air · Low Cut · Tape Drive / Dly Mix · Dly Fdbk · Ens Mix · Input / Evo Depth · Evo Speed · Dry/Wet · Output |
| MORPH (1.3: press MAIN again) | Morph · Morph Target |
| SPACE | Rev Mix · Size · Rev Pre · Rev Damp / Shimmer · Bloom · Shim Intvl (Lush) · Rev Mode / Freeze · Width |
| ECHO | Dly Mix · Dly Fdbk · Dly Tone / Dly Sync · Dly Div (sync) or Dly Time (free) / Ens Mix · Ens Depth |
| TAPE | Tape Drive · Wow · Input · Output / Low Cut · Air · Width · Dry/Wet / Quality |
| EVOLVE | Evo Depth · Evo Speed (Sync Off) · Randomness · Variation / CAPTURE · RECALL · RE-EVOLVE · Evo Freeze / Orbit · Orbit Len / Evo Sync · Evo Div (Sync On) |

The skin (1.0.1) uses Nebula's design: nebula background, a glass panel with a caption per
Q-Link column, planet knobs, glowing faders, pads for buttons, segment buttons and value boxes
(`make_skins.py`, built by `plugins/Nebula/skin_build.py` / `skin_art.py`). Since 1.0.2 it
weighs about 3.3 MB instead of 9.1 MB with the same look (65-frame near-lossless strips, JPEG
backgrounds; see Nebula's README, Build).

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
| 38 | Morph Target | the 21 program names | Nebula Space | 1.3: the program Morph moves towards (B) |
| 39 | Morph | 0–100 % | 0 % | 1.3: from your settings (A) to the target program (B); 0 = off |

Parameter ids and order are permanent (projects store them); new ones will be appended.

## Program Morph (1.3, MORPH page)
**Morph Target** picks a factory program (B); **Morph** moves the effect from your current
settings (A, the values on screen) towards it: 0 % = A (exactly the 1.2.1 sound), 100 % = B (the
same as selecting B with your discrete settings kept; measured bit for bit). Morph never writes
parameters, so the knobs keep showing A and stay editable while morphing.
- Morphed (in their own domain: Low Cut, Dly Time, Dly Tone in log space): Output, Dry/Wet,
  Input, Rev Mix, Size, Shimmer, Bloom, Dly Mix, Dly Fdbk, Ens Mix, Tape Drive, Evo Depth, Evo
  Speed, Air, Low Cut, Rev Pre, Rev Damp, Dly Time, Dly Tone, Ens Depth, Wow, Width, Randomness,
  Variation. Not morphed (stay A): Freeze, Rev Mode, Shim Intvl, Dly Sync, Dly Div, Orbit, Orbit
  Len, Evo Freeze, the buttons, Quality, Evo Sync, Evo Div.
- Morph glides (0 → 100 % in 0.5 s) and is applied on the 128-sample control grid, so a fast
  Q-Link turn never clicks and the output does not depend on the MPC's block size (bit for bit);
  a new Morph Target while morphing crossfades in 0.5 s.
- Not part of the programs (a program change keeps Morph and its target); saved with the
  project; projects saved before 1.3 load Morph 0. Not a Program Mode Q-Link (those stay
  parameters 0–15). CPU: about +1 % of the effect's own load while Morph is above 0.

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

## Programs (21)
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

Programs set parameters 0–31: they never press CAPTURE / RECALL / RE-EVOLVE and keep the
instance's Quality and Evo Sync / Evo Div; every program starts with Freeze off (the "frozen" programs are set up so
that pressing Freeze holds a big tail). MASTER programs keep Dry/Wet ≤ 25 %.

**Levels.** The new programs are level-matched with Output trims (−6.5 … +1.7 dB) to Nebula Space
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

1.2.1 needs less CPU than 1.2.0 with exactly the same output (bit for bit, every program and
Quality mode): mean of the programs −2 % Eco, −17 % Normal, −25 % High (see PROGRESS.md). Eco
(Classic reverb) is still the cheapest mode; High now costs only ~10 % more than Normal.

## Latency
None reported to the host. Quality High adds 31 samples (0.7 ms) on the wet path; the dry path
is delayed by the same amount while High is on, so Dry/Wet stays phase-aligned.

## Not implemented
Nebula's synth engine, moods, mod matrix, Constellation and Colour (instrument only). No input
meter (the SDK has no meter widget). Hardware behaviour not yet verified (see PROGRESS.md).

## Build and test
```
python tools/build.py plugins/NebulaFX
.sdk-tools/host_sim plugins/NebulaFX/build/native/nebula-fx.dll test --wav plugins/NebulaFX/build/test.wav
zig c++ -O2 -std=c++17 -Iframework plugins/NebulaFX/tests/fxtest.cpp -o <tmp>/fxtest.exe
<tmp>/fxtest.exe plugins/NebulaFX/build/native/nebula-fx.dll          (add "levels" for section 7 only)
zig c++ -O2 -std=c++17 -Iframework -Iplugins/NebulaFX/src plugins/NebulaFX/tests/fxsynctest.cpp -o <tmp>/fxsynctest.exe
<tmp>/fxsynctest.exe                                                   (plugin built in, ~10 s)
zig c++ -O2 -std=c++17 -Iframework plugins/NebulaFX/tests/fxregress.cpp -o <tmp>/fxregress.exe
<tmp>/fxregress.exe <reference.dll> <new.dll>                          (~90 s)
zig c++ -O2 -std=c++17 -Iframework plugins/NebulaFX/tests/fxbench.cpp -o <tmp>/fxbench.exe
<tmp>/fxbench.exe <nebula-fx.dll> [reps] [other.dll]                  (CPU table, ~40 s)
```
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
build once, run `python plugins/NebulaFX/make_skins.py`, build again.

The source includes Nebula's DSP headers from `plugins/Nebula/src` (relative include), so build
it from this repository with the zig toolchain. Changes to those headers must keep Nebula
bit-exact (`plugins/Nebula/tests`).

## Credits and licences
All DSP is original code by KD (MIT), shared with Nebula: Householder FDN (Jot 1991, Stautner &
Puckette 1982), Schroeder allpass diffusers (Schroeder 1962), delay-line pitch shifters,
polyphase halfband FIR (Kaiser window), "lowbias32" hash constants by Chris Wellons (public
domain). Built on the MPC Plugin SDK framework (MIT, inMusic).
