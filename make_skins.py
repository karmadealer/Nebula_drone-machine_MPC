"""make_skins.py - Nebula's Plugin Skins in the agreed "Proposta A" design.

The MPC has six function keys. 1.47 (UI phase 1) groups Nebula's 23
pages on them, at most four per key (pressing the same function key again cycles its sub-tabs,
docs/ui-reference.md 3.5; Q-Links.json Tab = key, SubTab = sub-tab):
    1 PLAY    PERFORM (1.79, was LIVE 1.60) / QUICK / SOUNDS (1.73) / DUO (1.74) / HOR LOOP (1.74: Black Hole, looper)
    2 SOUND   ENGINE / TEXTURE / FILTER (+ amp envelope) / OSC MOD (+ filter LFO)
    3 LAYERS  HARMONY (+ chord progression) / STARS / CLOUD / WATER / COSMOS (1.62)
    4 FX      FX / REVERB / RESONATE (Colour + Strings)
    5 MOTION  EVOLVE / ORBIT / MUTATE / MOVE / JOURNEY (1.60) / RHYTHM / STEPS / ARP CITY (1.61, City 1.67)
    6 MOD     MACROS (1.60: from PLAY) / MAC B-C (1.83: from FX) / LFO / MOD 1-4 / MOD 5-8 / EXPRESS (+ mod sources) / MIXER (1.60; 1.79: the
              set-up page, last)
and sets the "Program Mode Q-Links" to the 16 performance controls instead of the first 16
parameters (unchanged since 1.29; 1.47 removed the PERFORM page that mirrored them). A parameter on
more than one page sits in the same column and row on every page (build(fixed=True) checks it).
Every page shows the signal flow (FLOW, top right) with its own stages lit, and the switches whose
value is a state (STATUS: Held n, Exact / Approx, Gen n, n steps) as status pads.

ui.json stays the source of which parameter sits where; skin_build.py draws the pages (nebula
background, glass panel per Q-Link column, metal knobs, pads, segments) with skin_art.py / skin_knobs.py, looks in skin_theme.py.
After changing ui.json or parameters:
    python tools/build.py plugins/Nebula          (writes build/params.json)
    python plugins/Nebula/make_skins.py           (regenerates plugins/Nebula/skins/)
    python tools/build.py plugins/Nebula          (copies skins/ into the plugin folder)
Artwork shared by all pages is cached in build/skin_art/ (delete it after changing skin_art.py).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import skin_build  # noqa: E402

# Function keys and their sub-tabs, in ui.json page order. 1.47 (UI phase 1): 23 pages, at most four
# per key; the live pages first (QUICK, LOOPER), the rare ones last (MAC B-C). PERFORM is gone (the
# Program Mode Q-Links below are unchanged), AMP joined FILTER, CHORDS joined HARMONY, SOURCES joined
# EXPRESS, LOOPER moved to PLAY and RESONATE to key 4 (renamed FX: FX, REVERB, RESONATE).
# 1.53: HORIZON (the Black Hole page; a tab name has at most 8 characters) is PLAY's second tab (one press of PLAY from QUICK: the Black Hole is a performance page,
# QUICK with the Moods column replaced by Horizon / COLLAPSE / Fall Time / Redshift); MAC B-C, the rarest page,
# moved to the free fourth slot of the FX key. 24 pages: every key now holds four.
# 1.59: HORIZON's column 3 ends with Sparks (how many Hawking sparks) instead of Hold Mode (on QUICK), on the
# Redshift row.
# 1.60 (live performance): 28 pages (MPC limits: 8 sub-tabs a key, 32 tabs). LIVE opens PLAY (macros, XY pad, the
# bar-quantized actions, the 8 scene pads); SET LIST (8 favourite programs as pads, Seamless) closes it. MACROS moved to
# MOD (moods and routes are set-up, not performance), MIXER (layer mutes, Swell / FADE OUT, Safety, pad and CC maps)
# closes LAYERS, JOURNEY (scene glide, quantize, the 4-leg trip) closes MOTION. HORIZON's column 2 is the macros
# again (the XY pad moved to LIVE).
# 1.61 (rhythm): 31 pages. MOTION ends with RHYTHM (step gate, grid, Euclid layers, Duck), STEPS (the 16 step
# levels, column = four steps) and ARP (the Strum upgrades; its Strum column sits where ORBIT has it, Human where
# RHYTHM has it). One tab is left for Cosmos (MPC limit 32).
# 1.62 (Cosmos): 32 pages, the MPC limit. COSMOS (the space-radio stage) follows WATER on LAYERS (MIXER, the layer
# mutes, still closes it); its columns: the stage (switch, level, key, width), whistlers & chorus, the pulsar,
# hiss & static & tone. Mute Cosmos sits on MIXER under Mute Texture / Mute Fade.
# 1.63 (UI pack): a module's switch or Mix is the top Q-Link of its column on every page (CLOUD: Grain Mix / Tex Mix,
# RESONATE: Formant Mix / Str Mix moved up from row 4; MIX_TOP checks it), a "try this" line under the panels of
# every page (TRY), and an Init Layer pad row on MIXER (column 4 rows 3-4: one named pad per layer, no Q-Link).
# 1.64 (extras): still 32 pages. Mut Dir on MUTATE (column 3 under Mutate Harm), the Satellite in STARS' empty
# column 4, Endless in EVOLVE's empty column 3, Tide Time / Tide Bars under Stability in EVOLVE's column 2.
# 1.65 (brass voice): still 32 pages. Sub Shape in ENGINE's last free slot (column 4 row 4); OSC MOD regrouped: column 1
# both subs (Sub2 Level under Sub1's controls, MIX_TOP_EXCEPT), column 2 the filter envelope (Amt / Atk / Fall / Sus),
# column 3 Cross FM with Env Bite under XFM Tone, column 4 the cutoff modulators (filter LFO, Vel Bright, Key Track);
# VLFO Delay on MOVE column 4 row 3 (under Fly Note). LP24 Warm (Flt Mode) and POWER (Press / Wheel Dest) need no slot.
# 1.66 (effects): still 32 pages. FX gets a fourth row, each new control under its own module: Ens Mode under Ens Depth
# (column 1), Dly Sat under Dly Tone (column 2: the feedback's colour), Dly Mode under Dly Time (column 3: how the
# echoes are placed); column 4 stays empty. Vast is Rev Mode's third choice (REVERB, no slot).
# 1.80 (PP Ratio): still 32 pages. PP Ratio on FX column 4 row 1 (caption PING-PONG · L:R; a column panel grows from
# row 1, so a lone control sits at the top, as CPU Guard on TEXTURE), shown while Dly Mode is Ping-Pong.
# 1.67 (City): still 32 pages. ARP is now ARP CITY (8 characters): the City ambience fills its free slots, column 4 the
# layer (CITY, City Scene, City Level, City Tone), column 2 under Accent the events and the distance (Event Rate, Event
# Mix, Distance). City Width in COSMOS' last slot (column 4 row 4), Mute City on MIXER under Mute Cosmos; the Init Layer
# pads gain City.
# 1.73 (SOUNDS): still 32 pages. SOUNDS takes SET LIST's place: the factory programs by type of sound, twelve buttons a
# page (skin_build sounds_page). Fav 1-8 and Set List stay in the engine (old projects, Pad Notes), on no page.
# 1.74 (DUO): still 32 pages. HORIZON and LOOPER are one page, HOR LOOP (a tab name has at most 8 characters): column 1
# the Black Hole, 2 the loop, 3 Master and HOLD, 4 playback and Sparks; what they repeated (macros, moment) is on QUICK.
# DUO takes the free place: Root / Scale in their HARMONY cells, RELEASE in its QUICK cell, eight chord pads. The SOUNDS
# footer gets a SOLO / BED switch (Sound For: touch only, the page's four Q-Links are its column 1).
# 1.75: DUO gains DUO Pair, Progression (dimmed unless DUO Chords is Auto) and Chord Bars; Pedal moves to column 4. DUO
# Split and BED Octave, set once, move to HARMONY's two free cells.
# 1.76 (clearer modulation): still 32 pages. MOD 1-4 and MOD 5-8 get a strip of ready-made examples in their free row 4
# (EXAMPLES); their cells say WHO MOVES / WHAT MOVES / HOW MUCH (HINTS).
# 1.77 (the BED is yours): still 32 pages. DUO starts with SET AS BED, EDIT, BED Volume and NEW CHORD; the controls of
# chord modes stand there only when Chords By is not Played. Root, Scale and RELEASE are on HARMONY and QUICK, the
# BED's program on SOUNDS with EDIT on BED. Every page says which sound it works on (skin_build DUO).
# 1.79 (easier to use): still 32 pages (the MPC limit). PERFORM takes LIVE's place and keeps its columns 1-3 (the
# bar actions, the macros, STORE / HOLD / the scene pads); column 4 is DUO's SET AS BED and NEW CHORD over the XY
# pad (XY X / XY Y are now the Q-Links of rows 3-4, under the pad). MIXER (Safety, Pad Notes, CC Map: the set-up
# page) moves from LAYERS to the end of MOD, the last page. Every page shows where it is (skin_build page counter).
# DUO gains Chord Pad (column 4 row 4: a note that taps NEW CHORD); its As Played help card is three rows high.
# 1.81: still 32 pages, every cell of DUO in use: Chord Bars gains a fifth choice, Taps (NEW CHORD / Chord Pad step Auto's
# progression), in its own cell. The ORB programs join the SOUNDS page's lists (NebulaSounds.h).
# 1.83 (calmer, clearer skin): still 32 pages. MAC B-C follows MACROS on MOD (it closed FX since 1.53). STEPS is sixteen
# faders. The buttons that act at every press say Tap (ACTIONS), plain switches carry a power symbol, gold only marks a
# module to switch on.
GROUPS = [["PERFORM", "QUICK", "SOUNDS", "DUO", "HOR LOOP"], ["ENGINE", "TEXTURE", "FILTER", "OSC MOD"],
          ["HARMONY", "STARS", "CLOUD", "WATER", "COSMOS"], ["FX", "REVERB", "RESONATE"],
          ["EVOLVE", "ORBIT", "MUTATE", "MOVE", "JOURNEY", "RHYTHM", "STEPS", "ARP CITY"],
          ["MACROS", "MAC B-C", "LFO", "MOD 1-4", "MOD 5-8", "EXPRESS", "MIXER"]]

# 1.79: controls PERFORM gathers from other pages in another cell (fixed=True allows these, on this page only).
FIXED_EXCEPT = {("PERFORM", "SET AS BED"), ("PERFORM", "NEW CHORD")}

# Program Mode Q-Links (knob number: parameter name), the PERFORM page of 1.29-1.46 (1.47 keeps them):
# columns top to bottom = Q-Links 13, 9, 5, 1 / 14, 10, 6, 2 / ...
PROGRAM_QLINKS = {
    13: "Drift", 9: "Wow", 5: "Evo Speed", 1: "Evo Depth",
    14: "Osc1 Morph", 10: "Unison", 6: "Cutoff", 2: "Resonance",
    15: "Shimmer", 11: "Bloom", 7: "Space", 3: "Spread",
    16: "Dream", 12: "Memory", 8: "Variation", 4: "Master",
}


# Column captions (Q-Link columns, left to right); "" = no caption. 1.50: "NAME · WHAT IT DOES", so
# a block says what it is for (and explains the terse control names under it); at most CAP_MAX
# characters (the caption pill must stay inside its column).
CAP_MAX = 22
CAPTIONS = {
    "QUICK": ["MOODS · ANY PROGRAM", "MACROS · THIS PROGRAM", "HOLD · KEEP THE DRONE", "MOMENT · SAVE & RETURN"],
    "PERFORM": ["ACTION · ON THE BAR", "MACROS · THIS PROGRAM", "SCENES · TAP TO GLIDE", "DUO · BED, THEN XY PAD"],
    "SOUNDS": ["1 · TYPE OF SOUND", "2 · TAP A SOUND", "", ""],
    "MIXER": ["OUT · SWELL & SAFETY", "MUTE · LAYERS", "MUTE · MORE LAYERS", "MIDI · INIT A LAYER"],
    "COSMOS": ["COSMOS · SPACE RADIO", "WHISTLERS & CHORUS", "PULSAR · STAR CLOCK", "HISS, TONE, CITY WIDTH"],
    "JOURNEY": ["JOURNEY · SLOW TRIP", "LEG TIME · MINUTES", "SCENES 1-4 · THE TRIP", "LEG CURVE · HOW"],
    "RHYTHM": ["GATE · CHOPS THE DRONE", "GRID · STEP & SWING", "EUCLID · HITS IN KEY", "DUCK · BREATHE ON BEAT"],
    "STEPS": ["STEPS 1-4 · LEVEL", "STEPS 5-8 · LEVEL", "STEPS 9-12 · LEVEL", "STEPS 13-16 · LEVEL"],
    "ARP CITY": ["ARP · ORDER & CHANCE", "ACCENT & CITY EVENTS", "STRUM · CHORD STRUMS", "CITY · AMBIENCE LAYER"],
    "DUO": ["BED · MAKE IT, EDIT IT", "BALANCE · BED & SOLO", "CHORDS · WHO LEADS", "HOW IT WORKS"],
    "HOR LOOP": ["BLACK HOLE · FALL IN", "LOOP · RECORD THE BUS", "HOLD · KEEP THE DRONE", "PLAYBACK & SPARKS"],
    "MACROS": ["MOODS · ANY PROGRAM", "MACRO · ONE KNOB", "TARGET A · WHAT MOVES", "DEPTH A · HOW FAR"],
    "MAC B-C": ["TARGET B · WHAT MOVES", "DEPTH B · HOW FAR", "TARGET C · WHAT MOVES", "DEPTH C · HOW FAR"],
    "ENGINE": ["OSC 1 · WAVE & LEVEL", "OSC 1 · PITCH & SUB", "OSC 2 · WAVE & LEVEL", "OSC 2 PITCH · SUB WAVE"],
    "TEXTURE": ["VOICES · HOW MANY", "ANALOG · DRIFT & HISS", "TOP, BOTTOM & WIDTH", "CPU · OVERLOAD GUARD"],
    "FILTER": ["FILTER 1 · BRIGHTNESS", "FILTER 2 · 2ND COLOUR", "ENVELOPE · RISE & FALL", "CURVES & HOLD FADE"],
    "OSC MOD": ["SUBS · OCTAVES BELOW", "FLT ENV · OPEN & FALL", "CROSS FM & ENV BITE", "CUTOFF · LFO, VEL, KEY"],
    "HARMONY": ["KEY · ROOT & TUNING", "DRIFT · DUO KEYS BELOW", "CHORD · ADDED TONES", "PROGRESSION · CHANGES"],
    "STARS": ["STARS · SPARKLE NOTES", "RHYTHM · HOW OFTEN", "NOTES · WHICH PITCHES", "SATELLITE · SLOW LINE"],
    "CLOUD": ["GRAINS · SIZE & RAIN", "GRAINS · PITCH & PLAY", "TEXTURE · SAMPLE BED", "TEXTURE · SCAN & TONE"],
    "WATER": ["WATER · SCENE & LEVEL", "DROPS · RAIN & DRIPS", "BED & SEA · WAVES", "DEEP · UNDERWATER"],
    "FX": ["TAPE · WARMTH & CHORUS", "DELAY · ECHOES & SAT", "ECHO TIME · PING-PONG", "PING-PONG · L:R"],
    "REVERB": ["ROOM · SIZE & COLOUR", "SHIMMER · OCTAVE HALO", "BLOOM · SWELL & FREEZE", "MIX & MONO BASS"],
    "RESONATE": ["FORMANT · VOWELS", "RESONATOR · RINGING", "STRINGS · SYMPATHETIC", "STRINGS · WIDTH & TUNE"],
    "EVOLVE": ["EVOLVE · SLOW CHANGE", "STEADY · TIDE SOURCE", "ENDLESS · RISE FOREVER", "MOMENT · SAVE & RETURN"],
    "ORBIT": ["ORBIT · REPEAT IN BARS", "PULSE · RHYTHMIC GATE", "STRUM · CHORD STRUMS", "POLYRHYTHM & WATER"],
    "MUTATE": ["MUTATE · NEW VARIANT", "LOCKS · KEEP THESE", "KEY & WHICH WAY", "MORPH · BLEND PROGRAM"],
    "MOVE": ["GRAVITY · SWAY & 3D", "FLYBY · PASSING SOUND", "PATH · SPEED & RANGE", "DIRECTION · VIBRATO"],
    "LFO": ["LFO 1 · A MOVING HAND", "LFO 2 · A MOVING HAND", "LFO 3 · A MOVING HAND", "LFO 4 · A MOVING HAND"],
    "MOD 1-4": ["MOD 1 · ONE MOVEMENT", "MOD 2 · ONE MOVEMENT", "MOD 3 · ONE MOVEMENT", "MOD 4 · ONE MOVEMENT"],
    "MOD 5-8": ["MOD 5 · ONE MOVEMENT", "MOD 6 · ONE MOVEMENT", "MOD 7 · THE XY PAD, X", "MOD 8 · THE XY PAD, Y"],
    "EXPRESS": ["PRESSURE · PRESS HARD", "WHEEL · MOD WHEEL", "AUTO SOURCES · RATES", "RESPONSE · HOW FAST"],
}
for _pg, _caps in CAPTIONS.items():
    for _c in _caps:
        if len(_c) > CAP_MAX:
            raise SystemExit("make_skins: caption %r of %s is longer than %d characters" % (_c, _pg, CAP_MAX))
SUBTITLES = {
    "PERFORM": "Perform: Macros, Scenes & DUO", "SOUNDS": "Sounds by Type", "MIXER": "Setup: Mutes, Safety, MIDI",
    "JOURNEY": "Scenes & Journey", "RHYTHM": "Step Gate, Euclid & Duck", "STEPS": "16 Steps: Gate & Steps Mod",
    "ARP CITY": "Arp & City Ambience", "COSMOS": "Cosmos: Space Radio in Key",
    "QUICK": "Space Drone Machine", "HOR LOOP": "Horizon & Looper", "DUO": "Solo over a Living Base", "MACROS": "Moods, Macros & Route A",
    "MAC B-C": "Macro Routes B & C", "ENGINE": "Engine", "TEXTURE": "Texture", "FILTER": "Filter & Amp Envelope",
    "OSC MOD": "Subs, Filter Env, FM & LFO", "HARMONY": "Harmony & Chords", "STARS": "Constellation & Satellite",
    "CLOUD": "Grain & Texture", "WATER": "Water", "FX": "Tape, Ensemble & Delay", "REVERB": "Shimmer Reverb",
    "RESONATE": "Colour & Strings", "EVOLVE": "Evolution, Tide & Endless", "ORBIT": "Tempo, Pulse & Strum", "MUTATE": "Mutate & Morph",
    "MOVE": "Movement, 3D & Vibrato", "LFO": "LFO", "MOD 1-4": "Modulation 1-4", "MOD 5-8": "Modulation 5-8",
    "EXPRESS": "Expression & Mod Sources",
}

# 1.29 signal flow (top right of every page): the audio chain of src/Nebula.cpp ("Signal flow") and
# the stages each page works on. VOICES = oscillators, sub, noise, harmony tones, texture source
# (per voice); FILTER = voice filter + amp envelope, Low Cut, Air; COLOUR / GRAIN / STRINGS = the bus
# stages; LAYERS = stars, water and (1.62) cosmos, mixed in before the FX; FX = tape, ensemble, delay; REVERB =
# shimmer reverb and Freeze; OUT = Master, Mono Bass, limiter. MOTION = evolution, Orbit, MUTATE,
# Morph, movement, LFOs, mod matrix, macros and Express, which act on every stage.
FLOW = {
    "motion": "MOTION",
    "chain": ["VOICES", "FILTER", "COLOUR", "GRAIN", "STRINGS", "LAYERS", "FX", "REVERB", "OUT"],
    "pages": {
        "PERFORM": ["VOICES", "FILTER", "LAYERS", "FX", "REVERB", "OUT", "MOTION"],
        "SOUNDS": ["VOICES", "FILTER", "FX", "REVERB", "OUT", "MOTION"],
        "MIXER": ["VOICES", "GRAIN", "STRINGS", "LAYERS", "OUT"], "JOURNEY": ["MOTION"],
        "RHYTHM": ["VOICES", "LAYERS", "MOTION"], "STEPS": ["VOICES", "MOTION"], "ARP CITY": ["VOICES", "LAYERS", "MOTION"],
        "QUICK": ["VOICES", "FILTER", "FX", "REVERB", "OUT", "MOTION"],
        "HOR LOOP": ["VOICES", "FILTER", "LAYERS", "GRAIN", "FX", "REVERB", "OUT", "MOTION"],
        "DUO": ["VOICES", "FILTER", "REVERB", "OUT"], "MACROS": ["VOICES", "FILTER", "FX", "REVERB", "MOTION"], "MAC B-C": ["MOTION"],
        "ENGINE": ["VOICES"], "TEXTURE": ["VOICES", "FILTER"], "FILTER": ["FILTER"], "OSC MOD": ["VOICES", "FILTER"],
        "HARMONY": ["VOICES", "LAYERS"], "STARS": ["LAYERS"], "CLOUD": ["VOICES", "GRAIN"], "WATER": ["LAYERS"],
        "COSMOS": ["LAYERS"],
        "FX": ["FX"], "REVERB": ["REVERB", "OUT"], "RESONATE": ["COLOUR", "STRINGS"],
        "EVOLVE": ["MOTION", "LAYERS"], "ORBIT": ["MOTION", "LAYERS"], "MUTATE": ["MOTION"], "MOVE": ["MOTION"],
        "LFO": ["MOTION"], "MOD 1-4": ["MOTION"], "MOD 5-8": ["MOTION"], "EXPRESS": ["MOTION"],
    },
}

# 1.29 status pads: switches whose value text is a state (NebulaState.h formatValue).
# 1.60: JOURNEY (where the trip is: "1>3 1:00"), FADE OUT ("Fading 0:12", "Silent") and Safety ("Caught -3 dB").
STATUS = ("HOLD", "CAPTURE", "RECALL", "RE-EVOLVE", "MUT BACK", "MUT FWD", "Loop", "COLLAPSE",
          "JOURNEY", "FADE OUT", "Safety", "DUO", "MUTATE", "STORE", "RELEASE", "FLYBY", "LOOP REC")   # 1.83: every Tap in one size

# Background seeds: 7 + 13 x page index, except where pinned. Pages keep the seed (and the nebula)
# they had before: QUICK = MAIN's, RESONATE = COLOUR's, CLOUD = GRAIN's; 1.47: FILTER keeps
# FILTER's, HARMONY HARMONY's, EXPRESS EXPRESS's, MAC B-C takes MACRO AMT's.
SEEDS = {"QUICK": 7, "ENGINE": 33, "TEXTURE": 46, "FILTER": 59, "RESONATE": 72, "OSC MOD": 306, "CLOUD": 241,
         "HARMONY": 85, "STARS": 21, "WATER": 280, "FX": 111, "REVERB": 124, "EVOLVE": 137, "ORBIT": 215,
         "EXPRESS": 150, "MUTATE": 293, "MOVE": 163, "LFO": 176, "MOD 1-4": 189, "MOD 5-8": 202, "MACROS": 345,
         "MAC B-C": 358, "DUO": 384, "HOR LOOP": 410, "PERFORM": 423, "SOUNDS": 436, "MIXER": 449, "JOURNEY": 462,
         "RHYTHM": 475, "STEPS": 488, "ARP CITY": 501, "COSMOS": 514}


# 1.30: function-key group names (shown before the page subtitle) and the colour the nebula of their
# pages leans to: the family colour its controls mostly carry (skin_art.FAMILY_RGB): PLAY rose
# (levels, hold), SOUND orange (tone), LAYERS gold (key), FX (SPACE until 1.46) sky blue, MOTION
# mint. MOD keeps Nebula's own violet (its controls are motion too, and mint twice would not tell
# the keys apart).
GROUP_NAMES = ["PLAY", "SOUND", "LAYERS", "FX", "MOTION", "MOD"]
TINTS = ["ff8fc4", "ff8848", "ffc850", "6fd3ff", "72eda9", None]   # 1.83: SOUND redder, LAYERS yellower (they looked alike)

# 1.30 dimmed controls: {switch: [controls]}. While the switch is off (a choice / bool at its first
# step, or a 0..100 % amount at 0: the "Off" of its value text) these controls are drawn dimmed on
# every page they are on. They still work (touch, Q-Link): you can set a module up before you turn
# it on.
DIMS = {
    "WATER": ["Bed", "Abyss", "Water Level", "Drop Density", "Bed Level", "Sonar", "Water Scene",
              "Drop Notes", "Waves", "Submerge", "Water Depth", "Scene Amt", "Wave Period", "Water Width", "Water Sync"],
    "CONSTELL": ["Star Sync", "Star Range", "Star Level", "Star Div", "Star Oct", "Star Density", "Star Rate",
                 "Star Tone", "Star Length", "Star Notes", "Star Width"],
    "Grain Mix": ["Grain Size", "Grain Pitch", "Grain Dens", "Reverse", "Grain Spray", "Grain Spread", "Grain Freeze"],
    "Tex Mix": ["Texture", "Tex Scan", "Tex Pitch", "Tex Grain", "Tex Pos", "Tex Tone", "Tex Width"],
    "Str Mix": ["Str Range", "Str Spread", "Str Decay", "Str Detune", "Str Bright"],
    "Formant Mix": ["Vowel", "Vowel Move", "Fmt Shift"],
    "Reso Mix": ["Reso Decay", "Reso Bright"],
    "Pulse": ["Pulse Div", "Pulse Shape", "Pulse Width", "Pulse Poly"],
    "Strum": ["Strum Mode", "Strum Div", "Strum Ring", "Strum Poly",
              "Arp Pattern", "Arp Chance", "Ratchet", "Accent"],   # 1.61: the Arp upgrades act on the strum
    "Step Gate": ["Step Shape"], "Duck": ["Duck Div", "Duck Shape"],   # 1.61
    # 1.62 Cosmos: the stage switch dims the page; the pulsar (off by default) dims its own settings.
    "COSMOS": ["Cosmos Level", "Cosmos Key", "Cosmos Width", "Whistlers", "Whistle Fall", "Mag Chorus", "Chorus Rise",
               "Pulsar", "Cosmic Hiss", "Radio Static", "Cosmos Tone"],
    "Pulsar": ["Pulsar Rate", "Euc Pulsar", "Pulsar Tone"],
    "CITY": ["City Level", "City Scene", "City Tone", "Event Rate", "Event Mix", "Distance", "City Width"],   # 1.67
    "Endless": ["Endless Dir", "Endless Time", "Endless Mode"], "Satellite": ["Sat Pace", "Sat Glide", "Sat Range"],   # 1.64
    "Sub1 Level": ["Sub1 Div"], "Sub2 Level": ["Sub2 Div"], "Cross FM": ["XFM Mode", "XFM Tone"],
    "Gravity": ["Grav Period"],
    "Sub Level": ["Sub Shape"],   # 1.65
    "Flt2 Mode": ["Flt2 Offset", "Flt2 Reso", "Flt Route"],
    "Shimmer": ["Shim Intvl", "Shim Blend"],
    "Drone Voices": ["Voicing", "Chord Oct", "Chord Level"],
    "Dly Mix": ["Dly Sync", "Dly Div", "Dly Time", "Dly Feedbk", "Dly Tone", "Dly Sat", "Dly Mode", "PP Ratio"],   # 1.66: + Sat, Mode; 1.80: + PP Ratio
    "Ensemble": ["Ens Depth", "Ens Mode"],   # 1.66: + Ens Mode
    "Morph": ["Morph Target"],
    "Chord Prog": ["Prog Bars", "Prog Glide", "Prog Mode"],
    "DUO": ["Chords By", "DUO Split", "Pedal", "Progression", "Chord Bars", "BED Volume", "BED Octave", "Drama", "Chord Glide", "Make Room",
            "Chord Pad"],   # 1.74; 1.79: + Chord Pad
    "Loop": ["Loop Speed", "Loop Rev", "Loop Level", "Loop Grain"],
    "Binaural": ["3D Depth"],
    "Press Dest 1": ["Press Amt 1"], "Press Dest 2": ["Press Amt 2"],
    "Wheel Dest 1": ["Wheel Amt 1"], "Wheel Dest 2": ["Wheel Amt 2"],
}
for _m in range(1, 5):   # 1.38: a macro route whose Dest is Off
    for _r in "ABC":
        DIMS["Mac%d Dest %s" % (_m, _r)] = ["Mac%d Amt %s" % (_m, _r)]
    DIMS["Mac%d Dest A" % _m].append("Macro %d" % _m)   # 1.47: a macro without its route A (QUICK, MACROS)
for _n in range(1, 9):   # a mod slot whose Src is Off
    DIMS["Mod%d Src" % _n] = ["Mod%d Dest" % _n, "Mod%d Depth" % _n]


# 1.47 module switches ("call twins"): while one of these is off, its own control carries a golden
# halo and a golden value ("Off"): the module is off, turn it on here. Real modules only: not every
# mod-matrix / macro / Express route (those would light 8-12 cells on a page).
CALLS = ("WATER", "CONSTELL", "Grain Mix", "Tex Mix", "Str Mix", "Formant Mix", "Reso Mix", "Pulse", "Strum",
         "Sub1 Level", "Sub2 Level", "Cross FM", "Gravity", "Flt2 Mode", "Shimmer", "Drone Voices", "Dly Mix",
         "Ensemble", "Morph", "Chord Prog", "Loop", "Binaural", "Horizon", "Step Gate", "Duck", "COSMOS",
         "Endless", "Satellite", "CITY", "DUO")   # 1.64, 1.67, 1.74


# 1.57 XY pad: HORIZON's column 2 (it repeated QUICK's macros; every function key already holds four
# pages, so the pad joins the Black Hole page, one press of PLAY from QUICK). Rows 1-2: XY X / XY Y as
# knobs (Q-Links 2 / 6 of the page); rows 3-4: the XYPad widget bound to both (skin_build.XYPADS).
# 1.60: the pad moved to LIVE's column 4 (HORIZON's column 2 is the macros again).
# 1.79: PERFORM's column 4, rows 3-4 (rows 1-2 are DUO's SET AS BED / NEW CHORD): XY X / XY Y sit in rows 3-4 of
# ui.json, under the pad (their Q-Links; skin_build draws the pad only).
XYPADS = {"PERFORM": (3, "XY X", "XY Y")}

# 1.60 pad rows (skin_build.PADROWS): rows 3-4 of a column hold eight radio pads for a None / 1..8 choice.
# 1.63: MIXER's Init Layer pads (named, one per layer: a tap resets that layer's settings).
# 1.74: DUO's chord pads (the seven chords of the key and Open).
PADROWS = {"DUO": (2, "BED Chord", "CHORDS OF THE KEY", ("1", "2", "3", "4", "5", "6", "7", "Open")),
           "PERFORM": (2, "Scene", "STORE + TAP: SAVE"), "JOURNEY": (2, "Scene", "STORE + TAP: SAVE"),
           "MIXER": (3, "Init Layer", "TAP: RESET ITS SETTINGS", ("Water", "Stars", "Grain", "Strings", "Texture", "Cosmos", "City"))}

# 1.63: tap-only parameters (no Q-Link: a turn would reset a layer at every step).
NO_QLINK = ("Init Layer", "KEEP", "SET AS BED")

# 1.63: a module's switch / Mix sits on the top row of its column (its first Q-Link) wherever it is shown.
# Exceptions: a second module sharing a column under the first one (FX: Ensemble under Tape Drive; MOVE:
# Binaural under Gravity; 1.65 OSC MOD: Sub2 Level under Sub1's controls, both subs in one column).
MIX_TOP_EXCEPT = {("FX", "Ensemble"), ("MOVE", "Binaural"), ("OSC MOD", "Sub2 Level")}


def check_mix_top():
    import json
    with open(os.path.join(HERE, "ui.json"), encoding="utf-8") as f:
        pages = json.load(f)["pages"]
    bad = []
    for page in pages:
        for i, c in enumerate(page["controls"]):
            if isinstance(c, dict) and c["param"] in CALLS and i >= 4 and (page["name"], c["param"]) not in MIX_TOP_EXCEPT:
                bad.append("%s on %s: column %d row %d" % (c["param"], page["name"], i % 4 + 1, i // 4 + 1))
    if bad:
        raise SystemExit("make_skins: a module switch / Mix must be the top control of its column:" + "".join("\n  " + b for b in bad))


# 1.63 "try this": one line under the panels of every page, a first thing to try there (at most 110 characters).
TRY = {
    "PERFORM": "Try: store a scene (STORE, then a pad), change the sound, tap the pad: it glides back. Turn the XY pad.",
    "QUICK": "Try: hold a chord, press HOLD, then turn Space and Dream slowly.",
    "HOR LOOP": "Try: COLLAPSE: the drone falls in; press it again to come back. Loop on: play a take in reverse.",
    "SOUNDS": "Try: pick a type, tap a sound. With DUO: EDIT BED changes the base below. Seamless: sounds glide.",
    "DUO": "Try: hold a chord, tap SET AS BED, pick a sound, play over it. Auto, Chord Bars Taps: NEW CHORD steps on.",
    "ENGINE": "Try: turn Osc1 Morph slowly; Osc2 Semi to +7 for an open fifth; Sub Shape Parabola for a rounder sub.",
    "TEXTURE": "Try: Drift up and Wow a little for a worn tape feel; Spread for width.",
    "FILTER": "Try: a long Amp Attack and Cutoff low: the drone opens as it swells. Flt Mode LP24 Warm: deeper.",
    "OSC MOD": "Try: Cutoff low, Flt Env Amt +3 oct, Env Bite 50 %: a brass attack. Vel Bright: hit harder, brighter.",
    "HARMONY": "Try: change Scale, then turn Chord Prog on: the chord moves every few bars.",
    "STARS": "Try: CONSTELL on, Star Notes on Chord; then Satellite up: a slow melody walks the key.",
    "CLOUD": "Try: Grain Mix up, then Grain Size small and Grain Dens high for a shimmering cloud.",
    "WATER": "Try: WATER on, pick a Water Scene, then Submerge: the sound goes underwater.",
    "COSMOS": "Try: COSMOS on, Whistlers up, then Pulsar with Euc Pulsar 5: a star keeps time.",
    "MIXER": "Try: tap a mute to fade a layer out. Pad Notes: play scenes and actions from pads. Safety catches peaks.",
    "FX": "Try: Dly Mode Ping-Pong, PP Ratio 1:1 or 3:4, Dly Sat for dark, thick repeats; Ens Mode Vintage: a warble.",
    "REVERB": "Try: Rev Mode Vast with Rev Size large: a huge hall. Shimmer up, then Freeze to hold the tail.",
    "RESONATE": "Try: Str Mix up for strings that ring with the drone; Formant Mix for a vowel.",
    "MAC B-C": "One macro can move three things. Try: Mac2 Dest B on Volume, Amt B -50 %, then turn Macro 2 on PERFORM.",
    "EVOLVE": "Try: Endless up: a rise that never ends. Tide: on MOD 1-4 choose Src Tide, Dest Cutoff for a slow tide.",
    "ORBIT": "Try: Pulse up for a gate on the tempo; Strum up to play the chord one note at a time.",
    "MUTATE": "Try: Mut Dir on Darker, then press MUTATE a few times: each press leans darker. MUT BACK goes back.",
    "MOVE": "Try: Gravity up for a slow sway; FLYBY sends a sound past you. VLFO Delay: vibrato grows into each note.",
    "JOURNEY": "Try: store scenes 1-4, set the leg times, then JOURNEY: a slow trip on its own.",
    "RHYTHM": "Try: Step Gate up with the MPC playing; Duck on 1/4 makes the drone breathe on the beat.",
    "STEPS": "Try: pull some steps down for a groove; route Steps on MOD to move anything in time.",
    "ARP CITY": "Try: CITY on, City Scene Crowd, Event Rate up: a night market around the drone. Distance: far away.",
    "MACROS": "Here the hand is yours: turn Macro 1 slowly. Dest says what it moves, Amt how much.",
    "LFO": "An LFO is a hand that turns a knob for you. Try: tap Wave on MOD 1-4, then change that LFO's Rate here.",
    "MOD 1-4": "Try: hold a chord, tap Breath. Then change Dest to Cutoff: the same hand now turns another knob.",
    "MOD 5-8": "Slots 7 and 8 are the XY pad of PERFORM in every factory sound. Try: Src Steps, Dest Cutoff on a free slot.",
    "EXPRESS": "Try: Press Dest 1 on POWER, then press the pads harder: brighter, louder, wider, all at once.",
}


# 1.76 the examples of src/NebulaExample.h, in its order: name, two words, what plays.
EXAMPLES = {
    "pages": {"MOD 1-4": 1, "MOD 5-8": 5},
    "none": "EXAMPLES: hold a chord and tap one. It fills a free MOD, so you can see how it is made. With DUO: the sound you edit.",
    "room": "No free MOD or LFO in this sound (or JOURNEY is running). Set one Src to Off, or try another sound.",
    "list": [
        ("Breath", "loud, soft", "BREATH: an LFO moves Volume, louder and softer every 7 seconds. Turn Depth for more or less."),
        ("Wave", "bright, dark", "WAVE: an LFO moves Cutoff, brighter and darker every 8 seconds. Turn Depth for more or less."),
        ("Sway", "left, right", "SWAY: an LFO moves Pan, from left to right and back every 7 seconds."),
        ("Drift", "old tape", "DRIFT: an LFO with a Smooth random shape moves Pitch: the tuning wanders like an old tape."),
        ("Tremolo", "fast volume", "TREMOLO: the same as Breath with a fast LFO. Find its Rate on the LFO page."),
        ("Vibrato", "fast pitch", "VIBRATO: a fast LFO moves Pitch a little. Depth is small: 9 % is already plenty."),
        ("Flicker", "candle", "FLICKER: an LFO that jumps at random (S&H) moves Volume, like a candle."),
        ("Pulse", "on the beat", "PULSE: an LFO locked to the MPC (Sync, 1/4) moves Volume. Depth is negative: it starts loud and falls."),
    ],
}

HINTS = {}   # 1.76: which question a control answers
for _n in range(1, 9):
    HINTS.update({"Mod%d Src" % _n: "WHO MOVES", "Mod%d Dest" % _n: "WHAT MOVES", "Mod%d Depth" % _n: "HOW MUCH"})
for _n in range(1, 5):
    for _r in "ABC":
        HINTS.update({"Mac%d Dest %s" % (_n, _r): "WHAT MOVES", "Mac%d Amt %s" % (_n, _r): "HOW MUCH"})
    HINTS["LFO%d Rate" % _n] = "HOW FAST"
for _n in ("Press", "Wheel"):
    for _r in "12":
        HINTS.update({"%s Dest %s" % (_n, _r): "WHAT MOVES", "%s Amt %s" % (_n, _r): "HOW MUCH"})


def check_examples():
    """The strip's buttons and the engine's list are the same, in the same order."""
    import re
    with open(os.path.join(HERE, "src", "NebulaExample.h"), encoding="utf-8") as f:
        eng = re.findall(r'^    \{"(\w+)",', f.read(), re.M)
    if eng != [e[0] for e in EXAMPLES["list"]]:
        raise SystemExit("make_skins: EXAMPLES does not match src/NebulaExample.h: %s" % eng)


# 1.83: buttons that act at every press (Off / On means nothing there). The plugin says the same (NebulaState.h), and more
# once there is something to tell (Exact, Gen 3, 2 steps).
ACTIONS = {n: ["Tap", "Tap"] for n in ("MUTATE", "MUT BACK", "MUT FWD", "CAPTURE", "RECALL", "RE-EVOLVE", "RELEASE", "FLYBY",
                                       "LOOP REC", "COLLAPSE")}
ACTIONS["STORE"] = ["Tap", "Tap a scene"]

# 1.60: switches whose value text is a running state (the dump may catch them as a choice): drawn Off / On.
BOOLS = tuple(ACTIONS) + ("JOURNEY", "FADE OUT", "Safety", "Mute Water", "Mute Stars", "Mute Grain",
         "Mute Strings", "Mute Texture", "Mute Cosmos", "Mute City", "DUO", "KEEP", "SET AS BED", "NEW CHORD")

# 1.77 DUO (skin_build DUO).
DUO = {
    "big": {"SET AS BED": "SET AS BED", "NEW CHORD": "NEW CHORD"},
    "caps": {3: "CHORD MOTION"},
    "show": ("DUO", "Chords By", {"Progression": [3], "Chord Bars": [3], "BED Chord": [1, 2, 3], "Chord Glide": [1, 2, 3], "Pedal": [1, 2, 3]}),
    "help": [((2, 1, 3), "THE BED PLAYS YOUR CHORD", ["It holds the notes you set,", "with its own movement,", "Chord Prog and key.", "", "Another chord:", "tap NEW CHORD and play it.", "", "Left, Pads, Auto: the BED", "plays chords of the key."]),
             ((3, 0, 3), "YOUR DRONE, YOUR SOLO", ["1.  Choose a sound, shape it.", "2.  Hold a chord.", "3.  Tap SET AS BED.", "4.  Choose another sound.", "5.  Play over it.", "", "Later, tap EDIT BED:", "every page and Q-Link now", "works on the drone below.", "The keys still play the SOLO.", "", "EDIT SOLO: back to the solo."])],
}

# 1.79: the cells drawn as Nebula's list box (skin_build LIST_BOXES; "widget": "slider" in ui.json up to 1.78).
LISTS = ("Root", "Scale", "Planet", "Drone Voices", "Grain Pitch", "Water Scene", "Dly Div", "Star Div", "Orbit Len",
         "Orbit Div", "Morph Target", "Progression", "DUO Pair",
         *("LFO%d %s" % (n, w) for n in range(1, 5) for w in ("Shape", "Div")),
         *("Mod%d %s" % (n, w) for n in range(1, 9) for w in ("Src", "Dest")),
         *("%s Dest %d" % (w, n) for w in ("Press", "Wheel") for n in (1, 2)))

# Lists of the factory programs (the MPC's names and order).
PROGRAM_LISTS = ("Morph Target",) + tuple("Fav %d" % n for n in range(1, 9))


def main():
    check_mix_top()
    check_examples()
    missing = [p for g in GROUPS for p in g if p not in TRY]
    if missing:
        raise SystemExit("make_skins: no try line for %s" % ", ".join(missing))
    names = skin_build.build(HERE, os.path.join(HERE, "skins"), GROUPS, CAPTIONS, SUBTITLES,
                             constellation=("STARS",), blackhole=("HOR LOOP",), program_qlinks=PROGRAM_QLINKS, seeds=SEEDS,
                             flow=FLOW, status=STATUS, dims=DIMS, tints=TINTS, group_names=GROUP_NAMES,
                             calls=CALLS, fixed=True, xypads=XYPADS, padrows=PADROWS, bools=BOOLS,
                             program_lists=PROGRAM_LISTS, no_qlink=NO_QLINK, tries=TRY, sounds="SOUNDS", examples=EXAMPLES, hints=HINTS, duo=DUO,
                             fixed_except=FIXED_EXCEPT, counter=True, lists=LISTS, actions=ACTIONS)
    print("make_skins: wrote %s (%d pages on %d function keys)" % (os.path.join(HERE, "skins"), len(names), len(GROUPS)))


if __name__ == "__main__":
    main()
