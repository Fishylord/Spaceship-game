"""Imperial I Star Destroyer, 1,600 m. Built by tools/models.ps1. Measured off drawings of the film model from all sides, and shaped by hand from there."""
import bmesh
import numpy as np
from shape import *
import kit
from imperial import *
from kit import Face, cladding, clutter, fittings, unit
import turrets

TAN, UMBER = rgb("#a68c5a"), rgb("#6e5a38")                             # the inside of the great bay
seed(1600)

# ---- the planes of the hull

STERN, WIDE, CORNER, EDGE, NOSE, LIP = -600.0, 492.5, -415.0, 12.0, 22.0, 3.6
RISE, FALL = .204, .2076
W = lambda f: NOSE + (1000 - np.asarray(f, float)) * (WIDE - NOSE) / (1000 - CORNER)       # half width, without the steps in the edge
top = lambda x, f: EDGE + RISE * (W(f) - np.abs(x))
bottom = lambda x, f: -EDGE - FALL * (W(f) - np.abs(x))
aft = lambda x: STERN + (CORNER - STERN) * np.abs(x) / WIDE             # the stern is swept forward towards the corners
wall_f = lambda x: -446 + 44 * np.minimum(np.abs(x), 428) / 428         # the wall deep inside it, from which the engines come
INSET, NOTCH = (545, 529, 343, 342, 21), (60, 48, 5, 4, 24)             # steps in the edge: where they begin and end, and how deep they are
OUTLINE = [(0, 1000), (27, 985), (W(545), 545), (W(529) - 21, 529), (W(343) - 21, 343), (W(342), 342), (W(60), 60), (W(48) - 24, 48), (W(5) - 24, 5), (W(4), 4), (WIDE, CORNER)]
OUTLINE = [(float(x), float(f)) for x, f in OUTLINE]
BAY = (156., 343., 72., -18.)                                           # the great bay in the belly: from, to, half width, ceiling
PORT = (456., 499., 22., -24.)                                          # and the shuttle bay ahead of it


def rim_x(f):
    """Half width of the plates at f, with the steps."""
    q = np.array(OUTLINE)
    return float(np.interp(-f, -q[:, 1], q[:, 0]))


# Raised plates on the hull: outline on the starboard side, height over the hull as a function of (x, f), width of the bevel, rows of windows, plate size.
CREST = [(0, 797), (12, 797), (46, 696), (0, 696)]
SPINE = [(0, 700), (46, 700), (76, 513), (0, 513)]
BRIDGEHEAD = [(0, 513), (76, 513), (99, 355), (88, 339), (0, 334)]
WINGPLATE = [(21, 305), (183, 305), (285, -23), (21, -23)]
BUNKER = [(125, 215), (196, 215), (227, 122), (134, 122), (125, 160)]
GUNPLATE = [(206, -74), (213, -74), (334, -294), (252, -346), (206, -346)]
gun_up = lambda x, f: 1.2 + (np.asarray(x, float) - 206) * .066
RAISED = [(SPINE, level(1.6)), (CREST, level(9.0)), (BRIDGEHEAD, level(4.6)), (WINGPLATE, level(3.6)), (BUNKER, level(9.4)), (GUNPLATE, gun_up)]
BELLY_BUNKERS = [("p", [(250, -185), (316, -185), (340, -256), (250, -256)]), ("s", [(214, -8), (276, -8), (295, -76), (214, -76)]), ("s", [(313, -291), (400, -291), (432, -359), (313, -359)])]
DOCKS = [(30, 524), (50, 517), (80, 387), (30, 387)]                     # the long houses beside the shuttle bay
KEEL = [[(0, 139), (75, 139), (49, 69), (0, 69)], [(0, 69), (49, 69), (39, 32), (22, -40), (0, -40)], [(0, -40), (22, -40), (22, -68), (0, -68)], [(0, -68), (22, -68), (76, -119), (76, -174), (29, -220), (0, -220)],
        [(0, -220), (29, -220), (29, -305), (0, -305)], [(0, -305), (29, -305), (52, -341), (77, -381), (153, -503), (0, -503)]]


def ground(x, f):
    """Height of the upper hull with its raised plates."""
    return float(top(x, f)) + max([0.0] + [float(h(abs(x), f)) for plan, h in RAISED if within(plan, abs(x), f)])


def under(x, f):
    """Height of the belly, with the houses that stand on it."""
    side = "s" if x > 0 else "p"
    drop = [6.0] * within(DOCKS, abs(x), f) + [7.0] * any(k == side and within(plan, abs(x), f) for k, plan in BELLY_BUNKERS) + [4.0] * any(within(q, abs(x), f) for q in KEEL)
    return float(bottom(x, f)) - max([0.0] + drop)


# ---- the hull

def hull(p, skin):
    for up in (1, -1):
        h = top if up > 0 else bottom
        for s in (1, -1):
            P = lambda x, f, lift=0.: (s * x, float(h(x, f)) + up * lift, f)
            # The big faces in bands from bow to stern, with holes for the hangars, and none under the terraces.
            cuts = sorted({f for _, f in OUTLINE} | ({900., 720., 640., 440., 170., -200.} if up > 0 else {900., 720., 640., PORT[0], PORT[1], BAY[0], BAY[1], -110., -260.}), reverse=True)
            for f1, f0 in zip(cuts, cuts[1:]):
                hole = 0.
                if up > 0 and f1 <= 5: hole = 140.
                if up < 0: hole = next((w for a, b, w, _ in (BAY, PORT) if a <= f0 and f1 <= b), 0.)
                x1, x0 = rim_x(f1), rim_x(f0)
                whole = np.array([P(hole, f0, -.25), P(x0, f0, -.25), P(max(x1, hole), f1, -.25), P(hole, f1, -.25)])
                p.quads(whole[None], GREY * .9, .8, outward=np.array([[0, up, 0.]]), rough=.7, metal=.2, fine=.8)
                y1, y0 = max(hole, x1 - 10.7), max(hole, x0 - 10.7)
                if f1 - f0 > 3 and y0 + y1 > 2 * hole + 6:
                    skin_plate(p, [P(hole, f0), P(y0, f0), P(y1, f1), P(hole, f1)], Y * up, clear=[q for q in gun_spots(up) if f0 - 9 < q[0][2] < f1 + 9])
            skin_plate(p, [P(0 if up < 0 else 26, CORNER), P(WIDE - 10, CORNER), P(26, float(aft(26))), P(0 if up < 0 else 26, float(aft(26)) if up > 0 else STERN)], Y * up)
            if up > 0: p.quads(np.array([[P(0, CORNER), P(26, CORNER), P(26, float(aft(26))), P(0, STERN)]]), HULL, 1, outward=Y[None], rough=.6, metal=.15, fine=.8)
            for a, b in zip(OUTLINE, OUTLINE[1:]):
                L = np.hypot(b[0] - a[0], b[1] - a[1])
                if L > 60: border(p, a, b, s, h, up)
                lip(p, a, b, s, h, up, LIP, 27 if L > 60 else 24 if abs(b[1] - a[1]) > 30 else 0)
            stern_edge(p, skin, s, h, up)
            # Solid bodies: the core, and the plates that reach out over the trench.
            flip = lambda x, f, t: float(h(x, f)) - up * t
            solid_cuts = sorted(set(cuts) | {RACKS[0], RACKS[1]} | ({DROP[0], BOATS[0]} if up < 0 else set()), reverse=True)
            for f1, f0 in zip(solid_cuts, solid_cuts[1:]):
                hole = 0. if up > 0 else next((w for a, b, w, _ in (BAY, PORT) if a <= f0 and f1 <= b), 0.)
                x1, x0 = rim_x(f1), rim_x(f0)
                room = next((w for a, b, w, lo, hi in (DROP, BOATS) if up < 0 and a <= f0 and f1 <= b), RACKS[2] if up > 0 and RACKS[0] <= f0 and f1 <= RACKS[1] else 0.)
                g = max(hole + (8 if hole == BAY[2] else 0), room)
                i1, i0 = max(g, float(W(f1)) - 27.4), max(g, float(W(f0)) - 27.4)
                if f0 < 940: slab(skin, [(g, f0), (i0, f0), (i1, min(f1, 945)), (g, min(f1, 945))], s, h, lambda x, f: 0.)
                if room and up > 0: slab(skin, [(0, f0), (room, f0), (room, f1), (0, f1)], s, h, level(RACKS[3]))
                if room and up < 0:
                    _, _, _, lo, hi = DROP if room == DROP[2] else BOATS
                    slab(skin, [(0, f0), (room, f0), (room, f1), (0, f1)], s, h, level(lo)); slab(skin, [(0, f0), (room, f0), (room, f1), (0, f1)], s, level(0.), level(hi))
                slab(skin, [(max(0, i0 - 1), f0), (x0, f0), (x1, f1), (max(0, i1 - 1), f1)], s, h, lambda x, f: flip(x, f, LIP))
                if hole:                                                  # over the ceiling of the hangars
                    ceil = BAY[3] if hole == BAY[2] else PORT[3]
                    e = RACKS[2] if RACKS[0] <= f0 and f1 <= RACKS[1] else 0.
                    slab(skin, [(e, f0), (hole + 8, f0), (hole + 8, f1), (e, f1)], s, level(0.), level(ceil + .5))


def stern_edge(p, skin, s, h, up):
    """The rear edge of the hull: plates in layers that end at different places, and pairs of clamps that hold them."""
    P = lambda x, f, t=0.: np.array([s * x, float(h(x, f)) + up * t, f], float)
    a, b = np.array([WIDE, CORNER]), np.array([0., STERN])
    d = unit(b - a); inn = np.array([d[1], -d[0]]); inn = inn if inn[1] > 0 else -inn
    long = np.hypot(*(b - a))
    p.quads(np.array([[P(*a, 0), P(*b, 0), P(*b, -5), P(*a, -5)]]), PALE, .9, outward=np.array([[0, 0, -1.]]), rough=.6, metal=.15, fine=.8)
    for s0, s1 in runs(long, 28, 74, .4):
        for layer, (out, inside, t0, t1) in enumerate(((rng.uniform(2.5, 5.5), 15, .2, 1.2), (rng.uniform(.5, 2.5), 11, -2.2, -1.2), (rng.uniform(1.0, 3.5), 9, -4.6, -3.4))):
            q = [a + d * s0 - inn * out, a + d * s1 - inn * out, a + d * s1 + inn * inside, a + d * s0 + inn * inside]
            T, B = [P(*z, t1) for z in q], [P(*z, t0) for z in q]
            shade = kit.tones(rng, 1, PALE if layer == 0 else HULL, .04)
            p.quads(np.array([T if up > 0 else T, B]), shade, 1, outward=np.array([[0, up, 0.], [0, -up, 0.]]), rough=.6, metal=.15, fine=.9)
            m = sum(T) / 4
            p.quads(np.array([[T[i], T[(i + 1) % 4], B[(i + 1) % 4], B[i]] for i in range(4)]), shade * .95, .8, outward=np.array([(T[i] + T[(i + 1) % 4]) / 2 - m for i in range(4)]), rough=.6, metal=.18, fine=.7)
    s0 = 14.
    while s0 < long - 20:                                                  # clamps, two to four together
        for j in range(int(rng.integers(2, 5))):
            q = a + d * (s0 + j * 5.2)
            if s0 + j * 5.2 > long - 8: break
            c0, c1 = P(*(q + inn * 14), 1.6), P(*(q - inn * 3.5), 1.6); w = unit(c1 - c0); n = unit(np.cross(np.cross(w, Y * up), w)); side = np.cross(w, n)
            p.boxes((c0 + w * 3)[None], [[1.3, .9, 2.6]], side, n, w, GREY, .6, rough=.55, metal=.3, fine=.5); p.boxes((c0 + w * 2 + n * 1.1)[None], [[.8, .5, 1.2]], side, n, w, PALE, .7, rough=.55, metal=.3, fine=.4)
            p.rods([c0 + w * 4], [c1], .42, STEEL, 8, rough=.5, metal=.5, fine=.3); p.boxes((c1 - w * .6)[None], [[.8, .55, .8]], side, n, w, GREY, .6, rough=.55, metal=.35)
        s0 += rng.uniform(24, 46)
    # The plate over the engines as a solid body.
    q = [(0, STERN), (0, -440), (428, -402), (WIDE - 1, CORNER)]
    slab(skin, q, s, h, lambda x, f: float(h(x, f)) - up * 5.5)


def dorsal(p, skin):
    """What stands on the upper hull: the crest with its rail, the plates ahead of and beside the terraces, two low houses, and small gear."""
    for s in (1, -1):
        raised(p, skin, SPINE, s, top, 1, level(1.6), 1.5, zones=["bow_ridge", "ridge_fore", "fore_deck", "shoulder_deck"], clear=[((s * 58, float(top(58, 614)), 614), 7)])
        raised(p, skin, CREST, s, top, 1, level(9.0), 6.5, 0, 26, 8, zones=["bow_ridge"], clear=[((0, float(top(0, 726)) + 9, f), 13) for f in (708, 728, 748)])
        raised(p, skin, BRIDGEHEAD, s, top, 1, level(4.6), 2.8, 2, zones=["ridge_fore", "shoulder_deck", "ridge_mid"])
        raised(p, skin, WINGPLATE, s, top, 1, level(3.6), 3.2, open_=[i for i, (a, b) in enumerate(zip(turn_left(WINGPLATE), np.roll(turn_left(WINGPLATE), -1, 0))) if a[1] == b[1] == -23], zones=["side_deck_fore", "side_deck_mid", "ridge_mid", "mid_core_upper"])
        raised(p, skin, BUNKER, s, lambda x, f: top(x, f) + 3.6, 1, level(5.8), 2.4, 2, 30, 9, zones=["deck_house"])
        raised(p, skin, GUNPLATE, s, top, 1, gun_up, 2.0, clear=[((s * x, float(top(x, f)), f), 30) for x, f in SEATS], zones=["gun_deck", "wing_deck_fore", "wing_deck_aft"])
        # Steps of thinner plates along the outer edge of the gun deck, as the Imperial I has them.
        for x0, f0, x1, f1 in ((238, -112, 262, -150), (262, -158, 292, -206), (292, -214, 318, -262)):
            c = [(x0, f0), (x1, f1), (x1 - 13, f1 - 4), (x0 - 13, f0 - 4)]
            H = lambda x, f, t: (s * x, float(top(x, f)) + float(gun_up(x, f)) + t, f)
            p.plates([np.array([H(x, f, .3) for x, f in c])], unit((s * .14, 1, .06)), 1.1, PALE, rough=.6, metal=.15, fine=.8)
        # The rail along the crest, with clamps.
        line = [(s * 1.9, float(top(0, f)) + .2, f) for f in (978, 798)]
        beam(p, skin, line, .9, 1.5)
        line = [(s * 5.5, float(top(5.5, f)) + .1, f) for f in (965, 806)]
        beam(p, skin, line, .5, .8, HULL)
        for f in (944, 902, 874, 846, 818):
            for j in (-1, 1):
                c = np.array([s * 4.0, float(top(4, f + j * 2.6)) + .2, f + j * 2.6])
                p.boxes(c[None] + Y * .8, [[2.2, .8, 1.5]], X, Y, Z, GREY, .6, rough=.6, metal=.3, fine=.5); p.rods([c + Y * 1.6], [c + Y * 2.8], 1.1, PALE, 14, rough=.5, metal=.3, fine=.4)
        # Two low steps beside the rail.
        for plan, t in (([(9, 962), (26, 938), (39, 842), (31, 842), (22, 925), (9, 948)], .9), ([(8, 925), (18, 905), (24, 860), (8, 860)], .7)):
            q = [(s * x, float(top(x, f)) + .3, f) for x, f in plan]
            if len(plan) > 4:
                for i in range(2): z = [q[i], q[i + 1], q[-2 - i], q[-1 - i]]; p.plates([np.array(z)], unit((s * RISE, 1, .068)), t, PALE, rough=.6, metal=.15, fine=.9)
            else: p.plates([np.array(q)], unit((s * RISE, 1, .068)), t, HULL, rough=.6, metal=.15, fine=.9)
        for x, f, r in ((49, 808, 6), (76, 702, 6), (96, 614, 5), (58, 493, 7), (24, 462, 7), (120, 560, 5), (150, 430, 6), (170, 330, 6), (262, 60, 6), (320, -60, 5), (380, -180, 6), (420, -300, 6), (340, -330, 5), (300, 110, 5), (62, 640, 4), (40, 760, 4)):
            if all(np.hypot(x - a, f - b) > r + 11 for _, a, b, u, _ in GUNS if u > 0): gadget(p, s * x, f, r)
    # The open strip in the top of the crest.
    y = lambda f: float(top(0, f)) + 9
    lean = unit((0, -.0679, 1)); n = unit(np.cross(lean, X)); n = n * np.sign(n[1])
    for f in (764, 742, 721, 703):
        c = np.array([0, y(f) + .2, f])
        p.boxes(c[None], [[7.5, .3, 8.2]], X, n, lean, DARK, .6, rough=.7, metal=.35)
        for e in (-1, 1): p.boxes((c + X * 7.8 * e + n * .6)[None], [[.7, .9, 9]], X, n, lean, PALE, .7, rough=.6, metal=.2, fine=.5); p.boxes((c + lean * 8.8 * e + n * .6)[None], [[8.4, .9, .7]], X, n, lean, PALE, .7, rough=.6, metal=.2, fine=.5)
        k = 26; clutter(p, rng, c + n * .3 + X * rng.uniform(-6, 6, (k, 1)) + lean * rng.uniform(-6.6, 6.6, (k, 1)), X, n, lean, rng.uniform(.5, 2.0, (k, 2)), rng.uniform(.6, 2.6, k), GREY, longest=5)


