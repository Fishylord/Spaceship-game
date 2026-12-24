"""What the ships of the Star Destroyer family are made of: walls full of machinery, plates, terraces, rooms and turret seats.
All of it draws from one source of chance: a ship calls seed() before it starts, so that it comes out the same every time."""
import numpy as np
from shape import *
import kit
from kit import Face, cladding, clutter, fittings, unit

HULL, PALE, GREY, DARK, STEEL = rgb("#abaeaf"), rgb("#bcbebd"), rgb("#8b8f91"), rgb("#363a3d"), rgb("#73787c")
WHITE, AMBER, BLUE, SIGNAL = rgb("#fff3dc"), rgb("#ffb44a"), rgb("#a9ccff"), rgb("#ff3a1c")
rng = np.random.default_rng(1)
X, Y, Z = np.eye(3)
NUDGE = .02


def seed(n):
    """Starts the chances afresh, in place: every function here holds on to the same source."""
    rng.bit_generator.state = np.random.default_rng(n).bit_generator.state


def lit(p, at, x, y, z, half=.3, tall=None, glow=.8, tone=WHITE, even=False):
    """Lit panes, facing y."""
    at = np.asarray(at, float).reshape(-1, 3)
    if len(at) == 0: return
    a, b = np.broadcast_to(np.asarray(x, float) * half, at.shape), np.broadcast_to(np.asarray(z, float) * (tall or half), at.shape)
    p.quads(np.stack([at - a - b, at + a - b, at + a + b, at - a + b], 1), tone, 1, outward=np.broadcast_to(y, at.shape), rough=.4, glow=glow if even else glow * rng.uniform(.35, 1, len(at)))


def mood(n, warm=.66):
    """Colours of windows: most of them white, some amber, some blue, hardly any red."""
    return np.array([WHITE, AMBER, BLUE, SIGNAL])[rng.choice(4, n, p=[warm, (.97 - warm) * .6, (.97 - warm) * .4, .03])]


class Wall:
    """A place to build machinery on: at(s, t, o) with s along it in metres, t upwards in metres from its foot, o outwards.
    a, b: plan points (x, f); the wall faces to the left of a -> b, seen from above. low, high: heights of foot and top at a and at b."""
    def __init__(self, a, b, low, high):
        self.a, self.b = np.asarray(a, float), np.asarray(b, float)
        self.low, self.high = np.asarray(low, float), np.asarray(high, float)
        self.long = float(np.hypot(*(self.b - self.a)))
        d = (self.b - self.a) / max(self.long, 1e-9)
        self.n = np.array([-d[1], 0, d[0]])
        self.d = unit([d[0] * self.long, (self.low[1] - self.low[0] + self.high[1] - self.high[0]) / 2, d[1] * self.long])      # along it, halfway between the slopes of foot and top
        self.v = unit(Y - self.d * self.d[1])
        self.tall = float((self.high - self.low).mean())

    def height(self, s): u = np.asarray(s, float) / self.long; return (self.high[0] - self.low[0]) * (1 - u) + (self.high[1] - self.low[1]) * u

    def at(self, s, t, o=0.):
        """t from 0 to 1."""
        s, t, o = (np.asarray(q, float).reshape(-1, 1) for q in np.broadcast_arrays(s, t, o))
        u = s / self.long
        xf = self.a + (self.b - self.a) * u
        h0, h1 = self.low[0] + (self.low[1] - self.low[0]) * u, self.high[0] + (self.high[1] - self.high[0]) * u
        return np.hstack([xf[:, :1], h0 + (h1 - h0) * t, xf[:, 1:]]) + self.n * o


def runs(long, short, most, gap=0.0):
    """Cuts a length into uneven pieces: (from, to)."""
    out, s = [], 0.0
    while s < long - .5:
        e = min(long, s + np.exp(rng.uniform(np.log(short), np.log(most))))
        if long - e < short * .7: e = long
        out.append((s, e - (gap if e < long else 0))); s = e
    return out


# ---- what stands in the walls between two decks

