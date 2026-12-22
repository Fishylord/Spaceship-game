"""YT-1300 freighter, 34.75 m. Run by tools/blender/build.py inside Blender."""
import numpy as np
from shape import *
from kit import *

HULL, PALE, GREY, DARK, STEEL, RUST = rgb("#a3a49c"), rgb("#b2b1a7"), rgb("#83868a"), rgb("#2d3033"), rgb("#696d70"), rgb("#7a4030")
rng = np.random.default_rng(1300)
MID, R = -1.0, 12.7


def height(r):  # of the saucer's skin above its middle plane
    return np.interp(r, [0, 3.4, 3.5, 8, R], [3.35, 3.2, 3.1, 2.35, .95])


def saucer(p, up):
    at = lambda r, a: np.stack([r * np.cos(a * up), up * height(r), MID + r * np.sin(a * up)], 1)
    flip = lambda r, a: at(r, -a)
    p.sheet(flip, 24, 120, (.01, R - .02), (0, 2 * np.pi), DARK * 1.4, lift=-.02, rough=.7, metal=.3)
    for r0, r1, n in ((3.6, 5.4, 16), (5.4, 7.4, 20), (7.4, 9.5, 26), (9.5, 11.2, 32), (11.2, R, 36)):
        for i in range(n):
            a0, a1 = i / n * 2 * np.pi, (i + 1) / n * 2 * np.pi
            split = [(r0, r1, a0, a1)]
            if rng.random() < .45: m = (a0 + a1) / 2; split = [(r0, r1, a0, m), (r0, r1, m, a1)]
            if rng.random() < .3: m = r0 + (r1 - r0) * rng.uniform(.35, .65); split = [q for s in split for q in ((s[0], m, s[2], s[3]), (m, s[1], s[2], s[3]))]
            for b0, b1, c0, c1 in split:
                if rng.random() < .07: continue  # a missing plate shows the works below
                tone = RUST if rng.random() < .035 else GREY if rng.random() < .10 else HULL
                g = .018
                p.sheet(flip, max(1, int((b1 - b0) / .5)), max(2, int((c1 - c0) * 14)), (b0 + g, b1 - g), (c0 + g / b1, c1 - g / b0), np.clip(tone * rng.normal(1, .05), 0, 1), lift=rng.uniform(.01, .045), edge=.05, rough=rng.uniform(.5, .75), metal=.12, fine=.16)
    k = 2600 if up > 0 else 2000
    r, a = np.sqrt(rng.uniform(3.8 ** 2, (R - .3) ** 2, k)), rng.uniform(0, 2 * np.pi, k)
    keep = np.sin(a * 5 + 1) * np.sin(r * 1.3) + rng.normal(0, .35, k) > .55
    r, a = r[keep], a[keep]
    h = np.stack([rng.uniform(.04, .28, len(r)), rng.uniform(.02, .10, len(r)), rng.uniform(.04, .28, len(r))], 1)
    d = np.stack([np.cos(a), a * 0, np.sin(a)], 1)
    p.boxes(at(r, a * up) + [0, up * .03, 0] + np.array([0, up, 0]) * h[:, 1:2], h, np.stack([-d[:, 2], a * 0, d[:, 0]], 1), (0, up, 0), d, tones(rng, len(r), GREY, .15), .4, rough=.55, metal=.45, fine=.1)
    for x, z in ((-3.2, -9.6), (0, -10.2), (3.2, -9.6), (-6, -7.6), (6, -7.6), (0, -7.3)):  # round heat vents at the back
        c = np.array([x, up * (height(np.hypot(x, z)) - .05), MID + z])
        p.turned(c, (0, up, 0), [(0, 1.15), (.22, 1.15), (.26, 1.05), (.26, .95), (.08, .9), (.08, 0)], [GREY, STEEL, STEEL, DARK, DARK], 36, rough=.5, metal=.5)
        for i in range(-3, 4): p.box(c + [i * .26, up * .15, 0], (.05, .06, 2 * np.sqrt(max(.01, .81 - (i * .26) ** 2))), STEEL, 0, rough=.4, metal=.6)
    # Gun well in the middle, with a quad laser.
    c = np.array([0, up * 3.0, MID + .2])
    p.turned(c, (0, up, 0), [(0, 3.5), (.3, 3.4), (.35, 2.9), (.2, 2.8), (.2, 1.6), (.5, 1.5), (.62, 1.1), (.62, 0)], [HULL, PALE, STEEL, GREY, STEEL, HULL, GREY], 40, rough=.5, metal=.3, fine=.16)
    for x in (-.42, .42):
        for y in (.72, 1.0):
            p.turned(c + [x, up * y, -.2], (0, up * .12, 1), [(0, .13), (.9, .13), (.95, .07), (2.7, .055), (2.7, .08), (2.9, .08), (2.9, 0)], [GREY, STEEL, STEEL, STEEL, DARK, DARK], 14, rough=.35, metal=.8)
    p.box(c + [0, up * .8, 0], (1.1, .5, 1.0), STEEL, .08, rough=.5, metal=.5)


