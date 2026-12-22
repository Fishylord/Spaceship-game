---
title: Planet terrain
area: 03-world/planets
milestones: [M8]
depends_on: [03-world/space/scale-and-frames.md, 01-engine/core/determinism-and-replay.md, 01-engine/rendering/renderer-architecture.md]
status: draft
---

## Summary

Planets are full size (6,371 km for an Earth-like one), split into a cube-sphere quadtree down to 0.6 m spacing. Height is one integer function, compiled both as C++ and as HLSL from the same source, so the ground drawn by the GPU and the ground hit by ships are the same numbers. Drawing tiles follow the camera; collision patches follow ships.

## Design

### Cube-sphere and tiles

Six cube faces, each a quadtree. Face coordinates `u, v` are 32-bit fixed point, so one step is 2.3 mm. A tangent warp `u' = tan(u * pi/4)` evens out cell sizes before projecting onto the sphere. Every tile has 65 × 65 vertices (64 quads).

| Level | Tile edge | Vertex spacing | Used for |
| --- | --- | --- | --- |
| 0 | 10,008 km | 156 km | Whole face from deep space |
| 8 | 39 km | 611 m | High flight |
| 14 | 611 m | 9.5 m | Collision for ships of 500 m and more |
| 16 | 153 m | 2.4 m | Collision for corvettes |
| 17 | 76 m | 1.2 m | Collision for fighters and debris |
| 18 | 38 m | 0.60 m | Drawing only, near the camera |

A tile splits when the camera is closer than twice its edge. Neighbours differ by at most one level; edges are stitched and hung with short skirts.

### The height function

```text
height_mm(face, u, v) =
    base_sample            baked continent map, bicubic, integer weights
  + region_sample          baked eroded maps for battle areas, where present
  + noise octaves          3D value noise on the cube surface, wavelength halving to 2.4 m
  + stamps                 craters, flattened pads, roads
```

Everything is 32/64-bit integer arithmetic. Output is millimetres. Noise is sampled on the cube surface in 3D, so it is continuous across face edges. A lattice hash gives the value; a fixed-point smooth curve blends it.

**The GPU and CPU mismatch.** GPU floating point is not guaranteed to match the CPU, so float noise on the GPU would give physics a different ground from the picture. Integer arithmetic is exact on both. The function lives in one file in `base/` that C++ and HLSL both include. A test evaluates a million points on each and requires equality. The GPU draws; the CPU does physics; neither reads the other's results back.

The finest octave is 2.4 m, sampled exactly by level 17. Level 18 only interpolates it and adds normal-map detail, so nothing drawn stands more than a few centimetres off what is collided. Materials, rocks smaller than 0.5 m and grass never affect physics.

### Erosion

Hydraulic erosion needs neighbours and many iterations, so it cannot run per point. It is baked offline by a tool from the planet recipe:

| Map | Resolution | Size |
| --- | --- | --- |
| Continent map, 6 faces × 4096² | 2.4 km per texel | 201 MB |
| Battle region, 200 × 200 km | 25 m per texel | 128 MB each |

Outside regions, noise octaves are damped where the slope is already steep, which gives ridges and smooth valleys without iteration. The bake is a built file; its recipe is text (D-015). The bake must be run once and its hash stored, so every run reads identical data.

### Drawing

A compute shader generates height, normal and material id for tiles the renderer asks for. It keeps up to 4,000 tiles (about 200 MB). At 400 m/s near the ground about 170 new tiles a second are needed, 3 per frame at 60 fps. The limit is 32 per frame, coarse first. In an orbital descent the needed level falls with altitude (tile edge about half the altitude), so even 7.7 km/s at 100 km asks for few tiles. After a camera jump to a far ship, coarse tiles appear at once and detail fills within 0.5 s. Triangles (about 1,500 tiles × 8,192) go through GPU culling.

Far ships can make ground appear to float, because drawing may be coarser than collision there. The renderer refines tiles under any ship larger than a pixel. This changes drawing only.

### Collision

