"""Zones of a ship from the structure each should have. Used by data/ships/<ship>/zones.py; the Victory's is the example.

A ship's layout.json gives each zone a strength, and the game shares the structure out from that by size. Which strength gives a zone
60,000 points is hard to guess, so here you name the points, in thousands, and the strengths are worked out.
"""
import json, os, pathlib, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import shipdata

LISTS = ("modules", "zones", "doors", "engines", "thrusters", "tube_hatches", "launchers", "guns", "lamps", "hangars", "provenance")
MAPS = ("outline", "turrets", "handling", "templates")
at = lambda x, y, f: {"right_m": round(float(x), 2), "up_m": round(float(y), 2), "fwd_m": round(float(f), 2)}
faces = lambda *f, armour=1.25, damage=.8: {"faces": list(f), "armour": armour, "damage": damage}  # for reinforced=


def lamp(x, y, f, colour, reach_m, size_m, strength, zone=None, hangar=None):
    out = dict(at=at(x, y, f), colour=colour, reach_m=reach_m, size_m=size_m, strength=strength, zone=zone, hangar=hangar)
    return {k: v for k, v in out.items() if v is not None}


class Zones:
    def __init__(self): self.rows, self.want = [], {}

    def add(self, id, x, y, f, want, holds, mirror=False, **more):
        """A box in metres. want: thousands of points, for one side when mirrored. holds: what is in it, for the player to read. more: armour, damage, material, reinforced, apart."""
        q = dict(id=id, right_m=[round(v, 1) for v in x], up_m=[round(v, 1) for v in y], fwd_m=[round(v, 1) for v in f])
        if mirror: q["mirror"] = ["right"]
        self.rows.append({**q, **more, "holds": holds}); self.want[id] = want * 1000

    def total(self): return sum(self.want[q["id"]] * (2 if "mirror" in q else 1) for q in self.rows)

    def balance(self, hull_structure):
        """Finds the strengths. The points are scaled so that together they give hull_structure: a ship is lost once 60% of its zones' points are gone."""
        for q in self.rows: q["strength"] = 1.0
        layout = {"zones": self.rows, "hull_structure": hull_structure}
        scale = hull_structure / shipdata.LOST_SHARE / self.total()
        print(f"wanted {self.total():,.0f} points in all zones; with this hull each zone gets {scale:.2%} of what is wanted")
        for _ in range(400):
            now = {q["base"]: q["structure"] for q in shipdata.expand_zones(layout)}
            for q in self.rows: q["strength"] *= self.want[q["id"]] * scale / now[q["id"]]
        middle = sorted(q["strength"] for q in self.rows)[len(self.rows) // 3]
        out = []
        for q in self.rows:
            holds = q["holds"]; out.append({**{k: v for k, v in q.items() if k not in ("holds", "strength")}, "strength": round(max(.02, q["strength"] / middle), 3), "holds": holds})
        return out


def text(data):
    """JSON with one line for each zone, lamp or tube, so that changes are easy to read."""
    line = lambda v: json.dumps(v, ensure_ascii=False)
    def value(k, v):
        if k in LISTS: return "[\n" + ",\n".join("    " + line(q) for q in v) + "\n  ]"
        if k in MAPS: return "{\n" + ",\n".join(f'    "{a}": {line(b)}' for a, b in v.items()) + "\n  }"
        return line(v)
    return "{\n" + ",\n".join(f'  "{k}": {value(k, v)}' for k, v in data.items()) + "\n}\n"


def write(folder, layout, ship):
    """Writes both files, then prints the share of each zone and everything wrong with the zones."""
    folder = pathlib.Path(folder)
    for name, data in (("layout.json", layout), ("ship.json", ship)): (folder / name).write_text(text(data), encoding="utf-8", newline="\n")
    zones = shipdata.expand_zones(layout)
    all_ = sum(z["structure"] for z in zones)
    print(f"{layout['id']}: {len(zones)} zones, {len(ship.get('lamps', []))} lamps, zones hold {all_:,.0f} points, lost after {layout['hull_structure']:,.0f}")
    print("  strongest:", ", ".join(f"{z['id']} {z['structure'] / all_:.1%}" for z in sorted(zones, key=lambda z: -z["structure"])[:8]))
    bad = shipdata.problems(dict(path=folder / "layout.json", layout=layout, zones=zones, joints=shipdata.joints(zones), parts=[]))
    for q in bad: print("  wrong:", q)
    return not bad