def side(p):
    """The rim: a band of pipes and boxes all the way round."""
    a = np.linspace(0, 2 * np.pi, 121)
    ring = lambda r, y: np.stack([r * np.cos(a), np.full(121, y), MID + r * np.sin(a)], 1)
    lo, hi = ring(R - .35, -.95), ring(R - .35, .95)
    d = np.stack([np.cos(a), a * 0, np.sin(a)], 1)
    p.quads(np.stack([lo[:-1], lo[1:], hi[1:], hi[:-1]], 1), DARK * 1.3, .6, outward=d[:-1], rough=.6, metal=.4)
    k = 3400
    a, y = rng.uniform(0, 2 * np.pi, k), rng.uniform(-.85, .85, k)
    d, t = np.stack([np.cos(a), a * 0, np.sin(a)], 1), np.stack([-np.sin(a), a * 0, np.cos(a)], 1)
    h = np.stack([rng.uniform(.03, .30, k), rng.uniform(.04, .22, k), rng.uniform(.02, .12, k)], 1)
    p.boxes(np.array([0, 0, MID]) + d * (R - .35 + h[:, 1:2]) + np.stack([a * 0, y, a * 0], 1), h, t, d, (0, 1, 0), tones(rng, k, GREY, .16), .4, rough=.5, metal=.5, fine=.1)
    for s in (-1, 1):  # docking rings
        p.turned(np.array([s * 11.6, 0, MID - .5]), (s, 0, 0), [(0, 1.6), (1.1, 1.6), (1.3, 1.45), (1.35, 1.2), (1.1, 1.1), (1.1, 0)], [HULL, PALE, STEEL, STEEL, GREY], 40, rough=.5, metal=.3, fine=.14)