def gadget(p, x, f, r):
    """Small gear on the hull: a cross of casings with rods and a mast."""
    c = np.array([x, ground(x, f) + .3, f]); s = np.sign(x)
    n = unit((s * RISE, 1, .068)); a = unit(np.cross(Y, n) if False else np.cross(n, Z)); b = unit(np.cross(a, n))
    turn = rng.uniform(-.5, .5); a, b = a * np.cos(turn) + b * np.sin(turn), b * np.cos(turn) - a * np.sin(turn)
    look = dict(rough=.6, metal=.25, fine=.5)
    p.boxes((c + n * r * .10)[None], [[r * .9, r * .10, r * .22]], a, n, b, HULL, .5, **look); p.boxes((c + n * r * .13)[None], [[r * .24, r * .13, r * 1.0]], a, n, b, GREY, .5, **look)
    p.turned(c + n * r * .2, n, np.array([(0, .42), (.12, .42), (.18, .3), (.30, .28), (.34, 0)]) * r, [PALE, HULL, STEEL, PALE], 18, rough=.5, metal=.3, fine=.4)
    for q in (-1, 1): p.rods([c + n * r * .3 + a * r * .3 * q], [c + n * r * .16 + a * r * 1.25 * q], r * .06, STEEL, 8, rough=.5, metal=.5); p.boxes((c + a * r * .8 * q + b * r * .3 + n * r * .16)[None], [[r * .16, r * .16, r * .22]], a, n, b, PALE, .6, **look)
    k = 10; clutter(p, rng, c + a * rng.uniform(-1, 1, (k, 1)) * r + b * rng.uniform(-1, 1, (k, 1)) * r, a, n, b, rng.uniform(.06, .16, (k, 2)) * r, rng.uniform(.06, .2, k) * r, GREY, longest=r * .5)


def trench(p, skin):
    """The slit between the two halves of the hull. In front of the shoulders its machinery stands out into the open, and in a notch further aft hangs a great tractor projector."""
    H = EDGE + RISE * 27.4 - LIP + .3
    for s in (1, -1):
        parts = [(944, 760, 27.4, 24, .9, 1.0, "trench_bow"), (760, 545, 27.4, 24, .9, 1.0, "trench_fore"), (545, 342, 31, 28, .92, 1.5, "trench_works"), (342, 62, 27.4, 24, .9, 1.0, "trench_mid"),
                 (62, 2, 34, 14, .8, 1.3, "trench_notch"), (2, -200, 27.4, 24, .9, 1.0, "trench_aft"), (-200, -404, 27.4, 24, .9, 1.0, "trench_stern")]
        for f1, f0, back, deep, reach, dense, zone in parts:
            a, b = (s * (float(W(f1)) - back), f1), (s * (float(W(f0)) - back), f0)
            trench_wall(p, *((a, b) if s > 0 else (b, a)), (-H, -H), (H, H), deep, 1.0, dense, reach)
            q = [(float(W(f1)) - back - 1, f1), (float(W(f1)) - back + deep * .5, f1), (float(W(f0)) - back + deep * .5, f0), (float(W(f0)) - back - 1, f0)]
            slab(skin, q, s, level(-9.), level(8.), [zone])
        # Behind the corner the slit lies open.
        a, b = (s * (float(W(-400)) - 27), -400), (s * 432, -400)
        trench_wall(p, *((a, b) if s > 0 else (b, a)), (-14, -17), (14, 17), 12, 1, 1.4)
        # The notch: its projector, a floor under it, a room behind.
        c = np.array([s * (float(W(26)) - 15), 0, 25.]); ball_turret(p, skin, c, 8.2, (s, 0, .1), ["trench_notch"])
        p.box(c - X * s * 13, (12, 15, 15), GREY, .8, rough=.6, metal=.25, fine=.7); p.rods([c - X * s * 9], [c - X * s * 6], 6.4, STEEL, 20, rough=.5, metal=.45, fine=.5)
        for y in (-10.6, 10.6): p.box(c + [-s * 3, y, 0], (20, 1.4, 27), HULL, .4, rough=.6, metal=.2, fine=.7)
        for y in (-9.4, 9.4): p.rods([c + [0, y * .55, 0]], [c + [0, y * 1.1, 0]], 3.6, STEEL, 20, rough=.5, metal=.45, fine=.5)
        k = 30; clutter(p, rng, c + np.stack([rng.uniform(-10, 10, k), np.full(k, -9.8), rng.uniform(-16, 16, k)], 1), X, Y, Z, rng.uniform(.4, 1.8, (k, 2)), rng.uniform(.5, 3, k), GREY, longest=4)


def bow(p, skin):
    """The blunt nose: between the two plates a channel with a column of lamps, two stacks of round decks with a projector on each, and leaning casings behind them."""
    look = dict(rough=.58, metal=.24, fine=.7)
    p.box((0, 0, 936), (76, 27, 18), DARK * 1.3, 0, rough=.7, metal=.35, fine=.7)
    for s in (1, -1):
        c = np.array([s * 14.5, 0, 966.])
        prof = [(-13.2, 7), (-12.4, 11.5), (-9.6, 11.5), (-9.2, 9), (-8.4, 9), (-8.0, 12.4), (-5.4, 12.4), (-5.0, 8.6), (-4.0, 8.6), (-3.6, 11.4), (-1.6, 11.4), (-1.2, 7.4), (2.2, 7.0), (2.4, 0)]
        p.turned(c, Y, prof, [STEEL, PALE, HULL, STEEL, HULL, PALE, HULL, STEEL, GREY, PALE, HULL, GREY, STEEL], 40, rough=.55, metal=.22, fine=.7)
        a = np.arange(26) * 2 * np.pi / 26; e = np.stack([np.cos(a), a * 0, np.sin(a)], 1); g = np.stack([-np.sin(a), a * 0, np.cos(a)], 1)
        for y, r in ((-11, 11.6), (-6.7, 12.5), (-2.6, 11.5)): p.boxes(c + e * r + Y * y, [[.35, .12, .7]], g, e, Y, STEEL, .6, **look)
        lit(p, c + e[2:12] * 8.72 + Y * -4.5, g[2:12], e[2:12], Y, .5, .3, 1, AMBER)
        ball_turret(p, skin, c + [0, 7.2, 1], 5.4, (0, 0, 1), ["bow_head"])
        p.rods([c + [0, 1, 0]], [c + [0, 14, 0]], 3.2, STEEL, 18, rough=.5, metal=.45, fine=.5)
        w, u = unit((s * .45, 0, 1)), unit((1, 0, -s * .45))                # leaning ribbed casings beside and behind
        for q, (y, h, l) in enumerate(((-6.0, 4.8, 9.5), (4.6, 4.2, 8.5))):
            o = np.array([s * 26.5, y, 944. - q * 3])
            p.boxes(o[None], [[5, h, l]], u, Y, w, HULL * (1 - .05 * q), .5, **look)
            for t in np.linspace(-l * .8, l * .8, 9): p.boxes((o + w * t + u * s * 5.2)[None], [[.4, .5, h * .86]], w, u * s, Y, PALE, .7, **look)
            for t in np.linspace(-4, 4, 5): p.boxes((o + u * t + w * (l + .2))[None], [[.4, .5, h * .86]], u, w, Y, PALE, .7, **look)
        k = 46; clutter(p, rng, np.stack([s * rng.uniform(4, 34, k), rng.uniform(-13, 13, k), np.full(k, 945.)], 1), X, Z, Y, rng.uniform(.5, 2.2, (k, 2)), rng.uniform(1, 12, k), GREY, longest=6)
        for y in np.linspace(-11, 11, 6): p.rods([(s * 3.9, y, 946)], [(s * 3.9, y, 975)], .5, STEEL, 8, rough=.5, metal=.45)
        for x, w_ in ((3.6, .9), (6.2, .5)): p.boxes([[s * x, 0, 974]], [[w_, 1.6, 13.4]], X, Z, Y, PALE if x < 5 else HULL, .7, **look)
        for t in (.3, .6, .9):                                             # small twin guns on the rim, for the eye
            f = 985 + 15 * (1 - t); x = 27 * t; o = np.array([s * x, float(top(x, f)) + .4, f - 6])
            p.rods([o], [o + Y * 1.8], 1.2, PALE, 12, rough=.5, metal=.3); p.boxes((o + Y * 2.5)[None], [[1.1, .8, 1.5]], X, Y, Z, HULL, .7, **look)
            for q in (-.5, .5): p.rods([o + Y * 2.6 + X * q + Z], [o + Y * 2.9 + X * q + Z * 6], .16, STEEL, 6, rough=.4, metal=.6)
    lit(p, [[0, y, 946.6] for y in np.linspace(-11.4, 11.4, 9)], X, Z, Y, .8, .42, 1, AMBER, True)
    p.box((0, 0, 945.4), (6.6, 27, 1.6), DARK, 0, rough=.6, metal=.4)
    skin.add([(x, y, f) for x in (-36, 36) for y in (-13, 13) for f in (930, 948)], ["bow_head"])
    for s in (1, -1): skin.hull([[(s * 14.5 + 11.5 * np.cos(q), y, 966 + 11.5 * np.sin(q)) for q in np.arange(8) * np.pi / 4] for y in (-13, 2)], ["bow_head"])


# ---- the terraces

D1 = lambda x, f: 105 + (171 - f) * .061 - .155 * np.abs(x)               # heights of the roofs: the low forward one,
D2 = lambda x, f: 139 + (9 - f) * .069 - .185 * np.abs(x)                 # the wide one,
D3 = lambda x, f: 160 + (-20 - f) * .16 - .150 * np.abs(x)                # the front of the top,
D4 = lambda x, f: 185 + (-110 - f) * .048 - .185 * np.abs(x)              # the top,
S1 = lambda x, f: 94 + (-90 - f) * .0634 + .2 * (204 - np.abs(x))         # the terraces beside them,
S2 = lambda x, f: 90 + (-302 - f) * .0876 + .2 * (249 - np.abs(x))        # the blocks behind the great turrets,
S3 = lambda x, f: top(x, f) + 16.5 + .06 * (204 - np.abs(x))              # and the low galleries ahead of them
SEATS = [(233, -120), (233, -169), (233, -218), (233, -267)]


def superstructure(p, skin):
    low = lambda x, f: float(top(x, f)) + 3.0
    ones, twos, sides, blocks = ["terrace_front"], ["terrace_fore", "terrace_aft"], ["side_terrace"], ["aft_block"]
    deck(p, skin, [(0, 170), (14, 168), (107, 130), (163, 11), (163, 0), (0, 0)], D1, low, ones, (0, 1, 2, 3), 7, tier=5.0, clear=[(0, 24, 30), (40, 26, 30)])
    deck(p, skin, [(150, 14), (190, -16), (203, -48), (203, -84), (150, -84)], S3, low, ["side_gallery"], (0, 1, 2), 4.5, 1.0, 20, 6, tier=4.2)
    deck(p, skin, [(150, -84), (204, -84), (204, -98), (204, -302), (204, -452), (160, -466), (150, -466)], S1, low, sides, (0, 1, 2, 3, 4), 6, tier=5.4, kinds=WALLKINDS, smooth=(0, 1))
    deck(p, skin, [(196, -302), (249, -302), (249, -435), (196, -454)], S2, low, blocks, (0, 1, 2), 6, small=9, tier=5.4, smooth=(0,))

    def under_two(x, f):
        if abs(x) < 160 and f > 4: return D1(x, f)
        if f > -84: return float(S3(x, f)) if abs(x) > 160 else D1(x, 9)
        return float(S1(x, f)) if f > -466 else low(x, f)
    deck(p, skin, [(0, 9), (166, 9), (168, 4), (168, -84), (168, -250), (168, -466), (168, -482), (27, -527), (0, -527)], D2, under_two, twos, range(7), 7, tier=5.2, clear=[(0, -10, 30)])
    roof2 = lambda x, f: float(D2(x, f)) - .5
    deck(p, skin, [(0, -20), (111, -20), (111, -107), (0, -107)], D3, roof2, ["top_fore"], (0, 1), 6, small=9, tier=4.8, clear=[(0, -30, 30)])
    deck(p, skin, [(0, -107), (130, -107), (130, -290), (130, -437), (26, -467), (0, -467)], D4, roof2, ["top_terrace"], (1, 2, 3), 7, tier=5.0, clear=[(70, -152, 27), (70, -250, 16), (0, -212, 40), (0, -137, 34), (22, -380, 30), (0, -420, 40)])
    for s in (1, -1):
        # The front of the top terrace: smooth plates that lean back over the roof ahead of it.
        a, b = np.array([0., D4(0, -107) - 1, -107.5]), np.array([s * 130., D4(130, -107) - 1, -107.5])
        c, d = np.array([s * 131., min(D3(111, -94), 1e9) - 2.5, -96.]), np.array([0., D3(0, -94) + .5, -96.])
        armour(p, [a, b, c, d], (0, .5, 1), .55, .8, 40, 9, PALE, along=X)
        for t in (.22, .5, .78): q0, q1 = a + (b - a) * t, d + (c - d) * t; u = unit(q1 - q0); p.boxes(((q0 + q1) / 2)[None] + [0, .4, .5], [[.6, .6, np.linalg.norm(q1 - q0) / 2]], X, unit(np.cross(u, X)) * np.sign(np.cross(u, X)[2] or 1), u, HULL, .7, rough=.6, metal=.2, fine=.5)
        w = unit(np.cross(a - d, X)); skin.add([tuple(q) for q in (a, b, c, d)] + [(0, D3(0, -107) - 1, -107), (s * 130, D2(130, -107), -107)], ["top_fore", "top_terrace"])
        p.quads(np.array([[b, c, [s * 130, D3(111, -107) - 6, -107.5], [s * 130, D3(111, -107) - 6, -107.5]]]), HULL, .7, outward=X[None] * s, rough=.6, metal=.2)
        # Plates and houses on the roofs.
        flat = lambda h: (lambda x, f: float(h(x, f)))
        for h, plan, up, lights, zone in ((D4, [(52, -130), (60, -126), (88, -126), (88, -178), (52, -178)], 3.4, 0, "top_terrace"), (D4, [(52, -240), (88, -240), (88, -254), (80, -262), (52, -262)], 2.6, 0, "top_terrace"), (D4, [(0, -182), (20, -188), (26, -206), (26, -240), (0, -243)], 3.6, 0, "top_terrace"),
                                       (D4, [(0, -118), (14, -118), (22, -130), (22, -166), (0, -166)], 2.8, 0, "top_terrace"), (D3, [(62, -40), (92, -40), (96, -52), (96, -92), (62, -92)], 2.0, 0, "top_fore"), (D2, [(138, -130), (158, -130), (158, -190), (138, -190)], 2.2, 0, "terrace_fore"),
                                       (D2, [(138, -300), (160, -300), (160, -404), (138, -404)], 2.6, 1, "terrace_aft"), (D1, [(74, 96), (92, 88), (104, 60), (74, 60)], 2.4, 0, "terrace_front"), (D1, [(56, 34), (96, 34), (96, 14), (56, 14)], 3.0, 1, "terrace_front"),
                                       (S1, [(176, -230), (194, -230), (194, -262), (176, -262)], 2.0, 0, "side_terrace"), (S1, [(176, -350), (194, -350), (194, -430), (176, -430)], 2.0, 0, "side_terrace")):
            raised(p, skin, plan, s, flat(h), 1, level(up), 1.8, lights, 22, 7, 1.4, [zone], gear=True)
        # Bundles of pipes that run round corners on the top.
        for k in range(4):
            o = 1.7 * k
            pts = [(30 + o, -104 + 58), (30 + o, -58 - o), (44 + o, -72 - o), (72 + o * .5, -72 - o), (72 + o * .5, -100)]
            q = np.array([(s * x, float(D3(x, f)) + 1.0, f) for x, f in pts]); p.rods(q[:-1], q[1:], .55, PALE * .96, 10, rough=.5, metal=.3, fine=.4)
            pts = [(98 + o, -140), (98 + o, -200 - o), (106 + o, -208 - o), (106 + o, -270)]
            q = np.array([(s * x, float(D4(x, f)) + .9, f) for x, f in pts]); p.rods(q[:-1], q[1:], .5, HULL, 10, rough=.5, metal=.3, fine=.4)
        pylon(p, skin, s)
    # Machinery along the ridges, where the two halves of a roof meet.
    for h, f0, f1, k in ((D1, 160, 62, 60), (D2, -2, -16, 12), (D3, -40, -92, 50), (D4, -245, -345, 70)):
        f = rng.uniform(f1, f0, k); x = rng.normal(0, 3.2, k)
        clutter(p, rng, np.stack([x, h(np.abs(x), f), f], 1), X, Y, Z, np.exp(rng.normal(.2, .5, (k, 2))), rng.uniform(.8, 3.6, k), GREY, longest=7)
        for a, b in runs(abs(f0 - f1), 12, 40, 3): beam(p, skin, [(0, h(0, f0 - a) + .2, f0 - a), (0, h(0, f0 - b) + .2, f0 - b)], 1.5, 1.6, HULL)
    prow(p, skin); command_block(p, skin)


