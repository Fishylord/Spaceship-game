"""Imperial I Star Destroyer, 1,600 m. Built by tools/models.ps1. Proportions follow the film model and drawings of it from all sides."""
import bmesh
import numpy as np
from shape import *
import kit
from kit import Face, cladding, clutter, fittings, unit
import turrets

HULL, PALE, GREY, DARK, STEEL, GOLD = rgb("#aeb0b0"), rgb("#bcbdbb"), rgb("#8d9091"), rgb("#3a3d40"), rgb("#74787b"), rgb("#ffc560")
BOW, STERN, WIDE, CORNER, EDGE = 1000.0, -600.0, 492.5, -415.0, 12.0
rng = np.random.default_rng(1600)

half_width = lambda f: WIDE * (BOW - f) / (BOW - CORNER)
aft = lambda x: STERN + (CORNER - STERN) * np.abs(x) / WIDE       # the stern is swept forward towards the corners
_part = lambda x, f: (BOW - f) / 1600 - np.abs(x) * (BOW - CORNER) / 1600 / WIDE
top = lambda x, f: EDGE + 113 * _part(x, f)
bottom = lambda x, f: -EDGE - 115 * _part(x, f)
wall_f = lambda x: -530 + 118 * np.abs(x) / 478                   # the stern wall lies inside the overhanging plates


def lit(p, at, x, y, z, half=.3, tall=None, glow=.8):
    at = np.asarray(at, float).reshape(-1, 3)
    if len(at) == 0: return
    a, b = np.broadcast_to(np.asarray(x, float) * half, at.shape), np.broadcast_to(np.asarray(z, float) * (tall or half), at.shape)
    tone = np.where(rng.random((len(at), 1)) < .8, GOLD, rgb("#fff0d0"))
    p.quads(np.stack([at - a - b, at + a - b, at + a + b, at - a + b], 1), tone, 1, outward=np.broadcast_to(y, at.shape), rough=.4, glow=glow * rng.uniform(.3, 1, len(at)))


def strata(p, a, b, low, high, deep=6.0, windows=1.0, dense=1.0, tier=3.6, tone=GREY):
    """A wall under a roof edge, set back by `deep`: broken ledges in many layers, machinery between them, ribs, tanks and short rows of lights.
    a, b: plan points (x, f) of the edge; the wall faces to the left of a -> b, seen from above. low, high: heights at a and at b."""
    a, b, low, high = (np.asarray(q, float) for q in (a, b, low, high))
    long = np.hypot(*(b - a))
    if long < 3: return
    n = np.array([-(b - a)[1] / long, 0, (b - a)[0] / long])
    up = np.array([0, 1.0, 0])

    def at(s, t, o):
        s, t, o = (np.asarray(q, float).reshape(-1, 1) for q in np.broadcast_arrays(s, t, o))
        xf = a + (b - a) * s
        h0, h1 = low[0] + (low[1] - low[0]) * s, high[0] + (high[1] - high[0]) * s
        return np.hstack([xf[:, :1], h0 + (h1 - h0) * t, xf[:, 1:]]) + n * o
    d = unit(at(1., .6, 0.)[0] - at(0., .6, 0.)[0])
    v = unit(up - d * (up @ d))
    tall = (high - low).mean()
    p.quads(at([0, 1, 1, 0], [0, 0, 1, 1], -deep)[None], DARK * 1.3, .6, outward=n[None], rough=.7, metal=.35, fine=.7)
    # Machinery on the back wall.
    k = int(long * tall * .05 * dense)
    s, t = rng.uniform(.004, .996, k), rng.uniform(.03, .97, k)
    size = np.exp(rng.normal(-.15, .55, (k, 2))) * [1.5, .7]
    clutter(p, rng, at(s, t, -deep), d, n, v, np.clip(size, .25, 5), rng.uniform(.15, .75, k) * deep, tone, longest=7)
    # Ledges: thin decks in runs of uneven length and depth. They are what the eye follows.
    levels = max(2, int(round(tall / tier)))
    c, h, tones_ = [], [], []
    for i in range(levels + 1):
        s = rng.uniform(-10, 0)
        while s < long:
            run = min(np.exp(rng.normal(3.3, .6)), 110)
            s0, s1 = max(0, s), min(long, s + run)
            if s1 - s0 > 1.5:
                o = deep * rng.choice([.35, .6, .85, 1.0], p=[.2, .3, .3, .2]) if i < levels else deep
                thick = rng.uniform(.18, .55)
                c.append(at((s0 + s1) / 2 / long, np.clip((i + rng.uniform(-.18, .18)) / levels, .01, .985), -deep + o / 2)[0])
                h.append([(s1 - s0) / 2, o / 2, thick]); tones_.append(HULL * rng.uniform(.82, 1.0) if rng.random() < .6 else tone)
            s += run + rng.uniform(.6, 7)
    p.boxes(np.array(c), np.array(h), d, n, v, np.array(tones_), .5, rough=.6, metal=.2, fine=.7)
    # Uprights of different width, some of them deep blocks that break the lines.
    k = max(1, int(long / 17))
    s, wide = np.sort(rng.uniform(.01, .99, k)), np.exp(rng.normal(.1, .6, k))
    t0, t1 = np.sort(rng.random((2, k)), axis=0); t0, t1 = t0 * .5, .5 + t1 * .5
    o = deep * rng.uniform(.3, .9, k)
    p.boxes(at(s, (t0 + t1) / 2, -deep + o / 2), np.stack([wide, o / 2, (t1 - t0) * tall / 2], 1), d, n, v, kit.tones(rng, k, tone, .08), .45, rough=.6, metal=.3, fine=.7)
    # Tanks standing side by side in open bays.
    if tall > 14:
        for q in rng.uniform(.05, .95, max(1, int(long / 95))):
            m = rng.integers(3, 7); r = min(2.6, tall * .1)
            s = q + (np.arange(m) - m / 2) * r * 2.5 / long
            s = s[(s > .01) & (s < .99)]
            t = rng.uniform(.3, .6); half = r * 2.1 / tall
            p.rods(at(s, t - half, -deep + r * 1.4), at(s, t + half, -deep + r * 1.4), r, kit.tones(rng, len(s), PALE, .05), 14, rough=.5, metal=.4, fine=.5)
            p.rods(at(s, t - half * 1.25, -deep + r * 1.4), at(s, t + half * 1.25, -deep + r * 1.4), r * .65, STEEL, 10, rough=.5, metal=.5, fine=.4)
    # Lights come in short rows on a few decks, never everywhere.
    for _ in range(int(long * tall * .0035 * windows)):
        m, s0, i = rng.integers(3, 15), rng.uniform(.01, .97), rng.integers(0, levels)
        s = s0 + np.arange(m) * rng.choice([1.3, 2.0]) / long
        s = s[s < .99]
        o = rng.uniform(.35, .7) * deep
        p.boxes(at(s.mean(), (i + .5) / levels, -deep + o / 2), [[(s[-1] - s[0]) * long / 2 + .8, o / 2, .55]], d, n, v, tone * .8, .5, rough=.6, metal=.3, fine=.5)
        lit(p, at(s, (i + .5) / levels, -deep + o + .04), d, n, v, .34, .26)


def bodies(skin, plan, h0, h1, zones=None):
    """A convex plan between two height functions, as a solid body."""
    skin.add([(x, h(x, f), f) for x, f in plan for h in (h0, h1)], zones)


def inset(plan, by):
    return [tuple(q) for q in shrink(np.array(plan, float), by)]


