"""Sword-class frigate, 1,600 m. Run by tools/blender/build.py inside Blender."""
from gothic import *


def build():
    y = Yard(41, 16)
    # The prow: a tall armoured wedge like a ploughshare, banded in brass.
    y.body([(850, ring8(-10, 10, -70, 60, 8)), (780, ring8(-34, 34, -88, 88, 20)), (700, ring8(-60, 60, -100, 100, 30)), (480, ring8(-90, 90, -110, 110, 36))], PROW, windows=0, grit=.12)
    for f, w, h in ((778, 36, 90), (700, 62, 102), (600, 78, 107), (500, 91, 112)): y.band(f, 9, ring8(-w, w, -h, h, w * .4 + 4))
    y.body([(480, ring8(-70, 70, -95, 95, 30)), (440, ring8(-70, 70, -95, 95, 30))], IRON, grit=1.4)
    # Gun decks.
    y.body([(440, ring8(-92, 92, -105, 100, 26)), (140, ring8(-100, 100, -110, 104, 26)), (-200, ring8(-100, 100, -110, 104, 26))], sides={4: dict(windows=8)})
    y.body([(430, ring8(-40, 40, 95, 126, 8)), (-200, ring8(-40, 40, 95, 126, 8))], STONE)
    y.buttresses(100, -86, 78, 400, -180, 25, 10)
    y.arcade(100.5, -20, 40, 388, -168, 24)
    y.ridge(126, 270, -120, 16, 7)
    y.body([(-200, ring8(-86, 86, -100, 100, 24)), (-230, ring8(-86, 86, -100, 100, 24))], IRON, grit=1.4)
    y.body([(-230, ring8(-110, 110, -110, 110, 26)), (-540, ring8(-110, 110, -110, 110, 26))])
    y.buttresses(110, -86, 86, -250, -525, 11, 11)
    y.arcade(110.5, -50, 50, -264, -511, 10)
    # Command tower.
    y.tower(-50, 50, 110, 220, -500, -340, .82, 3, False)
    y.tower(-30, 30, 220, 330, -470, -370, .7, 3)
    y.antennas([(20, 330, -380, 1), (-20, 330, -380, 1), (0, -150, -640, -1), (0, -110, 300, -1), (0, -110, 0, -1)], 70)
    # Drives and fins.
    y.body([(-540, ring8(-96, 96, -100, 100, 24)), (-565, ring8(-96, 96, -100, 100, 24))], IRON, grit=1.4)
    y.body([(-565, ring8(-110, 110, -110, 110, 30)), (-660, ring8(-106, 106, -106, 106, 34))])
    y.drives([(a * 54, b * 54) for a in (-1, 1) for b in (-1, 1)], 46, -650, 100)
    for s in (-1, 1):
        fin = lambda x, a, b, h: (x, [(-h, a), (-h, b), (h, b), (h, a)])
        rings = [[(s * x, v, f) for v, f in pts] for x, pts in (fin(105, -560, -730, 9), fin(150, -610, -740, 4))]
        y.skin.hull(rings)
        A, B = np.array(rings[0]), np.array(rings[1])
        for j, out in ((0, (0, -1, 0)), (1, (0, 0, -1)), (2, (0, 1, 0)), (3, (s, 0, 1))): panel(y.p, y.rng, [A[j], B[j], B[(j + 1) % 4], A[(j + 1) % 4]], PROW if j % 2 == 0 else BRASS, 40, 12, out=out, grit=.2, fine=1)
        panel(y.p, y.rng, B, BRASS, 40, 12, out=(s, 0, 0))
    y.body([(-560, ring8(-14, 14, -150, -100, 5)), (-700, ring8(-14, 14, -150, -100, 5))], IRON)
    for f in (400, 310, 40, -170): y.guns.append(("battery", (0, 126, f), (0, 1, 0), 0, 70))
    for s in (-1, 1):
        for f in np.linspace(660, -500, 14): y.guns.append(("defence", (s * (62 if f > 480 else 70), (96 if f > 480 else 104 if f > -200 else 110) + .5, f), (0, 1, 0), s * 60, 50))
        for f in np.linspace(420, -500, 11): y.guns.append(("defence", (s * 60, -110.5, f), (0, -1, 0), s * 60, 50))
    look = dict(hull=IRON * 1.15, steel=DARK * 1.8, pale=BRASS)
    y.done("sword_frigate", {"battery": turret(36, 2, 58, 13, **look), "defence": turret(8, 2, 10, 2.4, **look)})
