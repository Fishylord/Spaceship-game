"""Victory I Star Destroyer, 900 m. Built by tools/models.ps1. Measured off pictures from straight above, below, ahead, behind and both sides, and shaped by hand from there."""
import bmesh
import numpy as np
from shape import *
import kit
from imperial import *
from kit import Face, cladding, clutter, fittings, unit
import turrets

seed(900)
K = .394                                                                # metres in a point of the pictures; the bow lies at 2440, the stern at 229
F = lambda q: (np.asarray(q, float) - 1297) * K                         # a place along the ship
H = lambda q: (700 - np.asarray(q, float)) * K                          # a height
PX = lambda plan: [(float(x) * K, float(F(f))) for f, x in plan]        # (along, half width) in points -> (x, f)

# ---- the planes of the hull

BOW, STERN, EDGE, KEEL_EDGE, RISE, FALL, LIP = 450.0, -421.0, 9.5, -8.0, .219, .222, 2.4
W = lambda f: 9.85 + .3867 * (BOW - np.asarray(f, float))               # half width, without the steps in the edge
top = lambda x, f: EDGE + RISE * (W(f) - np.abs(x))
bottom = lambda x, f: KEEL_EDGE - FALL * (W(f) - np.abs(x))
SLOPE = unit((0, 1, RISE * .3867))                                       # which way a deck of the hull faces, along the middle
OUTLINE = PX([(2440, 0), (2440, 25), (1922, 217), (1887, 178), (1572, 295), (1560, 352), (1185, 490)])                    # the edge ahead of the wings
INNER = PX([(1178, 425), (334, 705)])                                   # where the wings begin
REAR = F(380)                                                           # behind this the hull shows its edge again
BAY = (43., 144., 22.5, -12.)                                           # the hangar in the belly: from, to, half width, ceiling
RACKS = (60., 128., 10.4, 1.5)                                          # the room over it in which the fighters hang
BULB = (-158., 41., 17.)                                                # the reactor: middle, half width, how far it stands out
KEEL = [[(0, F(1105)), (14, F(1105)), (69, F(1060)), (0, F(1060))], [(0, F(1060)), (69, F(1060)), (63, F(950)), (0, F(950))], [(0, F(950)), (63, F(950)), (68, F(800)), (0, F(800))],
        [(0, F(800)), (68, F(800)), (56, F(590)), (0, F(590))], [(0, F(590)), (56, F(590)), (63, F(490)), (0, F(490))], [(0, F(490)), (63, F(490)), (181, STERN), (0, STERN)]]
GUNPLATE = PX([(525, 325), (935, 325), (935, 480), (525, 490)])
gun_up = lambda x, f: 1.6 + (np.asarray(f, float) + 303) * .014 + (193 - np.asarray(x, float)) * .042
CASING = PX([(1230, 0), (1230, 27), (1370, 27), (1395, 15), (1395, 0)])      # the house on the ridge that carries the foremost turret


def rim_x(f):
    """Half width of the hull plates at f: the edge, with its steps, or the root of the wing."""
    if f >= OUTLINE[-1][1]: q = np.array(OUTLINE); return float(np.interp(-f, -q[:, 1], q[:, 0]))
    if f <= REAR: return float(W(f))
    (x1, f1), (x0, f0) = INNER; return float(x1 + (x0 - x1) * (f1 - f) / (f1 - f0))


def ground(x, f):
    """Height of the upper hull with what lies on it."""
    x = abs(x); return float(top(x, f)) + (float(gun_up(x, f)) if within(GUNPLATE, x, f) else 0.0)


def under(x, f): x = abs(x); return float(bottom(x, f)) - (3.0 if any(within(q, x, f) for q in KEEL) else 0.0)


def hull(p, skin):
    for up in (1, -1):
        h = top if up > 0 else bottom
        for s in (1, -1):
            P = lambda x, f, lift=0.: (s * x, float(h(x, f)) + up * lift, f)
            cuts = sorted({f for _, f in OUTLINE} | {INNER[0][1], REAR, STERN} | set(map(float, F(np.array([2200, 1740, 1300, 800, 560])))) | ({RACKS[0], RACKS[1]} if up > 0 else {BAY[0], BAY[1]}), reverse=True)
            for f1, f0 in zip(cuts, cuts[1:]):
                hole = 45. if up > 0 and f1 <= -80 else BAY[2] if up < 0 and BAY[0] <= f0 and f1 <= BAY[1] else 0.
                x1, x0 = rim_x(f1), rim_x(f0) if f0 >= REAR + 1 or f1 <= REAR else rim_x(REAR + .01)
                p.quads(np.array([[P(hole, f0, -.25), P(x0, f0, -.25), P(max(x1, hole), f1, -.25), P(hole, f1, -.25)]]), GREY * .9, .8, outward=np.array([[0, up, 0.]]), rough=.7, metal=.2, fine=.8)
                free = 6.0 if f1 > F(1180) or f1 <= REAR + 1 else 0.
                y1, y0 = max(hole, x1 - free), max(hole, x0 - free)
                if f1 - f0 > 3 and y0 + y1 > 2 * hole + 5:
                    skin_plate(p, [P(hole, f0), P(y0, f0), P(y1, f1), P(hole, f1)], Y * up, big=56, small=9, busy=.7, spread=.032, clear=[q for q in spots(up) if f0 - 8 < q[0][2] < f1 + 8], scale=.8)
            edges = list(zip(OUTLINE, OUTLINE[1:])) + [((float(W(REAR)), REAR), (float(W(STERN)), STERN))]
            for a, b in edges:
                L = np.hypot(b[0] - a[0], b[1] - a[1])
                if L > 40: border(p, a, b, s, h, up, 6.0)
                lip(p, a, b, s, h, up, LIP, 13 if L > 40 else 0)
            # Solid bodies: the core, and the plates that reach out over the trench.
            flip = lambda x, f, t: float(h(x, f)) - up * t
            for f1, f0 in zip(cuts, cuts[1:]):
                x1, x0 = rim_x(f1), rim_x(f0) if f0 >= REAR + 1 or f1 <= REAR else rim_x(REAR + .01)
                back = 11. if f1 > F(1180) or f1 <= REAR + 1 else 3.
                hole = BAY[2] + 5 if up < 0 and BAY[0] <= f0 and f1 <= BAY[1] else RACKS[2] + 1 if up > 0 and RACKS[0] <= f0 and f1 <= RACKS[1] else 0.
                i1, i0 = max(hole, min(x1, float(W(f1)) - 4) - back), max(hole, min(x0, float(W(f0)) - 4) - back)
                g0 = f0 if f0 > STERN + 1 else -392.
                if f0 < 425: slab(skin, [(hole, g0), (i0, g0), (i1, min(f1, 430)), (hole, min(f1, 430))], s, h, level(0.))
                if back > 5 or f0 <= STERN + 1: slab(skin, [(max(0, i0 - 1), f0), (x0, f0), (x1, f1), (max(0, i1 - 1), f1)], s, h, lambda x, f: flip(x, f, LIP))
                if f0 <= STERN + 1: slab(skin, [(0, STERN), (x0, STERN), (float(W(-392)), -392), (0, -392)], s, h, lambda x, f: flip(x, f, 5))
                if hole == RACKS[2] + 1: slab(skin, [(0, f0), (hole, f0), (hole, f1), (0, f1)], s, h, level(RACKS[3] + 1))
            stern_edge(p, s, h, up)


def spots(up): return [((s * x, float((top if up > 0 else bottom)(x, f)), f), r) for kind, x, f, u, _, r, where in GUNS if u == up and where == "hull" for s in (1, -1)]


def stern_edge(p, s, h, up):
    """The frame round the open stern: thick plates in layers, and clamps that hold them."""
    P = lambda x, f, t=0.: np.array([s * x, float(h(x, f)) + up * t, f], float)
    wide = float(W(STERN)) - 1
    for x0, x1 in runs(wide, 22, 60, .3):
        for out, inside, t0, t1, tone in ((rng.uniform(1, 2.6), 9, .1, .9, PALE), (0, 9, -9.4, -.2, HULL), (rng.uniform(.4, 1.4), 7, -4, -2.6, PALE), (rng.uniform(.4, 1.8), 7, -8.6, -7.4, PALE)):
            thin = min(1.0, (wide + 8 - (x0 + x1) / 2) / 40)
            q = [(x0, STERN - out), (x1, STERN - out), (x1, STERN + inside), (x0, STERN + inside)]; T, B = [P(*z, t1 * thin if t1 < 0 else t1) for z in q], [P(*z, t0 * thin if t0 < 0 else t0) for z in q]
            shade = kit.tones(rng, 1, tone, .035); m = sum(T + B) / 8
            p.quads(np.array([T, B] + [[T[i], T[(i + 1) % 4], B[(i + 1) % 4], B[i]] for i in range(4)]), shade, .9, outward=np.array([sum(T) / 4 - m, sum(B) / 4 - m] + [(T[i] + T[(i + 1) % 4] + B[i] + B[(i + 1) % 4]) / 4 - m for i in range(4)]), rough=.6, metal=.16, fine=.8)
    n = unit((s * RISE, up, 0)); d = unit(np.cross(n, Z))
    for x in np.arange(26, wide - 14, 46.):                                # clamps
        for q in (-2.4, 2.4):
            c = P(x + q, STERN + 4, 1.4); p.boxes(c[None], [[1.0, .8, 5.0]], d, n, Z, GREY, .6, rough=.55, metal=.3, fine=.5); p.boxes((c - Z * 7 - n * 4)[None], [[.8, 5.4, .8]], d, n, Z, GREY, .6, rough=.55, metal=.3, fine=.5)
            p.rods([c - Z * 7.6 + n], [c - Z * 7.6 - n * 9], .45, STEEL, 8, rough=.5, metal=.5)


# ---- small structures on the hull, at the places they have in the pictures

def fixture(p, x, f, kind, wide, long, up=1, turn=0., base=None, tall=1.0):
    """One of the larger pieces of gear that lie on the plates. wide, long: its half sizes across and along the ship; turn: degrees."""
    y = (base or (ground if up > 0 else under))(x, f); s = np.sign(x) or 1
    n = unit((s * (RISE if up > 0 else FALL), up, up * .085)); a = unit(np.cross(n, Z)); a = a if a[0] > 0 else -a; b = unit(np.cross(a, n)); b = b if b[2] > 0 else -b
    t = np.radians(turn) * s; a, b = a * np.cos(t) + b * np.sin(t), b * np.cos(t) - a * np.sin(t)
    c = np.array([x, y, f], float); look = dict(rough=.58, metal=.25, fine=.6)
    at = lambda u, v, h=0.: c + a * np.reshape(u, (-1, 1)) + b * np.reshape(v, (-1, 1)) + n * np.reshape(h, (-1, 1))
    if kind == "casing":                                                  # a long ribbed housing with a box at one end
        h = 1.9 * tall
        p.boxes(at(0, 0, h / 2), [[wide, h / 2 + .3, long]], a, n, b, HULL, .5, **look); p.boxes(at(0, 0, h + .3), [[wide * .6, .4, long * .94]], a, n, b, PALE, .7, **look)
        v = np.arange(-long * .9, long * .9, 1.5); p.boxes(at(0, v, h + .2), [[wide * .9, .35, .3]], a, n, b, GREY, .7, **look)
        for q in (-1, 1): p.rods(at(q * wide * 1.12, -long * .9, .8), at(q * wide * 1.12, long * .9, .8), .42, STEEL, 10, rough=.5, metal=.45, fine=.4)
        p.boxes(at(wide * .2, long * 1.05, h * .7), [[wide * .9, h * .7, 1.7]], a, n, b, PALE, .6, **look); p.boxes(at(0, -long * 1.05, h * .5), [[wide * 1.2, h * .5, 1.0]], a, n, b, GREY, .6, **look)
        clutter(p, rng, at(rng.uniform(-wide, wide, 8), rng.uniform(-long, long, 8), h + .4), a, n, b, rng.uniform(.25, .7, (8, 2)), rng.uniform(.4, 1.3, 8), STEEL, longest=2)
    elif kind == "grille":                                                # louvres in a frame
        p.boxes(at(0, 0, .25), [[wide, .3, long]], a, n, b, DARK * 1.3, .5, rough=.6, metal=.4)
        for q in (-1, 1): p.boxes(at(q * wide, 0, .6), [[.4, .6, long + .4]], a, n, b, PALE, .7, **look); p.boxes(at(0, q * long, .6), [[wide, .6, .4]], a, n, b, PALE, .7, **look)
        v = np.arange(-long + 1, long - .6, 1.25); p.boxes(at(0, v, .65), [[wide - .5, .4, .32]], a, n, b, GREY, .6, **look)
    elif kind == "box":                                                   # an open frame with machinery and two pipes
        for q in (-1, 1): p.boxes(at(q * wide, 0, .7), [[.55, .7, long + .5]], a, n, b, PALE, .7, **look); p.boxes(at(0, q * long, .7), [[wide, .7, .55]], a, n, b, PALE, .7, **look)
        k = int(wide * long * .8); clutter(p, rng, at(rng.uniform(-wide, wide, k) * .8, rng.uniform(-long, long, k) * .8, .1), a, n, b, rng.uniform(.3, 1.2, (k, 2)), rng.uniform(.4, 1.8, k), GREY, longest=3)
        p.boxes(at(0, 0, .8), [[wide * .38, .9, long * .3]], a, n, b, HULL, .6, **look)
    elif kind == "pad":                                                   # a plain plate with cut corners and bolts
        e = [(-1, -.5), (-.6, -1), (.7, -1), (1, -.7), (1, .7), (.7, 1), (-.7, 1), (-1, .7)]
        p.plates([at(np.array([q[0] for q in e]) * wide, np.array([q[1] for q in e]) * long, .1)], n, .9, PALE, rough=.58, metal=.16, fine=.8)
        p.rods(at(np.array([q[0] for q in e]) * wide * .8, np.array([q[1] for q in e]) * long * .8, .9), at(np.array([q[0] for q in e]) * wide * .8, np.array([q[1] for q in e]) * long * .8, 1.25), .35, STEEL, 8, rough=.5, metal=.4)
        clutter(p, rng, at(rng.uniform(-.4, .4, 5) * wide, rng.uniform(-.4, .4, 5) * long, 1.), a, n, b, rng.uniform(.3, .8, (5, 2)), rng.uniform(.2, .6, 5), GREY, longest=2)
    elif kind == "drum":                                                  # a round housing with an arm
        r = wide; p.turned(at(0, 0, -.3)[0], n, np.array([(0, 1), (.35, 1), (.42, .84), (.62, .82), (.7, .5), (.55, .44), (.55, .2), (.8, .16), (.8, 0)]) * r, [HULL, PALE, HULL, PALE, STEEL, DARK, PALE, STEEL], 28, rough=.5, metal=.28, fine=.5)
        p.rods(at(0, r * .8, r * .3), at(0, long * 2, r * .3), r * .3, PALE, 14, rough=.5, metal=.3, fine=.4); p.boxes(at(0, long * 2, r * .3), [[r * .6, r * .4, r * .5]], a, n, b, HULL, .6, **look)
    elif kind == "bracket":                                               # clamps in a row with a beam between them
        for v in (-long, long): p.boxes(at(0, v, .9), [[wide, 1.0, 1.1]], a, n, b, GREY, .6, **look); p.rods(at(-wide * .7, v, 1.8), at(wide * .7, v, 1.8), .6, PALE, 12, rough=.5, metal=.35, fine=.4)
        p.boxes(at(0, 0, .8), [[wide * .5, .6, long]], a, n, b, HULL, .6, **look)
        for q in (-.7, .7): p.rods(at(wide * q, -long, 1.0), at(wide * q, long, 1.0), .28, STEEL, 8, rough=.5, metal=.5)
    elif kind == "ladder":                                                # bars across, one after the other
        v = np.linspace(-long, long, max(4, int(long / 3.4))); p.boxes(at(0, v, .6), [[wide, .6, .55]], a, n, b, kit.tones(rng, len(v), PALE, .05), .7, **look)
        for q in (-1, 1): p.boxes(at(q * wide, v, .8), [[.7, .9, .9]], a, n, b, GREY, .6, **look)
    elif kind == "launcher":                                              # two rails with a sledge
        for q in (-1, 1): p.boxes(at(q * wide, 0, .8), [[.5, .9, long]], a, n, b, HULL, .6, **look); p.boxes(at(q * wide, 0, 1.8), [[.9, .2, long]], a, n, b, PALE, .7, **look)
        v = np.linspace(-long, long, 7); p.boxes(at(0, v, .5), [[wide, .4, .5]], a, n, b, GREY, .6, **look); p.boxes(at(0, -long * .5, 1.4), [[wide * .7, .9, long * .22]], a, n, b, STEEL, .6, **look)


# ---- walls that lean back: a flat face, and things to put on it

