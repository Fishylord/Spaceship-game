# M5: Capital ship

Needs: M4. Back to the [roadmap](README.md).

## Goal

The full Imperial Star Destroyer: 135 guns, 7 engines, shield domes, hangars and a hull that breaks apart. This is the largest milestone.

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Cluster detail for all assets, detailed hull, surface parts | 60 fps from 20 m to 50 km |
| B | Thousands of light sources with RTXDI, reflections, windows | The gate test in [many lights](../01-engine/rendering/lighting/many-lights.md); if it fails, keep clustered lights |
| C | Capital-scale shields, parts, power, crew | One Star Destroyer against another lasts 8 to 12 minutes headless |
| D | Projectile grid and turret jobs at full load | R3 ticks average 4 ms or less |
| E | Hull break-up, ramming, volume explosions | Momentum is conserved when a ship splits |
| F | Tactical view, capital controls, inspector overlays | You can command the ship from the tactical view |

## Exit test

- R3 holds 60 fps with all guns firing, on a fixed camera path.
- A Star Destroyer can lose engines, domes and turrets one by one, then break along any line of its 100 zones. Each piece keeps its working guns.
- Falcon gunner seats work, and its turrets are blocked by its own hull.

## Risks

- **Stage A slips.** The M2 test of one section is the early warning. The fallback is fixed detail levels per section.
- **Jolt cannot handle ships this large.** The fallback is our own contact handling between capital ships, which ramming already uses.

## Tasks

<!-- steps:start -->
1 of 53 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [Testing](../01-engine/ai-access/testing.md)
  - [ ] All reference scenes present so far, baselines, balance batches.
- [Audio](../01-engine/audio.md)
  - [ ] clustering, battle bed, capital engine layers, time-scale rules. Built in M3 in a simple form: salvos, one far rumble, loops for great ships, slow motion. *(being built)*
- [Determinism and replay](../01-engine/core/determinism-and-replay.md)
  - [ ] Bisect tool with per-system hashes.
- [Explosions and debris](../01-engine/rendering/effects/explosions-and-debris.md)
  - [ ] Volume playback, baked library recipe, debris kit, staged ship death.
- [Weapon fire and particles](../01-engine/rendering/effects/weapon-fire.md)
  - [ ] Flak, sorting of lit particles.
- [Cluster detail levels](../01-engine/rendering/geometry/cluster-lod.md)
  - [ ] Offline graph builder and cache for all assets.
  - [ ] GPU hierarchy traversal and cluster selection.
- [Instancing and turrets](../01-engine/rendering/geometry/instancing-and-turrets.md)
  - [ ] Greeble kit instancing and TLAS filtering.
- [Many lights](../01-engine/rendering/lighting/many-lights.md)
  - [ ] RTXDI integration, DI only, guides into Ray Reconstruction.
  - [ ] Run the gate test and record the decision.
- [Sun, shadows and ambient light](../01-engine/rendering/lighting/sun-and-shadows.md)
  - [ ] Bounce and reflection ray with hit shading; contact shadows. Built: the reflection ray. *(being built)*
- [Materials](../01-engine/rendering/materials.md)
  - [ ] Windows with interior mapping; material tile dispatch.
- [Rendering performance](../01-engine/rendering/performance.md)
  - [ ] Budget watch for R3 and R4; presets.
- [Post and upscaling](../01-engine/rendering/post-and-upscaling.md)
  - [ ] Auto exposure, bloom, motion blur.
- [Renderer architecture](../01-engine/rendering/renderer-architecture.md)
  - [ ] Cluster DAG selection (see cluster detail).

### Simulation

- [Armour and penetration](../02-simulation/defence-damage/armour-and-penetration.md)
  - [ ] Ricochet, ablated patches. Ricochet, heating and melting per zone were built in M2. *(being built)*
- [Component damage](../02-simulation/defence-damage/component-damage.md)
  - [ ] Box trees, reactor explosions, capital-ship scale.
- [Hull break-up](../02-simulation/defence-damage/hull-breakup.md)
  - [ ] Turrets and engines that go on working on a piece; mask rebake.
  - [ ] Fragments and budget.
- [Deflector shields](../02-simulation/defence-damage/shields/deflector.md)
  - [ ] Capital surface, pass-through craft.
- [Zones, components and parts](../02-simulation/defence-damage/ship-structure.md)
  - [ ] Capital zones, digging, and the fight-length comparison.
