"""Mon Calamari star cruiser, 1,400 m. Built by tools/models.ps1. Its large forms are in form.py; here is what stands on them.
After the pictures named on its page, which were looked at and measured; nothing was copied out of another model."""
import os, sys, time
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from shape import *
from kit import clutter, unit
from smooth import Body, Ground, crease, eggs, facing, hidden, patches, under
import form, turrets
from solid import Skin

BLUE, PALE, WARM, STEEL, DARK = rgb("#5d6c79"), rgb("#7f8b95"), rgb("#73675b"), rgb("#565f67"), rgb("#1d2226")
WHITE, COLD, ICE = rgb("#eaf4ff"), rgb("#a9d4ff"), rgb("#7db6f2")
X, Y, Z = np.eye(3)
rng = np.random.default_rng(1400)
STERN = form.STERN
DRAFT = bool(os.environ.get("SSG_DRAFT"))                                   # leaves the slowest step out while the shape is being worked on


def waves(p, seed, size):
    """Slow, uneven shading by place, about -1 to 1."""
    r = np.random.default_rng(seed)
    out = 0
    for i in range(5):
        w = r.normal(size=3); w = w / np.linalg.norm(w) / size * r.uniform(.6, 1.9)
        out = out + np.sin(p @ w * 2 * np.pi + r.uniform(0, 6.3))
    return out / 3


def tones(p, spread=.035):
    """Every plate has a tone of its own: blue-grey, pale, and a warm brown in places."""
    a, b = np.clip(waves(p, 1, 230) * .5 + .45, 0, 1)[:, None], np.clip(waves(p, 2, 170) * .9 - .2, 0, 1)[:, None]
    c = BLUE * (1 - a) + PALE * a
    b = np.clip(b * .55 + (rng.random((len(p), 1)) < .05) * .4, 0, .8)
    c = c * (1 - b) + WARM * b
    k = 1 + rng.normal(0, spread, (len(p), 1))
    odd = rng.random(len(p)); k[odd < .06] *= .86; k[odd > .95] *= 1.07
    return np.clip(c * k, 0, 1)


def weather(p):
    """Streaks that run aft, and grime in patches."""
    s = np.sin(p[..., 0] * .31 + p[..., 1] * .23 + 2 * np.sin(p[..., 2] * .012)) * np.sin(p[..., 0] * .11 - p[..., 1] * .17 + p[..., 2] * .006 + 1)
    return 1 + .07 * s + .06 * waves(p, 7, 60) + .03 * waves(p, 8, 14)


def frame(at, n):
    z = unit(np.array([0, 0, 1.0]) - n * n[2])
    return np.cross(n, z), n, z


def ribbon(p, a, b, tone, out, **k):
    """Joins two lines of points. out: which way it faces, one for all or one per point."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    out = np.broadcast_to(np.asarray(out, float), a.shape)
    p.quads(np.stack([a[:-1], a[1:], b[1:], b[:-1]], 1), tone, .8, outward=(out[:-1] + out[1:]) / 2, **{**dict(rough=.58, metal=.3, fine=.8), **k})


# ---- Plating

def plating(p, body, others=(), belt=170.0, large=(110, 40), small=(38, 8), whole=.10, seam=.46, gap=.17, lifts=(.12, .17, .24, .42), slim=1.9, slack=1.0, end=0.0, holes=()):
    """Two orders of plates: large ones with wide, dark seams between them, each cut again into small ones with fine seams. The belts and plates follow the flow of the body."""
    u, out = 0.0, []
    while u < body.long - end - 1e-3:
        to = u + belt * rng.uniform(.7, 1.3)
        if to > body.long - end - belt * .45: to = body.long - end
        i, j = (int(q / body.long * (len(body.girth) - 1)) for q in (u, to))
        round_ = body.girth[i:j + 2].max()
        r = rects(rng, u, to, 0, round_ * slim, *large, .35) / [1, 1, slim, slim]
        turn = rng.random()
        for a, b, c, d in r:
            a, b, c, d = a + seam / 2, b - seam / 2, c + seam / 2, d - seam / 2
            if min(b - a, d - c) < gap * 3: continue
            q = np.array([[a, b, c, d]]) if rng.random() < whole else rects(rng, a, b, c, d, *(np.array(small) * rng.choice([.6, 1, 1.5])), .45)
            q = q + np.array([gap, -gap, gap, -gap]) / 2 * (len(q) > 1)
            q = q[(q[:, 1] - q[:, 0] > gap) & (q[:, 3] - q[:, 2] > gap)]
            q[:, 2:] = q[:, 2:] / round_ + turn
            out.append(q)
        u = to
    r = np.concatenate(out)
    x, y = np.meshgrid([0, .5, 1], [0, .5, 1])
    at, _ = body.at(r[:, 0:1] + (r[:, 1:2] - r[:, 0:1]) * x.ravel(), r[:, 2:3] + (r[:, 3:4] - r[:, 2:3]) * y.ravel())
    keep = ~hidden(others, at, slack).all(1)
    if len(holes): keep &= ~hidden(holes, at, 0).any(1)                      # not even a corner may stand in these
    r, at = r[keep], at[keep]
    look = dict(rough=.56, metal=.24, fine=1.0)
    patches(p, body, r, tones(at.mean(1)), rng.choice(lifts, len(r)), weather, **look)
    # A smaller third layer on some plates: access covers and repairs.
    some = r[(rng.random(len(r)) < .16) & (r[:, 1] - r[:, 0] > 5)]
    if len(some):
        c, h = (some[:, 0:1] + some[:, 1:2]) / 2, (some[:, 1:2] - some[:, 0:1]) / 2
        d, w = (some[:, 2:3] + some[:, 3:4]) / 2, (some[:, 3:4] - some[:, 2:3]) / 2
        s = rng.uniform(.25, .7, (len(some), 2))
        some = np.hstack([c - h * s[:, :1], c + h * s[:, :1], d - w * s[:, 1:], d + w * s[:, 1:]])
        at, _ = body.at(c, d)
        ok = ~hidden(others, at[:, 0], -1.0)
        patches(p, body, some[ok], tones(at[ok, 0]), .85, weather, rough=.54, metal=.28, fine=.8)
    return r


def wedges(rings, corners=(0, 9, 23, 37, 51, 60), count=60):
    """Splits rings that bend inwards at the sides into parts that do not, all of them round the middle line. Returns rows of rings, one row per part."""
    out = []
    for a, b in zip(corners, corners[1:]):
        some = np.unique(np.round(np.linspace(a, b, 6)).astype(int)) % count
        out.append([np.concatenate([r[some], [[0, 0, r[:, 2].mean()]]]) for r in rings])
    return out


# ---- Pods

def ride(ground, at, x, y, z, along, reach):
    """How far the ship's surface lies above or below a flat pod at places along it."""
    out = []
    for s in along:
        h = ground.hit(at + z * s + y * 70, -y)
        out.append(np.clip((h[0] - at) @ y, -reach, reach) if h is not None else np.nan)
    out = np.array(out)
    ok = ~np.isnan(out)
    return np.interp(along, along[ok][np.argsort(along[ok])], out[ok][np.argsort(along[ok])]) if ok.any() else np.zeros(len(along))


POD = {  # kind of ball: half width of its pod, in radii of the ball
    "heavy": 1.72, "ion_heavy": 1.72, "medium": 1.6, "ion": 1.65, "light": 1.65, "defence": 1.45}
