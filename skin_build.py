"""skin_build.py - builds Nebula-style Plugin Skins ("Proposta A") from a ui.json.

Shared by plugins/Nebula/make_skins.py and plugins/NebulaFX/make_skins.py. ui.json stays the
source of which parameter sits where (reading order, 4 x 4, Q-Link columns); this module replaces
the generator's grid and kit graphics with the agreed design:

  * each page: a nebula background PNG (skin_art.render_background) with one glass panel per
    Q-Link column that has controls, column captions, the NEBULA logo and a subtitle;
  * columns 292 px wide at x = 26 / 338 / 650 / 962, rows 133 px high from y = 70;
  * knobs = planet film strips (one violet hue per column), faders = glowing track + cap,
    bool switches = big performance pads, 2-4 way choices = segment buttons, menus = a value box;
  * the Q-Link focus rectangle (qlinkBoundsData) = the column's glass panel.

All TUI objects keep the versions / key orders of tools/gen_ui.py (the documented format).
"""
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "tools"))
sys.path.insert(0, HERE)
import gen_ui  # noqa: E402
import skin_art as art  # noqa: E402
from gen_ui import Obj, obj, entry, component_definition, action, control_actions  # noqa: E402

INK = "fff4efff"
MUTED = "ffa99fc4"
VIOLET_HI = "ffd2b6ff"
ACCENT = "ffa46bff"
OVERLAY_BG = "ff0b0716"
FONT = "Titillium Web"


def label(label_type, colour, height, justification="left verticallyCentred", text=None, style="Regular", case="Original"):
    pairs = [("version", 1),
             ("textStyle", obj(("version", 1),
                               ("font", obj(("version", 1), ("name", FONT), ("style", style), ("height", float(height)))),
                               ("colour", colour), ("justification", justification), ("case", case))),
             ("type", label_type), ("handleName", "Invalid" if label_type == "Text" else "Data")]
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
               value_colour=INK, value_h=26.0):
    return [entry("name", "Label", label("Name", INK, 21.0, name_just, style="SemiBold"), bounds(*name_box), "No", "Show", "Always"),
            entry("value", "Label", label("Value", value_colour, value_h, value_just), bounds(*value_box), "No", "Show", "Always")]