def deck(p, skin, plan, height, foot, zones, open_=None, deep=6.0, lip=1.8, big=46, small=13, busy=1.0, windows=1.0):
    """A sloping roof with overhanging edges on a recessed wall. plan: outline of the starboard part, front to back; the wall runs along it.
    open_: how many of its edges, counted from the front, have a wall."""
    count = len(plan) - 1 if open_ is None else open_
    for s in (1, -1):
        c = np.array([(s * x, height(x, f), f) for x, f in plan])
        face = cladding(p, rng, c, (0, 1, 0), HULL, big, small)
        m = area(face.poly) / 1000 * busy
        some = lambda per: int(np.ceil(m * per))
        used = [((np.array([s * 75., 0, -224]) - face.o) @ np.stack([face.x, face.z], 1), 44)] if plan[0] == (0, -92) else []      # under the raised plate
        fittings(p, rng, face, GREY, 1.0, bays=some(.45), runs=some(.7), plates=some(.5), hatches=some(.45), clusters=some(1.1), pale=PALE, taken=used)
        rim = [(a, b) for a, b in zip(face.poly, np.roll(face.poly, -1, 0)) if np.hypot(*(b - a)) > 12]
        for a, b in rim:                                              # a kerb with posts just inside the edge
            d = (b - a) / np.hypot(*(b - a)); e = np.array([-d[1], d[0]])
            q = np.arange(4, np.hypot(*(b - a)) - 4, 5.5)
            c = face.at(a + d * q[:, None] + e * 1.5, .5)
            way = face.x * d[0] + face.z * d[1]
            p.boxes(c, [[1.9, .35, .3]], way, face.n, np.cross(way, face.n), PALE, .7, rough=.6, metal=.2, fine=.4)
        uv = face.scatter(rng, m * .8, 3)
        lit(p, face.at(uv, .75), face.x, face.n, face.z, .2)
        for i in range(count):
            (x0, f0), (x1, f1) = plan[i], plan[i + 1]
            q0, q1 = np.array([s * x0, height(x0, f0), f0]), np.array([s * x1, height(x1, f1), f1])
            down, way = np.array([0, lip, 0]), unit([s * -(f1 - f0), 0, (x1 - x0)])
            p.quads(np.array([[q0 + [0, .3, 0], q1 + [0, .3, 0], q1 - down, q0 - down]]), PALE, .9, outward=way[None], rough=.6, metal=.15, fine=.8)
            p.quads(np.array([[q0 - down, q1 - down, q1 - down - way * deep, q0 - down - way * deep]]), GREY * .7, .5, outward=np.array([[0, -1.0, 0]]), rough=.7, metal=.3, fine=.7)
            e = ((x0, f0), (x1, f1)) if s > 0 else ((-x1, f1), (-x0, f0))
            lo, hi = (foot(x0, f0) - 1, foot(x1, f1) - 1), (q0[1] - lip, q1[1] - lip)
            if s < 0: lo, hi = lo[::-1], hi[::-1]
            strata(p, *e, lo, hi, deep, windows)
        mirror = lambda q: [(s * x, f) for x, f in q]
        bodies(skin, mirror(plan), lambda x, f: height(abs(x), f), lambda x, f: height(abs(x), f) - lip, zones)
        inner = [(max(0, x), f) for x, f in inset(plan, deep * .55)]
        inner += [(0, f) for x, f in inner if x < deep and plan[0][0] == 0]
        bodies(skin, mirror(inner), lambda x, f: height(abs(x), f) - lip, lambda x, f: foot(abs(x), f) - 2, zones)


# ---- the hull

HOLES = [(165, 340, 73), (373, 511, 22)]  # hangars in the belly: from, to, half width
APRON = [(203, -62), (258, -86), (306, -352), (203, -372)]
SLABS = [  # raised second skins on the upper hull: starboard outline, height
    ([(0, 705), (32, 690), (88, 372), (84, 362), (0, 362)], 2.6), ([(0, 505), (20, 500), (40, 364), (0, 364)], 4.6),
    ([(0, 288), (176, 288), (262, 60), (262, -12), (0, -12)], 2.2), ([(132, 188), (192, 168), (186, 96), (132, 104)], 6.0), (APRON, 1.8)]


def on(x, f, up): return np.stack(np.broadcast_arrays(x, top(x, f) if up > 0 else bottom(x, f), f), -1).astype(float)


def ground(x, f):
    """Height of the upper hull with its raised plates."""
    h = 0
    for plan, up in SLABS:
        q = turn_left(plan); e = np.roll(q, -1, 0) - q
        if np.all(e[:, 0] * (f - q[:, 1]) - e[:, 1] * (abs(x) - q[:, 0]) >= 0): h = max(h, up)
    return float(top(np.array(x), f)) + h


def hull(p, skin):
    for up in (1, -1):
        for s in (1, -1):
            out = (0, up, 0)
            strip = 34.0                                                 # rows of long plates that follow the slanted edge
            k = strip / np.cos(np.arctan(WIDE / (BOW - CORNER)))
            inner = lambda f: max(0, half_width(f) - k)
            f_in = BOW - k / WIDE * (BOW - CORNER)                        # where the strips meet at the bow
            # The big face, cut where the hangars are.
            cuts = [BOW - 60, 511, 373, 340, 165, CORNER] if up < 0 else [BOW - 60, 640, 240, -60, CORNER]
            for f1, f0 in zip(cuts, cuts[1:]):
                hole = next((w for a, b, w in HOLES if up < 0 and a <= f0 and f1 <= b), 0)
                f1 = min(f1, f_in)
                plan = [(hole, f0), (inner(f0), f0), (max(hole, inner(f1)), f1), (hole, f1)]
                c = np.array([on(np.array(s * x), np.array(f), up) for x, f in plan])
                c = c[[i for i in range(4) if np.linalg.norm(c[i] - c[i - 1]) > .5]]
                face_cover(p, c, out)
            x1 = inner(CORNER)
            c = np.array([on(np.array(s * x), np.array(f), up) for x, f in [(0, CORNER), (x1, CORNER), (x1, aft(x1)), (0, STERN)]])
            face_cover(p, c, out)
            # Strips along the edge, in overlapping lengths.
            e = unit([WIDE, 0, CORNER - BOW]); side = np.array([-e[2], 0, e[0]])  # side: outwards
            total = np.hypot(WIDE, BOW - CORNER)
            for d0, d1, lift in ((0, 7, .5), (7, 15, .9), (15, 23, .5), (23, strip, .25)):
                at = 26.0
                while at < total - 2:
                    end = min(total, at + rng.uniform(40, 190))
                    if total - end < 25: end = total
                    plan = [np.array([0, 0, BOW]) + e * a - side * d for a, d in ((at, d1), (end, d1), (end, d0), (at, d0))]
                    flat = clip(turn_left(np.array([(w[0], w[2]) for w in plan])), np.array([(0, -2000.), (2000, -2000), (2000, 2000), (0, 2000)]))   # cut at the middle of the ship
                    if len(flat) < 3 or area(np.asarray(flat)) < 1: at = end; continue
                    q = np.array([on(np.array(s * x), np.array(f), up) for x, f in flat])
                    g = Face(q, out)
                    p.plates([g.at(shrink(g.poly, .16))], g.n, lift + rng.uniform(-.1, .25), kit.tones(rng, 1, HULL, .02), rough=.6, metal=.12, fine=1.0)
                    at = end
            q = np.array([on(np.array(s * x), np.array(f), up) for x, f in [(0, BOW), (k, BOW - k * (BOW - CORNER) / WIDE), (0, BOW - k * (BOW - CORNER) / WIDE)]])
            p.plates([q], unit(np.cross(q[1] - q[0], q[2] - q[0])) * (1 if up * np.cross(q[1] - q[0], q[2] - q[0])[1] > 0 else -1), .3, HULL, rough=.6, metal=.12, fine=1.0)
            # Thickness of the plates over the trench and over the stern.
            rim = lambda x, f, t: np.array([s * x, float(top(np.array(x), f) if up > 0 else bottom(np.array(x), f)) - up * t, f], float)
            for (x0, f0), (x1, f1), way, t, back in (((0, BOW), (WIDE, CORNER), [s * side[0], 0, side[2]], 1.6, 15), ((WIDE, CORNER), (0, STERN), [0, 0, -1.0], 5, 0)):
                p.quads(np.array([[rim(x0, f0, -.6), rim(x1, f1, -.6), rim(x1, f1, t), rim(x0, f0, t)]]), PALE, .9, outward=np.array([way]), rough=.6, metal=.15, fine=.8)
                if back: p.quads(np.array([[rim(x0, f0, t), rim(x1, f1, t), rim(x1 - back, f1, t), rim(0, f0 - 40, t)]]), GREY * .6, .5, outward=np.array([[0, -up, 0.]]), rough=.7, metal=.3, fine=.8)
                else: p.quads(np.array([[rim(x0, f0, t), rim(x1, f1, t), rim(0, -528, t + 1), rim(478, -412, t)]]), GREY * .7, .5, outward=np.array([[0, -up, 0.]]), rough=.7, metal=.3, fine=.8)
            # A comb of long fins along the stern edge.
            x = np.linspace(40, 300, 22)
            f = aft(x) + 20
            slope = unit(np.array([s * 113 * 1415 / 1600 / WIDE, up, up * 113 / 1600]))
            fwd = unit(np.cross(np.array([1.0, 0, 0]) * s, slope)); fwd *= np.sign(fwd[2])
            p.boxes(on(s * x, f, up) + slope * .9, np.stack([np.full(22, 1.0), np.full(22, 1.0), rng.uniform(7, 13, 22)], 1), np.cross(slope, fwd), slope, fwd, STEEL, .5, rough=.5, metal=.3, fine=.6)
            # Solid bodies: the wedge, and the plate that hangs over the stern.
            h = lambda x, f: float(top(np.array(x), f) if up > 0 else bottom(np.array(x), f))
            skin.add([(0, up * EDGE, BOW), (s * WIDE, up * EDGE, CORNER), (0, up * EDGE, -530), (0, h(0, -530), -530), (s * 478, h(478, -412), -412)])
            skin.add([(0, h(0, -528), -528), (0, h(0, STERN), STERN), (0, h(0, STERN) - up * 5, STERN), (0, h(0, -528) - up * 5, -528), (s * WIDE, up * EDGE, CORNER), (s * WIDE, up * (EDGE - 1), CORNER)])
    for s in (1, -1): skin.add([(0, y, BOW - 24) for y in (-12, 12)] + [(s * (WIDE - 15), y, CORNER + 3) for y in (-12, 12)] + [(0, y, -528) for y in (-12, 12)])
    for plan, h in SLABS:
        for s in (1, -1):
            c = np.array([on(np.array(s * x), np.array(f), 1) for x, f in plan])
            f = cladding(p, rng, c + [0, h, 0], (0, 1, 0), HULL, 60, 17)
            m, r = c.mean(0), np.roll(c, -1, 0)
            for a, b in zip(c, r):
                if abs(a[0]) < .1 and abs(b[0]) < .1: continue
                p.quads(np.array([[a, b, b + [0, h, 0], a + [0, h, 0]]]), GREY, .7, outward=((a + b) / 2 - m)[None], rough=.6, metal=.2, fine=.8)
                k = int(np.linalg.norm(b - a) / 5)  # small gear at the foot of the step
                t = rng.random((k, 1))
                clutter(p, rng, a + (b - a) * t + unit((a + b) / 2 - m) * 1.2, unit(b - a), (0, 1, 0), np.cross(unit(b - a), (0, 1, 0)), np.exp(rng.normal(-.3, .4, (k, 2))), h * rng.uniform(.4, .9, k), GREY, longest=4)
            m = area(f.poly) / 10000
            fittings(p, rng, f, GREY, 1.0, bays=int(np.ceil(m)), runs=int(np.ceil(m * 1.5)), plates=int(np.ceil(m)), hatches=int(np.ceil(m * 1.5)), clusters=int(np.ceil(m * 2)), pale=PALE)
            skin.add(np.concatenate([c, c + [0, h, 0]]))