def storey(p, w, s0, s1, t0, t1, deep, kind, lights=1.0):
    """One stretch of one storey of a wall, from s0 to s1 and t0 to t1 (parts of the height). The wall's back lies at o = 0, its ledges reach to `deep`."""
    d, n, v, at = w.d, w.n, w.v, w.at
    L, m = s1 - s0, (s0 + s1) / 2
    h = float(w.height(m)) * (t1 - t0)                                  # its height in metres
    if L < 2.5 or h < 1.2: return
    mid = (t0 + t1) / 2
    tone = GREY * rng.uniform(.92, 1.16)
    look = dict(rough=.6, metal=.22, fine=.6)

    def row(step, edge=.6):
        k = max(1, int((L - 2 * edge) / step)); return s0 + L / 2 + (np.arange(k) - (k - 1) / 2) * step
    def panes(o, step=1.5, rows=1, part=.8, size=.42, height=mid):
        s = row(step); s = s[rng.random(len(s)) < part]
        for j in range(rows):
            q = s[rng.random(len(s)) < .85]
            if len(q): lit(p, at(q, np.clip(height + (j - (rows - 1) / 2) * 1.5 / max(h, 1) * (t1 - t0), t0 + .02, t1 - .02), o), d, n, v, size, size * .72, .95, mood(1)[0] if rng.random() < .8 else mood(len(q)))
    if kind == "louvre":                                                # a long casing with upright fins
        o = deep * rng.uniform(.5, .82); g = h * .40
        p.boxes(at(m, mid, o / 2), [[L / 2 - .3, o / 2, g]], d, n, v, tone * 1.05, .5, **look)
        s = row(rng.choice([1.1, 1.5, 2.1]), 1.0)
        p.boxes(at(s, mid, o + .35), [[.22, .4, g * .72]], d, n, v, tone * 1.12, .6, **look)
        for q in (-1, 1): p.boxes(at(m, mid, o + .3) + v * g * .86 * q, [[L / 2 - .5, .45, .28]], d, n, v, PALE, .7, **look)
    elif kind == "drums":                                               # round posts side by side on a low ledge
        r = min(2.7, h * .36) * rng.uniform(.75, 1); s = row(r * rng.uniform(2.3, 3.2), r)
        o = max(r * 1.1, deep * rng.uniform(.45, .75) - r)
        c = at(s, t0, o)
        up = h * rng.uniform(.45, .8)
        p.rods(c, c + v * up, r, kit.tones(rng, len(s), tone * 1.1, .05), 14, rough=.5, metal=.3, fine=.5)
        p.rods(c + v * up, c + v * (up + h * .08), r * .72, STEEL, 12, rough=.5, metal=.45, fine=.4)
        p.rods(c + v * up * .5, c + v * up * .62, r * 1.08, tone * .8, 14, rough=.5, metal=.4, fine=.4)
        if rng.random() < .45: lit(p, c + v * up * .78 + n * (r + .06), d, n, v, .4, .26, .9, mood(1)[0])
    elif kind == "rooms":                                               # a dark band of rooms with rows of windows
        o = deep * rng.uniform(.45, .9); g = h * .42
        p.boxes(at(m, mid, o / 2), [[L / 2 - .4, o / 2, g]], d, n, v, tone * rng.uniform(.85, 1.1), .5, **look)
        p.boxes(at(m, mid, o + .12), [[L / 2 - 1.0, .16, g * .55]], d, n, v, DARK * 1.3, .6, rough=.6, metal=.3)
        panes(o + .34, 1.5, max(1, int(h / 2.8)), .75)
        for q in row(max(5., L / 5)): p.boxes(at(q, mid, o + .35), [[.3, .4, g]], d, n, v, PALE * .96, .6, **look)
    elif kind == "panels":                                              # leaning plates between upright ribs, with a niche in some of them
        step = rng.uniform(7, 12); k = max(1, int(round(L / step))); step = L / k
        o0, o1 = deep * rng.uniform(.62, .8), deep * rng.uniform(.30, .45)
        for i in range(k):
            c0, c1 = s0 + i * step + .35, s0 + (i + 1) * step - .35
            q = np.concatenate([at(c0, t0, o0), at(c1, t0, o0), at(c1, t1, o1), at(c0, t1, o1)])
            N = unit(np.cross(q[1] - q[0], q[3] - q[0])); N = N if N @ n > 0 else -N
            p.quads(q[None], PALE * rng.uniform(.93, 1.0), .85, outward=n[None], rough=.6, metal=.16, fine=.8)
            c = q.mean(0); u = unit(q[3] - q[0]); g = np.linalg.norm(q[3] - q[0]) / 2
            z = rng.random()
            if z < .38:                                                # a niche with small machinery
                a, b = (c1 - c0) * .34, g * .62
                p.boxes((c + N * .1)[None], [[a, .18, b]], d, N, u, DARK * 1.3, .5, rough=.6, metal=.3)
                for e, f in ((a, 0), (-a, 0)): p.boxes((c + d * e + N * .25)[None], [[.24, .35, b]], d, N, u, PALE, .7, **look)
                for f in (b, -b): p.boxes((c + u * f + N * .25)[None], [[a + .2, .35, .24]], d, N, u, PALE, .7, **look)
                e = 7
                clutter(p, rng, c + d * rng.uniform(-a * .8, a * .8, (e, 1)) + u * rng.uniform(-b * .8, b * .8, (e, 1)) + N * .25, d, N, u, rng.uniform(.25, .9, (e, 2)), rng.uniform(.4, 1.5, e), STEEL, longest=2.5)
            elif z < .55:                                              # a round cover
                r = min((c1 - c0) * .33, g * .7)
                p.turned(c + N * .02, N, np.array([(0, 1), (.18, 1), (.26, .86), (.26, .7), (.12, .66), (.12, .3), (.4, .22), (.4, 0)]) * r, [PALE, PALE, HULL, DARK, STEEL, STEEL, PALE], 20, rough=.5, metal=.3, fine=.4)
            elif z < .8: lit(p, c + d * (np.arange(3) - 1)[:, None] * 1.6 + N * .12 + u * g * .3, d, N, u, .4, .28, .9, mood(1)[0])
            else: p.boxes((c + N * .2)[None], [[(c1 - c0) * .3, .22, g * .5]], d, N, u, HULL, .7, **look)
        for q in s0 + np.arange(k + 1) * step:
            q = np.clip(q, s0 + .4, s1 - .4)
            a, b = at(q, t0, o0 + .5)[0], at(q, t1, o1 + .5)[0]
            u = unit(b - a); p.boxes(((a + b) / 2)[None], [[.42, .7, np.linalg.norm(b - a) / 2]], d, unit(np.cross(u, d)) * (1 if unit(np.cross(u, d)) @ n > 0 else -1), u, HULL, .7, **look)
    elif kind == "tanks":                                               # long tanks lying along the wall
        r = min(2.6, h * .34); k = 1 if h < 5 else int(rng.integers(1, 3))
        for j in range(k):
            o = r * 1.2 + deep * rng.uniform(.1, .3); t = t0 + (t1 - t0) * ((j + .5) / k); tone = kit.tones(rng, 1, PALE, .05)[0]
            q = r * (1 if k == 1 else .8)
            p.rods(at(s0 + 1.4, t, o), at(s1 - 1.4, t, o), q, tone, 16, rough=.5, metal=.3, fine=.5)
            p.rods(at(s0 + .5, t, o), at(s1 - .5, t, o), q * .66, STEEL, 12, rough=.5, metal=.5, fine=.4)
            c = row(rng.uniform(3.5, 6), 2.2)
            p.rods(at(c - .3, t, o), at(c + .3, t, o), q * 1.09, tone * .82, 16, rough=.5, metal=.4, fine=.4)
            p.boxes(at(c, t, o / 2), [[.5, o / 2, q * .9]], d, n, v, GREY * .9, .4, **look)
    elif kind == "arches":                                              # round-backed ribs, standing close together
        r = h * .46; s = row(max(2.0, r * rng.uniform(.75, 1.0)), 1.0); o = deep * rng.uniform(.2, .4)
        p.rods(at(s - .45, mid, o), at(s + .45, mid, o), r, kit.tones(rng, len(s), PALE, .04), 18, rough=.55, metal=.22, fine=.5)
        p.boxes(at(m, mid, o * .5 + .3), [[L / 2 - .4, o * .5 + .3, r * .8]], d, n, v, GREY * .8, .4, **look)
        p.rods(at(s0 + .5, mid, o + r * .62), at(s1 - .5, mid, o + r * .62), r * .16, STEEL, 8, rough=.5, metal=.5)
    elif kind == "guns":                                                # small mounts on a ledge, for the eye only
        o = deep * .62; s = row(rng.uniform(5.5, 9), 2); r = min(1.6, h * .26)
        c = at(s, t0, o)
        p.rods(c, c + v * h * .30, r, HULL, 12, rough=.5, metal=.3, fine=.4); p.rods(c + v * h * .30, c + v * h * .42, r * .7, STEEL, 10, rough=.5, metal=.5)
        p.boxes(c + v * h * .55, [[r * .8, r * .9, h * .14]], d, n, v, PALE, .7, **look)
        for q in (-.4, .4): p.rods(c + v * h * .55 + d * r * q, c + v * h * .60 + d * r * q + n * r * 3.2, .16, STEEL, 6, rough=.4, metal=.6)
        k = max(2, int(L * h * .03)); clutter(p, rng, at(rng.uniform(s0 + 1, s1 - 1, k), rng.uniform(t0 + .1 * (t1 - t0), t1 - .1 * (t1 - t0), k), 0), d, n, v, rng.uniform(.5, 1.8, (k, 2)), rng.uniform(.2, .45, k) * deep, tone, longest=4)
    elif kind == "blocks":                                              # big closed casings of different size
        s = s0
        while s < s1 - 1.5:
            q = min(rng.uniform(3, 11), s1 - s); o = deep * rng.uniform(.4, .95); g = h * rng.uniform(.3, .46)
            c = at(s + q / 2, np.clip(t0 + g / h * (t1 - t0) + .01, t0, t1), 0)[0]
            p.boxes((c + n * o / 2)[None], [[q / 2 - .25, o / 2, g]], d, n, v, kit.tones(rng, 1, HULL, .06), .5, **look)
            p.boxes((c + n * (o + .18))[None], [[q / 2 - .8, .2, g * .74]], d, n, v, kit.tones(rng, 1, PALE, .05), .7, **look)
            e = int(rng.integers(2, 6)); f = c + n * (o + .38) + d * rng.uniform(-q * .35, q * .35, (e, 1)) + v * rng.uniform(-g * .6, g * .6, (e, 1))
            if rng.random() < .35 * lights and q > 3: lit(p, c + n * (o + .42) + d * (np.arange(max(2, int(q / 1.8))) - max(2, int(q / 1.8)) / 2 + .5)[:, None] * 1.4, d, n, v, .4, .28, .95, mood(1)[0])
            else: clutter(p, rng, f, d, n, v, rng.uniform(.2, .8, (e, 2)), rng.uniform(.2, .8, e), tone, longest=2)
            s += q
    else:                                                               # "works": loose machinery, with pipes along it
        k = int(L * h * .16) + 3
        clutter(p, rng, at(rng.uniform(s0 + .6, s1 - .6, k), rng.uniform(t0 + .06 * (t1 - t0), t1 - .06 * (t1 - t0), k), 0), d, n, v, np.clip(np.exp(rng.normal(-.05, .5, (k, 2))) * [1.4, .8], .3, min(3.5, h * .4)), rng.uniform(.2, .8, k) * deep, tone, longest=6)
        for j in range(int(rng.integers(1, 4))):
            t = t0 + (t1 - t0) * rng.uniform(.15, .85); r = rng.uniform(.2, .5)
            p.rods(at(s0 + .5, t, deep * .45), at(s1 - .5, t, deep * .45), r, tone * rng.uniform(.85, 1.2), 8, rough=.5, metal=.5, fine=.3)
            c = row(rng.uniform(4, 8)); p.boxes(at(c, t, deep * .24), [[.35, deep * .24, r * 1.8]], d, n, v, tone * .8, .5, **look)
        if lights and rng.random() < .5: panes(deep * .5, 1.5, 1, .5)


