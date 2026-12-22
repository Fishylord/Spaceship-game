"""Parts that many ships share: plated faces, machinery, windows, nozzles, spires and gun turrets."""
import numpy as np
from shape import *

WINDOW = rgb("#ffe6b8")
unit = lambda v: np.asarray(v, float) / max(1e-12, np.linalg.norm(v))


def tones(rng, n, base, spread=.045):
    t = base * np.clip(1 + rng.normal(0, spread, (n, 1)), .7, 1.25)
    odd = rng.random(n)
    t[odd < .06] *= .82
    t[odd > .95] *= 1.10
    return np.clip(t, 0, 1)


def lamps(p, rng, at, x, y, z, wide=.35, tall=None, glow=1.0, warm=.85):
    """Lit windows: one flat pane each, facing y."""
    at = np.asarray(at, float).reshape(-1, 3)
    k = len(at)
    if k == 0: return
    x, y, z = (np.broadcast_to(np.asarray(a, float).reshape(-1, 3), (k, 3)) for a in (x, y, z))
    a, b = x * wide, z * (tall or wide)
    tone = np.where(rng.random((k, 1)) < warm, WINDOW, rgb("#bcd8ff"))
    p.quads(np.stack([at - a - b, at + a - b, at + a + b, at - a + b], 1), tone, 1, outward=y, rough=.4, glow=glow * rng.uniform(.3, 1, k))


def prism(p, c, n, lift, tone, **k):
    """Raises each four-cornered plate off its surface."""
    c = np.asarray(c, float).reshape(-1, 4, 3)
    up = np.asarray(n) * np.reshape(lift, (-1, 1, 1))
    t = c + up
    tone = np.broadcast_to(tone, (len(c), 3))
    p.quads(t, tone, 1, outward=np.broadcast_to(n, (len(c), 3)), **k)
    middle = c.mean(1)
    for i in range(4):
        j = (i + 1) % 4
        p.quads(np.stack([t[:, i], t[:, j], c[:, j], c[:, i]], 1), tone * .92, .7, outward=(c[:, i] + c[:, j]) / 2 - middle, **k)


