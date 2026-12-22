# Nebula — architecture

Nebula is one `mpc::Plugin` (`src/Nebula.cpp`) that owns a set of engines. Each engine is a real class in its own
header; Nebula reads the host, fills the parameter snapshot, and calls the engines in a fixed order. The engine
refactor (1.78.1–1.78.12, plan in `design/claude/plan-refactor-engines.md`) built this layout without changing a
single sample of the sound or a byte of the project format.

```
Nebula (mpc::Plugin)     host calls, life cycle, the render order          Nebula.cpp, NebulaVoices.h (render)
 ├─ ParamSnapshot        read once per block (the only getInt/getBool)    NebulaParams.h, NebulaTypes.h
 ├─ ProgramBank          factory programs (data) + Mutator                NebulaPrograms.h, NebulaProgramBank.h,
 │                                                                         NebulaMutator.h
 ├─ StateCodec           NEBX extra state, schema, migrations             NebulaStateCodec.h, NebulaState.h
 ├─ LiveEngine           scenes, Journey, set list, Quantize, mutes,      NebulaLive.h (+ LiveGlide, SoundsPage,
 │                       Swell In / FADE OUT, Safety, pads, CC map         the value texts)
 ├─ ModulationEngine     evolution, LFOs, mod matrix, sources, Gravity,   NebulaModulation.h, NebulaEvolution.h
 │   │                   Flyby, macros, Express / POWER  -> ModFrame
 │   └─ MusicContext     key, scale, chord, tuning (filled by Nebula)     NebulaTypes.h
 ├─ VoiceEngine          HOLD, allocation, Express input; owns            NebulaVoiceEngine.h, NebulaVoiceFilter.h,
 │                       VoiceFilter, VoiceStrum, ChordProgression,        NebulaVoiceStrum.h, NebulaVoiceProg.h,
 │                       VoiceSynth (oscillators, noise, dust, Texture)    NebulaVoiceSynth.h, NebulaVoiceLP.h
 ├─ LayerEngine          Water, Cosmos, Sky, City, Black Hole;            NebulaLayers.h
 │                       inserts Colour -> (looper) -> Grain -> Strings
 ├─ EffectsEngine        step gate / Duck -> Pulse -> tape -> Ensemble    NebulaEffects.h
 │                       -> Delay -> Reverb -> Freeze -> Mono -> DC ->
 │                       Master -> (FADE OUT / Safety) -> Limiter
 └─ CpuGuard             the CPU Guard's timing (Nebula applies it)       NebulaCpuGuard.h
```

Host-level code that is Nebula's own, not an engine (member functions of `Nebula`, defined in headers included after
the class):

| What | Code | Its data (declared before the class) |
|---|---|---|
| Life cycle: constructor, `prepare()`, `reset()` | `NebulaSetup.h` | |
| The ports the engines get, and their wrappers | `NebulaPorts.h` | |
| Control code: `readParams()` (one function per owner, in order), macros, unison layout, the routes | `NebulaControls.h` | `NebulaControlState.h`: route bases |
| Black Hole control (horizon, COLLAPSE, its effect, sparks) | `NebulaControlBh.h` | `BhControl bh_` |
| Control ticks: evolution, movement, Stars, rhythm grid, the layers' ticks, harmony, the CAPTURE hash | `NebulaControlTicks.h` | `StarField stars_`, `RhythmClock rhythm_`, `WaterClock water_` |
| State save / load / adoption, parameterChanged, value texts | `NebulaState.h` | `StateStage` (base): a loaded project, the published snapshot |
| MIDI, voices, render, the looper stage | `NebulaVoices.h` | |
| DUO: host calls, projects, making engines, the key, SET AS BED, As Played, live routing | `NebulaDuo.h` | `DuoState` (base) |
| DUO on the audio thread: pieces, MIDI, the BED, the texts | `NebulaDuoPlay.h` | `DuoState` (base) |
| Modulation examples | `NebulaExample.h` | `ExampleState` (base) |
| Parameter definitions, the snapshot fill | `NebulaParams.h` | `NebulaParamDefaults` (base): the programs' defaults |

The data structs of the control code are members (`stars_`, `bh_`, ...); DUO's, the examples' and the state
exchange's are private bases, so their code reads them as Nebula's own fields on either DUO instance (`top_->…`,
`two_->…`).

## A block

