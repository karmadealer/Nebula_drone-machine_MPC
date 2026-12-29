# Nebula — what's new

Short notes for players, newest first: what you hear, see and can do. The technical notes (what changed
inside, the tests) are in [HISTORY.md](HISTORY.md). Unless a line says otherwise, a new version plays your
projects and the factory programs exactly as before.

## 1.83.0 — A calmer, clearer screen
- **Easier to read**: the nebula is softer behind the panels, and no star sits behind a name any more. The *Try* line at
  the bottom of every page can be read on every page. In a row of choices, the name of the one that is on is now as clear as
  the others.
- **Switches look like switches**: a plain Off / On switch (WATER, ORBIT, Lock Osc...) shows a power symbol, lit when on.
- **Buttons say what to do**: MUTATE, CAPTURE, RECALL, RELEASE, FLYBY and the others that act at every press read *Tap*,
  no longer *Off*. **STORE** reads *Tap a scene* while it waits for a pad.
- **Gold means one thing**: a module that is off, turn it on here.
- **STEPS**: sixteen faders, so the groove shows at a glance. Same Q-Links.
- **MAC B-C is on key 6**, right after MACROS (it was on key 4). SOUND and LAYERS have colours you can tell apart.
- Nebula FX 1.13.0 gets the same look.
- Sound, programs and projects unchanged.

## 1.82.1 — A lighter skin, the BED under its own name
- **Smaller skin**: the file that describes the pages is 4.6 MB instead of 16.6 MB. The pages look the same.
- **Fixed: Chord Bars has its Taps button** (DUO page, Chords By Auto). The screen still had the four choices from before
  1.81, so Taps was missing and *4 Bars* and *8 Bars* could pick the wrong one. The buttons now read 1, 2, 4, 8, Taps.
- **Fixed: a project's BED opens with its own name**. Saved while SET AS BED was still working, the BED came back with
  the right sound but the name of the sound before it.
- **Fixed: a BED Sound chosen while DUO is off is kept**. If you saved, or had just opened the project, turning DUO on
  brought back the old sound under the new name. Now you get the one you chose.
- **Fixed: the looper could keep a processor core busy** when the MPC was out of memory.
- Sound otherwise unchanged: every factory program plays as in 1.82.0.

## 1.82.0 — Lighter on the MPC
- **Less CPU**: the reverb, the ensemble and the whole effects chain do the same work in a smarter order. Measured on a
  computer: about a fifth less for an ordinary program, a tenth less for the heaviest. More room for other tracks.
- **32-bit MPCs (Live, X, One, Force)** now use the processor's vector unit, as the 64-bit ones already did. The estimate
  is up to half the CPU; it has not been measured on a real 32-bit MPC yet.
- **Fixed: strings in tune during a COLLAPSE**. With Strings on, the lowest strings could not follow the Black Hole all
  the way down and rang up to six semitones too high. Now they fall with everything else.
- Nebula FX 1.12.1 gets the same lighter effects: about a third less CPU.
- Sound and projects otherwise unchanged: every factory program and project plays as in 1.81.

## 1.81.0 — Chords at a tap, eight ORB programs
- **Chord Bars Taps** (DUO page, Chords By Auto): a fifth choice after 1, 2, 4 and 8 Bars. The chords stop following
  time; every tap of **NEW CHORD** (it reads *Next chord*) or of **Chord Pad** plays the next chord of the progression at
  once, MPC playing or stopped, and after the last one it starts again. Tap a chord pad and it stays until the next step.
- **NEW CHORD keeps waiting in a project**: save while NEW CHORD waits for a chord (DUO on) and the project opens still
  waiting. Projects from 1.80 or older open with it off, as before.
- **ORB, eight new programs (201–208)**: Endless, the Satellite and the Tide over the sounds of the other families:
  Brass Horizon, Lighthouse Tide, Falling Choir, Static Moon, Endless Strings, Deep Orbit, Tidal Fall, Dust Comet. They
  are on the SOUNDS page too, as loud as every family.
- Sound and projects unchanged: every factory program and project plays as in 1.80.
- One thing to know: MPC automation recorded on **Chord Bars**, **Morph Target**, **Fav 1–8** or **BED Sound** before
  1.81 may now pick another value, because their lists are longer (Taps; 209 programs). Re-record it. Projects, presets
  and scenes keep their values.

