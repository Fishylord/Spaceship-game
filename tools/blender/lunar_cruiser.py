"""Lunar-class cruiser, 5,000 m. Run by tools/blender/build.py inside Blender."""
from gothic import *


def build():
    y = Yard(42, 38)
    y.body([(2700, ring8(-46, 46, -190, 210, 40)), (2500, ring8(-130, 130, -270, 270, 70)), (2250, ring8(-200, 200, -292, 292, 90)), (1650, ring8(-316, 316, -300, 300, 110))], PROW, windows=2, grit=.10)
    for f, w, h in ((2502, 134, 274), (2250, 206, 297), (2050, 246, 302), (1850, 282, 305), (1680, 316, 306)): y.band(f, 22, ring8(-w, w, -h, h, w * .4 + 4))
    # Six torpedo tubes in the bow.
    for x in (-62, 0, 62):
        for h in (-95, 95): y.p.turned(np.array([x, h, 2510.]), (0, 0, 1), [(0, 34), (96, 34), (104, 30), (104, 23), (40, 21), (40, 0)], [IRON, BRASS, BRASS, DARK, DARK], 36, rough=.45, metal=.5, fine=.8)
    y.body([(1650, ring8(-240, 240, -260, 260, 90)), (1590, ring8(-240, 240, -260, 260, 90))], IRON, grit=1.4)
    y.body([(1590, ring8(-330, 330, -290, 280, 80)), (1000, ring8(-360, 360, -300, 290, 80))])
    y.body([(1000, ring8(-330, 330, -280, 270, 80)), (960, ring8(-330, 330, -280, 270, 80))], IRON, grit=1.4)
    y.body([(960, ring8(-385, 385, -300, 295, 80)), (-750, ring8(-385, 385, -300, 295, 80))])
    y.body([(1560, ring8(-140, 140, 280, 340, 20)), (-880, ring8(-140, 140, 280, 340, 20))], STONE)
    y.buttresses(345, -220, 210, 1560, 1030, 11, 26)
    y.arcade(347, -60, 110, 1533, 1057, 10)
    # Broadside: macrocannon bays between the great ribs, two rows on each side.
    y.buttresses(385, -240, 235, 940, -730, 25, 30)
    for f in np.linspace(905, -695, 24):
        for h in (-120, 60):
            for s in (-1, 1):
                at = np.array([s * 384., h, f])
                y.p.box(at + [s * 5, 0, 0], (16, 84, 38), DARK, 3, rough=.6, metal=.4, fine=.8)
                for q in (-20, 20): y.p.turned(at + [0, q, 0], (s, 0, 0), [(0, 13), (20, 13), (22, 9.5), (52, 8), (53, 10.5), (60, 10.5), (60, 6.5), (45, 6), (45, 0)], [IRON, BRASS, IRON, IRON, BRASS, BRASS, DARK, DARK], 20, rough=.45, metal=.55, fine=.5)
    y.arcade(386, 128, 196, 905, -695, 24)
    y.ridge(340, 1480, 1080, 70, 5)
    y.ridge(340, 760, -780, 60, 14)
    y.body([(-750, ring8(-340, 340, -280, 280, 80)), (-800, ring8(-340, 340, -280, 280, 80))], IRON, grit=1.4)
    y.body([(-800, ring8(-400, 400, -300, 300, 90)), (-1700, ring8(-400, 400, -300, 300, 90))])
    y.buttresses(400, -220, 215, -830, -1660, 14, 30)
    y.arcade(401.5, -120, 130, -862, -1628, 13)
    # The citadel and its spire.
    y.tower(-180, 180, 300, 600, -1600, -900, .80, 4, False)
    y.tower(-110, 110, 600, 830, -1480, -1080, .68, 4)
    y.tower(-55, 55, 600, 700, -1060, -960, .7, 2)
    for s in (-1, 1): y.tower(s * 240 - 50, s * 240 + 50, 300, 430, -1500, -1000, .8, 2, False)
    y.antennas([(60, 830, -1120, 1), (-60, 830, -1120, 1), (0, -450, 800, -1), (0, -450, 300, -1), (0, -450, -300, -1), (0, -450, -800, -1)], 190)
    y.body([(900, ring8(-30, 30, -430, -290, 12)), (700, ring8(-80, 80, -450, -290, 25)), (-900, ring8(-80, 80, -450, -290, 25))], IRON)
    y.body([(-1700, ring8(-330, 330, -270, 270, 80)), (-1760, ring8(-330, 330, -270, 270, 80))], IRON, grit=1.4)
    y.body([(-1760, ring8(-360, 360, -300, 300, 90)), (-1990, ring8(-345, 345, -290, 290, 100))])
    y.drives([(a * 178, b * 148) for a in (-1, 1) for b in (-1, 1)], 136, -1970, 330)
    for s in (-1, 1):
        for f in (250, -450): y.guns.append(("lance", (s * 262, 295, f), (0, 1, 0), s * 75, 35))
        for f in np.linspace(2150, -1650, 26):
            if abs(f - 250) < 90 or abs(f + 450) < 90 or -1520 < f < -980: continue
            y.guns.append(("defence", (s * (130 if f > 1650 else 250), 292 if f > 1650 else 281 if f > 960 else 296 if f > -760 else 301, f), (0, 1, 0), s * 60, 50))
        for f in np.linspace(2100, -1650, 22): y.guns.append(("defence", (s * (120 if f > 1650 else 230), -293 if f > 1650 else -300.5, f), (0, -1, 0), s * 60, 50))
    look = dict(hull=IRON * 1.15, steel=DARK * 1.8, pale=BRASS)
    y.done("lunar_cruiser", {"lance": turret(90, 3, 170, 24, **look), "defence": turret(16, 2, 20, 4.6, **look)})
