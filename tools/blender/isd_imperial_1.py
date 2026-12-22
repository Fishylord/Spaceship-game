"""Imperial I Star Destroyer, 1,600 m. Run by tools/blender/build.py inside Blender."""
import numpy as np
from shape import *
import kit
from kit import turret

HULL, PALE, GREY, DARK, STEEL = rgb("#a4a7a8"), rgb("#b9bbba"), rgb("#8a8d8f"), rgb("#4a4d50"), rgb("#74787b")
BOW, STERN, WIDE, EDGE = 1000.0, -600.0, 492.5, 12.0
rng = np.random.default_rng(1600)


def top(x, f):  # height of the upper face over a point of the plan
    return EDGE + 88 * ((BOW - f) / 1600 - np.abs(x) / WIDE)


def bottom(x, f):
    return -EDGE - 68 * ((BOW - f) / 1600 - np.abs(x) / WIDE)


half_width = lambda f: WIDE * (BOW - f) / 1600


def tones(n, base=HULL, spread=.045): return kit.tones(rng, n, base, spread)
def lamps(p, at, x, y, z, half=.35, glow=1.0): kit.lamps(p, rng, at, x, y, z, half, None, glow)


def face(p, up, side):
    """One of the four big hull faces: a smooth base, plates in three sizes, and small machinery between them."""
    h = top if up > 0 else bottom
    slope = np.array([np.sign(up) * 88 / WIDE * side if up > 0 else -68 / WIDE * side, up, np.sign(up) * (88 if up > 0 else 68) / 1600])
    n = slope / np.linalg.norm(slope)
    fwd = np.array([0, h(0, 1) - h(0, 0), 1.0]); fwd /= np.linalg.norm(fwd)
    out = np.cross(fwd, n)
    out *= np.sign(out[0]) * side
    corner = lambda x, f: np.stack([x, h(x, f), f], -1)
    base = np.array([[corner(np.array(0.0), np.array(BOW)), corner(np.array(side * WIDE), np.array(STERN)), corner(np.array(0.0), np.array(STERN)), corner(np.array(0.0), np.array(STERN))]])
    p.quads(base, HULL * .62, .75, outward=n[None], rough=.7, metal=.2, fine=1.0)
    r = rects(rng, STERN, BOW - 6, 0, WIDE, 62, 14, .22)
    # Plates near the slanted edge are cut smaller, so that the edge stays full.
    whole, todo = [], [tuple(q) for q in r]
    while todo:
        a, b, c, d = todo.pop()
        if c >= half_width(a) - 1: continue
        if d <= half_width(b) - 1.5: whole.append((a, b, c, d)); continue
        if max(b - a, d - c) < 7: continue
        if b - a > d - c: m = (a + b) / 2; todo += [(a, m, c, d), (m, b, c, d)]
        else: m = (c + d) / 2; todo += [(a, b, c, m), (a, b, m, d)]
    q = np.array(whole)
    f, x = (q[:, 0] + q[:, 1]) / 2, (q[:, 2] + q[:, 3]) / 2
    clear = np.ones(len(q), bool)
    if up > 0: clear &= ~((f < 20) & (x < 90))                                   # under the superstructure
    else: clear &= ~((np.abs(f + 20) < 105) & (x < 78)) & ~(np.hypot(f + 260, x) < 62) & ~((np.abs(f - 170) < 50) & (x < 45))  # hangars and reactor
    q, f, x = q[clear], f[clear], x[clear]
    lift = rng.choice([.25, .45, .7, 1.1], len(q), p=[.4, .3, .2, .1])
    centre = corner(side * x, f)
    p.boxes(centre + n * lift[:, None] * .5, np.stack([(q[:, 3] - q[:, 2]) / 2 - .35, lift / 2 + .02, (q[:, 1] - q[:, 0]) / 2 - .35], 1), out, n, fwd, tones(len(q)), .7, rough=rng.uniform(.5, .75, len(q)), metal=.15, fine=1.0)
    # Second layer: smaller raised plates, hatches and boxes, in clusters.
    k = 26000
    ff = STERN + (BOW - STERN - 20) * (1 - np.sqrt(rng.random(k)))
    xx = rng.random(k) * (half_width(ff) - 5)
    cell = np.sin(ff * .031 + 1.7) * np.sin(xx * .047 + side) + np.sin(ff * .013 + xx * .02)
    keep = (cell + rng.normal(0, .5, k) > 1.05) & (xx > 2)
    if up > 0: keep &= ~((ff < 60) & (xx < 100))
    else: keep &= ~((np.abs(ff + 20) < 112) & (xx < 84)) & ~(np.hypot(ff + 260, xx) < 66)
    ff, xx = ff[keep], xx[keep]
    s = np.exp(rng.normal(.45, .55, (len(ff), 2)))
    tall = np.where(rng.random(len(ff)) < .08, rng.uniform(1.0, 2.4, len(ff)), rng.uniform(.2, .8, len(ff)))
    p.boxes(corner(side * xx, ff) + n * (tall[:, None] * .5 + .5), np.stack([np.clip(s[:, 0], .5, 7), tall / 2 + .3, np.clip(s[:, 1] * 1.3, .5, 9)], 1), out, n, fwd, tones(len(ff), GREY, .12), .4, rough=.6, metal=.3, fine=.8)
    lamps(p, corner(side * xx[::9], ff[::9]) + n * (tall[::9, None] + .85), out, n, fwd, .22)