STOREYS = dict(louvre=.13, drums=.13, rooms=.15, panels=.12, tanks=.08, arches=.06, guns=.07, blocks=.13, works=.13)


def gallery(p, a, b, low, high, deep=6.0, lights=1.0, tier=5.2, kinds=None, tone=GREY, crown=True):
    """A wall between two decks, `deep` behind the line a -> b. It is put together from sections, each with storeys and ledges of its own height, so that no line runs on for long; casings that stand out hide the joints."""
    w = Wall(a, b, low, high)
    if w.long < 3 or w.tall < 1: return
    base = w.at([0, w.long, w.long, 0], [0, 0, 1, 1], -deep)
    p.quads(base[None], DARK * 1.4, .6, outward=w.n[None], rough=.7, metal=.35, fine=.7)
    w.a = w.a - w.n[[0, 2]] * deep; w.b = w.b - w.n[[0, 2]] * deep      # from here on o counts from the back wall
    names, odds = zip(*(kinds or STOREYS).items()); odds = np.array(odds) / sum(odds)
    d, n, v = w.d, w.n, w.v
    whole = max(1, int(round(w.tall / tier)))
    parts = runs(w.long, 16, 64) if w.long > 40 else [(0.0, w.long)]
    before = 0
    for part, (e0, e1) in enumerate(parts):
        options = [q for q in range(max(1, whole - 2), whole + 1) if q != before] or [whole]
        levels = before = int(rng.choice(options))
        share = rng.dirichlet(np.full(levels, 7.0)); cut = np.concatenate([[0], np.cumsum(share)]); cut[-1] = 1
        reach = deep * rng.uniform(.72, 1.0)                               # some sections stand further back than others
        for i in range(levels):
            t0, t1 = cut[i], cut[i + 1]
            for s0, s1 in runs(e1 - e0, 7, 34):
                storey(p, w, e0 + s0, e0 + s1, t0 + .02 / levels, min(.99, t1), reach, names[rng.choice(len(names), p=odds)], lights)
            # The ledge under it: a thin deck with a turned-up rim, and small brackets below.
            for s0, s1 in runs(e1 - e0, 14, 60, 1.0) if i else []:
                if rng.random() < .12: continue
                s0, s1 = e0 + s0 + .3, e0 + s1 - .3
                o = reach * rng.choice([.66, .84, .98], p=[.3, .35, .35]); m, L = (s0 + s1) / 2, s1 - s0
                shade = HULL * rng.uniform(.92, 1.08)
                p.boxes(w.at(m, t0, o / 2), [[L / 2, o / 2, .34]], d, n, v, shade, .6, rough=.6, metal=.18, fine=.8)
                p.boxes(w.at(m, t0, o - .2) + v * .55, [[L / 2, .2, .5]], d, n, v, PALE * .98, .7, rough=.6, metal=.18, fine=.6)
                z = rng.random()
                if z < .30:
                    s = np.arange(s0 + 1, s1 - 1, rng.choice([2.4, 3.4]))
                    if len(s): p.boxes(w.at(s, t0, o * .72) - v * .75, [[.24, o * .25, .5]], d, n, v, shade * .85, .5, rough=.6, metal=.3, fine=.4)
                elif z < .55:
                    s = np.arange(s0 + 2, s1 - 2, rng.uniform(4, 7))
                    if len(s): p.rods(w.at(s, t0, o * .66) - v * 1.1, w.at(s, t0, o * .66), min(1.4, o * .3), shade * .95, 12, rough=.5, metal=.3, fine=.4)
                k = int(L / 3.6)                                          # and what lies on it
                clutter(p, rng, w.at(rng.uniform(s0 + 1, s1 - 1, k), t0, rng.uniform(.45, .9, k) * o) + v * .36, d, v, n, np.clip(np.exp(rng.normal(-.5, .4, (k, 2))), .2, 1.5), rng.uniform(.3, 1.6, k), GREY, longest=3)
        # Between two sections: a tower of casings, a shaft with pipes, or a leaning rib.
        if part:
            s, z, H = e0, rng.random(), float(w.height(e0)); c = w.at(s, 0, 0)[0]
            if z < .45:
                g, t = rng.uniform(1.6, 4.2), 0.0
                while t < .97:
                    q = min(rng.uniform(.2, .55), 1 - t); o = deep * rng.uniform(.82, 1.06); m = c + v * H * (t + q / 2)
                    p.boxes((m + n * o / 2)[None], [[g * rng.uniform(.8, 1), o / 2, H * q / 2 - .15]], d, n, v, kit.tones(rng, 1, PALE, .05), .5, rough=.6, metal=.18, fine=.8)
                    p.boxes((m + n * (o + .16))[None], [[g * .62, .2, H * q * .34]], d, n, v, HULL, .7, rough=.6, metal=.2, fine=.6)
                    if rng.random() < .5: k = max(2, int(g / .8)); lit(p, m + n * (o + .4) + v * H * q * .1 + d * (np.arange(k) - (k - 1) / 2)[:, None] * 1.3, d, n, v, .4, .28, .95, mood(1)[0])
                    t += q
            elif z < .75:
                g = rng.uniform(2.0, 3.4); p.boxes((c + v * H / 2 + n * deep * .25)[None], [[g, deep * .26, H / 2]], d, n, v, DARK * 1.3, .4, rough=.65, metal=.35)
                for q in np.linspace(-g * .7, g * .7, int(rng.integers(2, 5))): p.rods([c + d * q + n * deep * .66], [c + d * q + n * deep * .66 + v * H * .98], rng.uniform(.35, .8), kit.tones(rng, 1, PALE, .06), 10, rough=.5, metal=.4, fine=.4)
                for t in np.linspace(.12, .88, max(2, int(H / 5))): p.boxes((c + v * H * t + n * deep * .6)[None], [[g + .4, deep * .24, .5]], d, n, v, HULL, .6, rough=.6, metal=.25, fine=.5)
            else:
                lean = unit(v * H - n * deep * .5); m = c + v * H / 2 + n * deep * .66; f = unit(np.cross(d, lean)); f = f if f @ n > 0 else -f
                p.boxes(m[None], [[1.3, deep * .30, np.hypot(H, deep * .5) / 2]], d, f, lean, PALE, .6, rough=.6, metal=.18, fine=.8); p.boxes((m + f * deep * .32)[None], [[.6, .3, H * .4]], d, f, lean, HULL, .7, rough=.6, metal=.2, fine=.6)
    if crown:                                                             # brackets right under the roof
        s = np.arange(2.5, w.long - 2, 6.5)
        c = w.at(s, 1.0, deep * .5)
        p.wedges(c - v * 1.0, [[.35, 1.0, deep * .48]], d, -v, n, HULL * .9, .5, rough=.6, metal=.2, fine=.5)