## 1.80.0 — More to move, a Cosmos that mutates, Ping-Pong your way
- **Seven new destinations** at the end of every Dest list (mod slots, macros, pressure, wheel, the XY pad's routes):
  **Cos Key**, **Cos Wid**, **City Scn**, **CityTone**, **Dly Mode**, **Ens Mode** and **Rev Mode**. An LFO on Rev Mode
  walks the reverb through Classic, Lush and Vast; on Dly Mode the echoes go Stereo / Ping-Pong; on City Scn the city
  changes district. Mode changes always crossfade and wait for the previous one to finish: no clicks.
- **MUTATE varies the Cosmos** while COSMOS is on: its key, width and tone and the voices already sounding. A voice at 0
  stays silent, Cosmos Level stays yours, Lock FX holds it. Mut Dir Calmer / Livelier also moves the whistlers and chirps.
- **PP Ratio** (FX page, top of column 4, while Dly Mode is Ping-Pong): the right echo's time against the left. 2:3 is
  the bounce you know; 1:1 bounces evenly; anything from 2:1 to 1:2, snapping onto the simple ratios.
- Sound and projects unchanged: every factory program and project plays as in 1.79 until you use the new things.
- One thing to know: MPC automation recorded on a *Dest* parameter (which destination a mod slot, macro, pressure or
  wheel uses) before 1.80 may now pick another destination, because the list is longer. Re-record it. Projects,
  presets and scenes keep their destinations.

## 1.79.0 — Easier to use
- **PERFORM** (key 1, first page; it was LIVE): everything you play live on one page. MUTATE, COLLAPSE, FADE OUT,
  JOURNEY; the four macros; STORE, HOLD and the eight scene pads; and now DUO's **SET AS BED** and **NEW CHORD** above
  the XY pad. The XY pad's Q-Links are the two knobs of its own rows (4 and 8).
- **Where am I?** The bottom right of every page shows its key and its place: *PLAY 2/5 · 2/32*.
- **The set-up page is last**: MIXER (mutes, Swell In, FADE OUT, Safety, Pad Notes, CC Map, Init Layer) moved from key
  3 to the end of key 6. The sound pages come first. No control changed its Q-Link on its page.
- **NEW CHORD from a pad**: new **Chord Pad** on the DUO page (bottom of column 4). Pick the note of a pad or key: a
  tap is NEW CHORD, and that note never plays. Off by default.
- **SOUNDS**: a saved project opens the page where you left it.
- Sound and projects unchanged: every factory program and project plays as in 1.78.

## 1.78.12 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.11 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.10 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.9 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.8 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.7 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.6 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.5 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.4 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.3 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.2 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.1 — Internal restructuring
- Internal restructuring: no change to the sound or your projects.

## 1.78.0 — NOR: night scenes
- **10 new factory programs**, the **NOR** family, at the end of the list (191–200): the night scenes of an early-80s noir
  science-fiction score, the sounds the DST brass leaves out.
- *Wet Asphalt* and *Rooftop Vigil*: brass and strings in the rain of a city at night (Water and City on).
- *Slow Descent* and *Last Ember*: long pads that swell, hold, and **sink in pitch as they fade**, all by themselves.
- *Glass Chimes* and *Far Bells*: struck glass and tolling bells ringing in the vast hall.
- *Alley Sax*: a breathy synthetic sax for slow melodies; rock your finger on the pad and the pressure bends it.
- *Night Keys*: electric-grand style keys. *Undercity* and *Night Engine*: dark bass drones that pulse with the MPC tempo.
- The same four macros in all ten: **Swell**, **Space**, **Power**, **Fall** (the whole sound sinks and darkens). XY: X
  swells, Y falls. Pressure opens the sound up. They are on the SOUNDS page too (Pads, Drones, Brass, Arp & Pulse,
  Water & Texture).

## 1.77.1 — Small fixes
- **DUO**: with Chords By on Left, Pads or Auto the last column is now called *Chord motion*, not *How it works*.
- The manual and the tutorial give the right Q-Link numbers for LIVE and the right place for MIXER.

## 1.77.0 — DUO: your own drone below
- **SET AS BED**: hold a chord with any sound, tap, and that exact sound goes below and plays on without a break. Choose
  another sound and play over it.
- **EDIT: SOLO / BED**: go back to the drone whenever you like. Every page, Q-Link, macro and preset works on the one you
  choose, while the keyboard keeps playing the SOLO. Each page tells you which one it is: the BED is amber.
- **NEW CHORD**: tap, play, done. The BED has a new chord.
- **A simpler DUO page**: the chord controls show up only when you use them (Chords By: Left, Pads, Auto).
- **Follow is gone.** The pairs that used it now play a slow progression, and a project saved with it opens with its chord
  held still.
- A project or an MPC preset keeps both complete sounds and the BED's notes.
- DUO can sound very slightly different from 1.76: SOLO and BED now share one limiter. With DUO off nothing changes.

## 1.76.0 — Modulation you can understand
- **Eight examples to tap** on MOD 1-4 and MOD 5-8: Breath, Wave, Sway, Drift, Tremolo, Vibrato, Flicker, Pulse. Hold a
  chord, tap one, and see how it is made. Tap **OFF** and your sound is exactly as it was; **KEEP** makes it stay.
- **Plain words on the screen**: WHO MOVES, WHAT MOVES, HOW MUCH, the same on MOD, MACROS, MAC B-C and EXPRESS.
- **Volume is now something you can move**, from an LFO, a macro, pad pressure, the wheel or the XY pad.
- The manual explains modulation in one page, with
  [three movements to build yourself](docs/MANUAL.md#modulation-in-plain-words).

## 1.75.0 — DUO leads itself
- **DUO Chords: Auto**: a dark progression plays under you, in time with the MPC, one chord every 1, 2, 4 or 8 bars.
  Thirteen to choose from. Tap a chord and it takes over, then Auto goes on.
- **DUO Chords: Follow**: the base listens to your solo. Stay on a note and the chord moves to fit it; fast runs leave it
  alone.
- **DUO Pair**: twelve ready-made duos. One turn sets both sounds, the key and the way the chords move. Start with
  *Colony at Dusk*.
- **DUO Split and BED Octave** are now on HARMONY, so the DUO page stays clear.

## 1.74.0 — DUO: a solo over a living chord
- **New page DUO** (function key 1, fourth page): two complete Nebulas. The **BED** holds a big chord, the **SOLO** is
  what you play over it, each with its own sound.
- **One finger changes the chord**: a low key, a pad, or the chord buttons on the screen. It stays until the next one,
  and every note glides to its nearest neighbour.
- **Pedal** keeps the bass still while the chords move. **Drama** goes from dark and far to huge and open. **Make Room**
  lets the BED step back while you play.
- **SOUNDS** has a SOLO / BED switch, so you can choose both sounds there. It is now the third page.
- **The Black Hole and the looper share one page**, HOR LOOP. Every control is still there; the macros and the
  CAPTURE / RECALL buttons that were beside them are on QUICK.
- DUO is off until you turn it on, and then Nebula plays as before.

## 1.73.0 — SOUNDS: find a sound by type
- **New page SOUNDS** (function key 1, fifth page), in place of SET LIST: pick a type (Pads, Drones, Brass, Choir &
  Strings, Arp & Pulse, Water & Texture, Space, Start & Tour), then tap a sound. All 191 are there, twelve big buttons
  at a time; the arrows turn the page.
- **Now playing** always tells you the sound you hear, even while you look through another type.
- **From the Q-Links too**: type, sound, page, and Seamless, which lets the old sound glide into the new one.
- The favourites and their pads are off the screen. Pad Notes still plays your saved ones.

## 1.72.0 — Metal knobs
- **New knobs and faders**: violet turned metal with a bright notch, and a soft white halo that grows as you turn
  up. The arc keeps its colour. A module that is off has no halo, so you see at a glance what is playing.
- **Cleaner pages**: the two little rings beside some controls are gone. Those controls are still shared: the same
  knob on two pages is one value. Values now use that space, and the
  long preset names on SET LIST fit better.
- Same sound, same projects. Nebula FX 1.12.0 gets the same look.

## 1.71.0 — DST: the brass alone
- **The DST presets are now the instrument alone**: big warm brass with its echoes, ensemble and vast reverb, no
  rain and no city noise around it (turn on WATER or the CITY yourself when you want them).
- **New sounds in the family**: five presets that only differed by their surroundings became sounds of their own:
  *Soft Horns*, *Frozen Glass*, *Midnight Reed* (a breathy reed for slow melodies), *Ghost Voices* (a soft choir)
  and *Polar Bells*. Three more: *Memory Strings*, *Final Flight* (a fanfare) and *Cathedral Voices*. 15 DST
  presets in all.
- The macros are **Swell**, **Reverb**, **Power** and **Echo**; the XY pad swells the brass (X) and adds reverb (Y).
  Pressure still plays POWER.
- The SKY presets move three places down the list (183–190). A project saved with a DST preset opens with its own
  saved sound; the other presets play exactly as before. Nebula FX is unchanged.

## 1.70.0 — SKY: endless rise, a satellite, the tides
- **8 new factory programs**, the **SKY** family, at the end of the list. Each one puts a sound you may not have
  found yet right up front:
  - **Endless**: *Endless Rise*, *Endless Fall* and *Shepard Stairs*, a choir of octaves that climbs (or sinks)
    forever and never arrives, as a glide or in steps of the scale.
  - **Satellite**: *Satellite* and *Night Orbit*, one soft voice wandering slowly over the drone, in key.
  - **Tide**: *Tide Swell* breathes every 8 bars of the MPC's tempo (the filter and the space open and close);
    *Long Tide* is a 3-minute tide for long pieces.
  - *Ascension* plays all three at once.
- As loud as the other programs, with the usual four macros and XY pad. Your projects and the other programs play
  exactly as before. Nebula FX is unchanged.

## 1.69.0 — Cosmos in the mod
- **The Cosmos can move now.** Macros, mod slots, the XY pad, pad pressure and the wheel can reach **Cos Lvl**,
  **Whistler**, **Mag Chor**, **Pulsar**, **Cos Hiss**, **Static** and **Cos Tone** (at the end of every
  destination list). Turn a macro and the whistlers come thicker, the hiss swells, the sky darkens. Everything
  glides, no clicks; with COSMOS off they do nothing.
- **CSM programs: the XY pad plays the sky.** X brings more whistlers (*CSM Init*, *Whistler Night*, *Pulsar
  Clock*) or more chirps (*Dawn Chorus*); on *Deep Field*, *Shortwave Ghosts* and *TOUR Cosmos Radio* X brightens
  the sky. Y is still space.
- Your projects, scenes and the programs at rest play exactly as before (a project saved earlier keeps its own XY
  pad). Nebula FX is unchanged.

## 1.68.0 — DST: brass in the rain
- **12 new factory programs**, the **DST** family, at the end of the list: a city at night, big warm brass in the
  rain. *Colony Brass*, *Neon Tower*, *Pyramid Hall*, *Last Sunrise*, *Skyline*, *Deep Sector*, *Acid Sky*,
  *Rooftop Rain*, *Frozen Rain*, *Night Flyby*, *Neon Market*, *Refinery Flame*. Each one plays the new brass voice,
  the Ping-Pong echoes, the Vast reverb and the City together, as loud as the other programs.
- **Pressure** plays POWER: lean on the pads and the brass opens up and gets louder.
- The four macros are one gesture each: **Macro 1 Swell** (slower to bloom, a longer tail), **Macro 2 Water** (more
  rain), **Macro 3 Power** (brighter, louder, driven), **Macro 4 City** (the city louder, busier and closer). The
  **XY pad**: X swells the brass, Y brings the rain.
- **More to move**: macros, mod slots, pressure and the wheel can now reach **POWER**, **Amp Atk**, **Amp Rel**,
  **FEnv Atk**, **Drive**, **City Lvl**, **Evt Rate** and **Distance** (at the end of every destination list).
- Your projects, scenes and the other programs play exactly as before. Nebula FX is unchanged.

## 1.67.0 — City: a night city around the drone
- **CITY** (the ARP page, now called **ARP CITY**, fourth column): a new ambience layer. A street that keeps going
  under the drone, plus things that happen in it. It plays while you hold notes and fades out a couple of seconds
  after you let go.
- **City Scene**: seven streets, each with a little of its neighbours: *Traffic* (rumble, cars passing), *Crowd*
  (a market: murmur and voices you can't quite make out), *Wind* (gusts between towers), *Holo Hum* (a giant sign
  humming on your Root), *Plant* (a refinery: pumps, clanks, steam), *Neon Buzz* (signs buzzing and flickering),
  *Rooftop* (the city far below, a roof fan). Changing scene crossfades, no click.
- **Event Rate** and **Event Mix** (second column, under Accent): how often something happens and what: struck
  metal, electric sparks, gas flares, distant sirens. Sirens and metal ring on notes of your scale.
- **Distance** (under Event Mix): from right next to you to far away: darker, narrower, with echoes off the
  buildings. **City Level** and **City Tone** (darker … brighter) under City Scene.
- **City Width** on the COSMOS page (beside Cosmos Width), **Mute City** on MIXER (under Mute Cosmos), and a
  **City** pad in Init Layer.
- Flying cars, radio static and rain are already in Nebula: FLYBY, Radio Static and WATER play well with the City.
- CITY starts off: your projects and every factory program play exactly as before. Nebula FX is unchanged.

## 1.66.0 — Effects: Ping-Pong, Dly Sat, Vintage ensemble, Vast reverb
- **Dly Mode** (FX page, bottom row, Q-Link 3): *Ping-Pong* makes the echoes bounce: the first on the left after
  Dly Time, the next on the right one and a half times later, then left again (a 2 : 3 lilt). It works with Dly Sync
  too (1/4 on the left, 1/4 dotted on the right). Switching never clicks: the echoes already ringing move over.
- **Dly Sat** (FX page, bottom row, Q-Link 2): saturation inside the delay's feedback. The repeats get thicker and
  darker as they fade (*Warm* … *Thick* … *Dark*), like an old tape echo pushed hard. Safe even at full feedback.
- **Ens Mode** (FX page, bottom row, Q-Link 1): *Vintage* gives the Ensemble the wobble of an old string machine, a
  slow sweep with a fast flutter on top. Turn Ensemble up to hear it.
- **Rev Mode Vast** (REVERB page, Rev Mode's third choice): a much bigger room. The Lush reverb, 2.4 times larger,
  gently moving, with a longer tail at every Rev Size (about 3.7 s at the smallest, 13 s half-way, 30 s at the top).
  Freeze and Spectral Freeze hold it like the others; switching to Vast glides, no click.
- The FX page's empty bottom row now holds Ens Mode, Dly Sat and Dly Mode, each under its own column (tape &
  ensemble, delay, echo time).
- Every new control starts off (Dly Mode Stereo, Dly Sat Off, Ens Mode Normal, Rev Mode as saved): your projects and
  every factory program play exactly as before. Nebula FX is unchanged.

## 1.65.0 — Brass voice: filter envelope, LP24 Warm, POWER
- **Filter envelope** (OSC MOD page, second column, Q-Links 14 / 10 / 6 / 2): each note opens the filter and lets
  it fall back. **Flt Env Amt** how far (−5 … +5 octaves; *Off* at 0, negative closes it), **Flt Env Atk** how fast
  it opens (*Snap* … *Slow*), **Flt Env Fall** how fast it falls, **Flt Env Sus** where it stays while you hold the
  key. It closes again with the release. Cutoff low and Amt +3 oct: the attack of a brass section.
- **Env Bite** (OSC MOD, third column, bottom, Q-Link 3): a short flash of brightness right after the attack, the
  "blip" of a brass note.
- **Vel Bright** and **Key Track** (OSC MOD, fourth column under the filter LFO, Q-Links 8 / 4): play harder for a
  brighter note; Key Track keeps high notes as bright as low ones.
- **Sub Shape** (ENGINE, bottom right, Q-Link 4): *Sine* as before or *Parabola*, a rounder, fuller sub.
- **LP24 Warm**: a new **Flt Mode** (FILTER page): a deeper, darker 24 dB low-pass; Resonance works on its second
  stage.
- **VLFO Delay** (MOVE page, fourth column, Q-Link 8): with Vox LFO → Pitch on a MOD page, each note starts straight
  and its vibrato grows in (up to 2 s).
- **POWER**: the last choice of **Press Dest** and **Wheel Dest** (EXPRESS page). Press harder (or push the wheel)
  and the sound gets brighter, louder, wider and warmer at once: cutoff, level, detune, tape drive and ensemble in
  one gesture.
- **OSC MOD regrouped**: both subs now share the first column (Sub1 Level / Div on top, Sub2 Level / Div below); the
  filter envelope takes the second column. Cross FM and the filter LFO stay where they were, with Env Bite and Vel
  Bright / Key Track under them.
- Every new control starts off (Flt Mode stays LP, Sub Shape Sine): your projects and every factory program play
  exactly as before.

## 1.64.0 — Extras: directional MUTATE, Endless, Satellite, long tides
- **Mut Dir** (MUTATE page, third column under Mutate Harm, Q-Link 11): which way MUTATE leans. *Random* is MUTATE
  as before; *Darker*, *Brighter*, *Wider*, *Calmer*, *Livelier* make every press go that way: the random part
  goes half as far and the parameters of that direction (filter, air, damping, delay tone … for Darker / Brighter;
  spread, detune, ensemble, room for Wider; LFOs, feedback, drive, Evo Speed, Movement for Calmer / Livelier) step
  towards that end. Two or three presses arrive. The Locks still hold their families, MUT BACK undoes a press.
  Mut Dir is a MUTATE setting: programs and scenes never change it.
- **Endless** (EVOLVE page, third column, Q-Links 15 / 11 / 7 / 3): the Shepard-Risset sound, a choir of octaves
  that rises (or falls) forever and never arrives, in the drone's key. **Endless Dir** Rise / Fall, **Endless
  Time** seconds per octave (*Fast* … *Glacial*), **Endless Mode** *Glide* (a continuous glissando) or *Scale* (an
  endless scale that steps on the notes of your key). It plays with the drone and fades after the release.
- **Satellite** (STARS page, fourth column, Q-Links 16 / 12 / 8 / 4): a slow melodic line, one soft voice walking
  the notes of your scale above the drone, mostly a step or two at a time, now and then a leap or a rest. **Sat
  Pace** seconds per note, **Sat Glide** how much each note slides into the next (*Steps* … 100 %), **Sat Range**
  1–3 octaves. Mute Stars on MIXER mutes it too.
- **Long tides**: a new mod source, **Tide** (MOD 1-4 / MOD 5-8: Src *Tide*), one very slow wave of 1–60 minutes
  (**Tide Time**, EVOLVE second column, Q-Link 6) or 8–256 bars of the MPC's tempo (**Tide Bars**, Q-Link 2; the
  same bar gives the same value). Route it to Cutoff, Rev Send, a layer … for a change you notice only over a set.
- Endless, Satellite and the Tide are saved in programs and scenes like the other sounds; every factory program
  has them off.
- Not in this version: **Resample → Texture** (the looper's take as a Texture file) is postponed: it needs the
  project to store the recorded audio; the looper still resamples the bus as before.
- Same sound: your projects and every factory program play exactly as before.

## 1.63.0 — UI pack: Init pads, try lines, XY per family, TOUR programs
- **Init Layer** (MIXER, fourth column, under Pad Notes / CC Map): six named pads, WATER, STARS, GRAIN, STRINGS,
  TEXTURE, COSMOS. A tap puts that layer's settings back to where they start; the layer's switch and level stay
  (it keeps playing, or stays off), so do Texture's file and the mute. The pad text says what was reset (*Water
  reset*). It has no Q-Link (turning one would reset at every step).
- **The Mix is always on top**: a module's switch or Mix is now the first Q-Link of its column on every page.
  CLOUD: **Grain Mix** and **Tex Mix** moved from the bottom row to the top; RESONATE: **Formant Mix** and **Str Mix**
  likewise (the other controls of those columns move one row down). Every other page was already that way.
- **A "Try:" line on every page**, under the panels: one first thing to try there ("Try: COSMOS on, Whistlers up,
  then Pulsar with Euc Pulsar 5 …"). In Italian on the cheat sheet (*Prova:*).
- **Live status texts**: a mute pad says *Fading* / *Back in* while its fade runs; MUTATE and COLLAPSE pressed
  while the MPC plays with Quantize on say *Next bar* until the bar line.
- **The XY pad plays the family**: in every factory program the pad on LIVE now moves what its family is about:
  WTR the water, GRN the grain density (Y: spray), TEX the texture scan, SYM the strings (Y: their ring), PLS the
  pulse, ARP the strum, SHM the shimmer, COL the vowel or the resonator, FLT (Y: resonance), MOV (Y: width); BHL
  keeps Horizon, the others brightness and space as before. The XY X / XY Y texts name it (*Water 50 %*). With the
  pad at rest (0 %, as every program loads) every program sounds exactly as before.
- **Six TOUR programs** at the end of the list (162–167), each a guided tour of one part already switched on, the
  page to open in its name: TOUR Gate and Duck (RHYTHM / STEPS: play with the MPC running), Euclid Sky, Cosmos Radio,
  Arp Steps, Black Hole, Step Cloud. Levels like the other families. Every older program keeps its number.
- Same sound: your projects and every factory program play exactly as before.

## 1.62.0 — Cosmos: space radio in key
- **A new page, COSMOS** (LAYERS, function key 3, fifth page, after WATER; MIXER is now the sixth): a stage like
  Water, for space. Switch **COSMOS** on and play: radio sounds from space, tuned to the drone's key, that come
  with the drone and fade when you let go.
- **Whistlers**: falling whistles that land on a note of your key (*Rare* … *Storm*); **Whistle Fall** sets how
  long they fall (0.5–6 s).
- **Mag Chorus**: the magnetosphere's "dawn chorus", rising chirps like birds, in slow storms; **Chorus Rise**
  from slow rises to short chirps.
- **Pulsar**: the clock of a neutron star, a click that rings a key note. **Pulsar Rate**: slow (0.25 Hz) …
  **CP 1919** (the first pulsar ever found) … **Vela** … **Crab** (a buzz). **Euc Pulsar** puts the clicks on an
  Euclidean pattern in time with the MPC (the RHYTHM page's grid). **Pulsar Tone**: *Thump* … *Glass*. Off by
  default.
- **Cosmic Hiss** (the background of the sky, it breathes) and **Radio Static** (crackle, a fading station, a
  whistle between notes).
- **Cosmos Key**: how much of it sits in your key (*Free* … *In key*; the hiss then rings on key notes);
  **Cosmos Tone** (darker / brighter), **Cosmos Width**, **Cosmos Level**.
- **Mute Cosmos** on the MIXER page (third column) and on pad note +21 (Pad Notes): fades it out and back.
- **Six CSM programs** after the BHL family: CSM Init, Whistler Night, Dawn Chorus, Pulsar Clock (keeps time with
  the MPC), Deep Field, Shortwave Ghosts. Every older program keeps its number.
- Same sound: with COSMOS off every factory program and your projects play exactly as before; projects saved before
  1.62 load with COSMOS off.

## 1.61.0 — rhythm: step gate, Euclid, Duck, arp
- **Three new pages** at the end of MOTION (function key 5, pages 6–8): **RHYTHM**, **STEPS**, **ARP**.
- **Step Gate** (RHYTHM, first knob): a 16-step gate chops the drone in time with the MPC; each step has its own
  level (STEPS page: *Rest*, *Soft*, *Mid*, *Full*; a ready groove is loaded). **Step Shape** Soft (each step
  swells and fades) or Hard (open, a short gap), **Step Chance** (steps that sometimes skip), **Swing** (MPC style,
  *Straight* … 75 %), **Human** (a little looseness of timing and level for all the rhythm), **Step Div** (1/16
  by default) and **Steps** (1–16: 12 or 10 steps make a slow polyrhythm). Reverb and delay ring through the gaps.
- **Euclid layers** (RHYTHM, third column): **Euc Stars**, **Euc Drops**, **Euc Sparks** put the Constellation, the
  Water drops and the Black Hole's Hawking sparks on an even pattern of 1–16 hits, always in key; **Euc Rotate**
  turns the patterns. The layer itself must be on (CONSTELL, WATER, Horizon).
- **Duck** (RHYTHM, fourth column): the drone breathes on the beat like a sidechain: depth, **Duck Div** (1/2 …
  1/16) and **Duck Shape** (Soft, Pump, Breath).
- **Steps as a mod source**: *Steps* is the new last entry of every Mod Src list (MOD 1-4 / 5-8): the 16 step
  levels drive any destination, with **Seq Glide** (RHYTHM) from steps to a smooth line.
- **Arp** (ARP page, with Strum on): **Arp Pattern** (As Mode, Converge, Diverge, Thumb, Pinky, Skip), **Arp
  Chance**, **Ratchet** (a step repeats 2–3 times), **Accent** (beat one louder), Human; Strum's own knobs sit
  where they are on ORBIT.
- Every rhythm control is part of the sound: programs, scenes and projects keep it; MUTATE leaves it alone.
- Same sound: with the rhythm controls at rest (Step Gate, Duck, Euclid, Ratchet, Accent, Human off; chances
  Always; Arp Pattern As Mode) every factory program and your projects play exactly as before. No new factory
  programs yet.

## 1.60.0 — live: scenes, journey, set list
- **A LIVE page** opens Nebula (PLAY, first page; QUICK is one press further): on the left the actions
  **MUTATE**, **COLLAPSE**, **FADE OUT**, **JOURNEY**; then the four **macros**; then **STORE**, **HOLD** and eight
  **scene pads**; on the right the **XY pad** (it moved here from HORIZON, whose second column is the macros again).
- **Scenes**: eight snapshots of the sound per project. STORE on, tap a pad: saved. Tap a pad: the sound glides
  there in **Scene Glide** (4 s; 0 = Jump). A knob you turn during the glide stays yours. Saved with the project.
- **JOURNEY** (MOTION, fifth page): a slow trip through scenes 1 → 4 by itself, 1–20 minutes a leg, each leg with
  its curve (Smooth, Linear, Slow In, Slow Out, Hold), once or in a loop. The value shows where it is: *1>3 2:10*.
- **Quantize** (JOURNEY page): with the MPC playing, scene taps, MUTATE and COLLAPSE wait for the next 1, 2, 4 or
  8 bars.
- **SET LIST** (PLAY, fifth page): eight favourite programs on pads (a ready set, change any). **Seamless**: a
  program change glides from the sound you hear to the new program in up to 30 s; held notes and tails carry on.
- **MIXER** (LAYERS, fifth page): **mute** Water, Stars, Grain, Strings, Texture with a fade (no click); **Swell In**
  (a drone is born slowly after silence); **FADE OUT** (everything, tails too, to silence in 5–120 s); **Safety**
  (catches a sudden jump in level for a moment, a steady sound passes unchanged).
- **Pads and knobs from outside**: **Pad Notes** turns 28 notes into the live buttons (scenes, set list, mutes,
  COLLAPSE, MUTATE, FADE OUT, JOURNEY, STORE, HOLD); **CC Map** *MPK 70-77* puts an MPK mini's eight knobs on the
  four macros, the XY pad, Horizon and Space (soft takeover: nothing jumps). Both tables are in the [manual](docs/MANUAL.md#pad-map).
- **MACROS** moved to the MOD key (first page): moods and routes are set-up, not stage.
- New page icons: JOURNEY (a path), FADE OUT (a fading wedge), STORE (save arrow), Safety (a shield), mutes.
- Morph Target now lists the programs with their names and in the MPC's order (since 1.48 the names were in
  the old order).
- Same sound: with every live control at rest every factory program and your projects play exactly as before.

## 1.59.0 — Sparks: how many Hawking sparks
- **A new knob, Sparks**, on the HORIZON page (third column, bottom, on the row of Redshift; Q-Link 3 of the
  page): how many Hawking sparks the Black Hole throws out. **Off** = none; **Sparse** (50 %, the new default)
  = rare sparks that start only from Horizon 60 %, at most about one a second; **Shower** (100 %) = as many as
  in 1.58 (from Horizon 35 %, up to two or three a second). The more sparks, the slightly louder they are.
  The white hole's burst of sparks (the second COLLAPSE press) follows it too: three at 100 %, none at Off.
- **A warmer voice for the sparks**: rounder, like a celesta or a music box far away, instead of glass
  (chosen by ear among six versions at the same level).
- **Sparser by default**: every factory program is at Sparse, except *BHL Hawking Sparks*, which keeps its
  shower (100 %, as many sparks as in 1.58). Your projects from before load at Sparse.
- The value says it: *Off*, *Rare*, *Sparse*, *Often*, *Shower*. Hold Mode left this page (it is on QUICK, same
  place). MUTATE never touches Sparks.
- Same sound otherwise: at Horizon 0 every factory program and your projects play exactly as before.

## 1.58.0 — softer Hawking sparks
- **The Black Hole's Hawking sparks are quieter and softer**: about 6 dB lower, and they now follow the drone's
  volume (they fade with it). Before, with COLLAPSE on a bright program (ARP Init, with its delay and shimmer)
  they stood out sharply over the darkened drone; now they glitter inside it.
- **A new sound for them**: less a strike on a crystal glass, more a soft twinkle. Each spark swells in gently,
  is less metallic, has no glassy top and shimmers with a quick tremolo, like a star.
- Same sound otherwise: at Horizon 0 every factory program and your projects play exactly as before.

## 1.57.0 — the XY pad
- **An XY pad on the HORIZON page** (PLAY, second page, second column): drag one finger across and up and two
  things move at once. Bottom left is rest; the further you go, the more happens. Slow diagonal gestures are
  what it is for.
- **Every program decides what the pad moves.** The BHL programs: across = **into the Black Hole** (Horizon,
  as far as Macro 1 takes it; Singularity: out of it). Every other program: across = **brighter** (darker on a
  bright program), up = **more space** (reverb). The two values say it: *Horizon 40 %*, *Bright 40 %*,
  *Reverb 70 %*.
- **Your own gestures**: XY X and XY Y are new **sources** in the mod slots (at the end of the Src list, after Vox
  LFO). Every program already has them in its slots 8 and 7 (MOD 5-8 page): change the destination or the depth
  there and the pad moves whatever you like, any of the 41 destinations.
- **Smooth**: the pad glides (~80 ms), so a jump of the finger never clicks. Above the pad the same two values
  are knobs (Q-Links 2 and 6 of the page), for exact moves and in case the pad does not draw on your MPC.
- The pad is **saved with your project**; a program change brings it back to rest; **MUTATE never touches it**
  (nor its slots).
- Same sound: at rest every factory program and your projects play exactly as before. A project from 1.56 keeps
  its own mod slots, so there the pad moves nothing until you route it.

## 1.56.0 — chords move the whole key
- **Chord Prog now carries the whole sky with it** (Prog Mode **Parallel**): the **Constellation stars**, the
  **sympathetic Strings**, **Water**'s tuned drops and the Black Hole's **Hawking sparks** follow each chord
  instead of staying in the key. Before, on IV or V the stars and strings still rang the old key over the
  new chord; now they move with the drone.
- **Musical, no clicks**: a ringing star glides to the new chord together with the drone (in Prog Glide); the
  strings glide too, without being struck again; a new water drop starts on the chord it falls in, one that is
  already ringing keeps its note (a drop does not bend). With a very short Prog Glide (under ~150 ms) the
  strings fade out and back in on the new notes instead.
- **Diatonic** stays as it was: there the stars and drops already take the moved chord's notes and the strings
  ring the scale, which holds every chord of the progression.
- Works together with the **Redshift** of the Black Hole: both move the same layers.
- Same sound for every factory program and your projects: no factory program uses Chord Prog with stars,
  strings or water. Try it: PRG Pop Drone, then switch CONSTELL on (STARS page) and raise Str Mix.

## 1.55.0 — more to move
- **14 new destinations** for the mod slots, the macros, pad pressure and the wheel: **Cross FM**, **XFM Tone**,
  **Sub1 Lvl**, **Sub2 Lvl**, **Sub Div** (both subharmonics step along /2 /3 /4 /6 /8 /12 /16), **Amp Sus**,
  **Atk Crv**, **Rel Crv** (the envelope's shape), **Flt Mode** and **F2 Mode** (step through the filter types),
  **F2 Ofs** (filter 2's offset), **Flt FM**, **Shm Blnd** and **Shm Mode**. Put an LFO on Flt Mode and the
  filter changes type with the beat, a macro on Cross FM roughens the drone, the wheel on Sub Div drops the
  subharmonic a step at a time. They are at the end of every Dest list: your routes keep what they did.
- **No clicks**: the stepped ones (Sub Div, Flt Mode, F2 Mode, Shm Mode) change only when the route has really
  moved (a slow LFO does not flicker between two values) and crossfade; a route on Amp Sus never stops a
  held drone. A route can open a module that is at 0 (Cross FM, a subharmonic, Flt FM, Shim Blend).
- **MUTATE moves more**: Cross FM, the subharmonics (levels and divisions), the filter type (among BP / HP /
  Notch), filter 2, Flt FM, Shim Blend and Shim Mode, each only when your sound already uses it (MUTATE never
  switches a module on), and the envelope's shape (Atk / Rel Curve; Decay and Sustain when Sustain is under
  100 %). Attack and Release stay. The locks cover them: Lock Osc (Cross FM, subharmonics), Lock Filter (filter
  modes, filter 2, Flt FM), Lock FX (Shim Blend / Mode), Lock Mod (the envelope's shape).
- Same sound: every factory program and your projects play exactly as before.

## 1.54.0 — eight Black Hole programs
- **A new family, BHL** (at the end of the list, after LOOP): eight programs that play the Black Hole.
  **BHL Init** (Start Here near the hole), **Slow Fall** (a dark pad that sinks for a whole minute when you
  press COLLAPSE), **Accretion Disk** (the noise disk orbiting your head: use headphones), **Hawking Sparks**
  (bright sparks out of the dark), **White Hole** (a bright choir outside the hole: COLLAPSE, then press again
  to bounce back out), **Spaghetti** (the unison stretches apart), **Event Horizon** (hovering at the edge)
  and **Singularity** (inside: an octave down, time stopped, the reverb frozen).
- **Macro 1 is the Horizon** in every BHL program (in Singularity it pulls you out); the other three macros
  are made for each sound. All eight play at the same loudness as the other programs.
- **They stay in tune**: a BHL program either only darkens (Redshift 0) or sits a whole fourth, fifth or
  octave down, so what you play fits the key. Turning Horizon glides the pitch between them.
- Same sound otherwise: every other program and your projects play exactly as before (their numbers too).

## 1.53.0 — the Black Hole
- **A new page, HORIZON** (the Black Hole; press PLAY again from QUICK): fall into a black hole with the drone.
  **Horizon** (0–100 %) says how close you are. As it grows, **time slows down** (the filter sway,
  the evolution, the LFOs, Gravity, drift, wow and the free stars slow towards a near stop, the echoes
  stretch), the **pitch falls** (everything together: the drone, its chord tones, the stars, the water
  notes, the strings) and the sound gets **darker**, an **accretion disk** of noise starts to orbit around
  your head (faster and faster), the unison is **stretched** wider and wider ("spaghettification"),
  rare bright **Hawking sparks** fly out, and from 90 % the reverb **freezes**: the sound is trapped.
  Horizon 0 is the normal Nebula, exactly as before.
- **COLLAPSE** (every press acts): the first press makes you fall in, Horizon slides to 100 % over
  **Fall Time** (5–60 s, 20 s by default); the second press is a **white hole**: you bounce back out to
  where the Horizon knob is, with a burst of sparks. The pad shows **Falling**, **Inside**, **Bounce**,
  **Ready**. A program change does not stop a fall.
- **Redshift** (0 to −12 semitones, −12 by default): how far the pitch falls at the horizon; 0 = only darker.
- **Horizon is a mod destination** (mod slots, macros, Express): an LFO or a macro can pull you in.
  MUTATE never touches the Black Hole (it is a performance gesture).
- **Pages**: HORIZON is the second page of PLAY (Horizon, COLLAPSE, Fall Time, Redshift; then your
  four Macros, HOLD and MOMENT as on QUICK); **MAC B-C moved to the FX key** (fourth page).
- Same sound otherwise: every program and project plays exactly as before (Horizon 0).

## 1.52.1 — the looper's first switch-on reads right (Nebula FX 1.11.4)
- **Loop no longer says "Load" for ever the first time.** The first time an instance's looper is switched
  on (Loop or LOOP REC) its memory is made in a few hundredths of a second; the status read **Load** then
  and, on the MPC Live III, stayed on the screen until the page was redrawn. Now it reads **Loading** for
  that moment and the screen goes back to the normal status (On, Wait, Rec, ...) by itself.
- **Nebula FX: Ens Depth glides.** Turning Ens Depth quickly (or a macro moving it) stepped the chorus
  depth every few milliseconds, a faint zipper (FX program 14, *SYNTH Wide Ensemble*, when you turn it). It
  now glides smoothly, like Rev Mix and Width since 1.11.2.
- Same sound otherwise: programs and projects play as before.

## 1.52.0 — more real water
- **Rain is real rain now.** The Rain scene plays a recording of rain on a puddle (CC0, from
  BigSoundBank) in random pieces with slow gusts, so it never repeats; Scene Amt still sets how hard it
  rains (heavier = denser). The big tuned drops and the thunder are as before. The old sine patter was
  heard as "drops on a plate".
- **Cave is a real cave.** Four drip points, each with its own pace, note, distance and side, in a small
  stone space (its reverb time and first echoes measured on real cave recordings). Far drips are softer,
  darker and further into the reverb. Scene Amt now sets the cave's size (0.8-2.4 s of reverb) instead of
  the echo amount; the 0.43 s ping-pong echo is gone.
- **One drop.** After listening tests the recorded-drop replica (Drop Source "Real") stayed as the most
  natural drop, so it is now the drop of every scene and **Drop Source is gone from the WATER page** (its
  knob slot is free). Projects and programs that used "Synth" drops now play the Real one (WTR Shoreline
  among the factory programs).
- **The Water bed no longer repeats** every 14 s: each side plays random pieces of it, crossfaded.
- WTR programs: same level as before (Rain Garden and Cave Drips matched to their 1.51 water level).
  Everything else sounds exactly as before, and with WATER off nothing changed.

## 1.51.2 — clearer words on the screen (Nebula FX 1.11.3)
- **Chaos Rate says how fast it moves**: "Still", "Slow", "Wave", "Fast" with its value ("Slow 0.20 x"); it
  showed a bare number.
- **Nebula FX: every column caption says what its block does**, as in Nebula: "SPACE · ROOM & FREEZE",
  "ECHO · DELAY & CHORUS", "FOLLOWER · INPUT LEVEL", "3D · HEADPHONE SPACE" (they read "SPACE", "ECHO", ...).
  **Shim Intvl** reads "+12 st" / "+7 st" / "+19 st" / "-12 st" as in Nebula, **Dry/Wet** gets a word too
  ("Blend 50 %"; "Dry" and "Wet" at the ends as before), and Chaos Rate the same words as in Nebula.
- Only texts changed: same sound, programs, projects, Q-Links and Knob FX mapping.

## 1.51.1 — the looper's memory only where you use it
- **Several Nebulas use less RAM.** The looper keeps its take (up to 64 s of audio, about 11 MB) in memory;
  until now every Nebula instance reserved that memory when it loaded, looper used or not. Now only an
  instance whose looper you switch on (Loop or LOOP REC) takes it. Eight Nebulas with the looper off leave
  about 90 MB more to the MPC.
- The first time an instance's looper is used, its status reads **Load** for a moment (1.52.1: "Loading", and the screen updates by itself) (a few hundredths of a
  second) while that memory is made; a LOOP REC press made then waits and records as soon as it is ready.
  A project saved with Loop On gets it while it loads, so its looper is ready as before. If the MPC has no
  memory left, the status reads **No RAM** and the looper stays off (press again to retry).
- Same sound, same projects, same programs.

## 1.51.0 — every program at the same loudness
- **Switching programs no longer jumps in level.** Every factory program now plays at the same loudness
  (measured the way you hear it, −19.8 LUFS ±1 LU with a held chord). Only the program's **Master** changed;
  the sound itself is exactly as before, and nothing comes closer to the output limiter.
- **Quieter** (the older programs played at full Master and were up to 7 dB louder than the rest):
  NEB Faded Memory −1.7 dB, NEB Shimmer Halo −3.9; DRM Orbit Pad −3.9, Glass Nebula −6.5, Stardust Pluck −2.5;
  COS Deep Space Drone −6.7, Event Horizon −6.4, Cosmic Choir −6.2; MEL Lost Signal −4.5, Faded Postcard −4.3,
  Old Observatory −3.6; FRZ Frozen Moon −5.5, Ice Cathedral −6.7, Still Aurora −6.3; ABY Solar Wind −3.6,
  Dark Matter −1.5, Abyssal Tide −4.2; MOV Gravity Well −3.9, Comet Trail −6.6, Strange Attractor −1.0,
  Wandering Choir −1.4; COL Cosmic Choir −5.9, Glass Resonance −6.3, Vowel Dusk −3.8; TEX Scan Drift −2.0;
  WTR Raindrops −3.1, Shoreline −2.3, Cave Drips −3.7, Abyssal −4.1, Ice Lake −2.4, Sync Drops −1.2;
  STR Constellation −5.8, Distant Lights −4.5, Night Bells −4.4; PLS Breathing Gate −1.1; MAC Dawn Ritual −1.3,
  Storm Front −1.4; PRG Pop Drone −1.1, Circle Bells −1.1.
- **Louder**: ABY Sonar Pulse +1.2 dB, ABY Deep Strum +1.0, TEX Choir Steps +1.0, WTR Rain Garden +1.8,
  SUB Deep Floor +1.0, SUB Club Drone +1.2.
- The other 103 programs are unchanged. **Your projects and saved presets are unchanged**: they keep the
  Master they were saved with (load the factory program again to get its new level).
- Nebula FX: measured too, its programs were already matched to the level of the dry signal; unchanged.

## 1.50.3 — tested to the limit (Nebula FX 1.11.2)
- **No more faint zipper when you turn Rev Mix or Space slowly.** Turning the knob a little at a time stepped
  the dry / wet balance, a soft crackle you could hear on dark drones (ABY Dark Matter). It now glides.
  Nebula FX 1.11.2: the same for **Rev Mix** and **Width**, and the input ducking of **VOX Ducked Bloom** is
  smoother.
- **Every factory program has been put through a stress test**: all 148 programs in Eco, Normal and High, at
  every block size the MPC uses and at 44.1 and 48 kHz, with HOLD, program changes while notes sound, MUTATE
  and random knob jumps; 3 minutes of HOLD per program and 30 minutes of the heaviest one; long release tails.
  Nothing else needed fixing: no silences, no runaway levels, no overs, no clicks, no CPU spikes in the tails.
- **Your projects are safe.** Projects saved with Nebula 1.12 up to 1.50.1 (and Nebula FX 1.8 up to 1.11.1)
  load and sound as they did, and a damaged project file can no longer upset the plugin.
- The sound of the factory programs and of your projects is exactly as in 1.50.2 (Nebula FX: as in 1.11.1,
  except the smoother ducking of VOX Ducked Bloom).

## 1.50.2 — sea waves that sound like the sea
- **Waves no longer crackle.** The foam of the WATER waves was a harsh, crackling hiss reaching up to the
  top of the spectrum. It is now soft and wide: it breaks bright, darkens as the water pulls back, fizzes with
  tiny bubbles, and each wave's tail fades out instead of being cut by the next-but-one wave.
- Only programs and projects with **Waves** above 0 sound different (WTR Shoreline among the factory programs);
  everything else is exactly as in 1.50.1.
- **New licence.** Nebula and Nebula FX are now under the PolyForm Noncommercial License 1.0.0 (see
  [LICENSE](LICENSE)): free to use, change and share for any noncommercial purpose, but not to be sold or used
  commercially. The sound does not change.

## 1.50.1 — nothing hides on the screen
- **What the Q-Links move is always on the screen.** Star Rate / Star Div, Delay Time / Div, the LFO Rate / Div
  knobs, Orbit Div, Orbit Len, Mono Freq and Planet no longer disappear when their switch picks the other one:
  they stay in place, dimmed, and still work (touch, Q-Link). A free rate not in use reads "Free: 2.0 s".
- **The page texts are back on the MPC.** The names in the boxes at the top right (the signal flow), the
  captions above the columns and the subtitle beside the logo were empty boxes on the MPC Live III: they show again.
  Nebula FX 1.11.1 the same.
- The sound, the presets and your projects are exactly as in 1.50.

## 1.50.0 — knobs that say what they do
- **Values in words.** Turn a knob and its value tells you what you hear, with the number beside it:
  Cutoff "Dark 600 Hz" → "Warm 2.2 kHz" → "Airy 12 kHz", Rev Size "Room" → "Hall" → "Church" → "Cosmos",
  Drift "Steady" → "Seasick", Grain Size "Dust" → "Grains" → "Smear", Evo Speed "Glacial" → "Fast",
  every LFO "Still" → "Slow" → "Wave" → "Pulse" → "Flutter", Delay Feedback "Single" → "Endless". Drone
  and Space read "As set" in the middle (the preset as it is). The full list is in the
  [manual](docs/MANUAL.md#how-the-screen-talks) ("Telling values and captions").
- **Captions that explain.** Every block of four says what it is for: "CROSS FM · VOICES RING",
  "FILTER 2 · 2ND COLOUR", "MOMENT · SAVE & RETURN", "AUTO SOURCES · RATES".
- The sound, the presets and your projects are exactly as in 1.49. Nebula FX 1.11 gets the same words.

## 1.49.0 — lighter on the MPC
- **Less CPU, the same sound.** The voice filter modes BP / HP / Notch, the second filter and Flt FM, the High
  quality tape and the shimmer's Blend / Reverse voices cost less; every preset and every project sounds exactly
  as before, in Eco, Normal and High.
- **CPU Guard** (TEXTURE page, top right): set a budget (60 %, 40 % or 25 %) and if this Nebula ever uses more
  CPU than that, it thins itself a step at a time (fewer unison oscillators, then fewer voices for new notes)
  without a click, and comes back by itself when there is room again. **Off** by default (nothing changes).
  Useful with many tracks on one MPC. It stays as you set it when you change preset.

## 1.48.0 — easier to start
- **Presets in sound families.** The preset list now starts with **Start Here** (the classic Nebula pad) and
  goes family by family: the core sounds first (NEB, DRM Dream, COS Cosmic, MEL Melancholy, FRZ Frozen,
  ABY Abyss, MOV Movement, EXP Expression), then one family per module, each opened by its **Init**
  (SHM Shimmer, COL Colour, GRN Grain, SYM Strings, TEX Texture, WTR Water, STR Stars, ARP Strum, PLS Pulse,
  SUB Mono Bass, SBH Subharmonics, FLT Filter, XFM Cross FM, ENV Envelope, MAC Macros, PRG Chord progressions,
  LOOP Looper). Every preset sounds as before; five were renamed (Init Nebula → Start Here, Soft Glow /
  Faded Memory / Shimmer Halo → NEB …, PLY Three Over Two / Five Four Harp → PLS …).
- **Four macros in every preset.** Turn Macro 1–4 on QUICK and they do something musical straight away:
  **Macro 1** brighter (or darker on a bright preset), **Macro 2** more shimmer, **Macro 3** towards the second
  oscillator or wider, **Macro 4** the preset's own module (water, texture, grain, strings, pulse, strum,
  vowels) or more echo. At 0 every preset sounds exactly as before.
- **Macros say what they do**: "Bright 40 %", "Shine 0 %", "Layer 70 %", "Water 20 %".
- Your projects from 1.47 and older load with the same preset and the same Morph Target.
- A quick start: [the first 5 minutes on the MPC Live III](README.md#your-first-5-minutes)
  (in Italian in the tutorial and on the printable cheat sheet).

## 1.47.0 — a new page map
23 pages, at most four per function key; QUICK gathers the Moods, the Macros, HOLD and the moment buttons;
LOOPER on PLAY, RESONATE on the FX key; every control always on the same Q-Link; a golden halo on a module
that is off.

## Earlier versions
- **1.46.0** — Italian tutorial up to date; PRG Diatonic Minor 2 dB quieter (it was too loud).
- **1.45.0** — Binaural: Gravity's orbit and a Flyby can pass behind your head.
- **1.44.0** — CAPTURE / RECALL and your projects also keep the Chaos, Walk and Vox LFO movements.
- **1.43.0** — Looper takes up to 64 s (16 bars at 60 BPM).
- **1.42.0** — Diatonic chord progressions (the chord quality follows the scale); 3 PRG presets.
- **1.41.0** — Binaural 3D space for headphones (Gravity, Flyby and Pan moves around your head); 2 presets.
- **1.40.0** — Looper / resampler: record 1–16 bars and play them back slower, faster, reversed or into Grain;
  3 LOOP presets.
- **1.39.0** — Chord progressions that follow the MPC's song position; 4 PRG presets.
- **1.38.0** — Macro 1–4: four knobs, three destinations each; 3 MAC presets.
- **1.37.0** — New movement sources: Chaos, Walk, Follow (the level) and a per-voice LFO; 4 presets.
- **1.36.0** — Water locked to the tempo, eight new modulation destinations, MUTATE over more modules.
- **1.35.0** — A full amp envelope (Decay, Sustain, curves); 5 ENV presets.
- **1.34.0** — Cross FM between the voices; 5 XFM presets.
- **1.33.0** — Subharmonics and Pulse / Strum polyrhythms; 5 presets.
- **1.32.0** — Shimmer intervals, a fifth blended in, Reverse / Swell shimmer; 5 SHM presets.
- **1.31.0** — Multimode filter (LP / BP / HP / Notch / Comb, a second filter, filter FM); 5 FLT presets.
- **1.30.0** — A more telling screen: family colours, icons, values with units, dimmed modules that are off.
- **1.29.0** — A clearer screen with a QUICK first page.
- **1.28.0** — 100 presets, an Init per family.
- **1.27.0** — Strum, a slow arpeggio of the chord over the drone.
- **1.26.0** — Pulse, a tempo-synced gate / tremolo.
- **1.25.0** — Mono Bass: the lows in mono.
- **1.24.0** — MUTATE locks (keep the oscillators, filter, FX or modulation out of a mutation).
- **1.23.0** — MUT BACK / MUT FWD through the last 8 mutations.
- **1.22.0** — Water: drops, rain, a cave, bubbles, ice, waves and the abyss, tuned to the key.
- **1.21.0** — Clearer controls: family colours, linked marks, values that say what they do.
- **1.20.0** — Texture: play WAV files (5 included, or your own) on every voice.
- **1.19.0** — Modulate Grain and the strings.
- **1.18.0** — Sympathetic strings that ring along with the drone.
- **1.16.0** — Spectral Freeze, a freeze without beating.
- **1.15.0** — Grain, a granular cloud made from the drone.
- **1.14.0** — Program Morph: glide towards another preset.
- **1.13.0** — Tempo sync for the LFOs and the evolution.
- **1.11.0** — MUTATE, instant variations, and a bigger sound bank.
- **1.10.0** — Colour: vowel formants and a resonator tuned to your notes.
- **1.9.0** — Quality: Eco / Normal / High.
- **1.8.0** — Lush reverb mode.
- **1.7.0** — Express: pad pressure and the mod wheel.
- **1.0 – 1.6** — The drone engine: Hold, evolution with CAPTURE / RECALL, harmony and tuning, moods,
  movement (LFOs, Gravity, Flyby), Constellation stars.