1. `process()` (CPU Guard timing) → `processMorph()` (Program Morph pieces) → `processBlock()`.
2. `liveTick()`: the LiveEngine writes its glides (scenes, Journey, Seamless) into the parameters.
3. `readParams()`: `fillSnapshot()`, then the control code writes `vc_` (VoiceControls), `fxc_` (FxControls) and
   the layers' targets from the snapshot; mood macros, Black Hole. HOLD / Evo buttons.
4. The block's events: between them `render(from, to)`; each MIDI event → Flyby / pads / CC map / DUO → `vox_`
   (HOLD, allocation). Inside `render()`, every 32-sample chunk: `controlTick()` (`mod_` → ModFrame, rhythm, stars,
   the layers' ticks, `vox_.synth().tick()`), then voices → Stars → noise / dust → `layers_.renderGenerators()` →
   Follow → binaural / movement.
5. The bus, once per block: `fillBus()` rereads the bus group, then `effects_.eq()` → `layers_.inserts()` (Colour,
   looper, Grain, Strings) → `effects_.process()`.

The order is written only in Nebula (`processBlock()`, `controlTick()`, `render()`). No engine calls another.

`effects_.process()` cuts the block on the absolute 128-sample grid and runs each piece stage by stage (tape, then the
ensemble, the delay, the reverb, ...), not sample by sample through the chain: a stage gets arrays, and its loops
vectorise. Loops over samples in the DSP headers start with `NEBULA_VEC` when they have no recursion (`NebulaSimd.h`:
arm32 vectorises float loops only when asked); a loop the compiler cannot vectorise gives a warning in the arm32 build.

## Rules (the plan's section 4, in short)

1. One owner per piece of state; others get it `const&` or through `ModFrame` / `MusicContext`.
2. Dependencies one way: Nebula → engines → DSP blocks. An engine includes no other engine; shared types live in
   `NebulaTypes.h`, which includes no engine.
3. Only Nebula talks to the host: `getInt` / `getBool` / `getParam` and the `k…` ids appear in `Nebula.cpp`, the
   snapshot fill and Nebula's own host-level code. Engines read named snapshot fields. Where a value must be read at
   another moment of the block (after its events) or rewritten and reread (MUTATE, Live, Flyby, HOLD at the note,
   the CPU Guard), the engine reads it live through a small port struct that Nebula gives it (`MutPort`,
   `LivePort`, `ModPort`, `VoicePort`, `SynthPort`, `GuardPort`).
4. No engine knows the render order.
5. The DSP blocks shared with Nebula FX (`NebulaFx.h`, `NebulaReverb.h`, `NebulaRunLine.h`, `NebulaSimd.h`, `NebulaEvolve.h`, `NebulaMove.h`, `NebulaMorph.h`,
   `NebulaGrain.h`, `NebulaSpectral.h`, `NebulaStrings.h`, `NebulaText.h`, `NebulaBinaural.h`, `NebulaSources.h`)
   include nothing of Nebula. Every change rebuilds Nebula FX too.
6. Engine shape: `prepare(sr)` (the only allocation), `reset()`, `tick(…)`, `render/process(…, n)`, save / load of
   its own state block. `noexcept`, no allocation, lock, I/O or exception on the audio thread.
7. No `virtual` in the audio path: concrete members, direct calls, template containers (`forEachGenerator`).
8. Small interfaces; state private; public fields only in data structs (`ParamSnapshot`, `ModFrame`, the controls).
9. Parameter ids permanent, appended only (`NebulaParams.h` + the snapshot row). NEBX unchanged byte for byte;
   schema and migrations only in `StateCodec`. Factory programs are data (`NebulaPrograms.h`).
10. One engine = one header with a real class, under ~800 lines per file and ~80 per function (split into helper
    classes beyond that). Comments describe the present; version history goes in `HISTORY.md`. Sources are CRLF.
11. A refactoring commit never changes a sample; a feature commit is never a refactoring commit.
12. Every refactoring commit passes `regress` / `regressq` / `scenregress` / `stateregress` bit-identical against
    the version before (also with `-mcpu=x86_64_v3`, the FMA of ARM64), the scalar A/B (`-DNEBULA_SCALAR`), `bench`
    on CPU 2 with ratio ≤ 1.02, and the Nebula FX build. Each engine has its own test (`tests/r*test.cpp`).
13. A new feature starts with: which engine owns it? If it touches two, it passes only through the snapshot,
    `ModFrame` or `MusicContext`.

Feature notes (how each part works, by version): [docs/engine-notes.md](docs/engine-notes.md). Tests:
[tests/README.md](tests/README.md).
