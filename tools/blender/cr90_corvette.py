"""CR90 corvette, 150 m. Run by tools/blender/build.py inside Blender."""
import numpy as np
from shape import *
from kit import *

WHITE, RED, GREY, DARK, STEEL = rgb("#b4b1a8"), rgb("#7a2a21"), rgb("#8a8c8c"), rgb("#33363a"), rgb("#6c7074")
rng = np.random.default_rng(90)


def body(p, skin, sections, tone=WHITE, **k):
    loft(p, rng, skin, sections, tone, 6, 1.6, **{**dict(grit=.35, windows=9, lamp=.13, tall_lamp=.09, fine=.25, lift=.05, tall=.35), **k})


def build():
    p, skin = Part(), Skin()
    # The hammer head: a blunt, rounded wedge with the bridge windows across it.
    body(p, skin, [(85, ring8(-8.6, 8.6, -3, 5, 2.5)), (82.5, ring8(-10, 10, -5, 7.5, 3)), (72, ring8(-10, 10, -6, 9.5, 3)), (62, ring8(-10, 10, -6, 10, 3))])
    body(p, None, [(62.02, ring8(-10.1, 10.1, -6.1, 10.1, 3)), (58, ring8(-10.1, 10.1, -6.1, 10.1, 3))], RED, caps=(False, False), windows=0)
    body(p, skin, [(58, ring8(-10, 10, -6, 10, 3)), (52, ring8(-9.5, 9.5, -6, 9, 3)), (48, ring8(-7, 7, -5, 7, 3))])
    for y in (2.2, 3.4): lamps(p, rng, np.stack([np.linspace(-6.8, 6.8, 26), np.full(26, y), np.full(26, 85.12)], 1), (1, 0, 0), (0, 0, 1), (0, 1, 0), .20, .30, warm=1)
    for s in (-1, 1):
        lamps(p, rng, np.stack([np.full(40, s * 10.12), np.full(40, 3.6), np.linspace(64, 81, 40)], 1), (0, 0, 1), (s, 0, 0), (0, 1, 0), .14, .2)
        p.box((s * 9.3, 11, 66), (.5, 3.4, 4), GREY, .1, rough=.5, metal=.4)
        p.turned(np.array([s * 9.3, 10, 56]), (0, 1, 0), [(0, 1.3), (.5, 1.2), (.8, .5), (3.5, .25), (3.5, 0)], STEEL, 20, rough=.4, metal=.6)
    # Mast with the long range dish.
    loft(p, rng, skin, [(9.6, [(-1.8, 53), (1.8, 53), (1.8, 61), (-1.8, 61)]), (15, [(-.9, 55), (.9, 55), (.9, 59), (-.9, 59)]), (20.3, [(-.25, 56.4), (.25, 56.4), (.25, 57.4), (-.25, 57.4)])], GREY, 3, .8, axis=1, grit=.4, fine=.2)
    p.turned(np.array([0, 15.5, 59.2]), (0, .25, 1), [(0, .3), (.3, .5), (.5, 2.4), (.62, 2.4), (.35, 1.2), (.2, 0)], WHITE, 36, rough=.5, metal=.3)
    # The neck, thin, with docking rings.
    body(p, skin, [(48, ring8(-7, 7, -5, 6, 3)), (45, ring8(-6, 6, -4.8, 5.4, 3)), (28, ring8(-6, 6, -4.8, 5.4, 3)), (24, ring8(-8, 8, -7, 7, 4))], grit=.7)
    for s in (-1, 1):
        p.turned(np.array([s * 5.8, .3, 36.5]), (s, 0, 0), [(0, 2.9), (2.6, 2.9), (2.9, 2.6), (3.4, 2.6), (3.6, 2.2), (3.3, 2.0), (3.3, 0)], [WHITE, STEEL, RED, STEEL, DARK, DARK], 40, rough=.45, metal=.4, fine=.2)
        skin.hull([[(s * x, .3 + 2.8 * np.sin(a), 36.5 + 2.8 * np.cos(a)) for a in np.arange(8) * np.pi / 4] for x in (5, 9.4)])
    # Middle: a fat eight-sided barrel with stripes and pods.
    for f0, f1, tone, w in ((24, 21, WHITE, .9), (21, 18.5, RED, 1), (18.5, 2, WHITE, 1), (2, 0, RED, 1), (0, -18, WHITE, 1)):
        a, b = (ring8(-10.5 * w, 10.5 * w, -10.8 * w, 10.8 * w, 4.6 * w), ring8(-10.5, 10.5, -10.8, 10.8, 4.6)) if f0 == 24 else (ring8(-10.5, 10.5, -10.8, 10.8, 4.6),) * 2
        body(p, None, [(f0, a), (f1, b)], tone, caps=(f0 == 24, False), windows=14 if tone is WHITE else 0)
    skin.hull([[(x, y, f) for x, y in ring8(-10.5, 10.5, -10.8, 10.8, 4.6)] for f in (24, -18)])
    for s in (-1, 1):
        for y in (-1, 1):
            for f in (13, 6, -5, -12):  # life ships and pods in their cradles
                at = np.array([s * 8.6, y * 8.9, f - 2.2])
                p.turned(at, (0, 0, 1), [(0, 0), (.1, .8), (.7, 1.25), (3.4, 1.25), (4.3, .7), (4.5, 0)], [DARK, STEEL, WHITE, WHITE, RED], 24, rough=.45, metal=.35, fine=.15)
    # Reactor room, flanks and the engine block.
    body(p, skin, [(-18, ring8(-10.5, 10.5, -10.8, 10.8, 4.6)), (-23, ring8(-13, 13, -12.3, 12.3, 4)), (-46, ring8(-13, 13, -12.3, 12.3, 4))], caps=(False, True), grit=.5)
    body(p, None, [(-29, ring8(-13.15, 13.15, -12.45, 12.45, 4)), (-32, ring8(-13.15, 13.15, -12.45, 12.45, 4))], RED, caps=(True, True), windows=0)
    for s in (-1, 1):
        o = lambda x0, x1, y, c: ring8(min(s * x0, s * x1), max(s * x0, s * x1), -y, y, c)
        body(p, skin, [(-20, o(12.5, 16, 3, 1)), (-26, o(12.5, 24, 6, 2)), (-46, o(12.5, 24, 6, 2)), (-49, o(13, 22, 5, 2))], grit=.6)
        body(p, None, [(-36, o(12.6, 24.12, 6.12, 2)), (-39, o(12.6, 24.12, 6.12, 2))], RED, windows=0)
    for y in (-8.2, 0, 8.2):
        for x in (-8.6, 0, 8.6): engine(p, skin, x, y)
    for x in (-18.4, 18.4): engine(p, skin, x, 0, 1.12)
    k = 700  # pipes and boxes between the engines
    x, y = rng.uniform(-12.5, 12.5, k), rng.uniform(-11.5, 11.5, k)
    d = rng.uniform(.4, 3.5, k)
    p.boxes(np.stack([x, y, -46 - d / 2], 1), np.stack([rng.uniform(.1, .6, k), d / 2, rng.uniform(.1, .6, k)], 1), (1, 0, 0), (0, 0, -1), (0, 1, 0), tones(rng, k, STEEL, .15), .4, rough=.5, metal=.5, fine=.15)
    openness(p, 14, 6)
    gun = turret(4.2, 2, 5.6, 1.3, hull=WHITE, steel=STEEL, pale=GREY)
    small = turret(2, 1, 3, 0, hull=WHITE, steel=STEEL, pale=GREY)
    guns = [("twin", (0, y * 10.9, 10), (0, y, 0), 0, 55) for y in (1, -1)] + [("small", (s * 6, 10.0 if y > 0 else -6.0, 68), (0, y, 0), s * 30, 40) for s in (1, -1) for y in (1, -1)]
    save("cr90_corvette", {"hull": p, "twin": gun, "small": small}, guns)
    skin.save("cr90_corvette")


def engine(p, skin, x, y, k=1.0):
    at = np.array([x, y, -45.5])
    p.turned(at, (0, 0, -1), np.array([(0, 3.0), (3, 3.0), (3.4, 3.7), (5.2, 3.8), (5.6, 3.5), (12.4, 3.5), (12.8, 3.75), (13.6, 3.75)]) * [1, k], [STEEL, STEEL, WHITE, STEEL, WHITE, RED, GREY], 44, rough=.45, metal=.35, fine=.22)
    a = np.arange(14) / 14 * 2 * np.pi
    d, e = np.stack([np.cos(a), np.sin(a), a * 0], 1), np.stack([-np.sin(a), np.cos(a), a * 0], 1)
    p.boxes(at + d * 3.5 * k - [0, 0, 9], [[.16, .16, 2.6]], e, d, (0, 0, 1), STEEL, .5, rough=.45, metal=.5)
    nozzle(p, at - [0, 0, 13.6], 3.3 * k, 5.9, GREY, DARK, segments=44, fins=20, hot="#8a4030")
    skin.hull([[(x + 3.6 * k * np.cos(q), y + 3.6 * k * np.sin(q), f) for q in np.arange(8) * np.pi / 4] for f in (-46, -64.8)])