class Lean:
    """A leaning wall: foot from a to b, top above. place(s, t, o): s metres from its middle towards b, t metres from its middle up the slope, o out of it."""
    def __init__(self, p, corners, out, tone=HULL, big=20, small=5, busy=1.0, lights=.6, clear=()):
        q = np.asarray(corners, float); self.f = armour(p, q, out, .42, busy, big, small, tone, along=q[1] - q[0], lights=lights, clear=clear); self.p = p
        self.d, self.n = self.f.x, self.f.n; self.u = self.f.z * (np.sign(self.f.z[1]) or 1); self.long = np.linalg.norm(q[1] - q[0]); self.tall = np.linalg.norm((q[2] + q[3] - q[0] - q[1]) / 2)
    def at(self, s, t, o=0.): return self.f.o + self.d * np.reshape(s, (-1, 1)) + self.u * np.reshape(t, (-1, 1)) + self.n * np.reshape(o, (-1, 1))
    def case(self, s, t, w, h, d, tone=HULL):
        """A closed casing with a plate on it."""
        look = dict(rough=.6, metal=.2, fine=.7)
        self.p.boxes(self.at(s, t, d / 2), [[w, d / 2 + .3, h]], self.d, self.n, self.u, tone, .5, **look); self.p.boxes(self.at(s, t, d + .2), [[w * .78, .25, h * .78]], self.d, self.n, self.u, PALE, .7, **look)
        self.p.boxes(self.at(s, t + h * .1, d + .5), [[w * .45, .2, h * .3]], self.d, self.n, self.u, HULL, .7, **look); clutter(self.p, rng, self.at(s + rng.uniform(-w, w, 5) * .7, t + rng.uniform(-h, h, 5) * .7, d + .4), self.d, self.n, self.u, rng.uniform(.15, .5, (5, 2)), rng.uniform(.2, .6, 5), GREY, longest=1.4)
    def louvre(self, s, t, w, h, d=1.2):
        look = dict(rough=.6, metal=.25, fine=.5); self.p.boxes(self.at(s, t, d / 2), [[w, d / 2 + .3, h]], self.d, self.n, self.u, GREY, .5, **look)
        k = np.arange(-w + .6, w - .4, 1.0); self.p.boxes(self.at(s + k, t, d + .3), [[.24, .35, h * .86]], self.d, self.n, self.u, DARK * 1.7, .6, **look)
        for q in (-1, 1): self.p.boxes(self.at(s, t + q * h, d + .2), [[w, .5, .35]], self.d, self.n, self.u, PALE, .7, **look)
    def tank(self, s, t, long, r, tone=PALE):
        o = r * .75; self.p.rods(self.at(s - long, t, o), self.at(s + long, t, o), r, tone, 20, rough=.5, metal=.28, fine=.6)
        self.p.rods(self.at(s - long - r * .3, t, o), self.at(s + long + r * .3, t, o), r * .72, HULL, 16, rough=.5, metal=.35, fine=.4)
        for q in np.linspace(-.8, .8, max(3, int(long / 2))): self.p.rods(self.at(s + long * q - .25, t, o), self.at(s + long * q + .25, t, o), r * 1.07, STEEL, 20, rough=.5, metal=.45, fine=.4)
    def ring(self, s, t, r):
        self.p.turned(self.at(s, t, 0)[0], self.n, np.array([(0, 1), (.3, 1), (.4, .92), (.4, .8), (.12, .74), (.12, .4), (.25, .36), (.25, 0)]) * r, [PALE, PALE, HULL, STEEL, GREY, HULL, GREY], 32, rough=.5, metal=.25, fine=.5)
    def fin(self, s, h=None):
        """A three-cornered buttress."""
        h = h or self.tall / 2; self.p.wedges(self.at(s, -self.tall / 2 + h * .8, h * .45), [[.5, h * .5, h * .8]], self.d, self.n, self.u, PALE, .5, rough=.6, metal=.18, fine=.6)
    def lamps(self, s0, s1, t, tone=None, step=1.5, size=.42):
        s = np.arange(min(s0, s1) + .5, max(s0, s1), step); s = s[rng.random(len(s)) < .9]
        if len(s) == 0: return
        self.p.boxes(self.at((s0 + s1) / 2, t, .3), [[abs(s1 - s0) / 2 + .5, .3, .75]], self.d, self.n, self.u, DARK * 1.3, .6, rough=.6, metal=.3); lit(self.p, self.at(s, t, .64), self.d, self.n, self.u, size, size * .72, 1.0, mood(1, .8)[0] if tone is None else tone)
    def mess(self, s0, s1, t0, t1, k, tall=(.4, 2.2)):
        clutter(self.p, rng, self.at(rng.uniform(s0, s1, k), rng.uniform(t0, t1, k), .2), self.d, self.n, self.u, np.exp(rng.normal(-.2, .45, (k, 2))), rng.uniform(*tall, k), GREY, longest=4)

    def frame(self, w=.9, tone=HULL):
        """A border round the wall, so that what stands on it seems let in."""
        look = dict(rough=.6, metal=.16, fine=.7); f = self.f; q = f.poly; m = q.mean(0)
        for a, b in zip(q, np.roll(q, -1, 0)):
            e = b - a; L = np.linalg.norm(e); e = e / L; i = np.array([-e[1], e[0]]); i = i * np.sign(i @ (m - a)); c = (a + b) / 2 + i * w; d = f.x * e[0] + f.z * e[1]
            self.p.boxes(f.at(c[None], .55), [[L / 2, .8, w]], d, self.n, np.cross(d, self.n), tone * rng.uniform(.98, 1.03), .7, **look)
    def tray(self, s, t, w, h):
        """A deep frame with cut corners, dark inside."""
        c = min(w, h) * .45; q = np.array([(-w + c, -h), (w - c, -h), (w, -h + c), (w, h - c), (w - c, h), (-w + c, h), (-w, h - c), (-w, -h + c)]); look = dict(rough=.55, metal=.25, fine=.5)
        self.p.plates([self.at(s + q[:, 0], t + q[:, 1], .1)], self.n, .3, DARK * 1.4, rough=.6, metal=.3)
        for a, b in zip(q, np.roll(q, -1, 0)): e = b - a; L = np.linalg.norm(e); e = e / L; m = (a + b) / 2; d = self.d * e[0] + self.u * e[1]; self.p.boxes(self.at(s + m[0], t + m[1], .9), [[L / 2 + .2, 1.0, .42]], d, self.n, np.cross(d, self.n), PALE, .6, **look)
        k = 5; self.p.boxes(self.at(s + rng.uniform(-w, w, k) * .6, t + rng.uniform(-h, h, k) * .5, .6), np.stack([rng.uniform(.3, w * .4, k), np.full(k, .5), rng.uniform(.3, h * .4, k)], 1), self.d, self.n, self.u, GREY, .6, **look)
    def ribs(self, s, t, w, h):
        """Bent ribs side by side over two rails."""
        look = dict(rough=.55, metal=.25, fine=.5); k = np.arange(-w + .8, w - .5, 1.9)
        self.p.boxes(self.at(s, t, .3), [[w, .4, h]], self.d, self.n, self.u, HULL, .6, **look); self.p.boxes(self.at(s + k, t + h * .1, 1.0), [[.3, .9, h * .8]], self.d, self.n, self.u, PALE, .5, **look); self.p.boxes(self.at(s + k, t - h * .75, 1.4), [[.55, 1.4, h * .2]], self.d, self.n, self.u, HULL, .6, **look)
        for q in (-.95, .85): self.p.rods(self.at(s - w, t + h * q, 1.5), self.at(s + w, t + h * q, 1.5), .4, STEEL, 10, rough=.5, metal=.4, fine=.4)
    def pump(self, s, t, r):
        """A block with a round housing on it and a pipe to each side."""
        look = dict(rough=.55, metal=.25, fine=.6); self.p.boxes(self.at(s, t, r * .5), [[r * 1.15, r * .6, r]], self.d, self.n, self.u, HULL, .5, **look); self.p.boxes(self.at(s, t - r * .9, r * .4), [[r * 1.5, r * .45, r * .35]], self.d, self.n, self.u, GREY, .6, **look)
        self.p.turned(self.at(s, t + r * .15, r * 1.05)[0], self.n, np.array([(0, .8), (.25, .8), (.34, .68), (.34, .5), (.6, .46), (.66, .36), (.5, .26), (.5, 0)]) * r, [PALE, PALE, HULL, STEEL, PALE, STEEL, DARK], 26, rough=.5, metal=.3, fine=.5)
        for q in (-1, 1): self.p.rods(self.at(s + q * r, t + r * .3, r * .5), self.at(s + q * r * 2.0, t + r * .3, r * .5), r * .22, STEEL, 12, rough=.5, metal=.4, fine=.4)
    def blocks(self, s, t, w, h):
        """Boxes of different depths, close together."""
        x = -w
        while x < w - .8:
            a = min(rng.uniform(1.2, 3.2), (w - x) / 2); d = rng.uniform(1.2, 3.4); v = rng.uniform(.6, 1.0); y = t + rng.choice([-1, 1]) * h * (1 - v); look = dict(rough=.58, metal=.22, fine=.6)
            self.p.boxes(self.at(s + x + a, y, d / 2), [[a * .93, d / 2 + .3, h * v]], self.d, self.n, self.u, HULL * rng.uniform(.94, 1.05), .5, **look); self.p.boxes(self.at(s + x + a, y + h * v * .1, d + .2), [[a * .68, .25, h * v * .6]], self.d, self.n, self.u, PALE, .7, **look)
            if rng.random() < .4: self.p.rods(self.at(s + x + a, y - h * v * .8, d + .5), self.at(s + x + a, y + h * v * .8, d + .5), .3, STEEL, 8, rough=.5, metal=.45, fine=.3)
            x += 2 * a + .25
    def works(self, s0, s1, lights=1.0, kinds=None, bottom=0., crowd=1.0):
        """Fills the wall from s0 to s1 with machinery that stands out of it: tanks, blocks, trays, ribs and pumps, with pipes and rows of lamps between."""
        kinds = kinds or dict(tank=.28, blocks=.34, tray=.12, ribs=.07, pump=.14, louvre=.05); name = list(kinds); part = np.array(list(kinds.values())) / sum(kinds.values()); h = self.tall / 2 - 1.3; last = None
        for q in rng.uniform(-.8, .8, 3): self.p.rods(self.at(s0 + .5, h * q, .7), self.at(s1 - .5, h * q, .7), rng.uniform(.25, .5), kit.tones(rng, 1, PALE, .06), 10, rough=.5, metal=.35, fine=.4)
        self.mess(s0 + 1, s1 - 1, -h, h, int((s1 - s0) * h * .2 * crowd), (.5, 2.4)); s = s0 + .6
        while s1 - s > 2.4:
            k = name[rng.choice(len(name), p=part)]
            if k == last: k = name[rng.choice(len(name), p=part)]
            last = k; w = min({"tank": rng.uniform(4.5, 7.5), "blocks": rng.uniform(4, 8), "tray": rng.uniform(2, 3), "ribs": rng.uniform(5, 9), "pump": rng.uniform(2.8, 4), "louvre": rng.uniform(2, 3.4)}[k], (s1 - s) / 2); c = s + w; v = h * rng.uniform(.62, .8); t = rng.choice([-1, 1]) * (h - v) * .9
            if k == "tank": r = min(h * .42, 3.4); self.tank(c, h * .35, max(w - r * .4, 1.5), r, PALE); self.blocks(c, -h * .62, w * .9, h * .32)
            elif k == "blocks": self.blocks(c, t, w, v)
            elif k == "tray": self.tray(c, t, w * .9, min(v, w * .8)); self.blocks(c, -np.sign(t or 1) * h * .75, w * .8, h * .2)
            elif k == "ribs": self.ribs(c, t, w * .92, v)
            elif k == "pump": self.pump(c, t * .5, min(w * .72, v))
            else: self.louvre(c, t, w * .9, v, 1.6)
            if rng.random() < .55 * lights and w > 2.5: self.lamps(c - w * .7, c + w * .7, -np.sign(t or 1) * h * .93)
            s += 2 * w + .5


def frustum(p, skin, foot, crown, low, high, s, zones, bare=(), tone=HULL, busy=1.0, roof=None, lights=.6, big=20, small=5):
    """A house with leaning sides on one half of the ship. foot, crown: outlines with the same number of corners, front to back; low, high: heights as functions of (x, f). Returns its walls, None where there is none."""
    A = [np.array([s * x, float(low(x, f)), f]) for x, f in foot]; B = [np.array([s * x, float(high(x, f)), f]) for x, f in crown]; m = sum(A + B) / (2 * len(A)); walls = []
    m[0] = 0
    for i in range(len(A) - 1):
        if i in bare: walls.append(None); continue
        out = (A[i] + A[i + 1] + B[i] + B[i + 1]) / 4 - m; out[1] = 1
        walls.append(Lean(p, [A[i], A[i + 1], B[i + 1], B[i]], out, tone, big, small, busy, lights))
        e = unit(B[i + 1] - B[i]); w = walls[-1]
        if np.linalg.norm(B[i + 1] - B[i]) > 2: p.boxes(((B[i] + B[i + 1]) / 2)[None], [[np.linalg.norm(B[i + 1] - B[i]) / 2, .35, .7]], e, unit(w.n + Y), np.cross(e, unit(w.n + Y)), PALE, .8, rough=.6, metal=.15, fine=.7)
    (roof or (lambda q: skin_plate(p, q, Y, HULL, 24, 7, 1.6, .05, scale=.7)))(B)
    skin.add([(q[0], q[1] - 2, q[2]) for q in A] + [tuple(q) for q in B], zones)
    return walls


def strip(p, a, b, s, low, high, deep, lights=1.0, tier=4.6, kinds=None, crown=False, trench=False):
    """A gallery from plan point a to b on the starboard side, front to back, or its mirror image. low, high: functions of (x, f)."""
    lo, hi = (float(low(*a)), float(low(*b))), (float(high(*a)), float(high(*b)))
    if s < 0: a, b, lo, hi = (-b[0], b[1]), (-a[0], a[1]), lo[::-1], hi[::-1]
    if trench: trench_wall(p, a, b, lo, hi, deep, lights, 1.2, .95)
    else: gallery(p, a, b, lo, hi, deep, lights, tier, kinds, crown=crown)


# ---- the slit along the edge, and the bow

def edge(p, skin):
    """The slit between the two halves of the hull ahead of the wings and behind them. In the notch its machinery stands in the open."""
    up, low = (lambda x, f: float(top(W(f) - 3, f)) - LIP + .3), (lambda x, f: float(bottom(W(f) - 3, f)) + LIP - .3)
    for s in (1, -1):
        for q1, q0, back, deep in ((2385, 2160, 12, 10), (2160, 1922, 12, 10), (1922, 1887, 30, 12), (1887, 1572, 40, 15), (1572, 1560, 30, 10), (1560, 1380, 15, 11), (1380, 1183, 15, 11), (380, 229, 13, 10)):
            f1, f0 = float(F(q1)), float(F(q0)); g1, g0 = (min(back, float(W(f1)) - 2), min(back, float(W(f0)) - 2)); a, b = (float(W(f1)) - g1, f1), (float(W(f0)) - g0, f0)
            strip(p, a, b, s, low, lambda x, f: up(x, f), deep, 1.0, trench=True)
            slab(skin, [(a[0] - 1, f1), (a[0] + deep * .5, f1), (b[0] + deep * .5, f0), (b[0] - 1, f0)], s, level(-6.), level(7.))
        for q in (1905, 1566):                                              # what stands in the corners of the notch
            f = float(F(q)); c = np.array([s * (float(W(f)) - 17), 1.0, f]); ball_turret(p, skin, c, 4.4, (s, 0, .2 if q < 1700 else -.2)); p.box(c - X * s * 7, (6, 10, 9), GREY, .6, rough=.6, metal=.25, fine=.7)


def bow(p, skin):
    """The blunt bow: a lintel from drum to drum, a tall plate with bolts in the middle, dark recesses with a round tank beside it, and on each side a great casing with a hub. Three turrets stand on drums."""
    look = dict(rough=.58, metal=.22, fine=.7)
    p.box((0, 1.3, 430), (12, 17, 24), GREY * .7, 0, rough=.7, metal=.35, fine=.7)
    at = lambda x, y, z: np.array([x, y, z], float)
    for y, x, z, d, tone in ((8.6, 13.6, 443.0, 5.0, HULL), (7.4, 14.6, 444.0, 5.6, PALE), (-7.6, 9.0, 445.0, 6.0, PALE), (-8.8, 7.4, 445.6, 5.6, HULL)): p.boxes([[0, y, z]], [[x, .6, d]], X, Y, Z, tone, .7, **look)      # the lintel and the sill
    for s in (1, -1):
        p.boxes([[s * 4.6, 9.7, 445.4]], [[3.9, .7, 1.8]], X, unit((0, 1, .25)), unit((0, -.25, 1)), PALE, .7, **look); p.boxes([[s * 4.8, 8.0, 449.3]], [[4.6, .45, .5]], X, Y, Z, GREY, .7, **look)       # ribbed boxes on it
        k = np.arange(-4.2, 4.3, .85); p.boxes(np.stack([s * 4.8 + k, np.full(len(k), 8.0), np.full(len(k), 449.9)], 1), [[.14, .5, .2]], X, Y, Z, HULL, .7, **look); p.boxes(np.stack([s * 4.6 + k * .8, np.full(len(k), 10.2), np.full(len(k), 446.2)], 1), [[.18, .16, .7]], X, Y, Z, GREY, .7, **look)
        # Plates with bolts: two on each side of the middle.
        for y in (1.2, -4.4): p.turned(at(s * 5.4, y, 448.6), unit((s * .5, 0, 1)), [(0, 1.0), (1.2, 1.0), (1.25, .7), (2.0, .7), (2.2, .5), (2.2, 0)], [PALE, STEEL, HULL, PALE, STEEL], 18, rough=.5, metal=.35, fine=.4)
        p.boxes([[s * 5.6, -1.7, 448.0]], [[.7, 4.8, 1.8]], X, Y, Z, PALE, .6, **look)
        # The recess: a round tank, slats under it, and bars.
        p.turned(at(s * 9.2, -.8, 440), unit((s * .35, 0, 1)), np.array([(0, 1), (2.0, 1), (2.15, .9), (2.3, .9), (2.4, .6), (2.4, 0)]) * [1, 2.9], [HULL, STEEL, PALE, HULL, PALE], 28, rough=.5, metal=.28, fine=.5)
        for y in np.arange(-6.6, -3.8, .8): p.boxes([[s * 9.0, y, 442.6]], [[3.2, .22, 1.6]], X, Y, Z, GREY, .6, **look)
        p.boxes([[s * 9.4, 4.6, 440]], [[3.6, 1.6, 1.0]], X, Y, Z, GREY, .5, **look); k = 26; clutter(p, rng, np.stack([s * rng.uniform(6.2, 12, k), rng.uniform(-6, 7, k), np.full(k, 439.)], 1), X, Z, Y, rng.uniform(.3, 1.1, (k, 2)), rng.uniform(.6, 3, k), GREY, longest=3)
        # Along the side: a bundle of ribs, two coils, and the great casing with its hub, bent plates over and under all of it.
        e, o = unit((s * .3867, 0, -1)), unit((s, 0, .3867)); S = lambda f, y, d=0.: at(s * (float(W(f)) - 3.4), y, f) + o * d
        p.boxes(S(436, 1.6)[None], [[2.0, 1.6, 5.2]], e, o, Y, HULL, .5, **look); k = np.arange(-1.6, 1.7, .8); p.boxes(S(436, 1.6, 1.9) + e * k[:, None], [[.22, .5, 5.0]], e, o, Y, PALE, .6, **look)
        for y in (4.4, .6): p.turned(S(430.5, y - 1.5, -.6), Y, [(0, 2.7), (.45, 2.7), (.5, 1.9), (1.1, 1.9), (1.15, 2.7), (1.6, 2.7), (1.65, 1.9), (2.3, 1.9), (2.35, 2.7), (2.8, 2.7), (2.8, 0)], [PALE, STEEL, GREY, STEEL, PALE, STEEL, GREY, STEEL, PALE, HULL], 28, rough=.5, metal=.35, fine=.4)
        p.boxes(S(431, -3.6, .8)[None], [[4.0, 1.2, 1.5]], e, o, Y, PALE, .6, **look)
        for y in (7.0, -6.6): p.boxes(S(428, y, .2)[None], [[7.5, 3.2, .7]], e, o, Y, PALE, .7, **look)
        c = S(418.5, .4, .4); p.boxes(c[None], [[6.0, 3.4, 7.4]], e, o, Y, HULL, .6, **look); c = S(415.6, .8, 3.9); p.boxes(c[None], [[3.6, .7, 8.0]], e, o, Y, PALE, .7, **look); p.boxes(S(414.6, -6.4, 4.4)[None], [[5.0, .8, 1.5]], e, o, Y, PALE, .7, **look)
        p.turned(S(413.4, 5.6, 4.4), o, [(0, 2.1), (.9, 2.1), (1.1, 1.7), (.8, 1.2), (.8, .75), (0, .7), (0, 0)], [PALE, PALE, HULL, STEEL, PALE, DARK], 28, rough=.5, metal=.28, fine=.5)
        for f, y, r in ((416.8, -3.4, .9), (412.6, -6.2, .9), (417.2, -6.4, .7)): p.turned(S(f, y, 4.6), o, [(0, r), (.7, r), (.75, r * .6), (1.4, r * .6), (1.4, 0)], [PALE, STEEL, PALE, STEEL], 16, rough=.5, metal=.35, fine=.3)
        # Behind it: a clamp in the shape of a triangle, a tank on blocks, and a cage.
        a_, b_, c_ = S(408.6, 5.4, 2.4), S(408.2, .6, 2.4), S(403.4, 3.2, 2.4); p.rods([a_, b_, c_], [c_, c_, a_ * .5 + b_ * .5], .8, PALE, 12, rough=.5, metal=.25, fine=.4); p.turned(c_, o, [(-.4, 1.6), (.7, 1.6), (.8, 1.0), (.4, .7), (.4, 0)], [PALE, PALE, HULL, STEEL], 22, rough=.5, metal=.3)
        p.rods([S(410, -1.4, .8)], [S(399, -1.4, .8)], 2.7, PALE, 26, rough=.5, metal=.25, fine=.6); p.rods([S(411, -1.4, .8)], [S(398, -1.4, .8)], 2.0, HULL, 20, rough=.5, metal=.3, fine=.5)
        for f in (408, 403): p.boxes(S(f, -5.2, 1.4)[None], [[2.0, 1.6, 1.7]], e, o, Y, HULL, .6, **look)
        p.boxes(S(394, .2, .2)[None], [[3.2, 1.2, 6.4]], e, o, Y, GREY, .5, **look)
        for v in (-3, 3): p.boxes(S(394 + v, .2, 1.6)[None], [[.5, 1.8, 6.6]], e, o, Y, PALE, .7, **look)
        for y in (-5, 0, 5): p.boxes(S(394, y, 1.8)[None], [[3.4, .5, .4]], e, o, Y, PALE, .7, **look)
        k = 40; f = rng.uniform(392, 440, k); clutter(p, rng, np.array([S(a, b, .2) for a, b in zip(f, rng.uniform(-7, 7, k))]), e, o, Y, rng.uniform(.3, 1.0, (k, 2)), rng.uniform(.6, 2.6, k), GREY, longest=3)
        # A strut with an antenna, forward and down.
        a_, b_ = at(s * 7.6, 5.0, 443), at(s * 9.4, 1.4, 457); d = unit(b_ - a_); n = unit(np.cross(d, X)); n = n * np.sign(n[1])
        for q in (-.55, .55): p.boxes(((a_ + b_) / 2 + n * q)[None], [[.4, .22, 7.2]], X, n, d, PALE, .7, **look)
        p.boxes((a_ + d * 6)[None], [[.8, .9, 2.0]], X, n, d, HULL, .6, **look); p.rods([b_], [b_ + d * 9], .22, STEEL, 8, rough=.45, metal=.5); p.rods([b_ + d * 9], [b_ + d * 15], .1, STEEL, 6, rough=.45, metal=.5)
    p.box((0, -2.4, 447.4), (10.4, 9.6, 3.0), HULL, .5, **look); p.box((0, -2.4, 449.0), (7.6, 8.4, .6), PALE, .6, **look); p.box((0, 5.0, 447.0), (4.2, 4.6, 5.4), HULL, .6, **look); p.box((0, 5.2, 449.9), (2.8, 3.0, .5), PALE, .6, **look)
    for x, y, w, h in ((-1.7, .4, 1.0, 1.3), (1.6, -1.0, .45, 1.5), (0, -5.4, 1.8, .45), (2.2, -4.4, .9, .9), (-2.4, -3.6, .9, 1.0)): p.boxes([[x, y, 449.4]], [[w, .35, h]], X, Z, Y, HULL, .7, **look); p.boxes([[x, y, 449.75]], [[w * .6, .2, h * .7]], X, Z, Y, GREY, .7, **look)
    p.boxes([[0, -2.4, 449.4]], [[.12, .3, 4.0]], X, Z, Y, DARK * 1.6, .6, **look); lit(p, [[x, 7.2, 450.0] for x in (-6.4, -5.6, 5.6, 6.4)], X, Z, Y, .28, .2, 1, WHITE)
    for x, up in ((9.85, 1), (-9.85, 1), (0, -1)):                           # drums: a neck that opens to a wide smooth dish
        y = 9.0 if up > 0 else -8.6; c = np.array([x, y, float(F(2427 if up > 0 else 2435))])
        p.turned(c - Y * up * 5, Y * up, [(0, 5.7), (3.2, 5.6), (3.8, 5.8), (4.4, 6.6), (4.8, 7.7), (5.1, 8.0), (6.3, 7.7), (6.9, 7.8), (7.1, 7.5), (6.7, 7.1), (6.7, 4.6), (7.2, 4.4), (7.2, 0)], [HULL, HULL, GREY, PALE, PALE, PALE, PALE, PALE, HULL, GREY, STEEL, GREY], 48, rough=.55, metal=.2, fine=.7)
        skin.hull([[(c[0] + 7.4 * np.cos(q), c[1] + up * t, c[2] + 7.4 * np.sin(q)) for q in np.arange(8) * np.pi / 4] for t in (-4, 1.9)], ["bow_head"])
    skin.add([(x, y, f) for x in (-9, 9) for y in (-6.5, 9) for f in (425, 449)], ["bow_head"])


