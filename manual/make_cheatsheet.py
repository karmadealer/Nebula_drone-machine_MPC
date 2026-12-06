"""make_cheatsheet.py - printable A4 control cheat sheet (Italian) for Nebula and Nebula FX.

Reads, for each plugin:
  plugins/<P>/ui.json             pages and the position of every control (4 x 4 grid, reading order)
  plugins/<P>/make_skins.py       function keys / sub-tabs (GROUPS), column captions, page subtitles
  plugins/<P>/build/params.json   parameter list, choices, default value text (written by tools/build.py)
  plugins/<P>/src/*.cpp|*.h       ranges (min / max / unit) from the addParam(...) declarations
  plugins/<P>/plugin.json         version
and the descriptive texts in texts_it.json (next to this script). Writes Nebula-scheda.pdf.

    python plugins/Nebula/manual/make_cheatsheet.py [--out FILE] [--root REPO]

Needs reportlab (pip install reportlab). Prints a warning for every control or program that has
no text in texts_it.json, so after a UI change the script tells you what to write.
"""
import argparse
import ast
import glob
import json
import os
import re
import sys

from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.graphics.shapes import Drawing, Rect, String, Line, Polygon
from reportlab.platypus import (BaseDocTemplate, Frame, PageTemplate, Paragraph, Spacer, Table,
                                TableStyle, KeepTogether, PageBreak, NextPageTemplate, CondPageBreak,
                                FrameBreak)

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))

PAGE_W, PAGE_H = A4
MARGIN = 14 * mm
CONTENT_W = PAGE_W - 2 * MARGIN
FRAME_H = PAGE_H - MARGIN - 15 * mm

# Grey levels only: the sheet must read well printed in black and white.
INK = colors.black
GREY_D = colors.Color(0.30, 0.30, 0.30)
GREY_M = colors.Color(0.55, 0.55, 0.55)
GREY_L = colors.Color(0.85, 0.85, 0.85)
GREY_XL = colors.Color(0.94, 0.94, 0.94)

MOMENTARY_WORD = "pulsante"


# --------------------------------------------------------------------------------------- fonts
def register_fonts():
    """Register a Unicode TTF family (arrows, minus, ±, accented letters). Returns its base name."""
    candidates = [
        ("C:/Windows/Fonts/arial.ttf", "C:/Windows/Fonts/arialbd.ttf", "C:/Windows/Fonts/ariali.ttf",
         "C:/Windows/Fonts/arialbi.ttf"),
        ("/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
         "/System/Library/Fonts/Supplemental/Arial Italic.ttf",
         "/System/Library/Fonts/Supplemental/Arial Bold Italic.ttf"),
        ("/Library/Fonts/Arial.ttf", "/Library/Fonts/Arial Bold.ttf", "/Library/Fonts/Arial Italic.ttf",
         "/Library/Fonts/Arial Bold Italic.ttf"),
        ("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
         "/usr/share/fonts/truetype/dejavu/DejaVuSans-Oblique.ttf",
         "/usr/share/fonts/truetype/dejavu/DejaVuSans-BoldOblique.ttf"),
    ]
    import reportlab
    rl = os.path.join(os.path.dirname(reportlab.__file__), "fonts")
    candidates.append(tuple(os.path.join(rl, f) for f in ("Vera.ttf", "VeraBd.ttf", "VeraIt.ttf", "VeraBI.ttf")))
    for files in candidates:
        if all(os.path.isfile(f) for f in files):
            names = ("CS", "CS-Bold", "CS-Italic", "CS-BoldItalic")
            for n, f in zip(names, files):
                pdfmetrics.registerFont(TTFont(n, f))
            pdfmetrics.registerFontFamily("CS", normal="CS", bold="CS-Bold", italic="CS-Italic",
                                          boldItalic="CS-BoldItalic")
            return "CS"
    sys.exit("make_cheatsheet: no usable TTF font found")


FONT = None
GLYPHS = set()

# Fallbacks for characters a font may lack.
FALLBACK = {"→": "->", "←": "<-", "↔": "<->", "−": "-", "…": "...", "×": "x", "≈": "~", "²": "2",
            "●": "*", "○": "o", "◆": "*", "↳": ">", "·": "-", "≤": "<=", "≥": ">="}


def safe(text):
    """Replace characters the chosen font cannot draw."""
    if not GLYPHS:
        return text
    return "".join(ch if (ord(ch) < 128 or ord(ch) in GLYPHS) else FALLBACK.get(ch, "?") for ch in text)


def esc(text):
    return safe(text).replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def md(text):
    """Escape, then turn **bold** and *italic* into reportlab markup."""
    t = esc(text)
    t = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", t)
    t = re.sub(r"(?<![\w*])\*(?!\s)(.+?)(?<!\s)\*(?![\w*])", r"<i>\1</i>", t)
    return t


