"""make_skins.py - Nebula's Plugin Skins in the agreed "Proposta A" design (design/index.html).

The MPC has six function keys. Nebula groups its pages on all six (key 6 = MOVE / LFO / MOD 1-4 /
MOD 5-8, Phase 5; key 3 = HARMONY / STARS, Phase 6, + STRINGS, 1.18, + WATER, 1.22; key 2 = ENGINE / TEXTURE / FILTER / COLOUR, 1.10, + GRAIN, 1.15, + SAMPLE, 1.20) using documented sub-tabs (docs/ui-reference.md 3.5: pressing the same
function key again cycles its sub-tabs; Q-Links.json Tab = key, SubTab = sub-tab), and sets the
"Program Mode Q-Links" to the 16 performance controls instead of the first 16 parameters.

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

# Function keys and their sub-tabs, in ui.json page order.
GROUPS = [["MAIN", "PERFORM", "MORPH"], ["ENGINE", "TEXTURE", "FILTER", "COLOUR", "GRAIN", "SAMPLE"], ["HARMONY", "STARS", "STRINGS", "WATER"], ["FX", "REVERB"], ["EVOLVE", "ORBIT", "EXPRESS", "MUTATE"],
          ["MOVE", "LFO", "MOD 1-4", "MOD 5-8"]]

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
    "MAIN": ["SHAPE", "MOOD", "HOLD", "MOMENT"],
    "PERFORM": ["MOTION", "TONE", "SPACE", "MOOD"],
    "MORPH": ["MORPH", "", "", ""],
    "ENGINE": ["OSC 1", "OSC 1 PITCH", "OSC 2", "OSC 2 PITCH"],
    "TEXTURE": ["UNISON", "MOTION", "DRONE", "AIR"],
    "FILTER": ["FILTER", "AMP", "RESONANCE", "RELEASE"],
    "COLOUR": ["FORMANT", "RESONATOR", "", ""],
    "GRAIN": ["CLOUD", "PLAY", "", ""],
    "SAMPLE": ["SOURCE", "MOTION", "COLOUR", ""],
    "HARMONY": ["VOICES", "KEY", "TUNING", "VOICING"],
    "STARS": ["STARS", "RHYTHM", "COLOUR", "KEY"],
    "STRINGS": ["STRINGS", "SPACE", "KEY", ""],
    "WATER": ["WATER", "DROPS", "BED & SEA", "DEEP"],
    "FX": ["TAPE", "DELAY", "ECHO", "ENSEMBLE"],
    "REVERB": ["ROOM", "SHIMMER", "SEND", "SPACE & MONO"],
    "EVOLVE": ["EVOLUTION", "ORBIT", "MOMENT", "MUTATE"],
    "ORBIT": ["ORBIT", "TEMPO", "PULSE", "STRUM"],
    "EXPRESS": ["PRESSURE 1", "PRESSURE 2", "WHEEL 1", "WHEEL 2"],
    "MUTATE": ["MUTATE", "LOCKS", "KEY", ""],
    "MOVE": ["GRAVITY", "FLYBY", "PATH", "TARGET"],
    "LFO": ["LFO 1", "LFO 2", "LFO 3", "LFO 4"],
    "MOD 1-4": ["SLOT 1", "SLOT 2", "SLOT 3", "SLOT 4"],
    "MOD 5-8": ["SLOT 5", "SLOT 6", "SLOT 7", "SLOT 8"],
}
SUBTITLES = {
    "MAIN": "Space Drone Machine", "PERFORM": "Perform", "MORPH": "Program Morph", "ENGINE": "Engine", "TEXTURE": "Texture",
    "FILTER": "Filter", "COLOUR": "Colour", "GRAIN": "Grain Cloud", "SAMPLE": "Texture Source", "HARMONY": "Harmony", "STARS": "Constellation", "STRINGS": "Sympathetic Strings", "WATER": "Water",
    "FX": "Effects", "REVERB": "Shimmer Reverb", "EVOLVE": "Evolution", "ORBIT": "Tempo, Pulse & Strum", "EXPRESS": "Expression", "MUTATE": "Mutate & Undo",
    "MOVE": "Movement", "LFO": "LFO", "MOD 1-4": "Modulation 1-4", "MOD 5-8": "Modulation 5-8",
}

# Background seeds: 7 + 13 x page index, except where pinned. 1.13 inserted ORBIT after EVOLVE,
# 1.14 MORPH after PERFORM (key 1, third sub-tab), 1.15 GRAIN after COLOUR (key 2, fifth), 1.18 STRINGS after STARS (key 3,
# third), 1.20 SAMPLE after GRAIN (key 2, sixth), 1.22 WATER after STRINGS (key 3, fourth), 1.23 MUTATE after EXPRESS (key 5,
# fourth): every other page keeps the seed (and the background) it had before.
SEEDS = {"MAIN": 7, "PERFORM": 20, "MORPH": 228, "ENGINE": 33, "TEXTURE": 46, "FILTER": 59, "COLOUR": 72, "GRAIN": 241, "SAMPLE": 267,
         "HARMONY": 85, "STARS": 21, "STRINGS": 254, "WATER": 280, "FX": 111, "REVERB": 124, "EVOLVE": 137, "ORBIT": 215,
         "EXPRESS": 150, "MUTATE": 293, "MOVE": 163, "LFO": 176, "MOD 1-4": 189, "MOD 5-8": 202}


def main():
    names = skin_build.build(HERE, os.path.join(HERE, "skins"), GROUPS, CAPTIONS, SUBTITLES,
                             constellation=("STARS",), program_qlinks=PROGRAM_QLINKS, seeds=SEEDS)
    print("make_skins: wrote %s (%d pages on %d function keys)" % (os.path.join(HERE, "skins"), len(names), len(GROUPS)))


if __name__ == "__main__":
    main()
