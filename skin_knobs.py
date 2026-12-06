"""skin_knobs.py - Nebula's knobs and faders: metal lit in 3D, rendered to film strips.

A part is a height field; its normals reflect a small studio (theme.LIGHT). Everything is drawn at SS times
the size and reduced. The metal does not turn: only the notch, the arc and the halo change per frame, so the
strips stay light. All looks are in skin_theme.py. Original code by KD for Nebula.
"""
import functools
import math
import os
from concurrent.futures import ThreadPoolExecutor

import numpy as np

import skin_art as art
import skin_theme as theme
from skin_art import hexrgb

SS = 4


class Grid:
    """Supersampled pixel centres; x, y relative to the image centre."""
    def __init__(self, w, h):
        ys, xs = np.mgrid[0:h * SS, 0:w * SS].astype(np.float32)
        self.w, self.h = w, h
        self.x, self.y = (xs + 0.5) / SS - w / 2, (ys + 0.5) / SS - h / 2

    def canvas(self):
        cv = art.Canvas(self.w * SS, self.h * SS)
        cv.x, cv.y = self.x, self.y
        return cv

    def rows(self, cv):
        cv.px = cv.px.reshape(self.h, SS, self.w, SS, 4).mean(axis=(1, 3))
        return cv.rows()


def smooth(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def edge(d):
    return art.cov(d, 0.35)


def mix(rgb, top, m):
    return rgb * (1 - m[..., None]) + top * m[..., None]


def expose(rgb):
    return 1 - np.exp(-theme.LIGHT["exposure"] * np.clip(rgb, 0, None))


def studio(height, rough):
    """Light reflected by a height field (pixels)."""
    gy, gx = np.gradient(height, 1.0 / SS)
    n = np.stack([-gx, -gy, np.ones_like(height)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    r = 2 * n[..., 2:] * n - np.array([0, 0, 1], np.float32)

    def lamp(name, direction, size, soft):
        rgb, power = theme.LIGHT[name]
        d = np.array(direction, np.float32)
        d /= np.linalg.norm(d)
        hit = smooth(math.cos(size + soft + rough), math.cos(max(size - rough * 0.3, 0.01)), r @ d)
        return hit[..., None] * hexrgb(rgb) * power

    rgb, power = theme.LIGHT["ambient"]
    sky = 0.05 + 0.12 * np.clip(0.5 - r[..., 1] * 0.5, 0, 1)
    return (sky[..., None] * hexrgb(rgb) * power + lamp("key", (-.55, -.8, .55), .42, .10)
            + lamp("strip", (.95, -.1, .15), .35, .25) + lamp("floor", (.15, 1, .1), .55, .4))


def halo(cv, outside, p, width, fade=1.0):
    """White light behind the metal; outside = distance from its edge."""
    h = theme.HALO
    k = h["rest"] + h["gain"] * p
    e = np.clip(outside, 0, None)
    cv.over(hexrgb(h["rgb"]), np.exp(-(e / width) ** 1.5) * fade * k)
    cv.over(hexrgb(h["rgb"]), np.exp(-(e / 1.5) ** 2) * fade * k * h["rim"])


def value_of(pct, bipolar):
    return abs(pct - 0.5) * 2 if bipolar else pct


# --------------------------------------------------------------------------------------------
# Knob
# --------------------------------------------------------------------------------------------
@functools.lru_cache(None)
def knob_metal():
    """(grid, radius, lit metal before exposure): the same for every frame."""
    g, k = Grid(art.KNOB, art.KNOB), theme.KNOB
    r, th = np.hypot(g.x, g.y), np.arctan2(g.y, g.x)
    ri, ro = k["chamfer"] - 1.2, k["radius"]
    tint = hexrgb(k["skirt_rgb"])
    teeth = 0.8 * np.abs(np.sin(th * k["teeth"] / 2)) ** 0.7 * smooth(ri + 2.4, ri + 3.4, r)
    rgb = studio(7 * (1 - smooth(ri + 2.0, ro + 1.2, r)) + teeth, 0.16) * tint * 1.5 + tint * 0.06
    chamfer = studio(2.6 * (1 - smooth(k["cap"] - 0.2, k["chamfer"], r)), 0.10) * hexrgb(k["chamfer_rgb"]) * 1.5
    rgb = mix(rgb, chamfer, edge(r - k["chamfer"]))
    # lathe-turned cap: highlights fan out from the centre, fine concentric grooves
    fan = sum(a * np.abs(np.cos(th - math.radians(d))) ** n for d, a, n in ((-125, .85, 14), (-70, .30, 30), (10, .28, 22)))
    groove = np.random.RandomState(2).rand(400).astype(np.float32)[(r * 7).astype(int) % 400] - 0.5
    cap = hexrgb(k["cap_rgb"]) * ((0.22 + fan + groove * 0.07) * (1.05 - 0.25 * g.y / k["cap"]))[..., None]
    return g, r, mix(rgb, cap, edge(r - k["cap"]))


def knob_frame(pct, bipolar, fam, lit=True):
    k, a = theme.KNOB, theme.ARC
    g, r, metal = knob_metal()
    p = value_of(pct, bipolar)
    angle = a["start"] + a["span"] * pct
    rest = a["start"] + (a["span"] / 2 if bipolar else 0)
    ux, uy = math.cos(math.radians(angle)), math.sin(math.radians(angle))
    cv = g.canvas()
    if lit:
        halo(cv, r - k["radius"] + 1, p, theme.HALO["width"], 1 - smooth(47, 53.5, r))
    # scale, groove, value arc
    for i in range(11):
        t = math.radians(a["start"] + a["span"] * i / 10)
        r2 = 53.5 if i % 5 == 0 else 52.0
        d = art.sd_segment(cv, 49.5 * math.cos(t), 49.5 * math.sin(t), r2 * math.cos(t), r2 * math.sin(t))
        cv.over(hexrgb(a["tick_rgb"]), edge(d - 0.55) * a["tick"])
    cv.over(hexrgb(a["groove"]), edge(art.sd_arc(cv, 0, 0, a["radius"], a["start"], a["start"] + a["span"]) - a["width"] - 0.6) * 0.75)
    if abs(angle - rest) > 0.5:
        d = art.sd_arc(cv, 0, 0, a["radius"], min(rest, angle), max(rest, angle))
        rgb = hexrgb(theme.FAMILY_RGB[fam])
        cv.over(rgb, np.exp(-(d / 2.4) ** 2) * 0.55)
        cv.over(rgb + (1 - rgb) * 0.3, edge(d - a["width"]))
    # contact shadow, metal, notch
    shadow = np.exp(-(np.clip(np.hypot(g.x, g.y - 2.2) - k["radius"] + 1.5, 0, None) / 1.8) ** 2)
    cv.over(np.zeros(3, np.float32), shadow * 0.6 * smooth(-20, 15, g.y))
    r1, r2, w = k["notch"]
    d = art.sd_segment(cv, r1 * ux, r1 * uy, r2 * ux, r2 * uy)
    rgb = metal * (1 - 0.75 * np.clip(1.4 - (d - w) / 0.5, 0, 1) * (d < w + 1))[..., None]
    if lit:
        rgb = rgb + (np.exp(-(d / 3.2) ** 2) * 0.8)[..., None] * hexrgb(k["notch_glow"])
    cv.over(mix(expose(rgb), hexrgb(k["notch_rgb"]), edge(d - w)), edge(r - k["radius"]))
    return g.rows(cv)


# --------------------------------------------------------------------------------------------
# Fader
# --------------------------------------------------------------------------------------------
@functools.lru_cache(None)
def fader_grid():
    return Grid(art.FADER_W, art.FADER_H)


def fader_frame(pct, bipolar, fam, lit=True):
    f, g = theme.FADER, fader_grid()
    cv = g.canvas()
    cw, ch, cr = f["cap"]
    half = art.FADER_W / 2
    x0, x1 = -half + cw / 2 + 5, half - cw / 2 - 5
    xc = x0 + (x1 - x0) * pct
    # track: a dark slot with a lit lower lip
    track = art.sd_rrect(cv, -half + 6, -6, art.FADER_W - 12, 12, 6)
    cv.over(hexrgb(f["track"]), edge(track) * 0.8)
    cv.over(hexrgb(theme.LINE), edge(np.abs(track) - 0.5) * (0.22 + 0.25 * smooth(-4, 6, g.y)))
    lo, hi = (min(xc, 0), max(xc, 0)) if bipolar else (-half + 6, xc)
    if hi - lo > 0.5:
        A = hexrgb(theme.FAMILY_RGB[fam])
        fill = art.sd_rrect(cv, lo, -4, max(hi - lo, 1), 8, 4)
        t = np.clip((g.x + half) / art.FADER_W, 0, 1)[..., None]
        shade = (1.12 - 0.3 * np.abs(g.y + 1) / 4)[..., None]
        cv.over(A, np.exp(-(np.clip(fill, 0, None) / 3.0) ** 2) * 0.35)
        cv.over(np.clip(A * (0.5 + 0.5 * t) * shade, 0, 1), edge(fill))
    # cap: brushed metal, rounded edges, a grip dip and the white line
    cap = art.sd_rrect(cv, xc - cw / 2, -ch / 2, cw, ch, cr)
    if lit:
        halo(cv, cap + 1, value_of(pct, bipolar), theme.HALO["fader"], 1 - smooth(3.0, 5.0, cap))
    tint = hexrgb(f["cap_rgb"])
    dx = g.x - xc
    height = 3.0 * smooth(0, 4.5, -cap) - 1.6 * np.exp(-(dx / 4.5) ** 2)
    brushed = np.random.RandomState(3).rand(art.FADER_H * SS).astype(np.float32)[:, None] - 0.5
    rgb = studio(height, 0.16) * tint * 1.5 + tint * (0.20 - 0.10 * g.y / ch + brushed * 0.05)[..., None]
    line = art.sd_segment(cv, xc, -ch / 2 + 8, xc, ch / 2 - 8)
    cv.over(mix(expose(rgb), hexrgb(f["line_rgb"]), edge(line - 1.1)), edge(cap))
    return g.rows(cv)


# --------------------------------------------------------------------------------------------
# Film strips
# --------------------------------------------------------------------------------------------
def render_strip(path, frame, bipolar, fam, dim):
    """dim = the module is off: no halo, grey."""
    n = art.FRAMES
    first = frame(0.0, bipolar, fam, not dim)   # fills the metal's cache before the threads start
    with ThreadPoolExecutor(min(8, os.cpu_count() or 1)) as pool:
        rest = list(pool.map(lambda i: frame(i / (n - 1), bipolar, fam, not dim), range(1, n)))
    strip = np.concatenate([first] + rest, axis=0)
    art.write_png(path, art.dim_rows(strip) if dim else strip, art.STRIP_NEAR)


def render_knob(path, bipolar, fam, dim=False):
    render_strip(path, knob_frame, bipolar, "level" if dim else fam, dim)


def render_fader(path, bipolar, fam, dim=False):
    render_strip(path, fader_frame, bipolar, "level" if dim else fam, dim)