# --------------------------------------------------------------------------------------- styles
def styles():
    s = {}
    s["body"] = ParagraphStyle("body", fontName=FONT, fontSize=8.6, leading=11.2, textColor=INK)
    s["para"] = ParagraphStyle("para", parent=s["body"], spaceAfter=3)
    s["small"] = ParagraphStyle("small", parent=s["body"], fontSize=7.4, leading=9.2)
    s["tiny"] = ParagraphStyle("tiny", parent=s["body"], fontSize=6.4, leading=7.6, textColor=GREY_D)
    s["h1"] = ParagraphStyle("h1", parent=s["body"], fontName=FONT + "-Bold", fontSize=20, leading=24)
    s["h1sub"] = ParagraphStyle("h1sub", parent=s["body"], fontSize=10, leading=13, textColor=GREY_D)
    s["h2"] = ParagraphStyle("h2", parent=s["body"], fontName=FONT + "-Bold", fontSize=10.5, leading=13,
                             spaceBefore=5, spaceAfter=2)
    s["page"] = ParagraphStyle("page", parent=s["body"], fontName=FONT + "-Bold", fontSize=12.5, leading=15,
                               textColor=colors.white)
    s["pagekey"] = ParagraphStyle("pagekey", parent=s["body"], fontSize=8, leading=10, textColor=colors.white,
                                  alignment=2)
    s["purpose"] = ParagraphStyle("purpose", parent=s["body"], fontSize=9, leading=11.5, spaceBefore=3,
                                  spaceAfter=3)
    s["cell"] = ParagraphStyle("cell", parent=s["body"], fontSize=7.6, leading=9, alignment=TA_CENTER)
    s["cap"] = ParagraphStyle("cap", parent=s["body"], fontName=FONT + "-Bold", fontSize=6.6, leading=8,
                              alignment=TA_CENTER, textColor=GREY_D)
    s["th"] = ParagraphStyle("th", parent=s["body"], fontName=FONT + "-Bold", fontSize=7.2, leading=8.6)
    s["td"] = ParagraphStyle("td", parent=s["body"], fontSize=7.3, leading=8.6)
    s["tdname"] = ParagraphStyle("tdname", parent=s["td"], fontName=FONT + "-Bold")
    s["prog"] = ParagraphStyle("prog", parent=s["body"], fontSize=6.9, leading=8.1)
    return s


# --------------------------------------------------------------------------------------- data
def literal_assign(path, name):
    """Value of a top-level NAME = <literal> in a Python file (read with ast, never imported)."""
    with open(path, encoding="utf-8") as fh:
        tree = ast.parse(fh.read(), path)
    for node in tree.body:
        if isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == name for t in node.targets):
            return ast.literal_eval(node.value)
    return None


def int_constants(src_files):
    consts = {}
    for f in src_files:
        with open(f, encoding="utf-8", errors="replace") as fh:
            for m in re.finditer(r"constexpr\s+(?:int|unsigned|size_t)\s+(\w+)\s*=\s*(-?\d+)\s*;", fh.read()):
                consts.setdefault(m.group(1), int(m.group(2)))
    return consts


NUM = r"-?\d+(?:\.\d*)?f?"


def code_bools(src_files):
    """Names of the parameters declared with boolParam (on / off switches)."""
    names = set()
    pat = re.compile(r'boolParam\s*\(\s*"[^"]*"\s*,\s*"([^"]+)"')
    pat_tpl = re.compile(r'boolParam\s*\(\s*\([^)]*\)\.c_str\(\)\s*,\s*\("([^"]*)"\s*\+\s*n\s*\+\s*"([^"]*)"\)')
    for f in src_files:
        with open(f, encoding="utf-8", errors="replace") as fh:
            text = fh.read()
        names.update(pat.findall(text))
        for pre, post in pat_tpl.findall(text):
            names.update("%s%d%s" % (pre, i, post) for i in range(1, 17))
    return names


def code_ranges(src_files):
    """{name or regex: (kind, min, max, unit)} from addParam(xxxParam("id", "Name", min, max, def, "unit")...)."""
    consts = int_constants(src_files)

    def val(tok):
        tok = tok.strip()
        if re.fullmatch(NUM, tok):
            return float(tok.rstrip("f"))
        if tok in consts:
            return float(consts[tok])
        return None

    out = {}
    name_lit = r'"(?P<name>[^"]+)"'
    name_tpl = r'\("(?P<pre>[^"]*)"\s*\+\s*n\s*\+\s*"(?P<post>[^"]*)"\)\.c_str\(\)'
    id_any = r'(?:"[^"]*"|\([^)]*\)\.c_str\(\))'
    pat = re.compile(r'(?P<kind>floatParam|logParam|intParam)\s*\(\s*' + id_any + r'\s*,\s*(?:' + name_lit + '|'
                     + name_tpl + r')\s*,(?P<args>[^;]*?)\)\s*\)\s*;')
    for f in src_files:
        with open(f, encoding="utf-8", errors="replace") as fh:
            text = fh.read()
        for m in pat.finditer(text):
            args = [a.strip() for a in m.group("args").split(",")]
            if len(args) < 2:
                continue
            lo, hi = val(args[0]), val(args[1])
            if lo is None or hi is None:
                continue
            unit = ""
            for a in args[3:]:
                if a.startswith('"'):
                    unit = a.strip('"')
                    break
            kind = {"floatParam": "float", "logParam": "log", "intParam": "int"}[m.group("kind")]
            if m.group("name"):
                key = m.group("name")
            else:
                key = re.compile("^" + re.escape(m.group("pre")) + r"\d+" + re.escape(m.group("post")) + "$")
            out.setdefault(key, (kind, lo, hi, unit))
    return out


def find_range(ranges, name):
    if name in ranges:
        return ranges[name]
    for k, v in ranges.items():
        if not isinstance(k, str) and k.match(name):
            return v
    return None


