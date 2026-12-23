"""Venator-class Star Destroyer, 1,137 m. Built by tools/models.ps1.

Proportions were measured on Ansel Hsiao's renders of it from all sides (fractalsponge.net, credited in the ship's page); nothing was copied.
His hull is simpler than it looks: each half of the deck is two flat planes that meet in a crease, and so is each half of the belly."""
import numpy as np
from shape import *
import kit
from kit import Face, cladding, clutter, fittings, unit
import turrets

HULL, PALE, GREY, DARK, STEEL, RED = rgb("#a6a8a8"), rgb("#bbbcba"), rgb("#868a8c"), rgb("#35383b"), rgb("#70757a"), rgb("#8e2f16")
WHITE, AMBER, BLUE, SIGNAL = rgb("#fff3dc"), rgb("#ffb44a"), rgb("#a9ccff"), rgb("#ff3a1c")
rng = np.random.default_rng(1137)
X, Y, Z = np.eye(3)

# ---- the planes

OUTLINE = [(41, 593), (58, 577), (189, 61), (128, -33), (150, -128), (286, -274), (286, -321)]      # of the deck, starboard, from the bow aft
KEEL_EDGE = [(41, 593), (58, 577), (189, 61), (128, -33), (150, -128), (285, -274), (285, -330), (163, -375), (34, -415)]
fore_plane = lambda x, f: 21 - .2894 * (x - 19.6) - .0696 * (f - 593)
aft_plane = lambda x, f: 69 - .212 * x + 0 * f
CREASE = lambda x: -14.4 - 1.112 * x                                       # where they meet
middle = lambda f: np.where(np.asarray(f) < 72, np.minimum(61., 53.5 + (59 - np.asarray(f)) * .116), 1e3)      # the flat strip behind the doors, rising to the tower
def top(x, f): x = np.abs(x); return np.minimum(np.minimum(fore_plane(x, f), aft_plane(x, f)), middle(f))
def bottom(x, f): x = np.abs(x); return np.maximum(np.maximum(-18.5 + .2594 * (x - 13) + .0736 * (f - 593), -73 + .235 * x), np.maximum(-64., -18.5 + .0900 * (f - 593)))
door_x = lambda f: 19.6 + (593 - np.asarray(f, float)) * 29.4 / 520         # half width of the red doors
crest = lambda f: fore_plane(door_x(f), f) + 4.2                            # and their height: a slab of its own on the deck
bay_x = lambda f: door_x(f) - 4.5                                          # half width of the flight deck under them
FLOOR = -8.0
SLAB = 4.0                                                                 # thickness of the doors


def edge(line, f, first=True):
    """Half width of an outline at f."""
    q = np.array(line, float)
    return float(np.interp(-f, -q[:, 1], q[:, 0]))


def ring8(r, turn=np.pi / 8, n=8): return [(r * np.cos(q + turn), r * np.sin(q + turn)) for q in np.arange(n) * 2 * np.pi / n]


def lit(p, at, x, y, z, half=.3, tall=None, glow=.8, tone=WHITE, even=False):
    """Lit panes, facing y."""
    at = np.asarray(at, float).reshape(-1, 3)
    if len(at) == 0: return
    a, b = np.broadcast_to(np.asarray(x, float) * half, at.shape), np.broadcast_to(np.asarray(z, float) * (tall or half), at.shape)
    p.quads(np.stack([at - a - b, at + a - b, at + a + b, at - a + b], 1), tone, 1, outward=np.broadcast_to(y, at.shape), rough=.4, glow=glow if even else glow * rng.uniform(.35, 1, len(at)))


def windows(p, at, d, n, v, rows, runs, wide, tall, size=.42, step=1.7):
    """Groups of white windows, as they sit in dark machinery: short rows, one to four deep. at(s, t) gives places, s and t in metres."""
    for _ in range(runs):
        m, k = rng.integers(2, 8), rng.integers(1, rows + 1)
        s0, t0 = rng.uniform(0, max(.1, wide - m * step)), rng.uniform(0, max(.1, tall - k * step))
        s, t = np.meshgrid(np.arange(m) * step, np.arange(k) * step)
        on = rng.random(s.size) < .8
        lit(p, at(s.ravel()[on] + s0, t.ravel()[on] + t0), d, n, v, size, size * .7, .9)


def works(p, a, b, low, high, deep, dense=1.0, lights=1.0, tone=GREY, skip=()):
    """A wall between the hull plates, set back by `deep` and full of machinery: blocks and tanks of every size on a dark wall, pipes along it, dark rooms with windows.
    a, b: plan points (x, f) of the hull's edge; the wall faces to the left of a -> b, seen from above. low, high: heights at both ends. skip: parts of its length to leave free."""
    a, b, low, high = (np.asarray(q, float) for q in (a, b, low, high))
    long = np.hypot(*(b - a))
    if long < 3: return
    n = np.array([-(b - a)[1] / long, 0, (b - a)[0] / long])

    def at(s, t, o):
        s, t, o = (np.asarray(q, float).reshape(-1, 1) for q in np.broadcast_arrays(s, t, o))
        xf = a + (b - a) * s
        h0, h1 = low[0] + (low[1] - low[0]) * s, high[0] + (high[1] - high[0]) * s
        return np.hstack([xf[:, :1], h0 + (h1 - h0) * t, xf[:, 1:]]) + n * o
    d, v = unit([(b - a)[0], 0, (b - a)[1]]), Y
    height = lambda s: (high[0] - low[0]) + ((high[1] - low[1]) - (high[0] - low[0])) * s
    free = lambda s, w=0: np.all([(s * long + w < u0) | (s * long - w > u1) for u0, u1 in skip], axis=0) if len(skip) else np.ones(len(s), bool)
    tall = float((high - low).mean())
    p.quads(at([0, 1, 1, 0], [0, 0, 1, 1], -deep)[None], DARK * 1.8, .6, outward=n[None], rough=.7, metal=.35, fine=.7)
    # Big plates and closed rooms on the back wall.
    k = int(long * tall / 60 * dense) + 1
    s, t = rng.random(k), rng.random(k)
    size = np.stack([np.clip(np.exp(rng.normal(1.1, .5, k)), 1, 11), np.clip(np.exp(rng.normal(.7, .4, k)), .8, 5)], 1)
    size[:, 1] = np.minimum(size[:, 1], height(s) * .3)
    ok = free(s, size[:, 0]); s, t, size, k = s[ok], t[ok], size[ok], int(ok.sum())
    t = np.clip(t, size[:, 1] / height(s) + .01, .99 - size[:, 1] / height(s))
    o = np.clip(rng.uniform(.10, .75, k) ** 1.2, .08, 1) * deep
    p.boxes(at(s, t, -deep + o / 2), np.stack([size[:, 0], o / 2, size[:, 1]], 1), d, n, v, kit.tones(rng, k, tone, .10), .4, rough=.6, metal=.3, fine=.7)
    p.boxes(at(s, t, -deep + o + .25), np.stack([size[:, 0] * .82, np.full(k, .25), size[:, 1] * .78], 1), d, n, v, kit.tones(rng, k, tone * 1.08, .08), .6, rough=.6, metal=.3, fine=.6)
    q = np.repeat(np.arange(k), 5)                                                      # and small gear on their faces
    c = at(s, t, -deep + o + .5)[q] + d * (rng.uniform(-.75, .75, len(q)) * size[q, 0])[:, None] + v * (rng.uniform(-.7, .7, len(q)) * size[q, 1])[:, None]
    clutter(p, rng, c, d, n, v, np.clip(np.exp(rng.normal(-.75, .45, (len(q), 2))), .15, 1.4), rng.uniform(.2, 1.3, len(q)), tone * .9, longest=3)
    # Middle-sized machinery everywhere between them.
    k = int(long * tall * .075 * dense)
    s, t = rng.uniform(.003, .997, k), rng.uniform(.03, .97, k)
    ok = free(s, 1); s, t, k = s[ok], t[ok], int(ok.sum())
    clutter(p, rng, at(s, t, -deep), d, n, v, np.clip(np.exp(rng.normal(-.2, .55, (k, 2))), .25, 3.5), rng.uniform(.1, .6, k) * deep, tone, longest=7)
    # Pipes along the wall, in bundles, and ledges under the plates.
    for _ in range(max(1, int(long * tall / 500 * dense))):
        s0 = rng.uniform(0, .9); s1 = min(.99, s0 + rng.uniform(8, 45) / long)
        if not (free(np.array([s0, s1, (s0 + s1) / 2])).all()): continue
        t0, m, r = rng.uniform(.1, .9), rng.integers(2, 6), rng.uniform(.22, .55)
        for j in range(m):
            z = np.array([t0 * height(s0) + j * r * 2.6, t0 * height(s1) + j * r * 2.6]) / [height(s0), height(s1)]
            if z.max() < .97: p.rods(at(s0, z[0], -deep * .55), at(s1, z[1], -deep * .55), r, tone * rng.uniform(.8, 1.15), 8, rough=.5, metal=.5, fine=.3)
        c = np.linspace(s0, s1, max(2, int((s1 - s0) * long / 7)))
        if (t0 + m * r * 2.6 / tall) < .95: p.boxes(at(c, t0 + m * r * 1.2 / tall, -deep * .62), [[.45, deep * .18, r * m * 1.5]], d, n, v, tone * .8, .5, rough=.6, metal=.4, fine=.3)
    for t in (.0, 1.0):
        s = rng.uniform(-8, 0)
        while s < long:
            run = rng.uniform(5, 30); s0, s1 = max(0, s) / long, min(long, s + run) / long
            if s1 - s0 > 2 / long:
                o = deep * rng.uniform(.4, .98)
                p.boxes(at((s0 + s1) / 2, t, -deep + o / 2) + v * (.5 if t == 0 else -.5), [[(s1 - s0) * long / 2, o / 2, .55]], d, n, v, PALE * rng.uniform(.8, 1), .6, rough=.6, metal=.25, fine=.7)
                k = int((s1 - s0) * long / 2.2)                                        # a comb under the rim
                if rng.random() < .6 and k > 2: p.boxes(at(np.linspace(s0, s1, k), t, -deep + o + .25) + v * (1.5 if t == 0 else -1.5), [[.5, .35, .7]], d, n, v, tone * .9, .5, rough=.6, metal=.3, fine=.3)
            s += run + rng.uniform(.5, 9)
    # Upright tanks and bollards in rows, where there is room.
    if tall > 9:
        for u in rng.uniform(.04, .96, max(1, int(long / 60 * dense))):
            m, r = rng.integers(2, 6), min(2.6, tall * .11) * rng.uniform(.6, 1)
            s = u + (np.arange(m) - m / 2) * r * 2.4 / long
            s = s[(s > .01) & (s < .99)]
            s = s[free(s, r)] if len(s) else s
            if len(s) == 0: continue
            t0 = rng.uniform(.25, .7); half = r * rng.uniform(1.4, 2.6) / height(u)
            t0 = np.clip(t0, half * 1.3 + .02, .98 - half * 1.3)
            p.rods(at(s, t0 - half, -deep + r * 1.3), at(s, t0 + half, -deep + r * 1.3), r, kit.tones(rng, len(s), PALE, .05), 14, rough=.5, metal=.35, fine=.5)
            p.rods(at(s, t0 - half * 1.2, -deep + r * 1.3), at(s, t0 + half * 1.2, -deep + r * 1.3), r * .68, STEEL, 12, rough=.5, metal=.5, fine=.4)
            for z in (-.5, .5): p.rods(at(s, t0 + half * z - .12 / tall, -deep + r * 1.3), at(s, t0 + half * z + .12 / tall, -deep + r * 1.3), r * 1.07, STEEL, 14, rough=.5, metal=.5, fine=.3)
    runs = int(long * tall / 260 * lights)
    for _ in range(runs):
        m, k = rng.integers(2, 8), rng.integers(1, 4)
        s0, t0 = rng.uniform(.01, .97), rng.uniform(.1, .85)
        s, t = np.meshgrid(s0 + np.arange(m) * 1.7 / long, t0 + np.arange(k) * 1.6 / tall)
        s, t = s.ravel(), t.ravel(); ok = (s < .99) & (t < .93); s, t = s[ok], t[ok]
        if len(s) == 0 or not free(s, 1).all(): continue
        o = deep * rng.uniform(.35, .8)
        p.boxes(at(s.mean(), t.mean(), -deep + o / 2), [[(s.max() - s.min()) * long / 2 + 1.2, o / 2, (t.max() - t.min()) * tall / 2 + 1.0]], d, n, v, DARK * 1.5, .5, rough=.6, metal=.3, fine=.5)
        on = rng.random(len(s)) < .85
        lit(p, at(s[on], t[on], -deep + o + .05), d, n, v, .5, .34, .95)


def slab(skin, plan, h0, h1, zones=None):
    """A convex plan between two height functions, as a solid body."""
    plan = [q for q in plan]
    if len(plan) >= 3: skin.add([(x, float(h(np.float64(x), np.float64(f))), f) for x, f in plan for h in (h0, h1)], zones)


def below(plan, line):
    """The part of a plan aft of the crease (line = 1) or ahead of it (-1). The crease: f = -14.4 - 1.112 x, starboard."""
    big = 3000.
    a, b = np.array([-big, CREASE(-big)]), np.array([big, CREASE(big)])
    far = [a, b, b + [0, -line * big * 2], a + [0, -line * big * 2]]
    return clip(turn_left(plan), turn_left(far))


# ---- deck and belly

def skin_plate(p, plan, s, height, out, tone=HULL, big=62, small=13, busy=1.0, lift=0.0, spread=.045, clear=()):
    """Covers one flat piece of the hull with plates and small structures."""
    plan = np.asarray(plan, float)
    if len(plan) < 3 or area(plan) < 4: return None
    c = np.array([(s * x, float(height(np.float64(x), np.float64(f))) + np.sign(out[1]) * lift, f) for x, f in plan])
    f = cladding(p, rng, c, out, tone, big, small, along=(0, 0, 1), lifts=(.06, .12, .20, .34), gap=.2, spread=spread, fine=.9)
    m = area(f.poly) / 1000 * busy
    some = lambda per: rng.poisson(m * per)
    taken = [((np.array([s * x, float(height(np.float64(x), np.float64(z))), z]) - f.o) @ np.stack([f.x, f.z], 1), r) for x, z, r in clear]
    fittings(p, rng, f, GREY, .85, bays=some(.035), runs=some(.38), plates=some(.35), hatches=some(.22), clusters=some(.85), pale=PALE, taken=taken)
    # A second, finer layer of patches: raised plates of their own colour, as on the film models.
    k = int(m * 5)
    if k:
        uv = f.scatter(rng, k, 4)
        for q in uv:
            if any(np.hypot(*(q - c0)) < r for c0, r in taken): continue
            w, h = np.exp(rng.normal(1.0, .5)), np.exp(rng.normal(.1, .4))
            if rng.random() < .5: w, h = h, w
            g = clip([q + [-w, -h], q + [w, -h], q + [w, h], q + [-w, h]], shrink(f.poly, 1))
            if len(g) >= 3: p.plates([f.at(g)], f.n, rng.choice([.38, .44, .56]), tone * rng.choice([.88, .95, 1.0, 1.07], p=[.12, .28, .3, .3]), rough=.6, metal=.15, fine=.8)
    uv = f.scatter(rng, m * .5, 3)
    lit(p, f.at(uv, .8), f.x, f.n, f.z, .18)
    return f


def band(p, a, b, s, height, up, wide=24.0, fins=(), overlap=0.0):
    """The border of the hull: a raised strip of long plates along an edge, kerbs with teeth, and groups of dark fins. a, b: plan points, bow first."""
    a, b = np.array(a, float), np.array(b, float)
    long = np.hypot(*(b - a)); d = (b - a) / long
    inn = np.array([d[1], -d[0]]); inn = inn if inn[0] < 0 else -inn                     # inboard
    P = lambda q, lift=0.: np.array([s * q[0], float(height(np.float64(q[0]), np.float64(q[1]))) + up * lift, q[1]])
    o = P(a + d * long / 2); n = unit(np.cross(P(a + d) - P(a), P(a + inn) - P(a))); n = n if n[1] * up > 0 else -n
    way, side = unit(P(b) - P(a)), None
    side = unit(P(a + inn) - P(a)); side = unit(side - way * (side @ way))                 # inboard, along the hull
    at = 0.0
    while at < long - .5:
        end = min(long, at + rng.uniform(22, 80))
        if long - end < 12: end = long
        rows = ((0, .36, .75), (.36, .72, .5), (.72, 1.0, .85))
        for u0, u1, lift in rows:
            q = [a + d * at + inn * wide * u0, a + d * end + inn * wide * u0, a + d * end + inn * wide * u1, a + d * at + inn * wide * u1]
            g = Face([P(z) for z in q], (0, up, 0), along=way)
            p.plates([g.at(shrink(g.poly, .15))], g.n, lift + rng.uniform(-.12, .15), kit.tones(rng, 1, HULL if u0 else PALE, .035), rough=.6, metal=.14, fine=.9)
            for uv in g.scatter(rng, (end - at) * wide * (u1 - u0) / 85, 1.2): 
                w, h = rng.uniform(.6, 3.4), rng.uniform(.4, 1.3)
                p.boxes(g.at(uv, lift + .3), [[w, .3, h]], g.x, g.n, g.z, kit.tones(rng, 1, GREY, .1), .7, rough=.6, metal=.25, fine=.5)
        at = end
    # The kerb: long bars with teeth, standing on the rim.
    at = rng.uniform(0, 10)
    while at < long - 6:
        run = min(rng.uniform(10, 45), long - 2 - at)
        c = P(a + d * (at + run / 2) + inn * 1.1) + n * 1.2
        p.boxes(c[None], [[run / 2, .55, .8]], way, n, side, PALE, .7, rough=.6, metal=.2, fine=.6)
        k = int(run / 1.8)
        if rng.random() < .5 and k > 2: p.boxes(np.array([P(a + d * q - inn * .0) + n * .4 for q in np.linspace(at + 1, at + run - 1, k)]), [[.45, .9, .35]], way, n, side, GREY, .6, rough=.6, metal=.3, fine=.3)
        at += run + rng.uniform(2, 14)
    # Fins: long dark wedges that stand across the border in groups.
    for start, count, step in fins:
        for i in range(count):
            q = a + d * (start + i * step) + inn * wide * .46
            if start + i * step > long - 3: break
            L, h, w = 5.0, 2.3, .6
            lean = unit(side + way * .22)                                                 # they point aft and inboard
            cross = np.cross(n, lean)
            F, B = P(q) + n * .6 - lean * L, P(q) + n * .6 + lean * L
            tip = B + n * h - lean * 1.2
            t = np.array([[F - cross * w, F + cross * w, tip + cross * w * .5, tip - cross * w * .5], [F - cross * w, tip - cross * w * .5, B - cross * w, B - cross * w], [F + cross * w, tip + cross * w * .5, B + cross * w, B + cross * w], [B - cross * w, B + cross * w, tip + cross * w * .5, tip - cross * w * .5]])
            p.quads(t, HULL * .92, .9, outward=np.array([n, -cross, cross, lean]), rough=.55, metal=.35, fine=.5)
            p.boxes((P(q) + n * .78)[None], [[1.3, .12, L * 1.12]], cross, n, lean, GREY, .7, rough=.6, metal=.2, fine=.5)


def rim(p, a, b, s, height, up, thick, back):
    """The thickness of a hull plate along its edge, and its underside."""
    P = lambda q, t=0.: np.array([s * q[0], float(height(np.float64(q[0]), np.float64(q[1]))) - up * t, q[1]], float)
    a, b = np.array(a, float), np.array(b, float); d = (b - a) / np.hypot(*(b - a)); inn = np.array([d[1], -d[0]]); inn = inn if inn[0] < 0 else -inn
    out = np.array([-s * inn[0], 0, -inn[1]])
    p.quads(np.array([[P(a, -.5), P(b, -.5), P(b, thick), P(a, thick)]]), PALE, .9, outward=out[None], rough=.6, metal=.18, fine=.8)
    p.quads(np.array([[P(a, thick), P(b, thick), P(b, thick) - out * back, P(a, thick) - out * back]]), GREY * .55, .45, outward=np.array([[0, -up, 0.]]), rough=.7, metal=.3, fine=.8)


