"""Mon Calamari star cruiser, 1,400 m. Built by tools/models.ps1. A design of our own in the manner of the late war's cruisers: see its page for the sources."""
import os, time
import numpy as np
from shape import *
from kit import clutter, lamps, nozzle, unit
from smooth import Body, Ground, clad, eggs, hidden, patches, under
import turrets
from solid import Skin

BLUE, PALE, WARM, STEEL, DARK = rgb("#65737f"), rgb("#87919a"), rgb("#756c62"), rgb("#565f67"), rgb("#23282d")
WHITE = rgb("#eaf4ff")
rng = np.random.default_rng(1400)
STERN = -652.0


def waves(p, seed, size):
    """Slow, uneven shading by place, about -1 to 1."""
    r = np.random.default_rng(seed)
    out = 0
    for i in range(5):
        w = r.normal(size=3); w = w / np.linalg.norm(w) / size * r.uniform(.6, 1.9)
        out = out + np.sin(p @ w * 2 * np.pi + r.uniform(0, 6.3))
    return out / 3


def tones(p):
    a, b = np.clip(waves(p, 1, 260) * .5 + .45, 0, 1)[:, None], np.clip(waves(p, 2, 210) * .9 - .25, 0, 1)[:, None]
    c = BLUE * (1 - a) + PALE * a
    c = c * (1 - b * .7) + WARM * b * .7
    k = 1 + rng.normal(0, .045, (len(p), 1))
    odd = rng.random(len(p)); k[odd < .07] *= .80; k[odd > .95] *= 1.10
    return np.clip(c * k, 0, 1)


def weather(p):
    """Streaks that run aft, and grime in patches."""
    s = np.sin(p[..., 0] * .31 + p[..., 1] * .23 + 2 * np.sin(p[..., 2] * .012)) * np.sin(p[..., 0] * .11 - p[..., 1] * .17 + p[..., 2] * .006 + 1)
    return 1 + .07 * s + .05 * waves(p, 7, 70)


def drop(front, back, right, up, wide, high, deep, nose, tail, **k):
    """A blister: a smooth bulge, blunt in front and long behind."""
    return Body([(front, right, up, wide, high, deep), ((front + back) / 2, right, up, wide, high, deep), (back, right, up, wide, high, deep)], nose, tail, 2.1, tail=1.15, **k)


def bodies():
    b = {}
    b["hull"] = Body([(720, 0, -36, 50, 34, 35), (640, 0, -28, 73, 50, 52), (520, 0, -17, 95, 63, 66), (380, 0, -8, 108, 72, 76), (230, 0, -3, 110, 74, 80), (80, 0, 0, 109, 76, 82),
                      (-80, 0, 0, 119, 84, 86), (-260, 0, 0, 138, 92, 84), (-440, 0, 0, 150, 88, 72), (-600, 0, 0, 148, 72, 58), (STERN, 0, 0, 142, 64, 53)], 120, 0, 2.25)
    b["wings"] = Body([(110, 0, -4, 122, 32, 34), (-60, 0, -4, 172, 42, 40), (-220, 0, -4, 232, 48, 43), (-400, 0, -3, 272, 48, 42), (-540, 0, -2, 283, 44, 39), (STERN, 0, -2, 266, 38, 34)], 330, 0, 2.15)
    b["fore_s"] = drop(535, 170, 46, 30, 42, 54, 40, 120, 260)
    b["fore_p"] = drop(505, 150, -48, 30, 40, 50, 40, 110, 260)
    b["dorsal"] = drop(95, -500, 4, 52, 84, 80, 50, 170, 390)
    b["dorsal_p"] = drop(-150, -450, -84, 58, 34, 46, 30, 90, 210)
    b["dorsal_s"] = drop(-240, -520, 96, 54, 30, 36, 30, 80, 200)
    b["side_s"] = drop(290, -70, 98, 2, 36, 42, 42, 110, 230)
    b["side_p"] = drop(330, -10, -98, -2, 34, 40, 44, 110, 230)
    b["chin"] = drop(480, 205, 0, -52, 62, 40, 60, 120, 150)
    b["belly"] = drop(78, -450, 0, -54, 92, 40, 96, 130, 330)
    b["bridge"] = drop(0, -112, 10, 126, 25, 25, 20, 34, 70)
    return b


