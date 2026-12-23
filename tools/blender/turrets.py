"""Gun turrets: a house that turns on its ring, and barrels that tilt about a pivot in it. Both look forward and stand on their -y side.

Every kind is a design of its own. Star Wars ones follow the film model and its drawings: low armour with a spine between two great
cradles. Those of the Imperium follow the painted miniatures: a tiered drum, armour bands over the top, pinnacles and chapel windows.
"""
from kit import *


class Gun:
    """The two parts of a turret. pivot: where the barrels tilt, in the frame of the house. muzzles: where shots leave when level."""
    def __init__(self, seed):
        self.house, self.guns = Part(), Part()
        self.house.skin, self.guns.skin = Skin(), Skin()
        self.pivot, self.muzzles, self.rng = np.zeros(3), [], np.random.default_rng(seed)


def rim(r, y, n=12, f=0.0, x=0.0):
    a = np.arange(n) * 2 * np.pi / n
    return [(x + r * np.cos(q), y, f + r * np.sin(q)) for q in a]


def drum(g, profile, tones_, segments=40, f=0.0, solid=True, **k):
    """A round body standing on the deck. profile: (height, radius) from the foot up."""
    k = {**dict(rough=.55, metal=.35, fine=.6), **k}
    g.house.turned(np.array([0, 0, f], float), (0, 1, 0), profile, tones_, segments, **k)
    if solid:
        y = [q[0] for q in profile]
        g.house.skin.hull([rim(max(r for h, r in profile if h <= min(y) + (max(y) - min(y)) * .5), min(y), f=f), rim(max(.1, max(r for h, r in profile if h >= max(y) - 1e-6)), max(y), f=f)])


def block(p, rng, skin, side, x0, x1, tone, big, small, lean=0.0, scale=1.0, trim=None, bolts=0.0):
    """Armour with a side view of any convex outline, `side`: (f, y) corners. It reaches from x0 to x1 and gets narrower upwards by `lean`."""
    side = np.asarray(side, float)
    base = side[:, 1].min()
    edge = lambda x, s: np.stack([x - s * lean * (side[:, 1] - base), side[:, 1], side[:, 0]], 1)
    A, B = edge(x0, -1), edge(x1, 1)
    lifts = np.array([.10, .18, .28, .42]) * scale
    look = dict(lifts=lifts, gap=.16 * scale, rough=.55, metal=.25, fine=.5)
    middle = (A.mean(0) + B.mean(0)) / 2
    faces = [cladding(p, rng, A, (-1, 0, 0), tone, big, small, **look), cladding(p, rng, B, (1, 0, 0), tone, big, small, **look)]
    for i in range(len(side)):
        j = (i + 1) % len(side)
        q = np.array([A[i], B[i], B[j], A[j]])
        if np.linalg.norm(q[0] - q[3]) < .02 * scale: continue
        out = q.mean(0) - middle
        n = np.cross(q[1] - q[0], q[2] - q[0])
        if unit(n) @ np.array([0, 1.0, 0]) < -.95 or unit(-n) @ np.array([0, 1.0, 0]) < -.95:
            if out[1] < 0: continue                                  # its underside is never seen
        faces.append(cladding(p, rng, q, out, tone if trim is None or out[1] < 0 else trim, big, small, along=(1, 0, 0), **look))
    if bolts:
        for f in faces[:2]:
            c = np.concatenate([a + (b - a) * np.linspace(.08, .92, 6)[:, None] for a, b in zip(shrink(f.poly, bolts * 3), np.roll(shrink(f.poly, bolts * 3), -1, 0))])
            c = f.at(c, lifts[1])
            p.rods(c, c + f.n * bolts * .8, np.full(len(c), bolts), tone * .75, 6, rough=.45, metal=.6, fine=.2)
    if skin is not None: skin.add(np.concatenate([A, B]))
    return faces


def gear(g, faces, count, size, tone, tall=1.0):
    """Small machinery on top of a house."""
    for f in faces:
        uv = f.scatter(g.rng, count, size * 2.2)
        if len(uv): clutter(g.house, g.rng, f.at(uv, .1 * size), f.x, f.n, f.z, np.clip(np.exp(g.rng.normal(0, .4, (len(uv), 2))), .4, 2) * size, g.rng.uniform(.5, 1.6, len(uv)) * size * tall, tone, longest=size * 3)


def barrel(g, x, y, profile, tones_, segments=24, solid=((0, 1),), **k):
    """profile: (forward of the pivot, radius). solid: from where to where, as shares of its length, one body each."""
    p, at = g.guns, g.pivot + [x, y, 0]
    p.turned(at, (0, 0, 1), profile, tones_, segments, **{**dict(rough=.4, metal=.6, fine=.35), **k})
    q = np.asarray(profile, float)
    long = q[:, 0].max()
    for a, b in solid:
        r = q[(q[:, 0] >= a * long - 1e-6) & (q[:, 0] <= b * long + 1e-6), 1].max()
        ring = lambda z: [(at[0] + r * np.cos(w), at[1] + r * np.sin(w), at[2] + z) for w in np.arange(8) * np.pi / 4]
        p.skin.hull([ring(a * long), ring(b * long)])
    g.muzzles.append(at + [0, 0, long])


def fins(p, at, r0, r1, z0, z1, n, wide, tone):
    """Long ribs round a barrel."""
    w = np.arange(n) * 2 * np.pi / n
    d, e = np.stack([np.cos(w), np.sin(w), w * 0], 1), np.stack([-np.sin(w), np.cos(w), w * 0], 1)
    p.boxes(at + d * (r0 + r1) / 2 + [0, 0, (z0 + z1) / 2], [[wide, (r1 - r0) / 2, abs(z1 - z0) / 2]], e, d, (0, 0, 1), tone, .6, rough=.45, metal=.6, fine=.3)


def hoops(p, at, r, places, wide, tone, segments=24):
    for z in places: p.turned(at + [0, 0, z], (0, 0, 1), [(0, r * .92), (wide * .2, r), (wide * .8, r), (wide, r * .92)], tone, segments, rough=.4, metal=.65, fine=.3)


# ---- Star Wars

HULL, PALE, STEEL, DARK = rgb("#a9abab"), rgb("#bbbcba"), rgb("#74787b"), rgb("#35383b")