FINS = {  # by edge of the outline: where groups of them begin, how many, how far apart
    1: [(34, 4, 12), (150, 5, 12), (236, 4, 12), (330, 5, 12), (440, 5, 12)], 2: [(16, 6, 12)], 3: [(12, 6, 12)], 4: [(16, 8, 14)]}
RED_WINGS = [((263, 251), (-317, -295, -281)), ((242, 230), (-314, -270, -260)), ((222, 208), (-311, -248, -236)), ((201, 187), (-308, -228, -214)), ((179, 165), (-304, -208, -190))]
RED_BELLY = [(245, 229), (221, 204), (197, 181), (174, 158), (148, 131)]
SEATS = [(75, -10), (80, -92), (83, -174), (86, -255)]                                          # the heavy turrets
SLOT = (69, 90, 85, 158)                                                                      # the open slot in the deck ahead of the first turret: f, f, x, x
WALLS = [((41, 575), (58, 560), 12), ((58, 560), (189, 61), 15), ((189, 61), (128, -33), 20)]     # hull edge between the plates, and how deep the wall lies behind it


def deck(p, skin):
    for s in (1, -1):
        away = [(x, f, 21) for x, f in SEATS] + [(x + 26, f - 1, 17) for x, f in SEATS] + [(x, 80, 13) for x in (90, 104, 118, 132, 146)]
        inner = lambda f: float(door_x(f))
        # The fore plane, in three convex pieces, and the aft plane.
        pieces = [[(inner(593), 593), (41, 593), (58, 577), (96.3, 426), (inner(426), 426)], [(inner(426), 426), (96.3, 426), (147, 226), (inner(226), 226)], [(inner(226), 226), (147, 226), (181.8, 90), (inner(90), 90)],
                  [(49, 90), (85, 90), (85, 69), (49, 69)], [(158, 90), (181.8, 90), (187, 69), (158, 69)], [(49, 69), (187, 69), (189, 61), (128, -33), (49, -33)]]
        for q in pieces: skin_plate(p, q, s, fore_plane, (0, 1, 0), clear=away)
        for q in ([(40, -33), (128, -33), (150, -128), (40, -128)], [(40, -128), (150, -128), (286, -274), (286, -321), (40, -334)]):
            skin_plate(p, below(q, -1), s, fore_plane, (0, 1, 0), clear=away)
            skin_plate(p, below(q, 1), s, aft_plane, (0, 1, 0), clear=away)
        skin_plate(p, [(0, -6), (40, -6), (40, -333), (0, -333)], s, lambda x, f: top(x, f) * 0 + 61, (0, 1, 0), big=40, small=9)
        for i, (a, b) in enumerate(zip(OUTLINE, OUTLINE[1:])):
            band(p, a, b, s, top, 1, 9.0 if i in (0, 5) else 24.0, FINS.get(i, ()))
            rim(p, a, b, s, top, 1, 5.0 if i else 3.0, 24)
        rim(p, (286, -321), (40, -334), s, top, 1, 4.0, 16)
        band(p, (286, -321), (150, -328), s, top, 1, 12)
        # The step up to the main deck, behind the doors and along the turrets.
        step = [(0, 57.5), (49, 71.5), (68, 62), (62, -20), (58, -60), (0, -60)]
        h = lambda x, f: np.minimum(np.minimum(middle(f), 61.) + .6, fore_plane(np.abs(x), f) + 5.0)
        q = np.array([(s * x, float(h(np.float64(x), np.float64(f))), f) for x, f in step])
        H = lambda x, f: (s * x, float(h(np.float64(x), np.float64(f))), f)
        for piece in ([(49, 71.5), (68, 62), (63, -6), (40, -6), (40, 68.9)], [(63, -6), (62, -20), (58, -60), (40, -60), (40, -6)], [(0, 57.5), (49, 71.5), (40, -6), (0, -6)], [(0, -6), (40, -6), (40, -60), (0, -60)]):
            f = cladding(p, rng, [H(x, z) for x, z in piece], (0, 1, 0), PALE, 30, 8, lifts=(.06, .12, .2, .3))
            m = area(f.poly) / 1000
            fittings(p, rng, f, GREY, .7, runs=rng.poisson(m * .6), plates=rng.poisson(m * .8), hatches=rng.poisson(m * .5), clusters=rng.poisson(m * 1.5), pale=PALE)
        for a, b in zip(q[:4], q[1:5]):                                                    # its sloping face, white, with louvres
            down = lambda z: np.array([z[0], float(top(np.float64(abs(z[0])), np.float64(z[2]))) - 1.0, z[2]])
            m = np.array([s * 30, 0, 0.]); o = (a + b) / 2 - m; o[1] = 0
            lean = unit(o) * 1.6
            p.quads(np.array([[a, b, down(b) + lean, down(a) + lean]]), PALE, .85, outward=o[None], rough=.6, metal=.15, fine=.8)
            k = int(np.linalg.norm(b - a) / 6)
            t = np.linspace(.08, .92, max(2, k))[:, None]
            p.boxes((a + (b - a) * t) * [1, 1, 1] - [0, 2.0, 0] + lean * .55, [[1.1, .35, 1.2]], unit(b - a), unit(o), Y, GREY, .6, rough=.6, metal=.3, fine=.4)
        for piece in ([(0, 57.5), (49, 71.5), (68, 62), (63, -6), (0, -6)], [(0, -6), (63, -6), (62, -20), (58, -60), (0, -60)]): skin.add([(a, b - e, c) for a, b, c in (H(x, z) for x, z in piece) for e in (0, 7)], ["mid_core_upper", "mid_flank_upper"])
        # The slot full of machinery across the shoulder.
        f0, f1, x0, x1 = SLOT
        t = lambda x, f: float(fore_plane(x, f))
        c = [np.array([s * x, t(x, f), f]) for x, f in ((x0, f0), (x1, f0), (x1, f1), (x0, f1))]
        low = [z - [0, 7, 0] for z in c]
        p.quads(np.array([low]), DARK, .5, outward=np.array([[0, 1., 0]]), rough=.7, metal=.4, fine=.6)
        for i in range(4):
            j = (i + 1) % 4; m = sum(c) / 4
            p.quads(np.array([[c[i], c[j], low[j], low[i]]]), GREY * .7, .5, outward=(m - (c[i] + c[j]) / 2)[None], rough=.6, metal=.3, fine=.7)
            p.boxes((c[i] + c[j])[None] / 2 + [0, .5, 0], [[np.linalg.norm(c[j] - c[i]) / 2 + .8, .5, .8]], unit(c[j] - c[i]), Y, np.cross(unit(c[j] - c[i]), Y), PALE, .7, rough=.6, metal=.2, fine=.6)
        k = 190
        u, w = rng.random(k), rng.random(k)
        at = low[0] + (low[1] - low[0]) * u[:, None] + (low[3] - low[0]) * w[:, None]
        clutter(p, rng, at, X, Y, Z, np.clip(np.exp(rng.normal(-.05, .5, (k, 2))), .3, 3.5), rng.uniform(1, 6.5, k), GREY, longest=10)
        for w in (.25, .5, .75): p.rods([low[0] * (1 - w) + low[3] * w + [0, 3.4, 0]], [low[1] * (1 - w) + low[2] * w + [0, 3.4, 0]], 1.1, PALE * .9, 12, rough=.5, metal=.4, fine=.5)
        for u in (.33, .66): p.boxes(((c[0] * (1 - u) + c[1] * u + c[3] * (1 - u) + c[2] * u) / 2)[None] - [0, .6, 0], [[2.0, .7, 10.5]], unit(c[1] - c[0]), Y, Z, HULL, .7, rough=.6, metal=.2, fine=.7)
        # Red stripes on the wings.
        for (x0, x1), (fa, f_out, f_in) in RED_WINGS:
            for part, h in ((-1, fore_plane), (1, aft_plane)):
                q = below([(x0, fa), (x1, fa), (x1, f_in), (x0, f_out)], part)
                if len(q) >= 3 and area(q) > 1: skin_plate(p, q, s, h, (0, 1, 0), RED, 16, 5, 0, .98, .11)
        # Great round devices with masts in notches of the edge, and long pipes on the deck.
        for f in (392, 344):
            x = edge(OUTLINE, f) - 3
            c = np.array([s * x, float(fore_plane(x, f)) + .4, f])
            p.turned(c - [0, 7, 0], Y, [(0, 6.4), (6.6, 6.4), (7.2, 5.8), (8.2, 5.8), (8.6, 5.0), (8.6, 3.2), (9.8, 3.0), (10.2, 1.4), (10.2, 0)], [GREY, PALE, STEEL, PALE, DARK, HULL, STEEL, GREY], 28, rough=.5, metal=.35, fine=.5)
            clutter(p, rng, c + np.stack([rng.uniform(-9, 9, 26), np.zeros(26), rng.uniform(-9, 9, 26)], 1) * [1, 1, 1] - [s * 5, -.4, 0], X, Y, Z, rng.uniform(.4, 1.7, (26, 2)), rng.uniform(.5, 2.4, 26), STEEL, longest=4)
            for q in (0, 1.6, 3.4): p.rods([c + [s * (4.4 - q), 1, -5]], [c + [s * (9.5 + q), 3 + q * .4, -5 - q]], .16, STEEL, 6, rough=.4, metal=.6)
        for x, f, turn in ((118, 268, 1), (84, 396, -1), (150, 128, 1)):
            o = np.array([s * x, float(fore_plane(x, f)) + .9, f]); sl = np.array([s * .96, -.2894 * .96, 0]); fw = unit([0, -.0696, 1])
            line = [o - fw * 13, o - fw * 5, o - fw * 2 + sl * 3 * turn, o + fw * 9 + sl * 3 * turn, o + fw * 12 + sl * 6 * turn]
            for q in (0, 1.25): p.rods([z + sl * q for z in line[:-1]], [z + sl * q for z in line[1:]], .52, PALE * .95, 10, rough=.5, metal=.4, fine=.4)
            for z in (line[0], line[-1]):
                p.turned(z - Y * .7, Y, [(0, 2.4), (1.4, 2.4), (1.9, 1.7), (2.8, 1.5), (3.1, 0)], [GREY, PALE, STEEL, GREY], 18, rough=.5, metal=.35, fine=.4)
                clutter(p, rng, z - Y * .7 + rng.uniform(-3.5, 3.5, (9, 3)) * [1, 0, 1], X, Y, Z, rng.uniform(.3, 1.1, (9, 2)), rng.uniform(.4, 1.6, 9), GREY, longest=3)
        # Solid bodies: the deck as thick plates, the inside behind the wall.
        T = lambda x, f: float(top(np.float64(abs(x)), np.float64(f)))
        mir = lambda q: [(s * x, f) for x, f in q]
        lower = lambda x, f: top(x, f) - 5
        for q in ([(bay_x(593), 593), (41, 593), (58, 577), (bay_x(577), 577)], [(bay_x(577), 577), (58, 577), (187.2, 69), (bay_x(69), 69)], [(44, 69), (187, 69), (189, 61), (128, -33), (44, -33)],
                  [(38, -33), (128, -33), (150, -128), (38, -128)], [(38, -128), (150, -128), (286, -274), (286, -321), (38, -334)]):
            for part in (-1, 1):
                z = below(q, part)
                if len(z) >= 3 and area(z) > 4: slab(skin, mir(z), lower, top)
        for a, b in ((62, -6), (-6, -333)): slab(skin, mir([(0, a), (44, a), (44, b), (0, b)]), lambda x, f: top(x, f) * 0 + 46, lambda x, f: middle(f), ["mid_core_upper", "aft_core_upper"])


def belly(p, skin):
    for s in (1, -1):
        fore = lambda x, f: -18.5 + .2594 * (x - 13) + .0736 * (f - 593)
        aft = lambda x, f: -73 + .235 * x + 0 * f
        # Where the two planes meet on the belly: .2594 x + .0736 f - 65.52 = -73 + .235 x.
        meet = lambda x: (-7.48 - .0244 * x) / .0736
        def half(q, line):
            a, b = np.array([-3000., meet(-3000.)]), np.array([3000., meet(3000.)])
            return clip(turn_left(q), turn_left([a, b, b + [0, -line * 6000], a + [0, -line * 6000]]))
        flat = lambda f: 13 + (593 - f) * .06                                                # the keel strip between the planes
        for q in ([(13, 593), (41, 593), (58, 577), (96.3, 426), (flat(426), 426)], [(flat(426), 426), (96.3, 426), (147, 226), (flat(226), 226)], [(flat(226), 226), (147, 226), (189, 61), (44, 61)], [(44, 61), (189, 61), (128, -33), (44, -33)],
                  [(44, -33), (128, -33), (150, -128), (36, -128)], [(36, -128), (150, -128), (285, -274), (285, -330), (163, -375), (36, -414)]):
            skin_plate(p, half(q, -1), s, lambda x, f: np.maximum(fore(x, f), -64), (0, -1, 0), HULL * .97)
            skin_plate(p, half(q, 1), s, aft, (0, -1, 0), HULL * .97)
        K = lambda f: float(-18.5 + .09 * (f - 593))
        for f1, f0 in ((593, 430), (430, 250), (250, 71)):
            q = [(0, K(f1), f1), (s * flat(f1), float(bottom(np.float64(flat(f1)), np.float64(f1))), f1), (s * flat(f0), float(bottom(np.float64(flat(f0)), np.float64(f0))), f0), (0, K(f0), f0)]
            face = cladding(p, rng, q, (0, -1, 0), HULL * .97, 40, 10, lifts=(.06, .12, .2, .3))
        for i, (a, b) in enumerate(zip(KEEL_EDGE, KEEL_EDGE[1:])):
            band(p, a, b, s, bottom, -1, 9.0 if i in (0, 5) else 22.0, {1: [(40, 5, 12), (190, 5, 12), (330, 5, 12), (440, 5, 12)], 2: [(20, 4, 14)], 3: [(16, 4, 14)], 4: [(20, 7, 14)]}.get(i, ()))
            rim(p, a, b, s, bottom, -1, 4.0 if i else 3.0, 24)
        for x1, x0 in RED_BELLY: skin_plate(p, [(x0, -262), (x1, -262), (x1, -324), (x0, -324)], s, aft, (0, -1, 0), RED, 16, 5, 0, .98, .11)
        for (wa, f1, wb, f0) in ((13, 588, 13, 71), (25, 466, 25, 421), (24, 301, 24, 218), (17, 474, 17, 413), (17, 309, 17, 210)):        # the red stripe down the keel, with its broader patches
            strip = lambda x, f: K(f) + (float(bottom(np.float64(flat(f)), np.float64(f))) - K(f)) * float(x) / flat(f)
            for h, x0, x1 in ((strip, 0, wa),):
                edges = np.linspace(f1, f0, max(2, int((f1 - f0) / 60) + 1))
                for u, w in zip(edges, edges[1:]): skin_plate(p, [(x0, u), (x1, u), (x1, w), (x0, w)], s, h, (0, -1, 0), RED, 14, 4.5, 0, .8 if wa > 13 else .55, .11)
        mir = lambda q: [(s * x, f) for x, f in q]
        upper = lambda x, f: bottom(x, f) + 5
        for q in ([(0, 593), (41, 593), (58, 577), (0, 577)], [(0, 577), (58, 577), (123.4, 319), (0, 319)], [(0, 319), (123.4, 319), (189, 61), (44, 71), (0, 71)], [(44, 71), (189, 61), (128, -33), (44, -33)], [(44, -33), (128, -33), (150, -128), (36, -128)],
                  [(36, -128), (150, -128), (285, -274), (285, -330), (163, -375), (36, -414)]):
            for line in (-1, 1):
                z = half(q, line)
                if len(z) >= 3 and area(z) > 4: slab(skin, mir(z), bottom, upper)
        # Feet, sensors and small domes on the belly.
        for x, f in ((70, 330), (100, 180), (120, 20), (90, -180), (200, -300), (60, 470)):
            c = np.array([s * x, float(bottom(np.float64(x), np.float64(f))), f])
            p.turned(c, -Y, [(0, 3.4), (1.0, 3.4), (1.4, 2.6), (2.6, 2.3), (3.4, 1.2), (3.6, 0)], [STEEL, PALE, HULL, GREY, STEEL], 20, rough=.5, metal=.3, fine=.4)
    ventral_bay(p, skin)
    keel_trench(p, skin)


def box_room(p, x0, x1, y0, y1, f0, f1, tone, open_=(), k=.55, fine=.8):
    """The inside of a room. open_: sides without a wall, out of 'x0 x1 y0 y1 f0 f1'."""
    q = {"x0": ([(x0, y0, f0), (x0, y1, f0), (x0, y1, f1), (x0, y0, f1)], X), "x1": ([(x1, y0, f0), (x1, y1, f0), (x1, y1, f1), (x1, y0, f1)], -X),
         "y0": ([(x0, y0, f0), (x1, y0, f0), (x1, y0, f1), (x0, y0, f1)], Y), "y1": ([(x0, y1, f0), (x1, y1, f0), (x1, y1, f1), (x0, y1, f1)], -Y),
         "f0": ([(x0, y0, f0), (x1, y0, f0), (x1, y1, f0), (x0, y1, f0)], Z), "f1": ([(x0, y0, f1), (x1, y0, f1), (x1, y1, f1), (x0, y1, f1)], -Z)}
    for name, (c, n) in q.items():
        if name not in open_: p.quads(np.array([c]), tone, k, outward=n[None], rough=.6, metal=.3, fine=fine)


def ventral_bay(p, skin):
    """The docking bay in the belly: a wide shallow pit with rows of lights, louvres, and a ribbed door in its ceiling."""
    f0, f1, w, ceil = -57., 71., 40., -28.
    low = lambda x, f: float(bottom(np.float64(x), np.float64(f)))
    for s in (1, -1):
        for a, b, la, lb, n in (((s * w, f1), (s * w, f0), low(w, f1), low(w, f0), [-s, 0, 0]),):
            q = np.array([(a[0], la, a[1]), (b[0], lb, b[1]), (b[0], ceil, b[1]), (a[0], ceil, a[1])])
            kit.panel(p, rng, q, GREY, 14, 4, out=n, grit=1.2, windows=0)
            m = 26
            for h in (.35, .7): lit(p, q[0] + (q[1] - q[0]) * np.linspace(.05, .95, m)[:, None] + (q[3] - q[0]) * h + np.array(n) * .7, Z, n, Y, .9, .32, 1, WHITE, True)
        c = np.array([(s * 17, ceil, f0), (s * w, ceil, f0), (s * w, ceil, f1), (s * 17, ceil, f1)], float)
        kit.panel(p, rng, c, GREY * .9, 16, 5, out=-Y, grit=1.0)
        for f in np.linspace(f0 + 10, f1 - 10, 9):                                     # louvred covers beside the door
            p.boxes([[s * 28, ceil - .7, f]], [[8, .7, 5.4]], X, -Y, Z, HULL * .9, .6, rough=.6, metal=.25, fine=.6)
            for q in np.linspace(-4, 4, 6): p.boxes([[s * 28, ceil - 1.7, f + q]], [[7, .35, .35]], X, -Y, Z, DARK * 1.4, .5, rough=.6, metal=.4)
        lit(p, np.stack([np.full(34, s * 19.2), np.full(34, ceil - .3), np.linspace(f0 + 3, f1 - 3, 34)], 1), X, -Y, Z, .45, .8, 1, WHITE, True)
        p.boxes([[s * (w + 2), low(w + 2, 7) - .6, 7]], [[2.2, 1.4, 66]], X, -Y, unit([0, low(w, f1) - low(w, f0), f1 - f0]), PALE, .8, rough=.6, metal=.2, fine=.7)
        slabs = [((s * w, f) , h) for f in (f0, f1) for h in (low(w, f) + 2, -22.)]
        skin.add([(s * x, h, f) for x in (17, 44) for f in (f0 - 6, f1 + 4) for h in (ceil, -20)], ["ventral_bay", "mid_core_lower"])
        skin.add([(s * x, h, f) for x in (w, 46) for f in (f0, f1) for h in (low(w, f) + 4, -26)], ["ventral_bay", "mid_flank_lower"])
    for f, n in ((f0, Z), (f1, -Z)):
        q = np.array([(-w, low(w, f), f), (w, low(w, f), f), (w, ceil, f), (-w, ceil, f)])
        kit.panel(p, rng, q, GREY, 12, 4, out=n, grit=1.4)
        for h in (.3, .65): lit(p, q[0] + (q[1] - q[0]) * np.linspace(.06, .94, 22)[:, None] + (q[3] - q[0]) * h + n * .7, X, n, Y, .9, .32, 1, WHITE, True)
        p.boxes([[0, low(w, f) - 1.0, f - n[2] * 2]], [[w + 4, 1.4, 2.4]], X, -Y, Z, PALE, .8, rough=.6, metal=.2, fine=.7)
        skin.add([(x, h, f - n[2] * d) for x in (-w, w) for h in (low(w, f) + 2, -26) for d in (0, 5)], ["ventral_bay", "keel_bay"])
    # The room above the door, white and lit.
    box_room(p, -15.5, 15.5, -24.6, -11, -38, 42, rgb("#c9d3e0"), ("y0",), .8)
    lit(p, np.stack([np.repeat([-9., 0, 9], 12), np.full(36, -11.1), np.tile(np.linspace(-32, 36, 12), 3)], 1), X, -Y, Z, 1.1, 2.0, 1, BLUE, True)
    for s in (1, -1):
        p.boxes([[s * 16.2, ceil - .5, 2]], [[1.3, .9, 42]], X, -Y, Z, PALE, .8, rough=.6, metal=.2, fine=.5)
    for f in (-39, 43): p.boxes([[0, ceil - .5, f]], [[17.4, .9, 1.3]], X, -Y, Z, PALE, .8, rough=.6, metal=.2, fine=.5)
    skin.add([(x, h, f) for x in (-44, 44) for h in (-11, -9) for f in (-60, 71)], ["mid_core_lower"])
    for x, f in ((-47, -66), (47, -66), (-47, 78), (47, 78)): p.turned(np.array([x, low(47, f), f]), -Y, [(0, 5), (1.2, 5), (1.6, 4.2), (2.2, 4), (2.2, 3), (1.6, 2.8), (1.6, 0)], [STEEL, PALE, HULL, STEEL, GREY, DARK * 1.6], 20, rough=.5, metal=.3, fine=.5)