def frame(at, n):
    z = unit(np.array([0, 0, 1.0]) - n * n[2])
    return np.cross(n, z), n, z


def pod(p, skin, others, at, n, r, gun=True, long=7.0, solid=True):
    """A streamlined housing that lies along the hull. With a gun its front is a low round deck, and the hump behind it holds magazine and machinery."""
    x, y, z = frame(at, n)
    w = r * 1.22
    if gun:
        rows = [(1.45, .45, w), (.6, .5, w), (-1.0, .5, w), (-2.0, 1.25, w * .98), (-3.2, 1.35, w * .86), (-4.6, .95, w * .62), (1.45 - long, .3, w * .3)]
    else:
        rows = [(long * .3, .8, w * .9), (long * .1, 1.0, w), (-long * .2, .95, w * .92), (-long * .7, .5, w * .5)]
    b = Body([(f * r, 0, 0, a, h * r, r * 1.3) for f, h, a in rows], r * 1.5, r * 2.6, 2.5, (at, x, y, z), fine=(max(1.2, r * .28), max(1.2, r * .28)))
    under(p, b, STEEL * .7, 1, sink=r * .04, fine=.6)
    tone = lambda q: np.broadcast_to(PALE * .97, (len(q), 3)) * (1 + rng.normal(0, .04, (len(q), 1)))
    clad(p, rng, b, tone, r * 1.5, r * .55, (.03 * r, .05 * r), max(.15, r * .05), others, r * 2.2, weather, bend=r * .45, drop=r * .06, rough=.55, metal=.25, fine=.7)
    if solid: skin.hull([[tuple(v) for v in q] for q in b.rings(r * 1.4, 8, 1.03)])
    if gun:
        c = at + y * r * .46
        p.turned(c, y, np.array([(0, 1.2), (.05, 1.17), (.07, 1.1), (.05, 1.06), (.05, 0)]) * r, [STEEL, PALE, DARK, STEEL], 32, rough=.5, metal=.4, fine=.4)
        return c + y * r * .05
    return b


def slot(p, at, n, w, h, tone):
    """A sunken place full of machinery, with a rounded frame."""
    x, y, z = frame(at, n)
    a = np.arange(16) * np.pi / 8
    ring = lambda k: np.stack([np.sign(np.cos(a)) * np.abs(np.cos(a)) ** .5 * (w - k), np.sign(np.sin(a)) * np.abs(np.sin(a)) ** .5 * (h - k)], 1)
    at3 = lambda q, up: at + q[:, :1] * x + q[:, 1:] * z + y * up
    o, i = ring(0), ring(1.3)
    p.plates([at3(i, 0)], y, 1.0, DARK, rough=.8, metal=.3, fine=.4)
    for q0, q1, u0, u1, c, away in ((o, i, 1.9, 2.3, tone * 1.05, None), (o, o, -1.5, 1.9, tone * .8, 1), (i, i, .9, 2.3, tone * .4, -1)):
        r0, r1 = np.roll(q0, -1, 0), np.roll(q1, -1, 0)
        q = np.stack([at3(q0, u0), at3(r0, u0), at3(r1, u1), at3(q1, u1)], 1)
        p.quads(q, c, .8, outward=np.broadcast_to(y, (16, 3)) if away is None else (q.mean(1) - at) * away, rough=.55, metal=.3, fine=.5)
    k = int(w * h / 7)
    q = rng.uniform(-.8, .8, (k, 2)) * [w - 1.5, h - 1.5]
    clutter(p, rng, at3(q, 1.0), x, y, z, np.exp(rng.normal(-.1, .4, (k, 2))) * 1.1, rng.uniform(.5, 1.5, k), STEEL, longest=min(w, h) * .6)


