# M2: Renderer proof

Needs: M0, M1. Back to the [roadmap](README.md).

## Goal

A grey, full-size Star Destroyer with 135 turrets, sunlight, ray-traced shadows and bolts crossing it. This milestone exists to answer one question early: **can our own renderer carry this game?**

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Blender command-line build, grey hull, mesh import | The hull measures 1,600 × 985 × 455 m in the engine |
| B | Visibility buffer, culling, 135 instanced turrets | Frame time barely changes as turrets are added |
| C | Ray-traced sun shadows, DLSS, Ray Reconstruction | Shadows are stable while the camera moves |
| D | Bolts, tone mapping, benchmark runner | A report with timings for every pass |
| E | One hull section with continuous cluster detail | No cracks or popping while flying from 50 km to 20 m |

## Exit test

- 60 fps at 2560 × 1440 on a fixed camera path, with the timing report saved.
- The stage E section has no visible cracks or popping.
- You look at it and want to continue.

## Decision point: custom engine or Unreal

| Result | Then |
| --- | --- |
| All three pass | Continue |
| Slow, but the report names one or two causes | Fix those and test again |
| Cluster detail fails, the rest passes | Continue with fixed detail levels per section, and accept some popping |
| Image quality or speed is far off, with no clear cause | Move the renderer to Unreal. The simulation, ship files, AI and tests carry over, because `sim` never touches graphics |

## Risks

- **Ray Reconstruction with many small, fast lights** has no public measurements. Try it here with 200 moving bolts instead of waiting for M5.

## Needs from you

- Permission to install Blender 5.2 LTS, which builds the hulls from scripts.
- Your eye: compare the screenshots with what you hoped for.

## Tasks

<!-- steps:start -->
29 of 43 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [Observation](../01-engine/ai-access/observation.md)
  - [ ] Debug views, `fixed` mode, image stats and id buffer.
- [Testing](../01-engine/ai-access/testing.md)
  - [ ] Golden images; R3-style renderer benchmark.
- [App loop and jobs](../01-engine/core/app-loop-and-jobs.md)
  - [ ] Jolt job adapter; per-system timing counters.
- [Build and hot reload](../01-engine/core/build-and-hot-reload.md)
  - [x] Shader reload with error overlay.
- [Weapon fire and particles](../01-engine/rendering/effects/weapon-fire.md)
  - [x] Instanced bolts with depth test.
- [Cluster detail levels](../01-engine/rendering/geometry/cluster-lod.md)
  - [ ] Section splitter, meshlet build, mesh shader draw.
  - [ ] Depth pyramid and two-pass culling.
  - [ ] Four fixed levels per section; BLAS per level.
  - [ ] One section through `clodBuild` as a spike, to measure build time, bytes per triangle and stuck clusters.
- [Instancing and turrets](../01-engine/rendering/geometry/instancing-and-turrets.md)
  - [x] Instance buffer, scatter upload, 135 turrets with scripted rotation.
- [Sun, shadows and ambient light](../01-engine/rendering/lighting/sun-and-shadows.md)
  - [ ] Sun ray with soft cone, Ray Reconstruction guides. Four sun rays and four short sky rays per pixel; no Ray Reconstruction yet. *(being built)*
- [Materials](../01-engine/rendering/materials.md)
  - [x] Grey material with roughness and specular anti-aliasing.
- [Rendering performance](../01-engine/rendering/performance.md)
  - [x] Benchmark runner, camera path, JSON report, M2 proof. `python tools/bench.py`, seven fixed views.
- [Post and upscaling](../01-engine/rendering/post-and-upscaling.md)
  - [ ] Streamline with DLSS SR, then Ray Reconstruction with all guides.
  - [ ] Fixed exposure and tonemap; post-upscale effects layer. Exposure, tone curve and bloom are built; the layer needs upscaling first. *(being built)*
- [Renderer architecture](../01-engine/rendering/renderer-architecture.md)
  - [ ] Bindless heap, instance buffer, camera-relative transforms, reversed-Z. No bindless heap yet. *(being built)*
  - [ ] Visibility buffer, two-pass cull, material resolve.
  - [ ] TLAS build, ray pass plumbing, Streamline integration. Streamline is downloaded, not connected. *(being built)*