def great(seed, places, r, ion=False, wide=15.0):
    """The great turrets beside the terraces: a low house on a wide ring, with a spine down the middle, and a cradle on each side in which the guns hang."""
    g = Gun(seed); p, rng, skin = g.house, g.rng, g.house.skin
    drum(g, [(0, 21.5), (.9, 21.5), (1.1, 20.6), (1.6, 20.6), (1.8, 18.6), (2.6, 18.0)], [STEEL, STEEL, HULL, DARK, PALE], 56)
    p.turned(np.array([0, 1.8, 0.]), (0, 1, 0), [(0, 18.6), (.8, 18.0), (.8, 0)], [HULL, HULL * .95], 56, rough=.6, metal=.3, fine=.8)
    w = np.arange(28) * np.pi / 14
    d, e = np.stack([np.cos(w), w * 0, np.sin(w)], 1), np.stack([-np.sin(w), w * 0, np.cos(w)], 1)
    p.boxes(d * 19.6 + [0, 1.9, 0], [[.75, .35, .8]], e, (0, 1, 0), d, STEEL, .5, rough=.5, metal=.5, fine=.3)            # clamps on the ring
    g.pivot = np.array([0, 7.6, 1.0])
    # The spine: high at the back, falling to a blunt nose between the guns.
    top = block(p, rng, skin, [(-14.5, 2.4), (-15.5, 8.5), (-12, 12.4), (-3, 13.0), (9, 9.6), (15.5, 5.4), (16, 2.4)], -3.1, 3.1, PALE, 7, 2.2, lean=.10, scale=.8, trim=PALE)
    gear(g, [f for f in top[2:] if f.n[1] > .8], 9, .55, STEEL)
    p.box((0, 12.6, -8.5), (3.2, 1.6, 4.2), HULL, .4, rough=.5, metal=.3, fine=.5)                                     # the sight, with its slit
    p.box((0, 12.7, -6.3), (2.4, .5, .3), rgb("#1b2226"), 0, rough=.2, metal=.4)
    for s in (-1, 1):
        # Rear quarter: engine room of the cradle, sloping out and down.
        faces = block(p, rng, skin, [(-14.2, 2.4), (-14.8, 6.8), (-11, 10.6), (-5.6, 10.8), (-5.0, 2.4)], *sorted((s * 3.0, s * wide)), HULL, 7, 2.2, lean=.16, scale=.8)
        gear(g, [f for f in faces[2:] if f.n[1] > .5], 14, .6, STEEL)
        for h in np.linspace(3.6, 6.4, 5): p.box((s * 9, h, -14.9 + (h - 3.6) * -.12), (8.6, .28, .7), DARK, 0, rough=.5, metal=.5)      # louvres
        # The outer cheek with its round boss, on which the guns turn.
        block(p, rng, skin, [(-5.4, 2.4), (-5.4, 10.4), (-1.5, 11.4), (4.0, 11.0), (8.6, 6.8), (8.8, 2.4)], *sorted((s * (wide - 2.4), s * (wide + .2))), PALE, 6, 2, lean=.0, scale=.8, bolts=.16)
        p.turned(np.array([s * (wide + .2), g.pivot[1], g.pivot[2]]), (s, 0, 0), [(0, 3.7), (.7, 3.7), (.9, 3.2), (.9, 2.4), (.5, 2.2), (.5, 1.3), (1.3, 1.1), (1.4, 0)], [HULL, PALE, STEEL, DARK, DARK, STEEL, STEEL], 28, rough=.45, metal=.45, fine=.5)
        w = np.arange(8) * np.pi / 4 + .2
        c = np.stack([np.full(8, s * (wide + 1.0)), g.pivot[1] + 2.8 * np.cos(w), g.pivot[2] + 2.8 * np.sin(w)], 1)
        p.rods(c, c + [s * .3, 0, 0], np.full(8, .28), DARK * 1.6, 8, rough=.4, metal=.6)
        # Floor of the cradle, and pipes that feed it.
        p.box((s * (wide + 1.5) / 2, 2.9, 1.6), (wide - 5, .8, 12), STEEL * .8, .2, rough=.6, metal=.4, fine=.5)
        for q in (0, 1): p.rods([[s * (4.2 + q * .9), 3.6, -5]], [[s * (4.2 + q * .9), 3.6, 8.2]], .36, STEEL, 10, rough=.4, metal=.6)
        c = np.array([[s * (wide - 5 + q), 11.0, -8.2] for q in (0, 1.6, 3.2)])
        p.rods(c, c + [0, .3, 6.0], np.full(3, .5), PALE * .9, 10, rough=.45, metal=.5, fine=.3)
    # The guns: a drum lying across, a breech behind it, a thick jacket and a stubby barrel.
    b = g.guns
    for s in (-1, 1):
        mine = [x for x in places if x * s > 0]
        a, z = min(abs(x) for x in mine) - r * 1.55, max(abs(x) for x in mine) + r * 1.55
        b.turned(g.pivot + [s * a, 0, 0], (s, 0, 0), [(0, 0), (0, 3.2), (.4, 3.5), (z - a - .4, 3.5), (z - a, 3.2), (z - a, 0)], [STEEL, HULL, HULL, HULL, STEEL], 28, rough=.45, metal=.4, fine=.5)
        block(b, rng, b.skin, [(g.pivot[2] - 5.2, g.pivot[1] - 2.4), (g.pivot[2] - 5.2, g.pivot[1] + 1.8), (g.pivot[2] - 3.6, g.pivot[1] + 2.8), (g.pivot[2] + 3.4, g.pivot[1] + 2.5), (g.pivot[2] + 4.0, g.pivot[1] - 2.4)], *sorted((s * a, s * z)), HULL * .95, 4, 1.4, scale=.6)
    for x in places:
        at = g.pivot + [x, 0, 0]
        if ion:
            barrel(g, x, 0, [(0, r * 1.3), (6.5, r * 1.3), (7.2, r * .95), (12.5, r * .9), (13.2, r * 1.15), (17.2, r * 1.5), (19.4, r * 1.5), (20.2, r * 1.3), (20.2, r * .95), (16.5, r * .7), (16.0, 0)],
                   [HULL, STEEL, STEEL, PALE, PALE, PALE, STEEL, DARK, DARK, rgb("#79b9ff")], 32, ((0, .35), (.35, .62), (.62, 1)), glow=[0, 0, 0, 0, 0, 0, 0, 0, .06, .35])
            hoops(b, at, r * 1.28, (7.6, 9.3, 11.0), .9, PALE)
            fins(b, at, r * 1.3, r * 1.72, 13.6, 18.6, 10, .22, STEEL)
        else:
            barrel(g, x, 0, [(0, r * 1.45), (8.0, r * 1.45), (8.8, r * 1.15), (15.5, r * 1.08), (15.8, r * .88), (21.0, r * .80), (21.2, r * 1.12), (23.6, r * 1.12), (24, r * 1.0), (24, r * .6), (18, r * .5), (17.5, 0)],
                   [HULL, STEEL, PALE, STEEL, STEEL, DARK * 1.5, STEEL, STEEL, DARK, DARK * .6, DARK * .4], 28, ((0, .37), (.37, 1)))
            fins(b, at, r * 1.1, r * 1.32, 9.2, 15.2, 12, .16, HULL)
            hoops(b, at, r * 1.62, (1.6, 6.2), 1.1, STEEL)
    openness(g.house, 14, 14); openness(g.guns, 12, 10)
    return g