# --------------------------------------------------------------------------------------------
# Component definitions (one cell = 292 x 133)
# --------------------------------------------------------------------------------------------
def knob_def(overlay, col, bipolar):
    strip = "planet_%s%d.png" % ("b" if bipolar else "u", col)
    k = art.KNOB
    knob = gen_ui.knob_filmstrip_data(strip, art.FRAMES)
    children = [focus_child(),
                entry("knob", "Knob", knob, bounds(10, (art.CELL_H - k) // 2, k, k), "No", "Show", "Always")]
    children += name_value((128, 30, 156, 32), (128, 64, 156, 38), value_h=28.0)
    return component_definition(control_actions(overlay), children, "00000000")


def fader_def(overlay, bipolar):
    strip = "fader_%s.png" % ("b" if bipolar else "u")
    children = [focus_child()]
    children += name_value((18, 18, 150, 32), (124, 18, 150, 32), value_just="right verticallyCentred",
                           value_colour=VIOLET_HI, value_h=24.0)
    children.append(entry("fader", "Knob", gen_ui.knob_filmstrip_data(strip, art.FRAMES, "Horizontal"),
                          bounds(18, 64, art.FADER_W, art.FADER_H), "No", "Show", "Always"))
    return component_definition(control_actions(overlay), children, "00000000")


def pad_def(overlay):
    """Bool switch as a performance pad: the Button is the pad, name / value labels sit on top."""
    y = (art.CELL_H - art.PAD_H) // 2
    children = [focus_child(),
                entry("pad", "Button", gen_ui.button_data("pad_on.png", "pad_off.png", 1, 1),
                      bounds(18, y, art.PAD_W, art.PAD_H), "No", "Show", "Always")]
    children += [entry("name", "Label", label("Name", "ffffffff", 24.0, "horizontallyCentred verticallyCentred", style="SemiBold",
                                              case="Upper Case"), bounds(18, y + 22, art.PAD_W, 34), "No", "Show", "Always"),
                 entry("value", "Label", label("Value", VIOLET_HI, 19.0, "horizontallyCentred verticallyCentred"),
                       bounds(18, y + 56, art.PAD_W, 28), "No", "Show", "Always")]
    return component_definition(control_actions(overlay, double_click=False), children, "00000000")


def seg_positions(n):
    w = art.seg_width(n)
    return w, [18 + i * (w + 4) for i in range(n)]


def radio_def(overlay, n):
    w, xs = seg_positions(n)
    children = [focus_child(),
                entry("name", "Label", label("Name", INK, 21.0, "horizontallyCentred verticallyCentred", style="SemiBold"),
                      bounds(18, 8, 256, 30), "No", "Show", "Always")]
    for i, x in enumerate(xs):
        children.append(entry("seg %d" % i, "Button", gen_ui.button_data("seg%d_on.png" % n, "seg%d_off.png" % n, i, n),
                              bounds(x, 50, w, art.SEG_H), "No", "Show", "Always"))
    return component_definition(control_actions(overlay, double_click=False), children, "00000000")


def list_def(overlay):
    children = [focus_child(),
                entry("name", "Label", label("Name", INK, 21.0, "left verticallyCentred", style="SemiBold"),
                      bounds(22, 10, 250, 30), "No", "Show", "Always"),
                entry("box", "Image", image_data("list_box.png"), bounds(18, 52, art.LIST_W, art.LIST_H), "No", "Show", "Always"),
                entry("value", "Label", label("Value", "ffffffff", 27.0, "left verticallyCentred", style="SemiBold"),
                      bounds(36, 52, 196, art.LIST_H), "No", "Show", "Always")]
    return component_definition(control_actions(overlay), children, "00000000")


def def_name(ctl, col):
    """Component name for a control: knobs differ by column (hue)."""
    d = ctl.definition
    menu = d.endswith("Menu")
    base = d[:-4] if menu else d
    if base in ("knobUni", "knobBi"):
        base = "%s%d" % (base, col)
    return base + ("Menu" if menu else ""), base, menu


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


def tab_component(page, bg_file, captions, subtitle, defs_used):
    children = [entry("background", "Image", image_data(bg_file), bounds(0, 0, art.W, art.H), "No", "Show", "Always")]
    lw = art.logo_width()
    children.append(entry("subtitle", "Label", label("Text", MUTED, 17.0, "left bottom", subtitle, case="Upper Case"),
                          bounds(26 + lw + 16, 18, 520, 30), "No", "Show", "Always"))
    rows = page_columns(page)
    for c, cap in enumerate(captions):
        if cap and rows[c]:
            children.append(entry("caption %d" % c, "Label", label("Text", VIOLET_HI, 15.0, "horizontallyCentred verticallyCentred", cap,
                                                                   style="SemiBold", case="Upper Case"),
                                  bounds(art.COL_X[c] + 18, art.PANEL_Y - 11, art.cap_width(cap), 22), "No", "Show", "Always"))
    for i, ctl in enumerate(page.controls):
        r, c = divmod(i, 4)
        x, y = art.COL_X[c], art.PANEL_Y + r * art.CELL_H
        invalidating = None
        if ctl.visible:
            vp, idx = ctl.visible
            invalidating = ["IndexedEnabling/%d/%d/%s" % (idx, len(vp.choices), vp.handle)]
        if ctl.widget == "empty":
            continue
        if ctl.widget == "text":
            children.append(entry("text %d" % i, "Label", label("Text", INK, 26.0, "horizontallyCentred verticallyCentred", ctl.text),
                                  bounds(x, y, art.COL_W, art.CELL_H), "No", "Show", "Always", invalidating=invalidating))
            continue
        name, base, menu = def_name(ctl, c)
        if name not in defs_used:
            defs_used.append(name)
        children.append(entry(ctl.param.name, name, obj(("version", 1), ("handleName", "Data")), bounds(x, y, art.COL_W, art.CELL_H),
                              "Yes", "Hide", "Always", remap=[("Data", ctl.param.handle)], invalidating=invalidating))
        if base.startswith("radio"):
            n = len(ctl.param.choices)
            w, xs = seg_positions(n)
            for ci, (choice, sx) in enumerate(zip(ctl.param.choices, xs)):
                children.append(entry("%s seg %d" % (ctl.param.name, ci), "Label",
                                      label("Text", "ffffffff", 19.0 if n < 4 else 17.0, "horizontallyCentred verticallyCentred", choice),
                                      bounds(x + sx, y + 50, w, art.SEG_H), "No", "Hide", "Always", invalidating=invalidating))
    qb = [bounds(art.COL_X[c], art.PANEL_Y, art.COL_W, rows[c] * art.CELL_H) for c in range(4) if rows[c]]
    return component_definition([], children, "ff05030b"), qb, rows


def build_definition(name):
    menu = name.endswith("Menu")
    base = name[:-4] if menu else name
    overlay = "menu overlay" if menu else ("knob overlay bipolar" if "Bi" in base else "knob overlay")
    if base.startswith("knobUni") or base.startswith("knobBi"):
        bip = base.startswith("knobBi")
        return knob_def(overlay, int(base[-1]), bip)
    if base in ("faderUni", "faderBi"):
        return fader_def(overlay, base == "faderBi")
    if base == "toggle":
        return pad_def(overlay)
    if base.startswith("radio"):
        return radio_def(overlay, int(base[5:]))
    if base == "sliderWithFocus":
        return list_def(overlay)
    raise SystemExit("skin_build: no design for component %s" % name)


def meter_entries(handles):
    """OUT meter box on the MAIN page: L / R bars (Meter widget, 'less tested') fed by read-only parameters."""
    x, y, w, h = art.METER_BOX
    out = [entry("meter label", "Label", label("Text", VIOLET_HI, 13.0, "left verticallyCentred", "OUT", style="SemiBold"),
                 bounds(x + 10, y + 1, 60, 14), "No", "Show", "Always")]
    for k, (ch, handle) in enumerate(zip("LR", handles)):
        by = y + 16 + k * 11
        out.append(entry("meter %s name" % ch, "Label", label("Text", MUTED, 11.0, "left verticallyCentred", ch, style="SemiBold"),
                         bounds(x + 10, by - 2, 12, 11), "No", "Show", "Always"))
        data = obj(("version", 3), ("direction", "Right"), ("invert", False), ("inactiveImage", "meter_off.png"),
                   ("peakImage", "meter_on.png"), ("rmsImage", "meter_on.png"), ("peakHandle", handle), ("rmsHandle", handle),
                   ("peakHoldHandle", "Hold/" + handle), ("peakHoldSize", 2), ("peakHoldColour", "ffffe6f6"))
        out.append(entry("meter %s" % ch, "Meter", data, bounds(x + 26, by, art.METER_W, art.METER_LED_H), "No", "Show", "Always"))
    return out


def build(project_dir, out_dir, groups, captions, subtitles, constellation=(), program_qlinks=None, seeds=None, meters=None):
    """Writes TUI.json, Q-Links.json and the PNGs into out_dir (wiped first).

    groups: function keys -> page names (sub-tabs), in ui.json page order.
    captions: page -> 4 column captions ("" = none); subtitles: page -> text.
    program_qlinks: {knob number: parameter name} or None (keep the first 16 parameters).
    """
    params = gen_ui.load_params(os.path.join(project_dir, "build", "params.json"))
    table = gen_ui.ParamTable(params)
    pages, _style, _ki, _fr, _kit = gen_ui.load_ui(os.path.join(project_dir, "ui.json"), table)
    names = [p.name for p in pages]
    flat = [n for g in groups for n in g]
    if names != flat:
        raise SystemExit("skin_build: ui.json pages %s do not match groups %s" % (names, flat))
    slot = {}
    for key, g in enumerate(groups):
        for sub, n in enumerate(g):
            slot[n] = (key, sub)

    if os.path.isdir(out_dir):
        shutil.rmtree(out_dir)
    os.makedirs(out_dir)
    cache = os.path.join(project_dir, "build", "skin_art")
    art.render_common(cache)

    defs_used = []
    tabs = []
    images = set()
    for ti, page in enumerate(pages):
        caps = captions.get(page.name, ["", "", "", ""])
        bg = "bg_%s.png" % page.name.lower().replace(" ", "").replace("-", "_")
        comp, qb, rows = tab_component(page, bg, caps, subtitles.get(page.name, page.name), defs_used)
        meter = (meters or {}).get(page.name)
        if meter:
            by_name = {p.name: p for p in params}
            children = dict(comp)["componentsData"]
            for e in reversed(meter_entries([by_name[n].handle for n in meter])):
                children.insert(1, e)
        seed = (seeds or {}).get(page.name, 7 + 13 * ti)
        bg_caps = [caps[c] if rows[c] else "" for c in range(4)]
        render_page_background(os.path.join(out_dir, bg), seed, bg_caps, rows, page.name in constellation, bool(meter))
        key, sub = slot[page.name]
        tabs.append(obj(("version", 1), ("tabName", page.name), ("fnKeyIndex", key), ("fnKeySubIndex", sub),
                        ("componentDefinition", comp), ("qlinkBoundsData", qb)))

    defs = [(n, build_definition(n)) for n in defs_used]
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
    replacements = [obj(("key", p.handle), ("value", list(p.choices))) for _, p in sorted(referenced.items()) if p.is_discrete]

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
    if program_qlinks:
        by_name = {p.name: p.index for p in params}
        set_key(qlinks, "Program Mode Q-Links", Obj(("Q-Link %d" % q, by_name[program_qlinks[q]]) for q in range(1, 17)))

    used = gen_ui.referenced_images(tui, set())
    for o in gen_ui_find(tui, "inactiveImage"):   # Meter images (not collected by gen_ui)
        used.update(v for k, v in o if k in ("inactiveImage", "peakImage", "rmsImage"))
    for img in sorted(used):
        if not os.path.isfile(os.path.join(out_dir, img)):
            shutil.copy2(os.path.join(cache, img), os.path.join(out_dir, img))
    for fname, data in (("TUI.json", tui), ("Q-Links.json", qlinks)):
        with open(os.path.join(out_dir, fname), "w", encoding="utf-8", newline="\n") as f:
            f.write(gen_ui.dump_json(data) + "\n")
    return names


def render_page_background(path, seed, caps, rows, constellation, meter=False):
    cv = art.Canvas(art.W, art.H)
    art.paint_space(cv, seed, constellation)
    if meter:
        art.draw_meter_box(cv)
    draw_panels_rows(cv, caps, rows)
    art.draw_logo(cv, 26, 22)
    art.write_png(path, cv.rows())


def draw_panels_rows(cv, caps, rows):
    import numpy as np
    for c, x in enumerate(art.COL_X):
        if not rows[c]:
            continue
        h = rows[c] * art.CELL_H
        sd = art.sd_rrect(cv, x, art.PANEL_Y, art.COL_W, h, 18)
        cv.over(art.hexrgb("140c28"), art.cov(sd) * 0.55)
        cv.over(art.hexrgb("ffffff"), art.cov(np.abs(sd + 1.5) - 0.5) * (cv.y < art.PANEL_Y + 20) * 0.06)
        cv.over(art.hexrgb("bea0ff"), art.cov(np.abs(sd) - 0.5) * 0.22)
        if caps[c]:
            pill = art.cov(art.sd_rrect(cv, x + 18, art.PANEL_Y - 11, art.cap_width(caps[c]), 22, 4))
            cv.over(art.hexrgb("120a24"), pill)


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