# ---- the wings with the missile tubes

A0 = np.array([920 * K, float(F(415))]); LONG = unit((-255., 695.)); INN = np.array([-LONG[1], LONG[0]])      # the rear outer corner, the way along the outer edge to the front, and inwards, as (x, f)
G = lambda u, v: A0 + LONG * u + INN * v
PITCH, VH, VT, U0, U1 = .150, 69.0, 47.0, 35.6, 248.4                      # how steep the plates are; where the hinge lies, and the mouths of the tubes; from where to where the hatches reach
UD, UE, VE = 291.6, 349.4, 79.5                                         # the leading edge runs from (UD, 0) to (UE, VE)
MIDDLE = -2.3                                                           # between the two rows of tubes
SHEET = 2.3
roof_y = lambda v: 9.0 + PITCH * np.asarray(v, float)
sole_y = lambda v: -13.6 - PITCH * np.asarray(v, float)
lead = lambda v: UD + (UE - UD) * v / VE
COLUMNS = [2, 6, 6, 6]                                                  # tubes side by side between two bulkheads, from the front
STEP, WALL = 9.9, 3.7


def tubes():
    """(u, height) of every tube of one side, from the front."""
    out, u = [], U1 - 3.4
    for n in COLUMNS:
        for i in range(n): out += [(u - STEP * (i + .5), MIDDLE + 5.2), (u - STEP * (i + .5), MIDDLE - 5.2)]
        u -= n * STEP + WALL
    return out


def leaf_plan(): return [(U0 + 2.0, .2), (U1 - 2.0, .2), (U1 - .3, 12), (U1 - .3, VH - .3), (U0 + .3, VH - .3), (U0 + .3, 12)]


def wing_point(s, y): return lambda u, v, t=0.: np.array([s * G(u, v)[0], float(y(v)) + t, G(u, v)[1]])


def sheet_piece(p, s, up, plan, zones=None, skin=None, busy=1.4, rim=(), tone=HULL, big=30, small=8):
    """A piece of one of the plates that enclose the tubes: cladding outside, ribs inside, an edge where one is wanted."""
    y = roof_y if up > 0 else sole_y; P = wing_point(s, y); q = np.array([P(u, v) for u, v in plan]); n = unit(np.cross(q[1] - q[0], q[2] - q[0])); n = n if n[1] * up > 0 else -n
    skin_plate(p, q, n, tone, big, small, busy, .05, scale=.75)
    low = q - n * SHEET; m = q.mean(0)
    for i in range(1, len(q) - 1): p.quads(np.array([[low[0], low[i], low[i + 1], low[i + 1]]]), GREY * .8, .5, outward=-n[None], rough=.7, metal=.25, fine=.8)
    for i in range(len(q)):
        j = (i + 1) % len(q)
        p.quads(np.array([[q[i] + n * .5, q[j] + n * .5, low[j], low[i]]]), PALE if i in rim else HULL, .85, outward=((q[i] + q[j]) / 2 - m)[None], rough=.6, metal=.15, fine=.8)
    if skin is not None: skin.add([tuple(z) for z in q] + [tuple(z) for z in low], zones)
    return q, n


def wings(p, skin):
    look = dict(rough=.58, metal=.24, fine=.7)
    for s in (1, -1):
        for up in (1, -1):
            y, hullside = (roof_y, top) if up > 0 else (sole_y, bottom); P = wing_point(s, y); part = "wing_upper" if up > 0 else "wing_lower"
            VR = 77.0
            sheet_piece(p, s, up, [(0, 0), (U0, 0), (U0, VH), (0, VH)], [part + "_rear"], skin, rim=(0, 3))
            fore = [(U1, 0), (lead(0), 0), (lead(VH), VH), (U1, VH)] if up > 0 else [(U1, 0), (UD, 0), (UD + 24, 32), (UD + 20, VH), (U1, VH)]          # below, the leading edge is cut back
            sheet_piece(p, s, up, fore, [part + "_fore"], skin, rim=(0, 1, 2))
            end = lead(VH) if up > 0 else UD + 20; sheet_piece(p, s, up, [(0, VH), (end, VH), (end + 5 if up > 0 else end + 3, VR), (0, VR)], [part + "_rear", part + "_fore", "wing_root"], skin, big=50)
            # The ramp down to the hull, a bright kerb along its top, and its two ends.
            E = lambda u, v, t=0.: (lambda g: np.array([s * g[0], float(hullside(g[0], g[1])) + up * t, g[1]]))(G(u, v))
            e1 = lead(VR) if up > 0 else UD + 23; f1 = UE if up > 0 else UD + 40; q = [P(0, VR), P(e1, VR), E(f1, VE + (0 if up > 0 else 6)), E(0, 90.6)]
            armour(p, q, (-s * INN[0] * 0 - s * .3, up, 0), .4, .7, 44, 6, PALE, along=q[1] - q[0], lights=.2); skin.add([tuple(z) for z in q] + [tuple(E(0, 90.6, -4)), tuple(E(f1, VE, -4))], ["wing_root", part + "_rear", part + "_fore"])
            d = unit(q[1] - q[0]); n = unit(np.cross(d, X * s)); n = n if n[1] * up > 0 else -n
            for s0, s1 in runs(e1, 20, 70, .4): p.boxes(((P(s0, VR) + P(s1, VR)) / 2 + n * .5)[None], [[(s1 - s0) / 2, .6, 1.0]], d, n, np.cross(d, n), PALE * rng.uniform(.97, 1.04), .8, **look)
            p.quads(np.array([[P(0, 0, -up * SHEET), P(0, VR), E(0, 90.6), E(0, 84, -3)]]), HULL, .7, outward=np.array([[0, 0, -1.]]), rough=.6, metal=.2, fine=.8)
            if up > 0:                                                    # the bright three-cornered facet at the leading corner
                c = [P(UD, 0, -.4), E(UE, VE, .1), P(lead(60) - 9, 60, .7)]; p.quads(np.array([[c[0], c[1], c[2], c[2]]]), PALE * 1.03, 1, outward=np.array([[0, .6, .8]]), rough=.5, metal=.1, fine=.7)
                p.quads(np.array([[P(UD, 0, -SHEET), P(lead(VR), VR, -SHEET), E(UE, VE, .1), P(UD, 0, .3)]]), HULL, .8, outward=np.array([[0, 0, 1.]]), rough=.6, metal=.2, fine=.8)
            else: p.quads(np.array([[P(UD + 20, VH, SHEET), P(e1, VR, SHEET), E(f1, VE + 6), P(e1, VR, -.3)]]), HULL, .8, outward=np.array([[0, 0, 1.]]), rough=.6, metal=.2, fine=.8)
            # Large gear on the fixed parts.
            for u, v, k, a, b, t in ((14, 40, "pad", 6, 5, 20), (272, 36, "bracket", 3.2, 6, 0), (300, 58, "grille", 5, 4, 20), (284, 14, "box", 4, 4, 20)):
                x, f = G(u, v); fixture(p, s * x, f, k, a, b, up, t, base=lambda x_, f_, v=v: float(y(v)))
        battery(p, skin, s)


def battery(p, skin, s):
    """What lies between the plates: two rows of tubes with round caps in eight-sided frames, bulkheads between them, and machinery at both ends."""
    look = dict(rough=.58, metal=.26, fine=.7)
    d = np.array([s * LONG[0], 0, LONG[1]]); o = np.array([-s * INN[0], 0, -INN[1]]); at = lambda u, v, y: np.array([s * G(u, v)[0], y, G(u, v)[1]])
    lo, hi = MIDDLE - 11.6, MIDDLE + 11.6
    b = np.array([at(U0, VT + 1.2, lo), at(U1, VT + 1.2, lo), at(U1, VT + 1.2, hi), at(U0, VT + 1.2, hi)]); p.quads(b[None], DARK * 1.3, .5, outward=o[None], rough=.7, metal=.35, fine=.8)
    skin.add([tuple(at(u, v, y)) for u in (U0 - 1, U1 + 1) for v in (VT, VH + 14) for y in (lo, hi)], ["tubes_fore", "tubes_mid", "tubes_aft"])
    for y, t in ((hi, 1), (lo, -1), (MIDDLE, 0)):                          # floors: above, below and between the rows
        for s0, s1 in runs(U1 - U0, 18, 50, .3):
            u = U0 + (s0 + s1) / 2; p.boxes(at(u, VT - (.8 if t else .2), y)[None], [[(s1 - s0) / 2, 2.6 if t else 1.3, .7 if t else .45]], d, o, Y, HULL if t else GREY, .6, **look)
    u = U1 - 3.4; marks = [U1 - 1.4]
    for n in COLUMNS: u -= n * STEP + WALL; marks.append(u + WALL / 2 if n else u)
    marks[-1] = U0 + 1.2
    for m in marks: p.boxes(at(m, VT - 3.0, MIDDLE)[None], [[1.0, 5.0, 11.8]], d, o, Y, PALE, .7, **look); p.boxes(at(m, VT - 8.1, MIDDLE)[None], [[1.5, .4, 11.2]], d, o, Y, HULL, .7, **look)
    a = np.arange(8) * np.pi / 4 + np.pi / 8
    for u, y in tubes():
        c = at(u, VT + 1.0, y); r = 4.55
        ring = np.array([c + (d * np.cos(q) + Y * np.sin(q)) * r * 1.06 for q in a])
        for q0, q1 in zip(ring, np.roll(ring, -1, 0)):
            e = unit(q1 - q0); p.boxes(((q0 + q1) / 2 + o * .9)[None], [[np.linalg.norm(q1 - q0) / 2 + .15, 1.0, .42]], e, o, np.cross(e, o), PALE, .7, rough=.5, metal=.3, fine=.4)
        p.turned(c, o, np.array([(0, 1), (.42, 1), (.50, .93), (.52, .74), (.62, .70), (.80, .44), (.86, .18), (.84, .15), (.84, 0)]) * r, [STEEL, PALE, STEEL, GREY, PALE, PALE, STEEL, DARK], 26, rough=.36, metal=.5, fine=.4)
    k = 60; clutter(p, rng, np.array([at(q, VT + 1, y) for q, y in zip(rng.uniform(U0 + 3, U1 - 3, k), rng.choice([MIDDLE, hi - .8, lo + .8], k))]), d, o, Y, rng.uniform(.2, .8, (k, 2)), rng.uniform(1.6, 3.4, k), STEEL, longest=2.5)
    # Over and under them, back to the hinges: pumps and pipes on sloping floors.
    for up, y0, slope in ((1, hi, roof_y), (-1, lo, sole_y)):
        e = lambda u, v, t: at(u, v, y0 + up * t); reach = lambda v: abs(float(slope(v)) - y0) - SHEET
        p.quads(np.array([[e(U0, VT - 3, .7), e(U1, VT - 3, .7), e(U1, VH + 8, .7), e(U0, VH + 8, .7)]]), GREY * .8, .5, outward=Y[None] * up, rough=.65, metal=.3, fine=.8)
        k = 90; q = rng.uniform(U0 + 2, U1 - 2, k); v = rng.uniform(VT - 2, VH + 4, k); clutter(p, rng, np.array([e(a_, b_, .7) for a_, b_ in zip(q, v)]), d, Y * up, o, np.exp(rng.normal(.1, .45, (k, 2))), np.clip(rng.uniform(.5, 4.5, k), .3, max(.6, reach(VH) - 1)), GREY, longest=5)
        for v in (VT + 5, VT + 12): p.rods([e(U0 + 2, v, 1.8)], [e(U1 - 2, v, 1.8)], .7, kit.tones(rng, 1, PALE, .06), 10, rough=.5, metal=.4, fine=.4)
        p.rods([e(U0, VH, reach(VH) + .4)], [e(U1, VH, reach(VH) + .4)], 1.1, STEEL, 14, rough=.45, metal=.5, fine=.4)                       # the hinge
        q = np.linspace(U0 + 8, U1 - 8, 11)
        for u in q: p.rods([e(u, VT + 3, 1.0)], [e(u, VH - 12, reach(VH - 12) - .2)], .55, PALE, 10, rough=.4, metal=.5, fine=.3); p.boxes(e(u, VT + 3, 1.2)[None], [[1.1, 1.0, 1.4]], d, Y * up, o, STEEL, .6, **look)      # and the rams that lift the leaf
        for u in (U0 + 30, U0 + 107, U1 - 30): lit(p, np.array([e(u + j * 1.6, VT - 3.45, .1) for j in range(-3, 4)]), d, o, Y, .4, .3, 1, WHITE)
        p.quads(np.array([[at(0, VH + 8, 0), at(346, VH + 8, 0), at(346, VH + 8, float(slope(VH + 8)) - up * .5), at(0, VH + 8, float(slope(VH + 8)) - up * .5)]]), GREY * .8, .5, outward=o[None], rough=.65, metal=.3, fine=.8)      # what closes the room behind the hinge
        k = 70; clutter(p, rng, np.array([e(a_, VH + 7.8, b_ * reach(VH + 8)) for a_, b_ in zip(rng.uniform(U0 + 2, U1 - 2, k), rng.uniform(.1, .9, k))]), d, o, Y, np.exp(rng.normal(.2, .45, (k, 2))), rng.uniform(.4, 2.4, k), GREY, longest=6)
    # Machinery at both ends, and the wall of the hull behind.
    for u0, u1, v1, v0, zone in ((U1 + 1.5, 322, 36, 74, "tubes_fore"), (3, U0 - 1.5, 34, 34, "tubes_aft")):
        a, b = tuple(G(u1, v0 if zone == "tubes_fore" else v1)), tuple(G(u0, v1)); strip(p, a, b, s, level(lo - 1), level(hi - 1), 18, .22, trench=True)
        skin.add([tuple(at(u, v, y)) for u, v in ((u0, v1 - 6), (u1, (v0 if zone == "tubes_fore" else v1) - 6), (u0, VH + 14), (u1, VH + 14)) for y in (lo, hi - 1)], [zone])
    c = at(296, 40, MIDDLE + 1); ball_turret(p, skin, c, 5.2, unit(o + Z * .5), ["tubes_fore"]); c = at(262, 26, MIDDLE); p.boxes(c[None], [[7, 8, 8.6]], d, o, Y, HULL, .5, **look); p.boxes((c + o * 8.4)[None], [[5.4, .5, 6.6]], d, o, Y, PALE, .7, **look); lit(p, c + o * 9.1 + d * (np.arange(5) - 2)[:, None] * 1.7 + Y * 4, d, o, Y, .45, .32, 1, AMBER)
    for u in (12, 24): c = at(u, 27, MIDDLE + (3 if u > 20 else -2)); p.boxes(c[None], [[5, 7, 5.6]], d, o, Y, HULL, .5, **look); p.boxes((c + o * 7.4)[None], [[3.8, .5, 4.2]], d, o, Y, PALE, .7, **look)


