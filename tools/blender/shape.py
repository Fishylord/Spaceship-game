"""Building blocks for ship models. Positions are (right, up, fwd) in metres; the file is written in engine axes.

A model is a set of named parts. Every vertex carries colour, openness (how much sky it sees), roughness, metalness,
glow and the size of the fine panel pattern the shader adds up close.
"""
import json, os, struct
import numpy as np
import arcs, solid
from solid import Skin

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SHIPS = os.path.join(ROOT, "data", "ships")


def rgb(text):
    return np.array([int(text[i:i + 2], 16) / 255 for i in (1, 3, 5)])


class Part:
    def __init__(self):
        self.v, self.n, self.c, self.m, self.t, self.count = [], [], [], [], [], 0

    def add(self, v, n, t, colour, open_=1.0, rough=0.6, metal=0.0, glow=0.0, fine=0.0):
        v = np.asarray(v, float).reshape(-1, 3)
        k = len(v)
        full = lambda x, w: np.broadcast_to(np.asarray(x, float).reshape((-1, w) if np.ndim(x) else (1, 1)), (k, w))
        self.v.append(v)
        self.n.append(np.broadcast_to(np.asarray(n, float).reshape(-1, 3), (k, 3)))
        self.c.append(np.hstack([full(colour, 3), full(open_, 1)]))
        self.m.append(np.hstack([full(rough, 1), full(metal, 1), full(glow, 1), full(fine, 1)]))
        self.t.append(np.asarray(t, np.int64).reshape(-1, 3) + self.count)
        self.count += k

    def quads(self, q, colour, open_=1.0, outward=None, **k):
        """q: (n, 4, 3) corners in order round each face. Flat shaded. colour: one, or one per face."""
        q = np.asarray(q, float).reshape(-1, 4, 3)
        n = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
        size = np.linalg.norm(n, axis=1, keepdims=True)
        keep = size[:, 0] > 1e-12
        n = n / np.maximum(size, 1e-12)
        if outward is not None:
            n = np.where(np.sum(n * outward, axis=1, keepdims=True) < 0, -n, n)
        rep = lambda x, w: np.repeat(np.broadcast_to(np.asarray(x, float).reshape(-1, w), (len(q), w)), 4, axis=0)
        t = (np.arange(len(q))[:, None] * 4 + np.array([0, 1, 2, 0, 2, 3])).reshape(-1, 6)[keep]
        o = np.asarray(open_, float)
        o = o.reshape(-1, 1) if o.size == len(q) * 4 and o.size > 1 else rep(o, 1)
        k = {a: rep(b, 1) if np.size(b) > 1 else b for a, b in k.items()}
        self.add(q.reshape(-1, 3), np.repeat(n, 4, axis=0), t, rep(colour, 3), o, **k)

    def boxes(self, centre, half, x, y, z, colour, base_open=0.45, **k):
        """Many boxes standing on their -y side, which is left out. x, y, z: unit axes, one or one per box."""
        centre = np.asarray(centre, float).reshape(-1, 3)
        k_ = len(centre)
        if k_ == 0:
            return
        half = np.broadcast_to(np.asarray(half, float).reshape(-1, 3), (k_, 3))
        x, y, z = (np.broadcast_to(np.asarray(a, float).reshape(-1, 3), (k_, 3)) for a in (x, y, z))
        X, Y, Z = x * half[:, :1], y * half[:, 1:2], z * half[:, 2:]
        corner = lambda a, b, c: centre + a * X + b * Y + c * Z
        faces = [(corner(-1, 1, -1), corner(1, 1, -1), corner(1, 1, 1), corner(-1, 1, 1), y, (1, 1, 1, 1))]
        low = (base_open, base_open, 0.95, 0.95)
        for s in (-1, 1):
            faces.append((corner(s, -1, -1), corner(s, -1, 1), corner(s, 1, 1), corner(s, 1, -1), x * s, low))
            faces.append((corner(-1, -1, s), corner(1, -1, s), corner(1, 1, s), corner(-1, 1, s), z * s, low))
        q = np.concatenate([np.stack(f[:4], axis=1) for f in faces])
        out = np.concatenate([f[4] for f in faces])
        o = np.concatenate([np.tile(f[5], k_) for f in faces])
        each = lambda a: np.tile(a, 5) if np.size(a) > 1 else a
        colour = np.broadcast_to(np.asarray(colour, float).reshape(-1, 3), (k_, 3))
        self.quads(q, np.tile(colour, (5, 1)), o, outward=out, **{a: each(b) for a, b in k.items()})

    def box(self, centre, size, colour, bevel=0.0, **k):
        """One whole box with bevelled edges, along the axes."""
        h = np.asarray(size, float) / 2
        b = min(bevel, h.min() * 0.9)
        c = np.asarray(centre, float)
        for axis in range(3):
            u, w = (axis + 1) % 3, (axis + 2) % 3
            for s in (-1, 1):
                f = np.zeros((4, 3))
                f[:, axis] = s * h[axis]
                f[:, u] = np.array([-1, 1, 1, -1]) * (h[u] - b)
                f[:, w] = np.array([-1, -1, 1, 1]) * (h[w] - b)
                n = np.zeros(3); n[axis] = s
                self.quads(f[None] + c, colour, outward=n[None], **k)
                if b > 0:
                    for r in (-1, 1):  # the edge between this face and the next axis' face
                        e = np.zeros((4, 3))
                        e[:, axis] = s * np.array([h[axis], h[axis], h[axis] - b, h[axis] - b])
                        e[:, u] = r * np.array([h[u] - b, h[u] - b, h[u], h[u]])
                        e[:, w] = np.array([-1, 1, 1, -1]) * (h[w] - b)
                        n = np.zeros(3); n[axis], n[u] = s, r
                        self.quads(e[None] + c, colour, outward=n[None], **k)

    def rods(self, a, b, r, colour, segments=8, **k):
        """Many round bars from a to b, closed at both ends."""
        a, b = (np.asarray(x, float).reshape(-1, 3) for x in (a, b))
        n = len(a)
        if n == 0: return
        r = np.broadcast_to(np.asarray(r, float).reshape(-1), n)[:, None, None]
        axis = b - a
        axis = axis / np.maximum(np.linalg.norm(axis, axis=1, keepdims=True), 1e-9)
        side = np.cross(axis, np.where(np.abs(axis[:, 1:2]) < .9, [[0, 1.0, 0]], [[1.0, 0, 0]]))
        side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
        up = np.cross(axis, side)
        q = np.arange(segments) * 2 * np.pi / segments
        d = np.cos(q)[None, :, None] * side[:, None] + np.sin(q)[None, :, None] * up[:, None]
        start, end = a[:, None] + d * r, b[:, None] + d * r
        colour = np.broadcast_to(np.asarray(colour, float).reshape(-1, 3), (n, 3))
        full = np.repeat(colour, segments * 2, axis=0)
        j = np.arange(segments); i = (j + 1) % segments
        one = np.concatenate([np.stack([j, i, i + segments], 1), np.stack([j, i + segments, j + segments], 1)])
        self.add(np.concatenate([start, end], 1), np.concatenate([d, d], 1), one[None] + np.arange(n)[:, None, None] * segments * 2, full, .75, **k)
        cap = np.stack([np.zeros(segments - 2, int), np.arange(1, segments - 1), np.arange(2, segments)], 1)
        for ring, way in ((start, -axis), (end, axis)):
            self.add(ring, np.repeat(way, segments, axis=0), cap[None] + np.arange(n)[:, None, None] * segments, np.repeat(colour, segments, axis=0), .8, **k)

    def wedges(self, centre, half, x, y, z, colour, lean=.5, **k):
        """Boxes on their -y side whose top is shorter towards +z, like a sloping cover."""
        centre = np.asarray(centre, float).reshape(-1, 3)
        n = len(centre)
        if n == 0: return
        half = np.broadcast_to(np.asarray(half, float).reshape(-1, 3), (n, 3))
        x, y, z = (np.broadcast_to(np.asarray(a, float).reshape(-1, 3), (n, 3)) for a in (x, y, z))
        X, Y, Z = x * half[:, :1], y * half[:, 1:2], z * half[:, 2:]
        lean = np.broadcast_to(np.asarray(lean, float).reshape(-1), n)[:, None]
        low = [centre - Y + a * X + b * Z for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        top = [centre + Y - X * .92 - Z, centre + Y + X * .92 - Z, centre + Y + X * .92 + Z * (1 - 2 * lean), centre + Y - X * .92 + Z * (1 - 2 * lean)]
        f = [(top[0], top[1], top[2], top[3], y), (low[0], low[1], top[1], top[0], -z), (low[3], low[2], top[2], top[3], z + y * .2), (low[1], low[2], top[2], top[1], x), (low[0], low[3], top[3], top[0], -x)]
        colour = np.broadcast_to(np.asarray(colour, float).reshape(-1, 3), (n, 3))
        self.quads(np.concatenate([np.stack(q[:4], 1) for q in f]), np.tile(colour, (5, 1)), .8, outward=np.concatenate([q[4] for q in f]), **k)

    def plates(self, polygons, normal, lift, colour, **k):
        """Raised plates of any convex outline, each a (corners, 3) array."""
        n = np.asarray(normal, float)
        lift, colour = np.broadcast_to(lift, len(polygons)), np.broadcast_to(np.asarray(colour, float).reshape(-1, 3), (len(polygons), 3))
        tops, sides, out, tone, rim = [], [], [], [], []
        for q, h, c in zip(polygons, lift, colour):
            t = q + n * h
            for i in range(1, len(q) - 1, 2): tops.append([t[0], t[i], t[i + 1], t[min(i + 2, len(q) - 1)]]); tone.append(c)
            m, r = q.mean(0), np.roll(t, -1, 0)
            sides.append(np.stack([t, r, np.roll(q, -1, 0), q], 1)); out.append((q + np.roll(q, -1, 0)) / 2 - m); rim.append(np.repeat(c[None] * .9, len(q), 0))
        if not tops: return
        self.quads(tops, np.array(tone), 1, outward=n[None], **k)
        self.quads(np.concatenate(sides), np.concatenate(rim), .7, outward=np.concatenate(out), **k)

    def turned(self, start, axis, profile, colour, segments=32, flat=False, **k):
        """Turns a profile of (along, radius) round an axis. colour: one, or one per ring gap."""
        axis = np.asarray(axis, float) / np.linalg.norm(axis)
        side = np.cross(axis, [0, 1, 0] if abs(axis[1]) < 0.9 else [1, 0, 0]); side /= np.linalg.norm(side)
        up = np.cross(axis, side)
        a = np.arange(segments + 1) * 2 * np.pi / segments
        round_ = np.cos(a)[:, None] * side + np.sin(a)[:, None] * up
        p = np.asarray(profile, float)
        colours = np.broadcast_to(np.asarray(colour, float).reshape(-1, 3), (len(p) - 1, 3)) if np.size(colour) in (3, 3 * (len(p) - 1)) else colour
        for i in range(len(p) - 1):  # each step has its own normals, so that edges stay sharp
            (x0, r0), (x1, r1) = p[i], p[i + 1]
            slope = np.array([r0 - r1, x1 - x0]); slope = slope / max(1e-9, np.linalg.norm(slope))
            v = np.concatenate([start + axis * x0 + round_ * r0, start + axis * x1 + round_ * r1])
            n = round_ * slope[1] + axis * slope[0]
            j = np.arange(segments)
            t = np.stack([j, j + 1, j + segments + 2, j, j + segments + 2, j + segments + 1], 1)
            extra = {q: (w[i] if np.ndim(w) else w) for q, w in k.items()}
            self.add(v, np.concatenate([n, n]), t, colours[i], **extra)

    def sheet(self, at, nu, nv, u, v, colour, lift=0.0, edge=0.0, **k):
        """A smooth patch of a surface at(u, v) -> points, with its rim turned down by `edge` metres."""
        U, V = np.meshgrid(np.linspace(*u, nu + 1), np.linspace(*v, nv + 1), indexing="ij")
        p = at(U.ravel(), V.ravel())
        e = 1e-4
        du = at(U.ravel() + e, V.ravel()) - at(U.ravel() - e, V.ravel())
        dv = at(U.ravel(), V.ravel() + e) - at(U.ravel(), V.ravel() - e)
        n = np.cross(du, dv)
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        i, j = np.meshgrid(np.arange(nu), np.arange(nv), indexing="ij")
        a = (i * (nv + 1) + j).ravel()
        t = np.stack([a, a + nv + 1, a + nv + 2, a, a + nv + 2, a + 1], 1)
        self.add(p + n * lift, n, t, colour, **k)
        if edge > 0:
            g = np.arange((nu + 1) * (nv + 1)).reshape(nu + 1, nv + 1)
            rim = np.concatenate([g[:, 0], g[-1, 1:], g[-2::-1, -1], g[0, -2:0:-1]])
            r2 = np.roll(rim, -1)
            top, low = p + n * lift, p + n * (lift - edge)
            self.quads(np.stack([top[rim], top[r2], low[r2], low[rim]], 1), np.asarray(colour) * 0.8, 0.6, **k)
        return n

    def merge(self, other, move=(0, 0, 0), flip=(1, 1, 1)):
        for v, n, c, m, t in zip(other.v, other.n, other.c, other.m, other.t):
            self.v.append(v * flip + move); self.n.append(n * flip); self.c.append(c); self.m.append(m)
            self.t.append(t - 0 + self.count)
        self.count += other.count

    def arrays(self):
        return (np.concatenate(self.v), np.concatenate(self.n), np.concatenate(self.c), np.concatenate(self.m), np.concatenate(self.t))


def rects(rng, u0, u1, v0, v1, big, small, stop=0.25):
    """Cuts a rectangle into plates by splitting it again and again. Returns (u0, u1, v0, v1) rows."""
    todo, done = [(u0, u1, v0, v1)], []
    while todo:
        a, b, c, d = todo.pop()
        w, h = b - a, d - c
        if max(w, h) <= big and (max(w, h) <= small * 2 or rng.random() < stop):
            done.append((a, b, c, d))
            continue
        s = rng.uniform(0.35, 0.65)
        if w > h * rng.uniform(0.7, 1.4):
            todo += [(a, a + w * s, c, d), (a + w * s, b, c, d)]
        else:
            todo += [(a, b, c, c + h * s), (a, b, c + h * s, d)]
    return np.array(done)


def clip(poly, border):
    """The part of a convex polygon inside another one, both (n, 2) and counter-clockwise."""
    out = [np.asarray(q, float) for q in poly]
    border = np.asarray(border, float)
    for a, b in zip(border, np.roll(border, -1, 0)):
        if not out: break
        e = b - a
        d = [e[0] * (q[1] - a[1]) - e[1] * (q[0] - a[0]) for q in out]
        new = []
        for i in range(len(out)):
            j = (i + 1) % len(out)
            if d[i] >= 0: new.append(out[i])
            if d[i] * d[j] < 0: new.append(out[i] + (out[j] - out[i]) * d[i] / (d[i] - d[j]))
        out = new
    return np.array(out)


def turn_left(poly):
    p = np.asarray(poly, float)
    q = np.roll(p, -1, 0)
    return p if np.sum(p[:, 0] * q[:, 1] - q[:, 0] * p[:, 1]) > 0 else p[::-1]


def area(poly):
    if len(poly) < 3: return 0.0
    q = np.roll(poly, -1, 0)
    return abs(np.sum(poly[:, 0] * q[:, 1] - q[:, 0] * poly[:, 1])) / 2


def shrink(poly, by):
    """Moves every edge of a convex polygon inwards."""
    poly = turn_left(poly)
    out = poly
    for a, b in zip(poly, np.roll(poly, -1, 0)):
        e = b - a
        l = np.linalg.norm(e)
        if l < 1e-9: continue
        n = np.array([-e[1], e[0]]) / l * by
        far = e / l * 1e5
        if len(out) < 3: return out
        out = clip(out, np.array([a + n - far, a + n + far, a + n + far + n / abs(by) * 1e5, a + n - far + n / abs(by) * 1e5]))
    return out


def openness(part, rays=20, reach=None, rng=None, grain=.002):
    """How much of the sky each vertex sees, by rays through Blender's own search tree. Corners within `grain` metres that face the same way share an answer."""
    from mathutils.bvhtree import BVHTree
    v, n, c, m, t = part.arrays()
    reach = reach or np.linalg.norm(v.max(0) - v.min(0)) * 0.12
    tree = BVHTree.FromPolygons(v.tolist(), t.tolist(), all_triangles=True)
    i = np.arange(rays)
    up = np.sqrt(1 - (i + 0.5) / rays); r = np.sqrt((i + 0.5) / rays); a = i * 2.399963
    ways = np.stack([r * np.cos(a), r * np.sin(a), up], 1)
    seen = {}
    key = np.round(np.hstack([v / grain, n * (8 if grain < .01 else 3)])).astype(np.int64)
    out = np.ones(len(v))
    for q in range(len(v)):
        k = key[q].tobytes()
        if k not in seen:
            z = n[q]; x = np.cross(z, [0.31, 0.95, 0.07]); x /= max(1e-9, np.linalg.norm(x)); y = np.cross(z, x)
            start = v[q] + z * max(reach * 0.004, grain * .4)      # a shared answer is taken from above the plates, not from between them
            d = ways @ np.stack([x, y, z])
            blocked = 0.0
            for w in d:
                hit = tree.ray_cast(start.tolist(), w.tolist(), reach)
                if hit[0] is not None:
                    blocked += 1 - hit[3] / reach
            seen[k] = 1 - blocked / rays
        out[q] = seen[k]
    c[:, 3] *= np.clip(out, 0, 1) ** 1.3
    part.v, part.n, part.c, part.m, part.t = [v], [n], [c], [m], [t]


def finish(ship, parts, skin, turrets=(), made_by=None):
    """Writes both files of a ship: model.mesh to look at, and shape.json to hit. parts: {name: Part}; the first is the ship itself,
    the others are turrets.Gun, or "door_" + id: a Part with a Skin as .skin, for a door of the layout when it is shut. turrets: (part, place, normal, heading_deg), where they stand."""
    guns = {k: g for k, g in parts.items() if hasattr(g, "muzzles")}
    parts = {n: q for k, g in parts.items() for n, q in (((k, g.house), (k + "_guns", g.guns)) if k in guns else ((k, g),))}
    doors = {k[5:]: g for k, g in parts.items() if k.startswith("door_")}
    names, head, blobs, first_v, first_t = list(parts), [], [], 0, 0
    folder = os.path.join(SHIPS, ship)
    with open(os.path.join(folder, "layout.json"), encoding="utf-8") as f: layout = json.load(f)
    v, _, _, _, t = parts[names[0]].arrays()
    long = layout["dimensions"]["length_m"]
    if skin is None: skin = solid.automatic(v, t, layout)
    added = solid.complete(v, t, skin, max(.13, long * .005), max(1.0, long * .03))
    pieces = skin.pieces(layout)
    zone = solid.zone_of(v, pieces, layout)
    fitted = solid.fit(v, t, pieces)
    for name in names:
        v, n, c, m, t = parts[name].arrays()
        t = t[np.linalg.norm(np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]), axis=1) > 1e-9]
        flip = np.array([1, 1, -1.0])
        row = np.zeros(len(v), dtype=[("p", "<f4", 3), ("n", "i1", 4), ("c", "u1", 4), ("m", "u1", 4)])
        row["p"] = v * flip
        row["n"][:, :3] = np.round(np.clip(n * flip, -1, 1) * 127)
        if name == names[0]: row["n"][:, 3] = np.minimum(zone, 127)  # for the component view
        elif name[5:] in doors: row["n"][:, 3] = {z[0]: i for i, z in enumerate(solid.zones_of(layout))}[next(d["zone"] for d in layout["doors"] if d["id"] == name[5:])]
        row["c"] = np.round(np.clip(c, 0, 1) * 255)
        row["m"] = np.round(np.clip(m, 0, 1) * 255)
        t = t[:, ::-1].astype("<u4")  # turning one axis round turns triangles inside out
        low, high = row["p"].min(0), row["p"].max(0)
        head.append(struct.pack("<32s4I6f", name.encode()[:31], first_v, len(v), first_t * 3, len(t) * 3, *low, *high))
        blobs.append((row.tobytes(), t.tobytes()))
        first_v += len(v); first_t += len(t)
        print(f"  {name}: {len(t):,} triangles, {len(v):,} corners, size {np.round(high - low, 2).tolist()}")
    path = os.path.join(folder, "model.mesh")
    with open(path + ".new", "wb") as f:
        f.write(struct.pack("<4s4I", b"SSGM", 2, len(names), first_v, first_t * 3))
        f.write(b"".join(head) + b"".join(b[0] for b in blobs) + b"".join(b[1] for b in blobs))
    free = arcs.free(pieces + [("", b) for d in doors.values() for b, _ in d.skin.bodies], guns, turrets, layout, long)
    solid.write(os.path.join(folder, "shape.json"), made_by or f"data/ships/{ship}/model.py", pieces, guns, turrets, free, fitted, doors)
    os.replace(path + ".new", path)
    print(f"  {len(turrets)} turrets, {os.path.getsize(path) / 1e6:.1f} MB; solid shape: {len(pieces)} bodies ({added} added for small gear), {sum(len(b[1]) for _, b in pieces):,} triangles")
    print(f"  fit: model to shape {fitted['model']}, shape to model {fitted['shape']}")