def lights(p, body, others, u0, u1, v, rows=1, share=.6, size=.48):
    """Rows of small windows along a body, in runs. v: turns from the keel."""
    girth = body.girth.max()
    for r in range(rows):
        u = np.arange(u0, u1, size * 4.2)
        keep = (np.sin(u * .083 + r * 2.1 + v * 40) + np.sin(u * .031 + v * 17) > .55 - share) & (rng.random(len(u)) < .85)
        u = u[keep]
        at, n = body.at(u, np.full(len(u), v + r * 4.4 / girth))
        ok = ~hidden(others, at, -2.0)
        at, n = at[ok], n[ok]
        if not len(at): continue
        z = np.array([0, 0, 1.0]) - n * n[:, 2:]
        z /= np.linalg.norm(z, axis=1, keepdims=True)
        lamps(p, rng, at + n * 1.25, z, n, np.cross(z, n), size, size * .75, glow=.95, warm=.25)


def stern(p, skin):
    """The cut-off stern: a dark bay full of machinery behind a rim, and nine engines in a row."""
    a = np.linspace(-1, 1, 60)
    # The back wall, closed by strips from port to starboard; the plates of the hull stand out past it as a rim.
    f = STERN + 9
    for half, top, low, sq in ((264, 36, 32, 2.15), (140, 62, 51, 2.25)):
        x = a * half
        h = (1 - np.abs(a) ** sq) ** (1 / sq)
        q = np.stack([np.stack([x[:-1], -low * h[:-1], np.full(59, f)], 1), np.stack([x[1:], -low * h[1:], np.full(59, f)], 1), np.stack([x[1:], top * h[1:], np.full(59, f)], 1), np.stack([x[:-1], top * h[:-1], np.full(59, f)], 1)], 1)
        p.quads(q, DARK * 1.2, .45, outward=np.array([[0, 0, -1.0]]), rough=.75, metal=.4, fine=1)
    k = 2600
    x, y = rng.uniform(-255, 255, k), rng.uniform(-50, 60, k)
    ok = ((np.abs(x) / 255) ** 2.15 + (np.abs(y) / np.where(y > 0, 33, 29)) ** 2.15 < 1) | ((np.abs(x) / 134) ** 2.25 + (np.abs(y) / np.where(y > 0, 57, 47)) ** 2.25 < 1)
    x, y = x[ok], y[ok]
    clutter(p, rng, np.stack([x, y, np.full(len(x), f)], 1), (1, 0, 0), (0, 0, -1), (0, 1, 0), np.exp(rng.normal(.35, .5, (len(x), 2))), rng.uniform(1, 6, len(x)), STEEL * .8, longest=9)
    for x, r, long in ((0, 45, 30), (110, 34, 28), (-110, 34, 28), (199, 23, 24), (-199, 23, 24), (62, 9, 16), (-62, 9, 16), (160, 8, 15), (-160, 8, 15)):
        at = np.array([x, 1.0 if abs(x) < 150 else 0.0, STERN + 4.0])
        nozzle(p, at, r, long, STEEL * 1.05, DARK, hot="#bfe2ff", segments=64 if r > 20 else 28, fins=int(r))
        n = 3 if r > 20 else 1
        for i in range(n):   # the rings that show between bay and nozzle
            p.turned(at + [0, 0, 1.5 - i * 3.5], (0, 0, -1), [(0, r * (1.24 - i * .05)), (2.0, r * (1.22 - i * .05)), (2.4, r * (1.12 - i * .05)), (2.4, r)], [STEEL, PALE * .9, DARK], 64 if r > 20 else 28, rough=.45, metal=.55, fine=.6)
        ring = lambda z, q: [(at[0] + q * np.cos(w), at[1] + q * np.sin(w), at[2] + z) for w in np.arange(16) * np.pi / 8]
        skin.hull([ring(4, r * 1.12), ring(-long, r * .98)])


