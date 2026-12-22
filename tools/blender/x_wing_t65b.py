"""T-65B X-wing. Run by tools/blender/build.py inside Blender."""
import numpy as np
from shape import *

WHITE, RED, GREY, DARK, STEEL, BLUE = rgb("#aeaba1"), rgb("#76271e"), rgb("#84868a"), rgb("#2b2d30"), rgb("#6f7275"), rgb("#2f5fa8")
rng = np.random.default_rng(65)

# Fuselage: place along the ship, half width, top, bottom, squareness.
STATIONS = np.array([
    [7.45, .13, .08, -.10, 2.4], [7.38, .20, .13, -.15, 2.5], [7.1, .27, .18, -.21, 2.7], [6.2, .35, .25, -.28, 3.0], [4.6, .44, .34, -.37, 3.4], [3.0, .54, .43, -.45, 3.8],
    [1.6, .64, .52, -.53, 4.2], [.6, .71, .58, -.58, 4.6], [-.6, .78, .62, -.63, 5.0], [-1.6, .83, .66, -.67, 5.2], [-3.0, .85, .68, -.70, 5.2], [-4.3, .83, .66, -.68, 5.0], [-4.75, .78, .60, -.62, 4.6]])


def body(u, v):
    """u: place along the ship in metres; v: 0 to 1 round it, from the bottom over starboard."""
    s = [np.interp(-u, -STATIONS[:, 0], STATIONS[:, i]) for i in range(1, 5)]
    a = v * 2 * np.pi - np.pi / 2
    c, d = np.cos(a), np.sin(a)
    r = (np.abs(c) ** s[3] + np.abs(d) ** s[3]) ** (-1 / s[3])
    middle, half = (s[1] + s[2]) / 2, (s[1] - s[2]) / 2
    return np.stack([c * r * s[0], middle + d * r * half, u], 1)


def shade(c, spread=0.05):
    return np.clip(c * (1 + rng.normal(0, spread)), 0, 1)


def fuselage(p):
    flip = lambda u, v: body(-u, v)  # so that faces point outwards
    p.sheet(flip, 140, 72, (-7.45, 4.75), (0, 1), DARK * 1.3, lift=-0.006, rough=.7, metal=.3)
    for u0, u1, v0, v1 in plates():
        mid = -(u0 + u1) / 2
        c = WHITE
        side = abs((((v0 + v1) / 2) % 1) - .5)
        if 2.9 < mid < 3.5 or (6.55 < mid < 7.0): c = RED
        elif .06 < side < .2 and -1.2 < mid < 3.0 and rng.random() < .5: c = RED if rng.random() < .35 else WHITE * .92
        elif rng.random() < .10: c = GREY
        g, h = .006, .0022
        p.sheet(flip, max(1, int((u1 - u0) / .12)), max(1, int((v1 - v0) * 60)), (u0 + g, u1 - g), (v0 + h, v1 - h), shade(c), lift=rng.uniform(.004, .013), edge=.014, rough=rng.uniform(.45, .7), metal=.05, fine=.12)
    # Nose cap, sensor window and the launchers in the cheeks.
    p.turned(np.array([0, -.01, 7.38]), (0, 0, 1), [(0, .115), (.05, .105), (.09, .07), (.105, 0)], DARK * 1.4, 32, rough=.35, metal=.6)
    for s in (-1, 1):
        at = np.array([.47 * s, -.35, 2.2])
        p.turned(at - [0, 0, .55], (0, 0, 1), [(0, .15), (.45, .15), (.55, .135), (.55, .105), (.15, .095), (.15, 0)], [GREY, GREY, STEEL, DARK, DARK], 32, rough=.4, metal=.6)
        for i in range(6): p.box(at + [.09 * s, .16, -.35 + i * .12], (.05, .03, .05), STEEL, .006, rough=.4, metal=.7)


def plates():
    """Plates with straight seams, denser towards the back."""
    out = []
    cuts = [-7.34, -7.0, -6.55, -5.6, -4.7, -4.1, -3.5, -2.9, -2.1, -1.4, -.75, 0, .6, 1.15, 1.7, 2.2, 2.7, 3.2, 3.7, 4.2, 4.68]
    for a, b in zip(cuts, cuts[1:]):
        n = 8 if a < -4 else 12
        off = 0.5 / n
        for i in range(n):
            v0, v1 = i / n + off, (i + 1) / n + off
            if b - a > .5 and rng.random() < .35: m = a + (b - a) * rng.uniform(.3, .7); out += [(a, m, v0, v1), (m, b, v0, v1)]
            elif rng.random() < .25: m = (v0 + v1) / 2; out += [(a, b, v0, m), (a, b, m, v1)]
            else: out.append((a, b, v0, v1))
    return out