### Simulation

- [Component damage](../02-simulation/defence-damage/component-damage.md)
  - [x] Projectors, reactors, magazines and bridges on all eight ships.
- [Hull break-up](../02-simulation/defence-damage/hull-breakup.md)
  - [x] Gutted zones burst open and come off on every ship, with what they carry; pieces as bodies.
- [Hull materials, reinforced sides and marks](../02-simulation/defence-damage/materials-and-marks.md)
  - [x] Materials, reinforced sides, zone multipliers, marks by weapon, holes with decks behind them.
- [Deflector shields](../02-simulation/defence-damage/shields/deflector.md)
  - [x] Facings, absorb, recharge, stronger and weaker sides, projectors.
- [The shield as a net](../02-simulation/defence-damage/shields/shield-net.md)
  - [x] Patches by area, holes, healing from the rim, the 20% buffer, the net on screen.
- [Zones, components and parts](../02-simulation/defence-damage/ship-structure.md)
  - [x] Collisions and hits on the solid shape instead of boxes; turrets as parts that can be destroyed.
  - [x] Zones with structure on every ship; gutted zones stop what is inside.
- [Fire adjustment](../02-simulation/weapons/fire-adjustment.md)
  - [x] Prediction area, chance, spread of shots, limits, key and markers.
- [Projectiles](../02-simulation/weapons/projectiles.md)
  - [x] Arrays, straight flight, render snapshot.
- [Turret aiming and arcs](../02-simulation/weapons/turrets/aiming-and-arcs.md)
  - [x] Mount components and servo, tilting barrels, aiming by the pilot or by themselves, firing and reloading.
- [Fire control](../02-simulation/weapons/turrets/fire-control.md)
  - [x] Locking, and turrets that choose the nearest target.

### World

- [Scale and frames](../03-world/space/scale-and-frames.md)
  - [x] camera-relative rendering and reversed float depth.

### Control

- [Battle pilots](../04-control/ai/battle-pilots.md)
  - [x] Sides, stances, weak places, missiles, dodging, going home, fighters, great ships, running away, avoidance, classes, captains that choose how to lie.
- [Battle screen and scenes](../04-control/ui/battle-screen.md)
  - [x] Screen, teams, scenes, start and back, watching, markers in team colours.
- [HUD](../04-control/ui/hud.md)
  - [x] turret ring, reload, weapon list, lock corners, gunsight.
- [Ship viewer](../04-control/ui/ship-viewer.md)
  - [x] Real, component, hit shape and pulled-apart views, part list with values, picking with the mouse, `F8`.

### Content

- [Adding a ship](../05-content/asset-pipeline/adding-a-ship.md)
  - [x] One folder per ship, `tools\add_ship.ps1`, automatic solid shape, zones and first numbers.
- [Blender recipes](../05-content/asset-pipeline/blender-recipes.md)
  - [ ] command-line build, loft, sockets, export, axis test, previews; grey Star Destroyer. All but sockets and previews. *(being built)*
- [Textures](../05-content/asset-pipeline/textures.md)
  - [x] flat materials and one tiling metal. Done as a plate pattern worked out in the shader.
- [References and shape](../05-content/new-ship/references-and-shape.md)
  - [x] Method used on four great ships; helpers and `solve_views.py` in the project.
- [Mon Calamari star cruiser](../05-content/ships/star-wars/mon-calamari-cruiser.md)
  - [x] Hull, bulges, pods, turrets, engines, 100 zones, flight and weapons.
- [Imperial I-class Star Destroyer](../05-content/ships/star-wars/star-destroyer.md)
  - [x] grey hull at true size, 135 instanced turret placeholders from this table, sun and shadows.
- [Venator Star Destroyer](../05-content/ships/star-wars/venator.md)
  - [x] Hull, tower, engines, turrets, 80 zones, flight and weapons.
- [Victory I Star Destroyer](../05-content/ships/star-wars/victory-star-destroyer.md)
  - [x] hull, wings, terraces, tower, engines, own turrets, 101 zones, lamps.
- [T-65B X-wing](../05-content/ships/star-wars/x-wing.md)
  - [x] recipe for the hull, with paint.
<!-- steps:end -->
