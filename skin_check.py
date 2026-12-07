"""skin_check.py - touch-safety check of a generated Plugin Skin (TUI.json), Nebula 1.21 / FX 1.8.

Why: on the MPC a Label (or Image) drawn over a touchable element takes the touch and does not
pass it on. 1.11.1-1.20.1 drew the pad / segment texts on the Buttons, so every switch ignored
touch (fixed in 1.20.2). This check makes that mistake impossible to ship again.

Touch areas:
  * widgets: Button, Knob (film-strip knobs and faders), Slider and the other input widgets;
  * control cells: every instance of a component that has actions (Mouse Down -> Q-Link, ...)
    or accepts the hardware focus (touching it selects the Q-Link and gives it focus).
Drawn entries: Label and Image.

Rule: a drawn entry must not overlap a touch area unless it is a child (descendant) of that cell
and overlaps none of the cell's widgets. A cell's own name / value / accent children are fine
(the touch goes to the cell, which is what happens on the MPC); a Label over a Button never is,
and neither is a page-level Label over a cell. The page background (first child of a tab, the
whole page, drawn under everything) is the one exception.
1.30 exceptions (both follow from "the touch goes to the topmost entry"):
  * a Label drawn UNDER a Button of the same component (an earlier sibling: the segment names
    inside the see-through segment buttons, as in the 1.22.1 list panels);
  * a "dim twin": a second page-level cell with the same bounds and parameter as a control,
    shown over it only while its module is off (IndexedEnabling ... step 0). The two are the same
    control (same parameter and actions), so their texts may overlap each other.
1.77: two cells shown at different steps of the same parameter (IndexedEnabling) are never on screen together.
Also: every entry lies inside its parent (cell inside the page, child inside the cell).

Usage:  python plugins/Nebula/skin_check.py plugins/Nebula/skins/TUI.json plugins/Nebula/NebulaFX/skins/TUI.json
        (exit status 1 and a list of problems if any). skin_build.build() runs it on every build.
"""
import json
import sys

WIDGETS = {"Button", "Knob", "Slider", "XYPad", "Keyboard", "TextEditor", "ComboBox", "Menu"}
DRAWN = {"Label", "Image"}


def _get(o, key, default=None):
    """Value of key in a dict or in skin_build's ordered Obj (list of pairs)."""
    if isinstance(o, dict):
        return o.get(key, default)
    if isinstance(o, list):
        for p in o:
            if isinstance(p, tuple) and len(p) == 2 and p[0] == key:
                return p[1]
    return default


def _rect(entry):
    x, y, w, h = (int(float(v)) for v in _get(_get(entry, "bounds"), "bounds").split())
    return x, y, w, h