def axial(seed=3):
    """The triple turrets on the ridge: an eight-sided house with the barrels in deep slots."""
    g = Gun(seed); p, rng, skin = g.house, g.rng, g.house.skin
    drum(g, [(0, 12.2), (1.0, 12.2), (1.3, 11.4), (2.2, 11.4), (2.5, 10.2), (3.2, 10.0)], [STEEL, PALE, DARK, HULL, STEEL], 40)
    g.pivot = np.array([0, 6.0, 1.2])
    for s in (-1, 1):
        f = block(p, rng, skin, [(-9.0, 2.8), (-9.4, 5.6), (-6.2, 9.2), (2.6, 9.0), (8.2, 5.2), (8.6, 2.8)], *sorted((s * 5.3, s * 9.6)), HULL, 5, 1.6, lean=.22, scale=.6, bolts=.11)
        gear(g, [q for q in f[2:] if q.n[1] > .8], 7, .4, STEEL)
        block(p, rng, skin, [(-8.8, 2.8), (-9.0, 6.0), (-5.4, 8.9), (2.4, 8.7), (7.6, 5.0), (8.0, 2.8)], *sorted((s * 1.35, s * 2.45)), PALE, 5, 1.6, scale=.6)
        p.turned(np.array([s * 9.0, 6.0, 1.2]), (s, 0, 0), [(0, 2.0), (.8, 2.0), (1.0, 1.6), (.7, 1.2), (.7, .7), (1.1, .6), (1.1, 0)], [PALE, PALE, STEEL, DARK, STEEL, STEEL], 20, rough=.45, metal=.45, fine=.4)
    f = block(p, rng, skin, [(-9.6, 2.8), (-10.2, 5.8), (-7.0, 9.8), (-2.2, 9.9), (-1.6, 2.8)], -5.4, 5.4, HULL * .97, 5, 1.6, lean=.05, scale=.6)
    gear(g, [q for q in f[2:] if q.n[1] > .8], 9, .42, STEEL)
    p.turned(np.array([0, 9.8, -4.6]), (0, 1, 0), [(0, 1.7), (.5, 1.7), (.8, 1.3), (1.5, .9), (1.8, 0)], [STEEL, PALE, PALE, HULL], 20, rough=.45, metal=.35, fine=.4)
    b = g.guns
    b.rods([g.pivot + [-5.2, 0, 0]], [g.pivot + [5.2, 0, 0]], 1.5, STEEL, 20, rough=.4, metal=.6)
    for x in (-3.85, 0, 3.85):
        barrel(g, x, 0, [(-2.6, 0), (-2.6, 1.15), (4.8, 1.15), (5.2, .9), (10.6, .82), (10.8, .62), (16.4, .54), (16.5, .8), (18.2, .8), (18.4, .7), (18.4, .4), (15, .3), (14.8, 0)],
               [STEEL, HULL, STEEL, STEEL, STEEL, STEEL, DARK * 1.5, STEEL, STEEL, DARK, DARK * .6, DARK * .4], 18, ((0, 1),))
        fins(b, g.pivot + [x, 0, 0], .86, 1.02, 5.8, 10.2, 8, .09, PALE)
    openness(g.house, 14, 8); openness(g.guns, 10, 6)
    return g


def battery(seed=9):
    """The small batteries: a sloping eight-sided foot, a squat box, and two long thin barrels."""
    g = Gun(seed); p, rng, skin = g.house, g.rng, g.house.skin
    ring = lambda r, y: [(r * np.cos(a), y, r * np.sin(a)) for a in np.arange(8) * np.pi / 4 + np.pi / 8]
    lo, mid = np.array(ring(5.2, 0)), np.array(ring(3.7, 2.3))
    for i in range(8):
        j = (i + 1) % 8
        cladding(p, rng, [lo[i], lo[j], mid[j], mid[i]], (lo[i] + lo[j]) / 2 * [1, 0, 1], HULL, 3, 1, along=(1, 0, .2), lifts=(.05, .08, .12, .2), gap=.08, fine=.4)
    p.quads(np.array([[mid[0], mid[1], mid[2], mid[3]], [mid[0], mid[3], mid[4], mid[7]], [mid[4], mid[5], mid[6], mid[7]]]), STEEL, .8, outward=np.array([[0, 1.0, 0]]), rough=.6, metal=.3)
    skin.hull([lo, mid])
    drum(g, [(2.2, 3.3), (2.7, 3.3), (2.8, 2.9)], [DARK, STEEL], 24, solid=False)
    g.pivot = np.array([0, 4.5, .5])
    f = block(p, rng, skin, [(-3.4, 2.7), (-3.6, 4.6), (-2.4, 6.2), (.6, 6.3), (1.0, 2.7)], -2.9, 2.9, PALE, 2.6, .9, lean=.10, scale=.32)
    gear(g, [q for q in f[2:] if q.n[1] > .8], 8, .22, STEEL)
    for s in (-1, 1):
        block(p, rng, skin, [(.6, 2.7), (.6, 6.2), (2.9, 4.6), (3.0, 2.7)], *sorted((s * 2.25, s * 2.95)), HULL, 2, .8, scale=.3)
        p.turned(np.array([s * 2.95, 4.5, .5]), (s, 0, 0), [(0, 1.0), (.35, 1.0), (.45, .7), (.3, .5), (.6, .4), (.6, 0)], [HULL, PALE, DARK, STEEL, STEEL], 16, rough=.45, metal=.45)
    block(p, rng, skin, [(.6, 2.7), (.6, 6.2), (2.7, 4.7), (2.8, 2.7)], -.35, .35, HULL, 2, .8, scale=.25)
    b = g.guns
    for x in (-1.3, 1.3):
        barrel(g, x, 0, [(-1.2, 0), (-1.2, .62), (2.9, .62), (3.2, .44), (5.8, .40), (5.9, .28), (10.2, .24), (10.25, .37), (11.3, .37), (11.4, .30), (11.4, .17), (9.6, .13), (9.5, 0)],
               [STEEL, HULL, STEEL, STEEL, STEEL, STEEL, DARK * 1.5, STEEL, STEEL, DARK, DARK * .6, DARK * .4], 14, ((0, 1),), fine=.15)
        hoops(b, g.pivot + [x, 0, 0], .52, (3.6, 4.4, 5.2), .3, PALE, 14)
    openness(g.house, 12, 4); openness(g.guns, 8, 3)
    return g