def hatch(s, up):
    """One of the four leaves that cover the tubes: plates and gear outside; inside a rib for every antenna that guides the missiles."""
    p = Part(); p.skin = Skin(); y = roof_y if up > 0 else sole_y; P = wing_point(s, y); look = dict(rough=.55, metal=.28, fine=.5)
    q, n = sheet_piece(p, s, up, leaf_plan(), rim=(0,), busy=2.0, big=26, small=6)
    p.skin.add([tuple(z) for z in q] + [tuple(z - n * SHEET) for z in q])
    d = unit(P(100, 0) - P(0, 0)); w = unit(P(0, 40) - P(0, 0))            # along it, and inwards
    e = [P(u, v, up * .3) for u, v in leaf_plan()]
    for a, b in zip(e, e[1:] + e[:1]):                                    # the groove round it
        t = unit(b - a); p.boxes(((a + b) / 2)[None], [[np.linalg.norm(b - a) / 2, .3, .5]], t, n, np.cross(t, n), DARK * 1.7, .8, **look)
    for i in range(10):
        u = U0 + 11 + i * (U1 - U0 - 22) / 9; a, b = P(u, 7) - n * SHEET, P(u, VH - 8) - n * SHEET; L = np.linalg.norm(b - a) / 2
        for o in (-1.1, 1.1): p.wedges(((a + b) / 2 - n * 1.0 + d * o)[None], [[.3, 1.2, L]], d, -n, w, PALE, .3, **look)
        p.boxes(((a + b) / 2 - n * .3)[None], [[1.4, .4, L]], d, -n, w, GREY, .5, **look)
        z = np.linspace(.1, .9, 9)[:, None]; p.boxes(a + (b - a) * z - n * .9, [[1.0, .5, .5]], d, -n, w, STEEL, .5, **look)
        p.boxes((P(u, 6) - n * (SHEET + 1.0))[None], [[1.5, 1.2, 3.2]], d, -n, w, HULL, .6, **look); p.turned(P(u, 3.4) - n * (SHEET + 1.0), -w, [(0, 1.1), (1.0, 1.1), (1.3, .8), (4.0, .62), (4.4, .3)], [PALE, STEEL, HULL, STEEL], 14, rough=.45, metal=.4, fine=.4)
        o = P(u, 0) - n * (SHEET + 1.0); tip = o - w * 29
        for t0, t1, r in ((0, .30, .34), (.28, .34, .5), (.34, .66, .24), (.64, .69, .38), (.69, 1, .13)): p.rods([o + (tip - o) * t0], [o + (tip - o) * t1], r, STEEL if r > .3 else HULL, 8, rough=.45, metal=.5, fine=.3)
        for t in (.42, .56): p.rods([o + (tip - o) * t - d * 1.0], [o + (tip - o) * t + d * 1.0], .1, STEEL, 6, rough=.45, metal=.5)
    for u0, u1 in zip(np.linspace(U0 + 11, U1 - 11, 10)[:-1], np.linspace(U0 + 11, U1 - 11, 10)[1:]):              # panels between the ribs
        for v0, v1 in ((8, 30), (32, 60)):
            c = (P(u0, v0) + P(u1, v0) + P(u0, v1) + P(u1, v1)) / 4 - n * (SHEET + .1); p.boxes(c[None], [[(u1 - u0) / 2 - 2.6, .25, (v1 - v0) / 2 - .5]], d, -n, w, HULL * rng.uniform(.94, 1.04), .6, **look)
            clutter(p, rng, c - n * .3 + d * rng.uniform(-6, 6, (4, 1)) + w * rng.uniform(-8, 8, (4, 1)), d, -n, w, rng.uniform(.3, .9, (4, 2)), rng.uniform(.3, 1.2, 4), GREY, longest=3)
        lit(p, P(u0 + 3.2, 5) - n * (SHEET + .06) + d * np.arange(2)[:, None] * 1.6, d, -n, w, .4, .4, 1, AMBER, True)
    # Gear on its outer side, where the pictures show it.
    lay = [(62, 18, "bracket", 2.6, 8, 70), (96, 32, "pad", 11, 11, 20), (128, 34, "casing", 4.6, 15, 20), (132, 54, "box", 7, 5, 20), (178, 40, "pad", 9, 8, 20), (212, 52, "ladder", 6, 9, 20), (226, 26, "bracket", 2.4, 6, 0), (54, 52, "grille", 4, 3, 20)] if up > 0 else \
          [(62, 40, "box", 8, 6, 20), (96, 30, "casing", 4.6, 15, 20), (120, 52, "launcher", 4, 10, 20), (160, 44, "pad", 9, 9, 20), (206, 30, "bracket", 3, 8, 0), (222, 54, "grille", 5, 4, 20)]
    for u, v, k, a, b, t in lay: x, f = G(u, v); fixture(p, s * x, f, k, a, b, up, t, base=lambda x_, f_, v=v: float(y(v)), tall=.8)
    openness(p, 10, 14, grain=.6)
    return p


# ---- the terraces

D1 = lambda x, f: 48 + (-73 - np.asarray(f, float)) * .08 - .226 * (np.abs(x) - 116)                 # heights of the roofs: the lowest,
D2 = lambda x, f: 72 + (-123 - np.asarray(f, float)) * .08 - .19 * (np.abs(x) - 90.6)               # the one on it,
D3 = lambda x, f: 96.5 + (-133 - np.asarray(f, float)) * .125 - .08 * np.abs(x)                      # the short one with the command post
low = lambda x, f: float(top(x, f)) + .5
on1, on2 = (lambda x, f: float(D1(x, f)) - .4), (lambda x, f: float(D2(x, f)) - .4)
FRONTS = dict(rooms=.20, tanks=.16, louvre=.16, works=.18, blocks=.16, drums=.08, guns=.04, panels=.02)
SIDES = dict(works=.24, louvre=.18, rooms=.14, tanks=.14, blocks=.18, drums=.08, guns=.04)


PITS = (500, 625, 790, 915)                                             # the quad turrets stand in six-sided pits in the ledge of the middle deck
PX0, PX1, PX2 = 157 * K, 184.5 * K, 212 * K
SUNK = 2.4


def pit_ring(f): return [(PX0, f - 4.4), (PX1, f - 8.8), (PX2, f - 4.4), (PX2, f + 4.4), (PX1, f + 8.8), (PX0, f + 4.4)]


def around_pits(plan):
    """The middle deck without its pits, in convex pieces."""
    (_, fa), nose_, (xc, fc), (xd, fd), (xe, fe), (_, ff) = plan; f = [float(F(q)) for q in PITS]; out = [[(0, fa), nose_, (PX0, nose_[1] + (fc - nose_[1]) * (PX0 - nose_[0]) / (xc - nose_[0])), (PX0, fe), (0, ff)]]
    at = lambda x: nose_[1] + (fc - nose_[1]) * (x - nose_[0]) / (xc - nose_[0])
    marks = sorted(f, reverse=True); out.append([(PX0, at(PX0)), (xc, fc), (xc, marks[0] + 9), (PX0, marks[0] + 9)])
    for i, m in enumerate(marks):
        for e in (1, -1): out += [[(PX0, m + 9 * e), (PX1, m + 9 * e), (PX1, m + 8.8 * e), (PX0, m + 4.4 * e)], [(PX1, m + 9 * e), (PX2, m + 9 * e), (PX2, m + 4.4 * e), (PX1, m + 8.8 * e)]]
        out.append([(PX2, m + 9), (xc, m + 9), (xc, m - 9), (PX2, m - 9)]); nxt = marks[i + 1] + 9 if i + 1 < len(marks) else fd
        if m - 9 - nxt > .5: out.append([(PX0, m - 9), (xc, m - 9), (xd, nxt), (PX0, nxt)])
    out.append([(PX0, fd), (xd, fd), (xe, fe), (PX0, fe)])
    return [q for q in out if area(np.array(q)) > .3]


BACKED = 21                                                             # how far the roofs of the two lower decks lie behind the foot of their fronts, in points


def drawn_back(plan): return [(x, f - BACKED * K) if i < 3 else (x, f) for i, (x, f) in enumerate(plan)]


def fronts(p, skin, plan, height, foot, zones, lights):
    """The slanting fronts of a deck: a leaning wall in a frame, full of machinery, and the solid cheek at its outer end."""
    roof = drawn_back(plan)
    for s in (1, -1):
        for i in (0, 1):
            A, B, C, D = (np.array([s * x, float(g(x, f)) - t, f]) for (x, f), g, t in ((plan[i], foot, 1), (plan[i + 1], foot, 1), (roof[i + 1], height, .2), (roof[i], height, .2)))
            w = Lean(p, [A, B, C, D], (s * .4, .8, 1), HULL * .92, 24, 6, .5, 0)
            if i: w.frame(); w.works(-w.long / 2 + 3.4, w.long / 2 - 4.5, lights); w.lamps(-w.long / 2 + 5, w.long / 2 - 6, w.tall / 2 - 1.5, step=2.1)
            else: w.frame()
            skin.add([tuple(q) for q in (A, B, C, D)] + [(q[0], min(A[1], B[1]) - 2, q[2]) for q in (C, D)], zones)
        (x, f1), (_, f0) = plan[2], roof[2]; c = np.array([s * x, 0, 0]); p.quads(np.array([[(s * x, float(foot(x, f1)) - 1, f1), (s * x, float(foot(x, f0)) - 1, f0), (s * x, float(height(x, f0)), f0), (s * x, float(height(x, f0)), f0)]]), PALE, .8, outward=(X * s)[None], rough=.6, metal=.15, fine=.8)


def pits(p):
    look = dict(rough=.6, metal=.3, fine=.6)
    for s in (1, -1):
        for f in [float(F(q)) for q in PITS]:
            ring = [np.array([s * x, float(D2(x, z)), z]) for x, z in pit_ring(f)]; low_ = [q - Y * SUNK for q in ring]; m = sum(ring) / 6
            p.quads(np.array([[low_[0], low_[1], low_[2], low_[3]], [low_[3], low_[4], low_[5], low_[0]]]), DARK * 1.3, .5, outward=np.repeat(Y[None], 2, 0), rough=.65, metal=.35, fine=.7)
            for a, b, c, d in zip(ring, np.roll(ring, -1, 0), np.roll(low_, -1, 0), low_):
                p.quads(np.array([[a, b, c, d]]), GREY, .5, outward=(m - (a + b) / 2)[None], rough=.6, metal=.25, fine=.6); e = unit(b - a); n = unit(np.cross(np.cross(e, m - a), e)); n = n * np.sign(n[1]); p.boxes(((a + b) / 2)[None], [[np.linalg.norm(b - a) / 2 + .2, .22, .35]], e, n, np.cross(e, n), PALE, .8, **look)
            for q in (0, 2):                                              # ribs across both ends
                for v in np.linspace(-3.6, 3.6, 5): c = np.array([s * (PX0 + 2.2 if q == 0 else PX2 - 2.2), 0, f + v]); c[1] = float(D2(c[0], c[2])) - SUNK * .5; p.boxes(c[None], [[1.9, SUNK * .5, .22]], X, Y, Z, GREY, .5, **look)
                c = np.array([s * (PX0 + 3.6 if q == 0 else PX2 - 3.6), 0, f]); c[1] = float(D2(c[0], c[2])) - SUNK * .35; p.boxes(c[None], [[.3, .5, 6]], X, Y, Z, HULL, .6, **look)


def terraces(p, skin):
    look = dict(rough=.6, metal=.2, fine=.7)
    one, two = PX([(1250, 0), (1246, 15), (1140, 295), (505, 295), (297, 295), (297, 0)]), PX([(1110, 0), (1105, 15), (1000, 230), (430, 230), (395, 170), (395, 0)])
    block = PX([(505, 280), (505, 295), (455, 420), (300, 420), (297, 420), (297, 280)])
    fronts(p, skin, one, D1, low, ["low_deck_fore"], 1.0); fronts(p, skin, two, D2, on1, ["mid_deck_fore"], 1.0)
    deck(p, skin, drawn_back(one), D1, low, ["low_deck_fore", "low_deck_mid", "low_deck_aft"], (2, 4), 5.5, 1.3, 30, 8, 1.6, tier=4.4, kinds=FRONTS, clear=[(0, -32, 15), (275 * K, float(F(1105)), 5)])
    deck(p, skin, block, D1, low, ["aft_house"], (1, 2, 3, 4), 4.5, 1.3, 24, 7, 1.6, tier=4.6, kinds=dict(rooms=.3, blocks=.3, works=.2, louvre=.1, panels=.1), smooth=(1,), clear=[(395 * K, float(F(333)), 5), (393 * K, float(F(442)), 5)])
    deck(p, skin, drawn_back(two), D2, on1, ["mid_deck_fore", "mid_deck_aft"], (2, 3, 4), 5.0, 1.2, 26, 7, 1.6, tier=4.4, kinds=FRONTS, smooth=(2, 3), clear=[(0, -95, 15)], pieces=around_pits(drawn_back(two)))
    third, crown3 = PX([(1012, 0), (1012, 62), (930, 160), (745, 160), (745, 0)]), PX([(1000, 0), (1000, 55), (928, 135), (745, 135), (745, 0)])
    foot4, crown4 = PX([(790, 0), (790, 62), (765, 168), (478, 168), (470, 0)]), PX([(752, 0), (752, 50), (746, 90), (520, 90), (520, 0)])
    D4 = lambda x, f: 134.5 - .03 * np.abs(x)
    for s in (1, -1):
        w3 = frustum(p, skin, third, crown3, on2, D3, s, ["top_deck"], bare=(3,), lights=.8)
        a, b = w3[1], w3[2]; w3[0].lamps(-8, 8, 0); a.case(0, 0, 9, a.tall * .32, 1.2); a.lamps(-14, -9, 0)
        sign = 1 if (b.d @ -Z) > 0 else -1                                # along the side wall, towards the stern
        for q, k in ((-29, "case"), (-15, "case"), (-1, "case"), (9, "louvre"), (20, "case"), (30, "case")):
            if k == "case": b.case(sign * q, 0, 5.2, b.tall * .36, 1.8)
            else: b.louvre(sign * q, 0, 2.4, b.tall * .38)
        w4 = frustum(p, skin, foot4, crown4, lambda x, f: on2(x, f) if f > F(930) else on2(x, f), D4, s, ["upper_house"], bare=(3,), tone=PALE * .98, busy=.7, lights=.9)
        c = w4[2]; sign = 1 if (c.d @ -Z) > 0 else -1; t = c.tall / 2; at = lambda px: sign * (-(px - 622) * K)
        # As in the pictures from the side: a ring, a long tank with a pump, casings, louvres, and four rows of lamps.
        c.ring(at(567), -t * .30, 6.0); c.tank(at(700), -t * .62, 10, 2.6); c.case(at(655), -t * .55, 4.6, 4.2, 3.4); c.tank(at(560), -t * .74, 5, 2.0); c.louvre(at(545), t * .52, 5.5, 5.0); c.louvre(at(608), -t * .56, 3.6, 4.6); c.case(at(690), t * .10, 9.5, 3.0, .9); c.case(at(720), t * .30, 6, 4, .8)
        for a0, a1, t_ in ((535, 575, .22), (660, 698, .38), (650, 735, -.10), (605, 660, .66), (610, 655, -.86), (560, 590, .84)): c.lamps(at(a0), at(a1), t * t_)
        for q in range(3): p.rods(c.at(at(640), -t * .2 + q * 1.1, .5), c.at(at(740), -t * .2 + q * 1.1, .5), .32, kit.tones(rng, 1, PALE, .05), 8, rough=.5, metal=.35, fine=.3)
        w4[1].case(0, 0, 6, 8, 1.2); w4[1].louvre(0, -w4[1].tall * .34, 5, 3)
        # The side of the middle deck: panels, casings, a tank, louvres, and three-cornered buttresses.
        x, f1, f0 = 230 * K, float(F(1000)), float(F(430)); q = [np.array([s * (x + 1.2), on1(x, f1), f1 - 2]), np.array([s * (x + 1.2), on1(x, f0), f0 + 1]), np.array([s * (x - .9), float(D2(x, f0)) - 1.4, f0 + 1]), np.array([s * (x - .9), float(D2(x, f1)) - 1.4, f1 - 2])]
        m = Lean(p, q, (s, .2, 0), HULL, 22, 6, 1.2, .8); sign = 1 if (m.d @ -Z) > 0 else -1; t = m.tall / 2; at = lambda px: sign * (-(px - 715) * K)
        for px, k, a in ((968, "case", 8.5), (930, "fin", 0), (906, "fin", 0), (868, "case", 7.5), (825, "case", 4), (786, "fin", 0), (768, "fin", 0), (738, "case", 11), (700, "louvre", 4), (690, "fin", 0), (642, "tank", 9), (610, "fin", 0), (588, "louvre", 5), (556, "case", 5), (505, "case", 10), (472, "tank", 5), (446, "case", 5)):
            if k == "case": m.case(at(px), 0, a, t * .66, 2.4 if a > 4 else 1.4)
            elif k == "fin": m.fin(at(px), t * .95)
            elif k == "louvre": m.louvre(at(px), 0, a, t * .7)
            else: m.tank(at(px), -t * .1, a, t * .34)
        for a0, a1 in ((845, 820), (655, 625), (540, 524), (760, 716)): m.lamps(at(a0), at(a1), t * .82)
        m.mess(-m.long / 2 + 3, m.long / 2 - 3, -t * .9, -t * .5, 60)
        # The side of the lowest deck: a slit full of machinery, two tall casings at its front end, a great barrel at its rear.
        x, f1, f0 = 295 * K, float(F(1135)), float(F(510)); strip(p, (x + 1.5, f1), (x + 1.5, f0), s, low, lambda x_, f: float(D1(x_, f)) - 1.2, 7, 1.0, trench=True)
        for px, w, d in ((1112, 8, 4.2), (1072, 9.5, 3.4), (1012, 13, 2.2)):
            f = float(F(px)); y0, y1 = low(x, f), float(D1(x, f)) - 1; c = np.array([s * (x + 1.6), (y0 + y1) / 2 - .5, f]); p.boxes(c[None], [[w, d / 2 + 1, (y1 - y0) / 2 - .6]], Z, X * s, Y, HULL, .6, **look); p.boxes((c + X * s * (d / 2 + 1.2))[None], [[w * .75, .3, (y1 - y0) / 2 - 3]], Z, X * s, Y, PALE, .7, **look)
        f, r = float(F(575)), 7.6; c = np.array([s * (x + 6), low(x, f) + r + .8, f])                          # the barrel
        p.rods([c - Z * 23], [c + Z * 23], r, PALE, 32, rough=.5, metal=.25, fine=.8); p.rods([c - Z * 26], [c + Z * 26], r * .74, STEEL, 24, rough=.5, metal=.4, fine=.5)
        for z in (-21, -12, -1, 10, 21): p.rods([c + Z * (z - 1.2)], [c + Z * (z + 1.2)], r * 1.08, HULL, 32, rough=.5, metal=.35, fine=.6)
        for q in (-1, 1): p.turned(c + Z * q * 26, Z * q, np.array([(0, .74), (.1, .7), (.1, .5), (-.05, .46), (-.05, .2), (.2, .16), (.2, 0)]) * r, [STEEL, PALE, STEEL, DARK, STEEL, STEEL], 24, rough=.5, metal=.4, fine=.5)
        k = 26; w = rng.uniform(.2, 1.4, k); e = np.stack([s * np.cos(w), np.sin(w), w * 0], 1); g = np.stack([-s * np.sin(w), np.cos(w), w * 0], 1); clutter(p, rng, c + e * r + Z * rng.uniform(-20, 20, (k, 1)), Z, e, g, rng.uniform(.4, 1.6, (k, 2)), rng.uniform(.4, 1.8, k), GREY, longest=5)
        skin.hull([[tuple(c + [r * np.cos(v), r * np.sin(v), z]) for v in np.arange(8) * np.pi / 4] for z in (-25, 25)], ["low_deck_aft", "aft_house"])
        # The house behind the great turrets: boxes on its long side, lamps, and a mast.
        x = 420 * K
        for px, w in ((318, 6), (345, 5), (372, 8), (412, 9), (440, 4)):
            f = float(F(px)); y0, y1 = low(x, f), float(D1(x, f)) - 1.4; c = np.array([s * (x + .4), (y0 + y1) / 2, f]); p.boxes(c[None], [[w, 1.8, (y1 - y0) / 2 - 1]], Z, X * s, Y, HULL, .6, **look); p.boxes((c + X * s * 1.9)[None], [[w * .72, .3, (y1 - y0) / 2 - 2.6]], Z, X * s, Y, PALE, .7, **look); lit(p, c + X * s * 2.3 + Z * (np.arange(4) - 1.5)[:, None] * 1.5 + Y * 1.0, Z, X * s, Y, .5, .36, 1, WHITE)
        o = np.array([s * 414 * K, float(D1(414 * K, F(318))), float(F(318))]); p.rods([o], [o + Y * 4], 1.0, HULL, 12, rough=.5, metal=.35); p.turned(o + Y * 4, Y, [(0, .7), (2, .5), (24, .1), (24.2, 0)], [PALE, HULL, STEEL], 10, rough=.5, metal=.4)
    pits(p); ledges(p, skin); command(p, skin); casing(p, skin)


