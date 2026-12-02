"""skin_preview.py - render Nebula's Plugin Skins pages to PNG previews (desktop check of the skin).

    python plugins/Nebula/skin_preview.py <out_dir> [PAGE ...] [--set "Param=index" ...] [--text "Param=Text" ...]
                                          [--tag NAME] [--skins DIR] [--params FILE]

Reads skins/TUI.json (the generated skin) and build/params.json (written by tools/build.py: names,
default values and their display texts) and draws every tab, or the named ones, as the MPC would show
it at the parameter defaults: background, captions, flow pills, knob film-strip frames, faders,
segment buttons (on / off image by the value), labels (Name / Value / Text), and the conditional
components (IndexedEnabling: dimmed twins while a module is off, visibleWhen controls, list panels
closed). Each page becomes <out_dir>/page_NN_NAME.html and, with Microsoft Edge or Chrome installed,
page_NN_NAME.png (headless screenshot, 1280 x 628). --set overrides a parameter by choice index (or
normalised value for continuous ones, written as 0.xx) to preview a module switched on; such values
show their choice name, continuous overrides keep the default's text. 1.48: --text shows a value text as
the plugin would print it in that state (e.g. "Macro 1=Bright 0 %" with a program's routes set by --set);
--tag NAME names the files page_NN_NAME_<tag> instead of listing every override.

Desktop approximation only (fonts: Titillium Web if installed; px = font height x 0.82 like the 1.30
previews). It never changes the skin. Original code by KD for Nebula.
"""
import glob
import html
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def argb(c):
    c = c.rjust(8, "0")
    a = int(c[0:2], 16) / 255.0
    return "rgba(%d,%d,%d,%.3f)" % (int(c[2:4], 16), int(c[4:6], 16), int(c[6:8], 16), a)


def browser():
    for p in [r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
              r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
              r"C:\Program Files\Google\Chrome\Application\chrome.exe",
              shutil.which("msedge") or "", shutil.which("google-chrome") or "", shutil.which("chromium") or ""]:
        if p and os.path.exists(p):
            return p
    return None