def pylon(p, skin, s):
    """The machine in the wall ahead of the great turrets: a wheel in a six-sided frame."""
    c = np.array([s * 186, (float(top(186, -84)) + 3 + float(S1(186, -84))) / 2 + 1.5, -82.4])
    a = np.arange(6) * np.pi / 3 + np.pi / 6
    ring = np.stack([c[0] + 13 * np.cos(a), c[1] + 13 * np.sin(a) * 1.05, np.full(6, c[2])], 1)
    p.boxes((c - Z * .6)[None], [[11, .4, 11.5]], X, Z, Y, DARK * 1.2, .5, rough=.7, metal=.35)
    for q0, q1 in zip(ring, np.roll(ring, -1, 0)):
        d = unit(q1 - q0); p.boxes(((q0 + q1) / 2)[None] + Z * 1.2, [[np.linalg.norm(q1 - q0) / 2 + .8, 1.8, 1.2]], d, Z, np.cross(d, Z), PALE, .7, rough=.55, metal=.2, fine=.6)
        p.rods([q0 + Z * 1.6], [c + unit(q0 - c) * 6 + Z * 1.6], .6, HULL, 10, rough=.5, metal=.35, fine=.4)
    p.turned(c, Z, [(0, 7.4), (2.2, 7.4), (2.6, 6.6), (2.6, 5.4), (1.4, 5.0), (1.4, 2.4), (3.4, 2.0), (3.6, 0)], [HULL, PALE, STEEL, DARK, GREY, HULL, STEEL], 32, rough=.5, metal=.32, fine=.5)
    for w in np.arange(8) * np.pi / 4: p.boxes((c + Z * 1.8 + np.array([np.cos(w), np.sin(w), 0]) * 3.7)[None], [[1.6, .5, .4]], (np.cos(w), np.sin(w), 0), Z, (-np.sin(w), np.cos(w), 0), PALE, .7, rough=.5, metal=.3)
    for q in (-1, 1): p.boxes((c + X * s * -10.5 * 1 + Y * q * 9 + Z * 1)[None], [[3, 1.6, 3]], X, Z, Y, GREY, .5, rough=.6, metal=.25, fine=.5)
    for y in (-4, 0, 4): p.rods([c + X * -s * 12 + Y * y + Z * 3], [c + X * -s * 26 + Y * y + Z * 3], 1.0, STEEL, 12, rough=.5, metal=.45, fine=.4)
    p.boxes((c - X * s * 27 + Z * 2)[None], [[4, 3, 8]], X, Z, Y, HULL, .5, rough=.6, metal=.22, fine=.6)
    skin.add([tuple(c + [x, y, z]) for x in (-12, 12) for y in (-12, 12) for z in (-3, 3)], ["side_terrace", "side_gallery"])


STEPS3 = [(249, 7.5), (223, 11.5), (197, 15.5)]                             # the three turrets in front of the terraces: place, height over the crest


def prow(p, skin):
    """The casemate on the crest that carries three turrets, each firing over the one ahead of it."""
    for s in (1, -1):
        h = lambda x, f: 5.0 + (268 - f) * .105
        raised(p, skin, [(0, 270), (8, 270), (16.5, 258), (17.5, 168), (0, 168)], s, lambda x, f: float(top(0, f)) - 1.5, 1, h, 3.0, 0, 20, 6, 1.6, ["prow_battery"], gear=False)
        w = [(17.6, 256), (18.0, 172)]                                     # its sides: frames, a gate and pipes
        for f in np.arange(252, 172, -9.):
            y = float(top(0, f)); p.boxes([[s * 17.0, y + 3.5, f]], [[.5, .8, 5.5]], Z, X * s, Y, PALE, .7, rough=.6, metal=.2, fine=.5)
        p.boxes([[s * 17.4, float(top(0, 186)) + 4, 186]], [[3.4, .7, 4.6]], Z, X * s, Y, DARK, .5, rough=.6, metal=.4)
        k = 40; f = rng.uniform(172, 256, k); clutter(p, rng, np.stack([np.full(k, s * 16.6), top(0, f) + rng.uniform(0, 7, k), f], 1), Z, X * s, Y, rng.uniform(.4, 1.6, (k, 2)), rng.uniform(.4, 1.8, k), GREY, longest=4)
    for f, up in STEPS3:
        y = float(top(0, f)); a = np.arange(8) * np.pi / 4 + np.pi / 8
        p.turned(np.array([0, y + 2, f]), Y, [(0, 13.6), (up - 3.2, 13.6), (up - 2.8, 12.8), (up - 2.8, 12.0), (up - 2, 11.8), (up - 2, 0)], [HULL, PALE, GREY, STEEL, GREY], 8, rough=.6, metal=.2, fine=.8)
        e, g = np.stack([np.cos(a), a * 0, np.sin(a)], 1), np.stack([-np.sin(a), a * 0, np.cos(a)], 1); w = a + np.pi / 8
        e2, g2 = np.stack([np.cos(w), w * 0, np.sin(w)], 1), np.stack([-np.sin(w), w * 0, np.cos(w)], 1)
        for q in (-2.6, 0, 2.6): p.boxes(np.array([0, y + 2 + up * .4, f]) + e2 * 12.7 + g2 * q, [[.5, .5, up * .28]], g2, e2, Y, PALE, .7, rough=.6, metal=.2, fine=.5)
        skin.hull([[(12.6 * np.cos(q), h, f + 12.6 * np.sin(q)) for q in a] for h in (y - 2, y + up)], ["prow_battery"])


def command_block(p, skin):
    """The middle of the front: leaning buttresses on the low roof, a round post with four barrels, and above it a block with two great smooth plates."""
    for s in (1, -1):
        raised(p, skin, [(0, 62), (14, 62), (46, 26), (46, 9), (0, 9)], s, lambda x, f: float(D1(x, f)), 1, lambda x, f: 7.5 - .07 * (np.asarray(f, float) - 9), 5.0, 0, 24, 7, 1.3, ["command_block"])
        # Leaning plates, each with a round mark, beside five upright pipes.
        lo, hi, x0, x1 = np.array([0, 139.5, 15.]), np.array([0, 160.5, -9.]), 4.4, 27.
        u = unit(hi - lo); n = unit(np.cross(u, X)); n = n * np.sign(n[2]); H = np.linalg.norm(hi - lo)
        q = [lo + X * s * x0, lo + X * s * x1, hi + X * s * (x1 - 3), hi + X * s * x0]
        cladding(p, rng, q, n, PALE, 40, 16, along=X, lifts=(.05, .08, .1, .14), gap=.12, spread=.02)
        m = [lo + u * 2.2 + X * s * (x0 + 1.6), lo + u * 2.2 + X * s * (x1 - 2.4), hi - u * 2.6 + X * s * (x1 - 5.2), hi - u * 2.6 + X * s * (x0 + 1.6)]
        p.plates([np.array(m)], n, 1.1, PALE, rough=.55, metal=.15, fine=.8)
        for z in (.72, .3): p.turned(lo + u * H * z + X * s * (x0 + x1) / 2 + n * 1.1, n, [(0, 1.6), (.3, 1.6), (.3, 1.2), (.1, 1.1), (.1, 0)], [PALE, STEEL, HULL, GREY], 20, rough=.5, metal=.3)
        side = [q[1], q[2], q[2] - [0, 24, 0], q[1] - [0, 6, 0]]
        p.quads(np.array([[q[1], q[2], q[2] - Y * 20, q[1] - Y * 1.0]]), HULL, .7, outward=X[None] * s, rough=.6, metal=.2, fine=.8)
        k = 20; clutter(p, rng, hi + X * s * rng.uniform(2, 24, (k, 1)) - Z * rng.uniform(1, 9, (k, 1)) - Y * 1.0, X, Y, Z, rng.uniform(.5, 2.4, (k, 2)), rng.uniform(1, 4.5, k), GREY, longest=6)
        for x in (12, 20): p.rods([hi + X * s * x - Y * 1], [hi + X * s * x - Y * 1 + Y * 5 - Z * 2], 1.6, PALE, 14, rough=.5, metal=.3, fine=.4)
        skin.add([tuple(z) for z in q] + [(s * x0, 138, -9), (s * 27, 136, -9), (s * x0, 138, 12), (s * 27, 136, 12)], ["command_block"])
    for x in np.linspace(-3, 3, 5):
        a = lo + X * x + n * .8; p.rods([a], [a + u * H * 1.04], .52, STEEL if abs(x) % 3 else PALE, 12, rough=.5, metal=.35, fine=.4)
    p.quads(np.array([[lo - X * 4.4, lo + X * 4.4, hi + X * 4.4, hi - X * 4.4]]), DARK, .5, outward=n[None], rough=.7, metal=.35)
    skin.add([(x, y, f) for x in (-4.4, 4.4) for y, f in ((139, 14), (160, -9), (138, -9))], ["command_block"])
    c = np.array([0, float(D1(0, 30)) + 6.4, 30.])
    p.turned(c, Y, [(0, 13), (1.6, 13), (2.0, 12), (2.0, 10.4), (9, 9.4), (9.4, 10.2), (11, 10.2), (11.4, 9), (11.4, 0)], [STEEL, PALE, HULL, GREY, HULL, PALE, PALE, STEEL], 32, rough=.55, metal=.22, fine=.7)
    for s in (1, -1):
        side = [(-6.4, 11.4), (-6.8, 15.4), (-3.6, 18.6), (2.6, 18.2), (6.4, 14.6), (6.6, 11.4)]
        q = np.array([c + [s * (6.6 - .10 * (h - 11.4)), h, f] for f, h in side]); p.quads(np.array([q[[0, 1, 4, 5]], q[[1, 2, 3, 4]]]), PALE, .9, outward=np.repeat((X * s)[None], 2, 0), rough=.55, metal=.2, fine=.6)
        for (f0, h0), (f1, h1), a0, a1 in zip(side, side[1:], q, q[1:]):
            b0, b1 = c + [0, h0, f0], c + [0, h1, f1]; out = np.array([0, f0 - f1, h1 - h0]) * -1; cladding(p, rng, [b0, a0, a1, b1], out if out @ ((a0 + a1) / 2 - c - [0, 14, 0]) > 0 else -out, HULL, 6, 2, along=X, lifts=(.05, .1, .16, .24), gap=.1, spread=.04, fine=.5)
        p.turned(c + [s * 6.4, 14.4, 1], (s, 0, 0), [(0, 2.4), (.8, 2.4), (1.0, 1.8), (.7, 1.4), (.7, .7), (1.2, .6), (1.2, 0)], [PALE, PALE, STEEL, DARK, STEEL, STEEL], 20, rough=.45, metal=.4, fine=.4)
    for x in (-3.6, -1.2, 1.2, 3.6):
        a = c + [x, 14.6, 4]; b = a + unit((0, .62, .78)) * 13; p.rods([a], [b], .62, STEEL, 12, rough=.45, metal=.45, fine=.4); p.rods([a], [a + (b - a) * .4], .95, PALE, 12, rough=.5, metal=.3, fine=.4); p.rods([b - (b - a) * .1], [b], .85, STEEL, 12, rough=.45, metal=.5)
    w = np.arange(12) * np.pi / 6; e, g = np.stack([np.cos(w), w * 0, np.sin(w)], 1), np.stack([-np.sin(w), w * 0, np.cos(w)], 1)
    p.boxes(c + e * 9.9 + Y * 5.4, [[1.3, .5, 2.4]], g, e, Y, GREY, .6, rough=.6, metal=.25, fine=.5); lit(p, c + e * 10.5 + Y * 5.4, g, e, Y, .7, .4, 1, WHITE)
    skin.hull([[tuple(c + [r * np.cos(q), y, r * np.sin(q)]) for q in np.arange(8) * np.pi / 4] for y, r in ((-2, 13), (2, 11), (17, 9))], ["command_block"])


# ---- the tower


NECK = 25.0