def keel_trench(p, skin):
    """The open trench along the keel behind the bay, full of tanks, pipes and girders."""
    w, roof = 33., -46.
    for s in (1, -1):
        a, b = (s * w, -96), (s * w, -412)
        ends = (a, b) if s < 0 else (b, a)
        works(p, *ends, (-66, -66), (roof, roof), 2.5, 1.3, .6)
        p.boxes([[s * (w + 1.5), -66.2, -254]], [[1.8, 1.3, 160]], X, -Y, Z, PALE, .8, rough=.6, metal=.2, fine=.7)
        skin.add([(s * x, h, f) for x in (w, 44) for h in (-65, -44) for f in (-96, -412)], ["keel_aft", "aft_inner_lower"])
    p.quads(np.array([[(-w, roof, -96), (w, roof, -96), (w, roof, -412), (-w, roof, -412)]]), DARK, .5, outward=-Y[None], rough=.7, metal=.4, fine=.8)
    for f, n in ((-96, -Z), (-412, Z)): kit.panel(p, rng, [(-w, -65, f), (w, -65, f), (w, roof, f), (-w, roof, f)], GREY, 10, 3, out=n, grit=1.5)
    skin.add([(x, h, f) for x in (-w, w) for h in (roof, -38) for f in (-94, -414)], ["reactor", "keel_aft"])
    for x0, x1 in ((-w - 9, 0), (0, w + 9)):                                       # the plate between the bay and the trench
        q = [(x, float(bottom(np.float64(abs(x)), np.float64(f))) + .3 if x else -65.3, f) for x, f in ((x0, -59.5), (x1, -59.5), (x1, -97), (x0, -97))]
        c = cladding(p, rng, q, (0, -1, 0), HULL * .97, 18, 6, lifts=(.06, .12, .2, .3))
        fittings(p, rng, c, GREY, .6, runs=2, plates=2, hatches=2, clusters=4, pale=PALE)
        skin.add([(x, y + e, f) for x, y, f in q for e in (0, 6)], ["keel_aft", "ventral_bay"])
    k = 900
    at = np.stack([rng.uniform(-w + 2, w - 2, k), np.full(k, roof), rng.uniform(-408, -100, k)], 1)
    clutter(p, rng, at, X, -Y, Z, np.clip(np.exp(rng.normal(.45, .55, (k, 2))), .4, 7), rng.uniform(2, 16, k), HULL * .9, longest=22)
    for x, r, f0, f1, h in ((-19, 4.6, -190, -120, 9), (19, 4.6, -190, -120, 9), (-8, 5.6, -330, -215, 10), (9, 5.0, -345, -240, 11), (21, 3.4, -390, -230, 7), (-22, 3.4, -400, -240, 7), (0, 3.0, -205, -105, 14)):
        c = np.array([x, roof - h, f1])
        long = f1 - f0
        prof = [(0, 0), (0, r * .6), (1.5, r), (long * .3, r), (long * .3, r * 1.12), (long * .36, r * 1.12), (long * .36, r), (long * .7, r), (long * .7, r * 1.12), (long * .76, r * 1.12), (long * .76, r), (long - 1.5, r), (long, r * .6), (long, 0)]
        p.turned(c, -Z, prof, [STEEL, PALE, HULL, STEEL, STEEL, STEEL, PALE, STEEL, STEEL, STEEL, HULL, PALE, STEEL], 24, rough=.5, metal=.35, fine=.7)
        for f in np.arange(f0 + 8, f1, 18): p.boxes([[x, roof - h / 2, f]], [[r * .7, h / 2, 1.0]], X, -Y, Z, GREY * .8, .5, rough=.6, metal=.3, fine=.4)
        skin.add([(x + q * r, roof - h + e * r, f) for q in (-.8, .8) for e in (-.8, 2.0) for f in (f0, f1)], ["keel_aft"])
    c = np.array([0, roof - 9, -378.])                                                 # the great ball at the end, in its cradle
    a = np.linspace(0, np.pi, 13)
    p.turned(c + [0, 11, 0], -Y, [(11 - 11 * np.cos(q), max(0, 11 * np.sin(q))) for q in a], [PALE if i % 3 else STEEL for i in range(12)], 36, rough=.45, metal=.35, fine=.7)
    p.rods([c + [11.5 * np.cos(q), 0, 11.5 * np.sin(q)] for q in np.arange(24) * np.pi / 12], [c + [11.5 * np.cos(q), 0, 11.5 * np.sin(q)] for q in (np.arange(24) + 1) * np.pi / 12], 1.0, STEEL, 8, rough=.5, metal=.5, fine=.4)
    for q in np.arange(6) * np.pi / 3 + .3: p.boxes([c + [11.6 * np.cos(q), 3, 11.6 * np.sin(q)]], [[1.1, 7, 1.1]], [np.cos(q), 0, np.sin(q)], -Y, [-np.sin(q), 0, np.cos(q)], GREY, .6, rough=.6, metal=.3, fine=.5)
    skin.hull([[(r * np.cos(q), c[1] + h, c[2] + r * np.sin(q)) for q in np.arange(8) * np.pi / 4] for h, r in ((-11, 3), (-7, 9), (0, 11.4), (9, 11.4))], ["keel_aft"])
    for f in np.arange(-398, -100, 33):                                               # girders across, with crossed struts
        p.boxes([[0, -63.6, f]], [[w, 1.0, 1.1]], X, -Y, Z, HULL, .7, rough=.6, metal=.25, fine=.5)
        for s in (1, -1): p.rods([[s * 2, -62, f + 1]], [[s * w, -52, f + 1]], .55, STEEL, 8, rough=.5, metal=.5, fine=.3)
        skin.add([(x, h, f + z) for x in (-w, w) for h in (-64.6, -62) for z in (-1.1, 1.1)], ["keel_aft"])
    windows(p, lambda s, t: np.stack([np.full_like(s, -w + 2.8), -62 + t, -400 + s], 1), Z, X, Y, 2, 12, 290, 12)
    windows(p, lambda s, t: np.stack([np.full_like(s, w - 2.8), -62 + t, -400 + s], 1), Z, -X, Y, 2, 12, 290, 12)


# ---- the edge between the plates: machinery, side hangars, bow

def edges(p, skin):
    lo = lambda x, f: float(bottom(np.float64(x), np.float64(f))) + 4.2
    hi = lambda x, f: float(top(np.float64(x), np.float64(f))) - 5.2
    for s in (1, -1):
        def wall(a, b, deep, dense=1.0, lights=1.0, la=None, skip=(), tone=GREY):
            ends = (a, b) if s > 0 else ((-b[0], b[1]), (-a[0], a[1]))
            L, H = (lo(*a), lo(*b)), (hi(*a), hi(*b))
            if s < 0: L, H = L[::-1], H[::-1]; skip = [(np.hypot(b[0] - a[0], b[1] - a[1]) - v, np.hypot(b[0] - a[0], b[1] - a[1]) - u) for u, v in skip]
            works(p, *ends, L, H, deep, dense, lights, tone, skip)
        mir = lambda q: [(s * x, f) for x, f in q]
        wall((56.5, 583), (189, 61), 9.5, 1.25, .9, tone=HULL * .95)
        wall((189, 61), (128, -33), 13, 1.1, 1.8, tone=GREY)
        wall((150, -128), (286, -274), 22, 1.05, 1.0, tone=HULL * .98)
        wall((286, -274), (286, -321), 10, 1, .5)
        e = ((111, -119), (134.5, -143.5)); e = e if s > 0 else tuple((-x, f) for x, f in e[::-1])                    # beside the hangar, where the wing begins
        works(p, *e, (-43, -37)[::s], (30, 32)[::s], 2.5, 1.6, 1.4, HULL)
        for f, x, r in ((-124, 119, 3.2), (-131, 124, 3.8), (-139, 131, 3.0)):
            p.rods([[s * x, -40, f]], [[s * x, 30, f]], r, kit.tones(rng, 1, PALE, .05), 18, rough=.5, metal=.35, fine=.6)
            for h in (-34, -18, -4, 10, 22): p.rods([[s * x, h - 1.2, f]], [[s * x, h + 1.2, f]], r * 1.12, STEEL, 18, rough=.5, metal=.5, fine=.4)
        # The body behind these walls.
        cut = lambda q: slab(skin, mir(q), lambda x, f: bottom(x, f) + 2, lambda x, f: top(x, f) - 3)
        for q in ([(24, 570), (47, 570), (113, 319), (bay_x(319), 319), (bay_x(570), 570)], [(bay_x(319), 319), (113, 319), (175, 66), (bay_x(66), 66)]):
            slab(skin, mir(q), lambda x, f: top(x, f) * 0 + FLOOR, lambda x, f: top(x, f) - 3)
            slab(skin, mir([(max(x, 0), f) if i < 3 else (0, f) for i, (x, f) in enumerate(q)]), lambda x, f: bottom(x, f) + 2, lambda x, f: top(x, f) * 0 + FLOOR)
        slab(skin, mir([(44, 66), (175, 66), (118, -36), (44, -36)]), lambda x, f: bottom(x, f) + 2, lambda x, f: top(x, f) - 3)
        slab(skin, mir([(38, -120), (113, -120), (136, -145), (266, -285), (272, -308), (150, -322), (38, -326)]), lambda x, f: bottom(x, f) + 2, lambda x, f: top(x, f) - 3)
        # Large pieces that stand out from the machinery: docking drums, cranes and blocks, each with a thick foot.
        for f, r in ((540, 3.2), (500, 3.8), (452, 4.2), (380, 5.4), (356, 5.4), (300, 4.4), (262, 5.0), (214, 4.4), (170, 5.4), (132, 4.6), (96, 5.6)):
            x = edge(OUTLINE, f) - 7
            c = np.array([s * x, lo(x, f), f]); H = hi(x, f) - lo(x, f)
            h = min(H * .75, r * 2.4)
            p.turned(c, Y, [(0, r * 1.2), (h * .12, r * 1.2), (h * .16, r), (h * .4, r), (h * .44, r * 1.12), (h * .56, r * 1.12), (h * .6, r * .92), (h * .9, r * .86), (h, r * .5), (h, 0)], [STEEL, PALE, HULL, GREY, PALE, GREY, HULL, STEEL, GREY], 26, rough=.5, metal=.35, fine=.5)
            p.rods([c + [0, h * .8, 0]], [c + [0, H, 0]], r * .34, STEEL, 10, rough=.5, metal=.5, fine=.3)
            k = 12
            q = rng.uniform(0, 2 * np.pi, k)
            clutter(p, rng, c + np.stack([r * 1.4 * np.cos(q), np.zeros(k), r * 1.4 * np.sin(q)], 1), X, Y, Z, rng.uniform(.4, 1.3, (k, 2)), rng.uniform(.8, 3.5, k), GREY, longest=4)
            skin.hull([[(c[0] + r * 1.1 * np.cos(q), c[1] + y, c[2] + r * 1.1 * np.sin(q)) for q in np.arange(6) * np.pi / 3] for y in (0, h)])
        # The great ribbed tank ahead of the hangar, and its pipes.
        x = 122
        for f in (-13.,):
            c = np.array([s * 124, -14, f - 2]); 
            p.box(c + [0, 9, 0], (12, 30, 17), PALE, 1.6, rough=.55, metal=.25, fine=.8)
            for h in np.linspace(-3, 21, 9): p.box(c + [s * 2.5, h, 0], (11, 1.1, 18.4), GREY, .2, rough=.6, metal=.3, fine=.4)
            for q in (-5.4, -1.8, 1.8, 5.4): p.rods([c + [s * 3, 22, q]], [c + [s * 3, 32, q]], 1.3, PALE, 12, rough=.5, metal=.4, fine=.4)
            skin.add([tuple(c + [a, b, d]) for a in (-6.5, 6.5) for b in (-6, 24.5) for d in (-9, 9)], ["mid_flank_upper", "side_hangar"])
        # The tall white block in the root of the wing, with its four pipes.
        d = unit([136, 0, -146]); n = np.array([-d[2], 0, d[0]]) if s > 0 else None
        for t, w, hgt, dep in ((24, 7, 17, 12), (52, 5, 9, 8), (78, 6, 8, 9), (108, 5, 6, 7), (136, 4, 4.5, 6)):
            q = np.array([150, -128.]) + np.array([d[0], d[2]]) * t
            nn = np.array([d[2], -d[0]]); nn = nn if nn[0] < 0 else -nn
            c2 = q + nn * 17
            c = np.array([s * c2[0], 0, c2[1]]); W, N = np.array([s * d[0], 0, d[2]]), np.array([-s * nn[0], 0, -nn[1]])
            p.boxes((c + N * 0)[None], [[w, dep, hgt]], W, N, Y, PALE * rng.uniform(.9, 1), .6, rough=.55, metal=.25, fine=.8)
            p.boxes((c + N * (dep + .6))[None], [[w * .8, .6, hgt * .85]], W, N, Y, HULL, .7, rough=.55, metal=.25, fine=.6)
            for h in np.linspace(-.8, .8, 5): p.boxes((c + N * (dep + 1.3) + Y * h * hgt)[None], [[w * .86, .3, .4]], W, N, Y, GREY, .6, rough=.6, metal=.3)
            for q in (-.6, -.2, .2, .6): p.rods([c + N * dep * .6 + W * q * w + Y * hgt * .95], [c + N * dep * .6 + W * q * w + Y * (hgt + 4)], w * .15, STEEL, 10, rough=.5, metal=.4)
            clutter(p, rng, c + N * (dep + 1.0) + W * rng.uniform(-.8, .8, (14, 1)) * w + Y * rng.uniform(-.8, .8, (14, 1)) * hgt, W, N, Y, rng.uniform(.3, 1.2, (14, 2)), rng.uniform(.3, 1.4, 14), STEEL, longest=3)
            skin.add([tuple(c + W * a * w + N * e * dep + Y * h * hgt) for a in (-1, 1) for e in (-1, 1) for h in (-1, 1)], ["wing_upper", "wing_lower", "aft_inner_upper", "aft_inner_lower"])
        # Round platforms with turntables along the wing's slit.
        for t in (64, 92, 122, 150):
            q = np.array([150, -128.]) + np.array([d[0], d[2]]) * t + nn * 7
            y = lo(q[0], q[1])
            p.turned(np.array([s * q[0], y, q[1]]), Y, np.array([(0, 5), (1.2, 5), (1.6, 4.4), (2.4, 4.4), (2.6, 3), (4.4, 2.6), (4.6, 1.2), (6, 1)]) * (1 - t * .002), [STEEL, PALE, HULL, DARK, GREY, STEEL, PALE], 24, rough=.5, metal=.35, fine=.4)
        side_hangar(p, skin, s)
        stern_wall(p, skin, s)
    bow(p, skin)


