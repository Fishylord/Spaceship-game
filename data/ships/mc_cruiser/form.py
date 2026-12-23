"""The large forms of the Mon Calamari cruiser: one flowing hull, and the bulges that stand on it with a crease round them.

Widths, heights and places were measured on the pictures named on the ship's page: the same points were found in several of them, which gives
the places of the cameras, and with these the outline seen from above, below and the side. All numbers in metres: ahead, to starboard, up."""
import numpy as np
from smooth import Body, Skinned, merged

STERN = -650.0


def core():
    """The long body. It carries most of the bulk itself, so that the bulges need only rise a little out of it. Rows: fwd, right, up, half width, height above, depth below."""
    return Body([(721, 0, 2, 21, 18, 17), (694, 0, 2, 28, 23, 21), (655, 0, 1, 38, 31, 30), (600, 0, 0, 52, 42, 44), (560, 0, 0, 63, 51, 55), (500, 0, 0, 80, 63, 65), (440, 0, 0, 91, 73, 68), (380, 0, 0, 100, 80, 66),
                 (310, 0, 0, 107, 83, 59), (240, 0, 0, 113, 83, 58), (160, 0, 0, 117, 81, 59), (80, 0, 0, 120, 81, 60), (20, 0, 0, 122, 86, 64), (-37, 0, 0, 124, 93, 77), (-100, 0, 0, 126, 98, 89), (-170, 0, 0, 128, 99, 92), (-240, 0, 0, 130, 94, 89),
                 (-320, 0, 0, 128, 82, 77), (-400, 0, 0, 125, 71, 65), (-500, 0, 0, 122, 67, 57), (-600, 0, 0, 114, 61, 53), (STERN, 0, 0, 108, 57, 50)], 32, 0, 2.35)


def fins():
    """The flat body that spreads like the fins of a ray. It begins far ahead and carries the bulges on the flanks."""
    return Body([(330, 0, 0, 84, 26, 26), (270, 0, 0, 104, 33, 33), (225, 0, 0, 118, 37, 37), (164, 0, 0, 139, 40, 39), (96, 0, 0, 155, 41, 40), (20, 0, 0, 163, 42, 41), (-60, 0, 0, 165, 42, 41), (-128, 0, 0, 166, 42, 40), (-177, 0, 0, 173, 42, 40), (-231, 0, 0, 191, 43, 41), (-294, 0, 0, 215, 44, 41), (-353, 0, 0, 235, 45, 41),
                 (-409, 0, 0, 249, 45, 40), (-471, 0, 0, 259, 44, 39), (-526, 0, 0, 260, 42, 38), (-562, 0, 0, 255, 41, 37), (-603, 0, 0, 236, 39, 35), (STERN, 0, 0, 211, 37, 33)], 150, 0, 1.9)