def neck(p, skin):
    """The great fin that carries the command head."""
    look = dict(rough=.6, metal=.2, fine=.7)
    main = [(-404, 118), (-404, 284), (-472, 281), (-583, 139), (-598, 118)]
    fore = [(-337, 160), (-337, 229), (-404, 229), (-404, 160)]
    for s in (1, -1):
        for outline in (main, fore):
            armour(p, [(s * NECK, h, f) for f, h in outline], (s, 0, 0), .6, 1.2, 40, 10, HULL, along=Z, lights=.8)
        for h, f0, f1 in ((178, -350, -548), (204, -350, -530), (229, -345, -510), (256, -408, -490)):      # long rails round it
            p.boxes([[s * (NECK + .6), h, (f0 + f1) / 2]], [[(f0 - f1) / 2, .7, .7]], Z, X * s, Y, PALE, .7, **look)
        for f in (-352, -372, -392, -424, -450): p.boxes([[s * (NECK + .5), 214 if f > -404 else 250, f]], [[.8, .8, 13 if f > -404 else 26]], Z, X * s, Y, HULL, .7, **look)
        # A grille of louvres at its foot, and a vent above it.
        p.boxes([[s * (NECK + .2), 142, -556]], [[19, .4, 7]], Z, X * s, Y, DARK * 1.2, .5, rough=.6, metal=.4)
        for y in np.linspace(136, 148, 8): p.boxes([[s * (NECK + .7), y, -556]], [[18.4, .7, .4]], Z, unit((s, -.5, 0)), Y, GREY, .6, **look)
        for z in (-575.6, -536.4): p.boxes([[s * (NECK + .7), 142, z]], [[.8, .8, 7.8]], Z, X * s, Y, PALE, .7, **look)
        skin.add([(q, h, f) for q in (0, s * NECK) for f, h in main], ["tower_neck", "tower_back"]); skin.add([(q, h, f) for q in (0, s * NECK) for f, h in fore], ["tower_neck"])
    # The front of the fin, in two steps: shafts, ladders and pipes.
    gallery(p, (-NECK, -336.5), (NECK, -336.5), (192, 192), (229, 229), 3.5, 1.2, 6)
    gallery(p, (-NECK, -403.5), (NECK, -403.5), (229, 229), (284, 284), 3.0, 1.0, 7)
    # The back: two rails with ribbed bands between them, a slot with machinery below.
    lo, hi = np.array([0, 139., -583]), np.array([0, 281., -472])
    up = unit(hi - lo); n = unit(np.cross(X, up)); n = n if n[2] < 0 else -n; H = np.linalg.norm(hi - lo)
    at = lambda t, x, o=0.: lo + up * np.reshape(t, (-1, 1)) * H + X * np.reshape(x, (-1, 1)) + n * np.reshape(o, (-1, 1))
    p.quads(at([0, 0, 1, 1], [-NECK, NECK, NECK, -NECK], -2.5)[None], DARK * 1.4, .6, outward=n[None], rough=.7, metal=.3, fine=.8)
    for s in (1, -1):
        for x, w, h, tone in ((NECK - 2.4, 2.4, 2.6, PALE), (13.5, 1.2, 1.7, HULL), (4.2, .9, 1.3, HULL)): p.boxes(at(.5, s * x, 0), [[w, h, H / 2]], X, n, up, tone, .8, **look)
        t = np.linspace(.20, .97, 46); p.boxes(at(t, s * 18, -.8), [[3.4, 1.0, .9]], X, n, up, HULL, .7, **look)
        t = np.linspace(.42, .97, 24); p.boxes(at(t, s * 8.9, -.8), [[3.3, .8, 1.5]], X, n, up, GREY, .7, **look)
        lit(p, at(np.linspace(.3, .9, 14), s * 13.5, 1.8), X, n, up, .4, .4, .9)
        k = 46; clutter(p, rng, at(rng.uniform(.22, .98, k), s * rng.uniform(5, 21, k), .4), X, n, up, rng.uniform(.4, 1.4, (k, 2)), rng.uniform(.4, 1.8, k), GREY, longest=4)
    p.boxes(at(.16, 0, -.4), [[NECK - 5, 1.4, 5.0]], X, n, up, DARK, .5, rough=.6, metal=.4); p.boxes(at(np.array([.12, .20]), 0, .8), [[NECK - 4, 1.2, 1.0]], X, n, up, PALE, .7, **look)
    k = 80; clutter(p, rng, at(rng.uniform(.0, .38, k), rng.uniform(-20, 20, k), -1.5), X, n, up, np.exp(rng.normal(.1, .5, (k, 2))), rng.uniform(1, 4, k), GREY, longest=8)
    gallery(p, (NECK, -598), (-NECK, -598), (122, 122), (139, 139), 2.5, 1.0, 5, crown=False)
    armour(p, [(-NECK, 139, -598.5), (NECK, 139, -598.5), (NECK, 139.5, -582), (-NECK, 139.5, -582)], Y, .4, 1, 16, 5, HULL, along=X, lights=0); armour(p, [(-NECK, 284, -403), (NECK, 284, -403), (NECK, 281, -473), (-NECK, 281, -473)], Y, .6, 1.4, 24, 7, HULL, along=Z, lights=.4)
    for s in (1, -1): p.boxes([[s * (NECK - .8), 283.4, -438]], [[.9, .9, 35]], X, Y, Z, PALE, .7, **look)
    skin.add([(x, h, f) for x in (-NECK, NECK) for h, f in ((118, -598), (139, -598), (139, -580), (118, -580))], ["tower_back"])


HEAD = {"tm": (0, 300), "tc": (131, 281), "bc": (131, 243), "bm": (0, 226)}
FACE = -289.0
brow = lambda x: 300 - 19 * np.abs(x) / 131
chin = lambda x: 226 + 17 * np.abs(x) / 131


def head(p, skin):
    """The command head: a wide lens, sharp at the ends, with a face full of machinery between two sloping beams."""
    look = dict(rough=.6, metal=.2, fine=.7)
    front = {k: FACE - 1.5 for k in HEAD}; rear = {"tm": -387, "tc": -366, "bc": -366, "bm": -387}
    P = lambda k, s, z, d=0.: np.array([s * HEAD[k][0], HEAD[k][1], z[k] + d], float)
    for s in (1, -1):
        clear = [((s * 102, float(brow(102)), -324), 20), ((s * 14, 298, -324), 26)]
        armour(p, [P("tm", s, front), P("tc", s, front), P("tc", s, rear), P("tm", s, rear)], Y, .6, 1.1, 30, 8, HULL, along=X, clear=clear, lights=.4)
        armour(p, [P("bm", s, front), P("bc", s, front), P("bc", s, rear), P("bm", s, rear)], -Y, .6, .8, 44, 12, HULL * .97, along=X, lights=.5)
        armour(p, [P("tc", s, front), P("bc", s, front), P("bc", s, rear), P("tc", s, rear)], (s, 0, 0), .5, 1.6, 22, 6, HULL, along=Z)
        armour(p, [P("tm", s, rear), P("tc", s, rear), P("bc", s, rear), P("bm", s, rear)], (0, 0, -1), .6, 1.6, 28, 7, HULL, along=X, lights=1.2)
        for t in (.06, .5, .94):                                          # frames on its ends
            a, b = P("tc", s, front) * (1 - t) + P("tc", s, rear) * t, P("bc", s, front) * (1 - t) + P("bc", s, rear) * t
            p.boxes(((a + b) / 2 + X * s * 1.0)[None], [[1.0, 1.4, 18.2]], Z, X * s, Y, PALE, .7, **look)
        for y in (249, 275): p.boxes([[s * 132, y, -328]], [[36, 1.2, .7]], Z, X * s, Y, HULL, .7, **look)
        # Behind: a louvred box where the fin meets it, and slanted frames.
        e = unit(P("tc", s, rear) - P("tm", s, rear)); n = unit(np.cross(e, Y)); n = n if n[2] < 0 else -n
        for x, y, w, h in ((62, 268, 15, 9), (98, 263, 11, 8)):
            c = np.array([s * x, y, -387 + 21 * x / 131]); e2 = unit([e[0], 0, e[2]])
            p.boxes((c + n * 1.4)[None], [[w, 1.6, h]], e2, n, Y, GREY, .6, **look)
            for q in np.linspace(-h * .8, h * .8, 7): p.boxes((c + n * 3.2 + Y * q)[None], [[w * .92, .5, .45]], e2, n, Y, PALE, .7, **look)
        for x in (26, 44, 80, 114): c = np.array([s * x, (brow(x) + chin(x)) / 2, -387 + 21 * x / 131]); p.boxes((c + n * .9)[None], [[1.1, 1.0, (brow(x) - chin(x)) / 2]], unit([e[0], 0, e[2]]), n, Y, PALE, .7, **look)
        for x0, x1 in ((0, 48), (48, 131)):
            r = lambda x: -387 + 21 * x / 131
            skin.add([(s * x, float(h(x)), f) for x in (x0, x1) for h in (brow, chin) for f in (FACE - 1, r(x))], ["bridge", "head_wing"])
        face(p, s)
    # What joins the head to the fin.
    for s in (1, -1):
        armour(p, [(s * 21, 231, -376), (s * 21, 280, -376), (s * 21, 280, -405), (s * 21, 231, -405)], (s, 0, 0), .5, 1.2, 14, 5, GREY, along=Z)
        for f in (-389, -397): p.boxes([[s * 21.6, 256, f]], [[.9, .8, 24]], Z, X * s, Y, PALE, .7, **look)
    armour(p, [(-21, 280, -376), (21, 280, -376), (21, 280, -405), (-21, 280, -405)], Y, .5, 1, 14, 5, HULL, along=X, lights=0); armour(p, [(-21, 231, -376), (21, 231, -376), (21, 231, -405), (-21, 231, -405)], -Y, .5, 1, 14, 5, GREY, along=X, lights=0)
    skin.add([(x, y, f) for x in (-21, 21) for y in (231, 280) for f in (-380, -405)], ["bridge", "tower_neck"])
    shield_domes(p, skin); scanner(p, skin)


def face(p, s):
    """One half of the front of the head."""
    look = dict(rough=.6, metal=.2, fine=.7)
    E = (((0, FACE), (128, FACE)) if s > 0 else ((-128, FACE), (0, FACE)))
    lo, hi = (chin(0) + 9, chin(128) + 6), (brow(0) - 9, brow(128) - 6)
    gallery(p, *E, lo if s > 0 else lo[::-1], hi if s > 0 else hi[::-1], 8.0, 1.6, 6.2, dict(rooms=.24, blocks=.28, louvre=.10, works=.18, panels=.06, tanks=.05, drums=.05, guns=.04), crown=False)
    B = lambda x, h, o=0.: np.array([s * x, h, FACE + o], float)
    def bar(x0, h0, x1, h1, w, o0, o1, tone=PALE):
        a, b = B(x0, h0), B(x1, h1); d = unit(b - a); u = np.cross(Z, d); u = u if u[1] > 0 else -u
        p.boxes(((a + b) / 2 + Z * (o0 + o1) / 2)[None], [[np.linalg.norm(b - a) / 2, (o1 - o0) / 2, w]], d, Z, u, tone, .7, **look)
        return a, b, d, u
    # The brow: a beam, a row of rooms under it, a second beam. The chin: plates, and a rail with long slots.
    bar(0, brow(0) - 1.6, 131, brow(131) - 1.6, 1.7, -9, 1.2); bar(0, brow(0) - 8.6, 131, brow(131) - 7.2, .7, -9, .6, HULL)
    a, b, d, u = bar(0, brow(0) - 5.1, 130, brow(130) - 4.4, 2.0, -8, -1.4, GREY)
    for x0, x1 in runs(128, 6, 24, 2.0):
        q = np.arange(x0 + 1.5, x1 - .5, 1.7)
        if rng.random() < .75: lit(p, np.array([B(x, brow(x) - 5 + .3, -1.3) for x in q]), d, Z, u, .5, .4, 1, mood(1, .8)[0])
        p.boxes(B(x1, brow(x1) - 5, -.9)[None], [[.5, .7, 2.1]], d, Z, u, PALE, .7, **look)
    bar(0, chin(0) + 1.6, 131, chin(131) + 1.6, 1.8, -9, 1.0)
    a, b, d, u = bar(26, chin(26) + 6.8, 131, chin(131) + 4.6, 1.8, -9, .4, HULL)
    for x in np.arange(32, 122, 8.4): p.boxes(B(x, chin(x) + 6.8 - (x - 26) * .021, .5)[None], [[3.0, .15, .65]], d, Z, u, DARK, .6, rough=.6, metal=.4)
    bar(131, chin(131), 131, brow(131), 1.6, -9, 1.2)
    # Three great frames with dark panes, and casings of different depth.
    for x, y, w, h, o in ((46, 262, 9.5, 8.0, 1.8), (78, 262, 9.0, 7.6, 1.4), (107, 262, 8.6, 7.0, .8)):
        p.boxes(B(x, y, o / 2 - 3)[None], [[w, o / 2 + 3, h]], X, Z, Y, HULL, .7, **look)
        p.boxes(B(x, y, o + .1)[None], [[w - 1.5, .12, h - 1.6]], X, Z, Y, rgb("#1a2024"), .8, rough=.25, metal=.5)
        for q in (-1, 1):
            p.boxes(B(x + q * (w - .8), y, o + .4)[None], [[.8, .6, h]], X, Z, Y, PALE, .7, **look); p.boxes(B(x, y + q * (h - .8), o + .4)[None], [[w, .6, .8]], X, Z, Y, PALE, .7, **look)
            p.boxes(B(x + q * w * .31, y, o + .3)[None], [[.35, .3, h - 1.6]], X, Z, Y, HULL, .7, **look)
        k = 12; clutter(p, rng, np.array([B(x + a_, y + b_, o + .2) for a_, b_ in zip(rng.uniform(-w * .75, w * .75, k), rng.uniform(-h * .7, h * .7, k))]), X, Z, Y, rng.uniform(.3, 1.3, (k, 2)), rng.uniform(.3, 1.4, k), GREY, longest=3)
        lit(p, np.array([B(x + a_, y - h - 1.6, .3) for a_ in np.linspace(-w * .7, w * .7, 7)]), X, Z, Y, .45, .32, 1, WHITE)
    for x, y, w, h, o in ((27, 268, 6.5, 9, 3.4), (62, 254, 5.5, 7, 3.0), (93, 268, 5.0, 6, 2.6), (121, 260, 5.0, 10, 2.0), (30, 246, 9, 4, 4.0)):
        p.boxes(B(x, y, o / 2 - 3)[None], [[w, o / 2 + 3, h]], X, Z, Y, PALE * rng.uniform(.93, 1), .6, **look)
        for q in np.linspace(-h * .7, h * .7, max(3, int(h / 1.6))): p.boxes(B(x, y + q, o + .2)[None], [[w * .84, .3, .3]], X, Z, Y, HULL, .7, **look)
        p.boxes(B(x, y + h + .5, o / 2)[None], [[w * .7, o / 2, .8]], X, Z, Y, GREY, .6, **look)
    # The bridge in the middle, over a ribbed grille.
    p.boxes(B(6, 270, 1.0)[None], [[6, 5.4, 12.5]], X, Z, Y, HULL, .7, **look); p.boxes(B(14.6, 266, -.4)[None], [[3.2, 4, 10]], X, Z, Y, GREY * 1.08, .6, **look)
    p.boxes(B(5.4, 284.6, 3.0)[None], [[5.4, 5.4, 1.4]], X, Z, Y, PALE, .7, **look); p.boxes(B(5.0, 276.2, 6.5)[None], [[5.0, 1.0, 2.3]], X, Z, Y, rgb("#10161a"), .8, rough=.2, metal=.5)
    lit(p, np.array([B(x, 276.4, 7.6) for x in (.75, 2.25, 3.75, 5.25, 6.75, 8.25)]), X, Z, Y, .58, 1.1, 1, BLUE, True)
    p.boxes(B(5.8, 273.2, 7.6)[None], [[5.8, 1.6, .5]], X, Z, Y, PALE, .7, **look); p.boxes(B(5.8, 279.2, 7.2)[None], [[5.8, 1.4, .5]], X, Z, Y, PALE, .7, **look)
    for x in np.arange(.9, 11, 1.8): p.boxes(B(x, 264.6, 6.9)[None], [[.5, .7, 6.4]], X, Z, Y, PALE, .6, **look)
    lit(p, np.array([B(x, y, 3.7) for x in (12.8, 14.6, 16.4) for y in (259.6, 262.4, 269, 271.8)]), X, Z, Y, .5, .4, 1, WHITE)
    for x in np.arange(1.2, 26, 2.4): p.boxes(B(x, 238.5, .8)[None], [[.6, 1.4, 3.2]], X, Z, Y, PALE, .6, **look)
    p.boxes(B(13, 242.6, .8)[None], [[13, 1.6, .7]], X, Z, Y, HULL, .7, **look); p.boxes(B(13, 234.6, .8)[None], [[13, 1.6, .7]], X, Z, Y, HULL, .7, **look)