def _overlap(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def _inside(inner, outer):
    return inner[0] >= 0 and inner[1] >= 0 and inner[0] + inner[2] <= outer[2] and inner[1] + inner[3] <= outer[3]


def check(tui, page_w=1280, page_h=628):
    """Returns a list of problem strings (empty = touch-safe). tui: parsed TUI.json (dict) or skin_build's Obj."""
    page = _get(tui, "pageData")
    defs = {}
    for kv in _get(_get(page, "componentDefinitions"), "localComponentDefinitions") or []:
        defs[_get(kv, "key")] = _get(kv, "value")
    problems = []

    def is_cell(comp):
        if comp is None or _get(comp, "ignoreMousePresses"):
            return False
        return bool(_get(comp, "actions"))

    def check_panel(comp, path, r):
        """1.22.1 list panel (skin_build.list_panel_def): shown over the page while open, so the page's
        cells do not count. Inside it a Label may lie under a Button only as an EARLIER sibling (drawn
        below it: the touch reaches the topmost entry, the button); a Label after a Button it overlaps
        would take the touch, as in 1.11.1-1.20.1."""
        kids = _get(comp, "componentsData") or []
        for i, a in enumerate(kids):
            ta = _get(_get(a, "componentData"), "type")
            ra = _rect(a)
            if not _inside(ra, (0, 0, r[2], r[3])):
                problems.append("%s/%s: bounds outside the panel" % (path, _get(_get(a, "componentData"), "name")))
            if ta not in DRAWN:
                continue
            for b in kids[:i]:
                if _get(_get(b, "componentData"), "type") in WIDGETS and _overlap(ra, _rect(b)):
                    problems.append("%s/%s: drawn over the button %s (it must come before it)"
                                    % (path, _get(_get(a, "componentData"), "name"), _get(_get(b, "componentData"), "name")))

    def twin_key(e, r):
        remap = _get(_get(e, "handle remapping"), "map") or []
        data = [_get(m, "value") for m in remap if _get(m, "key") == "Data"]
        return (r, data[0] if data else None)

    def steps(e):
        """{handle: step} of an entry's IndexedEnabling conditions."""
        out = {}
        for h in _get(_get(e, "bounds"), "additionalInvalidatingHandles") or []:
            p = h.split("/", 3)
            if p[0] == "IndexedEnabling":
                out[p[3]] = p[1]
        return out

    def walk(children, ox, oy, pw, ph, path, ancestors, items, parent=0, twin=None):
        for i, e in enumerate(children or []):
            cd = _get(e, "componentData")
            typ, name = _get(cd, "type"), _get(cd, "name")
            r = _rect(e)
            here = "%s/%s" % (path, name)
            if not _inside(r, (0, 0, pw, ph)):
                problems.append("%s: bounds %s outside its parent (%d x %d)" % (here, " ".join(map(str, r)), pw, ph))
            ar = (ox + r[0], oy + r[1], r[2], r[3])
            focus = _get(_get(e, "bounds"), "acceptsHWFocus") == "Yes"
            if typ in defs and any("/Local/2/list" in h for h in _get(_get(e, "bounds"), "additionalInvalidatingHandles") or []):
                check_panel(defs[typ], here, r)   # 1.22.1 list panel: hidden until opened, checked on its own
                continue
            top = twin
            if typ in defs and not path.count("/"):   # a page-level cell: its twin key, its own id
                top = (twin_key(e, r), id(e), bool(_get(_get(e, "bounds"), "additionalInvalidatingHandles")), steps(e))
            base = {"rect": ar, "path": here, "anc": ancestors, "id": id(e), "parent": parent, "idx": i, "twin": top}
            if typ in defs:
                comp = defs[typ]
                cell = is_cell(comp) or focus
                items.append(dict(base, kind="cell" if cell else "group"))
                walk(_get(comp, "componentsData"), ar[0], ar[1], r[2], r[3], here,
                     ancestors + ([id(e)] if cell else []), items, id(e), top)
            elif typ in WIDGETS:
                items.append(dict(base, kind="widget"))
            elif typ in DRAWN:
                items.append(dict(base, kind="drawn", background=not path.count("/") and i == 0 and r == (0, 0, pw, ph)))

    for tab in _get(page, "tabs") or []:
        tname = _get(tab, "tabName")
        root = _get(tab, "componentDefinition")
        items = []
        walk(_get(root, "componentsData"), 0, 0, page_w, page_h, tname, [], items)
        touch = [t for t in items if t["kind"] in ("cell", "widget")]
        for d in items:
            if d["kind"] != "drawn" or d["background"]:
                continue
            for t in touch:
                if not _overlap(d["rect"], t["rect"]):
                    continue
                if t["kind"] == "cell" and t["id"] in d["anc"]:
                    continue          # the cell's own text / accent: the touch reaches the cell
                if t["kind"] == "widget" and t["parent"] == d["parent"] and d["idx"] < t["idx"]:
                    continue          # 1.30: drawn under the button (earlier sibling): the button is on top
                dt, tt = d["twin"], t["twin"]
                if dt and tt and dt[0] == tt[0] and dt[1] != tt[1] and (dt[2] or tt[2]):
                    continue          # 1.30: a control and its dim twin (same bounds and parameter)
                if dt and tt and any(tt[3].get(h, k) != k for h, k in dt[3].items()):
                    continue          # 1.77: never shown together
                problems.append("%s: %s overlaps touch area %s (%s)" % (tname, d["path"], t["path"], t["kind"]))
    return problems


def main(paths):
    bad = 0
    for p in paths:
        with open(p, "r", encoding="utf-8") as f:
            probs = check(json.load(f))
        for line in probs:
            print("FAIL  %s: %s" % (p, line))
        if probs:
            bad += 1
        else:
            print("PASS  %s: no Label / Image over a button, knob or control cell" % p)
    return 1 if bad else 0


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    sys.exit(main(sys.argv[1:]))
