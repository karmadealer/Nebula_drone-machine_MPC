"""make_skins.py - Nebula's Plugin Skins in the agreed "Proposta A" design (design/index.html).

The MPC has six function keys. 1.47 (UI phase 1, design/ui-phase1-map.md) groups Nebula's 23
pages on them, at most four per key (pressing the same function key again cycles its sub-tabs,
docs/ui-reference.md 3.5; Q-Links.json Tab = key, SubTab = sub-tab):
    1 PLAY    QUICK / LOOPER / MACROS / MAC B-C
    2 SOUND   ENGINE / TEXTURE / FILTER (+ amp envelope) / OSC MOD (+ filter LFO)
    3 LAYERS  HARMONY (+ chord progression) / STARS / CLOUD / WATER
    4 FX      FX / REVERB / RESONATE (Colour + Strings)
    5 MOTION  EVOLVE / ORBIT / MUTATE / MOVE
    6 MOD     LFO / MOD 1-4 / MOD 5-8 / EXPRESS (+ mod sources)
and sets the "Program Mode Q-Links" to the 16 performance controls instead of the first 16
parameters (unchanged since 1.29; 1.47 removed the PERFORM page that mirrored them). A parameter on
more than one page sits in the same column and row on every page (build(fixed=True) checks it).
Every page shows the signal flow (FLOW, top right) with its own stages lit, and the switches whose
value is a state (STATUS: Held n, Exact / Approx, Gen n, n steps) as status pads.

ui.json stays the source of which parameter sits where; skin_build.py draws the pages (nebula
background, glass panel per Q-Link column, planet knobs, pads, segments) with skin_art.py.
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
GROUPS = [["QUICK", "LOOPER", "MACROS", "MAC B-C"], ["ENGINE", "TEXTURE", "FILTER", "OSC MOD"], ["HARMONY", "STARS", "CLOUD", "WATER"],
          ["FX", "REVERB", "RESONATE"], ["EVOLVE", "ORBIT", "MUTATE", "MOVE"], ["LFO", "MOD 1-4", "MOD 5-8", "EXPRESS"]]

# Program Mode Q-Links (knob number: parameter name), the PERFORM page of 1.29-1.46 (1.47 keeps them):
# columns top to bottom = Q-Links 13, 9, 5, 1 / 14, 10, 6, 2 / ...
PROGRAM_QLINKS = {
    13: "Drift", 9: "Wow", 5: "Evo Speed", 1: "Evo Depth",
    14: "Osc1 Morph", 10: "Unison", 6: "Cutoff", 2: "Resonance",
    15: "Shimmer", 11: "Bloom", 7: "Space", 3: "Spread",
    16: "Dream", 12: "Memory", 8: "Variation", 4: "Master",
}


# Column captions (Q-Link columns, left to right); "" = no caption.
CAPTIONS = {
    "QUICK": ["MOODS", "MACROS", "HOLD", "MOMENT"],
    "LOOPER": ["LOOP", "PLAYBACK", "HOLD", "MOMENT"],
    "MACROS": ["MOODS", "MACRO", "TARGET A", "DEPTH A"],
    "MAC B-C": ["TARGET B", "DEPTH B", "TARGET C", "DEPTH C"],
    "ENGINE": ["OSC 1", "OSC 1 PITCH", "OSC 2", "OSC 2 PITCH"],
    "TEXTURE": ["VOICES", "ANALOG", "AIR & WIDTH", "CPU"],
    "FILTER": ["FILTER 1", "FILTER 2", "ENVELOPE", "CURVES & FADE"],
    "OSC MOD": ["SUB 1", "SUB 2", "CROSS FM", "FILTER LFO"],
    "HARMONY": ["KEY", "DRIFT", "CHORD", "PROGRESSION"],
    "STARS": ["STARS", "RHYTHM", "NOTES", ""],
    "CLOUD": ["GRAIN CLOUD", "GRAIN PLAY", "TEXTURE", "TEX MOTION & TONE"],
    "WATER": ["WATER", "DROPS", "BED & SEA", "DEEP"],
    "FX": ["TAPE & ENSEMBLE", "DELAY", "DELAY TIME", ""],
    "REVERB": ["ROOM", "SHIMMER", "BLOOM & FREEZE", "SEND & MONO"],
    "RESONATE": ["FORMANT", "RESONATOR", "STRINGS", "STRING SPACE"],
    "EVOLVE": ["EVOLUTION", "STEADY", "", "MOMENT"],
    "ORBIT": ["ORBIT", "PULSE", "STRUM", "POLY & WATER"],
    "MUTATE": ["MUTATE", "LOCKS", "KEY", "MORPH"],
    "MOVE": ["GRAVITY & 3D", "FLYBY", "PATH", "TARGET"],
    "LFO": ["LFO 1", "LFO 2", "LFO 3", "LFO 4"],
    "MOD 1-4": ["SLOT 1", "SLOT 2", "SLOT 3", "SLOT 4"],
    "MOD 5-8": ["SLOT 5", "SLOT 6", "SLOT 7", "SLOT 8"],
    "EXPRESS": ["PRESSURE", "WHEEL", "FREE SOURCES", "RESPONSE"],
}
SUBTITLES = {
    "QUICK": "Space Drone Machine", "LOOPER": "Looper (up to 64 s)", "MACROS": "Moods, Macros & Route A",
    "MAC B-C": "Macro Routes B & C", "ENGINE": "Engine", "TEXTURE": "Texture", "FILTER": "Filter & Amp Envelope",
    "OSC MOD": "Subs, Cross FM & Filter LFO", "HARMONY": "Harmony & Chords", "STARS": "Constellation",
    "CLOUD": "Grain & Texture", "WATER": "Water", "FX": "Tape, Ensemble & Delay", "REVERB": "Shimmer Reverb",
    "RESONATE": "Colour & Strings", "EVOLVE": "Evolution", "ORBIT": "Tempo, Pulse & Strum", "MUTATE": "Mutate & Morph",
    "MOVE": "Movement & 3D", "LFO": "LFO", "MOD 1-4": "Modulation 1-4", "MOD 5-8": "Modulation 5-8",
    "EXPRESS": "Expression & Mod Sources",
}

# 1.29 signal flow (top right of every page): the audio chain of src/Nebula.cpp ("Signal flow") and
# the stages each page works on. VOICES = oscillators, sub, noise, harmony tones, texture source
# (per voice); FILTER = voice filter + amp envelope, Low Cut, Air; COLOUR / GRAIN / STRINGS = the bus
# stages; LAYERS = stars and water, mixed in before the FX; FX = tape, ensemble, delay; REVERB =
# shimmer reverb and Freeze; OUT = Master, Mono Bass, limiter. MOTION = evolution, Orbit, MUTATE,
# Morph, movement, LFOs, mod matrix, macros and Express, which act on every stage.
FLOW = {
    "motion": "MOTION",
    "chain": ["VOICES", "FILTER", "COLOUR", "GRAIN", "STRINGS", "LAYERS", "FX", "REVERB", "OUT"],
    "pages": {
        "QUICK": ["VOICES", "FILTER", "FX", "REVERB", "OUT", "MOTION"],
        "LOOPER": ["LAYERS", "GRAIN", "OUT", "MOTION"], "MACROS": ["VOICES", "FILTER", "FX", "REVERB", "MOTION"], "MAC B-C": ["MOTION"],
        "ENGINE": ["VOICES"], "TEXTURE": ["VOICES", "FILTER"], "FILTER": ["FILTER"], "OSC MOD": ["VOICES", "FILTER"],
        "HARMONY": ["VOICES", "LAYERS"], "STARS": ["LAYERS"], "CLOUD": ["VOICES", "GRAIN"], "WATER": ["LAYERS"],
        "FX": ["FX"], "REVERB": ["REVERB", "OUT"], "RESONATE": ["COLOUR", "STRINGS"],
        "EVOLVE": ["MOTION"], "ORBIT": ["MOTION", "LAYERS"], "MUTATE": ["MOTION"], "MOVE": ["MOTION"],
        "LFO": ["MOTION"], "MOD 1-4": ["MOTION"], "MOD 5-8": ["MOTION"], "EXPRESS": ["MOTION"],
    },
}

# 1.29 status pads: switches whose value text is a state (NebulaState.h formatValue).
STATUS = ("HOLD", "CAPTURE", "RECALL", "RE-EVOLVE", "MUT BACK", "MUT FWD", "Loop")

# Background seeds: 7 + 13 x page index, except where pinned. Pages keep the seed (and the nebula)
# they had before: QUICK = MAIN's, RESONATE = COLOUR's, CLOUD = GRAIN's; 1.47: FILTER keeps
# FILTER's, HARMONY HARMONY's, EXPRESS EXPRESS's, MAC B-C takes MACRO AMT's.
SEEDS = {"QUICK": 7, "ENGINE": 33, "TEXTURE": 46, "FILTER": 59, "RESONATE": 72, "OSC MOD": 306, "CLOUD": 241,
         "HARMONY": 85, "STARS": 21, "WATER": 280, "FX": 111, "REVERB": 124, "EVOLVE": 137, "ORBIT": 215,
         "EXPRESS": 150, "MUTATE": 293, "MOVE": 163, "LFO": 176, "MOD 1-4": 189, "MOD 5-8": 202, "MACROS": 345,
         "MAC B-C": 358, "LOOPER": 384}


# 1.30: function-key group names (shown before the page subtitle) and the colour the nebula of their
# pages leans to: the family colour its controls mostly carry (skin_art.FAMILY_RGB): PLAY rose
# (levels, hold), SOUND orange (tone), LAYERS gold (key), FX (SPACE until 1.46) sky blue, MOTION
# mint. MOD keeps Nebula's own violet (its controls are motion too, and mint twice would not tell
# the keys apart).
GROUP_NAMES = ["PLAY", "SOUND", "LAYERS", "FX", "MOTION", "MOD"]
TINTS = ["ff8fc4", "ffa45c", "ffd36b", "6fd3ff", "72eda9", None]

# 1.30 dimmed controls: {switch: [controls]}. While the switch is off (a choice / bool at its first
# step, or a 0..100 % amount at 0: the "Off" of its value text) these controls are drawn dimmed on
# every page they are on. They still work (touch, Q-Link): you can set a module up before you turn
# it on.
DIMS = {
    "WATER": ["Drop Source", "Bed", "Abyss", "Water Level", "Drop Density", "Bed Level", "Sonar", "Water Scene",
              "Drop Notes", "Waves", "Submerge", "Water Depth", "Scene Amt", "Wave Period", "Water Width", "Water Sync"],
    "CONSTELL": ["Star Sync", "Star Range", "Star Level", "Star Div", "Star Oct", "Star Density", "Star Rate",
                 "Star Tone", "Star Length", "Star Notes", "Star Width"],
    "Grain Mix": ["Grain Size", "Grain Pitch", "Grain Dens", "Reverse", "Grain Spray", "Grain Spread", "Grain Freeze"],
    "Tex Mix": ["Texture", "Tex Scan", "Tex Pitch", "Tex Grain", "Tex Pos", "Tex Tone", "Tex Width"],
    "Str Mix": ["Str Range", "Str Spread", "Str Decay", "Str Detune", "Str Bright"],
    "Formant Mix": ["Vowel", "Vowel Move", "Fmt Shift"],
    "Reso Mix": ["Reso Decay", "Reso Bright"],
    "Pulse": ["Pulse Div", "Pulse Shape", "Pulse Width", "Pulse Poly"],
    "Strum": ["Strum Mode", "Strum Div", "Strum Ring", "Strum Poly"],
    "Sub1 Level": ["Sub1 Div"], "Sub2 Level": ["Sub2 Div"], "Cross FM": ["XFM Mode", "XFM Tone"],
    "Gravity": ["Grav Period"],
    "Flt2 Mode": ["Flt2 Offset", "Flt2 Reso", "Flt Route"],
    "Shimmer": ["Shim Intvl", "Shim Blend"],
    "Drone Voices": ["Voicing", "Chord Oct", "Chord Level"],
    "Dly Mix": ["Dly Sync", "Dly Div", "Dly Time", "Dly Feedbk", "Dly Tone"],
    "Ensemble": ["Ens Depth"],
    "Morph": ["Morph Target"],
    "Chord Prog": ["Prog Bars", "Prog Glide", "Prog Mode"],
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
         "Ensemble", "Morph", "Chord Prog", "Loop", "Binaural")


def main():
    names = skin_build.build(HERE, os.path.join(HERE, "skins"), GROUPS, CAPTIONS, SUBTITLES,
                             constellation=("STARS",), program_qlinks=PROGRAM_QLINKS, seeds=SEEDS,
                             flow=FLOW, status=STATUS, dims=DIMS, tints=TINTS, group_names=GROUP_NAMES,
                             calls=CALLS, fixed=True)
    print("make_skins: wrote %s (%d pages on %d function keys)" % (os.path.join(HERE, "skins"), len(names), len(GROUPS)))


if __name__ == "__main__":
    main()