def shield_domes(p, skin):
    """Shield generator domes: balls of flat plates with a belt, on a ring of struts, with antennae round them."""
    b = bmesh.new(); bmesh.ops.create_icosphere(b, subdivisions=2, radius=1.0)
    ball = np.array([[q.co[:] for q in f.verts] for f in b.faces]); b.free()
    for s in (1, -1):
        c = np.array([s * 102.0, 312, -324]); r = 16.2; q = ball * r
        m = q.mean(1, keepdims=True); n = m[:, 0] / np.linalg.norm(m[:, 0], axis=1, keepdims=True)
        p.quads(np.concatenate([q, q[:, 2:]], 1) + c, STEEL * .7, 1, outward=n, rough=.6, metal=.3)
        plate = m + (q - m) * .955 + n[:, None] * .28
        p.quads(np.concatenate([plate, plate[:, 2:]], 1) + c, kit.tones(rng, len(q), PALE, .045), 1, outward=n, rough=.5, metal=.15, fine=.5)
        pick = np.flatnonzero(rng.random(len(q)) < .3); t = unit(np.cross(n[pick], Y + X * .01))
        p.boxes((m[pick, 0] + n[pick] * .4 + c), np.stack([rng.uniform(.5, 1.5, len(pick)), np.full(len(pick), .22), rng.uniform(.3, .9, len(pick))], 1), t, n[pick], np.cross(t, n[pick]), HULL, .8, rough=.5, metal=.2, fine=.3)
        a = np.arange(48) * np.pi / 24; e, g = np.stack([np.cos(a), a * 0, np.sin(a)], 1), np.stack([-np.sin(a), a * 0, np.cos(a)], 1)
        p.boxes(c + e * r * 1.0 + Y * .4, [[1.0, .5, .55]], g, e, Y, GREY, .7, rough=.5, metal=.3, fine=.3)               # the belt, with sensors on it
        for w in e[2::6]: k = np.cross(w, Y); p.boxes((c + w * (r + .9) + Y * .4)[None], [[1.5, .9, 1.1]], k, w, Y, STEEL, .6, rough=.5, metal=.4, fine=.4); p.rods([c + w * (r + 1.4) + Y * .4], [c + w * (r + 2.4) + Y * .4], .6, DARK * 1.5, 10, rough=.4, metal=.5)
        foot = float(brow(102.0)); a = np.arange(10) * np.pi / 5
        circle = lambda rad, h: np.stack([c[0] + rad * np.cos(a), np.full(10, float(h)), c[2] + rad * np.sin(a)], 1)
        p.rods(circle(13.2, foot - 2), circle(13.2, 307), .75, PALE, 10, rough=.45, metal=.4); p.rods(circle(9.5, foot - 2), np.roll(circle(9.5, 300), 1, 0), .4, STEEL, 8, rough=.45, metal=.5)
        for h in (foot + 6, 299): p.rods(circle(13.2, h), np.roll(circle(13.2, h), 1, 0), .4, HULL, 8, rough=.45, metal=.4)
        p.turned(np.array([c[0], foot - 3, c[2]]), Y, [(0, 17.4), (2.6, 17.4), (3.2, 16.4), (3.2, 14.6), (4.4, 14.2), (4.4, 0)], [HULL, PALE, HULL, GREY, GREY], 32, rough=.6, metal=.2, fine=.6)
        k = 40; w = rng.uniform(0, 2 * np.pi, k); rr = rng.uniform(1, 11, k); clutter(p, rng, np.stack([c[0] + rr * np.cos(w), np.full(k, foot + 1.4), c[2] + rr * np.sin(w)], 1), X, Y, Z, rng.uniform(.5, 1.6, (k, 2)), rng.uniform(1.5, 9, k), GREY, longest=3)
        for w in a + .31:                                                 # antennae
            o = np.array([c[0] + 15.8 * np.cos(w), foot, c[2] + 15.8 * np.sin(w)]); h = rng.uniform(9, 17)
            p.rods([o], [o + Y * h], .28, STEEL, 8, rough=.4, metal=.5); p.rods([o], [o + Y * h * .35], .55, PALE, 8, rough=.5, metal=.3)
        a8 = np.arange(8) * np.pi / 4
        skin.hull([[(c[0] + q * np.cos(w), c[1] + h, c[2] + q * np.sin(w)) for w in a8] for h, q in ((-r, 5), (-r * .7, r * .76), (0, r * 1.05), (r * .7, r * .76), (r, 4))], ["dome"])
        skin.hull([[(c[0] + 15.5 * np.cos(w), h, c[2] + 15.5 * np.sin(w)) for w in a8] for h in (foot - 3, foot + 2)], ["dome"]); skin.hull([[(c[0] + 12.5 * np.cos(w), h, c[2] + 12.5 * np.sin(w)) for w in a8] for h in (foot + 2, 302)], ["dome"])


def scanner(p, skin):
    """The tractor beam targeting array between the domes: crossed arms with a comb of receivers at their ends, on a braced foot."""
    look = dict(rough=.5, metal=.28, fine=.5); f = -320.0; mid = np.array([0, 318.6, f])
    p.box((0, 299.5, f - 6), (30, 6, 44), GREY, .8, rough=.6, metal=.25, fine=.7); p.box((0, 303.4, f), (13, 4, 18), HULL, .5, **look)
    for s in (1, -1):
        for x, z, w, l in ((21, -306, 7, 9), (24, -334, 8, 11)):
            c = np.array([s * x, float(brow(x)) + 1.6, z]); p.box(c, (2 * w, 4, 2 * l), HULL, .6, **look)
            k = 20; clutter(p, rng, c + Y * 2 + np.stack([rng.uniform(-w * .8, w * .8, k), np.zeros(k), rng.uniform(-l * .8, l * .8, k)], 1), X, Y, Z, rng.uniform(.4, 1.5, (k, 2)), rng.uniform(.5, 2.6, k), GREY, longest=4)
        for z in (-8, 8): p.rods([[s * 20, brow(20), f + z]], [[s * 3, 312, f + z * .3]], .8, STEEL, 10, rough=.45, metal=.5)
        for up in (1, -1):                                                 # the arms, and the combs they carry
            tip = 328.0 if up > 0 else 308.6
            for z in (-7.5, 7.5):
                a, b = mid + [s * 5, up * 1.6, z * .5], np.array([s * 27, tip - up * .8, f + z]); d = unit(b - a); u = np.cross(Z, d)
                p.boxes(((a + b) / 2)[None], [[np.linalg.norm(b - a) / 2, 1.1, 1.0]], d, Z, u, PALE, .7, **look)
            p.boxes([[s * 23.5, tip, f]], [[22.5, .8, 11]], X, Y, Z, PALE, .8, **look)
            p.boxes([[s * 23.5, tip + up * .9, f]], [[20.5, .3, 8.6]], X, Y, Z, GREY, .7, **look)
            for z in (-10.4, 10.4): p.boxes([[s * 23.5, tip + 1.7, f + z]], [[21, 1.6, .5]], X, Y, Z, HULL, .7, **look); p.boxes(np.stack([s * np.linspace(3, 44, 12), np.full(12, tip + 1.6), np.full(12, f + z)], 1), [[.6, 2.0, 1.1]], X, Y, Z, PALE, .7, **look)
            p.boxes(np.stack([s * np.linspace(4, 43, 9), np.full(9, tip + 1.2), np.full(9, f)], 1), [[.4, .9, 9.6]], X, Y, Z, HULL, .7, **look)
        p.boxes((mid + X * s * 8.6)[None], [[1.4, 3.8, 5]], X, Y, Z, HULL, .7, **look)
        for z in (-5.4, 5.4): p.boxes((mid + X * s * 10.4 + Z * z)[None], [[.8, 4.6, .7]], X, Y, Z, PALE, .7, **look)
    p.box(mid, (15, 6.4, 9), GREY, .7, **look)
    p.turned(mid + Z * 4.4, Z, [(0, 2.8), (1.4, 2.8), (2.2, 2.0), (2.6, 0)], [PALE, HULL, PALE], 20, **look)
    p.rods([[0, 303, f]], [mid], 2.6, STEEL, 16, rough=.45, metal=.5)
    skin.add([(x, y, z) for x in (-46, 46) for y in (326.8, 330.4) for z in (f - 11, f + 11)], ["scanner"]); skin.add([(x, y, z) for x in (-46, 46) for y in (307.4, 311) for z in (f - 11, f + 11)], ["scanner"])
    skin.add([(x, y, z) for x in (-11, 11) for y in (311, 327) for z in (f - 6, f + 6)], ["scanner"]); skin.add([(x, y, z) for x in (-14, 14) for y in (297, 308) for z in (f - 24, f + 12)], ["scanner"])


# ---- the stern

# Nozzles: middle, radius, where they begin and end, zone.
DRIVES = [(0, -2, 50, -487, -550, "engine_centre"), (221, -2, 50, -487, -550, "engine_outer"), (110, 38, 31.5, -490, -534, "engine_small"), (110, -40, 31.5, -490, -534, "engine_small")]
high = lambda x, f: float(top(x, f)) - LIP - .5
deep = lambda x, f: float(bottom(x, f)) + LIP + .5


def nozzle(p, skin, x, y, r, f0, f1, zone):
    """A main engine: a bell like half an egg, a ring of slots before the lip, long ribs inside, and a bright core. The small ones are plain cones."""
    c = np.array([x, y, f0], float); long = f0 - f1; big = r > 40
    blue = [rgb("#1b3044"), rgb("#2f64a0"), rgb("#7fb6f0"), rgb("#e2f1ff")]
    if big:
        prof = [(-.03, .40), (.02, .56), (.10, .72), (.22, .86), (.36, .95), (.52, 1.0), (.66, 1.0), (.665, .955), (.735, .955), (.74, 1.0), (.90, .985), (1.0, .955), (1.0, .915), (.74, .87), (.52, .74), (.32, .56), (.16, .38), (.12, .37), (.12, .30), (.06, .28), (.05, 0)]
        tones_ = [STEEL, HULL, PALE, PALE, PALE, PALE, PALE, DARK, STEEL, PALE, PALE, PALE, GREY, GREY * .8, blue[0], blue[0], blue[1], STEEL, blue[2], blue[3]]
        glow = [0] * 12 + [.01, .05, .12, .24, .50, .3, .95, 1.0]
    else:
        prof = [(-.05, .52), (.02, .62), (.05, .60), (.07, .66), (.50, .88), (.96, 1.0), (1.0, 1.0), (1.0, .945), (.55, .80), (.34, .68), (.32, .60), (.14, .56), (.12, .34), (.05, .32), (.04, 0)]
        tones_ = [STEEL, PALE, STEEL, PALE, PALE, PALE, HULL, GREY * .8, blue[0], blue[0], blue[0], blue[1], blue[2], blue[3]]
        glow = [0] * 7 + [.02, .07, .14, .28, .55, .95, 1.0]
    p.turned(c, -Z, np.array(prof) * [long, r], tones_, 96 if big else 64, rough=.42, metal=.42, fine=.8, glow=glow)
    k = 24 if big else 18; a = np.arange(k) * 2 * np.pi / k
    d, e = np.stack([np.cos(a), np.sin(a), a * 0], 1), np.stack([-np.sin(a), np.cos(a), a * 0], 1)
    at = lambda t, q: c + d * (r * q) - Z * (long * t)
    if big:
        p.boxes(at(.70, .975), [[r * .022, r * .03, long * .05]], e, d, Z, PALE, .7, rough=.45, metal=.35, fine=.4)              # clamps across the slots
        for q in (.10, .36, .52): r0 = float(np.interp(q, [z[0] for z in prof[:7]], [z[1] for z in prof[:7]])) * r; p.turned(c - Z * long * q, -Z, [(-.7, r0 - .4), (0, r0 + .55), (.7, r0 + .2)], HULL, 96, rough=.45, metal=.4, fine=.5)
        p.boxes(at(.44, .985)[::3], [[.35, .5, long * .24]], e[::3], d[::3], Z, HULL, .7, rough=.45, metal=.4, fine=.5)
        for (t0, q0), (t1, q1), shade in (((.995, .912), (.74, .868), GREY), ((.74, .868), (.52, .738), GREY * .8), ((.52, .738), (.33, .565), rgb("#46617c"))):
            A, B = at(t0, q0), at(t1, q1); D = unit(B - A); N = np.cross(e, D); N = N * -np.sign(np.sum(N * d, 1, keepdims=True))
            p.boxes((A + B) / 2 + N * .35, [[r * .009, r * .02, np.linalg.norm(B - A, axis=1)[0] / 2 + .2]], e, N, D, shade, .6, rough=.4, metal=.5, glow=.03)
        a2 = np.arange(12) * np.pi / 6 + .1; d2, e2 = np.stack([np.cos(a2), np.sin(a2), a2 * 0], 1), np.stack([-np.sin(a2), np.cos(a2), a2 * 0], 1)
        p.boxes(c + d2 * r * .33 - Z * long * .15, [[r * .05, r * .03, long * .03]], e2, d2, Z, STEEL, .6, rough=.4, metal=.5, glow=.1)
    else:
        p.boxes(at(.26, .60), [[r * .055, r * .07, long * .055]], e, -d, Z, STEEL, .6, rough=.45, metal=.45, glow=.04, fine=.3)             # the ring of casings inside
        for q, w in ((.09, .68), (.50, .885), (.94, 1.0)): p.turned(c - Z * long * q, -Z, [(-.6, r * w - .4), (0, r * w + .4), (.6, r * w)], HULL, 64, rough=.45, metal=.4, fine=.4)
    # The housing: eight-sided, wrapped in casings and bent pipes.
    f = float(wall_f(x)) + 2; n_long = f - f0; core = r * (.62 if big else .60)
    p.turned(np.array([x, y, f]), -Z, [(0, core * 1.08), (n_long * .3, core * 1.04), (n_long * .32, core), (n_long + 4, core * .92)], [GREY, STEEL, GREY], 8, rough=.6, metal=.35, fine=.8)
    a = np.arange(8) * np.pi / 4 + np.pi / 8
    for w in a:
        D, E = np.array([np.cos(w), np.sin(w), 0]), np.array([-np.sin(w), np.cos(w), 0]); o = np.array([x, y, 0]) + D * core * .94
        g = core * .30
        for z0, z1, h, tone in ((.05, .58, .10, PALE), (.62, .92, .07, HULL)):
            m = f - n_long * (z0 + z1) / 2; L = n_long * (z1 - z0) / 2
            if rng.random() < .85: p.boxes((o + D * r * h * .5 + Z * m)[None], [[g, r * h * .5 + .6, L]], E, D, Z, tone * rng.uniform(.93, 1.03), .5, rough=.55, metal=.25, fine=.7); clutter(p, rng, o + D * (r * h + .4) + Z * m + E * rng.uniform(-g * .8, g * .8, (7, 1)) + Z * rng.uniform(-L * .8, L * .8, (7, 1)), E, D, Z, rng.uniform(.03, .07, (7, 2)) * r, rng.uniform(.02, .06, 7) * r, GREY, longest=r * .2)
        for q in (-.78, .78):
            rr = rng.uniform(.018, .034) * r; j = np.array([o + E * core * q * .42 + D * r * (.06 + .05 * t) + Z * (f - n_long * u) for u, t in ((.02, 0), (.35, 1), (.70, 1), (.98, .4))]); p.rods(j[:-1], j[1:], rr, kit.tones(rng, 1, PALE, .07), 10, rough=.45, metal=.4, fine=.3)
    k = int(70 if big else 34); w, t = rng.uniform(0, 2 * np.pi, k), rng.uniform(.03, .97, k)
    D, E = np.stack([np.cos(w), np.sin(w), w * 0], 1), np.stack([-np.sin(w), np.cos(w), w * 0], 1)
    clutter(p, rng, np.array([x, y, f]) + D * core * .95 - Z * (t * n_long)[:, None], E, D, Z, np.exp(rng.normal(np.log(r * .045), .4, (k, 2))), rng.uniform(.05, .2, k) * r, GREY, longest=r * .4)
    ring = lambda q, z: [(x + q * np.cos(t), y + q * np.sin(t), z) for t in np.arange(12) * np.pi / 6]
    skin.hull([ring(core * 1.1, f), ring(core * 1.1, f0 - long * .04), ring(r * .86, f0 - long * .2), ring(r * 1.01, f0 - long * .5), ring(r * (.97 if big else 1.01), f1)], [zone])


