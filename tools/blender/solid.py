"""The solid shape of a ship: closed convex bodies, cut along the borders of its zones.

Shots, collisions and the component view all use these same bodies, so what you see, hit and bump into cannot drift apart.
How well they fit the visible model is measured on every build and written into shape.json.
"""
import json, os
import bmesh
import numpy as np
from mathutils.bvhtree import BVHTree


def convex(points):
    """The convex body round a set of points: (points, triangles), or None if it is flat."""
    points = np.unique(np.round(np.asarray(points, float), 4), axis=0)
    if len(points) < 4: return None
    size = np.ptp(points, axis=0)
    if size.min() < 1e-4 * size.max() + 1e-4: return None
    b = bmesh.new()
    for q in points: b.verts.new(q)
    try:
        r = bmesh.ops.convex_hull(b, input=list(b.verts))
        bmesh.ops.delete(b, geom=[v for v in set(r["geom_interior"] + r["geom_unused"]) if isinstance(v, bmesh.types.BMVert)], context="VERTS")
        b.verts.index_update()
        v = np.array([q.co[:] for q in b.verts])
        t = np.array([[q.index for q in f.verts] for f in b.faces if len(f.verts) == 3])
    finally:
        b.free()
    if len(v) < 4 or len(t) < 4: return None
    middle = v.mean(0)
    a, c, d = v[t[:, 0]], v[t[:, 1]], v[t[:, 2]]
    out = np.sum(np.cross(c - a, d - a) * (a - middle), 1) < 0
    t[out] = t[out][:, ::-1]
    return v, t


def volume(body):
    v, t = body
    return abs(np.sum(np.cross(v[t[:, 0]], v[t[:, 1]]) * v[t[:, 2]])) / 6


def cut(body, axis, at):
    """Both halves of a body."""
    v, t = body
    d = v[:, axis] - at
    e = np.unique(np.sort(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), axis=1), axis=0)
    e = e[d[e[:, 0]] * d[e[:, 1]] < 0]
    s = (d[e[:, 0]] / (d[e[:, 0]] - d[e[:, 1]]))[:, None]
    m = v[e[:, 0]] + (v[e[:, 1]] - v[e[:, 0]]) * s
    m[:, axis] = at
    return convex(np.concatenate([v[d <= 0], m])), convex(np.concatenate([v[d >= 0], m]))


def zones_of(layout):
    """The zone boxes with their mirror images, named as the game names them. Rows: right, up, fwd."""
    out = []
    for z in layout["zones"]:
        low, high = (np.array([z[k][i] for k in ("right_m", "up_m", "fwd_m")], float) for i in (0, 1))
        m = z.get("mirror", [])
        for x in ((1, -1) if "right" in m else (1,)):
            for y in ((1, -1) if "up" in m else (1,)):
                f = np.array([x, y, 1])
                a, b = np.minimum(low * f, high * f), np.maximum(low * f, high * f)
                c = (low + high) / 2 * f
                out.append((z["id"] + ("" if "right" not in m else "_s" if c[0] >= 0 else "_p") + ("" if "up" not in m else "_d" if c[1] >= 0 else "_v"), z["id"], a, b))
    return out


def carve(body, boxes, slack):
    """Cuts a body along the faces of the zone boxes it reaches into. Returns [(zone, body)]."""
    todo, done = [body], []
    while todo:
        b = todo.pop()
        low, high = b[0].min(0), b[0].max(0)
        best = None
        for name, _, a, c in boxes:
            if np.any(np.minimum(high, c) - np.maximum(low, a) < slack): continue
            for axis in range(3):
                for at in (a[axis], c[axis]):
                    room = min(at - low[axis], high[axis] - at)
                    if room > slack and (best is None or room > best[0]): best = (room, axis, at)
        if best:
            halves = [h for h in cut(b, best[1], best[2]) if h is not None]
            if len(halves) == 2: todo += halves; continue
        c = b[0].mean(0)
        far = [np.linalg.norm(np.maximum(0, np.maximum(a - c, c - e))) for _, _, a, e in boxes]
        done.append((boxes[int(np.argmin(far))][0], b))
    return done