def wall(p, a, b, low, high, dense=1.0, deep=5.0, windows=1.0, base=GREY):
    """An upright wall from plan point a to b, packed with machinery and rows of windows. Faces to the left of a -> b, seen from above."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    long = np.hypot(*(b - a))
    d = np.array([(b - a)[0] / long, 0, (b - a)[1] / long])
    n = np.array([-d[2], 0, d[0]])
    up = np.array([0, 1.0, 0])
    at = lambda s, h: np.array([a[0], 0, a[1]]) + d * np.asarray(s)[:, None] + up * np.asarray(h)[:, None]
    tall = high - low
    p.quads(np.stack([at([0], [low]), at([long], [low]), at([long], [high]), at([0], [high])], 1), base * .6, .55, outward=n[None], rough=.7, metal=.3, fine=.8)
    r = rects(rng, 0, long, low, high, 16, 3, .3)
    keep = rng.random(len(r)) < .8
    r = r[keep]
    out = rng.uniform(.15, .30, len(r)) * deep
    p.boxes(at((r[:, 0] + r[:, 1]) / 2, (r[:, 2] + r[:, 3]) / 2) + n * out[:, None] / 2, np.stack([(r[:, 1] - r[:, 0]) / 2 - .15, out / 2, (r[:, 3] - r[:, 2]) / 2 - .15], 1), d, n, up, tones(len(r), HULL, .045), .5, rough=.6, metal=.2, fine=.8)
    # Floors and ribs give the machinery an order that can be read from far away.
    floors = np.linspace(low + .4, high - .4, max(2, int(tall / 7) + 1))
    p.boxes(at(np.full(len(floors), long / 2), floors) + n * deep * .22, [[long / 2, deep * .22, .45]], d, n, up, tones(len(floors), PALE, .03), .6, rough=.55, metal=.25, fine=.8)
    ribs = np.arange(rng.uniform(4, 9), long - 2, 13.0)
    if len(ribs) and tall > 8: p.boxes(at(ribs, np.full(len(ribs), (low + high) / 2)) + n * deep * .17, [[.7, deep * .17, tall / 2]], d, n, up, tones(len(ribs), HULL, .04), .5, rough=.6, metal=.25, fine=.8)
    k = int(long * tall * .022 * dense)
    s, h = rng.uniform(1, long - 1, k), rng.uniform(low + .6, high - .6, k)
    size = np.stack([np.exp(rng.normal(.1, .6, k)), rng.uniform(.15, .45, k) * deep * .5, np.exp(rng.normal(-.3, .45, k))], 1)
    size[:, 0] = np.clip(size[:, 0], .3, 6); size[:, 2] = np.clip(size[:, 2], .3, tall * .3)
    p.boxes(at(s, h) + n * size[:, 1:2], size, d, n, up, tones(k, GREY, .07), .4, rough=.55, metal=.4, fine=.6)
    k = int(long * tall * .035 * windows)
    if k:
        rows = np.linspace(low + tall * .15, high - tall * .1, max(2, int(tall / 4)))
        lamps(p, at(rng.uniform(1, long - 1, k), rng.choice(rows, k)) + n * (.32 * deep), d, n, up, .30)


def slab(p, outline, low, high, **k):
    """A terrace with an upright rim: outline is half of it in (x, f), front to back, mirrored."""
    o = np.array(outline, float)
    for (x0, f0), (x1, f1) in zip(o, o[1:]):
        wall(p, (x0, f0), (x1, f1), low, high, **k)
        wall(p, (-x1, f1), (-x0, f0), low, high, **k)
    for (x0, f0), (x1, f1) in zip(o, o[1:]):
        if abs(f0 - f1) < 1e-6: continue
        p.quads([[[-x0, high, f0], [x0, high, f0], [x1, high, f1], [-x1, high, f1]]], HULL * .75, .8, outward=np.array([[0, 1.0, 0]]), rough=.65, metal=.2, fine=1.0)
        r = rects(rng, f1, f0, -max(x0, x1), max(x0, x1), 26, 7, .3)
        limit = np.minimum(np.interp(r[:, 0], [f1, f0], [x1, x0]), np.interp(r[:, 1], [f1, f0], [x1, x0])) - .5
        r = r[(np.abs(r[:, 2]) < limit) & (np.abs(r[:, 3]) < limit)]
        lift = rng.choice([.25, .5, .9, 1.8], len(r), p=[.45, .3, .17, .08])
        p.boxes(np.stack([(r[:, 2] + r[:, 3]) / 2, high + lift / 2, (r[:, 0] + r[:, 1]) / 2], 1), np.stack([(r[:, 3] - r[:, 2]) / 2 - .25, lift / 2, (r[:, 1] - r[:, 0]) / 2 - .25], 1), (1, 0, 0), (0, 1, 0), (0, 0, 1), tones(len(r)), .6, rough=.6, metal=.2, fine=1.0)
        n = int((f0 - f1) * (x0 + x1) * .009)
        f = rng.uniform(f1 + 1, f0 - 1, n); x = rng.uniform(-1, 1, n) * (np.interp(f, [f1, f0], [x1, x0]) - 2)
        s = np.exp(rng.normal(.1, .5, (n, 3)))
        p.boxes(np.stack([x, high + s[:, 1] * .4 + .4, f], 1), np.clip(s * [1, .4, 1.3], .2, 6), (1, 0, 0), (0, 1, 0), (0, 0, 1), tones(n, GREY, .07), .4, rough=.6, metal=.35, fine=.6)


DECKS = [([(30, 118), (112, 40), (196, -330), (196, -596)], 58, 112), ([(24, 20), (84, -40), (158, -330), (158, -584)], 112, 142), ([(20, -120), (68, -160), (124, -360), (124, -574)], 142, 168), ([(16, -225), (52, -250), (92, -390), (92, -562)], 168, 190)]


def superstructure(p):
    for outline, low, high in DECKS: slab(p, [(0, outline[0][1])] + outline + [(0, outline[-1][1])], low, high, dense=1.5, deep=5)
    slab(p, [(0, -392), (34, -396), (40, -430), (40, -500), (0, -500)], 190, 226, dense=2.2, deep=4)
    # The bridge: a wide head with a sloping front, windows in the middle, and thin edges.
    head = [(0, -388), (26, -388), (108, -408), (112, -432), (92, -466), (0, -470)]
    slab(p, head, 226, 236, dense=2.5, deep=3, windows=3)
    slab(p, [(0, -392), (24, -392), (98, -411), (100, -432), (84, -460), (0, -464)], 236, 247, dense=1.6, deep=2.5, windows=2)
    slab(p, [(0, -398), (22, -398), (30, -414), (30, -450), (0, -452)], 247, 255, dense=1.5, deep=2)
    for f, y in ((-386.8, 230), (-386.8, 232.2)): lamps(p, np.stack([np.linspace(-23, 23, 31), np.full(31, y), np.full(31, f)], 1), (1, 0, 0), (0, 0, 1), (0, 1, 0), .45)
    for x in (-45, 45):  # shield generator domes: many flat faces on a lattice foot
        at = np.array([x, 247.0, -430])
        p.turned(at, (0, 1, 0), [(0, 9), (2, 7.5), (3.5, 5), (5, 5)], STEEL, 12, rough=.5, metal=.5)
        ball = [(16.5 - 12.5 * np.cos(a), 12.5 * np.sin(a)) for a in np.linspace(0, np.pi, 11)]
        p.turned(at, (0, 1, 0), ball, [PALE * (1 if i % 2 else .93) for i in range(10)], 20, rough=.5, metal=.2, fine=.6)
        for h in (8.5, 16.5, 24.5): p.turned(at, (0, 1, 0), [(h - .4, 12.9 * np.sqrt(max(0, 1 - ((h - 16.5) / 12.6) ** 2)) + .1), (h + .4, 12.9 * np.sqrt(max(0, 1 - ((h - 16.5) / 12.6) ** 2)) + .1)], STEEL, 20, rough=.4, metal=.6)
    p.turned(np.array([0, 255.0, -440]), (0, 1, 0), [(0, 5), (3, 4), (5, 1.4), (18, .7), (20, 0)], STEEL, 16, rough=.4, metal=.6)
    for i in range(8): p.box((0, 259 + i * 1.7, -440), (9 - i, .3, .6), STEEL, 0, rough=.4, metal=.6)
    for x in (-8, 8): p.turned(np.array([x, 255.0, -436]), (0, 1, 0), [(0, .8), (9, .3), (9, 0)], STEEL, 8, rough=.4, metal=.6)


def trench(p):
    """The band of machinery between the upper and lower hull."""
    for s in (-1, 1):
        inset = 9
        a, b = (s * 3.0, BOW - 30), (s * (WIDE - inset), STERN)
        for low, high in ((-EDGE, -2.5), (-2.5, 3), (3, EDGE)): wall(p, a if s > 0 else b, b if s > 0 else a, low, high, dense=3.2, deep=5.5, windows=1.6)
        for y in (-2.5, 3.0):
            q = np.array([[[a[0], y, a[1]], [s * 6, y, BOW - 30], [s * WIDE * .995, y, STERN], [b[0], y, b[1]]]])
            p.quads(q, GREY * .8, .5, outward=np.array([[0, 1.0, 0]]), rough=.6, metal=.4, fine=.8)
        k = 1500  # short beams that stand out to the rim
        t = rng.random(k); f = BOW - 40 - t * (BOW - 45 - STERN)
        x = half_width(f) - rng.uniform(1.5, 7, k)
        p.boxes(np.stack([s * x, rng.uniform(-10, 10, k), f], 1), np.stack([rng.uniform(1, 4, k), rng.uniform(.2, .9, k), rng.uniform(.3, 2.2, k)], 1), (s, 0, 0), (0, 1, 0), (0, 0, 1), tones(k, STEEL, .15), .4, rough=.55, metal=.45, fine=.6)
    # A dark core, so that nobody looks through the ship at the edge.
    core = lambda y: [[0, y, BOW - 8], [WIDE - 8, y, STERN + 1], [-(WIDE - 8), y, STERN + 1], [0, y, BOW - 8]]
    p.quads([core(EDGE - .5), core(-EDGE + .5)], DARK, .4, rough=.8)
    p.box((0, 0, BOW - 22), (9, 23, 34), GREY, 2, rough=.6, metal=.3, fine=.8)


def stern(p):
    rim = lambda x: top(np.array(x), STERN)
    for s in (-1, 1):
        q = [[[0, bottom(0, STERN), STERN], [s * WIDE, -EDGE, STERN], [s * WIDE, EDGE, STERN], [0, top(0, STERN), STERN]]]
        p.quads(q, GREY * .7, .7, outward=np.array([[0, 0, -1.0]]), rough=.7, metal=.3, fine=1.0)
    r = rects(rng, -WIDE, WIDE, -80, 100, 34, 6, .3)
    x, y = (r[:, 0] + r[:, 1]) / 2, (r[:, 2] + r[:, 3]) / 2
    far = np.maximum(np.abs(r[:, 0]), np.abs(r[:, 1]))
    ok = (r[:, 3] < top(far, STERN) - .5) & (r[:, 2] > bottom(far, STERN) + .5)
    for cx, cy, cr in [(0, 10, 62), (170, 10, 62), (-170, 10, 62), (80, -15, 25), (-80, -15, 25), (265, -5, 25), (-265, -5, 25)]:
        ok &= np.hypot(np.maximum(np.abs(x - cx) - (r[:, 1] - r[:, 0]) / 2, 0), np.maximum(np.abs(y - cy) - (r[:, 3] - r[:, 2]) / 2, 0)) > cr
    r, x, y = r[ok], x[ok], y[ok]
    lift = rng.uniform(.4, 3.5, len(r))
    p.boxes(np.stack([x, y, STERN - lift / 2], 1), np.stack([(r[:, 1] - r[:, 0]) / 2 - .25, lift / 2, (r[:, 3] - r[:, 2]) / 2 - .25], 1), (1, 0, 0), (0, 0, -1), (0, 1, 0), tones(len(r), GREY, .1), .5, rough=.6, metal=.3, fine=.8)
    keep = rng.random(len(r)) < .3
    lamps(p, np.stack([x, y, STERN - lift - .05], 1)[keep], (1, 0, 0), (0, 0, -1), (0, 1, 0), .4)
    for cx, cy, cr in [(0, 10, 55), (170, 10, 55), (-170, 10, 55), (80, -15, 22), (-80, -15, 22), (265, -5, 22), (-265, -5, 22)]:
        k = cr / 55
        at = np.array([cx, cy, STERN + 2])
        prof = np.array([(0, 61), (5, 60), (7, 55), (13, 54), (15, 57), (19, 57), (21, 52), (40, 47), (42, 49), (46, 49), (46, 45), (24, 42), (8, 30), (4, 16), (-2, 0)]) * k
        p.turned(at, (0, 0, -1), prof, [STEEL, STEEL, DARK, GREY, GREY, STEEL, STEEL, DARK, GREY, DARK, DARK * .8, DARK * .6, rgb("#4a2a20"), rgb("#7a4a30")], 96 if cr > 30 else 56, rough=.45, metal=.6, fine=.8)
        for i in range(36):
            a = i / 36 * 2 * np.pi
            d, e = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0])
            p.boxes((at + (d * 52 + [0, 0, -31]) * k)[None], [[1.2 * k, 1.6 * k, 9 * k]], e, d, (0, 0, 1), GREY, .5, rough=.5, metal=.5)


def belly(p):
    at = np.array([0, bottom(0, -260) + 14, -260.0])
    prof = [(0, 64), (6, 63), (8, 60)] + [(8 + 52 * np.sin(a), 60 * np.cos(a)) for a in np.linspace(.08, np.pi / 2, 12)]
    p.turned(at, (0, -1, 0), prof, [STEEL, DARK] + [HULL * (1 if i % 2 else .9) for i in range(12)], 64, rough=.55, metal=.25, fine=1.0)
    for i in range(12):
        a = i / 12 * 2 * np.pi
        for q in np.linspace(.1, 1.3, 9): p.box(at + np.array([60.6 * np.cos(q) * np.cos(a), -8 - 52.6 * np.sin(q), 60.6 * np.cos(q) * np.sin(a)]), (3, 1.6, 3), STEEL, .3, rough=.5, metal=.5)
    # The hangars: deep bays with lit walls.
    for f0, f1, w, deep in ((-120, 80, 70, 45), (125, 215, 38, 30)):
        y = float(bottom(0, (f0 + f1) / 2)) + 4
        ceiling = y + deep
        p.quads([[[-w, ceiling, f0], [w, ceiling, f0], [w, ceiling, f1], [-w, ceiling, f1]]], DARK * 1.2, .5, outward=np.array([[0, -1.0, 0]]), rough=.7, metal=.3, fine=.8)
        for (a, b) in (((-w, f1), (-w, f0)), ((w, f0), (w, f1)), ((w, f1), (-w, f1)), ((-w, f0), (w, f0))): wall(p, a, b, y - 5, ceiling, dense=1.2, deep=2.5, windows=2.5)
        for x in np.linspace(-w * .8, w * .8, 9): lamps(p, np.stack([np.full(14, x), np.full(14, ceiling - .1), np.linspace(f0 + 8, f1 - 8, 14)], 1), (1, 0, 0), (0, -1, 0), (0, 0, 1), 1.1)
        for f in (f0, f1): p.box((0, y - 3, f), (2 * w + 14, 9, 7), PALE, 1.2, rough=.6, metal=.2, fine=.8)
        for x in (-w, w): p.box((x, y - 3, (f0 + f1) / 2), (7, 9, f1 - f0), PALE, 1.2, rough=.6, metal=.2, fine=.8)


def build():
    ship = Part()
    for up in (1, -1):
        for side in (1, -1): face(ship, up, side)
    trench(ship); superstructure(ship); stern(ship); belly(ship)
    parts = {"hull": ship, "battery": turret(9, 2, 11, 2.6), "ion_small": turret(8, 1, 10, 0, True), "heavy_dual": turret(34, 2, 40, 10), "ion_dual": turret(34, 2, 32, 11, True), "heavy_quad": turret(30, 4, 34, 5.5), "medium": turret(20, 3, 24, 4.6)}
    guns = []

    def put(part, x, f, up, heading, sway):
        s = np.sign(x) if x else 0
        slope = np.array([s * 88 / WIDE, 1, 88 / 1600]) if up > 0 else np.array([s * 68 / WIDE, -1, 68 / 1600])
        y = float(top(np.array(x), f)) if up > 0 else float(bottom(np.array(x), f))
        guns.append((part, (x, y + up * .6, f), slope / np.linalg.norm(slope), heading, sway))
    line = lambda n, x0, x1, f0, f1: zip(np.linspace(x0, x1, n), np.linspace(f0, f1, n))
    for s in (1, -1):
        for x, f in line(20, 110.8, 421.1, 600, -520): put("battery", s * x, f, 1, s * 70, 40)
        for x, f in line(10, 162.5, 406.3, 400, -500): put("battery", s * x, f, -1, s * 70, 40)
        for x, f in line(15, 104.7, 297.2, 500, -420): put("ion_small", s * x, f, 1, s * 60, 35)
        for x, f in line(15, 111.7, 288.5, 450, -420): put("ion_small", s * x, f, -1, s * 60, 35)
        for f in (-150, -260, -370): guns.append(("heavy_dual", (s * 225, float(top(np.array(225.), f)) + .5, f), (s * .176, .983, .05), s * 75, 30))
        guns.append(("ion_dual", (s * 205, float(top(np.array(205.), -40)) + .5, -40), (s * .176, .983, .05), s * 60, 30))
        guns.append(("heavy_quad", (s * 70, float(top(np.array(70.), 175)) + .5, 175), (s * .176, .983, .05), s * 25, 30))
    for f in (360, 490, 620): guns.append(("medium", (0, float(top(np.array(0.), f)) - .4, f), (0, 1, .05), 0, 45))
    for f in (450, 620): guns.append(("medium", (0, float(bottom(np.array(0.), f)) + .4, f), (0, -1, .04), 0, 45))
    assert len(guns) == 135, len(guns)
    save("isd_imperial_1", parts, guns)

    skin = Skin()
    skin.hull([[(0, EDGE, BOW), (3, 0, BOW), (0, -EDGE, BOW), (-3, 0, BOW)], [(0, 100, STERN), (WIDE, 0, STERN), (0, -80, STERN), (-WIDE, 0, STERN)]])
    for outline, low, high in DECKS + [([(34, -396), (40, -430), (40, -500)], 190, 226), ([(26, -388), (108, -408), (112, -432), (92, -466)], 226, 247), ([(22, -398), (30, -414), (30, -450)], 247, 256)]:
        plan = outline + [(-x, f) for x, f in reversed(outline)]
        skin.hull([[(x, y, f) for x, f in plan] for y in (low, high)])
    a8 = np.arange(8) * np.pi / 4
    for x in (-45, 45): skin.hull([[(x + r * np.cos(a), y, -430 + r * np.sin(a)) for a in a8] for y, r in ((247, 6), (254, 10), (263.5, 12.5), (273, 9), (276, 2))])
    skin.hull([[(r * np.cos(a), y, -260 + r * np.sin(a)) for a in a8] for y, r in ((-55, 62), (-70, 60), (-95, 48), (-110, 25), (-114, 4))])
    skin.save("isd_imperial_1")
