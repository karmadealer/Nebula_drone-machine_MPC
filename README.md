# Nebula

**An ambient drone machine for the Akai MPC, by KD.**

Hold a chord and Nebula keeps it alive: it breathes, drifts, sparkles and slowly changes by itself, while you
shape it with a few knobs. It runs on the MPC itself (standalone), no computer needed.

![Nebula on the MPC](docs/screenshot.png)

**Version 1.83.0** · [What's new](CHANGELOG.md) · [Full manual](docs/MANUAL.md) ·
[Italian tutorial](TUTORIAL.md) · [Printable cheat sheet](manual/Nebula-scheda.pdf) ·
[Download](https://github.com/karmadealer/Nebula_drone-machine_MPC/releases)

## What it does

- **Drones that hold themselves.** Play a chord, let go, and it keeps sounding. Add or remove notes as you go.
- **A sound that evolves.** Nebula moves slowly on its own. Like a moment? Capture it and come back to it
  later, exactly.
- **One-press variations.** MUTATE gives you a new take on the sound; step back if you liked the last one more.
- **Layers in key.** Bell-like stars, water drops and rain, singing strings, grain clouds, space-radio
  whistles and pulsars, a city at night, all tuned to what you play.
- **Lush space.** Tape, ensemble, ping-pong delay, three reverbs with shimmer and freeze, tails up to
  30 seconds.
- **Made for playing live.** Four macros on every preset, an XY pad, pad pressure, eight scenes that glide
  into each other, a looper and a Black Hole you can fall into.
- **209 factory presets**, all at the same loudness. The **SOUNDS** page sorts them by type: pads, drones,
  brass, choirs, space and more.

## Install

You need MPC OS 3.10.1 or later. Tested on the MPC Live III.

1. Download the latest `Nebula-…-mpc-sdk.zip` from
   [Releases](https://github.com/karmadealer/Nebula_drone-machine_MPC/releases) (or get it from
   [Open MPC](https://open-mpc.github.io)).
2. Copy the `KD - VST - Nebula` folder into a `VST2 Plugins` folder on an MPC drive.
3. On the MPC, turn on **Preferences → Enhancements (Beta) → Enable Enhancements** and
   **External Plugin Support**.
4. On a plugin track choose **External Plugins → KD → Nebula**.

**Nebula has disappeared from the list?** Since MPC OS 3.11 the MPC turns Enhancements off by itself after it detects
a crash, whatever caused it. Turn both switches of step 3 on again: Nebula is still on the drive.

Nebula is an instrument, so it does not run on the MPC Sample. Its effect version, **Nebula FX**, lives in
[`NebulaFX/`](NebulaFX/README.md) and goes in an insert effect slot.

## Your first 5 minutes

1. **Load it.** Nebula opens on the **PERFORM** page (everything you play live) with the preset **Start Here**. Press function key 1 once
   more for **QUICK**.
2. **Make a drone.** Turn **HOLD** on (third column of QUICK), play a low pad and its fifth, then let go:
   the sound keeps going. Play a held note again to take it out, a new one to add it (up to 4).
   **RELEASE** fades everything out.
3. **Give it character** with the first two columns of QUICK:
   - the **Moods**: Drone (body), Space (reverb), Dream (wide and floating), Memory (old tape);
   - the **Macros**, set up by every preset: **1** brighter, **2** shimmer, **3** a second layer or wider,
     **4** the preset's own special sound. The value tells you what it does, e.g. "Bright 40 %".
4. **Try the presets** while the drone holds: it glides to the new sound. On the **SOUNDS** page
   (function key 1), pick a type and tap a sound.
5. **Keep a moment.** When you like where it has drifted, press **CAPTURE**. **RECALL** takes you back,
   **RE-EVOLVE** goes somewhere new. Record the result with the MPC's Resample or Bounce.

## Finding your way

Nebula's pages sit on the MPC's six function keys. Press a key again for its next page; the 16 Q-Links follow
the four columns of the page you're on.

| Key | Group | What you'll find |
|---|---|---|
| 1 | PLAY | PERFORM (macros, scenes, MUTATE, HOLD, FADE OUT, DUO, the XY pad), QUICK, SOUNDS (presets by type), DUO, the Black Hole and the looper |
| 2 | SOUND | Oscillators, voices, filters and envelopes |
| 3 | LAYERS | Harmony, stars, grain and texture, water, cosmos |
| 4 | FX | Delay and ensemble, reverb and shimmer, vowels and strings, macro routes |
| 5 | MOTION | Evolution, MUTATE, movement, journeys, rhythm, arpeggios and the city |
| 6 | MOD | Macros, LFOs, the mod matrix, pressure and mod wheel; last, MIXER: the set-up page (mutes, Safety, Pad Notes, CC Map) |

Every page has a *Try:* line with something to do there, and says where it is at the bottom right (*PLAY 2/5 ·
2/32*). The [manual](docs/MANUAL.md#pages-and-q-links) lists
every page column by column.

## A tour of the sound

Each part in one line; the link takes you to all the details.

**Playing**
- [Hold](docs/MANUAL.md#hold-system): four ways to hold notes, from a sustain pedal to a drone you build note by
  note.
- [Moods and macros](docs/MANUAL.md#moods-and-macros): a few knobs that move many things at once.
- [XY pad](docs/MANUAL.md#xy-pad): one finger, two movements, set up for each preset.
- [Pressure and mod wheel](docs/MANUAL.md#express): press the pads harder and the drone opens up.
- [Live tools](docs/MANUAL.md#live-performance): scenes that glide, a slow journey through them, presets by
  type with seamless changes, mutes and fades.
- [DUO](docs/MANUAL.md#duo): two sounds at once. Make a drone, send it below with one tap, and play a solo over it with another sound. Go back and change either one whenever you like. With Auto and Chord Bars *Taps*, every tap of NEW CHORD or of a pad is the next chord of the progression.
- [Looper](docs/MANUAL.md#looper): record Nebula and play the take back under you, or turn it into a cloud.
- [Black Hole](docs/MANUAL.md#black-hole): time slows, the pitch falls, the reverb freezes. COLLAPSE falls in
  and bounces back out.

**Sound**
- [Filter](docs/MANUAL.md#multimode-filter) and [envelopes](docs/MANUAL.md#amp-envelope): from soft pads to
  plucks and [swelling brass](docs/MANUAL.md#brass-voice).
- [DST presets](docs/MANUAL.md#dst-programs): big warm brass, strings, choirs and bells in the old film-score
  manner; press the pads harder and the brass opens up.
- [SKY presets](docs/MANUAL.md#sky-programs): a sound that rises forever, a slow melody wandering over the drone,
  tides that breathe over minutes.
- [NOR presets](docs/MANUAL.md#nor-programs): night scenes of an early-80s noir film score: brass in the rain of a
  city at night, pads that sink as they fade, glass chimes, a breathy sax, electric-grand keys, pulsing bass drones.
- [ORB presets](docs/MANUAL.md#orb-programs): the endless rise, the wandering satellite voice and the slow tide over
  brass, the sea, a choir, the radio sky, strings, a sub drone, the Black Hole and a grain cloud.
- [Cross FM](docs/MANUAL.md#cross-fm) and [subharmonics](docs/MANUAL.md#subharmonics-and-polyrhythms): grit,
  growl and undertones.
- [Texture](docs/MANUAL.md#texture-source): play WAV files (yours too) on every voice.

**Harmony**
- [Keys, scales and tunings](docs/MANUAL.md#harmony--tuning): chords added to every note, Just intonation and
  planetary tunings.
- [Chord progressions](docs/MANUAL.md#chord-progressions): hold one chord, Nebula walks through a progression
  in time with the MPC.

**Layers**
- [Stars](docs/MANUAL.md#constellation) and a [Satellite](docs/MANUAL.md#satellite) melody: sparse bells and a
  slow line in the key.
- [Water](docs/MANUAL.md#water): drops, rain, a cave, waves and the abyss.
- [Cosmos](docs/MANUAL.md#cosmos): whistlers, pulsars and radio static from space.
- [City](docs/MANUAL.md#city): a night street around the drone, with sparks, flames and distant sirens.
- [Grain](docs/MANUAL.md#grain), [Colour](docs/MANUAL.md#colour) and
  [sympathetic strings](docs/MANUAL.md#sympathetic-strings): clouds, vowels and resonances made from the drone
  itself.

**Space**
- [Delay, ensemble and reverb](docs/MANUAL.md#delay-ensemble-and-the-vast-reverb): ping-pong echoes at the L / R
  ratio you choose, a vintage string-machine wobble, a vast reverb.
- [Shimmer](docs/MANUAL.md#shimmer-voices) and [freeze](docs/MANUAL.md#spectral-freeze): octaves rising in the
  tail; hold the tail still.
- [Binaural space](docs/MANUAL.md#binaural-space): on headphones the drone moves around your head.

**Motion**
- [Evolution](docs/MANUAL.md#evolution): slow change you can capture, recall and re-roll; MUTATE with undo (the
  Cosmos too, since 1.80).
- [Movement](docs/MANUAL.md#movement): LFOs, slow planets and a comet that flies past you.
- [Modulation](docs/MANUAL.md#modulation-in-plain-words): tap an example, hear it, see how it is made; 64
  destinations, the reverb, delay and ensemble modes and the City's scene among them
  ([1.80](docs/MANUAL.md#space-and-mode-destinations); automation recorded on a *Dest* parameter before 1.80 may need
  re-recording, projects are fine).
- [Rhythm](docs/MANUAL.md#rhythm): a step gate, Euclidean patterns and ducking, in time with the MPC.
- [Endless](docs/MANUAL.md#endless-and-the-tide): a rise or fall that never ends.

## Recording

Nebula has no WAV export of its own. On the MPC use **Bounce to Sample**, **Bounce to Audio Track**, or the
Sampler with Resample as the source.

## More to read

- [CHANGELOG](CHANGELOG.md): what's new, version by version.
- [Manual](docs/MANUAL.md): every control, every preset, CPU figures, how it's built.
- [Tutorial in Italian](TUTORIAL.md) and the [cheat sheet](manual/Nebula-scheda.pdf).
- [HISTORY](HISTORY.md): developer notes.

## Building from source

Nebula builds inside the [MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk):

```sh
git clone https://github.com/inmusic-software/mpc-plugin-builder-sdk.git
cd mpc-plugin-builder-sdk
git clone https://github.com/karmadealer/Nebula_drone-machine_MPC.git plugins/Nebula
python tools/build.py plugins/Nebula
```

Tests, the skin tools and the source layout are in the manual's [Build](docs/MANUAL.md#build) section.

## Licence

Nebula and Nebula FX are © 2026 KD (Karma Dealer), under the
[PolyForm Noncommercial License 1.0.0](LICENSE): free to use, study, change and share for any noncommercial
purpose, but not to sell or use commercially. The MPC Plugin SDK parts are MIT, © inMusic Brands. Full
credits are in the [manual](docs/MANUAL.md#credits-and-licences).