def face_cover(p, corners, out):
    f = cladding(p, rng, corners, out, HULL, 95, 20)
    # Details far smaller than the plates: they give away the size of the ship.
    m = area(f.poly) / 10000
    some = lambda per: int(np.ceil(m * per))
    fittings(p, rng, f, GREY, 1.0, bays=some(.7), runs=some(1.5), plates=some(.8), hatches=some(1.1), clusters=some(1.5), pale=PALE)
    uv = f.scatter(rng, m * 2.5, 4)
    lit(p, f.at(uv, .75), f.x, f.n, f.z, .2)


def trench(p):
    """The slit between the upper and lower hull, full of docks and machinery, with four lit harbours on each side."""
    for s in (1, -1):
        a, b = (s * 2.0, BOW - 22), (s * (WIDE - 2), CORNER)
        ends = (a, b) if s > 0 else (b, a)
        strata(p, *ends, (-EDGE + 1.6,) * 2, (EDGE - 1.6,) * 2, 12, 1.4, 1.5, 3.4, GREY * .8)
        way = unit(np.array([b[0] - a[0], 0, b[1] - a[1]])); n = np.array([-way[2], 0, way[0]]) * s
        for f in (783, 548, 77, -294):
            c = np.array([s * half_width(f), 0, f]) - n * 9
            p.boxes(c[None] - n * 1.5, [[15, 1.5, 9]], way, n, (0, 1, 0), DARK, .5, rough=.6, metal=.4, fine=.6)
            k = 90
            at = c + way * rng.uniform(-14, 14, (k, 1)) + np.array([0, 1.0, 0]) * rng.uniform(-8, 8, (k, 1))
            lit(p, at + n * .1, way, n, (0, 1, 0), .8, .5, 1.0)
            for h in (-5, 1, 6): p.boxes(c[None] + n * 2 + [0, h, 0], [[15, 2.4, .4]], way, n, (0, 1, 0), PALE, .7, rough=.6, metal=.2, fine=.5)
            for q in (-15, 15): p.boxes(c[None] + way * q, [[1.6, 7, 10]], way, n, (0, 1, 0), HULL, .7, rough=.6, metal=.2, fine=.6)
    # Rounded machinery at the very tip.
    for h, r, f in ((-6, 9, 968), (0, 11, 972), (6, 9, 968)):
        p.turned(np.array([0, h - 2.4, f]), (0, 1, 0), [(0, r * .7), (.5, r), (2.2, r), (2.6, r * .8), (3.6, r * .75), (4.8, r)], [STEEL, GREY, DARK, STEEL, GREY], 28, rough=.5, metal=.4, fine=.6)
    k = 60
    t = rng.uniform(0, 1, k)
    clutter(p, rng, np.stack([rng.uniform(-9, 9, k), rng.uniform(-9, 9, k), 966 + 12 * t], 1), (1, 0, 0), (0, 0, 1), (0, 1, 0), rng.uniform(.4, 1.6, (k, 2)), rng.uniform(2, 9, k), STEEL, longest=4)


# ---- the superstructure

D1 = lambda x, f: 118 + (144 - f) * .05 - .24 * x
D2 = lambda x, f: 147 + (24 - f) * .036 - .16 * x
D3 = lambda x, f: 176 - f * .055 - .21 * x
D4 = lambda x, f: 190 + (-92 - f) * .052 - .19 * x
S1 = lambda x, f: 105 + (-20 - f) * .029 - .2 * (x - 168)
S2 = lambda x, f: 90 + (-325 - f) * .03 - .2 * (x - 201)
S3 = lambda x, f: 92 - .22 * (x - 150)


