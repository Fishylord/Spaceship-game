---
title: Many lights
area: 01-engine/rendering/lighting
milestones: [M3, M5, M9]
depends_on: [01-engine/rendering/renderer-architecture.md, 01-engine/rendering/effects/weapon-fire.md]
status: draft
---

## Summary

Bolts, beams, explosions, plumes and glowing damage are all real light sources. Opaque surfaces sample them with RTXDI's ReSTIR DI and are cleaned up by DLSS Ray Reconstruction, so cost stays roughly flat as lights multiply. A clustered light grid serves particles, transparents and low settings.

## Design

### What is built now

Whatever glows is also a light: round glows, fire and bolts, straight from the list that draws them. The renderer keeps the 48 that matter most from the camera and every hull pixel adds them all, matt and mirrored, without shadows.

![fire and bolts light a deck](../../../images/many-lights/2026-12-23%20fire%20and%20bolts%20light%20a%20deck.png)

*2026-12-23: a burning Star Destroyer, and turbolaser bolts that colour its deck.*

### Lamps on ships

A ship can carry its own lights in `lamps` of its `ship.json`. They join the same list of 48.

- A lamp with a `hangar` shines as strongly as its doors are open, and each hull pixel it reaches sends one ray to it, so its light stays behind walls and falls out through the opening.
- A lamp with a `zone` goes out when that part is lost, and all go out with the ship.

![flight deck](../../../images/venator/2026-12-23%20flight%20deck%20open.png)

*2026-12-23: the flight deck of a Venator lights its own walls.*

### Choice

| Option | Cost as lights grow | Shadows | Verdict |
| --- | --- | --- | --- |
| Clustered shading | Rises with lights overlapping a pixel | Only a few can afford them | Used for transparents and fallback |
| ReSTIR DI (RTXDI) with Ray Reconstruction | Near constant | Every light, by ray | **Chosen for opaque surfaces** |

A volley along a hull shadowed by its own trenches and turrets is the look this game needs. ReSTIR's weaknesses are lag and noise when lights move fast and live briefly, which is exactly a bolt. Hence a gate at M5 (see Tests): if it fails, clustered shading with a few traced shadows becomes the default.

M3 and M4 ship with the clustered grid only.

### Light list

Built each frame from the snapshot and events, at most `max_lights`:

| Source | Shape | Lifetime |
| --- | --- | --- |
| Bolt | Capsule along velocity | With the projectile |
| Beam | Long capsule, split into 50 m pieces | While firing |
| Muzzle flash, impact | Sphere | 0.05 to 0.3 s |
| Explosion | Sphere, radius and colour follow a curve | 0.5 to 8 s |
| Engine nozzle | Disc | While thrust > 0 |
| Molten or glowing patch | Rectangle | While above 800 K |

Each light has a **stable id** (projectile id or effect id) so RTXDI can match it between frames; unstable indices break reuse. Lights store power, colour, size and a culling radius where irradiance falls below a threshold.

### Sampling steps (RTXDI)

1. Presample lights in proportion to power, mixed with a camera-relative grid so near lights are found.
2. Each pixel takes a few candidates and keeps one (reservoir).
3. Temporal reuse with the previous frame's reservoir, using motion vectors, with a short history cap.
4. Spatial reuse with a few neighbours of similar normal and depth.
5. One visibility ray to the chosen light; shade; write to the noisy buffer.

A new explosion must light the hull in its first frame, so new lights are boosted in presampling for two frames.

### Grid

A 3D grid of 32 × 18 × 48 cells in view space (depth slices logarithmic from 0.1 m to 50 km) lists up to 64 lights per cell, ranked by contribution. Particles and shields read it unshadowed.

### Very far lights

Beyond the grid, a light covers under a pixel. It contributes only its own emissive sprite, not illumination, unless it is large (a warship exploding), in which case it joins the list.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `max_lights` | 16,384 | 4k to 65k | estimate (R4 has about 5,000 live shots) |
| `initial_candidates` | 8 | 4 to 32 | estimate |
| `history_cap_frames` | 8 | 2 to 20 | estimate |
| `spatial_samples` | 1 | 0 to 5 | estimate |
| `bolt_light_radius_m` | 40 | 5 to 200 | tuned |
| `grid_lights_per_cell` | 64 | 32 to 256 | estimate |

## Data

```cpp
struct GpuLight { float3 pos_m; float radius_m; float3 axis_m; float cull_m;
                  float3 power_w; uint32_t type_and_flags; uint32_t stable_id; uint32_t pad[3]; }; // 64 B
```

16,384 lights × 64 B = 1 MB per frame.

## Commands

None.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/stats/lights` | Count by source, dropped lights, fullest cell |
| `render.light_budget_exceeded` | Count wanted and allowed, tick |

## Performance

R4 goal: 1.2 ms for sampling at 1707 × 960, plus light upload inside the scene update line. R6 goal: 0.6 ms. Reservoirs at 32 B × 2 per pixel (estimate) are 105 MB at 1707 × 960 and 236 MB at DLAA. When over `max_lights`, drop the smallest screen contribution first and report it.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Reference match | 500 static lights over a hull | 256-frame average within 3% of brute force |
| Response | One light switched on | 90% of final brightness within 3 frames |
| Moving light | Bolt at 2,500 m/s along a hull | Lit patch centre within 10 m of the bolt; no trail after 4 frames |
| M5 gate | R4 fixed camera path | Sampling under 2.2 ms and both tests above pass |
| Determinism | Same replay rendered twice | Light list identical (image noise may differ unless seeds are fixed) |

## Build steps

1. [~] M3: Light list with stable ids; clustered grid shading. Built: a list of 48 without ids or grid.
2. M5: RTXDI integration, DI only, guides into Ray Reconstruction.
3. M5: Run the gate test and record the decision.
4. M9: Beam and salvo lights for the second setting; retune.

## Open questions

- How Ray Reconstruction behaves with hundreds of small fast lights is unmeasured. No public figure was found.

## Sources

- [RTXDI README](https://github.com/NVIDIA-RTX/RTXDI)
- [NRD README](https://github.com/NVIDIA-RTX/NRD) (notes on denoising ReSTIR output)
- ReSTIR algorithm steps: from memory of Bitterli et al. 2020.