def trench_wall(p, a, b, low, high, deep, lights=1.0, dense=1.0, reach=.9):
    """The machinery in the slit between the two halves of the hull: things of every size, far bigger than those in the walls above. The wall's back lies on a -> b."""
    w = Wall(a, b, low, high)
    if w.long < 4: return
    d, n, v, at = w.d, w.n, w.v, w.at
    p.quads(at([0, w.long, w.long, 0], [0, 0, 1, 1], 0)[None], DARK * 1.1, .5, outward=n[None], rough=.7, metal=.35, fine=.8)
    look = dict(rough=.58, metal=.26, fine=.7)
    H = w.tall
    s = 0.0
    while s < w.long - 3:
        L = min(np.exp(rng.uniform(np.log(7), np.log(30))) / dense ** .3, w.long - s); m = s + L / 2
        z, tone = 1.0 if L < 8 else rng.random(), GREY * rng.uniform(.95, 1.25)
        o = deep * rng.uniform(.45, reach)
        if z < .15:                                                       # a house with rows of windows, stepped back at the top
            g = H * rng.uniform(.26, .42)
            p.boxes(at(m, .06, o / 2) + v * g * .55, [[L / 2 - .4, o / 2, g * .55]], d, n, v, tone * 1.05, .5, **look)
            p.boxes(at(m, .06, o * .38) + v * g * 1.45, [[L / 2 * .72, o * .38, g * .42]], d, n, v, tone, .5, **look)
            q = np.arange(s + 1.6, s + L - 1.4, 1.7)
            for r in np.arange(1.3, g * 1.0, 1.9):
                k = q[rng.random(len(q)) < .8 * lights]
                if len(k): lit(p, at(k, .06, o + .05) + v * r, d, n, v, .36, .26, 1.0, mood(1, .5)[0])
            q = np.arange(s + 1, s + L - 1, 1.5); p.boxes(at(q, .06, o + .3) + v * g * 1.02, [[.3, .4, .7]], d, n, v, PALE, .6, **look)
            clutter(p, rng, at(rng.uniform(s + 1, s + L - 1, 8), .06, rng.uniform(.5, .9, 8) * o) + v * g * 1.1, d, v, n, rng.uniform(.4, 1.6, (8, 2)), rng.uniform(.6, 2.4, 8), STEEL, longest=4)
        elif z < .34:                                                     # a great tank lying along the wall, with bands and a cap
            r = H * rng.uniform(.17, .27); c = o - r
            p.rods(at(s + 2, .08, c) + v * r, at(s + L - 2, .08, c) + v * r, r, PALE * rng.uniform(.9, 1), 24, rough=.5, metal=.28, fine=.7)
            for e in (-1, 1):
                q = at(m, .08, c)[0] + v * r + d * e * (L / 2 - 2)
                p.turned(q, d * e, np.array([(0, 1.06), (.22, 1.06), (.22, .86), (.5, .62), (.55, .3), (.75, .26), (.75, 0)]) * r, [STEEL, PALE, HULL, STEEL, STEEL, GREY], 24, rough=.5, metal=.35, fine=.5)
            for q in np.arange(s + 4, s + L - 3, rng.uniform(3.5, 6)): p.rods(at(q - .5, .08, c) + v * r, at(q + .5, .08, c) + v * r, r * 1.06, STEEL, 24, rough=.5, metal=.45, fine=.5)
            p.boxes(at(m, .08, c), [[L / 2 - 3, r * .7, .9]], d, n, v, GREY, .5, **look)
            q = rng.uniform(s + 3, s + L - 3, 6); clutter(p, rng, at(q, .08, c) + v * r * 2, d, v, n, rng.uniform(.4, 1.3, (6, 2)), rng.uniform(.5, 1.8, 6), STEEL, longest=3)
        elif z < .54:                                                     # drums standing up, on a round foot
            r = min(H * .3, L * .4, o * .5); k = max(1, int(L / (r * 2.4)))
            for q in s + L / 2 + (np.arange(k) - (k - 1) / 2) * r * 2.4:
                c = at(q, .04, o - r)[0]; f = H * rng.uniform(.32, .6) / r
                p.turned(c, v, np.array([(0, 1.12), (.22, 1.12), (.26, .95), (f * .45, .95), (f * .47, 1.02), (f * .55, 1.02), (f * .57, .92), (f, .92), (f + .06, .8), (f + .1, .45), (f + .35, .4), (f + .4, 0)]) * r, [STEEL, PALE, HULL, STEEL, PALE, STEEL, HULL, PALE, HULL, STEEL, STEEL], 26, rough=.5, metal=.3, fine=.6)
                a8 = np.arange(12) * np.pi / 6; e = np.cos(a8)[:, None] * d + np.sin(a8)[:, None] * n
                p.boxes(c + e * r * .97 + v * r * f * .72, [[r * .09, r * .07, r * f * .2]], np.cross(v, e), e, v, GREY, .6, **look)
                if rng.random() < .4: lit(p, c + e[2:5] * r * .95 + v * r * f * .3, d, n, v, .45, .32, 1, mood(1, .5)[0])
        elif z < .68:                                                     # thick pipes that bend from the ceiling to the floor
            k = int(rng.integers(3, 7)); r = rng.uniform(.6, 1.3)
            for q in np.linspace(s + 2, s + L - 2, k):
                t = rng.uniform(.35, .7); a0, a1 = rng.uniform(.3, .6) * o, o - r
                pts = np.concatenate([at(q, .98, a0), at(q, t + .1, a0), at(q, t, a0 + 1.5), at(q, t, a1 - 1.5), at(q, t - .1, a1), at(q, .05, a1)])
                p.rods(pts[:-1], pts[1:], r, kit.tones(rng, 1, PALE, .06), 12, rough=.48, metal=.32, fine=.4)
                p.rods(pts[3:4], pts[3:4] + (pts[4] - pts[3]) * .5, r * 1.3, STEEL, 12, rough=.5, metal=.5); p.rods(at(q, .03, a1), at(q, .1, a1), r * 1.7, GREY, 14, rough=.5, metal=.4)
            clutter(p, rng, at(rng.uniform(s, s + L, 14), rng.uniform(.1, .9, 14), 0), d, n, v, rng.uniform(.6, 2.6, (14, 2)), rng.uniform(1, 5, 14), tone, longest=7)
        elif z < .80:                                                     # a lattice of beams, with something heavy behind it
            for t in (.12, .5, .88): p.boxes(at(m, t, o), [[L / 2, .5, .45]], d, n, v, HULL, .7, **look)
            q = np.linspace(s + .5, s + L - .5, max(3, int(L / 4.5)))
            p.boxes(at(q, .5, o), [[.4, .55, H * .40]], d, n, v, HULL, .7, **look)
            for i in range(len(q) - 1): p.rods(at(q[i], .12, o), at(q[i + 1], .5, o), .3, STEEL, 8, rough=.5, metal=.45)
            k = int(L * 1.1); clutter(p, rng, at(rng.uniform(s, s + L, k), rng.uniform(.08, .92, k), 0), d, n, v, np.exp(rng.normal(.35, .4, (k, 2))), rng.uniform(.2, .75, k) * o, tone, longest=8)
        else:                                                             # casings in steps
            for t, g, e in ((.12, .10, 1.0), (.34, .11, .8), (.58, .11, .62), (.82, .09, .85)):
                if rng.random() < .15: continue
                c = rng.uniform(.5, 1) * L / 2
                p.boxes(at(m + rng.uniform(-1, 1) * (L / 2 - c), t, o * e / 2), [[c - .3, o * e / 2, H * g]], d, n, v, kit.tones(rng, 1, tone, .07), .45, **look)
                q = np.arange(m - c + 1, m + c - 1, rng.choice([1.4, 2.2, 3.5]))
                if len(q) and rng.random() < .55: p.boxes(at(q, t, o * e + .25), [[.28, .3, H * g * .8]], d, n, v, PALE, .6, **look)
                elif len(q) and lights: lit(p, at(q, t, o * e + .06), d, n, v, .5, .34, 1, mood(1, .5)[0])
        s += L + rng.uniform(.3, 2)
    # Small gear, pipes and ledges that run through all of it.
    k = int(w.long * 1.7 * dense)
    clutter(p, rng, at(rng.uniform(1, w.long - 1, k), rng.uniform(.04, .96, k), 0), d, n, v, np.clip(np.exp(rng.normal(.0, .5, (k, 2))), .3, 4), rng.uniform(.1, .62, k) * deep, GREY * 1.05, longest=8)
    for t in (.03, .97):
        for s0, s1 in runs(w.long, 14, 70, 1.5):
            o = deep * rng.uniform(.5, .95); p.boxes(at((s0 + s1) / 2, t, o / 2), [[(s1 - s0) / 2, o / 2, .5]], d, n, v, HULL * rng.uniform(.85, 1.05), .5, **look)
    for _ in range(int(w.long / 34 * dense)):
        L = rng.uniform(16, 60); s = rng.uniform(1, max(2, w.long - L)); t, r = rng.uniform(.12, .9), rng.uniform(.3, .8)
        for j in range(int(rng.integers(1, 4))): p.rods(at(s, t, deep * .62 - j * r * 2.4), at(min(s + L, w.long - 1), t, deep * .62 - j * r * 2.4), r, tone * rng.uniform(.85, 1.15), 10, rough=.5, metal=.45, fine=.3)


