"""ui_audit.py - checks a generated Nebula / Nebula FX skin against the built plugin (1.52.0 / FX 1.11.3).

    python plugins/Nebula/tests/ui_audit.py plugins/Nebula plugins/Nebula/build/native/nebula.dll
    python plugins/Nebula/tests/ui_audit.py plugins/Nebula/NebulaFX plugins/Nebula/NebulaFX/build/native/nebula-fx.dll

Loads the plugin (Windows DLL, VST2 ABI through ctypes) for its parameter names and value texts, then
reads <project>/skins/TUI.json and Q-Links.json. FAIL (exit status 1):
  * a control, label or enabling handle bound to a parameter the plugin does not have;
  * a skin image that is not in skins/;
  * a Label bound to no parameter (the MPC Live III does not draw it, see skin_build TEXT_REMAP);
  * broken characters in a text (mojibake such as "Â·", or U+FFFD);
  * Q-Links: a map for a page that does not exist, a page without a map, a Q-Link to a parameter
    that is not on its page, or a control on a page that no Q-Link reaches;
  * a parameter on no page (except the reserved Out L / Out R, the retired Drop Source and the 1.73 set list);
  * a value text that is only a bare number at 0 / 25 / 50 / 75 / 100 % (the MPC does not show
    the unit label), except the counts and semitones kept bare on purpose (BARE_OK).
INFO (no failure): value texts with a number and unit but no word, texts over 14 characters.
Desktop check only: it does not replace a look at the pages on the MPC. Original code by KD for Nebula.
"""
import ctypes
import json
import os
import re
import sys
from collections import defaultdict

# Bare on purpose: a word would turn these few-step integers into a menu in the skin generator
# (NebulaText.h), and the column caption says what they count ("VOICES · HOW MANY").
BARE_OK = {"Osc1 Semi", "Osc2 Semi", "Unison", "Voices"}
RESERVED = {"Out L", "Out R",     # 1.12: former output meter, kept for the parameter order
            "Set List", *("Fav %d" % k for k in range(1, 9)),   # Nebula 1.73: off the screen; old projects, Pad Notes
            "DUO Chords", "BED Sound", "Sound For",   # 1.77: kept for old projects
            "Drop Source"}     # Nebula 1.52: one drop model; kept (ignored) for old projects
SYSTEM_TYPES = {"KnobOverlay", "MenuOverlay"}
PARAM = re.compile(r"Parameter (\d+)$")
BAD_CHARS = re.compile("[ÂÃ�]")


def load_plugin(dll):
    cb_t = ctypes.CFUNCTYPE(ctypes.c_ssize_t, ctypes.c_void_p, ctypes.c_int32, ctypes.c_int32,
                            ctypes.c_ssize_t, ctypes.c_void_p, ctypes.c_float)

    class AEffect(ctypes.Structure):
        pass
    disp_t = ctypes.CFUNCTYPE(ctypes.c_ssize_t, ctypes.POINTER(AEffect), ctypes.c_int32, ctypes.c_int32,
                              ctypes.c_ssize_t, ctypes.c_void_p, ctypes.c_float)
    setp_t = ctypes.CFUNCTYPE(None, ctypes.POINTER(AEffect), ctypes.c_int32, ctypes.c_float)
    getp_t = ctypes.CFUNCTYPE(ctypes.c_float, ctypes.POINTER(AEffect), ctypes.c_int32)
    AEffect._fields_ = [("magic", ctypes.c_int32), ("dispatcher", disp_t), ("process", ctypes.c_void_p),
                        ("setParameter", setp_t), ("getParameter", getp_t), ("numPrograms", ctypes.c_int32),
                        ("numParams", ctypes.c_int32)]
    host = cb_t(lambda e, op, i, v, p, o: 2400 if op == 1 else 0)
    lib = ctypes.CDLL(os.path.abspath(dll))
    eff = ctypes.CFUNCTYPE(ctypes.POINTER(AEffect), cb_t)(("VSTPluginMain", lib))(host)
    e = eff.contents
    e.dispatcher(eff, 0, 0, 0, None, 0.0)           # effOpen
    e.dispatcher(eff, 10, 0, 0, None, 44100.0)      # effSetSampleRate
    e.dispatcher(eff, 11, 0, 128, None, 0.0)        # effSetBlockSize
    buf = ctypes.create_string_buffer(256)

    def text(op, i):
        buf.value = b""
        e.dispatcher(eff, op, i, 0, buf, 0.0)
        return buf.value.decode("utf-8", "replace").strip()

    n = e.numParams
    names = [text(8, i) for i in range(n)]                       # effGetParamName
    texts = []
    for i in range(n):
        d = e.getParameter(eff, i)
        row = []
        for v in (0.0, 0.25, 0.5, 0.75, 1.0):
            e.setParameter(eff, i, v)
            row.append(text(7, i))                                # effGetParamDisplay (what the MPC shows)
        e.setParameter(eff, i, d)
        texts.append(row)
    e.dispatcher(eff, 1, 0, 0, None, 0.0)           # effClose
    return names, texts, host