def superstructure(p, skin):
    low = lambda x, f: float(top(np.array(x), f))
    deck(p, skin, [(0, 146), (103, 111), (120, 20), (120, -10), (0, -10)], D1, low, ["terrace_front"], open_=3)
    deck(p, skin, [(150, 24), (184, -18), (184, -96), (150, -96)], S3, low, ["terrace_side"], open_=2, small=9)
    deck(p, skin, [(150, -30), (201, -83), (201, -470), (150, -488)], S1, low, ["terrace_side"], open_=3)
    deck(p, skin, [(180, -326), (227, -338), (227, -476), (180, -492)], S2, low, ["terrace_side"], open_=3, small=9)
    deck(p, skin, [(0, 24), (168, 2), (168, -504), (60, -536), (0, -536)], D2, low, ["terrace_fwd", "terrace_aft"], open_=3, deep=7)
    under = lambda x, f: D2(x, f) - 1
    deck(p, skin, [(0, -4), (110, -19), (112, -114), (0, -114)], D3, under, ["terrace_top"], open_=2)
    deck(p, skin, [(0, -92), (125, -110), (125, -455), (40, -476), (0, -476)], D4, under, ["terrace_top"], open_=3, deep=7)
    # The block in the prow of the second deck, with its five upright slots, and raised plates on the roofs.
    side = [(-11, 147), (19, 147), (19, 151), (17.2, 161.5), (14, 164), (-6, 164), (-11, 159)]       # seen from the side: leaning front, sloping back
    for s in (1, -1):
        p.plates([np.array([(s * 27, y, f) for f, y in side])], (s, 0, 0), 0.0, PALE, rough=.6, metal=.15, fine=1.0)
        p.plates([np.array([(s * 27, y, f) for f, y in ((-7, 150), (-7, 158), (-3, 161), (12, 161), (14, 151))])], (s, 0, 0), .5, HULL, rough=.6, metal=.15, fine=.8)
        for f in np.linspace(-4, 11, 6): p.box((s * 27.6, 155.5, f), (.5, 6.4, .9), DARK, 0, rough=.6, metal=.3)
    for (f0, y0), (f1, y1) in zip(side[1:], side[2:]):
        n = unit((0, f0 - f1, y1 - y0)); n = n if n @ np.array([0, (y0 + y1) / 2 - 154, (f0 + f1) / 2 - 4]) > 0 else -n
        cladding(p, rng, [(-27, y0, f0), (27, y0, f0), (27, y1, f1), (-27, y1, f1)], n, PALE, 14, 4, along=(1, 0, 0), lifts=(.05, .09, .14, .2), gap=.12)
    lean, out = unit((0, 10.5, -1.8)), unit((0, 1.8, 10.5))
    front = lambda x, t, lift=0.: np.array([x, 151.2, 18.97]) + lean * t + out * lift
    for x in np.linspace(-15, 15, 5):                                 # five deep slots, each with a frame, a sill and slats
        p.boxes(front(x, 4.6, .2)[None], [[1.7, 4.0, .15]], (1, 0, 0), lean, out, DARK, .5, rough=.7, metal=.3)
        for e in (-1.95, 1.95): p.boxes(front(x + e, 4.6, .45)[None], [[.32, 4.5, .55]], (1, 0, 0), lean, out, HULL, .8, rough=.6, metal=.2, fine=.4)
        for t in (.35, 8.85): p.boxes(front(x, t, .5)[None], [[2.3, .35, .65]], (1, 0, 0), lean, out, HULL, .8, rough=.6, metal=.2, fine=.4)
        for t in np.linspace(1.4, 7.8, 6): p.boxes(front(x, t, .4)[None], [[1.6, .16, .3]], (1, 0, 0), lean, out, GREY, .5, rough=.6, metal=.3, fine=.3)
        lit(p, front(x, 2.1, .42)[None], (1, 0, 0), out, lean, .5, .15)
    for x in (-23, 23):
        p.rods(np.array([(x + d, 164, f) for d in (-1.2, 1.2) for f in (-4,)]), np.array([(x + d, 164, f) for d in (-1.2, 1.2) for f in (12,)]), np.full(2, .7), STEEL, 10, rough=.5, metal=.5, fine=.3)
    skin.add([(x, y, f) for x in (-27, 27) for y in (147, 164.5) for f in (-11, 19)], ["terrace_fwd"])
    for h, plan, up, zone in ((D4, [(52, -190), (92, -190), (92, -258), (62, -258), (52, -248)], 3.0, "terrace_top"), (D3, [(20, -40), (58, -46), (58, -88), (20, -88)], 2.2, "terrace_top"), (D2, [(132, -300), (158, -300), (158, -440), (132, -440)], 2.0, "terrace_aft"), (D1, [(34, 96), (70, 86), (74, 44), (34, 44)], 2.2, "terrace_front")):
        for s in (1, -1):
            c = np.array([(s * x, h(x, f), f) for x, f in plan])
            q = cladding(p, rng, c + [0, up, 0], (0, 1, 0), PALE, 24, 8)
            m = c.mean(0)
            for a, b in zip(c, np.roll(c, -1, 0)): p.quads(np.array([[a, b, b + [0, up, 0], a + [0, up, 0]]]), GREY, .7, outward=((a + b) / 2 - m)[None], rough=.6, metal=.2, fine=.7)
            fittings(p, rng, q, GREY, .8, bays=3, runs=3, hatches=4, clusters=3, pale=HULL)
            skin.add(np.concatenate([c, c + [0, up, 0]]), [zone])
    # Machinery along the ridges, where the two roof halves meet.
    for h, f0, f1, k in ((D1, 125, 36, 34), (D2, -2, -18, 8), (D3, -14, -90, 26), (D4, -104, -335, 90)):
        f = rng.uniform(f1, f0, k); x = rng.normal(0, 3.5, k)
        clutter(p, rng, np.stack([x, h(np.abs(x), f), f], 1), (1, 0, 0), (0, 1, 0), (0, 0, 1), np.exp(rng.normal(.4, .5, (k, 2))), rng.uniform(1.0, 4.0, k), GREY, longest=9)
    # The gallery on the ridge of the hull ahead of the terraces.
    y = lambda f: float(top(np.array(0.), f))
    for s in (1, -1):
        a, b = ((0, 230), (17, 226)) if s > 0 else ((-17, 226), (0, 230))
        strata(p, a, b, (y(228) - 2,) * 2, (y(228) + 11,) * 2, 3, 1)
        a, b = ((17, 226), (17, 128)) if s > 0 else ((-17, 128), (-17, 226))
        hs = (y(226) + 11, y(128) + 13) if s > 0 else (y(128) + 13, y(226) + 11)
        ls = (y(226) - 3, y(128) - 3) if s > 0 else (y(128) - 3, y(226) - 3)
        strata(p, a, b, ls, hs, 4, 1.5, tier=2.6)
        q = cladding(p, rng, [(0, y(230) + 11.5, 230), (s * 17, y(226) + 11.2, 226), (s * 17, y(128) + 13, 128), (0, y(128) + 13.3, 128)], (0, 1, 0), PALE, 18, 5)
        fittings(p, rng, q, GREY, .55, bays=4, runs=6, plates=3, hatches=5, clusters=5, pale=PALE)
    skin.add([(x, y(f) + h, f) for x in (-15.5, 15.5) for f, h in ((228, 11), (228, -3), (128, 13), (128, -3))], ["terrace_front"])


def tower(p, skin):
    """The great fin that carries the command head, and the head itself."""
    wide = lambda h: 38 - (h - 120) * 15 / 172
    for s in (1, -1):
        for outline in ([(-598, 118), (-598, 157), (-481, 292), (-404, 291), (-404, 118)], [(-404, 118), (-404, 240), (-347, 240), (-347, 118)]):
            f = cladding(p, rng, [(s * wide(h), h, z) for z, h in outline], (s, 0, 0), HULL * .96, 44, 12, along=(0, 0, 1))
            uv = f.scatter(rng, area(f.poly) * .018, 2, lambda q: q[:, 1] > 160)
            clutter(p, rng, f.at(uv, .2), f.x, f.n, f.z, np.clip(np.exp(rng.normal(0, .55, (len(uv), 2))), .3, 5), rng.uniform(.5, 2.2, len(uv)), GREY, longest=8)
            lit(p, f.at(uv[::16], 2.3), f.x, f.n, f.z, .3)
            skin.add([(q * wide(h), h, z) for q in (0, s) for z, h in outline], ["tower_neck"])
        for h in (176, 208, 246): p.boxes([[s * (wide(h) + .5), h, -470 + (h - 176) * .28]], [[.5, .5, 74 - (h - 176) * .5]], (s, 0, 0), (0, 1, 0), (0, 0, 1), PALE, .7, rough=.6, metal=.2, fine=.5)
    # The sloping back: two rails, ten rungs, and machinery below them.
    back = lambda t, x, o=0.: np.array([x, 157 + 135 * t, -598 + 117 * t]) + unit([0, 117, -135.]) * o
    n, up = unit([0, 117, -135.]), unit([0, 135., 117])
    c = np.array([back(0, -wide(157)), back(0, wide(157)), back(1, wide(292)), back(1, -wide(292))])
    p.quads(c[None] - n * 3, DARK * 1.5, .6, outward=n[None], rough=.7, metal=.3, fine=.8)
    for s in (1, -1):
        a, b = back(0, s * (wide(157) - 2.5)), back(1, s * (wide(292) - 2.5))
        p.boxes(((a + b) / 2)[None], [[2.5, 2.2, np.linalg.norm(b - a) / 2]], (1, 0, 0), n, unit(b - a), PALE, .8, rough=.6, metal=.15, fine=.8)
    for t in np.linspace(.40, .93, 10): p.boxes(back(t, 0, -.8)[None], [[wide(157 + 135 * t) - 5, 1.4, 3.2]], (1, 0, 0), n, up, HULL, .7, rough=.6, metal=.2, fine=.8)
    k = 260
    t, x = rng.uniform(.02, .37, k), rng.uniform(-1, 1, k) * 28
    clutter(p, rng, np.array([back(a, b, -3) for a, b in zip(t, x)]), (1, 0, 0), n, up, np.exp(rng.normal(.2, .5, (k, 2))), rng.uniform(1, 5, k), GREY, longest=9)
    for x in (-14, 0, 14): p.rods(back(.03, x, -1)[None], back(.36, x * .9, -1)[None], 1.6, STEEL, 12, rough=.5, metal=.5)
    p.quads(np.array([[(-wide(157), 157, -598), (wide(157), 157, -598), (wide(118), 118, -598), (-wide(118), 118, -598)]]), HULL, .8, outward=np.array([[0, 0, -1.0]]), rough=.6, metal=.2, fine=1.0)
    for x in np.linspace(-28, 28, 7): p.boxes([[x, 138, -599]], [[.8, 1.4, 18]], (1, 0, 0), (0, 0, -1), (0, 1, 0), PALE, .7, rough=.6, metal=.2)
    p.quads(np.array([[(-23, 292, -481), (23, 292, -481), (23, 291, -404), (-23, 291, -404)]]), HULL, 1, outward=np.array([[0, 1.0, 0]]), rough=.6, metal=.2, fine=1.0)
    strata(p, (-29, -346), (29, -346), (196, 196), (238, 238), 3.5, 1.2)
    head(p, skin)


