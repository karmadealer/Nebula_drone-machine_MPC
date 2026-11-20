# Nebula test harnesses (desktop, no MPC needed)

Compiled with the SDK's zig, run against `build/native/nebula.dll` (Windows).

```
Z=.sdk-tools/zigenv/Lib/site-packages/ziglang/zig.exe
$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/regress.cpp -o <tmp>/regress.exe
$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/exprtest.cpp -o <tmp>/exprtest.exe
$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/lushtest.cpp -o <tmp>/lushtest.exe
$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/qualtest.cpp -o <tmp>/qualtest.exe
$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/coltest.cpp -o <tmp>/coltest.exe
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

Keep harnesses here; never put build outputs in this folder.