def clutter(p, rng, at, x, n, z, size, tall, tone, rough=.55, metal=.4, fine=.4, longest=None):
    """Machinery on a surface, one piece per point: boxes, stepped covers, sloping covers, pipes with clamps, tanks, drums and fins.
    at: feet of the pieces. x, n, z: the surface's axes, one or one per piece. size: (count, 2) half sizes. tall: heights."""
    at = np.asarray(at, float).reshape(-1, 3)
    k = len(at)
    if k == 0: return
    x, n, z = (np.broadcast_to(np.asarray(a, float).reshape(-1, 3), (k, 3)) for a in (x, n, z))
    size, tall = np.asarray(size, float), np.broadcast_to(tall, k).astype(float)
    tone = tones(rng, k, np.asarray(tone, float).reshape(-1, 3)[:1], .1)
    kind = rng.choice(8, k, p=[.30, .16, .14, .16, .07, .07, .06, .04])
    look = dict(rough=rough, metal=metal, fine=fine)

    def some(*which):
        i = np.isin(kind, which)
        return at[i], x[i], n[i], z[i], size[i], tall[i][:, None], tone[i]
    A, X, N, Z, S, H, T = some(0, 1)
    p.boxes(A + N * H / 2, np.hstack([S[:, :1], H / 2, S[:, 1:]]), X, N, Z, T, .4, **look)
    A, X, N, Z, S, H, T = some(1)  # a smaller box on top, set to one end
    p.boxes(A + N * H * 1.3 + Z * S[:, 1:] * .35, np.hstack([S[:, :1] * .6, H * .3, S[:, 1:] * .5]), X, N, Z, T * 1.08, .6, **look)
    A, X, N, Z, S, H, T = some(2)
    p.wedges(A + N * H / 2, np.hstack([S[:, :1], H / 2, S[:, 1:]]), X, N, Z, T, .6, **look)
    A, X, N, Z, S, H, T = some(3)  # pipes in pairs, running to and fro
    r = np.minimum(S.min(1, keepdims=True), H) * .35
    long = S.max(1, keepdims=True) * 2.2 if longest is None else np.minimum(S.max(1, keepdims=True) * 2.2, longest)
    way = np.where(S[:, :1] > S[:, 1:], X, Z); side = np.cross(way, N)
    for s in (-1, 1): p.rods(A + N * r * 1.3 + side * r * 1.3 * s - way * long, A + N * r * 1.3 + side * r * 1.3 * s + way * long, r[:, 0], T, 7, **look)
    for s in (-.7, 0, .7): p.boxes(A + N * r * 1.3 + way * long * s, np.hstack([r * 2.9, r * 1.4, r * .5]), side, N, way, T * .8, .5, **look)
    A, X, N, Z, S, H, T = some(4)  # tanks lying down, with bands
    r = np.minimum(S.min(1, keepdims=True), H) * .7
    long = np.maximum(S.max(1, keepdims=True), r * 1.3)
    p.rods(A + N * r - Z * long, A + N * r + Z * long, r[:, 0], T * 1.1, 12, **look)
    p.rods(A + N * r - Z * long * 1.12, A + N * r + Z * long * 1.12, r[:, 0] * .7, T * .8, 12, **look)
    for s in (-.55, .55): p.rods(A + N * r + Z * long * (s - .06), A + N * r + Z * long * (s + .06), r[:, 0] * 1.1, T * .75, 12, **look)
    A, X, N, Z, S, H, T = some(5)  # drums and hatches
    r = S.mean(1)
    p.rods(A, A + N * H * .6, r, T, 14, **look)
    p.rods(A, A + N * H * .8, r * .72, T * .7, 14, **look)
    p.rods(A, A + N * H, r * .3, T * 1.1, 8, **look)
    A, X, N, Z, S, H, T = some(6)  # cooling fins
    for s in np.linspace(-1, 1, 6): p.boxes(A + N * H / 2 + X * S[:, :1] * s, np.hstack([S[:, :1] * .07, H / 2, S[:, 1:]]), X, N, Z, T, .4, **look)
    A, X, N, Z, S, H, T = some(7)  # a thin mast with a foot
    p.rods(A, A + N * H * .3, S.min(1) * .5, T, 8, **look)
    p.rods(A, A + N * H * 1.8, S.min(1) * .14, T * .8, 6, **look)


class Face:
    """A flat convex face with its own 2D axes: x runs `along`, z across, n points out."""
    def __init__(self, corners, out, along=(0, 0, 1)):
        c = np.asarray(corners, float)
        n = sum(np.cross(c[i] - c[0], c[i + 1] - c[0]) for i in range(1, len(c) - 1))
        self.n = unit(n) if n @ np.asarray(out, float) > 0 else -unit(n)
        self.o = c.mean(0)
        self.x = unit(np.asarray(along, float) - self.n * (self.n @ np.asarray(along, float)))
        self.z = np.cross(self.x, self.n)
        self.poly = turn_left(np.stack([(c - self.o) @ self.x, (c - self.o) @ self.z], 1))

    def at(self, uv, lift=0.0):
        uv = np.asarray(uv, float).reshape(-1, 2)
        return self.o + uv[:, :1] * self.x + uv[:, 1:] * self.z + self.n * np.reshape(lift, (-1, 1))

    def holds(self, uv, edge=0.0):
        ok = np.ones(len(uv), bool)
        for a, b in zip(self.poly, np.roll(self.poly, -1, 0)):
            e = b - a
            ok &= (e[0] * (uv[:, 1] - a[1]) - e[1] * (uv[:, 0] - a[0])) / max(1e-9, np.linalg.norm(e)) > edge
        return ok

    def scatter(self, rng, count, edge=1.0, keep=None):
        """Random points inside. keep: a test on their places in space."""
        lo, hi = self.poly.min(0), self.poly.max(0)
        uv = lo + (hi - lo) * rng.random((int(count * np.prod(hi - lo) / max(1e-9, area(self.poly))), 2))
        uv = uv[self.holds(uv, edge)]
        return uv if keep is None else uv[keep(self.at(uv))]