# ---- plates of the hull

def skin_plate(p, corners, out, tone=HULL, big=70, small=14, busy=1.0, spread=.05, clear=(), fine=1.0, scale=1.0):
    """Covers one flat piece of the hull: plates whose seams follow the ship, patches of other tones on them, and small structures. clear: (point, radius) to leave free."""
    c = np.asarray(corners, float)
    c = c[[i for i in range(len(c)) if np.linalg.norm(c[i] - c[i - 1]) > .4]]
    if len(c) < 3: return None
    f = cladding(p, rng, c, out, tone, big, small, along=Z, lifts=(.08, .16, .26, .42), gap=.24, spread=spread, fine=fine)
    m = area(f.poly) / 1000 * busy
    some = lambda per: rng.poisson(m * per)
    taken = [((np.asarray(z, float) - f.o) @ np.stack([f.x, f.z], 1), r) for z, r in clear]
    fittings(p, rng, f, GREY, .95 * scale, bays=some(.022), runs=some(.13), plates=some(.13), hatches=some(.08), clusters=some(.24), pale=PALE, taken=taken)
    for q in f.scatter(rng, int(m * 4.0), 4):                             # a second layer of patches, long and thin, along and across the ship
        if any(np.hypot(*(q - c0)) < r for c0, r in taken): continue
        a, b = np.exp(rng.normal(1.35, .5)) * scale, np.exp(rng.normal(.45, .45)) * scale
        if rng.random() < .5: a, b = b, a
        g = clip([q + [-a, -b], q + [a, -b], q + [a, b], q + [-a, b]], shrink(f.poly, 1))
        if len(g) >= 3 and area(g) > 1: p.plates([f.at(g)], f.n, rng.choice([.44, .48, .56]), tone * rng.choice([.78, .88, .96, 1.05], p=[.14, .26, .32, .28]), rough=.6, metal=.14, fine=.8)
    k = f.scatter(rng, int(m * 1.1), 2)                                   # thin bars and rods, alone or in pairs
    if len(k):
        L = np.exp(rng.normal(.7, .5, len(k))); turn = rng.random(len(k)) < .5
        p.boxes(f.at(k, .55), np.stack([np.where(turn, L, .32), np.full(len(k), .3), np.where(turn, .32, L)], 1), f.x, f.n, f.z, kit.tones(rng, len(k), GREY, .1), .6, rough=.6, metal=.25, fine=.4)
    lit(p, f.at(f.scatter(rng, int(m * .35), 3), .8), f.x, f.n, f.z, .2)
    return f


def border(p, a, b, s, h, up, wide=10.0):
    """The strip along the edge of a hull plate: low, and full of teeth, hoods, caps and bars. a, b: plan points, bow first; h: height of the hull there."""
    a, b = np.array(a, float), np.array(b, float); long = np.hypot(*(b - a))
    if long < 3: return
    d = (b - a) / long; inn = np.array([d[1], -d[0]]); inn = inn if inn[0] < 0 or (abs(inn[0]) < 1e-6 and inn[1] < 0) else -inn
    P = lambda q, lift=0.: np.array([s * q[0], float(h(q[0], q[1])) + up * lift, q[1]])
    way = unit(P(b) - P(a)); side = unit(P(a + inn) - P(a)); n = unit(np.cross(way, side)); n = n if n[1] * up > 0 else -n; side = unit(np.cross(n, way)) * np.sign(np.cross(n, way) @ side)
    g = Face([P(a), P(b), P(b + inn * wide), P(a + inn * wide)], n, along=way)
    p.plates([g.at(g.poly)], g.n, .1, GREY * .95, rough=.65, metal=.2, fine=.8)
    o = P(a)
    at = lambda u, w_, lift=0.: o + way * np.reshape(u, (-1, 1)) + side * np.reshape(w_, (-1, 1)) + n * np.reshape(lift, (-1, 1))
    look = dict(rough=.6, metal=.2, fine=.5)
    for w_, t, l in ((.8, .8, 1.1), (wide - .5, .5, .9)):                 # two kerbs
        for s0, s1 in runs(long, 25, 120, .5): p.boxes(at((s0 + s1) / 2, w_, l / 2), [[(s1 - s0) / 2, l / 2 + .1, t]], way, n, side, PALE * rng.uniform(.95, 1.03), .7, **look)
    for s0, s1 in runs(long, 7, 30, 1.0):
        L, m, z = s1 - s0, (s0 + s1) / 2, rng.random()
        if z < .30:                                                       # slanted teeth
            q = np.arange(s0 + .8, s1 - .8, rng.choice([1.7, 2.3]))
            if len(q): p.wedges(at(q, wide * .5, .7), [[.42, .8, wide * .30]], way, n, side, HULL, .55, **look)
        elif z < .48:                                                     # hoods
            for q in np.arange(s0 + 2.4, s1 - 2, 5.6):
                p.wedges(at(q, wide * .48, 1.0), [[1.9, 1.0, wide * .28]], way, n, side, PALE, .4, **look); p.boxes(at(q, wide * .48, 2.0), [[1.1, .12, wide * .12]], way, n, side, DARK * 1.5, .6)
        elif z < .66:                                                     # a sunk frame with small machinery
            p.boxes(at(m, wide * .5, .25), [[L / 2 - .5, .2, wide * .28]], way, n, side, DARK * 1.4, .5, **look)
            k = int(L * .9); clutter(p, rng, at(rng.uniform(s0 + 1, s1 - 1, k), rng.uniform(.26, .74, k) * wide, .4), way, n, side, rng.uniform(.3, 1.0, (k, 2)), rng.uniform(.4, 1.8, k), GREY, longest=3)
        elif z < .8:                                                      # bars side by side
            for q in np.linspace(.26, .74, 4): p.boxes(at(m, wide * q, .5), [[L / 2 - .6, .5, .38]], way, n, side, kit.tones(rng, 1, HULL, .05), .6, **look)
        elif z < .92:                                                     # round caps
            q = np.arange(s0 + 2, s1 - 1, 4.4)
            c = at(q, wide * .5, 0.); r = wide * .2
            if len(q): p.rods(c, c + n * .9, r, PALE, 16, rough=.5, metal=.25, fine=.4); p.rods(c, c + n * 1.4, r * .6, HULL, 14, rough=.5, metal=.3, fine=.4)
    k = int(long / 3.4); t = rng.uniform(1, long - 1, k)
    clutter(p, rng, at(t, rng.uniform(.15, .9, k) * wide, .2), way, n, side, rng.uniform(.25, .8, (k, 2)), rng.uniform(.3, 1.2, k), GREY, longest=2.5)