def hangar(p, skin):
    """The bay between the two bulges of the belly, lit blue and white from inside."""
    x0, y0, f0, f1 = 40.0, -83.0, 92.0, 188.0
    p.quads([[(-x0, y0 - 3, f0), (x0, y0 - 3, f0), (x0, y0 - 3, f1), (-x0, y0 - 3, f1)]], rgb("#9ccbff"), 1, outward=np.array([[0, -1.0, 0]]), rough=.5, glow=.55)
    for c, h in (((-x0 - 5, y0 - 1, 140), (7, 11, 54)), ((x0 + 5, y0 - 1, 140), (7, 11, 54)), ((0, y0 - 1, f0 - 5), (46, 11, 7)), ((0, y0 - 1, f1 + 5), (46, 11, 7))):
        p.box(c, np.array(h) * 2, PALE * .95, 3, rough=.55, metal=.25, fine=1)
        skin.add([np.array(c) + np.array(h) * [a, b, d] for a in (-1, 1) for b in (-1, 1) for d in (-1, 1)])
    for f in np.linspace(f0 + 16, f1 - 16, 4):      # beams with lamps across the opening
        p.boxes([(0, y0 - 6, f)], [[x0, 1.6, .9]], (1, 0, 0), (0, -1, 0), (0, 0, 1), STEEL, .6, rough=.5, metal=.5, fine=.4)
        x = np.linspace(-x0 + 4, x0 - 4, 14)
        lamps(p, rng, np.stack([x, np.full(14, y0 - 7.7), np.full(14, f)], 1), (1, 0, 0), (0, -1, 0), (0, 0, 1), .8, .4, glow=1, warm=0)
    for s in (-1, 1):
        for f in np.linspace(f0, f1, 13): p.boxes([(s * (x0 - 2.4), y0 - 7.5, f)], [[.7, 4.5, 1.2]], (1, 0, 0), (0, 1, 0), (0, 0, 1), STEEL * .9, .6, rough=.5, metal=.4, fine=.4)


