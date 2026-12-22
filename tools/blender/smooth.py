"""Smooth, grown-looking hulls: long bodies with oval sections, clad in curved plates. For Mon Calamari ships."""
import numpy as np
from mathutils.bvhtree import BVHTree
from kit import *


def curve(x, xs, ys):
    """A smooth line through given points that never overshoots them."""
    xs, ys = np.asarray(xs, float), np.asarray(ys, float)
    if xs[0] > xs[-1]: xs, ys = xs[::-1], ys[::-1]
    h, d = np.diff(xs), np.diff(ys) / np.diff(xs)
    m = np.concatenate([[d[0]], [0 if a * b <= 0 else 2 * a * b / (a + b) for a, b in zip(d, d[1:])], [d[-1]]])
    i = np.clip(np.searchsorted(xs, x) - 1, 0, len(h) - 1)
    t = np.clip((x - xs[i]) / h[i], 0, 1)
    return (1 + 2 * t) * (1 - t) ** 2 * ys[i] + t * (1 - t) ** 2 * h[i] * m[i] + t * t * (3 - 2 * t) * ys[i + 1] + t * t * (t - 1) * h[i] * m[i + 1]


class Body:
    """stations: rows of (fwd, right, up, half width, height above, depth below), from the bow backwards. front, back: over what length the ends
    are rounded off, 0 for a cut end. square: 2 is an oval, more is boxier. frame: (place, x, up, fwd) when it does not lie along the ship."""
    def __init__(self, stations, front, back, square=2.3, frame=None, fine=(3.5, 3.5), tail=1.0):
        s = np.asarray(stations, float)
        self.s, self.front, self.back, self.square, self.tail = s, front, back, square, tail
        self.o, *axes = frame if frame is not None else (np.zeros(3), (1, 0, 0), (0, 1, 0), (0, 0, 1))
        self.o, self.axes = np.asarray(self.o, float), np.array([np.asarray(a, float) for a in axes])
        f0, f1 = s[0, 0], s[-1, 0]
        f = f0 + (f1 - f0) * (1 - np.cos(np.linspace(0, np.pi, 1500))) / 2
        q = self.section(f)
        way = np.concatenate([[0], np.cumsum(np.sqrt(np.diff(f) ** 2 + np.max(np.abs(np.diff(q[:, 2:], axis=0)), 1) ** 2))])
        self.long = way[-1]
        nu = max(8, int(self.long / fine[0]))
        f = np.interp(np.linspace(0, way[-1], nu + 1), way, f)
        q = self.section(f)
        a = np.linspace(0, 2 * np.pi, 361)
        k = 2 / square
        sx, cy = np.sign(np.sin(a)) * np.abs(np.sin(a)) ** k, -np.sign(np.cos(a)) * np.abs(np.cos(a)) ** k
        round_ = 2 * np.pi * np.sqrt((q[:, 2].max() ** 2 + q[:, 3:].max() ** 2) / 2)
        nv = max(12, 2 * int(round_ / fine[1] / 2))
        rows, self.girth = [], []
        for (cx, cu, w, up, down), z in zip(q, f):
            p = np.stack([cx + w * sx, cu + np.where(cy > 0, up, down) * cy, np.full(361, z)], 1)
            d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
            self.girth.append(d[-1])
            v = np.linspace(0, max(d[-1], 1e-9), nv + 1)
            rows.append(np.stack([np.interp(v, d, p[:, i]) for i in range(3)], 1) if d[-1] > 1e-6 else np.repeat(p[:1], nv + 1, 0))
        g = np.array(rows)
        self.girth = np.array(self.girth)
        du = np.gradient(g, axis=0)
        ring = np.concatenate([g[:, -2:-1], g, g[:, 1:2]], 1)
        n = np.cross(ring[:, 2:] - ring[:, :-2], du)
        n = n / np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-12)
        middle = np.stack([q[:, 0], q[:, 1], f], 1)[:, None]
        if np.sum(n * (g - middle)) < 0: n = -n
        if front: n[0] = (0, 0, 1)
        if back: n[-1] = (0, 0, -1)
        self.grid, self.normals, self.f = self.out(g), n @ self.axes, f

    def out(self, p): return self.o + p @ self.axes

    def section(self, f):
        """(right, up, half width, height, depth) at places along it."""
        f = np.asarray(f, float)
        q = np.stack([curve(f, self.s[:, 0], self.s[:, i]) for i in range(1, 6)], 1)
        cap = np.ones(len(f))
        if self.front: cap *= np.sqrt(np.maximum(0, 1 - (1 - np.clip((self.s[0, 0] - f) / self.front, 0, 1)) ** 2))
        if self.back: cap *= np.sqrt(np.maximum(0, 1 - (1 - np.clip((f - self.s[-1, 0]) / self.back, 0, 1)) ** 2)) ** self.tail
        q[:, 2:] *= cap[:, None]
        return q

    def at(self, u, v):
        """Points and normals. u: metres from the bow along it, v: turns round it from the keel."""
        nu, nv = self.grid.shape[0] - 1, self.grid.shape[1] - 1
        a, b = np.clip(u / self.long * nu, 0, nu - 1e-6), np.mod(v, 1) * nv
        i, j = a.astype(int), np.minimum(b.astype(int), nv - 1)
        a, b = (a - i)[..., None], (b - j)[..., None]
        mix = lambda g: (g[i, j] * (1 - b) + g[i, j + 1] * b) * (1 - a) + (g[i + 1, j] * (1 - b) + g[i + 1, j + 1] * b) * a
        n = mix(self.normals)
        return mix(self.grid), n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-12)

    def holds(self, p, deep=0.0):
        """Whether points lie inside, at least `deep` metres."""
        p = (np.asarray(p, float) - self.o) @ self.axes.T
        shape = p.shape[:-1]
        p = p.reshape(-1, 3)
        ok = (p[:, 2] < self.s[0, 0] - deep) & (p[:, 2] > self.s[-1, 0] + deep)
        q = self.section(np.clip(p[:, 2], self.s[-1, 0], self.s[0, 0]))
        x, y = np.abs(p[:, 0] - q[:, 0]), p[:, 1] - q[:, 1]
        w, h = np.maximum(q[:, 2] - deep, 1e-3), np.maximum(np.where(y > 0, q[:, 3], q[:, 4]) - deep, 1e-3)
        return (ok & ((x / w) ** self.square + (np.abs(y) / h) ** self.square < 1)).reshape(shape)

    def rings(self, step, corners=16, swell=1.0):
        """Outlines for the solid shape."""
        n = max(2, int(round(self.long / step)))
        i = np.unique(np.round(np.linspace(0, len(self.f) - 1, n + 1)).astype(int))
        j = np.round(np.arange(corners) * (self.grid.shape[1] - 1) / corners).astype(int)
        middle = self.grid[:, :-1].mean(1)[:, None]
        g = middle + (self.grid[:, j] - middle) * swell
        return [g[k] for k in i]


