---
title: Rendering performance
area: 01-engine/rendering
milestones: [M0, M2, M5, M8, M10]
depends_on: [00-foundation/baselines.md, 01-engine/rendering/renderer-architecture.md]
status: draft
---

## Summary

Every pass has a time budget in the two hardest scenes, and every pool has a memory cap. M2 proves the approach with a fixed, repeatable test. All numbers here are targets, not measurements.

## Design

### GPU time, milliseconds

2560 × 1440 output, DLSS Ray Reconstruction Quality, frame generation off. "Goal" is 100 fps; "floor" is the most a frame may ever cost.

| Passes (see [pass list](renderer-architecture.md#frame-pass-list)) | R4 goal | R4 floor | R6 goal | R6 floor |
| --- | --- | --- | --- | --- |
| Scene update and TLAS build | 0.7 | 1.1 | 0.5 | 1.0 |
| Particle simulation | 0.3 | 0.5 | 0.2 | 0.4 |
| Culling and depth pyramid | 0.6 | 0.9 | 0.5 | 0.8 |
| Visibility raster | 1.0 | 1.9 | 0.6 | 1.3 |
| Material resolve, decals, motion | 0.8 | 1.5 | 0.6 | 1.2 |
| Sun shadow ray | 0.6 | 1.0 | 0.6 | 1.0 |
| Local light sampling | 1.2 | 2.2 | 0.6 | 1.0 |
| Bounce and reflection ray | 0.6 | 1.3 | 0.4 | 0.8 |
| Light grid and shading composite | 0.3 | 0.5 | 0.3 | 0.5 |
| Planet terrain, atmosphere, clouds (reserve) | 0.0 | 0.1 | 2.2 | 3.9 |
| Transparency layer | 0.4 | 1.0 | 0.3 | 0.8 |
| DLSS Ray Reconstruction | 2.3 | 2.5 | 2.3 | 2.5 |
| Additive effects | 0.2 | 0.5 | 0.1 | 0.3 |
| Motion blur, exposure, bloom, tonemap | 0.4 | 0.6 | 0.3 | 0.5 |
| HUD and UI | 0.2 | 0.3 | 0.1 | 0.3 |
| Unassigned reserve | 0.4 | 0.7 | 0.4 | 0.3 |
| **Total** | **10.0** | **16.6** | **10.0** | **16.6** |

The planet line is for [terrain](../../03-world/planets/terrain.md), [atmosphere](../../03-world/planets/atmosphere-rendering.md) and [clouds](../../03-world/planets/clouds-and-weather.md) to divide. DLAA costs about 2.25× the per-pixel passes plus about 1 ms of extra reconstruction, so it is for R1 to R3, not R4.

R3's goal of 144 fps is 6.9 ms. With 36 fighters it needs about 30% less than the R4 goal column; if not met, the first lever is DLSS Balanced.

### Graphics memory, GB (cap 13)

| Pool | Cap |
| --- | --- |
| Render targets, history, reservoirs | 1.0 |
| DLSS and Streamline | 0.5 |
| Geometry pool (clusters, meshes) | 2.5 |
| Acceleration structures and scratch | 1.2 |
| Textures (materials, sky, damage masks) | 3.5 |
| Planet terrain | 1.5 |
| Atmosphere and clouds | 0.5 |
| Particles, explosion volumes, debris | 0.7 |
| Instance, material, light buffers | 0.2 |
| UI and fonts | 0.2 |
| Upload heaps, pipelines, driver overhead | 0.8 |
| **Total** | **12.6** |

The engine queries the OS memory budget every second and reduces texture and geometry pools before it is exceeded.

### M2 renderer proof

This test decides D-001.

**Content:** a grey 1,600 m hull in about 360 sections with at least 20 million triangles at finest detail (kit instances counted), 135 animated turrets, 2,000 bolts that are also lights (clustered grid), 200 particle impacts per second, one sun with soft traced shadows, DLSS Ray Reconstruction Quality.

**Run:** a scripted 90 s camera path saved as data: full ship at 3 km, a pass 20 m above the hull at 200 m/s, a turret close-up, an edge-on view with heavy occlusion, a camera cut.

| Criterion | Pass |
| --- | --- |
| Frame time, 99th percentile | 16.6 ms or less |
| Frame time, median | 12 ms or less (room for later features) |
| Graphics memory | 6 GB or less |
| Cracks, holes, missing geometry | None on the reference images |
| Shadow defects | No visible acne or leaking on review shots |
| Stability | 30 minutes looping, no validation errors or device loss |
| Looks good enough | Owner's judgement on 6 fixed screenshots and the video |

Fail on frame time: profile, cut ray passes first, retry once. Fail on look or repeated time: revisit D-001 before building further.

### Quality ladder

| Preset | Upscaler | Local lights | Rays | Detail error |
| --- | --- | --- | --- | --- |
| `low` | SR Quality | Grid, unshadowed | Hard sun shadow | 2 px |
| `standard` | RR Quality | ReSTIR DI | Sun, bounce at half rate | 1.5 px |
| `high` (default) | RR Quality | ReSTIR DI | Sun, bounce, reflections | 1 px |
| `ultra` | RR DLAA | ReSTIR DI, more samples | All, finer proxies | 0.75 px |
| `cinematic` | DLAA, no time limit | Reference accumulation | Many per pixel | 0.5 px |

Automatic scaling, off by default, adjusts only march steps, particle density and bounce rate. It never changes simulation.

### Profiling

- Every graph pass has a GPU timer and a marker; CPU jobs have zones (Tracy).
- A benchmark run writes `perf/<run>.json`: per pass median, 95th and 99th percentile, memory by pool, settings, build and driver.
- Claude compares two runs and reads the JSON. Deeper work uses Nsight Graphics (GPU Trace) and PIX.
- Timing runs use fixed clocks where possible, vsync off, frame generation off, three repeats.
- `game.exe` runs rendering benchmarks with an offscreen swapchain; `headless.exe` has no graphics.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `preset` | high | low to cinematic | tuned |
| `auto_scale` | off | off, on | tuned |
| `vram_cap_gb` | 13 | 8 to 14 | [baselines](../../00-foundation/baselines.md) |

## Data

```json
{ "preset": "high", "overrides": { "lod_error_px": 0.75 } }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `render.set_preset` | `name` | Applies a row of the quality ladder |
| `render.set_option` | `name`, `value` | Overrides one renderer option or disables an optional pass |
| `render.reset_options` | none | Clears overrides back to the preset |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/render/settings` | Preset, overrides, available options and ranges |
| `/render/stats/passes` | GPU ms per pass, last and percentiles |
| `/render/stats/memory` | Bytes by pool against cap |
| `render.budget_exceeded` | Pass, budget, measured, tick |

## Performance

The tables above are the budgets. Timers and markers must cost under 0.05 ms a frame.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| M2 proof | As above | All criteria |
| Budget watch | R4 and R6 benchmark | No pass over its floor column at the 99th percentile |
| Memory | Each reference scene, 10 minutes | Total at or under 13 GB, no growth after warm-up |
| Preset switch | Cycle all presets 20 times | No error, no leak |
| Repeatability | Same benchmark 3 times | Median frame time within 3% |

## Measured

2026-12-22, RTX 5080, 2560 × 1440, 4× MSAA, no upscaling. The goal is 16.7 ms.

| View | Card, ms | Program, ms |
| --- | --- | --- |
| First flight, all eight ship types | 1.6 | 0.5 |
| Star Destroyer, whole | 1.8 | 0.5 |
| Over its deck | 4.6 (worst 4.8) | 0.5 |
| At its terraces | 4.3 (worst 4.4) | 0.6 |
| Its engines | 1.9 | 0.6 |
| Lunar cruiser, broadside | 1.8 | 0.6 |
| 60 fighters shooting | 2.3 (worst 2.4) | 0.7 |

The Star Destroyer in these numbers has 2.5 million triangles, four times as many as in the first measurement. With the model of 2026-12-23 (3.3 million triangles, 51 lamps) at 2560×1440 the card takes 7.6 ms over its deck (worst 8.6), 7.1 ms at its terraces and 4.5 ms for the whole ship. Ships are drawn twice, first only their depth, then their light where nothing is in front. Without that first pass the terraces take 12.1 ms, because surfaces that end up hidden cast eight rays per pixel too.

## Build steps

1. [x] M0: Pass timers and memory accounting.
2. [x] M2: Benchmark runner, camera path, JSON report, M2 proof. `python tools/bench.py`, seven fixed views.
3. M5: Budget watch for R3 and R4; presets.
4. M8: R6 and R7 budgets.
5. M10: Tune to the [vision](../../00-foundation/vision.md#quality-bar) goals.

## Open questions

- No public RTX 5080 timings were found for local light sampling or for Ray Reconstruction in Quality mode. Those lines are the riskiest.

## Sources

- [DLSS-RR integration guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS-RR%20Integration%20Guide.pdf) and [DLSS programming guide](https://github.com/NVIDIA/DLSS/blob/main/doc/DLSS_Programming_Guide_Release.pdf)
- [NRD README](https://github.com/NVIDIA-RTX/NRD) (scale of ray pass costs)
