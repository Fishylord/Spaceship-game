---
title: Materials
area: 01-engine/rendering
milestones: [M2, M4, M5, M10]
depends_on: [01-engine/rendering/renderer-architecture.md, 05-content/asset-pipeline/textures.md]
status: draft
---

## Summary

One metallic-roughness GGX material model, built for hulls that are far too large for unique textures. Surfaces combine tiling materials, trim sheets, a low-resolution mask per section, projected decals and a damage mask that exists only where something has been hit.

## Design

### What is built now

Everything a hull is made of is worked out per pixel in `shaders/ship.slang`, from the colour, roughness and metalness in the model and one texture.

| Part | How |
| --- | --- |
| Metal | One texture of 1,024 x 1,024 with all smaller sizes, made from noise at the start (`engine/surfaces.cpp`): how the surface leans, scratches and chips, grime. Laid on from three sides in three sizes, so nothing repeats to the eye |
| Plates | Rows of uneven plates in four sizes. Each has its own tone and polish and leans up to about 1 degree, so light runs over them unevenly. Edges are bevelled. A few are replaced or bare |
| Wear | Paint goes first along plate edges, where chips and scratches meet. Under it is bright, smoother metal |
| Paint | At least 55% metal on plated hulls, and white paint is light grey: only the sun makes it white |
| Highlights | GGX. Where the surface bends within a pixel it is treated as rougher, so far hulls do not sparkle |

![Star Destroyer deck](../../images/materials/2026-12-23%20star%20destroyer%20deck.png)

*2026-12-23: plates, bevels, stains and chips on a Star Destroyer.*

![X-wing](../../images/materials/2026-12-23%20x-wing%20up%20close.png)

*2026-12-23: the closest view behind an X-wing.*

The rest of this chapter is the plan for later.

### Why layers

A 1,600 m warship has about 2.0 million m² of surface. At 1 cm per texel that is 2.0e10 texels, about 20 GB for a single BC7 channel set. So unique texels are spent only on what tiling cannot express.

| Layer | Resolution | Carries |
| --- | --- | --- |
| Base tiling material | 2 to 4 mm texels over a 4 to 8 m tile | Paint, metal, micro roughness |
| Trim sheet | Strips mapped by UV | Panel edges, vents, rails, piping |
| Detail normal | 0.5 m tile, fades with distance | Close-up grain for low flight and landing |
| Section mask | 0.25 m texels | Panel tint variation, grime, faction paint, cavity |
| Decals | Own textures | Insignia, numbers, stencils, streaks |
| Damage mask | 0.25 m texels, on demand | Scorch and melt |

Tiling repetition is broken by per-panel colour and roughness offsets from a hash of the panel id baked into vertex data. Greeble without good UVs uses triplanar mapping.

### Material evaluation

The resolve pass groups pixels into screen tiles by material shader and runs one compute dispatch per shader. Texture gradients are computed from the triangle analytically. Mip bias with upscaling follows NVIDIA's guidance:

```text
mip_bias = log2(render_width / output_width) - 1.0      // -1.58 at DLSS Quality
```

Specular anti-aliasing widens roughness by the variance of the normal (in the normal mips and across the pixel footprint). Without it, sunlit edges on a distant hull sparkle.

### Decals

Decals are boxes in section space, listed per section, applied during resolve with at most 8 per pixel. They modify albedo, normal and roughness. Weapon impacts write the damage mask instead, so ten thousand hits cost the same as one.

### Battle damage

The simulation reports hits (`weapon.hit` with local position, energy, weapon type, angle). The renderer stamps them into the section's damage mask, allocated on first hit. Channels:

- **Scorch:** darkens and roughens.
- **Melt depth:** bends the normal into a crater, shows bare metal, and above a threshold marks a molten rim.
- **Hit time and peak temperature** (stored at quarter resolution) drive glow.

Real holes and torn edges are geometry swaps controlled by [hull break-up](../../02-simulation/defence-damage/hull-breakup.md) and [armour and penetration](../../02-simulation/defence-damage/armour-and-penetration.md). The mask never claims penetration the simulation did not report.