def fmt_num(v, unit):
    """A number with its unit, the way a musician reads it (kHz, s, the minus sign)."""
    u = unit
    if unit == "Hz" and abs(v) >= 1000:
        v, u = v / 1000.0, "kHz"
    elif unit == "ms" and abs(v) >= 1000:
        v, u = v / 1000.0, "s"
    if abs(v - round(v)) < 1e-6:
        s = "%d" % round(v)
    elif abs(v) < 0.1:
        s = ("%.3f" % v).rstrip("0")
    else:
        s = ("%.2f" % v).rstrip("0").rstrip(".")
    s = s.replace(".", ",")
    if s.startswith("-"):
        s = "−" + s[1:]
    return s + ((" " + u) if u else "")


def auto_values(name, pinfo, ranges, momentary, bools=()):
    """Range / choices text from the code and params.json."""
    if name in momentary:
        return "pulsante: agisce a ogni pressione"
    kind = pinfo["kind"] if pinfo else None
    if kind == "bool" or name in bools:
        ch = pinfo["choices"] if pinfo else []
        return " / ".join(ch) if 2 <= len(ch) <= 6 else "Off / On"
    r = find_range(ranges, name)
    if kind == "choice" and pinfo["choices"] and not r:
        ch = pinfo["choices"]
        if len(ch) <= 6:
            return " / ".join(ch)
        return "%s, %s … %s (%d scelte)" % (ch[0], ch[1], ch[-1], len(ch))
    if r:
        _, lo, hi, unit = r
        a, b = fmt_num(lo, ""), fmt_num(hi, unit)
        if unit in ("Hz", "ms") and (abs(lo) >= 1000) != (abs(hi) >= 1000):
            a = fmt_num(lo, unit)
        if lo < 0 < hi:
            b = "+" + b
        return "%s … %s" % (a, b)
    return ""


def default_text(pinfo, name, momentary):
    if not pinfo or name in momentary:
        return ""
    d = pinfo.get("display", "")
    lab = pinfo.get("label", "") or ""
    if not d or d == "-":
        return ""
    if lab and re.fullmatch(r"[-+]?[\d.,]+", d):          # a bare number: add its unit
        d = d + " " + lab
    d = re.sub(r"(\d)\.(\d)", r"\1,\2", d)          # Italian decimal comma, like the ranges
    return d.replace("-", "−") if re.match(r"^-\d", d) else d


# --------------------------------------------------------------------------------------- texts
def lookup(table, name):
    """Exact name, else the name with its digits replaced by '#' (LFO1 Rate -> LFO# Rate)."""
    if name in table:
        return table[name]
    return table.get(re.sub(r"\d", "#", name))


def widget_word(ctrl, pinfo, momentary, bools=()):
    w = ctrl.get("widget", "slider")
    if ctrl["param"] in momentary:
        return MOMENTARY_WORD
    if ctrl.get("overlay") == "menu":
        return "menu"
    if w == "knob":
        return "manopola"
    if w == "fader":
        return "fader"
    if w == "switch":
        if ctrl["param"] in bools or (pinfo and pinfo["kind"] == "bool"):
            return "interruttore"
        return "selettore"
    return "cursore"


def cond_text(ctrl):
    vw = ctrl.get("visibleWhen")
    if not vw:
        return ""
    return "solo se %s = %s" % (vw["param"], vw["choice"])


def cond_short(ctrl):
    vw = ctrl.get("visibleWhen")
    return ("se %s" % vw["choice"]) if vw else ""


# --------------------------------------------------------------------------------------- drawing
def flow_drawing(rows, width, font):
    """Signal flow: one line of boxes per row, joined by arrows; a row continues into the next."""
    box_h, gap, row_gap, fs = 15, 9, 13, 6.8
    pad = 4
    label_w = 0
    for r in rows:
        if r.get("label"):
            label_w = max(label_w, pdfmetrics.stringWidth(safe(r["label"]), font + "-Bold", 7) + 6)
    lay = []
    for r in rows:
        f = fs
        while True:
            widths = [pdfmetrics.stringWidth(safe(b), font, f) + 2 * pad for b in r["boxes"]]
            total = sum(widths) + gap * (len(widths) - 1)
            if total <= width - label_w or f < 5:
                break
            f -= 0.2
        lay.append((r, widths, f))
    h = len(rows) * box_h + (len(rows) - 1) * row_gap + 2
    d = Drawing(width, h)
    for i, (r, widths, f) in enumerate(lay):
        y = h - (i + 1) * box_h - i * row_gap - 1
        if r.get("label"):
            d.add(String(0, y + box_h / 2 - 2.5, safe(r["label"]), fontName=font + "-Bold", fontSize=7,
                         fillColor=GREY_D))
        x = label_w
        for j, (b, w) in enumerate(zip(r["boxes"], widths)):
            strong = b in r.get("strong", [])
            d.add(Rect(x, y, w, box_h, rx=3, ry=3, strokeColor=INK, strokeWidth=0.8 if strong else 0.5,
                       fillColor=GREY_L if strong else colors.white))
            d.add(String(x + w / 2, y + box_h / 2 - f * 0.35, safe(b), fontName=font + ("-Bold" if strong else ""),
                         fontSize=f, textAnchor="middle", fillColor=INK))
            if j < len(widths) - 1:
                ax = x + w + 1.5
                d.add(Line(ax, y + box_h / 2, ax + gap - 4, y + box_h / 2, strokeColor=INK, strokeWidth=0.6))
                d.add(Polygon([ax + gap - 3, y + box_h / 2, ax + gap - 6.5, y + box_h / 2 + 2.2,
                               ax + gap - 6.5, y + box_h / 2 - 2.2], fillColor=INK, strokeColor=INK, strokeWidth=0.1))
            x += w + gap
        if i < len(lay) - 1 and lay[i + 1][0].get("continues", True):
            # elbow from the end of this row to the start of the next one
            x_end = x - gap
            nx = label_w + lay[i + 1][1][0] / 2
            ym = y - row_gap / 2
            d.add(Line(x_end - widths[-1] / 2, y, x_end - widths[-1] / 2, ym, strokeColor=GREY_M, strokeWidth=0.6))
            d.add(Line(x_end - widths[-1] / 2, ym, nx, ym, strokeColor=GREY_M, strokeWidth=0.6))
            d.add(Line(nx, ym, nx, y - row_gap + 2.5, strokeColor=GREY_M, strokeWidth=0.6))
            d.add(Polygon([nx, y - row_gap + 0.5, nx - 2.2, y - row_gap + 4, nx + 2.2, y - row_gap + 4],
                          fillColor=GREY_M, strokeColor=GREY_M, strokeWidth=0.1))
    return d


