"""skin_art.py - Nebula's "Proposta A" artwork for the MPC skin, rendered with numpy.

Ports plugins/Nebula/design/index.html (the browser mock-up agreed with the user) to PNGs
in the exact pixel sizes the skin draws them (the MPC never scales film strips or buttons):

    bg_<page>.jpg              1280 x 628   nebula, four glass panels, NEBULA logo (per page seed)
    planet_<u|b><c>.png        108 x 108, FRAMES frames   planet knob (classic bezel + satellite),
                                                          c = column 0-3 (four violet hues), u/b = uni/bipolar
    fader_u.png / fader_b.png  256 x 44, FRAMES frames    glowing track + cap
    pad_on.png / pad_off.png   256 x 108                  performance pads (bool switches)
    seg<n>_on/off.png          (256 - 4(n-1)) / n x 64    segment buttons for 2/3/4-way choices
    list_box.png               256 x 62                   box behind a menu parameter's value
    fam_<family>.png           6 x 24                     family accent bar beside a control's name (1.21)
    link_<family>.png          22 x 22                    "shared control" mark: two linked rings (1.21)

Used by make_skins.py (Nebula) and plugins/Nebula/NebulaFX/make_skins.py. Standard library + numpy.

Weight (1.12.3): the film strips have 65 frames (an odd count, so frame 32 is the exact centre of the
bipolar strips) and are written near-lossless (every channel within 2/255, skin_codec.py); the opaque
page backgrounds are JPEG quality 90; the small images are lossless PNG. The look is unchanged; the
skin went from about 20 MB to under 8 MB (Nebula), and the strips decode to 36 % less RAM.
"""
import math
import os

import numpy as np

import skin_codec

W, H = 1280, 628
COL_X = [26, 338, 650, 962]
COL_W = 292
PANEL_Y, PANEL_H = 70, 532
CELL_H = 133
FRAMES = 65          # odd: frame (FRAMES - 1) / 2 is the exact centre of a bipolar strip
STRIP_NEAR = 2       # film strips: near-lossless, each channel within 2 / 255 (skin_codec.write_png)
BG_QUALITY = 90      # page backgrounds: JPEG quality
KNOB = 108
FADER_W, FADER_H = 256, 44
PAD_W, PAD_H = 256, 78   # 1.20.2: the name / value text sits above the pad, never on it (touch)
PAD_ON, PAD_OFF = "pad78_on.png", "pad78_off.png"  # new names: the art cache skips existing files
SEG_H = 64
LIST_W, LIST_H = 256, 62
HUES = [254, 262, 270, 278]

# 1.21 family accents (skin_build.FAMILIES says which parameter is in which family). Light tones
# that stay readable on the dark violet glass and differ from each other and from the violet UI.
FAMILY_RGB = {
    "key": "ffd36b",     # key & notes: gold
    "space": "6fd3ff",   # space & reverb, delay, width: sky blue
    "motion": "72eda9",  # motion & evolution, modulation: mint
    "level": "ff8fc4",   # levels, mixes & envelope: rose
    "tone": "ffa45c",    # filter & timbre, sound sources: orange
}
FAM_W, FAM_H = 6, 24
LINK = 22


def seg_width(n):
    return (256 - 4 * (n - 1)) // n


# --------------------------------------------------------------------------------------------
# Canvas: premultiplied float RGBA
# --------------------------------------------------------------------------------------------
class Canvas:
    def __init__(self, w, h, colour=None):
        self.w, self.h = w, h
        self.px = np.zeros((h, w, 4), np.float32)
        if colour is not None:
            r, g, b, a = colour
            self.px[...] = (r * a, g * a, b * a, a)
        ys, xs = np.mgrid[0:h, 0:w].astype(np.float32)
        self.x, self.y = xs + 0.5, ys + 0.5

    def over(self, rgb, alpha):
        """Paint colour rgb (h,w,3 or 3) with coverage*alpha (h,w) over the canvas."""
        a = np.clip(alpha, 0, 1)[..., None]
        rgb = np.asarray(rgb, np.float32)
        self.px[..., :3] = rgb * a + self.px[..., :3] * (1 - a)
        self.px[..., 3:] = a + self.px[..., 3:] * (1 - a)

    def add(self, rgb, alpha):
        """Additive light ('lighter')."""
        a = np.clip(alpha, 0, None)[..., None]
        self.px[..., :3] += np.asarray(rgb, np.float32) * a
        self.px[..., 3:] = np.clip(self.px[..., 3:] + a, 0, 1)
        self.px[..., :3] = np.minimum(self.px[..., :3], 1.0)

    def rows(self):
        p = self.px
        a = np.clip(p[..., 3:], 0, 1)
        rgb = np.where(a > 1e-6, p[..., :3] / np.maximum(a, 1e-6), 0)
        out = np.concatenate([np.clip(rgb, 0, 1), a], axis=2)
        return (out * 255 + 0.5).astype(np.uint8)


def write_png(path, rgba, near=0):
    """rgba: (h, w, 4) uint8. near > 0: near-lossless (see skin_codec)."""
    skin_codec.write_png(path, rgba, near)


def write_image(path, rgba):
    """.jpg / .jpeg -> JPEG (opaque images only, alpha dropped), anything else -> lossless PNG."""
    if path.lower().endswith((".jpg", ".jpeg")):
        skin_codec.write_jpeg(path, rgba[..., :3], BG_QUALITY)
    else:
        write_png(path, rgba)


def hexrgb(s):
    s = s.lstrip("#")
    return np.array([int(s[i:i + 2], 16) / 255.0 for i in (0, 2, 4)], np.float32)


def hsl(h, s, l):
    h = (h % 360) / 360.0
    s, l = s / 100.0, l / 100.0
    q = l * (1 + s) if l < 0.5 else l + s - l * s
    p = 2 * l - q

    def f(t):
        t %= 1.0
        if t < 1 / 6:
            return p + (q - p) * 6 * t
        if t < 1 / 2:
            return q
        if t < 2 / 3:
            return p + (q - p) * (2 / 3 - t) * 6
        return p

    return np.array([f(h + 1 / 3), f(h), f(h - 1 / 3)], np.float32)


def cov(sd, soft=1.0):
    """Coverage from a signed distance (negative inside), ~1 px anti-aliasing."""
    return np.clip(0.5 - sd / soft, 0, 1)


def sd_circle(cv, cx, cy, r):
    return np.hypot(cv.x - cx, cv.y - cy) - r


def sd_rrect(cv, x, y, w, h, r):
    cx, cy = x + w / 2, y + h / 2
    qx = np.abs(cv.x - cx) - (w / 2 - r)
    qy = np.abs(cv.y - cy) - (h / 2 - r)
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


def sd_segment(cv, x1, y1, x2, y2):
    dx, dy = x2 - x1, y2 - y1
    L2 = dx * dx + dy * dy or 1e-9
    t = np.clip(((cv.x - x1) * dx + (cv.y - y1) * dy) / L2, 0, 1)
    return np.hypot(cv.x - (x1 + t * dx), cv.y - (y1 + t * dy))


def ang_in(theta, a_from, a_to):
    """theta inside the clockwise (screen) arc a_from -> a_to, degrees, a_to > a_from."""
    d = (np.degrees(theta) - a_from) % 360.0
    return d <= (a_to - a_from)