SHAPES = {  # rows of (place along in half widths, share of the width, height). The ball stands at 0. They lie low: hardly half as high as wide
    "shell": [(2.3, .46, .10), (1.3, .80, .17), (.3, .98, .20), (-.62, 1.0, .22), (-.88, 1.0, .74), (-1.8, 1.0, .84), (-3.0, .97, .82), (-4.2, .86, .66), (-5.3, .66, .46), (-6.2, .42, .30)],
    "cigar": [(3.2, .16, .10), (2.0, .48, .20), (.7, .86, .30), (-.60, .98, .34), (-.84, 1.0, .72), (-2.1, 1.02, .80), (-3.9, .94, .74), (-5.3, .66, .50), (-6.3, .34, .28)],
    "tube": [(1.9, .60, .16), (.9, .92, .24), (-.62, 1.0, .28), (-.84, 1.0, .74), (-2.0, 1.0, .80), (-4.6, .96, .74), (-6.0, .66, .48)],
    "double": [(1.9, .60, .16), (.9, .92, .24), (-.62, 1.0, .28), (-.84, 1.0, .74), (-2.2, 1.0, .80), (-5.0, 1.0, .80), (-6.36, 1.0, .74), (-6.58, 1.0, .28), (-8.1, .92, .24), (-9.1, .60, .16)],
    "egg": [(2.4, .62, .34), (1.1, .95, .52), (-.9, 1.0, .54), (-2.7, .66, .36)],
    "long": [(3.0, .60, .34), (1.4, .95, .52), (-1.4, 1.0, .54), (-3.9, .56, .34)]}


def pod(p, skin, ground, at, n, w, shape, ball=0.0, heading=0, ribs=True, solid=True):
    """A long housing that lies along the hull and follows its curve. In its mouth sits a gun of the radius `ball`; the shell behind it holds magazine and machinery.
    Returns the feet of its guns: (place, up, heading)."""
    x, y, z = frame(at, n)
    if heading: x, z = -x, -z
    rows = np.array(SHAPES[shape], float)
    lift = ride(ground, at, x, y, z, rows[:, 0] * w, w * .55)
    if ball: lift[np.abs(rows[:, 0]) < .75] = 0
    deep = 2.4 if at[1] < -60 and 0 < at[2] < 262 and abs(at[0]) < 90 else w * 1.15      # the wall of the hangar is thin
    s = [(a * w, 0, u, b * w, max(.08 * w, h * w - 0), deep) for (a, b, h), u in zip(rows, lift)]
    long = (rows[0, 0] - rows[-1, 0]) * w
    fine = max(.9, w * .16)
    ends = {"shell": (1.6, 2.4), "cigar": (2.2, 2.8), "tube": (1.1, 1.8), "double": (1.1, 1.1), "egg": (2.0, 2.4), "long": (2.2, 2.8)}[shape]
    b = Body(s, ends[0] * w, ends[1] * w, 2.35, (at, x, y, z), fine=(fine, fine))
    big = w > 7
    g, nn = b.grid, b.normals
    under(p, b, STEEL * .62, 1, sink=.03 * w, fine=.6)
    # Rings of plates: broad ones and narrow, sunken ones by turns, as on a caterpillar.
    out, u, deepset = [], 0.0, []
    while u < b.long - .05 * w:
        narrow = ribs and len(deepset) and not deepset[-1]
        to = min(b.long, u + w * (rng.uniform(.10, .16) if narrow else rng.uniform(.38, .80)))
        parts = 1 if narrow else rng.integers(3, 7)
        c = np.linspace(0, .5, parts + 1) + .25
        e = min(.10, .012 * w) / (2 * np.pi * w)
        for a, d in zip(c, c[1:]): out.append((u + .012 * w, to - .012 * w, a + e, d - e, narrow))
        deepset.append(narrow); u = to
    r = np.array(out, float); narrow = r[:, 4] > 0
    c = np.broadcast_to(PALE * .98, (len(r), 3)) * (1 + rng.normal(0, .05, (len(r), 1))) * np.where(narrow, .86, 1)[:, None]
    warm = rng.random((len(r), 1)) < .12; c = np.where(warm, c * .6 + WARM * .4, c)
    patches(p, b, r[:, :4], c, np.where(narrow, .008, rng.choice([.020, .030], len(r))) * w, weather, bend=max(1.1, w * (.20 if big else .32)), drop=.07 * w, rough=.52, metal=.28, fine=.7)
    if solid:
        for q in ([b.rings(w * 1.5, 10, 1.03)] if long < 12 * w else []): skin.hull([[tuple(v) for v in k] for k in q])
    place = lambda f, a, h=0.0: (lambda q: (q[0][0] + q[1][0] * h, q[1][0]))(b.at(np.array([np.interp(-f * w, -b.f, np.linspace(0, b.long, len(b.f)))]), np.array([.5 + a / 360])))
    if shape in ("shell", "cigar", "tube", "double") and w > 4:
        back = rows[-1, 0] if shape != "double" else -6.2
        if shape in ("shell", "cigar"):
            for s in (-1, 1):                                                   # a rack of radiator fins along each flank
                f = np.linspace(-1.75, -3.35, 12 if big else 6)
                q = [place(a, s * 62, .02 * w) for a in f]
                m = np.array([a for a, _ in q]); o = np.array([a for _, a in q])
                p.boxes(m, [[.05 * w, .10 * w, .055 * w]], np.cross(o, z), o, z, PALE * .95, .8, rough=.45, metal=.45, fine=.3)
                for d in (-.085, .085):
                    e = np.cross(o, z) * d * w; p.rods(m[:-1] + e[:-1] + o[:-1] * .05 * w, m[1:] + e[1:] + o[1:] * .05 * w, .028 * w, STEEL, 6, rough=.45, metal=.5)
        k = int(7 + 5 * w ** .5) if big else 6                                  # machinery along its back
        q = [place(a, d, .04 * w) for a, d in zip(rng.uniform(back + 1.2, -1.2, k), rng.normal(0, 13, k))]
        clutter(p, rng, [a for a, _ in q], [np.cross(o, z) for _, o in q], [o for _, o in q], z, np.exp(rng.normal(-2.8, .4, (k, 2))) * w, rng.uniform(.03, .08, k) * w, STEEL * 1.1, longest=.3 * w)
    feet = []
    if ball:
        spots = [(0.0, 0)] + ([(-7.2, 180)] if shape == "double" else [])
        for f, turn in spots:
            up = float(np.interp(-f * w, -rows[:, 0] * w, lift)) if f else 0
            c = at + z * f * w + y * (up + (.08 if shape == "shell" else .30 if shape == "cigar" else .24) * w)
            p.turned(c - y * .10 * w, y, np.array([(0, 1.36), (.18, 1.33), (.24, 1.22), (.14, 1.16), (.14, 0)]) * ball, [STEEL, PALE * .95, DARK, STEEL * .7], 32 if big else 18, rough=.5, metal=.4, fine=.4)
            s = 1 if not turn else -1                                           # the hood: the mouth of the shell behind the ball
            a = np.linspace(-1.45, 1.45, 15 if big else 9)
            r0, r1, h = 1.22 * ball, 1.50 * ball, .52 * ball
            arc = lambda r, d: c + x * (np.sin(a) * r)[:, None] + y * (np.cos(a) * r * .92 + h * .2)[:, None] - z * s * d
            ribbon(p, arc(r0, .60 * w), arc(r1, .74 * w), PALE * .85, z * s, fine=.4)
            ribbon(p, arc(r0, .60 * w), arc(r0, 1.0 * w), DARK * 1.5, -(arc(1, 0) - c), rough=.75, fine=.4)
            feet.append((c + y * .05 * w, y, (heading + turn) % 360))
    return feet


# ---- Stern

