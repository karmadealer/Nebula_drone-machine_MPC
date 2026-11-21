"""skin_codec.py - small PNG and JPEG writers for Nebula's skin artwork (standard library + numpy).

Written for Nebula 1.12.3 to make the skin light without changing how it looks:

  write_png(path, rgba)          lossless. Picks the smallest of: no filter, adaptive per-row filters
                                 (None / Sub / Up / Average / Paeth, minimum-sum heuristic), and an
                                 exact palette (colour type 3 + tRNS) when the image has <= 256 colours.
                                 Opaque images are stored as RGB (colour type 2).
  write_png(path, rgba, near=d)  near-lossless, for the knob and fader film strips: Up-filter residuals
                                 rounded to multiples of 2d+1, so every channel of every pixel is within
                                 d / 255 of the original (d = 2: under 1 %, invisible). Fully transparent
                                 pixels and alpha 0 / 255 stay exact, so edges and transparency do not move.
                                 About a third smaller than lossless on these strips.
  write_jpeg(path, rgb, q)       baseline JFIF, 4:4:4 (no chroma subsampling, so thin violet lines and the
                                 logo stay sharp), standard Huffman tables. For the opaque page backgrounds;
                                 the MPC skin format accepts PNG or JPEG for Image entries
                                 (docs/ui-reference.md 1.6). Quality 90 is about 4 x smaller than PNG and
                                 not visibly different from it.

Every decoder reads these files: they are ordinary PNG / JPEG streams.
"""
import struct
import zlib

import numpy as np


# --------------------------------------------------------------------------------------------
# PNG
# --------------------------------------------------------------------------------------------
def _chunk(tag, data):
    c = struct.pack(">I", len(data)) + tag + data
    return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)


def _deflate(raw):
    co = zlib.compressobj(9, zlib.DEFLATED, 15, 9)
    return co.compress(raw) + co.flush()


def _adaptive(x, bpp):
    """x (h, n) uint8 scanlines -> (h, 1 + n) filtered with the best filter per row."""
    x = x.astype(np.int16)
    a = np.zeros_like(x)
    a[:, bpp:] = x[:, :-bpp]
    b = np.zeros_like(x)
    b[1:] = x[:-1]
    c = np.zeros_like(x)
    c[1:, bpp:] = x[:-1, :-bpp]
    p = a + b - c
    pa, pb, pc = np.abs(p - a), np.abs(p - b), np.abs(p - c)
    paeth = np.where((pa <= pb) & (pa <= pc), a, np.where(pb <= pc, b, c))
    cands = [((x - pred) & 255).astype(np.uint8) for pred in (0, a, b, (a + b) >> 1, paeth)]
    score = np.stack([np.abs(cd.astype(np.int8).astype(np.int32)).sum(1) for cd in cands])
    best = score.argmin(0)
    out = np.empty((x.shape[0], x.shape[1] + 1), np.uint8)
    out[:, 0] = best
    for f, cd in enumerate(cands):
        m = best == f
        out[m, 1:] = cd[m]
    return out


def _near_lossless_up(x, exact, d):
    """Up-filter residuals quantised to multiples of 2d+1 (closed loop, |error| <= d); exact samples kept."""
    step = 2 * d + 1
    x = x.astype(np.int32)
    rec = np.empty_like(x)
    prev = np.zeros(x.shape[1], np.int32)
    for y in range(x.shape[0]):
        r = x[y] - prev
        cur = prev + np.where(exact[y], r, np.round(r / step).astype(np.int32) * step)
        bad = (cur > 255) | (cur < 0)
        cur[bad] = x[y][bad]
        rec[y] = cur
        prev = cur
    up = np.vstack([np.zeros((1, x.shape[1]), np.int32), rec[:-1]])
    out = np.empty((x.shape[0], x.shape[1] + 1), np.uint8)
    out[:, 0] = 2
    out[:, 1:] = (rec - up) & 255
    return out


