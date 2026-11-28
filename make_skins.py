"""make_skins.py - Nebula's Plugin Skins in the agreed "Proposta A" design (design/index.html).

The MPC has six function keys. 1.29 groups Nebula's 20 pages on them by what they do (pressing the
same function key again cycles its sub-tabs, docs/ui-reference.md 3.5; Q-Links.json Tab = key,
SubTab = sub-tab):
    1 PLAY    QUICK / PERFORM / MACROS / MACRO AMT (1.38)
    2 SOUND   ENGINE / TEXTURE / FILTER / AMP (1.35) / RESONATE (Colour + Strings) / OSC MOD (1.33)
    3 LAYERS  HARMONY / CHORDS (1.39) / STARS / CLOUD (Grain + Texture source) / WATER / LOOPER (1.40)
    4 SPACE   FX / REVERB
    5 MOTION  EVOLVE / ORBIT / MUTATE (+ Morph) / MOVE
    6 MOD     LFO / MOD 1-4 / MOD 5-8 / EXPRESS / SOURCES (1.37)
and sets the "Program Mode Q-Links" to the 16 performance controls instead of the first 16
parameters. Every page shows the signal flow (FLOW, top right) with its own stages lit, and the
switches whose value is a state (STATUS: Held n, Exact / Approx, Gen n, n steps) as status pads.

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

# Function keys and their sub-tabs, in ui.json page order (1.29: 20 pages, PLAY / SOUND / LAYERS /
# SPACE / MOTION / MOD; MAIN became QUICK, COLOUR + STRINGS = RESONATE, GRAIN + SAMPLE = CLOUD,
# MORPH joined MUTATE).
GROUPS = [["QUICK", "PERFORM", "MACROS", "MACRO AMT"], ["ENGINE", "TEXTURE", "FILTER", "AMP", "RESONATE", "OSC MOD"], ["HARMONY", "CHORDS", "STARS", "CLOUD", "WATER", "LOOPER"],
          ["FX", "REVERB"], ["EVOLVE", "ORBIT", "MUTATE", "MOVE"], ["LFO", "MOD 1-4", "MOD 5-8", "EXPRESS", "SOURCES"]]

# Program Mode Q-Links (knob number: parameter name), laid out like the PERFORM page:
# columns top to bottom = Q-Links 13, 9, 5, 1 / 14, 10, 6, 2 / ...
PROGRAM_QLINKS = {
    13: "Drift", 9: "Wow", 5: "Evo Speed", 1: "Evo Depth",
    14: "Osc1 Morph", 10: "Unison", 6: "Cutoff", 2: "Resonance",
    15: "Shimmer", 11: "Bloom", 7: "Space", 3: "Spread",
    16: "Dream", 12: "Memory", 8: "Variation", 4: "Master",
}


# Column captions (Q-Link columns, left to right); "" = no caption.
CAPTIONS = {
    "QUICK": ["SOUND", "SPACE & MOTION", "HOLD", "MOMENT"],
    "PERFORM": ["MOTION", "TONE", "SPACE", "MOOD"],
    "ENGINE": ["OSC 1", "OSC 1 PITCH", "OSC 2", "OSC 2 PITCH"],
    "TEXTURE": ["UNISON", "MOTION", "DRONE", "AIR"],
    "FILTER": ["FILTER 1", "FILTER 2", "FILTER LFO", "AMP"],
    "AMP": ["ENVELOPE", "CURVES", "HOLD", ""],
    "RESONATE": ["FORMANT", "RESONATOR", "STRINGS", "STRING SPACE"],
    "OSC MOD": ["SUB 1", "SUB 2", "CROSS FM", ""],
    "HARMONY": ["VOICES", "KEY", "TUNING", "VOICING"],
    "CHORDS": ["PROGRESSION", "KEY", "VOICES", ""],
    "STARS": ["STARS", "RHYTHM", "COLOUR", "KEY"],
    "CLOUD": ["GRAIN CLOUD", "GRAIN PLAY", "TEXTURE", "TEX MOTION & TONE"],
    "WATER": ["WATER", "DROPS", "BED & SEA", "DEEP"],
    "LOOPER": ["LOOP", "PLAY", "MIX", ""],
    "FX": ["TAPE", "DELAY", "ECHO", "ENSEMBLE"],
    "REVERB": ["ROOM", "SHIMMER", "BLOOM & FREEZE", "SEND & MONO"],
    "EVOLVE": ["EVOLUTION", "ORBIT", "MOMENT", "MUTATE"],
    "ORBIT": ["ORBIT & POLY", "TEMPO & WATER", "PULSE", "STRUM"],
    "MUTATE": ["MUTATE", "LOCKS", "KEY", "MORPH"],
    "MOVE": ["GRAVITY & 3D", "FLYBY", "PATH", "TARGET"],
    "LFO": ["LFO 1", "LFO 2", "LFO 3", "LFO 4"],
    "MOD 1-4": ["SLOT 1", "SLOT 2", "SLOT 3", "SLOT 4"],
    "MOD 5-8": ["SLOT 5", "SLOT 6", "SLOT 7", "SLOT 8"],
    "EXPRESS": ["PRESSURE 1", "PRESSURE 2", "WHEEL 1", "WHEEL 2"],
    "MACROS": ["MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4"],
    "MACRO AMT": ["MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4"],
    "SOURCES": ["CHAOS", "RANDOM WALK", "FOLLOWER", "VOICE LFO"],
}
SUBTITLES = {
    "QUICK": "Space Drone Machine", "PERFORM": "Perform", "ENGINE": "Engine", "TEXTURE": "Texture",
    "FILTER": "Filter", "AMP": "Amp Envelope", "RESONATE": "Colour & Strings", "OSC MOD": "Subharmonics & Cross FM", "HARMONY": "Harmony", "CHORDS": "Chord Progression", "STARS": "Constellation",
    "CLOUD": "Grain & Texture", "WATER": "Water", "LOOPER": "Looper", "FX": "Effects", "REVERB": "Shimmer Reverb", "EVOLVE": "Evolution",
    "ORBIT": "Tempo, Pulse & Strum", "MUTATE": "Mutate & Morph", "MOVE": "Movement", "LFO": "LFO",
    "MOD 1-4": "Modulation 1-4", "MOD 5-8": "Modulation 5-8", "EXPRESS": "Expression", "SOURCES": "Mod Sources", "MACROS": "Macros & Targets", "MACRO AMT": "Macro Depths",
}

# 1.29 signal flow (top right of every page): the audio chain of src/Nebula.cpp ("Signal flow") and
# the stages each page works on. VOICES = oscillators, sub, noise, harmony tones, texture source
# (per voice); FILTER = voice filter + amp envelope, Low Cut, Air; COLOUR / GRAIN / STRINGS = the bus
# stages; LAYERS = stars and water, mixed in before the FX; FX = tape, ensemble, delay; REVERB =
# shimmer reverb and Freeze; OUT = Master, Mono Bass, limiter. MOTION = evolution, Orbit, MUTATE,
# Morph, movement, LFOs, mod matrix and Express, which act on every stage.
FLOW = {
    "motion": "MOTION",
    "chain": ["VOICES", "FILTER", "COLOUR", "GRAIN", "STRINGS", "LAYERS", "FX", "REVERB", "OUT"],
    "pages": {
        "QUICK": ["VOICES", "FILTER", "FX", "REVERB", "OUT", "MOTION"],
        "PERFORM": ["VOICES", "FILTER", "FX", "REVERB", "OUT", "MOTION"],
        "ENGINE": ["VOICES"], "TEXTURE": ["VOICES", "FILTER"], "FILTER": ["FILTER"], "AMP": ["FILTER"],
        "RESONATE": ["COLOUR", "STRINGS"], "OSC MOD": ["VOICES"], "HARMONY": ["VOICES"], "CHORDS": ["VOICES"], "STARS": ["LAYERS"],
        "CLOUD": ["VOICES", "GRAIN"], "WATER": ["LAYERS"], "LOOPER": ["LAYERS", "GRAIN"], "FX": ["FX"], "REVERB": ["REVERB", "OUT"],
        "EVOLVE": ["MOTION"], "ORBIT": ["MOTION", "LAYERS"], "MUTATE": ["MOTION"], "MOVE": ["MOTION"],
        "LFO": ["MOTION"], "MOD 1-4": ["MOTION"], "MOD 5-8": ["MOTION"], "EXPRESS": ["MOTION"], "SOURCES": ["MOTION"], "MACROS": ["MOTION"], "MACRO AMT": ["MOTION"],
    },
}

# 1.29 status pads: switches whose value text is a state (NebulaState.h formatValue).
STATUS = ("HOLD", "CAPTURE", "RECALL", "RE-EVOLVE", "MUT BACK", "MUT FWD", "Loop")

# Background seeds: 7 + 13 x page index, except where pinned. Pages keep the seed (and the nebula)
# they had before 1.29: QUICK = MAIN's, RESONATE = COLOUR's, CLOUD = GRAIN's.
SEEDS = {"QUICK": 7, "PERFORM": 20, "ENGINE": 33, "TEXTURE": 46, "FILTER": 59, "AMP": 319, "RESONATE": 72, "OSC MOD": 306, "CLOUD": 241,
         "HARMONY": 85, "STARS": 21, "WATER": 280, "FX": 111, "REVERB": 124, "EVOLVE": 137, "ORBIT": 215,
         "EXPRESS": 150, "MUTATE": 293, "MOVE": 163, "LFO": 176, "MOD 1-4": 189, "MOD 5-8": 202, "SOURCES": 332, "MACROS": 345, "MACRO AMT": 358, "CHORDS": 371, "LOOPER": 384}


# 1.30: function-key group names (shown before the page subtitle) and the colour the nebula of their
# pages leans to: the family colour its controls mostly carry (skin_art.FAMILY_RGB): PLAY rose
# (levels, hold), SOUND orange (tone), LAYERS gold (key), SPACE sky blue, MOTION mint. MOD keeps
# Nebula's own violet (its controls are motion too, and mint twice would not tell the keys apart).
GROUP_NAMES = ["PLAY", "SOUND", "LAYERS", "SPACE", "MOTION", "MOD"]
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
    "Chord Prog": ["Prog Bars", "Prog Glide"],
    "Loop": ["Loop Speed", "Loop Rev", "Loop Level", "Loop Grain"],
    "Binaural": ["3D Depth"],
    "Press Dest 1": ["Press Amt 1"], "Press Dest 2": ["Press Amt 2"],
    "Wheel Dest 1": ["Wheel Amt 1"], "Wheel Dest 2": ["Wheel Amt 2"],
}
for _m in range(1, 5):   # 1.38: a macro route whose Dest is Off
    for _r in "ABC":
        DIMS["Mac%d Dest %s" % (_m, _r)] = ["Mac%d Amt %s" % (_m, _r)]
for _n in range(1, 9):   # a mod slot whose Src is Off
    DIMS["Mod%d Src" % _n] = ["Mod%d Dest" % _n, "Mod%d Depth" % _n]


def main():
    names = skin_build.build(HERE, os.path.join(HERE, "skins"), GROUPS, CAPTIONS, SUBTITLES,
                             constellation=("STARS",), program_qlinks=PROGRAM_QLINKS, seeds=SEEDS,
                             flow=FLOW, status=STATUS, dims=DIMS, tints=TINTS, group_names=GROUP_NAMES)
    print("make_skins: wrote %s (%d pages on %d function keys)" % (os.path.join(HERE, "skins"), len(names), len(GROUPS)))


if __name__ == "__main__":
    main()
