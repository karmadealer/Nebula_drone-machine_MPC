"""make_skins.py - Nebula FX's Plugin Skins in Nebula's "Proposta A" design.

Reuses plugins/Nebula/skin_build.py and skin_art.py (nebula background, glass panel per Q-Link
column, planet knobs, pads, segments). One page per function key (1.3: MAIN has a second sub-tab,
MORPH: press MAIN again; 1.4: GRAIN = function key 6, 1.7: STRINGS = key 6 pressed again; other pages keep their seeds); Program Mode Q-Links stay the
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

GROUPS = [["MAIN", "MORPH"], ["SPACE"], ["ECHO"], ["TAPE"], ["EVOLVE"], ["GRAIN", "STRINGS"]]
CAPTIONS = {
    "MAIN": ["SPACE", "COLOUR", "ECHO", "CONTROL"],
    "MORPH": ["MORPH", "", "", ""],
    "SPACE": ["REVERB", "SHIMMER", "HOLD", ""],
    "ECHO": ["DELAY", "TIME", "ENSEMBLE", ""],
    "TAPE": ["TAPE", "TONE", "QUALITY", ""],
    "EVOLVE": ["EVOLUTION", "MOMENT", "ORBIT", "TEMPO"],
    "GRAIN": ["CLOUD", "PLAY", "EVOLVE", ""],   # 1.6: Evo Grain (column 3)
    "STRINGS": ["STRINGS", "SPACE", "KEY", ""],  # 1.7: function key 6 pressed again
}
SUBTITLES = {"MAIN": "FX Space Effect", "MORPH": "FX Program Morph", "SPACE": "Shimmer Reverb", "ECHO": "Delay & Ensemble",
             "TAPE": "Tape & Tone", "EVOLVE": "Evolution", "GRAIN": "Grain Cloud", "STRINGS": "Strings"}

# 1.9: function-key groups (named by what they do, as Nebula's) and the colour their nebula leans
# to (skin_art.FAMILY_RGB): PLAY rose, SPACE sky blue, ECHO Nebula's violet, TONE orange, MOTION
# mint, LAYERS gold.
GROUP_NAMES = ["PLAY", "SPACE", "ECHO", "TONE", "MOTION", "LAYERS"]
TINTS = ["ff8fc4", "6fd3ff", None, "ffa45c", "72eda9", "ffd36b"]

# 1.9 signal flow (top right of every page): the wet chain of src/NebulaFX.cpp. IN = Input, Low Cut,
# Air; ECHO = wow, ensemble, delay; OUT = Width, Dry/Wet, Output, limiter. MOTION = evolution, Orbit,
# Morph, which move the chain.
FLOW = {
    "motion": "MOTION",
    "chain": ["IN", "GRAIN", "STRINGS", "TAPE", "ECHO", "REVERB", "OUT"],
    "pages": {"MAIN": ["IN", "TAPE", "ECHO", "REVERB", "OUT", "MOTION"], "MORPH": ["MOTION"],
              "SPACE": ["REVERB", "OUT"], "ECHO": ["ECHO"], "TAPE": ["IN", "TAPE", "ECHO", "OUT"],
              "EVOLVE": ["MOTION"], "GRAIN": ["GRAIN"], "STRINGS": ["STRINGS"]},
}
STATUS = ("CAPTURE", "RECALL", "RE-EVOLVE")

# 1.9 dimmed controls while their stage is off (Mix / amount at 0, the "Off" of its value text).
DIMS = {
    "Grain Mix": ["Grain Size", "Grain Pitch", "Evo Grain", "Grain Dens", "Reverse", "Grain Spray", "Grain Spread",
                  "Grain Freeze"],
    "Str Mix": ["Str Range", "Str Spread", "Root", "Str Decay", "Str Detune", "Scale", "Str Bright"],
    "Dly Mix": ["Dly Fdbk", "Dly Sync", "Dly Div", "Dly Tone", "Dly Time"],
    "Ens Mix": ["Ens Depth"],
    "Morph": ["Morph Target"],
}


def main():
    names = skin_build.build(HERE, os.path.join(HERE, "skins"), GROUPS, CAPTIONS, SUBTITLES,
                             seeds={"MAIN": 33, "MORPH": 85, "SPACE": 21, "ECHO": 47, "TAPE": 59, "EVOLVE": 71, "GRAIN": 97, "STRINGS": 254},
                             constellation=("SPACE",), flow=FLOW, status=STATUS, dims=DIMS, tints=TINTS,
                             group_names=GROUP_NAMES)
    print("make_skins: wrote %s (%d pages)" % (os.path.join(HERE, "skins"), len(names)))


if __name__ == "__main__":
    main()