def stern(p, skin):
    """The hollow stern: dark machinery behind the engines, and outboard of them ribbed plates above and below a long slit."""
    look = dict(rough=.6, metal=.22, fine=.8)
    for s in (1, -1):
        w, D = lambda x: float(wall_f(x)), unit([s, 0, 44 / 428])
        N = unit(np.cross(D, Y)); N = N if N[2] < 0 else -N
        for x0, x1 in ((0, 60), (60, 160), (160, 300), (300, 432)):
            q = np.array([(s * x0, deep(x0, w(x0)), w(x0)), (s * x1, deep(x1, w(x1)), w(x1)), (s * x1, high(x1, w(x1)), w(x1)), (s * x0, high(x0, w(x0)), w(x0))])
            p.quads(q[None], DARK * 1.2, .5, outward=N[None], rough=.7, metal=.35, fine=.8)
        free = lambda x, y: all(np.hypot(x - a, y - b) > r * .8 for a, b, r, *_ in DRIVES)
        k = 560; x = rng.uniform(1, 160, k); y = np.array([rng.uniform(deep(a, w(a)) + 2, high(a, w(a)) - 2) for a in x]); ok = np.array([free(a, b) for a, b in zip(x, y)]); x, y = x[ok], y[ok]; k = len(x)
        clutter(p, rng, np.stack([s * x, y, wall_f(x)], 1), D, N, Y, np.clip(np.exp(rng.normal(.55, .55, (k, 2))), .5, 7), rng.uniform(1.5, 11, k), GREY, longest=16)
        pick = rng.random(k) < .10; lit(p, np.stack([s * x, y, wall_f(x) - 11.4], 1)[pick], D, N, Y, .5, .36, 1, WHITE)
        # Ribbed plates, leaning in towards the slit.
        cut = np.linspace(168, 424, 7)
        for up in (1, -1):
            e = high if up > 0 else (lambda x, f: deep(x, f))
            lo = lambda x: up * (5.5 + (424 - x) * .030)                  # half height of the slit
            for x0, x1 in zip(cut, cut[1:]):
                a, b = x0 + .8, x1 - .8
                A0, A1 = np.array([s * a, lo(a) - 2 * up, w(a) - 13]), np.array([s * b, lo(b) - 2 * up, w(b) - 13]); B0, B1 = np.array([s * a, e(a, w(a) - 34), w(a) - 34]), np.array([s * b, e(b, w(b) - 34), w(b) - 34])
                if abs(B0[1] - A0[1]) < 5: continue
                out = N - Y * up * .4
                armour(p, [A0, A1, B1, B0], out, .5, .7, 34, 9, HULL, along=D, lights=.5)
                p.quads(np.array([[A0, A1, A1 - N * 5 + Y * up * 1.0, A0 - N * 5 + Y * up * 1.0]]), GREY, .5, outward=np.array([[0, -up, 0.]]), rough=.6, metal=.25)
                u = unit(B1 - A1); n = unit(np.cross(D, u)); n = n if n @ N > 0 else -n
                m = (A1 + B1) / 2 + D * .8; p.boxes((m + n * .8)[None], [[1.0, 1.5, np.linalg.norm(B1 - A1) / 2]], D, n, u, PALE, .7, **look)
                skin.add([tuple(z) for z in (A0, A1, B0, B1, A0 - N * 6, A1 - N * 6, B0 + N * -14, B1 + N * -14)], ["stern_flank"])
            m = np.array([s * 168, 0, 0]); A, B = np.array([s * 167, lo(167) - 2 * up, w(167) - 13]), np.array([s * 167, e(167, w(167) - 34), w(167) - 34])
            q = np.array([A, B, [s * 167, B[1], w(167)], [s * 167, A[1], w(167)]]); armour(p, q, X * -s, .5, 1.2, 20, 6, GREY, along=Y)
        # What is in the slit.
        a, b = (s * 170, w(170) - .5), (s * 426, w(426) - .5)
        trench_wall(p, *((b, a) if s > 0 else (a, b)), (-6, -14) if s > 0 else (-14, -6), (6, 14) if s > 0 else (14, 6), 9, .8, 1.2)
        # The bulkhead in the corner.
        x = 429.; H = high(x, -430) - 1
        p.boxes([[s * x, 0, -418]], [[3.2, H, 20]], X, Y, Z, HULL, .6, **look)
        for z in (-436, -424, -412): p.boxes([[s * x, 0, z]], [[4.2, H - 1, 1.2]], X, Y, Z, PALE, .7, **look)
        skin.add([(s * q, y, z) for q in (425, 433) for y in (-H, H) for z in (-398, -438)], ["stern_flank"])
        # Pipes from the engines to the edges, in bundles.
        for up in (1, -1):
            for j in range(6):
                x0 = 168 - 5.6 * j; r = 1.9 - .12 * j
                q = np.array([[s * x0, up * 58, w(x0) - 5 - j], [s * (x0 - 6), up * 72, w(x0) - 12 - 2 * j], [s * (x0 - 34), up * 78, w(x0) - 14 - 2 * j], [s * (x0 - 60), up * (84 if up > 0 else 86), w(100) - 9 - j]])
                p.rods(q[:-1], q[1:], r, kit.tones(rng, 1, PALE, .06), 12, rough=.45, metal=.35, fine=.4)
            # A room above and one below the middle engine, each with two great cylinders and fans in their ends.
            y = up * 76.; f0 = w(24)
            for x_, r, l in ((21, 12.5, 58), (47, 8.5, 44)):
                c = np.array([s * x_, y + (0 if x_ < 30 else -up * 1), f0])
                p.turned(c, -Z, np.array([(0, 1.0), (.10, 1.0), (.11, .93), (.36, .93), (.37, 1.0), (.42, 1.0), (.43, .90), (.80, .90), (.81, 1.02), (.97, 1.02), (1.0, .96), (1.0, .80), (.95, .78), (.95, .2), (.99, .16), (.99, 0)]) * [l, r], [PALE, STEEL, HULL, STEEL, PALE, STEEL, HULL, STEEL, PALE, PALE, STEEL, STEEL, DARK, PALE, PALE], 40, rough=.5, metal=.32, fine=.7)
                a = np.arange(14) * np.pi / 7; d, e_ = np.stack([np.cos(a), np.sin(a), a * 0], 1), np.stack([-np.sin(a), np.cos(a), a * 0], 1)
                p.boxes(c - Z * l * .965 + d * r * .5, [[r * .06, r * .30, .5]], e_, d, Z, STEEL, .6, rough=.45, metal=.5, fine=.3)
                for a_ in np.arange(6) * np.pi / 3 + .3: v = np.array([np.cos(a_), np.sin(a_), 0]); p.rods([c + v * r * 1.02 - Z * l * .1], [c + v * r * 1.02 - Z * l * .8], r * .07, PALE, 8, rough=.45, metal=.4)
                skin.hull([[tuple(c + [r * np.cos(q), r * np.sin(q), -z]) for q in np.arange(8) * np.pi / 4] for z in (0, l)], ["stern_core_upper" if up > 0 else "stern_core_lower"])
            # Heavy pads of four corners round the small engines.
            c = np.array([s * 110, 38 if up > 0 else -40, w(110) - 16]); R = 37.
            for w0 in np.arange(4) * np.pi / 2:
                v0, v1 = np.array([np.cos(w0), np.sin(w0), 0]), np.array([np.cos(w0 + np.pi / 2), np.sin(w0 + np.pi / 2), 0]); d = unit(v1 - v0); u = np.cross(Z, d)
                p.boxes((c + (v0 + v1) / 2 * R)[None], [[R * .62, 9, 2.6]], d, Z, u, HULL, .6, **look); p.boxes((c + (v0 + v1) / 2 * R - Z * 9.4)[None], [[R * .5, .6, 1.4]], d, Z, u, PALE, .7, **look)
        for f0, f1, y_ in ((-452, -520, 0),): p.boxes([[s * 64, y_, -462]], [[10, 44, 12]], X, Y, Z, GREY, .5, **look); p.boxes([[s * 158, y_, -452]], [[8, 40, 14]], X, Y, Z, GREY, .5, **look)
        # Ribs under the plates.
        for up in (1, -1):
            for x in np.arange(12, 420, 24.):
                a = np.array([s * x, (high if up > 0 else deep)(x, w(x) - 4), w(x) - 4]); f = float(aft(x)) + 12; b = np.array([s * x, (high if up > 0 else deep)(x, f), f]); L = np.linalg.norm(b - a)
                if L < 12: continue
                p.boxes(((a + b) / 2 - Y * up * .9)[None], [[.7, 1.1, L / 2]], X, Y, unit(b - a), HULL * .92, .5, **look)
                k = int(L / 7); t = rng.random((k, 1)); clutter(p, rng, a + (b - a) * t + X * s * rng.uniform(2, 20, (k, 1)), X, -Y * up, Z, np.exp(rng.normal(.3, .5, (k, 2))), rng.uniform(.6, 3, k), GREY, longest=9)
                p.rods([a + X * s * 8 - Y * up * 1.6], [b + X * s * 8 - Y * up * 1.6], 1.0, kit.tones(rng, 1, PALE, .06), 10, rough=.5, metal=.35, fine=.4)
        for x, y, r, f0, f1, zone in DRIVES:
            if x or s > 0: nozzle(p, skin, s * x, y, r, f0, f1, zone)


# ---- the belly and its hangars

RACKS = (212., 303., 26., 8.)                                           # the room over the great bay in which the fighters hang: from, to, half width, ceiling
DROP = (106., 156., 31., -66., -32.)                                    # behind its aft wall: from, to, half width, floor, ceiling
BOATS = (415., 456., 17., -48., -27.)                                   # and behind the aft wall of the shuttle bay
LEAF = [("tie_s", 1), ("tie_p", -1)]


def frame_edge(p, s, x, f0, f1, w, tone=PALE):
    """The bevelled rim of an opening in the belly, along the ship."""
    a, b = (np.array([s * x, float(bottom(x, f)), f]) for f in (f0, f1)); d = unit(b - a); n = unit((s * -FALL * -1, -1, 0)); n = unit(n - d * (n @ d)); u = np.cross(d, n)
    L = np.linalg.norm(b - a) / 2
    p.boxes(((a + b) / 2 + n * .8)[None], [[w, 1.5, L]], u, n, d, tone, .8, rough=.6, metal=.18, fine=.8)
    p.boxes(((a + b) / 2 + n * 2.3)[None], [[w * .5, .3, L]], u, n, d, HULL, .7, rough=.6, metal=.2, fine=.6)