def cladding(p, rng, corners, out, tone, big, small, along=(0, 0, 1), lifts=(.10, .18, .30, .55), gap=.22, spread=.018, base=.55, rough=.62, metal=.12, fine=1.0):
    """Covers a flat face with plates whose cuts follow its own edges: large, quiet and thin, so that the seams draw the pattern."""
    f = Face(corners, out, along)
    p.plates([f.at(f.poly)], f.n, 0.0, tone * base, rough=.7, metal=.2, fine=fine)
    inner = shrink(f.poly, gap / 2)
    lo, hi = f.poly.min(0), f.poly.max(0)
    polys = []
    for a, b, c, d in rects(rng, lo[0], hi[0], lo[1], hi[1], big, small, .3):
        g = gap / 2
        q = clip([(a + g, c + g), (b - g, c + g), (b - g, d - g), (a + g, d - g)], inner)
        if len(q) >= 3 and area(q) > small * gap: polys.append(f.at(q))
    if polys: p.plates(polys, f.n, rng.choice(lifts, len(polys), p=[.4, .35, .18, .07]), tones(rng, len(polys), tone, spread), rough=rough, metal=metal, fine=fine)
    return f


def fittings(p, rng, face, tone, scale=1.0, bays=0, runs=0, plates=0, hatches=0, clusters=0, pale=None, dark=rgb("#34373a"), taken=None):
    """Built-up details on a flat face, each a thing of its own and never two in the same place: sunken bays full of machinery, bundles of pipes that
    bend and end in junction boxes, armour plates with cut corners, round hatches, and small gear standing in groups. Sizes are for a big ship; scale fits others."""
    pale = tone * 1.08 if pale is None else pale
    taken = [] if taken is None else taken
    X, N, Z = face.x, face.n, face.z

    def place(r, edge):
        """A free spot for something of this radius, or None."""
        for uv in face.scatter(rng, 24, edge):
            if all(np.hypot(*(uv - c)) > r + k for c, k in taken):
                taken.append((uv, r))
                return uv
        return None
    ring = lambda uv, w, h, cut: uv + np.array([(-w + cut, -h), (w - cut, -h), (w, -h + cut), (w, h - cut), (w - cut, h), (-w + cut, h), (-w, h - cut), (-w, -h + cut)])
    for _ in range(bays):
        w, h = scale * rng.uniform(5, 12), scale * rng.uniform(3.5, 6)
        if rng.random() < .5: w, h = h, w
        uv = place(max(w, h) * 1.15, max(w, h) * 1.05)
        if uv is None: continue
        cut, rim, up = min(w, h) * .35, scale * .8, scale * .9
        outer, inner = ring(uv, w, h, cut), ring(uv, w - rim, h - rim, cut * .85)
        p.plates([face.at(inner)], N, scale * .62, dark, rough=.7, metal=.4, fine=.4)
        a, b = outer, inner
        c, d = np.roll(a, -1, 0), np.roll(b, -1, 0)
        p.quads(np.stack([face.at(a, up * .7), face.at(c, up * .7), face.at(d, up), face.at(b, up)], 1), pale, .9, outward=N[None], rough=.6, metal=.2, fine=.6)     # a sloping rim
        p.quads(np.stack([face.at(a), face.at(c), face.at(c, up * .7), face.at(a, up * .7)], 1), tone * .8, .6, outward=face.at(a) - face.at(uv), rough=.6, metal=.2, fine=.6)
        p.quads(np.stack([face.at(b, up), face.at(d, up), face.at(d, scale * .6), face.at(b, scale * .6)], 1), tone * .5, .4, outward=face.at(uv) - face.at(b), rough=.7, metal=.3, fine=.4)
        k = int(rng.integers(9, 16))
        at = uv + rng.uniform(-.8, .8, (k, 2)) * [w - rim, h - rim]
        clutter(p, rng, face.at(at, scale * .6), X, N, Z, np.exp(rng.normal(-.25, .4, (k, 2))) * scale, rng.uniform(.4, 1.3, k) * scale, tone * .7, longest=min(w, h) * .5)
        for t in np.linspace(-.6, .6, int(rng.integers(2, 5))):  # beams across
            u = uv + np.array([(w - rim) * t, 0]) if w > h else uv + np.array([0, (h - rim) * t])
            half = [scale * .22, scale * .2, h - rim] if w > h else [w - rim, scale * .2, scale * .22]
            p.boxes(face.at(u, up * .95), [half], X, N, Z, pale * .9, .8, rough=.6, metal=.3, fine=.4)
    for _ in range(plates):
        w, h = scale * rng.uniform(6, 15), scale * rng.uniform(4, 9)
        uv = place(max(w, h), max(w, h))
        if uv is None: continue
        q = ring(uv, w, h, min(w, h) * rng.uniform(.25, .6))
        if rng.random() < .5: q = np.delete(q, [0, 1] if rng.random() < .5 else [4, 5], 0)     # not the same on both ends
        lift = scale * rng.uniform(.5, .9)
        p.plates([face.at(q)], N, lift, pale, rough=.6, metal=.15, fine=.9)
        p.plates([face.at(uv + (q - uv) * .72)], N, lift * 1.55, pale * .97, rough=.6, metal=.15, fine=.9)
        c = face.at(uv + (q - uv) * .86, lift)
        p.rods(c, c + N * scale * .22, np.full(len(c), scale * .3), tone * .7, 8, rough=.5, metal=.5, fine=.2)      # bolts in the corners
    for _ in range(runs):
        long, way = scale * rng.uniform(12, 34), rng.integers(2)
        uv = place(scale * 4, scale * 5)
        if uv is None: continue
        d = np.eye(2)[way] * rng.choice([-1, 1]); e = np.array([-d[1], d[0]]) * rng.choice([-1, 1])
        bend = rng.uniform(.35, .75)
        line = np.array([uv, uv + d * long * bend, uv + d * (long * bend + scale * 3) + e * scale * 3, uv + d * long + e * scale * 3])
        if not face.holds(line, scale * 2.5).all(): continue
        n = int(rng.integers(2, 5)); r = scale * .34
        for j in range(n):
            path = face.at(line + e * (j - (n - 1) / 2) * r * 2.5, r * 1.2)
            p.rods(path[:-1], path[1:], np.full(3, r * (.8 if j % 2 else 1)), tone * (.75 if j % 2 else .9), 8, rough=.5, metal=.5, fine=.3)
        steps = np.arange(scale * 2, long * bend, scale * 4)
        if len(steps): p.boxes(face.at(uv + d * steps[:, None], r * 1.1), [np.array([r * .7, r * 1.4, r * 1.35 * n]) if way == 0 else np.array([r * 1.35 * n, r * 1.4, r * .7])], X, N, Z, tone * .7, .6, rough=.6, metal=.4, fine=.3)
        for at, big in ((line[0], 1.0), (line[-1], .75)):                                      # junction boxes with a lid
            g = scale * np.array([1.9, .75, 1.6]) * big
            p.boxes(face.at(at, g[1]), [g], X, N, Z, tone * .95, .6, rough=.6, metal=.3, fine=.5)
            p.boxes(face.at(at, g[1] * 2.15), [g * [.75, .16, .75]], X, N, Z, pale, .9, rough=.6, metal=.2, fine=.5)
    for _ in range(hatches):
        r = scale * rng.uniform(1.3, 3.2)
        uv = place(r * 1.5, r * 1.8)
        if uv is None: continue
        c = face.at(uv)[0]
        p.turned(c, N, np.array([(0, 1.25), (.16, 1.25), (.2, 1.08), (.2, .95), (.08, .92), (.08, .8), (.26, .72), (.36, .35), (.38, 0)]) * r, [pale, pale, tone, dark, dark, tone, pale, tone], 20, rough=.55, metal=.3, fine=.4)
        w = np.arange(8) * np.pi / 4
        c = face.at(uv + np.stack([np.cos(w), np.sin(w)], 1) * r * 1.16, r * .16)
        p.rods(c, c + N * r * .07, np.full(8, r * .06), tone * .6, 6, rough=.5, metal=.5, fine=.2)
    for _ in range(clusters):
        uv = place(scale * 3, scale * 3.5)
        if uv is None: continue
        k = int(rng.integers(5, 11))
        at = uv + rng.normal(0, 1.7, (k, 2)) * scale
        clutter(p, rng, face.at(at, .1), X, N, Z, np.clip(np.exp(rng.normal(-.45, .45, (k, 2))), .2, 1.6) * scale, rng.uniform(.4, 1.5, k) * scale, tone * .85, longest=3 * scale)
    return taken


