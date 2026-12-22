# M8: Planets

Needs: M7. Back to the [roadmap](README.md).

## Goal

One continuous flight from orbit to 50 m above the ground, on a real-size planet with air, clouds, weather and ground defences.

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Terrain height function, identical on CPU and GPU | Every sampled point matches exactly; time per sample is measured |
| B | Terrain drawing and collision, rotating planet frame | A landed ship does not slide or shake |
| C | Atmosphere from ground and from space | No visible switch on the way down |
| D | Lift, drag, stall, heating, repulsorlifts | X-wing glide and top speed match the [worked examples](../03-world/planets/atmospheric-flight.md#x-wing-worked-examples) |
| E | Clouds, wind, weather, hiding in cloud | Flying through a cloud holds 60 fps |
| F | Low flight aids, terrain following, AI, ground guns, craters, bombardment | The exit test below |

## Exit test

- R6 and R7 hold 60 fps with no loading.
- 24 AI fighters fight below 200 m for ten minutes, with fewer than one crash each hour of flight for skilled pilots.
- A Star Destroyer hovers on repulsorlifts, loses them, and falls.

## Risks

- **Stage A decides everything after it.** If the exact-match function is too slow, generate tiles on the CPU and upload them.
- **Terrain that looks generated.** Erosion, layered biomes and hand-placed landmarks need time; judge it from screenshots at three heights.
- **Clouds and terrain share one graphics budget** with the battle. Clouds drop to lower resolution first.

## Tasks

<!-- steps:start -->
0 of 35 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [Audio](../01-engine/audio.md)
  - [ ] air effects, delay, sonic boom.
- [Engines, shields and re-entry](../01-engine/rendering/effects/engines-and-shields.md)
  - [ ] Atmospheric plume behaviour, contrails, re-entry glow.
- [Explosions and debris](../01-engine/rendering/effects/explosions-and-debris.md)
  - [ ] Atmosphere variants, ground dust and smoke columns.
- [Sun, shadows and ambient light](../01-engine/rendering/lighting/sun-and-shadows.md)
  - [ ] Planet eclipse, atmosphere transmittance, planetshine, cloud shadow.
- [Rendering performance](../01-engine/rendering/performance.md)
  - [ ] R6 and R7 budgets.
- [Renderer architecture](../01-engine/rendering/renderer-architecture.md)
  - [ ] Planet constants, atmosphere composite, terrain into the G-buffer.

### Simulation

- [Propulsion](../02-simulation/flight/propulsion.md)
  - [ ] Atmosphere fraction hook.
- [Projectiles](../02-simulation/weapons/projectiles.md)
  - [ ] Gravity, drag hook, terrain test.

### World

- [Atmosphere rendering](../03-world/planets/atmosphere-rendering.md)
  - [ ] transmittance and multiple scattering tables, sky view.
  - [ ] aerial perspective and sun transmittance on all materials.
  - [ ] space ray march and crossfade.
- [Atmospheric flight](../03-world/planets/atmospheric-flight.md)
  - [ ] density table, drag and implicit integration.
  - [ ] lift, moments, stall, S-foil configurations.
  - [ ] heating and re-entry damage.
  - [ ] crash, landing and skid; sonic events.
- [Clouds and weather](../03-world/planets/clouds-and-weather.md)
  - [ ] weather map, sim density, wind, queries.
  - [ ] layered volumetric clouds and orbit shell.
  - [ ] fly-through, cloud shadows.
- [Ground-level combat](../03-world/planets/ground-level-combat.md)
  - [ ] line of sight, profile and warning.
  - [ ] terrain following with flight computer.
  - [ ] static ground defences and ballistic prediction.
  - [ ] blast, obscurants, craters.
- [Planet terrain](../03-world/planets/terrain.md)
  - [ ] integer height function and the CPU/GPU equality test.
  - [ ] quadtree drawing with GPU generation.
  - [ ] collision patches and point queries.
  - [ ] baked continent and region erosion.
  - [ ] stamps, structures, biomes.
- [Debris](../03-world/space/debris.md)
  - [ ] falling, burn-up, ground wrecks.
- [Gravity and orbits](../03-world/space/gravity-and-orbits.md)
  - [ ] repulsorlift and flight reference.
- [Scale and frames](../03-world/space/scale-and-frames.md)
  - [ ] planet frames, fictitious forces, the surface switch.

### Control

- [Pilot AI](../04-control/ai/pilot-ai.md)
  - [ ] Terrain and atmosphere.
- [Orders](../04-control/fleet/orders.md)
  - [ ] `bombard` against ground areas.
- [Camera](../04-control/piloting/camera.md)
  - [ ] planet up-vector blend.
- [Flying fighters](../04-control/piloting/flying-fighters.md)
  - [ ] height aids, floor hold, heating bar.

### Content

- [Millennium Falcon (YT-1300f)](../05-content/ships/star-wars/millennium-falcon.md)
  - [ ] ventral blaster and landing on terrain.
<!-- steps:end -->
