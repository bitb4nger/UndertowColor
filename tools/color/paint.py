"""Undertow Color: a small painting kit for the 128x128 screens.

Pictures are painted straight in the game's 16 palette indices (src/color/pack.h),
woodcut style: flat colour, gradients cut as engraved lines or ordered dither
between neighbours in a ramp, ink outlines. numpy and Pillow only.
"""
import math
import numpy as np
from PIL import Image, ImageDraw

W = H = 128

# palette indices, as pack.h
INK, NAVY, SEA, SHALLOW, AZURE, GRASS, MEADOW, EARTH, SAND, PAPER, STONE, SLATE, CRIMSON, WINE, GOLD, MOSS = range(16)
RGB565 = [0x1083, 0x1928, 0x2AB0, 0x54B6, 0x5CFC, 0x3B66, 0x8549, 0x6A25, 0xCCCB, 0xEF17, 0x8C73, 0x4A2A, 0xB1C5, 0x58E5, 0xEDA8, 0x2205]
RGB = [(((c >> 11) & 31) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31) for c in RGB565]

BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], float) / 16 + 1 / 32
# engraved lines: the threshold rises row by row, so a fade is cut as horizontal strokes
LINES = np.array([[0, 2, 0, 2], [8, 10, 8, 10], [4, 6, 4, 6], [12, 14, 12, 14]], float) / 16 + 1 / 32

YY, XX = np.mgrid[0:H, 0:W].astype(float)