- [Handling profiles](../02-simulation/flight/handling-profiles.md)
  - [ ] Star Destroyer.
- [Propulsion](../02-simulation/flight/propulsion.md)
  - [ ] Capital clusters and auxiliary engines, plumes.
- [Rigid body and inertia](../02-simulation/flight/rigid-body-and-inertia.md)
  - [ ] Zone compounds, split with momentum conservation.
  - [ ] Fighter impacts and the crush model.
- [Crew and repair](../02-simulation/ship-systems/crew-and-repair.md)
  - [ ] Paths through the zones of capital ships, fires and breaches.
- [Power and heat](../02-simulation/ship-systems/power-and-heat.md)
  - [ ] Multiple buses and tie links.
- [Beams and ion](../02-simulation/weapons/beams-and-ion.md)
  - [ ] Ion against capital ships at scale.
- [Point defence](../02-simulation/weapons/point-defence.md)
  - [ ] Profile 300 mounts; decide on burst shots only if over budget.
- [Projectiles](../02-simulation/weapons/projectiles.md)
  - [ ] Grid, jobs, ordering, R3 profiling.
- [Turret aiming and arcs](../02-simulation/weapons/turrets/aiming-and-arcs.md)
  - [ ] New tables after hull zones separate.
- [Fire control](../02-simulation/weapons/turrets/fire-control.md)
  - [ ] Aim points and profiling at R3 scale.

### World

- [Debris](../03-world/space/debris.md)
  - [ ] chunk and hulk bodies from hull break-up.

### Control

- [Captain AI](../04-control/ai/captain-ai.md)
  - [ ] Attitude scoring with shield and armour weakness; power presets.
- [Camera](../04-control/piloting/camera.md)
  - [ ] tactical and bridge.
- [Flying capital ships](../04-control/piloting/flying-capital-ships.md)
  - [ ] broadside, protect side, keep range.
  - [ ] damage priority panel.
- [Input and bindings](../04-control/piloting/input-and-bindings.md)
  - [ ] Capital table.
- [HUD](../04-control/ui/hud.md)
  - [ ] capital layout, merging, HUD levels.
- [Ship inspector](../04-control/ui/ship-inspector.md)
  - [ ] exploded view and overlays for the Star Destroyer.
- [Tactical view](../04-control/ui/tactical-view.md)
  - [ ] Filters, contact list by threat, box rule.

### Content

- [Blender recipes](../05-content/asset-pipeline/blender-recipes.md)
  - [ ] full greeble zones, caps, occluders, proportion checks.
- [Textures](../05-content/asset-pipeline/textures.md)
  - [ ] wear channels, window emissive, streaming.
- [Checking and merging a new ship](../05-content/new-ship/checking-and-merging.md)
  - [ ] A picture test that compares each ship with approved pictures and shows what changed.
- [Components and strength of a new ship](../05-content/new-ship/components-and-strength.md)
  - [ ] Bring the Venator and the Lunar cruiser to the same rule of a hard core, if the user wants it.
- [References and shape](../05-content/new-ship/references-and-shape.md)
  - [ ] Real textures for writing and markings, once the texture work is done.
- [Turrets and weapons of a new ship](../05-content/new-ship/turrets-and-weapons.md)
  - [ ] Pictures of every turret kind beside its reference in the ship viewer.
- [Building a ship, the workflow](../05-content/new-ship/workflow.md)
  - [ ] Build a ship by this guide in a new session, and correct the guide where it was not enough.
- [Ship file format](../05-content/ship-file-format.md)
  - [ ] hangars and launchers (built in M3), damage states, the full Star Destroyer. *(being built)*
- [Millennium Falcon (YT-1300f)](../05-content/ships/star-wars/millennium-falcon.md)
  - [ ] hull recipe, two turrets with occlusion masks, station control of each.
- [Imperial I-class Star Destroyer](../05-content/ships/star-wars/star-destroyer.md)
  - [x] full recipe, small structures, 100 zones, three hangars with doors, lamps, reactor, domes, break-up.
- [TIE/ln starfighter](../05-content/ships/star-wars/tie-fighter.md)
  - [ ] instanced squadrons and low-detail versions, spawned beside the Star Destroyer; launching from its hangar was built in M3.
- [T-65B X-wing](../05-content/ships/star-wars/x-wing.md)
  - [ ] torn edges and inner structure where a wing or the nose breaks off.
<!-- steps:end -->