def side_hangar(p, skin, s):
    """The hangar in the waist: a dark wall with a glowing eight-cornered frame and a ribbed door that slides forward into the hull."""
    x, f0, f1, y0, y1 = 110.5, -115., -52., -12., 19.
    N, W = np.array([s, 0, 0.]), Z
    at = lambda f, y, o=0.: np.stack(np.broadcast_arrays(s * (x + np.asarray(o, float)), y, f), -1).astype(float)
    lo, hi = -30., 27.
    out = [(-128, lo), (-33, lo), (-33, hi), (-128, hi)]
    cut = 9.0
    ring = lambda g, c: [(f0 - g + c, y0 - g), (f1 + g - c, y0 - g), (f1 + g, y0 - g + c), (f1 + g, y1 + g - c), (f1 + g - c, y1 + g), (f0 - g + c, y1 + g), (f0 - g, y1 + g - c), (f0 - g, y0 - g + c)]
    hole, frame = ring(0, cut), ring(4.4, cut + 2.4)
    # The wall round it, in pieces that leave the opening free, and what stands on it.
    for a, b, c, d in ((-128, f0 - 4, lo, hi), (f1 + 4, -33, lo, hi), (f0 - 4, f1 + 4, lo, y0 - 4), (f0 - 4, f1 + 4, y1 + 4, hi)):
        q = at([a, b, b, a], [c, c, d, d])
        p.quads(q[None], DARK * 1.2, .55, outward=N[None], rough=.7, metal=.35, fine=.7)
        k = max(6, int((b - a) * (d - c) * .16))
        clutter(p, rng, at(rng.uniform(a + 1, b - 1, k), rng.uniform(c + .5, d - .5, k)), W, N, Y, np.clip(np.exp(rng.normal(.1, .5, (k, 2))), .3, 4), rng.uniform(1.5, 9, k), GREY, longest=8)
    for i in range(8):
        j = (i + 1) % 8
        A, B, C, D = (np.array(z) for z in (frame[i], frame[j], hole[j], hole[i]))
        P = lambda q, o: at(q[0], q[1], o)
        p.quads(np.array([[P(A, 5.2), P(B, 5.2), P(C, 4.0), P(D, 4.0)]]), PALE, .95, outward=N[None], rough=.5, metal=.2, fine=.7)
        m = np.array([(f0 + f1) / 2, (y0 + y1) / 2]); o2 = (A + B) / 2 - m
        p.quads(np.array([[P(A, 5.2), P(B, 5.2), P(B, 0), P(A, 0)]]), HULL, .7, outward=np.array([[0, o2[1], o2[0]]]), rough=.6, metal=.2, fine=.7)
        p.quads(np.array([[P(D, 4.0), P(C, 4.0), P(C, -1.2), P(D, -1.2)]]), HULL * 1.05, .8, outward=np.array([[0, -o2[1], -o2[0]]]), rough=.5, metal=.2, fine=.5)
        e = (B - A) / np.hypot(*(B - A)); long = np.hypot(*(B - A))
        way = np.array([0, e[1], e[0]]); up = np.cross(way, N)
        mid0, mid1 = A * .45 + D * .55, B * .45 + C * .55
        if i % 2:                                                                      # corners: a white tube and red signals
            p.boxes(((P(mid0, 4.9) + P(mid1, 4.9)) / 2)[None], [[long * .36, .3, .55]], way, N, up, STEEL, .7, rough=.4, metal=.5)
            lit(p, (P(mid0 * .5 + mid1 * .5, 5.25))[None], way, N, up, long * .33, .32, 1, WHITE, True)
            lit(p, np.array([P(mid0 * (1 - t) + mid1 * t, 5.35) + up * z for t in (.2, .8) for z in (-1.1, 1.1)]), way, N, up, .9, .32, .9, SIGNAL, True)
        elif i in (2, 6): lit(p, np.array([P(mid0 * .5 + mid1 * .5, 4.75)]), way, N, up, long * .34, .55, 1, rgb("#fff0b8"), True)
        else:
            t = np.linspace(.12, .88, 14)
            lit(p, np.array([P(mid0 * (1 - q) + mid1 * q, 4.75) for q in t if abs(q - .5) > .08]), way, N, up, .8, .3, .9, SIGNAL if i == 4 else AMBER, True)
        clutter(p, rng, np.array([P(A * (1 - t) + B * t, 4.6) for t in rng.uniform(.05, .95, 8)]), way, N, up, rng.uniform(.3, 1.0, (8, 2)), rng.uniform(.3, 1.0, 8), STEEL, longest=2.5)
        skin.add([tuple(P(q, o)) for q in (A, B, C, D) for o in (-1, 5)], ["side_hangar"])
    # Ledges with equipment below and above it.
    for y, dep, tone in ((-19, 12, HULL), (-26, 15, PALE), (25.5, 9, HULL)):
        p.boxes(at(-80.5, y, dep / 2)[None], [[46, dep / 2, .8]], W, N, Y, tone, .7, rough=.6, metal=.2, fine=.7)
        k = 40
        clutter(p, rng, at(rng.uniform(-124, -38, k), y + .8, rng.uniform(1, dep - 1, k)), W, Y, N, rng.uniform(.4, 1.8, (k, 2)), rng.uniform(.6, 4, k), GREY, longest=5)
        windows(p, lambda a, b: at(-124 + a, y - .4, dep + .1), W, N, Y, 1, 6, 86, .2)
        skin.add([tuple(at(f, y + h, o)) for f in (-126, -35) for h in (-.8, .8) for o in (-1, dep)], ["side_hangar", "mid_flank_lower", "gun_deck"])
    for f in (-125, -121, -43, -39): p.rods([at(f, -29, 5)], [at(f, 26, 5)], 1.5, kit.tones(rng, 1, PALE, .05), 14, rough=.5, metal=.35, fine=.5)
    # The room behind the door: white walls, lights, a dark blue floor.
    X0, X1 = sorted((s * 62, s * (x - 2.2)))
    box_room(p, X0, X1, y0, y1, f0, f1, rgb("#b9c4d2"), ("x1" if s > 0 else "x0", "y0"), .8)
    p.quads(np.array([[(X0, y0, f0), (X1, y0, f0), (X1, y0, f1), (X0, y0, f1)]]), rgb("#1e2a44"), .8, outward=Y[None], rough=.22, metal=.6, fine=.6)
    for f in np.linspace(f0 + 5, f1 - 5, 7):
        lit(p, [[s * q, y1 - .05, f] for q in (70, 82, 94)], X, -Y, Z, 3.0, .5, 1, BLUE, True)
    for q in (66, 80, 94):
        for f, n in ((f0, Z), (f1, -Z)): p.boxes([[s * q, 3.5, f]], [[.9, .9, 15]], X, n, Y, rgb("#8e98a6"), .7, rough=.5, metal=.3)
    k = 60
    clutter(p, rng, np.stack([np.full(k, s * 62), rng.uniform(y0 + 1, y1 - 2, k), rng.uniform(f0 + 2, f1 - 2, k)], 1), Z, N, Y, rng.uniform(.4, 2.2, (k, 2)), rng.uniform(.4, 2, k), rgb("#98a2b0"), longest=5)
    skin.add([(s * q, h, f) for q in (62, x - 2.4) for h in (y0 - 14, y0 - .2) for f in (-124, -40)], ["side_hangar", "mid_flank_lower"])
    skin.add([(s * q, h, f) for q in (62, x) for h in (y1, y1 + 14) for f in (-124, -40)], ["side_hangar", "gun_deck"])
    skin.add([(s * q, h, f) for q in (38, 62) for h in (-46, 46) for f in (-124, -40)], ["side_hangar", "mid_flank_lower", "mid_flank_upper", "gun_deck"])
    for a, b in ((-128, f0), (f1, -33)): skin.add([(s * q, h, f) for q in (62, x) for h in (y0 - 12, y1 + 8) for f in (a, b)], ["side_hangar"])


def stern_wall(p, skin, s):
    """What closes the wing behind: a wall of dark upright plates, and the cave from which the engines come."""
    lo = lambda x, f: float(bottom(np.float64(x), np.float64(f))) + 4
    hi = lambda x, f: float(top(np.float64(x), np.float64(f))) - 4
    wall = lambda x: -318 + (x - 150) * .11 if x > 150 else -326
    xs = np.linspace(152, 272, 10)
    for a, b in zip(xs, xs[1:]):
        fa, fb = wall(a), wall(b)
        q = np.array([(s * a, lo(a, -330), fa), (s * b, lo(b, -330), fb), (s * b, hi(b, -321), fb), (s * a, hi(a, -321), fa)])
        cladding(p, rng, q, (0, 0, -1), GREY * 1.05, 22, 7, along=(0, 1, 0), lifts=(.1, .2, .35, .6))
        p.boxes([[s * b, (q[1][1] + q[2][1]) / 2, fb - 1.2]], [[1.0, 1.6, (q[2][1] - q[1][1]) / 2]], X, -Z, Y, GREY, .6, rough=.6, metal=.3, fine=.6)
        k = 6
        clutter(p, rng, np.stack([s * rng.uniform(a + 2, b - 2, k), rng.uniform(q[1][1] + 2, q[2][1] - 2, k), np.full(k, min(fa, fb) - .4)], 1), X, -Z, Y, rng.uniform(.5, 1.8, (k, 2)), rng.uniform(.5, 2, k), STEEL, longest=4)
    a, b = ((s * 152, -326), (s * 8, -326)) if s > 0 else ((-8, -326), (-152, -326))
    L, H = (lo(152, -326), -60), (hi(152, -326), 56)
    works(p, a, b, L if s > 0 else L[::-1], H if s > 0 else H[::-1], .5, .8, .5, GREY * .75)
    windows(p, lambda q, t: np.stack([s * (110 + q * .5), 30 + t * .4, np.full_like(q, -327.5)], 1), X, -Z, Y, 2, 7, 60, 14)
    p.quads(np.array([[(s * 285, bottom(np.float64(285), np.float64(-330)) + .5, -330), (s * 163, bottom(np.float64(163), np.float64(-375)) + .5, -375), (s * 34, bottom(np.float64(34), np.float64(-415)) + .5, -415), (s * 34, bottom(np.float64(34), np.float64(-326)) + 4, -326)]]), GREY * .6, .5, outward=Y[None], rough=.7, metal=.3, fine=.9)
    k = 150                                                                            # tanks and boxes on the inside of the belly plate
    x, t = rng.uniform(44, 230, k), rng.random(k)
    aft = np.interp(x, [34, 163, 285], [-412, -372, -330]); f = -330 + (aft + 332) * t
    y = np.array([float(bottom(np.float64(a), np.float64(b))) + 2.5 for a, b in zip(x, f)])
    clutter(p, rng, np.stack([s * x, y, f], 1), X, Y, Z, np.clip(np.exp(rng.normal(.4, .5, (k, 2))), .5, 5), rng.uniform(1, 5, k), GREY * .85, longest=9)
    # The fluted shroud between the engines, hanging from the deck.
    for i, x in enumerate(np.linspace(68, 92, 5)):
        p.boxes([[s * x, 38 - i * 1.6, -336 - i * 1.5]], [[2.6, 10, 15 - i]], unit([1, 0, -.1]), unit([0, -.25, -1]), unit([0, 1, -.25]), HULL if i % 2 else PALE, .7, rough=.6, metal=.2, fine=.9)
    skin.add([(s * x, y, f) for x, y0 in ((66, 24), (95, 24)) for y in (y0, 52) for f in (-326, -350)], ["aft_inner_upper"])


def bow(p, skin):
    """The bow gate: a deep opening under the doors, a lit shelf before it, and on both sides stacked sensor drums between thick ribs."""
    face = 588.
    for s in (1, -1):
        # Jambs of the opening and the thick ribs, seen from the side as leaning blades.
        for x, half, tone in ((21.4, 1.8, PALE), (30.0, 1.0, HULL)):
            side = [(566, -14), (592, -12), (594, -4), (590, 8), (582, float(top(np.float64(x), np.float64(585))) - 2), (566, float(top(np.float64(x), np.float64(566))) - 2)]
            for q in (x - half, x + half): p.plates([np.array([(s * q, y, f) for f, y in side])], (s if q > x else -s, 0, 0), 0.0, tone, rough=.6, metal=.15, fine=.8)
            for (f0, y0), (f1, y1) in zip(side, side[1:] + side[:1]): p.quads(np.array([[(s * (x - half), y0, f0), (s * (x + half), y0, f0), (s * (x + half), y1, f1), (s * (x - half), y1, f1)]]), tone * .95, .8, outward=np.array([[0, (y0 + y1) / 2 - 3, (f0 + f1) / 2 - 580]]), rough=.6, metal=.15, fine=.7)
            for y in np.linspace(-9, 10, 6): p.box((s * x, y, 592.4 - abs(y + 4) * .25), (half * 2.5, 1.0, 1.2), GREY, .15, rough=.6, metal=.3)
            skin.add([(s * q, y, f) for q in (x - half, x + half) for f, y in side], ["bow_cheek"])
        # A dark recess with machinery between the jambs, then the drums.
        low, high = -15., 17.
        p.quads(np.array([[(s * 23, low, 572), (s * 57, low, 566), (s * 57, 9, 566), (s * 23, high, 572)]]), DARK, .5, outward=Z[None], rough=.7, metal=.4, fine=.6)
        k = 90
        x = rng.uniform(24, 55, k)
        clutter(p, rng, np.stack([s * x, rng.uniform(-13, 8, k), 571 - (x - 24) * .18], 1), X, Z, Y, np.clip(np.exp(rng.normal(-.1, .5, (k, 2))), .3, 2.6), rng.uniform(1, 11, k), GREY, longest=6)
        for y in (8.2, -1.6):                                                        # eight-cornered tanks
            c = np.array([s * 36.0, y, 570])
            for r0, z0, r1, z1, tone in ((4.9, 0, 4.9, 15.2, HULL), (4.9, 15.2, 4.2, 16.4, PALE)):
                A, B = np.array(ring8(r0)), np.array(ring8(r1))
                for i in range(8):
                    j = (i + 1) % 8
                    q = np.array([c + [A[i][0], A[i][1], z0], c + [A[j][0], A[j][1], z0], c + [B[j][0], B[j][1], z1], c + [B[i][0], B[i][1], z1]])
                    p.quads(q[None], tone * (1 if i % 2 else .94), .8, outward=(q.mean(0) - c)[None] * [1, 1, .2], rough=.55, metal=.25, fine=.6)
            p.turned(c + [0, 0, 16.4], Z, [(0, 4.55), (0, 3.0), (.5, 2.8), (.5, 0)], [PALE, STEEL, HULL], 8, rough=.55, metal=.25, fine=.5)
            p.rods([c + [q * 1.2, -1.6, 16.6] for q in (-1, 0, 1)], [c + [q * 1.2, 1.6, 16.6] for q in (-1, 0, 1)], .3, STEEL, 8, rough=.5, metal=.5)
            skin.hull([[(c[0] + a, c[1] + b, f) for a, b in ring8(4.8)] for f in (570, 586.6)], ["bow_cheek"])
        for y in (6.4, -2.4):                                                        # sensor rings, dark inside
            c = np.array([s * 47.0, y, 566])
            p.turned(c, Z, [(0, 3.2), (13, 3.2), (13.4, 3.9), (17.2, 3.9), (17.6, 3.5), (17.6, 2.7), (15.6, 2.4), (15.6, 1.7), (16.4, 1.5), (16.4, 0)], [GREY, STEEL, PALE, HULL, HULL, DARK, DARK, STEEL, DARK * 1.6], 28, rough=.45, metal=.4, fine=.4)
            skin.hull([[(c[0] + a, c[1] + b, f) for a, b in ring8(3.8)] for f in (566, 583.6)], ["bow_cheek"])
        for y, r in ((8, 1.6), (4, 1.3), (-1, 1.7), (-6, 1.3)): p.rods([[s * 53.5, y, 560]], [[s * 52.5, y, 577]], r, PALE * .95, 12, rough=.5, metal=.35, fine=.4)
        # Lower edge plate.
        p.boxes([[s * 40, -13.2, 578]], [[19, 1.0, 9]], unit([1, .25 * s, -.2 * s]), Y, Z, HULL, .8, rough=.6, metal=.2, fine=.7)
    # The shelf: a lower lip with lights, a round table and equipment, and white strips that light the opening.
    w = 19.4
    p.box((0, -9.4, 592), (2 * w + 5, 8.6, 9), HULL, 1.1, rough=.6, metal=.18, fine=.8)
    p.box((0, -4.6, 584), (2 * w + 1, 1.6, 26), PALE, .5, rough=.55, metal=.2, fine=.7)
    p.box((0, -9.2, 596.7), (2 * w - 4, 5.4, .8), DARK * 1.3, 0, rough=.6, metal=.3)
    for x in np.linspace(-15.5, 15.5, 7): p.box((x, -9.2, 597.2), (1.0, 5.6, .8), PALE, .1, rough=.6, metal=.2)
    for x, tone in ((-13, BLUE), (-8, WHITE), (8, WHITE), (13, BLUE)):
        lit(p, [[x + a, -9.2 + b, 597.2] for a in (-1.3, 0, 1.3) for b in (-1.2, 1.0)], X, Z, Y, .42, .42, 1, tone, True)
    p.turned(np.array([0, -4, 588]), Y, [(0, 7.6), (.9, 7.6), (1.2, 6.8), (1.2, 0)], [STEEL, PALE, HULL], 36, rough=.5, metal=.25, fine=.6)
    clutter(p, rng, np.stack([rng.uniform(-17, 17, 40), np.full(40, -3.8), rng.uniform(574, 595, 40)], 1), X, Y, Z, rng.uniform(.4, 1.4, (40, 2)), rng.uniform(.4, 1.8, 40), GREY, longest=4)
    p.box((0, -4.2, 575.5), (2 * w - 2, 2.2, 1.6), HULL, .3, rough=.6, metal=.2)
    lit(p, [[x, -3.05, 575.5] for x in np.linspace(-16, 16, 9)], X, Y, Z, 1.7, .5, 1, WHITE, True)
    skin.add([(x, y, f) for x in (-22, 22) for y in (-14, -4) for f in (571, 596)], ["bow_shelf"])
    skin.add([(x, y, f) for x in (-22, 22) for y in (-19, -10) for f in (560, 594)], ["bow_shelf", "keel_bow"])
    # The beam over the opening, just under the doors, with two white and two red lamps.
    p.box((0, 17.2, 583), (2 * w + 3, 2.8, 16), GREY, .4, rough=.6, metal=.25, fine=.7) if False else None


# ---- the flight deck under the doors