def hidden(others, points, deep):
    out = np.zeros(points.shape[:-1], bool)
    for b in others: out |= b.holds(points, deep)
    return out


def under(p, body, tone, step=2, others=(), sink=.6, **k):
    """The dark skin below the plates, `sink` metres down so that it never shows through them where they are flat and it is round."""
    g, n = body.grid[::step], body.normals[::step]
    if (len(body.grid) - 1) % step: g, n = np.concatenate([g, body.grid[-1:]]), np.concatenate([n, body.normals[-1:]])
    g, n = g[:, ::step] if (g.shape[1] - 1) % step == 0 else g, n[:, ::step] if (n.shape[1] - 1) % step == 0 else n
    a, b = g.shape[:2]
    i, j = np.meshgrid(np.arange(a - 1), np.arange(b - 1), indexing="ij")
    q = (i * b + j).ravel()
    keep = ~hidden(others, g, 2.0).reshape(-1)
    t = np.concatenate([np.stack([q, q + 1, q + b + 1], 1), np.stack([q, q + b + 1, q + b], 1)])
    t = t[keep[t].any(1)]
    g = g - n * sink
    p.add(g.reshape(-1, 3), n.reshape(-1, 3), facing(g.reshape(-1, 3), n.reshape(-1, 3), t), tone, **{**dict(rough=.7, metal=.3, fine=1), **k})