def head(p, skin):
    # Corners of the face: top middle, top corner, bottom corner, bottom middle. The front leans a little, the back a lot.
    A = {"tm": (0, 305), "tc": (132, 283), "bc": (134, 244), "bm": (0, 232)}
    front = {"tm": -300, "tc": -302, "bc": -313, "bm": -315}
    rear = {"tm": -408, "tc": -408, "bc": -432, "bm": -436}
    P = lambda k, s, z, d=0.: np.array([s * A[k][0], A[k][1], z[k] + d], float)
    for s in (1, -1):
        for a, b, out, tone in (("tm", "tc", (0, 1, 0), HULL), ("bc", "bm", (0, -1, 0), HULL * .94)):
            f = cladding(p, rng, [P(a, s, front), P(b, s, front), P(b, s, rear), P(a, s, rear)], out, tone, 32, 9, along=(1, 0, 0))
            clear = [((np.array([s * x, 290., z]) - f.o) @ np.stack([f.x, f.z], 1), r) for x, z, r in ((0, -340, 34), (102, -331, 24))] if a == "tm" else []
            fittings(p, rng, f, GREY, .8, bays=5, runs=9, plates=5, hatches=6, clusters=14, pale=PALE, taken=clear)
        f = cladding(p, rng, [P("tc", s, front), P("bc", s, front), P("bc", s, rear), P("tc", s, rear)], (s, 0, 0), GREY, 26, 8)
        for t in np.linspace(.06, .94, 7):  # upright frames on the ends of the head
            a, b = P("tc", s, front) * (1 - t) + P("tc", s, rear) * t, P("bc", s, front) * (1 - t) + P("bc", s, rear) * t
            p.boxes(((a + b) / 2 + [s * 1.2, 0, 0])[None], [[1.3, 1.6, np.linalg.norm(a - b) / 2]], (0, 0, 1), (s, 0, 0), unit(a - b), PALE, .7, rough=.6, metal=.2, fine=.6)
        uv = f.scatter(rng, 90, 2)
        clutter(p, rng, f.at(uv, .2), f.x, f.n, f.z, np.exp(rng.normal(.1, .5, (len(uv), 2))), rng.uniform(.5, 1.8, len(uv)), GREY, longest=6)
        f = cladding(p, rng, [P("tm", s, rear), P("tc", s, rear), P("bc", s, rear), P("bm", s, rear)], (0, 0, -1), GREY, 30, 8, along=(1, 0, 0))
        uv = f.scatter(rng, 380, 2)
        clutter(p, rng, f.at(uv, .2), f.x, f.n, f.z, np.exp(rng.normal(.2, .5, (len(uv), 2))), rng.uniform(.8, 3, len(uv)), GREY, longest=9)
        names = ["bridge", "dome"]
        skin.add([P(k, q, z) for q in (0, s) for k in A for z in (front, rear)], names)
    # The face: a frame, and behind it layer upon layer of machinery.
    deep = 7.0
    over = lambda x: 305 - np.abs(x) * 22 / 132
    under = lambda x: 232 + np.abs(x) * 12 / 134
    face_f = lambda y: -300 - (305 - y) * 15 / 73
    at = lambda x, y, d=0.: np.stack(np.broadcast_arrays(x, y, face_f(np.asarray(y, float)) + d), -1).astype(float)
    ring = [("tm", 1), ("tc", 1), ("bc", 1), ("bm", 1), ("bc", -1), ("tc", -1)]
    o = np.array([[s * A[k][0], A[k][1]] for k, s in ring], float)
    i = np.array([[s * (A[k][0] - (7 if A[k][0] else 0)), A[k][1] + {"tm": -6, "tc": -6, "bc": 4, "bm": 5}[k]] for k, s in ring], float)
    for a in range(6):
        b = (a + 1) % 6
        O0, O1, I0, I1 = at(*o[a], .6), at(*o[b], .6), at(*i[a], .6), at(*i[b], .6)
        p.quads(np.array([[O0, O1, I1, I0]]), PALE, 1, outward=np.array([[0, 0, 1.0]]), rough=.6, metal=.15, fine=.8)
        p.quads(np.array([[I0, I1, I1 - [0, 0, deep + .6], I0 - [0, 0, deep + .6]]]), GREY, .5, outward=(np.array([0, 268, -310]) - (I0 + I1) / 2)[None], rough=.6, metal=.3, fine=.6)
    p.quads(at(i[[0, 1, 2, 3], 0], i[[0, 1, 2, 3], 1], -deep)[None], DARK * 1.4, .6, outward=np.array([[0, 0, 1.0]]), rough=.7, metal=.35, fine=.6)
    p.quads(at(i[[0, 5, 4, 3], 0], i[[0, 5, 4, 3], 1], -deep)[None], DARK * 1.4, .6, outward=np.array([[0, 0, 1.0]]), rough=.7, metal=.35, fine=.6)
    X, Y, N = np.array([1.0, 0, 0]), unit([0, 1, .205]), unit([0, -.205, 1])
    k = 1500
    x = rng.uniform(-124, 124, k); t = rng.uniform(.02, .98, k)
    y = (under(x) + 6) * (1 - t) + (over(x) - 7) * t
    clutter(p, rng, at(x, y, -deep), X, N, Y, np.clip(np.exp(rng.normal(-.05, .5, (k, 2))) * [1.5, .75], .25, 5), rng.uniform(1.0, 6.0, k), GREY, longest=8)
    for s in (1, -1):
        for row in np.linspace(.08, .92, 12):  # ledges that follow the slope of the face, broken in uneven runs
            q = rng.uniform(10, 24)
            while q < 122:
                run = min(np.exp(rng.normal(2.7, .5)), 122 - q)
                m = q + run / 2
                h = (under(m) + 6) * (1 - row) + (over(m) - 7) * row
                slope = (12 / 134) * (1 - row) - (22 / 132) * row
                d = rng.uniform(2.5, 6.4)
                p.boxes(at(s * m, h, -deep + d / 2)[None], [[run / 2, d / 2, rng.uniform(.25, .8)]], unit([1, s * slope, 0]), N, Y, HULL * rng.uniform(.8, 1.0), .5, rough=.6, metal=.2, fine=.6)
                q += run + rng.uniform(.8, 5)
        for q, w, h in ((34, 9, 9), (62, 12, 7), (92, 8, 11), (112, 6, 8)):  # larger blocks and round ports
            y = (over(q) + under(q)) / 2 + rng.uniform(-8, 8)
            p.boxes(at(s * q, y, -deep + 3)[None], [[w, 3, h]], X, N, Y, HULL * .95, .6, rough=.6, metal=.2, fine=.7)
            c = at(s * q, y, -deep + 6)[None]
            clutter(p, rng, c + X * rng.uniform(-.8, .8, (9, 1)) * w + Y * rng.uniform(-.8, .8, (9, 1)) * h, X, N, Y, np.exp(rng.normal(.1, .4, (9, 2))), rng.uniform(.6, 1.8, 9), STEEL, longest=5)
        for q in (47, 79): p.rods(at(s * q, 276, -deep), at(s * q, 276, -1.5), 4.2, GREY, 24, rough=.5, metal=.4, fine=.4); p.rods(at(s * q, 276, -deep), at(s * q, 276, -.6), 2.6, DARK, 20, rough=.5, metal=.4)
    # The bridge itself: a block in the middle with a dark band of windows, and a comb of small fins below it.
    p.box((0, 274, face_f(274) - 1.0), (24, 40, 9), HULL, 1.2, rough=.6, metal=.2, fine=.7)
    p.box((0, 295, face_f(295) - .5), (17, 13, 12), PALE, 1, rough=.6, metal=.2, fine=.7)
    p.box((0, 271, face_f(271) + 3.4), (30, 3.4, 2.6), DARK, .3, rough=.3, metal=.5)
    lit(p, at(np.linspace(-13.4, 13.4, 19), 271.2, 4.8), X, (0, 0, 1), (0, 1, 0), .45, .8, .7)
    p.box((0, 267, face_f(267) + 3.2), (34, 2, 4), PALE, .4, rough=.6, metal=.2, fine=.5)
    p.boxes(at(np.linspace(-44, 44, 23), 247, -deep + 5), [[.7, 1.6, 2.4]], X, N, Y, PALE, .7, rough=.6, metal=.2)
    p.boxes(at([0.], [243.8], -deep + 4.4), [[46, 3.6, .8]], X, N, Y, PALE, .7, rough=.6, metal=.2, fine=.5)
    m, v = rng.uniform(-118, 118, 130), rng.uniform(.1, .9, 130)
    lit(p, at(m, (under(m) + 6) * (1 - v) + (over(m) - 7) * v, -.7), X, N, Y, .3)
    # Shield generator domes: geodesic balls on a ring of struts.
    b = bmesh.new(); bmesh.ops.create_icosphere(b, subdivisions=2, radius=1.0)
    ball = np.array([[q.co[:] for q in f.verts] for f in b.faces]); b.free()
    for s in (1, -1):
        c = np.array([s * 102.0, 312, -331]); r = 15.5
        q = ball * r
        m = q.mean(1, keepdims=True)
        n = m[:, 0] / np.linalg.norm(m[:, 0], axis=1, keepdims=True)
        p.quads(np.concatenate([q, q[:, 2:]], 1) + c, STEEL * .7, 1, outward=n, rough=.6, metal=.3)
        plate = m + (q - m) * .955 + n[:, None] * .28
        p.quads(np.concatenate([plate, plate[:, 2:]], 1) + c, kit.tones(rng, len(q), PALE, .03), 1, outward=n, rough=.5, metal=.15, fine=.5)
        foot = over(102.0)
        a = np.arange(12) * np.pi / 6
        circle = lambda rad, h: np.stack([c[0] + rad * np.cos(a), np.full(12, h) if np.ndim(h) == 0 else h, c[2] + rad * np.sin(a)], 1)
        p.rods(circle(12.5, foot - 2), circle(12.5, 309), .55, STEEL, 8, rough=.4, metal=.5)
        p.rods(circle(12.5, foot - 2), np.roll(circle(12.5, 304), 1, 0), .3, STEEL, 6, rough=.4, metal=.5)
        for h in (foot + 5, 302, 309): p.rods(circle(12.5, h), np.roll(circle(12.5, h), 1, 0), .4, PALE, 6, rough=.4, metal=.4)
        p.turned(np.array([c[0], foot - 3, c[2]]), (0, 1, 0), [(0, 15), (2.4, 15), (3.0, 13.6), (3.0, 0)], [HULL, PALE, GREY], 24, rough=.6, metal=.2, fine=.6)
        for h in (300, 306): p.boxes([[c[0] + 16.5 * w, h + 7, c[2]] for w in (-1, 1)], [[1.4, 2.4, 1.8]], X, (0, 1, 0), (0, 0, 1), GREY, .6, rough=.5, metal=.4)
        a8 = np.arange(8) * np.pi / 4
        skin.hull([[(c[0] + q * np.cos(w), c[1] + h, c[2] + q * np.sin(w)) for w in a8] for h, q in ((-r, 5), (-r * .7, r * .74), (0, r * 1.02), (r * .7, r * .74), (r, 4))], ["dome"])
        skin.hull([[(c[0] + 13 * np.cos(w), h, c[2] + 13 * np.sin(w)) for w in a8] for h in (foot - 3, 306)], ["dome"])
    # The scanner between them: a long base, crossed struts, and a wide dish with a comb of receivers.
    base = 303.0
    p.box((0, base + 1.5, -340), (60, 6, 34), GREY, 1, rough=.6, metal=.3, fine=.7)
    for s in (1, -1):
        p.boxes([[s * 28, base + 5.4, -334]], [[18, .9, 9]], unit([1, -s * .06, 0]), (0, 1, 0), (0, 0, 1), PALE, .8, rough=.5, metal=.3, fine=.5)
        for z in (-344, -324):
            p.rods([[s * 24, base + 6, z]], [[s * 2, base + 15, -334]], 1.2, PALE, 10, rough=.4, metal=.5)
            p.rods([[s * 2, base + 13, -334]], [[s * 26, base + 21.5, z]], 1.4, PALE, 10, rough=.4, metal=.5)
        p.box((s * 15, base + 14, -334), (7, 6, 12), GREY, .6, rough=.5, metal=.4, fine=.5)
        p.boxes([[s * 23, base + 22.8, -334]], [[23, 1.0, 9]], unit([1, s * .05, 0]), unit([-s * .05, 1, 0]), (0, 0, 1), HULL, .8, rough=.5, metal=.3, fine=.5)
        for z in (-343.5, -324.5): p.boxes(np.stack([np.linspace(2, 44, 15) * s, np.linspace(base + 21, base + 23.4, 15), np.full(15, z)], 1), [[.8, 2.2, .7]], X, (0, 1, 0), (0, 0, 1), PALE, .8, rough=.5, metal=.3)
    p.rods([[0, base, -334]], [[0, base + 24, -334]], 3.4, STEEL, 20, rough=.4, metal=.5)
    clutter(p, rng, np.stack([rng.uniform(-28, 28, 90), np.full(90, base + 4.5), rng.uniform(-355, -325, 90)], 1), X, (0, 1, 0), (0, 0, 1), np.exp(rng.normal(-.1, .4, (90, 2))), rng.uniform(1, 4, 90), STEEL, longest=6)
    skin.add([(x, y, z) for x in (-46, 46) for y in (base + 19.5, base + 25.5) for z in (-344, -324)], ["bridge"])
    skin.add([(x, y, z) for x in (-28, 28) for y in (base - 6, base + 7) for z in (-357, -323)], ["bridge"])
    skin.add([(x, y, z) for x in (-18, 18) for y in (base + 6, base + 20) for z in (-341, -327)], ["bridge"])


