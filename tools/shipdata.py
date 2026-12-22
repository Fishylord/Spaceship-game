"""Read ship layouts: 3D zones from data/ships/*/layout.json and parts from the Layout tables in the ship pages.

Shared by check_docs.py and build_board.py. Standard library only.
"""

import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
AXES = ("right_m", "up_m", "fwd_m")
EPS = 1e-6
LOST_SHARE = 0.6  # a ship is lost when this share of its zone structure is gone


def expand_zones(layout):
    """Apply mirrors. Returns zones with an id, a (low, high) range per axis, a strength and a note."""
    zones = []
    for zone in layout["zones"]:
        box = [tuple(zone[a]) for a in AXES]
        base = {"strength": zone.get("strength", 1.0), "holds": zone["holds"], "base": zone["id"],
                "apart": zone.get("apart", [])}
        if "right" in zone.get("mirror", []):
            low, high = box[0]
            zones.append({**base, "id": zone["id"] + "_s", "box": box})
            zones.append({**base, "id": zone["id"] + "_p", "box": [(-high, -low), box[1], box[2]]})
        else:
            zones.append({**base, "id": zone["id"], "box": box})
    total = sum(volume(z) * z["strength"] for z in zones)
    pool = layout["hull_structure"] / LOST_SHARE
    # Half by size, half shared equally, so thin but important zones are not paper.
    weight = sum(z["strength"] for z in zones)
    for z in zones:
        z["structure"] = pool * (0.5 * volume(z) * z["strength"] / total + 0.5 * z["strength"] / weight)
    return zones


def volume(zone):
    size = [high - low for low, high in zone["box"]]
    return size[0] * size[1] * size[2]


def contact(a, b):
    """Shared face area of two boxes in m2, and the axis they meet on. (0, None) if they do not touch."""
    for axis in range(3):
        if abs(a["box"][axis][1] - b["box"][axis][0]) < EPS or abs(b["box"][axis][1] - a["box"][axis][0]) < EPS:
            area = 1.0
            for other in range(3):
                if other != axis:
                    low = max(a["box"][other][0], b["box"][other][0])
                    high = min(a["box"][other][1], b["box"][other][1])
                    area *= max(0.0, high - low)
            if area > EPS:
                return area, axis
    return 0.0, None


def joints(zones):
    """Every pair of zones that touch, unless a layout says they stay apart (such as open S-foils)."""
    found = []
    for i, a in enumerate(zones):
        for b in zones[i + 1:]:
            if a["base"] in b["apart"] or b["base"] in a["apart"]:
                continue
            area, axis = contact(a, b)
            if area:
                found.append((a["id"], b["id"], area, axis))
    return found


def joint_strength(zones, a, b, area):
    """Weaker zone's structure, scaled by how much of the smaller zone's largest face is shared."""
    by_id = {z["id"]: z for z in zones}
    one, two = by_id[a], by_id[b]
    size = [high - low for low, high in min((one, two), key=volume)["box"]]
    largest = max(size[0] * size[1], size[0] * size[2], size[1] * size[2])
    return min(one["structure"], two["structure"]) * (area / largest) ** 0.5


def zone_at(zones, point):
    """A part on a shared face belongs to the zone on the higher side of that face."""
    for z in zones:
        if all(low - EPS <= p < high - EPS for p, (low, high) in zip(point, z["box"])):
            return z
    for z in zones:  # outermost faces
        if all(low - EPS <= p <= high + EPS for p, (low, high) in zip(point, z["box"])):
            return z
    return None


def _cell(text):
    """'±110.8 to ±421.1' -> (110.8, 421.1, True)"""
    numbers = [float(n) for n in re.findall(r"-?\d+(?:\.\d+)?", text.replace("−", "-"))]
    if not numbers:
        return None
    return numbers[0], numbers[-1], "±" in text


def parts(page_text):
    """Expand every row of the Layout tables into points: (name, right, up, fwd)."""
    match = re.search(r"^## Layout\n(.*?)(?=^## )", page_text, re.S | re.M)
    points = []
    for line in (match.group(1) if match else "").splitlines():
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if not line.startswith("|") or len(cells) < 5 or not cells[1].isdigit():
            continue
        ranges = [_cell(c) for c in cells[2:5]]
        if None in ranges:
            continue
        signs = [(1, -1) if r[2] else (1,) for r in ranges]
        groups = [(a, b, c) for a in signs[0] for b in signs[1] for c in signs[2]]
        each = max(1, int(cells[1]) // len(groups))
        for group in groups:
            for n in range(each):
                t = n / (each - 1) if each > 1 else 0.0
                points.append((cells[0], *[s * (r[0] + (r[1] - r[0]) * t) for s, r in zip(group, ranges)]))
    return points


def load_all():
    ships = []
    for path in sorted((ROOT / "data" / "ships").glob("*/layout.json")):
        layout = json.loads(path.read_text(encoding="utf-8"))
        if "page" not in layout: continue  # added with tools/add_ship.ps1; it has no design page
        page = ROOT / layout["page"]
        zones = expand_zones(layout)
        ships.append({"path": path, "layout": layout, "page": page, "zones": zones, "joints": joints(zones),
                      "parts": parts(page.read_text(encoding="utf-8"))})
    return ships


def problems(ship):
    """Everything wrong with one ship's zones."""
    name, zones, layout = ship["layout"]["id"], ship["zones"], ship["layout"]
    found = []
    ids = [z["id"] for z in zones]
    found += [f"{name}: zone id {i} used twice" for i in sorted({i for i in ids if ids.count(i) > 1})]
    for i, a in enumerate(zones):
        for b in zones[i + 1:]:
            if all(min(x[1], y[1]) - max(x[0], y[0]) > EPS for x, y in zip(a["box"], b["box"])):
                found.append(f"{name}: zones {a['id']} and {b['id']} overlap")
    reached, links = {ids[0]}, ship["joints"]
    while True:
        more = {b for a, b, *_ in links if a in reached} | {a for a, b, *_ in links if b in reached}
        if more <= reached:
            break
        reached |= more
    found += [f"{name}: zone {i} touches nothing" for i in ids if i not in reached]
    for axis, key in ((2, "length_m"), (0, "width_m"), (1, "height_m")):
        size = max(z["box"][axis][1] for z in zones) - min(z["box"][axis][0] for z in zones)
        want = layout["dimensions"][key]
        if abs(size - want) > 0.03 * want:
            found.append(f"{name}: zones span {size:g} m, but {key} is {want:g}")
    for part, *point in ship["parts"]:
        if zone_at(zones, point) is None:
            found.append(f"{name}: {part} at {[round(p, 1) for p in point]} is in no zone")
    return found


if __name__ == "__main__":
    for s in load_all():
        z = s["zones"]
        low, high = min(z, key=lambda v: v["structure"]), max(z, key=lambda v: v["structure"])
        print(f"{s['layout']['id']:18} {len(z):3} zones {len(s['joints']):3} joints {len(s['parts']):3} parts  "
              f"structure {low['structure']:.0f} ({low['id']}) to {high['structure']:.0f} ({high['id']})")
        for p in problems(s):
            print("   ", p)