def hangar(p, skin):
    """A long trench, 510 m by 30 to 84: a dark polished floor, walls of white frames with lit panels between them, and the control rooms in its aft wall."""
    f0, f1 = 62., 575.
    cold, frame, floor = rgb("#8fa3c0"), rgb("#c6ced8"), rgb("#131c30")
    cuts = np.linspace(f1, f0, 24)
    for a, b in zip(cuts, cuts[1:]):
        wa, wb = float(bay_x(a)), float(bay_x(b))
        p.quads(np.array([[(-wa, FLOOR, a), (wa, FLOOR, a), (wb, FLOOR, b), (-wb, FLOOR, b)]]), floor, .85, outward=Y[None], rough=.24, metal=.65, fine=.7)
        lit(p, [[0, FLOOR + .06, (a + b) / 2]], X, Y, Z, .22, 4.5, .55, BLUE, True)
        for s in (1, -1):
            lit(p, [[s * (wa + wb) / 2 * .55, FLOOR + .06, (a + b) / 2]], X, Y, Z, .16, 5.5, .4, BLUE, True)
            ha, hb = float(fore_plane(door_x(a), a)) - .3, float(fore_plane(door_x(b), b)) - .3
            N = unit([-s, 0, -s * s * (wb - wa) / (a - b)])
            P = lambda t, h, o=0.: np.array([s * (wa + (wb - wa) * t), FLOOR + (h if h <= 1 else 1) * (ha + (hb - ha) * t - FLOOR), a + (b - a) * t]) + N * o
            p.quads(np.array([[P(0, 0), P(1, 0), P(1, 1), P(0, 1)]]), cold, .9, outward=N[None], rough=.4, metal=.3, fine=.8)
            d = unit(P(1, .3) - P(0, .3))
            if a > 520:                                                              # by the gate: a white wall with upright light strips
                p.quads(np.array([[P(0, 0, .4), P(1, 0, .4), P(1, .97, .4), P(0, .97, .4)]]), frame, .95, outward=N[None], rough=.5, metal=.2, fine=.7)
                for t in np.linspace(.08, .92, 6):
                    p.boxes(((P(t, .1, .7) + P(t, .9, .7)) / 2)[None], [[.35, .3, (P(t, .9)[1] - P(t, .1)[1]) / 2]], d, N, Y, STEEL, .7, rough=.5, metal=.4)
                    lit(p, [P(t + .07, h, .5) for h in np.linspace(.15, .85, 6)], d, N, Y, .32, .9, 1, WHITE, True)
                continue
            # Two rows of tall lit panels between white posts and beams.
            for t in (0, .5): p.boxes(((P(t, 0, .9) + P(t, 1, .9)) / 2)[None], [[.8, .9, (P(t, 1)[1] - P(t, 0)[1]) / 2]], d, N, Y, frame, .9, rough=.5, metal=.2, fine=.5)
            for h, r in ((.02, .8), (.36, .55), (.70, .55), (.985, .7)): p.boxes(((P(0, h, .9) + P(1, h, .9)) / 2)[None], [[np.linalg.norm(P(1, h) - P(0, h)) / 2, .9, r]], unit(P(1, h) - P(0, h)), N, unit(np.cross(unit(P(1, h) - P(0, h)), N)) * (1 if np.cross(unit(P(1, h) - P(0, h)), N)[1] > 0 else -1), frame, .9, rough=.5, metal=.2, fine=.5)
            for t0, t1 in ((.04, .46), (.54, .96)):
                for h0, h1, g in ((.05, .33, .012), (.39, .67, .03), (.73, .955, .07)):
                    q = np.array([P(t0, h0, .15), P(t1, h0, .15), P(t1, h1, .15), P(t0, h1, .15)])
                    p.quads(q[None], rgb("#aac4ec"), 1, outward=N[None], rough=.4, metal=.1, fine=.7, glow=g)
                    if h0 > .7: lit(p, [(q[2] + q[3]) / 2 - Y * .7 + N * .2], d, N, Y, np.linalg.norm(q[1] - q[0]) * .46, .28, 1, BLUE, True)
                p.boxes(((P(t0, .39, .6) + P(t1, .67, .6)) / 2)[None], [[np.linalg.norm(P(t1, .67) - P(t0, .39)) / 2, .2, .3]], unit(P(t1, .67) - P(t0, .39)), N, unit(np.cross(unit(P(t1, .67) - P(t0, .39)), N)), frame * .9, .8, rough=.5, metal=.3)
            k = 5                                                                     # gear at the foot of the wall
            clutter(p, rng, np.array([P(t, 0, 2.2) for t in rng.random(k)]), d, Y, N, rng.uniform(.4, 1.8, (k, 2)), rng.uniform(.6, 3, k), rgb("#8a94a2"), longest=4)
    # Aft wall: a sloping white beam on top, control rooms with lit frames on both sides, and a wide gate between them.
    h = float(fore_plane(49., 73.)) + 3; w = float(bay_x(f0))
    p.quads(np.array([[(-w, FLOOR, f0), (w, FLOOR, f0), (w, h, f0), (-w, h, f0)]]), rgb("#5c6878"), .7, outward=Z[None], rough=.5, metal=.35, fine=.8)
    p.box((0, h - 4, f0 + 1.6), (2 * w, 5, 4), frame, .8, rough=.5, metal=.2, fine=.7)
    p.box((0, h - 9.5, f0 + .8), (2 * w, 3, 2), rgb("#8d97a5"), .4, rough=.5, metal=.3, fine=.7)
    k = 230
    x, y = rng.uniform(-w + 1, w - 1, k), rng.uniform(FLOOR + 2, h - 12, k)
    ok = (np.abs(x) > 21) | (y > 28); x, y = x[ok], y[ok]; k = len(x)
    clutter(p, rng, np.stack([x, y, np.full(k, f0)], 1), X, Z, Y, np.clip(np.exp(rng.normal(-.1, .45, (k, 2))), .3, 3), rng.uniform(.4, 2.6, k), rgb("#7c8896"), longest=6)
    for s in (1, -1):
        for x0, y0, a, b in ((s * 28, 30, 4.5, 6.5), (s * 38, 30, 3.8, 6.5), (s * 31, 12, 6.5, 5.5)):  # rooms in dashed light
            p.box((x0, y0, f0 + 1.2), (2 * a + 1.4, 2 * b + 1.4, 2.4), rgb("#39434f"), .3, rough=.5, metal=.3)
            m, q = int(a * 1.3), int(b * 1.3)
            lit(p, [[x0 + t, y0 + e * b, f0 + 2.5] for t in np.linspace(-a, a, m + 1) for e in (-1, 1)], X, Z, Y, .48, .16, 1, WHITE, True)
            lit(p, [[x0 + e * a, y0 + t, f0 + 2.5] for t in np.linspace(-b, b, q + 1) for e in (-1, 1)], X, Z, Y, .16, .48, 1, WHITE, True)
            lit(p, [[x0 + t, y0 + e, f0 + 2.5] for t in (-a * .45, 0, a * .45) for e in (-b * .4, b * .35)], X, Z, Y, .55, .3, 1, BLUE, True)
    gate = [(-19, FLOOR), (-19, 14), (-12, 23), (12, 23), (19, 14), (19, FLOOR)]
    for (x0, y0), (x1, y1) in zip(gate, gate[1:]):
        a, b = np.array([x0, y0, f0 + 1.4]), np.array([x1, y1, f0 + 1.4]); d = unit(b - a); u = np.cross(Z, d)
        p.boxes(((a + b) / 2)[None], [[np.linalg.norm(b - a) / 2 + .8, 1.4, 1.5]], d, Z, u, frame, .9, rough=.5, metal=.2, fine=.5)
        t = np.linspace(.04, .96, max(3, int(np.linalg.norm(b - a) / 1.7)))[:, None]
        lit(p, a + (b - a) * t + Z * 1.5, d, Z, u, .55, .22, 1, WHITE, True)
    p.quads(np.array([[(-18, FLOOR, f0 + .5), (18, FLOOR, f0 + .5), (18, 14, f0 + .5), (-18, 14, f0 + .5)], [(-18, 14, f0 + .5), (18, 14, f0 + .5), (11.5, 22.4, f0 + .5), (-11.5, 22.4, f0 + .5)]]), DARK * .8, .6, outward=Z[None], rough=.5, metal=.5, fine=.6)
    for y in np.arange(FLOOR + 2, 20, 2.4): p.boxes([[0, y, f0 + .9]], [[17.5 if y < 14 else 17.5 - (y - 14) * .8, .4, .7]], X, Z, Y, STEEL * .7, .6, rough=.5, metal=.5, fine=.4)
    skin.add([(x, y, f) for x in (-w - 3, w + 3) for y in (FLOOR - 4, h - 1) for f in (f0, f0 - 20)], ["mid_core_upper"])
    # Under the floor, and the solid walls.
    skin.add([(s * float(bay_x(f)), y, f) for s in (-1, 1) for y in (FLOOR - 4, FLOOR) for f in (f0, 318.5)], ["hangar_aft"])
    skin.add([(s * float(bay_x(f)), y, f) for s in (-1, 1) for y in (FLOOR - 4, FLOOR) for f in (318.5, f1)], ["hangar_fore"])


def leaf():
    q = Part(); q.skin = Skin(); return q


HATCH = [(0, 200), (27, 200), (32, 206), (32, 282), (27, 288), (0, 288)]


def doors():
    out = {}
    for s, side in ((1, "s"), (-1, "p")):
        p = leaf()
        up = lambda x, f: crest(f)
        tip = lambda f: 59 + (73 - 59) * 0
        # The slab, in convex pieces round the hatch.
        W = lambda f: float(door_x(f))
        plans = [[(0.12, 592.5), (W(592.5), 592.5), (W(440), 440), (0.12, 440)], [(0.12, 440), (W(440), 440), (W(288), 288), (0.12, 288)], [(32, 288), (W(288), 288), (W(200), 200), (32, 200)], [(0.12, 200), (W(200), 200), (49, 73), (0.12, 59.5)],
                 [(27, 200), (32, 206), (32, 200)], [(27, 288), (32, 288), (32, 282)]]
        for q in plans:
            c = np.array([(s * x, float(crest(f)), f) for x, f in q])
            if area(np.array(q)) > 60:
                f = cladding(p, rng, c - [0, .35, 0], (0, 1, 0), RED, 34, 9, lifts=(.08, .16, .26, .42), spread=.13)
                m = area(f.poly) / 1000
                fittings(p, rng, f, RED * .82, .6, runs=rng.poisson(m * 1.1), plates=rng.poisson(m * 1.0), hatches=rng.poisson(m * .5), clusters=rng.poisson(m * 2.6), pale=RED * 1.06, dark=RED * .4)
            else: p.quads(np.array([[c[0], c[1], c[2], c[2]]]), RED, 1, outward=Y[None], rough=.6, metal=.14, fine=.8)
            p.quads(np.array([[z - [0, SLAB, 0] for z in (c if len(c) == 4 else [c[0], c[1], c[2], c[2]])]]), GREY, .6, outward=-Y[None], rough=.7, metal=.3, fine=.8)
            p.skin.add([(z[0], z[1] - h, z[2]) for z in c for h in (0, SLAB)])
        # White sides, full of small gear; under the seam a truss.
        def side_wall(a, b, tone, gear, low=SLAB):
            A, B = (np.array([s * q[0], float(crest(q[1])), q[1]]) for q in (a, b))
            d = unit(B - A); n = unit(np.cross(d, Y)); m = np.array([s * 20, 0, 300.]); mid = (A + B) / 2
            n = n if n @ np.array([(1 if gear else -1) * s, 0, 0]) > 0 or abs(n[0]) < .3 else -n
            if abs(n[0]) < .3 or not gear: n = n if n @ (np.array([mid[0] - s * W(mid[2]) / 2, 0, mid[2] - np.clip(mid[2], 80, 580)])) > 0 else -n
            p.quads(np.array([[A, B, B - [0, low, 0], A - [0, low, 0]]]), tone, .85, outward=n[None], rough=.55, metal=.15, fine=.7)
            return A, B, d, n
        A, B, d, n = side_wall((W(592.5), 592.5), (49, 73), PALE, True)
        long = np.linalg.norm(B - A)
        k = int(long / 2.6); t = np.sort(rng.random(k))[:, None]
        clutter(p, rng, A + (B - A) * t - Y * rng.uniform(.8, 3.2, (k, 1)), d, n, np.cross(d, n), np.clip(np.exp(rng.normal(-.35, .5, (k, 2))) * [1.6, .8], .2, 3), rng.uniform(.15, .8, k), HULL, longest=5)
        for h in (.25, 3.7): p.boxes(((A + B) / 2 - Y * h + n * .3)[None], [[long / 2, .3, .22]], d, n, np.cross(d, n), PALE, .8, rough=.6, metal=.2, fine=.5)
        A, B, d, n = side_wall((W(592.5), 592.5), (0.12, 592.5), PALE, False)
        k = 34
        clutter(p, rng, A + (B - A) * rng.uniform(.03, .97, (k, 1)) - Y * rng.uniform(.6, 3.3, (k, 1)), d, n, np.cross(d, n), rng.uniform(.25, 1.0, (k, 2)), rng.uniform(.2, .9, k), GREY, longest=3)
        side_wall((49, 73), (0.12, 59.5), PALE, False)
        for a, b in ((592.5, 288.5), (199.5, 59.5)):                                  # the inner edge: posts, a rail and crossed struts
            A, B = (np.array([s * .12, float(crest(f)), f]) for f in (a, b)); n = np.array([-s, 0, 0.])
            p.quads(np.array([[A, B, B - [0, SLAB, 0], A - [0, SLAB, 0]]]), rgb("#59626e"), .6, outward=n[None], rough=.6, metal=.3, fine=.6)
            m = max(3, int(abs(a - b) / 9)); f = np.linspace(a - .6, b + .6, m)
            y = crest(f)
            p.boxes(np.stack([np.full(m, s * .75), y - SLAB / 2, f], 1), [[.45, .55, SLAB / 2]], Z, [s, 0, 0], Y, PALE, .8, rough=.5, metal=.2, fine=.4)
            for h in (.3, SLAB - .3): p.rods(np.stack([np.full(m - 1, s * .6), y[:-1] - h, f[:-1]], 1), np.stack([np.full(m - 1, s * .6), y[1:] - h, f[1:]], 1), .3, PALE, 6, rough=.5, metal=.2)
            p.rods(np.stack([np.full(m - 1, s * .6), y[:-1] - .4, f[:-1]], 1), np.stack([np.full(m - 1, s * .6), y[1:] - SLAB + .4, f[1:]], 1), .22, PALE, 6, rough=.5, metal=.2)
            lit(p, np.stack([np.full(m - 1, s * .7), (y[1:] + y[:-1]) / 2 - SLAB - .05, (f[1:] + f[:-1]) / 2], 1), Z, -Y, X, 2.6, .35, .9, BLUE, True)
        # The rim of the hatch, and the frame of the grid.
        for a, b in zip(HATCH, HATCH[1:]):
            A, B = (np.array([s * (q[0] + (.6 if q[0] > 1 else 0)), float(crest(q[1])), q[1]]) for q in (a, b)); d = unit(B - A)
            p.boxes(((A + B) / 2 + Y * .3)[None], [[np.linalg.norm(B - A) / 2 + .4, .4, .7]], d, Y, np.cross(d, Y), RED * .7, .7, rough=.6, metal=.2, fine=.5)
            p.quads(np.array([[A, B, B - [0, SLAB, 0], A - [0, SLAB, 0]]]), GREY, .6, outward=(np.array([s * 14, 0, 244.]) - (A + B) / 2)[None] * [1, 0, 1], rough=.6, metal=.3, fine=.6)
        # Lifting gear, in white pairs beside the seam, and hinges.
        for x, f, k in ((5.2, 297, 1.0), (4.2, 362, .62), (3.6, 430, .4), (13, 470, .4), (11, 476, .34)):
            c = np.array([s * x, float(crest(f)), f])
            p.box(c + [0, 1.5 * k, 0], np.array([7.2, 3.6, 5.6]) * k, PALE, .5 * k, rough=.55, metal=.18, fine=.5)
            p.box(c + [0, 3.4 * k, .2 * k], np.array([5.4, 1.2, 3.6]) * k, HULL, .3 * k, rough=.55, metal=.2, fine=.5)
            for q in (-1, 1): p.box(c + [q * 4.4 * k, 1.0 * k, 0], np.array([1.9, 2.2, 3.4]) * k, GREY, .2 * k, rough=.55, metal=.3, fine=.4)
            clutter(p, rng, c + [0, 4.0 * k, 0] + rng.uniform(-1.6, 1.6, (6, 3)) * [k, 0, .8 * k], X, Y, Z, rng.uniform(.25, .7, (6, 2)) * k, rng.uniform(.3, .9, 6) * k, STEEL, longest=1.2)
            p.skin.add([tuple(c + np.array([a * 5, b * 4.2, e * 2.8]) * k) for a in (-1, 1) for b in (0, 1) for e in (-1, 1)])
        # The long white fairing on the outer side.
        a, b = 333., 283.
        A, B = (np.array([s * (W(f) - .4), float(crest(f)), f]) for f in (a, b)); d, n = unit(B - A), np.array([s, 0, .05])
        prof = [(0, .9), (4.6, .2), (6.4, -1.4), (6.4, -2.6), (0, -3.9)]
        for (u0, v0), (u1, v1) in zip(prof, prof[1:]):
            q = np.array([A + d * 5 * (u0 / 6.4) + n * u0 + Y * v0, B - d * 5 * (u0 / 6.4) + n * u0 + Y * v0, B - d * 5 * (u1 / 6.4) + n * u1 + Y * v1, A + d * 5 * (u1 / 6.4) + n * u1 + Y * v1])
            cladding(p, rng, q, n * abs(v1 - v0) + Y * (1 if v0 > -2 else -1) * abs(u1 - u0), PALE, 18, 5, lifts=(.04, .08, .12, .2), gap=.12)
        for z, e in ((A, -1), (B, 1)): p.quads(np.array([[z, z + d * -e * 5 + n * 6.4 - Y * 1.4, z + d * -e * 5 + n * 6.4 - Y * 2.6, z - Y * 3.9]]), PALE * .9, .8, outward=(d * e)[None], rough=.6, metal=.2, fine=.7)
        clutter(p, rng, A + (B - A) * rng.uniform(.2, .8, (16, 1)) + n * rng.uniform(1, 4, (16, 1)) + Y * .6, d, Y, n, rng.uniform(.3, 1.2, (16, 2)), rng.uniform(.3, 1, 16), GREY, longest=3)
        p.skin.add([tuple(z) for z in (A + Y * .9, B + Y * .9, A - Y * 3.9, B - Y * 3.9, A + d * 5 + n * 6.4 - Y * 1.4, B - d * 5 + n * 6.4 - Y * 1.4, A + d * 5 + n * 6.4 - Y * 2.6, B - d * 5 + n * 6.4 - Y * 2.6)])
        if s: openness(p, 10, 14, grain=.6)
        out["door_bay_" + side] = p
        # The small hatch: a ribbed grid.
        p = leaf()
        c = np.array([(s * (x if x else .1), float(crest(f)) - .2, f) for x, f in HATCH])
        p.plates([c - [0, .5, 0]], Y, 0.0, RED * .5, rough=.7, metal=.2, fine=.8)
        n = unit([0, 1, .0696 + .2894 * 0])
        for f in np.arange(203, 287, 5.4):
            w = 26.4 if f < 206 or f > 282 else 31.4
            for x0 in np.arange(.5, w - 1, 6.2):
                x1 = min(w, x0 + 5.7)
                y = float(crest(f)) - .35
                p.boxes([[s * (x0 + x1) / 2, y, f + .1]], [[(x1 - x0) / 2, .42, 2.35]], X, Y, Z, kit.tones(rng, 1, RED, .07), .8, rough=.55, metal=.2, fine=.5)
                p.boxes([[s * (x0 + x1) / 2, y + .55, f + .1]], [[(x1 - x0) / 2 - .5, .14, .35]], X, Y, Z, RED * .75, .7, rough=.55, metal=.3)
        p.quads(np.array([[z - [0, 3, 0] for z in (c[0], c[1], c[4], c[5])], [z - [0, 3, 0] for z in (c[1], c[2], c[3], c[4])]]), GREY, .6, outward=-Y[None], rough=.7, metal=.3, fine=.8)
        for a, b in zip(c, np.roll(c, -1, 0)): p.quads(np.array([[a, b, b - [0, 3, 0], a - [0, 3, 0]]]), GREY, .7, outward=((a + b) / 2 - c.mean(0))[None] * [1, 0, 1], rough=.6, metal=.3, fine=.5)
        p.skin.add([(z[0], z[1] - h, z[2]) for z in c for h in (0, 3)])
        openness(p, 10, 6, grain=.4)
        out["door_hatch_" + side] = p
        # The blast door of the side hangar.
        p = leaf()
        x, f0, f1, y0, y1 = s * 109.4, -115., -52., -12., 19.
        p.box((x, (y0 + y1) / 2, (f0 + f1) / 2), (1.2, y1 - y0, f1 - f0), GREY * .9, .1, rough=.55, metal=.35, fine=.7)
        f = np.arange(f0 + .8, f1, 1.45)
        p.boxes(np.stack([np.full(len(f), x + s * .8), np.full(len(f), (y0 + y1) / 2), f], 1), [[.42, .3, (y1 - y0) / 2 - .4]], Z, [s, 0, 0], Y, kit.tones(rng, len(f), HULL * .95, .04), .7, rough=.5, metal=.35, fine=.3)
        for y in (y0 + 3, y1 - 5): p.boxes([[x + s * 1.2, y, (f0 + f1) / 2]], [[(f1 - f0) / 2, .35, .5]], Z, [s, 0, 0], Y, STEEL, .7, rough=.5, metal=.45, fine=.4)
        for f in (-92, -80): p.boxes([[x + s * 1.5, y1 - 8, f]], [[3.6, .4, 2.2]], Z, [s, 0, 0], Y, HULL, .7, rough=.5, metal=.3, fine=.4)
        p.skin.add([(x + a, y, f) for a in (-.7, .7) for y in (y0, y1) for f in (f0, f1)])
        out["door_side_" + side] = p
    # The gate in the bow: gold in the light of its lamps.
    p = leaf()
    p.box((0, 6.6, 574.3), (36.6, 26, 1.0), GREY, .1, rough=.5, metal=.4, fine=.7)
    x = np.arange(-17.4, 17.6, 1.3)
    p.boxes(np.stack([x, np.full(len(x), 6.6), np.full(len(x), 575.0)], 1), [[.42, .35, 12.4]], X, Z, Y, kit.tones(rng, len(x), rgb("#8f8468"), .04), .7, rough=.42, metal=.55, fine=.3)
    for y in (-4.4, 17.4): p.boxes([[0, y, 575.3]], [[18, .4, 1.0]], X, Z, Y, STEEL, .7, rough=.5, metal=.5, fine=.4)
    lit(p, [[q, 17.9, 575.8] for q in (-3.4, 3.4)], X, Z, Y, 1.5, .5, 1, WHITE, True)
    lit(p, [[q, 17.9, 575.8] for q in (-9, 9)], X, Z, Y, 1.2, .5, 1, SIGNAL, True)
    p.skin.add([(a, y, f) for a in (-18.3, 18.3) for y in (-6.4, 19.6) for f in (573.8, 575.2)])
    out["door_bow_gate"] = p
    p = leaf()                                                                    # the door in the ceiling of the docking bay
    p.box((0, -26.2, 2), (30.6, 1.0, 78), GREY, .1, rough=.55, metal=.35, fine=.7)
    f = np.arange(-36, 41, 2.2)
    p.boxes(np.stack([np.zeros(len(f)), np.full(len(f), -26.9), f], 1), [[14.6, .3, .6]], X, -Y, Z, kit.tones(rng, len(f), HULL, .05), .7, rough=.5, metal=.35, fine=.4)
    p.boxes([[0, -27.3, 2]], [[1.4, .35, 38]], X, -Y, Z, PALE, .8, rough=.5, metal=.25, fine=.5)
    p.skin.add([(a, y, f) for a in (-15.2, 15.2) for y in (-27, -25.7) for f in (-37, 41)])
    out["door_ventral"] = p
    return out


# ---- the tower