ENGINES = ((0, 54, -680), (99, 33, -700), (-99, 33, -700), (165, 22, -662), (-165, 22, -662))
SMALL = tuple((x, y, 8.0, -679) for x in (63, -63) for y in (28, -28))


def engine(p, skin, x, y, r, rim):
    """A smooth casing, two lips inside its rim with black gaps between them, a pale bell and the bright heart."""
    c = np.array([x, y, rim], float)
    n = 112 if r > 40 else 80 if r > 15 else 32
    front = 92 if r > 40 else 88 if r > 30 else 62 if r > 15 else 48
    prof = [(-front, .74), (-front * .72, .84), (-front * .50, .915), (-front * .49, .90), (-front * .485, .925), (-front * .26, .975), (-front * .255, .96), (-front * .245, .98), (0, 1.0)]
    p.turned(c, -Z, [(a, b * r) for a, b in prof], [STEEL * .8, STEEL * .9, DARK, BLUE * .75, BLUE * .82, DARK, PALE * .72, BLUE * .85], n, rough=.40, metal=.45, fine=.9)
    ring = lambda d, a, b, t, g=0.0, **k: p.turned(c, -Z, [(d, a * r), (d, b * r)], t, n, glow=g, **{**dict(rough=.45, metal=.4, fine=.5), **k})
    ring(0, 1.0, .972, PALE * .8)
    q = 1 / r
    for d0, a in ((-.045, .945), (-.125, .885)):                                # the two lips
        ring(d0 * r + .10 * r * (a > .9), .972 if a > .9 else .912, a, DARK * .25, rough=.9)
        p.turned(c, -Z, [(d0 * r - .13 * r, a * r), (d0 * r, a * r), (d0 * r, (a - .024) * r), (d0 * r - .13 * r, (a - .030) * r)], [DARK * .3, PALE * .8, ICE * .85], n, rough=.42, metal=.35, fine=.5, glow=[0, .01, .05])
    at = np.linspace(0, 1, 9)
    for (a0, b0), (a1, b1), t0, t1, g0, g1 in (((-.66, .780), (-.20, .845), ICE, ICE * .72, .20, .05), ((-.86, .690), (-.67, .735), ICE * .62, ICE * .45, .10, .04), ((-.98, .57), (-.88, .60), COLD, COLD, .60, .40)):
        p.turned(c, -Z, np.stack([a0 + (a1 - a0) * at, b0 + (b1 - b0) * at ** .7], 1) * r, t0 + (t1 - t0) * at[1:, None], n, rough=.5, metal=.2, fine=.9, glow=list(g0 + (g1 - g0) * at[1:] ** .6))
    ring(-.665 * r, .735, .780, STEEL * .5); ring(-.87 * r, .60, .690, STEEL * .8, .02)
    ring(-.985 * r, .575, 0, WHITE, 1.0)
    skin.hull([[(x + s * q_ * np.cos(w), y + s * q_ * np.sin(w), z) for w in np.arange(14) * np.pi / 7] for q_, z, s in ((r * .80, rim + front * .9, 1), (r * .95, rim + front * .45, 1), (r * 1.01, rim, 1))])


def bells(more=.93):
    """The room that the engines need, as bodies."""
    return [Body([(z + r * 1.1, x, y, r * more, r * more, r * more), (z - 30, x, y, r * more, r * more, r * more)], 0, 0, 2) for x, y, r, z in [(x, 0, r, z) for x, r, z in ENGINES] + list(SMALL)]


def edge_strip(p, body, tone, thick, deep, **k):
    """The cut end of a skin: its thickness, and its inside as far as `deep`."""
    g, n = body.grid[-1], body.normals[-2]
    inside = g - n * thick
    ribbon(p, g + n * .2, inside, tone, -Z, rough=.5, metal=.35, **k)
    i = np.searchsorted(-body.grid[:, 0, 2], -(g[0, 2] + deep))
    far = body.grid[min(i, len(body.grid) - 2)] - body.normals[min(i, len(body.grid) - 2)] * thick
    ribbon(p, inside, far, DARK * 1.3, -n, rough=.75, **k)
    return far


def wall(p, line, tone, n=150):
    """Closes the end of a hull by strips from top to bottom, with round holes where the engines pass through."""
    up, low = line[line[:, 1] >= 0], line[line[:, 1] <= 0]
    up, low = up[np.argsort(up[:, 0])], low[np.argsort(low[:, 0])]
    x = np.linspace(line[:, 0].min(), line[:, 0].max(), n + 1)
    t, b, z = np.interp(x, up[:, 0], up[:, 1]), np.interp(x, low[:, 0], low[:, 1]), np.interp(x, up[:, 0], up[:, 2])
    h = np.max([np.sqrt(np.maximum(0, (r * .93) ** 2 - (x - e) ** 2)) for e, r, _ in ENGINES], 0)
    P = lambda y: np.stack([x, y, z], 1)
    for lo, hi in ((b, np.maximum(b, np.where(h > 0, -h, 0))), (np.minimum(t, h), t)):
        lo, hi = P(lo), P(hi)
        p.quads(np.stack([lo[:-1], lo[1:], hi[1:], hi[:-1]], 1), tone, .5, outward=np.broadcast_to(-Z, (n, 3)), rough=.72, metal=.4, fine=1)


def stern(p, skin, hull, lump):
    """Under the edge of the outer skin a smaller hull stands out, and from this the engines."""
    back = edge_strip(p, hull, PALE * .7, 2.6, 34)
    wall(p, back, DARK * .9)
    room = bells()
    under(p, lump, BLUE * .5, 1, holes=room)
    plating(p, lump, (), 60, (30, 14), (13, 5), holes=room)
    end = lump.grid[-1]
    n = lump.normals[-2]
    face = (end - n * 2.2) + Z * 3.0
    free = ~hidden(room, (end[1:] + end[:-1]) / 2, 0)
    for i in np.split(np.arange(len(end)), np.flatnonzero(~free) + 1):       # the rim, but not across an engine
        if len(i) > 1:
            ribbon(p, (end + n * .3)[i], (end - n * 2.2)[i], PALE * .7, -Z)
            ribbon(p, (end - n * 2.2)[i], face[i], DARK * 1.4, -n[i])
    wall(p, face, STEEL * .5)
    k = 900                                                                     # machinery between and round the engines
    x, y = rng.uniform(-195, 195, k), rng.uniform(-44, 46, k)
    zed = np.interp(np.abs(x), [0, 70, 200], [STERN - 21, STERN - 21, STERN + 11])
    ok = lump.inside(np.stack([x, y * 1.12, np.full(k, STERN + 5)], 1), 3) & np.all([np.hypot(x - e[0], y) > e[1] * .97 for e in ENGINES], 0) & np.all([np.hypot(x - e[0], y - e[1]) > 9 for e in SMALL], 0)
    x, y, zed = x[ok], y[ok], zed[ok]
    clutter(p, rng, np.stack([x, y, zed], 1), X, -Z, Y, np.exp(rng.normal(.25, .45, (len(x), 2))), rng.uniform(.8, 4, len(x)), STEEL * .8, longest=7)
    # Ribs in the gap between the two skins, where the glow of the engines falls on them.
    a = np.linspace(.03, .97, 74); a = a[np.abs(a - .5) > .015]
    q, n = hull.at(np.full(len(a), hull.long - 14), a)
    p.boxes(q - n * 4.4, [[.5, 1.7, 13]], np.cross(n, Z), n, Z, STEEL * .8, .5, rough=.5, metal=.45, fine=.4)
    for x, r, z in ENGINES: engine(p, skin, x, 0.0, r, z)
    for x, y, r, z in SMALL: engine(p, skin, x, y, r, z)