def png_bytes(rgba, near=0):
    """rgba (h, w, 4) uint8 -> PNG file bytes (see module docstring)."""
    h, w = rgba.shape[:2]
    head = b"\x89PNG\r\n\x1a\n"
    opaque = bool((rgba[..., 3] == 255).all())
    ct, px = (2, rgba[..., :3]) if opaque else (6, rgba)
    bpp = px.shape[2]
    lines = np.ascontiguousarray(px).reshape(h, w * bpp)
    ihdr = lambda colour_type: _chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, colour_type, 0, 0, 0))
    if near:
        exact = np.zeros(px.shape, bool)
        if not opaque:
            transparent = rgba[..., 3] == 0
            exact[..., 3] = transparent | (rgba[..., 3] == 255)
            exact[..., :3] = transparent[..., None]
        z = _deflate(_near_lossless_up(lines, exact.reshape(h, -1), near).tobytes())
        return head + ihdr(ct) + _chunk(b"IDAT", z) + _chunk(b"IEND", b"")
    cands = []
    plain = np.concatenate([np.zeros((h, 1), np.uint8), lines], 1)
    for raw in (plain, _adaptive(lines, bpp)):
        cands.append(head + ihdr(ct) + _chunk(b"IDAT", _deflate(raw.tobytes())) + _chunk(b"IEND", b""))
    keys = np.ascontiguousarray(rgba).reshape(-1, 4).view(np.uint32).ravel()
    uniq, inv = np.unique(keys, return_inverse=True)
    if len(uniq) <= 256:
        pal = uniq.view(np.uint8).reshape(-1, 4)
        order = np.argsort(pal[:, 3] == 255, kind="stable")     # translucent entries first: short tRNS
        remap = np.empty_like(order)
        remap[order] = np.arange(len(order))
        pal = pal[order]
        idx = remap[inv].reshape(h, w).astype(np.uint8)
        s = head + ihdr(3) + _chunk(b"PLTE", pal[:, :3].tobytes())
        n_trns = int(np.count_nonzero(pal[:, 3] < 255))
        if n_trns:
            s += _chunk(b"tRNS", pal[:n_trns, 3].tobytes())
        raw = np.concatenate([np.zeros((h, 1), np.uint8), idx], 1)
        for r in (raw, _adaptive(idx, 1)):
            cands.append(s + _chunk(b"IDAT", _deflate(r.tobytes())) + _chunk(b"IEND", b""))
    return min(cands, key=len)


def write_png(path, rgba, near=0):
    with open(path, "wb") as f:
        f.write(png_bytes(rgba, near))


# --------------------------------------------------------------------------------------------
# JPEG (baseline, 4:4:4, standard tables from ITU-T T.81 Annex K)
# --------------------------------------------------------------------------------------------
_ZIGZAG = np.array([0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,
                    7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31,
                    39, 46, 53, 60, 61, 54, 47, 55, 62, 63])
_Q_LUMA = np.array([16, 11, 10, 16, 24, 40, 51, 61, 12, 12, 14, 19, 26, 58, 60, 55, 14, 13, 16, 24, 40, 57, 69, 56,
                    14, 17, 22, 29, 51, 87, 80, 62, 18, 22, 37, 56, 68, 109, 103, 77, 24, 35, 55, 64, 81, 104, 113, 92,
                    49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99])
_Q_CHROMA = np.array([17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99, 24, 26, 56, 99, 99, 99, 99, 99,
                      47, 66, 99, 99, 99, 99, 99, 99] + [99] * 32)
_DC_LUMA = ([0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0], list(range(12)))
_DC_CHROMA = ([0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0], list(range(12)))
_AC_LUMA = ([0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d], bytes.fromhex(
    "01020300041105122131410613516107227114328191a1082342b1c11552d1f02433627282090a161718191a25262728292a3435363738"
    "393a434445464748494a535455565758595a636465666768696a737475767778797a838485868788898a92939495969798999aa2a3a4a5"
    "a6a7a8a9aab2b3b4b5b6b7b8b9bac2c3c4c5c6c7c8c9cad2d3d4d5d6d7d8d9dae1e2e3e4e5e6e7e8e9eaf1f2f3f4f5f6f7f8f9fa"))
_AC_CHROMA = ([0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77], bytes.fromhex(
    "000102031104052131061241510761711322328108144291a1b1c109233352f0156272d10a162434e125f11718191a262728292a353637"
    "38393a434445464748494a535455565758595a636465666768696a737475767778797a82838485868788898a92939495969798999aa2a3"
    "a4a5a6a7a8a9aab2b3b4b5b6b7b8b9bac2c3c4c5c6c7c8c9cad2d3d4d5d6d7d8d9dae2e3e4e5e6e7e8e9eaf2f3f4f5f6f7f8f9fa"))
_DCT = np.array([[(np.sqrt(1 / 8) if k == 0 else np.sqrt(2 / 8)) * np.cos((2 * n + 1) * k * np.pi / 16) for n in range(8)]
                 for k in range(8)])


def _huff(spec):
    counts, syms = spec
    table, code, k = {}, 0, 0
    for length in range(1, 17):
        for _ in range(counts[length - 1]):
            table[syms[k]] = (code, length)
            code += 1
            k += 1
        code <<= 1
    return table


