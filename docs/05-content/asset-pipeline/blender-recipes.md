---
title: Blender recipes
area: 05-content/asset-pipeline
milestones: [M2, M4, M5, M9]
depends_on: [05-content/ship-file-format.md, 00-foundation/conventions.md]
status: draft
---

## Summary

Every ship model is built by a Python recipe run in Blender 5.2 LTS from the command line, and written to our own small mesh file. Claude edits the recipe, builds, looks at rendered previews and repeats. Scripts handle hard-surface hulls well; ornament and complex curves fall back to hand-made kit pieces.

## Design

### Version

Pin **Blender 5.2 LTS** (released 14 July 2026, supported to July 2028), with its bundled Python 3.13. 5.3 (November 2026) is newer but short-lived. The exact patch version is recorded in `tools/blender/version.txt`; a different one fails the build.

### Running

```text
blender --background --factory-startup --python-exit-code 1 ^
        --python tools/blender/build.py -- x_wing_t65b
```

`--background` runs without a window, `--factory-startup` ignores user settings, `--python-exit-code` makes script errors fail the build, and everything after `--` belongs to the script. The recipe uses `bpy.data` and `bmesh`; `bpy.ops` only where nothing else exists (export, render), because operators depend on editor context.

### As built in M2

`tools\models.ps1 [ship ...]` runs the portable Blender 5.2.6 in `C:\b\ssg\tools\blender`, all ships at the same time. The Star Destroyer takes longest, about three minutes: 100 zones, 1,716 solid bodies and the arcs of 135 turrets. A running game picks up a new model within a second.

| File | Holds |
| --- | --- |
| `tools/blender/shape.py` | Plates, boxes, rods, wedges, turned shapes, smooth sheets, openness, saving |
| `tools/blender/solid.py` | The solid shape: convex bodies, cut along the zones, and how well they fit |
| `tools/blender/turrets.py` | Turrets: houses, barrels that tilt apart from them, where they pivot and where shots leave |
| `tools/blender/arcs.py` | For each turret and direction: how low it can fire and lower its barrels without touching the ship |
| `tools/blender/foreign.py` | [Models made elsewhere](adding-a-ship.md) |
| `tools/blender/kit.py`, `gothic.py` | Parts shared by many ships: plated faces, windows, nozzles; buttresses, cathedrals, prows, pinnacles |
| `data/ships/<ship>/model.py` | The recipe of a ship |
| `data/ships/<ship>/model.mesh` | The model: hull and kinds of turret, corners, triangles. Not in the repository, since a recipe rebuilds it |
| `data/ships/<ship>/shape.json` | The solid shape by zone, the shapes, places and [free directions](../../02-simulation/weapons/turrets/aiming-and-arcs.md) of the turrets, and the measured fit |

Our own file replaces glTF ([D-027](../../00-foundation/decisions.md)). A corner takes 24 bytes and carries colour, openness, roughness, metal, glow and the size of the fine plate pattern that the shader adds up close.

| Ship | Triangles | Turrets drawn |
| --- | --- | --- |
| Imperial I Star Destroyer | 3,254,000 | 135 |
| Lunar cruiser | 655,000 | 84 |
| T-65B X-wing | 111,000 | — |
| Sword frigate | 306,000 | 54 |
| Millennium Falcon | 131,000 | — |
| CR90 corvette | 155,000 | 6 |
| Fury interceptor | 154,000 | — |
| TIE fighter | 40,000 | — |

![Millennium Falcon](../../images/blender-recipes/2026-12-22%20falcon.png)

*2026-12-22: the Falcon, entirely from its recipe.*

![Lunar cruiser broadside](../../images/blender-recipes/2026-12-22%20lunar%20broadside.png)

*2026-12-22: the broadside of the Lunar cruiser.*

The sections below describe the full plan; sockets, zone cuts and trim sheets are not built yet.

### One solid shape

While a recipe adds visible plates, it also gives its `Skin` the plain body under them. The build cuts these bodies along the borders of the zones, adds bodies for masts, spires and other gear that still sticks out, and then looks at the ship from 4,000 random directions, comparing the visible model with the solid shape both ways. The result is stored in `shape.json`, shown in the [ship viewer](../../04-control/ui/ship-viewer.md), and tested.