def ion_ball(seed=7):
    """The small ion cannons: a dome cut open at the front, and one fat barrel with coils round it."""
    g = Gun(seed); p, rng, skin = g.house, g.rng, g.house.skin
    drum(g, [(0, 4.4), (.5, 4.4), (.7, 4.0), (1.4, 3.9), (1.6, 3.5)], [STEEL, PALE, HULL, DARK], 28)
    g.pivot = np.array([0, 3.0, .4])
    for s in (-1, 1):
        f = block(p, rng, skin, [(-3.2, 1.5), (-3.0, 4.0), (-1.4, 5.5), (1.2, 5.3), (2.9, 3.4), (3.1, 1.5)], *sorted((s * 1.35, s * 3.1)), PALE, 2.4, .8, lean=.2, scale=.3)
        gear(g, [q for q in f[2:] if q.n[1] > .7], 5, .2, STEEL)
        p.turned(np.array([s * 3.0, 3.0, .4]), (s, 0, 0), [(0, .95), (.3, .95), (.4, .6), (.6, .5), (.6, 0)], [HULL, STEEL, STEEL, DARK], 14, rough=.45, metal=.45)
    block(p, rng, skin, [(-3.5, 1.5), (-3.4, 4.0), (-1.6, 5.4), (-1.2, 1.5)], -1.5, 1.5, HULL, 2, .8, scale=.3)
    barrel(g, 0, 0, [(-1.5, 0), (-1.5, 1.15), (2.6, 1.15), (3.0, .75), (6.4, .7), (6.6, .95), (8.6, 1.2), (9.6, 1.2), (9.9, 1.05), (9.9, .75), (8.2, .55), (8.0, 0)],
           [STEEL, HULL, STEEL, STEEL, PALE, PALE, PALE, STEEL, DARK, DARK, rgb("#79b9ff")], 20, ((0, .62), (.62, 1)), fine=.2, glow=[0, 0, 0, 0, 0, 0, 0, 0, 0, .06, .35])
    hoops(g.guns, g.pivot, 1.02, (3.4, 4.4, 5.4), .5, PALE, 18)
    openness(g.house, 12, 4); openness(g.guns, 8, 3)
    return g


def venator(seed=11):
    """The heavy turrets of the Venator: an armoured hump that hangs between two great round drums, and a pair of long guns low in front."""
    g = Gun(seed); p, rng, skin = g.house, g.rng, g.house.skin
    drum(g, [(0, 11.4), (.7, 11.4), (.9, 10.6), (1.5, 10.6), (1.7, 9.4), (2.4, 9.0)], [STEEL, PALE, HULL, DARK, STEEL], 48)
    w = np.arange(24) * np.pi / 12
    d, e = np.stack([np.cos(w), w * 0, np.sin(w)], 1), np.stack([-np.sin(w), w * 0, np.cos(w)], 1)
    p.boxes(d * 10.1 + [0, 1.75, 0], [[.45, .3, .4]], e, (0, 1, 0), d, STEEL, .5, rough=.5, metal=.5, fine=.3)
    g.pivot = np.array([0, 6.0, 1.0])
    # The hump: a long sloping back, a high shoulder and a face that falls away over the guns.
    top = block(p, rng, skin, [(-10.5, 2.6), (-12.2, 5.0), (-9.0, 9.6), (-2.0, 11.6), (3.4, 10.8), (6.0, 8.4), (6.4, 6.6)], -7.4, 7.4, PALE, 5.5, 1.7, lean=.05, scale=.6, bolts=.10)
    gear(g, [f for f in top[2:] if f.n[1] > .6], 14, .42, STEEL)
    p.box((0, 11.7, -3.2), (3.4, .9, 4.6), HULL, .25, rough=.5, metal=.3, fine=.5)
    p.box((0, 11.9, -.8), (2.6, .4, .3), rgb("#1b2226"), 0, rough=.2, metal=.4)
    for s in (-1, 1):
        for q in (3.0, 5.2): p.rods([[s * q, 9.9, -8.4]], [[s * q, 11.9, -2.2]], .28, STEEL, 8, rough=.45, metal=.55, fine=.3)
        block(p, rng, skin, [(-7.0, 2.6), (-8.0, 5.2), (-5.4, 8.4), (-4.4, 8.4), (-3.6, 2.6)], *sorted((s * 7.2, s * 10.2)), HULL, 4, 1.4, lean=.10, scale=.5)       # the rear foot of the drum
        c = np.array([s * 6.6, g.pivot[1] + .3, g.pivot[2]])                      # the drum itself, with a wheel of bolts on its outer face
        p.turned(c, (s, 0, 0), [(0, 5.0), (.4, 5.3), (2.6, 5.3), (2.9, 4.9), (3.6, 4.9), (3.8, 5.1), (4.6, 5.1), (4.8, 4.6), (4.8, 3.9), (4.3, 3.7), (4.3, 2.6), (4.9, 2.4), (4.9, 1.3), (4.5, 1.2), (4.5, 0)],
                 [STEEL, HULL, STEEL, DARK, STEEL, PALE, PALE, STEEL, DARK, DARK * 1.3, STEEL, HULL, DARK, STEEL], 40, rough=.45, metal=.45, fine=.5)
        w = np.arange(20) * np.pi / 10
        at = c + np.stack([np.full(20, s * 4.35), 3.15 * np.cos(w), 3.15 * np.sin(w)], 1)
        p.boxes(at, [[.34, .3, .5]], np.stack([w * 0, -np.sin(w), np.cos(w)], 1), (s, 0, 0), np.stack([w * 0, np.cos(w), np.sin(w)], 1), STEEL, .5, rough=.4, metal=.6, fine=.2)
        ring = lambda x: [(c[0] + s * x, c[1] + 5.2 * np.cos(q), c[2] + 5.2 * np.sin(q)) for q in np.arange(10) * np.pi / 5]
        skin.hull([ring(0), ring(4.8)])
        p.box((s * 4.6, 2.8, 5.4), (4.4, .9, 7.0), STEEL * .8, .15, rough=.6, metal=.4, fine=.5)
    b = g.guns
    b.rods([g.pivot + [-6.4, 0, 0]], [g.pivot + [6.4, 0, 0]], 2.5, STEEL, 24, rough=.45, metal=.5, fine=.4)
    for x in (-3.3, 3.3):
        r, at = .92, g.pivot + [x, 0, 0]
        block(b, rng, b.skin, [(-2.6, 3.6), (-2.6, 7.8), (3.0, 8.4), (8.6, 7.4), (8.6, 4.4), (4.0, 3.6)], x - 2.2, x + 2.2, HULL, 3.4, 1.2, scale=.4)                                    # the sleeve in which a gun recoils
        barrel(g, x, 0, [(4.0, r * 1.75), (12.4, r * 1.75), (12.9, r * 1.3), (20.0, r * 1.2), (20.3, r * .92), (31.4, r * .78), (31.6, r * 1.2), (34.4, r * 1.2), (34.9, r), (34.9, r * .6), (30, r * .5), (29.5, 0)],
               [HULL, STEEL, PALE, STEEL, STEEL, STEEL, HULL, STEEL, DARK, DARK * .6, DARK * .4], 24, ((0, .36), (.36, 1)))
        hoops(b, at, r * 1.95, (6.2, 8.6, 11.0), .8, STEEL)
        fins(b, at, r * 1.2, r * 1.5, 13.4, 19.4, 10, .14, PALE)
        b.rods([at + [0, r * 1.9, 2.0]], [at + [0, r * 1.5, 19.6]], .26, STEEL, 8, rough=.4, metal=.6)
    openness(g.house, 14, 10); openness(g.guns, 12, 8)
    return g