def lip(p, a, b, s, h, up, thick, back):
    """The thickness of a hull plate along its edge, and its underside with ribs."""
    a, b = np.array(a, float), np.array(b, float); long = np.hypot(*(b - a))
    if long < .2: return
    d = (b - a) / long; inn = np.array([d[1], -d[0]]); inn = inn if inn[0] < 0 or (abs(inn[0]) < 1e-6 and inn[1] < 0) else -inn
    P = lambda q, t=0.: np.array([s * q[0], float(h(q[0], q[1])) - up * t, q[1]], float)
    out = np.array([-s * inn[0], 0, -inn[1]])
    p.quads(np.array([[P(a, -.6), P(b, -.6), P(b, thick * .45), P(a, thick * .45)]]), PALE, .9, outward=out[None], rough=.6, metal=.15, fine=.8)
    q = lambda z, t: P(z, t) - out * .8
    p.quads(np.array([[q(a, thick * .45), q(b, thick * .45), q(b, thick), q(a, thick)]]), GREY, .7, outward=out[None], rough=.6, metal=.2, fine=.8)
    p.quads(np.array([[P(a, thick * .45), P(b, thick * .45), q(b, thick * .45), q(a, thick * .45)]]), GREY * .8, .6, outward=np.array([[0, -up, 0.]]), rough=.6, metal=.2)
    if back:
        A, B, C, D = q(a, thick), q(b, thick), P(b + inn * back, thick), P(a + inn * back, thick)
        p.quads(np.array([[A, B, C, D]]), GREY * .6, .5, outward=np.array([[0, -up, 0.]]), rough=.7, metal=.28, fine=.8)
        k = max(1, int(long / 9)); t = ((np.arange(k) + .5) / k)[:, None]
        c = (A + (B - A) * t + D + (C - D) * t) / 2
        way, side = unit(B - A), unit(D - A)
        p.boxes(c - [0, up * .5, 0], [[.5, .7, back / 2]], way, [0, -up, 0], side, GREY * .8, .5, rough=.6, metal=.3, fine=.5)


def slab(skin, plan, s, h0, h1, zones=None):
    """A convex plan between two height functions, as a solid body on one side of the ship."""
    q = np.array(plan, float)
    if len(q) >= 3 and area(q) > 1: skin.add([(s * x, float(h(x, f)), f) for x, f in q for h in (h0, h1)], zones)


def level(h): return lambda x, f: np.zeros_like(np.asarray(x, float)) + h


def within(plan, x, f):
    q = turn_left(plan); e = np.roll(q, -1, 0) - q
    return bool(np.all(e[:, 0] * (f - q[:, 1]) - e[:, 1] * (x - q[:, 0]) >= -1e-9))


def raised(p, skin, plan, s, base, up, h, bevel=3.0, lights=0, big=46, small=12, busy=1.0, zones=None, open_=(), tone=HULL, clear=(), gear=True):
    """A plate that stands on the hull, with sloping sides. base: height of the hull; up: 1 above, -1 below; h(x, f): how high; lights: rows of windows on its sides; open_: edges without a side."""
    q = turn_left(plan); n = len(q)
    flat = [i for i in range(n) if (abs(q[i][0]) < .01 and abs(q[(i + 1) % n][0]) < .01) or i in open_]       # the middle of the ship is no edge
    far = 1e4
    inner = q
    for i in range(n):
        if i in flat: continue
        a, b = q[i], q[(i + 1) % n]; e = unit(b - a); m = np.array([-e[1], e[0]])
        inner = clip(inner, np.array([a + m * bevel - e * far, a + m * bevel + e * far, a + m * far + e * far, a + m * far - e * far]))
    if len(inner) < 3: return
    T = lambda z: np.array([s * z[0], float(base(z[0], z[1])) + up * float(h(z[0], z[1])), z[1]])
    B = lambda z: np.array([s * z[0], float(base(z[0], z[1])) - up * .2, z[1]])
    f = skin_plate(p, [T(z) for z in inner], Y * up, tone, big, small, busy, clear=clear)
    middle = B(q.mean(0))
    corner = lambda i: inner[np.argmin(np.hypot(*(inner - q[i]).T))]
    for i in range(n):
        if i in flat: continue
        j = (i + 1) % n
        a, b = q[i], q[j]
        if np.hypot(*(b - a)) < .5: continue
        c = np.array([B(a), B(b), T(corner(j)), T(corner(i))])
        out = (c[0] + c[1]) / 2 - middle; out[1] = up * 4
        g = cladding(p, rng, c, out, PALE, 34, 6, along=c[1] - c[0], lifts=(.05, .1, .16, .24), gap=.14, spread=.03, fine=.7)
        L = np.linalg.norm(c[1] - c[0]); lo, hi = g.poly.min(0), g.poly.max(0); tall = hi[1] - lo[1]
        if lights and L > 8 and tall > 1.6:
            for r in range(lights):
                z = lo[1] + tall * (r + 1) / (lights + 1)
                for s0, s1 in runs(L, 6, 26, 2.0):
                    k = np.arange(lo[0] + s0 + 1.5, lo[0] + s1 - .5, 1.6)
                    uv = np.stack([k, np.full(len(k), z)], 1); uv = uv[g.holds(uv, .5)] if len(uv) else uv
                    uv = uv[rng.random(len(uv)) < .85] if len(uv) else uv
                    if len(uv) > 1:
                        p.boxes(g.at(uv.mean(0), .2), [[np.ptp(uv[:, 0]) / 2 + .9, .22, .62]], g.x, g.n, g.z, DARK * 1.3, .6, rough=.6, metal=.3)
                        lit(p, g.at(uv, .46), g.x, g.n, g.z, .46, .34, 1.0, mood(1, .72)[0])
        elif L > 10 and tall > 1.2:
            k = np.arange(lo[0] + 3, hi[0] - 2, rng.uniform(5, 8)); uv = np.stack([k, np.full(len(k), (lo[1] + hi[1]) / 2)], 1); uv = uv[g.holds(uv, .6)]
            if len(uv): p.boxes(g.at(uv, .3), [[1.4, .3, min(.9, tall * .3)]], g.x, g.n, g.z, GREY, .6, rough=.6, metal=.25, fine=.4)
        if gear:                                                              # small gear at the foot of the step
            k = int(L / 6); t = rng.random((k, 1)); w = unit(c[1] - c[0]); o2 = unit([out[0], 0, out[2]])
            clutter(p, rng, c[0] + (c[1] - c[0]) * t + o2 * 1.0 + Y * up * .2, w, Y * up, o2, np.exp(rng.normal(-.5, .4, (k, 2))), rng.uniform(.4, 1.6, k), GREY, longest=3)
    skin.add([B(z) for z in q] + [T(z) for z in inner], zones)
    return f


def beam(p, skin, line, w, h, tone=PALE, zones=None):
    """A rail on the hull through the given points."""
    line = np.asarray(line, float)
    for a, b in zip(line, line[1:]):
        d = unit(b - a); side = unit(np.cross(d, Y)); n = np.cross(side, d); n = n * np.sign(n[1])
        p.boxes(((a + b) / 2 + n * h / 2)[None], [[w, h / 2, np.linalg.norm(b - a) / 2]], side, n, d, tone, .7, rough=.6, metal=.16, fine=.8)
        p.boxes(((a + b) / 2 + n * h)[None], [[w * .55, .25, np.linalg.norm(b - a) / 2]], side, n, d, HULL, .8, rough=.6, metal=.2, fine=.6)


