"""Ships made elsewhere: turns data/ships/<ship>/source.<glb, fbx, obj, stl or ply> into a model, a solid shape, zones and a first set of numbers.

import.json next to it says how: {"name", "length_m", "turn_deg"}. layout.json and ship.json are only written if they are
missing, so whatever is improved in them by hand stays. All the numbers in them are estimates from the size of the ship.
"""
import glob, json, os
import bpy
import numpy as np
from shape import Part, SHIPS, finish
import solid

MOST = 1_500_000  # triangles
LOAD = {
    ".glb": lambda f: bpy.ops.import_scene.gltf(filepath=f), ".fbx": lambda f: bpy.ops.import_scene.fbx(filepath=f, use_anim=False),
    ".obj": lambda f: bpy.ops.wm.obj_import(filepath=f), ".stl": lambda f: bpy.ops.wm.stl_import(filepath=f), ".ply": lambda f: bpy.ops.wm.ply_import(filepath=f)}
srgb = lambda c: np.where(c <= .0031308, c * 12.92, 1.055 * np.maximum(c, 1e-9) ** (1 / 2.4) - .055)


def paint_of(material):
    """Colour, texture, roughness, metalness and glow of a material, as far as this game can show them."""
    out = {"colour": np.array([.62, .63, .64]), "image": None, "rough": .6, "metal": .2, "glow": 0.0}
    if material is None: return out
    out["colour"] = srgb(np.array(material.diffuse_color[:3]))
    tree = material.node_tree
    shader = next((n for n in tree.nodes if n.type == "BSDF_PRINCIPLED"), None) if tree else None
    if shader is None: return out
    base, todo, seen = shader.inputs["Base Color"], [], set()
    out["colour"] = srgb(np.array(base.default_value[:3]))
    todo = [k.from_node for k in base.links]
    while todo:  # the first picture on the way to the colour
        n = todo.pop(0)
        if n in seen: continue
        seen.add(n)
        if n.type == "TEX_IMAGE" and n.image: out["image"] = n.image; out["colour"] = np.ones(3); break
        todo += [k.from_node for i in n.inputs for k in i.links]
    if not shader.inputs["Roughness"].links: out["rough"] = shader.inputs["Roughness"].default_value
    if not shader.inputs["Metallic"].links: out["metal"] = shader.inputs["Metallic"].default_value
    light = shader.inputs["Emission Color"]
    power = shader.inputs["Emission Strength"].default_value * (1 if light.links else max(light.default_value[:3]))
    if power > .05 and not light.links:  # a picture of lights would make the whole surface glow
        out["glow"] = min(1.0, power)
        out["colour"], out["image"] = srgb(np.clip(np.array(light.default_value[:3]), 0, 1)), None
    return out


pictures = {}
def look_up(image, uv):
    if image.name not in pictures:
        w, h = image.size
        if w * h == 0: pictures[image.name] = None
        else:
            q = np.empty(w * h * image.channels, np.float32); image.pixels.foreach_get(q)
            q = q.reshape(h, w, image.channels)
            pictures[image.name] = q[:, :, :3] if image.channels >= 3 else np.repeat(q[:, :, :1], 3, 2)
    q = pictures[image.name]
    if q is None: return np.full((len(uv), 3), .6)
    h, w = q.shape[:2]
    return q[np.floor((uv[:, 1] % 1) * h).astype(int) % h, np.floor((uv[:, 0] % 1) * w).astype(int) % w]