| Ship | Bodies | 95% of the model lies within |
| --- | --- | --- |
| X-wing | 174 | 0.09 m |
| TIE fighter | 61 | 0.11 m |
| Millennium Falcon | 696 | 0.15 m |
| Fury interceptor | 488 | 0.24 m |
| CR90 corvette | 200 | 0.46 m |
| Star Destroyer | 1,716 | 3.3 m of 1,600 |
| Sword frigate | 359 | 4.4 m of 1,600 |
| Lunar cruiser | 414 | 15 m of 5,000 |

### Recipe layout

`data/ships/<id>/model.py` calls the shared library in `tools/blender`. It reads dimensions and part positions from `ship.json`, so a mount and its hole never disagree.

Stages, in order:

1. **Silhouette.** Plan, side and cross-section profiles as point lists in metres; loft, revolve or extrude them. A wedge is two profiles; a saucer is a revolve.
2. **Zones.** Cut the hull along the borders of the 3D [zones](../../02-simulation/defence-damage/ship-structure.md) in `layout.json`, on all three axes, with a jagged seeded seam. Each cut face gets an interior cap (decks, frames) shown only after break-up. The `outline` in the same file gives the first plan and side profiles.
3. **Panels.** Seeded subdivision of large faces into plates in three size bands, with 0.1 to 1% relief.
4. **Greebles.** Instances from a part kit (boxes, pipes, vents, domes, ribs, window strips), placed by zone masks with a seed. Same seed, same ship.
5. **Features.** Named one-off builders: bridge tower, cockpit canopy, nozzles, hangar mouths.
6. **Moving parts.** Turret base, yoke, barrels, S-foils, ramps as separate objects with pivots at their joints.
7. **UVs.** Faces are assigned to [trim-sheet](textures.md) strips by script; large plates use world-space tiling materials and need no unwrap.
8. **Collision, occluders, levels of detail, export.**

### Names

| Object | Name | Links to |
| --- | --- | --- |
| Hull piece | `zone_<zone id>` | `zones[].id` |
| Cap | `cap_<zone a>_<zone b>` | joint between two zones |
| Mount socket (empty) | `mnt_<part id>` | turret, gun, launcher |
| Engine socket | `eng_<part id>` | engine, thruster |
| Component proxy | `cmp_<part id>` | component |
| Shared turret model | `mdl_<class>_base`, `_yoke`, `_barrel` | `class` |
| Collision hull | `col_<zone id>_<nn>` | physics |
| Occluder | `occ_<zone id>` | turret masks |
| Material slot | `mat_<slot>` | `visual.materials` |

The build fails if a ship file part has no socket, or a socket has no part.

### Collision and occlusion

Collision is 1 to 4 convex hulls per zone, at most 64 vertices each, built from the silhouette stage (before greebles). The occluder mesh is the silhouette plus features taller than 0.5 m on capital ships. The pipeline exports it with each mount's position, `axis` and arc; the occlusion mask itself is baked as described in [aiming and arcs](../../02-simulation/weapons/turrets/aiming-and-arcs.md).

### Export and axes

Blender ships face +Y with +Z up, so data `(right, up, fwd)` is Blender `(x = right, y = fwd, z = up)`. The glTF exporter's +Y-up option maps Blender `(x, y, z)` to `(x, z, -y)`, giving engine `(right, up, -fwd)` as [conventions](../../00-foundation/conventions.md) requires. No other rotation is applied anywhere. Export settings: `export_format='GLB'`, `export_yup=True`, `export_apply=True`, `export_extras=True` (ids and section data), `export_tangents=True`, `export_gpu_instances=True` so repeated greebles stay instanced. An importer test places a marker at each axis and checks it.

### Previews and proportion check

After each build the script renders orthographic top, side, front and rear views and three perspective views, with a metre grid and labelled sockets, to `build/previews/<id>/`. Claude opens the images. A second pass draws silhouettes and measures them against `reference.json`: a list of ratios such as `bridge_top_above_hull / length`, each with a source and tolerance. Reference pictures viewed for comparison are not stored in the project. The engine's `render.screenshot` is the final judge, since Blender materials are not the game's.

### How good can this get

Honest estimate:

