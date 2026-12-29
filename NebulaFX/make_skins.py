"""make_skins.py - Nebula FX's Plugin Skins in Nebula's "Proposta A" design.

Reuses plugins/Nebula/skin_build.py and skin_art.py (nebula background, glass panel per Q-Link
column, metal knobs, pads, segments). One page per function key (1.3: MAIN has a second sub-tab,
MORPH: press MAIN again; 1.4: GRAIN = function key 6, 1.7: STRINGS = key 6 pressed again; 1.10: MACROS / MACRO AMT after MORPH, MOD / SOURCES after EVOLVE; other pages keep their seeds); Program Mode Q-Links stay the
first 16 parameters (Output ... Low Cut, chosen in the code for that).

1.9 (Nebula 1.29 / 1.30 style, same pages and Q-Links): the signal flow on every page (FLOW), the
CAPTURE / RECALL / RE-EVOLVE states as status pads (STATUS), the function-key group before the
subtitle and its colour in the nebula (GROUP_NAMES / TINTS), and the controls of a stage that is
off drawn dimmed (DIMS); family-coloured knob arcs, icons and segment names come with skin_build.

After changing ui.json or parameters:
    python tools/build.py plugins/Nebula/NebulaFX        (writes build/params.json)
    python plugins/Nebula/NebulaFX/make_skins.py         (regenerates plugins/Nebula/NebulaFX/skins/)
    python tools/build.py plugins/Nebula/NebulaFX        (copies skins/ into the plugin folder)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))  # plugins/Nebula: skin_build.py, skin_art.py
import skin_build  # noqa: E402

GROUPS = [["MAIN", "MORPH", "MACROS", "MACRO AMT"], ["SPACE"], ["ECHO"], ["TAPE"], ["EVOLVE", "MOD", "SOURCES"], ["GRAIN", "STRINGS"]]
# 1.11.3: every column caption says what its block does, "NAME · WHAT IT DOES", as Nebula 1.50
# (at most CAP_MAX characters: the caption tab above the column).
CAP_MAX = 22
CAPTIONS = {
    "MAIN": ["SPACE · ROOM & FREEZE", "COLOUR · TONE & HEAT", "ECHO · DELAY & CHORUS", "CONTROL · MOVE & MIX"],
    "MORPH": ["MORPH · BLEND PROGRAM", "", "", ""],
    "SPACE": ["REVERB · ROOM & COLOUR", "SHIMMER · OCTAVE HALO", "FREEZE · HOLD & WIDTH", "SHIM VOICES · BLEND"],   # 1.10: Shim Blend / Shim Mode
    "ECHO": ["DELAY · ECHOES", "ECHO TIME · SYNC/FREE", "ENSEMBLE · CHORUS", ""],
    "TAPE": ["TAPE · WARMTH & LEVEL", "TONE, WIDTH & MIX", "QUALITY · CPU & DETAIL", ""],
    "EVOLVE": ["EVOLVE · SLOW CHANGE", "MOMENT · SAVE & RETURN", "ORBIT · REPEAT IN BARS", "TEMPO · SYNC TO MPC"],
    "GRAIN": ["CLOUD · SIZE & RAIN", "PLAY · PITCH & FREEZE", "EVOLVE · GRAINS MOVE", ""],   # 1.6: Evo Grain (column 3)
    "STRINGS": ["STRINGS · SYMPATHETIC", "SPACE · WIDTH & TUNE", "KEY · ROOT & SCALE", ""],  # 1.7: function key 6 pressed again
    # 1.10: macros on function key 1 (after MORPH), mod slots and sources + binaural on key 5 (after EVOLVE)
    "MACROS": ["MACRO 1 · TARGETS", "MACRO 2 · TARGETS", "MACRO 3 · TARGETS", "MACRO 4 · TARGETS"],
    "MACRO AMT": ["MACRO 1 · HOW FAR", "MACRO 2 · HOW FAR", "MACRO 3 · HOW FAR", "MACRO 4 · HOW FAR"],
    "MOD": ["SLOT 1 · SOURCE > DEST", "SLOT 2 · SOURCE > DEST", "SLOT 3 · SOURCE > DEST", "SLOT 4 · SOURCE > DEST"],
    "SOURCES": ["CHAOS · STRANGE DRIFT", "RANDOM WALK · WANDER", "FOLLOWER · INPUT LEVEL", "3D · HEADPHONE SPACE"],
}
for _pg, _caps in CAPTIONS.items():
    for _c in _caps:
        if len(_c) > CAP_MAX:
            raise SystemExit("make_skins: caption %r of %s is longer than %d characters" % (_c, _pg, CAP_MAX))
SUBTITLES = {"MAIN": "FX Space Effect", "MORPH": "FX Program Morph", "SPACE": "Shimmer Reverb", "ECHO": "Delay & Ensemble",
             "TAPE": "Tape & Tone", "EVOLVE": "Evolution", "GRAIN": "Grain Cloud", "STRINGS": "Strings",
             "MACROS": "Macros & Targets", "MACRO AMT": "Macro Depths", "MOD": "Modulation", "SOURCES": "Mod Sources & 3D"}

# 1.9: function-key groups (named by what they do, as Nebula's) and the colour their nebula leans
# to (skin_art.FAMILY_RGB): PLAY rose, SPACE sky blue, ECHO Nebula's violet, TONE orange, MOTION
# mint, LAYERS gold.
GROUP_NAMES = ["PLAY", "SPACE", "ECHO", "TONE", "MOTION", "LAYERS"]
TINTS = ["ff8fc4", "6fd3ff", None, "ff8848", "72eda9", "ffc850"]   # 1.13: TONE and LAYERS apart, as Nebula 1.83

# 1.9 signal flow (top right of every page): the wet chain of src/NebulaFX.cpp. IN = Input, Low Cut,
# Air; ECHO = wow, ensemble, delay; OUT = Width, Dry/Wet, Output, limiter. MOTION = evolution, Orbit,
# Morph, which move the chain.
FLOW = {
    "motion": "MOTION",
    "chain": ["IN", "GRAIN", "STRINGS", "TAPE", "ECHO", "REVERB", "OUT"],
    "pages": {"MAIN": ["IN", "TAPE", "ECHO", "REVERB", "OUT", "MOTION"], "MORPH": ["MOTION"],
              "SPACE": ["REVERB", "OUT"], "ECHO": ["ECHO"], "TAPE": ["IN", "TAPE", "ECHO", "OUT"],
              "EVOLVE": ["MOTION"], "GRAIN": ["GRAIN"], "STRINGS": ["STRINGS"],
              "MACROS": ["MOTION"], "MACRO AMT": ["MOTION"], "MOD": ["MOTION"], "SOURCES": ["MOTION", "OUT"]},
}
STATUS = ("CAPTURE", "RECALL", "RE-EVOLVE")
# 1.13: they act at every press: "Tap", not Off / On (as Nebula 1.83).
ACTIONS = {n: ["Tap", "Tap"] for n in STATUS}

# 1.9 dimmed controls while their stage is off (Mix / amount at 0, the "Off" of its value text).
DIMS = {
    "Grain Mix": ["Grain Size", "Grain Pitch", "Evo Grain", "Grain Dens", "Reverse", "Grain Spray", "Grain Spread",
                  "Grain Freeze"],
    "Str Mix": ["Str Range", "Str Spread", "Root", "Str Decay", "Str Detune", "Scale", "Str Bright"],
    "Dly Mix": ["Dly Fdbk", "Dly Sync", "Dly Div", "Dly Tone", "Dly Time"],
    "Ens Mix": ["Ens Depth"],
    "Morph": ["Morph Target"],
    "Binaural": ["3D Depth"],   # 1.10
}
for _n in range(1, 5):   # 1.10: a mod slot whose Src is Off, a macro route whose Dest is Off
    DIMS["Mod%d Src" % _n] = ["Mod%d Dest" % _n, "Mod%d Depth" % _n]
    for _r in "ABC":
        DIMS["Mac%d Dest %s" % (_n, _r)] = ["Mac%d Amt %s" % (_n, _r)]


def main():
    names = skin_build.build(HERE, os.path.join(HERE, "skins"), GROUPS, CAPTIONS, SUBTITLES,
                             seeds={"MAIN": 33, "MORPH": 85, "SPACE": 21, "ECHO": 47, "TAPE": 59, "EVOLVE": 71, "GRAIN": 97, "STRINGS": 254,
                                    "MACROS": 345, "MACRO AMT": 358, "MOD": 189, "SOURCES": 332},
                             constellation=("SPACE",), flow=FLOW, status=STATUS, dims=DIMS, tints=TINTS,
                             group_names=GROUP_NAMES, actions=ACTIONS, bools=tuple(ACTIONS))
    print("make_skins: wrote %s (%d pages)" % (os.path.join(HERE, "skins"), len(names)))


if __name__ == "__main__":
    main()