# ---- stern and belly

DRIVES = [(0, 0, 58), (221, 0, 58), (-221, 0, 58), (112, 47, 27), (-112, 47, 27), (112, -47, 27), (-112, -47, 27)]


def stern(p, skin):
    for s in (1, -1):
        c = [(0, 114, -530), (s * 478, 10, -412), (s * 478, -10, -412), (0, -114, -530)]
        f = cladding(p, rng, c, (0, 0, -1), GREY, 70, 18, along=(s, 0, .25), lifts=(.3, .8, 1.6, 3.0))

        def clear(q): return np.all([np.hypot(q[:, 0] - x, q[:, 1] - y) > r * 1.12 for x, y, r in DRIVES], axis=0)
        uv = f.scatter(rng, 1500, 4, clear)
        uv = uv[np.sin(uv[:, 0] * .045) * np.cos(uv[:, 1] * .06) + rng.normal(0, .4, len(uv)) > -.1]
        clutter(p, rng, f.at(uv, .5), f.x, f.n, f.z, np.clip(np.exp(rng.normal(.45, .6, (len(uv), 2))), .4, 8), rng.uniform(1.5, 8, len(uv)), GREY, longest=16)
        lit(p, f.at(uv[::9], 8.2), f.x, f.n, f.z, .4)
        for up in (1, -1):
            for q in range(5):  # thick pipes that climb from the drives to the edges
                a = np.array([s * (16 + q * 7), up * 62, wall_f(16) - 5]); b = np.array([s * (8 + q * 5), up * 100, wall_f(8) - 7])
                p.rods([a], [b], 2.3, kit.tones(rng, 1, PALE, .05), 12, rough=.45, metal=.4, fine=.4)
            for x0 in (300, 330, 356, 380):
                h = 12 + 100 * _part(x0, wall_f(x0))
                p.boxes([[s * x0, up * h * .45, wall_f(x0) - 2]], [[10, 2, h * .36]], unit([s, 0, .25]), unit([s * .25, 0, -1]), (0, 1, 0), PALE, .7, rough=.6, metal=.2, fine=.9)
        for x0 in (408, 446): p.boxes([[s * x0, 0, wall_f(x0) - 6]], [[3, 7, 12 + 100 * _part(x0, wall_f(x0) + 8)]], unit([s, 0, .25]), unit([s * .25, 0, -1]), (0, 1, 0), HULL, .7, rough=.6, metal=.2, fine=.8)
    for cx, cy, r in DRIVES:
        k, z, long = r / 58, wall_f(cx), 74 if r > 30 else 40
        prof = np.array([(-.10, 1.12), (.02, 1.10), (.05, 1.0), (.10, .99), (.13, 1.06), (.20, 1.06), (.23, .93), (.60, 1.0), (.86, 1.0), (.88, 1.03), (1, 1.03), (1, .96), (.50, .84), (.16, .48), (.10, .22), (.0, 0)]) * [long, r]
        p.turned(np.array([cx, cy, z]), (0, 0, -1), prof, [STEEL, GREY, DARK, GREY, PALE, STEEL, HULL, HULL, DARK, PALE, GREY, DARK * 1.4, DARK, rgb("#24425a"), rgb("#7ab8e8")], 96 if r > 30 else 56, rough=.45, metal=.55, fine=.8)
        m = 48 if r > 30 else 28
        a = np.arange(m) / m * 2 * np.pi
        d, e = np.stack([np.cos(a), np.sin(a), a * 0], 1), np.stack([-np.sin(a), np.cos(a), a * 0], 1)
        c = np.array([cx, cy, z])
        p.boxes(c + d * r * .985 - [0, 0, long * .56], [[r * .011, r * .035, long * .28]], e, d, (0, 0, 1), GREY, .6, rough=.5, metal=.5)     # ribs outside
        p.boxes(c + d * r * .90 - [0, 0, long * .74], [[r * .012, r * .04, long * .22]], e, -d, (0, 0, 1), STEEL, .5, rough=.45, metal=.6)  # and inside
        p.boxes(c + d * r * 1.10 - [0, 0, long * .04], [[r * .035, r * .05, long * .09]], e, d, (0, 0, 1), STEEL, .5, rough=.5, metal=.5)
        ring = lambda q, w: [(cx + q * r * np.cos(t), cy + q * r * np.sin(t), z - long * w) for t in np.arange(12) * np.pi / 6]
        skin.hull([ring(1.08, -.35), ring(1.03, .5), ring(1.04, 1)])