def sd_arc(cv, cx, cy, r, a_from, a_to):
    """Distance to a circular arc (screen angles, degrees, clockwise from +x)."""
    th = np.arctan2(cv.y - cy, cv.x - cx)
    d_ring = np.abs(np.hypot(cv.x - cx, cv.y - cy) - r)
    p1 = (cx + r * math.cos(math.radians(a_from)), cy + r * math.sin(math.radians(a_from)))
    p2 = (cx + r * math.cos(math.radians(a_to)), cy + r * math.sin(math.radians(a_to)))
    d_end = np.minimum(np.hypot(cv.x - p1[0], cv.y - p1[1]), np.hypot(cv.x - p2[0], cv.y - p2[1]))
    return np.where(ang_in(th, a_from, a_to), d_ring, d_end)


def blur(a, sigma):
    """Separable gaussian blur of a 2-D array."""
    if sigma <= 0:
        return a
    rad = int(math.ceil(sigma * 3))
    k = np.exp(-0.5 * (np.arange(-rad, rad + 1) / sigma) ** 2).astype(np.float32)
    k /= k.sum()
    pad = np.pad(a, ((rad, rad), (rad, rad)), mode="constant")
    tmp = np.zeros_like(pad)
    for i, kv in enumerate(k):
        tmp[:, rad:-rad] += kv * pad[:, i:i + pad.shape[1] - 2 * rad]
    out = np.zeros_like(a)
    for i, kv in enumerate(k):
        out += kv * tmp[i:i + a.shape[0], rad:-rad]
    return out


def radial(cv, cx, cy, r, stops):
    """Radial gradient -> (rgb (h,w,3), alpha (h,w)); stops: [(t, rgb, alpha)]."""
    t = np.clip(np.hypot(cv.x - cx, cv.y - cy) / r, 0, 1)
    return gradient(t, stops)


def gradient(t, stops):
    ts = [s[0] for s in stops]
    rgb = np.zeros(t.shape + (3,), np.float32)
    al = np.zeros(t.shape, np.float32)
    for c in range(3):
        rgb[..., c] = np.interp(t, ts, [float(s[1][c]) for s in stops])
    al[...] = np.interp(t, ts, [s[2] for s in stops])
    return rgb, al


class Rng:
    def __init__(self, seed):
        self.s = seed & 0xFFFFFFFF

    def __call__(self):
        self.s = (self.s * 1664525 + 1013904223) & 0xFFFFFFFF
        return self.s / 4294967296.0


# --------------------------------------------------------------------------------------------
# Page background: nebula + glass panels + logo
# --------------------------------------------------------------------------------------------
LOGO_STROKES = {
    # glyph box 20 x 26 (y down); ("s", x1, y1, x2, y2) segment, ("a", cx, cy, r, from, to) arc
    "N": [("s", 0, 26, 0, 0), ("s", 0, 0, 18, 26), ("s", 18, 26, 18, 0)],
    "E": [("s", 0, 0, 0, 26), ("s", 0, 0, 16, 0), ("s", 0, 13, 13, 13), ("s", 0, 26, 16, 26)],
    "B": [("s", 0, 0, 0, 26), ("s", 0, 0, 10, 0), ("a", 10, 6.5, 6.5, -90, 90), ("s", 10, 13, 0, 13),
          ("s", 0, 13, 11, 13), ("a", 11, 19.5, 6.5, -90, 90), ("s", 11, 26, 0, 26)],
    "U": [("s", 0, 0, 0, 17), ("a", 9, 17, 9, 0, 180), ("s", 18, 17, 18, 0)],
    "L": [("s", 0, 0, 0, 26), ("s", 0, 26, 15, 26)],
    "A": [("s", 0, 26, 10, 0), ("s", 10, 0, 20, 26), ("s", 4, 17, 16, 17)],
}
LOGO_ADV = {"N": 18, "E": 16, "B": 17.5, "U": 18, "L": 15, "A": 20}


def logo_width(spacing=13):
    return sum(LOGO_ADV[c] for c in "NEBULA") + spacing * 5 + 6


def draw_logo(cv, x0, y0, spacing=13):
    """NEBULA wordmark, 26 px caps, nebula gradient fill, violet halo, tilted orbit and a star on the A."""
    sd = np.full((cv.h, cv.w), 1e9, np.float32)
    x = x0 + 3
    a_pos = None
    for ch in "NEBULA":
        for st in LOGO_STROKES[ch]:
            if st[0] == "s":
                _, x1, y1, x2, y2 = st
                d = sd_segment(cv, x + x1, y0 + y1, x + x2, y0 + y2)
            else:
                _, cx, cy, r, a1, a2 = st
                if a1 < 0:
                    a1, a2 = a1 + 360, a2 + 360
                d = sd_arc(cv, x + cx, y0 + cy, r, a1, a2) if a2 - a1 < 360 else None
            sd = np.minimum(sd, d)
        if ch == "A":
            a_pos = (x + 10, y0)
        x += LOGO_ADV[ch] + spacing
    ink = cov(sd - 2.4)
    total = x - spacing - x0
    # orbit: tilted ellipse, back half before the letters
    ecx, ecy, erx, ery, tilt = x0 + total / 2, y0 + 15, total / 2 + 22, 8.0, math.radians(-5)
    dx, dy = cv.x - ecx, cv.y - ecy
    u = dx * math.cos(tilt) + dy * math.sin(tilt)
    v = -dx * math.sin(tilt) + dy * math.cos(tilt)
    rr = np.sqrt((u / erx) ** 2 + (v / ery) ** 2)
    ring = np.clip(1.2 - np.abs(rr - 1) * erx / 1.0, 0, 1)
    fade = np.clip(1 - np.abs(u) / erx, 0, 1) ** 0.6
    t_ring = np.clip((u + erx) / (2 * erx), 0, 1)
    ring_rgb, _ = gradient(t_ring, [(0, hexrgb("7d4dff"), 1), (0.35, hexrgb("cdb1ff"), 1), (0.8, hexrgb("ff9ee0"), 1), (1, hexrgb("ff9ee0"), 1)])
    back = ring * fade * (v < 0)
    front = ring * fade * (v >= 0)
    cv.over(ring_rgb, back * 0.45)
    # halo
    glow = blur(ink, 6.0)
    cv.add(hexrgb("9b5cff"), np.clip(glow * 1.6, 0, 0.95))
    t = np.clip((cv.x - x0) / max(total, 1) + (cv.y - y0) / 26 * 0.15, 0, 1)
    fill_rgb, _ = gradient(t, [(0, hexrgb("ffffff"), 1), (0.3, hexrgb("e2ccff"), 1), (0.62, hexrgb("b07dff"), 1), (1, hexrgb("ff8fd8"), 1)])
    cv.over(fill_rgb, ink)
    cv.over(ring_rgb, front * 0.95 * (1 - ink * 0.6))
    if a_pos:
        sx, sy = a_pos[0], a_pos[1] - 5
        star = np.maximum(cov(np.abs(cv.y - sy) * 3 + np.abs(cv.x - sx) * 0.35 - 3.2),
                          cov(np.abs(cv.x - sx) * 3 + np.abs(cv.y - sy) * 0.35 - 3.2))
        cv.add(hexrgb("ffffff"), star)
        cv.add(hexrgb("d2b6ff"), np.exp(-np.hypot(cv.x - sx, cv.y - sy) ** 2 / 30) * 0.8)
    return total