A collision patch is 17 × 17 vertices (19 m at level 17), built into a static Jolt `MeshShape` in the surface [region](../space/scale-and-frames.md#physics-regions). Vertices are exactly the tile vertices. Patches are requested by each ship and debris piece along its path for the next 0.5 s, only when it is within `50 m + speed * 1 s` of the terrain. They are built before the step, in id order, and kept in an LRU cache. Eviction cannot change results because a rebuild is identical. A fighter at 400 m/s needs about 42 new patches a second.

Point queries (shots, line of sight, altitude) call the height function directly. A max-height pyramid per tile lets rays skip empty air. Shots are swept, so nothing passes through a ridge.

### Biomes, cities and bases

Biome is chosen from latitude, altitude, slope and two noise fields: ocean, ice, desert, grass, forest, rock, city. It sets materials, scatter and dust colour. Physics reads only a surface type (friction, dust, water).

Water is a flat surface at sea level; hitting it follows the crash rules.

Cities and bases are **placed content**: a JSON list of structures (model, latitude, longitude, heading, hit points) plus flatten stamps. Structures are static bodies with component damage like ships. Forests are drawn scatter; trees do not collide, except named large ones.

### Craters and stamps

Real deformation, not only decals. A crater is a stamp `(centre, radius, depth)` added to the height function: a bowl with a raised rim. It changes drawing and physics together and lives in the state hash. Impacts that would make a radius under 2 m leave a decal. Radius `r = 2 m * (damage / 150)^0.7`, tuned: a light turbolaser (150) leaves 2 m, a heavy one (1,500) 10 m, a capital torpedo (40,000) 100 m. At most 4,096 stamps per planet; after that new small craters become decals. Affected tiles and patches are rebuilt next tick.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `tile_vertices` | 65 | 33 to 129 | estimate |
| `split_factor` | 2.0 | 1.5 to 3 | estimate |
| `max_level_draw` | 18 | 17 to 19 | estimate |
| `patch_lookahead_s` | 0.5 | 0.25 to 1 | estimate |
| `max_stamps` | 4,096 | 1,000 to 16,000 | estimate |
| `tiles_per_frame` | 32 | 8 to 64 | estimate |

## Data

```cpp
struct PlanetTerrain { uint64_t seed; int32_t sea_mm; BakedMap base; vector<Region> regions; };
struct Stamp { uint8_t face, kind; uint32_t u, v; int32_t radius_mm, depth_mm; };
```

```json
{ "radius_m": 6371000, "seed": 991, "base": "tessen_base.bin",
  "bases": [ { "id": "echo", "lat_deg": 12.5, "lon_deg": 40.1, "flatten_radius_m": 800 } ] }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `world.add_crater` | `planet`, `lat_deg`, `lon_deg`, `radius_m` | Adds a crater stamp |
| `world.place_structure` | `planet`, `model`, `lat_deg`, `lon_deg`, `heading_deg` | Places a structure with its flatten stamp |
| `world.remove_structure` | `structure` | Removes it |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/world/terrain/height` | Height, normal, surface type at points |
| `/world/terrain/raycast` | First ground hit of a segment |
| `world.crater_added` | Planet, centre, radius, cause |
| `world.structure_destroyed` | Structure id, cause |

## Performance

Scene R6: tile generation under 0.5 ms and terrain drawing under 2 ms GPU. Collision patches under 0.5 core-ms per tick (estimate, assuming 1 µs per height sample; measure first). Memory: baked maps 0.5 GB, tiles 200 MB graphics, patches under 200 MB.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| CPU equals GPU | 1,000,000 random points | All heights identical |
| Face seams | Sample across all 12 edges | Step across the edge < 1 cm beyond slope |
| Level match | Shared vertices at levels 14 to 18 | Identical |
| Touchdown | Ship lands at 100 sites | Gap to drawn ground < 5 cm (image and query) |
| Stream | Camera at 400 m/s, 60 m up, 2 minutes | No tile more than one level late; 60 fps |
| Crater | Add crater, replay | Same hash; height at centre lower by the depth |

## Build steps

1. M8: integer height function and the CPU/GPU equality test.
2. M8: quadtree drawing with GPU generation.
3. M8: collision patches and point queries.
4. M8: baked continent and region erosion.
5. M8: stamps, structures, biomes.

## Open questions

- Is the integer noise fast enough on both sides? Measure at the start of M8; the fallback is CPU-generated tiles uploaded to the GPU.

## Sources

- [Jolt architecture: HeightFieldShape, MeshShape](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md)
- Quadtree cube-sphere and slope-damped noise techniques: from memory.