def belly(p, skin):
    # The dome of the main reactor: 150 m wide where it leaves the belly, 37 m deep. Eight great petals, a cap, and a collar that follows the hull.
    R, F = 94.5, -170.0
    c = np.array([0, float(bottom(np.array(0.), F)) - 37 + R, F])
    on_ball = lambda q, w, lift=0.: c + np.stack([np.sin(q) * np.cos(w), -np.cos(q), np.sin(q) * np.sin(w)], -1) * np.reshape(R + lift, (-1, 1) if np.ndim(lift) else ())
    steps = np.radians([68, 60, 52, 45, 37, 29, 21.5, 14, 13, 8.5, 7.5, 0])
    p.turned(c, (0, -1, 0), [((R - .5) * np.cos(q), (R - .5) * np.sin(q)) for q in steps], [GREY * .8] * 11, 96, rough=.6, metal=.3, fine=.8)
    for i in range(8):
        w0, w1 = (i + .035) * np.pi / 4, (i + .965) * np.pi / 4
        for j, (q0, q1) in enumerate(((66, 53.5), (52.8, 41), (40.3, 28), (27.3, 15.2))):         # each petal in four courses, every course in two or three plates
            n = 3 if j < 2 else 2
            for e in range(n):
                a, b = w0 + (w1 - w0) * (e + .012) / n, w0 + (w1 - w0) * (e + .988) / n
                p.sheet(lambda u, v: on_ball(np.radians(q0 + (q1 - q0) * u), a + (b - a) * v), 5, 6, (0, 1), (0, 1), (HULL if (i + e) % 2 else PALE) * rng.uniform(.93, 1.03), lift=0, edge=.8, rough=.5, metal=.15, fine=.9)
        w = np.full(12, i * np.pi / 4); q = np.radians(np.linspace(64, 14.5, 12))                  # the great ribs, with bolts
        z = on_ball(q, w, .5)
        p.rods(z[:-1], z[1:], 1.5, PALE, 10, rough=.5, metal=.3, fine=.6)
        p.boxes(on_ball(q, w, .9), [[2.4, 1.0, 1.1]], np.stack([-np.sin(w), w * 0, np.cos(w)], 1), (on_ball(q, w) - c) / R, np.cross(np.stack([-np.sin(w), w * 0, np.cos(w)], 1), (on_ball(q, w) - c) / R), STEEL, .7, rough=.5, metal=.45, fine=.4)
        for q0, k in ((47, 4), (34, 3)):
            v = i * np.pi / 4 + rng.uniform(.12, .66, k)
            z = on_ball(np.full(k, np.radians(q0)) + rng.normal(0, .03, k), v)
            n = (z - c) / R
            clutter(p, rng, z, np.stack([-np.sin(v), v * 0, np.cos(v)], 1), n, np.cross(np.stack([-np.sin(v), v * 0, np.cos(v)], 1), n), rng.uniform(.9, 2.4, (k, 2)), rng.uniform(.5, 1.4, k), GREY, longest=5)
    for q0, r in ((53.1, .7), (40.6, .7), (27.6, .7), (14.6, 1.3)):
        w = np.linspace(0, 2 * np.pi, 97); z = on_ball(np.full(97, np.radians(q0)), w, .2)
        p.rods(z[:-1], z[1:], r, STEEL, 8, rough=.5, metal=.4)
    p.turned(on_ball(np.array([0.]), np.array([0.]))[0] + [0, 3.0, 0], (0, -1, 0), [(0, 23), (2.2, 22.4), (2.8, 20.6), (3.6, 13), (3.4, 12), (4.6, 11.4), (5.2, 5), (4.4, 4.4), (4.4, 0)], [PALE, STEEL, HULL, DARK, PALE, PALE, DARK, STEEL], 48, rough=.5, metal=.25, fine=.8)
    # The collar: three steps in the plating round the dome, notched at the ribs.
    w = np.linspace(0, 2 * np.pi, 97)
    ring = lambda r, up: np.stack([r * np.cos(w), bottom(r * np.cos(w), F + r * np.sin(w)) - up, F + r * np.sin(w)], 1)
    for (r0, u0), (r1, u1), tone in (((79, 1.0), (81, 5.5), DARK), ((81, 5.5), (87, 5.5), PALE), ((87, 5.5), (88, 3.4), GREY), ((88, 3.4), (95, 3.4), HULL), ((95, 3.4), (96, 1.6), GREY), ((96, 1.6), (104, 1.6), PALE), ((104, 1.6), (105, 0), GREY)):
        A, B = ring(r0, u0), ring(r1, u1)
        out = np.stack([np.cos(w[:-1]), w[:-1] * 0 - (1.0 if u0 == u1 else .1), np.sin(w[:-1])], 1) if r0 > 80 else np.stack([-np.cos(w[:-1]), w[:-1] * 0 - .1, -np.sin(w[:-1])], 1)
        p.quads(np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1), kit.tones(rng, 96, tone, .025), .85, outward=out, rough=.6, metal=.2, fine=.9)
    a16 = (np.arange(16) + .5) * np.pi / 8
    d, e = np.stack([np.cos(a16), a16 * 0, np.sin(a16)], 1), np.stack([-np.sin(a16), a16 * 0, np.cos(a16)], 1)
    z = np.stack([91.5 * np.cos(a16), bottom(91.5 * np.cos(a16), F + 91.5 * np.sin(a16)) - 4.4, F + 91.5 * np.sin(a16)], 1)
    p.boxes(z, [[4.5, 1.2, 2.6]], e, (0, -1, 0), d, GREY, .6, rough=.5, metal=.4, fine=.5)
    clutter(p, rng, z - [0, 1.0, 0], e, (0, -1, 0), d, rng.uniform(.8, 1.8, (16, 2)), rng.uniform(.6, 2, 16), STEEL, longest=4)
    a12 = np.arange(16) * np.pi / 8
    skin.hull([[tuple(z) for z in on_ball(np.full(16, np.radians(q)), a12, .4)] for q in (66, 45, 30, 15)] + [[(4 * np.cos(q), c[1] - R - 1.8, F + 4 * np.sin(q)) for q in a12]], ["reactor_bulb"])
    # The hangars: deep bays with lit walls, frames and docking arms.
    for f0, f1, w in HOLES:
        low = [float(bottom(np.array(0.), f)) for f in (f0, f1)]
        ceiling = max(low) + (38 if w > 50 else 24)
        p.quads(np.array([[[-w, ceiling, f0], [w, ceiling, f0], [w, ceiling, f1], [-w, ceiling, f1]]]), DARK * 1.3, .6, outward=np.array([[0, -1.0, 0]]), rough=.7, metal=.3, fine=.8)
        for a, b, la, lb in (((-w, f1), (-w, f0), low[1], low[0]), ((w, f0), (w, f1), low[0], low[1]), ((w, f1), (-w, f1), low[1], low[1]), ((-w, f0), (w, f0), low[0], low[0])):
            strata(p, a, b, (la + 1, lb + 1), (ceiling, ceiling), 2.5, 5, 1.2)
        n = int((f1 - f0) / 11)
        for x in np.linspace(-w * .85, w * .85, 7): lit(p, np.stack([np.full(n, x), np.full(n, ceiling - .1), np.linspace(f0 + 6, f1 - 6, n)], 1), (1, 0, 0), (0, -1, 0), (0, 0, 1), 1.2, .5, 1.0)
        for f in np.linspace(f0 + 12, f1 - 12, 8 if w > 50 else 5):
            for s in (1, -1): p.boxes([[s * w * .86, ceiling - 9, f]], [[w * .14, 1.4, 1.6]], (1, 0, 0), (0, 1, 0), (0, 0, 1), HULL, .6, rough=.6, metal=.3, fine=.6)
        for s in (1, -1):
            a, b = np.array([s * (w + 2.5), float(bottom(np.array(w + 2.5), f0)) - .8, f0]), np.array([s * (w + 2.5), float(bottom(np.array(w + 2.5), f1)) - .8, f1])
            p.boxes(((a + b) / 2)[None], [[2.5, 1.6, np.linalg.norm(b - a) / 2 + 4]], (1, 0, 0), (0, -1, 0), unit(b - a), PALE, .8, rough=.6, metal=.2, fine=.8)
            k = int((f1 - f0) / 9)
            t = np.linspace(.02, .98, k)[:, None]
            p.boxes(a + (b - a) * t - [0, 2.6, 0], [[1.6, 1.6, 1.8]], (1, 0, 0), (0, -1, 0), (0, 0, 1), STEEL, .6, rough=.6, metal=.3, fine=.6)
            for f in (f0, f1):  # the ends follow the slope of the belly
                q0, q1 = np.array([0, float(bottom(np.array(0.), f)) - .8, f]), np.array([s * (w + 5), float(bottom(np.array(w + 5.), f)) - .8, f])
                p.boxes(((q0 + q1) / 2)[None], [[np.linalg.norm(q1 - q0) / 2, 1.6, 2.6]], unit(q1 - q0), unit(np.cross(unit(q1 - q0), (0, 0, 1.0)) * (1 if np.cross(unit(q1 - q0), (0, 0, 1.0))[1] < 0 else -1)), (0, 0, 1), PALE, .8, rough=.6, metal=.2, fine=.8)