def ledges(p, skin):
    """What lies on the roofs."""
    look = dict(rough=.6, metal=.2, fine=.7); D4 = lambda x, f: 134.5
    for s in (1, -1):
        for base, f, x, k, a, b, t in ((D1, 1185, 120, "box", 3, 4, 20), (D1, 1160, 60, "pad", 4, 3, 20), (D1, 1090, 190, "pad", 5, 4, 0), (D1, 1200, 85, "grille", 3, 2.4, 20), (D1, 900, 262, "bracket", 2, 7, 0), (D1, 760, 262, "launcher", 2, 9, 0), (D1, 660, 260, "box", 3, 5, 0), (D1, 440, 330, "box", 5, 5, 0), (D1, 385, 345, "pad", 6, 6, 0), (D1, 350, 340, "grille", 5, 4, 0), (D1, 410, 395, "bracket", 2.4, 5, 0),
                                      (D2, 1010, 160, "casing", 2.6, 6, 0), (D2, 1040, 90, "pad", 4, 3, 20), (D2, 850, 200, "bracket", 1.6, 5, 90), (D2, 700, 200, "bracket", 1.6, 5, 0), (D2, 560, 195, "box", 3, 3, 0), (D2, 450, 200, "grille", 4, 4, 0),
                                      (D3, 960, 88, "box", 3.4, 4, 0), (D3, 890, 100, "casing", 2.6, 9, 0), (D3, 905, 45, "pad", 4, 5, 0), (D3, 860, 62, "launcher", 2.4, 8, 0), (D3, 975, 30, "drum", 2.6, 4, 180), (D3, 830, 105, "grille", 4, 3, 0)):
            fixture(p, s * x * K, float(F(f)), k, a, b, 1, t, base=lambda x_, f_, base=base: float(base(x_, f_)), tall=.8)
        # Low sloping hoods on the front of the middle deck.
        o = np.array([s * 145 * K, float(D2(145 * K, F(995))) + 1.6, float(F(995))]); p.wedges(o[None], [[3.0, 1.8, 6.4]], unit((1, -s * .19, 0)), Y, Z, PALE, .7, **look)
    # Bridges along the middle of the roofs, with rails.
    for base, f1, f0, w in ((D3, 990, 850, 3.0), (D2, 1080, 1012, 3.6), (D1, 1200, 1112, 3.6)):
        a, b = np.array([0, float(base(0, F(f1))) + .3, float(F(f1))]), np.array([0, float(base(0, F(f0))) + .3, float(F(f0))]); d = unit(b - a); n = unit(np.cross(d, X)); n = n * np.sign(n[1]); L = np.linalg.norm(b - a) / 2
        p.boxes(((a + b) / 2 + n * .5)[None], [[w, .7, L]], X, n, d, HULL, .6, **look)
        for s in (1, -1): p.boxes(((a + b) / 2 + n * 1.2 + X * s * w)[None], [[.5, 1.0, L]], X, n, d, PALE, .7, **look)
        k = int(L * 1.6); clutter(p, rng, a + (b - a) * rng.random((k, 1)) + n * 1.2 + X * rng.uniform(-w * .7, w * .7, (k, 1)), X, n, d, rng.uniform(.3, 1.2, (k, 2)), rng.uniform(.4, 2.0, k), GREY, longest=3)


def command(p, skin):
    """The post on the front of the upper house: casings with windows round a ribbed shaft."""
    look = dict(rough=.6, metal=.22, fine=.7)
    f0 = float(F(782)); base = float(D3(0, F(800))) - 1
    p.box((0, (base + 131) / 2, f0), (40, 131 - base, 14), GREY, .8, rough=.65, metal=.3, fine=.8); skin.add([(x, y, f) for x in (-26, 26) for y in (base, 130) for f in (f0 - 8, float(F(835)))], ["command_post"])
    B = lambda x, y, o=0.: np.array([x, y, f0 + 7 + o])
    for s in (1, -1):
        for x, y, w, h, d in ((6.5, 121, 6, 4.0, 8.5), (6.0, 111, 4.8, 4.6, 6), (16, 117, 4.6, 5.4, 6.5), (18, 107.5, 5.2, 3.4, 5.5), (24.5, 113, 3.6, 5.0, 3.5), (13, 127, 5, 2.6, 5.5), (22, 124, 4, 3, 2.8)):
            p.boxes(B(s * x, y, d / 2)[None], [[w, d / 2, h]], X, Z, Y, HULL * rng.uniform(.95, 1.04), .6, **look); p.boxes(B(s * x, y, d + .2)[None], [[w * .78, .25, h * .74]], X, Z, Y, PALE, .7, **look)
            q = np.arange(-w * .6, w * .61, 1.35); q = q[:5] if y in (111, 107.5) else q[:3] if y == 117 else q[:0]; lit(p, np.array([B(s * x + a, y + h * .3, d + .5) for a in q]), X, Z, Y, .42, .34, 1.0, WHITE)
            for y_ in (-h - .3, h + .3): p.boxes(B(s * x, y + y_, d * .45)[None], [[w * .9, d * .45, .3]], X, Z, Y, GREY, .6, **look)
        for x in (1.0, 2.6): p.rods([B(s * x, 101, 8)], [B(s * x, 129, 8)], .55, STEEL, 10, rough=.5, metal=.45, fine=.4)
        k = 44; clutter(p, rng, np.array([B(s * a, b, 0) for a, b in zip(rng.uniform(1, 27, k), rng.uniform(base + 2, 130, k))]), X, Z, Y, rng.uniform(.4, 1.6, (k, 2)), rng.uniform(1, 6, k), GREY, longest=4)
        p.rods([B(s * 15, 130, 2)], [B(s * 15, 139, 2)], .22, STEEL, 8, rough=.5, metal=.5)
    p.boxes(B(0, 126, 5)[None], [[5.4, 5, 2.4]], X, Z, Y, PALE, .7, **look); lit(p, np.array([B(a, 126.2, 10.2) for a in np.linspace(-4, 4, 6)]), X, Z, Y, .42, .4, 1, WHITE, True)
    p.turned(B(0, 104, 5), Y, [(-3, 5.0), (0, 5.0), (.5, 4.2), (4, 4.2), (4.4, 3.2), (4.4, 0)], [HULL, PALE, HULL, STEEL, GREY], 28, rough=.5, metal=.3, fine=.6)


casing_top = lambda f: 12.2 + np.asarray(top(0, f), float) - 3


def casing(p, skin):
    """The house on the ridge that carries the foremost great turret, and the seats of the two behind it, one above the other."""
    look = dict(rough=.6, metal=.2, fine=.7)
    for s in (1, -1):
        raised(p, skin, CASING, s, lambda x, f: float(top(0, f)) - 3, 1, level(12.6), 1.6, 1, 18, 5, 1.8, ["prow_battery"], gear=False)
        for px in np.arange(1250, 1370, 14.):
            f = float(F(px)); y = float(top(0, f)); p.boxes([[s * 10.7, y + 3.2, f]], [[1.6, .9, 4.2]], Z, X * s, Y, PALE if int(px) % 28 else HULL, .6, **look)
        k = 50; f = rng.uniform(F(1245), F(1375), k); clutter(p, rng, np.stack([np.full(k, s * 10.4), top(0, f) + rng.uniform(-1, 8, k), f], 1), Z, X * s, Y, rng.uniform(.3, 1.3, (k, 2)), rng.uniform(.5, 2.2, k), GREY, longest=3)
        c = np.array([s * 10.8, float(top(0, F(1318))) + 3.0, float(F(1318))]); p.turned(c, X * s, [(0, 3.2), (.7, 3.2), (.9, 2.6), (.5, 2.2), (.5, 1.3), (1.1, 1.2), (1.1, 0)], [PALE, HULL, STEEL, GREY, PALE, HULL], 28, rough=.5, metal=.3, fine=.5)
        f = float(F(1290)); y = float(top(0, f)) + 3.2; p.boxes([[s * 10.7, y, f]], [[4.2, .5, 2.9]], Z, X * s, Y, DARK * 1.3, .5, **look)                # an open bay with round ends of tanks in it
        for q, h, r in ((-2.4, .9, 1.3), (.4, 1.1, 1.1), (2.8, .8, 1.0), (-1.0, -1.4, .9), (1.6, -1.3, 1.2)): p.turned(np.array([s * 11.0, y + h, f + q]), X * s, np.array([(0, 1), (.7, 1), (.9, .7), (.6, .5), (.6, 0)]) * [1, r], [PALE, HULL, STEEL, GREY], 18, rough=.5, metal=.35, fine=.3)
        for a_, b_ in ((-4.4, 0), (4.4, 0)): p.boxes([[s * 11.0, y, f + a_]], [[.35, .9, 3.2]], Z, X * s, Y, PALE, .7, **look)
        for q in (-3.1, 3.1): p.boxes([[s * 11.0, y + q, f]], [[4.6, .9, .35]], Z, X * s, Y, PALE, .7, **look)
        for px in np.linspace(1374, 1391, 6): p.boxes([[s * 3.2, float(casing_top(F(px))) + .5, F(px)]], [[3.0, .5, .5]], X, Y, Z, PALE, .6, **look)                    # ribs over the hood in front
        for px in (1390, 1396): p.rods([[s * 3.4, float(top(0, F(px))) + 3, F(px)]], [[s * 3.4, float(top(0, F(px))) + 3, F(px) + 7]], 1.0, STEEL, 12, rough=.5, metal=.45, fine=.4)
        lit(p, [[s * 11.1, float(top(0, F(q))) + 6.6, F(q)] for q in range(1255, 1360, 6)], Z, X * s, Y, .42, .3, 1, WHITE)
    for px, y in AXIS:
        f = float(F(px)); a = np.arange(12) * np.pi / 6
        p.turned(np.array([0, y - 9, f]), Y, [(0, 11.0), (4.6, 11.0), (5.0, 10.2), (6.6, 10.2), (7.0, 9.0), (8.8, 9.0), (8.8, 0)], [HULL, PALE, GREY, PALE, HULL, GREY], 8 if px > 1300 else 32, rough=.6, metal=.2, fine=.8)
        e, g = np.stack([np.cos(a), a * 0, np.sin(a)], 1), np.stack([-np.sin(a), a * 0, np.cos(a)], 1); p.boxes(np.array([0, y - 5.4, f]) + e * 10.6, [[1.2, .6, 1.8]], g, e, Y, HULL, .6, **look)
        skin.hull([[(10.4 * np.cos(q), h, f + 10.4 * np.sin(q)) for q in np.arange(8) * np.pi / 4] for h in (y - 14, y - .3)], ["prow_battery", "low_deck_fore", "mid_deck_fore"])
        for s in (1, -1): p.boxes([[s * 9, y - 8, f - 9]], [[4, 4.5, 6]], X, Y, Z, HULL, .6, **look); p.boxes([[s * 9, y - 3.4, f - 9]], [[2.6, .3, 4.6]], X, Y, Z, PALE, .7, **look); clutter(p, rng, np.array([s * 9, y - 3.4, f - 9]) + rng.uniform(-1, 1, (10, 3)) * [3.4, 0, 5.4], X, Y, Z, rng.uniform(.3, 1.1, (10, 2)), rng.uniform(.5, 2.4, 10), GREY, longest=2.5)


AXIS = [(1055, 89.6), (1215, 75.4), (1345, 58.6)]                        # the three great turrets in a row: place, height of their feet
FLANK = [(607, 405), (737, 405), (860, 405)]                            # and those on each side


def gun_deck(p, skin):
    """The plates beside the terraces with three great turrets each. A walk with a railing runs round every one."""
    look = dict(rough=.58, metal=.24, fine=.6)
    for s in (1, -1):
        clear = [((s * x * K, float(top(x * K, F(f))), float(F(f))), 15) for f, x in FLANK]
        raised(p, skin, GUNPLATE, s, top, 1, gun_up, 1.8, 0, 26, 7, 2.0, ["gun_deck"], clear=clear)
        for px, hx in FLANK:
            x, f = hx * K, float(F(px)); n = unit((s * (RISE - .042 * -1 * -1), 1, .0847 - .014)); o = np.array([s * x, ground(x, f), f]); a = unit(np.cross(n, Z)); a = a * np.sign(a[0]) * s; b = unit(np.cross(a, n)); b = b * np.sign(b[2])
            at = lambda u, v, h=0.: o + a * np.reshape(u, (-1, 1)) + b * np.reshape(v, (-1, 1)) + n * np.reshape(h, (-1, 1))         # u outwards, v towards the bow
            p.turned(o - n * 1.5, n, [(0, 8.6), (2.4, 8.6), (2.8, 7.8), (2.8, 0)], [HULL, PALE, GREY], 40, rough=.6, metal=.2, fine=.7); skin.hull([[tuple(at(8.4 * np.cos(q), 8.4 * np.sin(q), h)[0]) for q in np.arange(8) * np.pi / 4] for h in (-3, 1.2)], ["gun_deck"])
            path = [(-1.5, -12.6), (6, -12.6), (13, -8), (17.5, -8), (17.5, -1), (13.4, 3.4), (13.4, 8.6), (6, 13), (-1.5, 13)]     # the walk, open towards the ship
            for q0, q1 in zip(path, path[1:]):
                c0, c1 = at(*q0, 1.0)[0], at(*q1, 1.0)[0]; e = unit(c1 - c0); w = np.cross(e, n); L = np.linalg.norm(c1 - c0) / 2
                p.boxes(((c0 + c1) / 2)[None], [[L + .7, 1.0, 1.5]], e, n, w, HULL, .5, **look)
                for z in (-1.35, 1.35): p.boxes(((c0 + c1) / 2 + w * z + n * 1.5)[None], [[L + .7, .5, .22]], e, n, w, PALE, .7, **look)
            for u, v, w, l, h in ((-9, -11, 4.5, 2.2, 1.6), (-9, 11, 4.5, 2.2, 1.6), (20, -6, 3, 1.6, 1.2), (20, 4, 2.4, 1.6, 1.0), (3, 16.5, 2, 1.5, 1.4), (-2, -16.5, 2, 1.5, 1.4)):
                p.boxes(at(u, v, h / 2), [[w, h / 2 + .4, l]], a, n, b, GREY, .6, **look); p.boxes(at(u, v, h + .3), [[w * .7, .3, l * .7]], a, n, b, PALE, .7, **look)
                for z in (-.5, .5): p.rods(at(u - w, v + z * l, h + .6), at(u + w, v + z * l, h + .6), .3, STEEL, 8, rough=.5, metal=.5)
            k = 22; w = rng.uniform(0, 6.28, k); r = rng.uniform(10, 17, k); clutter(p, rng, at(r * np.cos(w), r * np.sin(w), .3), a, n, b, rng.uniform(.3, 1.0, (k, 2)), rng.uniform(.3, 1.6, k), GREY, longest=3)
        # A long rail outside it, with two carriages.
        line = np.array([(s * 510 * K, float(top(510 * K, F(f))) + .2, float(F(f))) for f in (640, 850)]); beam(p, skin, line, 1.0, 1.3)
        for q in (605, 805): fixture(p, s * 508 * K, float(F(q)), "bracket", 2.4, 4, 1)


# ---- the tower

FIN = 26.0
fin_x = lambda y: 27.5 - (np.asarray(y, float) - 83) * .070             # it gets a little narrower upwards


def tower(p, skin):
    look = dict(rough=.6, metal=.2, fine=.7)
    main = [(F(262), 80), (F(520), 92), (F(520), 158), (F(500), 163), (F(350), 170)]
    for s in (1, -1):
        L = Lean(p, [np.array([s * fin_x(h), h, f]) for f, h in main], (s, 0, 0), HULL, 24, 7, .9, .5)
        pt = lambda f, h, o=0.: np.array([s * (float(fin_x(h)) + o), h, float(f)])
        for h, a, b in ((112, 297, 520), (138, 318, 520)):                # rails along it
            c, d = pt(F(a), h, .5), pt(F(b), h, .5); p.boxes(((c + d) / 2)[None], [[np.linalg.norm(d - c) / 2, .6, .6]], unit(d - c), X * s, np.cross(unit(d - c), X * s), PALE, .7, **look)
        for row, (y, a, b) in enumerate(((157.5, 366, 470), (155.0, 372, 512), (152.6, 385, 516))):                  # the lamps under the head
            q = np.arange(a, b, 4.6); q = q[rng.random(len(q)) < .72]; lit(p, np.array([pt(F(v), y - (v - a) * .018, .5) for v in q]), Z, X * s, Y, .62, .5, 1.0, WHITE)
        for px, h, w, t in ((385, 128, 8, 6), (450, 131, 5, 4), (430, 143, 6, 1.6), (480, 120, 6, 5), (340, 104, 9, 3)):
            c = pt(F(px), h); p.boxes((c + X * s * .4)[None], [[w, .6, t]], Z, X * s, Y, GREY, .5, **look)
            for q in np.arange(-w * .85, w * .86, 1.1): p.boxes((c + X * s * 1.1 + Z * q)[None], [[.28, .3, t * .84]], Z, X * s, Y, DARK * 1.7 if w > 6 else PALE, .6, **look)
        for px in (352, 362): p.turned(pt(F(px), 163, 0), X * s, np.array([(0, 1), (.5, 1), (.6, .7), (.3, .6), (.3, 0)]) * 2.0, [PALE, HULL, STEEL, DARK], 18, rough=.5, metal=.3)
        # The narrower neck between the upper house and the head.
        n = [(F(505), 132), (F(705), 132), (F(690), 158), (F(505), 165)]; armour(p, [(s * 22, h, f) for f, h in n], (s, 0, 0), .4, 1.6, 16, 4, GREY, along=Z, lights=2.0)
        c = np.array([s * 22.6, 139.5, F(610)]); q = np.arange(-24, 24, 2.0); lit(p, c + Z * q[:, None] + Y * rng.choice([0, 3.4], len(q))[:, None], Z, X * s, Y, .55, .42, 1, WHITE)
        for px in (520, 560, 610, 655, 690): p.boxes([[s * 22.8, 146, F(px)]], [[1.0, 1.0, 13]], Z, X * s, Y, PALE, .7, **look)
        p.boxes([[s * 23, 136.6, F(540)]], [[9, 1.4, 2.4]], Z, X * s, Y, HULL, .6, **look)
    gallery(p, (-22, float(F(706)) + 1), (22, float(F(706)) + 1), (132, 132), (156, 156), 5, 1.4, 5, crown=False)
    skin.add([(x, h, f) for x in (-22, 22) for f, h in ((F(505), 130), (F(705), 130), (F(690), 160), (F(505), 166))], ["head_neck"])
    # Its back: plates, slots with frames, and a great ribbed grille at the foot.
    lo, hi = np.array([0, 80., F(262)]), np.array([0, 170., F(350)]); up = unit(hi - lo); n = unit(np.cross(X, up)); n = n if n[2] < 0 else -n; T = np.linalg.norm(hi - lo)
    at = lambda t, x, o=0.: lo + up * np.reshape(t, (-1, 1)) * T + X * np.reshape(x, (-1, 1)) + n * np.reshape(o, (-1, 1))
    armour(p, [at(0, -fin_x(80))[0], at(0, fin_x(80))[0], at(1, fin_x(170))[0], at(1, -fin_x(170))[0]], n, .5, 1.0, 24, 7, PALE, along=up, lights=.6, clear=[(at(.18, 0)[0], 20)])
    grille = lambda t: 14.5 - t * 14
    p.quads(np.array([[at(.01, -14.4, .4)[0], at(.01, 14.4, .4)[0], at(.40, 9, .4)[0], at(.40, -9, .4)[0]]]), DARK, .4, outward=n[None], rough=.6, metal=.4)
    t = np.linspace(.03, .385, 24)
    for q in t: p.boxes(at(q, 0, 1.0), [[grille(q), .8, .75]], X, n, up, rgb("#6d6458"), .5, rough=.55, metal=.45, fine=.5)
    for s in (1, -1):
        a, b = at(0, s * 14.9, .8)[0], at(.41, s * 9.4, .8)[0]; e = unit(b - a); p.boxes(((a + b) / 2)[None], [[.9, 1.5, np.linalg.norm(b - a) / 2]], np.cross(n, e), n, e, PALE, .8, **look)
        for t_, x, w, h in ((.62, 12, 1.4, 14), (.78, 6, 5.5, 3.6), (.30, 21, 2.6, 6), (.14, 23, 2.4, 5), (.92, 14, 7, 2.2), (.50, 19, 1.6, 4)):
            p.boxes(at(t_, s * x, .5), [[w, .8, h]], X, n, up, GREY, .5, **look); p.boxes(at(t_, s * x, 1.2), [[w * .66, .5, h * .8]], X, n, up, DARK * 1.6 if h > 10 else HULL, .6, **look)
        lit(p, at(np.array([.55, .57, .59, .71]), s * np.array([4, 4, 4, 17])), X, n, up, .5, .4, 1, WHITE)
    p.boxes(at(.415, 0, 1.0), [[10.4, 1.4, 1.2]], X, n, up, PALE, .8, **look); p.boxes(at(.445, 0, .6), [[7, 1.6, 2.2]], X, n, up, HULL, .6, **look)
    armour(p, [(-24, 96, F(521)), (24, 96, F(521)), (23, 158, F(521)), (-23, 158, F(521))], Z, .4, .8, 18, 5, HULL, along=X, lights=.4)
    for h0, h1 in ((78, 112), (112, 140), (140, 171)):
        k = lambda h: float(np.interp(h, [80, 170], [F(262), F(350)])); skin.add([(s * fin_x(h), h, f) for s in (1, -1) for h in (h0, h1) for f in (k(h), F(520))], ["tower_back", "tower_neck"])