def panel(p, rng, q, tone, big, small, out=None, lift=None, gap=None, grit=0.0, tall=None, windows=0, lamp=None, tall_lamp=None, rough=.6, metal=.2, fine=1.0, spread=.045, grit_tone=None):
    """A four-cornered face covered in plates, with `grit` small boxes per plate area and `windows` lit panes per 100 small plates."""
    q = np.asarray(q, float)
    n = unit(np.cross(q[2] - q[0], q[3] - q[1]))
    if out is not None and n @ np.asarray(out, float) < 0: n = -n
    long = (np.linalg.norm(q[1] - q[0]) + np.linalg.norm(q[2] - q[3])) / 2
    wide = (np.linalg.norm(q[3] - q[0]) + np.linalg.norm(q[2] - q[1])) / 2
    p.quads(q[None], tone * .55, .7, outward=n[None], rough=.7, metal=.3, fine=fine)
    if min(long, wide) < small * .3: return n
    lift, gap, tall = lift or small * .05, gap or small * .04, tall or small * .25
    at = lambda u, v: (1 - u)[:, None] * (1 - v)[:, None] * q[0] + u[:, None] * (1 - v)[:, None] * q[1] + (u * v)[:, None] * q[2] + (1 - u)[:, None] * v[:, None] * q[3]
    r = rects(rng, 0, long, 0, wide, big, small, .3)
    a, b, c, d = (r[:, 0] + gap / 2) / long, (r[:, 1] - gap / 2) / long, (r[:, 2] + gap / 2) / wide, (r[:, 3] - gap / 2) / wide
    prism(p, np.stack([at(a, c), at(b, c), at(b, d), at(a, d)], 1), n, lift * rng.choice([.5, 1, 1.6, 2.6], len(r), p=[.4, .35, .18, .07]), tones(rng, len(r), tone, spread), rough=rough, metal=metal, fine=fine)
    x = unit(q[1] - q[0] + q[2] - q[3]) if long > 0 else unit(q[2] - q[1])
    z = np.cross(x, n)
    k = int(grit * long * wide / small ** 2)
    if k:
        u, v = rng.uniform(.02, .98, k), rng.uniform(.03, .97, k)
        keep = np.sin(u * long / small * .7 + 1) * np.sin(v * wide / small * .9) + rng.normal(0, .5, k) > -.1
        u, v = u[keep], v[keep]
        size = np.exp(rng.normal(-1.7, .5, (len(u), 2))) * small
        h = tall * rng.uniform(.15, .6, len(u)) * np.where(rng.random(len(u)) < .1, 2, 1)
        clutter(p, rng, at(u, v), x, n, z, np.minimum(size, small * .6), h * 2, tone * .85 if grit_tone is None else grit_tone, fine=fine * .6, longest=small * .8)
    k = int(windows * long * wide / small ** 2 / 100)
    if k and lamp:
        step = (tall_lamp or lamp) * 5
        rows = max(1, int(wide / step))
        v = (rng.integers(0, rows, k) + .5) / rows
        u = np.floor(rng.uniform(.01, .99, k) * long / lamp / 3.2) * lamp * 3.2 / long
        lamps(p, rng, at(np.clip(u, .01, .99), v) + n * (lift * 2.7 + lamp * .02), x, n, z, lamp, tall_lamp)
    return n


