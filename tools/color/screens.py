"""Undertow Color: the painted screens -- the title, a card for each chapter,
victory, defeat and the record -- and the box art for the SD menu.

    python tools/color/screens.py            writes tools/color/out/*.png (1x and 4x previews)
                                             and tools/color/pages.bin (what patch_dat.py puts on the card)

The text the game draws over them (PRESS A, the choices, the numbers) is in
src/color/Screens.h; the free areas here are kept for it.
"""
import math
import pathlib
import numpy as np
from paint import *
from fonts import LOGO, BOLD, SMALL

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "out"

FACE_GOLD = [PAPER, GOLD, GOLD, SAND, EARTH]
FACE_BONE = [PAPER, PAPER, SAND, STONE]
FACE_RED = [GOLD, CRIMSON, CRIMSON, WINE]


# ============================================================ scenery
def sky(p, top, bottom, ramp, pattern="lines", mask=None):
    m = box(0, 0, W, H) if mask is None else mask
    p.ramp(m, (YY - top) / max(1, bottom - top), ramp, pattern)


def stars(p, seed, ymax, n=40, mask=None):
    rng = np.random.default_rng(seed)
    for _ in range(n):
        x, y = rng.integers(0, W), rng.integers(0, ymax)
        if mask is None or mask[y, x]:
            p.px(x, y, PAPER if rng.random() < 0.3 else STONE)


def moon(p, cx, cy, r, crescent=0.0, halo=True):
    if halo:
        for k, c in ((r + 9, SEA), (r + 5, SHALLOW)):
            ring = circle(cx, cy, k) & ~circle(cx, cy, k - 1)
            p.checker(ring, c)
    d = circle(cx, cy, r)
    p.ramp(d, (XX - (cx - r)) / (2 * r) * 0.6 + (YY - (cy - r)) / (2 * r) * 0.4, [PAPER, PAPER, SAND, STONE], "bayer")
    # a few seas on its face
    p.checker(d & circle(cx + r * 0.25, cy - r * 0.15, r * 0.3), SAND)
    p.checker(d & circle(cx - r * 0.3, cy + r * 0.35, r * 0.22), SAND)
    if crescent:
        p.fill(d & circle(cx - r * crescent, cy - r * 0.2, r * 0.95), p.a[int(cy), 2])


def sun_rays(p, cx, cy, n, c, mask, width=0.06, phase=0.0):
    ang = np.arctan2(YY - cy, XX - cx)
    m = mask & ((np.mod(ang / (2 * math.pi) * n + phase, 1.0)) < width * n)
    p.fill(m, c)


def clouds(p, seed, y, h, body, lit, dark, n=5, xs=None):
    rng = np.random.default_rng(seed)
    m = np.zeros((H, W), bool)
    for i in range(n):
        cx = xs[i] if xs else rng.uniform(-10, 138)
        cy = y + rng.uniform(0, h)
        rx, ry = rng.uniform(14, 30), rng.uniform(3, 6)
        m |= ellipse(cx, cy, rx, ry)
        m |= ellipse(cx + rx * 0.4, cy - ry * 0.6, rx * 0.5, ry * 0.9)
    p.fill(m, body)
    p.fill(m & ~shift(m, 0, 2), lit)
    p.hatch(m & shift(m, 0, -3) & ~shift(m, 0, -5), dark, every=2, dash=(5, 2))
    return m


def ridge(p, seed, base, amp, body, top=None, hatch=None, scale=30.0, rough=4):
    f = base + amp * noise1(W, seed, rough, scale)
    m = below(f)
    p.fill(m, body)
    if top is not None:
        p.fill(m & ~shift(m, 0, 1), top)
    if hatch is not None:
        p.hatch(m & ~shrink(shrink(m)) | (m & below(f + 3) & ~below(f + 5)), hatch, every=2, dash=(3, 3))
    return m, f