# 1.30 group tints: the nebula of every page of a function-key group leans to that group's colour
# (the family colour its controls mostly carry). Weights per nebula cloud (0 = keep the violet).
GROUP_TINT_W = (0.8, 0.65, 0.75, 0.6, 0.7)


def paint_space(cv, seed, constellation=False, tint=None, blackhole=False):
    """tint (1.30): hex colour the nebula clouds lean to (GROUP_TINT_W), None = the violet nebula.
    blackhole (1.53): a black hole with its accretion disk in the middle of the page (BLACK HOLE)."""
    r = Rng(seed)
    cv.over(hexrgb("05030b"), np.ones((cv.h, cv.w), np.float32))
    blobs = [(cv.w * 0.18, cv.h * 0.30, 420, "7837dc", 0.55), (cv.w * 0.62, cv.h * 0.62, 520, "a046e6", 0.45),
             (cv.w * 0.88, cv.h * 0.18, 330, "3c5adc", 0.40), (cv.w * 0.42, cv.h * 0.95, 380, "d250be", 0.30),
             (cv.w * 0.05, cv.h * 0.92, 300, "4628a0", 0.45)]
    T = hexrgb(tint) if tint else None
    for k, (x, y, rad, col, al) in enumerate(blobs):
        c = hexrgb(col)
        if T is not None:   # same brightness as the violet cloud, hue leaning to the group colour
            mixed = c + (T * (c.max() / max(T.max(), 1e-3)) - c) * GROUP_TINT_W[k]
            c = mixed.astype(np.float32)
        for _ in range(6):
            gx = x + (r() - 0.5) * rad * 0.6
            gy = y + (r() - 0.5) * rad * 0.4
            gr = rad * (0.4 + r() * 0.6)
            t = np.clip(np.hypot(cv.x - gx, cv.y - gy) / gr, 0, 1)
            cv.add(c, al * (1 - t) * 0.55)
    # dust filaments
    dust = np.zeros((cv.h, cv.w), np.float32)
    for _ in range(2600):
        x = r() * cv.w
        y = cv.h * (0.25 + 0.5 * r()) + math.sin(x / 140) * 90 * r()
        a = r() * 0.05
        xi, yi = int(x), int(y)
        if 0 <= yi < cv.h - 1 and 0 <= xi < cv.w - 1:
            dust[yi:yi + 2, xi:xi + 2] += a
    cv.add(hexrgb("d2b4ff"), blur(dust, 1.0) * 1.5)
    # stars
    stars = np.zeros((cv.h, cv.w), np.float32)
    halo = np.zeros((cv.h, cv.w), np.float32)
    for _ in range(900):
        x, y = r() * cv.w, r() * cv.h
        big = r() >= 0.97
        s = (r() * 2.2 + 1.2) if big else (r() * 1.3 + 0.3)
        a = 0.35 + r() * 0.65
        xi, yi = int(x), int(y)
        if not (2 <= xi < cv.w - 3 and 2 <= yi < cv.h - 3):
            continue
        rad = int(math.ceil(s)) + 1
        yy, xx = np.mgrid[yi - rad:yi + rad + 1, xi - rad:xi + rad + 1]
        ok = (yy >= 0) & (yy < cv.h) & (xx >= 0) & (xx < cv.w)
        d = np.hypot(xx + 0.5 - x, yy + 0.5 - y)
        c = np.clip(s + 0.5 - d, 0, 1) * a
        stars[yy[ok], xx[ok]] = np.maximum(stars[yy[ok], xx[ok]], c[ok])
        if s > 2:
            halo[yi, xi] += 0.45 * s * s
    cv.add(hexrgb("d2b4ff"), blur(halo, 6.0) * 2.0)
    cv.over(hexrgb("fff4ff"), stars)
    if constellation:
        pts = [(120, 470), (260, 405), (395, 450), (540, 330), (700, 380), (820, 250), (980, 300), (1150, 190), (1210, 360)]
        line = np.zeros((cv.h, cv.w), np.float32)
        path = pts + [(980, 300)]
        for (x1, y1), (x2, y2) in zip(path[:-1], path[1:]):
            d = sd_segment(cv, x1, y1, x2, y2)
            # dashes: 4 on, 6 off along the segment
            L = math.hypot(x2 - x1, y2 - y1)
            tt = ((cv.x - x1) * (x2 - x1) + (cv.y - y1) * (y2 - y1)) / max(L, 1)
            dash = (np.mod(tt, 10) < 4)
            line = np.maximum(line, cov(d - 0.75) * dash)
        cv.over(hexrgb("d2b4ff"), line * 0.28)
        for x, y in pts:
            g_rgb, g_a = radial(cv, x, y, 26, [(0, hexrgb("f0e1ff"), 0.95), (0.15, hexrgb("be96ff"), 0.55), (1, hexrgb("000000"), 0)])
            cv.add(g_rgb, g_a)
            cross = np.maximum(cov(sd_segment(cv, x - 9, y, x + 9, y) - 0.6), cov(sd_segment(cv, x, y - 9, x, y + 9) - 0.6))
            cv.over(hexrgb("ffffff"), cross * 0.5)
    if blackhole:
        paint_black_hole(cv)
    # vignette
    t = np.clip((np.hypot(cv.x - cv.w / 2, cv.y - cv.h / 2) - cv.h * 0.3) / (cv.w * 0.75 - cv.h * 0.3), 0, 1)
    cv.over(hexrgb("000000"), t * 0.65)


def paint_black_hole(cv):
    """1.53: the BLACK HOLE page's art: a dark shadow ringed by a thin photon ring, a tilted accretion disk
    (hot white-gold inside, rose / violet outside) whose far side is lensed over the top of the shadow, and
    a faint lensing halo. Centred between the Q-Link columns, kept soft so the glass panels stay readable."""
    cx, cy, R = cv.w * 0.5, cv.h * 0.58, 70.0
    dx, dy = cv.x - cx, cv.y - cy
    d = np.hypot(dx, dy)
    # stars bent around the hole: darken a little inside the lensing radius
    cv.over(hexrgb("000000"), np.clip(1 - (d - R) / (R * 2.2), 0, 1) * 0.35)
    # accretion disk: an ellipse (tilt 0.2), brightness falling with radius, Doppler-brighter on the left
    de = np.hypot(dx, dy / 0.2)
    band = np.clip((de - R * 1.25) / (R * 0.25), 0, 1) * np.clip(1 - (de - R * 1.5) / (R * 3.6), 0, 1) ** 0.7
    heat = np.clip(1 - (de - R * 1.25) / (R * 3.0), 0, 1)
    dopp = 0.75 + 0.25 * np.clip(-dx / (R * 3.5), -1, 1)
    inner = hexrgb("fff0d8") * heat[..., None] + hexrgb("ff8fc4") * (1 - heat[..., None])
    disk = band * dopp * 0.85
    back = dy < 0
    cv.add(hexrgb("ff8fc4"), blur(disk * back, 2.0) * 0.25)
    cv.over(inner, disk * back * 0.7)
    # the far side of the disk lensed over the top of the shadow: an arc just outside the photon ring
    arc = np.exp(-((d - R * 1.32) / 7.0) ** 2) * np.clip(-dy / R, 0, 1) ** 0.6
    cv.add(hexrgb("ffd9a8"), arc * 0.55)
    # glow and the photon ring
    cv.add(hexrgb("ffb46b"), np.exp(-((d - R * 1.05) / 22.0) ** 2) * 0.35)
    cv.add(hexrgb("fff4e0"), np.exp(-((d - R * 1.03) / 2.6) ** 2) * 0.9)
    # the shadow
    cv.over(hexrgb("000000"), cov(d - R, 1.5))
    # near side of the disk in front of the shadow
    front = dy >= 0
    cv.add(hexrgb("ff8fc4"), blur(disk * front, 3.0) * 0.45)
    cv.over(inner, disk * front * 0.95)
    # a faint violet lensing halo
    cv.add(hexrgb("a46bff"), np.exp(-((d - R * 2.6) / 40.0) ** 2) * 0.12)