def triangles():
    """Every triangle of the scene: corners (n, 3, 3), normals, texture places, vertex colours, and its paint."""
    all_, paints = [], []
    graph = bpy.context.evaluated_depsgraph_get()
    for i in graph.object_instances:
        o = i.object
        if o.type != "MESH": continue
        m = o.to_mesh()
        m.calc_loop_triangles()
        k = len(m.loop_triangles)
        if k == 0: o.to_mesh_clear(); continue
        get = lambda seq, key, w, kind=np.float32: (lambda a: (seq.foreach_get(key, a), a.reshape(-1, w) if w > 1 else a)[1])(np.empty(len(seq) * w, kind))
        at, corner, slot = get(m.vertices, "co", 3), get(m.loop_triangles, "loops", 3, np.int32), get(m.loop_triangles, "material_index", 1, np.int32)
        vert = get(m.loops, "vertex_index", 1, np.int32)
        normal = get(m.corner_normals, "vector", 3)
        uv = get(m.uv_layers.active.data, "uv", 2) if m.uv_layers.active else np.zeros((len(m.loops), 2), np.float32)
        own = m.color_attributes.active_color
        tint = np.ones((len(m.loops), 3))
        if own:
            c = get(own.data, "color_srgb", 4)[:, :3]
            tint = c if own.domain == "CORNER" else c[vert]
        M = np.array(i.matrix_world)
        place = at @ M[:3, :3].T + M[:3, 3]
        turn = np.linalg.pinv(M[:3, :3])  # of normals: the inverse, turned over
        normal = normal @ turn
        normal /= np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-9)
        first = len(paints)
        paints += [paint_of(s.material) for s in o.material_slots] or [paint_of(None)]
        tri = corner[:, ::-1] if np.linalg.det(M[:3, :3]) < 0 else corner
        all_.append((place[vert[tri]], normal[tri], uv[tri], tint[tri], first + np.minimum(slot, len(paints) - first - 1)))
        o.to_mesh_clear()
    if not all_: raise SystemExit("There is no mesh in this file.")
    return [np.concatenate([a[i] for a in all_]) for i in range(5)] + [paints]


def finer(q, n, uv, tint, paint, paints, long):
    """Cuts large textured triangles in four until the texture has enough corners to be stored in."""
    textured = np.array([p["image"] is not None for p in paints])
    for goal in long / np.array([40, 80, 160, 320]):
        big = textured[paint] & (np.linalg.norm(q - np.roll(q, 1, 1), axis=2).max(1) > goal)
        while big.any() and len(q) + big.sum() * 3 < MOST:
            def four(a):
                b = a[big]; m = (b + np.roll(b, -1, 1)) / 2
                return np.concatenate([a[~big]] + [np.stack(s, 1) for s in ((b[:, 0], m[:, 0], m[:, 2]), (m[:, 0], b[:, 1], m[:, 1]), (m[:, 2], m[:, 1], b[:, 2]), (m[:, 0], m[:, 1], m[:, 2]))])
            q, n, uv, tint = (four(a) for a in (q, n, uv, tint))
            paint = np.concatenate([paint[~big]] + [paint[big]] * 4)
            big = textured[paint] & (np.linalg.norm(q - np.roll(q, 1, 1), axis=2).max(1) > goal)
    return q, n / np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9), uv, tint, paint


def zones(points, size):
    """Blocks along the ship: a middle one and one on each side, wherever there is something."""
    long, half = size[2], size[0] / 2
    n = int(np.clip(round(long / size[0] * 2.2), 3, 6))
    names = {3: ["nose", "mid", "tail"], 4: ["nose", "fore", "aft", "tail"], 5: ["nose", "fore", "mid", "aft", "tail"], 6: ["nose", "fore", "mid_fore", "mid_aft", "aft", "tail"]}[n]
    edges, out, thin = np.linspace(long / 2, -long / 2, n + 1), [], long * .004
    pair = lambda a, b: [round(float(a), 2), round(float(max(b, a + thin)), 2)]
    for name, f1, f0 in zip(names, edges, edges[1:]):
        here = points[(points[:, 2] <= f1) & (points[:, 2] >= f0)]
        if not len(here): continue
        x, reach = np.abs(here[:, 0]), np.abs(here[:, 0]).max()
        inner = half * .34 if reach > half * .5 else reach
        for part, some, a, b in (("core", here[x <= inner], -inner, inner), ("side", here[x > inner], inner, reach)):
            if len(some) < 20: continue
            z = {"id": f"{name}_{part}", "right_m": pair(a, b), "up_m": pair(some[:, 1].min(), some[:, 1].max()), "fwd_m": pair(f0, f1)}
            if part == "side": z["mirror"] = ["right"]
            out.append(z)
    return out