class Pic:
    def __init__(self, c=INK):
        self.a = np.full((H, W), c, np.uint8)

    # ---- filling
    def fill(self, mask, c):
        self.a[mask] = c

    def ramp(self, mask, t, ramp, pattern="bayer", shift=(0, 0)):
        """Colour mask from a ramp (list of indices) by t (0..1, an array or a number)."""
        t = np.broadcast_to(np.asarray(t, float), (H, W))
        v = np.clip(t, 0, 1) * (len(ramp) - 1)
        lo = np.floor(v).astype(int)
        lo = np.minimum(lo, len(ramp) - 2) if len(ramp) > 1 else lo * 0
        f = v - lo
        m = BAYER if pattern == "bayer" else LINES
        th = np.roll(np.roll(np.tile(m, (H // 4, W // 4)), shift[0], 0), shift[1], 1)
        idx = lo + (f > th)
        r = np.array(ramp)
        self.a[mask] = r[np.clip(idx, 0, len(ramp) - 1)][mask]

    def hatch(self, mask, c, every=3, phase=0, dash=None, slope=0.0):
        """Engraved strokes across mask: every `every` rows (sloped), optionally dashed."""
        y = YY + XX * slope
        m = mask & (((y + phase).astype(int) % every) == 0)
        if dash:
            on, off = dash
            m &= ((XX + (YY // every) * 3).astype(int) % (on + off)) < on
        self.a[m] = c

    def checker(self, mask, c, phase=0):
        self.a[mask & (((XX + YY + phase).astype(int) & 1) == 0)] = c

    def px(self, x, y, c):
        if 0 <= x < W and 0 <= y < H:
            self.a[int(y), int(x)] = c

    def hline(self, x, y, w, c):
        for i in range(w):
            self.px(x + i, y, c)

    def vline(self, x, y, h, c):
        for i in range(h):
            self.px(x, y + i, c)

    def rect(self, x, y, w, h, c):
        self.a[max(0, y):max(0, y + h), max(0, x):max(0, x + w)] = c

    def frame(self, x, y, w, h, c):
        self.hline(x, y, w, c); self.hline(x, y + h - 1, w, c)
        self.vline(x, y, h, c); self.vline(x + w - 1, y, h, c)

    def line(self, x0, y0, x1, y1, c, width=1):
        m = poly_line([(x0, y0), (x1, y1)], width)
        self.a[m] = c

    def outline(self, mask, c, diag=False):
        """c around mask, outside it."""
        self.a[grow(mask, diag) & ~mask] = c

    def shadow(self, mask, c, dx=1, dy=1):
        self.a[shift(mask, dx, dy) & ~mask] = c

    def paste(self, other, mask):
        self.a[mask] = other.a[mask]

    def remap(self, mask, table):
        t = np.array(table, np.uint8)
        self.a[mask] = t[self.a[mask]]

    # ---- out
    def image(self, scale=1):
        im = Image.fromarray(np.array(RGB, np.uint8)[self.a])
        return im.resize((W * scale, H * scale), Image.NEAREST) if scale > 1 else im

    def packed(self):
        """4 bpp rows of 64 bytes, the even pixel in the low nibble (CHGfx)."""
        a = self.a.astype(np.uint8)
        return (a[:, 0::2] | (a[:, 1::2] << 4)).tobytes()


# ---- masks
def shift(m, dx, dy):
    o = np.zeros_like(m)
    ys = slice(max(0, dy), H + min(0, dy)); yd = slice(max(0, -dy), H + min(0, -dy))
    xs = slice(max(0, dx), W + min(0, dx)); xd = slice(max(0, -dx), W + min(0, -dx))
    o[ys, xs] = m[yd, xd]
    return o


def grow(m, diag=False):
    o = m | shift(m, 1, 0) | shift(m, -1, 0) | shift(m, 0, 1) | shift(m, 0, -1)
    if diag:
        o |= shift(m, 1, 1) | shift(m, -1, 1) | shift(m, 1, -1) | shift(m, -1, -1)
    return o


def shrink(m):
    return ~grow(~m)


def edge(m):
    return m & ~shrink(m)


def circle(cx, cy, r):
    return (XX + 0.5 - cx) ** 2 + (YY + 0.5 - cy) ** 2 <= r * r


def ellipse(cx, cy, rx, ry):
    return ((XX + 0.5 - cx) / rx) ** 2 + ((YY + 0.5 - cy) / ry) ** 2 <= 1


def box(x, y, w, h):
    return (XX >= x) & (XX < x + w) & (YY >= y) & (YY < y + h)


def _draw(fn):
    im = Image.new("1", (W, H), 0)
    fn(ImageDraw.Draw(im))
    return np.array(im, bool)


def poly(pts):
    return _draw(lambda d: d.polygon([tuple(p) for p in pts], fill=1, outline=1))


def poly_line(pts, width=1):
    return _draw(lambda d: d.line([tuple(p) for p in pts], fill=1, width=width))


def below(f):
    """Pixels on or below the curve y = f(x) (f: array of 128 heights)."""
    f = np.asarray(f, float)
    return YY >= f[None, :]


def noise1(n, seed, octaves=4, scale=24.0):
    """Smooth 1-D value noise, -1..1, length n."""
    rng = np.random.default_rng(seed)
    out = np.zeros(n)
    amp, tot, s = 1.0, 0.0, scale
    for _ in range(octaves):
        k = int(n / s) + 3
        pts = rng.uniform(-1, 1, k)
        x = np.arange(n) / s
        i = np.floor(x).astype(int)
        f = x - i
        f = f * f * (3 - 2 * f)
        out += amp * (pts[i] * (1 - f) + pts[i + 1] * f)
        tot += amp
        amp *= 0.5
        s /= 2
    return out / tot


def noise2(seed, scale=16.0, octaves=3):
    rng = np.random.default_rng(seed)
    out = np.zeros((H, W))
    amp, tot, s = 1.0, 0.0, scale
    for _ in range(octaves):
        k = int(W / s) + 3
        g = rng.uniform(-1, 1, (k, k))
        y = YY / s; x = XX / s
        iy = np.floor(y).astype(int); ix = np.floor(x).astype(int)
        fy = y - iy; fx = x - ix
        fy = fy * fy * (3 - 2 * fy); fx = fx * fx * (3 - 2 * fx)
        a = g[iy, ix] * (1 - fx) + g[iy, ix + 1] * fx
        b = g[iy + 1, ix] * (1 - fx) + g[iy + 1, ix + 1] * fx
        out += amp * (a * (1 - fy) + b * fy)
        tot += amp; amp *= 0.5; s /= 2
    return out / tot


# ---- lettering
def bitmap(rows):
    return np.array([[ch == "#" for ch in r] for r in rows], bool)


def place(bm, x, y):
    m = np.zeros((H, W), bool)
    h, w = bm.shape
    for j in range(h):
        for i in range(w):
            if bm[j, i] and 0 <= x + i < W and 0 <= y + j < H:
                m[y + j, x + i] = True
    return m


class Font:
    def __init__(self, glyphs, height, space=1, blank=3):
        self.g = {k: bitmap(v) for k, v in glyphs.items()}
        self.h, self.space, self.blank = height, space, blank

    def width(self, s, space=None):
        sp = self.space if space is None else space
        w = 0
        for ch in s:
            w += (self.g[ch].shape[1] if ch in self.g else self.blank) + sp
        return w - sp if s else 0

    def mask(self, s, x, y, space=None):
        sp = self.space if space is None else space
        m = np.zeros((H, W), bool)
        for ch in s:
            if ch in self.g:
                m |= place(self.g[ch], x, y)
                x += self.g[ch].shape[1] + sp
            else:
                x += self.blank + sp
        return m

    def masks(self, s, x, y, space=None):
        """One mask per letter (for colouring letters apart)."""
        sp = self.space if space is None else space
        out = []
        for ch in s:
            if ch in self.g:
                out.append(place(self.g[ch], x, y))
                x += self.g[ch].shape[1] + sp
            else:
                x += self.blank + sp
        return out


def lettering(p, m, y0, h, face, outline=INK, shadow=INK, depth=0, side=EARTH, glint=None, pattern="bayer"):
    """A title: drop shadow, extrusion, ink outline, a face graded top to bottom."""
    if depth:
        ext = np.zeros_like(m)
        for d in range(1, depth + 1):
            ext |= shift(m, d, d)
        p.fill(shift(grow(ext | m, True), 1, 1) & ~m, shadow)
        p.fill(grow(ext | m, True) & ~m, outline)
        p.fill(ext & ~m, side)
    else:
        p.fill(shift(grow(m, True), 1, 1), shadow)
        p.fill(grow(m, True), outline)
    t = (YY - y0) / max(1, h - 1)
    p.ramp(m, t, face, pattern)
    if glint:
        top = m & ~shift(m, 0, 1)
        lit = top & ~shift(m, 1, 0)
        p.fill(lit, glint)
