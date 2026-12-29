"""skin_build.py - builds Nebula-style Plugin Skins ("Proposta A") from a ui.json.

Shared by plugins/Nebula/make_skins.py and plugins/Nebula/NebulaFX/make_skins.py. ui.json stays the
source of which parameter sits where (reading order, 4 x 4, Q-Link columns); this module replaces
the generator's grid and kit graphics with the agreed design:

  * each page: a nebula background JPEG (skin_art.render_background) with one glass panel per
    Q-Link column that has controls, column captions, the NEBULA logo and a subtitle;
  * columns 292 px wide at x = 26 / 338 / 650 / 962, rows 133 px high from y = 70;
  * knobs and faders = lit metal film strips (skin_knobs.py, looks in skin_theme.py),
    bool switches = performance pads under a name / value row, 2-4 way choices = segment buttons
    under a row of choice captions (no text is ever drawn on a button: touch), menus = a value box;
  * the Q-Link focus rectangle (qlinkBoundsData) = the column's glass panel;
  * 1.21: every control has a family accent bar (FAMILIES: key, space, motion, level, tone) beside
    its name (1.72: the two-ring mark of controls on more than one page is gone), switches / choices with a talking
    value ("Latch: holds", NebulaText.h) show it beside their name, the segment captions are
    children of their control and the column captions sit above the panel (touch rule below);
    skin_check.check() fails the build if any Label / Image overlaps a button, knob or control cell;
  * 1.30: knob arcs and fader fills in the control's family colour; momentary buttons carry an
    icon (skin_art.ICONS); a 2-4 way choice shows each choice's name inside its segment (a Label
    under a see-through button); the controls of a module that is off are drawn dimmed (a "dim
    twin" over the cell, build(dims=...)); the nebula of a page leans to its group's colour
    (build(tints=...)) and the subtitle names the group;
  * 1.47: the switch of a module that is off carries a golden halo and a golden value (a "call twin",
    build(calls=...)): the module is off, turn it on here; build(fixed=True) stops the build when a
    parameter on more than one page is not in the same column and row (the same Q-Link) everywhere.

All TUI objects keep the versions / key orders of tools/gen_ui.py (the documented format).
"""
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "tools"))
sys.path.insert(0, HERE)
import gen_ui  # noqa: E402
import skin_art as art  # noqa: E402
import skin_check  # noqa: E402
import skin_knobs as knobs  # noqa: E402
import skin_theme as theme  # noqa: E402
from gen_ui import Obj, obj, entry, component_definition, action, control_actions  # noqa: E402

INK = theme.INK
MUTED = theme.MUTED
VIOLET_HI = theme.VIOLET_HI
ACCENT = theme.ACCENT
OVERLAY_BG = theme.OVERLAY_BG
FONT = "Titillium Web"

# Cell layout of the switches (cell = 292 x 133). Text rows end above the buttons (touch rule, pad_def).
HEADER_H = 46          # pad: name / value row 8..38, pad from y 46 (art.PAD_H 78 -> ends at 124)
CAP_Y, CAP_H = 36, 22  # radio: choice captions row 36..58 under the name (6..34)
SEG_Y = 60             # radio: segment buttons from y 60 (art.SEG_H 64 -> ends at 124)
COLCAP_Y = art.PANEL_Y - 23   # 1.21: column captions 47..69, above the panel (they used to cover the first row's top)
LOGO_Y = 12                   # 1.21: logo / subtitle 10 px higher, to make room for the column captions

# 1.29 signal-flow strip (top right of every page, build(flow=...)): a "motion" pill, then the
# audio chain as pills joined by arrows; a line under the chain from the motion pill (motion acts on
# every stage). The stages a page works on are lit. Pills, arrows and line are in the background
# JPEG; the stage names are Labels (above the column captions, far from every control).
FLOW_X0, FLOW_X1 = 520, 1254
FLOW_Y, FLOW_H = 8, 22
FLOW_GAP, FLOW_MOTION_GAP = 12, 18
FLOW_LINE_Y = 37
FLOW_LIT, FLOW_DIM = "fffff6ff", "ff8c82ac"
SUBTITLE_W_FLOW = FLOW_X0 - 8 - (26 + 176 + 16)   # the subtitle ends before the strip

# 1.29 status pads (build(status=...)): switches whose value text is a state (Held 2, Exact, Gen 14,
# 3 steps) show the value big and warm in the row above the pad (HOLD, a 2-way segment switch
# because its On text is "Armed", shows it right of its name). The texts come from formatValue,
# which the MPC asks for when it redraws the control (a press, a page change): never pushed from
# the audio thread (1.12: the MPC does not re-read values written by process()).
STATUS_INK = theme.STATUS_INK
STATUS = set()

# 1.30 dim twins (build(dims=...)): {switch parameter: [controls]}. While the switch is off (choice /
# bool at step 0, or a continuous 0..100 % amount at 0) a second, dimmed copy of each control is
# shown over it: the same parameter and actions (touch, Q-Link, overlay work as usual), with an
# opaque background cut from the page background (the bright control under it is hidden), grey
# artwork and muted texts. It is shown through IndexedEnabling on the switch, the mechanism of
# ui.json "visibleWhen"; if a firmware ever ignored it, the twin would stay hidden and the
# control simply look as before 1.30 (never the other way round).
# 1.50.1: a page-level fixed text (subtitle, flow pills, column captions) is bound to parameter 0. On the
# MPC Live III (MPC 3.10.1) a Label whose handle maps to nothing is not drawn, whatever its
# showWhenDataModelInvalid ("Invalid" hid them in 1.21, an unmapped "Data" from 1.21.1 to 1.50.0: empty
# boxes); the texts inside a control cell were always drawn because the cell maps Data to its parameter.
# A Text label shows its fixed text and only needs a valid handle (Master is always there); it takes no
# touch and no focus.
TEXT_REMAP = [("Data", "Parameter 0")]

DIM_INK = theme.DIM_INK
DIM_STEPS = 101           # quantisation of a continuous 0..100 % switch: step 0 = exactly 0
DIM_OF = {}               # control name -> switch parameter name
SEGT_Y = 52               # 1.30 segment buttons (with the choice name inside) from y 52 to 118

# 1.47 call twins (build(calls=...)): a module switch that is off gets a second copy of its control over
# it, like a dim twin (same parameter and actions, IndexedEnabling on itself at step 0), drawn with a
# golden halo cut into its background (call_halo) and its value ("Off") in CALL_INK.
CALL_INK = theme.CALL_INK

# 1.50.1 unused twins: a ui.json "visibleWhen" control (Star Rate / Star Div, Dly Time / Dly Div, LFO n
# Rate / Div, Orbit Len, Orbit Div, Mono Freq, Planet) is no longer hidden while its switch picks the
# other choice: a dimmed copy (the dim twin's design) is shown in its cell instead, one per other step
# of the switch. Its Q-Link turns it on every page anyway, so the screen now shows what the Q-Links
# move; the bright control is shown while it is the one in use, as before.
CALL_RGB = theme.CALL_RGB
CALLS = set()

# 1.57 XY pads (build(xypads=...)): {page: (column, x parameter, y parameter)}. The column's first two
# rows keep the two parameters as ordinary knobs (their Q-Links, exact values and the fallback if a
# firmware does not draw the XYPad); rows 3-4 hold an XYPad widget (docs/ui-reference.md 6.14) bound to
# both, over a well painted into the page background, with a one-line hint above it. The column's
# panel and Q-Link rectangle span all four rows.
XYPADS = {}
XY_HINT_H = 24

# 1.60 pad rows (build(padrows=...)): {page: (column, parameter, hint)}. A 9-step choice (None, 1..8: Nebula's
# Scene / Set List) drawn in rows 3-4 of its column as eight radio pads, 1-4 over 5-8, the same Button
# type as the segment switches (each pad sets the parameter to its step; the one playing is lit). Row 3
# is the parameter's own cell in ui.json (its Q-Link: turning it steps through the scenes), row 4 is
# "empty" there and carries the hint line and pads 5-8. Both halves map Data to the parameter.
PADROWS = {}
# 1.63: a pad row may name its pads (a 4th element: the names of steps 1..n-1, n <= 8): Init Layer's
# WATER / STARS / ... pads. Pads past the last name are not drawn.

# 1.83 the texts of the buttons that act at every press (build(actions=...)): {parameter: [off, on]}.
ACTIONS = {}

# 1.63 tap-only parameters (build(no_qlink=...)): no Q-Link turns them (a turn would act at every step:
# Init Layer resets a layer); their cells are still touched as pads.
NO_QLINK = set()

# 1.63 "try this" line (build(tries=...)): {page: text}. One line under the panels (y 604..626, the strip the
# panels leave free), centred, muted: a first thing to try on the page. A fixed Text label bound to
# parameter 0 like the captions (TEXT_REMAP). At most TRY_MAX characters (one line at 15 px).
TRY_Y, TRY_H, TRY_MAX = 604, 22, 110
COUNTER_W = 200   # 1.79: the page counter, right of the try line (a 110-character try line ends near x 1000)
TRIES = {}


# 1.73 SOUNDS page (build(sounds=page)): the factory programs by type (src/NebulaSounds.h). Column 1 = the eight
# types; columns 2-4 = twelve sound buttons over a footer (page arrows, Seamless, the sound playing). Every text is
# fixed: there is one button group per (type, page), shown by IndexedEnabling on Sound Type and Sound Page, so nothing
# depends on the MPC reading a button text again. A sound button is a radio Button on Sound (None, 1..SND_SLOTS). The
# four Q-Links (Sound Type, Sound, Sound Page, Seamless) are column 1 of ui.json; their rectangle is the whole page.
SOUNDS_PAGE = None
SND_PER, SND_PAGES = 12, 3
SND_SLOTS = SND_PER * SND_PAGES
SND_TYPE_H, SND_PITCH = 58, 66      # type buttons
SND_BTN_W, SND_BTN_H, SND_ROW = 264, 88, 99   # sound buttons: 4 rows in the three upper cells
SND_ARROW_W = 76


def sound_lists(project_dir):
    """[(type name, [sound label, ...]), ...] from src/NebulaSounds.h, in its order."""
    with open(os.path.join(project_dir, "src", "NebulaSounds.h"), "r", encoding="utf-8") as f:
        text = f.read()
    types = re.findall(r'"([^"]+)"', re.search(r"kTypeNames\[kTypes\] = \{(.*?)\};", text, re.S).group(1))
    out = [(t, []) for t in types]
    for t, lab in re.findall(r'^\s+\{(\d), "[^"]+", "([^"]+)"\},', text, re.M):
        out[int(t)][1].append(lab)
    if len(types) != 8 or any(not 1 <= len(l) <= SND_SLOTS for _t, l in out):
        raise SystemExit("skin_build: NebulaSounds.h needs 8 types of 1..%d sounds" % SND_SLOTS)
    return out


def sound_button(w, h, arrow=0):
    names = ["snd%dx%d%s_%s.png" % (w, h, {0: "", -1: "l", 1: "r"}[arrow], k) for k in ("on", "off")]
    return [need(n, lambda p, on=n.endswith("_on.png"): art.render_sound_button(p, w, h, on, arrow)) for n in names]


def sound_types_def(lists):
    on, off = sound_button(SND_BTN_W, SND_TYPE_H)
    kids = []
    for k, (t, _l) in enumerate(lists):
        box = bounds(14, 4 + k * SND_PITCH, SND_BTN_W, SND_TYPE_H)
        kids.append(entry("type name %d" % k, "Label", label("Text", INK, 25.0, "horizontallyCentred verticallyCentred", t, style="SemiBold"),
                          box, "No", "Show", "Always"))
        kids.append(entry("type %d" % k, "Button", gen_ui.button_data(on, off, k, len(lists)), box, "No", "Show", "Always"))
    return component_definition(control_actions("knob overlay", double_click=False), kids, "00000000")


def sound_group_def(labels, first):
    on, off = sound_button(SND_BTN_W, SND_BTN_H)
    kids = []
    for k, lab in enumerate(labels):
        r, c = divmod(k, 3)
        box = bounds(art.COL_X[c + 1] - art.COL_X[1] + 14, 8 + r * SND_ROW, SND_BTN_W, SND_BTN_H)
        kids.append(entry("name %d" % (first + k), "Label", label("Text", INK, 25.0, "horizontallyCentred verticallyCentred", lab, style="SemiBold"),
                          box, "No", "Show", "Always"))
        kids.append(entry("sound %d" % (first + k), "Button", gen_ui.button_data(on, off, first + k, SND_SLOTS + 1), box, "No", "Show", "Always"))
    return component_definition(control_actions("knob overlay", double_click=False), kids, "00000000")