HX, HF, HR, TIP, NOSE_X = 81.0, float(F(755)), float(F(355)), float(F(830)), 24.0         # the head: half width, front and rear end of its sides, where the front comes to the nose
crest = lambda x, f: 178.5 + (-200 - np.asarray(f, float)) * .069 - .10 * np.abs(x)
sole = lambda x, f: 145.6 + (-198 - np.asarray(f, float)) * .10 + .195 * np.maximum(0, np.abs(x) - 35)


def head(p, skin):
    """The command head: a broad flat roof that hangs over walls full of machinery, and a nose with the bridge in the middle."""
    look = dict(rough=.6, metal=.2, fine=.7); OUT = 2.6
    kinds = dict(rooms=.24, blocks=.26, louvre=.14, works=.18, tanks=.10, drums=.05, guns=.03)
    for s in (1, -1):
        U = lambda x, f, t=0.: np.array([s * x, float(crest(x, f)) + t, f]); D = lambda x, f, t=0.: np.array([s * x, float(sole(x, f)) + t, f])
        clear = [((s * 61.9, float(crest(61.9, F(608))), float(F(608))), 21), ((s * 13, float(crest(13, F(820))), float(F(820))), 13)]
        roof = [U(0, TIP + 4), U(NOSE_X, TIP + OUT), U(HX + OUT, HF + 1), U(HX + OUT, HR - OUT), U(0, HR - OUT)]
        skin_plate(p, roof, Y, HULL, 30, 8, 2.4, .05, clear, scale=.75)
        for a, b in zip(roof[1:], roof[2:]):                               # its rim, and the shadow under it
            m = (a + b) / 2; out = np.array([m[0], 0, m[2] - (HF + HR) / 2]); p.quads(np.array([[a + Y * .5, b + Y * .5, b - Y * 1.5, a - Y * 1.5]]), PALE, .9, outward=out[None], rough=.6, metal=.14, fine=.8)
            i = unit([-out[0], 0, -out[2]]) * 6; p.quads(np.array([[a - Y * 1.5, b - Y * 1.5, b - Y * 1.5 + i, a - Y * 1.5 + i]]), GREY * .7, .5, outward=-Y[None], rough=.7, metal=.3)
        # A raised band along the slanting front of the roof, and a kerb across it further back.
        a, b = U(NOSE_X + 1, TIP - 1.5, .2), U(HX - 1, HF - 1.5, .2); e = unit(b - a); n = unit(np.cross(e, np.cross(Y, e))); p.boxes(((a + b) / 2 + np.array([-s * .3, .5, -2.2]))[None], [[np.linalg.norm(b - a) / 2, .7, 3.0]], e, n, np.cross(e, n), PALE, .8, **look)
        a, b = U(0, F(488), .3), U(HX + 1, F(488), .3); p.boxes(((a + b) / 2)[None], [[np.linalg.norm(b - a) / 2, 1.0, .9]], unit(b - a), Y, Z, HULL, .7, **look)
        # Its walls.
        roofy, soley = (lambda x, f: float(crest(x, f)) - 1.6), (lambda x, f: float(sole(x, f)) + 1.0)
        for (x0, z0), (x1, z1), n, l, k in (((NOSE_X, TIP), (HX, HF), (s * .25, 0, 1), .55, dict(blocks=.45, tank=.2, pump=.15, tray=.1, ribs=.1)), ((HX, HF), (HX, float(F(520))), (s, 0, 0), .35, dict(blocks=.4, louvre=.2, tray=.12, tank=.14, ribs=.14)), ((HX, float(F(520))), (HX, HR), (s, 0, 0), .3, dict(blocks=.4, louvre=.25, ribs=.25, tank=.1))):
            a, b = np.array([s * x0, soley(x0, z0), z0]), np.array([s * x1, soley(x1, z1), z1]); c, d = np.array([s * x1, roofy(x1, z1), z1]), np.array([s * x0, roofy(x0, z0), z0]); w = Lean(p, [a, b, c, d], n, HULL * .9, 20, 5, .5, .2); w.works(-w.long / 2 + 1, w.long / 2 - 1, l, k, crowd=1.5)
        strip(p, (HX, HR), (0, HR), s, soley, roofy, 4.0, 1.0, 4.6, kinds)
        a, b = D(NOSE_X, TIP - 1, 1.0), D(HX - 1, HF - 1, 1.0); e = unit(b - a); p.boxes(((a + b) / 2)[None], [[np.linalg.norm(b - a) / 2, 1.6, 1.0]], e, unit(np.cross(Y, e)) * (1 if unit(np.cross(Y, e))[2] > 0 else -1), Y, PALE, .7, **look)          # the sill
        # The underside: smooth plates in two slopes.
        for q in ([D(0, TIP), D(35, TIP - 5.6), D(35, HR), D(0, HR)], [D(35, TIP - 5.6), D(HX, HF), D(HX, HR), D(35, HR)]): armour(p, q, -Y + X * s * .1, .45, .6, 40, 11, HULL * .97, along=Z, lights=.3)
        # Boxes that stand out of the sides, as in the pictures, and a lamp or two on each.
        for px, y0, w, h, d in ((740, .5, 7, 6, 4), (690, .55, 5, 7, 3.4), (660, .35, 4, 5, 4.2), (560, .5, 9, 4, 3), (520, .55, 4, 8, 4.6), (470, .6, 10, 2.6, 2.6), (420, .4, 6, 5, 3), (380, .5, 5, 6, 3.6)):
            f = float(F(px)); y = float(sole(HX, f)) * (1 - y0) + float(crest(HX, f)) * y0; c = np.array([s * (HX - 1), y, f]); p.boxes((c + X * s * d / 2)[None], [[w, d / 2 + 1, h]], Z, X * s, Y, HULL, .6, **look); p.boxes((c + X * s * (d + .2))[None], [[w * .76, .25, h * .74]], Z, X * s, Y, PALE, .7, **look)
            q = np.arange(-w * .6, w * .6, 1.4); lit(p, np.array([c + X * s * (d + .5) + Z * v + Y * h * .2 for v in q]), Z, X * s, Y, .4, .3, 1, mood(1, .7)[0])
        for x, y, f, l, dx in ((HX - 2, .35, HF, 50, .10), (HX - 6, .62, HF + 2, 34, .16), (NOSE_X + 6, .25, TIP - 3, 30, .28)):                 # long antennae ahead
            o = np.array([s * x, float(sole(x, f)) * (1 - y) + float(crest(x, f)) * y, f]); w = unit((s * dx, -.03, 1)); p.boxes((o + w * 2)[None], [[1.3, 1.2, 3]], X, Y, Z, GREY, .6, **look)
            for t0, t1, r in ((0, .3, .55), (.3, .62, .36), (.6, .64, .6), (.64, 1, .16)): p.rods([o + w * l * t0], [o + w * l * t1], r, STEEL if r < .5 else HULL, 8, rough=.45, metal=.5)
        o = np.array([s * (HX - 4), float(crest(HX - 4, HR)) - 5, HR]); w = unit((s * .06, .03, -1)); p.rods([o], [o + w * 14], .5, HULL, 8, rough=.45, metal=.5); p.rods([o + w * 14], [o + w * 30], .16, STEEL, 8, rough=.45, metal=.5); lit(p, (o + w * 14.6)[None], X, -Z, Y, .5, .5, 1, SIGNAL, True)
        o = U(12, HR + 3); p.turned(o, Y, [(0, 1.2), (2, 1.0), (14, .16), (14.3, 0)], [PALE, HULL, STEEL], 10, rough=.5, metal=.4)
        for z0, z1 in ((0, 35), (35, HX)): skin.add([tuple(q(x, f)) for q in (U, D) for x, f in ((z0, TIP if z0 == 0 else TIP - 5.6), (z1, TIP - 5.6 if z1 == 35 else HF), (z1, HR), (z0, HR))], ["head_mid"] if z0 == 0 else ["head_wing_fore", "head_wing_aft"])
        # On the roof, as seen from above.
        for f, x, k, a, b, t in ((425, 95, "box", 3.4, 6, 90), (395, 40, "casing", 3, 7, 90), (430, 140, "launcher", 2, 7, 0), (520, 45, "bracket", 1.8, 9, 0), (570, 14, "grille", 3, 4, 0), (620, 60, "pad", 3, 4, 0), (680, 100, "ladder", 3, 8, 0), (700, 60, "pad", 6, 7, 0), (660, 150, "casing", 2.2, 5, 0), (745, 130, "bracket", 2, 6, 60), (640, 192, "box", 3, 3.4, 0), (500, 190, "box", 2.4, 5, 0)):
            fixture(p, s * x * K, float(F(f)), k, a, b, 1, t, base=lambda x_, f_: float(crest(x_, f_)), tall=.7)
        c = U(140 * K, F(668)); p.turned(c, Y, [(0, 5.2), (1.4, 5.2), (1.7, 4.6), (1.0, 4.2), (1.0, 0)], [HULL, PALE, STEEL, GREY], 26, rough=.5, metal=.25, fine=.5)
    c = np.array([0, float(crest(0, F(512))), F(512)]); p.turned(c, Y, [(0, 6.6), (1.2, 6.6), (1.6, 5.6), (2.2, 5.4), (3.2, 3.2), (3.6, 1.4), (5.0, 1.2), (5.0, 0)], [HULL, PALE, HULL, PALE, STEEL, HULL, STEEL], 28, rough=.5, metal=.25, fine=.5)
    nose(p, skin); domes(p, skin)


def nose(p, skin):
    """The middle of the head's front: the bridge in a deep recess between tall casings, with a round shaft under it that hangs below the head."""
    look = dict(rough=.6, metal=.2, fine=.7); f = float(F(842)); wide = 27.0
    y1, y0 = float(crest(0, TIP)) - 1, float(sole(0, TIP)) - 2
    B = lambda x, y, o=0.: np.array([x, y, f + o])
    p.box((0, (y0 + y1) / 2, f - 8), (2 * wide, y1 - y0, 14), GREY, .8, rough=.65, metal=.3, fine=.8); skin.add([(s * x, y, z) for s in (1, -1) for x, y in ((wide, y1), (wide, y0 + 9), (17, y0)) for z in (f - 14, f + 3)], ["bridge"])
    for s in (1, -1):
        for x, y, w, h, d in ((11.5, 172, 4.6, 5.2, 4.5), (11, 160.5, 4.2, 4.8, 6), (20.5, 169.5, 3.8, 6.2, 3.8), (21, 157.5, 4.4, 4.0, 5), (15.5, 151, 5.0, 3.0, 4), (25, 163, 1.8, 8, 2.4), (6.6, 150, 2.6, 5, 5.5)):
            p.boxes(B(s * x, y, d / 2 - 1)[None], [[w, d / 2 + 1, h]], X, Z, Y, HULL * rng.uniform(.95, 1.04), .6, **look); p.boxes(B(s * x, y, d + .2)[None], [[w * .78, .25, h * .76]], X, Z, Y, PALE, .7, **look)
            q = np.arange(-w * .6, w * .61, 1.3); q = q[:4] if (x, y) in ((11, 160.5), (21, 157.5)) else q[:2] if (x, y) == (20.5, 169.5) else q[:0]; lit(p, np.array([B(s * x + a, y - h * .45, d + .5) for a in q]), X, Z, Y, .4, .32, 1.0, WHITE)
        for a, b, w in (((wide + 1, y1 - 1), (wide + 1, y0 + 10), 1.1), ((wide + 1, y0 + 10), (17, y0), 1.1), ((17, y0), (0, y0), 1.1), ((wide + 1, y1), (0, y1 + 1), 1.4)):      # a heavy frame round it
            c, d = B(s * a[0], a[1], 1), B(s * b[0], b[1], 1); e = unit(d - c); u = np.cross(Z, e); p.boxes(((c + d) / 2)[None], [[np.linalg.norm(d - c) / 2 + .6, 3.0, w]], e, Z, u, PALE, .7, **look)
        k = 60; clutter(p, rng, np.array([B(s * a, b, -.6) for a, b in zip(rng.uniform(1, wide - 1, k), rng.uniform(y0 + 9, y1 - 2, k))]), X, Z, Y, rng.uniform(.4, 1.5, (k, 2)), rng.uniform(.8, 5, k), GREY, longest=4)
        p.turned(B(s * 7.6, 156.4, 5.5), Z, [(0, 1.5), (1.2, 1.5), (1.7, 1.2), (2.0, .6), (2.0, 0)], [HULL, HULL, HULL, GREY], 20, rough=.55, metal=.25); p.rods([B(s * 5.6, 160, 5.5)], [B(s * 7.6, 156.4, 5.5)], .8, GREY, 12, rough=.5, metal=.35)
        p.boxes(B(s * 3.9, 160.5, 9.2)[None], [[.7, .5, 5.4]], X, Z, Y, PALE, .7, **look); p.boxes(B(s * 5.2, y0 + 1, 5)[None], [[.9, 3.4, 5.0]], X, Z, Y, HULL, .6, **look)
        # Two flat sensor houses on the roof above it, with small domes.
        c = np.array([s * 13, float(crest(13, F(822))) + 1.8, float(F(822))]); p.box(c, (18, 3.4, 20), HULL, .8, **look); p.box(c + [0, 2.6, -1], (13, 2.0, 15), PALE, .6, **look); p.turned(c + [s * 1.0, 3.4, 4], Y, [(0, 2.4), (.6, 2.2), (1.5, 1.4), (1.9, 0)], [PALE] * 3, 20, rough=.5, metal=.15); skin.add([tuple(c + [a, b, z]) for a in (-9, 9) for b in (-2, 3.6) for z in (-10, 10)], ["bridge", "head_mid"])
        clutter(p, rng, c + np.stack([rng.uniform(-8, 8, 16), np.full(16, 1.7), rng.uniform(-9, 9, 16)], 1), X, Y, Z, rng.uniform(.3, 1.1, (16, 2)), rng.uniform(.4, 2, 16), GREY, longest=2.4)
        lit(p, [c + [a, .4, 10.1] for a in np.linspace(-6, 6, 6)], X, Z, Y, .5, .36, 1, WHITE)
    p.boxes(B(0, 172, 2.4)[None], [[6.4, 3.4, 4.2]], X, Z, Y, PALE, .7, **look); p.boxes(B(0, 171.4, 5.9)[None], [[5.4, .2, 1.3]], X, Z, Y, rgb("#10161a"), .8, rough=.2, metal=.5); lit(p, np.array([B(a, 171.4, 6.2) for a in np.linspace(-4.5, 4.5, 7)]), X, Z, Y, .5, .5, 1, rgb('#dfeaff'), True)
    p.boxes(B(0, 176.4, 3.4)[None], [[8.6, 3.0, 1.2]], X, Z, Y, HULL, .7, **look)
    p.boxes(B(0, 160, 4)[None], [[5.0, 5, 8.0]], X, Z, Y, HULL, .5, **look); p.rods([B(-5.6, 166.4, 8)], [B(5.6, 166.4, 8)], 1.5, PALE, 20, rough=.52, metal=.25, fine=.5); p.turned(B(0, 163, 9), Z, [(0, 1.5), (.6, 1.5), (.7, 1.0), (.3, .8), (.3, 0)], [PALE, HULL, STEEL, GREY], 20, rough=.5, metal=.3)      # the column in the middle
    p.boxes(B(0, 156.8, 9.3)[None], [[2.4, .4, 2.0]], X, Z, Y, PALE, .7, **look)
    c = B(0, y0 - 2.2, 3.4); p.boxes(c[None], [[4.6, 4.4, 5.6]], X, Z, Y, HULL, .55, **look); p.boxes((c + [0, 2.4, 4.6])[None], [[3.4, .5, 2.4]], X, Z, Y, PALE, .7, **look)                    # and the box that hangs below, with slats
    for q in np.arange(-4.6, -.4, .9): p.boxes((c + [0, q, 4.6])[None], [[3.6, .4, .25]], X, Z, Y, GREY, .6, **look)
    for s_ in (1, -1): p.boxes((c + [s_ * 4.8, .6, 0])[None], [[.4, 3.0, 3.6]], X, Z, Y, PALE, .7, **look)
    skin.hull([[(5.2 * np.cos(q), h, f + 1.5 + 5.2 * np.sin(q)) for q in np.arange(8) * np.pi / 4] for h in (y0 - 7.5, y0 + 8)], ["bridge"])