def bulges():
    """Name: body. Low swellings: each stands only some 6 to 14 m out of the hull, with a fine crease round it, and runs out to a point behind.
    Port and starboard are not quite the same, as on every ship of these builders."""
    b = {}
    b["dorsal"] = Body([(40, 4, 40, 84, 44, 40), (-30, 4, 41, 104, 58, 40), (-130, 4, 42, 114, 64, 40), (-220, 4, 42, 115, 63, 40), (-300, 2, 42, 106, 59, 40), (-380, -2, 43, 86, 51, 40), (-474, -10, 45, 60, 40, 38)], 190, 260, 2.2, tail=1.35)
    b["fore_s"] = Body([(545, 34, 34, 42, 38, 34), (430, 42, 36, 49, 48, 38), (320, 50, 37, 53, 52, 40), (200, 54, 38, 50, 49, 40), (78, 58, 41, 36, 40, 36)], 230, 240, 2.05, tail=1.3)
    b["fore_p"] = Body([(532, -34, 34, 41, 37, 34), (425, -43, 36, 49, 47, 38), (315, -51, 37, 54, 51, 40), (195, -55, 38, 50, 48, 40), (70, -59, 41, 36, 40, 36)], 220, 240, 2.05, tail=1.3)
    b["side_s"] = Body([(262, 86, 2, 46, 30, 30), (170, 98, 2, 58, 39, 39), (90, 108, 2, 65, 43, 42), (10, 114, 3, 64, 43, 42), (-70, 124, 4, 53, 39, 38), (-150, 148, 5, 32, 28, 28)], 190, 190, 2.0, tail=1.2)
    b["side_p"] = Body([(256, -86, 2, 46, 31, 31), (160, -99, 2, 59, 39, 40), (80, -109, 2, 65, 43, 43), (0, -115, 3, 64, 43, 42), (-80, -126, 4, 52, 39, 38), (-158, -149, 5, 31, 28, 28)], 190, 190, 2.0, tail=1.2)
    b["chin"] = Body([(640, 2, -30, 48, 20, 36), (560, 2, -36, 66, 26, 45), (470, 2, -38, 74, 28, 49), (390, 2, -38, 66, 28, 45), (300, 2, -36, 44, 24, 33)], 140, 170, 2.05, tail=1.15)
    b["belly"] = Body([(16, 0, -44, 78, 34, 48), (-70, 0, -44, 100, 36, 59), (-170, 0, -44, 106, 36, 60), (-260, 0, -43, 98, 36, 57), (-360, -2, -42, 78, 34, 48), (-470, -5, -41, 54, 30, 36)], 110, 250, 2.1, tail=1.3)
    return b


FRONT = 292.0


def housing():
    """The bulge under the hangar. Its after end is cut off slanting: that is the mouth."""
    return Body([(FRONT, 0, -40, 70, 26, 38), (200, 0, -44, 88, 30, 53), (120, 0, -47, 91, 31, 57), (40, 0, -49, 84, 32, 56), (-30, 0, -50, 72, 32, 55)], 175, 0, 2.2)


def mouth(y):
    """How far aft the shell of the housing reaches at a height: a lip that runs back into a tongue below."""
    t = np.clip((-60 - np.asarray(y, float)) / 45, 0, 1)
    return 92 - 84 * t ** 1.7


def hull(fine=(3.5, 3.5)):
    b = merged([core(), fins()], 6.5, fine)
    g = b.grid.copy()                                   # the edge over the engines is not straight: it draws back on both sides of the centre one
    g[:, :, 2] += (13 * np.exp(-((np.abs(g[:, :, 0]) - 78) / 42) ** 2) + 3) * np.clip((-560 - g[:, :, 2]) / 90, 0, 1) ** 2
    out = Skinned(g, b.inside); out.depth = b.depth
    return out


def shell(deep=0.0, step=3.5):
    """The skin of the housing as far as the mouth, or its lining `deep` metres further in."""
    b = housing()
    g, n = b.grid, b.normals
    v = g[len(g) * 3 // 4, :, 1]
    end = mouth(v)
    way = np.linspace(0, 1, int(285 / step)) ** .8
    out = np.empty((len(way), g.shape[1], 3))
    for j in range(g.shape[1]):
        z = FRONT + (end[j] - FRONT) * way
        q = g[:, j] - n[:, j] * deep
        order = np.argsort(q[:, 2])
        for i in range(3): out[:, j, i] = np.interp(z, q[order, 2], q[order, i]) if i < 2 else z
    return Skinned(out, b.holds)


def inner():
    """The smaller hull inside the stern, from which the engines stand out. It is cut off slanting towards the outer engines."""
    def small(b, k): s = b.s.copy(); s[:, 3:] *= k; return Body(s[s[:, 0] <= -500 + 5], 0, 0, b.square)
    b = merged([small(core(), .80), small(fins(), .80)], 6.5)
    g = b.grid.copy()
    g[:, :, 2] -= (24 - 32 * np.clip((np.abs(g[:, :, 0]) - 70) / 130, 0, 1)) * np.clip((-590 - g[:, :, 2]) / 60, 0, 1)
    return Skinned(g, b.inside, front=False)
