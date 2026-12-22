"""Where each turret may point: for every 5 degrees round it, how far its barrels must be raised so that a shot clears its own ship, and
so that the barrels themselves touch nothing. Found by looking along the barrels from their pivot, against the solid shape of the ship and
of the other turrets. 99: that way is closed. The game reads the tables from shape.json."""
import numpy as np
from mathutils.bvhtree import BVHTree
import solid

STEPS, CLOSED = 72, 99


def axes(up):
    """Turn 0, turn 90 and straight up, as the game has them (turret_axes in sim/components.cpp)."""
    up = np.asarray(up, float) / np.linalg.norm(up)
    ahead = np.array([0, 0, 1.0]) - up * up[2]; ahead /= np.linalg.norm(ahead)
    side = np.cross(up, ahead)
    return ahead, side * (-1 if side[0] < 0 else 1), up


def around(points, at, frame, turn=0.0):
    ahead, side, up = frame
    c, s = np.cos(turn), np.sin(turn)
    f, x = ahead * c + side * s, side * c - ahead * s
    p = np.asarray(points, float)
    return np.asarray(at, float) + p[:, :1] * x + p[:, 1:2] * up + p[:, 2:] * f


def free(pieces, guns, turrets, layout, long):
    """[(shot, barrel)], one row per turret."""
    hull = solid.tree_of(pieces)
    frames = [axes(t[2]) for t in turrets]
    houses = []  # every house as a round post, whichever way it points
    for (kind, at, _, _), frame in zip(turrets, frames):
        p = np.concatenate([b[0] for b, _ in guns[kind].house.skin.bodies])
        r, h, a = np.hypot(p[:, 0], p[:, 2]).max(), p[:, 1].max(), np.arange(12) * np.pi / 6
        houses.append((solid.convex(around([(r * np.cos(q), y, r * np.sin(q)) for q in a for y in (0, h)], at, frame)), r + h))
    places = np.array([t[1] for t in turrets], float).reshape(-1, 3)
    out, shut = [], []
    for i, ((kind, at, _, _), frame) in enumerate(zip(turrets, frames)):
        g, rule = guns[kind], layout["turrets"][kind]
        low, high = int(np.floor(rule.get("lowest_deg", -5))), int(rule.get("highest_deg", 80))
        muzzles = np.array(g.muzzles)
        reach = (muzzles[:, 2] - g.pivot[2]).max() * 1.03
        thick = max(np.ptp(b[0][:, 1]) for b, _ in g.guns.skin.bodies) / 2
        xs = sorted({float(muzzles[:, 0].min()), float(muzzles[:, 0].max())})
        near = [j for j in range(len(turrets)) if j != i and np.linalg.norm(places[j] - places[i]) < long * .25]
        others = solid.tree_of([("", houses[j][0]) for j in near]) if near else None
        trees = [hull] + ([others] if others else [])
        rows = np.full((2, STEPS), low)
        def first(turn, xs, length):
            """The lowest free angle in this direction, coming from above."""
            c, s = np.cos(turn), np.sin(turn)
            f, x, up = frame[0] * c + frame[1] * s, frame[1] * c - frame[0] * s, frame[2]
            start = [np.asarray(at) + x * q + up * g.pivot[1] + f * g.pivot[2] for q in xs]
            for e in range(high, low - 1, -1):
                a = np.radians(e)
                way, down = f * np.cos(a) + up * np.sin(a), up * np.cos(a) - f * np.sin(a)
                for o in start:
                    o = (o - down * thick * .9).tolist()
                    for tree in trees:
                        if tree.ray_cast(o, way.tolist(), length)[0] is not None: return CLOSED if e == high else e + 1
            return low
        edge = [xs[0] - thick, *xs, xs[-1] + thick]
        for k in range(STEPS):
            turn = np.radians(-180 + k * 360 / STEPS)
            rows[0, k] = first(turn, xs, long * 2)
            # Barrels sweep through everything between two rows of the table, so they are tried there too, at their full width.
            rows[1, k] = max(first(turn + np.radians(q), edge, reach) for q in (-1.25, 0, 1.25))
        rows[0] = np.maximum(rows[0], rows[1])
        out.append(rows)
        if (rows[0] < 45).mean() < .3: shut.append(f"{kind} at {np.round(at).tolist()}: {(rows[0] < 45).mean() * 360:.0f} degrees")
    if out: print(f"  arcs: turrets can fire level over {np.mean([(r[0] <= 5).mean() for r in out]) * 360:.0f} degrees on average" + "".join("\n    hardly any room: " + q for q in shut))
    return out
