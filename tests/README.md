# Nebula test harnesses (desktop, no MPC needed)

Compiled with the SDK's zig, run against `build/native/nebula.dll` (Windows).

```
Z=.sdk-tools/zigenv/Lib/site-packages/ziglang/zig.exe
$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/regress.cpp -o <tmp>/regress.exe
$Z c++ -O2 -std=c++17 -Iframework plugins/Nebula/tests/exprtest.cpp -o <tmp>/exprtest.exe
$Z c++ -O2 -std=c++17 -Iframework -Iplugins/Nebula/src plugins/Nebula/tests/lushtest.cpp -o <tmp>/lushtest.exe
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

Keep harnesses here; never put build outputs in this folder.