def bays(p, skin):
    look = dict(rough=.58, metal=.22, fine=.7)
    f0, f1, w, ceil = BAY
    low = lambda x, f: float(bottom(x, f))
    # The ceiling, with long beams, rows of lamps and cable tracks; free over the racks.
    r0, r1, rw, rtop = RACKS
    for s in (1, -1):
        for x0, x1, a, b in ((rw, w, f0, f1), (0, rw, f0, r0), (0, rw, r1, f1)):
            c = [(s * x0, ceil, a), (s * x1, ceil, a), (s * x1, ceil, b), (s * x0, ceil, b)]
            armour(p, c, -Y, .5, .8, 24, 7, GREY * 1.05, along=Z, lights=0)
        for x in (31, 43, 56, 68):
            p.boxes([[s * x, ceil - 1.3, (f0 + f1) / 2]], [[1.1, 1.4, (f1 - f0) / 2 - 1]], X, -Y, Z, HULL, .6, **look); p.boxes([[s * x, ceil - 2.9, (f0 + f1) / 2]], [[1.9, .35, (f1 - f0) / 2 - 1]], X, -Y, Z, PALE, .7, **look)
        for x in (37, 49.5, 62):
            z = np.arange(f0 + 7, f1 - 5, 7.6); lit(p, np.stack([np.full(len(z), s * x), np.full(len(z), ceil - 1.0), z], 1), X, -Y, Z, .7, 2.4, 1, rgb("#ffe2ad"), True); p.boxes(np.stack([np.full(len(z), s * x), np.full(len(z), ceil - .6), z], 1), [[1.3, .35, 3.0]], X, -Y, Z, STEEL, .5, rough=.5, metal=.4)
        for z in np.arange(f0 + 12, f1, 23.4): p.boxes([[s * (w + rw) / 2, ceil - 2.2, z]], [[(w - rw) / 2, 2.0, 1.2]], X, -Y, Z, HULL, .5, **look)
        for z in (170, 184, 198, 316, 330): p.boxes([[s * 13, ceil - 1.3, z]], [[13, 1.3, 1.1]], X, -Y, Z, HULL, .6, **look)
        lit(p, [[s * 13, ceil - .5, z] for z in (163, 177, 191, 204, 310, 323, 337)], X, -Y, Z, 5, .6, 1, rgb("#ffe2ad"), True)
        t = np.linspace(0, np.pi / 2, 9); track = np.stack([s * (40 + 26 * np.sin(t)), np.full(9, ceil - 3.4), 196 - 26 * np.cos(t) + 4], 1); p.rods(track[:-1], track[1:], .8, UMBER * 1.5, 8, rough=.5, metal=.4); p.rods(track[:-1] + [s * 2.2, 0, 1.2], track[1:] + [s * 2.2, 0, 1.2], .5, STEEL, 8, rough=.5, metal=.45)
        # Side walls: eight arches with tapered pillars, each a small hangar of its own.
        step = (f1 - f0) / 8; depth = 9.0; W = X * s
        for i in range(8):
            a, b = f0 + i * step, f0 + (i + 1) * step; m = (a + b) / 2; y0 = low(w, m) + 5.0; y1 = ceil - 2; h = y1 - y0; g = step / 2 - 2.4
            q = lambda z, y, o=0.: np.array([s * (w + o), y, z], float)
            p.quads(np.array([[q(a, y0 - 4, depth), q(b, y0 - 4, depth), q(b, y1 + 2, depth), q(a, y1 + 2, depth)]]), GREY * .8, .6, outward=-W[None], rough=.6, metal=.3, fine=.8)
            p.quads(np.array([[q(a, y0, 0), q(b, y0, 0), q(b, y0, depth), q(a, y0, depth)]]), GREY * .8, .6, outward=Y[None], rough=.6, metal=.3, fine=.8)
            p.quads(np.array([[q(a, low(w, a) - .5, 0), q(b, low(w, b) - .5, 0), q(b, y0, 0), q(a, y0, 0)]]), PALE, .8, outward=-W[None], rough=.6, metal=.2, fine=.8)
            arch = [(-g, y0), (-g, y1 - h * .34), (-g * .72, y1 - h * .12), (-g * .3, y1 - 1.2), (g * .3, y1 - 1.2), (g * .72, y1 - h * .12), (g, y1 - h * .34), (g, y0)]
            for (z0, h0), (z1, h1) in zip(arch, arch[1:]):
                A, B = q(m + z0, h0, .6), q(m + z1, h1, .6); d = unit(B - A); u = np.cross(d, W)
                p.boxes(((A + B) / 2)[None], [[np.linalg.norm(B - A) / 2 + .4, 1.4, .8]], d, -W, u, PALE, .8, **look)
                p.boxes(((A + B) / 2 + W * 4)[None], [[np.linalg.norm(B - A) / 2 + .2, 3.4, .35]], d, -W, u, HULL, .6, **look)
            for (z0, h0), (z1, h1) in zip(arch[1:4], arch[2:5]): lit(p, [(q(m + z0, h0, -.95) + q(m + z1, h1, -.95)) / 2, (q(m - z0, h0, -.95) + q(m - z1, h1, -.95)) / 2][:2 if z1 < 0 else 1], Z, -W, Y, .7, .4, 1, AMBER)
            p.quads(np.array([[q(m - g, y1 - h * .34, .2), q(m - g * .72, y1 - h * .12, .2), q(m - g * .3, y1 + 2, .2), q(a, y1 + 2, .2)], [q(m + g, y1 - h * .34, .2), q(m + g * .72, y1 - h * .12, .2), q(m + g * .3, y1 + 2, .2), q(b, y1 + 2, .2)], [q(m - g * .3, y1 - 1.2, .2), q(m + g * .3, y1 - 1.2, .2), q(m + g * .3, y1 + 2, .2), q(m - g * .3, y1 + 2, .2)]]), HULL, .7, outward=np.repeat(-W[None], 3, 0), rough=.6, metal=.2, fine=.8)
            lit(p, q(m, y1 - 3.0, depth - .4)[None] + Z * np.linspace(-g * .7, g * .7, 4)[:, None], Z, -W, Y, 1.0, .5, 1, rgb("#ffd592"), True); lit(p, q(m, y0 + h * .4, depth - .3)[None] + Z * np.arange(-3, 4)[:, None] * 1.5, Z, -W, Y, .4, .3, 1, AMBER)
            k = 26; clutter(p, rng, np.array([q(m + z_, y0 + h * y_, depth - .2) for z_, y_ in zip(rng.uniform(-g, g, k), rng.uniform(.02, .85, k))]), Z, -W, Y, rng.uniform(.4, 2.0, (k, 2)), rng.uniform(.4, 3.2, k), GREY, longest=5)
            k = 7; clutter(p, rng, np.array([q(m + z_, y0, o_) for z_, o_ in zip(rng.uniform(-g * .8, g * .8, k), rng.uniform(2, 7, k))]), Z, Y, W, rng.uniform(.5, 1.6, (k, 2)), rng.uniform(.6, 2.6, k), PALE, longest=3)
            # The tapered pillar between two arches.
            A, B = q(a, low(w, a), -.5), q(a, ceil, -.5); p.boxes(((A + B) / 2)[None], [[1.5, 1.7, (B[1] - A[1]) / 2]], Z, -W, Y, HULL, .7, **look); p.wedges([q(a, y1 - 5, -2.2)], [[1.0, 1.6, 6.5]], Z, -W, Y, PALE, .6, **look)
            # Under it on the belly: a square recess with an arm that holds what is docked there.
            x = w + 15.; c = np.array([s * x, low(x, m), m]); n = unit((s * FALL, -1, .069)); u = unit(np.cross(n, Z)); v = np.cross(u, n); u = u * np.sign(u[0] * s)
            p.boxes((c + n * .3)[None], [[6.4, .35, 7.6]], u, n, v, DARK * 1.2, .5, rough=.65, metal=.35)
            for e in (-1, 1): p.boxes((c + u * 6.6 * e + n * .9)[None], [[.7, 1.1, 8.3]], u, n, v, PALE, .7, **look); p.boxes((c + v * 7.8 * e + n * .9)[None], [[6.0, 1.1, .7]], u, n, v, PALE, .7, **look)
            p.boxes((c + n * 1.2 + v * 2)[None], [[3.6, 1.0, 1.4]], u, n, v, GREY, .5, **look); p.rods([c + n * 1.6 + u * 3 + v * 2], [c + n * 2.6 - u * 6.5 + v * 2], .8, STEEL, 12, rough=.45, metal=.45, fine=.4); p.boxes((c + n * 2.6 - u * 7 + v * 2)[None], [[.9, .9, 2.6]], u, n, v, HULL, .6, **look)
            k = 12; clutter(p, rng, c + n * .6 + u * rng.uniform(-5, 5, (k, 1)) + v * rng.uniform(-6.6, 6.6, (k, 1)), u, n, v, rng.uniform(.3, 1.2, (k, 2)), rng.uniform(.3, 1.3, k), GREY, longest=3)
        frame_edge(p, s, w + 3.2, f0 - 4, f1 + 4, 3.2)
        # Long pipes on the belly beside it.
        for x, a, b in ((103, 168, 330), (106.5, 176, 322), (110, 190, 300)):
            z = np.linspace(a, b, 6); q = np.array([(s * x, low(x, v_) - 1.0, v_) for v_ in z]); p.rods(q[:-1], q[1:], .8, PALE * .95, 10, rough=.5, metal=.35, fine=.4); p.boxes(q + [0, .2, 0], [[1.3, 1.2, .9]], X, -Y, Z, GREY, .6, **look)
        skin.add([(s * x, y, f) for f in (f0, f1) for x, y in ((w + 8, ceil), (w + 8, low(w + 8, f)), (w + 20, ceil), (w + 20, low(w + 20, f)))], ["bay_wall"])
    # Front wall: control rooms with cold light, over a bay for small craft.
    z = f1; fl = lambda x: low(x, z)
    gallery(p, (w, z - 8), (0, z - 8), (fl(w) + 1, fl(0) + 1), (ceil, ceil), 5, 1.2, 7, crown=False); gallery(p, (0, z - 8), (-w, z - 8), (fl(0) + 1, fl(w) + 1), (ceil, ceil), 5, 1.2, 7, crown=False)
    for x, y, a, b in ((0, -30, 20, 5.5), (-42, -28, 13, 4.5), (42, -28, 13, 4.5), (0, -49, 24, 6.5)):
        p.boxes([[x, y, z - 9.4]], [[a, 1.6, b]], X, -Z, Y, HULL, .7, **look); p.boxes([[x, y, z - 11.1]], [[a - 1.4, .2, b - 1.4]], X, -Z, Y, DARK, .7, rough=.3, metal=.5)
        g = np.arange(-a + 2.6, a - 2, 2.1); rows = np.linspace(-b * .45, b * .45, 3) if y > -40 else [b * .5]
        lit(p, [[x + q, y + v, z - 11.4] for q in g for v in rows], X, -Z, Y, .8, .55, 1, rgb("#c4dcff"), y > -40)
    for x in np.linspace(-20, 20, 6): p.boxes([[x, -50.5, z - 11.6]], [[.6, .5, 4.6]], X, -Z, Y, PALE, .7, **look)
    # Aft wall: one great gate, a flat arch of machinery above it.
    d0, d1, dw, dl, dh = DROP; fl = lambda x: low(x, f0)
    for s in (1, -1):
        E = ((s * (dw + 3), f0), (s * w, f0)); E = E if s > 0 else E[::-1]; L = (fl(dw + 3), fl(w)); gallery(p, *[(q[0], q[1] + 7) for q in E], tuple(v + 1 for v in (L if s > 0 else L[::-1])), (ceil, ceil), 7, 1.2, 7, crown=False)
        p.boxes([[s * (dw + 1.6), (dl + dh) / 2, f0 + 3]], [[1.9, 4, (dh - dl) / 2 + 2]], X, Z, Y, PALE, .7, **look); lit(p, [[s * (dw + 1.6), y, f0 + 7.1] for y in np.linspace(dl + 2, dh - 2, 9)], X, Z, Y, .7, .5, 1, AMBER, True)
        for y, a, b in ((dh + 3, dw + 3, 1.6), (dh + 7.0, dw * .82, 1.5), (dh + 10.6, dw * .55, 1.4)): p.boxes([[s * a / 2, y, f0 + 3.4]], [[a / 2, 4.6 - (y - dh) * .16, b]], X, Z, Y, HULL, .6, **look); q = np.arange(1.5, a - 1, 2.6); p.boxes([[s * v, y, f0 + 8.2 - (y - dh) * .16] for v in q], [[.5, .5, b * .8]], X, Z, Y, PALE, .7, **look)
    p.quads(np.array([[(-dw - 3, dh, f0), (dw + 3, dh, f0), (dw + 3, ceil, f0), (-dw - 3, ceil, f0)], [(-dw, fl(0), f0), (dw, fl(dw), f0), (dw, dl, f0), (-dw, dl, f0)]]), GREY, .6, outward=np.repeat(Z[None], 2, 0), rough=.6, metal=.3)
    p.boxes([[0, dl - 1.2, f0 + 5]], [[dw + 4, 1.1, 6]], X, Y, Z, HULL, .7, **look); lit(p, [[x, dl - .05, f0 + 9] for x in np.linspace(-dw, dw, 15)], X, Y, Z, .7, .35, 1, WHITE, True)
    for f, x in ((f0 - 3.2, w), (f1 + 3.2, w)):                            # rims fore and aft
        for s in (1, -1):
            a, b = np.array([0, low(0, f) - .6, f]), np.array([s * (x + 6), low(x + 6, f) - .6, f]); d = unit(b - a); n = unit(np.cross(d, Z)); n = n if n[1] < 0 else -n
            p.boxes(((a + b) / 2 + n * .3)[None], [[np.linalg.norm(b - a) / 2, 1.6, 3.2]], d, n, Z, PALE, .8, **look)
    # The room with the racks: fighters hang from rails, nose forward.
    box_room(p, -rw, rw, ceil, rtop, r0, r1, GREY, ("y0",))
    for s in (1, -1):
        for x in (8.6, 20.5):
            p.boxes([[s * x, rtop - 1.0, (r0 + r1) / 2]], [[.9, 1.0, (r1 - r0) / 2]], X, -Y, Z, PALE, .7, **look)
            for z in np.arange(r0 + 8, r1 - 4, 12.4): p.rods([[s * x, rtop - 1, z]], [[s * x, rtop - 7.4, z]], .5, STEEL, 8, rough=.5, metal=.5); tie(p, skin, np.array([s * x, rtop - 10.6, z]), ["main_bay", "fore_core_lower"])
        z = np.arange(r0 + 4, r1, 6.2); lit(p, np.stack([np.full(len(z), s * 14.6), np.full(len(z), rtop - .1), z], 1), X, -Y, Z, .5, 2.2, 1, rgb("#dce8ff"), True)
        k = 90; clutter(p, rng, np.stack([np.full(k, s * rw), rng.uniform(ceil + 1, rtop - 1, k), rng.uniform(r0 + 1, r1 - 1, k)], 1), Z, X * -s, Y, rng.uniform(.4, 2, (k, 2)), rng.uniform(.3, 1.5, k), GREY, longest=6)
        p.boxes([[s * (rw + .9), ceil - .6, (r0 + r1) / 2]], [[1.1, 1.2, (r1 - r0) / 2 + 1.6]], X, -Y, Z, PALE, .7, **look); lit(p, [[s * (rw + .9), ceil - 1.86, z_] for z_ in np.arange(r0 + 3, r1, 6)], X, -Y, Z, .45, .9, 1, AMBER, True)
    for z in (r0 - .8, r1 + .8): p.boxes([[0, ceil - .6, z]], [[rw + 2, 1.2, 1.0]], X, -Y, Z, PALE, .7, **look)
    # The room behind the aft gate, with a transport in it.
    box_room(p, -dw, dw, dl, dh, d0, d1, GREY * 1.05, ("f1",))
    lit(p, [[x, dh - .1, z_] for x in (-20, 0, 20) for z_ in np.linspace(d0 + 5, d1 - 8, 5)], X, -Y, Z, 3.4, .6, 1, rgb("#ffe2ad"), True)
    k = 130; clutter(p, rng, np.stack([rng.uniform(-dw + 1, dw - 1, k), rng.uniform(dl + 1, dh - 2, k), np.full(k, d0)], 1), X, Z, Y, rng.uniform(.5, 2.4, (k, 2)), rng.uniform(.5, 3, k), GREY, longest=6)
    for s in (1, -1):
        for z_ in (118, 134): c = np.array([s * 15, dl + 2.6, z_]); p.box(c, (9, 5.2, 13), PALE, 1.0, **look); p.box(c + [0, 3.2, 2], (6, 2, 7), HULL, .8, **look); p.box(c + [0, 1.4, 6.6], (5.6, 1.4, .5), DARK, 0, rough=.3, metal=.5)
    # The shuttle bay ahead of it: dark and ribbed, with a cold arc of light in its front wall.
    a0, a1, aw, ac = PORT; e0, e1, ew, el, eh = BOATS
    box_room(p, -aw, aw, low(aw, a0), ac, a0, a1, GREY * .75, ("y0", "f0"))
    for s in (1, -1):
        for f in np.arange(a0 + 3, a1, 5.4): p.boxes([[s * (aw - .7), (ac + low(aw, f)) / 2, f]], [[.9, 1.0, (ac - low(aw, f)) / 2]], Z, X * -s, Y, HULL, .6, **look)
        for f in np.arange(a0 + 5.7, a1 - 2, 5.4): p.boxes([[s * 11, ac - .8, f]], [[11, .8, .8]], X, -Y, Z, HULL, .6, **look)
        for z, x in ((a0, aw), (a1, aw)):
            y0, y1 = low(0, z), low(aw, z); p.quads(np.array([[(0, y0, z), (s * aw, y1, z), (s * aw, y1 + 6, z), (0, y1 + 6, z)]]), GREY * .8, .6, outward=(Z if z == a0 else -Z)[None], rough=.6, metal=.3)
        frame_edge(p, s, aw + 1.8, a0 - 3, a1 + 3, 1.8)
        for f in (a0 - 1.8, a1 + 1.8):
            q0, q1 = np.array([0, low(0, f) - .6, f]), np.array([s * (aw + 3.4), low(aw + 3.4, f) - .6, f]); d = unit(q1 - q0); n = unit(np.cross(d, Z)); n = n if n[1] < 0 else -n; p.boxes(((q0 + q1) / 2 + n * .3)[None], [[np.linalg.norm(q1 - q0) / 2, 1.4, 1.8]], d, n, Z, PALE, .8, **look)
        p.boxes([[s * (ew + 1.4), (el + eh) / 2, a0 + 1]], [[1.5, 1.6, (eh - el) / 2 + 1]], X, Z, Y, PALE, .7, **look); lit(p, [[s * (ew + 1.4), y, a0 + 2.7] for y in (-44, -39, -34)], X, Z, Y, .5, .9, 1, BLUE, True)
    t = np.linspace(.12, np.pi - .12, 15); lit(p, [[15 * np.cos(q), -47 + 15 * np.sin(q), a1 - .4] for q in t], X, -Z, Y, 1.2, .5, 1, rgb("#c4dcff"), True); t = np.linspace(0, np.pi, 17); q = np.stack([17 * np.cos(t), -48 + 17.5 * np.sin(t), np.full(17, a1 - .8)], 1); p.rods(q[:-1], q[1:], .9, PALE, 10, **look)
    k = 60; clutter(p, rng, np.stack([rng.uniform(-20, 20, k), rng.uniform(-46, -26, k), np.full(k, a1)], 1), X, -Z, Y, rng.uniform(.4, 1.6, (k, 2)), rng.uniform(.3, 1.4, k), GREY, longest=4)
    p.quads(np.array([[(-aw, eh, a0), (aw, eh, a0), (aw, ac, a0), (-aw, ac, a0)]]), GREY, .6, outward=Z[None], rough=.6, metal=.3)
    box_room(p, -ew, ew, el, eh, e0, e1, GREY * 1.05, ("f1",)); lit(p, [[x, eh - .1, z_] for x in (-9, 9) for z_ in np.linspace(e0 + 5, e1 - 7, 5)], X, -Y, Z, 2.6, .5, 1, rgb("#dce8ff"), True)
    k = 60; clutter(p, rng, np.stack([rng.uniform(-15, 15, k), rng.uniform(el + 1, eh - 1, k), np.full(k, e0)], 1), X, Z, Y, rng.uniform(.4, 1.8, (k, 2)), rng.uniform(.4, 2, k), GREY, longest=5)
    tie(p, skin, np.array([-7.5, el + 4.6, 434.]), ["main_bay", "fore_core_lower"]); tie(p, skin, np.array([7.5, el + 4.6, 434.]), ["main_bay", "fore_core_lower"])