# --------------------------------------------------------------------------------------- builder
class Sheet:
    def __init__(self, root, texts):
        self.root = root
        self.texts = texts
        self.st = styles()
        self.warnings = []
        self.footer = ""

    def warn(self, msg):
        if msg not in self.warnings:
            self.warnings.append(msg)

    # ---- one plugin -------------------------------------------------------------------------
    def plugin_story(self, pt):
        st = self.st
        proj = os.path.join(self.root, pt["project"])
        ui = json.load(open(os.path.join(proj, "ui.json"), encoding="utf-8"))
        pj = json.load(open(os.path.join(proj, "plugin.json"), encoding="utf-8"))
        params_path = os.path.join(proj, "build", "params.json")
        if not os.path.isfile(params_path):
            sys.exit("make_cheatsheet: %s is missing; run  python tools/build.py %s  first"
                     % (params_path, pt["project"]))
        params = json.load(open(params_path, encoding="utf-8"))
        pinfo = {p["name"]: p for p in params["params"]}
        skins = os.path.join(proj, "make_skins.py")
        groups = literal_assign(skins, "GROUPS") or [[p["name"]] for p in ui["pages"]]
        captions = literal_assign(skins, "CAPTIONS") or {}
        subtitles = literal_assign(skins, "SUBTITLES") or {}
        srcs = sorted(glob.glob(os.path.join(proj, "src", "*.cpp")) + glob.glob(os.path.join(proj, "src", "*.h")))
        extra = pt.get("extra_sources", [])
        for e in extra:
            srcs += sorted(glob.glob(os.path.join(self.root, e)))
        ranges = code_ranges(srcs)
        self.bools = code_bools(srcs)
        momentary = set(pt.get("momentary", []))
        self.families = load_families(self.root, pt.get("families"))
        ctexts = pt.get("controls", {})
        ptexts = pt.get("pages", {})

        key_of = {}
        for k, g in enumerate(groups):
            for s, name in enumerate(g):
                key_of[name] = (k + 1, s + 1, len(g))

        pages_of = {}
        for pg in ui["pages"]:
            for c in pg["controls"]:
                if isinstance(c, dict):
                    pages_of.setdefault(c["param"], [])
                    if pg["name"] not in pages_of[c["param"]]:
                        pages_of[c["param"]].append(pg["name"])

        version = pj.get("version", "")
        self.footer = "%s %s  ·  scheda dei controlli" % (pj.get("name", pt["title"]), version)
        story = [NextPageTemplate("main_" + pt["key"])]
        story += self.intro(pt, pj, groups, subtitles)

        for pg in ui["pages"]:
            story.append(self.page_section(pt, pg, key_of, captions, subtitles, pinfo, ranges, momentary,
                                           ctexts, ptexts, pages_of))
        story += self.programs(pt, params["programs"])
        return story

    def intro(self, pt, pj, groups, subtitles):
        st = self.st
        it = pt["intro"]
        out = []
        out.append(Paragraph(esc("%s %s" % (pt["title"], pj.get("version", ""))), st["h1"]))
        out.append(Paragraph(md(pt["subtitle"]), st["h1sub"]))
        out.append(Spacer(1, 4))
        out.append(Table([[""]], colWidths=[CONTENT_W], rowHeights=[1.2],
                         style=[("LINEABOVE", (0, 0), (-1, -1), 1.2, INK)]))
        if it.get("primi5"):
            # 1.48: quick start first, as numbered steps in a light box.
            out.append(Paragraph("I primi 5 minuti (MPC Live III)", st["h2"]))
            rows = [[Paragraph("<b>%d</b>" % (k + 1), st["para"]), Paragraph(md(step), st["para"])]
                    for k, step in enumerate(it["primi5"])]
            t = Table(rows, colWidths=[7 * mm, CONTENT_W - 7 * mm])
            t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), GREY_XL), ("VALIGN", (0, 0), (-1, -1), "TOP"),
                                   ("BOX", (0, 0), (-1, -1), 0.6, GREY_M), ("TOPPADDING", (0, 0), (-1, -1), 2),
                                   ("BOTTOMPADDING", (0, 0), (-1, -1), 2)]))
            out.append(t)
        out.append(Paragraph("Che cos'è", st["h2"]))
        for para in it["cosa"]:
            out.append(Paragraph(md(para), st["para"]))
        out.append(Paragraph("Come gira il suono", st["h2"]))
        out.append(flow_drawing(it["flusso"], CONTENT_W, FONT))
        if it.get("flusso_note"):
            out.append(Spacer(1, 3))
            out.append(Paragraph(md(it["flusso_note"]), st["small"]))
        out.append(Paragraph("Come ci si muove tra le pagine", st["h2"]))
        for para in it["navigazione"]:
            out.append(Paragraph(md(para), st["para"]))
        rows = []
        for k, g in enumerate(groups):
            chain = "  →  ".join(g)
            rows.append([Paragraph("<b>Tasto %d</b>" % (k + 1), st["small"]), Paragraph(esc(chain), st["small"])])
        t = Table(rows, colWidths=[18 * mm, CONTENT_W - 18 * mm])
        t.setStyle(TableStyle([("GRID", (0, 0), (-1, -1), 0.4, GREY_M), ("BACKGROUND", (0, 0), (0, -1), GREY_XL),
                               ("VALIGN", (0, 0), (-1, -1), "MIDDLE"), ("TOPPADDING", (0, 0), (-1, -1), 1.5),
                               ("BOTTOMPADDING", (0, 0), (-1, -1), 1.5)]))
        out.append(Spacer(1, 3))
        out.append(t)
        out.append(Paragraph("Le Q-Link a blocchi di quattro", st["h2"]))
        for para in it["qlink"]:
            out.append(Paragraph(md(para), st["para"]))
        out.append(Spacer(1, 4))
        if it.get("schermo"):
            out.append(Paragraph("Come leggere lo schermo", st["h2"]))
            for para in it["schermo"]:
                out.append(Paragraph(md(para), st["para"]))
        if self.families.names:
            out.append(self.family_table())
        out.append(self.legend())
        return out

    def family_table(self):
        """The five family colours: bar in its colour (grey on a black-and-white print) + name + examples."""
        st = self.st
        row_n, row_c = [], []
        for fam in FAMILY_ORDER:
            if fam not in self.families.names:
                continue
            word, colour_word, examples = FAMILY_IT[fam]
            row_n.append(Paragraph("<b>%s</b> <font color='#555555'>(%s)</font>" % (esc(word), esc(colour_word)),
                                   st["tiny"]))
            row_c.append(Paragraph(esc(examples), st["tiny"]))
        n = len(row_n)
        t = Table([row_n, row_c], colWidths=[CONTENT_W / n] * n)
        style = [("BOX", (0, 0), (-1, -1), 0.5, GREY_M), ("VALIGN", (0, 0), (-1, -1), "TOP"),
                 ("TOPPADDING", (0, 0), (-1, -1), 1.2), ("BOTTOMPADDING", (0, 0), (-1, -1), 1.4),
                 ("LEFTPADDING", (0, 0), (-1, -1), 5)]
        i = 0
        for fam in FAMILY_ORDER:
            if fam in self.families.names:
                style.append(("LINEBEFORE", (i, 0), (i, -1), 3.2, self.families.colour(fam)))
                i += 1
        t.setStyle(TableStyle(style))
        return KeepTogether([Spacer(1, 3), t])

    def legend(self):
        st = self.st
        items = [("manopola / fader", "si gira; il valore è scritto sotto il nome"),
                 ("interruttore", "acceso / spento, resta com'è"),
                 ("selettore / menu", "sceglie tra valori fissi"),
                 ("pulsante", "agisce a ogni pressione: ignora se sembra acceso o spento"),
                 ("%s condiviso" % LINK_MARK, "solo in questa scheda: è lo stesso parametro su più pagine: cambiarlo qui lo cambia ovunque"),
                 ("solo se …", "il controllo compare solo con quell'impostazione")]
        cells = [[Paragraph("<b>%s</b>" % esc(a), st["tiny"]), Paragraph(esc(b), st["tiny"])] for a, b in items]
        half = (len(cells) + 1) // 2
        rows = []
        for i in range(half):
            r = cells[i] + (cells[i + half] if i + half < len(cells) else ["", ""])
            rows.append(r)
        w = CONTENT_W / 2
        t = Table(rows, colWidths=[24 * mm, w - 24 * mm, 24 * mm, w - 24 * mm])
        t.setStyle(TableStyle([("BOX", (0, 0), (-1, -1), 0.5, GREY_M), ("BACKGROUND", (0, 0), (-1, -1), GREY_XL),
                               ("VALIGN", (0, 0), (-1, -1), "TOP"), ("TOPPADDING", (0, 0), (-1, -1), 1.2),
                               ("BOTTOMPADDING", (0, 0), (-1, -1), 1.2)]))
        return KeepTogether([Paragraph("Legenda", st["h2"]), t])

    def page_section(self, pt, pg, key_of, captions, subtitles, pinfo, ranges, momentary, ctexts, ptexts,
                     pages_of):
        st = self.st
        name = pg["name"]
        ptx = ptexts.get(name)
        if not ptx:
            self.warn("%s: page %s has no text (pages.%s.scopo)" % (pt["key"], name, name))
            ptx = {"scopo": ""}
        k = key_of.get(name)
        if k:
            n_press = {1: "1ª pagina", 2: "premi di nuovo: 2ª pagina", 3: "premi 3 volte: 3ª pagina"}.get(
                k[1], "premi %d volte: %dª pagina" % (k[1], k[1]))
            keytxt = "Tasto funzione %d · %s" % (k[0], n_press if k[2] > 1 else "pagina unica")
        else:
            keytxt = ""
        title = name + ("  —  " + subtitles[name] if subtitles.get(name) else "")
        head = Table([[Paragraph(esc(title), st["page"]), Paragraph(esc(keytxt), st["pagekey"])]],
                     colWidths=[CONTENT_W * 0.62, CONTENT_W * 0.38])
        head.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), INK), ("VALIGN", (0, 0), (-1, -1), "MIDDLE"),
                                  ("TOPPADDING", (0, 0), (-1, -1), 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 4)]))
        parts = [CondPageBreak(105 * mm), head, Paragraph(md(ptx.get("scopo", "")), st["purpose"])]

        # 4 x 4 grid -------------------------------------------------------------------------
        ctrls = list(pg["controls"]) + ["empty"] * (16 - len(pg["controls"]))
        caps = captions.get(name, ["", "", "", ""])
        grid = [[Paragraph(esc(c), st["cap"]) for c in caps]]
        gstyle = [("GRID", (0, 1), (-1, -1), 0.5, GREY_M), ("VALIGN", (0, 0), (-1, -1), "MIDDLE"),
                  ("TOPPADDING", (0, 0), (-1, -1), 1.5), ("BOTTOMPADDING", (0, 0), (-1, -1), 2),
                  ("LEFTPADDING", (0, 0), (-1, -1), 2), ("RIGHTPADDING", (0, 0), (-1, -1), 2)]
        for col in range(4):
            if caps[col]:
                gstyle.append(("LINEBELOW", (col, 0), (col, 0), 1.0, INK))
        for r in range(4):
            row = []
            for c in range(4):
                ctrl = ctrls[r * 4 + c]
                qn = 13 - 4 * r + c
                if not isinstance(ctrl, dict):
                    row.append(Paragraph("<font size=5.5 color='#999999'>Q%d</font>" % qn, st["cell"]))
                    gstyle.append(("BACKGROUND", (c, r + 1), (c, r + 1), GREY_XL))
                    continue
                p = ctrl["param"]
                info = pinfo.get(p)
                word = widget_word(ctrl, info, momentary, self.bools)
                shared = len(pages_of.get(p, [])) > 1
                fam = self.families.family(p)
                lines = "<b>%s</b>%s" % (esc(p), " " + LINK_MARK if shared else "")
                lines += "<br/><font size=6 color='#444444'>%s%s</font>" % (
                    esc(word), (" · " + esc(cond_short(ctrl))) if ctrl.get("visibleWhen") else "")
                if fam:
                    gstyle.append(("LINEBEFORE", (c, r + 1), (c, r + 1), 3.2, self.families.colour(fam)))
                lines += " <font size=5.5 color='#888888'>Q%d</font>" % qn
                row.append(Paragraph(safe(lines), st["cell"]))
                if word == MOMENTARY_WORD:
                    gstyle.append(("BACKGROUND", (c, r + 1), (c, r + 1), GREY_L))
            grid.append(row)
        gw = CONTENT_W * 0.66
        gt = Table(grid, colWidths=[gw / 4] * 4, rowHeights=[None] + [9.6 * mm] * 4, hAlign="CENTER")
        gt.setStyle(TableStyle(gstyle))
        parts.append(gt)
        parts.append(Spacer(1, 3))

        # control table, one Q-Link column after the other ---------------------------------
        hdr = [Paragraph(h, st["th"]) for h in ("Controllo", "Cosa fa", "Valori (predefinito)", "Consiglio")]
        rows = [hdr]
        cw = [27 * mm, 66 * mm, 39 * mm, CONTENT_W - 132 * mm]
        tstyle = [("LINEBELOW", (0, 0), (-1, 0), 0.8, INK), ("VALIGN", (0, 0), (-1, -1), "TOP"),
                  ("TOPPADDING", (0, 0), (-1, -1), 1.2), ("BOTTOMPADDING", (0, 0), (-1, -1), 1.4),
                  ("LEFTPADDING", (0, 0), (-1, -1), 2.5), ("RIGHTPADDING", (0, 0), (-1, -1), 2.5)]
        order = [ctrls[r * 4 + c] for c in range(4) for r in range(4)]
        prev_col = None
        for idx, ctrl in enumerate(order):
            if not isinstance(ctrl, dict):
                continue
            col = idx // 4
            p = ctrl["param"]
            info = pinfo.get(p)
            if info is None:
                self.warn("%s: %s on page %s is not in params.json" % (pt["key"], p, name))
            tx = lookup(ctexts, p)
            if not tx:
                self.warn("%s: control %s has no text (controls)" % (pt["key"], p))
                tx = {}
            vals = tx.get("valori") or auto_values(p, info, ranges, momentary, self.bools)
            dflt = default_text(info, p, momentary)
            vtxt = esc(vals)
            if dflt and not tx.get("no_default"):
                vtxt += "<br/><font color='#555555'>(%s)</font>" % esc(dflt)
            what = md(tx.get("cosa", ""))
            others = [x for x in pages_of.get(p, []) if x != name]
            if others:
                what += "<br/><i>%s condiviso: stesso valore anche su %s</i>" % (LINK_MARK, esc(", ".join(others)))
            if ctrl.get("visibleWhen"):
                what += "<br/><font color='#555555'>Compare %s.</font>" % esc(cond_text(ctrl))
            capname = caps[col] if col < len(caps) else ""
            fam = self.families.family(p)
            name_cell = "%s<br/><font size=5.8 color='#666666'>%s</font>" % (
                esc(p), esc(widget_word(ctrl, info, momentary, self.bools)
                            + (" · " + FAMILY_IT[fam][0] if fam else "")))
            rows.append([Paragraph(safe(name_cell), st["tdname"]), Paragraph(safe(what), st["td"]),
                         Paragraph(safe(vtxt), st["td"]), Paragraph(md(tx.get("consiglio", "")), st["td"])])
            if fam:
                tstyle.append(("LINEBEFORE", (0, len(rows) - 1), (0, len(rows) - 1), 2.4, self.families.colour(fam)))
            if prev_col is not None and col != prev_col:
                tstyle.append(("LINEABOVE", (0, len(rows) - 1), (-1, len(rows) - 1), 0.6, GREY_M))
            elif prev_col is not None:
                tstyle.append(("LINEABOVE", (0, len(rows) - 1), (-1, len(rows) - 1), 0.25, GREY_L))
            prev_col = col
        tt = Table(rows, colWidths=cw, repeatRows=1)
        tt.setStyle(TableStyle(tstyle))
        if ptx.get("nota"):
            parts.append(Paragraph(md(ptx["nota"]), st["small"]))
            parts.append(Spacer(1, 3))
        if ptx.get("prova"):   # 1.63: the page's "try this" line (the skin shows it in English under the panels)
            parts.append(Paragraph(md("**Prova:** " + ptx["prova"]), st["small"]))
            parts.append(Spacer(1, 3))
        # A section that fits on one page is never split (CondPageBreak of its own height); a longer
        # one starts with at least its header, grid and a few rows, and the table continues on the next
        # page with its header row repeated.
        body = parts[1:] + [tt, Spacer(1, 8)]
        height = sum(f.wrap(CONTENT_W, FRAME_H)[1] for f in body) + 4 * mm
        parts[0] = CondPageBreak(height if height <= FRAME_H else 105 * mm)
        return _Seq(parts + [tt, Spacer(1, 8)])

    def programs(self, pt, prog_names):
        st = self.st
        ptexts = pt.get("programs", {})
        out = [NextPageTemplate("progs_" + pt["key"]), PageBreak()]
        head = Table([[Paragraph(esc("%s — i programmi (preset)" % pt["title"]), st["page"])]], colWidths=[CONTENT_W])
        head.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), INK), ("TOPPADDING", (0, 0), (-1, -1), 3),
                                  ("BOTTOMPADDING", (0, 0), (-1, -1), 4)]))
        out.append(_FullWidth(head))
        for para in pt.get("programs_intro", []):
            out.append(_FullWidth(Paragraph(md(para), st["small"])))
        out.append(_FullWidth(Spacer(1, 4)))
        col_w = (CONTENT_W - 6 * mm) / 2
        for i, n in enumerate(prog_names):
            tx = ptexts.get(n)
            if not tx:
                self.warn("%s: program %s has no text (programs)" % (pt["key"], n))
                tx = ""
            t = Table([[Paragraph("<b>%d</b>" % i, st["prog"]),
                        Paragraph("<b>%s</b><br/>%s" % (esc(n), md(tx)), st["prog"])]],
                      colWidths=[7 * mm, col_w - 7 * mm])
            t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (-1, -1), 1.5),
                                   ("RIGHTPADDING", (0, 0), (-1, -1), 1.5), ("TOPPADDING", (0, 0), (-1, -1), 0.8),
                                   ("BOTTOMPADDING", (0, 0), (-1, -1), 1.2),
                                   ("LINEBELOW", (0, 0), (-1, -1), 0.3, GREY_L)]))
            out.append(t)
        return out


