"""Lunar-class cruiser, 5,000 m. Built by tools/models.ps1."""
from gothic import *


def build():
    y = Yard(42, 38)
    ring = y.prow([(2700, 52, -170, 205), (2620, 98, -215, 245), (2500, 136, -250, 268), (2250, 204, -285, 288), (1950, 262, -294, 294), (1650, 312, -298, 298)], (2640, 2502, 2330, 2160, 1990, 1820, 1668))
    y.gallery(ring, 2470, 1700, 60, 16, 26)
    turrets.skull(y.p, (0, 60, 2706), (0, .12, 1), (0, 1, -.12), 62)
    y.ram(-322, 1580, 2660, 38)
    y.masts([(0, 285, 2380), (0, 292, 2050)], 210)
    # Six torpedo tubes in the bow.
    for x in (-46, 46):
        for h in (-120, -20, 150): y.p.turned(np.array([x, h, 2612.]), (0, 0, 1), [(0, 34), (96, 34), (104, 30), (104, 23), (40, 21), (40, 0)], [IRON, BRASS, BRASS, DARK, DARK], 36, rough=.45, metal=.5, fine=.8)
    y.body([(1650, ring8(-240, 240, -260, 260, 90)), (1590, ring8(-240, 240, -260, 260, 90))], IRON, grit=1.4)
    y.body([(1590, ring8(-330, 330, -290, 280, 80)), (1000, ring8(-360, 360, -300, 290, 80))])
    y.body([(1000, ring8(-330, 330, -280, 270, 80)), (960, ring8(-330, 330, -280, 270, 80))], IRON, grit=1.4)
    y.body([(960, ring8(-385, 385, -300, 295, 80)), (-750, ring8(-385, 385, -300, 295, 80))])
    y.body([(1560, ring8(-140, 140, 280, 340, 20)), (-880, ring8(-140, 140, 280, 340, 20))], STONE)
    y.buttresses(345, -220, 210, 1560, 1030, 11, 26)
    y.arcade(347, -60, 110, 1533, 1057, 10)
    # Broadside: macrocannon bays between the great ribs, two rows on each side.
    y.buttresses(385, -240, 235, 940, -730, 25, 30)
    bays = np.linspace(905.2, -695.2, 24)
    y.bosses(386, 62, bays, 20)
    y.slots(386, -215, -20, bays, 44)
    y.slots(331, -205, -75, np.linspace(1533, 1057, 10), 38, 2)
    y.arcade(386, 128, 196, 905, -695, 24)
    y.flying(208, 296, 142, 338, 900, -700, 24, ((250, 105), (-450, 105)))
    y.ridge(340, 1480, 1080, 70, 5)
    y.masts([(0, 340, 1010), (0, 340, 300), (0, 340, -300)], 260)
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
        for f in (250, -450):                                               # each lance stands on a drum that grows out of the edge of the deck
            y.p.turned(np.array([s * 262., 190, f]), (0, 1, 0), [(0, 84), (70, 84), (74, 80), (96, 80), (100, 76), (105.3, 76), (105.3, 0)], [IRON, BRASS, HULL, BRASS, STONE, IRON], 48, rough=.55, metal=.4, fine=.9)
            a = np.arange(24) * np.pi / 12
            d, e = np.stack([np.cos(a), a * 0, np.sin(a)], 1), np.stack([-np.sin(a), a * 0, np.cos(a)], 1)
            y.p.boxes(d * 85 + [s * 262., 226, f], [[2.6, 34, 3.4]], e, (0, 1, 0), d, STONE, .6, rough=.6, metal=.3, fine=.7)
            y.skin.hull([[(s * 262 + 83 * np.cos(q), h, f + 83 * np.sin(q)) for q in np.arange(12) * np.pi / 6] for h in (190, 295)])
        for f in (250, -450): y.guns.append(("lance", (s * 262, 295.5, f), (0, 1, 0), s * 75))
        for f in np.linspace(2150, -1650, 26):
            if abs(f - 250) < 120 or abs(f + 450) < 120 or abs(f - 1086) < 30 or -1520 < f < -980: continue
            y.guns.append(("defence", (s * (130 if f > 1650 else 250), 292 if f > 1650 else 281 if f > 960 else 296 if f > -760 else 301, f), (0, 1, 0), s * 60))
        for f in np.linspace(2100, -1650, 22): y.guns.append(("defence", (s * (120 if f > 1650 else 230), -293 if f > 1650 else -300.5, f), (0, -1, 0), s * 60))
    y.done("lunar_cruiser", {"lance": turrets.macro(90, 90, 3, 135, lance=True), "defence": turrets.defence(16, 16)})