GREAT = (-106, -172, -238, -304)


def well(p, skin, s, x, places, zones):
    """The seats of the great turrets: round wells in three steps, sunk into one raised strip with notched corners and rails between them."""
    n = unit([s * 113 * 1415 / 1600 / WIDE, 1, 113 / 1600])
    r, up = 27.0, 3.6
    for f in places:
        o = np.array([s * x, ground(s * x, f), f], float)
        a = unit(np.cross(n, (0, 0, 1.0))); b = np.cross(a, n)
        at = lambda u, v, h=0.: o + a * np.reshape(u, (-1, 1)) + b * np.reshape(v, (-1, 1)) + n * np.reshape(h, (-1, 1))
        w = np.arange(33) * np.pi / 16
        q = np.maximum(np.abs(np.cos(w)), np.abs(np.sin(w)))
        lim = np.minimum(32.5 / np.maximum(q, 1e-6), 38.5)                                   # a square with its corners cut off
        A, B = at(np.cos(w) * r, np.sin(w) * r, up), at(np.cos(w) * lim, np.sin(w) * lim, up)
        p.quads(np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1), kit.tones(rng, 32, PALE, .02), 1, outward=n[None], rough=.6, metal=.15, fine=1.0)
        L = at(np.cos(w) * (lim + .8), np.sin(w) * (lim + .8), -1.0)
        p.quads(np.stack([B[:-1], B[1:], L[1:], L[:-1]], 1), GREY, .7, outward=(B[:-1] + B[1:]) / 2 - o, rough=.6, metal=.2, fine=.8)
        p.turned(o, n, [(up, r), (up + .7, r - .3), (up + .7, r - 1.3), (up - .8, r - 1.6), (up - .8, r - 3.0), (up - 2.0, r - 3.3), (up - 2.0, r - 4.4), (.7, r - 4.8), (.7, 0)], [STEEL, PALE, GREY, HULL, GREY, HULL, DARK * 1.6, GREY], 48, rough=.6, metal=.25, fine=.7)
        w = np.arange(24) * np.pi / 12
        d, e = np.cos(w)[:, None] * a + np.sin(w)[:, None] * b, -np.sin(w)[:, None] * a + np.cos(w)[:, None] * b
        p.boxes(o + d * (r - 2.3) + n * (up - .6), [[.5, .3, .7]], e, n, d, STEEL, .5, rough=.5, metal=.45, fine=.3)
        for su in (-1, 1):
            for sv in (-1, 1):                                                              # pads in the corners, each with its own machinery
                c = at([su * 25.0], [sv * 25.0], up)
                p.boxes(c + n * .5, [[3.4, .5, 3.4]], unit(a + b * su * sv), n, unit(b - a * su * sv), HULL, .7, rough=.6, metal=.2, fine=.7)
                k = 6
                clutter(p, rng, at(su * 25 + rng.uniform(-2.4, 2.4, k), sv * 25 + rng.uniform(-2.4, 2.4, k), up + 1.0), a, n, b, rng.uniform(.4, 1.0, (k, 2)), rng.uniform(.4, 1.6, k), STEEL, longest=2.4)
            c = at([su * 30.2], [0.], up + .55)
            p.boxes(c, [[.8, .55, 15]], a, n, b, HULL * .95, .8, rough=.6, metal=.2, fine=.6)
        ring = lambda rad, h: [tuple(z) for z in at(np.cos(np.arange(8) * np.pi / 4 + np.pi / 8) * rad, np.sin(np.arange(8) * np.pi / 4 + np.pi / 8) * rad, h)]
        skin.hull([ring(26.5, -2.5), ring(24.5, .7)], zones)                                 # the floor, and a low wall round it
        for i in range(16):
            t = np.array([i, i + 1]) * np.pi / 8
            q = np.maximum(np.abs(np.cos(t)), np.abs(np.sin(t))); m = np.minimum(32.5 / q, 38.5)
            skin.add(np.concatenate([at(np.cos(t) * k, np.sin(t) * k, h) for k, h in ((r - 1.0, up), (m, up), (r - 1.0, -2.0), (m, -2.0))]), zones)


def seat(p, skin, at, n, up):
    """A stepped round seat for a turret on the ridge."""
    p.turned(at - n * 2.5, n, [(0, 17), (3.2, 17), (3.4, 16.2), (3.4, 14.6), (3.9, 14.4), (3.9, 0)], [GREY, STEEL, HULL, GREY, PALE], 8, rough=.6, metal=.2, fine=.8)
    w = np.arange(16) * np.pi / 8
    a = unit(np.cross(n, (0, 0, 1.0))); b = np.cross(a, n)
    d, e = np.cos(w)[:, None] * a + np.sin(w)[:, None] * b, -np.sin(w)[:, None] * a + np.cos(w)[:, None] * b
    p.boxes(at + d * 13.5 + n * 1.5, [[.7, .4, .6]], e, n, d, STEEL, .5, rough=.5, metal=.45, fine=.3)
    skin.hull([[tuple(at + (np.cos(q) * a + np.sin(q) * b) * 16.5 + n * h) for q in np.arange(8) * np.pi / 4] for h in (-2.0, 1.1)])


def build():
    ship, skin = Part(), Skin()
    hull(ship, skin); trench(ship); superstructure(ship, skin); tower(ship, skin); stern(ship, skin); belly(ship, skin)
    parts = {"hull": ship, "battery": turrets.battery(), "ion_small": turrets.ion_ball(), "heavy_dual": turrets.great(1, (-8.6, 8.6), 2.1), "ion_dual": turrets.great(2, (-8.6, 8.6), 2.3, True),
             "heavy_quad": turrets.great(4, (-10.4, -6.6, 6.6, 10.4), 1.35), "medium": turrets.axial()}
    guns = []
    slope_at = lambda s, up: unit([s * 113 * 1415 / 1600 / WIDE, 1, 113 / 1600]) if up > 0 else unit([s * 115 * 1415 / 1600 / WIDE, -1, 115 / 1600])

    def put(part, x, f, up, heading, lift=.3):
        y = ground(x, f) if up > 0 else float(bottom(np.array(x), f))
        guns.append((part, np.array([x, y, f]) + slope_at(np.sign(x), up) * lift, slope_at(np.sign(x), up), heading))
    line = lambda n, x0, x1, f0, f1: zip(np.linspace(x0, x1, n), np.linspace(f0, f1, n))
    for s in (1, -1):
        for x, f in line(20, 104, 424, 600, -374): put("battery", s * x, f, 1, s * 70)
        for x, f in line(10, 160, 410, 400, -370): put("battery", s * x, f, -1, s * 70)
        for x, f in line(15, 100, 392, 520, -430): put("ion_small", s * x, f, 1, s * 60)
        for x, f in line(15, 106, 330, 450, -430): put("ion_small", s * x, f, -1, s * 60)
        for f in GREAT[:3]: put("heavy_dual", s * 240, f, 1, s * 75, .9)      # three pairs of lasers, and behind them one of ion cannons
        put("ion_dual", s * 240, GREAT[3], 1, s * 75, .9)
        put("heavy_quad", s * 70, 200, 1, s * 25, .9)
        well(ship, skin, s, 240, GREAT, None)
        well(ship, skin, s, 70, (200,), None)
    for f in (318, 430, 560):
        guns.append(("medium", (0, ground(0, f) + 1.2, f), unit((0, 1, .07)), 0))
        seat(ship, skin, np.array([0, ground(0, f), f]), unit((0, 1, .07)), 1)
    for f in (555, 640):
        guns.append(("medium", (0, float(bottom(np.array(0.), f)) - 1.2, f), unit((0, -1, .07)), 0))
        seat(ship, skin, np.array([0, float(bottom(np.array(0.), f)), f]), unit((0, -1, .07)), -1)
    assert len(guns) == 135, len(guns)
    finish("isd_imperial_1", parts, skin, guns)
