"""skin_theme.py - every colour, light and material of the Nebula skin in one place.

Change a value here, run make_skins.py (Nebula and NebulaFX), done: the art cache notices the change and
renders everything again. Who draws what:
    skin_knobs.py   knobs and faders: lit metal (LIGHT, HALO, KNOB, ARC, FADER)
    skin_art.py     space, logo, pads, segments, lists, icons (FAMILY_RGB, the flat colours)
    skin_build.py   page layout, texts (the *_INK colours, aarrggbb)
Sizes in pixels of the MPC screen, angles in degrees, strengths 0..1 unless noted.
"""

# ---- Families: the arc of a knob, the fill of a fader, the bar beside a name
FAMILY_RGB = {
    "key": "ffd36b",     # key & notes: gold
    "space": "6fd3ff",   # space & reverb, delay, width: sky blue
    "motion": "72eda9",  # motion & evolution, modulation: mint
    "level": "ff8fc4",   # levels, mixes & envelope: rose
    "tone": "ffa45c",    # filter & timbre, sound sources: orange
}

# ---- Flat colours: pads, segments, lists, panels
VIOLET = "a46bff"        # outlines and glow
WELL = "0e081c"          # dark inside of pads and boxes
RIM = "e9dcff"           # bright rim of what is on
GLASS = "140c28"         # column panels
LINE = "bea0ff"          # thin panel lines
CAPTION = "120a24"       # caption plates and unlit flow pills
CHEVRON = "d2b6ff"

# ---- Text and overlays (aarrggbb)
INK = "fff4efff"   # names and values
MUTED = "ffc9c0de"   # subtitles, hints, the try line
VIOLET_HI = "ffd2b6ff"   # values beside a name
ACCENT = "ffa46bff"   # focus outline
OVERLAY_BG = "ff0b0716"   # the knob overlay
STATUS_INK = "fff4efff"   # states (HOLD, CAPTURE), help titles: white, gold is for CALL_INK only
DIM_INK = "ff8d84a6"   # a module that is off
CALL_INK = "ffffd58a"   # "switch it on here"
CALL_RGB = "ffc861"   # its golden halo (rrggbb)
BED_RGB = "ff9a2e"   # 1.77 DUO: the BED is being edited (mark, frame, button)
BED_INK = "ff1c0d02"   # text on it
LIST_DIM = "a6040209"   # veil over the page while a list is open

# ---- The room reflected in the metal: colour and strength of each light
LIGHT = {
    "ambient": ("8f86b8", 1.0),
    "key": ("fff6ff", 1.0),       # big softbox, upper left
    "strip": ("8a4dff", 0.75),    # violet strip, right
    "floor": ("c03f9c", 0.38),    # pink bounce from below
    "exposure": 1.45,
}

# ---- Halo around knobs and fader caps (none while the module is off)
HALO = {
    "rgb": "ffffff",
    "rest": 0.72,        # strength with the value at rest ...
    "gain": 0.28,        # ... and what the full value adds
    "width": 6.2,        # how far it spreads around a knob ...
    "fader": 2.6,        # ... and around a fader cap
    "rim": 0.75,         # the thin bright line hugging the metal
}

# ---- Background (1.83): the nebula stays behind the controls
CALM = {
    "knee": 0.95,     # highlights are pressed down towards this brightness (smaller = calmer)
    "colour": 1.30,   # and keep their colour (1 = as painted)
    "frost": 9.0,     # blur under the glass panels, so no star sits behind a text
    "frost_art": 1.2, # the same on a page with a picture (the black hole)
    "glass": 0.60,    # how dark the panels are
    "foot": 0.62,     # dark strip under the try line and the page counter
    "head": 0.30,     # the same behind the subtitle
}

# ---- Knob (108 x 108): knurled skirt, polished chamfer, lathe-turned cap, lit notch
KNOB = {
    "radius": 37.0,
    "chamfer": 30.2,
    "cap": 27.4,
    "teeth": 48,
    "skirt_rgb": "a99bd0",
    "chamfer_rgb": "cbb6ff",
    "cap_rgb": "7a5bc4",
    "notch_rgb": "ffffff",
    "notch": (13.0, 26.0, 1.15),   # from, to (radius), half width
    "notch_glow": "a04dff",
}

# ---- Value arc and scale
ARC = {"radius": 45.5, "start": 135.0, "span": 270.0, "width": 1.2, "groove": "0a0614", "tick_rgb": "e6dcff", "tick": 0.42}

# ---- Fader (256 x 44)
FADER = {"cap": (26.0, 34.0, 6.0), "cap_rgb": "a48fe0", "line_rgb": "ffffff", "track": "0a0614"}