def draw_panels(cv, captions):
    glass = hexrgb("140c28")
    for c, x in enumerate(COL_X):
        sd = sd_rrect(cv, x, PANEL_Y, COL_W, PANEL_H, 18)
        inside = cov(sd)
        cv.over(glass, inside * 0.55)
        # inner top highlight
        cv.over(hexrgb("ffffff"), cov(np.abs(sd + 1.5) - 0.5) * (cv.y < PANEL_Y + 20) * 0.06)
        cv.over(hexrgb("bea0ff"), cov(np.abs(sd) - 0.5) * 0.22)
        cap = captions[c] if c < len(captions) else ""
        if cap:
            w = cap_width(cap)
            pill = cov(sd_rrect(cv, x + 18, PANEL_Y - 11, w, 22, 4))
            cv.over(hexrgb("120a24"), pill)


def cap_width(text):
    return int(len(text) * 10.5 + 18)


def render_background(path, seed, captions, constellation=False, logo=True):
    cv = Canvas(W, H)
    paint_space(cv, seed, constellation)
    draw_panels(cv, captions)
    if logo:
        draw_logo(cv, 26, 22)
    write_image(path, cv.rows())


# --------------------------------------------------------------------------------------------
# Planet knob
# --------------------------------------------------------------------------------------------
def planet_frame(pct, hue, bands, bipolar, acc=None):
    """acc (1.30): family colour (hex) of the arc, ticks, notch and atmosphere; None = the violet hue."""
    size = KNOB
    A = hexrgb(acc) if acc else None
    def accent(light):   # family colour lifted towards white by `light` (0..1)
        return A + (1.0 - A) * light
    cv = Canvas(size, size)
    cx = cy = size / 2
    R, pr, bz, a0, span = size / 2 - 10, 28.0, 7.0, 135.0, 270.0
    p = abs(pct - 0.5) * 2 if bipolar else pct
    v = a0 + span * pct
    start = a0 + span / 2 if bipolar else a0
    # atmosphere
    t = np.clip(np.hypot(cv.x - cx, cv.y - cy) / (pr + 12 + 6 * p), 0, 1)
    atm = np.interp(t, [0, 0.55, 1], [0.55 * p + 0.05, 0.55 * p + 0.05, 0])
    cv.add(accent(0.0) * 0.8 if acc else hsl(hue, 90, 66), atm * (np.hypot(cv.x - cx, cv.y - cy) > pr - 1))
    # scale ticks
    for i in range(11):
        a = a0 + span * i / 10
        major = i in (0, 5, 10)
        ar = math.radians(a)
        x1, y1 = cx + 49 * math.cos(ar), cy + 49 * math.sin(ar)
        r2 = 54.5 if major else 52.5
        x2, y2 = cx + r2 * math.cos(ar), cy + r2 * math.sin(ar)
        on = (min(start, v) - 0.1 <= a <= max(start, v) + 0.1) if bipolar else a <= v + 0.1
        d = sd_segment(cv, x1, y1, x2, y2)
        c = cov(d - (1.0 if major else 0.65))
        if on:
            cv.over(accent(0.45) if acc else hsl(hue, 95, 82), c * (0.55 + 0.45 * p))
        else:
            cv.over(np.array([0.86, 0.82, 0.94], np.float32), c * 0.28)
    # dashed orbit
    th = np.degrees(np.arctan2(cv.y - cy, cv.x - cx))
    d_orbit = sd_arc(cv, cx, cy, R, a0, a0 + span)
    dash = np.mod((th - a0) % 360 * math.pi / 180 * R, 7) < 2
    cv.over(np.array([0.86, 0.78, 1.0], np.float32), cov(d_orbit - 0.75) * dash * 0.18)
    # shadow
    sh = np.clip(1 - np.hypot((cv.x - cx) / (pr + 4), (cv.y - (cy + pr + bz - 1)) / 5), 0, 1)
    cv.over(np.zeros(3, np.float32), blur(sh, 2.0) * 0.55)
    # bezel
    bez = cov(sd_circle(cv, cx, cy, pr + bz))
    tb = np.clip((cv.y - (cy - pr - bz)) / (2 * (pr + bz)), 0, 1)
    brgb, _ = gradient(tb, [(0, hexrgb("5a4f72"), 1), (0.5, hexrgb("2a2238"), 1), (1, hexrgb("120d1c"), 1)])
    cv.over(brgb, bez)
    cv.over(np.array([0.78, 0.72, 0.92], np.float32), cov(np.abs(sd_circle(cv, cx, cy, pr + bz)) - 0.5) * 0.35)
    # knurl
    kn = np.zeros((size, size), np.float32)
    for i in range(44):
        a = math.radians(i * 360 / 44)
        x1, y1 = cx + (pr + 1.5) * math.cos(a), cy + (pr + 1.5) * math.sin(a)
        x2, y2 = cx + (pr + bz - 0.8) * math.cos(a), cy + (pr + bz - 0.8) * math.sin(a)
        kn = np.maximum(kn, cov(sd_segment(cv, x1, y1, x2, y2) - 0.55) * (0.07 if i % 2 else 0.16))
    cv.over(np.ones(3, np.float32), kn)
    # pointer notch
    vr = math.radians(v)
    n1 = (cx + (pr + 0.5) * math.cos(vr), cy + (pr + 0.5) * math.sin(vr))
    n2 = (cx + (pr + bz + 0.5) * math.cos(vr), cy + (pr + bz + 0.5) * math.sin(vr))
    cv.over(accent(0.35 + 0.4 * p) if acc else hsl(hue, 100, 80 + 15 * p), cov(sd_segment(cv, n1[0], n1[1], n2[0], n2[1]) - 1.5))
    # lit orbit trail
    if abs(v - start) > 0.5:
        lo, hi = min(start, v), max(start, v)
        d = sd_arc(cv, cx, cy, R, lo, hi)
        cv.add(accent(0.0) if acc else hsl(hue, 95, 72), blur(cov(d - 2.5), 3.0) * (0.35 + 0.6 * p))
        cv.over(accent(0.55) if acc else hsl(hue, 100, 88), cov(d - 0.9) * (0.5 + 0.5 * p))
    # planet body
    body = cov(sd_circle(cv, cx, cy, pr))
    hx, hy = cx - pr + 0.36 * 2 * pr, cy - pr + 0.32 * 2 * pr
    tb = np.clip(np.hypot(cv.x - hx, cv.y - hy) / (0.75 * 2 * pr), 0, 1)
    prgb, _ = gradient(tb, [(0, hsl(hue - 10, 90, 62 + 28 * p), 1), (0.35, hsl(hue, 55 + 35 * p, 30 + 42 * p), 1),
                            (1, hsl(hue + 8, 50 + 30 * p, 7 + 16 * p), 1)])
    cv.over(prgb, body)
    # bands, rotating with the value
    turn = math.radians(-18 + span * pct)
    dx, dy = cv.x - cx, cv.y - cy
    yr = -dx * math.sin(turn) + dy * math.cos(turn)
    xr = dx * math.cos(turn) + dy * math.sin(turn)
    for by, bh in bands:
        e = np.sqrt((xr / (pr * 1.3)) ** 2 + ((yr - by) / bh) ** 2)
        cv.over(hsl(hue + 20, 70, 70 + 20 * p), cov((e - 1) * bh) * body * (0.07 + 0.1 * p))
    # terminator shade
    ts = np.clip(((cv.x - (cx - pr)) + (cv.y - (cy - pr))) / (4 * pr), 0, 1)
    shade = np.clip((ts - 0.45) / 0.55, 0, 1) * 0.65
    cv.over(np.zeros(3, np.float32), shade * body)
    cv.over(hsl(hue, 90, 80), cov(np.abs(sd_circle(cv, cx, cy, pr)) - 0.6) * (0.25 + 0.45 * p))
    # satellite
    sx, sy = cx + R * math.cos(vr), cy + R * math.sin(vr)
    cv.add(np.array([0.92, 0.88, 1.0], np.float32), blur(cov(sd_circle(cv, sx, sy, 11)), 3.0) * 0.28)
    cv.over(np.ones(3, np.float32), cov(sd_circle(cv, sx, sy, 5.2)))
    cv.over(np.array([0.95, 0.93, 1.0], np.float32), cov(sd_circle(cv, sx - 1.6, sy - 1.6, 1.8)))
    return cv.rows()