# 1.63: tap-only pad rows that have no Q-Link by design (a turn would act at every step): make_skins NO_QLINK.
TAP_ONLY = {"Init Layer", "KEEP", "Example In", "SET AS BED", "EDIT", "DUO View"}   # 1.76: KEEP, and Example In only shows; 1.77: SET AS BED, the EDIT mark on every page


def audit(project, dll):
    names, texts, _keep = load_plugin(dll)
    n = len(names)
    skins = os.path.join(project, "skins")
    tui = json.load(open(os.path.join(skins, "TUI.json"), encoding="utf-8"))["pageData"]
    ql = json.load(open(os.path.join(skins, "Q-Links.json"), encoding="utf-8"))
    defs = {c["key"]: c["value"] for c in tui["componentDefinitions"]["localComponentDefinitions"]}
    fails = defaultdict(list)
    for k in ("bound to a missing parameter", "enabling handle to a missing parameter", "overlay that does not exist",
              "label bound to no parameter (not drawn on the Live III)", "broken characters",
              "Q-Link map for a missing page", "page without a Q-Link map", "Q-Link to a parameter not on its page",
              "control no Q-Link reaches"):
        fails[k] = []
    images, placed = set(), defaultdict(set)

    def bad_text(where, t):
        if t and BAD_CHARS.search(t):
            fails["broken characters"].append((where, t))

    def walk(entries, where, inherited):
        for ent in entries:
            cd, data = ent["componentData"], ent["componentData"].get("data", {})
            remap = {m["key"]: m["value"] for m in ent["handle remapping"]["map"]}
            h = data.get("handleName")
            bound = remap.get(h, inherited.get(h)) if h else None
            for k in ("image", "filmStrip"):
                if data.get(k):
                    images.add(data[k])
            for hdl in ent["bounds"].get("additionalInvalidatingHandles", []):
                m = re.search(r"Parameter (\d+)$", hdl)
                if m and int(m.group(1)) >= n:
                    fails["enabling handle to a missing parameter"].append((where, hdl))
            m = PARAM.match(str(bound or ""))
            if m and int(m.group(1)) >= n:
                fails["bound to a missing parameter"].append((where, cd["name"], bound))
            if cd["type"] == "XYPad":   # 1.79: the pad is the control of its two parameters (PERFORM: XY X / XY Y)
                for k in ("xPositionHandle", "yPositionHandle"):
                    pm = PARAM.match(str(data.get(k, "")))
                    if pm:
                        placed[int(pm.group(1))].add(where.split("/")[0])
            if cd["type"] == "Label":
                if data.get("type") == "Text":
                    bad_text(where + "/" + cd["name"], data.get("text", ""))
                if not m:
                    fails["label bound to no parameter (not drawn on the Live III)"].append((where, cd["name"]))
            elif cd["type"] in defs:
                pm = PARAM.match(remap.get("Data", ""))
                if pm:
                    placed[int(pm.group(1))].add(where.split("/")[0])
                bad_text(where + "/" + cd["name"], cd["name"])
                dv = defs[cd["type"]]
                for st in ("focussed", "unfocussed"):
                    if dv["backgroundData"][st].get("image"):
                        images.add(dv["backgroundData"][st]["image"])
                for a in dv.get("actions", []):
                    if a["handler"] == "Show Overlay" and a["additionalData"] not in defs:
                        fails["overlay that does not exist"].append((where, a["additionalData"]))
                sub = dict(inherited)
                sub.update(remap)
                walk(dv["componentsData"], where + "/" + cd["name"], sub)

    tabs = tui["tabs"]
    for tab in tabs:
        walk(tab["componentDefinition"]["componentsData"], tab["tabName"], {})
    for k, dv in defs.items():
        if "overlay" in k:
            walk([c for c in dv["componentsData"] if c["componentData"]["type"] not in SYSTEM_TYPES],
                 "overlay " + k, {"Data": "Parameter 0"})
    for r in tui.get("replacementStrings", []):
        for v in r["value"]:
            bad_text("choice " + r["key"], v)
    for i, row in enumerate(texts):
        for t in row:
            bad_text("value " + names[i], t)

    fails["missing image"] = sorted(i for i in images if not os.path.exists(os.path.join(skins, i)))

    pages = {(t["fnKeyIndex"] + 1, t["fnKeySubIndex"] + 1): t["tabName"] for t in tabs}
    maps = ql["Screen Mode Q-Links"]["map"]
    for mp in maps:
        tn = pages.get((mp["Tab"], mp["SubTab"]))
        if tn is None:
            fails["Q-Link map for a missing page"].append((mp["Tab"], mp["SubTab"]))
            continue
        qs = {int(v) for v in mp["Q-Links"].values() if int(v) >= 0}
        on_page = {p for p, ts in placed.items() if tn in ts}
        for p in sorted(qs - on_page):
            fails["Q-Link to a parameter not on its page"].append((tn, p, names[p] if p < n else "?"))
        for p in sorted(on_page - qs):
            if names[p] in TAP_ONLY:   # 1.63: pads without a Q-Link on purpose (make_skins NO_QLINK)
                continue
            fails["control no Q-Link reaches"].append((tn, names[p]))
    for key, tn in pages.items():
        if not any((mp["Tab"], mp["SubTab"]) == key for mp in maps):
            fails["page without a Q-Link map"].append(tn)

    fails["parameter on no page"] = [names[i] for i in range(n) if i not in placed and names[i] not in RESERVED]
    num = re.compile(r"^[-+]?\d+(\.\d+)?$")
    fails["value text that is only a number"] = [
        (names[i], texts[i]) for i in range(1, n) if names[i] not in BARE_OK and all(num.match(t) for t in texts[i])]

    unit = re.compile(r"^[-+]?[\d.]+ ?(%|dB|Hz|kHz|ms|s|st|ct|x|oct)$")
    info = {
        "number and unit, no word": [names[i] for i in range(1, n) if all(unit.match(t) for t in texts[i])],
        "value texts over 14 characters": sorted({t for row in texts for t in row if len(t) > 14}),
    }

    label = os.path.basename(os.path.abspath(project))
    print("== %s: %d parameters, %d pages, %d images" % (label, n, len(tabs), len(images)))
    bad = 0
    for k, v in fails.items():
        print("%s  %s%s" % ("FAIL" if v else "PASS", k, ": %d" % len(v) if v else ""))
        for x in v[:30]:
            print("        ", x)
        bad += len(v)
    for k, v in info.items():
        print("INFO  %s: %d  %s" % (k, len(v), ", ".join(map(str, v[:40]))))
    return bad


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(1 if audit(sys.argv[1], sys.argv[2]) else 0)
