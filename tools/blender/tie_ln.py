"""TIE fighter. Run by tools/blender/build.py inside Blender."""
import numpy as np
from shape import *

GREY, LIGHT, DARK, CELL, STEEL = rgb("#7e868c"), rgb("#98a0a5"), rgb("#2a2d31"), rgb("#1a1e27"), rgb("#62686d")
rng = np.random.default_rng(7)
R = 1.6


def ball(u, v):
    """u: 0 front pole to 1 back pole, v: round the forward axis."""
    a, b = u * np.pi, v * 2 * np.pi
    return np.stack([R * np.sin(a) * np.cos(b), R * np.sin(a) * np.sin(b), .1 + R * .98 * np.cos(a)], 1)


def cockpit(p):
    p.sheet(ball, 60, 72, (.17, .995), (0, 1), DARK * 1.3, lift=-.01, rough=.7, metal=.4)
    rows = [.205, .30, .40, .5, .6, .70, .80, .90, .97]
    for a, b in zip(rows, rows[1:]):
        n = 16 if .28 < a < .75 else 8
        for i in range(n):
            parts = [(i / n, (i + 1) / n)] if rng.random() < .6 else [(i / n, (i + .5) / n), ((i + .5) / n, (i + 1) / n)]
            for c, d in parts:
                tone = np.clip((LIGHT if rng.random() < .15 else GREY) * rng.normal(1, .05), 0, 1)
                p.sheet(ball, 5, max(3, int((d - c) * 60)), (a + .002, b - .002), (c + .0012, d - .0012), tone, lift=rng.uniform(.006, .018), edge=.022, rough=rng.uniform(.4, .6), metal=.25, fine=.14)
    # The round window: a rim, eight bars and a hub, with dark glass behind.
    at = np.array([0, 0, .1])
    p.turned(at, (0, 0, 1), [(1.30, .98), (1.34, 1.04), (1.44, 1.02), (1.50, .90), (1.46, .86), (1.36, .86)], [GREY, LIGHT, LIGHT, STEEL, DARK], 64, rough=.4, metal=.4)
    p.turned(at, (0, 0, 1), [(1.38, .87), (1.47, .6), (1.52, .3), (1.535, 0)], rgb("#0a0d12"), 64, rough=.05)
    p.turned(at, (0, 0, 1), [(1.50, .36), (1.57, .34), (1.60, .30), (1.56, .27), (1.50, .27)], [GREY, LIGHT, STEEL, DARK], 48, rough=.4, metal=.4)
    for i in range(8):
        a = (i + .5) * np.pi / 4
        d, e = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0])
        lean = np.array([0, 0, 1.0]) * 1 + d * .18; lean /= np.linalg.norm(lean)
        p.boxes((at + d * .60 + [0, 0, 1.485])[None], [[.29, .035, .032]], np.cross(e, lean) * -1, lean, e, GREY, .6, rough=.4, metal=.4)
    # Hatch on top, with hinges and a ring of bolts.
    top = np.array([0, 1.53, 0])
    p.turned(top, (0, 1, 0), [(0, .62), (.07, .62), (.10, .56), (.10, .50), (.07, .48), (.12, .30), (.13, 0)], [GREY, LIGHT, GREY, DARK, GREY, LIGHT], 48, rough=.45, metal=.35)
    for i in range(20): p.turned(top + [.59 * np.cos(i * np.pi / 10), .07, .59 * np.sin(i * np.pi / 10)], (0, 1, 0), [(0, .018), (.018, .016), (.018, 0)], STEEL, 8, rough=.3, metal=.8)
    # Two guns in the chin, and the sensors between them.
    for x in (-.4, .4):
        g = np.array([x, -.85, 0])
        p.turned(g + [0, 0, 1.1], (0, 0, 1), [(0, .15), (.32, .13), (.36, .09), (.40, .09), (.42, .05), (.78, .045), (.80, .065), (.86, .065), (.86, .03), (.6, .02)], [GREY, STEEL, DARK, STEEL, STEEL, STEEL, DARK, DARK, DARK], 28, rough=.35, metal=.75)
    p.box((0, -.72, 1.42), (.34, .16, .2), DARK * 1.3, .03, rough=.4, metal=.5)
    for x in (-.09, 0, .09): p.turned(np.array([x, -.72, 1.5]), (0, 0, 1), [(0, .034), (.05, .03), (.04, 0)], rgb("#3a0d0d"), 16, rough=.1, glow=.12)
    # The back: engine ports, ribs and pipes.
    b = np.array([0, 0, .1])
    p.turned(b, (0, 0, -1), [(1.38, .95), (1.50, .92), (1.55, .80), (1.52, .74), (1.50, 0)], [GREY, STEEL, DARK, DARK * 1.4], 56, rough=.45, metal=.5)
    for x in (-.4, .4): p.turned(np.array([x, 0, -1.38]), (0, 0, -1), [(0, .27), (.14, .25), (.20, .22), (.20, .18), (.06, .15), (.06, 0)], [STEEL, STEEL, DARK, DARK * .7, rgb("#5e1a12")], 40, rough=.35, metal=.8)
    n = 260
    a, r = rng.uniform(0, 2 * np.pi, n), np.sqrt(rng.uniform(.05, .52, n))
    x, y = r * np.cos(a), r * np.sin(a)
    keep = np.hypot(np.abs(x) - .4, y) > .3
    x, y = x[keep], y[keep]
    h = np.stack([rng.uniform(.015, .07, len(x)), rng.uniform(.01, .05, len(x)), rng.uniform(.015, .07, len(x))], 1)
    p.boxes(np.stack([x, y, -1.41 - h[:, 1]], 1), h, (1, 0, 0), (0, 0, -1), (0, 1, 0), rng.uniform(.6, 1.2, (len(x), 1)) * STEEL, .4, rough=.45, metal=.6)