def ball_turret(p, skin, at, r, way, zones=None):
    """A tractor beam projector: a heavy ball between two cheeks, with four stubby emitters."""
    at, way = np.asarray(at, float), unit(way); side = unit(np.cross(way, Y)); up = np.cross(side, way)
    p.turned(at - way * r * .9, way, np.array([(0, .5), (.15, .8), (.5, 1), (1.2, 1), (1.45, .82), (1.5, .6), (1.4, .55), (1.4, .3), (1.7, .26), (1.7, 0)]) * r, [STEEL, HULL, PALE, HULL, STEEL, DARK, STEEL, PALE, DARK], 28, rough=.5, metal=.3, fine=.6)
    for s in (-1, 1):
        p.boxes((at + side * r * 1.08 * s)[None], [[r * .8, r * .18, r * .72]], way, side * s, up, HULL, .6, rough=.6, metal=.22, fine=.7)
        p.turned(at + side * r * 1.25 * s, side * s, np.array([(0, .5), (.12, .5), (.16, .4), (.06, .34), (.06, .16), (.2, .12), (.2, 0)]) * r, [PALE, PALE, STEEL, DARK, STEEL, STEEL], 20, rough=.5, metal=.4, fine=.4)
        for u in (-.45, .45): p.rods([at + side * r * .5 * s + up * r * u + way * r * .3], [at + side * r * .5 * s + up * r * u + way * r * 1.35], r * .13, STEEL, 12, rough=.45, metal=.5, fine=.3); p.rods([at + side * r * .5 * s + up * r * u + way * r * 1.2], [at + side * r * .5 * s + up * r * u + way * r * 1.42], r * .17, PALE, 12, rough=.45, metal=.4)
    k = 14; w = rng.uniform(0, 2 * np.pi, k); e = np.cos(w)[:, None] * side + np.sin(w)[:, None] * up
    clutter(p, rng, at + e * r * .97 + way * rng.uniform(-.3, .3, (k, 1)) * r, way, e, np.cross(way, e), rng.uniform(.06, .16, (k, 2)) * r, rng.uniform(.05, .16, k) * r, GREY, longest=r * .4)
    skin.hull([[tuple(at + way * a * r + (np.cos(q) * side * 1.2 + np.sin(q) * up) * b * r) for q in np.arange(8) * np.pi / 4] for a, b in ((-.9, .6), (0, 1.0), (.7, .8))], zones)


def armour(p, corners, out, scale=.5, busy=1.0, big=26, small=6, tone=HULL, along=Z, clear=(), lights=.5):
    """A smooth outer wall with small plates, bays, pipes and boxes: the tower, the pylons, the ends of the decks."""
    f = cladding(p, rng, corners, out, tone, big, small, along=along, lifts=(.06, .12, .22, .40), gap=.16, spread=.055, fine=.8)
    m = area(f.poly) / 1000 * busy; some = lambda per: rng.poisson(m * per)
    taken = [((np.asarray(z, float) - f.o) @ np.stack([f.x, f.z], 1), r) for z, r in clear]
    fittings(p, rng, f, GREY, scale, bays=some(.7), runs=some(1.5), plates=some(2.2), hatches=some(.8), clusters=some(1.8), pale=PALE, taken=taken)
    k = f.scatter(rng, int(m * 9), 1)
    if len(k):
        a = np.clip(np.exp(rng.normal(.2, .55, (len(k), 2))), .3, 4) * scale * 1.6
        p.boxes(f.at(k, .5), np.stack([a[:, 0], np.full(len(k), .35), a[:, 1]], 1), f.x, f.n, f.z, kit.tones(rng, len(k), HULL, .08), .6, rough=.6, metal=.2, fine=.5)
    for uv in f.scatter(rng, rng.poisson(m * 2.2 * lights), 4):
        n = rng.integers(3, 9); c = uv + (np.arange(n) - n / 2)[:, None] * [1.5, 0]; c = c[f.holds(c, .8)]
        if len(c) > 1: p.boxes(f.at(c.mean(0), .4), [[np.ptp(c[:, 0]) / 2 + .8, .4, .7]], f.x, f.n, f.z, DARK * 1.3, .6, rough=.6, metal=.3); lit(p, f.at(c, .86), f.x, f.n, f.z, .42, .3, .95, mood(1)[0])
    return f


WALLKINDS = dict(panels=.34, rooms=.16, louvre=.14, blocks=.14, guns=.10, drums=.12)


# ---- terraces

def deck(p, skin, plan, height, foot, zones, walls=None, deep=6.0, thick=1.5, big=40, small=11, busy=1.0, lights=1.0, tier=5.2, kinds=None, smooth=(), clear=(), pieces=None):
    """A sloping roof with thin overhanging edges on recessed walls. plan: outline of the starboard part, front to back. pieces: convex parts of it to cover, if it has holes.
    walls: numbers of its edges that have one; smooth: those with armour instead of machinery."""
    count = len(plan) - 1
    walls = range(count) if walls is None else walls
    pure = [q for i, q in enumerate(plan) if i in (0, len(plan) - 1) or abs(np.cross(np.append(np.subtract(plan[i], plan[i - 1]), 0), np.append(np.subtract(plan[i + 1], plan[i]), 0))[2]) > 1e-6]
    for s in (1, -1):
        c = np.array([(s * x, height(x, f), f) for x, f in pure])
        for c in [c] if pieces is None else [np.array([(s * x, height(x, f), f) for x, f in q]) for q in pieces]: skin_plate(p, c, Y, HULL, big, small, busy, .05, [((s * x, height(x, f), f), r) for x, f, r in clear], .9, .85)
        for i in range(count):
            (x0, f0), (x1, f1) = plan[i], plan[i + 1]
            q0, q1 = np.array([s * x0, height(x0, f0), f0]), np.array([s * x1, height(x1, f1), f1])
            way = unit([s * -(f1 - f0), 0, (x1 - x0)]); down = Y * thick
            if x0 < .1 and x1 < .1: continue
            # The edge of the roof: a bright rim in two steps, and small caps along it.
            p.quads(np.array([[q0 + Y * .45, q1 + Y * .45, q1 - down * .5, q0 - down * .5]]), PALE, .95, outward=way[None], rough=.6, metal=.14, fine=.8)
            a, b = q0 - way * .7, q1 - way * .7
            p.quads(np.array([[a - down * .5, b - down * .5, b - down, a - down]]), HULL, .8, outward=way[None], rough=.6, metal=.16, fine=.8)
            p.quads(np.array([[q0 - down * .5, q1 - down * .5, b - down * .5, a - down * .5]]), GREY, .6, outward=-Y[None], rough=.6, metal=.2)
            e = unit(q1 - q0); L = np.linalg.norm(q1 - q0); up = unit(np.cross(np.cross(e, -way), e)); up = up * np.sign(up[1])
            for s0, s1 in runs(L, 14, 60, .4): p.boxes((q0 + e * (s0 + s1) / 2 - way * 1.4 + up * .3)[None], [[(s1 - s0) / 2, .38, 1.3]], e, up, -way, PALE * rng.uniform(.95, 1.03), .8, rough=.6, metal=.15, fine=.8)
            k = int(L / 9); t = rng.random((k, 1)) * L
            if k: clutter(p, rng, q0 + e * t - way * rng.uniform(1, 4, (k, 1)) + up * .5, e, up, -way, rng.uniform(.3, 1.3, (k, 2)), rng.uniform(.3, 1.1, k), GREY, longest=3)
            if i not in walls: continue
            p.quads(np.array([[a - down, b - down, b - down - way * deep, a - down - way * deep]]), GREY * .7, .5, outward=-Y[None], rough=.7, metal=.3, fine=.7)
            near = lambda u: ((x0 + (x1 - x0) * u), (f0 + (f1 - f0) * u))
            lo, hi = (foot(*near(NUDGE)) - 1, foot(*near(1 - NUDGE)) - 1), (q0[1] - thick, q1[1] - thick)
            if min(hi[0] - lo[0], hi[1] - lo[1]) < .5 and hi[0] - lo[0] + hi[1] - lo[1] < 4: continue
            if i in smooth:
                m = -way * 1.0; z = [np.array([q0[0], lo[0], q0[2]]) + m, np.array([q1[0], lo[1], q1[2]]) + m, q1 - down + m, q0 - down + m]
                armour(p, z, way, .5, 1.0, 22, 6, PALE, along=e)
            else:
                E = ((x0, f0), (x1, f1)) if s > 0 else ((-x1, f1), (-x0, f0))
                gallery(p, *E, lo if s > 0 else lo[::-1], hi if s > 0 else hi[::-1], deep, lights, tier, kinds)
        mirror = lambda q: [(s * x, f) for x, f in q]
        skin.add([(x, height(x, f) - t, f) for x, f in mirror(pure) for t in (0, thick)], zones)
        inner = [(max(0., float(x)), float(f)) for x, f in shrink(np.array(pure, float), deep * .5)]
        if pure[0][0] == 0: inner += [(0., f) for x, f in inner if x < deep]
        skin.add([(x, h, f) for x, f in mirror(inner) for h in (height(x, f) - thick, foot(abs(x), f) - 2)], zones)