def _qtable(base, quality):
    s = 5000 / quality if quality < 50 else 200 - 2 * quality
    return np.clip((base * s + 50) // 100, 1, 255).astype(np.int32)


def _coefficients(plane, q):
    """(H, W) float plane, H and W multiples of 8 -> (blocks, 64) quantised coefficients in zigzag order."""
    hh, ww = plane.shape
    blocks = (plane - 128.0).reshape(hh // 8, 8, ww // 8, 8).transpose(0, 2, 1, 3).reshape(-1, 8, 8)
    d = np.einsum("ij,njk,lk->nil", _DCT, blocks, _DCT).reshape(-1, 64)
    return np.round(d / q).astype(np.int32)[:, _ZIGZAG]


class _BitWriter:
    def __init__(self):
        self.out = bytearray()
        self.acc = 0
        self.n = 0

    def put(self, code, length):
        self.acc = (self.acc << length) | code
        self.n += length
        while self.n >= 8:
            self.n -= 8
            byte = (self.acc >> self.n) & 0xFF
            self.out.append(byte)
            if byte == 0xFF:
                self.out.append(0)
        self.acc &= (1 << self.n) - 1

    def flush(self):
        if self.n:
            self.put((1 << (8 - self.n)) - 1, 8 - self.n)


def _magnitude(v):
    n = abs(v).bit_length()
    return n, (v if v >= 0 else v + (1 << n) - 1)


def jpeg_bytes(rgb, quality=90):
    """rgb (h, w, 3) uint8 -> baseline JPEG bytes."""
    h, w = rgb.shape[:2]
    hh, ww = (h + 7) // 8 * 8, (w + 7) // 8 * 8
    p = np.pad(rgb, ((0, hh - h), (0, ww - w), (0, 0)), mode="edge").astype(np.float64)
    r, g, b = p[..., 0], p[..., 1], p[..., 2]
    planes = (0.299 * r + 0.587 * g + 0.114 * b,
              128 - 0.168736 * r - 0.331264 * g + 0.5 * b,
              128 + 0.5 * r - 0.418688 * g - 0.081312 * b)
    ql, qc = _qtable(_Q_LUMA, quality), _qtable(_Q_CHROMA, quality)
    coefs = [_coefficients(planes[0], ql).tolist(), _coefficients(planes[1], qc).tolist(), _coefficients(planes[2], qc).tolist()]
    luma, chroma = (_huff(_DC_LUMA), _huff(_AC_LUMA)), (_huff(_DC_CHROMA), _huff(_AC_CHROMA))
    tables = (luma, chroma, chroma)
    bits, pred = _BitWriter(), [0, 0, 0]
    for i in range(len(coefs[0])):
        for c in range(3):
            blk = coefs[c][i]
            dc_t, ac_t = tables[c]
            n, v = _magnitude(blk[0] - pred[c])
            pred[c] = blk[0]
            bits.put(*dc_t[n])
            if n:
                bits.put(v, n)
            last = 63
            while last > 0 and blk[last] == 0:
                last -= 1
            run = 0
            for k in range(1, last + 1):
                a = blk[k]
                if a == 0:
                    run += 1
                    continue
                while run > 15:
                    bits.put(*ac_t[0xF0])
                    run -= 16
                n, v = _magnitude(a)
                bits.put(*ac_t[(run << 4) | n])
                bits.put(v, n)
                run = 0
            if last < 63:
                bits.put(*ac_t[0x00])
    bits.flush()

    def seg(marker, data):
        return struct.pack(">BBH", 0xFF, marker, len(data) + 2) + data

    def dht(cls, ident, spec):
        return bytes([(cls << 4) | ident]) + bytes(spec[0]) + bytes(spec[1])

    s = b"\xff\xd8" + seg(0xE0, b"JFIF\x00\x01\x01\x00\x00\x01\x00\x01\x00\x00")
    s += seg(0xDB, b"\x00" + bytes(ql[_ZIGZAG].tolist()) + b"\x01" + bytes(qc[_ZIGZAG].tolist()))
    s += seg(0xC0, struct.pack(">BHHB", 8, h, w, 3) + bytes([1, 0x11, 0, 2, 0x11, 1, 3, 0x11, 1]))
    s += seg(0xC4, dht(0, 0, _DC_LUMA) + dht(1, 0, _AC_LUMA) + dht(0, 1, _DC_CHROMA) + dht(1, 1, _AC_CHROMA))
    s += seg(0xDA, bytes([3, 1, 0x00, 2, 0x11, 3, 0x11, 0, 63, 0]))
    return s + bytes(bits.out) + b"\xff\xd9"


def write_jpeg(path, rgb, quality=90):
    with open(path, "wb") as f:
        f.write(jpeg_bytes(rgb, quality))