def fairing(p, skin, others, x, y, r, front, back, dip=0.0):
    """A long smooth fairing that runs out over the stern."""
    l = front - back
    b = Body([(front, x, y + dip, r * .74, r * .74, r * .74), (front - l * .30, x, y + dip * .4, r, r, r), (front - l * .62, x, y, r, r, r), (back, x, y - dip * .2, r * .62, r * .62, r * .62)], l * .20, l * .42, 2.05, fine=(2.2, 2.2))
    under(p, b, BLUE * .45, 1, others, .25)
    u, out = 0.0, []
    while u < b.long - .5:
        to = min(b.long, u + rng.uniform(9, 19)); m = rng.integers(3, 6); c = np.linspace(0, 1, m + 1) + rng.random()
        out += [(u + .08, to - .08, a + .001, d - .001) for a, d in zip(c, c[1:])]; u = to
    q = np.array(out); at, _ = b.at(q[:, :2].mean(1), q[:, 2:].mean(1))
    patches(p, b, q, tones(at, .03), rng.choice([.20, .28], len(q)), weather, bend=3.2, rough=.5, metal=.28, fine=.8)
    skin.hull([[tuple(v) for v in g] for g in b.rings(l / 6, 10, 1.03)])
    return b


# ---- Hangar

DOOR = (96.0, 3.0, 46.0, -93.0, -62.5)                                       # where it stands, from x to x on each side, from y to y