def sound_arrows_def(page, pages):
    """Page arrows: each is a radio Button on the page it leads to (round at the ends); one page: no arrows."""
    y = (art.CELL_H - SND_BTN_H) // 2
    kids = [entry("page", "Label", label("Text", INK, 26.0, "horizontallyCentred verticallyCentred", "%d / %d" % (page + 1, pages), style="SemiBold"),
                  bounds(14 + SND_ARROW_W, y, SND_BTN_W - 2 * SND_ARROW_W, SND_BTN_H), "No", "Show", "Always")]
    if pages > 1:
        for d, x in ((-1, 14), (1, 14 + SND_BTN_W - SND_ARROW_W)):
            _on, off = sound_button(SND_ARROW_W, SND_BTN_H, d)
            kids.append(entry("back" if d < 0 else "next", "Button", gen_ui.button_data(off, off, (page + d) % pages, SND_PAGES),
                              bounds(x, y, SND_ARROW_W, SND_BTN_H), "No", "Show", "Always"))
    return component_definition(control_actions("knob overlay", double_click=False), kids, "00000000")


def sound_now_def():
    """The sound playing (under EDIT)."""
    kids = [entry("value", "Label", label("Value", STATUS_INK, 25.0, "horizontallyCentred verticallyCentred", style="SemiBold"),
                  bounds(6, 0, art.COL_W - 12, 38), "No", "Show", "Always")]
    return component_definition(control_actions("knob overlay", double_click=False), kids, "00000000")


