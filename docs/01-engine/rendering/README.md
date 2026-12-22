# Rendering

How a battle becomes a 2560 × 1440 image. The renderer reads simulation snapshots and events and never writes simulation state (see [architecture](../../00-foundation/architecture.md)).

| Document | Covers |
| --- | --- |
| [Renderer architecture](renderer-architecture.md) | API, shader language, render graph, frame pass list, depth, camera-relative maths, crash diagnosis |
| [Materials](materials.md) | Hull surfaces, trim and detail layers, decals, damage, windows, heat glow |
| [Post and upscaling](post-and-upscaling.md) | DLSS, motion vectors, exposure, bloom, motion blur, HDR output |
| [Performance](performance.md) | GPU time and memory budgets, M2 proof test, quality ladder, profiling |
| [Geometry](geometry/README.md) | Cluster detail levels, instancing, turrets |
| [Lighting](lighting/README.md) | Sun, shadows, planetshine, thousands of moving lights |
| [Effects](effects/README.md) | Weapon fire, explosions, debris, engines, shields |

## How they fit

Geometry fills a visibility buffer. Materials turn it into surface data. Lighting shades it. Effects add light and smoke from simulation events. Post turns the result into the final image. Performance holds all of them to one budget.

Planet terrain, atmosphere and clouds are specified in [terrain](../../03-world/planets/terrain.md), [atmosphere rendering](../../03-world/planets/atmosphere-rendering.md) and [clouds and weather](../../03-world/planets/clouds-and-weather.md). Screenshots and debug views are in [observation](../ai-access/observation.md).