def hangar(p, skin, hull):
    """The bay in the housing under the belly: behind the mouth a bulkhead with two gates, and behind it the deck with its fighters."""
    outer, lining = form.shell(), form.shell(3.2)
    f0, xa, xb, ya, yb = DOOR
    lip, inside = outer.grid[-1], lining.grid[-1]
    look = dict(rough=.5, metal=.3, fine=.8)
    below = lambda q: q[:, 1] < -46
    m = below(lip)
    ribbon(p, (lip + outer.normals[-2] * .3)[m], inside[m], PALE * 1.02, -Z + Y * .4, **look)
    g, n = lining.grid, lining.normals                                       # the lining, lit by the lamps along the lip
    a, b = np.meshgrid(np.arange(g.shape[0] - 1), np.arange(g.shape[1] - 1), indexing="ij")
    c = (g[a, b] + g[a + 1, b + 1]) / 2
    keep = (c[..., 1] < -44) & (c[..., 2] < 214)
    a, b = a[keep], b[keep]
    q = np.stack([g[a, b], g[a + 1, b], g[a + 1, b + 1], g[a, b + 1]], 1)
    t = np.broadcast_to(BLUE * 1.05, (len(q), 3)) * (.9 + .16 * ((a // 3 + b // 5) % 2))[:, None]
    p.quads(q, t, .85, outward=-n[a, b], rough=.52, metal=.28, fine=1)
    # Ribs across the scoop, and strips of light between them.
    j = np.flatnonzero(g[-1, :, 1] < -50); j = j[np.argsort(np.arctan2(g[-1, j, 0], -g[-1, j, 1]))]
    for i in np.unique(np.linspace(len(g) * .55, len(g) - 3, 11).astype(int)):
        l = g[i, j] - n[i, j] * .5; l = l[l[:, 1] < -56]
        if len(l) > 2: p.rods(l[:-1], l[1:], .55, PALE * .9, 7, rough=.45, metal=.4, fine=.4)
    for s in (-1, 1):                                                        # white strips under the edge of the mouth
        for h in (-66, -73, -80):
            k = j[np.argmin(np.abs(g[-1, j, 1] - h) + 100 * (np.sign(g[-1, j, 0]) != s))]
            l = g[len(g) - 16:len(g) - 3, k] - n[len(g) - 16:len(g) - 3, k] * .5
            p.rods(l[:-1:2], l[1::2], .42, WHITE, 6, rough=.4, glow=.9)
    # The bulkhead: columns between hull and lining, left open where the gates are.
    xs = np.unique(np.concatenate([np.linspace(-82, 82, 42), [-xb, -xa, xa, xb]]))
    ring = g[np.argmin(np.abs(g[:, len(g[0]) // 7, 2] - f0))]
    ring = ring[ring[:, 1] < -46]; ring = ring[np.argsort(ring[:, 0])]
    low = np.interp(xs, ring[:, 0], ring[:, 1]) - 1.5
    top = np.full(len(xs), -46.0)
    for u, v, l0, l1, t0, t1 in zip(xs, xs[1:], low, low[1:], top, top[1:]):
        open_ = xa - 1e-6 <= abs((u + v) / 2) <= xb
        for c0, c1, d0, d1 in ([(l0, l1, ya, ya), (yb, yb, t0, t1)] if open_ else [(l0, l1, t0, t1)]):
            for z, o in ((f0 - 1.2, -Z), (f0 + 1.2, Z)): p.quads(np.array([[(u, c0, z), (v, c1, z), (v, d1, z), (u, d0, z)]]), BLUE * .92, .75, outward=o[None], **look)
        skin.add([(x_, y_, z) for x_, c_, d_ in ((u, l0, ya if open_ else t0), (v, l1, ya if open_ else t1)) for y_ in (c_, d_) for z in (f0 - 1.2, f0 + 1.2)], ["main_hangar"])
    for s in (-1, 1):                                                        # frames round the gates, with lamps
        cx = s * (xa + xb) / 2; h = (xb - xa) / 2
        for c, d in (((cx, ya - .4, f0 - 1.9), (h + 1.6, .9, 1.3)), ((cx, yb + .4, f0 - 1.9), (h + 1.6, .9, 1.3)), ((cx - h - .8, (ya + yb) / 2, f0 - 1.9), (.9, (yb - ya) / 2 + 1, 1.3)), ((cx + h + .8, (ya + yb) / 2, f0 - 1.9), (.9, (yb - ya) / 2 + 1, 1.3))):
            p.box(c, np.array(d) * 2, PALE, .3, **look)
        at = np.array([(cx + e * h * .92, yb + .5, f0 - 3.35) for e in np.linspace(-1, 1, 9)])
        p.boxes(at, [[.9, .22, .1]], X, Y, Z, WHITE, 1, rough=.4, glow=.95)
    # The deck, the walls and the far end.
    f1 = 184.0
    def side(f, y=ya):                                                       # half the width of the lining at a place
        r = np.array([np.interp(f, g[::-1, k, 2], g[::-1, k, 0]) for k in range(len(g[0]))]), np.array([np.interp(f, g[::-1, k, 2], g[::-1, k, 1]) for k in range(len(g[0]))])
        k = (r[0] > 0) & (r[1] < -46); o = np.argsort(r[1][k]); return np.interp(y, r[1][k][o], r[0][k][o])
    fs = np.linspace(f0, f1, 12); w = np.array([side(f) for f in fs]) + .3
    p.quads(np.stack([np.stack([s * w_, np.full(11, ya), f_], 1) for s, w_, f_ in ((-1, w[:-1], fs[:-1]), (1, w[:-1], fs[:-1]), (1, w[1:], fs[1:]), (-1, w[1:], fs[1:]))], 1), STEEL * 1.05, .85, outward=np.broadcast_to(Y, (11, 3)), rough=.45, metal=.35, fine=1)
    skin.add([(x_, y_, z) for z, e in ((f0, w[0]), (f1, w[-1])) for x_ in (-e, e) for y_ in (ya - 1.5, ya)], ["main_hangar"])
    ys = np.linspace(ya, -46, 12); w1 = np.array([side(f1, y) for y in ys]) + .3
    p.quads(np.stack([np.stack([s * w_, y_, np.full(11, f1)], 1) for s, w_, y_ in ((-1, w1[:-1], ys[:-1]), (1, w1[:-1], ys[:-1]), (1, w1[1:], ys[1:]), (-1, w1[1:], ys[1:]))], 1), BLUE * .85, .75, outward=np.broadcast_to(-Z, (11, 3)), rough=.55, metal=.3, fine=1)
    room = side(f1, ya + 5) - 3                                              # a wide gate to the workshops, and the control room above it
    p.box((0, ya + 7.5, f1 - .6), (room * 1.5, 15, 1.6), PALE * .8, .3, **look); p.box((0, ya + 7, f1 - 1.6), (room * 1.36, 12.6, .8), STEEL * .7, .1, **look)
    x_ = np.linspace(-1, 1, 9) * room * .6; p.boxes(np.stack([x_, np.full(9, ya + 7.), np.full(9, f1 - 2.1)], 1), [[.35, 6, .3]], X, Y, Z, PALE * .7, .8, **look)
    p.box((0, ya + 20.5, f1 - 1.2), (54, 5.4, 2.8), PALE * .85, .4, **look)
    x_ = np.linspace(-24.5, 24.5, 15); p.boxes(np.stack([x_, np.full(15, ya + 20.8), np.full(15, f1 - 2.7)], 1), [[1.45, 1.3, .1]], X, Y, Z, rgb("#ffe2b0"), 1, rough=.3, glow=.65)
    p.boxes([(e * room * .6, ya + 16, f1 - 1.7) for e in (-1, -.5, 0, .5, 1)], [[1.4, .25, .1]], X, Y, Z, COLD, 1, glow=.9)
    for f in np.arange(f0 + 10, f1 - 4, 14.0):                              # arches overhead with lamps, and lines on the deck
        p.boxes([(0, -62.2, f)], [[side(f, -62) - 1, 1.2, 1.0]], X, Y, Z, STEEL, .6, rough=.5, metal=.45, fine=.5)
        p.boxes([(x_, -63.6, f) for x_ in np.linspace(-1, 1, 9) * (side(f, -63) - 7)], [[3.4, .2, .5]], X, Y, Z, WHITE, 1, rough=.4, glow=.95)
        p.boxes([(x_, ya + .06, f + 7) for x_ in np.linspace(-1, 1, 15) * (side(f + 7) - 4)], [[1.6, .05, .16]], X, Y, Z, rgb("#d9b45a"), 1, rough=.6, glow=.12)
    for s in (-1, 1): p.boxes([(s * e, ya + .06, (f0 + f1) / 2) for e in (3.2, w.min() - 2)], [[.18, .05, (f1 - f0) / 2 - 2]], X, Y, Z, rgb("#d9b45a"), 1, rough=.6, glow=.12)
    k = 130; f = rng.uniform(f0 + 5, f1 - 5, k); x_ = rng.choice([-1, 1], k) * (np.interp(f, fs, w) - rng.uniform(1, 5.5, k))
    clutter(p, rng, np.stack([x_, np.full(k, ya), f], 1), X, Y, Z, rng.uniform(.4, 1.9, (k, 2)), rng.uniform(.5, 3.2, k), PALE * .8, longest=4)
    for f in (116, 133, 150, 167):
        for x_ in (-34, -14, 14, 34):
            if abs(x_) + 6.5 < side(f + 9): fighter(p, skin, np.array([x_, ya + 2.6, f + (3 if abs(x_) < 20 else 0)]))


def fighter(p, skin, c):
    """An X-wing as it stands on its skids: long nose, four engines, folded wings. It looks aft, at the gates."""
    skin.add([tuple(c + [a, b, d]) for a in (-5.4, 5.4) for b in (-1.2, 1.2) for d in (-6, 6)], ["main_hangar"])
    grey, red = rgb("#b9bab4"), rgb("#8c3b30")
    look = dict(rough=.5, metal=.2, fine=.3)
    p.turned(c + Z * 5.2, -Z, [(0, 0), (.02, .8), (4.2, .85), (7.5, .62), (11.0, .30), (11.4, 0)], [STEEL, grey, grey, grey, red], 10, **look)
    p.box(c + [0, .75, -.6], (.9, .7, 2.2), DARK, .2, rough=.2, metal=.4)
    for s in (-1, 1):
        for y, z in ((-.55, 0), (.55, 0)):
            p.turned(c + [s * 1.25, y, 4.9], -Z, [(0, 0), (0, .45), (1.0, .5), (3.6, .52), (3.7, .42), (3.4, 0)], [STEEL, grey, grey, DARK, DARK], 9, **look)
        p.boxes([c + [s * 3.3, 0, 3.4]], [[2.1, .10, 1.05]], X, Y, Z, grey, .8, **look)
        p.boxes([c + [s * 3.6, .12, 3.4]], [[.35, .02, 1.0]], X, Y, Z, red, .8, **look)
        p.rods([c + [s * 5.4, 0, 4.4]], [c + [s * 5.4, 0, -1.6]], .12, STEEL, 6, **look)
        p.rods([c + [s * 1.1, -.4, 2.4]], [c + [s * 1.3, -2.55, 2.4]], .12, STEEL, 5, **look)
    p.rods([c + [0, -.5, -3.4]], [c + [0, -2.55, -3.4]], .12, STEEL, 5, **look)


def gates():
    """The two gates in the bulkhead. Each rises into the hull above it."""
    out = {}
    f0, xa, xb, ya, yb = DOOR
    look = dict(rough=.5, metal=.32, fine=.6)
    for name, s in (("starboard_gate", 1), ("port_gate", -1)):
        p = Part(); p.skin = Skin()
        c = np.array([s * (xa + xb) / 2, (ya + yb) / 2, f0]); w, h = (xb - xa) / 2 - .1, (yb - ya) / 2 - .1
        p.box(c, (2 * w, 2 * h, 1.4), BLUE * .85, .1, **look)
        for z in (-1, 1):
            for i, y in enumerate(np.linspace(-h, h, 6)[:-1] + h / 5):       # five lengths like the segments of a shell
                x_ = np.linspace(-w, w, 6 + i % 2); mid, half = (x_[1:] + x_[:-1]) / 2, np.diff(x_) / 2 - .16
                p.boxes(c + np.stack([mid, np.full(len(mid), y), np.full(len(mid), z * .85)], 1), np.stack([half, np.full(len(mid), h / 5 - .18), np.full(len(mid), .22)], 1), X, Y, Z, tones(c + np.stack([mid, mid * 0, mid * 0], 1)), .8, **look)
            p.boxes([c + [0, -h + .5, z * 1.15]], [[w, .4, .15]], X, Y, Z, rgb("#d9b45a"), 1, rough=.6, glow=.10)
            p.boxes([c + [e * w * .8, h - 1.4, z * 1.15] for e in (-1, -.5, 0, .5, 1)], [[.7, .16, .06]], X, Y, Z, rgb("#ffb347"), 1, glow=.8)
        p.skin.add([tuple(c + [a * w, b * h, e * .8]) for a in (-1, 1) for b in (-1, 1) for e in (-1, 1)])
        openness(p, 10, 10, grain=.6)
        out["door_" + name] = p
    return out


# ---- Small things

def windows(p, body, others, count, u, v, size=(.85, .30), cluster=70.0, seed=1):
    """Short bright dashes, strewn in swarms and not in rows. u: from where to where in metres, v: turns from the keel."""
    k = count * 9
    a, b = rng.uniform(*u, k), rng.uniform(*v, k)
    at, n = body.at(a, b)
    w = waves(at, 40 + seed, cluster) + rng.normal(0, .75, k)
    i = np.argsort(-w)[:count * 2]; i = i[~hidden(others, at[i], -2.0)][:count]
    at, n = at[i], n[i]
    if not len(at): return
    z = Z - n * n[:, 2:]; z /= np.linalg.norm(z, axis=1, keepdims=True)
    x = np.cross(z, n)
    l, h = size[0] * rng.choice([.55, 1, 1, 1.5], len(at)), np.full(len(at), size[1])
    at = at + n * .98
    a, b = z * l[:, None], x * h[:, None]
    tone = np.where(rng.random((len(at), 1)) < .8, WHITE, rgb("#ffe9c4"))
    p.quads(np.stack([at - a - b, at + a - b, at + a + b, at - a + b], 1), tone, 1, outward=n, rough=.4, glow=rng.uniform(.45, 1, len(at)))


def blocks(p, ground, count, where, size=(.35, .5), seed=0):
    """Small flat boxes and angles, all square to the ship: vents, hatches, clamps. where(rng) gives (fwd, angle)."""
    at, n = [], []
    while len(at) < count:
        f, a = where()
        h = ground.around(f, a)
        if h is None or abs(h[1][2]) > .5 or keepout(h[0]): continue
        at.append(h[0]); n.append(h[1])
    at, n = np.array(at), np.array(n)
    z = Z - n * n[:, 2:]; z /= np.linalg.norm(z, axis=1, keepdims=True); x = np.cross(n, z)
    s = np.exp(rng.normal(size[0], size[1], (count, 2))) * [.62, 1.15]
    h = rng.uniform(.55, 1.25, (count, 1))
    c = tones(at)
    look = dict(rough=.55, metal=.3, fine=.7)
    p.boxes(at + n * h * .5, np.hstack([s[:, :1], h * .6, s[:, 1:]]), x, n, z, c, .55, **look)
    k = rng.random(count) < .30                                              # a second leg makes an angle of some
    p.boxes((at + x * (s[:, :1] + s[:, 1:] * .5) + z * s[:, 1:] * .7 + n * h * .4)[k], np.hstack([s[:, 1:] * .55, h * .5, s[:, :1] * .45])[k], x[k], n[k], z[k], c[k] * .97, .55, **look)
    k = rng.random(count) < .22
    p.boxes((at + n * h * 1.1)[k], np.hstack([s[:, :1] * .55, h * .25, s[:, 1:] * .6])[k], x[k], n[k], z[k], c[k] * 1.06, .75, **look)


def keepout(q, more=0.0):
    """The mouth of the hangar with the space behind it, the stern, and the bridge."""
    return (q[1] < -40 and -6 - more < q[2] < 112 + more and abs(q[0]) < 96) or q[2] < STERN + 12 + more or (abs(q[0] - 4) < 17 and q[1] > 80 and -86 < q[2] < 40)


# ---- The ship

# Guns in pods. Rows: kind, shape of the pod, ahead, and either (to starboard, from above 1 or below -1) or (height, from starboard 1 or port -1), heading.
FROM_ABOVE = [
    ("heavy", "shell", 415, 34, 0), ("ion_heavy", "shell", 413, -34, 0), ("heavy", "shell", 338, 61, 0), ("heavy", "shell", 332, -61, 0), ("ion_heavy", "shell", 236, 50, 0), ("heavy", "shell", 246, -46, 0),
    ("heavy", "shell", -58, 46, 0), ("ion_heavy", "shell", -62, -44, 0), ("heavy", "shell", -196, 82, 0), ("heavy", "shell", -176, -76, 0), ("heavy", "shell", -372, 10, 0), ("ion_heavy", "shell", -318, -46, 180), ("heavy", "shell", -380, 44, 180), ("heavy", "shell", -386, -62, 180),
    ("heavy", "cigar", 150, 137, 0), ("ion_heavy", "cigar", 146, -146, 0),
    ("medium", "double", 612, 8, 0), ("medium", "double", -196, 6, 0), ("medium", "double", 196, 6, 0), ("medium", "tube", 128, 28, 0), ("medium", "tube", 122, -34, 0), ("medium", "tube", -120, 68, 0), ("medium", "tube", -118, -72, 0), ("medium", "tube", -270, 40, 0), ("medium", "double", -410, 206, 0), ("medium", "double", -388, -212, 0),
    ("ion", "shell", 528, 28, 0), ("ion", "shell", 520, -30, 0), ("ion", "shell", 98, 62, 0), ("ion", "shell", 96, -66, 0), ("ion", "tube", -128, 30, 0), ("ion", "tube", -140, -26, 0), ("ion", "shell", -520, 118, 0), ("ion", "shell", -528, -124, 0), ("ion", "tube", -505, 14, 180), ("ion", "tube", -300, 200, 0), ("ion", "tube", -290, -200, 0),
    ("light", "tube", 568, -12, 0), ("light", "tube", 480, 2, 0), ("light", "tube", 300, -4, 0), ("light", "tube", 60, 2, 0), ("light", "tube", -252, 186, 0), ("light", "tube", -246, -186, 0), ("light", "tube", -452, 150, 0), ("light", "tube", -446, -158, 0), ("light", "tube", -560, 60, 180), ("light", "tube", -566, -66, 180), ("light", "tube", -470, 236, 0), ("light", "tube", -480, -236, 0)]
FROM_BELOW = [
    ("heavy", "cigar", 158, 132, 0), ("heavy", "cigar", 154, -131, 0), ("heavy", "shell", -84, 46, 0), ("ion_heavy", "shell", -92, -44, 0), ("heavy", "shell", -176, 4, 0), ("heavy", "shell", 492, 14, 0), ("ion_heavy", "shell", -398, 196, 0), ("heavy", "shell", -392, -198, 0),
    ("medium", "tube", 545, -26, 0), ("medium", "double", -258, 52, 0), ("medium", "double", -268, -50, 0), ("medium", "tube", 398, -14, 0), ("medium", "tube", 176, 26, 0), ("medium", "tube", -470, 92, 180), ("medium", "tube", -476, -96, 180),
    ("ion", "tube", 578, 14, 0), ("ion", "tube", 344, 30, 0), ("ion", "shell", -508, 214, 0), ("ion", "shell", -512, -216, 0), ("ion", "tube", -340, 8, 180), ("ion", "tube", -262, 160, 0), ("ion", "tube", -266, -162, 0),
    ("light", "tube", 440, 52, 0), ("light", "tube", 436, -50, 0), ("light", "tube", 172, -58, 0), ("light", "tube", -20, 128, 0), ("light", "tube", -24, -130, 0), ("light", "tube", -420, 32, 180), ("light", "tube", -426, -36, 180), ("light", "tube", -560, 170, 0), ("light", "tube", -556, -172, 0)]
FROM_SIDE = [
    ("heavy", "cigar", 372, 49, 1, 0), ("ion_heavy", "cigar", 388, 48, -1, 0), ("heavy", "cigar", -14, 4, 1, 0), ("heavy", "cigar", -8, 3, -1, 0), ("heavy", "cigar", -205, 78, 1, 0), ("ion_heavy", "cigar", -196, 79, -1, 0),
    ("medium", "double", 536, 6, 1, 0), ("medium", "double", 530, 8, -1, 0), ("medium", "tube", 262, -14, 1, 0), ("medium", "tube", 268, -12, -1, 0),
    ("ion", "tube", 632, 4, 1, 0), ("ion", "tube", 628, 2, -1, 0), ("light", "tube", 455, 8, 1, 0), ("light", "tube", 452, 6, -1, 0), ("light", "tube", 332, -28, 1, 0), ("light", "tube", 340, -30, -1, 0), ("light", "tube", 90, 24, 1, 0), ("light", "tube", 86, 26, -1, 0)]
BARE = [  # pods without a gun: shape, half width, ahead, to starboard, above or below
    ("egg", 7.5, 492, 38, 1), ("egg", 7.5, 484, -40, 1), ("egg", 8.5, 452, 72, 1), ("egg", 8, 474, -58, 1), ("egg", 8.5, 292, 92, 1), ("egg", 8.5, 160, -70, 1), ("egg", 8, 168, 78, 1), ("egg", 8, 380, -88, 1), ("egg", 6.5, 566, -26, 1), ("egg", 6, 584, 30, 1), ("long", 6.5, -240, -24, 1), ("egg", 7.5, -308, 78, 1),
    ("egg", 6.5, 20, 34, 1), ("egg", 6.5, 14, -40, 1), ("long", 6, -520, 28, 1), ("long", 6, -590, 14, 1), ("egg", 6, -604, -36, 1), ("long", 5.5, -430, 118, 1), ("long", 5.5, -350, -150, 1), ("egg", 7.5, 534, 20, -1), ("egg", 7.5, 470, -34, -1), ("long", 7, 392, 34, -1), ("egg", 8, 196, -6, -1), ("long", 7.5, 148, 52, -1),
    ("egg", 7, 232, 60, -1), ("egg", 7, 226, -54, -1), ("long", 8, -130, -8, -1), ("egg", 7, -330, 40, -1), ("long", 6, -440, 150, -1), ("long", 6, -452, -150, -1), ("egg", 6, 610, -20, -1), ("long", 5.5, 330, -34, -1), ("long", 6, -300, -120, -1)]
BALL = {"heavy": 6.0, "ion_heavy": 6.0, "medium": 3.5, "ion": 2.7, "light": 2.2, "defence": 1.8}


def build():
    began = time.time()
    clock = lambda what: print(f"  {what}: {time.time() - began:.1f} s", flush=True)
    ship, skin = Part(), Skin()
    hull, lump, house, b = form.hull(), form.inner(), form.shell(), form.bulges()
    b["bridge"] = Body([(36, 4, 81, 9, 11, 12), (2, 4, 89, 14, 12, 14), (-34, 4, 95, 13, 10.5, 14), (-82, 4, 97, 7, 8, 12)], 34, 48, 2.1, fine=(1.6, 1.6))
    tops = list(b.values())
    under(ship, hull, BLUE * .5, 2, tops)
    plating(ship, hull, tops)
    clock("hull")
    for name, q in b.items():
        others = [hull] + ([form.housing()] if name in ("chin",) else []) + [o for k, o in b.items() if k != name]
        small = name == "bridge"
        under(ship, q, BLUE * .5, 2 if not small else 1, others)
        plating(ship, q, others, *((130, (80, 28), (30, 7)) if not small else (40, (30, 12), (10, 3))), **({} if not small else dict(seam=.24, gap=.10, lifts=(.05, .08, .12))))
        skin.hull([[tuple(v) for v in g] for g in q.rings(46 if not small else 20, 18, 1.01)])
    under(ship, house, BLUE * .5, 1, [hull] + tops)
    plating(ship, house, [hull] + tops, 120, (70, 26), (28, 7))
    for name, q in [*b.items(), ("housing", house)]:                         # a fine line where a bulge comes out of the hull, instead of torn plates
        if name == "bridge": continue
        s, e = crease(q, hull)
        ok = ~hidden([o for k, o in b.items() if k != name], (s + e) / 2, .5) & (np.abs(np.linalg.norm(e - s, axis=1) - 4) < 3.95)
        ship.rods(s[ok], e[ok], .62, BLUE * .56, 6, rough=.6, metal=.35, fine=.6)
    clock("bulges")
    h = np.round(np.arange(60) * (hull.grid.shape[1] - 1) / 60).astype(int)
    rows = np.unique(np.concatenate([[0, 2, 4, 7, 11], np.linspace(16, len(hull.grid) - 1, 34)]).astype(int))
    n = hull.normals
    rings = [hull.grid[i][h] + n[i][h] * .3 for i in rows]
    for part in wedges(rings): skin.hull(part)
    rings = [lump.grid[i][np.round(np.arange(60) * (lump.grid.shape[1] - 1) / 60).astype(int)] for i in np.linspace(len(lump.grid) * .45, len(lump.grid) - 1, 5).astype(int)]
    for part in wedges(rings): skin.hull(part)
    lining = form.shell(3.2)                                                 # the housing is a hollow shell: only its wall is solid
    cols = np.flatnonzero(house.grid[-1, :, 1] < -40); cols = cols[np.argsort(np.arctan2(house.grid[-1, cols, 0], -house.grid[-1, cols, 1]))]
    cols = cols[np.linspace(0, len(cols) - 1, 15).astype(int)]
    rows = np.unique(np.linspace(6, len(house.grid) - 1, 9).astype(int))
    for i, j in zip(rows, rows[1:]):
        for c, d in zip(cols, cols[1:]): skin.add(np.concatenate([q[[i, i, j, j], [c, d, c, d]] for q in (house.grid + house.normals * .3, lining.grid)]))
    skin.hull([[tuple(v) for v in g] for g in form.housing().rings(16, 14)[:4]])
    ground = Ground([hull, house] + tops)
    parts = {"hull": ship, "heavy": turrets.pearl(1, BALL["heavy"], 2, 1.7), "ion_heavy": turrets.pearl(2, BALL["ion_heavy"], 1, 1.5, True), "medium": turrets.pearl(3, BALL["medium"], 2, 1.6), "ion": turrets.pearl(4, BALL["ion"], 2, 1.45, True),
             "light": turrets.pearl(5, BALL["light"], 2, 1.6), "defence": turrets.pearl(6, BALL["defence"], 4, 1.4)}
    clock("turrets")
    guns, taken = [], [(np.array([4., 95., 0.]), 38, 84, 15)]                # nothing stands on the bridge

    def clear(at, front, back, r):
        """Room along the hull, from `front` metres ahead to `back` metres behind."""
        for c, a, z, q in taken:
            if at[2] + front > c[2] - z and at[2] - back < c[2] + a and np.hypot(*(at - c)[:2]) < r + q: return False
        return True

    def lay(shape, w, at, n, heading, ball=0.0):
        """Puts a pod down, or the nearest place to it where there is room. Its whole length must have room, not only its gun."""
        rows = np.array(SHAPES[shape])[:, 0] * w
        front, back = (rows[0], -rows[-1]) if not heading else (-rows[-1], rows[0])
        if not clear(at, front, back, w * 1.02): return None
        taken.append((at, front, back, w * 1.02))
        return pod(ship, skin, ground, at, n, w, shape, ball, heading)

    def seat(kind, shape, w, start, way, heading, ball):
        for go in range(140):
            r = go / 140
            move = np.array([0, 0, rng.normal(0, 34 * r)]) + (X if abs(way[1]) > .5 else Y) * rng.normal(0, 30 * r)
            h = ground.hit(start + move, way)
            if h is None or keepout(h[0], 20): continue
            feet = lay(shape, w, *h, heading, ball)
            if feet is not None: return feet
        raise AssertionError(f"no room for {kind} at {start}")
    for x, y, r, front, back, dip in ((67, 57, 11.5, -566, -694, -3), (-67, 57, 11.5, -560, -692, -3), (67, -52, 11, -572, -690, 3), (-67, -52, 11, -566, -688, 3), (192, 0, 9.5, -612, -668, 0), (-192, 0, 9.5, -612, -668, 0), (120, 37, 5, -600, -650, -2), (-122, 37, 5, -596, -648, -2)):
        fairing(ship, skin, [hull], x, y, r, front, back, dip)
        taken.append((np.array([x, y, front]), 4, 160, r))
    for kind, shape, f, x, heading in FROM_ABOVE:
        for at, up, turn in seat(kind, shape, BALL[kind] * POD[kind], np.array([x, 500., f]), -Y, heading, BALL[kind]): guns.append((kind, at, up, turn))
    for kind, shape, f, x, heading in FROM_BELOW:
        for at, up, turn in seat(kind, shape, BALL[kind] * POD[kind], np.array([x, -500., f]), Y, heading, BALL[kind]): guns.append((kind, at, up, turn))
    for kind, shape, f, y, s, heading in FROM_SIDE:
        for at, up, turn in seat(kind, shape, BALL[kind] * POD[kind], np.array([s * 600., y, f]), -X * s, heading, BALL[kind]): guns.append((kind, at, up, turn))
    clock("guns in place")
    for shape, w, f, x, s in BARE:
        for go in range(60):
            h = ground.hit(np.array([x + rng.normal(0, .3 * go), s * 500., f + rng.normal(0, .5 * go)]), -Y * s)
            if h is not None and not keepout(h[0], 14) and lay(shape, w, *h, 0) is not None: break
    done = 0                                                                 # point defence on small domes of its own, evenly all over the ship
    for f in np.linspace(600, -590, 9):
        for a in (22, 62, 118, 158) if done % 2 == 0 else (0, 40, 95, 180):
            for s in (1, -1) if a % 180 else (1,):
                if done >= 40: break
                for go in range(200):
                    h = ground.around(f + rng.normal(0, 4 + .25 * go), s * a + rng.normal(0, 2 + .06 * go))
                    if h is None or keepout(h[0], 6) or abs(h[1][2]) > .5 or not clear(h[0], 5, 5, 4.5): continue
                    x_, y_, z_ = frame(*h)
                    if sum(ground.hit(h[0] + y_ * 4, x_ * np.cos(q) + z_ * np.sin(q) + y_ * .30) is not None for q in np.arange(8) * np.pi / 4) > 2: continue   # not in a corner
                    at, n = h; taken.append((at, 5, 5, 4.5)); done += 1
                    ship.turned(at - n * .8, n, np.array([(0, 2.1), (1.0, 2.0), (1.35, 1.5), (1.5, 1.45), (1.5, 0)]) * [1, BALL["defence"]], [tones(at[None])[0], PALE, STEEL, PALE * .9], 24, rough=.52, metal=.3, fine=.6)
                    guns.append(("defence", at + n * .7, n, 0)); break
    clock("bare pods and point defence")
    # Ovals by the hundred, all lying fore and aft; the wings have more boxes, the body more ovals.
    n, at, up, size = 0, [], [], []
    while n < 900:
        h = ground.around(rng.uniform(-630, 660), rng.uniform(0, 360))
        if h is None or abs(h[1][2]) > .6 or keepout(h[0]): continue
        s = min(np.exp(rng.normal(.62, .48)), 6.5); l = rng.uniform(2.2, 4.2)
        if not clear(h[0], s * l * .75, s * l * 1.25, s): continue
        if s > 2.2: taken.append((h[0], s * l * .75, s * l * 1.25, s))
        at.append(h[0]); up.append(h[1]); size.append((s * l, s, s * rng.uniform(.35, .6))); n += 1
    eggs(ship, at, up, Z, size, tones(np.array(at)) * 1.0, 6, 12, rough=.52, metal=.28)
    fin = lambda: (rng.uniform(-630, -150), rng.choice([-1, 1]) * (rng.uniform(58, 94) if rng.random() < .6 else rng.uniform(96, 128)))
    blocks(ship, ground, 1500, fin); blocks(ship, ground, 900, lambda: (rng.uniform(-600, 650), rng.uniform(0, 360)), (.2, .45))
    clock("small things")
    allb = {"hull": hull, **b}
    for i, (name, count, u, v) in enumerate((("hull", 330, (70, 800), (.20, .34)), ("hull", 330, (70, 800), (.66, .80)), ("hull", 110, (40, 520), (.36, .46)), ("hull", 110, (40, 520), (.54, .64)), ("hull", 130, (60, 640), (.05, .18)), ("hull", 130, (60, 640), (.82, .95)),
                                             ("hull", 170, (820, 1290), (.225, .262)), ("hull", 170, (820, 1290), (.738, .775)), ("fore_s", 150, (20, 470), (.22, .47)), ("fore_p", 150, (20, 460), (.53, .78)), ("fore_s", 60, (20, 470), (.53, .78)), ("fore_p", 60, (20, 460), (.22, .47)),
                                             ("dorsal", 190, (20, 520), (.26, .44)), ("dorsal", 190, (20, 520), (.56, .74)), ("side_s", 150, (15, 350), (.14, .46)), ("side_p", 150, (15, 350), (.54, .86)), ("chin", 90, (15, 330), (.04, .26)), ("chin", 90, (15, 330), (.74, .96)),
                                             ("belly", 130, (20, 480), (.04, .26)), ("belly", 130, (20, 480), (.74, .96)))):
        q = allb[name]
        windows(ship, q, [o for k, o in allb.items() if k != name], count, (u[0], min(u[1], q.long - 8)), v, cluster=60 if name != "hull" else 90, seed=i)
    windows(ship, house, [hull] + tops, 90, (30, house.long * .9), (.05, .22), seed=30); windows(ship, house, [hull] + tops, 90, (30, house.long * .9), (.78, .95), seed=31)
    q = b["bridge"]                                                          # the bridge looks out over the bow through one long row
    for row in (13.0,):
        v = np.arange(.5 - .20, .5 + .201, .0095); at_, n_ = q.at(np.full(len(v), row), v); x_ = np.gradient(at_, axis=0); x_ /= np.linalg.norm(x_, axis=1, keepdims=True)
        h_ = np.cross(n_, x_); w_ = np.linalg.norm(np.diff(at_, axis=0), axis=1).mean() * .40
        c_ = at_ + n_ * .75
        ship.quads(np.stack([c_ - x_ * w_ - h_ * .55, c_ + x_ * w_ - h_ * .55, c_ + x_ * w_ + h_ * .55, c_ - x_ * w_ + h_ * .55], 1), rgb("#ffe2b0"), 1, outward=n_, rough=.3, glow=.9)
    for s in (-1, 1):                                                        # torpedo tubes under the bow
        for x, y in ((24, -36), (39, -28)):
            c = np.array([s * x, y, 598.0]); h = ground.hit(c + np.array([0, -60, 0.]), Y)
            c[1] = h[0][1] - .5
            ship.turned(c, Z, [(-26, 0), (-14, 3.0), (0, 3.6), (8, 3.5), (8.3, 3.1), (8.3, 2.4), (2, 2.3), (2, 0)], [tones(c[None])[0], PALE, PALE, STEEL, STEEL, DARK, DARK * .5], 28, rough=.5, metal=.35, fine=.6)
    stern(ship, skin, hull, lump); hangar(ship, skin, hull)
    clock("stern and hangar")
    if not DRAFT: openness(ship, 9, 60, grain=4.0)
    clock("openness")
    print("  guns:", {k: sum(g[0] == k for g in guns) for k in BALL}, len(guns))
    finish("mc_cruiser", {**parts, **gates()}, skin, guns)
    clock("written")