def planet_bands(seed):
    r = Rng(seed)
    pr = 28.0
    out = []
    for i in range(4):
        y = -pr + (i + 0.5 + (r() - 0.5) * 0.6) * (2 * pr / 4)
        out.append((y, 2 + r() * 5))
    return out


def render_planet(path, col, bipolar, fam=None, dim=False):
    """1.30: fam = family name (FAMILY_RGB) of the arc; dim = the inactive look (dim_rows)."""
    hue = HUES[col]
    bands = planet_bands(1000 + col * 77)
    acc = FAMILY_RGB[fam] if fam else None
    frames = [planet_frame(i / (FRAMES - 1), hue, bands, bipolar, acc) for i in range(FRAMES)]
    strip = np.concatenate(frames, axis=0)
    write_png(path, dim_rows(strip) if dim else strip, STRIP_NEAR)


# --------------------------------------------------------------------------------------------
# Fader, pads, segments, list box
# --------------------------------------------------------------------------------------------
def fader_frame(pct, bipolar, acc=None):
    cv = Canvas(FADER_W, FADER_H)
    A = hexrgb(acc) if acc is not None else hexrgb("a46bff")
    cy = FADER_H / 2
    x0, x1 = 13.0, FADER_W - 13.0
    track = sd_rrect(cv, 6, cy - 7, FADER_W - 12, 14, 7)
    cv.over(np.ones(3, np.float32), cov(track) * 0.08)
    cv.over(hexrgb("a46bff"), cov(np.abs(track) - 0.5) * 0.35)
    xc = x0 + (x1 - x0) * pct
    lo, hi = ((min(xc, (x0 + x1) / 2), max(xc, (x0 + x1) / 2)) if bipolar else (6.0, xc))
    if hi - lo > 0.5:
        fill = cov(sd_rrect(cv, lo, cy - 7, max(hi - lo, 1), 14, 7)) * cov(track)
        lo_rgb, hi_rgb = (hexrgb("4b2a8f"), hexrgb("b17cff")) if acc is None else (A * 0.42, A + (1.0 - A) * 0.12)
        frgb, _ = gradient(np.clip((cv.x - 6) / (FADER_W - 12), 0, 1), [(0, lo_rgb, 1), (1, hi_rgb, 1)])
        cv.add(A, blur(fill, 4.0) * 0.8)
        cv.over(frgb, fill)
    cap = sd_rrect(cv, xc - 13, cy - 20, 26, 40, 7)
    cv.add(hexrgb("c8aaff"), blur(cov(cap), 4.0) * 0.6)
    crgb, _ = gradient(np.clip((cv.y - (cy - 20)) / 40, 0, 1), [(0, hexrgb("f4efff"), 1), (1, hexrgb("b9a7e0"), 1)])
    cv.over(crgb, cov(cap))
    cv.over(hexrgb("6b5a92"), cov(sd_segment(cv, xc, cy - 11, xc, cy + 11) - 0.8) * 0.7)
    return cv.rows()


def render_fader(path, bipolar, fam=None, dim=False):
    acc = FAMILY_RGB[fam] if fam else None
    strip = np.concatenate([fader_frame(i / (FRAMES - 1), bipolar, acc) for i in range(FRAMES)], axis=0)
    write_png(path, dim_rows(strip) if dim else strip, STRIP_NEAR)


def render_pad(path, on, icon=None, dim=False):
    """1.30: icon = a momentary button's symbol (ICONS), drawn in the middle of the pad; dim = the
    inactive look."""
    cv = Canvas(PAD_W, PAD_H)
    m = 5.0
    x, y, w, h = m, m, PAD_W - 2 * m, PAD_H - 2 * m
    sd = sd_rrect(cv, x, y, w, h, 14)
    inside = cov(sd)
    if on:
        cv.add(hexrgb("a46bff"), blur(inside, 4.0) * 0.95 * (1 - inside))
        g_rgb, _ = gradient(np.clip(np.hypot((cv.x - (x + w / 2)) / (w * 0.9), (cv.y - (y + h * 0.4)) / (h * 0.8)), 0, 1),
                            [(0, hexrgb("c79bff"), 1), (0.45, hexrgb("8a4dff"), 1), (1, hexrgb("4b1fa8"), 1)])
        cv.over(g_rgb, inside)
        rim = cov(-sd - 0) * np.clip(1 + sd / 12, 0, 1)
        cv.add(np.ones(3, np.float32), rim * 0.35 * inside)
        cv.over(hexrgb("e9dcff"), cov(np.abs(sd + 1) - 1))
    else:
        t = np.clip(np.hypot((cv.x - (x + w / 2)) / (w * 1.2), (cv.y - y) / (h * 0.9)), 0, 1)
        g_rgb, g_a = gradient(t, [(0, hexrgb("50328c"), 0.45), (1, hexrgb("0e081c"), 0.92)])
        top = np.clip(1 - t, 0, 1)
        base = hexrgb("0e081c")
        cv.over(base, inside * 0.92)
        cv.over(hexrgb("50328c"), inside * top * 0.45)
        cv.over(np.zeros(3, np.float32), cov(-sd - 0) * np.clip(1 + sd / 10, 0, 1) * inside * 0.6)
        cv.over(hexrgb("a46bff"), cov(np.abs(sd + 1) - 1) * 0.45)
    if icon:
        draw_icon(cv, icon, PAD_W / 2, PAD_H / 2, hexrgb("ffffff") if on else hexrgb("dcc8ff"), 1.0 if on else 0.9, glow=on)
    rows = cv.rows()
    write_png(path, dim_rows(rows) if dim else rows)