def sounds_page(lists, table, defs_used):
    """The SOUNDS page's entries (all but Seamless, an ordinary knob cell)."""
    ty, pg, snd = (table.by_name[n].handle for n in ("Sound Type", "Sound Page", "Sound"))
    out = []

    def cell(name, fn, box, handle, focus, when=None):
        defs_used.setdefault(name, {"base": "sounds", "fn": fn})
        out.append(entry(name if when is None else "%s %s" % (name, when[0]), name, obj(("version", 1), ("handleName", "Data")), bounds(*box),
                         focus, "Hide", "Always", remap=[("Data", handle)], invalidating=when[1] if when else None))
    x1, y3 = art.COL_X[1], art.PANEL_Y + 3 * art.CELL_H
    cell("sound types", lambda: sound_types_def(lists), (art.COL_X[0], art.PANEL_Y, art.COL_W, 4 * art.CELL_H), ty, "Yes")
    for t, (tname, labels) in enumerate(lists):
        pages = -(-len(labels) // SND_PER)
        for p in range(pages):
            when = ["IndexedEnabling/%d/%d/%s" % (t, len(lists), ty), "IndexedEnabling/%d/%d/%s" % (p, SND_PAGES, pg)]
            part = labels[p * SND_PER:(p + 1) * SND_PER]
            cell("sounds %s %d" % (tname, p + 1), lambda part=part, p=p: sound_group_def(part, p * SND_PER + 1),
                 (x1, art.PANEL_Y, art.COL_X[3] + art.COL_W - x1, 3 * art.CELL_H), snd, "Yes", ("", when))
            cell("sound arrows %d of %d" % (p + 1, pages), lambda p=p, pages=pages: sound_arrows_def(p, pages),
                 (x1, y3, art.COL_W, art.CELL_H), pg, "Yes", (tname, when))
    cell("sound edit", edit_def, (art.COL_X[3], y3 + 12, art.COL_W, SND_TYPE_H), table.by_name["EDIT"].handle, "Yes")
    cell("sound now", sound_now_def, (art.COL_X[3], y3 + 12 + SND_TYPE_H + 8, art.COL_W, 38), snd, "No")
    return out


# 1.77 DUO (build(duo={...})): two sounds, one screen.
#   mark   every page: while DUO is on the subtitle's place says which sound the page works on and a tap goes to the other
#          one (DUO View: Off / SOLO / BED; EDIT); EDIT BED also draws an amber frame round the page.
#   big    {parameter: words}: a pad with its name on it and its answer above ("Hold a chord").
#   show   (page, switch, {control: [steps]}): controls used only at those steps of the switch: dimmed at the others,
#          hidden at step 0, where the help cards stand instead.
#   help   [((column, row, rows), title, [line, ...]), ...]
#   caps   {column: caption while the switch is not at step 0} (1.77.1; as long as the page's own, they share its plate)
DUO = None
BED_RGB, BED_INK = theme.BED_RGB, theme.BED_INK
MARK_X, MARK_Y, MARK_W, MARK_H = 214, 6, 300, 36


def bed_button(w, h, name="snd"):
    n = "bed%dx%d_on.png" % (w, h)
    return need(n, lambda p: art.render_bed_button(p, w, h))


def is_step(k, p, n=None):
    return "IndexedEnabling/%d/%d/%s" % (k, n or len(p.choices), p.handle)


def mark_def(state, subtitle):
    """0: the subtitle; 1 / 2: the sound being edited, a button to the other one."""
    if state == 0:
        kids = [entry("subtitle", "Label", label("Text", MUTED, 17.0, "left bottom", subtitle, case="Upper Case"),
                      bounds(4, 2, SUBTITLE_W_FLOW, 30), "No", "Show", "Always")]
        return component_definition([], kids, "00000000")
    img = need("mark_%d.png" % state, lambda p: art.render_mark(p, MARK_W, MARK_H, state == 2))
    ink = BED_INK if state == 2 else INK
    kids = [entry("plate", "Image", image_data(img), bounds(0, 0, MARK_W, MARK_H), "No", "Show", "Always"),
            entry("who", "Label", label("Text", ink, 21.0, "left verticallyCentred", "EDITING THE BED" if state == 2 else "EDITING THE SOLO", style="SemiBold"),
                  bounds(14, 0, 176, MARK_H), "No", "Show", "Always"),
            entry("go", "Label", label("Text", ink if state == 2 else MUTED, 15.0, "right verticallyCentred", "TAP: SOLO" if state == 2 else "TAP: BED", style="SemiBold"),
                  bounds(192, 0, MARK_W - 206, MARK_H), "No", "Show", "Always"),
            entry("edit", "Button", gen_ui.button_data("clear.png", "clear.png", 2 - state, 2), bounds(0, 0, MARK_W, MARK_H), "No", "Show", "Always")]
    need("clear.png", lambda p: art.render_clear(p))
    return component_definition([action("Mouse Down", "Q-Link", "Data", "")], kids, "00000000")


def duo_mark(page, subtitle, table, defs_used):
    view, edit = table.by_name["DUO View"], table.by_name["EDIT"]
    out = []
    for k in range(3):
        name = "mark %d" % k if k else "subtitle " + page
        defs_used.setdefault(name, {"base": "sounds", "fn": lambda k=k: mark_def(k, subtitle)})
        out.append(entry(name, name, obj(("version", 1), ("handleName", "Data")), bounds(MARK_X, MARK_Y, MARK_W, MARK_H), "No", "Hide", "Always",
                         remap=[("Data", edit.handle)], invalidating=[is_step(k, view)]))
    t = 5
    for n, (x, y, w, h) in enumerate(((0, 0, art.W, t), (0, TRY_Y + TRY_H - 2 + 4 - t, art.W, t), (0, t, t, art.H - 2 * t), (art.W - t, t, t, art.H - 2 * t))):
        if n == 1:
            y = art.H - t
        name = "bed frame %d" % n
        img = need("bedframe_%dx%d.png" % (w, h), lambda p, w=w, h=h: art.render_tag(p, w, h, BED_RGB, 0))
        defs_used.setdefault(name, {"base": "sounds", "fn": lambda img=img, w=w, h=h: component_definition(
            [], [entry("line", "Image", image_data(img), bounds(0, 0, w, h), "No", "Show", "Always")], "00000000")})
        out.append(entry(name, name, obj(("version", 1), ("handleName", "Data")), bounds(x, y, w, h), "No", "Hide", "Always",
                         remap=[("Data", view.handle)], invalidating=[is_step(2, view)]))
    return out


def big_def(words, fam):
    """A pad with its name on it; its value above it says what it waits for or what it did."""
    w, h = 256, 76
    on, off = sound_button(w, h)
    kids = [focus_child(), accent(fam, 6, 8),
            entry("value", "Label", label("Value", STATUS_INK, 22.0, "horizontallyCentred verticallyCentred", style="SemiBold"), bounds(18, 6, w, 32), "No", "Show", "Always"),
            entry("words", "Label", label("Text", INK, 27.0, "horizontallyCentred verticallyCentred", words, style="SemiBold"), bounds(18, 44, w, h), "No", "Show", "Always"),
            entry("pad", "Button", gen_ui.button_data(on, off, 1, 1), bounds(18, 44, w, h), "No", "Show", "Always")]
    return component_definition(control_actions("knob overlay", double_click=False), kids, "00000000")


def edit_def(title=None):
    """SOLO | BED: whose sound every page shows. The BED's button lights amber, like the mark."""
    w, gap, y, h = 124, 8, 44 if title else 0, 76 if title else SND_TYPE_H
    on, off = sound_button(w, h)
    kids = [focus_child(), accent("tone", 6, 8),
            entry("title", "Label", label("Text", INK, 21.0, "horizontallyCentred verticallyCentred", title, style="SemiBold"), bounds(18, 6, 256, 32), "No", "Show", "Always")] if title else []
    for k, t in enumerate(("SOLO", "BED")):
        box = bounds(18 + k * (w + gap), y, w, h)
        kids.append(entry("edit name %d" % k, "Label", label("Text", INK, 25.0, "horizontallyCentred verticallyCentred", t, style="SemiBold"), box, "No", "Show", "Always"))
        kids.append(entry("edit %d" % k, "Button", gen_ui.button_data(bed_button(w, h) if k else on, off, k, 2), box, "No", "Show", "Always"))
    return component_definition(control_actions("knob overlay", double_click=False), kids, "00000000")


def help_def(title, lines, h):
    kids = [entry("title", "Label", label("Text", STATUS_INK, 21.0, "left verticallyCentred", title, style="SemiBold"), bounds(22, 12, 254, 30), "No", "Show", "Always")]
    y = 52
    for k, t in enumerate(lines):
        if t:
            kids.append(entry("line %d" % k, "Label", label("Text", INK, 19.0, "left verticallyCentred", t), bounds(22, y, 258, 26), "No", "Show", "Always"))
        y += 27 if t else 15
    if y > h:
        raise SystemExit("skin_build: the help card %s is too long" % title)
    return component_definition([], kids, "00000000")


# 1.76 modulation examples (build(examples=...)): a strip across row 4 of the MOD pages. Ten buttons (OFF, the eight
# examples: radio Buttons on Example; KEEP: a pad) under one line that says what plays. Every text is fixed and shown by
# IndexedEnabling on Example / Example In, so nothing waits for the MPC to read a text again. The slot the example took
# carries a golden caption (Example In). Example is also the page's Q-Link in column 1 row 4; KEEP is touch only.
EXAMPLES = None          # {"pages": {page: first slot}, "list": [(name, hint, line), ...], "none": line, "room": line}
EX_IN = 8                # choices of Example In: None, Mod 1..6, No room
EX_X, EX_W, EX_GAP, EX_Y, EX_H = 10, 113, 7, 42, 82


def ex_x(k):
    return EX_X + k * (EX_W + EX_GAP) + (8 if k > 0 else 0) + (8 if k > 8 else 0)


def ex_text(text, colour, size, just="left verticallyCentred", w=1200, h=28, bg=""):
    return component_definition([], [entry("text", "Label", label("Text", colour, size, just, text, style="SemiBold"),
                                           bounds(0, 0, w, h), "No", "Show", "Always")], "00000000", bg_image=bg)


def ex_buttons_def():
    on, off = sound_button(EX_W, EX_H)
    kids = []
    for k, (name, hint) in enumerate([("OFF", "as it was")] + [(n, h) for n, h, _l in EXAMPLES["list"]]):
        x = ex_x(k)
        kids += [entry("ex name %d" % k, "Label", label("Text", INK, 23.0, "horizontallyCentred verticallyCentred", name, style="SemiBold"),
                       bounds(x, 12, EX_W, 34), "No", "Show", "Always"),
                 entry("ex hint %d" % k, "Label", label("Text", MUTED, 15.0, "horizontallyCentred verticallyCentred", hint),
                       bounds(x, 46, EX_W, 24), "No", "Show", "Always"),
                 entry("ex %d" % k, "Button", gen_ui.button_data(on, off, k, len(EXAMPLES["list"]) + 1), bounds(x, 0, EX_W, EX_H), "No", "Show", "Always")]
    return component_definition(control_actions("knob overlay", double_click=False), kids, "00000000")


def ex_keep_def():
    on, off = sound_button(EX_W, EX_H)
    kids = [entry("keep name", "Label", label("Text", STATUS_INK, 23.0, "horizontallyCentred verticallyCentred", "KEEP", style="SemiBold"),
                  bounds(0, 12, EX_W, 34), "No", "Show", "Always"),
            entry("keep hint", "Label", label("Text", MUTED, 15.0, "horizontallyCentred verticallyCentred", "make it mine"),
                  bounds(0, 46, EX_W, 24), "No", "Show", "Always"),
            entry("keep", "Button", gen_ui.button_data(on, off, 1, 1), bounds(0, 0, EX_W, EX_H), "No", "Show", "Always")]
    return component_definition(control_actions("knob overlay", double_click=False), kids, "00000000")


def examples_strip(page, table, defs_used):
    ex, where, keep = (table.by_name[n].handle for n in ("Example", "Example In", "KEEP"))
    n = len(EXAMPLES["list"]) + 1
    x0, y0 = art.COL_X[0], art.PANEL_Y + 3 * art.CELL_H
    out = []

    def cell(name, fn, box, handle, focus="No", when=None):
        defs_used.setdefault(name, {"base": "sounds", "fn": fn})
        out.append(entry(name, name, obj(("version", 1), ("handleName", "Data")), bounds(*box), focus, "Hide", "Always",
                         remap=[("Data", handle)], invalidating=when))
    is_ex = lambda k: "IndexedEnabling/%d/%d/%s" % (k, n, ex)
    is_in = lambda k: "IndexedEnabling/%d/%d/%s" % (k, EX_IN, where)
    line = (x0 + 18, y0 + 9, 1080, 28)
    cell("example none", lambda: ex_text(EXAMPLES["none"], MUTED, 19.0, w=1080), line, ex, when=[is_ex(0), is_in(0)])
    cell("example no room", lambda: ex_text(EXAMPLES["room"], STATUS_INK, 19.0, w=1080), line, ex, when=[is_in(EX_IN - 1)])
    for k, (_n, _h, txt) in enumerate(EXAMPLES["list"]):
        cell("example line %d" % (k + 1), lambda txt=txt: ex_text(txt, INK, 19.0, w=1080), line, ex, when=[is_ex(k + 1)])
    for s in range(1, EX_IN - 1):
        cell("example in %d" % s, lambda s=s: ex_text("in MOD %d" % s, STATUS_INK, 21.0, "right verticallyCentred", w=120),
             (x0 + 1228 - 18 - 120, y0 + 9, 120, 28), where, when=[is_in(s)])
    cell("example buttons", ex_buttons_def, (x0, y0 + EX_Y, ex_x(8) + EX_W, EX_H), ex, "Yes")
    cell("example keep", ex_keep_def, (x0 + ex_x(9), y0 + EX_Y, EX_W, EX_H), keep, "Yes")
    first = EXAMPLES["pages"][page]
    tag = need("ex_tag.png", lambda p: art.render_tag(p, art.COL_W - 36, 22, theme.CALL_RGB))
    for c in range(4):
        if first + c < EX_IN - 1:
            cell("example here", lambda: ex_text("THE EXAMPLE IS HERE", "ff140c22", 16.0, "horizontallyCentred verticallyCentred", art.COL_W - 36, 22, tag),
                 (art.COL_X[c] + 18, COLCAP_Y, art.COL_W - 36, 22), where, when=[is_in(first + c)])
    return out


# 1.79 list boxes (build(lists=...)): parameters whose "knob" + "overlay": "menu" cell in ui.json is drawn as Nebula's
# list box (list_def: name, value, a touch opens the list panel), as their "widget": "slider" cells were up to 1.78
# (the SDK's gen_ui now warns about "slider", the MPC's generic slider, which Nebula never drew). Same components.
LIST_BOXES = set()

# 1.76 cell hints (build(hints=...)): {parameter: words} beside a list's name or above a knob's: what this control
# answers (WHO MOVES, WHAT MOVES, HOW MUCH).
HINTS = {}


def xy_rect(col):
    """(x, y, w, h) of the XYPad widget in column col (rows 3-4, under the hint line)."""
    x0, y0 = art.COL_X[col], art.PANEL_Y + 2 * art.CELL_H
    # The full column width down to the panel's bottom edge: the lower half of the glass panel is the pad (the
    # Q-Link rectangle then has the same gap, none, on every side; tools/validate.py checks it).
    return x0, y0 + 6 + XY_HINT_H + 4, art.COL_W, 2 * art.CELL_H - (6 + XY_HINT_H + 4)

# 1.21 families: one accent colour per kind of control (skin_art.FAMILY_RGB). Same names mean the
# same thing in Nebula and Nebula FX. Rule of thumb: "how much of a layer you hear" (Mix / Level /
# Master) = level; a layer's own character = tone, its stereo place = space, its pitch = key.
FAMILIES = {
    "key": ["Root", "Scale", "Tuning", "Planet", "Drone Voices", "Voicing", "Chord Oct", "Harm Drift",
            "Osc1 Oct", "Osc1 Semi", "Osc1 Fine", "Osc2 Oct", "Osc2 Semi", "Osc2 Fine", "Star Notes", "Star Range",
            "Star Oct", "Str Range", "Tex Pitch", "Grain Pitch", "Shim Intvl", "Fly Note", "Mutate Harm", "Drop Notes",
            "Sub1 Div", "Sub2 Div", "Chord Prog", "Prog Bars", "Prog Mode", "Redshift",
            "Cosmos Key",   # 1.62: how much of the Cosmos lands on key notes
            "BED Chord", "Pedal", "BED Octave", "DUO Split", "Chords By", "NEW CHORD", "Chord Pad",   # 1.74 DUO; 1.77: Chords By, NEW CHORD; 1.79
            "Progression", "Chord Bars",   # 1.75
            "Sat Range", "Endless Mode"],   # 1.64: how far the Satellite wanders; Endless glides or steps in the key
    "space": ["Space", "Dream", "Rev Size", "Size", "Pre-Delay", "Rev Pre", "Damping", "Rev Damp", "Bloom", "Shimmer",
              "Freeze", "Freeze Mode", "Rev Mode", "Dly Sync", "Dly Div", "Dly Time", "Dly Feedbk", "Dly Fdbk",
              "Dly Tone", "Ensemble", "Ens Depth", "Spread", "Width", "Osc1 Pan", "Osc2 Pan", "Star Width",
              "Grain Spread", "Str Spread", "Tex Width", "Water Depth", "Submerge", "Water Width",
              "Mono Bass", "Mono Freq", "Shim Blend", "Shim Mode", "Binaural", "3D Depth", "Horizon",
              "Cosmos Width",   # 1.62
              "Make Room",   # 1.74
              "Dly Mode", "Ens Mode",   # 1.66: where the echoes go, how the ensemble moves
              "PP Ratio",   # 1.80: how the echoes lilt
              "Distance", "City Width"],   # 1.67 City: how far away the street is, how wide
    "motion": ["Evo Speed", "Evo Depth", "Randomness", "Stability", "Movement", "Variation", "Evo Freeze", "Orbit",
               "Orbit Len", "Orbit Sync", "Orbit Div", "Evo Sync", "Evo Div", "Evo Grain", "CAPTURE", "RECALL",
               "RE-EVOLVE", "MUTATE", "Mutate Amt", "MUT BACK", "MUT FWD", "Lock Osc", "Lock Filter", "Lock FX", "Lock Mod", "LFO Rate", "LFO Depth", "Gravity", "Grav Period", "FLYBY",
               "Fly Speed", "Fly Dist", "Fly Dir", "Fly Source", "Drift", "Wow", "Morph", "Morph Target",
               "Press Glide", "Press Curve", "Vowel Move", "Star Sync", "Star Div", "Star Rate", "Star Density",
               "Drop Density", "Waves", "Wave Period", "Pulse", "Pulse Div", "Pulse Shape", "Pulse Width",
               "Strum", "Strum Mode", "Strum Div", "Strum Ring", "Pulse Poly", "Strum Poly", "Water Sync",
               "Chaos Rate", "Walk Rate", "Follow Time", "Follow Gain", "VLFO Rate", "VLFO Shape", "Prog Glide", "Loop Bars", "Loop Speed", "Loop Rev",
               "COLLAPSE", "Fall Time", "XY X", "XY Y", "Sparks",
               # 1.60 live performance: scenes, journey, set list, quantize, MIDI maps
               "Scene", "STORE", "Scene Glide", "JOURNEY", "Jrny Loop", "Leg1 Time", "Leg2 Time", "Leg3 Time", "Leg4 Time",
               "Leg1 Curve", "Leg2 Curve", "Leg3 Curve", "Leg4 Curve", "Quantize", "Seamless", "Set List",
               "Sound Type", "Sound Page", "Sound",   # 1.73 SOUNDS page
               "Chord Glide",   # 1.74 DUO
               "Example", "Example In",   # 1.76
               "Fav 1", "Fav 2", "Fav 3", "Fav 4", "Fav 5", "Fav 6", "Fav 7", "Fav 8", "Pad Notes", "CC Map",
               # 1.61 rhythm: step gate, grid, Euclid layers, Duck, Strum upgrades, the 16 step levels
               "Step Gate", "Step Div", "Steps", "Step Shape", "Swing", "Step Chance", "Human", "Seq Glide",
               "Euc Stars", "Euc Drops", "Euc Sparks", "Euc Rotate", "Duck", "Duck Div", "Duck Shape",
               "Arp Pattern", "Ratchet", "Arp Chance", "Accent",
               "Step 1", "Step 2", "Step 3", "Step 4", "Step 5", "Step 6", "Step 7", "Step 8", "Step 9", "Step 10", "Step 11", "Step 12", "Step 13", "Step 14", "Step 15", "Step 16",
               # 1.62 Cosmos: how the space radio moves
               "Whistle Fall", "Chorus Rise", "Pulsar Rate", "Euc Pulsar",
               # 1.64 extras: which way MUTATE leans, the long tide, how Endless and the Satellite move
               "Mut Dir", "Tide Time", "Tide Bars", "Endless Dir", "Endless Time", "Sat Pace", "Sat Glide",
               "VLFO Delay",   # 1.65: how long the vibrato waits after a note
               "Event Rate"],   # 1.67 City: how often something happens in the street
    "level": ["Master", "Output", "Input", "Dry/Wet", "Osc1 Level", "Osc2 Level", "Sub Level", "Noise Level",
              "Chord Level", "Star Level", "CONSTELL", "Rev Mix", "Dly Mix", "Ens Mix", "Grain Mix", "Str Mix",
              "Tex Mix", "Formant Mix", "Reso Mix", "Amp Attack", "Amp Release", "Amp Decay", "Amp Sustain", "Atk Curve", "Rel Curve", "HOLD", "RELEASE", "Hold Mode",
              "Hold Fade", "WATER", "Water Level", "Bed Level", "Abyss", "Sonar", "Sub1 Level", "Sub2 Level",
              "Loop", "LOOP REC", "Loop Level", "Loop Grain",
              # 1.60 how much you hear: layer mutes, swell / fade, the output guard
              "Mute Water", "Mute Stars", "Mute Grain", "Mute Strings", "Mute Texture", "Mute Fade",
              "Swell In", "FADE OUT", "Fade Time", "Safety",
              # 1.62 Cosmos: the stage and its layers
              "COSMOS", "Cosmos Level", "Whistlers", "Mag Chorus", "Pulsar", "Cosmic Hiss", "Radio Static", "Mute Cosmos",
              "Init Layer",
              "Endless", "Satellite",   # 1.64: the Shepard-Risset layer and the slow melodic line
              "DUO", "BED Volume",   # 1.74
              "CITY", "City Level", "Mute City"],   # 1.67: the city ambience layer
    "tone": ["Cutoff", "Resonance", "Low Cut", "Air", "Tape Drive", "Noise Tone", "Osc1 Wave", "Osc2 Wave",
             "Osc1 Morph", "Osc2 Morph", "Unison", "Detune", "Vowel", "Fmt Shift", "Reso Decay", "Reso Bright",
             "Grain Size", "Grain Dens", "Grain Spray", "Reverse", "Grain Freeze", "Str Decay", "Str Bright",
             "Str Detune", "Texture", "Tex Scan", "Tex Pos", "Tex Grain", "Tex Tone", "Star Tone", "Star Length",
             "Memory", "Drone", "Quality", "CPU Guard", "Voices", "Water Scene", "Scene Amt", "Bed",
             "Flt Mode", "Flt2 Mode", "Flt2 Offset", "Flt2 Reso", "Flt Route", "Flt FM",
             "Cross FM", "XFM Mode", "XFM Tone",
             "Pulsar Tone", "Cosmos Tone",   # 1.62
             # 1.65 brass voice: the sub's wave and the per-voice filter envelope and offsets
             "Sub Shape", "Flt Env Amt", "Flt Env Atk", "Flt Env Fall", "Flt Env Sus", "Env Bite", "Vel Bright", "Key Track",
             "KEEP",   # 1.76
             "Drama", "DUO Pair", "SET AS BED", "EDIT",   # 1.74 DUO; 1.75: + DUO Pair; 1.77: SET AS BED, EDIT
             "Dly Sat",   # 1.66: the colour of the repeats (like Tape Drive)
             "City Scene", "City Tone", "Event Mix"],   # 1.67 City: which street, its colour, which events
}
FAMILY_PATTERNS = [("motion", ("LFO", "Mod", "Press ", "Wheel ", "Macro ", "Mac1 ", "Mac2 ", "Mac3 ", "Mac4 "))]   # LFO1 Rate, Mod3 Dest, Press Dest 1, ...


def family_of(name):
    for fam, names in FAMILIES.items():
        if name in names:
            return fam
    for fam, prefixes in FAMILY_PATTERNS:
        if name.startswith(prefixes):
            return fam
    raise SystemExit('skin_build: parameter "%s" has no family: add it to FAMILIES in skin_build.py' % name)


def short(choice):
    """Choice caption: the part of a talking value before ':' ("Latch: holds" -> "Latch")."""
    return choice.split(":", 1)[0].strip()




def label(label_type, colour, height, justification="left verticallyCentred", text=None, style="Regular", case="Original"):
    pairs = [("version", 1),
             ("textStyle", obj(("version", 1),
                               ("font", obj(("version", 1), ("name", FONT), ("style", style), ("height", float(height)))),
                               ("colour", colour), ("justification", justification), ("case", case))),
             ("type", label_type), ("handleName", "Data")]   # 1.21.1: also for Text, as tools/gen_ui.py ("Invalid" hid them on the MPC)
    if text is not None:
        pairs.append(("text", text))
    return Obj(pairs)


def image_data(path):
    return obj(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", path))


def bounds(x, y, w, h):
    return "%d %d %d %d" % (x, y, w, h)


def focus_child():
    data = obj(("version", 1), ("backgroundColour", "19ffffff"), ("outlineColour", ACCENT),
               ("backgroundInset", 4.0), ("outlineThickness", 1.0))
    return entry("focus", "Focus", data, bounds(0, 0, art.COL_W, art.CELL_H), "No", "Show", "WhenFocussed")


def name_value(name_box, value_box, name_just="left verticallyCentred", value_just="left verticallyCentred",
               value_colour=INK, value_h=26.0, name_colour=INK):
    return [entry("name", "Label", label("Name", name_colour, 21.0, name_just, style="SemiBold"), bounds(*name_box), "No", "Show", "Always"),
            entry("value", "Label", label("Value", value_colour, value_h, value_just), bounds(*value_box), "No", "Show", "Always")]


# --------------------------------------------------------------------------------------------
# Component definitions (one cell = 292 x 133)
# --------------------------------------------------------------------------------------------
def accent(fam, x, y, dim=False):
    """Family accent bar (1.21): beside the name, never on a widget."""
    return entry("family", "Image", image_data(accent_img(fam, dim)), bounds(x, y, art.FAM_W, art.FAM_H), "No", "Show", "Always")


# 1.30 artwork variants, rendered on demand into the art cache by build() (name -> render function).
ART = {}


def need(name, fn):
    ART.setdefault(name, fn)
    return name


def knob_strip(bipolar, fam, dim):
    name = "knob_%s_%s.png" % ("b" if bipolar else "u", "dim" if dim else fam)
    return need(name, lambda p: knobs.render_knob(p, bipolar, fam, dim))


def fader_strip(bipolar, fam, dim):
    name = "fader_%s_%s.png" % ("b" if bipolar else "u", "dim" if dim else fam)
    return need(name, lambda p: knobs.render_fader(p, bipolar, fam, dim))


def accent_img(fam, dim):
    if dim:
        return need("fam_%s_dim.png" % fam, lambda p: art.render_family_bar(p, art.FAMILY_RGB[fam], True))
    return "fam_%s.png" % fam


def hint_label(text, box, just, dim):
    return entry("hint", "Label", label("Text", DIM_INK if dim else VIOLET_HI, 15.0, just, text, style="SemiBold"), bounds(*box), "No", "Show", "Always")


def knob_def(overlay, bipolar, fam, dim=False, bg="", call=False, long=False, hint=None):
    strip = knob_strip(bipolar, fam, dim)
    k = art.KNOB
    knob = gen_ui.knob_filmstrip_data(strip, art.FRAMES)
    children = [focus_child(),
                entry("knob", "Knob", knob, bounds(10, (art.CELL_H - k) // 2, k, k), "No", "Show", "Always"),
                accent(fam, 121, 34, dim)]
    children += name_value((132, 30, 152, 32), (132, 64, 152, 38), value_h=19.0 if long else 28.0,
                           name_colour=DIM_INK if dim else INK, value_colour=DIM_INK if dim else (CALL_INK if call else INK))
    if hint:
        children.append(hint_label(hint, (132, 10, 152, 20), "left verticallyCentred", dim))
    return component_definition(control_actions(overlay), children, "00000000", bg_image=bg)


def fader_def(overlay, bipolar, fam, dim=False, bg="", call=False):
    strip = fader_strip(bipolar, fam, dim)
    children = [focus_child(), accent(fam, 6, 22, dim)]
    children += name_value((18, 18, 150, 32), (124, 18, 150, 32), value_just="right verticallyCentred",
                           value_colour=DIM_INK if dim else (CALL_INK if call else VIOLET_HI), value_h=24.0,
                           name_colour=DIM_INK if dim else INK)
    children.append(entry("fader", "Knob", gen_ui.knob_filmstrip_data(strip, art.FRAMES, "Horizontal"),
                          bounds(18, 64, art.FADER_W, art.FADER_H), "No", "Show", "Always"))
    return component_definition(control_actions(overlay), children, "00000000", bg_image=bg)


# Touch rule (1.20.2): on the MPC a Label takes the touch that lands on it and does not pass it to a
# Button drawn below it (the component's Mouse Down -> Q-Link action still fires, the value does
# not change). So no Label (nor any other entry) may overlap a Button: text goes beside or above,
# and the Button is the last child of its component. 1.11.1-1.20.1 drew the pad name / value and the
# segment captions ON the buttons, which made every switch ignore touch and mouse.
def pad_images(icon, dim):
    """(on, off) images of a pad: plain, with a momentary button's icon (1.30), dimmed (1.30)."""
    icon = icon or "power"   # 1.83: a plain switch is never an empty box
    base = "pad78_%s" % icon
    out = []
    for on in (True, False):
        n = "%s_%s%s.png" % (base, "on" if on else "off", "_dim" if dim else "")
        out.append(need(n, lambda p, on=on: art.render_pad(p, on, icon, dim)))
    return tuple(out)


def pad_def(overlay, fam, status=False, icon=None, dim=False, bg="", call=False):
    """Bool switch as a performance pad: name (left) and value (right) above the pad, nothing on it.
    1.21: value 18 pt and wider ("On: frozen"); the link mark ends the header row.
    1.29 status pad: name 18 pt, value 26 pt SemiBold in STATUS_INK (the state is the point).
    1.30: a momentary button's pad carries its icon (art.ICONS) in the image."""
    y = HEADER_H
    ink = DIM_INK if dim else INK
    children = [focus_child(), accent(fam, 6, 11, dim)]
    if status:
        children += [entry("name", "Label", label("Name", ink, 18.0, "left verticallyCentred", style="SemiBold", case="Upper Case"),
                           bounds(18, 8, 112, 30), "No", "Show", "Always"),
                     entry("value", "Label", label("Value", DIM_INK if dim else (CALL_INK if call else STATUS_INK), 26.0, "right verticallyCentred", style="SemiBold"),
                           bounds(130, 4, 144, 38), "No", "Show", "Always")]
    else:
        children += [entry("name", "Label", label("Name", ink, 21.0, "left verticallyCentred", style="SemiBold", case="Upper Case"),
                           bounds(18, 8, 130, 30), "No", "Show", "Always"),
                     entry("value", "Label", label("Value", DIM_INK if dim else (CALL_INK if call else VIOLET_HI), 18.0, "right verticallyCentred"),
                           bounds(148, 8, 126, 30), "No", "Show", "Always")]
    on_img, off_img = pad_images(icon, dim)
    children.append(entry("pad", "Button", gen_ui.button_data(on_img, off_img, 1, 1),
                          bounds(18, y, art.PAD_W, art.PAD_H), "No", "Show", "Always"))
    return component_definition(control_actions(overlay, double_click=False), children, "00000000", bg_image=bg)


# 1.82.1: five segments fit a cell (48 px each) if their captions are short. Taps, the fifth choice of Chord Bars since
# 1.81, had no button before. The SDK's generator stops at four: build() raises its limit for the pages it draws itself.
MAX_SEGMENTS = 5
CHOICE_CAPTIONS = {"Chord Bars": ["1", "2", "4", "8", "Taps"]}   # the cell's name says Bars


def seg_positions(n):
    w = art.seg_width(n)
    return w, [18 + i * (w + 4) for i in range(n)]


def seg_images(n, dim):
    out = []
    for on in (True, False):
        name = "segt%d_%s%s.png" % (n, "on" if on else "off", "_dim" if dim else "")
        out.append(need(name, lambda p, on=on: art.render_segment_text(p, n, on, dim)))
    return tuple(out)


def radio_def(overlay, choices, talk, fam, status=False, dim=False, bg="", call=False):
    """2-5 way choice: name on top, the segment buttons below it. 1.21: one definition per
    parameter (the captions are the control's own children); a talking value ("Latch: holds") sits
    right of the name, which then moves left.
    1.30: each choice's name sits INSIDE its segment: a Label drawn under the see-through button
    (an earlier sibling, like the 1.22.1 list rows): the touch goes to the topmost entry, the button."""
    n = len(choices)
    w, xs = seg_positions(n)
    ink = DIM_INK if dim else INK
    children = [focus_child(), accent(fam, 6, 8, dim)]
    if status:   # 1.29: HOLD (Off / Armed / Held n): the state, big and warm, right of the name
        children += [entry("name", "Label", label("Name", ink, 18.0, "left verticallyCentred", style="SemiBold", case="Upper Case"),
                           bounds(18, 6, 112, 28), "No", "Show", "Always"),
                     entry("value", "Label", label("Value", DIM_INK if dim else (CALL_INK if call else STATUS_INK), 24.0, "right verticallyCentred", style="SemiBold"),
                           bounds(130, 2, 144, 34), "No", "Show", "Always")]
    elif talk:
        children += [entry("name", "Label", label("Name", ink, 21.0, "left verticallyCentred", style="SemiBold"),
                           bounds(18, 6, 120, 28), "No", "Show", "Always"),
                     entry("value", "Label", label("Value", DIM_INK if dim else (CALL_INK if call else VIOLET_HI), 18.0, "right verticallyCentred"),
                           bounds(138, 6, 136, 28), "No", "Show", "Always")]
    else:
        children.append(entry("name", "Label", label("Name", ink, 21.0, "left verticallyCentred", style="SemiBold"),
                              bounds(18, 6, 256, 28), "No", "Show", "Always"))
    for i, (choice, x) in enumerate(zip(choices, xs)):   # under the buttons: earlier siblings
        children.append(entry("caption %d" % i, "Label",
                              label("Text", ink, {4: 16.0, 5: 18.0}.get(n, 19.0), "horizontallyCentred verticallyCentred", choice,
                                    style="SemiBold"),
                              bounds(x + 2, SEGT_Y, w - 4, art.SEGT_H), "No", "Show", "Always"))
    on_img, off_img = seg_images(n, dim)
    for i, x in enumerate(xs):
        children.append(entry("seg %d" % i, "Button", gen_ui.button_data(on_img, off_img, i, n),
                              bounds(x, SEGT_Y, w, art.SEGT_H), "No", "Show", "Always"))
    return component_definition(control_actions(overlay, double_click=False), children, "00000000", bg_image=bg)


def list_def(overlay, fam, dim=False, bg="", call=False, hint=None):
    box = need("list_box_dim.png", lambda p: art.render_list_box(p, True)) if dim else "list_box.png"
    children = [focus_child(), accent(fam, 6, 13, dim),
                entry("name", "Label", label("Name", DIM_INK if dim else INK, 21.0, "left verticallyCentred", style="SemiBold"),
                      bounds(22, 10, 150 if hint else 250, 30), "No", "Show", "Always"),
                entry("box", "Image", image_data(box), bounds(18, 52, art.LIST_W, art.LIST_H), "No", "Show", "Always"),
                entry("value", "Label", label("Value", DIM_INK if dim else (CALL_INK if call else "ffffffff"), 27.0, "left verticallyCentred", style="SemiBold"),
                      bounds(36, 52, 196, art.LIST_H), "No", "Show", "Always")]
    if hint:
        children.append(hint_label(hint, (172, 10, 98, 30), "right verticallyCentred", dim))
    # 1.22.1: a touch opens the control's list panel (handle "Open" = its Local switch, list_panel_def)
    # and selects the Q-Link; Enter / data-wheel push still opens the knob overlay.
    acts = [action("Mouse Down", "Toggle Switch", "Open", ""), action("Mouse Down", "Q-Link", "Data", ""),
            action("Enter Pressed", "Show Overlay", "Data", overlay)]
    return component_definition(acts, children, "00000000", bg_image=bg)


# 1.22.1 list panels. The MPC's MenuOverlay opens EMPTY on MPC OS 3.10.1 for every VST plugin (also
# the SDK's StereoDelay example), so a list control opens its own panel instead: a page-sized entry,
# last on the tab (drawn over the cells), shown while the Local handle Local/2/list<index> is 1
# (IndexedEnabling). The page-sized panel is a see-through dim layer that takes every touch (a touch
# outside the list toggles the Local handle back to 0 and closes it); the list itself is a card
# anchored to the touched cell, like a drop-down: it starts at the cell's row (moved up when it would
# leave the screen) and in its column; a list wider than a column grows towards the middle of the
# screen (from the left column to the right, from the right column to the left, centred on a middle
# column). One radio Button per choice (the same Button type as the segment switches, which take
# touch) with the choice name in a Label drawn UNDER the button (an earlier sibling): the touch goes
# to the topmost entry, the button. The same parameter in another cell (Root on HARMONY / STARS /
# STRINGS) gets its own panel definition, one per (column, row).
LIST_ROWS_MAX, LIST_ROW_H, LIST_GAP, LIST_COL_GAP = 10, 50, 5, 12
# 1.28: a list of more than 60 choices (Morph Target: the 100 programs) uses compact rows, so it
# needs fewer, wider columns and the names stay readable.
LIST_LONG, LIST_ROWS_MAX_LONG, LIST_ROW_H_LONG, LIST_GAP_LONG = 60, 15, 32, 3


def list_geom(n):
    """(rows per column, row height, row gap) for a list of n choices."""
    if n > LIST_LONG:
        return LIST_ROWS_MAX_LONG, LIST_ROW_H_LONG, LIST_GAP_LONG
    return LIST_ROWS_MAX, LIST_ROW_H, LIST_GAP
LIST_PAD, LIST_HEAD, LIST_MARGIN = 10, 46, 8
LIST_DIM = theme.LIST_DIM    # the dim layer over the page while a list is open
LIST_ROW_SIZES = set()   # (w, h) of the row images the panels use; build() renders them
LIST_CARD_SIZES = set()  # (w, h) of the card images


def list_local(param):
    return "Local/2/list%d" % param.index


def list_card_rect(n, col, row):
    """(x, y, w, h, ncol, nrow, cw) of the list card of n choices opened from cell (col, row)."""
    rows_max, row_h, gap = list_geom(n)
    ncol = max(1, -(-n // rows_max))
    nrow = -(-n // ncol)
    inner = art.COL_W - 2 * LIST_PAD
    if ncol > 1:
        inner = min(inner, (art.W - 2 * LIST_MARGIN - 2 * LIST_PAD - (ncol - 1) * LIST_COL_GAP) // ncol)
    w = ncol * inner + (ncol - 1) * LIST_COL_GAP + 2 * LIST_PAD
    h = LIST_HEAD + nrow * (row_h + gap) - gap + LIST_PAD
    cx = art.COL_X[col]
    if w <= art.COL_W:
        x = cx
    elif col == 0:
        x = cx
    elif col == 3:
        x = cx + art.COL_W - w
    else:
        x = cx + (art.COL_W - w) // 2
    x = max(LIST_MARGIN, min(x, art.W - LIST_MARGIN - w))
    y = max(LIST_MARGIN, min(art.PANEL_Y + row * art.CELL_H, art.H - LIST_MARGIN - h))
    return x, y, w, h, ncol, nrow, inner


def list_panel_def(choices, col, row):
    n = len(choices)
    x0, y0, w, h, ncol, nrow, cw = list_card_rect(n, col, row)
    _rows_max, row_h, gap = list_geom(n)
    LIST_ROW_SIZES.add((cw, row_h))
    LIST_CARD_SIZES.add((w, h))
    on, off = "listrow_%dx%d_on.png" % (cw, row_h), "listrow_%dx%d_off.png" % (cw, row_h)
    children = [entry("card", "Image", image_data("listcard_%dx%d.png" % (w, h)), bounds(x0, y0, w, h), "No", "Show", "Always"),
                entry("title", "Label", label("Name", INK, 22.0, "left verticallyCentred", style="SemiBold"),
                      bounds(x0 + 18, y0 + 6, w - 36, 36), "No", "Show", "Always")]
    size = 20.0 if ncol <= 3 else (17.0 if ncol <= 4 else 15.0)
    if n > LIST_LONG:
        size = 14.0
    for k, choice in enumerate(choices):
        c, r = divmod(k, nrow)
        x, y = x0 + LIST_PAD + c * (cw + LIST_COL_GAP), y0 + LIST_HEAD + r * (row_h + gap)
        children.append(entry("choice %d" % k, "Label", label("Text", INK, size, "left verticallyCentred", choice),
                              bounds(x + 14, y, cw - 22, row_h), "No", "Show", "Always"))
        children.append(entry("row %d" % k, "Button", gen_ui.button_data(on, off, k, n),
                              bounds(x, y, cw, row_h), "No", "Show", "Always"))
    return component_definition([action("Mouse Down", "Toggle Switch", "Open", "")], children, LIST_DIM)


def def_spec(ctl):
    """(component name, spec) for a control. Controls differ by family,
    radios by parameter (their captions are children)."""
    d = ctl.definition
    menu = d.endswith("Menu")
    base = d[:-4] if menu else d
    if menu and ctl.param.name in LIST_BOXES:   # 1.79: a list box (a "knob" with a menu in ui.json, see LIST_BOXES)
        base = "sliderWithFocus"
    if base == "toggle" and ctl.param.name in STATUS:
        base = "toggleStatus"
    fam = family_of(ctl.param.name)
    spec = {"base": base, "menu": menu, "family": fam, "choices": None, "talk": bool(ctl.param.talk),
            "icon": art.ICONS.get(ctl.param.name) if base in ("toggle", "toggleStatus") else None}
    name = base
    if spec["icon"]:
        name += " " + spec["icon"]
    if base.startswith("radio"):
        spec["choices"] = CHOICE_CAPTIONS.get(ctl.param.name, list(ctl.param.choices))
        spec["status"] = ctl.param.name in STATUS
        name += " " + ctl.param.name
    # 1.72: a knob over program names (SET LIST favourites) shows them smaller, so they fit the cell
    spec["long"] = base.startswith("knob") and max(map(len, ctl.param.choices or [""])) > 16
    name += " " + fam + (" Menu" if menu else "") + (" long" if spec["long"] else "")
    spec["hint"] = HINTS.get(ctl.param.name)   # 1.76
    if spec["hint"]:
        name += " " + spec["hint"]
    return name, spec


# --------------------------------------------------------------------------------------------
# Tabs
# --------------------------------------------------------------------------------------------
def page_columns(page):
    """Rows used per column (0 = column empty)."""
    rows = [0, 0, 0, 0]
    for i, ctl in enumerate(page.controls):
        r, c = divmod(i, 4)
        if ctl.widget != "empty":
            rows[c] = max(rows[c], r + 1)
    return rows


def flow_pills(flow):
    """[(name, x, w)] of the signal-flow strip: the motion pill, then the chain."""
    n = len(flow["chain"])
    w = (FLOW_X1 - FLOW_X0 - FLOW_MOTION_GAP - (n - 1) * FLOW_GAP) // (n + 1)
    pills = [(flow["motion"], FLOW_X0, w)]
    x = FLOW_X0 + w + FLOW_MOTION_GAP
    for name in flow["chain"]:
        pills.append((name, x, w))
        x += w + FLOW_GAP
    return pills


def dim_condition(sw):
    """IndexedEnabling handle valid while the switch parameter sw is off (step 0)."""
    n = len(sw.choices) if sw.is_discrete else DIM_STEPS
    return "IndexedEnabling/0/%d/%s" % (n, sw.handle)


def tab_component(page, bg_file, captions, subtitle, defs_used, flow=None, lit=(), table=None, counter=None):
    children = [entry("background", "Image", image_data(bg_file), bounds(0, 0, art.W, art.H), "No", "Show", "Always")]
    lw = art.logo_width()
    if DUO:   # 1.77
        children += duo_mark(page.name, subtitle, table, defs_used)
    else:
        children.append(entry("subtitle", "Label", label("Text", MUTED, 17.0, "left bottom", subtitle, case="Upper Case"),
                          bounds(26 + lw + 16, LOGO_Y - 4, SUBTITLE_W_FLOW if flow else 520, 30), "No", "Show", "Always", remap=TEXT_REMAP))
    if flow:
        for name, x, w in flow_pills(flow):
            on = name in lit
            children.append(entry("flow %s" % name, "Label",
                                  label("Text", FLOW_LIT if on else FLOW_DIM, 13.0, "horizontallyCentred verticallyCentred", name,
                                        style="SemiBold" if on else "Regular", case="Upper Case"),
                                  bounds(x, FLOW_Y, w, FLOW_H), "No", "Show", "Always", remap=TEXT_REMAP))
    rows = page_columns(page)
    xy = XYPADS.get(page.name)
    if xy:
        rows[xy[0]] = 4
    pr = PADROWS.get(page.name)
    if pr:
        rows[pr[0]] = 4
    snd = SOUNDS_PAGE if SOUNDS_PAGE and SOUNDS_PAGE[0] == page.name else None
    if snd:   # 1.73
        rows = [4, 4, 4, 4]
    exs = EXAMPLES if EXAMPLES and page.name in EXAMPLES["pages"] else None
    if exs:   # 1.76: row 4 is the examples strip, its own panel
        rows = [3, 3, 3, 3]
    panels = []
    dims = []
    by = DUO["show"] if DUO and DUO["show"][0] == page.name else None   # 1.77
    if by:
        bsw = table.by_name[by[1]]
        for (c, r, n), title, lines in DUO["help"]:
            rows[c] = max(rows[c], r + n)
            name = "help " + title
            defs_used.setdefault(name, {"base": "sounds", "fn": lambda t=title, ls=lines, h=n * art.CELL_H: help_def(t, ls, h)})
            children.append(entry(name, name, obj(("version", 1), ("handleName", "Data")), bounds(art.COL_X[c], art.PANEL_Y + r * art.CELL_H, art.COL_W, n * art.CELL_H),
                                  "No", "Hide", "Always", remap=[("Data", bsw.handle)], invalidating=[is_step(0, bsw)]))
    for c, cap in enumerate(captions):
        if by and c in DUO["caps"]:   # 1.77.1
            if art.cap_width(DUO["caps"][c]) != art.cap_width(cap):
                raise SystemExit("skin_build: %r and %r share a plate and must be equally long" % (cap, DUO["caps"][c]))
            for k in range(len(bsw.choices)):
                words = DUO["caps"][c] if k else cap
                name = "caption " + words
                defs_used.setdefault(name, {"base": "sounds", "fn": lambda t=words: component_definition(
                    [], [entry("words", "Label", label("Text", VIOLET_HI, 15.0, "horizontallyCentred verticallyCentred", t, style="SemiBold", case="Upper Case"),
                               bounds(0, 0, art.cap_width(t), 22), "No", "Show", "Always")], "00000000")})
                children.append(entry("caption %d (%d)" % (c, k), name, obj(("version", 1), ("handleName", "Data")), bounds(art.COL_X[c] + 18, COLCAP_Y, art.cap_width(words), 22),
                                      "No", "Hide", "Always", remap=[("Data", bsw.handle)], invalidating=[is_step(k, bsw)]))
            continue
        if cap and rows[c]:
            children.append(entry("caption %d" % c, "Label", label("Text", VIOLET_HI, 15.0, "horizontallyCentred verticallyCentred", cap,
                                                                   style="SemiBold", case="Upper Case"),
                                  bounds(art.COL_X[c] + 18, COLCAP_Y, art.cap_width(cap), 22), "No", "Show", "Always", remap=TEXT_REMAP))
    for i, ctl in enumerate(page.controls):
        r, c = divmod(i, 4)
        x, y = art.COL_X[c], art.PANEL_Y + r * art.CELL_H
        invalidating = None
        if ctl.visible:
            vp, idx = ctl.visible
            invalidating = ["IndexedEnabling/%d/%d/%s" % (idx, len(vp.choices), vp.handle)]
        if ctl.widget == "empty":
            continue
        if snd:   # 1.73: only Seamless is an ordinary cell, in the footer
            if ctl.param.name != "Seamless":
                continue
            x, y = art.COL_X[2], art.PANEL_Y + 3 * art.CELL_H
        if exs and r == 3:   # 1.76
            continue
        if xy and c == xy[0] and r >= 2:   # 1.79: a cell under the XY pad (PERFORM: XY X / XY Y) is the pad's Q-Link only
            continue
        if ctl.widget == "text":
            children.append(entry("text %d" % i, "Label", label("Text", INK, 26.0, "horizontallyCentred verticallyCentred", ctl.text),
                                  bounds(x, y, art.COL_W, art.CELL_H), "No", "Show", "Always", remap=TEXT_REMAP, invalidating=invalidating))
            continue
        if DUO and ctl.param.name in DUO["big"] or DUO and ctl.param.name == "EDIT":   # 1.77
            name = "big " + ctl.param.name
            defs_used.setdefault(name, {"base": "sounds", "fn": lambda n=ctl.param.name: edit_def("EDIT · ALL PAGES") if n == "EDIT" else big_def(DUO["big"][n], family_of(n))})
            children.append(entry(ctl.param.name, name, obj(("version", 1), ("handleName", "Data")), bounds(x, y, art.COL_W, art.CELL_H),
                                  "Yes", "Hide", "Always", remap=[("Data", ctl.param.handle)]))
            continue
        steps = by[2].get(ctl.param.name) if by and ctl.param is not None else None
        if pr and c == pr[0] and ctl.param is not None and ctl.param.name == pr[1]:   # 1.60 pad rows (rows 3-4)
            if r != 2:
                raise SystemExit("skin_build: %s on %s must sit in row 3 (pad rows)" % (pr[1], page.name))
            pnames = tuple(pr[3]) if len(pr) > 3 else None   # 1.63: named pads
            nch = len(pnames) + 1 if pnames else (len(ctl.param.choices) if ctl.param.is_discrete else 9)
            fam = family_of(ctl.param.name)
            for half in (0, 1):
                dname = "pads %s %d %s" % (ctl.param.name, half, fam)
                if dname not in defs_used:
                    defs_used[dname] = {"base": "padRow", "half": half, "n": nch, "family": fam, "hint": pr[2],
                                        "names": pnames}
                for k in steps or [None]:
                    children.append(entry((ctl.param.name if half == 0 else ctl.param.name + " 5-8") + (" (%d)" % k if k else ""), dname, obj(("version", 1), ("handleName", "Data")),
                                          bounds(x, y + half * art.CELL_H, art.COL_W, art.CELL_H), "Yes" if half == 0 else "No", "Hide", "Always",
                                          remap=[("Data", ctl.param.handle)], invalidating=[is_step(k, bsw)] if k else None))
            continue
        name, spec = def_spec(ctl)
        if name not in defs_used:
            defs_used[name] = spec
        remap = [("Data", ctl.param.handle)]
        if spec["menu"]:
            remap.append(("Open", list_local(ctl.param)))
            pname = "list %s c%d r%d" % (ctl.param.name, c, r)
            if pname not in defs_used:
                defs_used[pname] = {"base": "listPanel", "choices": list(ctl.param.talk or ctl.param.choices), "col": c, "row": r}
            panels.append(entry(pname, pname, obj(("version", 1), ("handleName", "Data")), bounds(0, 0, art.W, art.H),
                                "No", "Hide", "Always", remap=[("Data", ctl.param.handle), ("Open", list_local(ctl.param))],
                                invalidating=["IndexedEnabling/1/2/" + list_local(ctl.param)]))
        if steps:   # 1.77
            crop = "dim_%s_%d%d.jpg" % (bg_file[3:-4], c, r)
            dname = "%s dim %s %d%d" % (name, page.name, c, r)
            defs_used[dname] = dict(spec, dim=True, bg=crop)
            dims.append((c, r, crop, False))
            off = dim_condition(table.by_name[DIM_OF[ctl.param.name]])
            for k in range(1, len(bsw.choices)):
                for d, when in ([(name, []), (dname, [off])] if k in steps else [(dname, [])]):
                    children.append(entry("%s (%d%s)" % (ctl.param.name, k, " off" if when else ""), d, obj(("version", 1), ("handleName", "Data")),
                                          bounds(x, y, art.COL_W, art.CELL_H), "Yes", "Hide", "Always", remap=remap, invalidating=[is_step(k, bsw)] + when))
            continue
        children.append(entry(ctl.param.name, name, obj(("version", 1), ("handleName", "Data")), bounds(x, y, art.COL_W, art.CELL_H),
                              "Yes", "Hide", "Always", remap=remap, invalidating=invalidating))
        sw_name = DIM_OF.get(ctl.param.name)
        if sw_name:   # 1.30 dim twin: same control, dimmed, over it while its module is off
            sw = table.by_name[sw_name]
            crop = "dim_%s_%d%d.jpg" % (bg_file[3:-4], c, r)
            dname = "%s dim %s %d%d" % (name, page.name, c, r)
            dspec = dict(spec, dim=True, bg=crop)
            defs_used[dname] = dspec
            dims.append((c, r, crop, False))
            children.append(entry(ctl.param.name + " (off)", dname, obj(("version", 1), ("handleName", "Data")),
                                  bounds(x, y, art.COL_W, art.CELL_H), "Yes", "Hide", "Always", remap=remap,
                                  invalidating=(invalidating or []) + [dim_condition(sw)]))
        if ctl.visible:   # 1.50.1 unused twins: an alternative not in use stays on screen, dimmed
            vp, idx = ctl.visible
            crop = "dim_%s_%d%d.jpg" % (bg_file[3:-4], c, r)
            dname = "%s dim %s %d%d" % (name, page.name, c, r)
            defs_used[dname] = dict(spec, dim=True, bg=crop)
            if (c, r, crop, False) not in dims:
                dims.append((c, r, crop, False))
            for k in range(len(vp.choices)):   # one twin per other step of the switch (IndexedEnabling is "step == k")
                if k == idx:
                    continue
                children.append(entry("%s (unused %d)" % (ctl.param.name, k), dname, obj(("version", 1), ("handleName", "Data")),
                                      bounds(x, y, art.COL_W, art.CELL_H), "Yes", "Hide", "Always", remap=remap,
                                      invalidating=["IndexedEnabling/%d/%d/%s" % (k, len(vp.choices), vp.handle)]))
        if ctl.param.name in CALLS:   # 1.47 call twin: this module switch, with a golden halo, while it is off
            crop = "call_%s_%d%d.jpg" % (bg_file[3:-4], c, r)
            cname = "%s call %s %d%d" % (name, page.name, c, r)
            defs_used[cname] = dict(spec, call=True, bg=crop)
            dims.append((c, r, crop, True))
            children.append(entry(ctl.param.name + " (on here)", cname, obj(("version", 1), ("handleName", "Data")),
                                  bounds(x, y, art.COL_W, art.CELL_H), "Yes", "Hide", "Always", remap=remap,
                                  invalidating=(invalidating or []) + [dim_condition(ctl.param)]))
    if snd:
        children += sounds_page(snd[1], table, defs_used)
    if exs:
        children += examples_strip(page.name, table, defs_used)
    if xy:   # 1.57: the XY pad (rows 3-4 of its column) and its hint line
        col, xn, yn = xy
        px, py = table.by_name[xn], table.by_name[yn]
        x, y, w, h = xy_rect(col)
        children.append(entry("xy hint", "Label", label("Text", MUTED, 15.0, "horizontallyCentred verticallyCentred",
                                                       "Touch: X across, Y up", case="Upper Case"),
                              bounds(x, y - XY_HINT_H - 4, w, XY_HINT_H), "No", "Show", "Always", remap=TEXT_REMAP))
        children.append(entry("xy pad", "XYPad", obj(("version", 1), ("xPositionHandle", px.handle), ("yPositionHandle", py.handle),
                                                     ("image", need("xy_puck.png", art.render_xy_puck))),
                              bounds(x, y, w, h), "No", "Hide", "Always"))
    if counter:   # 1.79: where this page is (its function key's sub-tab, then the page of all), right of the try line
        children.append(entry("page counter", "Label", label("Text", MUTED, 15.0, "right verticallyCentred", counter, style="SemiBold", case="Upper Case"),
                              bounds(art.COL_X[3] + art.COL_W - COUNTER_W, TRY_Y, COUNTER_W, TRY_H), "No", "Show", "Always", remap=TEXT_REMAP))
    tip = TRIES.get(page.name)
    if tip:   # 1.63: the "try this" line under the panels
        children.append(entry("try", "Label", label("Text", MUTED, 15.0, "horizontallyCentred verticallyCentred", tip),
                              bounds(art.COL_X[0], TRY_Y, art.COL_X[3] + art.COL_W - art.COL_X[0], TRY_H), "No", "Show", "Always",
                              remap=TEXT_REMAP))
    children += panels   # 1.22.1: last, so an open list panel is drawn over (and takes the touches of) the cells
    qb = [bounds(art.COL_X[c], art.PANEL_Y, art.COL_W, rows[c] * art.CELL_H) for c in range(4) if rows[c]]
    if snd:   # 1.73: the four Q-Links work the whole page
        qb = [bounds(art.COL_X[0], art.PANEL_Y, art.COL_X[3] + art.COL_W - art.COL_X[0], 4 * art.CELL_H)]
    return component_definition([], children, "ff05030b"), qb, rows, dims


def pad_row_def(half, n, fam, hint, names=None):
    """1.60: one half of an eight-pad row (pad_rows: PADROWS). Half 0 = the parameter's own cell: name,
    value and pads 1-4 (steps 1-4 of n); half 1 = the hint line and pads 5-8. The pad numbers are Labels
    drawn under the see-through buttons (earlier siblings, like the segment captions). 1.63: names = the
    pads' names (steps 1..n-1) instead of numbers; steps past n-1 have no pad."""
    w, xs = seg_positions(4)
    children = [focus_child()]
    if half == 0:
        children += [accent(fam, 6, 8),
                     entry("name", "Label", label("Name", INK, 21.0, "left verticallyCentred", style="SemiBold"),
                           bounds(18, 6, 112, 28), "No", "Show", "Always"),
                     entry("value", "Label", label("Value", STATUS_INK, 21.0, "right verticallyCentred", style="SemiBold"),
                           bounds(130, 6, 144, 28), "No", "Show", "Always")]
    else:
        children.append(entry("hint", "Label", label("Text", MUTED, 15.0, "horizontallyCentred verticallyCentred", hint, case="Upper Case"),
                              bounds(18, 10, 256, 26), "No", "Show", "Always"))
    on_img, off_img = seg_images(4, False)
    for k, x in enumerate(xs):
        step = 1 + 4 * half + k
        if step >= n:
            continue
        if names:
            cap = label("Text", INK, 24.0 if len(names[step - 1]) < 2 else 13.0, "horizontallyCentred verticallyCentred", names[step - 1],
                        style="SemiBold", case="Upper Case")
        else:
            cap = label("Text", INK, 24.0, "horizontallyCentred verticallyCentred", str(step), style="SemiBold")
        children.append(entry("caption %d" % step, "Label", cap, bounds(x + 2, SEGT_Y, w - 4, art.SEGT_H), "No", "Show", "Always"))
    for k, x in enumerate(xs):
        step = 1 + 4 * half + k
        if step >= n:
            continue
        children.append(entry("pad %d" % step, "Button", gen_ui.button_data(on_img, off_img, step, n),
                              bounds(x, SEGT_Y, w, art.SEGT_H), "No", "Show", "Always"))
    acts = control_actions("knob overlay", double_click=False) if half == 0 else []
    return component_definition(acts, children, "00000000")


def build_definition(name, spec):
    if spec["base"] == "sounds":   # 1.73
        return spec["fn"]()
    if spec["base"] == "listPanel":
        return list_panel_def(spec["choices"], spec["col"], spec["row"])
    if spec["base"] == "padRow":
        return pad_row_def(spec["half"], spec["n"], spec["family"], spec["hint"], spec.get("names"))
    base, fam = spec["base"], spec["family"]
    dim, bg, call = spec.get("dim", False), spec.get("bg", ""), spec.get("call", False)
    # 1.22.1: a list's Enter / data-wheel push opens the knob overlay (the MPC's MenuOverlay opens
    # empty); a touch opens its list panel (list_def, list_panel_def).
    overlay = "knob overlay" if spec["menu"] else ("knob overlay bipolar" if "Bi" in base else "knob overlay")
    if base.startswith("knobUni") or base.startswith("knobBi"):
        bip = base.startswith("knobBi")
        return knob_def(overlay, bip, fam, dim, bg, call, spec["long"], spec.get("hint"))
    if base in ("faderUni", "faderBi"):
        return fader_def(overlay, base == "faderBi", fam, dim, bg, call)
    if base in ("toggle", "toggleStatus"):
        return pad_def(overlay, fam, base == "toggleStatus", spec.get("icon"), dim, bg, call)
    if base.startswith("radio"):
        return radio_def(overlay, spec["choices"], spec["talk"], fam, spec.get("status", False), dim, bg, call)
    if base == "sliderWithFocus":
        return list_def(overlay, fam, dim, bg, call, spec.get("hint"))
    raise SystemExit("skin_build: no design for component %s" % name)


def program_names(project_dir):
    """Factory program names in the MPC's order. 1.60: from build/params.json ("programs", what the plugin
    lists since the 1.48 family order); before that (and without it) the prog("...") calls in
    src/NebulaSetup.h, in source order."""
    try:
        import json
        with open(os.path.join(project_dir, "build", "params.json"), "r", encoding="utf-8") as f:
            listed = json.load(f).get("programs")
        if listed:
            return list(listed)
    except (OSError, ValueError):
        pass
    path = os.path.join(project_dir, "src", "NebulaSetup.h")
    try:
        with open(path, "r", encoding="utf-8") as f:
            text = f.read()
    except OSError:
        return None
    return re.findall(r'^\s+prog\("([^"]+)"', text, re.M) or None


def talking_params(params):
    """1.21 talking values (NebulaText.h): p.talk = the plugin's value texts ("Latch: holds"), shown
    by the value field (replacementStrings); p.choices = the short names before the ':' ("Latch"),
    used by ui.json conditions and the segment captions. A 2-way choice that reads Off / On before
    the ':' ("On: frozen") is a switch (pad) like a plain Off / On (host_sim lists it as a choice
    because the texts are not a bare Off / On pair)."""
    for p in params:
        p.talk = None
        if p.is_discrete and any(":" in c for c in p.choices):
            p.talk = list(p.choices)
            p.choices = [short(c) for c in p.choices]
            if p.kind == "choice" and [c.lower() for c in p.choices] == ["off", "on"]:
                p.kind = "bool"
    return params


def build(project_dir, out_dir, groups, captions, subtitles, constellation=(), program_qlinks=None, seeds=None,
          flow=None, status=(), dims=None, tints=None, group_names=None, calls=(), fixed=False, blackhole=(), xypads=None,
          padrows=None, bools=(), program_lists=("Morph Target",), no_qlink=(), tries=None, sounds=None, examples=None, hints=None, duo=None,
          fixed_except=(), counter=False, lists=(), actions=None):
    """Writes TUI.json, Q-Links.json and the PNGs into out_dir (wiped first).

    groups: function keys -> page names (sub-tabs), in ui.json page order.
    captions: page -> 4 column captions ("" = none); subtitles: page -> text.
    program_qlinks: {knob number: parameter name} or None (keep the first 16 parameters).
    flow (1.29): {"motion": name, "chain": [stage, ...], "pages": {page: [lit stage, ...]}} or None.
    status (1.29): switch parameter names drawn as status pads (big value text).
    dims (1.30): {switch parameter: [control names]}: controls drawn dimmed while the switch is off.
    tints (1.30): one hex colour (or None) per function key: the nebula of its pages leans to it.
    group_names (1.30): one name per function key, shown before the page subtitle ("SOUND - Filter").
    calls (1.47): module switch parameter names drawn with a golden halo while they are off.
    fixed (1.47): stop if a parameter on more than one page is not in the same cell (Q-Link) everywhere.
    xypads (1.57): {page: (column, x parameter, y parameter)}: an XYPad in rows 3-4 of that column (XYPADS).
    padrows (1.60): {page: (column, parameter, hint)}: eight radio pads in rows 3-4 of that column (PADROWS).
    bools (1.60): switches whose value text becomes a state while they run (JOURNEY "1>2 3:10"): Off / On
        pads whatever the dump saw.
    program_lists (1.60): parameters whose choices are the factory programs (the MPC's order and names,
        params.json "programs"; 1.48-1.59 took the prog() calls' order, which 1.48 changed).
    fixed_except (1.79): {(page, parameter)}: copies a gathering page (PERFORM) shows in another cell than their own.
    counter (1.79): every page shows "KEY n/m  ·  n/32" right of its try line.
    lists (1.79): parameters drawn as list boxes (LIST_BOXES).
    actions (1.83): {button parameter: [text off, text on]}: shown instead of Off / On (ACTIONS).
    """
    global SOUNDS_PAGE, EXAMPLES, DUO
    DUO = duo   # 1.77
    EXAMPLES = examples   # 1.76
    HINTS.clear()
    HINTS.update(hints or {})
    SOUNDS_PAGE = (sounds, sound_lists(project_dir)) if sounds else None   # 1.73: the page that lists the sounds by type
    STATUS.clear()
    STATUS.update(status)
    CALLS.clear()
    CALLS.update(calls)
    DIM_OF.clear()
    ART.clear()
    XYPADS.clear()
    XYPADS.update(xypads or {})
    PADROWS.clear()
    PADROWS.update(padrows or {})
    NO_QLINK.clear()
    NO_QLINK.update(no_qlink)
    ACTIONS.clear()
    ACTIONS.update(actions or {})
    LIST_BOXES.clear()
    LIST_BOXES.update(lists)
    TRIES.clear()
    for pg, tip in (tries or {}).items():
        if len(tip) > TRY_MAX:
            raise SystemExit("skin_build: the try line of %s is longer than %d characters" % (pg, TRY_MAX))
        TRIES[pg] = tip
    for sw, ctls in (dims or {}).items():
        for cn in ctls:
            if cn in DIM_OF:
                raise SystemExit("skin_build: %s is dimmed by both %s and %s" % (cn, DIM_OF[cn], sw))
            DIM_OF[cn] = sw
    if flow:
        known = set(flow["chain"]) | {flow["motion"]}
        for pn, lit in flow["pages"].items():
            if set(lit) - known:
                raise SystemExit("skin_build: flow stages %s of page %s are not in the chain" % (sorted(set(lit) - known), pn))
    params = talking_params(gen_ui.load_params(os.path.join(project_dir, "build", "params.json")))
    # 1.28: Morph Target lists the factory programs (100). host_sim dump finds choices by probing
    # 64 / 128 normalised steps, so a list this long comes out as "float": take the names from the
    # program list in the source (same order as the parameter's choices).
    progs = program_names(project_dir)
    for p in params:
        if p.name in program_lists and not p.is_discrete and progs:
            p.kind = "choice"
            p.choices = list(progs)
        if sounds and p.name == "Sound":   # 1.73: its text is the sound playing, never a fixed list
            p.kind = "float"
            p.choices = []
        if DUO and p.name in ("EDIT", "DUO View"):   # 1.77: they stay at SOLO / Off in the dump (DUO is off)
            p.kind = "choice"
            p.choices = ["Off", "SOLO", "BED"][0 if p.name == "DUO View" else 1:]
        if p.name in bools:
            p.kind = "bool"
            p.choices = ["Off", "On"]
        # 1.51.2: Loop On reads "Loading" ("Load" before 1.52.1) while the 1.51.1 looper makes its take buffer (a few ms after
        # host_sim's dump turns it on), so the dump sees three texts and calls it "float". It is the
        # Off / On switch of the looper.
        if p.name == "Loop" and not p.is_discrete:
            p.kind = "bool"
            p.choices = ["Off", "On"]
    table =gen_ui.ParamTable(params)
    for sw in set(DIM_OF.values()):
        p = table.by_name.get(sw)
        if p is None:
            raise SystemExit("skin_build: dim switch %s is not a parameter" % sw)
    for sw in CALLS:   # 1.47: a call twin is shown at step 0, which must read "Off"
        p = table.by_name.get(sw)
        if p is None:
            raise SystemExit("skin_build: call switch %s is not a parameter" % sw)
        if sw in DIM_OF:
            raise SystemExit("skin_build: %s cannot be both a call switch and dimmed by %s" % (sw, DIM_OF[sw]))
        if p.is_discrete and short(p.choices[0]).lower() != "off":
            raise SystemExit("skin_build: call switch %s starts at %s, not Off" % (sw, p.choices[0]))
    # SDK 1.1's load_ui() returns one more value (Q-Link groups); Nebula lays its pages out itself.
    gen_ui.MAX_SWITCH_CHOICES = MAX_SEGMENTS
    pages, _style, _ki, _fr, _kit = gen_ui.load_ui(os.path.join(project_dir, "ui.json"), table)[:5]
    names = [p.name for p in pages]
    flat = [n for g in groups for n in g]
    if names != flat:
        raise SystemExit("skin_build: ui.json pages %s do not match groups %s" % (names, flat))
    if fixed:   # 1.47: one parameter, one Q-Link: the same column and row on every page
        where = {}
        for page in pages:
            for i, ctl in enumerate(page.controls):
                if ctl.param is not None and (page.name, ctl.param.name) not in fixed_except:
                    where.setdefault(ctl.param.name, {}).setdefault((i % 4, i // 4), []).append(page.name)
        moved = ["%s: %s" % (n, "; ".join("column %d row %d on %s" % (c + 1, r + 1, "/".join(pg)) for (c, r), pg in sorted(cells.items())))
                 for n, cells in where.items() if len(cells) > 1]
        if moved:
            raise SystemExit("skin_build: a parameter on several pages must sit on the same Q-Link everywhere:\n  " + "\n  ".join(moved))
    slot = {}
    for key, g in enumerate(groups):
        for sub, n in enumerate(g):
            slot[n] = (key, sub)

    if os.path.isdir(out_dir):
        shutil.rmtree(out_dir)
    os.makedirs(out_dir)
    cache = os.path.join(project_dir, "build", "skin_art")
    art.render_common(cache)

    defs_used = {}
    tabs = []
    for ti, page in enumerate(pages):
        caps = captions.get(page.name, ["", "", "", ""])
        bg = "bg_%s.jpg" % page.name.lower().replace(" ", "").replace("-", "_")
        lit = set(flow["pages"].get(page.name, ())) if flow else set()
        if flow and page.name not in flow["pages"]:
            raise SystemExit("skin_build: page %s has no flow stages (flow['pages'])" % page.name)
        key, sub = slot[page.name]
        subtitle = subtitles.get(page.name, page.name)
        if group_names:
            subtitle = "%s  \u00b7  %s" % (group_names[key], subtitle)
        ctext = None
        if counter:
            ctext = "%s %d/%d  \u00b7  %d/%d" % (group_names[key] if group_names else "KEY %d" % (key + 1), sub + 1, len(groups[key]), ti + 1, len(pages))
        comp, qb, rows, dims_here = tab_component(page, bg, caps, subtitle, defs_used, flow, lit, table, ctext)
        seed = (seeds or {}).get(page.name, 7 + 13 * ti)
        bg_caps = [caps[c] if rows[c] else "" for c in range(4)]
        tint = tints[key] if tints else None
        px = render_page_background(os.path.join(out_dir, bg), seed, bg_caps, rows, page.name in constellation, flow, lit, tint,
                                    page.name in blackhole, xy_rect(XYPADS[page.name][0]) if page.name in XYPADS else None,
                                    strip=bool(EXAMPLES and page.name in EXAMPLES["pages"]))
        for c, r, crop, call in dims_here:   # 1.30: the dim / call twins' opaque backgrounds, cut from this page
            x0, y0 = art.COL_X[c], art.PANEL_Y + r * art.CELL_H
            cell = px[y0:y0 + art.CELL_H, x0:x0 + art.COL_W]
            art.write_image(os.path.join(out_dir, crop), call_halo(cell) if call else cell)
        tabs.append(obj(("version", 1), ("tabName", page.name), ("fnKeyIndex", key), ("fnKeySubIndex", sub),
                        ("componentDefinition", comp), ("qlinkBoundsData", qb)))

    defs = [(n, build_definition(n, spec)) for n, spec in defs_used.items()]
    for name, fn in sorted(ART.items()):   # 1.30 variants used by this skin
        art.ensure(cache, name, fn)
    for w, h in sorted(LIST_ROW_SIZES):   # 1.22.1 list panel rows, one pair per row size
        for on in (True, False):
            p = os.path.join(cache, "listrow_%dx%d_%s.png" % (w, h, "on" if on else "off"))
            if not os.path.isfile(p):
                art.render_list_row(p, w, h, on)
    for w, h in sorted(LIST_CARD_SIZES):
        p = os.path.join(cache, "listcard_%dx%d.png" % (w, h))
        if not os.path.isfile(p):
            art.render_list_card(p, w, h)
    defs.append(("knob overlay", gen_ui.overlay_component("KnobOverlay", gen_ui.knob_overlay_data(False), OVERLAY_BG)))
    defs.append(("knob overlay bipolar", gen_ui.overlay_component("KnobOverlay", gen_ui.knob_overlay_data(True), OVERLAY_BG)))
    defs.append(("menu overlay", gen_ui.overlay_component("MenuOverlay", gen_ui.menu_overlay_data(), OVERLAY_BG)))

    referenced = {}
    for page in pages:
        for ctl in page.controls:
            if ctl.param is not None:
                referenced[ctl.param.index] = ctl.param
            if ctl.visible:
                referenced[ctl.visible[0].index] = ctl.visible[0]
    if DUO:
        p = table.by_name["DUO View"]
        referenced[p.index] = p
    # 1.83: a button that acts at every press has no Off / On: both steps read what to do (ACTIONS), as the plugin's own text.
    replacements = [obj(("key", p.handle), ("value", list(ACTIONS.get(p.name) or p.talk or p.choices))) for _, p in sorted(referenced.items()) if p.is_discrete]

    tui = obj(("pageData", obj(
        ("version", 1),
        ("componentDefinitions", obj(("version", 2), ("importFiles", []),
                                     ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in defs]))),
        ("replacementStrings", replacements),
        ("info", obj(("version", 1), ("type", "CompleteDescription"))),
        ("tabs", tabs))))

    qlinks = gen_ui.build_qlinks(pages, params)
    entries = gen_ui_find(qlinks, "Bank Direction")
    for e, n in zip(entries, names):
        key, sub = slot[n]
        set_key(e, "Tab", key + 1)
        set_key(e, "SubTab", sub + 1)
    if NO_QLINK:   # 1.63: tap-only parameters get no Q-Link
        drop = {p.index for p in params if p.name in NO_QLINK}
        for e in entries:
            for key_, qm in e:
                if key_ == "Q-Links":
                    for j, (kq, v) in enumerate(qm):
                        if v in drop:
                            qm[j] = (kq, -1)
    if program_qlinks:
        by_name = {p.name: p.index for p in params}
        set_key(qlinks, "Program Mode Q-Links", Obj(("Q-Link %d" % q, by_name[program_qlinks[q]]) for q in range(1, 17)))

    problems = skin_check.check(tui, art.W, art.H)
    if problems:
        raise SystemExit("skin_build: touch rule broken (a Label / Image over a touch area):\n  " + "\n  ".join(problems))
    for img in sorted(gen_ui.referenced_images(tui, set())):
        if not os.path.isfile(os.path.join(out_dir, img)):
            shutil.copy2(os.path.join(cache, img), os.path.join(out_dir, img))
    for fname, data in (("TUI.json", tui), ("Q-Links.json", qlinks)):
        with open(os.path.join(out_dir, fname), "w", encoding="utf-8", newline="\n") as f:
            text = gen_ui.dump_json(data)
            f.write((compact_json(text) if fname == "TUI.json" else text) + "\n")
    return names


_JSON_TOKEN = re.compile(r'"(?:[^"\\]|\\.)*"|[{}\[\],:]|[^\s"{}\[\],:]+')


def compact_json(text, lines_to=4):
    """1.82.1: JSON text without its spaces and indents (TUI.json: 16.6 -> 4.6 MB, the same tokens in the same order,
    so duplicate keys stay). A line break after the commas of the outer `lines_to` levels: one page or component a line,
    so a diff still says which one changed."""
    out, depth = [], 0
    for tok in _JSON_TOKEN.findall(text):
        if tok in "{[":
            depth += 1
        elif tok in "}]":
            depth -= 1
        out.append(tok)
        if tok == "," and depth <= lines_to:
            out.append("\n")
    return "".join(out)


def call_halo(cell):
    """1.47: a cell background (uint8 rows) with the call twin's golden halo: a soft glow along the inside
    of the cell's edge and a thin line on it. In the background image: never over a touch area."""
    import numpy as np
    h, w = cell.shape[:2]
    cv = art.Canvas(w, h)
    f = cell.astype(np.float32) / 255.0
    cv.px[..., :3] = f[..., :3]
    cv.px[..., 3] = 1.0
    rgb = art.hexrgb(CALL_RGB)
    sd = art.sd_rrect(cv, 4, 4, w - 8, h - 8, 14)
    ring = art.cov(np.abs(sd) - 0.8)
    inner = np.clip(-sd / 14.0, 0, 1)
    cv.add(rgb, np.clip(art.blur(ring, 4.0) * 0.9, 0, 0.45) * (sd < 6))
    cv.over(rgb, (1 - inner) ** 3 * (sd < 0) * 0.10)
    cv.over(rgb, ring * 0.75)
    return cv.rows()


def calm(cv, rows, blur):
    """1.83: the nebula stays behind the controls (theme.CALM): its highlights pressed down, frosted under the glass
    panels (no star behind a text), a dark strip behind the subtitle and the try line."""
    import numpy as np
    k = theme.CALM
    p = cv.px[..., :3]
    lum = (p * np.array([0.2126, 0.7152, 0.0722], np.float32)).sum(axis=2, keepdims=True)
    p[...] = np.clip(lum + (p - lum) * k["colour"], 0, None) * k["knee"] / (k["knee"] + lum)
    pad = int(blur * 3) + 1
    frost = np.stack([art.blur(np.pad(p[..., c], pad, mode="edge"), blur)[pad:-pad, pad:-pad] for c in range(3)], axis=2)
    glass = np.zeros(p.shape[:2], np.float32)
    for c, x in enumerate(art.COL_X):
        if rows[c]:
            glass = np.maximum(glass, art.cov(art.sd_rrect(cv, x, art.PANEL_Y, art.COL_W, rows[c] * art.CELL_H, 18)))
    p[...] = p * (1 - glass[..., None]) + frost * glass[..., None]
    black = np.zeros(3, np.float32)
    if TRIES:   # Nebula FX has no try line
        t = np.clip((cv.y - (TRY_Y - 46)) / 50, 0, 1)
        cv.over(black, t * t * (3 - 2 * t) * (1 - glass) * k["foot"])
    cv.over(black, np.clip((COLCAP_Y + 8 - cv.y) / 16, 0, 1) * (1 - glass) * k["head"])


def render_page_background(path, seed, caps, rows, constellation, flow=None, lit=(), tint=None, blackhole=False, xy=None, strip=False):
    cv = art.Canvas(art.W, art.H)
    art.paint_space(cv, seed, constellation, tint, blackhole)
    calm(cv, rows, theme.CALM["frost_art"] if blackhole else theme.CALM["frost"])
    draw_panels_rows(cv, caps, rows)
    if strip:   # 1.76: the examples' own panel
        import numpy as np
        sd = art.sd_rrect(cv, art.COL_X[0], art.PANEL_Y + 3 * art.CELL_H + 6, art.COL_X[3] + art.COL_W - art.COL_X[0], art.CELL_H - 6, 18)
        cv.over(art.hexrgb(theme.GLASS), art.cov(sd) * 0.7)
        cv.over(art.hexrgb(CALL_RGB), art.cov(np.abs(sd) - 0.6) * 0.4)
    if xy:   # 1.57: the XY pad's well
        art.draw_xy_well(cv, *xy)
    art.draw_logo(cv, 26, LOGO_Y)
    if flow:
        draw_flow(cv, flow, lit)
    px = cv.rows()
    art.write_image(path, px)
    return px


def draw_flow(cv, flow, lit):
    """1.29 signal-flow strip: pills (lit = violet glow), chevrons between the chain stages, and the
    motion line under the chain with a tick into every stage (bright when the motion pill is lit)."""
    import numpy as np
    pills = flow_pills(flow)
    motion_on = flow["motion"] in lit
    mx, mw = pills[0][1], pills[0][2]
    x_end = pills[-1][1] + pills[-1][2] // 2
    line_a = 0.85 if motion_on else 0.28
    line_rgb = art.hexrgb("cdb1ff" if motion_on else "8a72c8")
    # motion line: down from the motion pill, along under the chain, a tick up into each stage
    sd = art.sd_segment(cv, mx + mw / 2, FLOW_Y + FLOW_H, mx + mw / 2, FLOW_LINE_Y)
    sd = np.minimum(sd, art.sd_segment(cv, mx + mw / 2, FLOW_LINE_Y, x_end, FLOW_LINE_Y))
    for _name, x, w in pills[1:]:
        sd = np.minimum(sd, art.sd_segment(cv, x + w / 2, FLOW_Y + FLOW_H, x + w / 2, FLOW_LINE_Y))
    if motion_on:
        cv.add(line_rgb, np.clip(art.blur(art.cov(sd - 1.0), 3.0) * 0.8, 0, 0.6))
    cv.over(line_rgb, art.cov(sd - 0.7) * line_a)
    # chevrons between chain stages
    cy = FLOW_Y + FLOW_H / 2
    for (_a, xa, wa), (_b, xb, _wb) in zip(pills[1:-1], pills[2:]):
        gx = (xa + wa + xb) / 2
        d = np.minimum(art.sd_segment(cv, gx - 2.5, cy - 4.5, gx + 2.5, cy), art.sd_segment(cv, gx + 2.5, cy, gx - 2.5, cy + 4.5))
        cv.over(art.hexrgb(theme.LINE), art.cov(d - 0.8) * 0.6)
    # pills
    for name, x, w in pills:
        sd = art.sd_rrect(cv, x, FLOW_Y, w, FLOW_H, FLOW_H / 2)
        if name in lit:
            cv.add(art.hexrgb("9b5cff"), np.clip(art.blur(art.cov(sd), 5.0) * 0.9, 0, 0.7))
            cv.over(art.hexrgb("6c3fd6"), art.cov(sd) * 0.95)
            cv.over(art.hexrgb("e2ccff"), art.cov(np.abs(sd) - 0.6) * 0.85)
        else:
            cv.over(art.hexrgb(theme.CAPTION), art.cov(sd) * 0.85)
            cv.over(art.hexrgb(theme.LINE), art.cov(np.abs(sd) - 0.5) * 0.25)


def draw_panels_rows(cv, caps, rows):
    import numpy as np
    for c, x in enumerate(art.COL_X):
        if not rows[c]:
            continue
        h = rows[c] * art.CELL_H
        sd = art.sd_rrect(cv, x, art.PANEL_Y, art.COL_W, h, 18)
        cv.over(art.hexrgb(theme.GLASS), art.cov(sd) * theme.CALM["glass"])
        cv.over(art.hexrgb("ffffff"), art.cov(np.abs(sd + 1.5) - 0.5) * (cv.y < art.PANEL_Y + 20) * 0.06)
        cv.over(art.hexrgb(theme.LINE), art.cov(np.abs(sd) - 0.5) * 0.22)
        if caps[c]:
            pill = art.cov(art.sd_rrect(cv, x + 18, COLCAP_Y, art.cap_width(caps[c]), 22, 4))
            cv.over(art.hexrgb(theme.CAPTION), pill)
            cv.over(art.hexrgb(theme.LINE), art.cov(np.abs(art.sd_rrect(cv, x + 18, COLCAP_Y, art.cap_width(caps[c]), 22, 4)) - 0.5) * 0.22)


def gen_ui_find(node, key, acc=None):
    acc = [] if acc is None else acc
    if isinstance(node, Obj):
        if any(k == key for k, _ in node):
            acc.append(node)
        for _, v in node:
            gen_ui_find(v, key, acc)
    elif isinstance(node, list):
        for v in node:
            gen_ui_find(v, key, acc)
    return acc


def set_key(o, key, value):
    for i, (k, _) in enumerate(o):
        if k == key:
            o[i] = (k, value)
            return
    raise KeyError(key)