| Shape | Scripted result | Fallback |
| --- | --- | --- |
| Wedges, boxes, cylinders (Star Destroyer, TIE, CR90) | close to film-model reading at game distances | none needed |
| Revolved saucer with trench (Falcon) | good shape; greeble layout looks random up close | hand-placed layout list for hero areas |
| Blended curves (X-wing nose and intakes) | acceptable; creases and fairings need iteration | a hand-modelled .blend part |
| Gothic ornament (eagles, statues, traceried spires) | weak | hand-made or sculpted kit pieces, instanced |

Hand work is justified when a feature is visible at ordinary camera distance and three recipe iterations have not matched it. Per [D-015](../../00-foundation/decisions.md), the .blend is stored beside its recipe, which appends it by object name. No downloaded or extracted models.

## Parameters

Triangle counts are full-detail source geometry; runtime detail is chosen by [cluster levels of detail](../../01-engine/rendering/geometry/cluster-lod.md).

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Fighter (7 to 65 m) | 300,000 triangles | 150,000 to 800,000 | estimate |
| Corvette (35 to 150 m) | 1.5 million | 0.5 to 3 million | estimate |
| Star Destroyer, Sword (1.6 km) | 20 million unique, more instanced | 8 to 40 million | estimate |
| Lunar (5 km) | 40 million unique, more instanced | 20 to 80 million | estimate |
| Turret model | 5,000 (small) to 40,000 (large) | | estimate |
| Smallest greeble | 0.1 m fighter, 1 m capital | | estimate |
| Build time | under 2 min fighter, 20 min capital | | estimate |

## Data

```json
{ "seed": 4711,
  "ratios": [ { "name": "tower_height_over_length", "measure": ["bridge_top_up_m", "length_m"],
                "value": 0.17, "tolerance": 0.02, "source": "estimate" } ] }
```

```python
def build(ctx):
    hull = ctx.loft(profiles.PLAN, profiles.SIDE)
    ctx.panels(hull, bands_m=(0.3, 1.0, 2.5), seed=ctx.seed)
    ctx.greebles(hull, zone="trench", kit="imperial", density_per_m2=0.4)
    ctx.sockets_from_ship_file()
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `asset.build_ship` | `ship_id`, `previews?`, `stage?` | Runs Blender on the recipe and imports the result |
| `asset.preview_ship` | `ship_id`, `views?` | Renders the preview set |
| `asset.check_proportions` | `ship_id` | Returns each ratio with pass or fail |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/assets/ships/<id>/build` | state, log, triangle counts, time |
| `asset.ship_built` | ship id, duration, warnings |
| `asset.build_failed` | ship id, stage, Python error |

## Performance

Builds run outside the game in a separate process. Output for all eight ships stays under 2 GB on disk (estimate). In memory, geometry is streamed by cluster; the Star Destroyer target is under 1.5 GB of graphics memory in R3 (estimate, owned by the renderer budget).

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Deterministic | build twice with one seed | identical vertex and index hashes |
| Axes | marker ship | each marker within 1 mm of its engine position |
| Sockets | every ship | parts and sockets match one to one |
| Dimensions | bounding box | within 2% of ship file |
| Budget | triangle count | inside the range above |
| Previews | reference images | difference below the set threshold |
| Collision | convex hulls | all convex, at most 64 vertices |

## Build steps

1. [~] M2: command-line build, loft, sockets, export, axis test, previews; grey Star Destroyer. All but sockets and previews.
2. M4: panels, kit, trim UVs, zone cuts and collision; CR90.
3. M5: full greeble zones, caps, occluders, proportion checks.
4. [~] M9: Gothic kit with hand-made ornament. A first scripted kit was built in M2.

## Open questions

- Does EEVEE render reliably with `--background` on this PC? If not, previews use Cycles on the graphics card.

## Sources

- [Blender command-line argument source](https://github.com/blender/blender/blob/main/source/creator/creator_args.cc)
- [glTF exporter source](https://github.com/blender/blender/blob/main/scripts/addons_core/io_scene_gltf2/__init__.py)
- Blender 5.x release notes, seen as search excerpts (the developer and manual sites refuse automated reading)
- Axis mapping and EEVEE behaviour: from memory, to be proven by the tests