def hull_wall(p, q, out, tone=HULL, big=20, small=5.5, busy=1.0, along=(0, 1, 0), lights=1.0, spread=.05):
    """An outer wall of the tower: plates, patches, bays with machinery, and a few rows of windows."""
    f = cladding(p, rng, q, out, tone, big, small, along=along, lifts=(.05, .10, .18, .32), gap=.14, spread=spread, fine=.7)
    m = area(f.poly) / 400 * busy
    some = lambda per: rng.poisson(m * per)
    fittings(p, rng, f, GREY, .42, bays=some(.09), runs=some(.6), plates=some(.7), hatches=some(.3), clusters=some(1.3), pale=PALE)
    for _ in range(rng.poisson(m * .30 * lights)):
        uv = f.scatter(rng, 6, 5)
        if len(uv) == 0: continue
        k = rng.integers(4, 11)
        c = uv[0] + np.stack([np.zeros(k), (np.arange(k) - k / 2) * 1.0], 1) if abs(f.x[1]) > .5 else uv[0] + np.stack([(np.arange(k) - k / 2) * 1.0, np.zeros(k)], 1)
        c = c[f.holds(c, 1.0)]
        if len(c) < 3: continue
        d = f.z if abs(f.x[1]) > .5 else f.x; v = f.x if abs(f.x[1]) > .5 else f.z
        p.boxes(f.at(c.mean(0), .3), [[len(c) * .55 + .5, .34, .75]], d, f.n, v, DARK, .6, rough=.6, metal=.3)
        lit(p, f.at(c, .7), d, f.n, v, .33, .42, .95)
    return f


def tower(p, skin):
    base = 60.5
    # The central ramp, leaning back at 23 degrees: gear on its face, and a lit slit two thirds of the way up.
    A, B = np.array([0, base - 1, 14.]), np.array([0, 134., -162.])
    d = unit(B - A); n = unit(np.cross(X, d)); n = n if n[1] > 0 else -n
    long = np.linalg.norm(B - A)
    wide = lambda t: 15 - 1.2 * t
    at = lambda t, x, o=0.: A + (B - A) * t + X * x + n * o
    f = cladding(p, rng, [at(0, -wide(0)), at(0, wide(0)), at(1, wide(1)), at(1, -wide(1))], n, HULL, 20, 5.5, along=d, lifts=(.06, .12, .2, .35), spread=.05)
    for s in (1, -1):                                                            # smooth white rails on both sides
        q0, q1 = at(0, s * (wide(0) - 1.5), .9), at(1, s * (wide(1) - 1.5), .9)
        p.boxes(((q0 + q1) / 2)[None], [[1.5, 1.0, long / 2]], X, n, d, PALE, .9, rough=.55, metal=.14, fine=.9)
        foot = lambda t, x: np.array([s * x, base - .5, 0]) + [0, 0, (A + (B - A) * t)[2]]
        q = np.array([at(0, s * wide(0)), at(1, s * wide(1)), (s * (wide(1) + 1), 118, -162), (s * (wide(0) + 1), base - 1, 14)])
        hull_wall(p, [at(0, s * wide(0)), at(1, s * wide(1)), at(1, s * (wide(1) + 1.2), -13), at(.13, s * (wide(0) + 1.2), -9)], (s, .2, .2), PALE, along=d, lights=0)
    taken = []
    for t, half, h in ((.10, 9.5, 5), (.20, 8, 6), (.30, 9, 5), (.52, 9, 6), (.72, 9.5, 6), (.86, 9, 5)):      # groups of machinery on the face
        k = 26
        clutter(p, rng, np.array([at(t + a / long, b, .2) for a, b in zip(rng.uniform(-h, h, k), rng.uniform(-half, half, k))]), X, n, d, np.clip(np.exp(rng.normal(-.1, .45, (k, 2))) * [1.4, .8], .25, 3.4), rng.uniform(.4, 2.0, k), GREY, longest=5)
        p.boxes(at(t, 0, .35)[None], [[half + .8, .35, h * .55]], X, n, d, HULL * .95, .7, rough=.6, metal=.2, fine=.6)
    for t0, t1 in ((.36, .47),):                                                 # a framed panel
        for x in (-6.4, 6.4): p.boxes(at((t0 + t1) / 2, x, .5)[None], [[.5, .5, (t1 - t0) * long / 2]], X, n, d, PALE, .8, rough=.6, metal=.2, fine=.4)
        for t in (t0, t1): p.boxes(at(t, 0, .5)[None], [[6.9, .5, .5]], X, n, d, PALE, .8, rough=.6, metal=.2, fine=.4)
    for i, x in enumerate((-5.4, 0, 5.4)):
        for t in (.66, .695): p.turned(at(t, x), n, [(0, 2.1), (.7, 2.1), (1.0, 1.7), (1.0, 1.1), (1.5, .9), (1.5, 0)], [STEEL, PALE, DARK, STEEL, GREY], 18, rough=.5, metal=.35, fine=.3)
    p.boxes(at(.60, 0, 1.4)[None], [[10.5, 1.4, 2.0]], X, n, d, HULL, .8, rough=.6, metal=.2, fine=.5)
    p.boxes(at(.585, 0, 1.1)[None], [[9.6, .9, 1.0]], X, n, d, DARK, .5, rough=.5, metal=.4)
    lit(p, np.array([at(.578, x, 1.3) for x in np.linspace(-8.6, 8.6, 17)]), X, -d, n, .3, .45, 1)
    p.boxes(at(.045, 0, 1.0)[None], [[6.5, 1.0, 4.0]], X, n, d, GREY, .7, rough=.6, metal=.25, fine=.5)
    for x in (-3.6, 3.6): p.rods([at(.02, x, 1.6)], [at(.075, x, 1.6)], 1.6, PALE, 14, rough=.5, metal=.3, fine=.5)
    skin.add([tuple(at(t, s * wide(t), 1.6)) for t in (0, 1) for s in (1, -1)] + [(s * 15, base - 3, z) for s in (1, -1) for z in (12, -162)], ["ramp"])
    # The deck between the necks.
    f = cladding(p, rng, [(-14, 134.4, -162), (14, 134.4, -162), (22, 134.4, -190), (22, 134.4, -283), (-22, 134.4, -283), (-22, 134.4, -190)], Y, HULL * .95, 18, 5)
    fittings(p, rng, f, GREY, .5, bays=2, runs=5, plates=4, hatches=4, clusters=12, pale=PALE)
    p.box((0, 141, -252), (24, 14, 34), HULL, 2.5, rough=.6, metal=.2, fine=.8)
    clutter(p, rng, np.stack([rng.uniform(-10, 10, 60), np.full(60, 148), rng.uniform(-267, -237, 60)], 1), X, Y, Z, rng.uniform(.4, 1.8, (60, 2)), rng.uniform(.4, 3, 60), GREY, longest=4)
    for h, z0, z1 in ((166, -196, -206), (172, -262, -270)):                    # catwalks from neck to neck
        p.box((0, h, (z0 + z1) / 2), (46, 2.4, z0 - z1), HULL, .5, rough=.6, metal=.2, fine=.6)
        clutter(p, rng, np.stack([rng.uniform(-20, 20, 20), np.full(20, h + 1.2), rng.uniform(z1 + 1, z0 - 1, 20)], 1), X, Y, Z, rng.uniform(.3, 1.2, (20, 2)), rng.uniform(.4, 1.6, 20), GREY, longest=3)
        lit(p, [[x, h, z0 + .06] for x in np.arange(-19, 19.5, 1.6)], X, Z, Y, .3, .4, .9)
        skin.add([(x, h + y, z) for x in (-22, 22) for y in (-1.2, 1.2) for z in (z0, z1)], ["neck"])
    skin.add([(x, y, z) for x in (-22, 22) for y in (118, 134.6) for z in (-162, -283)], ["cross_deck"])
    skin.add([(x, y, z) for x in (-12, 12) for y in (134, 148.5) for z in (-235, -269)], ["cross_deck"])
    for s in (1, -1):
        P = lambda x, y, z: np.array([s * x, y, z], float)
        # Side ramps: lower than the middle one, in two leaning faces with a ledge full of gear between them.
        q = [P(15.5, base, -8), P(27, base, -14), P(24, 128, -170), P(14, 128, -166)]
        f = hull_wall(p, q, (0, .5, .8), HULL, along=(0, .4, -.9))
        k = 70
        t, u = rng.uniform(.05, .95, k), rng.uniform(.15, .85, k)
        c = np.array([(q[0] * (1 - a) + q[3] * a) * (1 - b) + (q[1] * (1 - a) + q[2] * a) * b for a, b in zip(t, u)])
        clutter(p, rng, c, X * s, f.n, unit(q[3] - q[0]), np.clip(np.exp(rng.normal(-.2, .45, (k, 2))), .25, 2.6), rng.uniform(.4, 2.2, k), GREY, longest=6)
        for x in (17.2, 25.4):                                                  # long pipes up the slope
            a, b = P(x, base + 1.4, -9 - (x - 15) * .4), P(x - 1.6, 128.6, -167 - (x - 15) * .3); p.rods([a], [b], .7, STEEL, 10, rough=.5, metal=.45, fine=.4)
        q2 = [P(27, base, -14), P(42, base, -34), P(33, 134, -169), P(24, 134, -168)]
        hull_wall(p, q2, (.4 * s, .5, .8), PALE, along=(0, .4, -.9), busy=1.2)
        a, b = (q2[0] + [0, 1, 0]), (q2[3])                                      # the step between the two
        p.boxes(((a + b) / 2)[None], [[.9, 1.6, np.linalg.norm(b - a) / 2]], X, unit(np.cross(X, b - a)) * (1 if np.cross(X, b - a)[1] > 0 else -1), unit(b - a), PALE, .8, rough=.6, metal=.16, fine=.6)
        # The outer wall, leaning inwards to the neck, with a deep bay of machinery at its foot.
        hull_wall(p, [P(42, base, -34), P(57, base, -62), P(41.6, 134, -170), P(33, 134, -169)], (.7 * s, .4, .6), HULL, busy=1.3)
        W = lambda z, y: 57 + (y - base) * (41.6 - 57) / (134 - base)              # half width of the wall at a height
        lean = unit([s, (57 - 41.6) / (134 - base), 0])
        front = lambda y: -62 - (y - base) * (170 - 62) / (134 - base)
        inn = lambda y: -88 - (y - base) * 18 / 27                                # and so does that of the bay             # its front edge climbs back
        hull_wall(p, [P(W(0, base), base, -62), P(W(0, base), base, -88), P(W(0, base + 27), base + 27, inn(base + 27)), P(W(0, base + 27), base + 27, front(base + 27))], lean, HULL)
        hull_wall(p, [P(W(0, base), base, -150), P(W(0, base), base, -188), P(W(0, base + 27), base + 27, -188), P(W(0, base + 27), base + 27, -150)], lean, HULL)
        hull_wall(p, [P(W(0, base + 27), base + 27, front(base + 27)), P(W(0, base + 27), base + 27, -188), P(W(0, 134), 134, -188), P(W(0, 134), 134, front(134))], lean, HULL, busy=1.2)
        for h, wide in ((base + 1.6, 1.5), (base + 11, 3.5), (base + 20, .5)):         # platforms in the bay, each with cut corners and a kerb
            z0, z1 = inn(h) - 1.5, -148.5; mid, L = (z0 + z1) / 2, (z0 - z1) / 2
            x1 = W(0, h) + wide
            for z, l, x in ((mid, L * .62, x1), (mid, L, x1 - 4)): p.boxes([P(x - 7, h, z)], [[7, .8, l]], X, Y, Z, PALE if h < base + 5 else HULL, .7, rough=.6, metal=.2, fine=.5)
            p.boxes([P(x1 - .4, h + 1.2, mid)], [[.4, .5, L * .6]], X, Y, Z, STEEL, .7, rough=.5, metal=.4, fine=.3)
            for z, r in zip(np.linspace(z0 - 6, z1 + 6, 4) + rng.uniform(-2, 2, 4), rng.uniform(1.4, 2.6, 4)):
                p.turned(P(x1 - 6, h + .8, z), Y, [(0, r * 1.15), (.8, r * 1.15), (1.1, r), (4.4, r), (4.8, r * 1.08), (5.6, r * 1.08), (6.2, r * .5), (6.4, 0)], [STEEL, PALE, HULL, STEEL, PALE, GREY, STEEL], 20, rough=.5, metal=.35, fine=.4)
            k = 34
            clutter(p, rng, np.array([P(x1 - a, h + .8, b) for a, b in zip(rng.uniform(1.5, 11, k), rng.uniform(z1 + 2, z0 - 2, k))]), X, Y, Z, np.clip(np.exp(rng.normal(.1, .45, (k, 2))), .35, 3), rng.uniform(.6, 3.4, k), HULL * .92, longest=6)
            skin.add([tuple(P(a, h + b, z)) for a in (x1 - 14, x1) for b in (-.8, .8) for z in (z0, z1)], ["tower_base"])
        p.quads(np.array([[P(44, base, -88), P(44, base, -150), P(38, base + 27, -150), P(38, base + 27, -106)]]), DARK * 1.5, .5, outward=X[None] * s, rough=.7, metal=.4, fine=.6)
        for z in (-88, -150): p.quads(np.array([[P(44, base, z), P(57, base, z), P(51.4, base + 27, z), P(38, base + 27, z)]]) + (np.array([[[0, 0, 0], [0, 0, 0], [0, 0, -18], [0, 0, -18.]]]) if z == -88 else 0), GREY, .6, outward=(Z * (-1 if z == -88 else 1))[None], rough=.6, metal=.3, fine=.6)
        for z in (-110, -119, -131, -143): p.rods([P(47, base, z)], [P(44, base + 26, z)], rng.uniform(1.3, 2.4), kit.tones(rng, 1, PALE, .06), 14, rough=.5, metal=.35, fine=.5)
        windows(p, lambda a, b: np.stack([np.full_like(a, s * 44.2) - s * b * .2, base + 3 + b, -147 + a], 1), Z, X * s, Y, 2, 9, 38, 20)
        skin.add([tuple(z) for z in (P(15, base - 1, -8), P(42, base - 1, -34), P(44, base - 1, -88), P(15, base - 1, -88), P(14, 128, -166), P(33, 134, -182), P(38, base + 27, -106), P(14, 128, -188), P(41.6, 134, -170), P(41.6, 134, -188))], ["tower_base"])
        skin.add([tuple(P(x, y, z)) for x, y in ((15, base - 1), (44, base - 1), (38, base + 27), (15, base + 27)) for z in (-88, -188)], ["tower_base"])
        skin.add([tuple(z) for z in (P(42, base - 1, -34), P(57, base - 1, -62), P(57, base - 1, -88), P(44, base - 1, -88), P(51.4, base + 27, front(base + 27)), P(51.4, base + 27, inn(base + 27)), P(38, base + 27, -106))], ["tower_base"])
        skin.add([tuple(P(x, y, z)) for x, y, z in ((15, base + 27, -88), (51.4, base + 27, front(base + 27)), (51.4, base + 27, -188), (15, base + 27, -188), (15, 134, -170), (15, 134, -188), (41.6, 134, -170), (41.6, 134, -190))], ["tower_base", "buttress"])
        skin.add([tuple(P(x, y, z)) for x, y in ((44, base - 1), (57, base - 1), (51.4, base + 27), (38, base + 27)) for z in (-150, -188)], ["tower_base"])
        # The buttress behind: one great smooth plate that stands out a little, with long lines of ladders along its edges.
        q = [P(58.2, base, -186), P(58.2, base, -312), P(43, 134, -280), P(43, 134, -190)]
        f = hull_wall(p, q, lean, PALE, 26, 7, .7, lights=1.6, spread=.035)
        for a, b in ((q[0], q[3]), (q[1], q[2])):
            m = 46
            t = np.linspace(.01, .99, m)[:, None]
            c = a + (b - a) * t
            p.boxes(c + lean * .4, [[.7, .4, .28]], f.z, f.n, f.x, GREY, .7, rough=.6, metal=.3, fine=.3)
            p.boxes(((a + b) / 2 + lean * .25)[None], [[.35, .5, np.linalg.norm(b - a) / 2]], unit(np.cross(unit(b - a), lean)), lean, unit(b - a), STEEL, .7, rough=.6, metal=.3, fine=.4)
        hull_wall(p, [P(58.2, base, -312), P(26, base, -312), P(24, 134, -283), P(43, 134, -280)], (0, .3, -1), HULL, busy=1.6)
        c = np.array([P(x, y, -312 + (y - base) * 30 / 74) for x, y in zip(rng.uniform(28, 46, 60), rng.uniform(base + 2, 128, 60))])
        clutter(p, rng, c, X, unit([0, .38, -1]), unit([0, 1, .38]), np.clip(np.exp(rng.normal(0, .45, (60, 2))), .3, 2.6), rng.uniform(.6, 3, 60), GREY, longest=6)
        skin.add([tuple(P(x, y, z)) for x, y, z in ((58.4, base - 1, -186), (58.4, base - 1, -312), (22, base - 1, -312), (22, base - 1, -186), (43.4, 134, -190), (43.4, 134, -280), (22, 134, -283), (22, 134, -190))], ["buttress", "tower_base"])
        # Foot rail between tower and gun deck, with small structures in a row.
        k = 60
        z = rng.uniform(-310, -66, k)
        clutter(p, rng, np.array([P(rng.uniform(59.5, 63), float(top(np.float64(61), np.float64(b))), b) for b in z]), X, Y, Z, rng.uniform(.5, 1.8, (k, 2)), rng.uniform(.8, 3.2, k), GREY, longest=6)
        p.boxes([P(65.5, float(top(np.float64(65.5), np.float64(-190))) + 1.2, -190)], [[1.0, 1.2, 128]], unit([s, -.212, 0]), Y, Z, PALE, .8, rough=.6, metal=.18, fine=.7)
        neck(p, skin, s)
        pod(p, skin, s)


def neck(p, skin, s):
    P = lambda x, y, z: np.array([s * x, y, z], float)
    r0 = [(22.5, -190), (41.6, -190), (43, -280), (22.5, -283)]
    r1 = [(23, -192), (41, -192), (41, -274), (23, -274)]
    lo, hi = [P(x, 134, z) for x, z in r0], [P(x, 182, z) for x, z in r1]
    m = P(32, 158, -234)
    for i in range(4):
        j = (i + 1) % 4
        q = [lo[i], lo[j], hi[j], hi[i]]
        o = sum(q) / 4 - m; o[1] = 0
        f = hull_wall(p, q, o, HULL, 14, 4, 1.4, lights=.7)
        k = int(area(f.poly) * .03)
        uv = f.scatter(rng, k, 1.5)
        clutter(p, rng, f.at(uv, .2), f.x, f.n, f.z, np.clip(np.exp(rng.normal(-.25, .5, (len(uv), 2))), .2, 2.6), rng.uniform(.3, 1.5, len(uv)), HULL * .9, longest=6)
        for t in (.18, .5, .82):                                                  # pipes and ladders up the neck
            a, b = lo[i] * (1 - t) + lo[j] * t + f.n * .8, hi[i] * (1 - t) + hi[j] * t + f.n * .8
            p.rods([a], [b], rng.uniform(.35, .8), kit.tones(rng, 1, STEEL, .1), 8, rough=.5, metal=.45, fine=.3)
            c = a + (b - a) * np.linspace(.03, .97, 16)[:, None]
            p.boxes(c, [[1.1, .5, .22]], f.z if abs(f.x[1]) > .5 else f.x, f.n, Y, GREY, .6, rough=.6, metal=.3)
    # A forward keel with a deep slot, and braces under the pod.
    for x in (27, 32, 37): p.boxes([P(x, 160, -190.6)], [[1.0, 1.6, 22]], X, Z, Y, PALE, .7, rough=.6, metal=.2, fine=.6)
    for z in (-200, -222, -244, -266): p.boxes([P(42.6, 172, z)], [[1.6, 2.6, 9]], Z, unit([s, .2, 0]), Y, HULL, .7, rough=.6, metal=.2, fine=.5)
    p.turned(P(42.4, 163, -262), X * s, [(0, 5.2), (.8, 5.2), (1.2, 4.4), (1.2, 2.4), (.6, 2.2), (.6, 0)], [PALE, STEEL, HULL, DARK, STEEL], 24, rough=.5, metal=.3, fine=.4)
    skin.add([tuple(z) for z in lo + hi], ["neck"])