def doors():
    out = {}
    look = dict(rough=.52, metal=.3, fine=.5)
    r0, r1, rw, _ = RACKS; y = BAY[3]
    for name, s in LEAF:                                                  # two leaves under the racks, which slide apart
        p = leaf()
        p.box((s * (rw + .4) / 2, y + 1.0, (r0 + r1) / 2), (rw - .3, 1.3, r1 - r0 - .4), GREY, .1, rough=.55, metal=.32, fine=.7)
        for a, b in ((r0 + .6, (r0 + r1) / 2 - .4), ((r0 + r1) / 2 + .4, r1 - .6)):
            z = np.arange(a + 1.6, b - .8, 2.7); p.boxes(np.stack([np.full(len(z), s * rw / 2), np.full(len(z), y + .2), z], 1), [[rw / 2 - 1.6, .28, .75]], X, -Y, Z, kit.tones(rng, len(z), HULL, .05), .7, **look)
            for x in (.8, rw - 1): p.boxes([[s * x, y + .1, (a + b) / 2]], [[.5, .4, (b - a) / 2]], X, -Y, Z, PALE, .8, **look)
            for z_ in (a, b): p.boxes([[s * rw / 2, y + .1, z_]], [[rw / 2 - .4, .4, .5]], X, -Y, Z, PALE, .8, **look)
            p.boxes([[s * rw / 2, y - .15, (a + b) / 2]], [[2.4, .3, 3.4]], X, -Y, Z, GREY, .7, **look); lit(p, [[s * (rw / 2 + q), y - .5, (a + b) / 2 + v] for q in (-1.6, 1.6) for v in (-2.6, 2.6)], X, -Y, Z, .4, .4, 1, AMBER, True)
        p.skin.add([(s * a, h, f) for a in (.1, rw) for h in (y + .3, y + 1.7) for f in (r0, r1)])
        out["door_" + name] = p
    for name, (f1, w, lo, hi), step in (("dropships", (DROP[1], DROP[2], DROP[3], DROP[4]), 2.5), ("boats", (BOATS[1], BOATS[2], BOATS[3], BOATS[4]), 1.9)):
        p = leaf()                                                        # gates that rise into the hull
        c = np.array([0, (lo + hi) / 2, f1 - 1.6]); h = (hi - lo) / 2
        p.box(c, (2 * w, 2 * h, 1.4), GREY, .1, rough=.55, metal=.32, fine=.7)
        x = np.arange(-w + 1.4, w - .8, step); p.boxes(np.stack([x, np.full(len(x), c[1]), np.full(len(x), c[2] + .95)], 1), [[step * .30, .3, h - 1.4]], X, Z, Y, kit.tones(rng, len(x), HULL, .05), .7, **look)
        for e in (-1, 1): p.boxes((c + Y * (h - .7) * e + Z * 1.0)[None], [[w, .45, .7]], X, Z, Y, PALE, .8, **look)
        p.boxes((c + Z * 1.15)[None], [[w, .4, .9]], X, Z, Y, PALE, .8, **look); lit(p, [c + X * q * w * .8 + Z * 1.65 for q in (-1, -.5, 0, .5, 1)], X, Z, Y, .8, .35, 1, AMBER, True)
        p.skin.add([tuple(c + [a * w, b * h, e * .7]) for a in (-1, 1) for b in (-1, 1) for e in (-1, 1)])
        out["door_" + name] = p
    for q in out.values(): openness(q, 10, 10, grain=.6)
    return out


BULB = (-145.0, 52.0, 19.0)                                             # the reactor: middle, half width, how far it stands out


def belly(p, skin):
    """Under the ship: a raised band along the keel, the ball of the main reactor in its collar, long houses beside the shuttle bay, and three low ones further out."""
    look = dict(rough=.6, metal=.2, fine=.7)
    F, r, out = BULB; flat = float(bottom(0, F)); R = (r * r + out * out) / (2 * out); c = np.array([0, flat - out + R, F])
    for s in (1, -1):
        for i, plan in enumerate(KEEL): raised(p, skin, plan, s, bottom, -1, level(4.0), 1.6, zones=["mid_core_lower", "aft_core_lower", "stern_core_lower"], clear=[((0, flat - 4, F), r + 9)], tone=HULL * 1.02, big=40, small=11)
        raised(p, skin, DOCKS, s, bottom, -1, level(6.0), 3.0, 2, 34, 10, 1.2, ["dock_house"])
    for side, plan in BELLY_BUNKERS: raised(p, skin, plan, 1 if side == "s" else -1, bottom, -1, level(7.0), 3.0, 2, 30, 9, 1.4, ["bunker_" + ("p" if side == "p" else "s_fore" if plan[0][1] > -100 else "s_aft")])
    # The ball: eight petals in three courses, ribs between them, a cap, and a collar of eight sides.
    q_max = np.degrees(np.arcsin(r / R))
    on = lambda q, w, lift=0.: c + np.stack([np.sin(q) * np.cos(w), -np.cos(q), np.sin(q) * np.sin(w)], -1) * np.reshape(R + lift, (-1, 1) if np.ndim(lift) else ())
    steps = np.radians(np.linspace(q_max + 4, 0, 9)); p.turned(c, -Y, [((R - .6) * np.cos(q), (R - .6) * np.sin(q)) for q in steps], [GREY * .75] * 8, 96, rough=.6, metal=.3, fine=.8)
    for i in range(8):
        w0, w1 = (i + .04) * np.pi / 4, (i + .96) * np.pi / 4
        for j, (q0, q1) in enumerate(((q_max + 1, 30.5), (29.8, 20.5), (19.8, 9.6))):
            n = 3 if j == 0 else 2
            for e in range(n):
                a, b = w0 + (w1 - w0) * (e + .012) / n, w0 + (w1 - w0) * (e + .988) / n
                p.sheet(lambda u, v: on(np.radians(q0 + (q1 - q0) * u), a + (b - a) * v), 5, 6, (0, 1), (0, 1), (HULL if (i + e + j) % 2 else PALE) * rng.uniform(.93, 1.03), lift=0, edge=.8, rough=.5, metal=.15, fine=.9)
                m = on(np.array([np.radians((q0 + q1) / 2)]), np.array([(a + b) / 2]))[0]; N = (m - c) / R; t = unit(np.cross(N, Y)); k = 7; clutter(p, rng, m + t * rng.uniform(-3, 3, (k, 1)) + np.cross(N, t) * rng.uniform(-2.4, 2.4, (k, 1)), t, N, np.cross(t, N), rng.uniform(.3, 1.4, (k, 2)), rng.uniform(.3, 1.0, k), GREY, longest=3)
        w = np.full(9, i * np.pi / 4); q = np.radians(np.linspace(q_max + 1, 9, 9)); z = on(q, w, .4); p.rods(z[:-1], z[1:], 1.1, PALE, 10, rough=.5, metal=.3, fine=.6)
        t = np.stack([-np.sin(w), w * 0, np.cos(w)], 1); N = (on(q, w) - c) / R; p.boxes(on(q, w, .8), [[1.9, .9, .8]], t, N, np.cross(t, N), STEEL, .7, rough=.5, metal=.4, fine=.4)
    for q0 in (30.1, 20.1, 9.0): w = np.linspace(0, 2 * np.pi, 73); z = on(np.full(73, np.radians(q0)), w, .2); p.rods(z[:-1], z[1:], .6, STEEL, 8, rough=.5, metal=.4)
    p.turned(c + [0, -R + 1.0, 0], -Y, [(0, 13), (1.6, 12.6), (2.0, 11.4), (2.4, 7), (2.2, 6.4), (3.2, 6.0), (3.5, 2.4), (3.0, 2.0), (3.0, 0)], [PALE, STEEL, HULL, DARK, PALE, PALE, DARK, STEEL], 40, rough=.5, metal=.25, fine=.7)
    n = unit((0, -1, -.0691)); a_ = X; b_ = unit(np.cross(a_, n)) * -1; o = np.array([0, float(bottom(0, F)) - 2.0, F])
    fall = lambda v: np.stack([v[:, 0], bottom(np.abs(v[:, 0]), v[:, 2]) - 4.0, v[:, 2]], 1)
    a = np.arange(9) * np.pi / 4 + np.pi / 8
    ring = lambda q, up, m=9: fall(np.stack([q * np.cos(np.linspace(a[0], a[-1], m)), np.zeros(m), F + q * np.sin(np.linspace(a[0], a[-1], m))], 1)) - Y * up
    for (r_0, u0), (r_1, u1), tone in (((r - .5, -2), (r + 3.0, 2.6), GREY), ((r + 3.0, 2.6), (r + 8, 2.6), PALE), ((r + 8, 2.6), (r + 9, 1.2), GREY), ((r + 9, 1.2), (r + 15, 1.2), HULL), ((r + 15, 1.2), (r + 16, -.2), GREY)):
        A, B = ring(r_0, u0, 49), ring(r_1, u1, 49); m = (A + B) / 2 - [0, 0, F]; m[:, 1] = -1000 if u0 == u1 else -8; p.quads(np.stack([A[:-1], A[1:], B[1:], B[:-1]], 1), kit.tones(rng, 48, tone, .025), .85, outward=m[:-1] * ([1, 1, 1] if u0 >= u1 else [-1, 1, -1]), rough=.6, metal=.2, fine=.9)
    t = np.arange(24) * np.pi / 12; d, e = np.stack([np.cos(t), t * 0, np.sin(t)], 1), np.stack([-np.sin(t), t * 0, np.cos(t)], 1); z = fall(d * (r + 5.5) + [0, 0, F]) - Y * 3.4
    p.boxes(z, [[2.6, .9, 1.6]], e, -Y, d, GREY, .6, **look); clutter(p, rng, z - Y * .8, e, -Y, d, rng.uniform(.5, 1.4, (24, 2)), rng.uniform(.4, 1.6, 24), STEEL, longest=3)
    for f, s in ((F + 66, 1), (F - 66, -1), (F + 66, -1), (F - 66, 1)): ball_turret(p, skin, (s * 40, under(s * 40, f) - 2.4, f), 3.6, (s * .3, -.5, np.sign(f - F)), ["mid_core_lower", "aft_core_lower"])
    a12 = np.arange(12) * np.pi / 6; skin.hull([[tuple(z) for z in on(np.full(12, np.radians(q)), a12, .4)] for q in (q_max, 25, 12)] + [[(5 * np.cos(q), c[1] - R - 1.6, F + 5 * np.sin(q)) for q in a12]], ["reactor_bulb"])
    skin.hull([[(q * np.cos(v), float(bottom(abs(q * np.cos(v)), F + q * np.sin(v))) - h, F + q * np.sin(v)) for v in a12] for q, h in ((r + 15, 3.0), (r + 7, 6.4))], ["reactor_bulb", "aft_core_lower"])
    # Tractor beams at the aft corners of the great bay, and masts.
    for s in (1, -1):
        ball_turret(p, skin, (s * 93, float(bottom(93, 128)) - 5.2, 128), 6.6, (s * .15, -.62, .78), ["bay_wall", "mid_core_lower"])
        for x, f in ((128, 300), (134, 214), (62, 20), (118, -240), (190, 60)):
            o = np.array([s * x, under(s * x, f), f]); p.turned(o, -Y, [(-1, 3), (1.0, 3), (1.4, 2.2), (2.6, 1.8), (2.8, .5), (11, .3), (11.4, 0)], [GREY, PALE, HULL, STEEL, STEEL, STEEL], 14, rough=.5, metal=.35, fine=.4); p.rods([o - Y * 6 - X * 2], [o - Y * 6 + X * 2], .25, STEEL, 8, rough=.5, metal=.5)
        for q in (0, 1, 2):                                                 # pipes beside the reactor
            z = np.array([(s * (86 + q * 3), float(bottom(86 + q * 3, f)) - .9, f) for f in np.linspace(-70 - q * 6, -230 + q * 9, 7)]); p.rods(z[:-1], z[1:], .8, PALE * .96, 10, rough=.5, metal=.35, fine=.4)
    bays(p, skin)


# ---- turrets


def places():
    """Where every turret stands: (kind, x, f, side of the hull, heading, starboard only once)."""
    out = []
    line = lambda n, x0, x1, f0, f1: zip(np.linspace(x0, x1, n), np.linspace(f0, f1, n))
    out += [("battery", x, f, 1, 70) for x, f in line(20, 104, 424, 600, -374)]
    out += [("battery", x, f, -1, 70) for x, f in line(10, 160, 451, 400, -370)]
    out += [("ion_small", float(W(f)) - 26, f, 1, 60) for f in (640, 575, 330, 283, 236, 189, 142, 95, -25, -78, -130, -182, -238, -298, -360)]
    out += [("ion_small", x, f, -1, 60) for x, f in line(15, 124, 206, 452, -432)]
    return out


GUNS = places()
QUADS = (86.0, 372.0)                                                   # the great quad turrets hang ahead of the bay


def gun_spots(up): return [((s * x, float((top if up > 0 else bottom)(x, f)), f), 9.0) for _, x, f, u, _ in GUNS if u == up for s in (1, -1)]


def build():
    ship, skin = Part(), Skin()
    for part in (hull, dorsal, trench, bow, superstructure, neck, head, stern, belly): part(ship, skin)
    parts = {"hull": ship, "battery": turrets.battery(), "ion_small": turrets.ion_ball(), "heavy_dual": turrets.great(1, (-8.6, 8.6), 2.1), "ion_dual": turrets.great(2, (-8.6, 8.6), 2.3, True),
             "heavy_quad": turrets.great(4, (-10.4, -6.6, 6.6, 10.4), 1.35), "medium": turrets.axial()}
    guns = []
    slope = lambda s, up: unit([s * RISE, 1, .0678]) if up > 0 else unit([s * FALL, -1, -.069 * -1])
    for s in (1, -1):
        for kind, x, f, up, heading in GUNS:
            n = slope(s, up); guns.append((kind, np.array([s * x, ground(s * x, f) if up > 0 else under(s * x, f), f]) + n * .3, n, s * heading))
        for i, (x, f) in enumerate(SEATS):
            n = unit([s * (RISE - .066), 1, .0678]); o = np.array([s * x, float(top(x, f)) + float(gun_up(x, f)), f]); well(ship, skin, n, o, 0, ["gun_deck"])
            guns.append(("heavy_dual" if i < 3 else "ion_dual", o + n * .5, n, s * 75))
        x, f = QUADS; n = slope(s, -1); o = np.array([s * x, float(bottom(x, f)), f]); well(ship, skin, n, o, 0, ["fore_core_lower", "shoulder_belly", "ridge_mid"], False); guns.append(("heavy_quad", o + n * .5, n, s * 20))
        o = np.array([s * 19.0, float(bottom(19, 956)) - .6, 956.]); n = unit((0, -1, .02)); pedestal(ship, skin, o, n, 12.6, 1.0, ["bow_head", "bow_keel"]); guns.append(("medium", o + n * 1.1, n, s * 6))
    for f, up in STEPS3: guns.append(("medium", np.array([0, float(top(0, f)) + up + .1, f]), unit((0, 1, .0)), 0))
    order = ["battery", "ion_small", "heavy_dual", "ion_dual", "heavy_quad", "medium"]; guns.sort(key=lambda g: order.index(g[0]))
    assert len(guns) == 135, len(guns)
    finish("isd_imperial_1", {**parts, **doors()}, skin, guns)
