"""What the great ships of the Imperium have in common: armoured prow, buttressed flanks, cathedrals and rows of lit windows."""
import numpy as np
from shape import *
from kit import *
import turrets

HULL, IRON, BRASS, PROW, DARK, STONE = rgb("#6b6f72"), rgb("#50555a"), rgb("#7d6641"), rgb("#5c2d27"), rgb("#272a2d"), rgb("#85827a")


class Yard:
    """Builds in a `scale`: about the size of a middling plate, in metres."""
    def __init__(self, seed, scale):
        self.p, self.skin, self.rng, self.s, self.guns = Part(), Skin(), np.random.default_rng(seed), scale, []

    def body(self, sections, tone=HULL, solid=True, **k):
        s = self.s
        loft(self.p, self.rng, self.skin if solid else None, sections, tone, s * 3.2, s * .9, **{**dict(grit=.45, tall=s * .22, windows=22, lamp=s * .03, tall_lamp=s * .07, lift=s * .05, gap=s * .035, fine=1.0, metal=.3), **k})

    def band(self, f, deep, ring, tone=BRASS):
        self.body([(f, ring), (f - deep, ring)], tone, False, grit=0, windows=0)

    def buttresses(self, x, y0, y1, f0, f1, n, out, spike=True):
        """Upright ribs along both flanks, each ending in a pinnacle."""
        s, p = self.s, self.p
        f = np.linspace(f0, f1, n)
        w = abs(f1 - f0) / n * .13
        for side in (-1, 1):
            o = np.ones(n)
            c = lambda dx, y: np.stack([o * side * (x + dx), o * y, f], 1)
            p.boxes(c(out / 2, (y0 + y1) / 2), [[(y1 - y0) / 2, out / 2, w]], (0, 1, 0), (side, 0, 0), (0, 0, 1), tones(self.rng, n, IRON, .05), .5, rough=.6, metal=.35, fine=.8)
            p.boxes(c(out, y0 + (y1 - y0) * .28), [[(y1 - y0) * .22, out * .28, w * 1.5]], (0, 1, 0), (side, 0, 0), (0, 0, 1), STONE * .9, .5, rough=.6, metal=.3, fine=.8)
            for q in (.06, .5, .94): p.boxes(c(out, y0 + (y1 - y0) * q), [[w * .6, out * .16, w * 1.7]], (0, 1, 0), (side, 0, 0), (0, 0, 1), BRASS, .6, rough=.45, metal=.65, fine=.4)
            if spike: spikes(p, c(out * .6, y1), w * 2.4, w * 13, tones(self.rng, n, STONE, .05), BRASS)

    def arcade(self, x, y0, y1, f0, f1, n):
        """Tall pointed windows in brass frames, on both flanks."""
        p, w = self.p, abs(f1 - f0) / n * .22
        f = np.linspace(f0, f1, n)
        for side in (-1, 1):
            at = lambda y, d=0.: np.stack([np.full(n, side * (x + d)), np.full(n, y), f], 1)
            h = (y1 - y0) / 2
            d = self.s * .16
            p.boxes(at(y0 + h), [[w * 1.35, d, h * 1.12]], (0, 0, 1), (side, 0, 0), (0, 1, 0), BRASS * .9, .6, rough=.5, metal=.6, fine=.4)
            tone, glow = rgb("#ffb45c"), self.rng.uniform(.03, .10, n)
            a, b, z = np.array([0, 0, w]), np.array([0, h * .55, 0]), at(y0 + h * .8, d * 1.04)
            p.quads(np.stack([z - a - b, z + a - b, z + a + b, z - a + b], 1), tone, 1, outward=np.array([[side, 0, 0.]]), rough=.4, glow=glow)
            p.quads(np.stack([z - a + b, z + a + b, z + b * 2, z + b * 2], 1), tone, 1, outward=np.array([[side, 0, 0.]]), rough=.4, glow=glow)
            out, r = np.array([side, 0, 0.]) * d * .35, w * .09                                          # tracery: mullions, crossbars, a pointed arch and a rose
            for q in (-.36, .36): p.rods(z + a * q - b + out, z + a * q + b * 1.05 + out, r, BRASS * .8, 6, rough=.45, metal=.6, fine=.3)
            for q in (-.35, .3): p.rods(z - a + b * q + out, z + a + b * q + out, r, BRASS * .8, 6, rough=.45, metal=.6, fine=.3)
            for q in (-1, 1):
                p.rods(z + a * q * 1.06 - b * 1.05 + out, z + a * q * 1.06 + b + out, r * 1.8, STONE, 6, rough=.6, metal=.3, fine=.4)
                p.rods(z + a * q * 1.06 + b + out, z + b * 2.08 + out, r * 1.8, STONE, 6, rough=.6, metal=.3, fine=.4)
            p.rods(z + b * 1.28 + out * .4, z + b * 1.28 + out * 1.6, w * .34, BRASS, 12, rough=.45, metal=.6, fine=.3)

    def tower(self, x0, x1, y0, y1, f0, f1, taper=.8, tiers=4, crown=True):
        """A stepped cathedral tower with pinnacles on every step."""
        mx, mf, w, d = (x0 + x1) / 2, (f0 + f1) / 2, (x1 - x0) / 2, (f1 - f0) / 2
        for i in range(tiers):
            k, h0, h1 = 1 - (1 - taper) * i / max(1, tiers - 1), y0 + (y1 - y0) * i / tiers, y0 + (y1 - y0) * (i + 1) / tiers
            r = lambda q: [(mx - w * q, mf - d * q), (mx + w * q, mf - d * q), (mx + w * q, mf + d * q), (mx - w * q, mf + d * q)]
            self.body([(h0, r(k)), (h1, r(k * .97))], STONE if i % 2 else HULL, axis=1, windows=60, grit=.3)
            self.body([(h1 - self.s * .3, r(k * 1.03)), (h1, r(k * 1.03))], BRASS, False, axis=1, windows=0, grit=0)
            n = max(3, int(d / self.s * 1.1))
            edge = [(mx + sx * w * k, mf + t * d * k) for sx in (-1, 1) for t in np.linspace(-1, 1, n)] + [(mx + t * w * k, mf + sf * d * k) for sf in (-1, 1) for t in np.linspace(-.6, .6, max(2, n // 2))]
            spikes(self.p, [(a, h1, b) for a, b in edge], self.s * .30, self.s * (1.9 if i < tiers - 1 else 3.0), STONE, BRASS)
        if crown:
            spikes(self.p, [(mx, y1, mf)], w * .5, (y1 - y0) * .75, STONE, BRASS)
            spikes(self.p, [(mx + a * w * .5, y1, mf + b * d * .5) for a in (-1, 1) for b in (-1, 1)], w * .26, (y1 - y0) * .42, STONE, BRASS)

    def ridge(self, y, f0, f1, half, n):
        """A row of shrines and pinnacles down the spine."""
        r = self.rng
        for f in np.linspace(f0, f1, n):
            h, w = self.s * r.uniform(1.0, 2.6), half * r.uniform(.45, .9)
            d = abs(f1 - f0) / n * r.uniform(.28, .42)
            self.body([(y, [(-w, f - d), (w, f - d), (w, f + d), (-w, f + d)]), (y + h, [(-w * .8, f - d * .9), (w * .8, f - d * .9), (w * .8, f + d * .9), (-w * .8, f + d * .9)])], STONE if r.random() < .4 else HULL, False, axis=1, windows=60, grit=.5)
            spikes(self.p, [(a * w * .8, y + h, f + b * d * .85) for a in (-1, 1) for b in (-1, 1)], self.s * .22, self.s * 1.5, STONE, BRASS)

    def prow(self, stations, ribs, tone=PROW, n=20):
        """A rounded armoured prow. stations: (f, half width, bottom, top), from the tip back. ribs: places of the great frames, between which brass lines run up at a slant."""
        s, p, rng = self.s, self.p, self.rng
        a = (np.arange(n) + .5) * 2 * np.pi / n
        soft = lambda q: np.sign(q) * np.abs(q) ** .62                                                 # between a circle and a square
        f_, w_, lo_, hi_ = np.array(stations, float).T
        size = lambda f: [np.interp(-f, -f_, q) for q in (w_, lo_, hi_)]

        def ring(f, more=0.):
            w, lo, hi = size(f)
            return [((w + more) * soft(np.cos(q)), (lo + hi) / 2 + ((hi - lo) / 2 + more) * soft(np.sin(q))) for q in a]
        f = np.unique(np.concatenate([np.linspace(f_[0], f_[-1], 12), f_]))[::-1]
        loft(p, rng, None, [(z, ring(z)) for z in f], tone, s * 2.6, s * .8, lift=s * .05, gap=s * .03, fine=1.0, metal=.3, rough=.45)
        for z0, z1 in zip(f_, f_[1:]): self.skin.hull([[(x, y, z) for x, y in ring(z)][::2] for z in (z0, z1)])
        for z in ribs:
            for deep, more, t in ((s * .62, s * .16, IRON), (s * .30, s * .30, BRASS)):
                loft(p, rng, None, [(z + deep / 2, ring(z, more)), (z - deep / 2, ring(z, more))], t, s * 2, s * .8, lift=s * .02, gap=s * .02, fine=.6, metal=.55, rough=.45)
            q = np.array([(x, y, z) for x, y in ring(z, s * .30)])
            out = (q - q.mean(0)) / np.linalg.norm(q - q.mean(0), axis=1, keepdims=True)
            p.rods(q, q + out * s * .10, np.full(n, s * .13), BRASS, 10, rough=.4, metal=.7, fine=.4)       # studs
        for z0, z1 in zip(ribs, ribs[1:]):                                                             # slanting ribs between the frames
            A, B = np.array([(x, y, z0) for x, y in ring(z0, s * .06)]), np.array([(x, y, z1) for x, y in ring(z1, s * .06)])
            for i in range(0, n, 2):
                j = (i + (1 if (np.cos(a[i]) > 0) == (np.sin(a[i]) > 0) else -1)) % n
                p.rods([A[i]], [B[j]], s * .11, IRON * 1.2, 8, rough=.5, metal=.5, fine=.5)
        return ring

    def gallery(self, ring, f0, f1, high, n, deep):
        """A lit walkway along both sides of the brow, on brackets."""
        s, p = self.s, self.p
        f = np.linspace(f0, f1, n + 1); m = (f[1:] + f[:-1]) / 2
        side = np.array([max(x for x, y in ring(z)) for z in f])
        for q in (-1, 1):
            A = np.stack([q * side, np.full(n + 1, high), f], 1)
            way = A[1:] - A[:-1]; long = np.linalg.norm(way, axis=1, keepdims=True); way = way / long
            out = np.cross(way, (0, 1.0, 0)); out *= np.sign(out[:, :1]) * q
            c = (A[1:] + A[:-1]) / 2
            p.boxes(c + out * deep / 2, np.hstack([np.full((n, 1), deep / 2), np.full((n, 1), s * .10), long / 2]), out, (0, 1, 0), way, STONE, .6, rough=.6, metal=.3, fine=.7)
            p.boxes(c + out * deep * .9 + [0, s * .8, 0], np.hstack([np.full((n, 1), s * .06), np.full((n, 1), s * .05), long / 2]), out, (0, 1, 0), way, BRASS, .8, rough=.45, metal=.65, fine=.4)
            p.wedges(c + out * deep * .3 - [0, s * .45, 0], np.array([[s * .12, s * .4, deep * .35]]), way, (0, -1, 0), out, IRON, .6, rough=.6, metal=.4, fine=.4)
            for t in (-.3, 0, .3): p.boxes(c + out * deep * .9 + way * long * t + [0, s * .4, 0], [[s * .05, s * .4, s * .05]], out, (0, 1, 0), way, BRASS, .6, rough=.45, metal=.65)
            for z, o in zip(c, out): turrets.window(p, z + o * s * .1 + [0, s * .15, 0], o, (0, 1, 0), s * .34, s * .85)
            spikes(p, A + np.concatenate([out, out[-1:]]) * deep * .9 + [0, s * .1, 0], s * .16, s * 1.4, STONE, BRASS)

    def ram(self, y, f0, f1, r):
        """The great spinal gun under the chin of the prow."""
        p, s = self.p, self.s
        long = f1 - f0
        at = np.array([0, y, f0], float)
        p.turned(at, (0, 0, 1), [(0, r * 1.5), (long * .10, r * 1.5), (long * .12, r * 1.15), (long * .62, r * 1.05), (long * .63, r * .85), (long * .90, r * .8), (long * .91, r * 1.25), (long * .99, r * 1.25), (long, r * 1.1), (long, r * .7), (long * .9, r * .5), (long * .89, 0)],
                 [IRON, BRASS, IRON, BRASS, IRON * 1.1, BRASS, IRON, BRASS, BRASS, DARK, DARK], 40, rough=.45, metal=.55, fine=.8)
        turrets.fins(p, at, r * 1.05, r * 1.35, long * .15, long * .58, 12, r * .08, IRON * 1.2)
        turrets.hoops(p, at, r * 1.5, np.linspace(.18, .56, 4) * long, r * .5, BRASS, 40)
        for z in np.linspace(.10, .80, 8): p.boxes([[0, y + r * (1.9 + max(0, z - .45) * 4), f0 + long * z]], [[r * .35, r * (1.0 + max(0, z - .45) * 4), r * .4]], (1, 0, 0), (0, 1, 0), (0, 0, 1), IRON, .6, rough=.6, metal=.4, fine=.7)
        self.skin.hull([[(q * 1.4 * r * np.cos(w), y + 1.4 * r * np.sin(w), z) for w in np.arange(8) * np.pi / 4] for q, z in ((1, f0), (1, f1))])

    def bosses(self, x, y, places, r):
        """Macrocannon bays: an eight-sided armoured frame with a round boss in it, and the muzzle in the middle."""
        p = self.p
        w = np.arange(9) * np.pi / 4 + np.pi / 8
        for side in (-1, 1):
            for f in places:
                o = np.array([side * x, y, f]); out = np.array([side, 0, 0.])
                ring = lambda q, h: o + out * h + np.stack([w * 0, np.sin(w), np.cos(w)], 1) * q
                for (q0, h0), (q1, h1), t in (((1.32, 0), (1.32, .42), IRON), ((1.32, .42), (1.12, .50), IRON * 1.2), ((1.12, .50), (1.02, .18), BRASS)):
                    A, B = ring(q0 * r, h0 * r), ring(q1 * r, h1 * r)
                    p.quads(np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1), t, .8, outward=(A[:-1] + A[1:]) / 2 - o + out * r * (.0 if q0 == q1 else 3), rough=.5, metal=.45, fine=.7)
                p.turned(o, out, np.array([(.15, 1.02), (.15, .92), (.36, .86), (.44, .62), (.40, .58), (.40, .46), (.62, .42), (.66, .34), (1.35, .29), (1.37, .37), (1.62, .37), (1.62, .24), (1.2, .2), (1.2, 0)]) * r,
                         [DARK, PROW, PROW * .9, BRASS, DARK, IRON, BRASS, IRON, BRASS, BRASS, DARK, DARK, DARK], 28, rough=.45, metal=.5, fine=.6)
                a = np.arange(8) * np.pi / 4
                c = o + out * r * .38 + np.stack([a * 0, np.sin(a), np.cos(a)], 1) * r * .75
                p.rods(c, c + out * r * .10, np.full(8, r * .07), BRASS, 8, rough=.4, metal=.7, fine=.3)

    def slots(self, x, y0, y1, places, w, guns=3):
        """Battery bays: pointed niches with upright slots, a barrel in each slot."""
        p, h = self.p, y1 - y0
        for side in (-1, 1):
            out = np.array([side, 0, 0.]); f = np.asarray(places, float); n = len(f); o = np.ones(n)
            at = lambda dy, df=0., d=0.: np.stack([o * side * (x + d), o * (y0 + dy), f + df], 1)
            p.boxes(at(h * .40, 0, w * .02), [[w * .5, w * .05, h * .40]], (0, 0, 1), out, (0, 1, 0), DARK, .5, rough=.7, metal=.3, fine=.6)
            a, b, t = at(h * .80, -w * .5, w * .08), at(h * .80, w * .5, w * .08), at(h, 0, w * .08)
            p.quads(np.stack([a, b, t, t], 1), IRON * .8, .7, outward=out[None], rough=.6, metal=.4, fine=.6)
            for e in (-1, 1):                                                                         # the frame, up to its point
                p.boxes(at(h * .40, e * w * .56, w * .10), [[w * .07, w * .12, h * .42]], (0, 0, 1), out, (0, 1, 0), STONE, .6, rough=.6, metal=.3, fine=.6)
                p.rods(at(h * .80, e * w * .56, w * .12), at(h * 1.03, 0, w * .12), w * .09, STONE, 6, rough=.6, metal=.3, fine=.5)
            p.rods(at(h * .88, 0, w * .08), at(h * .88, 0, w * .16), w * .13, BRASS, 14, rough=.4, metal=.7, fine=.4)
            for i in range(guns):
                df = (i - (guns - 1) / 2) * w * .94 / guns
                p.boxes(at(h * .40, df + w * .47 / guns, w * .12), [[w * .035, w * .10, h * .38]], (0, 0, 1), out, (0, 1, 0), IRON * 1.1, .6, rough=.6, metal=.4, fine=.5)
                for q in (.20, .52):
                    p.rods(at(h * q, df, w * .05), at(h * q, df, w * .62), w * .075, IRON, 10, rough=.45, metal=.6, fine=.4)
                    p.rods(at(h * q, df, w * .55), at(h * q, df, w * .72), w * .105, BRASS, 10, rough=.4, metal=.7, fine=.3)

    def flying(self, x0, y0, x1, y1, f0, f1, n, keep_off=()):
        """Flying buttresses from the flank up to the spine, with bent pipes between them. keep_off: (f, distance) of what needs room."""
        p, s = self.p, self.s
        f = np.linspace(f0, f1, n); f = f[np.all([np.abs(f - q) > r for q, r in keep_off], axis=0)] if keep_off else f
        o = np.ones(len(f)); t = np.linspace(0, 1, 7)
        path = np.stack([x0 + (x1 - x0) * t, y0 + (y1 - y0) * np.sin(t * np.pi / 2)], 1)
        for side in (-1, 1):
            for (a, b), (c, d) in zip(path, path[1:]):
                A, B = np.stack([o * side * a, o * b, f], 1), np.stack([o * side * c, o * d, f], 1)
                way = unit(B[0] - A[0]); up = unit(np.cross(way, (0, 0, 1.0))); up = up * np.sign(up[1])
                p.boxes((A + B) / 2 - up * s * .12, [[np.linalg.norm(B[0] - A[0]) / 2 * 1.04, s * .20, s * .16]], way, up, (0, 0, 1), STONE, .7, rough=.6, metal=.3, fine=.6)
            spikes(p, np.stack([o * side * x0, o * y0, f], 1), s * .42, s * 2.0, STONE, BRASS)
            m = (f[1:] + f[:-1]) / 2; m = m[np.abs(np.diff(f)) < s * 3]
            for q, r in ((-.12, .13), (.12, .10)):                                                    # pipes that come out of the deck and bend into the spine
                k = np.array([(x0 * .9, y0 - s * .2), (x0 * .9, y0 + s * .55), (x0 * .82, y0 + s * .85), (x1, y0 + s * .85)])
                for (a, b), (c, d) in zip(k, k[1:]):
                    z = m + q * s; e = np.ones(len(m))
                    p.rods(np.stack([e * side * a, e * b, z], 1), np.stack([e * side * c, e * d, z], 1), s * r, BRASS * (.9 if q > 0 else 1.1), 8, rough=.4, metal=.65, fine=.4)

    def masts(self, spots, h):
        """Spired masts with crossed yards and a brass eagle's perch."""
        p = self.p
        for x, y, f in spots:
            at = np.array([x, y, f], float)
            p.turned(at, (0, 1, 0), [(0, h * .055), (h * .08, h * .05), (h * .10, h * .03), (h * .55, h * .018), (h * .56, h * .03), (h * .59, h * .03), (h * .60, h * .012), (h * .96, h * .006), (h, 0)], [STONE, BRASS, IRON, BRASS, BRASS, BRASS, IRON, BRASS], 12, rough=.45, metal=.6, fine=.5)
            for q, w in ((.35, .16), (.48, .12), (.72, .09)):
                p.rods([at + [-w * h, q * h, 0]], [at + [w * h, q * h, 0]], h * .008, IRON, 6, rough=.4, metal=.7)
                p.rods([at + [e * w * h, q * h, 0] for e in (-1, 1)], [at + [e * w * h, q * h + h * .05, 0] for e in (-1, 1)], h * .006, BRASS, 6, rough=.4, metal=.7)

    def drives(self, spots, r, f, long):
        for x, y in spots:
            nozzle(self.p, (x, y, f), r, long, IRON * 1.2, DARK, segments=72, fins=36, hot="#6a4a4a")
            self.skin.hull([[(x + r * np.cos(a), y + r * np.sin(a), z) for a in np.arange(8) * np.pi / 4] for z in (f + 1, f - long)])

    def antennas(self, spots, h):
        for x, y, f, up in spots: self.p.turned(np.array([x, y, f], float), (0, up, 0), [(0, h * .03), (h * .1, h * .025), (h * .12, h * .012), (h * .9, h * .004), (h, 0)], IRON, 10, rough=.4, metal=.7)

    def done(self, name, parts):
        finish(name, {"hull": self.p, **parts}, self.skin, self.guns)
