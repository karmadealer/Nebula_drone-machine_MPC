# Nebula

An ambient drone machine for Akai MPC standalone hardware, by KD.

**Status: Phase 1 (core drone).** A stereo drone engine with a Hold system that keeps the
sound alive after you let go of the pads, a slow filter, and a tape → ensemble → delay →
shimmer-reverb chain with Reverb Freeze. Evolution macros, Recall and harmony come in later phases.

## Requirements
- MPC OS 3.10.1 or later.
- Preferences → Enhancements (Beta) → Enable Enhancements and External Plugin Support.
- Copy `build/KD - VST - Nebula/` into a `VST2 Plugins` folder on an MPC drive.

## Signal flow
Voice (up to 8): Osc 1 + Osc 2 (each morphs Sine → Triangle → Saw → Square, unison 1–7 with
Detune and Spread) + Sub sine one octave under Osc 1 → stereo resonant low-pass (slow filter LFO)
→ amp envelope. Pitch drifts slowly per voice (Drift) and wobbles like tape (Wow).
Noise layer: band-pass noise that follows the playing notes.
Bus: Low Cut → Air shelf → Tape Drive → Ensemble → Stereo Delay → Shimmer Reverb (+ Freeze)
→ DC blocker → Master → limiter → soft clip.

## Hold system
HOLD (switch) keeps notes sounding; RELEASE (switch) ends the held drone **every time it is
pressed** (its On/Off look has no meaning) and leaves HOLD armed. Hold Fade sets how long the
drone takes to fade when released or replaced. Up to 4 held notes; a 5th replaces the oldest.

| Mode | What HOLD does | Transport stop / All Notes Off |
|---|---|---|
| Normal | Works like a sustain pedal | Releases everything |
| Latch | Keeps the last chord; a new chord (after all keys are up) crossfades in | Drone kept |
| Drone | Each note is added to the drone; playing a held note again removes it | Drone kept |
| Layer | The first chord after HOLD becomes the drone; later notes play normally on top | Drone kept |

- Turning HOLD off releases held notes whose keys are up (with Hold Fade).
- Transport play does not change anything.
- Program change keeps HOLD, its mode and the drone; the sound glides to the new program.
- Saving and reopening a project restores the held notes (Latch, Drone, Layer) and the drone
  fades back in with the amp attack.
- The HOLD value text reads Off / Armed / Held n (the MPC refreshes it when it redraws the page).

## Parameters
| # | Name | Range | Default |
|---|------|-------|---------|
| 0 | Master | -40..+6 dB | -6 dB |
| 1 | Osc1 Wave | Sine / Triangle / Saw / Square | Saw |
| 2 | Amp Attack | 1 ms..20 s | 2.5 s |
| 3 | Amp Release | 10 ms..30 s | 6 s |
| 4 | Cutoff | 40 Hz..18 kHz | 2.2 kHz |
| 5 | Resonance | 0..90 % | 15 % |
| 6–11 | Osc1 Morph / Level / Oct / Semi / Fine / Pan | 0–100 %, 0–100 %, ±2, ±12 st, ±50 ct, ±100 % | 0, 75, 0, 0, 0, 0 |
| 12–18 | Osc2 Wave / Morph / Level / Oct / Semi / Fine / Pan | as Osc1 | Triangle, 40, 50, 0, +7, +4, 0 |
| 19–21 | Unison / Detune / Spread | 1–7, 0–50 ct, 0–100 % | 3, 12 ct, 70 % |
| 22 | Sub Level | 0–100 % | 20 % |
| 23–24 | Noise Level / Noise Tone | 0–100 %, 200 Hz–8 kHz | 6 %, 2.5 kHz |
| 25 | Air | 0–100 % (0..+8 dB shelf at 5 kHz) | 35 % |
| 26–27 | Drift / Wow | 0–100 % | 30 %, 12 % |
| 28–31 | Hold Mode / HOLD / RELEASE / Hold Fade | modes, on/off, press, 0.1–30 s | Drone, Off, -, 8 s |
| 32 | Low Cut | 20–200 Hz | 40 Hz |
| 33–34 | LFO Rate / LFO Depth (filter) | 0.01–2 Hz, 0–100 % (±1.5 oct) | 0.07 Hz, 25 % |
| 35 | Tape Drive | 0–100 % | 15 % |
| 36–37 | Ensemble / Ens Depth | 0–100 % | 35 %, 50 % |
| 38–43 | Dly Sync / Dly Div / Dly Time / Dly Feedbk / Dly Tone / Dly Mix | on/off, 1/64–2/1, 20 ms–2 s, 0–95 %, 0.5–12 kHz, 0–100 % | On, 1/4D, 450 ms, 40 %, 3.5 kHz, 18 % |
| 44–49 | Rev Size / Pre-Delay / Damping / Bloom / Shimmer / Rev Mix | 0–100 %, 0–250 ms, 0–100 % ×4 | 70, 40 ms, 40, 50, 15, 45 |
| 50 | Freeze | on/off (holds the reverb tail, 0.3 s crossfade) | Off |
| 51 | Voices | 2–8 (CPU limit) | 8 |

Delay sync follows the MPC tempo (120 BPM when the host reports none).

Programs: Init Nebula, Soft Glow, Faded Memory (dark, nostalgic), Shimmer Halo (open, airy).

## Safety
Every parameter is smoothed or glides (oscillator shapes, pitch offsets, unison changes,
reverb size, delay time). Delay feedback is capped at 95 %, shimmer feedback at 45 % and both
loops have soft ceilings; Freeze mutes the reverb input while the loop is held. The master has
a DC blocker, a peak limiter (-1.5 dBFS) and a soft clip. With every parameter at maximum and 8
notes held the output stays below 0 dBFS and does not grow.

## CPU
Host-sim on a desktop CPU: about 1.2–1.5 % of a 128-frame block with a 4-note chord at the
default settings (unison 3). The reverb is about a third of that, the voices most of the rest.
On the MPC Live III this should be a few percent of a core per instance. On older MPCs
(Cortex-A17) expect roughly 15–25× the desktop figure: lower Voices and Unison there.
Not yet measured on hardware.

## Not implemented yet
Evolution macros, Orbit and Recall (Phase 2); scales and harmony (Phase 3); mood macros and
the final page layout (Phase 4); modulation matrix (Phase 5). MIDI output is not possible on the
MPC (the host discards plugin MIDI).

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
- Nebula DSP (`src/NebulaFx.h`: morph oscillator, ensemble, delay, shimmer reverb, limiter):
  original code by KD, MIT. Built from textbook techniques, no third-party code copied:
  PolyBLEP (Välimäki & Huovilainen), Schroeder allpass diffusers (Schroeder 1962), feedback
  delay network with Householder matrix (Stautner & Puckette 1982; Jot 1991), delay-line
  pitch shifting with crossfaded read heads.