def facing(v, n, t):
    """Turns triangles so that they look the way their normals do."""
    if not len(t): return t
    c = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    back = np.sum(c * n[t].sum(1), 1) < 0
    t = t.copy(); t[back] = t[back][:, ::-1]
    return t


def patches(p, body, r, tones_, lift, paint=None, bend=11.0, drop=.95, **k):
    """Curved plates. r: (u0, u1, v0, v1) with u in metres and v in turns; lift: one height each. paint: colour by place."""
    r, lift = np.asarray(r, float), np.broadcast_to(lift, len(r))
    wide = (r[:, 3] - r[:, 2]) * np.interp((r[:, 0] + r[:, 1]) / 2, np.linspace(0, body.long, len(body.girth)), body.girth)
    nu, nv = (np.clip(np.ceil(s / bend), 1, 12).astype(int) for s in (r[:, 1] - r[:, 0], wide))
    for a, b in np.unique(np.stack([nu, nv], 1), axis=0):
        s = np.flatnonzero((nu == a) & (nv == b))
        x, y = (q.ravel() for q in np.meshgrid(np.linspace(0, 1, a + 1), np.linspace(0, 1, b + 1), indexing="ij"))
        u = r[s, 0:1] + (r[s, 1:2] - r[s, 0:1]) * x
        v = r[s, 2:3] + (r[s, 3:4] - r[s, 2:3]) * y
        at, n = body.at(u, v)
        top = at + n * lift[s, None, None]
        m = (a + 1) * (b + 1)
        c = np.repeat(tones_[s][:, None], m, 1)
        if paint is not None: c = np.clip(c * paint(at)[..., None], 0, 1)
        i, j = np.meshgrid(np.arange(a), np.arange(b), indexing="ij")
        q = (i * (b + 1) + j).ravel()
        one = np.concatenate([np.stack([q, q + 1, q + b + 2], 1), np.stack([q, q + b + 2, q + b + 1], 1)])
        t = (one[None] + np.arange(len(s))[:, None, None] * m).reshape(-1, 3)
        V, N = top.reshape(-1, 3), n.reshape(-1, 3)
        p.add(V, N, facing(V, N, t), c.reshape(-1, 3), **k)
        g = np.arange(m).reshape(a + 1, b + 1)
        rim = np.concatenate([g[:-1, 0], g[-1, :-1], g[:0:-1, -1], g[0, :0:-1]])
        nxt = np.roll(rim, -1)
        low = at - n * drop
        quad = np.stack([top[:, rim], top[:, nxt], low[:, nxt], low[:, rim]], 2).reshape(-1, 4, 3)
        middle = top.mean(1)[:, None]
        away = ((top[:, rim] + top[:, nxt]) / 2 - middle).reshape(-1, 3)
        p.quads(quad, np.repeat(tones_[s] * .8, len(rim), 0), .75, outward=away, **k)


def clad(p, rng, body, tones_, big, small, lifts, gap, others=(), band=90.0, paint=None, start=0.0, end=0.0, slim=1.0, **k):
    """Covers a body with irregular curved plates in belts, leaving out what lies inside other bodies. tones_: colours by place. slim: how much longer than wide the plates are."""
    u = start
    out = []
    girth = lambda a, b: body.girth[int(a / body.long * (len(body.girth) - 1)):int(np.ceil(b / body.long * (len(body.girth) - 1))) + 1].max()
    while u < body.long - end - 1e-3:
        to = u + band * rng.uniform(.75, 1.25)
        if to > body.long - end - band * .45: to = body.long - end
        round_ = girth(u, to)
        r = rects(rng, u, to, 0, round_ * slim, big, small, .3) / [1, 1, slim, slim]
        r = r + np.array([gap, -gap, gap, -gap]) / 2
        r = r[(r[:, 1] - r[:, 0] > gap) & (r[:, 3] - r[:, 2] > gap)]
        r[:, 2:] = r[:, 2:] / round_ + rng.random()
        out.append(r); u = to
    r = np.concatenate(out)
    x, y = np.meshgrid([0, .5, 1], [0, .5, 1])
    at, _ = body.at(r[:, 0:1] + (r[:, 1:2] - r[:, 0:1]) * x.ravel(), r[:, 2:3] + (r[:, 3:4] - r[:, 2:3]) * y.ravel())
    keep = ~hidden(others, at, 2.0).all(1)
    r, at = r[keep], at[keep]
    patches(p, body, r, tones_(at.mean(1)), rng.choice(lifts, len(r)), paint, **k)
    return r