The mask is a visual record, but replays and rewind must rebuild it. The renderer keeps a per-section hit list and re-stamps after a rewind.

### Heat glow and molten edges

Emissive colour comes from a blackbody lookup of temperature. For a simulated `HeatNode` (radiators, engine bells) the temperature comes from the snapshot. For impacts it cools visually:

```text
T(t) = T_ambient + (T_peak - T_ambient) * exp(-t / cool_s)
```

Molten rims add flowing noise while above 1,200 K. Visible glow starts near 800 K. Large glowing areas are registered as area lights for [many lights](lighting/many-lights.md).

### Windows

Window quads use interior mapping: the view ray is intersected with a virtual room box and samples a small atlas of room faces, giving depth without geometry. Each window has a hash for room choice and light state; power loss switches a section dark. When a window is under about 2 pixels it becomes a flat emissive, then averaged into the section mask, so city-like hull lights do not shimmer. Windows are private visual detail only; interiors are out of scope (see [vision](../../00-foundation/vision.md)).

### Atmosphere effects

Wetness, frost and dust are global modifiers on roughness and albedo, driven by [clouds and weather](../../03-world/planets/clouds-and-weather.md). Re-entry glow is in [engines and shields](effects/engines-and-shields.md).

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `mask_texel_m` | 0.25 | 0.1 to 1 | estimate |
| `damage_pool_mb` | 128 | 64 to 512 | estimate |
| `cool_s` | 20 | 2 to 120 | tuned |
| `max_decals_per_pixel` | 8 | 4 to 16 | estimate |
| `window_flat_px` | 2 | 1 to 4 | tuned |

## Data

```json
{ "id": "imperial_hull", "model": "layered_pbr",
  "base": "tex/hull_paint_a", "trim": "tex/trim_capital",
  "detail": "tex/detail_metal", "detail_tile_m": 0.5,
  "windows": { "atlas": "tex/rooms_a", "lit_frac": 0.6, "colour_k": 4500 },
  "damage_response": { "melt_temp_k": 1800, "bare_metal": [0.55, 0.53, 0.5] } }
```

```cpp
struct HitStamp { float3 local_m; float radius_m; float energy_j; uint32_t tick; uint16_t type, section; };
```

Textures are BC7 (colour, masks), BC5 (normals) and BC6H (sky), generated from text recipes in [textures](../../05-content/asset-pipeline/textures.md).

## Commands

None. Material files reload through the asset domain.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/materials/{id}` | Resolved layers, textures, memory |
| `/render/damage/{ship}` | Sections with masks, stamp counts, pool use |
| `weapon.hit` (consumed) | Position, energy, type, normal, tick |

## Performance

Material resolve with decals: 0.8 ms goal in R4. Worst damage case: one 300 × 300 two-channel mask is 180 kB, so 400 damaged sections use 72 MB. When the pool is full the oldest distant mask drops to half resolution. Textures: 3.5 GB pool with mip streaming.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Reference spheres | 5 roughness × 2 metalness under one sun | Within 2 / 255 of a reference path render |
| Hit placement | Fire at a known point | Mask centre within 0.25 m of the sim hit |
| Cooling | One hit, sample after 0, 20, 60 s | Temperature matches the formula within 5% |
| Rewind | Rewind past 50 hits and replay | Image matches the first run |
| Shimmer | Slow 2 km pull-back on a lit hull | Frame-to-frame luminance variance under a recorded limit |

## Build steps

1. [x] M2: Grey material with roughness and specular anti-aliasing.
2. [~] M4: Tiling, trim and section masks; decals. Built: the tiling metal, plates and wear.
3. M4: Damage masks, scorch, melt, cooling glow.
4. M5: Windows with interior mapping; material tile dispatch.
5. M10: Texture streaming, detail layers, weathering.

## Sources

- [DLSS programming guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS_Programming_Guide_Release.pdf) (mip bias)
- Interior mapping and specular anti-aliasing: from memory.