def numbers(ship, name, size, boxes, mass_kg):
    """Zones and flying values like those of the ships of about this size that are already in the game."""
    long = size[2]
    u = float(np.clip(np.log(long / 8) / np.log(1600 / 8), 0, 1))
    nice = lambda v: float(f"{v:.2g}")
    mix = lambda small, large: nice(small * (large / small) ** u)
    layout = {"id": ship, "name": name, "dimensions": {"length_m": round(long, 2), "width_m": round(size[0], 2), "height_m": round(size[1], 2)},
              "hull_structure": mix(140, 550000), "armour_mm": mix(3, 500), "shield": {"facings": 2 if long < 150 else 6, "strength": mix(80, 300000), "recharge_per_s": mix(4, 2000), "delay_s": 3 if long < 150 else 0},
              "parts": {"engine_hp": mix(30, 20000), "gun_hp": mix(15, 1500)}, "zones": boxes}
    whole = np.array([np.prod([z[k][1] - z[k][0] for k in ("right_m", "up_m", "fwd_m")]) * (2 if "mirror" in z else 1) for z in boxes])
    middle = [float(whole @ np.array([np.mean(z[k]) for z in boxes]) / whole.sum()) for k in ("up_m", "fwd_m")]
    at = lambda x, f: {"right_m": round(x, 2), "up_m": round(middle[0], 2), "fwd_m": round(f, 2)}
    ahead = mix(70, 8)
    reach = min(long / 2 + middle[1], long / 2 - middle[1]) * .8
    data = {"format_version": 1, "id": ship, "name": name, "layout": "layout.json", "provenance": [{"paths": ["**"], "kind": "estimate", "note": "worked out from the size by tools/add_ship.ps1"}],
            "mass": {"total_kg": nice(mass_kg), "inertia": "from_zones"},
            "handling": {"speed_limit_mps": mix(420, 120), "pitch_dps": mix(110, 1.5), "yaw_dps": mix(80, 2.4), "roll_dps": mix(180, 2), "time_to_turn_s": mix(.3, 12), "spool_s": mix(.08, 3), "velocity_gain": mix(4, .2),
                         "accel_mps2": {"fwd": ahead, "rev": mix(35, 2), "side": mix(35, 2), "up": mix(60, 2), "down": mix(35, 2)}, "bank": "aircraft" if long < 100 else "flat", "bank_strength": .6 if long < 100 else 0,
                         "turn_build_s": mix(.7, 10), "thruster_turn_share": mix(.45, .1)},
            "torquers": {"share_frac": mix(.25, .1)},
            "templates": {"main": {"class": "main_engine", "max_thrust_kn": nice(mass_kg * ahead / 2000 * 1.02), "reverse_frac": .5 if long < 100 else .25, "gimbal_deg": mix(15, 3), "gimbal_dps": mix(120, 3), "nozzle_radius_m": nice(size[0] * .035)},
                          "jet": {"class": "thruster", "max_thrust_kn": "auto", "nozzles": ["up", "down", "right", "left"]}},
            "engines": [{"id": "main", "use": "main", "at": at(size[0] * .1, -long * .49), "mirror": ["right"]}],
            "thrusters": [{"id": f"jet_{n}", "use": "jet", "at": at(size[0] * .1, middle[1] + reach * s), "mirror": ["right"]} for n, s in (("front", 1), ("rear", -1))]}
    if long < 60: data["guns"] = [{"id": "laser", "weapon": "fighter_laser", "at": at(size[0] * .2, long * .3), "mirror": ["right"]}]
    return layout, data