def domes(p, skin):
    """Two geodesic balls on ten-legged stands, with a spike over every leg."""
    b = bmesh.new(); bmesh.ops.create_icosphere(b, subdivisions=2, radius=1.0); ball = np.array([[(q.co.x, q.co.z, q.co.y) for q in f.verts] for f in b.faces]); b.free()
    for s in (1, -1):
        c = np.array([s * 61.9, 213.4, float(F(608))]); r = 17.8; foot = float(crest(61.9, c[2])); q = ball * r; q[:, :, 1] = np.maximum(q[:, :, 1], -r * .60)
        m = q.mean(1, keepdims=True); n = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); keep = np.linalg.norm(n, axis=1) > 1e-6; q, m, n = q[keep], m[keep], unit(n[keep]); n = n * np.sign(np.sum(n * m[:, 0], 1, keepdims=True))
        p.quads(np.concatenate([q, q[:, 2:]], 1) + c, HULL * .85, 1, outward=n, rough=.6, metal=.2)
        plate = m + (q - m) * .985 + n[:, None] * .14; p.quads(np.concatenate([plate, plate[:, 2:]], 1) + c, kit.tones(rng, len(q), PALE * 1.04, .012), 1, outward=n, rough=.46, metal=.14, fine=0)
        pick = np.flatnonzero(rng.random(len(q)) < .06); t = unit(np.cross(n[pick], Y + X * .01)); p.boxes(m[pick, 0] + n[pick] * .35 + c, np.stack([rng.uniform(.4, 1.2, len(pick)), np.full(len(pick), .2), rng.uniform(.3, .8, len(pick))], 1), t, n[pick], np.cross(t, n[pick]), HULL, .8, rough=.5, metal=.2, fine=.3)
        a = np.arange(10) * np.pi / 5; circle = lambda rad, h: np.stack([c[0] + rad * np.cos(a), np.full(10, float(h)), c[2] + rad * np.sin(a)], 1)
        p.turned(np.array([c[0], foot - 3, c[2]]), Y, [(0, 20.5), (3.4, 20.5), (4.4, 19.6), (4.4, 17.4), (5.6, 17.0), (5.6, 0)], [HULL, PALE, HULL, GREY, GREY], 40, rough=.6, metal=.2, fine=.7)
        low_, high_ = foot + 2.5, 203.4
        p.rods(circle(16.6, low_), circle(15.8, high_ + 1.5), .62, PALE, 10, rough=.45, metal=.4); p.rods(circle(13.4, low_), circle(8.2, high_), .5, PALE, 8, rough=.45, metal=.4); p.rods(circle(10.8, low_), circle(7.0, high_), .4, STEEL, 8, rough=.45, metal=.45)
        for t in (.2, .42, .62, .8): u, v = circle(13.4 - 5.2 * t, low_ + (high_ - low_) * t), circle(10.8 - 3.8 * t, low_ + (high_ - low_) * t); p.rods(u, np.roll(u, 1, 0), .26, HULL, 6, rough=.45, metal=.4); p.rods(u, v, .24, HULL, 6, rough=.45, metal=.4)
        p.rods([[c[0], low_, c[2]]], [[c[0], high_ + 2, c[2]]], 4.2, GREY, 20, rough=.55, metal=.35, fine=.5); p.turned(np.array([c[0], high_ - 1.2, c[2]]), Y, [(0, 8.6), (1.0, 9.4), (1.6, 14.2), (1.6, 0)], [STEEL, HULL, GREY], 32, rough=.5, metal=.3, fine=.5)
        a = a + .31; e = circle(16.2, 217) if False else np.stack([c[0] + 15.6 * np.cos(a), np.full(10, 219.4), c[2] + 15.6 * np.sin(a)], 1); w = np.stack([np.cos(a), a * 0, np.sin(a)], 1)
        p.rods(e - w * 1.6 - Y * .6, e + w * .7, .7, HULL, 10, rough=.5, metal=.35); p.rods(e + w * .5, e + w * .5 + Y * 6.5, .42, PALE, 8, rough=.5, metal=.35); p.rods(e + w * .5 + Y * 6.5, e + w * .5 + Y * 11, .15, STEEL, 6, rough=.45, metal=.5)
        k = 30; w = rng.uniform(0, 6.28, k); rr = rng.uniform(5, 19, k); clutter(p, rng, np.stack([c[0] + rr * np.cos(w), np.full(k, low_ + .1), c[2] + rr * np.sin(w)], 1), X, Y, Z, rng.uniform(.4, 1.3, (k, 2)), rng.uniform(.6, 3.4, k), GREY, longest=2.5)
        a8 = np.arange(8) * np.pi / 4; oct_ = lambda rad, h: [(c[0] + rad * np.cos(w), h, c[2] + rad * np.sin(w)) for w in a8]
        skin.hull([oct_(13.6, c[1] - r * .6), oct_(r * 1.02, c[1]), oct_(r * .76, c[1] + r * .7), oct_(3, c[1] + r)], ["dome"]); skin.hull([oct_(20, foot - 3), oct_(20, low_)], ["dome"]); skin.hull([oct_(15, low_), oct_(10, high_)], ["dome"])


# ---- the stern

DRIVES = [(0., "engine_centre"), (135., "engine_outer")]
BACK = -390.0


def nozzle(p, skin, x, zone):
    """One of the three engines: a wide smooth bell with four frames on its rim; inside, a ring of blades and a toothed throat with the core in it."""
    f0, f1, r = -382.0, -432.0, 42.0; c = np.array([x, 0, f0]); long = f0 - f1; blue = [rgb("#2a5a86"), rgb("#4a93d2"), rgb("#8fd0f6"), rgb("#dcf8ff")]
    prof = [(-.10, .40), (.0, .52), (.06, .56), (.10, .70), (.26, .85), (.46, .94), (.72, .99), (1.0, 1.0), (1.0, .968), (.74, .945), (.50, .865), (.34, .755), (.31, .735), (.24, .70), (.20, .47), (.30, .44), (.42, .40), (.44, .365), (.42, .33), (.32, .318), (.24, .31), (.22, 0)]
    tones_ = [STEEL, HULL, STEEL, PALE, PALE, PALE, PALE, PALE, GREY, blue[0] * 1.3, blue[0] * 1.2, blue[1] * .9, STEEL, blue[0], blue[1], HULL, STEEL, PALE, blue[1], blue[2], blue[3]]
    bell = lambda t: (1 - t) ** 1.5 * PALE + (1 - (1 - t) ** 1.5) * blue[0] * 1.35
    glow = [0] * 8 + [.05, .10, .20, .30, .10, .34, .42, .16, .12, .2, .7, 1.0, 1.0]
    k = prof.index((.74, .945)); m = prof.index((.34, .755)); q = np.linspace(0, 1, 13); inner = [(.968 - .02 * v - .193 * v ** 1.9) for v in q]; along = 1 - .66 * q
    prof = prof[:k - 1] + [(float(a), float(b)) for a, b in zip(along, inner)] + prof[m + 1:]; tones_ = tones_[:k - 1] + [bell(v) for v in np.linspace(.25, 1, 12)] + tones_[m:]; glow = glow[:k - 1] + list(np.linspace(.02, .24, 12)) + glow[m:]
    p.turned(c, -Z, np.array(prof) * [long, r], tones_, 96, rough=.42, metal=.3, fine=.8, glow=glow)
    k = 26; a = np.arange(k) * 2 * np.pi / k; d, e = np.stack([np.cos(a), np.sin(a), a * 0], 1), np.stack([-np.sin(a), np.cos(a), a * 0], 1); at = lambda t, q, d=d: c + d * (r * q) - Z * (long * t)
    A, B = at(.235, .49), at(.27, .69); D = unit(B - A); N = np.cross(e, D); N = N * -np.sign(N[:, 2:]); p.boxes((A + B) / 2 + N * 1.0, [[r * .035, 1.1, r * .09]], e, N, D, GREY, .6, rough=.4, metal=.5, glow=.10)               # the blades
    a2 = np.arange(24) * np.pi / 12; d2, e2 = np.stack([np.cos(a2), np.sin(a2), a2 * 0], 1), np.stack([-np.sin(a2), np.cos(a2), a2 * 0], 1); p.boxes(at(.40, .315, d2), [[r * .018, r * .045, long * .04]], e2, -d2, -Z, STEEL, .6, rough=.4, metal=.5, glow=.08)   # the teeth
    for t0, q0, t1, q1 in ((.98, .972, .75, .95), (.73, .945, .51, .87)):
        A, B = at(t0, q0), at(t1, q1); D = unit(B - A); N = np.cross(e, D); N = N * -np.sign(np.sum(N * d, 1, keepdims=True)); p.boxes(((A + B) / 2 + N * .2)[::2], [[.28, .4, np.linalg.norm(B - A, axis=1)[0] / 2]], e[::2], N[::2], D[::2], GREY, .7, rough=.4, metal=.45, glow=.03)
    for t, q in ((.46, .945), (.72, .995), (.97, 1.004)): p.turned(c - Z * long * t, -Z, [(-.6, r * q - .3), (0, r * q + .5), (.6, r * q)], HULL, 96, rough=.45, metal=.35, fine=.5)
    look = dict(rough=.5, metal=.3, fine=.5)
    for w in np.arange(4) * np.pi / 2:                                    # the frames, each a plate on the rim and a tapering bracket behind it
        D, E = np.array([np.cos(w), np.sin(w), 0]), np.array([-np.sin(w), np.cos(w), 0]); o = c - Z * long
        p.boxes((o + D * r * .985 + Z * 4)[None], [[7.4, 1.6, 6.5]], E, D, Z, PALE, .8, **look); p.boxes((o + D * r * .945 + Z * 3)[None], [[6.6, .5, 5.0]], E, -D, Z, PALE * 1.03, .8, **look)
        for q in (-1, 1): a_, b_ = o + D * r * .99 + E * q * 6.4 - Z * 1, o + D * r * 1.0 + E * q * 3.8 - Z * 15; u = unit(b_ - a_); p.boxes(((a_ + b_) / 2)[None], [[.6, .9, np.linalg.norm(b_ - a_) / 2]], np.cross(D, u), D, u, HULL, .7, **look)
        p.boxes((o + D * r - Z * 15.4)[None], [[4.6, .9, .9]], E, D, Z, PALE, .8, **look); p.boxes((o + D * r - Z * 8)[None], [[5.0, .5, .5]], E, D, Z, STEEL, .8, **look)
    ring = lambda q, z: [(x + q * np.cos(t), q * np.sin(t), z) for t in np.arange(12) * np.pi / 6]
    skin.hull([ring(r * .55, BACK), ring(r * .72, f0 - 3), ring(r * .95, f0 - long * .45), ring(r * 1.0, f1)], [zone])


def stern(p, skin):
    """The open stern: a wall deep between the plates, all machinery, with three engines before it."""
    look = dict(rough=.6, metal=.24, fine=.8); hi, lo = (lambda x: float(top(x, BACK)) - LIP - .4), (lambda x: float(bottom(x, BACK)) + LIP + .4)
    for s in (1, -1):
        for x0, x1 in ((0, 52), (52, 84), (84, 135), (135, 186), (186, 250), (250, 330)):
            a, b, l, h = (s * x1, BACK), (s * x0, BACK), (lo(x1), lo(x0)), (hi(x1), hi(x0))
            if s < 0: a, b, l, h = b, a, l[::-1], h[::-1]
            slab(skin, [(x0, BACK - 16), (x1, BACK - 16), (x1, BACK + 1), (x0, BACK + 1)], s, lambda x, f: hi(x), lambda x, f: lo(x), ["stern_core_upper", "stern_core_lower", "stern_flank"])
            for up, h_ in ((1, top), (-1, bottom)):                          # the inside of the plates over it
                e = lambda x, f, t: np.array([s * x, float(h_(x, f)) - up * t, f]); p.quads(np.array([[e(x0, BACK, LIP), e(x1, BACK, LIP), e(x1, STERN + 9, LIP), e(x0, STERN + 9, LIP)]]), GREY * .75, .5, outward=np.array([[0, -up, 0.]]), rough=.7, metal=.3, fine=.8)
                for x in np.arange(x0 + 6, x1, 14.):
                    if hi(x) - lo(x) > 16: a_, b_ = e(x, BACK, LIP + .6), e(x, STERN + 9, LIP + .6); p.boxes(((a_ + b_) / 2)[None], [[.8, 1.0, np.linalg.norm(a_ - b_) / 2]], X, -Y * up, unit(b_ - a_), HULL * .9, .5, **look)
        # The wall between, over and under the engines, tier on tier of machinery. Close to the bells it lies deeper.
        for x0, x1 in ((0, 46), (44, 92), (90, 136), (134, 182)): p.quads(np.array([[(s * x0, -46, BACK - 1), (s * x1, -46, BACK - 1), (s * x1, 46, BACK - 1), (s * x0, 46, BACK - 1)]]), GREY * .8, .6, outward=-Z[None], rough=.65, metal=.3, fine=.8)
        for cx in (0, 135):
            k = 130; w = rng.uniform(0, 2 * np.pi, k); r = rng.uniform(33, 54, k); q = np.stack([cx + r * np.cos(w), r * np.sin(w), np.full(k, BACK - 1.)], 1); q = q[(q[:, 0] > 0) & (np.abs(q[:, 1]) < 45)]; clutter(p, rng, q * [s, 1, 1], X, -Z, Y, np.exp(rng.normal(.4, .5, (len(q), 2))), rng.uniform(1, 9, len(q)), HULL, longest=5)
        out = lambda x: 44.5 if abs(x - 135) < 44 or x < 44 else 0.
        for x0, x1, part in ((1, 44, 1), (1, 44, -1), (44, 91, 0), (91, 135, 1), (135, 179, 1), (91, 135, -1), (135, 179, -1), (179, 222, 0), (222, 266, 0), (266, 312, 0)):
            l = [44.5 if part > 0 else lo(x) for x in (x0, x1)]; h = [-44.5 if part < 0 else hi(x) for x in (x0, x1)]
            if min(h[0] - l[0], h[1] - l[1]) < 1.5: h = [max(h[0], l[0] + .8), max(h[1], l[1] + .8)]
            n = max(1, round((h[0] - l[0] + h[1] - l[1]) / 2 / 11.5))
            for i in range(n):
                y = lambda q, t: l[q] + (h[q] - l[q]) * t / n
                w = Lean(p, [(s * x0, y(0, i), BACK - 13), (s * x1, y(1, i), BACK - 13), (s * x1, y(1, i + 1), BACK - 13), (s * x0, y(0, i + 1), BACK - 13)], -Z, HULL * .9, 22, 6, .5, .3)
                if w.tall > 4: w.works(-w.long / 2 + .4, w.long / 2 - .4, .5, dict(blocks=.34, pump=.2, tank=.18, louvre=.14, ribs=.08, tray=.06), crowd=1.4)
                if i: p.rods([(s * x0, y(0, i), BACK - 15)], [(s * x1, y(1, i), BACK - 15)], .7, STEEL, 10, rough=.5, metal=.4, fine=.4)
        # Dark grilles over the middle engine, and frames beside them.
        for x, y in ((12, 55), (32, 52), (52, 47.5)): c = np.array([s * x, y, BACK - 18]); p.boxes(c[None], [[8.6, 1.6, 7.2]], X, -Z, Y, PALE, .7, **look); p.boxes((c - Z * 1.7)[None], [[7.2, .2, 5.8]], X, -Z, Y, rgb("#332c26"), .6, rough=.6, metal=.4); q = np.arange(-6, 6.1, 1.5); p.boxes(c + X * q[:, None] - Z * 2.1, [[.22, .3, 5.6]], X, -Z, Y, rgb("#6d6458"), .6, **look)
        # Tall casings between the engines, and pumps with round ends.
        for x, y, w, h, d in ((67, 14, 8, 13, 17), (60, -28, 6, 8, 15), (76, -32, 6, 9, 16), (200, 12, 9, 8, 17), (228, -4, 8, 12, 16), (256, 3, 8, 8, 17), (290, 2, 9, 6, 16)):
            c = np.array([s * x, y, BACK - 6]); p.boxes((c - Z * d / 2)[None], [[w, d / 2, h]], X, -Z, Y, HULL, .5, **look); p.boxes((c - Z * (d + .3))[None], [[w * .74, .4, h * .76]], X, -Z, Y, PALE, .7, **look); clutter(p, rng, c - Z * (d + .6) + np.stack([rng.uniform(-w, w, 9) * .7, rng.uniform(-h, h, 9) * .7, np.zeros(9)], 1), X, -Z, Y, rng.uniform(.4, 1.5, (9, 2)), rng.uniform(.4, 2, 9), GREY, longest=4)
            lit(p, c - Z * (d + .75) + X * (np.arange(5) - 2)[:, None] * 1.5 + Y * h * .5, X, -Z, Y, .42, .3, 1, mood(1)[0])
        for x, y, r, l in ((72, 38, 4.6, 17), (186, -30, 4.6, 17), (240, 14, 5.0, 17), (40, -58, 5.4, 18), (16, -62, 4, 18)):
            p.turned(np.array([s * x, y, BACK - 6]), -Z, np.array([(0, 1), (.3, 1), (.31, .92), (.7, .92), (.71, 1.03), (.96, 1.03), (1, .9), (1, .74), (.95, .7), (.95, .2), (1.0, .16), (1.0, 0)]) * [l, r], [PALE, STEEL, HULL, STEEL, PALE, STEEL, STEEL, DARK, DARK, PALE, PALE], 28, rough=.5, metal=.32, fine=.6)
        for q in range(4):                                                  # bundles of pipes
            z = np.array([[s * (188 + 3 * q), 30 - q, BACK - 13], [s * (210 + 3 * q), 26 - q, BACK - 16], [s * (232 + 3 * q), 22 - q, BACK - 14], [s * 300, 8 - q, BACK - 12]]); p.rods(z[:-1], z[1:], 1.0, kit.tones(rng, 1, PALE, .06), 10, rough=.5, metal=.4, fine=.4)
        # The machine that looks out of the corner, beside the edge.
        c = np.array([s * 278, 1, float(F(228))]); p.box(c, (22, 13, 16), HULL, 1.0, **look); p.box(c - Z * 7, (15, 8, 8), PALE, .8, **look); skin.add([tuple(c + [a, b, z]) for a in (-11, 11) for b in (-6.5, 6.5) for z in (-10, 14)], ["stern_flank"]); lit(p, [c + [a, 1, -11.1] for a in np.linspace(-5, 5, 6)], X, -Z, Y, .5, .4, 1, AMBER)
    for x, zone in DRIVES:
        for s in ((1, -1) if x else (1,)): nozzle(p, skin, s * x, zone)


# ---- the belly and its hangar