class Renderer:
    def __init__(self, skins, params, overrides, texts=None):
        self.skins = skins
        t = json.load(open(os.path.join(skins, "TUI.json"), encoding="utf-8"))
        self.tabs = t["pageData"]["tabs"]
        self.defs = {d["key"]: d["value"] for d in t["pageData"]["componentDefinitions"]["localComponentDefinitions"]}
        p = json.load(open(params, encoding="utf-8"))
        self.params = {"Parameter %d" % q["index"]: q for q in p["params"]}
        self.byname = {q["name"]: "Parameter %d" % q["index"] for q in p["params"]}
        self.values = {k: q["default"] for k, q in self.params.items()}
        self.forced = {}
        for name, v in overrides.items():
            h = self.byname[name]
            q = self.params[h]
            if q["kind"] in ("choice", "bool") and "." not in v:
                n = max(2, len(q["choices"]) or 2)
                k = int(v)
                self.values[h] = k / (n - 1)
                self.forced[h] = (q["choices"][k] if q["choices"] else ("On" if k else "Off"))
            else:
                self.values[h] = float(v)
        for name, v in (texts or {}).items():
            self.forced[self.byname[name]] = v

    def norm(self, handle):
        return self.values.get(handle, 0.0) if handle.startswith("Parameter") else 0.0

    def index(self, handle, n):
        return int(round(self.norm(handle) * (n - 1))) if n > 1 else 0

    def visible(self, b, hmap):
        if b.get("whenVisible") == "WhenFocussed":
            return False
        for inv in b.get("additionalInvalidatingHandles", []):
            m = re.match(r"IndexedEnabling/(\d+)/(\d+)/(.+)$", inv)
            if m:
                k, n, h = int(m.group(1)), int(m.group(2)), m.group(3)
                h = hmap.get(h, h)
                if self.index(h, n) != k:
                    return False
        return True

    def label(self, out, x, y, w, h, d, hmap):
        st = d["textStyle"]
        if d.get("type") == "Name":
            q = self.params.get(hmap.get(d.get("handleName", "Data"), ""))
            text = q["name"] if q else ""
        elif d.get("type") == "Value":
            hd = hmap.get(d.get("handleName", "Data"), "")
            q = self.params.get(hd)
            text = self.forced.get(hd, q["display"] if q else "")
        else:
            text = d.get("text", "")
        if st.get("case") == "Upper Case":
            text = text.upper()
        j = st.get("justification", "")
        jc = "center" if "horizontallyCentred" in j or j.startswith("centred") else ("flex-end" if "right" in j else "flex-start")
        ai = "flex-end" if "bottom" in j else ("flex-start" if j.endswith("top") else "center")
        ta = {"center": "center", "flex-end": "right", "flex-start": "left"}[jc]
        f = st["font"]
        wt = {"SemiBold": 600, "Bold": 700}.get(f.get("style"), 400)
        out.append('<div class="l" style="left:%dpx;top:%dpx;width:%dpx;height:%dpx;justify-content:%s;align-items:%s;'
                   'font-size:%.1fpx;font-weight:%d;color:%s"><span style="width:100%%;text-align:%s">%s</span></div>'
                   % (x, y, w, h, jc, ai, f["height"] * 0.82, wt, argb(st["colour"]), ta, html.escape(text)))

    def comp(self, out, c, ox, oy, hmap):
        b = c["bounds"]
        if not self.visible(b, hmap):
            return
        x, y, w, h = [int(float(v)) for v in b["bounds"].split()]
        x += ox; y += oy
        cd = c["componentData"]
        ty, d = cd["type"], cd.get("data", {})
        # handles of this component: its remapping resolved through the parent's
        m = {e["key"]: hmap.get(e["value"], e["value"]) for e in c.get("handle remapping", {}).get("map", [])}
        if ty in self.defs:
            sub = dict(hmap); sub.update(m)
            # 1.47: a definition's background image (the dim / call twins' opaque cell crops, with the
            # golden halo of a call twin) is drawn under its children, as on the MPC.
            bg = self.defs[ty].get("backgroundData", {}).get("unfocussed", {}).get("image")
            if bg:
                out.append('<img src="%s" style="left:%dpx;top:%dpx;width:%dpx;height:%dpx">' % (bg, x, y, w, h))
            for ch in self.defs[ty]["componentsData"]:
                self.comp(out, ch, x, y, sub)
            return
        hm = dict(hmap); hm.update(m)
        if ty == "Image":
            if d.get("image"):
                out.append('<img src="%s" style="left:%dpx;top:%dpx;width:%dpx;height:%dpx">' % (d["image"], x, y, w, h))
        elif ty == "Label":
            self.label(out, x, y, w, h, d, hm)
        elif ty == "Knob":
            nf = int(d.get("numFrames", 1))
            fr = int(round(self.norm(hm.get(d.get("handleName", "Data"), "")) * (nf - 1)))
            if d.get("invert"):
                fr = nf - 1 - fr
            out.append('<div style="position:absolute;left:%dpx;top:%dpx;width:%dpx;height:%dpx;background:url(\'%s\') 0 -%dpx no-repeat"></div>'
                       % (x, y, w, h, d["filmStrip"], fr * h))
        elif ty == "XYPad":
            # 1.57: the puck at the position (assumed: centred on it, Y up; to be confirmed on the Live III)
            img = d.get("image")
            if img:
                px = self.norm(hm.get(d.get("xPositionHandle", ""), d.get("xPositionHandle", "")))
                py = self.norm(hm.get(d.get("yPositionHandle", ""), d.get("yPositionHandle", "")))
                out.append('<img src="%s" style="left:%dpx;top:%dpx;transform:translate(-50%%,-50%%)">'
                           % (img, x + int(px * w), y + int((1.0 - py) * h)))
        elif ty == "Button":
            n = int(d.get("numButtonsInGroup", 1))
            hd = hm.get(d.get("handleName", "Data"), "")
            on = (self.index(hd, n) == int(d.get("buttonId", 0))) if n > 1 else self.norm(hd) >= 0.5
            img = d.get("onImage") if on else d.get("offImage")
            if img:
                out.append('<img src="%s" style="left:%dpx;top:%dpx;width:%dpx;height:%dpx">' % (img, x, y, w, h))

    def page(self, tab):
        base = "file:///" + os.path.abspath(self.skins).replace("\\", "/") + "/"
        out = ['<!doctype html><html><head><meta charset="utf-8"><base href="%s"><style>body{margin:0;width:1280px;'
               'height:628px;overflow:hidden;background:#05030b;font-family:"Titillium Web","Segoe UI",sans-serif}'
               'img,.l{position:absolute}.l{display:flex;white-space:nowrap;overflow:hidden}</style></head><body>' % base]
        for c in tab["componentDefinition"]["componentsData"]:
            self.comp(out, c, 0, 0, {})
        out.append("</body></html>")
        return "\n".join(out)


def main(argv):
    if len(argv) < 2:
        print(__doc__); return 2
    out_dir = argv[1]
    pages, overrides, texts, tag = [], {}, {}, None
    skins = os.path.join(HERE, "skins")
    params = os.path.join(HERE, "build", "params.json")
    i = 2
    while i < len(argv):
        a = argv[i]
        if a == "--set":
            k, v = argv[i + 1].split("=", 1); overrides[k.strip()] = v.strip(); i += 2
        elif a == "--text":
            k, v = argv[i + 1].split("=", 1); texts[k.strip()] = v.strip(); i += 2
        elif a == "--tag":
            tag = argv[i + 1]; i += 2
        elif a == "--skins":
            skins = argv[i + 1]; i += 2
        elif a == "--params":
            params = argv[i + 1]; i += 2
        else:
            pages.append(a); i += 1
    os.makedirs(out_dir, exist_ok=True)
    r = Renderer(skins, params, overrides, texts)
    br = browser()
    suffix = "_" + "_".join(re.sub(r"\W+", "", k) + v for k, v in overrides.items()) if overrides else ""
    if tag:
        suffix = "_" + tag
    for n, tab in enumerate(r.tabs, 1):
        name = tab["tabName"]
        if pages and name not in pages:
            continue
        stem = "page_%02d_%s%s" % (n, re.sub(r"\W+", "_", name).strip("_"), suffix)
        hp = os.path.abspath(os.path.join(out_dir, stem + ".html"))
        open(hp, "w", encoding="utf-8").write(r.page(tab))
        if br:
            png = os.path.abspath(os.path.join(out_dir, stem + ".png"))
            subprocess.run([br, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files",
                            "--window-size=1280,628", "--screenshot=" + png, "file:///" + hp.replace("\\", "/")],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
        print("skin_preview: %s%s" % (stem, ".png" if br else ".html"))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