def loft(p, rng, skin, sections, tone, big, small, caps=(True, True), sides=None, axis=2, **k):
    """Joins rings of (a, b) points at places along an axis (2: along the ship, 1: upwards) into a plated body, and tells `skin` its shape."""
    def ring(s):
        place, pts = s
        return np.array([(a, b, place) if axis == 2 else (a, place, b) for a, b in pts], float)
    rings = [ring(s) for s in sections]
    m = len(rings[0])
    if skin is not None: skin.hull([r.tolist() for r in rings])
    for A, B in zip(rings, rings[1:]):
        middle = (A.mean(0) + B.mean(0)) / 2
        for j in range(m):
            i = (j + 1) % m
            q = np.array([A[j], B[j], B[i], A[i]])
            if min(np.linalg.norm(q[0] - q[3]) + np.linalg.norm(q[1] - q[2]), np.linalg.norm(q[0] - q[1]) + np.linalg.norm(q[3] - q[2])) < 1e-6: continue
            extra = dict(k)
            if sides and j in sides: extra.update(sides[j])
            panel(p, rng, q, extra.pop("tone", tone), big, small, out=q.mean(0) - middle, **extra)
    for want, r, other in ((caps[0], rings[0], rings[1]), (caps[1], rings[-1], rings[-2])):
        if not want: continue
        for j in range(m // 2 - 1):
            q = np.array([r[j], r[j + 1], r[m - 2 - j], r[m - 1 - j]])
            panel(p, rng, q, tone, big, small, out=r.mean(0) - other.mean(0), **k)


def ring8(x0, x1, y0, y1, cut):
    """A box section with its corners cut off."""
    c = min(cut, (x1 - x0) / 2.01, (y1 - y0) / 2.01)
    return [(x0 + c, y0), (x1 - c, y0), (x1, y0 + c), (x1, y1 - c), (x1 - c, y1), (x0 + c, y1), (x0, y1 - c), (x0, y0 + c)]


def nozzle(p, at, r, long, tone, dark, way=(0, 0, -1), segments=56, fins=24, hot="#7a4a30"):
    prof = np.array([(0, 1.10), (.09, 1.09), (.12, 1.0), (.24, .98), (.27, 1.04), (.35, 1.04), (.38, .95), (.75, .88), (.80, .92), (1, .92), (1, .84), (.5, .76), (.2, .5), (.12, .25), (.05, 0)]) * [long, r]
    p.turned(np.asarray(at, float), way, prof, [tone, tone, dark, tone, tone, tone * .9, tone * .9, dark, tone, dark, dark * .8, dark * .6, rgb(hot) * .7, rgb(hot)], segments, rough=.45, metal=.6, fine=min(1, r * .02 + .1))
    way = unit(way)
    side = unit(np.cross(way, [0, 1, 0]))
    up = np.cross(way, side)
    a = np.arange(fins) / fins * 2 * np.pi
    d, e = np.cos(a)[:, None] * side + np.sin(a)[:, None] * up, -np.sin(a)[:, None] * side + np.cos(a)[:, None] * up
    p.boxes(np.asarray(at) + d * r * .95 + way * long * .56, [[r * .02, r * .035, long * .17]], e, d, way, tone * .8, .5, rough=.5, metal=.5)


def spikes(p, at, w, h, tone, trim=None, stand=.55):
    """Square pinnacles: a shaft with a collar and a tall pyramid. at: middle of the foot, standing on +y."""
    at = np.asarray(at, float).reshape(-1, 3)
    k = len(at)
    w, h = np.broadcast_to(w, k).astype(float), np.broadcast_to(h, k).astype(float)
    up = np.array([0, 1.0, 0])
    X, Z = np.array([1.0, 0, 0]), np.array([0, 0, 1.0])
    s = h * stand
    p.boxes(at + up * (s / 2)[:, None], np.stack([w / 2, s / 2, w / 2], 1), X, up, Z, tone, .6, rough=.6, metal=.3, fine=.5)
    p.boxes(at + up * s[:, None], np.stack([w * .65, w * .12, w * .65], 1), X, up, Z, tone * .8 if trim is None else trim, .7, rough=.45, metal=.6, fine=.3)
    foot, tip = at + up * (s + w * .1)[:, None], at + up * h[:, None]
    for a, b in ((X, Z), (Z, X)):
        for sign in (-1, 1):
            e = foot + a * (sign * w / 2)[:, None]
            p.quads(np.stack([e - b * (w / 2)[:, None], e + b * (w / 2)[:, None], tip, tip], 1), tone, [.7], outward=np.broadcast_to(a * sign, (k, 3)), rough=.55, metal=.35, fine=.5)


def turret(width, barrels, long, gap, ion=False, hull=rgb("#a4a7a8"), steel=rgb("#74787b"), pale=rgb("#b9bbba")):
    """A gun turret looking forward, on its -y side. width: across the house."""
    p = Part(); w = width
    p.skin = Skin()
    grey, dark = hull * .85, rgb("#4a4d50")
    p.turned(np.zeros(3), (0, 1, 0), [(0, w * .62), (w * .10, w * .62), (w * .13, w * .56), (w * .20, w * .50)], [grey, steel, dark], 32, rough=.5, metal=.4)
    y0, y1 = w * .18, w * .50
    a = np.array([(-.5, -.45), (.5, -.45), (.52, .12), (.34, .48), (-.34, .48), (-.52, .12)]) * w
    b = a * .82 + [0, -.04 * w]
    r = np.random.default_rng(int(w * 10) + barrels)
    for i in range(6):
        j = (i + 1) % 6
        q = np.array([[a[i][0], y0, a[i][1]], [a[j][0], y0, a[j][1]], [b[j][0], y1, b[j][1]], [b[i][0], y1, b[i][1]]])
        panel(p, r, q, hull, w * .5, w * .16, out=[(a[i] + a[j])[0], w * .2, (a[i] + a[j])[1]], lift=w * .008, gap=w * .008, fine=.6)
    p.quads([[[b[0][0], y1, b[0][1]], [b[1][0], y1, b[1][1]], [b[2][0], y1, b[2][1]], [b[5][0], y1, b[5][1]]], [[b[5][0], y1, b[5][1]], [b[2][0], y1, b[2][1]], [b[3][0], y1, b[3][1]], [b[4][0], y1, b[4][1]]]], pale, 1, outward=np.array([[0, 1.0, 0]]), rough=.55, metal=.3, fine=.6)
    for x in (-.26, .26): p.turned(np.array([x * w, y1, -.18 * w]), (0, 1, 0), [(0, w * .07), (w * .02, w * .07), (w * .025, w * .05), (w * .025, 0)], steel, 16, rough=.4, metal=.6)
    k = 26
    h = np.stack([r.uniform(.01, .05, k), r.uniform(.005, .018, k), r.uniform(.01, .07, k)], 1) * w
    clutter(p, r, np.stack([r.uniform(-.32, .32, k) * w, np.full(k, y1), r.uniform(-.32, .24, k) * w], 1), (1, 0, 0), (0, 1, 0), (0, 0, 1), h[:, [0, 2]], h[:, 1] * 2, steel, longest=w * .1)
    ring = lambda y, q: [(q * np.cos(t), y, q * np.sin(t)) for t in np.arange(8) * np.pi / 4]
    p.skin.hull([ring(0, w * .62), ring(w * .18, w * .55)])
    p.skin.hull([[(x, y0, z) for x, z in a], [(x, y1, z) for x, z in b]])
    for i in range(barrels):
        x = (i - (barrels - 1) / 2) * gap
        g = np.array([x, w * .34, w * .30])
        t = w * .055
        p.turned(g, (0, .05, 1), [(0, t * 2.2), (long * .10, t * 2.2), (long * .13, t * 1.5), (long * .45, t * 1.35), (long * .47, t), (long * .92, t * .8), (long * .93, t * 1.25), (long, t * 1.15), (long, t * .6), (long * .9, 0)], [grey, steel, grey, steel, steel, steel, dark, dark, dark], 20, rough=.4, metal=.6)
        q = t * (1.3 if not ion else 2)
        p.skin.hull([[(x + c * q, g[1] + d * q + z * .05, g[2] + z) for c, d in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for z in (0, long)])
        if ion: p.turned(g + [0, long * .035, long * .62], (0, .05, 1), [(0, t), (t, t * 2.4), (t * 3, t * 2.4), (t * 4, t)], pale, 20, rough=.35, metal=.5)
    return p