def corvette(size, barrels, seed, hull, steel, pale):
    """A corvette's laser turret: a ball in a round collar, with long barrels that stand out of a slit."""
    g = Gun(seed); p, rng, skin, k = g.house, g.rng, g.house.skin, size
    look = dict(fine=.2)
    drum(g, np.array([(0, .62), (.06, .62), (.09, .57), (.16, .56), (.19, .50)]) * k, [steel, pale, hull, steel], 32, **look)
    g.pivot = np.array([0, .32, .04]) * k
    a = np.linspace(.0, 1.45, 8)
    p.turned(np.array([0, .16 * k, -.04 * k]), (0, 1, 0), [(np.sin(q) * .40 * k, np.cos(q) * .47 * k) for q in a] + [(.40 * k, 0)], [hull if i % 3 else pale for i in range(8)], 32, rough=.5, metal=.2, fine=.2)
    skin.hull([rim(.47 * k, .16 * k, 10, -.04 * k), rim(.40 * k, .38 * k, 10, -.04 * k), rim(.14 * k, .56 * k, 10, -.04 * k)])
    for s in (-1, 1): block(p, rng, skin, np.array([(-.30, .17), (-.24, .50), (.10, .54), (.42, .34), (.44, .17)]) * k, *sorted((s * .27 * k, s * .42 * k)), pale, .5 * k, .14 * k, lean=.12, scale=.05 * k)
    p.box((0, .54 * k, -.14 * k), (.22 * k, .10 * k, .26 * k), steel, .02 * k, rough=.45, metal=.5, fine=.2)
    p.rods([[.09 * k, .56 * k, -.2 * k]], [[.09 * k, .86 * k, -.24 * k]], .008 * k, steel, 6, rough=.4, metal=.6)
    gap = .0 if barrels == 1 else .26
    for i in range(barrels):
        x = (i - (barrels - 1) / 2) * gap * k
        barrel(g, x, 0, np.array([(-.12, 0), (-.12, .10), (.44, .10), (.48, .070), (.86, .062), (.88, .045), (1.56, .036), (1.57, .058), (1.72, .058), (1.72, .03), (1.5, .02), (1.5, 0)]) * k,
               [steel, hull, steel, steel, steel, steel, DARK * 1.4, steel, DARK, DARK * .6, DARK * .4], 16, ((0, 1),), fine=.1)
        hoops(g.guns, g.pivot + [x, 0, 0], .085 * k, np.array((.54, .64, .74)) * k, .05 * k, pale, 16)
    openness(g.house, 12, size * .5); openness(g.guns, 8, size * .3)
    return g


# ---- the Imperium

IRON, PLATE, BRASS, BONE, BLACK, STONE = rgb("#565b60"), rgb("#5f6b7a"), rgb("#94754a"), rgb("#c3b79a"), rgb("#1d2023"), rgb("#85827a")


def skull(p, at, n, up, size):
    """A winged skull, seen from n."""
    n, up = unit(n), unit(up); x, at = np.cross(up, n), np.asarray(at, float)
    p.turned(at + up * size * .15, n, [(0, size * .62), (size * .25, size * .60), (size * .48, size * .42), (size * .58, 0)], BONE, 16, rough=.6, metal=.1, fine=.2)
    p.boxes([at - up * size * .55], [[size * .30, size * .20, size * .26]], x, n, up, BONE * .95, .6, rough=.6, metal=.1, fine=.2)
    for s in (-1, 1):
        c = at + x * s * size * .24 + up * size * .1 + n * size * .47
        p.rods([c], [c + n * size * .10], size * .16, BLACK, 10, rough=.8)
        for i in range(4):  # feathers
            q = at + x * s * size * (.95 + i * .26) + up * size * (.28 - i * .12)
            p.boxes([q], [[size * .24, size * .07, size * (.34 - i * .05)]], unit(x * s + up * .25), n, unit(up - x * s * .25), BRASS, .7, rough=.45, metal=.7, fine=.2)


def window(p, at, n, up, w, h):
    """A pointed chapel window in a brass frame."""
    n, up = unit(n), unit(up); x, at = np.cross(up, n), np.asarray(at, float)
    p.boxes([at + up * h * .5], [[w * .75, w * .16, h * .58]], x, n, up, BRASS * .8, .6, rough=.5, metal=.6, fine=.2)
    z, a = at + n * w * .17, x * w * .5
    q = np.array([[z - a, z + a, z + a + up * h * .62, z - a + up * h * .62], [z - a + up * h * .62, z + a + up * h * .62, z + up * h, z + up * h]])
    p.quads(q, rgb("#ffb45c"), 1, outward=n[None], rough=.4, glow=.12)
    p.boxes([z + up * h * .45], [[w * .05, w * .08, h * .45]], x, n, up, BRASS * .7, .7, rough=.5, metal=.6)