def render_segment(path, n, on):
    w = seg_width(n)
    cv = Canvas(w, SEG_H)
    sd = sd_rrect(cv, 1, 1, w - 2, SEG_H - 2, 12)
    inside = cov(sd)
    if on:
        g_rgb, _ = gradient(np.clip(cv.y / SEG_H, 0, 1), [(0, hexrgb("9a63ff"), 1), (1, hexrgb("5a2bbf"), 1)])
        cv.over(g_rgb, inside)
        cv.add(np.ones(3, np.float32), cov(-sd) * np.clip(1 + sd / 10, 0, 1) * inside * 0.3)
        cv.over(hexrgb("e9dcff"), cov(np.abs(sd + 1) - 1) * 0.8)
    else:
        cv.over(hexrgb("0e081c"), inside * 0.85)
        cv.over(hexrgb("a46bff"), cov(np.abs(sd + 1) - 1) * 0.45)
    write_png(path, cv.rows())


# 1.30 segments with the choice name INSIDE: the name is a Label drawn under the button (an earlier
# sibling, as in the 1.22.1 list panels: the touch goes to the topmost entry, the button), so the
# button image is see-through: a dark veil when off, a violet glass with a bright rim when on.
SEGT_H = 66


def render_segment_text(path, n, on, dim=False):
    w = seg_width(n)
    cv = Canvas(w, SEGT_H)
    sd = sd_rrect(cv, 1, 1, w - 2, SEGT_H - 2, 12)
    inside = cov(sd)
    if on:
        cv.add(hexrgb("a46bff"), np.clip(blur(inside, 3.0) * (1 - inside), 0, 1) * 0.7)
        g_rgb, _ = gradient(np.clip(cv.y / SEGT_H, 0, 1), [(0, hexrgb("9a63ff"), 1), (1, hexrgb("5a2bbf"), 1)])
        cv.over(g_rgb, inside * 0.5)
        cv.over(hexrgb("ffffff"), cov(np.abs(sd + 2.5) - 0.6) * (cv.y < 14) * 0.25)
        cv.over(hexrgb("efe4ff"), cov(np.abs(sd + 1) - 1.1) * 0.95)
    else:
        cv.over(hexrgb("0e081c"), inside * 0.2)
        cv.over(hexrgb("a46bff"), cov(np.abs(sd + 1) - 1) * 0.5)
    cv.px[..., 3] = np.maximum(cv.px[..., 3], 0.06 * inside)   # never fully transparent inside: takes the touch
    rows = cv.rows()
    write_png(path, dim_rows(rows) if dim else rows)


# 1.30 inactive look: grey-violet, darker, a little more see-through. Used for the controls of a
# module that is off (skin_build dim twins).
def dim_rows(rows):
    f = rows.astype(np.float32) / 255.0
    rgb, a = f[..., :3], f[..., 3:]
    luma = (rgb * np.array([0.3, 0.55, 0.15], np.float32)).sum(axis=2, keepdims=True)
    grey = luma * np.array([0.86, 0.82, 1.0], np.float32)
    out = np.concatenate([(rgb + (grey - rgb) * 0.8) * 0.52, a * 0.85], axis=2)
    return (np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8)


# 1.30 icons of the momentary buttons (every press acts; the On / Off look has no meaning):
#   capture ◉ store the moment, recall ↺ back to it, reevolve ⟲ a new path, release ■ end the drone,
#   back ◀ / fwd ▶ through the MUTATE history, mutate ✦ a new variation, flyby ➝ a passing sound.
ICONS = {"CAPTURE": "capture", "RECALL": "recall", "RE-EVOLVE": "reevolve", "RELEASE": "release",
         "MUT BACK": "back", "MUT FWD": "fwd", "MUTATE": "mutate", "FLYBY": "flyby",
         "LOOP REC": "looprec",   # 1.40: a record dot inside a loop arrow
         "COLLAPSE": "collapse",  # 1.53: a spiral falling into a dark core
         # 1.60 live: a trip through three scene stops, a fading wedge, a save arrow, a shield, a speaker
         "JOURNEY": "journey", "FADE OUT": "fadeout", "STORE": "store", "Safety": "safety",
         "Mute Water": "mute", "Mute Stars": "mute", "Mute Grain": "mute", "Mute Strings": "mute", "Mute Texture": "mute",
         "Mute Cosmos": "mute",   # 1.62
         "Mute City": "mute"}   # 1.67


def _arrow_head(cv, x, y, ang, size):
    """Filled triangle pointing along ang (radians) with its tip at (x, y)."""
    bx, by = x - size * math.cos(ang), y - size * math.sin(ang)
    px, py = -math.sin(ang) * size * 0.62, math.cos(ang) * size * 0.62
    return _tri(cv, (x, y), (bx + px, by + py), (bx - px, by - py))


def _tri(cv, a, b, c):
    def edge(p, q):
        ex, ey = q[0] - p[0], q[1] - p[1]
        L = math.hypot(ex, ey) or 1e-9
        return ((cv.x - p[0]) * ey - (cv.y - p[1]) * ex) / L
    area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    s = 1.0 if area > 0 else -1.0
    d = np.maximum(np.maximum(edge(a, b) * s, edge(b, c) * s), edge(c, a) * s)
    return cov(d)


def _arc_cov(cv, cx, cy, r, a_from, a_to, width):
    return cov(sd_arc(cv, cx, cy, r, a_from, a_to) - width / 2)