def canopy(p):
    rows = np.array([[1.05, .40, .53], [.55, .47, .82], [.0, .50, 1.05], [-.55, .50, 1.12], [-1.1, .46, 1.0], [-1.3, .43, .86]])  # place, half width, top

    def glass(u, v):
        w, top = np.interp(u, -rows[:, 0], rows[:, 1]), np.interp(u, -rows[:, 0], rows[:, 2])
        a = np.pi * v
        c, d = np.cos(a), np.sin(a)
        r = (np.abs(c) ** 3 + np.abs(d) ** 3) ** (-1 / 3)
        return np.stack([c * r * w, .45 + d * r * (top - .45), -u], 1)
    p.sheet(glass, 40, 40, (-1.05, 1.3), (0, 1), rgb("#0b1016"), rough=.06, metal=.0)
    seams = [-1.05, -.55, 0, .55, 1.1, 1.3]
    for u in seams[:-1]: p.sheet(glass, 2, 40, (u - .025, u + .03), (0, 1), GREY * 1.1, lift=.018, edge=.02, rough=.5, metal=.3)
    for v in (.02, .26, .5, .74, .98): p.sheet(glass, 40, 2, (-1.05, 1.3), (v - .017, v + .017), GREY * 1.1, lift=.018, edge=.02, rough=.5, metal=.3)
    p.sheet(glass, 10, 40, (1.08, 1.3), (0, 1), WHITE * .95, lift=.022, edge=.02, rough=.55, fine=.12)


def back(p):
    # The droid's head in its socket, and the open machinery on the spine behind it.
    at = np.array([0, .70, -1.8])
    p.turned(at - [0, .05, 0], (0, 1, 0), [(0, .34), (.07, .34), (.07, .27), (.03, .27)], GREY, 40, rough=.45, metal=.6)
    dome = [(.10 + .24 * np.sin(a), .235 * np.cos(a)) for a in np.linspace(0, np.pi / 2, 9)]
    p.turned(at, (0, 1, 0), [(0, .235), (.10, .235)] + dome[1:], [rgb("#d8dadb"), BLUE, BLUE, rgb("#d8dadb"), rgb("#d8dadb"), BLUE, rgb("#d8dadb"), rgb("#d8dadb"), rgb("#d8dadb")], 40, rough=.3, metal=.5)
    p.turned(at + [0, .2, .19], (0, .25, 1), [(0, .045), (.05, .045), (.06, .03), (.06, 0)], [DARK, DARK, rgb("#1a1a1f")], 20, rough=.15)
    k = 420
    x, z = rng.uniform(-.55, .55, k), rng.uniform(-4.55, -2.25, k)
    h = np.stack([rng.uniform(.015, .10, k), rng.uniform(.02, .10, k) * (1.2 - np.abs(x)), rng.uniform(.02, .16, k)], 1)
    tone = rng.uniform(.5, 1.1, (k, 1)) * np.where(rng.random((k, 1)) < .3, WHITE, STEEL)
    p.boxes(np.stack([x, .64 + h[:, 1], z], 1), h, (1, 0, 0), (0, 1, 0), (0, 0, 1), tone, .35, rough=.5, metal=.55)
    for x in (-.32, -.12, .15, .36): p.turned(np.array([x, .76, -4.5]), (0, 0, 1), [(0, .028), (2.2, .028)], STEEL * .9, 12, rough=.35, metal=.8)
    # The flat stern: vents and ports.
    p.box((0, 0, -4.77), (1.3, 1.0, .06), STEEL, .02, rough=.5, metal=.6)
    for y in np.linspace(-.4, .4, 9): p.box((0, y, -4.82), (1.0, .045, .06), DARK, .01, rough=.6, metal=.5)
    for x in (-.55, .55):
        for y in (-.35, 0, .35): p.turned(np.array([x, y, -4.78]), (0, 0, -1), [(0, .07), (.09, .06), (.09, .04), (.02, .035), (.02, 0)], DARK * 1.5, 20, rough=.4, metal=.7)


SLOPE = np.radians(19)


def wing_point(s, t, top):
    """s: 0 root to 1 tip, t: 0 front to 1 back, top: 1 upper face, -1 lower."""
    x = .72 + s * 4.52
    front, rear = -1.25 - s * .75, -4.55 + s * .2
    z = front + (rear - front) * t
    thick = (.095 - .05 * s) * np.minimum(1, np.minimum(t, 1 - t) * 9 + .25)
    y = .13 + (x - .72) * np.tan(SLOPE) + top * thick
    return np.stack([x, y, z], 1)