class Skin:
    """Collects the solid bodies while a model is built."""
    def __init__(self): self.bodies = []

    def add(self, points, zones=None):
        b = convex(points)
        if b is not None: self.bodies.append((b, zones))

    def hull(self, rings, zones=None):
        """Joins rings of points into a row of convex bodies. zones: names it may belong to."""
        for a, b in zip(rings, rings[1:]): self.add(np.concatenate([np.asarray(a, float), np.asarray(b, float)]), zones)

    def pieces(self, layout):
        doors = {d["zone"] for d in layout.get("doors", [])}  # their bodies are their own, see write()
        boxes = [z for z in zones_of(layout) if z[0] not in doors]
        slack = layout["dimensions"]["length_m"] * .004
        out = []
        for b, only in self.bodies:
            some = [z for z in boxes if not only or z[1] in only]
            if not some: raise ValueError(f"no zone is called {only}")
            out += carve(b, some, slack)
        order = {z[0]: i for i, z in enumerate(zones_of(layout))}
        return sorted(out, key=lambda q: order[q[0]])


def automatic(v, t, layout, most=900):
    """Solid bodies for a model that came without any: cells that are split where the model is hollow or bent inwards."""
    tree = BVHTree.FromPolygons(v.tolist(), t.tolist(), all_triangles=True)
    size = np.linalg.norm(np.ptp(v, axis=0))
    i = np.arange(18) + .5
    way = np.stack([np.sqrt(1 - (1 - 2 * i / 18) ** 2) * np.cos(i * 2.39996), np.sqrt(1 - (1 - 2 * i / 18) ** 2) * np.sin(i * 2.39996), 1 - 2 * i / 18], 1).tolist()
    known = {}

    def inside(q):  # closed in: hardly any way out
        k = tuple(np.round(q / size * 4000).astype(int))
        if k not in known: known[k] = sum(tree.ray_cast(q.tolist(), w, size)[0] is None for w in way) <= 1
        return known[k]
    # Points all over the surface, close enough together for the smallest cells.
    a, b, c = v[t[:, 0]], v[t[:, 1]], v[t[:, 2]]
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1) / 2
    r = np.random.default_rng(3)
    pick = r.choice(len(t), 400000, p=area / area.sum())
    u, w = r.random((2, len(pick), 1))
    flip = u + w > 1
    u, w = np.where(flip, 1 - u, u), np.where(flip, 1 - w, w)
    points = np.concatenate([v, a[pick] + (b[pick] - a[pick]) * u + (c[pick] - a[pick]) * w])
    low, high = v.min(0) - size * 1e-4, v.max(0) + size * 1e-4
    grain = np.linspace(0.02, .98, 4)
    loose = r.random((160, 3))
    smallest = size / 90

    def look(lo, hi, mine):
        near = mine[np.all((points[mine] >= lo - size * .0015) & (points[mine] <= hi + size * .0015), 1)]
        grid = np.stack(np.meshgrid(*(l + (h - l) * grain for l, h in zip(lo, hi)), indexing="ij"), -1).reshape(-1, 3)
        full = np.array([inside(q) for q in grid])
        have = np.concatenate([points[near], grid[full]])
        body = convex(have) if len(have) > 3 else None
        waste = 0.0
        if body is not None:
            vb, tb = body
            n = np.cross(vb[tb[:, 1]] - vb[tb[:, 0]], vb[tb[:, 2]] - vb[tb[:, 0]])
            n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
            d = np.einsum("ij,ij->i", n, vb[tb[:, 0]])
            more = lo + (hi - lo) * loose                      # a grid alone can miss a thin ring and its hole
            more = more[np.all(more @ n.T - d < -size * .002, axis=1)]
            waste = sum(not inside(q) for q in more) / len(loose) * np.prod(hi - lo)
        return near, body, waste
    cells = [(low, high, *look(low, high, np.arange(len(points))))]
    while len(cells) < most:
        k = max(range(len(cells)), key=lambda i: cells[i][4] if max(cells[i][1] - cells[i][0]) > smallest else -1)
        lo, hi, near, body, waste = cells[k]
        if waste <= 1e-7 * size ** 3 or max(hi - lo) <= smallest: break
        axis = int(np.argmax(hi - lo))
        middle = (lo[axis] + hi[axis]) / 2
        a, b = hi.copy(), lo.copy()
        a[axis] = b[axis] = middle
        cells[k:k + 1] = [(lo, a, *look(lo, a, near)), (b, hi, *look(b, hi, near))]
    s = Skin()
    grid = size / 700  # a few corners per body are enough, and the physics takes no more than 256
    s.bodies = [(convex(np.round(c[3][0] / grid) * grid) or c[3], None) for c in cells if c[3] is not None]
    return s