def draw_icon(cv, name, cx, cy, rgb, alpha=1.0, glow=False):
    s = 19.0   # icon radius: about 38 px, readable at arm's length
    m = np.zeros((cv.h, cv.w), np.float32)
    if name == "capture":
        m = np.maximum(cov(np.abs(sd_circle(cv, cx, cy, s * 0.86)) - 1.6), cov(sd_circle(cv, cx, cy, s * 0.42)))
    elif name == "recall":
        r = s * 0.78
        m = _arc_cov(cv, cx, cy, r, 200, 470, 3.4)
        a = math.radians(200)
        m = np.maximum(m, _arrow_head(cv, cx + r * math.cos(a) + 1.5, cy + r * math.sin(a) + 6.5, math.radians(110), 9.5))
    elif name == "reevolve":
        r = s * 0.78
        for a0, a1 in ((215, 335), (35, 155)):
            m = np.maximum(m, _arc_cov(cv, cx, cy, r, a0, a1, 3.2))
            e = math.radians(a1)
            m = np.maximum(m, _arrow_head(cv, cx + r * math.cos(e) + 4.2 * math.cos(e + math.pi / 2),
                                          cy + r * math.sin(e) + 4.2 * math.sin(e + math.pi / 2), e + math.pi / 2, 8.5))
        m = np.maximum(m, cov(sd_circle(cv, cx, cy, 2.6)))
    elif name == "release":
        m = cov(sd_rrect(cv, cx - s * 0.62, cy - s * 0.62, s * 1.24, s * 1.24, 3.5))
    elif name in ("back", "fwd"):
        d = -1 if name == "back" else 1          # |< back through the history, >| forward
        x0 = cx - d * s * 0.2
        tip, base = x0 + d * s * 0.6, x0 - d * s * 0.7
        m = _tri(cv, (tip, cy), (base, cy - s * 0.8), (base, cy + s * 0.8))
        bar = x0 + d * s * 0.85
        m = np.maximum(m, cov(sd_rrect(cv, min(bar, bar + d * 4.5), cy - s * 0.8, 4.5, s * 1.6, 1.5)))
    elif name == "mutate":   # four-point sparkle plus a small one
        big = cov(np.sqrt(np.abs(cv.x - cx)) + np.sqrt(np.abs(cv.y - cy)) - math.sqrt(s * 1.0), 0.35)
        m = np.maximum(big, cov(np.sqrt(np.abs(cv.x - (cx + s * 1.05))) + np.sqrt(np.abs(cv.y - (cy - s * 0.7)))
                                - math.sqrt(s * 0.38), 0.35))
    elif name == "looprec":   # 1.40: record dot in a loop arrow (a new take of the loop)
        r = s * 0.86
        m = np.maximum(cov(sd_circle(cv, cx, cy, s * 0.40)), _arc_cov(cv, cx, cy, r, 250, 560, 3.0))
        e = math.radians(560)
        m = np.maximum(m, _arrow_head(cv, cx + r * math.cos(e) + 4.0 * math.cos(e + math.pi / 2),
                                      cy + r * math.sin(e) + 4.0 * math.sin(e + math.pi / 2), e + math.pi / 2, 8.5))
    elif name == "collapse":   # 1.53: a spiral falling into the hole (one and a half turns), the hole a ring
        m = cov(np.abs(sd_circle(cv, cx, cy, s * 0.30)) - 1.8)
        pts = []
        for i in range(49):
            t = i / 48.0
            a = math.radians(-90 + 540 * t)
            r = s * (0.98 - 0.58 * t)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
        for (x1, y1), (x2, y2) in zip(pts[:-1], pts[1:]):
            m = np.maximum(m, cov(sd_segment(cv, x1, y1, x2, y2) - 1.5))
        e = math.radians(-90 + 540)
        m = np.maximum(m, _arrow_head(cv, pts[-1][0] + 3.0 * math.cos(e + math.pi / 2), pts[-1][1] + 3.0 * math.sin(e + math.pi / 2),
                                      e + math.pi / 2, 7.5))
    elif name == "flyby":   # a comet: head and a fading tail
        hx = cx + s * 0.75
        m = cov(sd_circle(cv, hx, cy, s * 0.32))
        for k, off in enumerate((0.0, -6.5, 6.5)):
            L = s * (1.75 if k == 0 else 1.1)
            seg = cov(sd_segment(cv, hx - s * 0.3, cy + off * 0.55, hx - s * 0.3 - L, cy + off) - (1.8 if k == 0 else 1.2))
            fade = np.clip((cv.x - (hx - s * 0.3 - L)) / L, 0, 1)
            m = np.maximum(m, seg * (0.35 + 0.65 * fade))
    elif name == "journey":   # 1.60: three scene stops on a wavy path, an arrow at the end
        pts = []
        for i in range(41):
            t = i / 40.0
            pts.append((cx - s * 1.05 + 2.1 * s * t, cy + s * 0.42 * math.sin(t * 2 * math.pi)))
        for (x1, y1), (x2, y2) in zip(pts[:-1], pts[1:]):
            m = np.maximum(m, cov(sd_segment(cv, x1, y1, x2, y2) - 1.4))
        for i in (0, 20):
            m = np.maximum(m, cov(sd_circle(cv, pts[i][0], pts[i][1], 4.2)))
        m = np.maximum(m, _arrow_head(cv, pts[-1][0] + 4.0, pts[-1][1], 0.0, 9.0))
    elif name == "fadeout":   # 1.60: a decrescendo wedge, loud on the left, silence on the right
        m = _tri(cv, (cx - s * 0.95, cy - s * 0.78), (cx - s * 0.95, cy + s * 0.78), (cx + s * 0.95, cy + s * 0.78))
        m = m * np.clip(0.35 + 0.65 * (cx + s * 0.95 - cv.x) / (1.9 * s), 0.35, 1.0)
    elif name == "store":   # 1.60: an arrow down into a tray (save the scene)
        m = cov(sd_segment(cv, cx, cy - s * 0.95, cx, cy + s * 0.05) - 1.8)
        m = np.maximum(m, _arrow_head(cv, cx, cy + s * 0.32, math.pi / 2, 9.0))
        for x1, y1, x2, y2 in ((cx - s * 0.9, cy + s * 0.2, cx - s * 0.9, cy + s * 0.8),
                               (cx - s * 0.9, cy + s * 0.8, cx + s * 0.9, cy + s * 0.8),
                               (cx + s * 0.9, cy + s * 0.8, cx + s * 0.9, cy + s * 0.2)):
            m = np.maximum(m, cov(sd_segment(cv, x1, y1, x2, y2) - 1.6))
    elif name == "safety":   # 1.60: a shield (the output guard)
        top = cov(sd_rrect(cv, cx - s * 0.75, cy - s * 0.85, s * 1.5, s * 0.95, 3.0))
        m = np.maximum(top, _tri(cv, (cx - s * 0.75, cy + s * 0.02), (cx + s * 0.75, cy + s * 0.02), (cx, cy + s * 0.95)))
        m = m * (1 - cov(sd_segment(cv, cx, cy - s * 0.55, cx, cy + s * 0.45) - 1.4) * 0.75)
    elif name == "mute":   # 1.60: a speaker and a cross (the layer is silent)
        m = cov(sd_rrect(cv, cx - s * 0.95, cy - s * 0.3, s * 0.42, s * 0.6, 1.5))
        m = np.maximum(m, _tri(cv, (cx - s * 0.6, cy - s * 0.3), (cx - s * 0.6, cy + s * 0.3), (cx - s * 0.05, cy - s * 0.82)) )
        m = np.maximum(m, _tri(cv, (cx - s * 0.6, cy + s * 0.3), (cx - s * 0.05, cy + s * 0.82), (cx - s * 0.05, cy - s * 0.82)))
        for d in (1, -1):
            m = np.maximum(m, cov(sd_segment(cv, cx + s * 0.25, cy - d * s * 0.4, cx + s * 0.95, cy + d * s * 0.4) - 1.6))
    else:
        raise SystemExit("skin_art: no icon %s" % name)
    if glow:
        cv.add(hexrgb("ffffff"), np.clip(blur(m, 3.0) * 0.5, 0, 0.5))
    cv.over(np.zeros(3, np.float32), np.clip(blur(m, 1.2) * 0.45, 0, 0.45) * (0 if glow else 1))
    cv.over(rgb, m * alpha)