def build(ship):
    folder = os.path.join(SHIPS, ship)
    file = next(f for f in sorted(glob.glob(os.path.join(folder, "source.*"))) if os.path.splitext(f)[1].lower() in LOAD)
    with open(os.path.join(folder, "import.json"), encoding="utf-8") as f: how = json.load(f)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    LOAD[os.path.splitext(file)[1].lower()](file)
    q, n, uv, tint, paint, paints = triangles()
    print(f"  {len(q):,} triangles, {len(paints)} materials in {os.path.basename(file)}")
    # Blender has x sideways and z up, with the nose towards -y. Ours: right, up, forward.
    ours = lambda a: np.stack([-a[..., 0], a[..., 2], -a[..., 1]], -1)
    q, n = ours(q), ours(n)
    low, high = q.reshape(-1, 3).min(0), q.reshape(-1, 3).max(0)
    turn = how.get("turn_deg")
    if turn is None: turn = 90 if high[0] - low[0] > (high[2] - low[2]) * 1.3 else 0       # most ships are longer than wide
    c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
    spin = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])                                       # clockwise seen from above
    q, n = q @ spin.T, n @ spin.T
    low, high = q.reshape(-1, 3).min(0), q.reshape(-1, 3).max(0)
    scale = how["length_m"] / (high[2] - low[2])
    q = (q - (low + high) / 2) * scale
    size = (high - low) * scale
    q, n, uv, tint, paint = finer(q, n, uv, tint, paint, paints, size[2])
    q = q[:, ::-1]; n = n[:, ::-1]; uv = uv[:, ::-1]; tint = tint[:, ::-1]                    # the change of axes turned them inside out
    # Turn round normals that disagree with their triangle.
    face = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0])
    keep = np.linalg.norm(face, axis=1) > 1e-12 * size[2] ** 2
    q, n, uv, tint, paint, face = (a[keep] for a in (q, n, uv, tint, paint, face))
    n = np.where(np.sum(n * face[:, None], 2, keepdims=True) < 0, -n, n)
    colour, m = np.empty((len(q), 3, 3)), np.empty((len(q), 3, 3))
    for i, p in enumerate(paints):
        mine = paint == i
        if not mine.any(): continue
        colour[mine] = p["colour"]
        if p["image"] is not None: colour[mine] = look_up(p["image"], uv[mine].reshape(-1, 2)).reshape(-1, 3, 3)
        m[mine] = [p["rough"], p["metal"], p["glow"]]
    colour = np.clip(colour * tint, 0, 1)
    rows = np.hstack([np.round(q.reshape(-1, 3), 5), np.round(n.reshape(-1, 3), 2), np.round(colour.reshape(-1, 3), 3), np.round(m.reshape(-1, 3), 2)])
    _, first, index = np.unique(np.ascontiguousarray(rows).view(np.dtype((np.void, rows.dtype.itemsize * rows.shape[1]))).ravel(), return_index=True, return_inverse=True)
    v = rows[first]
    ship_part = Part()
    ship_part.add(v[:, :3], v[:, 3:6], index.reshape(-1, 3), v[:, 6:9], 1.0, rough=v[:, 9], metal=v[:, 10], glow=v[:, 11], fine=0.0)
    r = np.random.default_rng(1)
    pick = r.choice(len(q), 200000, p=np.linalg.norm(face, axis=1) / np.linalg.norm(face, axis=1).sum())
    w = r.dirichlet([1, 1, 1], len(pick))
    points = np.concatenate([np.einsum("ij,ijk->ik", w, q[pick]), v[:, :3]])
    skin = solid.automatic(v[:, :3], index.reshape(-1, 3), None)
    layout, data = numbers(ship, how["name"], size, zones(points, size), 400 * sum(solid.volume(b) for b, _ in skin.bodies))
    for name, what in (("layout.json", layout), ("ship.json", data)):
        path = os.path.join(folder, name)
        if os.path.exists(path): print(f"  kept {name}"); continue
        with open(path, "w", encoding="utf-8", newline="\n") as f: json.dump(what, f, indent=2); f.write("\n")
        print(f"  wrote {name}")
    finish(ship, {"hull": ship_part}, skin, made_by=f"data/ships/{ship}/{os.path.basename(file)}")