LINK_MARK = "○○"     # a parameter on more than one page (this sheet only; the skin has no mark since 1.72)
FAMILY_ORDER = ["key", "space", "motion", "level", "tone"]
FAMILY_IT = {
    "key": ("tonalità", "oro", "Root, Scale, Tuning, accordi, ottave e semitoni, intervalli"),
    "space": ("spazio", "azzurro", "Space, Dream, riverbero, Freeze, delay, ensemble, larghezza stereo"),
    "motion": ("movimento", "verde menta", "evoluzione, Orbit, CAPTURE / RECALL, MUTATE, LFO, MOD, Drift, Wow, Morph"),
    "level": ("livello", "rosa", "Master, ogni Mix e Level, inviluppo, HOLD / RELEASE / Hold Mode"),
    "tone": ("timbro", "arancio", "filtro, Air, Tape Drive, forme d'onda, Colour, carattere di Grain / corde / texture"),
}


class Families:
    """FAMILIES / FAMILY_PATTERNS from skin_build.py and FAMILY_RGB from skin_theme.py (read, not imported)."""

    def __init__(self, names=None, patterns=None, rgb=None):
        self.names = names or {}
        self.patterns = patterns or []
        self.rgb = rgb or {}

    def family(self, name):
        for fam, names in self.names.items():
            if name in names:
                return fam
        for fam, prefixes in self.patterns:
            if name.startswith(tuple(prefixes)):
                return fam
        return None

    def colour(self, fam):
        h = self.rgb.get(fam, "999999")
        return colors.Color(int(h[0:2], 16) / 255.0, int(h[2:4], 16) / 255.0, int(h[4:6], 16) / 255.0)