def macro(seed, w, barrels, long, lance=False, plate=PLATE):
    """A great gun of the Imperium. w: width of its house. Tiers of ribbed armour carry a house with bands of armour bent over its top."""
    g = Gun(seed); p, rng, skin = g.house, g.rng, g.house.skin
    prof = np.array([(0, .80), (.05, .80), (.07, .74), (.17, .69), (.18, .72), (.21, .72), (.22, .64), (.30, .60), (.31, .625), (.335, .625), (.34, .56)]) * w
    drum(g, prof, [IRON, BRASS, IRON * .9, BRASS, BRASS, IRON, plate, BRASS, BRASS, IRON], 64, fine=.7)
    p.turned(np.array([0, .33 * w, 0]), (0, 1, 0), [(0, .57 * w), (.01 * w, 0)], IRON * .8, 48, rough=.6, metal=.4)
    for n, r, y, s in ((36, .725, .12, (.012, .05, .022)), (28, .632, .26, (.014, .036, .02))):          # ribs on both cones
        a = np.arange(n) * 2 * np.pi / n
        d, e = np.stack([np.cos(a), a * 0, np.sin(a)], 1), np.stack([-np.sin(a), a * 0, np.cos(a)], 1)
        p.boxes(d * r * w + [0, y * w, 0], [np.array(s) * w], e, (0, 1, 0), d, STONE * .9, .5, rough=.6, metal=.3, fine=.4)
    a = np.arange(24) * np.pi / 12
    d, e = np.stack([np.cos(a), a * 0, np.sin(a)], 1), np.stack([-np.sin(a), a * 0, np.cos(a)], 1)
    p.boxes(d * .665 * w + [0, .235 * w, 0], [np.array((.045, .022, .035)) * w], e, (0, 1, 0), d, IRON * 1.15, .5, rough=.5, metal=.5, fine=.4)      # teeth round the ring
    c = d * .765 * w + [0, .055 * w, 0]
    p.rods(c, c + [0, .012 * w, 0], np.full(24, .012 * w), BRASS, 8, rough=.4, metal=.7)
    g.pivot = np.array([0, .53, .10]) * w
    half, gap = .46 * w, .245 * w
    # The body behind the guns, with a stepped back and a lit cabin on top.
    S = lambda pts: np.array(pts) * w
    f = block(p, rng, skin, S([(-.52, .34), (-.55, .56), (-.44, .74), (-.12, .80), (-.08, .34)]), -half, half, IRON * 1.1, .30 * w, .09 * w, lean=.10, scale=.024 * w, bolts=.006 * w)
    gear(g, [q for q in f[2:] if q.n[1] > .8], 10, .016 * w, IRON)
    block(p, rng, skin, S([(-.44, .74), (-.43, .90), (-.36, .96), (-.22, .95), (-.17, .76)]), -.15 * w, .15 * w, STONE, .16 * w, .05 * w, lean=.12, scale=.016 * w)
    for x in (-.09, 0, .09): window(p, S((x, .80, -.185)), (0, .25, 1), (0, 1, -.25), .045 * w, .11 * w)
    spikes(p, S([(x, .94, z) for x in (-.11, .11) for z in (-.40, -.24)]), .026 * w, .20 * w, STONE, BRASS)
    for x, h in ((-.06, .34), (.05, .26)): p.rods([S((x, .94, -.33))], [S((x, .94 + h, -.35))], .005 * w, IRON, 6, rough=.4, metal=.7)
    # Cheeks: sloping armour on both sides, each with a boss and a skull.
    for s in (-1, 1):
        block(p, rng, skin, S([(-.14, .34), (-.14, .78), (.08, .82), (.30, .70), (.43, .48), (.44, .34)]), *sorted((s * (half - .085 * w), s * (half + .02 * w))), plate, .28 * w, .09 * w, lean=.05, scale=.024 * w, bolts=.007 * w)
        at = np.array([s * (half + .02 * w), g.pivot[1], g.pivot[2]])
        p.turned(at, (s, 0, 0), S([(0, .155), (.035, .155), (.045, .135), (.03, .12), (.03, .02), (.05, 0)]), [BRASS, BRASS, IRON, IRON * .8, IRON], 32, rough=.45, metal=.6, fine=.4)
        skull(p, at + [s * .035 * w, .005 * w, 0], (s, 0, 0), (0, 1, 0), .072 * w)
        for z in (-.26, -.38): window(p, S((s * .465, .42, z)), (s, .1, 0), (0, 1, 0), .06 * w, .15 * w)
        spikes(p, S([(s * .40, .77, -.16), (s * .40, .72, -.42)]), .034 * w, .24 * w, STONE, BRASS)
    # Bands bent over the top between the barrels, from the back of the house down to its front edge.
    t = np.linspace(0, 1, 13)
    arc = np.stack([-.20 + .62 * np.sin(t * np.pi / 2) ** 1.1, .36 + .47 * np.cos(t * np.pi / 2) ** .8], 1) * w      # (f, y)
    for i in range(barrels + 1):
        x = (i - barrels / 2) * gap
        if abs(x) > half - .08 * w: continue
        h = .042 * w
        for (f0, y0), (f1, y1), k in zip(arc, arc[1:], t):
            out = unit((0, f1 - f0, y0 - y1)); th = .035 * w
            q = np.array([(x - h, y0, f0), (x + h, y0, f0), (x + h, y1, f1), (x - h, y1, f1)])
            p.quads((q + out * th)[None], plate * (1.0 if int(k * 12) % 2 else .9), .95, outward=out[None], rough=.5, metal=.35, fine=.5)
            for s in (-1, 1):
                e = q[[1, 2]] if s > 0 else q[[0, 3]]
                p.quads(np.array([[e[0] + out * th, e[1] + out * th, e[1] - out * th, e[0] - out * th]]), plate * .7, .6, outward=np.array([[s, 0, 0.]]), rough=.5, metal=.35, fine=.5)
                p.rods([np.array([x + s * h * .92, y0, f0]) + out * th], [np.array([x + s * h * .92, y1, f1]) + out * th], .009 * w, BRASS, 6, rough=.4, metal=.7)
            c = np.array([[x, y0, f0]]) + out * th
            p.rods(c, c + out * .012 * w, .012 * w, BRASS, 8, rough=.4, metal=.7)
        for a, b in ((0, 4), (4, 8), (8, 12)): skin.add([(x + s * h, y + o, f) for s in (-1, 1) for f, y in (arc[a], arc[(a + b) // 2], arc[b]) for o in (0, .035 * w)] + [(x, .34 * w, (arc[a][0] + arc[b][0]) / 2)])
    # The guns.
    b, q = g.guns, w * (.062 if not lance else .058)
    b.rods([g.pivot - [half - .10 * w, 0, 0]], [g.pivot + [half - .10 * w, 0, 0]], .085 * w, IRON, 24, rough=.45, metal=.6)
    L = long
    for i in range(barrels):
        x = (i - (barrels - 1) / 2) * gap
        at = g.pivot + [x, 0, 0]
        if lance:
            barrel(g, x, 0, [(-.12 * w, 0), (-.12 * w, q * 1.45), (.30 * w, q * 1.45), (.32 * w, q * 1.15), (.52 * L, q * 1.05), (.53 * L, q * 1.3), (.57 * L, q * 1.3), (.58 * L, q * .9), (.90 * L, q * .8), (.91 * L, q * 1.45), (.985 * L, q * 1.45), (L, q * 1.2), (L, q * .75), (.93 * L, q * .55), (.92 * L, 0)],
                   [IRON, IRON * 1.1, BRASS, IRON, BRASS, BRASS, BRASS, IRON, BRASS, IRON * 1.1, BRASS, BRASS, BLACK, BLACK, rgb("#ffb060")], 28, ((0, .32), (.32, 1)), glow=[0] * 13 + [.10, .5])
            fins(b, at, q * .9, q * 1.28, .60 * L, .89 * L, 6, q * .10, BRASS)                                # focusing rails
            hoops(b, at, q * 1.34, np.linspace(.62, .86, 4) * L, q * .35, IRON * 1.2, 20)
        else:
            barrel(g, x, 0, [(-.12 * w, 0), (-.12 * w, q * 1.45), (.30 * w, q * 1.45), (.32 * w, q * 1.2), (.60 * L, q * 1.1), (.61 * L, q * .92), (.86 * L, q * .85), (.865 * L, q * 1.25), (.98 * L, q * 1.25), (L, q * 1.05), (L, q * .72), (.8 * L, q * .6), (.8 * L, 0)],
                   [IRON, IRON * 1.1, BRASS, IRON, BRASS, IRON, BRASS, IRON * .9, BRASS, BRASS, BLACK, BLACK, BLACK], 28, ((0, .32), (.32, 1)))
        fins(b, at, q * 1.15, q * 1.36, .33 * w, .58 * L, 14, q * .09, IRON * 1.15)                             # a fluted jacket
        hoops(b, at, q * 1.55, (.02 * w, .24 * w), .035 * w, BRASS)
        c = at + [0, q * 2.05, 0]                                                                             # a small sighting gun above it
        b.turned(c, (0, 0, 1), [(-.02 * w, 0), (-.02 * w, q * .55), (.34 * w, q * .5), (.35 * w, q * .3), (.50 * L, q * .26), (.505 * L, q * .4), (.55 * L, q * .4), (.55 * L, 0)], [IRON, IRON, BRASS, IRON, BRASS, IRON, BLACK], 12, rough=.4, metal=.65)
        for z in (.12 * w, .36 * w): b.boxes([at + [0, q * 1.3, z]], [[q * .3, q * .8, q * .35]], (1, 0, 0), (0, 1, 0), (0, 0, 1), BRASS, .6, rough=.45, metal=.6)
    openness(g.house, 14, w * .35); openness(g.guns, 10, w * .25)
    return g


def defence(seed, w):
    """A defence turret: a ribbed drum, a helmet with a brass crest, and two quick guns."""
    g = Gun(seed); p, rng, skin = g.house, g.rng, g.house.skin
    drum(g, np.array([(0, .62), (.06, .62), (.08, .55), (.24, .52), (.25, .56), (.30, .56), (.31, .48)]) * w, [IRON, BRASS, IRON * .9, BRASS, BRASS, IRON], 28, fine=.3)
    a = np.arange(14) * np.pi / 7
    d, e = np.stack([np.cos(a), a * 0, np.sin(a)], 1), np.stack([-np.sin(a), a * 0, np.cos(a)], 1)
    p.boxes(d * .545 * w + [0, .16 * w, 0], [np.array((.025, .08, .025)) * w], e, (0, 1, 0), d, STONE * .9, .5, rough=.6, metal=.3, fine=.2)
    g.pivot = np.array([0, .50, .06]) * w
    S = lambda pts: np.array(pts) * w
    for s in (-1, 1):
        block(p, rng, skin, S([(-.42, .31), (-.42, .56), (-.26, .74), (.12, .76), (.36, .52), (.38, .31)]), *sorted((s * .27 * w, s * .44 * w)), PLATE, .3 * w, .1 * w, lean=.14, scale=.03 * w)
        p.turned(np.array([s * .42 * w, .5 * w, .06 * w]), (s, 0, 0), S([(0, .13), (.05, .13), (.06, .09), (.09, .07), (.09, 0)]), [BRASS, BRASS, IRON, IRON], 14, rough=.45, metal=.6, fine=.2)
    block(p, rng, skin, S([(-.46, .31), (-.46, .56), (-.28, .78), (-.06, .80), (-.02, .31)]), -.28 * w, .28 * w, IRON * 1.1, .3 * w, .1 * w, scale=.03 * w)
    t = np.linspace(-1.3, 1.1, 8)
    crest = np.stack([-.10 + .38 * np.sin(t), .52 + .34 * np.cos(t)], 1) * w
    p.rods([(0, y, f) for f, y in crest[:-2]], [(0, y, f) for f, y in crest[1:-1]], .035 * w, BRASS, 8, rough=.4, metal=.7, fine=.2)
    spikes(p, S([(-.30, .72, -.2), (.30, .72, -.2)]), .05 * w, .30 * w, STONE, BRASS)
    q = .062 * w
    for x in (-.13, .13):
        barrel(g, x * w, 0, [(-.1 * w, 0), (-.1 * w, q * 1.6), (.36 * w, q * 1.5), (.38 * w, q), (.95 * w, q * .85), (.96 * w, q * 1.3), (1.14 * w, q * 1.3), (1.14 * w, q * .6), (1.0 * w, 0)], [IRON, IRON, BRASS, IRON, BRASS, IRON, BLACK, BLACK], 12, ((0, 1),), fine=.15)
        hoops(g.guns, g.pivot + [x * w, 0, 0], q * 1.25, S((.46, .60, .74)), .05 * w, BRASS, 12)
    openness(g.house, 12, w * .4); openness(g.guns, 8, w * .3)
    return g


# ---- Mon Calamari

SEA, FOAM, REEF, DEEP = rgb("#6d7a85"), rgb("#8f999f"), rgb("#565f67"), rgb("#23282d")


def shell(seed, k, barrels, long=1.35, ion=False):
    """A Mon Calamari turret: a smooth egg-shaped house, blunt in front, with rounded cheeks, and barrels that stand out of a deep slit. k: radius of its foot."""
    g = Gun(seed); p, rng, skin = g.house, g.rng, g.house.skin
    big = k > 6
    look = dict(rough=.5, metal=.3, fine=.25 if not big else .5)
    drum(g, np.array([(0, 1.0), (.07, 1.0), (.10, .93), (.17, .91), (.20, .84)]) * k, [REEF, SEA, DEEP, REEF], 40 if big else 24, **look)
    p.turned(np.array([0, .19 * k, 0]), (0, 1, 0), [(0, .85 * k), (.01 * k, 0)], REEF, 32, **look)
    if big:
        w = np.arange(20) * np.pi / 10
        d, e = np.stack([np.cos(w), w * 0, np.sin(w)], 1), np.stack([-np.sin(w), w * 0, np.cos(w)], 1)
        p.boxes(d * .885 * k + [0, .19 * k, 0], [np.array((.03, .02, .03)) * k], e, (0, 1, 0), d, FOAM, .5, rough=.45, metal=.5, fine=.2)
    g.pivot = np.array([0, .50, .12]) * k

    def egg(cx, w, h, front, back, tone, plates, low=.17):
        """Half an egg on the deck, in two shells with a seam between them."""
        def at(u, v):       # u: from the bow to the stern, v: from right to left
            s = np.cos(u * np.pi); r = np.sin(u * np.pi)
            z = np.where(s > 0, s * front, s * back)
            return np.stack([cx + w * r * np.cos(v * np.pi), low * k + h * r * np.maximum(0, np.sin(v * np.pi)) ** .85, z], 1)
        n = 22 if big else 12
        p.sheet(at, n, n, (.02, .98), (0.0, 1.0), tone * .55, open_=.8, **look)
        for a, b, c, d, _ in plates:
            p.sheet(at, max(2, int((b - a) * n)), max(2, int((d - c) * n)), (a, b), (c, d), tone * rng.uniform(.93, 1.06), lift=.018 * k, edge=.02 * k, **look)
        r = [[tuple(q) for q in at(np.full(9, u), np.linspace(0, 1, 9))] for u in (.04, .25, .5, .75, .96)]
        skin.hull(r)
        return at
    cuts = [(.05, .30), (.31, .52), (.53, .74), (.75, .95)]
    over = [(a, b, c, d, 0) for i, (a, b) in enumerate(cuts) for c, d in ([(.02, .30), (.31, .69), (.70, .98)] if i % 2 else [(.02, .49), (.50, .98)])]
    slot = [q for q in over if q[0] > .3] + [(.05, .30, .02, .20, 0), (.05, .30, .80, .98, 0)]
    top = egg(0, .60 * k, .66 * k, .52 * k, .84 * k, FOAM, slot)
    for s in (-1, 1):
        egg(s * .56 * k, .24 * k, .42 * k, .62 * k, .60 * k, SEA, over[:7] if s > 0 else over[2:])
        at = np.array([s * .76 * k, g.pivot[1] - .04 * k, g.pivot[2]])
        p.turned(at, (s, 0, 0), np.array([(0, .15), (.05, .15), (.07, .11), (.05, .09), (.05, .04), (.09, 0)]) * k, [REEF, FOAM, REEF, DEEP, REEF], 18, rough=.45, metal=.5, fine=.2)
    wide = .13 * k * (barrels - 1) + .17 * k
    p.box((0, g.pivot[1] - .02 * k, .34 * k), (wide * 2, .30 * k, .46 * k), DEEP, .03 * k, rough=.7, metal=.3, fine=.2)      # the dark slit
    for h in (-.19, .17): p.box((0, g.pivot[1] + h * k, .42 * k), (wide * 2.25, .07 * k, .42 * k), SEA, .025 * k, rough=.5, metal=.3, fine=.3)
    ridge = top(np.linspace(.55, .85, 4), np.full(4, .5))
    p.rods(ridge[:-1], ridge[1:], .035 * k, REEF, 8, rough=.45, metal=.5, fine=.2)
    eye = top(np.array([.42]), np.array([.72]))[0]
    p.turned(eye - [0, .03 * k, 0], (-.25, 1, .2), np.array([(0, .09), (.06, .085), (.10, .05), (.11, 0)]) * k, [REEF, FOAM, rgb("#33505e")], 14, rough=.3, metal=.4, fine=.1)
    b, q = g.guns, .085 * k * (1.35 if ion else 1)
    b.rods([g.pivot + [-wide * .95, 0, 0]], [g.pivot + [wide * .95, 0, 0]], .13 * k, REEF, 16, rough=.45, metal=.5, fine=.2)
    L = long * k
    for i in range(barrels):
        x = (i - (barrels - 1) / 2) * .26 * k
        if ion:
            barrel(g, x, 0, [(-.14 * k, 0), (-.14 * k, q * 1.3), (.34 * L, q * 1.25), (.37 * L, q * .85), (.62 * L, q * .8), (.66 * L, q * 1.15), (.92 * L, q * 1.35), (L, q * 1.15), (L, q * .8), (.86 * L, q * .5), (.85 * L, 0)],
                   [REEF, SEA, REEF, REEF, FOAM, FOAM, REEF, DEEP, DEEP, rgb("#79b9ff")], 22, ((0, .6), (.6, 1)), fine=.2, glow=[0] * 8 + [.06, .35])
            hoops(b, g.pivot + [x, 0, 0], q * 1.12, np.linspace(.42, .56, 3) * L, .04 * L, FOAM, 20)
        else:
            barrel(g, x, 0, [(-.14 * k, 0), (-.14 * k, q * 1.3), (.30 * L, q * 1.2), (.40 * L, q * .85), (.70 * L, q * .72), (.71 * L, q * .55), (.90 * L, q * .5), (.91 * L, q * .8), (L, q * .75), (L, q * .42), (.9 * L, q * .3), (.89 * L, 0)],
                   [REEF, SEA, FOAM, REEF, REEF, REEF, DEEP * 1.5, REEF, DEEP, DEEP * .6, DEEP * .4], 18, ((0, .4), (.4, 1)), fine=.2)
            hoops(b, g.pivot + [x, 0, 0], q * 1.0, np.linspace(.45, .62, 3) * L, .025 * L, FOAM, 18)
    openness(g.house, 12, k * .8); openness(g.guns, 8, k * .5)
    return g


def freighter_quad(seed=77):
    """A freighter's quad laser: a gunner's ball in a turning ring, and four thin barrels in a frame, two above two."""
    g = Gun(seed); p, rng, skin = g.house, g.rng, g.house.skin
    A, B, C = rgb("#a3a49c"), rgb("#696d70"), rgb("#2d3033")
    look = dict(rough=.5, metal=.4, fine=.12)
    drum(g, [(0, 1.45), (.14, 1.45), (.18, 1.36), (.30, 1.34), (.34, 1.1)], [A, B, A, B], 36, **look)
    a = np.linspace(0, 1.5, 7)
    p.turned(np.array([0, .32, -.22]), (0, 1, 0), [(np.sin(q) * .62, np.cos(q) * .78) for q in a] + [(.62, 0)], [A, A, B, A, B, B, B], 28, **look)
    skin.hull([rim(.78, .32, 10, -.22), rim(.62, .70, 10, -.22), rim(.2, .94, 10, -.22)])
    g.pivot = np.array([0, .62, .18])
    for s in (-1, 1): block(p, rng, skin, [(-.75, .3), (-.6, .82), (.25, .95), (.55, .62), (.58, .3)], *sorted((s * .62, s * .80)), A, .5, .16, lean=.05, scale=.02)
    p.rods([[-.3, .85, -.7]], [[-.3, 1.3, -.8]], .02, B, 6, rough=.4, metal=.6)
    b = g.guns
    b.rods([g.pivot + [-.62, 0, 0]], [g.pivot + [.62, 0, 0]], .12, B, 14, rough=.4, metal=.6)
    b.box(g.pivot + [0, 0, .28], (1.0, .46, .5), B, .06, rough=.5, metal=.5, fine=.1)
    b.skin.add([g.pivot + [x, y, z] for x in (-.5, .5) for y in (-.23, .23) for z in (.03, .53)])
    for x in (-.40, .40):
        for y in (-.16, .16):
            barrel(g, x, y, [(-.3, 0), (-.3, .11), (.9, .11), (.95, .065), (2.4, .05), (2.42, .08), (2.65, .08), (2.65, .045), (2.4, .03), (2.39, 0)], [B, A, B, B, C, B, C, C * .6, C * .4], 14, ((0, 1),), fine=.05)
            hoops(b, g.pivot + [x, y, 0], .085, (1.05, 1.3, 1.55), .08, A, 12)
    openness(g.house, 12, 1.5); openness(g.guns, 8, 1)
    return g