def belly(p, skin):
    """Under the ship: a raised band along the keel, the ball of the reactor in it, and gear."""
    flat = float(bottom(0, BULB[0])) - 3; r, out = BULB[1], BULB[2]; R = (r * r + out * out) / (2 * out); c = np.array([0, flat - out + R, BULB[0]])
    for s in (1, -1):
        for plan in KEEL: raised(p, skin, plan, s, bottom, -1, level(3.0), 1.8, clear=[((0, flat, BULB[0]), r + 3)], tone=HULL * 1.02, big=50, small=9, busy=.7)
        line = [(69, F(1060)), (63, F(950)), (68, F(800)), (56, F(590)), (63, F(490)), (181, STERN)]
        for (x0, f0), (x1, f1) in zip(line, line[1:]):                      # the bright line along its edge
            a, b = (np.array([s * x, float(bottom(x, f)) - 3.0, float(f)]) for x, f in ((x0, f0), (x1, f1))); d = unit(b - a); p.boxes(((a + b) / 2)[None], [[.8, .9, np.linalg.norm(b - a) / 2]], np.cross(d, Y), -Y, d, PALE * 1.02, .8, rough=.6, metal=.15, fine=.7)
    q_max = np.degrees(np.arcsin(r / R)); on = lambda q, w, lift=0.: c + np.stack([np.sin(q) * np.cos(w), -np.cos(q), np.sin(q) * np.sin(w)], -1) * np.reshape(R + lift, (-1, 1) if np.ndim(lift) else ())
    steps = np.radians(np.linspace(q_max + 5, 0, 9)); p.turned(c, -Y, [((R - .5) * np.cos(q), (R - .5) * np.sin(q)) for q in steps], [HULL * .8] * 8, 96, rough=.6, metal=.3, fine=.8)
    for i in range(12):
        w0, w1 = (i + .008) * np.pi / 6, (i + .992) * np.pi / 6
        for j, (q0, q1) in enumerate(((q_max + 1, q_max * .62), (q_max * .612, q_max * .18))):
            p.sheet(lambda u, v: on(np.radians(q0 + (q1 - q0) * u), w0 + (w1 - w0) * v), 6, 7, (0, 1), (0, 1), HULL * rng.uniform(1.0, 1.04), lift=0, edge=.25, rough=.5, metal=.14, fine=.9)
        if i == 9: z = on(np.radians(np.linspace(q_max + 1, q_max * .16, 9)), np.full(9, i * np.pi / 6), .3); p.rods(z[:-1], z[1:], .9, PALE, 10, rough=.5, metal=.25, fine=.6)
    p.turned(c + [0, -R + .8, 0], -Y, [(0, 5), (.7, 4.8), (.9, 4), (.9, 0)], [HULL, HULL, HULL], 36, rough=.5, metal=.25, fine=.6)
    a12 = np.arange(12) * np.pi / 6; skin.hull([[tuple(z) for z in on(np.full(12, np.radians(q)), a12, .3)] for q in (q_max + 1, q_max * .6)] + [[(6 * np.cos(q), c[1] - R - .9, BULB[0] + 6 * np.sin(q)) for q in a12]], ["reactor_bulb"])
    for s in (1, -1):
        for f, x, k, a, b, t in ((1330, 125, "launcher", 4, 13, 0), (1440, 95, "drum", 3, 3, 0), (1465, 250, "ladder", 5, 14, 90), (1435, 245, "box", 4, 5, 0), (1318, 285, "box", 3, 4, 0), (1110, 245, "drum", 5, 7, 0), (1112, 205, "bracket", 8, 3, 0), (960, 230, "box", 5, 6, 0), (935, 235, "grille", 4, 5, 0), (890, 258, "bracket", 3, 5, 0), (985, 395, "ladder", 9, 6, 0), (925, 395, "grille", 8, 7, 0), (795, 410, "ladder", 8, 26, 90),
                                (745, 425, "casing", 4, 13, 0), (650, 335, "pad", 8, 7, 0), (640, 250, "launcher", 3, 8, 0), (500, 330, "box", 6, 6, 0), (420, 440, "casing", 3.6, 10, 0), (400, 300, "pad", 8, 8, 0), (330, 520, "grille", 5, 5, 0), (300, 640, "bracket", 3, 8, 0), (560, 500, "box", 5, 5, 0), (1620, 215, "bracket", 2.4, 6, 0), (1760, 120, "box", 4, 5, 0), (2000, 80, "grille", 3, 4, 0)):
            fixture(p, s * x * K, float(F(f)), k, a, b, -1, t)
    bay(p, skin)


def bay(p, skin):
    """The hangar: a long pit with arches along its sides, two rails with a crane, lit rooms at both ends, and doors in its ceiling to the racks above."""
    look = dict(rough=.58, metal=.22, fine=.7); f0, f1, w, ceil = BAY; low_ = lambda x, f: float(bottom(x, f)); r0, r1, rw, rtop = RACKS; warm = rgb("#ffe2ad")
    for s in (1, -1):
        W_ = X * s
        for x0, x1, a, b in ((rw, w, f0, f1), (0, rw, f0, r0), (0, rw, r1, f1)): armour(p, [(s * x0, ceil, a), (s * x1, ceil, a), (s * x1, ceil, b), (s * x0, ceil, b)], -Y, .4, .8, 16, 5, GREY * 1.05, along=Z, lights=0)
        for x in (13.4, 19.6): p.boxes([[s * x, ceil - .9, (f0 + f1) / 2]], [[.7, 1.0, (f1 - f0) / 2 - 1]], X, -Y, Z, HULL, .6, **look); p.boxes([[s * x, ceil - 2.0, (f0 + f1) / 2]], [[1.2, .25, (f1 - f0) / 2 - 1]], X, -Y, Z, PALE, .7, **look)
        z = np.arange(f0 + 5, f1 - 3, 5.6); lit(p, np.stack([np.full(len(z), s * 16.5), np.full(len(z), ceil - .8), z], 1), X, -Y, Z, .55, 1.8, 1, warm, True); p.boxes(np.stack([np.full(len(z), s * 16.5), np.full(len(z), ceil - .45), z], 1), [[1.0, .3, 2.2]], X, -Y, Z, STEEL, .5, rough=.5, metal=.4)
        n = 9; step = (f1 - f0) / n
        for i in range(n):                                                  # the side walls, arch by arch, with two rows of lamps
            a, b = f0 + i * step, f0 + (i + 1) * step; m = (a + b) / 2; y0 = low_(w, m) + 3.4; y1 = ceil - 1.4; h = y1 - y0; g = step / 2 - 1.3; q = lambda z, y, o=0.: np.array([s * (w + o), y, z], float); deep = 4.5
            p.quads(np.array([[q(a, y0 - 3, deep), q(b, y0 - 3, deep), q(b, y1 + 2, deep), q(a, y1 + 2, deep)], [q(a, low_(w, a) - .3), q(b, low_(w, b) - .3), q(b, y0), q(a, y0)]]), np.array([GREY * .8, PALE]), .6, outward=np.repeat(-W_[None], 2, 0), rough=.6, metal=.28, fine=.8)
            p.quads(np.array([[q(a, y0), q(b, y0), q(b, y0, deep), q(a, y0, deep)]]), GREY * .8, .6, outward=Y[None], rough=.6, metal=.3); p.quads(np.array([[q(a, y1), q(b, y1), q(b, y1 + 1.5), q(a, y1 + 1.5)]]), HULL, .7, outward=-W_[None], rough=.6, metal=.2)
            A, B = q(a, low_(w, a), -.3), q(a, ceil, -.3); p.boxes(((A + B) / 2)[None], [[1.0, 1.2, (B[1] - A[1]) / 2]], Z, -W_, Y, HULL, .7, **look); p.wedges([q(a, y1 - 3, -1.6)], [[.7, 1.1, 4]], Z, -W_, Y, PALE, .6, **look)
            for e in (-1, 1): p.quads(np.array([[q(m + e * g, y1 - 3.5, .1), q(m + e * g * .5, y1, .1), q(m + e * (g + .6), y1, .1), q(m + e * (g + .6), y1 - 3.5, .1)]]), HULL, .7, outward=-W_[None], rough=.6, metal=.2)
            lit(p, [q(m + v, y0 + .9, -.05 + deep - .2) for v in np.linspace(-g * .7, g * .7, 4)], Z, -W_, Y, .5, .34, 1, AMBER, True); lit(p, [q(m + v, y1 - 1.8, deep - .2) for v in np.linspace(-g * .6, g * .6, 3)], Z, -W_, Y, .8, .4, 1, warm, True)
            k = 14; clutter(p, rng, np.array([q(m + z_, y0 + h * y_, deep - .1) for z_, y_ in zip(rng.uniform(-g, g, k), rng.uniform(.05, .8, k))]), Z, -W_, Y, rng.uniform(.3, 1.3, (k, 2)), rng.uniform(.3, 2.0, k), GREY, longest=3)
            lit(p, [q(m + v, low_(w, m) + 1.5, -.12) for v in np.linspace(-g * .8, g * .8, 6)], Z, -W_, Y, .34, .3, 1, warm, True)
        a, b = (np.array([s * (w + 1.6), low_(w + 1.6, f) - .3, f]) for f in (f0 - 3, f1 + 3)); d = unit(b - a); nn = unit((s * FALL, -1, 0)); nn = unit(nn - d * (nn @ d)); p.boxes(((a + b) / 2)[None], [[1.7, 1.1, np.linalg.norm(b - a) / 2]], np.cross(d, nn), nn, d, PALE, .8, **look)
        for f in (f0 - 1.6, f1 + 1.6): a, b = np.array([0, low_(0, f) - .3, f]), np.array([s * (w + 3), low_(w + 3, f) - .3, f]); d = unit(b - a); nn = unit(np.cross(d, Z)); nn = nn * -np.sign(nn[1]); p.boxes(((a + b) / 2)[None], [[np.linalg.norm(b - a) / 2, 1.1, 1.7]], d, nn, Z, PALE, .8, **look)
        # End walls: rooms with rows of windows.
        for z, e in ((f0, 1), (f1, -1)):
            E = ((s * w, z + e * 4), (0, z + e * 4)); L = (low_(w, z) + .6, low_(0, z) + .6); same = (e > 0) == (s < 0); gallery(p, *(E if same else E[::-1]), L if same else L[::-1], (ceil, ceil), 3.6, 1.6, 4.6, dict(rooms=.5, blocks=.3, panels=.2), crown=False)
            p.boxes([[s * 9, -22, z + e * 4.6]], [[8, 1.2, 4]], X, Z * e, Y, HULL, .7, **look); lit(p, [[s * (3 + 2.0 * v), -22 + y, z + e * 5.95] for v in range(7) for y in (-1.6, .2, 2.0)], X, Z * e, Y, .72, .5, 1, rgb("#c4dcff"), True)
        skin.add([(s * x, y, f) for f in (f0, f1) for x in (w + 4, w + 9) for y in (ceil, low_(w + 6, f))], ["hangar", "hangar_wall"])
        p.boxes([[s * 8.0, ceil - 6.4, (f0 + f1) / 2]], [[.7, .9, (f1 - f0) / 2 - 5]], X, Y, Z, PALE, .7, **look)                                # the rails of the crane
        for z in np.arange(f0 + 8, f1 - 4, 14.): p.rods([[s * 8.0, ceil, z]], [[s * 8.0, ceil - 6, z]], .4, STEEL, 8, rough=.5, metal=.45)
        a, b = ceil + .6, rtop                                               # the room above
        x = rw; p.quads(np.array([[(s * x, a - .6, r0), (s * x, a - .6, r1), (s * x, b, r1), (s * x, b, r0)]]), GREY, .5, outward=-W_[None], rough=.6, metal=.3, fine=.8); k = 60; clutter(p, rng, np.stack([np.full(k, s * x), rng.uniform(a + 1, b - 1, k), rng.uniform(r0 + 1, r1 - 1, k)], 1), Z, -W_, Y, rng.uniform(.3, 1.4, (k, 2)), rng.uniform(.2, 1.0, k), GREY, longest=4)
        p.boxes([[s * 5.0, rtop - .7, (r0 + r1) / 2]], [[.7, .8, (r1 - r0) / 2]], X, -Y, Z, PALE, .7, **look)
        for z in np.arange(r0 + 6, r1 - 3, 11.4): p.rods([[s * 5.0, rtop - .7, z]], [[s * 5.0, rtop - 4.4, z]], .4, STEEL, 8, rough=.5, metal=.5); tie(p, skin, np.array([s * 5.0, rtop - 7.4, z]), ["hangar"])
        lit(p, [[s * 9.4, rtop - .1, z] for z in np.arange(r0 + 3, r1, 5)], X, -Y, Z, .4, 1.6, 1, rgb("#dce8ff"), True)
        p.boxes([[s * (rw + .7), ceil - .4, (r0 + r1) / 2]], [[.8, .9, (r1 - r0) / 2 + 1.2]], X, -Y, Z, PALE, .7, **look); lit(p, [[s * (rw + .7), ceil - 1.34, z_] for z_ in np.arange(r0 + 2, r1, 5)], X, -Y, Z, .35, .8, 1, AMBER, True)
    box_room(p, -rw, rw, ceil, rtop, r0, r1, GREY, ("y0", "x0", "x1"))
    z = 107.; y = ceil - 6.4                                               # the crane
    p.boxes([[0, y - 1.4, z]], [[9.4, 1.1, 1.6]], X, Y, Z, HULL, .7, **look); p.boxes([[0, y - 1.4, z + 5]], [[9.4, 1.1, 1.0]], X, Y, Z, HULL, .7, **look); p.box((3, y - 3.4, z + 2.4), (5, 3.4, 7), rgb("#b58b2e"), .5, **look); p.rods([[3, y - 5, z + 2.4]], [[3, y - 11, z + 2.4]], .18, STEEL, 6, rough=.4, metal=.6); p.box((3, y - 11.6, z + 2.4), (2, 1.2, 1.2), STEEL, .3, rough=.4, metal=.6)
    # A lit inner room on one side, and what stands about.
    for x, z, k in ((-14, 64, 1.0), (-14, 82, 1.0), (14, 122, .9)): c = np.array([x, ceil - 3.6, z]); p.box(c, (4 * k, 3, 9), PALE, .6, **look); p.box(c + [0, -.9, 5], (3.2 * k, 1.2, 2), HULL, .5, **look)


RACK_LEAF = [("rack_s", 1), ("rack_p", -1)]


def doors():
    out = {}; look = dict(rough=.52, metal=.3, fine=.5); r0, r1, rw, _ = RACKS; y = BAY[3]
    for name, s in RACK_LEAF:                                              # two leaves under the racks, which slide apart
        p = leaf(); p.box((s * rw / 2, y + .9, (r0 + r1) / 2), (rw - .3, 1.1, r1 - r0 - .4), GREY, .1, rough=.55, metal=.32, fine=.7)
        z = np.arange(r0 + 1.6, r1 - .8, 2.2); p.boxes(np.stack([np.full(len(z), s * rw / 2), np.full(len(z), y + .25), z], 1), [[rw / 2 - 1.0, .24, .6]], X, -Y, Z, kit.tones(rng, len(z), HULL, .05), .7, **look)
        for x in (.7, rw - .8): p.boxes([[s * x, y + .15, (r0 + r1) / 2]], [[.4, .35, (r1 - r0) / 2 - .4]], X, -Y, Z, PALE, .8, **look)
        lit(p, [[s * (rw / 2 + q), y - .24, v] for q in (-2.4, 2.4) for v in np.linspace(r0 + 6, r1 - 6, 5)], X, -Y, Z, .3, .3, 1, AMBER, True)
        p.skin.add([(s * a, h, f) for a in (.1, rw) for h in (y + .3, y + 1.5) for f in (r0, r1)]); openness(p, 10, 10, grain=.6); out["door_" + name] = p
    for name, s in (("s", 1), ("p", -1)):
        out["door_hatch_upper_" + name] = hatch(s, 1); out["door_hatch_lower_" + name] = hatch(s, -1)
    return out


# ---- turrets, and gear on the plates ahead of the terraces

def places():
    """Where every small and middling turret stands: (kind, x, f, side of the hull, heading, room it needs, what it stands on)."""
    out = [("quad", PX1 - .8, float(F(f)), 1, 90, 9, "two") for f in PITS] + [("quad", 477 * K, float(F(1140)), -1, 60, 9, "hull")]
    out += [("light", x * K, float(F(f)), 1, h, 5, w) for f, x, h, w in ((1105, 275, 60, "one"), (1542, 323, 55, "hull"), (1915, 175, 40, "hull"), (250, 850, 120, "hull"), (333, 395, 110, "one"), (442, 393, 90, "one"), (870, 105, 60, "three"))]
    out += [("light", x * K, float(F(f)), -1, h, 5, "hull") for f, x, h in ((1548, 318, 55), (1915, 172, 40), (256, 850, 120), (1385, 78, 90), (1690, 74, 40), (1290, 300, 80), (520, 420, 100))]
    return out


GUNS = places()


def foredeck(p, skin):
    """The large gear on the long plates ahead of the terraces and behind the wings."""
    for s in (1, -1):
        for f, x, k, a, b, t in ((1500, 140, "casing", 4.0, 12, 0), (1475, 95, "casing", 2.6, 8, 0), (1560, 60, "grille", 3, 5, 0), (1690, 90, "grille", 3, 5, 0), (1390, 330, "bracket", 3, 7, 0), (1300, 390, "box", 5, 6, 0), (1330, 250, "ladder", 8, 14, 90), (1290, 180, "pad", 6, 6, 0), (1250, 400, "grille", 4, 3, 0), (1230, 385, "box", 3, 3, 0), (1480, 280, "drum", 5, 8, 0), (1690, 225, "box", 5, 4, 0), (1800, 140, "box", 7, 9, 0), (1760, 185, "bracket", 3, 5, 0),
                                (1640, 170, "ladder", 6, 9, 90), (1980, 105, "grille", 3, 4, 0), (2060, 60, "pad", 4, 6, 0), (2160, 60, "bracket", 2, 5, 0), (2250, 30, "box", 3, 4, 0), (1420, 60, "pad", 5, 8, 0), (1580, 150, "pad", 7, 5, 0),
                                (310, 800, "casing", 5, 15, 0), (345, 640, "box", 7, 7, 0), (412, 640, "grille", 8, 9, 0), (375, 555, "grille", 6, 9, 0), (440, 560, "ladder", 6, 13, 90), (485, 560, "drum", 5, 5, 0), (335, 490, "box", 11, 11, 0), (395, 495, "bracket", 4, 5, 0), (560, 610, "pad", 7, 8, 0), (470, 610, "box", 4, 3, 0), (640, 560, "bracket", 2, 7, 0), (1060, 370, "pad", 8, 8, 0), (1130, 340, "box", 4, 3, 0), (1010, 400, "launcher", 3, 9, 0), (270, 560, "pad", 7, 6, 0), (265, 720, "grille", 5, 5, 0)):
            if all(np.hypot(x * K - g[1], F(f) - g[2]) > 9 for g in GUNS if g[3] > 0 and g[6] == "hull"): fixture(p, s * x * K, float(F(f)), k, a, b, 1, t)
        # A smooth band along the ridge, with a rail in the middle.
        for a, b in ((2380, 1905), (1895, 1655), (1645, 1405)):
            q = [np.array([s * x, float(top(x, F(f))) + .15, float(F(f))]) for f, x in ((a, 1), (b, 1), (b, 24), (a, 14))]; p.plates([np.array(q)], unit((s * RISE, 1, .085)), .8, PALE, rough=.58, metal=.14, fine=.9)


def build():
    ship, skin = Part(), Skin()
    for part in (hull, foredeck, edge, bow, wings, gun_deck, terraces, tower, head, stern, belly): part(ship, skin)
    parts = {"hull": ship, "light": turrets.victory_light(), "quad": turrets.victory_quad(), "twin": turrets.victory_twin(), "heavy": turrets.victory_heavy()}
    guns = []; on = dict(one=D1, two=D2, three=D3)
    for kind, x, f, up, heading, _, where in GUNS:
        for s in (1, -1):
            if where == "hull": n = unit((s * (RISE if up > 0 else FALL), up, up * .085)); y = ground(x, f) if up > 0 else under(x, f)
            else: y = float(on[where](x, f)); n = unit((s * {"one": .226, "two": .19, "three": .08}[where], 1, .08 if where != "three" else .125))
            guns.append((kind, np.array([s * x, y, f]) + n * (.5 if where != "two" else -SUNK + .1), n, s * heading))
    for s in (1, -1):
        for px, hx in FLANK: x, f = hx * K, float(F(px)); n = unit((s * RISE, 1, .07)); guns.append(("heavy", np.array([s * x, ground(x, f), f]) + n * 1.3, n, s * 90))
        guns.append(("twin", np.array([s * 9.85, 11.1, float(F(2427))]), unit((0, 1, 0)), s * 12))
    guns.append(("twin", np.array([0, -10.7, float(F(2435))]), unit((0, -1, 0)), 0))
    for px, y in AXIS: guns.append(("heavy", np.array([0, y, float(F(px))]), unit((0, 1, .03)), 0))
    order = ["light", "quad", "twin", "heavy"]; guns.sort(key=lambda g: order.index(g[0]))
    count = {k: sum(g[0] == k for g in guns) for k in order}; assert count == dict(light=28, quad=10, twin=3, heavy=9), count
    finish("vsd_victory_1", {**parts, **doors()}, skin, guns)