def complete(v, t, skin, slack, cell):
    """Adds bodies for whatever of the model still sticks out by more than `slack`: masts, spires, fins and other small gear."""
    solid = tree_of([("", b) for b, _ in skin.bodies])
    r = np.random.default_rng(5)
    a, b, c = v[t[:, 0]], v[t[:, 1]], v[t[:, 2]]
    size = np.linalg.norm(np.cross(b - a, c - a), axis=1)
    pick = np.concatenate([r.choice(len(t), 60000, p=size / size.sum()), r.integers(0, len(t), 60000)])
    u, w = r.random((2, len(pick), 1))
    flip = u + w > 1
    u, w = np.where(flip, 1 - u, u), np.where(flip, 1 - w, w)
    points = a[pick] + (b[pick] - a[pick]) * u + (c[pick] - a[pick]) * w
    out = []
    for q in points:
        near = solid.find_nearest(q.tolist())
        if near[3] > slack and sum(solid.ray_cast(q.tolist(), way)[0] is None for way in ((0, 1, 0), (0, -1, 0), (1, 0, 0), (-1, 0, 0), (0, 0, 1), (0, 0, -1))) > 0: out.append(q)
    if not out: return 0
    out = np.array(out)
    key = np.floor(out / cell).astype(int)
    # Whole corners of the triangles in a cell make the body reach as far as the model does.
    order = {}
    for k, q in zip(map(tuple, key), out): order.setdefault(k, []).append(q)
    added = 0
    for k, q in order.items():
        if len(q) < 3: continue
        low = np.array(k) * cell
        q = np.array(q)
        lo, hi = np.maximum(q.min(0) - slack * .5, low - slack * .2), np.minimum(q.max(0) + slack * .5, low + cell * 1.02)
        more = v[np.all((v >= lo) & (v <= hi), 1)]
        q = np.concatenate([q, more]) if len(more) else q
        q = np.round(q / (slack * .6)) * slack * .6  # a coarse outline is enough for small gear
        body = convex(q)
        if body is None or volume(body) < slack ** 3 * .1: body = convex(np.concatenate([q + d for d in np.vstack([np.eye(3), -np.eye(3)]) * slack * .3]))
        if body is not None: skin.bodies.append((body, None)); added += 1
    return added


