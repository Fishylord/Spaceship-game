---
title: Atmosphere rendering
area: 03-world/planets
milestones: [M8, M10]
depends_on: [03-world/planets/terrain.md, 01-engine/rendering/renderer-architecture.md, 01-engine/rendering/lighting/sun-and-shadows.md]
status: draft
---

## Summary

Sky and haze use Hillaire's 2020 method: small tables recomputed every frame, so one code path covers ground, air and orbit and any planet type. Sunlight on every surface is filtered through the same tables. Target cost is under 1 ms.

## Design

### Model

Three constituents, each a density profile over height `h`:

| Constituent | Scattering per m (RGB) | Absorption per m | Profile |
| --- | --- | --- | --- |
| Rayleigh | 5.802, 13.558, 33.1 × 1e-6 | 0 | `exp(-h / 8 km)` |
| Mie | 3.996 × 1e-6 | 4.40 × 1e-6 | `exp(-h / 1.2 km)` |
| Ozone | 0 | 0.650, 1.881, 0.085 × 1e-6 | `max(0, 1 - abs(h - 25 km)/15 km)` |

The atmosphere ends 100 km above the planet radius. Ground albedo is 0.3. Mie uses a forward-peaked phase function with `g` = 0.8.

### Tables

| Table | Size | Steps | Holds |
| --- | --- | --- | --- |
| Transmittance | 256 × 64 | 40 | Light surviving from height and sun angle to space |
| Multiple scattering | 32 × 32 | 20 | Second and higher bounces |
| Sky view | 200 × 100 | 30 | Sky around the camera, denser at the horizon |
| Aerial perspective | 32 × 32 × 32 | 30 | In-scatter and transmittance in the view volume |

On a GTX 1080 at 1280 × 720 the paper measures 0.31 ms in total from the ground. All are rebuilt each frame, so changing weather or sun needs no baking.

### Ground, air, space

- **Below about 30 km:** sky from the sky view table; haze from the aerial perspective volume.
- **Climbing out:** the sky view table wastes its texels on black space, so the renderer switches to a per-pixel ray march of the planet's atmosphere (the paper reports 0.5 ms total from space). Crossfade between 30 and 60 km so there is no visible step.
- **Deep space:** march only pixels whose ray meets the atmosphere sphere, at half resolution with temporal reuse.

### Large ships and long views

Kilometre-long ships are seen at tens to hundreds of kilometres. The aerial perspective volume is 64 × 64 × 64 here, reaching 128 km with slices spaced quadratically. Beyond that, opaque pixels march the ray directly with 16 steps at half resolution. Each pixel looks up its own distance, so the bow and stern of a 1.6 km hull haze differently. Engine glows and bolts use the transmittance of their position so they do not shine undimmed through thick air.

### Sunlight and night

Every lit surface (hull, terrain, rock, cloud) multiplies the sun by `T(h, sun angle)` from the transmittance table, evaluated at its own position. That gives orange light at sunset on a ship's hull and none inside the planet's shadow. The planet's shadow edge is computed analytically, so a fleet in low orbit goes dark ship by ship as it crosses into night. Mountains cast shadows through [sun and shadows](../../01-engine/rendering/lighting/sun-and-shadows.md); in the haze this needs a ray march with those shadow maps, on by default only near the ground.

Night side: stars fade in as sky luminance drops; city lights, moonlight as a second directional light, weapon fire and fires light the scene. Exposure is handled by [post](../../01-engine/rendering/post-and-upscaling.md).

### Other planet types

A planet file gives the coefficients, scale heights, top height, sun colour and ground albedo. Examples: thin red dust (weak Rayleigh, strong tinted Mie, scale height 11 km), dense toxic green, airless moon (atmosphere off: no tables, hard shadows). Physics density is a separate table in [atmospheric flight](atmospheric-flight.md); the planet file holds both so they can be kept consistent.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `top_km` | 100 | 30 to 300 | [Hillaire 2020](https://sebh.github.io/publications/egsr2020.pdf) |
| `rayleigh_h_km` | 8 | 4 to 20 | [Hillaire 2020](https://sebh.github.io/publications/egsr2020.pdf) |
| `mie_h_km` | 1.2 | 0.5 to 15 | [Hillaire 2020](https://sebh.github.io/publications/egsr2020.pdf) |
| `mie_g` | 0.8 | 0 to 0.95 | [Hillaire 2020](https://sebh.github.io/publications/egsr2020.pdf) |
| `ap_range_km` | 128 | 32 to 256 | estimate |
| `space_switch_km` | 30 to 60 | 20 to 100 | estimate |

## Data

```cpp
struct AtmosphereOptics { float3 ray_scat, mie_scat, mie_abs, ozone_abs;
                          float ray_h_m, mie_h_m, mie_g, top_m, ground_albedo; };
```

```json
{ "atmosphere": { "preset": "earthlike", "top_km": 100, "mie_h_km": 1.2 } }
```

## Commands

None. Planet files and [quality settings](../../01-engine/rendering/performance.md) set everything; hot reload applies edits.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/world/planets/{id}/optics` | Current coefficients |

## Performance

Scene R6 at 2560 × 1440 DLSS Quality (1707 × 960 internal): under 0.8 ms GPU on the RTX 5080 (estimate): tables 0.2 ms, sky and haze composite 0.6 ms. Scene R7 from orbit: under 1.2 ms. Tables use under 8 MB.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Noon sky | Ground view, sun 60° | Image within FLIP 0.05 of the stored path-traced reference |
| Sunset | Sun at 0° | Same, against its reference |
| Seam | Climb 0 to 100 km | No frame-to-frame luminance step over 2% |
| Night side | Ship in planet shadow | Sun contribution is zero |
| Optics reload | Edit coefficients while running | Change visible within 1 s |
| Budget | R6 benchmark | GPU pass under 0.8 ms average |

## Build steps

1. M8: transmittance and multiple scattering tables, sky view.
2. M8: aerial perspective and sun transmittance on all materials.
3. M8: space ray march and crossfade.
4. M10: volumetric shadows, planet presets, half-resolution far haze.

## Sources

- [Hillaire 2020, A Scalable and Production Ready Sky and Atmosphere Rendering Technique](https://sebh.github.io/publications/egsr2020.pdf): constants, table sizes and timings.
