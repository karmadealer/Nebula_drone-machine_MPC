# Nebula

An ambient drone machine for Akai MPC standalone hardware, by KD.

**Status: Phase 0 skeleton.** An 8-voice stereo pad (two slightly detuned oscillators per
voice, low-pass filter, slow attack / long release) with a master DC blocker and soft clip.
The drone engine, Hold system and FX arrive in Phase 1.

## Requirements
- MPC OS 3.10.1 or later.
- Preferences → Enhancements (Beta) → Enable Enhancements and External Plugin Support.
- Copy `build/KD - VST - Nebula/` into a `VST2 Plugins` folder on an MPC drive.

## Parameters (Phase 0)
| # | Name | Range | Default |
|---|------|-------|---------|
| 0 | Master | -40..+6 dB | -6 dB |
| 1 | Osc1 Wave | Sine / Triangle / Saw / Square | Saw |
| 2 | Attack | 1 ms..20 s | 2.5 s |
| 3 | Release | 10 ms..30 s | 6 s |
| 4 | Cutoff | 40 Hz..18 kHz | 2.2 kHz |
| 5 | Resonance | 0..90 % | 15 % |

Programs: Init Nebula, Soft Glow.

## CPU
Host-sim desktop: ~0.2 % of a 128-frame block (roughly 3–5 % on a Cortex-A17).

## Build
```
python tools/build.py plugins/Nebula
.sdk-tools/host_sim plugins/Nebula/build/native/nebula.dll test --wav plugins/Nebula/build/test.wav
```

## Printing the drone
Internal WAV export is not planned. On the MPC use the track menu Bounce to Sample /
Bounce to Audio Track, or the Sampler with Resample source.

## Credits and licences
- MPC Plugin SDK framework and DSP blocks: MIT, © 2026 inMusic Brands, Inc.
