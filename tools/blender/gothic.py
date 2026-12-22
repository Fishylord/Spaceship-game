"""What the great ships of the Imperium have in common: armoured prow, buttressed flanks, cathedrals and rows of lit windows."""
import numpy as np
from shape import *
from kit import *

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

    def drives(self, spots, r, f, long):
        for x, y in spots:
            nozzle(self.p, (x, y, f), r, long, IRON * 1.2, DARK, segments=72, fins=36, hot="#6a4a4a")
            self.skin.hull([[(x + r * np.cos(a), y + r * np.sin(a), z) for a in np.arange(8) * np.pi / 4] for z in (f + 1, f - long)])

    def antennas(self, spots, h):
        for x, y, f, up in spots: self.p.turned(np.array([x, y, f], float), (0, up, 0), [(0, h * .03), (h * .1, h * .025), (h * .12, h * .012), (h * .9, h * .004), (h, 0)], IRON, 10, rough=.4, metal=.7)

    def done(self, name, parts):
        save(name, {"hull": self.p, **parts}, self.guns)
        self.skin.save(name)