def side(p):
    """The starboard pylon and wing."""
    out = np.array([1.0, 0, 0])
    prof = [(1.30, .86), (1.48, .80), (1.55, .66), (1.95, .50), (2.45, .47), (2.72, .52), (2.86, .74), (3.02, .80)]
    p.turned(np.array([0, 0, 0.0]), out, prof, [GREY, STEEL, LIGHT, GREY, LIGHT, STEEL, GREY], 10, rough=.45, metal=.35, fine=.14)
    for z in (-.42, 0, .42):
        for s in (-1, 1): p.box((2.18, s * (.52 - abs(z) * .25), z), (.85, .06, .10), STEEL, .015, rough=.4, metal=.6)
    for i in range(12): p.box((1.75 + (i % 6) * .17, (.50 if i < 6 else -.50), .22 if i % 2 else -.2), (.10, .08, .12), GREY * .9, .015, rough=.5, metal=.4)
    # Wing: a hexagon, 8.8 m tall. Corners in (up, fwd).
    corners = np.array([(4.3, 1.85), (4.3, -1.85), (0, -3.5), (-4.3, -1.85), (-4.3, 1.85), (0, 3.5)])
    x = 3.2
    for i in range(6):
        a, b = corners[i], corners[(i + 1) % 6]
        for face in (-1, 1):  # the dark cells, set back between the frames
            tri = np.array([[x + face * .04, 0, 0], [x + face * .04, *a], [x + face * .04, *b], [x + face * .04, *b]])
            p.quads(tri[None], CELL, .8, outward=np.array([[face, 0, 0.0]]), rough=.28, metal=.5)
        along = (b - a) / np.linalg.norm(b - a)
        inward = -(a + b) / np.linalg.norm(a + b)
        rows = 46
        for f in (np.arange(rows) + .5) / rows:  # fine ribs that follow the edge
            m, w = (a + b) / 2 * f, np.linalg.norm(b - a) * f / 2 - .12
            if w < .05 or f < .16: continue
            for face in (-1, 1): p.boxes([[x + face * .04, *m]], [[.010, .016, w]], np.array([0, *inward]), (face, 0, 0), np.array([0, *along]), rgb("#3a414d"), .5, rough=.3, metal=.6)
        beam = lambda p0, p1, half, thick, tone: p.boxes([[x + s * .02, *((p0 + p1) / 2)] for s in (-1, 1)], [[half, thick, np.linalg.norm(p1 - p0) / 2]] * 2, np.array([0, *np.array([-(p1 - p0)[1], (p1 - p0)[0]]) / np.linalg.norm(p1 - p0)]), np.array([[-1.0, 0, 0], [1, 0, 0]]), np.array([0, *(p1 - p0) / np.linalg.norm(p1 - p0)]), tone, .6, rough=.45, metal=.35, fine=.14)
        beam(a * .985, b * .985, .11, .13, GREY)
        beam(a * .93, b * .93, .025, .09, LIGHT)
        beam(a * .12, a * .97, .085, .12, GREY)
        p.turned(np.array([x - .135, *(a * .99)]), out, [(0, 0), (0, .15), (.27, .15), (.27, 0)], GREY, 24, rough=.45, metal=.35)
        for f in (.35, .6, .85): p.turned(np.array([x, *(a * f)]) - [.165, 0, 0], out, [(0, 0), (0, .05), (.33, .05), (.33, 0)], STEEL, 12, rough=.35, metal=.7)
    for s, r in ((-1, .85), (1, .72)):
        p.turned(np.array([x, 0, 0]), (s, 0, 0), [(.05, r + .05), (.15, r), (.19, r * .8), (.19, r * .55), (.24, r * .5), (.24, 0)], [GREY, LIGHT, GREY, STEEL, GREY], 6, rough=.45, metal=.35, fine=.14)


def build():
    ship, one = Part(), Part()
    cockpit(ship); side(one)
    for s in (1, -1): ship.merge(one, flip=(s, 1, 1))
    openness(ship)
    save("tie_ln", {"hull": ship})
    skin = Skin()
    a8 = np.arange(8) * np.pi / 4
    skin.hull([[(r * np.cos(a), r * np.sin(a), z) for a in a8] for z, r in ((1.62, .8), (.9, 1.45), (0, 1.62), (-.9, 1.35), (-1.45, .8))])
    for s in (1, -1):
        skin.hull([[(s * x, r * np.cos(a), r * np.sin(a)) for a in np.arange(6) * np.pi / 3] for x, r in ((1.4, .8), (2.2, .5), (3.05, .8))])
        skin.hull([[(s * x, u, z) for u, z in ((4.4, 1.9), (4.4, -1.9), (0, -3.6), (-4.4, -1.9), (-4.4, 1.9), (0, 3.6))] for x in (3.05, 3.35)])
    skin.save("tie_ln")