def wing(p):
    for top in (1, -1):
        at = (lambda s, t: wing_point(s, t, 1)) if top > 0 else (lambda s, t: wing_point(1 - s, t, -1))
        p.sheet(at, 30, 30, (0, 1), (0, 1), DARK * 1.4, lift=-.004, rough=.7, metal=.3)
        bands = [(0, .64), (.64, .69), (.70, .82), (.82, 1)] if top > 0 else [(0, .18), (.18, .30), (.31, .36), (.36, 1)]
        for s0, s1, t0, t1 in np.concatenate([rects(rng, a, b, 0, 1, .22, .07, .3) for a, b in bands]):
            mid = (s0 + s1) / 2 if top > 0 else 1 - (s0 + s1) / 2
            c = RED if .64 < mid < .69 or .70 < mid < .82 else GREY if rng.random() < .12 else WHITE
            p.sheet(at, max(1, int((s1 - s0) * 14)), max(1, int((t1 - t0) * 24)), (s0 + .0016, s1 - .0016), (t0 + .0022, t1 - .0022), shade(c), lift=rng.uniform(.003, .010), edge=.012, rough=rng.uniform(.45, .7), metal=.05, fine=.12)
    for t in (0, 1): p.quads(np.stack([np.stack([wing_point(np.array([a]), np.array([t]), 1)[0], wing_point(np.array([b]), np.array([t]), 1)[0], wing_point(np.array([b]), np.array([t]), -1)[0], wing_point(np.array([a]), np.array([t]), -1)[0]]) for a, b in zip(np.linspace(0, 1, 13)[:-1], np.linspace(0, 1, 13)[1:])]), GREY, .9, outward=np.array([[0, 0, 1 - 2 * t]]), rough=.5, metal=.3)
    # Pipes, heat sinks and boxes in a strip beside the engine.
    n = 130
    s, t = rng.uniform(.20, .36, n), rng.uniform(.18, .9, n)
    at = wing_point(s, t, 1)
    h = np.stack([rng.uniform(.02, .09, n), rng.uniform(.012, .05, n), rng.uniform(.03, .14, n)], 1)
    ux, uy = np.array([np.cos(SLOPE), np.sin(SLOPE), 0]), np.array([-np.sin(SLOPE), np.cos(SLOPE), 0])
    p.boxes(at + uy * h[:, 1:2], h, ux, uy, (0, 0, 1), rng.uniform(.6, 1.1, (n, 1)) * np.where(rng.random((n, 1)) < .4, WHITE, STEEL), .4, rough=.5, metal=.5)
    for s in (.40, .425, .45): p.turned(wing_point(np.array([s]), np.array([.12]), 1)[0] + uy * .018, (0, 0, -1), [(0, .016), (2.35, .016)], STEEL, 10, rough=.35, metal=.8)


def engine(p):
    c = np.array([1.15, .72, 0])
    ring = lambda z, prof, col, n=48, **k: p.turned(c + [0, 0, z], (0, 0, -1), prof, col, n, **k)
    ring(-1.45, [(0, .41), (-.05, .44), (0, .485), (.10, .50), (.55, .50), (.60, .47)], [GREY, WHITE, WHITE, RED, GREY], 56, rough=.45, metal=.35, fine=.12)
    ring(-1.45, [(0, .41), (.16, .38), (.50, .37)], DARK, 48, rough=.5, metal=.6)
    ring(-1.72, [(0, .37), (.02, .10), (-.16, .02)], [DARK * .8, STEEL], 48, rough=.4, metal=.8)
    for a in np.arange(24) * 2 * np.pi / 24:  # fan blades
        d, e = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0])
        q = c + [0, 0, -1.68]
        p.quads(np.array([[q + d * .09 - e * .01, q + d * .36 - e * .035, q + d * .36 + e * .035 - [0, 0, .06], q + d * .09 + e * .02 - [0, 0, .06]]]), STEEL * 1.1, .7, outward=np.array([[0, 0, 1.0]]), rough=.35, metal=.8)
    ring(-2.05, [(0, .47), (.03, .43), (1.25, .43), (1.30, .455), (1.42, .455), (1.47, .42), (2.0, .39), (2.05, .36)], [STEEL, WHITE, GREY, STEEL, STEEL, GREY, STEEL], 56, rough=.45, metal=.45, fine=.12)
    for i in range(14):  # cooling fins round the barrel
        a = i / 14 * 2 * np.pi
        d, e = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0])
        p.boxes((c + d * .44 + [0, 0, -2.72])[None], [[.03 if i % 3 else .07, .022, .52 if i % 2 else .34]], e, d, (0, 0, 1), WHITE * .9 if i % 3 else STEEL, .5, rough=.5, metal=.4)
    ring(-4.05, [(0, .37), (.10, .39), (.16, .39), (.20, .33), (.48, .30), (.55, .325), (.58, .325), (.58, .285), (.30, .27), (.12, .22), (.12, 0)], [STEEL, STEEL, DARK, STEEL * .8, STEEL, STEEL, DARK, DARK, DARK * .7, rgb("#5a2418")], 56, rough=.35, metal=.85)
    for i in range(18):
        a = i / 18 * 2 * np.pi
        d, e = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0])
        p.boxes((c + d * .33 + [0, 0, -4.40])[None], [[.018, .02, .14]], e, d, (0, 0, 1), DARK * 1.4, .5, rough=.4, metal=.8)