def build():
    p, skin = Part(), Skin()
    saucer(p, 1); saucer(p, -1); side(p)
    small = dict(grit=1.0, tall=.12, fine=.16, lift=.022, gap=.03)
    for s in (-1, 1):
        o = lambda x0, x1, y: ring8(min(s * x0, s * x1), max(s * x0, s * x1), -y, y, .25)
        loft(p, rng, skin, [(9.0, o(1.2, 6.6, 1.5)), (13.5, o(1.2, 5.7, 1.2)), (17.6, o(1.35, 4.4, .85)), (19, o(1.9, 3.7, .55))], HULL, 1.6, .5, **small)
        p.box((s * 2.9, 0, 18.6), (2.0, .35, 1.0), DARK, .05, rough=.5, metal=.5)
        for z in (11, 13, 15): p.turned(np.array([s * 3.3, 1.28 if z < 13 else 1.12 if z < 15 else 1.0, z]), (0, 1, 0), [(0, .5), (.06, .5), (.08, .4), (.02, .38), (.02, 0)], [STEEL, GREY, DARK, DARK], 24, rough=.5, metal=.5)
    loft(p, rng, skin, [(9.0, ring8(-1.25, 1.25, -1.0, 1.0, .2)), (12.6, ring8(-1.25, 1.25, -.8, .8, .2))], GREY, .8, .3, **small)
    # The cockpit on its arm, to starboard.
    arm0, arm1 = np.array([8.4, 0, 2.2]), np.array([10.9, 0, 6.2])
    p.turned(arm0, arm1 - arm0, [(0, 1.45), (1.6, 1.4), (1.7, 1.5), (2.1, 1.5), (2.2, 1.4), (4.9, 1.4)], [HULL, STEEL, GREY, STEEL, HULL], 36, rough=.55, metal=.2, fine=.16)
    c = np.array([10.9, 0, 5.4])
    p.turned(c, (0, 0, 1), [(0, 1.2), (.4, 1.5), (2.7, 1.5), (2.8, 1.45)], [HULL, PALE, STEEL], 40, rough=.55, metal=.2, fine=.16)
    p.turned(c, (0, 0, 1), [(2.8, 1.40), (4.6, .78), (4.6, 0)], rgb("#0b1016"), 40, rough=.06)
    for i in range(8):  # window frames
        a = (i + .5) / 8 * 2 * np.pi
        d, e = np.array([np.cos(a), np.sin(a), 0]), np.array([-np.sin(a), np.cos(a), 0])
        way = unit(np.array([0, 0, 1.8]) - d * .62)
        p.boxes((c + d * 1.10 + [0, 0, 3.7])[None], [[.045, .03, .96]], e, np.cross(way, e), way, PALE, .7, rough=.5, metal=.3)
        p.boxes((c + d * .52 + [0, 0, 4.62])[None], [[.04, .03, .28]], e, (0, 0, 1), d, PALE, .7, rough=.5, metal=.3)
    for q, r in ((3.65, 1.12), (4.6, .80)): p.turned(c, (0, 0, 1), [(q - .05, r + .02), (q - .03, r + .06), (q + .03, r + .05), (q + .05, r)], PALE, 40, rough=.5, metal=.3)
    p.turned(c, (0, 0, 1), [(4.6, .30), (4.66, .30), (4.66, .24), (4.6, .24)], PALE, 32, rough=.5, metal=.3)
    skin.hull([[(10.9 + r * np.cos(q), r * np.sin(q), f) for q in np.arange(8) * np.pi / 4] for f, r in ((3.5, 1.4), (8.2, 1.45), (10, .8))])
    # The big dish on the port side.
    b = np.array([-6.6, height(np.hypot(6.6, 4)) - .1, MID + 4.0])
    p.turned(b, (0, 1, 0), [(0, .8), (.35, .75), (.4, .35), (1.3, .3)], STEEL, 24, rough=.45, metal=.6)
    way = unit([-.15, .55, 1])
    p.turned(b + [0, 1.5, 0], way, [(-.35, 0), (-.3, .6), (.05, 1.35), (.35, 1.75), (.40, 1.75), (.10, 1.3), (-.18, .6), (-.22, 0)], [STEEL, HULL, HULL, STEEL, PALE, PALE, GREY], 48, rough=.5, metal=.25, fine=.12)
    p.turned(b + [0, 1.5, 0], way, [(-.2, .05), (.8, .04), (.8, .12), (.95, .10), (.95, 0)], STEEL, 12, rough=.4, metal=.7)
    # Engines: one long glowing slot across the stern.
    q = np.linspace(-.72, .72, 41)
    arc = lambda r, y: np.stack([r * np.sin(q), np.full(41, y), MID - r * np.cos(q)], 1)
    back = -np.stack([-np.sin(q), q * 0, np.cos(q)], 1)[:-1]
    for y0, y1, r0, r1, tone, glow in ((.8, 1.15, 13.3, 13.0, PALE, 0), (.62, .8, 13.3, 13.3, STEEL, 0), (-.62, .62, 12.75, 12.75, rgb("#9cc8ff"), .38), (-.8, -.62, 13.3, 13.3, STEEL, 0), (-1.15, -.8, 13.0, 13.3, PALE, 0)):
        A, B = arc(r0 if y0 > 0 else r1 if y1 < 0 else r0, y0), arc(r1 if y0 > 0 else r0 if y1 < 0 else r1, y1)
        p.quads(np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1), tone, .9, outward=back, rough=.45, metal=.4, glow=glow, fine=0 if glow else .15)
    for y, s in ((.62, -1), (-.62, 1), (1.15, 1), (-1.15, -1)):
        A, B = arc(12.4, y), arc(13.3 if abs(y) < 1 else 13.0, y)
        p.quads(np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1), STEEL, .7, outward=np.array([[0, float(s), 0]]), rough=.45, metal=.4)
    for i in range(0, 41, 4): p.box((arc(13.0, 0)[i]), (.10, 1.3, .5), STEEL, .02, rough=.4, metal=.6)
    openness(p, 16, 2.5)
    save("yt1300_falcon", {"hull": p})
    a12 = np.arange(12) * np.pi / 6
    skin.hull([[(r * np.cos(a), y, MID + r * np.sin(a)) for a in a12] for y, r in ((-3.9, 1.5), (-3.2, 3.5), (-2.4, 8), (-.95, R), (.95, R), (2.4, 8), (3.2, 3.5), (3.9, 1.5))])
    skin.save("yt1300_falcon")