def zone_of(v, pieces, layout):
    """For every point the number of the zone it belongs to: that of the body it lies in, or lies closest to."""
    order = {z[0]: i for i, z in enumerate(zones_of(layout))}
    best, zone = np.full(len(v), np.inf), np.zeros(len(v), int)
    reach = layout["dimensions"]["length_m"] * .012
    v32 = v.astype("f4"); along = np.argsort(v[:, 2], kind="stable"); sorted_f = v[along, 2]    # only the points beside a body are looked at
    for name, (p, t) in pieces:
        n = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        d = np.einsum("ij,ij->i", n, p[t[:, 0]]).astype("f4"); n = n.astype("f4")
        near = along[slice(*np.searchsorted(sorted_f, (p[:, 2].min() - reach, p[:, 2].max() + reach)))]
        near = np.sort(near[np.all((v[near, :2] > p[:, :2].min(0) - reach) & (v[near, :2] < p[:, :2].max(0) + reach), axis=1)])
        if not len(near): continue
        far = np.concatenate([(v32[q] @ n.T - d).max(1) for q in np.array_split(near, len(near) // 100000 + 1)])
        closer = far < best[near]
        best[near[closer]], zone[near[closer]] = far[closer], order[name]
    left = np.flatnonzero(np.isinf(best))
    if len(left):
        doors = {d["zone"] for d in layout.get("doors", [])}
        boxes = [z for z in zones_of(layout) if z[0] not in doors]
        a, b = (np.array([z[i] for z in boxes]) for i in (2, 3))
        zone[left] = np.array([order[z[0]] for z in boxes])[np.argmin(np.linalg.norm(np.maximum(0, np.maximum(a - v[left, None], v[left, None] - b)), axis=2), 1)]
    return zone


def tree_of(pieces):
    v, t, n = [], [], 0
    for _, (a, b) in pieces: v.append(a); t.append(b + n); n += len(a)
    v, t = np.concatenate(v), np.concatenate(t)
    return BVHTree.FromPolygons(v.tolist(), t.tolist(), all_triangles=True)


def fit(v, t, pieces, rays=4000):
    """Looks at the model from everywhere. How far the solid shape lies from what is seen, and the other way round, in metres."""
    seen, solid = BVHTree.FromPolygons(v.tolist(), t.tolist(), all_triangles=True), tree_of(pieces)
    r = np.random.default_rng(1)
    size, middle = np.linalg.norm(np.ptp(v, axis=0)), (v.min(0) + v.max(0)) / 2
    way = r.normal(size=(rays, 3)); way /= np.linalg.norm(way, axis=1, keepdims=True)
    to = v[t[r.integers(0, len(t), rays)]].mean(1)
    gap = {"model": [], "shape": []}
    for w, q in zip(way, to):
        start = (q + w * size * 1.5).tolist()
        for name, a, b in (("model", seen, solid), ("shape", solid, seen)):
            hit = a.ray_cast(start, (-w).tolist())
            if hit[0] is not None: gap[name].append(b.find_nearest(hit[0])[3])
    out = {}
    for name, g in gap.items():
        g = np.sort(g)
        out[name] = {"median_m": round(float(g[len(g) // 2]), 3), "p95_m": round(float(g[int(len(g) * .95)]), 3), "worst_m": round(float(g[-1]), 3)}
    return out


def numbers(a, digits=3):
    return json.dumps(np.round(np.asarray(a, float), digits).tolist(), separators=(",", ":"))


def write(path, made_by, pieces, guns, turrets, free, fitted, doors={}):
    """All in the game's own axes: right, up, back. free: from arcs.py, one row per turret."""
    flip = np.array([1, 1, -1.0])

    def body(v, t): return f'"points":{numbers(v * flip)},"faces":{json.dumps(t[:, ::-1].tolist(), separators=(",", ":"))}'
    bodies = lambda skin: ",".join("{" + body(*b) + "}" for b, _ in skin.bodies)
    row = lambda a: json.dumps([int(q) for q in a], separators=(",", ":"))
    lines = ["{", f'  "made_by": "{made_by}",', f'  "fit": {json.dumps(fitted)},', '  "pieces": [',
             ",\n".join(f'    {{"zone":"{z}",{body(*b)}}}' for z, b in pieces), "  ],", '  "turret_shapes": {',
             ",\n".join(f'    "{k}": [{bodies(g.house.skin)}]' for k, g in guns.items()), "  },", '  "turret_guns": {',
             ",\n".join(f'    "{k}": {{"pivot":{numbers(g.pivot * flip)},"muzzles":{numbers(np.array(g.muzzles) * flip)},"bodies":[{bodies(g.guns.skin)}]}}' for k, g in guns.items()), "  },", *(['  "doors": {', ",\n".join(f'    "{k}": [{bodies(d.skin)}]' for k, d in doors.items()), "  },"] if doors else []), '  "turrets": [']
    count, rows = {}, []
    for (kind, at, up, heading), (shot, barrel) in zip(turrets, free):
        count[kind] = count.get(kind, 0) + 1
        rows.append(f'    {{"id":"{kind}_{count[kind]:02d}","kind":"{kind}","at":{numbers(np.array(at) * flip)},"up":{numbers(np.array(up) * flip, 4)},"heading_deg":{heading:g},"shot_free":{row(shot)},"barrel_free":{row(barrel)}}}')
    lines += [",\n".join(rows), "  ]", "}", ""]
    with open(path + ".new", "w", encoding="utf-8", newline="\n") as f: f.write("\n".join(lines))
    os.replace(path + ".new", path)