def cannon(p):
    c = np.array([5.3, 1.9, 0])
    line = lambda z, prof, col, n=24, **k: p.turned(c + [0, 0, z], (0, 0, 1), prof, col, n, **k)
    line(-4.45, [(0, 0), (0, .10), (.08, .14), (.9, .14), (.95, .165), (1.25, .165), (1.3, .14), (2.1, .14), (2.2, .105), (2.75, .105), (2.8, .075), (3.3, .07)],
         [DARK, STEEL, WHITE, STEEL, RED, STEEL, WHITE, STEEL, GREY, STEEL, STEEL], 32, rough=.45, metal=.5, fine=.1)
    line(-1.2, [(0, .055), (1.95, .042)], STEEL, 20, rough=.3, metal=.85)
    for z in np.linspace(-1.05, .45, 9): line(z, [(0, .05), (.01, .066), (.04, .066), (.05, .05)], DARK * 1.5, 20, rough=.4, metal=.8)
    line(.72, [(0, .045), (.03, .13), (.06, .135), (.05, .05)], [STEEL, GREY, STEEL], 28, rough=.35, metal=.8)
    line(.78, [(0, .038), (.45, .034), (.48, .052), (.60, .048), (.62, .03), (.50, .02), (.50, 0)], [STEEL, STEEL, GREY, DARK, DARK, DARK], 24, rough=.3, metal=.85)
    p.box((5.22, 1.78, -2.9), (.10, .22, 1.7), WHITE * .9, .02, rough=.5, metal=.2)
    for z in np.linspace(-3.9, -2.2, 12): p.box((5.42, 1.9, z), (.06, .09, .07), STEEL, .012, rough=.4, metal=.7)


def build():
    ship, corner = Part(), Part()
    fuselage(ship); canopy(ship); back(ship)
    wing(corner); engine(corner); cannon(corner)
    for x in (1, -1):
        for y in (1, -1): ship.merge(corner, flip=(x, y, 1))
    openness(ship)
    save("x_wing_t65b", {"hull": ship})

    skin = Skin()
    round8 = np.arange(8) / 8 + 1 / 16
    skin.hull([body(np.full(8, z), round8) for z in (7.45, 6.2, 3.0, .6, -1.6, -4.75)])
    skin.hull([[(.4, .5, .9), (-.4, .5, .9), (-.2, .55, .9), (.2, .55, .9)], [(.5, .5, 0), (-.5, .5, 0), (-.35, 1.05, 0), (.35, 1.05, 0)], [(.5, .5, -1.3), (-.5, .5, -1.3), (-.35, .95, -1.3), (.35, .95, -1.3)]])
    for x in (1, -1):
        for y in (1, -1):
            f = np.array([x, y, 1])
            w = lambda s: [(q * f).tolist() for q in np.concatenate([wing_point(np.array([s, s]), np.array([.12, .88]), 1), wing_point(np.array([s, s]), np.array([.88, .12]), -1)])]
            skin.hull([w(0.), w(1.)])
            tube = lambda c, r, z: [((np.array(c) + [r * np.cos(a), r * np.sin(a), z]) * f).tolist() for a in np.arange(6) * np.pi / 3]
            skin.hull([tube([1.15, .72, 0], .46, -1.45), tube([1.15, .72, 0], .36, -4.6)])
            skin.hull([tube([5.3, 1.9, 0], .13, -4.4), tube([5.3, 1.9, 0], .05, 1.35)])
    skin.save("x_wing_t65b")
