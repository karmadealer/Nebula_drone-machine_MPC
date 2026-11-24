"""make_skins.py - Nebula FX's Plugin Skins in Nebula's "Proposta A" design.

Reuses plugins/Nebula/skin_build.py and skin_art.py (nebula background, glass panel per Q-Link
column, planet knobs, pads, segments). One page per function key (1.3: MAIN has a second sub-tab,
MORPH: press MAIN again; 1.4: GRAIN = function key 6, 1.7: STRINGS = key 6 pressed again; other pages keep their seeds); Program Mode Q-Links stay the
first 16 parameters (Output ... Low Cut, chosen in the code for that).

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
SUBTITLES = {"MAIN": "FX - Space Effect", "MORPH": "FX - Program Morph", "SPACE": "FX - Shimmer Reverb", "ECHO": "FX - Delay and Ensemble",
             "TAPE": "FX - Tape and Tone", "EVOLVE": "FX - Evolution",
             "GRAIN": "FX - Grain Cloud", "STRINGS": "FX - Sympathetic Strings"}


def main():
    names = skin_build.build(HERE, os.path.join(HERE, "skins"), GROUPS, CAPTIONS, SUBTITLES,
                             seeds={"MAIN": 33, "MORPH": 85, "SPACE": 21, "ECHO": 47, "TAPE": 59, "EVOLVE": 71, "GRAIN": 97, "STRINGS": 254}, constellation=("SPACE",))
    print("make_skins: wrote %s (%d pages)" % (os.path.join(HERE, "skins"), len(names)))


if __name__ == "__main__":
    main()
