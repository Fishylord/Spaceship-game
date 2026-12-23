---
title: Sun, shadows and ambient light
area: 01-engine/rendering/lighting
milestones: [M2, M5, M7, M8]
depends_on: [01-engine/rendering/renderer-architecture.md, 01-engine/rendering/geometry/cluster-lod.md, 03-world/planets/atmosphere-rendering.md]
status: draft
---

## Summary

Each star system has one sun with a real angular size, shadowed by one ray per pixel so penumbrae widen with distance. Planetshine is computed analytically, and one short diffuse ray per pixel supplies sky light and bounce from nearby hulls. There are no shadow maps.

## Design

### Sun

For each lit pixel: pick a direction uniformly inside the sun's cone (blue-noise sequence), trace one ray with first-hit termination, and apply the BRDF to the unoccluded sun. The sun subtends 0.53° seen from 1 AU, so a shadow edge is about `distance × 0.0093` wide: 9 cm at 10 m, 0.9 m at 100 m, 9 m at 1 km. That softness is what sells the size of a capital ship.

Before tracing, skip pixels facing away. After tracing, multiply by:

- **Planet eclipse:** analytic ray and sphere against the planet, with a soft edge from the sun's angular size. The planet is never in the TLAS.
- **Atmosphere transmittance:** from [atmosphere rendering](../../../03-world/planets/atmosphere-rendering.md), giving red light at the terminator.
- **Cloud shadow:** from [clouds and weather](../../../03-world/planets/clouds-and-weather.md).
- **Ring or dust density** where a system has it.

### What is in the TLAS

Hull section proxies, turret and fighter parts, greeble and terrain near the camera, and rocks above a size-on-screen threshold. Ray length is not limited for the sun. A ship 30 km away still shadows one behind it. In R5 only about the 20,000 largest rocks by angular size enter the TLAS; smaller ones get screen-space shadows (estimate).

Thin parts (antennae, barrels) alias when tracing a coarse proxy. Fix with contact shadows in screen space (0.5 m steps over 8 m).

### Planetshine

A planet of radius R seen from distance d from its centre gives, to a surface facing it:

```text
E_shine ≈ E_sun * albedo * (R / d)^2 * phase(sun_angle)
```

In a 400 km orbit of an Earth-sized planet, `(6371 / 6771)^2 × 0.3 = 0.27` of direct sunlight, so shadow sides are clearly lit. Evaluate it as a large disc light towards the planet centre with colour from a coarse average of the ground below. Occlusion by ships comes from the bounce ray.

### Ambient and bounce

One cosine-weighted ray per pixel (checkerboard at lower settings):

- **Miss:** sample the sky cube (starfield and nebula) or atmosphere sky, plus planetshine if the ray hits the planet sphere.
- **Hit:** shade the hit cheaply with albedo from the material's average, sun with one shadow ray, and its emissive. This gives light reflected off a neighbouring hull, and ambient occlusion for free.

Reflections use one GGX ray only where roughness is below 0.4, with the same cheap hit shading. In deep space the sky adds very little, so night sides are dark by design; exposure and a small `fill_frac` keep shapes readable without inventing light by default.

**Built so far:** four short rays for how much sky a spot sees, and one reflection ray for surfaces smoother than about 0.75. A hull it meets is shaded with the average paint of that ship (carried in the instance id) and one shadow ray; which way the met surface faces is not known, so it counts as half lit. What it misses mirrors the sky. The faint light of space (`space_light` in `shaders/common.slang`: sun glow, galaxy, two gas clouds) is the same for the sky, the shade and the reflections, only stronger on hulls than it would really be, since metal under a black sky looks black.

### Noise and denoising

All stochastic terms go unfiltered into DLSS Ray Reconstruction, which gets albedo, specular albedo, normal, roughness, depth, motion and reflection hit distance. There is one denoiser in the engine; NRD is not used. With Ray Reconstruction off (low settings), the sun ray goes to the sun centre (hard, noise-free) and ambient is the sky's spherical harmonics plus planetshine.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `sun_angle_deg` | 0.53 | 0 to 5 | physical, per system |
| `sun_illuminance_lux` | 128,000 | 1,000 to 500,000 | from memory |
| `planet_albedo_frac` | 0.3 | 0.05 to 0.8 | from memory |
| `bounce_max_m` | 2,000 | 100 to 20,000 | estimate |
| `reflection_max_roughness` | 0.4 | 0 to 1 | tuned |
| `fill_frac` | 0.0 | 0 to 0.02 | tuned |

## Data

```json
{ "star": { "direction": [0.3, 0.8, -0.5], "angle_deg": 0.53, "illuminance_lux": 128000, "colour_k": 5800 },
  "sky": { "cube": "tex/sky_system_a", "intensity": 1.0 } }
```

## Commands

None. The star is world data; lighting options are set through [performance](../performance.md).

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/stats/rays` | Rays per pass, TLAS instance count, build time |
| `/render/light/sun` | Direction, irradiance, eclipse fraction at the camera |

## Performance

R4 goal: sun 0.6 ms, bounce and reflection 0.6 ms. R6 goal: 0.6 and 0.4 ms. At 1707 × 960 that is 1.6 million sun rays. These are targets; measure at M2 with shader execution reordering on and off.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Penumbra width | Edge 100 m above a plane, sun normal | 10 to 90% transition is 0.93 m within 25% |
| Eclipse | Ship crossing a planet's shadow | Sun term matches analytic value within 2% |
| Planetshine | 400 km orbit, sun behind camera | Shadow side / lit side matches the formula within 15% |
| Long shadow | Occluder 30 km away | Shadow present |
| Stability | Static scene, 120 frames | Mean luminance varies under 1% |

## Build steps

1. [~] M2: Sun ray with soft cone, Ray Reconstruction guides. Four sun rays and four short sky rays per pixel; no Ray Reconstruction yet.
2. [~] M5: Bounce and reflection ray with hit shading; contact shadows. Built: the reflection ray.
3. M7: Asteroid TLAS selection; ring shadow.
4. M8: Planet eclipse, atmosphere transmittance, planetshine, cloud shadow.

## Open questions

- Does Ray Reconstruction hold soft shadows from a fast camera against a black sky without smearing? Test at M2.

## Sources

- [DLSS Ray Reconstruction integration guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS-RR%20Integration%20Guide.pdf) and [Streamline guide](https://github.com/NVIDIA-RTX/Streamline/blob/main/docs/ProgrammingGuideDLSS_RR.md)
- [NRD README](https://github.com/NVIDIA-RTX/NRD) (considered, not used)
- Planetshine: standard sphere view factor, from memory.