def build():
    began = time.time()
    clock = lambda what: print(f"  {what}: {time.time() - began:.1f} s", flush=True)
    ship, skin = Part(), Skin()
    b = bodies()
    big = list(b.values())
    for name, q in b.items():
        others = [o for k, o in b.items() if k != name]
        under(ship, q, BLUE * .5, 2, others)
        small = name in ("bridge", "dorsal_p", "dorsal_s")
        r = clad(ship, rng, q, tones, 46 if not small else 22, 8.5 if not small else 5, (.18, .26, .38, .6), .30 if not small else .22, others, 105 if not small else 45, weather, slim=1.8, rough=.58, metal=.22, fine=1.0)
        # A second, smaller layer on some of the plates: access covers and repairs.
        some = r[rng.random(len(r)) < .22]
        c, h = (some[:, 0:1] + some[:, 1:2]) / 2, (some[:, 1:2] - some[:, 0:1]) / 2
        d, w = (some[:, 2:3] + some[:, 3:4]) / 2, (some[:, 3:4] - some[:, 2:3]) / 2
        s = rng.uniform(.3, .75, (len(some), 2)) if len(some) else np.zeros((0, 2))
        some = np.hstack([c - h * s[:, :1], c + h * s[:, :1], d - w * s[:, 1:], d + w * s[:, 1:]])
        at, _ = q.at(c, d)
        ok = ~hidden(others, at[:, 0], -1.0)
        patches(ship, q, some[ok], tones(at[ok, 0]), .95, weather, rough=.55, metal=.25, fine=.8)
        skin.hull([[tuple(v) for v in g] for g in q.rings(58 if not small else 30, 16, 1.012)])
    clock("skin")
    ground = Ground(big)
    parts = {"hull": ship, "heavy": turrets.shell(1, 12.5, 2, 1.7), "ion_heavy": turrets.shell(2, 11.5, 1, 1.6, True), "medium": turrets.shell(3, 8.0, 2, 1.6),
             "ion": turrets.shell(4, 6.5, 2, 1.45, True), "light": turrets.shell(5, 5.0, 2, 1.6), "defence": turrets.shell(6, 3.2, 4, 1.35)}
    clock("turrets")
    foot = {"heavy": 12.5, "ion_heavy": 11.5, "medium": 8.0, "ion": 6.5, "light": 5.0, "defence": 3.2}
    guns, taken = [], []

    def clear(at, front, back, r):
        """Room along the hull, from `front` metres ahead to `back` metres behind."""
        for c, a, z, q in taken:
            if at[2] + front > c[2] - z and at[2] - back < c[2] + a and np.hypot(*(at - c)[:2]) < r + q: return False
        return True

    def spot(f, angle, r, front, back, centre):
        for go in range(260):
            wander = go / 260
            g, w = f + rng.normal(0, 8 + 90 * wander), angle + rng.normal(0, 3 + 26 * wander)
            if g + front > 640 or g - back < STERN + 14: continue
            h = ground.around(g, w, centre)
            if h is None or abs(h[1][2]) > .30: continue
            at, n = h
            x, y, z = frame(at, n)
            ahead, behind = ground.hit(at + z * r + y * 60, -y), ground.hit(at - z * r * 2 + y * 60, -y)
            if ahead is None or behind is None or abs((ahead[0] - at) @ y) > r * .5 or abs((behind[0] - at) @ y) > r * .8: continue
            if any(abs((q[0] - at) @ y) > r * .75 for q in (ground.hit(at + s * x * r * 1.2 + y * 60, -y) for s in (-1, 1)) if q is not None): continue
            if at[1] < -60 and 70 < g < 210 and abs(at[0]) < 60: continue       # the hangar
            if not clear(at, front, back, r * 1.3): continue
            taken.append((at, front, back, r * 1.3))
            return at, n
        return None

    def arm(kind, places):
        r = foot[kind]
        for f, angle, height in places:
            for s in (1, -1):
                h = spot(f + s * 9, s * angle, r, r * 1.5, r * 5.6, (0, height))
                assert h is not None, (kind, f, angle)
                guns.append((kind, pod(ship, skin, big, *h, r), h[1], 0))
    # Long fairings that run out over the stern, above and below the engines.
    for x, y, r, front in ((56, 66, 15, -450), (-58, 66, 15, -430), (150, 40, 13, -470), (-150, 40, 13, -480), (226, 26, 10, -510), (-226, 26, 10, -500), (62, -56, 14, -470), (-62, -56, 14, -455), (152, -37, 12, -480), (-152, -37, 12, -470)):
        taken.append((np.array([x, y, front]), 0, 300, r * 1.5))
        q = Body([(front, x, y - 6, r * .8, r * .8, r * .8), (front - 90, x, y, r, r, r), (-640, x, y, r * .95, r * .95, r * .95), (-676, x, y, r * .6, r * .6, r * .6)], 60, 34, 2.1)
        under(ship, q, BLUE * .42, 1, big, .3)
        clad(ship, rng, q, tones, 16, 5, (.2, .3, .45), .4, big, 40, weather, bend=5, rough=.55, metal=.25, fine=.8)
        skin.hull([[tuple(v) for v in g] for g in q.rings(45, 10, 1.03)])
    arm("heavy", [(300, 62, 0), (90, 48, 0), (-150, 58, 0), (-360, 66, 0), (-520, 60, 0), (330, 118, 0), (-120, 128, 0), (-380, 120, 0)])
    arm("ion_heavy", [(430, 78, 0), (-60, 24, 30), (-250, 76, 0), (-300, 158, -30)])
    arm("medium", [(560, 45, 0), (420, 34, 0), (200, 80, 0), (20, 70, 0), (-60, 40, 20), (-300, 22, 40), (-470, 80, 0), (470, 120, 0), (30, 128, 0), (-240, 112, 0), (-500, 115, 0)])
    arm("ion", [(520, 80, 0), (250, 40, 0), (-10, 88, 0), (-420, 44, 0), (-560, 82, 0), (380, 145, 0), (-60, 150, -30), (-460, 140, 0), (160, 105, 0)])
    arm("light", [(600, 90, 0), (350, 86, 0), (130, 60, 0), (-100, 84, 0), (-200, 30, 40), (-430, 62, 0), (-590, 55, 0), (580, 140, 0), (240, 112, 0), (-180, 122, 0), (-330, 100, 0), (-570, 125, 0)])
    arm("defence", [(500, 20, 0), (400, 60, 0), (180, 25, 0), (40, 30, 0), (-130, 15, 60), (-340, 45, 0), (-480, 25, 0), (-610, 84, 0), (440, 165, -20), (-20, 165, -40), (-200, 168, -40), (-400, 168, -20), (-540, 160, 0), (90, 92, 0)])
    clock("guns in place")
    # Housings without guns: tanks, sensors and stores, a different set on each side.
    for f, angle, r, long in ((610, 60, 5, 11), (540, -65, 8, 9), (455, 95, 7, 11), (360, -100, 9, 10), (250, 95, 7, 12), (140, -85, 8, 10), (60, 108, 9, 9), (-90, 100, 10, 10), (-90, -98, 9, 11), (-200, 90, 11, 9),
                              (-210, -88, 9, 10), (-330, 84, 9, 10), (-330, -80, 12, 8), (-460, 92, 9, 9), (-470, -94, 10, 9), (-130, 8, 9, 10), (-340, -10, 8, 10), (430, 172, 7, 9), (-150, 178, 12, 9), (-300, -172, 9, 9), (300, 8, 6, 12), (590, 175, 6, 10)):
        h = spot(f, angle, r, r * long * .3, r * long * .7, (0, 0))
        if h is not None: pod(ship, skin, big, *h, r, False, long)
    # Ovals by the hundred, all lying fore and aft.
    n, at, up, size = 0, [], [], []
    while n < 1500:
        h = ground.around(rng.uniform(-630, 650), rng.uniform(0, 360), (0, 0))
        if h is None or abs(h[1][2]) > .6: continue
        s = np.exp(rng.normal(.75, .5))
        s = min(s, 7)
        if h[0][1] < -60 and 78 < h[0][2] < 202 and abs(h[0][0]) < 60: continue
        if not clear(h[0], s * 3, s * 4, s): continue
        if s > 3: taken.append((h[0], s * 3, s * 4, s))
        at.append(h[0]); up.append(h[1]); size.append((s * rng.uniform(1.8, 3.4), s, s * rng.uniform(.5, .9))); n += 1
    eggs(ship, at, up, (0, 0, 1.0), size, tones(np.array(at)) * 1.03)
    done = 0
    for _ in range(900):
        if done >= 46: break
        h = ground.around(rng.uniform(-600, 560), rng.uniform(0, 360), (0, 0))
        w, l = rng.uniform(5, 9), rng.uniform(9, 20)
        if h is None or abs(h[1][2]) > .2 or not clear(h[0], l + 3, l + 3, w + 2): continue
        if h[0][1] < -60 and 60 < h[0][2] < 220 and abs(h[0][0]) < 70: continue
        x, y, z = frame(*h)
        around = [ground.hit(h[0] + x * a * w + z * c * l + y * 40, -y) for a in (-1, 1) for c in (-1, 1)]
        if any(q is None or abs((q[0] - h[0]) @ y) > 1.6 for q in around): continue
        slot(ship, h[0] + y * .4, y, w, l, PALE); taken.append((h[0], l + 3, l + 3, w + 2)); done += 1
    for name, v, rows, u0, u1 in (("hull", .20, 3, 60, 900), ("hull", .78, 3, 60, 900), ("hull", .30, 2, 120, 700), ("hull", .69, 2, 120, 700), ("hull", .12, 2, 100, 600), ("hull", .87, 2, 90, 560), ("wings", .235, 2, 200, 900), ("wings", .755, 2, 200, 900),
                                  ("fore_s", .38, 2, 40, 330), ("fore_p", .62, 2, 40, 320), ("dorsal", .33, 3, 60, 520), ("dorsal", .66, 3, 60, 520), ("dorsal", .42, 1, 80, 420), ("dorsal", .58, 1, 80, 420), ("belly", .13, 2, 40, 460), ("belly", .87, 2, 40, 460),
                                  ("chin", .13, 2, 30, 260), ("chin", .87, 2, 30, 260), ("side_s", .25, 3, 40, 320), ("side_p", .75, 3, 40, 320), ("dorsal_p", .7, 2, 30, 270), ("dorsal_s", .3, 2, 30, 260)):
        lights(ship, b[name], [o for k, o in b.items() if k != name], u0, min(u1, b[name].long - 20), v, rows)
    for v in (.36, .39, .61, .64): lights(ship, b["bridge"], [], 6, 70, v, 1, 2.0, .7)      # the bridge has its windows in front
    stern(ship, skin); hangar(ship, skin)
    clock("details")
    if not os.environ.get("SSG_DRAFT"): openness(ship, 9, 70, grain=6.0)      # SSG_DRAFT=1 leaves the slowest step out while the shape is being worked on
    clock("openness")
    print("  guns:", {k: sum(g[0] == k for g in guns) for k in foot}, "slots", done)
    finish("mc_cruiser", parts, skin, guns)
