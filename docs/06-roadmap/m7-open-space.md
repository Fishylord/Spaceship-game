# M7: Open space

Needs: M5, M6. Back to the [roadmap](README.md).

## Goal

Battles inside asteroid fields, around wreckage and in orbit, with hyperspace jumps in and out.

## Order of work

| Stage | Build | Check before moving on |
| --- | --- | --- |
| A | Physics regions, gravity, orbits | Orbit drift under 1 m in 24 simulated hours |
| B | Seeded asteroids: drawn, solid, then moving | 100,000 visible, 2,000 moving, 4 ms ticks |
| C | Shots, splitting rocks, cover, debris clean-up | A rock you shoot stays shot after leaving and returning |
| D | AI that flies through fields and uses cover | No AI crashes in 100 crossings at normal skill |
| E | Hyperdrive, gravity shadows, interdiction, group jumps | A fleet arrives in formation |

## Exit test

- R5 holds 60 fps with ticks averaging 4 ms or less.
- The orbit test passes, and a planned attack works around a gravity well.

## Risks

- **2,000 moving rocks may be too many** for the physics budget; the figure is untested. Rocks far from every ship go to sleep first.

## Tasks

<!-- steps:start -->
0 of 20 done. Generated from the Build steps in each document by `python tools/check_docs.py --write`. Mark a step done there, not here.

### Engine

- [Explosions and debris](../01-engine/rendering/effects/explosions-and-debris.md)
  - [ ] Debris in asteroid fields, dust clouds from rock impacts.
- [Sun, shadows and ambient light](../01-engine/rendering/lighting/sun-and-shadows.md)
  - [ ] Asteroid TLAS selection; ring shadow.

### Simulation

- [Rigid body and inertia](../02-simulation/flight/rigid-body-and-inertia.md)
  - [ ] Several regions and moving between them, with scale and frames.
- [FTL drives](../02-simulation/ship-systems/ftl.md)
  - [ ] State machine, hyperdrive, shadow, commands.
  - [ ] Group jumps and planner error display.
- [Sensors](../02-simulation/ship-systems/sensors.md)
  - [ ] Asteroid and planet occlusion.

### World

- [Asteroid fields](../03-world/space/asteroids.md)
  - [ ] seeded cells, size curve, instanced drawing.
  - [ ] solid and active states, change table.
  - [ ] swept shots, sweep and clearance queries.
  - [ ] damage and splitting.
  - [ ] large compound rocks and the R5 benchmark.
- [Debris](../03-world/space/debris.md)
  - [ ] budgets, sleeping, clean-up order, events.
  - [ ] cover and sensor signature in sweeps.
- [Gravity and orbits](../03-world/space/gravity-and-orbits.md)
  - [ ] `GravitySource`, sphere-of-influence choice and velocity Verlet.
  - [ ] orbit test and prediction query.
  - [ ] interdiction and FTL block query.
- [Scale and frames](../03-world/space/scale-and-frames.md)
  - [ ] regions, anchors, clustering and coasting.

### Control

- [Fleet AI](../04-control/ai/fleet-ai.md)
  - [ ] Ambush and cover using bodies and fields.
- [Pilot AI](../04-control/ai/pilot-ai.md)
  - [ ] Asteroid avoidance.
- [Battle planning](../04-control/fleet/battle-planning.md)
  - [ ] Paths around asteroids and gravity wells; orbit-aware `eta`.
<!-- steps:end -->