def water(p, y0, ramp, lit, seed=1, dash=(6, 5), every=3, y1=H):
    m = box(0, y0, W, y1 - y0)
    p.ramp(m, (YY - y0) / max(1, y1 - y0), ramp, "lines")
    rng = np.random.default_rng(seed)
    for y in range(y0 + 1, y1, every):
        x = rng.integers(-8, 4)
        span = 2 + (y - y0) // 6
        while x < W:
            p.hline(x, y, span, lit)
            x += span + rng.integers(dash[1], dash[0] + dash[1] + (y - y0) // 4)
    return m


def reflection(p, cx, y0, y1, c, w0=3, w1=14):
    for y in range(y0, y1, 2):
        t = (y - y0) / max(1, y1 - y0)
        w = int(w0 + (w1 - w0) * t)
        o = int(3 * math.sin(y * 0.9))
        p.hline(int(cx - w / 2) + o, y, w, c)


def pine(p, x, base, h, c, w=None):
    w = w or h * 0.55
    pts = []
    tiers = max(2, int(h / 6))
    m = np.zeros((H, W), bool)
    for k in range(tiers):
        ty = base - h + k * h / tiers
        bw = w * (k + 1) / tiers
        m |= poly([(x, ty - 2), (x - bw / 2, ty + h / tiers + 2), (x + bw / 2, ty + h / tiers + 2)])
    m |= box(int(x) - 1, int(base) - 2, 2, 4)
    p.fill(m, c)
    return m


def forest(p, seed, base, hmin, hmax, c, lit=None, step=7, x0=-4, x1=132):
    rng = np.random.default_rng(seed)
    m = np.zeros((H, W), bool)
    x = x0
    while x < x1:
        h = rng.uniform(hmin, hmax)
        m |= pine(p, x, base + rng.uniform(-2, 2), h, c)
        x += step * rng.uniform(0.6, 1.2)
    p.fill(box(0, int(base), W, 3) & ~m, c)
    if lit is not None:
        p.fill(m & ~shift(m, 1, 0) & ~shift(m, 0, 1) & (((XX + YY).astype(int) % 2) == 0), lit)
    return m


def oak(p, x, base, r, body, lit, dark, trunk=EARTH):
    p.rect(int(x) - 1, int(base - r), 3, int(r) + 1, trunk)
    m = circle(x, base - r * 1.6, r) | circle(x - r * 0.7, base - r * 1.2, r * 0.7) | circle(x + r * 0.7, base - r * 1.2, r * 0.75)
    p.fill(m, body)
    p.checker(m & circle(x - r * 0.4, base - r * 2.0, r * 0.8), lit)
    p.hatch(m & ~circle(x - r * 0.3, base - r * 1.9, r * 1.1), dark, every=2, dash=(2, 2))
    return m


def keep(p, x, base, w, h, c, lit=None, window=GOLD, crenel=3, towers=True):
    m = box(x, base - h, w, h)
    for i in range(0, w, crenel * 2):
        m |= box(x + i, base - h - crenel, crenel, crenel)
    if towers:
        tw = max(4, w // 4)
        m |= box(x - 2, base - h - 6, tw, h + 6)
        m |= box(x + w - tw + 2, base - h - 6, tw, h + 6)
        for xx in (x - 2, x + w - tw + 2):
            for i in range(0, tw, 2):
                m |= box(xx + i, base - h - 8, 1, 2)
    p.fill(m, c)
    if lit is not None:
        p.fill(m & ~shift(m, -1, 0), lit)
    if window is not None:                      # arrow slits, staggered, and the door
        for k, wx in enumerate(range(x + 4, x + w - 3, 6)):
            p.rect(wx, base - h + 4 + (k % 2) * 5, 1, 3, window)
        p.rect(x + w // 2 - 2, base - 6, 4, 6, INK)
    return m


def house(p, x, base, w, h, wall, roof, window=GOLD, door=INK):
    p.rect(x, base - h, w, h, wall)
    r = poly([(x - 2, base - h), (x + w / 2, base - h - min(w * 0.55, 12)), (x + w + 1, base - h)])
    p.fill(r, roof)
    p.hatch(r, INK, every=2, dash=(2, 2))
    if window is not None:
        p.rect(x + 2, base - h + 3, 2, 2, window)
    p.rect(x + w - 4, base - 4, 2, 4, door)


def palisade(p, x0, x1, base, h, body, lit, dark=INK):
    m = np.zeros((H, W), bool)
    for x in range(x0, x1, 4):
        hh = h + (x * 7 % 5) - 2
        m |= poly([(x, base), (x, base - hh), (x + 1.5, base - hh - 3), (x + 3, base - hh), (x + 3, base)])
    p.fill(m, body)
    p.fill(m & ~shift(m, 1, 0), lit)
    p.fill(m & ~shift(m, -1, 0), dark)
    p.rect(x0, base - h // 2, x1 - x0, 2, dark)
    return m


def ship(p, cx, waterline, s, hull, sail, sail_lit, mast=EARTH, flag=CRIMSON):
    hm = poly([(cx - 22 * s, waterline - 8 * s), (cx + 26 * s, waterline - 9 * s), (cx + 18 * s, waterline + 2),
               (cx - 16 * s, waterline + 2)])
    p.fill(hm, hull)
    p.hatch(hm, INK, every=2)
    p.hline(int(cx - 22 * s), int(waterline - 8 * s), int(48 * s), SAND)
    for mx, mh, sw in ((cx - 6 * s, 40 * s, 15 * s), (cx + 10 * s, 32 * s, 12 * s)):
        p.rect(int(mx), int(waterline - 8 * s - mh), 1, int(mh), mast)
        for k in range(2):
            top = waterline - 8 * s - mh + 3 + k * mh * 0.45
            sm = poly([(mx - sw / 2, top), (mx + sw / 2, top), (mx + sw / 2 + 2, top + mh * 0.38), (mx - sw / 2 + 2, top + mh * 0.38)])
            p.fill(sm, sail)
            p.fill(sm & ~shift(sm, 1, 0), sail_lit)
        p.rect(int(mx), int(waterline - 8 * s - mh - 4), 5, 3, flag)
    return hm


def bell(p, cx, top, s, body=GOLD, lit=PAPER, dark=EARTH):
    pts = [(cx - 4 * s, top + 2 * s), (cx + 4 * s, top + 2 * s), (cx + 6 * s, top + 10 * s), (cx + 9 * s, top + 15 * s),
           (cx - 9 * s, top + 15 * s), (cx - 6 * s, top + 10 * s)]
    m = poly(pts) | ellipse(cx, top + 2.5 * s, 4.5 * s, 2.5 * s)
    p.ramp(m, (XX - (cx - 9 * s)) / (18 * s), [lit, body, body, dark, INK], "bayer")
    p.fill(box(int(cx - 9 * s), int(top + 15 * s) - 1, int(18 * s) + 1, 2) & m, dark)
    p.fill(circle(cx, top + 16 * s, 2 * s), dark)
    p.outline(m, INK)
    return m


def portal(p, cx, cy, rx, ry, ramp=(INK, WINE, CRIMSON, GOLD, PAPER)):
    d = np.sqrt(((XX + 0.5 - cx) / rx) ** 2 + ((YY + 0.5 - cy) / ry) ** 2)
    glow = d < 2.2
    p.ramp(glow & (d >= 1), 1 - (d - 1) / 1.2, list(ramp[:3]), "bayer")
    rim = (d < 1) & (d > 0.75)
    p.ramp(rim, 1 - (d - 0.75) / 0.25, list(ramp[1:]), "bayer")
    inner = d <= 0.75
    ang = np.arctan2(YY - cy, XX - cx)
    swirl = np.mod(ang * 3 / math.pi + d * 6, 2) < 0.6
    p.fill(inner, INK)
    p.fill(inner & swirl & (d > 0.2), WINE)
    p.fill(inner & swirl & (d > 0.5), CRIMSON)


def rain(p, mask, c, seed=3, n=140, length=5):
    rng = np.random.default_rng(seed)
    for _ in range(n):
        x, y = rng.integers(-10, W), rng.integers(0, H)
        for k in range(length):
            if 0 <= x + k // 2 < W and 0 <= y + k < H and mask[y + k, x + k // 2]:
                p.px(x + k // 2, y + k, c)


def dead_tree(p, x, base, h, c, seed=0):
    rng = np.random.default_rng(seed)
    p.line(x, base, x + rng.integers(-2, 3), base - h, c, 2)
    for k in range(4):
        y = base - h * (0.4 + 0.15 * k)
        d = (-1) ** k
        p.line(x, y, x + d * rng.integers(4, 9), y - rng.integers(3, 7), c, 1)


def fog(p, y, h, c, phase=0):
    m = box(0, y, W, h)
    p.fill(m & (((XX + 2 * YY + phase).astype(int) % 4) == 0), c)


def vignette(p, c=INK, r=78):
    d = np.sqrt((XX - 63.5) ** 2 + (YY - 63.5) ** 2)
    p.checker((d > r) & (d <= r + 6), c)
    p.fill(d > r + 6, c)


def border(p, c=EARTH, lit=SAND):
    p.frame(0, 0, W, H, INK)
    p.frame(1, 1, W - 2, H - 2, c)
    p.hline(2, 2, W - 4, lit)


# ============================================================ boards and labels
def plank(p, x, y, w, h, body=EARTH, lit=SAND, ink=INK):
    p.rect(x - 1, y - 1, w + 2, h + 2, ink)
    p.rect(x, y, w, h, body)
    p.hline(x, y, w, lit)
    p.hatch(box(x, y + 2, w, h - 3), INK, every=3, phase=y + 1, dash=(4, 7))
    p.px(x + 1, y + h - 2, lit); p.px(x + w - 2, y + h - 2, lit)


def small_text(p, s, x, y, c, shadow=INK):
    m = SMALL.mask(s, x, y)
    if shadow is not None:
        p.fill(shift(m, 1, 1) & ~m, shadow)
    p.fill(m, c)
    return SMALL.width(s)


def small_centre(p, s, cx, y, c, shadow=INK):
    return small_text(p, s, cx - SMALL.width(s) // 2, y, c, shadow)


def bold_title(p, s, cx, y, face=FACE_GOLD, depth=0, side=EARTH, space=2):
    w = BOLD.width(s, space)
    if w > 120:
        space = 1
        w = BOLD.width(s, space)
    x = cx - w // 2
    m = BOLD.mask(s, x, y, space)
    lettering(p, m, y, 7, face, depth=depth, side=side, glint=PAPER)
    return m


# ============================================================ the title
def logo(p, y=7, cx=64, face=FACE_GOLD, side=WINE):
    s = "UNDERTOW"
    w = LOGO.width(s)
    x = cx - w // 2
    m = LOGO.mask(s, x, y)
    lettering(p, m, y, 14, face, depth=2, side=side, glint=PAPER)
    return m


def colour_word(p, y, cx=64, s="COLOR", big=True):
    """COLOR, each letter its own colour; doubled (the one big word) unless big=False."""
    cols = [(CRIMSON, WINE), (GOLD, EARTH), (MEADOW, GRASS), (AZURE, SEA), (PAPER, SAND)]
    k = 2 if big else 1
    sp = 1
    w = BOLD.width(s, sp) * k
    x = cx - w // 2
    ms = []
    for ch in s:
        g = BOLD.g[ch]
        g2 = np.kron(g, np.ones((k, k), bool))
        ms.append(place(g2, x, y))
        x += (g.shape[1] + sp) * k
    allm = np.zeros((H, W), bool)
    for m in ms:
        allm |= m
    ext = shift(allm, 1, 1) | shift(allm, 2, 2) if big else shift(allm, 1, 1)
    p.fill(shift(grow(allm | ext, True), 1, 1), INK)
    p.fill(grow(allm | ext, True), INK)
    for m, (a, b) in zip(ms, cols):
        e = (shift(m, 1, 1) | (shift(m, 2, 2) if big else False)) & ~allm
        p.fill(e, b)
        p.ramp(m, (YY - y) / (7 * k - 1), [PAPER, a, a, b] if big else [a, a, b], "bayer")
        p.fill(m & ~shift(m, 0, 1) & ~shift(m, 1, 0), PAPER)
    return allm


def whirlpool(p, cx, cy, rx, ry, rings=(SHALLOW, AZURE), body=SEA, n=7):
    d = np.sqrt(((XX + 0.5 - cx) / rx) ** 2 + ((YY + 0.5 - cy) / ry) ** 2)
    ang = np.arctan2((YY - cy) / ry, (XX - cx) / rx)
    spiral = np.mod(d * n + ang / (2 * math.pi) * 2, 1.0)
    inside = d < 1
    p.ramp(inside, d, [INK, NAVY, body, body], "bayer")
    p.fill(inside & (spiral < 0.16) & (d > 0.18), rings[0])
    p.fill(inside & (spiral < 0.07) & (d > 0.3), rings[1])


def title():
    p = Pic(NAVY)
    sky(p, 0, 70, [INK, NAVY, NAVY, SEA, SLATE])
    stars(p, 7, 50, 50)
    moon(p, 99, 52, 13)
    clouds(p, 4, 44, 14, SLATE, STONE, INK, n=4, xs=[18, 62, 112, 140])
    # far shore: hills, the keep on its rock, pines
    ridge(p, 11, 74, 5, INK)
    hills, _ = ridge(p, 12, 78, 4, MOSS, top=GRASS)
    keep(p, 10, 76, 22, 16, INK, lit=SLATE, window=None)
    p.rect(20, 64, 1, 3, GOLD); p.rect(14, 68, 1, 2, GOLD)
    forest(p, 5, 80, 6, 13, INK, step=6, x0=36, x1=82)
    # the river, and the undertow at its heart
    water(p, 82, [NAVY, SEA, SEA, NAVY], SHALLOW, seed=3)
    reflection(p, 99, 83, 100, PAPER, 2, 10)
    whirlpool(p, 64, 98, 48, 13)
    # a sword drowned in it, hilt up
    p.rect(63, 84, 3, 12, STONE); p.vline(63, 84, 12, PAPER)
    p.rect(58, 83, 13, 2, GOLD); p.hline(58, 83, 13, PAPER)
    p.rect(63, 78, 3, 5, EARTH); p.rect(62, 76, 5, 2, GOLD)
    p.fill(ellipse(64.5, 96, 5, 1.5), SHALLOW)
    # the dark foot where the game writes PRESS A (row 117), and a vignette
    foot = box(0, 108, W, 20)
    p.hatch(foot & ~box(0, 113, W, 15), INK, every=2)
    p.rect(0, 113, W, 15, INK)
    vignette(p, r=86)
    logo(p, 5)
    colour_word(p, 25)
    return p


# ============================================================ chapter cards
LABELS = ["1", "2", "3", "3X", "4", "5", "5X", "6", "7", "7X", "8", "9", "10", "10X", "11", "12", "13", "13X", "14",
          "15", "16", "17", "17X", "18", "19", "19X", "20", "21", "22"]
TITLES = ["DROWNED FORD", "THE QUIET MILL", "RED PALISADE", "THE GREY ROAD", "BORDER TROUBLE", "THE PASS", "THE LODGE",
          "THE DAIN ARMY", "DAINHOLT", "DROWNED VAULTS", "DAIN CASTLE", "BLACK WATER", "THE HIDEOUT", "THE SEA STACK",
          "SALTMARCH", "BLACK SAILS", "STRANGE SHORES", "WHISPERINGS", "CLIFF VILLAGE", "THE REBELLION",
          "DESERT SILENCE", "THE DEMON GATE", "SECRETS BELOW", "THE COAST ROAD", "SWAMP OF DEATH", "THE GREAT BELL",
          "THE LONG RAIN", "BLOOD FORTRESS", "DEMON PORTAL"]
GOALS = ["SEIZE THE KEEP", "DEFEAT VARGA", "DEFEAT KELL", "DEFEAT VOSS", "DEFEAT CAPTAIN", "SEIZE THE PASS",
         "DEFEAT CORVANE", "DEFEAT GERAULT", "SEIZE THE GATE", "SEIZE THE ALTAR", "SEIZE THE THRONE", "SURVIVE 10 TURNS",
         "DEFEAT SILT", "SEIZE THE TOWER", "SEIZE THE HALL", "SURVIVE 8 TURNS", "SEIZE THE FORT", "DEFEND THE HALL",
         "SURVIVE 8 TURNS", "RING THE BELL", "ROUT THE ENEMY", "SLAY THE KEEPER", "SEIZE THE STONE", "SURVIVE 10 TURNS",
         "CROSS THE MARSH", "HOLD THE FOUNDRY", "SURVIVE 10 TURNS", "SLAY THE KING", "SEAL THE PORTAL"]

# The scene sits in rows 30-100; the card's lettering above it, the goal below.
SY0, SY1 = 30, 104


def scene_mask():
    return box(0, SY0, W, SY1 - SY0)


def s_ford(p):
    sky(p, SY0, 70, [NAVY, SEA, SLATE, WINE, CRIMSON])
    sun_rays(p, 64, 72, 22, SLATE, box(0, SY0, W, 40) & ~circle(64, 72, 12), 0.018)
    p.fill(circle(64, 72, 10), GOLD); p.checker(circle(64, 72, 12) & ~circle(64, 72, 10), GOLD)
    ridge(p, 1, 68, 4, SLATE)
    keep(p, 92, 70, 18, 16, INK, lit=SLATE)
    ridge(p, 2, 74, 3, MOSS, top=GRASS)
    forest(p, 3, 76, 5, 10, INK, step=6, x0=0, x1=40)
    water(p, 76, [WINE, SEA, NAVY], CRIMSON, seed=2)
    reflection(p, 64, 77, 98, GOLD, 3, 16)
    # the ford's stepping stones
    for i, (x, y) in enumerate([(20, 90), (34, 88), (48, 92), (80, 91), (96, 88), (110, 92)]):
        p.fill(ellipse(x, y, 5, 2), STONE); p.hline(x - 3, y - 2, 6, PAPER)


def s_mill(p):
    sky(p, SY0, 80, [INK, NAVY, SEA, SHALLOW])
    stars(p, 22, 60, 30, scene_mask())
    moon(p, 26, 46, 8, halo=False)
    ridge(p, 4, 72, 5, NAVY)
    forest(p, 6, 78, 6, 14, INK, step=7)
    # the mill and its wheel
    house(p, 66, 86, 26, 18, STONE, WINE)
    p.hatch(box(66, 68, 26, 18), SLATE, every=3)
    c = (58, 84)
    p.fill(circle(*c, 11) & ~circle(*c, 9), EARTH)
    for k in range(8):
        a = k * math.pi / 4
        p.line(c[0], c[1], c[0] + 10 * math.cos(a), c[1] + 10 * math.sin(a), SAND)
    p.fill(circle(*c, 2), INK)
    water(p, 90, [NAVY, SEA, NAVY], SHALLOW, seed=5)
    reflection(p, 26, 91, 100, PAPER, 2, 6)


def s_palisade(p):
    sky(p, SY0, 76, [WINE, CRIMSON, GOLD, SAND])
    clouds(p, 9, 36, 10, WINE, CRIMSON, INK, n=4)
    ridge(p, 5, 70, 4, WINE)
    palisade(p, 6, 122, 92, 22, CRIMSON, GOLD, WINE)
    p.rect(54, 66, 20, 26, INK)          # the gate
    p.rect(52, 62, 24, 4, EARTH)
    p.rect(0, 92, W, 12, EARTH); p.hatch(box(0, 92, W, 12), INK, every=2, dash=(3, 3))
    for x in (30, 96):                    # braziers
        p.rect(x, 76, 2, 8, EARTH); p.fill(ellipse(x + 1, 74, 3, 3), GOLD); p.px(x + 1, 70, PAPER)


def s_road(p):
    sky(p, SY0, 72, [SLATE, STONE, STONE, PAPER], "bayer")
    clouds(p, 13, 34, 12, STONE, PAPER, SLATE, n=5)
    ridge(p, 7, 66, 6, SLATE, top=STONE)
    ridge(p, 8, 76, 3, MOSS, top=GRASS)
    road = poly([(58, 76), (70, 76), (110, 104), (24, 104)])
    p.fill(road, STONE); p.hatch(road, SLATE, every=2, dash=(4, 3))
    for x in (8, 18, 112, 122):
        dead_tree(p, x, 92, 18, INK, x)
    p.rect(40, 84, 2, 10, EARTH); p.rect(36, 84, 10, 3, SAND)   # a milestone sign


def s_border(p):
    sky(p, SY0, 80, [NAVY, SEA, SHALLOW, STONE])
    ridge(p, 14, 62, 8, SLATE, top=STONE, scale=20)
    ridge(p, 15, 74, 4, MOSS, top=GRASS)
    keep(p, 50, 84, 28, 18, SLATE, lit=STONE, window=GOLD)
    for x in (40, 86):
        p.rect(x, 54, 1, 30, EARTH); p.rect(x + 1, 54, 8, 5, CRIMSON if x < 60 else AZURE)
    ridge(p, 16, 92, 3, GRASS, top=MEADOW)
    forest(p, 17, 100, 8, 18, MOSS, lit=GRASS, step=9, x0=-4, x1=30)
    forest(p, 18, 100, 8, 18, MOSS, lit=GRASS, step=9, x0=100, x1=132)


def s_pass(p):
    sky(p, SY0, 70, [NAVY, SEA, SHALLOW, PAPER])
    m1, _ = ridge(p, 21, 58, 10, SLATE, top=PAPER, scale=14)
    p.hatch(m1 & ~below(_ + 3), STONE, every=2)
    # two cliffs and the gap between
    left = poly([(0, 104), (0, 50), (14, 46), (30, 58), (46, 104)])
    right = poly([(128, 104), (128, 44), (112, 50), (96, 60), (80, 104)])
    for m in (left, right):
        p.fill(m, INK)
        p.hatch(m, SLATE, every=3, slope=0.3)
    p.fill(left & ~shift(left, -1, 0), STONE)
    p.fill(poly([(46, 104), (80, 104), (66, 80), (58, 80)]), EARTH)
    p.hatch(poly([(46, 104), (80, 104), (66, 80), (58, 80)]), INK, every=3)
    p.rect(60, 70, 1, 10, EARTH); p.rect(61, 70, 6, 4, AZURE)


def s_lodge(p):
    sky(p, SY0, 80, [INK, MOSS, GRASS, MEADOW])
    forest(p, 30, 76, 14, 30, INK, step=6)
    forest(p, 31, 92, 10, 22, MOSS, lit=GRASS, step=8)
    house(p, 50, 98, 30, 14, EARTH, WINE)
    p.hatch(box(50, 84, 30, 14), INK, every=2)
    p.rect(54, 87, 3, 3, GOLD); p.rect(72, 87, 3, 3, GOLD)
    p.rect(74, 70, 3, 8, SLATE); p.fill(circle(76, 66, 2), STONE)   # chimney smoke
    p.checker(circle(78, 60, 3), STONE)
    fog(p, 96, 8, GRASS)


def s_army(p):
    sky(p, SY0, 76, [WINE, CRIMSON, GOLD])
    sun_rays(p, 64, 80, 18, WINE, box(0, SY0, W, 46), 0.02)
    ridge(p, 41, 76, 3, INK)
    # a line of spears and banners on the ridge
    for x in range(4, 126, 5):
        h = 14 + (x * 13 % 7)
        p.rect(x, 76 - h, 1, h, INK); p.px(x, 76 - h - 1, STONE)
    for x in (20, 52, 84, 112):
        p.rect(x, 50, 1, 26, INK); p.rect(x + 1, 50, 7, 6, INK)
        p.hline(x + 1, 52, 6, GOLD)
    p.rect(0, 78, W, 26, INK)
    p.hatch(box(0, 80, W, 24), WINE, every=3, dash=(2, 4))


def s_dainholt(p):
    sky(p, SY0, 80, [NAVY, SLATE, WINE])
    stars(p, 33, 56, 25, scene_mask())
    ridge(p, 42, 78, 2, INK)
    for i, x in enumerate(range(4, 124, 18)):
        house(p, x, 88, 12, 10 + (i % 3) * 3, SLATE, WINE)
    keep(p, 46, 84, 36, 26, INK, lit=SLATE)
    p.rect(58, 70, 12, 14, EARTH)          # the gate, shut
    p.hatch(box(58, 70, 12, 14), INK, every=2)
    p.rect(0, 88, W, 16, EARTH); p.hatch(box(0, 88, W, 16), SLATE, every=2, dash=(5, 2))


def arches(p, y, h, n, body=SLATE, lit=STONE, gap=INK):
    p.rect(0, y, W, h, body)
    p.hatch(box(0, y, W, h), INK, every=4, dash=(6, 2))
    aw = W // n
    for k in range(n):
        cx = k * aw + aw / 2
        m = box(int(cx - aw * 0.3), y + h // 3, int(aw * 0.6), h) | ellipse(cx, y + h // 3, aw * 0.3, h // 4)
        p.fill(m, gap)
        p.outline(m, lit)


def s_vaults(p):
    p.rect(0, SY0, W, SY1 - SY0, INK)
    arches(p, SY0, 50, 4)
    water(p, 80, [INK, NAVY, SEA], SHALLOW, seed=9, y1=SY1)
    p.rect(58, 66, 12, 14, STONE); p.rect(56, 64, 16, 3, PAPER)     # the altar
    p.fill(circle(64, 60, 3), GOLD); p.checker(circle(64, 60, 6) & ~circle(64, 60, 3), GOLD)
    reflection(p, 64, 81, 100, GOLD, 2, 8)


def s_castle(p):
    sky(p, SY0, 80, [NAVY, SEA, SHALLOW])
    clouds(p, 51, 34, 8, SEA, SHALLOW, NAVY, n=4)
    ridge(p, 52, 84, 3, MOSS, top=GRASS)
    keep(p, 30, 84, 68, 30, SLATE, lit=STONE)
    keep(p, 52, 54, 24, 14, SLATE, lit=STONE, towers=False)
    p.rect(63, 30, 1, 10, EARTH); p.rect(64, 30, 8, 5, CRIMSON)
    water(p, 90, [NAVY, SEA, NAVY], SHALLOW, seed=12)


def s_blackwater(p):
    sky(p, SY0, 70, [INK, NAVY, SLATE])
    clouds(p, 61, 32, 12, SLATE, STONE, INK, n=6)
    p.line(84, 32, 78, 46, PAPER); p.line(78, 46, 86, 52, PAPER); p.line(86, 52, 80, 66, GOLD)
    water(p, 66, [INK, NAVY, INK], SLATE, seed=13, y1=SY1)
    for x, y in ((24, 80), (100, 86)):
        p.fill(ellipse(x, y, 9, 4), INK); p.rect(x - 1, y - 14, 2, 12, SLATE)   # wrecks
    rain(p, scene_mask(), SHALLOW, 1)


def s_hideout(p):
    p.rect(0, SY0, W, SY1 - SY0, INK)
    d = np.sqrt((XX - 64) ** 2 + ((YY - 94) * 1.6) ** 2)
    p.ramp(scene_mask() & (d < 92), d / 92, [GOLD, SAND, EARTH, WINE, SLATE, INK], "lines")
    rng = np.random.default_rng(12)
    for x in range(-4, 132, 9):                       # the cave's teeth, above and below
        l = rng.integers(10, 30)
        t = poly([(x, SY0), (x + 9, SY0), (x + 4.5 + rng.integers(-2, 3), SY0 + l)])
        p.fill(t, INK); p.fill(t & ~shift(t, -1, 0), SLATE)
    for x in (4, 20, 104, 118):
        t = poly([(x - 5, SY1), (x + 5, SY1), (x, SY1 - rng.integers(12, 24))])
        p.fill(t, INK); p.fill(t & ~shift(t, 1, 0), SLATE)
    for x in (36, 92):                                # pools
        p.fill(ellipse(x, 96, 12, 3), SEA); p.fill(ellipse(x, 96, 8, 2), AZURE)
    p.fill(ellipse(64, 98, 10, 3), EARTH)             # the fire
    p.fill(poly([(58, 98), (64, 80), (70, 98)]), CRIMSON); p.fill(poly([(61, 98), (64, 87), (67, 98)]), GOLD)
    p.px(64, 77, GOLD); p.px(60, 74, CRIMSON)


def s_stack(p):
    sky(p, SY0, 80, [NAVY, SEA, SHALLOW, STONE])
    moon(p, 100, 46, 7, halo=False)
    water(p, 84, [SEA, NAVY], SHALLOW, seed=14, y1=SY1)
    rock = poly([(44, 90), (48, 52), (56, 44), (70, 46), (78, 60), (82, 90)])
    p.fill(rock, SLATE); p.hatch(rock, INK, every=2, slope=0.4)
    p.fill(rock & ~shift(rock, -1, 0), STONE)
    p.rect(58, 26, 10, 20, STONE); p.rect(57, 24, 12, 3, PAPER)
    p.rect(61, 32, 3, 4, GOLD)
    for x in range(44, 84, 6):
        p.hline(x, 90, 4, PAPER)


def s_saltmarch(p):
    sky(p, SY0, 76, [SEA, SHALLOW, STONE, PAPER], "bayer")
    ridge(p, 71, 78, 2, STONE)
    p.rect(0, 80, W, 24, SAND)
    p.hatch(box(0, 80, W, 24), STONE, every=3, dash=(7, 4))
    for x in range(0, W, 9):
        p.vline(x, 74 + (x % 3), 6, EARTH)
    house(p, 44, 86, 40, 16, STONE, SLATE)
    p.rect(44, 70, 40, 16, PAPER); p.hatch(box(44, 70, 40, 16), STONE, every=3)
    for k in range(4):
        p.rect(48 + k * 9, 74, 3, 4, GOLD)


def s_blacksails(p):
    sky(p, SY0, 70, [INK, SLATE, CRIMSON])
    clouds(p, 81, 34, 10, SLATE, WINE, INK, n=5)
    water(p, 80, [SLATE, NAVY, INK], STONE, seed=16, y1=SY1)
    ship(p, 40, 82, 0.8, INK, INK, SLATE, mast=INK, flag=CRIMSON)
    ship(p, 98, 78, 0.5, INK, INK, SLATE, mast=INK, flag=CRIMSON)


def s_shores(p):
    sky(p, SY0, 70, [WINE, CRIMSON, GOLD, SAND], "bayer")
    p.fill(circle(84, 64, 9), PAPER)
    water(p, 72, [SEA, SHALLOW, SEA], AZURE, seed=17, y1=88)
    p.rect(0, 88, W, 16, SAND); p.hatch(box(0, 88, W, 16), EARTH, every=3, dash=(3, 5))
    for x, h in ((14, 24), (26, 18), (108, 26)):        # strange palms
        p.line(x, 96, x + 3, 96 - h, EARTH, 2)
        for a in (-1, 1):
            p.line(x + 3, 96 - h, x + 3 + 8 * a, 96 - h + 5, GRASS, 2)
            p.line(x + 3, 96 - h, x + 3 + 5 * a, 96 - h - 3, MEADOW, 1)
    keep(p, 54, 88, 22, 12, EARTH, lit=SAND, window=INK, towers=True)


def s_whisper(p):
    sky(p, SY0, 86, [INK, NAVY, WINE])
    ridge(p, 91, 84, 3, INK)
    house(p, 40, 98, 48, 20, SLATE, WINE)
    for k in range(5):
        p.rect(44 + k * 9, 82, 3, 5, GOLD)
    for x, y in ((16, 50), (108, 46), (28, 66), (98, 64)):     # eyes in the dark
        p.px(x, y, CRIMSON); p.px(x + 3, y, CRIMSON)
    fog(p, 90, 14, SLATE)
    p.hatch(box(0, SY0, W, 20), NAVY, every=2, dash=(1, 5))


def s_cliff(p):
    sky(p, SY0, 80, [SEA, SHALLOW, AZURE, PAPER])
    clouds(p, 99, 36, 8, PAPER, PAPER, SHALLOW, n=4)
    water(p, 86, [SEA, NAVY], SHALLOW, seed=19, y1=SY1)
    cliff = poly([(0, 104), (0, 60), (70, 58), (82, 70), (78, 104)])
    p.fill(cliff, EARTH); p.hatch(cliff, INK, every=3, slope=0.2)
    p.fill(cliff & ~shift(cliff, 0, 1), GRASS)
    p.fill(box(0, 58, 72, 3) & ~cliff, GRASS)
    for x in (6, 22, 40, 56):
        house(p, x, 60, 10, 8, PAPER, CRIMSON)
    for x in range(78, 124, 7):
        p.hline(x, 92 + (x % 4), 4, PAPER)


def s_rebellion(p):
    sky(p, SY0, 80, [INK, WINE, CRIMSON, GOLD])
    for i, x in enumerate(range(2, 124, 15)):
        house(p, x, 96, 12, 14 + (i * 5 % 9), INK, INK, window=GOLD)
    for x in (16, 62, 104):                          # torches raised
        p.rect(x, 70, 1, 8, EARTH); p.fill(ellipse(x, 67, 2, 3), GOLD); p.px(x, 64, PAPER)
    p.rect(54, 36, 20, 4, EARTH); p.rect(56, 40, 2, 14, EARTH); p.rect(70, 40, 2, 14, EARTH)
    bell(p, 64, 40, 0.75)
    p.rect(0, 96, W, 8, INK)


def s_desert(p):
    sky(p, SY0, 76, [CRIMSON, GOLD, SAND, PAPER], "bayer")
    p.fill(circle(64, 56, 12), PAPER)
    d1, _ = ridge(p, 101, 76, 6, SAND, top=PAPER, scale=40)
    d2, _ = ridge(p, 102, 88, 6, EARTH, top=SAND, scale=36)
    p.hatch(d2, INK, every=3, slope=0.15, dash=(5, 4))
    p.rect(24, 64, 2, 12, SAND); p.rect(28, 62, 2, 14, SAND)   # ruined columns
    p.rect(22, 62, 10, 2, SAND)


def s_gate(p):
    sky(p, SY0, 90, [INK, WINE, WINE])
    rocks = poly([(0, 104), (0, 46), (24, 40), (34, 104)]) | poly([(128, 104), (128, 40), (102, 46), (94, 104)])
    p.fill(rocks, INK); p.hatch(rocks, WINE, every=3, slope=0.5)
    p.rect(40, 40, 6, 64, SLATE); p.rect(82, 40, 6, 64, SLATE)
    p.rect(36, 34, 56, 7, SLATE); p.hline(36, 34, 56, STONE)
    p.hatch(box(36, 34, 56, 70) & ~box(46, 41, 36, 63), INK, every=3)
    portal(p, 64, 72, 15, 26)
    p.rect(0, 100, W, 4, INK)


def s_secrets(p):
    p.rect(0, SY0, W, SY1 - SY0, INK)
    arches(p, SY0, 40, 3, body=EARTH, lit=SAND)
    for k in range(6):                              # steps going down
        p.rect(30 + k * 6, 70 + k * 5, 68 - k * 12, 5, SLATE)
        p.hline(30 + k * 6, 70 + k * 5, 68 - k * 12, STONE)
    p.fill(circle(64, 96, 5), AZURE); p.checker(circle(64, 96, 9) & ~circle(64, 96, 5), SHALLOW)


def s_coast(p):
    sky(p, SY0, 74, [NAVY, SEA, SHALLOW])
    clouds(p, 121, 32, 10, SEA, SHALLOW, NAVY, n=5)
    water(p, 70, [SEA, NAVY], SHALLOW, seed=24, y1=SY1)
    land = poly([(0, 104), (0, 72), (40, 76), (70, 90), (90, 104)])
    p.fill(land, GRASS); p.hatch(land, MOSS, every=2, dash=(3, 2))
    road = poly([(0, 84), (0, 92), (60, 104), (78, 104)])
    p.fill(road & land, SAND)
    for x in (10, 28):
        pine(p, x, 78, 16, MOSS)


def s_swamp(p):
    sky(p, SY0, 80, [MOSS, GRASS, MEADOW], "bayer")
    p.rect(0, 74, W, 30, MOSS)
    p.hatch(box(0, 76, W, 28), GRASS, every=3, dash=(6, 4))
    for i, x in enumerate((10, 34, 70, 100, 118)):
        dead_tree(p, x, 86 + (i % 2) * 6, 26 + (i * 7 % 10), INK, x)
    fog(p, 66, 14, MEADOW)
    fog(p, 88, 10, MEADOW, 2)
    for x, y in ((50, 92), (86, 84)):
        p.px(x, y, GOLD); p.px(x + 2, y, GOLD)                  # eyes in the reeds


def s_bell(p):
    sky(p, SY0, 90, [INK, EARTH, CRIMSON, GOLD])
    p.rect(0, 94, W, 10, INK)
    for x in (14, 110):
        p.rect(x, 50, 6, 44, SLATE); p.hatch(box(x, 50, 6, 44), INK, every=3)
    p.rect(14, 44, 102, 6, SLATE); p.hline(14, 44, 102, STONE)
    p.vline(64, 50, 4, INK)
    bell(p, 64, 52, 2.4)
    for x in range(20, 110, 11):                                # sparks from the forge
        p.px(x, 98 - (x % 5), GOLD)


def s_rain(p):
    sky(p, SY0, 80, [INK, SLATE, STONE])
    ridge(p, 141, 78, 4, SLATE)
    p.rect(0, 80, W, 24, EARTH)
    for y in range(82, 104, 4):
        p.hline(0, y, W, SLATE)
    for x in range(-4, 132, 16):
        p.fill(ellipse(x + 6, 90 + (x % 3) * 3, 6, 1.5), STONE)   # puddles
    rain(p, scene_mask(), STONE, 7, 260, 6)
    rain(p, scene_mask(), PAPER, 8, 60, 4)


def s_fortress(p):
    sky(p, SY0, 80, [INK, WINE, CRIMSON])
    p.fill(circle(96, 44, 7), CRIMSON); p.fill(circle(96, 44, 5), GOLD)
    m, _ = ridge(p, 151, 86, 3, INK)
    keep(p, 20, 86, 88, 36, INK, lit=WINE, window=CRIMSON)
    keep(p, 44, 50, 40, 16, INK, lit=WINE, window=CRIMSON, towers=False)
    water(p, 92, [WINE, INK], CRIMSON, seed=28, y1=SY1)


def s_portal(p):
    sky(p, SY0, 100, [INK, WINE, CRIMSON])
    for k in range(10):
        a = k * 2 * math.pi / 10
        p.line(64, 66, 64 + 70 * math.cos(a), 66 + 70 * math.sin(a), WINE)
    portal(p, 64, 66, 30, 24)
    p.rect(0, 96, W, 8, INK)
    for x in range(4, 124, 12):
        p.fill(poly([(x, 96), (x + 4, 88), (x + 8, 96)]), INK)


SCENES = [s_ford, s_mill, s_palisade, s_road, s_border, s_pass, s_lodge, s_army, s_dainholt, s_vaults, s_castle,
          s_blackwater, s_hideout, s_stack, s_saltmarch, s_blacksails, s_shores, s_whisper, s_cliff, s_rebellion,
          s_desert, s_gate, s_secrets, s_coast, s_swamp, s_bell, s_rain, s_fortress, s_portal]


def card(ch):
    """A chapter's card: its label, its name, its scene, its goal. The bottom
    row (116-127) is the game's: B SOUND and A BEGIN."""
    p = Pic(INK)
    sc = Pic(INK)
    SCENES[ch](sc)
    m = scene_mask()
    p.paste(sc, m)
    # the scene's edges fade into the ink, cut in lines (a woodblock print's margin)
    p.ramp(box(0, SY0, W, 6), (YY - SY0) / 6, [INK, INK, NAVY], "lines")
    p.fill(box(0, SY0, W, 6) & (p.a == NAVY), INK)
    p.hatch(box(0, SY1 - 6, W, 6), INK, every=2, phase=1)
    p.rect(0, SY1 - 2, W, 2, INK)
    # the top band: CHAPTER N on a plank, the name in big letters
    p.rect(0, 0, W, SY0, INK)
    lab = "CHAPTER " + LABELS[ch]
    w = SMALL.width(lab)
    plank(p, 64 - w // 2 - 5, 3, w + 10, 9)
    small_centre(p, lab, 64, 5, PAPER)
    bold_title(p, TITLES[ch], 64, 17)
    # the goal on a board under the scene
    g = GOALS[ch]
    w = SMALL.width(g)
    plank(p, 64 - w // 2 - 6, 105, w + 12, 9, NAVY, AZURE)
    small_centre(p, g, 64, 107, GOLD)
    p.hline(0, 116, W, INK)
    border(p)
    p.rect(2, 117, W - 4, 9, INK)
    small_text(p, "A BEGIN", 123 - SMALL.width("A BEGIN"), 119, GOLD)     # the game writes B SOUND on the left
    return p


# ============================================================ victory, defeat, the record
def victory():
    """Big VICTORY over a dawn; the game writes in the panel (rows 60-112):
    CHAPTER CLEAR at 64, FELL at 74, ONWARD / RESTART at 88 and 100."""
    p = Pic(INK)
    sky(p, 28, 56, [NAVY, SLATE, WINE, CRIMSON, GOLD])
    sun_rays(p, 64, 56, 24, GOLD, box(0, 28, W, 24) & ~circle(64, 56, 16), 0.012)
    p.fill(circle(64, 56, 12), GOLD); p.fill(circle(64, 56, 8), PAPER)
    ridge(p, 3, 52, 2, INK)
    # the word on its own dark band, the dawn under it
    p.rect(0, 0, W, 28, INK)
    p.hatch(box(0, 28, W, 4), INK, every=2)
    p.rect(0, 55, W, 73, INK)
    m = BOLD.mask("VICTORY", 0, 0, 1)
    vw = BOLD.width("VICTORY", 1)
    big = np.kron(BOLD.mask("VICTORY", 0, 0, 1)[:7, :vw], np.ones((2, 2), bool))   # the one doubled word
    mm = np.zeros((H, W), bool)
    x0 = 64 - big.shape[1] // 2
    mm[8:8 + big.shape[0], x0:x0 + big.shape[1]] = big
    lettering(p, mm, 8, 14, FACE_GOLD, depth=2, side=WINE, glint=PAPER)
    card_panel(p, 58, 56)
    return p


def card_panel(p, y, h):
    p.rect(8, y, 112, h, NAVY)
    p.frame(7, y - 1, 114, h + 2, INK)
    p.frame(8, y, 112, h, SAND)
    p.hline(9, y + 1, 110, GOLD)
    p.hatch(box(9, y + 2, 110, h - 3), SEA, every=4, dash=(1, 6))


def defeat():
    """DEFEAT over the drowned ford at dusk; the game writes A TRY AGAIN at 100."""
    p = Pic(INK)
    sky(p, 30, 70, [INK, WINE, SLATE], "bayer")
    p.rect(0, 0, W, 32, INK)
    water(p, 66, [SLATE, NAVY, INK], STONE, seed=6, y1=96)
    # a broken banner in the water
    p.line(50, 92, 70, 58, EARTH, 2)
    tear = poly([(68, 60), (86, 62), (80, 70), (88, 76), (66, 72)])
    p.fill(tear, CRIMSON); p.hatch(tear, WINE, every=2)
    for x in (34, 92):
        p.fill(ellipse(x, 90, 8, 2), SLATE)
    p.rect(0, 96, W, 32, INK)
    m = BOLD.mask("DEFEAT", 0, 0, 1)
    vw = BOLD.width("DEFEAT", 1)
    big = np.kron(m[:7, :vw], np.ones((2, 2), bool))
    mm = np.zeros((H, W), bool)
    x0 = 64 - big.shape[1] // 2
    mm[12:12 + big.shape[0], x0:x0 + big.shape[1]] = big
    lettering(p, mm, 12, 14, [STONE, CRIMSON, CRIMSON, WINE], depth=2, side=INK, glint=PAPER)
    small_centre(p, "THE WATERS CLOSE OVER", 64, 104, STONE)
    small_centre(p, "A  TRY AGAIN", 64, 116, GOLD)
    border(p, WINE, CRIMSON)
    return p


def record():
    """The record after the last chapter, with its labels. The game writes the
    numbers (right-aligned at x 70), the rank letter in the box (76-120), the
    rank's name at 74 and a stone for each hero lost from 88."""
    p = Pic(INK)
    p.rect(0, 0, W, H, NAVY)
    p.hatch(box(0, 0, W, H), INK, every=2)
    p.hatch(box(0, 0, W, H), SEA, every=7, dash=(1, 9))
    border(p)
    w = SMALL.width("THE RECORD")
    plank(p, 64 - w // 2 - 8, 6, w + 16, 11)
    small_centre(p, "THE RECORD", 64, 9, PAPER)
    for x in range(6, 40, 2):
        p.px(x, 11, SAND); p.px(W - 1 - x, 11, SAND)
    card_panel(p, 24, 44)
    p.rect(76, 26, 1, 40, SAND)
    w = SMALL.width("RANK")
    plank(p, 98 - w // 2 - 4, 26, w + 8, 8, WINE, CRIMSON)
    small_centre(p, "RANK", 98, 28, GOLD)
    # the stones' ground
    for i, lab in enumerate(("ALLIES", "LOST", "SECRETS", "TURNS")):   # the game writes the numbers, right-aligned at 70
        y = 30 + i * 9
        small_text(p, lab, 12, y, SAND)
        for dx in range(48, 56, 2):
            p.px(dx, y + 4, SLATE)
    small_text(p, "THE FALLEN", 6, 80, SAND)
    p.rect(50, 82, W - 56, 1, EARTH)
    return p


# ============================================================ box art
def boxart():
    """The game's picture in the SD menu (its 'cartImage'). At most 11 colours
    besides the menu's four fixed ones, so the palette is cut down here."""
    p = Pic(NAVY)
    sky(p, 0, 92, [INK, NAVY, NAVY, SEA, SLATE, WINE])
    stars(p, 17, 70, 60)
    moon(p, 98, 72, 13)
    clouds(p, 8, 70, 12, SLATE, STONE, INK, n=5, xs=[10, 44, 80, 118, 140])
    ridge(p, 21, 88, 5, INK)
    keep(p, 6, 88, 18, 18, INK, lit=SLATE, window=GOLD)
    forest(p, 9, 92, 8, 16, INK, step=6, x0=30, x1=80)
    water(p, 94, [NAVY, SEA, SEA, NAVY], SHALLOW, seed=4)
    reflection(p, 96, 95, 108, PAPER, 2, 10)
    whirlpool(p, 64, 114, 52, 13)
    p.rect(63, 98, 3, 14, STONE); p.vline(63, 98, 14, PAPER)
    p.rect(57, 97, 15, 2, GOLD); p.hline(57, 97, 15, PAPER)
    p.rect(63, 91, 3, 6, EARTH); p.rect(62, 89, 5, 2, GOLD)
    vignette(p, r=80)
    logo(p, 8)
    colour_word(p, 28)
    small_centre(p, "A TACTICS TALE", 64, 50, SAND)
    p.frame(0, 0, W, H, INK)
    return p


MENU_FIXED = {"cream": (0xFF, 0xF4, 0xD6), "grey": (0x80, 0x80, 0x80), "black": (0, 0, 0), "red": (0xD6, 0x20, 0x20)}


def boxart_image(p):
    """The picture in RGB, its ink, paper, crimson and stone moved onto the
    menu's fixed black, cream, red and grey, moss onto grass: 11 own colours."""
    rgb = list(RGB)
    rgb[INK] = MENU_FIXED["black"]; rgb[PAPER] = MENU_FIXED["cream"]
    rgb[CRIMSON] = MENU_FIXED["red"]; rgb[STONE] = MENU_FIXED["grey"]
    rgb[MOSS] = RGB[GRASS]
    from PIL import Image
    return Image.fromarray(np.array(rgb, np.uint8)[p.a])


# ============================================================ out
def main():
    OUT.mkdir(exist_ok=True)
    pages = []
    t = title(); pages.append(t); t.image().save(OUT / "title.png"); t.image(4).save(OUT / "title@4x.png")
    for ch in range(29):
        c = card(ch); pages.append(c); c.image().save(OUT / f"card{ch + 1:02d}.png")
    for name, fn in (("victory", victory), ("defeat", defeat), ("record", record)):
        q = fn(); pages.append(q); q.image().save(OUT / f"{name}.png"); q.image(4).save(OUT / f"{name}@4x.png")
    blob = b"".join(q.packed() for q in pages)
    assert len(blob) == 33 * 8192
    (HERE / "pages.bin").write_bytes(blob)
    b = boxart_image(boxart())
    b.save(OUT / "cart.png")
    print("pages.bin", len(blob), "bytes;", len(pages), "pictures")
    return pages, b


if __name__ == "__main__":
    main()