def eggs(p, at, n, way, size, tone, rows=5, segments=10, **k):
    """Many small streamlined bumps, half sunk. size: (count, 3) half length, half width, height; blunt in front."""
    at, n = np.asarray(at, float).reshape(-1, 3), np.asarray(n, float).reshape(-1, 3)
    if not len(at): return
    size = np.broadcast_to(np.asarray(size, float).reshape(-1, 3), (len(at), 3))
    z = np.asarray(way, float) - n * np.sum(np.asarray(way, float) * n, 1, keepdims=True)
    z /= np.linalg.norm(z, axis=1, keepdims=True)
    x = np.cross(n, z)
    s = np.sin(np.linspace(-np.pi / 2, np.pi / 2, rows * 2 + 1))
    a = np.linspace(-.25, np.pi + .25, segments + 1)
    S, A = (q.ravel() for q in np.meshgrid(s, a, indexing="ij"))
    long = np.where(S > 0, S * .75, S * 1.25)
    r = np.sqrt(np.maximum(0, 1 - S ** 2))
    L, X, Y = long, r * np.cos(A), r * np.sin(A)
    v = at[:, None] + z[:, None] * (L * size[:, :1])[..., None] + x[:, None] * (X * size[:, 1:2])[..., None] + n[:, None] * (Y * size[:, 2:])[..., None]
    m = z[:, None] * (S / size[:, :1])[..., None] + x[:, None] * (X / size[:, 1:2])[..., None] + n[:, None] * (Y / size[:, 2:])[..., None]
    m /= np.maximum(np.linalg.norm(m, axis=2, keepdims=True), 1e-12)
    w, c = segments + 1, len(S)
    i, j = np.meshgrid(np.arange(rows * 2), np.arange(segments), indexing="ij")
    q = (i * w + j).ravel()
    one = np.concatenate([np.stack([q, q + 1, q + w + 1], 1), np.stack([q, q + w + 1, q + w], 1)])
    t = (one[None] + np.arange(len(at))[:, None, None] * c).reshape(-1, 3)
    V, N = v.reshape(-1, 3), m.reshape(-1, 3)
    tone = np.broadcast_to(np.asarray(tone, float).reshape(-1, 3), (len(at), 3))
    p.add(V, N, facing(V, N, t), np.repeat(tone, c, 0), np.tile(np.clip(.55 + Y, .55, 1), len(at)), **{**dict(rough=.55, metal=.25, fine=.6), **k})


class Ground:
    """The outer surface of several bodies together, to stand things on."""
    def __init__(self, bodies):
        v, t, n, c = [], [], [], 0
        for b in bodies:
            a, w = b.grid.shape[:2]
            i, j = np.meshgrid(np.arange(a - 1), np.arange(w - 1), indexing="ij")
            q = (i * w + j).ravel() + c
            t += [np.stack([q, q + 1, q + w + 1], 1), np.stack([q, q + w + 1, q + w], 1)]
            v.append(b.grid.reshape(-1, 3)); n.append(b.normals.reshape(-1, 3)); c += a * w
        self.v, self.t, self.n = np.concatenate(v), np.concatenate(t), np.concatenate(n)
        self.tree = BVHTree.FromPolygons(self.v.tolist(), self.t.tolist(), all_triangles=True)

    def hit(self, start, way):
        """(point, normal) where a straight line first meets the surface, or None."""
        h = self.tree.ray_cast(tuple(map(float, start)), tuple(map(float, unit(way))))
        return None if h[0] is None else (np.array(h[0]), unit(self.n[self.t[h[2]]].mean(0)))

    def around(self, f, angle_deg, centre=(0, 0), far=900.0):
        """Seen from outside, straight at the ship's middle line. 0 degrees is up, 90 starboard, 180 down."""
        a = np.radians(angle_deg)
        d = np.array([np.sin(a), np.cos(a), 0])
        return self.hit(np.array([centre[0], centre[1], f]) + d * far, -d)
