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
        p.boxes(at(u, v) + n * h[:, None], np.stack([np.minimum(size[:, 0], small * .6), h, np.minimum(size[:, 1], small * .6)], 1), x, n, z, tones(rng, len(u), tone * .85 if grit_tone is None else grit_tone, .12), .4, rough=.55, metal=.4, fine=fine * .6)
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
    p.boxes(np.stack([r.uniform(-.34, .34, k) * w, y1 + h[:, 1], r.uniform(-.34, .26, k) * w], 1), h, (1, 0, 0), (0, 1, 0), (0, 0, 1), r.uniform(.7, 1.1, (k, 1)) * steel, .5, rough=.5, metal=.4)
    for i in range(barrels):
        x = (i - (barrels - 1) / 2) * gap
        g = np.array([x, w * .34, w * .30])
        t = w * .055
        p.turned(g, (0, .05, 1), [(0, t * 2.2), (long * .10, t * 2.2), (long * .13, t * 1.5), (long * .45, t * 1.35), (long * .47, t), (long * .92, t * .8), (long * .93, t * 1.25), (long, t * 1.15), (long, t * .6), (long * .9, 0)], [grey, steel, grey, steel, steel, steel, dark, dark, dark], 20, rough=.4, metal=.6)
        if ion: p.turned(g + [0, long * .035, long * .62], (0, .05, 1), [(0, t), (t, t * 2.4), (t * 3, t * 2.4), (t * 4, t)], pale, 20, rough=.35, metal=.5)
    return p