def pod(p, skin, s):
    """One of the two bridges on their necks: a visor of windows round the front, a roof in flat facets, a dome on a collar, and a block of instruments behind."""
    c = 32.0
    P = lambda x, y, z: np.array([s * (c + x), y, z], float)
    # Outlines seen from above, starboard half as (offset, f), nose first; rings of them from the chin to the roof.
    def ring(w, nose, tail, y, cut=9.):
        half = [(w * .52, nose), (w, nose - cut), (w * 1.02, tail + 12), (w * .80, tail)]
        return [P(x, y, z) for x, z in half] + [P(-x, y, z) for x, z in reversed(half)]
    rings = [ring(15.6, -143, -250, 180.6), ring(17.9, -139.8, -254, 182.4), ring(18.4, -139, -256, 189.0), ring(17.0, -141, -255, 189.4), ring(17.0, -141, -255, 191.6), ring(18.6, -138.6, -256, 192.0), ring(18.0, -140, -256, 194.8),
             ring(15.0, -152, -256, 199.5), ring(10.5, -166, -256, 204.5), ring(8.5, -178, -256, 207.0)]
    tones_ = [HULL * .85, PALE, PALE, DARK * .55, STEEL, PALE, HULL, PALE, HULL]
    for A, B, tone in zip(rings, rings[1:], tones_):
        m = (sum(A) + sum(B)) / 16
        for i in range(8):
            j = (i + 1) % 8
            q = np.array([A[i], A[j], B[j], B[i]])
            if np.linalg.norm(np.cross(q[2] - q[0], q[3] - q[1])) < .5: continue
            o = q.mean(0) - m; o = o + Y * ((q[2] + q[3] - q[0] - q[1])[1] * 0)
            tall = abs(q[2][1] - q[1][1])
            flatness = np.linalg.norm((q[2] + q[3] - q[0] - q[1])[[0, 2]]) / 2
            o = unit(o * [1, 0, 1]) * max(tall, .01) + Y * (flatness if B[0][1] > 189 else -flatness)
            if tall < 1 and flatness < 3: p.quads(q[None], tone, .8, outward=o[None], rough=.6, metal=.2, fine=.5); continue
            f = cladding(p, rng, q, o, tone, 13, 3.6, along=q[1] - q[0], lifts=(.04, .08, .13, .2), gap=.1, spread=.04, fine=.6)
            if tone is PALE or tone is HULL or B[0][1] > 195:
                a = area(f.poly) / 100
                fittings(p, rng, f, GREY, .28, bays=rng.poisson(a * .10), runs=rng.poisson(a * .35), plates=rng.poisson(a * .4), hatches=rng.poisson(a * .2), clusters=rng.poisson(a * .8), pale=PALE)
    # The band of windows.
    R = rings[3], rings[4]
    for i in range(8):
        j = (i + 1) % 8
        a, b = (R[0][i] + R[1][i]) / 2, (R[0][j] + R[1][j]) / 2
        long = np.linalg.norm(b - a); d = unit(b - a); o = unit(((a + b) / 2 - P(0, 190.5, -200)) * [1, 0, 1])
        o = unit(np.cross(d, Y)) * np.sign(np.cross(d, Y) @ o)
        if i == 3 or long < 4: continue
        near = 1.0 if (a[2] + b[2]) / 2 > -170 else .35
        k = int(long / 1.05)
        t = np.linspace(.03, .97, k); t = t[rng.random(k) < near * .75]
        if len(t) == 0: continue
        z = a + (b - a) * t[:, None] + o * .12
        tone = np.array([WHITE, AMBER, SIGNAL, rgb("#cfe6ff")])[rng.choice(4, len(t), p=[.74, .12, .05, .09])]
        q0, q1 = d * .28, Y * .46
        p.quads(np.stack([z - q0 - q1, z + q0 - q1, z + q0 + q1, z - q0 + q1], 1), tone, 1, outward=np.broadcast_to(o, z.shape), rough=.3, glow=rng.uniform(.5, 1, len(t)))
    # Roof gear: round covers and raised plates between nose and dome.
    for x, z in ((-5.4, -171), (-1.6, -174), (2.4, -171)): p.turned(P(x, 204.4, z), Y, [(0, 1.7), (.7, 1.7), (1.0, 1.4), (1.0, 0)], [STEEL, PALE, HULL], 20, rough=.5, metal=.3, fine=.3)
    for x, z, w, l, h in ((0, -186, 12, 11, 1.1), (3.4, -196, 8, 9, 2.0), (-3.5, -197, 6, 7, 1.6), (5.6, -168, 4, 5, 1.2)): p.box(P(x, 207 + h / 2, z), (w, h, l), PALE, .3, rough=.6, metal=.16, fine=.5)
    k = 90
    clutter(p, rng, np.array([P(a, 207.2, b) for a, b in zip(rng.uniform(-8, 8, k), rng.uniform(-208, -178, k))]), X, Y, Z, np.clip(np.exp(rng.normal(-.7, .4, (k, 2))), .15, 1.3), rng.uniform(.2, 1.3, k), GREY, longest=2.4)
    # The dome: collar, facets, and small sensors standing out of it on stalks.
    o = P(0, 197.5, -232); r, tall = 19.4, 19.5
    p.turned(o - Y * 6, Y, [(0, 20.4), (3.4, 20.8), (4.0, 20.2), (4.6, 20.2), (5.0, 21.0), (7.6, 21.0), (8.2, 20.2), (8.2, 18.5)], [HULL, STEEL, DARK, STEEL, PALE, PALE, STEEL], 64, rough=.55, metal=.2, fine=.7)
    on = lambda q, w, lift=0.: o + np.stack([(r + lift) * np.cos(q) * np.cos(w), 2.2 + (tall + lift) * np.sin(q), (r + lift) * np.cos(q) * np.sin(w)], -1)
    lat = np.radians([0, 17, 35, 53, 71, 90])
    for a, b, m in zip(lat, lat[1:], (16, 16, 12, 9, 6)):                         # flat triangles and quads, each a tone of its own
        w = np.arange(m + 1) * 2 * np.pi / m + a * 2
        q = np.stack([on(np.full(m, a), w[:-1]), on(np.full(m, a), w[1:]), on(np.full(m, b), w[1:]), on(np.full(m, b), w[:-1])], 1)
        n = q.mean(1) - o - Y * 2.2
        p.quads(q, kit.tones(rng, m, PALE, .05), 1, outward=n, rough=.5, metal=.16, fine=.9)
    for q, w, h in [(.25, .6, 5), (.3, 2.0, 5.5), (.2, 3.3, 5), (.28, 4.6, 5.5), (.62, 1.2, 4), (.6, 5.4, 4), (.9, 3.9, 3.5), (.15, 5.7, 5), (.7, 2.8, 3.6)]:
        a = on(np.array([q]), np.array([w]))[0]; n = unit(a - o - Y * 2)
        p.box(a, (1.5, 1.5, 1.5), GREY, .2, rough=.5, metal=.4)
        p.rods([a, a + n * h * .5], [a + n * h * .5, a + n * h * .5 + Y * h * .9], .16, STEEL, 6, rough=.4, metal=.6)
        p.rods([a + n * h * .5 + Y * h * .3], [a + n * h * .5 + Y * h * .7], .34, PALE, 8, rough=.4, metal=.4)
    p.turned(P(0, 186, -232), -Y, [(0, 18), (1.5, 18.6), (3.6, 18.2), (4.2, 16.8), (7.2, 16), (7.8, 14.4), (10.4, 13.4), (10.8, 0)], [HULL, PALE, STEEL, HULL, STEEL, GREY, GREY], 48, rough=.6, metal=.22, fine=.8)      # the bulge below
    w = np.arange(28) * np.pi / 14
    p.boxes(np.stack([s * c + 16.6 * np.cos(w), np.full(28, 180.4), -232 + 16.6 * np.sin(w)], 1), [[.7, .8, 1.5]], np.stack([-np.sin(w), w * 0, np.cos(w)], 1), np.stack([np.cos(w), w * 0, np.sin(w)], 1), Y, GREY, .6, rough=.6, metal=.3, fine=.3)
    # The block of instruments behind: a core in three steps under a thick layer of machinery.
    for x0, x1, y0, y1, z0, z1, tone in ((-13, 13, 184, 204, -296, -248, GREY), (-15.5, 15.5, 189, 197, -300, -258, HULL), (-9, 9, 203, 208, -290, -254, HULL)):
        p.box(P((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), tone, .8, rough=.6, metal=.25, fine=.6)
    for n, count, place in ((Y, 90, lambda a, b: P(-12 + 24 * a, 204 + 0 * a, -292 + 40 * b)), (-Z, 110, lambda a, b: P(-14 + 28 * a, 186 + 18 * b, -299 + 0 * a)), (X * s, 80, lambda a, b: P(15 + 0 * a, 187 + 15 * a, -297 + 40 * b)), (-X * s, 80, lambda a, b: P(-15 + 0 * a, 187 + 15 * a, -297 + 40 * b))):
        a, b = rng.random(count), rng.random(count)
        x = Z if abs(n[0]) > .5 else X
        clutter(p, rng, np.array([place(u, v) for u, v in zip(a, b)]), x, n, np.cross(x, n), np.clip(np.exp(rng.normal(-.05, .45, (count, 2))), .3, 2.8), rng.uniform(.8, 4.2, count), GREY, longest=4)
    for i in range(9): p.boxes([P(-7 + i * 1.75, 209.4, -262)], [[.35, 1.6, 7]], X, Y, Z, PALE, .7, rough=.6, metal=.25)            # cooling ribs
    for x, z, h in ((-10, -266, 16), (10, -272, 13), (0, -296, 12), (-13, -290, 10), (13, -252, 14)):
        p.rods([P(x, 204, z)], [P(x, 204 + h, z)], .17, STEEL, 6, rough=.4, metal=.6)
        p.rods([P(x, 204 + h * .45, z)], [P(x, 204 + h * .62, z)], .42, PALE, 8, rough=.4, metal=.4)
    for x in (-1, 1): p.box(P(x * 16.5, 193, -276), (6, 3.4, 26), PALE, .6, rough=.6, metal=.2, fine=.5)
    # Solid bodies.
    skin.hull([[tuple(z) for z in g] for g in (rings[0], rings[2], rings[6], rings[8], rings[9])], ["pod", "dome"])
    skin.hull([[(s * c + q * np.cos(w), y, -232 + q * np.sin(w)) for w in np.arange(12) * np.pi / 6] for y, q in ((175.4, 13.4), (184, 18.4), (192, 21), (199.5, 21), (206.4, 18), (213, 11), (219, 2))], ["dome"])
    skin.add([tuple(P(x, y, z)) for x in (-16, 16) for y in (186, 200) for z in (-302, -254)], ["sensor_block"])
    skin.add([tuple(P(x, y, z)) for x in (-12, 12) for y in (200, 208.5) for z in (-294, -254)], ["sensor_block"])


# ---- behind the tower: radiators, spine, fin, engines

def spine(p, skin):
    # The radiator block, seen from the side as a step that falls away aft.
    side = [(-283, 62), (-283, 153), (-308, 153), (-333, 114), (-333, 100), (-347, 100), (-359, 85), (-362, 62)]
    w = 27.
    for s in (1, -1):
        for q in ([(-283, 60), (-283, 150), (-310, 150), (-333, 114), (-333, 60)], [(-333, 60), (-333, 100), (-347, 100), (-359, 85), (-359, 60)]):
            hull_wall(p, [(s * (w - (y - 60) * .05), y, f) for f, y in q], (s, .05, 0), HULL, busy=1.0, along=(0, 0, 1))
        skin.add([(s * x, y, f) for x in (0, w) for f, y in side[:4] + [(-333, 60)]], ["radiator"])
        skin.add([(s * x, y, f) for x in (0, w) for f, y in ((-333, 100), (-347, 100), (-359, 85), (-359, 60), (-333, 60))], ["radiator", "spine"])
        # Flanks beside it, stepping down to the deck.
        q = [(s * 27, 61, -290), (s * 42, 61, -300), (s * 38, 92, -312), (s * 27, 104, -312)]
        p.box((s * 33, 74, -312), (12, 30, 16), HULL, 1.5, rough=.6, metal=.2, fine=.7)
        clutter(p, rng, np.stack([s * rng.uniform(28, 39, 40), rng.uniform(62, 88, 40), np.full(40, -320.2)], 1), X, -Z, Y, rng.uniform(.4, 1.8, (40, 2)), rng.uniform(.5, 2.6, 40), GREY, longest=4)
        skin.add([(s * x, y, f) for x in (26, 39) for y in (59, 89) for f in (-304, -320)], ["buttress"])
    top_ = cladding(p, rng, [(-w + 5, 153, -283), (w - 5, 153, -283), (w - 5, 153, -308), (-w + 5, 153, -308)], Y, PALE, 14, 5)
    fittings(p, rng, top_, GREY, .5, runs=3, plates=3, hatches=3, clusters=6, pale=PALE)
    p.quads(np.array([[(-w + 5, 153, -283), (w - 5, 153, -283), (w, 60, -283), (-w, 60, -283)]]), HULL, .7, outward=Z[None], rough=.6, metal=.2, fine=.8)
    for a, b, big in (((-308, 153), (-333, 114), True), ((-347, 100), (-359, 85), False)):   # sloping faces with louvres and two slots
        A, B = np.array([0, a[1], a[0]], float), np.array([0, b[1], b[0]], float); d = unit(B - A); n = unit(np.cross(d, X)); n = n if n[2] < 0 else -n
        long = np.linalg.norm(B - A)
        cladding(p, rng, [A + X * -(w - 4), A + X * (w - 4), B + X * (w - 1), B - X * (w - 1)], n, HULL, 16, 5, along=d)
        t0, t1, half = (.10, .66, 9.5) if big else (.15, .85, 10)
        c = A + d * long * (t0 + t1) / 2
        p.boxes((c + n * .5)[None], [[half + 1.6, .6, long * (t1 - t0) / 2 + 1.6]], X, n, d, PALE, .8, rough=.55, metal=.16, fine=.6)
        p.boxes((c + n * 1.15)[None], [[half, .1, long * (t1 - t0) / 2]], X, n, d, DARK * .7, .4, rough=.6, metal=.4)
        for t in np.linspace(t0 + .03, t1 - .03, 8 if big else 4): p.boxes((A + d * long * t + n * 1.4)[None], [[half - .3, .5, .75]], X, unit(n + d * .5), unit(np.cross(X, unit(n + d * .5))), GREY, .6, rough=.5, metal=.4, fine=.5)
        for s in (1, -1):
            p.boxes((A + d * long * .5 + X * s * (half + 6.5) + n * .7)[None], [[3.4, .8, long * .42]], X, n, d, PALE, .8, rough=.6, metal=.16, fine=.8)
            if big:
                p.boxes((A + d * long * .83 + X * s * 3.6 + n * .5)[None], [[1.7, .5, long * .085]], X, n, d, PALE, .7, rough=.6, metal=.2, fine=.4)
                p.boxes((A + d * long * .83 + X * s * 3.6 + n * 1.0)[None], [[1.0, .1, long * .06]], X, n, d, DARK * .6, .4, rough=.6, metal=.4)
    p.quads(np.array([[(-w, 114, -333), (w, 114, -333), (w, 100, -333), (-w, 100, -333)]]), GREY, .7, outward=-Z[None], rough=.6, metal=.2, fine=.8)
    cladding(p, rng, [(-w + 2, 100, -333), (w - 2, 100, -333), (w - 2, 100, -347), (-w + 2, 100, -347)], Y, HULL, 12, 4)
    for x in (-10, 0, 10): p.box((x, 101, -340), (6, 2, 8), PALE, .3, rough=.6, metal=.2, fine=.5)
    # The spine: a long roof with two grilles, straight white sides, a cut-off stern with two blades.
    roof = [(-359, 85), (-421, 68), (-504, 60)]
    half = lambda f: 27.5 - (-333 - f) * 5.5 / 204
    under = 8.
    for (f0, y0), (f1, y1) in zip(roof, roof[1:]):
        c = cladding(p, rng, [(-half(f0), y0, f0), (half(f0), y0, f0), (half(f1), y1, f1), (-half(f1), y1, f1)], Y, PALE, 22, 6, spread=.06)
        m = area(c.poly) / 500
        clear = [((np.array([s * 7.5, 64, -462.]) - c.o) @ np.stack([c.x, c.z], 1), 17) for s in (1, -1)] if f1 < -430 else []
        fittings(p, rng, c, GREY, .5, bays=rng.poisson(m * .4), runs=rng.poisson(m), plates=rng.poisson(m * 1.6), hatches=rng.poisson(m * .8), clusters=rng.poisson(m * 3), pale=PALE, taken=clear)
        for s in (1, -1):
            hull_wall(p, [(s * half(f0), y0, f0), (s * half(f1), y1, f1), (s * half(f1), under, f1), (s * half(f0), under, f0)], (s, 0, 0), PALE, 24, 7, .8, along=(0, 0, 1), lights=.4)
            p.quads(np.array([[(0, under, f0), (s * half(f0), under, f0), (s * half(f1), under, f1), (0, under, f1)]]), HULL * .8, .6, outward=-Y[None], rough=.6, metal=.2, fine=.9)
            skin.add([(s * x, y, f) for x_, yy, f in ((half(f0), y0, f0), (half(f1), y1, f1)) for x in (0, x_) for y in (yy, under)], ["spine"])
    hull_wall(p, [(27.5, 60, -326), (27.5, 60, -359), (27, under, -359), (27, under, -326)], X, HULL); hull_wall(p, [(-27.5, 60, -326), (-27.5, 60, -359), (-27, under, -359), (-27, under, -326)], -X, HULL)
    skin.add([(x, y, f) for x in (-27, 27) for y in (under, 61) for f in (-322, -359)], ["spine"])
    for s in (1, -1):
        y = lambda f: 68 - (-421 - f) * 8 / 83
        p.box((s * 7.6, y(-462) + .6, -462), (6.6, 1.6, 27), GREY, .3, rough=.6, metal=.3, fine=.5)
        for f in np.linspace(-474, -450, 15): p.box((s * 7.6, y(f) + 1.55, f), (5.4, .5, .8), DARK, 0, rough=.6, metal=.5)
        for a in (-1, 1): p.box((s * 7.6 + a * 2.9, y(-462) + 1.7, -462), (.5, .6, 26), STEEL, .1, rough=.5, metal=.5)
        p.box((s * 14, y(-394) + 5.5, -388), (7, 3, 30), PALE, .6, rough=.6, metal=.2, fine=.6)
        p.boxes([[s * half(-430), 47, -430]], [[70, .9, 2.4]], Z, [s, 0, 0], Y, PALE, .8, rough=.6, metal=.18, fine=.7)
        clutter(p, rng, np.stack([np.full(40, s * (half(-430) + .4)), rng.uniform(14, 44, 40), rng.uniform(-500, -365, 40)], 1), Z, [s, 0, 0], Y, np.clip(np.exp(rng.normal(-.1, .5, (40, 2))) * [1.6, .8], .3, 5), rng.uniform(.3, 1.5, 40), GREY, longest=8)
    a, b = (-504, 60), (-537, 12)                                                 # the stern face
    wa, wb = half(-504), half(-537)
    A, B = np.array([0, a[1], a[0]], float), np.array([0, b[1], b[0]], float); d = unit(B - A); n = unit(np.cross(d, X)); n = n if n[2] < 0 else -n
    long = np.linalg.norm(B - A)
    cladding(p, rng, [A - X * wa, A + X * wa, B + X * wb, B - X * wb], n, HULL * .92, 16, 5, along=d)
    for s in (1, -1):
        q = [(s * wa, 60, -504), (s * wb, 12, -537), (s * wb, under, -537), (s * wa, under, -504)]
        hull_wall(p, q, (s, 0, 0), PALE, along=(0, 0, 1), lights=0)
        p.boxes((A + d * long * .5 + X * s * (wa - 2.4) + n * .9)[None], [[2.0, 1.0, long * .5]], X, n, d, PALE, .85, rough=.6, metal=.16, fine=.7)
        t = np.array([A + X * s * 5 + n * .3, A + X * s * 10.5 + n * .3, A + d * long * .30 + X * s * 7 + n * .3, A + n * 5 + X * s * 7])   # blades
        p.quads(np.array([[t[0], t[2], t[3], t[3]], [t[1], t[2], t[3], t[3]], [t[0], t[1], t[3], t[3]]]), PALE, .9, outward=np.array([[-s, 0, -.2], [s, 0, -.2], Y]), rough=.55, metal=.2, fine=.5)
    k = 80
    t = rng.uniform(.2, .95, k)
    clutter(p, rng, np.array([A + d * long * u + X * v for u, v in zip(t, rng.normal(0, 5, k))]), X, n, d, np.clip(np.exp(rng.normal(-.1, .45, (k, 2))), .3, 2.6), rng.uniform(.4, 3, k), GREY, longest=5)
    p.box((0, 10, -537.6), (2 * wb, 4.4, 2), PALE, .5, rough=.6, metal=.2, fine=.6)
    p.quads(np.array([[(-wa, under, -504), (wa, under, -504), (wb, under, -537), (-wb, under, -537)]]), HULL * .8, .6, outward=-Y[None], rough=.6, metal=.2, fine=.9)
    skin.add([(s * x, y, f) for s in (1, -1) for x, y, f in ((wa, 60, -504), (wa, under, -504), (wb, 12, -537), (wb, under, -537))], ["spine"])
    # The fin below it.
    out = [(-372, 9), (-480, 9), (-478, -40), (-413, -57), (-372, -57)]
    for s in (1, -1):
        hull_wall(p, [(s * 9.5, y, f) for f, y in out], (s, 0, 0), HULL * .9, along=(0, 0, 1), busy=1.6)
        k = 60
        f = rng.uniform(-470, -380, k)
        clutter(p, rng, np.stack([np.full(k, s * 9.6), rng.uniform(-38, 5, k), f], 1), Z, [s, 0, 0], Y, np.clip(np.exp(rng.normal(0, .45, (k, 2))), .3, 2.8), rng.uniform(.4, 2.4, k), GREY, longest=6)
    for (f0, y0), (f1, y1) in zip(out[1:], out[2:]): p.quads(np.array([[(-9.5, y0, f0), (9.5, y0, f0), (9.5, y1, f1), (-9.5, y1, f1)]]), HULL, .8, outward=np.array([[0, -.6, -1.]]), rough=.6, metal=.2, fine=.7)
    k = 40
    clutter(p, rng, np.stack([rng.uniform(-8, 8, k), rng.uniform(-36, 4, k), np.full(k, -479.6)], 1), X, -Z, Y, rng.uniform(.4, 1.8, (k, 2)), rng.uniform(.5, 3, k), GREY, longest=5)
    skin.add([(x, y, f) for x in (-9.5, 9.5) for f, y in out], ["fin", "keel_aft"])
    p.box((0, -57, -418), (22, 14, 14), HULL, 1.2, rough=.6, metal=.25, fine=.7)                       # the foot of the keel, with six rollers
    p.rods([[x, -65, -420] for x in np.linspace(-9, 9, 6)], [[x, -65, -412] for x in np.linspace(-9, 9, 6)], 1.4, STEEL, 12, rough=.5, metal=.5, fine=.3)
    for s in (1, -1):
        p.box((s * 25, -61, -412), (16, 12, 12), GREY, 1.5, rough=.6, metal=.3, fine=.6)
        p.rods([[s * x, -67, -417] for x in np.linspace(19, 31, 5)], [[s * x, -67, -408] for x in np.linspace(19, 31, 5)], 1.2, STEEL, 12, rough=.5, metal=.5, fine=.3)
    skin.add([(x, y, f) for x in (-33, 33) for y in (-67, -52) for f in (-405, -424)], ["keel_aft"])


ENGINES = [  # right, up, radius, front of the nacelle, front of the nozzle, end, zone
    (60, -17, 28, -322, -466, -528, "engine_inner"), (120.6, -6.5, 27.5, -318, -362, -422, "engine_outer"), (47, 39, 14.5, -322, -394, -446, "engine_medium"), (100, 28, 9.7, -318, -331, -352, "engine_small"), (18, -15, 8.4, -330, -408, -431, "engine_inner")]


def engines(p, skin):
    for s in (1, -1):
        for x, y, r, f0, f1, f2, zone in ENGINES:
            c = np.array([s * x, y, f1], float); long = f1 - f2
            # The nozzle: a collar, a band of dark radiators between bolts, a ring, then petals that bend inwards; inside, a deep lit cone with ribs.
            prof = np.array([(-.10, .80), (-.02, .94), (0, 1.0), (.10, 1.0), (.12, .955), (.32, .945), (.34, .985), (.40, .985), (.42, .95), (.62, .93), (.82, .85), (.98, .74), (1.0, .72), (1.0, .66), (.86, .63), (.62, .60), (.40, .50), (.24, .44), (.22, .0)]) * [long, r]
            tones_ = [STEEL, PALE, PALE, STEEL, DARK, STEEL, HULL, STEEL, HULL, HULL, HULL, STEEL, STEEL, DARK, DARK, rgb("#1b3044"), rgb("#3a78b8"), rgb("#cfe8ff")]
            glow = [0] * 13 + [.02, .05, .16, .55, 1.0]
            m = 72 if r > 20 else 44 if r > 12 else 30
            p.turned(c, -Z, prof, tones_, m, rough=.45, metal=.5, fine=.8, glow=glow)
            k = 24 if r > 20 else 16
            a = np.arange(k) * 2 * np.pi / k
            d, e = np.stack([np.cos(a), np.sin(a), a * 0], 1), np.stack([-np.sin(a), np.cos(a), a * 0], 1)
            at = lambda t, q: c + d * (r * q) - Z * (long * t)
            p.boxes(at(.22, .965), [[r * .05, r * .035, long * .10]], e, d, Z, PALE, .7, rough=.5, metal=.35, fine=.4)         # clamps across the dark band
            for q in np.linspace(.14, .30, 7): p.turned(c - Z * long * q, -Z, [(0, r * .955), (long * .008, r * .97), (long * .016, r * .955)], STEEL * .8, m, rough=.5, metal=.5, fine=.3)
            # Petals, each a long bent plate with a low rib; between them pistons.
            shade = kit.tones(rng, k, PALE, .03)
            for t0, q0, t1, q1 in ((.42, .965, .64, .945), (.64, .945, .84, .862), (.84, .862, .985, .752)):
                A, B = at(t0, q0), at(t1, q1); h = np.linalg.norm(B - A, axis=1)[0] / 2
                D = (B - A) / (2 * h); N = np.cross(e, D); N *= np.sign(np.sum(N * d, 1, keepdims=True))
                w0 = np.pi / k * r * (q0 + q1) / 2 * .90
                p.boxes((A + B) / 2, [[w0, r * .020, h * 1.03]], e, N, D, shade, .8, rough=.5, metal=.28, fine=.6)
                p.boxes((A + B) / 2 + N * r * .024, [[w0 * .34, r * .012, h * 1.0]], e, N, D, shade * .97, .7, rough=.5, metal=.3, fine=.5)
            half = np.pi / k
            d2, e2 = np.stack([np.cos(a + half), np.sin(a + half), a * 0], 1), np.stack([-np.sin(a + half), np.cos(a + half), a * 0], 1)
            A, B = c + d2 * r * 1.0 - Z * long * .44, c + d2 * r * .93 - Z * long * .74
            p.rods(A, (A + B) / 2, r * .032, STEEL, 8, rough=.45, metal=.5, fine=.3); p.rods((A + B) / 2, B, r * .018, PALE, 8, rough=.35, metal=.6, fine=.2)
            p.boxes(A + d2 * r * .01, [[r * .045, r * .035, r * .05]], e2, d2, Z, GREY, .6, rough=.5, metal=.4, fine=.3)
            # Teeth on the rim, and ribs down the lit cone.
            p.boxes(c + d * r * .72 - Z * (long * .985), [[r * .05, r * .05, long * .02]], e, d, Z, HULL, .7, rough=.5, metal=.3, fine=.3)
            kk = k * 2; a2 = np.arange(kk) * 2 * np.pi / kk
            d3, e3 = np.stack([np.cos(a2), np.sin(a2), a2 * 0], 1), np.stack([-np.sin(a2), np.cos(a2), a2 * 0], 1)
            p.boxes(c + d3 * r * .60 - Z * long * .70, [[r * .012, r * .035, long * .16]], e3, -d3, Z, rgb("#2b4a66"), .6, rough=.45, metal=.5, glow=.10)
            # The bare engine ahead of it: a dark core wrapped in pipes, tanks, boxes and rings.
            n_long = f0 - f1; core = r * .66
            p.turned(np.array([s * x, y, f0]), -Z, [(0, core * .9), (n_long * .25, core), (n_long * .92, core), (n_long, r * .82)], [DARK * 1.4, DARK * 1.5, GREY], m // 2, rough=.6, metal=.45, fine=.7)
            count = int(n_long * r * .34) + 20
            w, t = rng.uniform(0, 2 * np.pi, count), rng.uniform(.02, .97, count)
            D = np.stack([np.cos(w), np.sin(w), w * 0], 1); E = np.stack([-np.sin(w), np.cos(w), w * 0], 1)
            clutter(p, rng, np.array([s * x, y, f0]) + D * core - Z * (t * n_long)[:, None], E, D, Z, np.clip(np.exp(rng.normal(np.log(r * .036), .45, (count, 2))) * [1, 1.9], .2, r * .12), rng.uniform(.05, .22, count) * r, HULL * .9, longest=r * .6)
            k = 34 if r > 12 else 12
            w, t0 = np.sort(rng.uniform(0, 2 * np.pi, k)), rng.uniform(0, .45, k); t1 = np.minimum(.98, t0 + rng.uniform(.3, .6, k)); q = rng.uniform(.74, .90, k)
            D = np.stack([np.cos(w), np.sin(w), w * 0], 1); o = np.array([s * x, y, f0])
            for i in range(k):                                                     # long pipes that jump sideways once
                w2 = w[i] + rng.choice([-1, 1]) * rng.uniform(.10, .25); D2 = np.array([np.cos(w2), np.sin(w2), 0]); tm = (t0[i] + t1[i]) / 2; rr = rng.uniform(.018, .042) * r
                pts = [o + D[i] * r * q[i] - Z * t0[i] * n_long, o + D[i] * r * q[i] - Z * tm * n_long, o + D2 * r * q[i] - Z * min(.97, tm + .06) * n_long, o + D2 * r * q[i] - Z * t1[i] * n_long]
                p.rods(pts[:-1], pts[1:], rr, kit.tones(rng, 1, PALE if i % 3 else STEEL, .08), 8, rough=.45, metal=.45, fine=.3)
            for t in ((.18, .42, .66, .86) if n_long > 60 else (.4, .75)):          # rings that hold it together
                p.turned(o - Z * t * n_long, -Z, [(0, core), (0, r * .86), (r * .10, r * .88), (r * .20, r * .86), (r * .20, core)], [GREY, HULL, HULL, GREY], m // 2, rough=.5, metal=.35, fine=.5)
            if n_long > 40:
                for w in rng.uniform(0, 2 * np.pi, 9):
                    D = np.array([np.cos(w), np.sin(w), 0]); t = rng.uniform(.1, .7); L = rng.uniform(.10, .2) * n_long
                    p.rods([o + D * r * .82 - Z * t * n_long], [o + D * r * .82 - Z * (t * n_long + L)], r * .13, kit.tones(rng, 1, PALE, .05), 14, rough=.5, metal=.35, fine=.5)
            ring = lambda q, f: [(s * x + q * np.cos(t), y + q * np.sin(t), f) for t in np.arange(12) * np.pi / 6]
            skin.hull([ring(r * .84, f0), ring(r * .84, f1 + long * .08), ring(r, f1), ring(r * .98, f1 - long * .62), ring(r * .76, f2)], [zone] if zone != "engine_small" else ["engine_small"])
        # Mounts: thick arms from the deck and the fin to the engines.
        for a, b, t in (((60, 14, -350), (60, 52, -340), 5), ((60, 12, -400), (34, 24, -400), 4), ((34, -18, -440), (9, -12, -440), 5), ((120, 18, -340), (118, 38, -330), 4), ((92, -12, -345), (86, -12, -345), 4), ((47, 50, -345), (47, 58, -338), 4), ((28, 38, -380), (36, 39, -380), 3)):
            A, B = np.array([s * a[0], a[1], a[2]], float), np.array([s * b[0], b[1], b[2]], float); d = unit(B - A)
            u = unit(np.cross(d, Z)) if abs(d[2]) < .9 else X
            p.boxes(((A + B) / 2)[None], [[t, np.linalg.norm(B - A) / 2 + 2, t * 1.6]], u, d, np.cross(u, d), HULL * .9, .6, rough=.6, metal=.25, fine=.7)


# ---- turrets

def seat(p, skin, s, x, f):
    """Where a heavy turret stands: a round well with a raised wall behind it, and outboard a pit of machinery between two dark rails, over which the guns lie."""
    o = np.array([s * x, float(top(np.float64(x), np.float64(f))), f])
    n = unit([s * .25, 1, .03]); a = unit(X * s - n * (X[0] * s * n[0])); a = unit(np.array([s, 0, 0]) - n * (np.array([s, 0, 0]) @ n)); b = np.cross(a, n) * -1
    b = b if b[2] > 0 else -b
    at = lambda u, v, h=0.: o + a * np.reshape(u, (-1, 1)) + b * np.reshape(v, (-1, 1)) + n * np.reshape(h, (-1, 1))
    p.turned(o, n, [(0, 16.2), (1.0, 16.2), (1.3, 15.4), (1.3, 13.6), (.5, 13.2), (.5, 12.2), (-.2, 12.0), (-.2, 0)], [GREY, PALE, HULL, GREY, DARK * 1.4, GREY, DARK * 1.3], 48, rough=.6, metal=.2, fine=.8)
    w = np.linspace(np.pi * .62, np.pi * 1.38, 11)                                   # the wall behind: a crescent, inboard
    for h0, h1, r0, r1, tone in ((0, 3.6, 15.4, 18.6, PALE), (3.6, 4.4, 15.9, 17.9, HULL)):
        A, B, C, D = (at(np.cos(w) * r, np.sin(w) * r, h) for r, h in ((r0, h0), (r0, h1), (r1, h1), (r1 + 1.4, h0)))
        for q0, q1, out in ((A, B, -1), (B, C, 0), (C, D, 1)):
            m = (q0[:-1] + q1[1:]) / 2 - o; m -= np.outer(m @ n, n)
            p.quads(np.stack([q0[:-1], q0[1:], q1[1:], q1[:-1]], 1), kit.tones(rng, 10, tone, .03), .85, outward=m * out + n * (1 if out == 0 else .2), rough=.6, metal=.16, fine=.7)
    clutter(p, rng, at(np.cos(w) * 17, np.sin(w) * 17, 3.8), a, n, b, rng.uniform(.4, 1.3, (11, 2)), rng.uniform(.4, 1.8, 11), GREY, longest=3)
    pit = [(17, -7.5), (17, 7.5), (39, 4.2), (39, -4.2)]
    c = np.concatenate([at(u, v, .15) for u, v in pit])
    p.quads(c[None], DARK, .6, outward=n[None], rough=.7, metal=.35, fine=.5)
    for i, (u, v) in enumerate(((-7.9, -4.4), (7.9, 4.4))):                            # rails
        A, B = at(16.5, u, .9)[0], at(40, v, .9)[0]; d = unit(B - A)
        p.boxes(((A + B) / 2)[None], [[.75, .9, np.linalg.norm(B - A) / 2]], np.cross(d, n), n, d, GREY * .7, .7, rough=.55, metal=.35, fine=.5)
        p.boxes((A + (B - A) * np.linspace(.05, .95, 9)[:, None] + n * 1.0), [[1.0, .25, .5]], np.cross(d, n), n, d, STEEL, .6, rough=.5, metal=.45)
    k = 46
    u = rng.uniform(17.5, 38, k); v = rng.uniform(-1, 1, k) * (6.6 - (u - 17) * .13)
    clutter(p, rng, at(u, v, .2), a, n, b, np.clip(np.exp(rng.normal(-.2, .45, (k, 2))) * [1.4, .7], .25, 2.6), rng.uniform(.4, 2.1, k), GREY, longest=5)
    for v in (-3.4, 0, 3.4): p.rods(at(18, v * 1.2, 1.4), at(37, v * .7, 1.0), .5, PALE * .95, 10, rough=.5, metal=.4, fine=.3)
    p.boxes(at(28, 0, 1.6), [[2.6, 1.0, 4.0]], a, n, b, HULL, .7, rough=.6, metal=.2, fine=.5)
    for sv in (-1, 1):                                                             # low blocks beside the pit
        p.boxes(at(24, sv * 13, .9), [[5.6, .9, 3.0]], unit(a + b * sv * -.12), n, unit(b + a * sv * .12), PALE * .97, .8, rough=.6, metal=.16, fine=.6)
        clutter(p, rng, at(rng.uniform(20, 28, 7), sv * 13 + rng.uniform(-2, 2, 7), 1.8), a, n, b, rng.uniform(.3, 1.0, (7, 2)), rng.uniform(.3, 1.2, 7), GREY, longest=2.4)
    skin.hull([[tuple(at(np.cos(q) * r, np.sin(q) * r, h)[0]) for q in np.arange(10) * np.pi / 5] for h, r in ((-2, 16.4), (.9, 16.2))])
    for i in range(0, 10, 2): skin.add(np.concatenate([at(np.cos(w[i:i + 3]) * r, np.sin(w[i:i + 3]) * r, h) for r, h in ((15.4, -1), (15.4, 4.2), (18.4, 4.2), (20, -1))]))
    return o + n * .1, n


def build():
    ship, skin = Part(), Skin()
    deck(ship, skin); belly(ship, skin); edges(ship, skin); hangar(ship, skin); tower(ship, skin); spine(ship, skin); engines(ship, skin)
    parts = {"hull": ship, "heavy": turrets.venator(), "medium": turrets.corvette(8.0, 2, 41, HULL, STEEL, PALE), "defence": turrets.corvette(4.2, 2, 42, HULL, STEEL, PALE)}
    guns = []
    normal = lambda s, x, f, up: unit(np.cross(*[(np.array([s * (x + a), float((top if up > 0 else bottom)(np.float64(x + a), np.float64(f + b))), f + b]) - np.array([s * x, float((top if up > 0 else bottom)(np.float64(x), np.float64(f))), f])) for a, b in ((.5, 0), (0, .5))]))

    def put(kind, s, x, f, up, heading, lift=.3):
        n = normal(s, x, f, up); n = n if n[1] * up > 0 else -n
        guns.append((kind, np.array([s * x, float((top if up > 0 else bottom)(np.float64(x), np.float64(f))), f]) + n * lift, n, s * heading))
    for s in (1, -1):
        for x, f in SEATS:
            at, n = seat(ship, skin, s, x, f)
            guns.append(("heavy", at, n, s * 90))
        for x, f in ((66, 28), (69, -52), (70.5, -134), (70, -296)): put("medium", s, x, f, 1, 80, .3 if f < 0 else .3)
        for x, f in ((44, 540), (70, 480), (92, 390), (116, 296), (136, 214), (160, 120), (150, 20), (128, -112), (190, -212), (232, -262), (262, -300), (150, -300)): put("defence", s, x, f, 1, 60, .9)
        for x, f in ((44, 540), (66, 470), (92, 380), (118, 280), (140, 190), (160, 100), (128, 0), (90, -90), (150, -200), (210, -280), (60, -330), (58, 60), (58, -70)): put("defence", s, x, f, -1, 60, .9)
        guns.append(("defence", np.array([s * 47, 185, -268.]) * [1, 1, 1], np.array([s * .95, .3, 0]) / np.hypot(.95, .3), s * 90)) if False else None
        guns.append(("defence", np.array([s * 17.5, 67.6, -431.]), unit((s * .02, 1, -.2)), s * 150))
    finish("venator", {**parts, **doors()}, skin, guns)