def load_families(root, cfg):
    if not cfg:
        return Families()
    build = os.path.join(root, cfg.get("skin_build", "plugins/Nebula/skin_build.py"))
    art = os.path.join(root, cfg.get("skin_art", "plugins/Nebula/skin_theme.py"))
    if not os.path.isfile(build):
        return Families()
    return Families(literal_assign(build, "FAMILIES"), literal_assign(build, "FAMILY_PATTERNS"),
                    literal_assign(art, "FAMILY_RGB") if os.path.isfile(art) else None)


class _Seq(list):
    """Marker: a section too long to keep on one page (flattened into the story)."""


def _FullWidth(flowable):
    """Marks a flowable for the full-width head frame of the first program page."""
    flowable._fullwidth = True
    return flowable


# --------------------------------------------------------------------------------------- document
def build(root, texts_path, out_path):
    global FONT, GLYPHS
    FONT = register_fonts()
    face = pdfmetrics.getFont(FONT).face
    GLYPHS = set(face.charToGlyph.keys())
    with open(texts_path, encoding="utf-8") as fh:
        texts = json.load(fh)

    sheet = Sheet(root, texts)
    footers = {}

    def on_page(canvas, doc):
        canvas.saveState()
        canvas.setFont(FONT, 7)
        canvas.setFillColor(GREY_D)
        canvas.drawString(MARGIN, 8 * mm, safe(doc._cs_footer))
        canvas.drawRightString(PAGE_W - MARGIN, 8 * mm, "pagina %d" % doc.page)
        canvas.setStrokeColor(GREY_M)
        canvas.setLineWidth(0.4)
        canvas.line(MARGIN, 10.5 * mm, PAGE_W - MARGIN, 10.5 * mm)
        canvas.restoreState()

    class Doc(BaseDocTemplate):
        def handle_pageBegin(self):
            tmpl = self.pageTemplate.id if self.pageTemplate else ""
            self._cs_footer = footers.get(tmpl.split("_", 1)[-1], "")
            super().handle_pageBegin()

    doc = Doc(out_path, pagesize=A4, leftMargin=MARGIN, rightMargin=MARGIN, topMargin=MARGIN,
              bottomMargin=15 * mm, title="Nebula - scheda dei controlli", author="KD",
              subject="Nebula e Nebula FX: cosa fa ogni controllo")
    doc._cs_footer = ""
    full = Frame(MARGIN, 15 * mm, CONTENT_W, PAGE_H - MARGIN - 15 * mm, id="full", leftPadding=0, rightPadding=0,
                 topPadding=0, bottomPadding=0)
    col_w = (CONTENT_W - 6 * mm) / 2
    templates = []
    story = []
    for i, pt in enumerate(texts["plugins"]):
        templates.append(PageTemplate(id="main_" + pt["key"], frames=[full], onPage=on_page))
        # program pages: a header frame on top, then two columns
        hdr_h = 22 * mm
        top = PAGE_H - MARGIN
        f_head = Frame(MARGIN, top - hdr_h, CONTENT_W, hdr_h, id="phead", leftPadding=0, rightPadding=0,
                       topPadding=0, bottomPadding=0)
        f_l = Frame(MARGIN, 15 * mm, col_w, top - hdr_h - 15 * mm, id="pl", leftPadding=0, rightPadding=0,
                    topPadding=0, bottomPadding=0)
        f_r = Frame(MARGIN + col_w + 6 * mm, 15 * mm, col_w, top - hdr_h - 15 * mm, id="pr", leftPadding=0,
                    rightPadding=0, topPadding=0, bottomPadding=0)
        templates.append(PageTemplate(id="progs_" + pt["key"], frames=[f_head, f_l, f_r], onPage=on_page,
                                      autoNextPageTemplate="progs2_" + pt["key"]))
        f_l2 = Frame(MARGIN, 15 * mm, col_w, top - 15 * mm, id="pl2", leftPadding=0, rightPadding=0,
                     topPadding=0, bottomPadding=0)
        f_r2 = Frame(MARGIN + col_w + 6 * mm, 15 * mm, col_w, top - 15 * mm, id="pr2", leftPadding=0,
                     rightPadding=0, topPadding=0, bottomPadding=0)
        templates.append(PageTemplate(id="progs2_" + pt["key"], frames=[f_l2, f_r2], onPage=on_page))
        pstory = sheet.plugin_story(pt)
        footers[pt["key"]] = sheet.footer
        if i > 0:
            story.append(NextPageTemplate("main_" + pt["key"]))
            story.append(PageBreak())
        # flatten: headers of program pages go into the head frame, then FrameBreak to the columns
        in_progs = False
        for fl in pstory:
            if isinstance(fl, _Seq):
                story.extend(fl)
                continue
            if getattr(fl, "_fullwidth", False):
                in_progs = True
                story.append(fl)
                continue
            if in_progs and not getattr(fl, "_fullwidth", False):
                story.append(FrameBreak())
                in_progs = None
            story.append(fl)
    doc.addPageTemplates(templates)
    doc.build(story)
    return sheet.warnings


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--root", default=DEFAULT_ROOT, help="repository root (default: three levels up)")
    ap.add_argument("--texts", default=os.path.join(HERE, "texts_it.json"))
    ap.add_argument("--out", default=os.path.join(HERE, "Nebula-scheda.pdf"))
    a = ap.parse_args()
    warnings = build(a.root, a.texts, a.out)
    for w in warnings:
        print("WARN", w)
    print("make_cheatsheet: wrote %s (%d warnings)" % (a.out, len(warnings)))


if __name__ == "__main__":
    main()