# ---- rooms and what is in them

def box_room(p, x0, x1, y0, y1, f0, f1, tone, open_=(), k=.6, fine=.8):
    """The inside of a room. open_: sides without a wall, out of 'x0 x1 y0 y1 f0 f1'."""
    q = {"x0": ([(x0, y0, f0), (x0, y1, f0), (x0, y1, f1), (x0, y0, f1)], X), "x1": ([(x1, y0, f0), (x1, y1, f0), (x1, y1, f1), (x1, y0, f1)], -X),
         "y0": ([(x0, y0, f0), (x1, y0, f0), (x1, y0, f1), (x0, y0, f1)], Y), "y1": ([(x0, y1, f0), (x1, y1, f0), (x1, y1, f1), (x0, y1, f1)], -Y),
         "f0": ([(x0, y0, f0), (x1, y0, f0), (x1, y1, f0), (x0, y1, f0)], Z), "f1": ([(x0, y0, f1), (x1, y0, f1), (x1, y1, f1), (x0, y1, f1)], -Z)}
    for name, (c, n) in q.items():
        if name not in open_: p.quads(np.array([c]), tone, k, outward=n[None], rough=.6, metal=.3, fine=fine)


def tie(p, skin, c, zones):
    """A fighter as it hangs in its rack: a ball between two six-sided wings."""
    skin.add([tuple(c + [x, y, z]) for x in (-3.9, 3.9) for y in (-3.6, 3.6) for z in (-2.6, 2.6)], zones)
    ball = GREY * 1.1
    p.turned(c - Z * 1.9, Z, [(0, 0), (.2, .9), (.9, 1.7), (1.9, 2.05), (2.9, 1.7), (3.5, 1.05), (3.7, 1.0), (3.6, 0)], [ball, ball, ball, ball, ball, STEEL, DARK], 14, rough=.5, metal=.3)
    for s in (1, -1):
        p.rods([c + X * s * 1.6], [c + X * s * 3.6], .5, ball, 8, rough=.5, metal=.3)
        a = np.arange(6) * np.pi / 3 + np.pi / 2; w = np.stack([np.full(6, c[0] + s * 3.7), c[1] + 3.7 * np.sin(a), c[2] + 3.0 * np.cos(a)], 1)
        for n in (1, -1): p.quads(np.array([[w[0], w[1], w[2], w[3]], [w[3], w[4], w[5], w[0]]]) + X * s * .08 * n, DARK * 1.1, .8, outward=np.repeat((X * s * n)[None], 2, 0), rough=.4, metal=.5)
        p.rods(w, np.roll(w, -1, 0), .13, ball, 6, rough=.5, metal=.3); p.rods(np.repeat((c + X * s * 3.7)[None], 6, 0), w, .12, ball, 6, rough=.5, metal=.3)


def leaf():
    q = Part(); q.skin = Skin(); return q


# ---- seats of turrets

def well(p, skin, n, at0, heading, zones, rails=True, r=22.4, half=24.2, up=2.6):
    """The seat of a great turret: an eight-sided base in three steps with a round well in it, clamps, and heavy rails on both sides."""
    o = np.asarray(at0, float); a = unit(np.cross(n, Z)); a = a if a[0] > 0 else -a; b = unit(np.cross(a, n)); b = b if b[2] > 0 else -b
    at = lambda u, v, h=0.: o + a * np.reshape(u, (-1, 1)) + b * np.reshape(v, (-1, 1)) + n * np.reshape(h, (-1, 1))
    w = np.linspace(0, 2 * np.pi, 49) + np.pi / 8 * 0
    lim = half / np.maximum(np.abs(np.cos(w)), np.maximum(np.abs(np.sin(w)), (np.abs(np.cos(w)) + np.abs(np.sin(w))) / np.sqrt(2)))
    loop = lambda q, h: at(np.cos(w) * q, np.sin(w) * q, h)
    for (q0, h0), (q1, h1), tone in (((lim + 2.2, -1.5), (lim + 2.2, .9), HULL), ((lim + 2.2, .9), (lim + .6, .9), PALE), ((lim + .6, .9), (lim, up), HULL), ((lim, up), (np.full(49, r), up), PALE), ((np.full(49, r), up), (np.full(49, r - .5), .3), GREY)):
        A, B = loop(q0, h0), loop(q1, h1); m = (A[:-1] + B[1:]) / 2 - o; m -= np.outer(m @ n, n); flat = abs(h0 - h1) < .01
        p.quads(np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1), kit.tones(rng, 48, tone, .02), .85, outward=np.repeat(n[None], 48, 0) if flat else m * (-1 if tone is GREY else 1) + n, rough=.6, metal=.18, fine=.8)
    p.turned(o, n, [(.3, r), (.3, 0)], [DARK * 1.5], 48, rough=.6, metal=.35)
    t = np.arange(8) * np.pi / 4; d, e = np.cos(t)[:, None] * a + np.sin(t)[:, None] * b, -np.sin(t)[:, None] * a + np.cos(t)[:, None] * b
    for q in (-6, -3, 0, 3, 6): p.boxes(o + d * (half + 1.0) + e * q + n * 1.7, [[.7, .8, 1.0]], e, d, n, GREY, .6, rough=.6, metal=.22, fine=.5)       # teeth on its flanks
    for s in (-1, 1) if rails else ():
        c = at(0, s * (half + .1), up + .2); L = half + 5
        for q, h, tone in ((-.7, .8, STEEL), (.7, .8, STEEL)): p.boxes(c + b * q + n * h * .5, [[L, h, .45]], a, n, b, tone, .7, rough=.5, metal=.4, fine=.5)
        for q in np.linspace(-L + 2, L - 2, 9): p.boxes(c + a * q, [[.6, .9, 1.7]], a, n, b, GREY, .6, rough=.55, metal=.35, fine=.4)
    for su in (-1, 1):                                                     # pads with machinery at the corners
        for sv in (-1, 1):
            c = at(su * half * .86, sv * half * .86, 1.2); p.boxes(c, [[3.2, 1.2, 2.6]], unit(a * su + b * sv), n, unit(b * su - a * sv), HULL, .6, rough=.6, metal=.2, fine=.6)
            clutter(p, rng, c + n * 1.1 + a * rng.uniform(-2, 2, (7, 1)) + b * rng.uniform(-2, 2, (7, 1)), a, n, b, rng.uniform(.3, 1.0, (7, 2)), rng.uniform(.4, 1.8, 7), GREY, longest=2.4)
    ring = lambda q, h: [tuple(z) for z in at(np.cos(np.arange(8) * np.pi / 4 + np.pi / 8) * q, np.sin(np.arange(8) * np.pi / 4 + np.pi / 8) * q, h)]
    skin.hull([ring(half + 4, -3), ring((half + 2.2) * 1.06, .5)], zones)


def pedestal(p, skin, at, n, r=13.4, h=1.2, zones=None):
    """A stepped seat for a middling turret under the bow."""
    at = np.asarray(at, float); p.turned(at - n * 2.5, n, [(0, r + 1.6), (3.0, r + 1.6), (3.2, r + .6), (2.5 + h, r), (2.5 + h, 0)], [GREY, STEEL, HULL, GREY], 8, rough=.6, metal=.2, fine=.8)
    t = np.arange(16) * np.pi / 8; a = unit(np.cross(n, Z)); b = np.cross(a, n); d, e = np.cos(t)[:, None] * a + np.sin(t)[:, None] * b, -np.sin(t)[:, None] * a + np.cos(t)[:, None] * b
    p.boxes(at + d * (r - .5) + n * (h + .2), [[.7, .4, .6]], e, n, d, STEEL, .5, rough=.5, metal=.45, fine=.3)
    skin.hull([[tuple(at + (np.cos(q) * a + np.sin(q) * b) * (r + 1) + n * k) for q in np.arange(8) * np.pi / 4] for k in (-2.0, h - .1)], zones)
