"""Fury interceptor, 65 m. Run by tools/blender/build.py inside Blender."""
import numpy as np
from shape import *
from kit import *

HULL, RED, BRASS, DARK, STEEL, BONE = rgb("#5b6066"), rgb("#5c2723"), rgb("#7d6641"), rgb("#25282b"), rgb("#63686c"), rgb("#a59d88")
rng = np.random.default_rng(40000)
K = dict(grit=.55, tall=.35, fine=.3, lift=.07, gap=.06, metal=.35)


def body(p, skin, sections, tone=HULL, big=3.6, small=1.1, **k): loft(p, rng, skin, sections, tone, big, small, **{**K, **k})


def bolts(p, a, b, n, up, r=.12):
    for t in np.linspace(0, 1, n): p.turned(np.asarray(a) * (1 - t) + np.asarray(b) * t, up, [(0, r), (r * .8, r * .7), (r * .8, 0)], BRASS, 10, rough=.35, metal=.8)


def build():
    p, skin = Part(), Skin()
    body(p, skin, [(35, ring8(-1.6, 1.6, -1.8, .8, .6)), (31, ring8(-3.4, 3.4, -3, 2, 1)), (22, ring8(-5, 5, -4, 3.6, 1.4))], RED, 4.5, 1.5)
    for f, w, h0, h1 in ((31, 3.5, -3.1, 2.1), (26.5, 4.3, -3.55, 2.85)): body(p, None, [(f + .5, ring8(-w, w, h0, h1, 1.1)), (f - .5, ring8(-w - .1, w + .1, h0 - .1, h1 + .1, 1.1))], BRASS, grit=0)
    body(p, skin, [(22, ring8(-5, 5, -4, 2.2, 1.2)), (14, ring8(-8, 8, -5, 2, 1.6)), (3, ring8(-9, 9, -5, 2, 1.6))])
    # Canopy: narrow armoured panes in thick frames.
    body(p, skin, [(22, ring8(-2.2, 2.2, 2, 3.4, .5)), (18, ring8(-3, 3, 2, 5, .9)), (6, ring8(-3.8, 3.8, 2, 6, 1.1)), (3, ring8(-4.4, 4.4, 2, 6, 1.1))], HULL, 2.6, .9)
    for f0, f1, w0, w1, h0, h1 in ((21.2, 18.6, 1.5, 1.9, 3.75, 4.85), (17.4, 14.8, 1.9, 2.1, 5.15, 5.35), (14.2, 11.6, 2.1, 2.2, 5.4, 5.6)):
        for x in (-1, 0, 1):
            c = [[(x - .42) * w0 * .75, h0, f0], [(x + .42) * w0 * .75, h0, f0], [(x + .42) * w1 * .75, h1, f1], [(x - .42) * w1 * .75, h1, f1]]
            prism(p, [c], unit(np.cross(np.subtract(c[1], c[0]), np.subtract(c[2], c[1])) * [1, 1, 1]) * np.sign(np.cross(np.subtract(c[1], c[0]), np.subtract(c[2], c[1]))[1]), [.16], rgb("#1a2a30"), rough=.08, glow=.03)
    body(p, skin, [(3, ring8(-5, 5, -5, 6, 1.4)), (-9, ring8(-5, 5, -5, 6, 1.4))], windows=8, lamp=.14, tall_lamp=.3)
    body(p, skin, [(-9, ring8(-10, 10, -5, 6, 2)), (-19, ring8(-10, 10, -5, 6, 2))], grit=1.1)
    body(p, None, [(-10, ring8(-10.15, 10.15, -5.15, 6.15, 2)), (-11.2, ring8(-10.15, 10.15, -5.15, 6.15, 2))], BRASS, grit=0)
    body(p, skin, [(3, ring8(-2, 2, -9, -5, .8)), (-14, ring8(-3, 3, -9, -5, .8)), (-19, ring8(-2, 2, -7, -5, .8))], DARK * 1.6)
    for s in (-1, 1):
        o = lambda x0, x1, y0, y1, c=.7: ring8(min(s * x0, s * x1), max(s * x0, s * x1), y0, y1, c)
        body(p, skin, [(4, o(5, 9, -4.5, 2)), (3, o(5, 10, -5, 3)), (-9, o(5, 10, -5, 3))])
        # Wing: thick, swept, with a red leading edge and an eagle's comb of vanes.
        w0, w1 = [(-1.7, 3), (-1.7, -12), (2.0, -12), (2.0, 3)], [(-.7, -4), (-.7, -12), (.7, -12), (.7, -4)]
        rings = [[(s * x, y, f) for y, f in w] for x, w in ((10, w0), (20, w1))]
        skin.hull(rings)
        A, B = np.array(rings[0]), np.array(rings[1])
        for j, tone, out in ((0, HULL, (0, -1, 0)), (1, STEEL, (0, 0, -1)), (2, HULL, (0, 1, 0)), (3, RED, (s * .6, 0, 1))): panel(p, rng, [A[j], B[j], B[(j + 1) % 4], A[(j + 1) % 4]], tone, 3.4, 1.0, out=out, **K)
        panel(p, rng, B, RED, 3, 1, out=(s, 0, 0), **K)
        for i in range(6): p.box((s * (11.5 + i * 1.4), 1.9 - i * .2, -10.5 + i * .1), (.35, 1.6 - i * .12, 3.2), BRASS if i % 2 else STEEL, .06, rough=.4, metal=.6)
        bolts(p, (s * 10.6, 2.15, 1.5), (s * 19, .95, -4.6), 14, (0, 1, 0))
        # Lascannon under the wing, and one beside the prow.
        for at, long in ((np.array([s * 15, -1.9, -8.0]), 1.0), (np.array([s * 4.6, -2.2, 21]), .85)):
            p.turned(at, (0, 0, 1), np.array([(0, 0), (0, .55), (.3, .75), (5, .75), (5.4, .55), (6, .55), (6.2, .34), (11, .30), (11.1, .46), (12.6, .46), (12.8, .30), (12.8, .18), (11, 0)]) * [long, 1], [DARK, STEEL, HULL, STEEL, BRASS, STEEL, STEEL, BRASS, DARK, DARK, DARK, DARK], 28, rough=.4, metal=.65, fine=.15)
            for i in range(7): p.turned(at + [0, 0, (6.6 + i * .6) * long], (0, 0, 1), [(0, .3), (.05, .42), (.2, .42), (.25, .3)], DARK * 1.5, 20, rough=.4, metal=.8)
            p.box(at + [0, .9, 2.4], (.5, 1.0, 3.2), STEEL, .08, rough=.5, metal=.5)
        # Thruster pair and fin.
        body(p, skin, [(-19, o(.4, 12, -5, 6, 2)), (-24, o(.4, 13, -5, 6, 2.4)), (-27, o(1, 12.4, -4.5, 5.5, 2.4))], grit=.9)
        for x, y in ((3.9, .5), (9.4, .5)): nozzle(p, (s * x, y, -26.5), 2.5, 4, STEEL, DARK, segments=48, fins=20)
        rings = [[(s * (x - .3), 5.8 + h, f) for f in fs] + [(s * (x + .3), 5.8 + h, f) for f in fs[::-1]] for x, h, fs in ((5, 0, (-19.5, -28.5)), (7, 3.2, (-25, -30)))]
        skin.hull(rings)
        A, B = np.array(rings[0]), np.array(rings[1])
        for j, out in ((0, (-s, 0, 0)), (1, (0, 0, -1)), (2, (s, 0, 0)), (3, (0, 1, 1))): panel(p, rng, [A[j], B[j], B[(j + 1) % 4], A[(j + 1) % 4]], RED if j in (0, 2) else BRASS, 2.4, .8, out=out, **{**K, "grit": 0})
        panel(p, rng, B, BRASS, 2, 1, out=(0, 1, 0), **{**K, "grit": 0})
        lamps(p, rng, np.stack([np.full(12, s * 9.12), np.full(12, -1.2), np.linspace(4, 13, 12) * .9], 1), (0, 0, 1), (s, 0, 0), (0, 1, 0), .12, .22)
    # The eagle on the spine, cut from plates: a body and two spread wings.
    for s in (-1, 1):
        for i in range(7):
            a = np.radians(20 + i * 9)
            p.boxes([[s * (.5 + 1.3 * np.cos(a) * (1 - i * .05)), 6.16, -3 + 1.9 * np.sin(a) - i * .35]], [[1.3 - i * .1, .07, .16]], (s * np.cos(a), 0, np.sin(a)), (0, 1, 0), (-s * np.sin(a), 0, np.cos(a)), BONE, .8, rough=.45, metal=.4)
    p.box((0, 6.18, -3.2), (.7, .16, 2.4), BONE, .05, rough=.45, metal=.4)
    openness(p, 16, 5)
    save("fury_interceptor", {"hull": p})
    skin.save("fury_interceptor")