def render_list_box(path, dim=False):
    cv = Canvas(LIST_W, LIST_H)
    sd = sd_rrect(cv, 1, 1, LIST_W - 2, LIST_H - 2, 12)
    cv.over(hexrgb("0e081c"), cov(sd) * 0.85)
    cv.over(hexrgb("a46bff"), cov(np.abs(sd + 1) - 1) * 0.45)
    # menu chevron
    cx, cy = LIST_W - 26, LIST_H / 2 + 2
    d = np.minimum(sd_segment(cv, cx - 7, cy - 4, cx, cy + 3), sd_segment(cv, cx, cy + 3, cx + 7, cy - 4))
    cv.over(hexrgb("d2b6ff"), cov(d - 1.2))
    rows = cv.rows()
    write_png(path, dim_rows(rows) if dim else rows)


def render_list_row(path, w, h, on):
    """1.22.1 list panel row (a radio Button). The choice name is a Label drawn UNDER the button, so
    both images stay see-through; never fully transparent (alpha > 0 everywhere), so the whole row
    takes the touch whatever hit test the MPC's Button uses."""
    cv = Canvas(w, h)
    sd = sd_rrect(cv, 1, 1, w - 2, h - 2, 10)
    inside = cov(sd)
    if on:
        cv.over(hexrgb("8a55f0"), inside * 0.42)
        cv.over(hexrgb("e9dcff"), cov(np.abs(sd + 1) - 1) * 0.9)
    else:
        cv.over(hexrgb("1a1030"), inside * 0.22)
        cv.over(hexrgb("a46bff"), cov(np.abs(sd + 1) - 1) * 0.35)
    cv.px[..., 3] = np.maximum(cv.px[..., 3], 0.06)
    write_png(path, cv.rows())


def render_list_card(path, w, h):
    """1.22.1 list card: the drop-down's own background (title row + choice rows), over the dim layer."""
    cv = Canvas(w, h)
    sd = sd_rrect(cv, 1, 1, w - 2, h - 2, 14)
    cv.over(hexrgb("0e081c"), cov(sd) * 0.97)
    cv.over(hexrgb("a46bff"), cov(np.abs(sd + 1) - 1) * 0.6)
    cv.over(hexrgb("a46bff"), cov(np.abs(cv.y - 44.5) - 0.5) * (cv.x > 14) * (cv.x < w - 14) * 0.25)
    write_png(path, cv.rows())


def render_family_bar(path, rgb, dim=False):
    cv = Canvas(FAM_W, FAM_H)
    cv.over(hexrgb(rgb), cov(sd_rrect(cv, 0.5, 0.5, FAM_W - 1, FAM_H - 1, 2.5)) * 0.95)
    rows = cv.rows()
    write_png(path, dim_rows(rows) if dim else rows)


def render_link(path, rgb):
    """Two interlocked rings on a diagonal (a chain link): "the same value as on another page"."""
    cv = Canvas(LINK, LINK)
    r = 5.6
    d = np.minimum(np.abs(sd_circle(cv, 8.0, 14.0, r)), np.abs(sd_circle(cv, 14.0, 8.0, r)))
    cv.over(np.zeros(3, np.float32), cov(d - 2.6) * 0.55)   # dark outline: readable on any background
    cv.over(hexrgb(rgb), cov(d - 1.15))
    write_png(path, cv.rows())


# 1.57 XY pad: the puck the MPC draws at the pad's position (XYPad "image", drawn at its own pixel size)
# and the pad's well, painted into the page background under the XYPad widget.
XY_PUCK = 44


def render_xy_puck(path):
    """A small star: white core, mint (motion family) halo, a thin violet ring that keeps it visible on
    the bright parts of the nebula."""
    n = XY_PUCK
    cv = Canvas(n, n)
    c = n / 2
    halo = np.clip(1 - np.hypot(cv.x - c, cv.y - c) / (n / 2), 0, 1) ** 2
    cv.add(hexrgb(FAMILY_RGB["motion"]), halo * 0.9)
    cv.over(hexrgb("d2b6ff"), cov(np.abs(sd_circle(cv, c, c, 11.5)) - 1.0) * 0.85)
    core = cov(sd_circle(cv, c, c, 6.0))
    cv.add(np.ones(3, np.float32), blur(core, 1.5) * 0.9)
    cv.over(np.ones(3, np.float32), core)
    write_png(path, cv.rows())


def draw_xy_well(cv, x, y, w, h):
    """The pad's surface: a darker rounded well, a faint 4 x 4 grid (the Q-Link grid's rhythm), brighter
    centre lines, a mint glow along the rim and a small ring at the rest corner (bottom left, 0 / 0)."""
    sd = sd_rrect(cv, x, y, w, h, 18)   # the glass panel's corner radius: the pad is its lower part
    inside = cov(sd)
    cv.over(hexrgb("07040f"), inside * 0.72)
    mint = hexrgb(FAMILY_RGB["motion"])
    grid = np.zeros_like(inside)
    for k in range(1, 4):
        gx, gy = x + w * k / 4.0, y + h * k / 4.0
        a = 0.16 if k == 2 else 0.07
        grid = np.maximum(grid, cov(np.abs(cv.x - gx) - 0.5) * a)
        grid = np.maximum(grid, cov(np.abs(cv.y - gy) - 0.5) * a)
    cv.over(hexrgb("bea0ff"), grid * inside)
    cv.add(mint, blur(cov(np.abs(sd) - 0.8), 3.0) * 0.35)
    cv.over(mint, cov(np.abs(sd) - 0.6) * 0.55)
    cv.over(mint, cov(np.abs(sd_circle(cv, x + 20, y + h - 20, 6)) - 0.8) * 0.6 * inside)


def ensure(out_dir, name, fn, quiet=False):
    """1.30: render one cached image on demand (skin_build asks for the variants a skin uses)."""
    path = os.path.join(out_dir, name)
    if not os.path.isfile(path):
        if not quiet:
            print("skin_art: rendering", name)
        fn(path)
    return path


def render_common(out_dir, quiet=False):
    """Everything except page backgrounds. Skips files that already exist (delete the dir to re-render)."""
    os.makedirs(out_dir, exist_ok=True)
    # 1.30: planets, faders, icon pads, segments and dimmed images are variants rendered on demand
    # (skin_build.need / ensure): only what a skin uses.
    jobs = [(PAD_ON, lambda p: render_pad(p, True)), (PAD_OFF, lambda p: render_pad(p, False)),
            ("list_box.png", render_list_box)]
    for fam, rgb in FAMILY_RGB.items():
        jobs.append(("fam_%s.png" % fam, lambda p, rgb=rgb: render_family_bar(p, rgb)))
        jobs.append(("link_%s.png" % fam, lambda p, rgb=rgb: render_link(p, rgb)))
    for name, fn in jobs:
        path = os.path.join(out_dir, name)
        if not os.path.isfile(path):
            if not quiet:
                print("skin_art: rendering", name)
            fn(path)
