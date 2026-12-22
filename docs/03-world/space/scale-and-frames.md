---
title: Scale and frames
area: 03-world/space
milestones: [M1, M2, M7, M8]
depends_on: [00-foundation/conventions.md, 02-simulation/flight/rigid-body-and-inertia.md, 01-engine/rendering/renderer-architecture.md]
status: draft
---

## Summary

Each star system has one 64-bit inertial frame, and each planet adds a rotating frame. Bodies near a planet are integrated in the planet's frame and converted exactly when they cross the boundary. The sim holds position and velocity in doubles, Jolt does contacts, and the renderer works relative to the camera.

## Design

### Frames

```text
system frame   f64, inertial, origin at the star
planet frame   f64, origin at planet centre, rotates with the planet
ship frame     f32, origin at centre of mass
render frame   f32, origin at camera, system axes
```

Planets and moons keep fixed positions in the system frame during a scenario. They only spin. A star at 1 AU pulls at 5.9 mm/s², which would move a ship 38 km in an hour if the planet stood still and the ship did not. The sphere of influence rule in [gravity](gravity-and-orbits.md) removes that pull near a planet. A moon moves 13 degrees a day on its real orbit; a battle does not notice.

The spin angle is computed from the tick number, never added up:

```text
theta(t) = theta0 + omega * tick / 60          omega = 7.2921e-5 rad/s for an Earth day
p_sys = P_planet + Rz(theta) * p_pl
v_sys = Rz(theta) * (v_pl + omega_vec x p_pl)
q_sys = Qz(theta) * q_pl
w_sys = Rz(theta) * (w_pl + omega_vec)
p_pl  = Rz(-theta) * (p_sys - P_planet)        inverse, same order for the rest
```

The planet's spin axis is its own +Y; the planet file gives the axis direction in system space.

### Physics regions

A **region** is one Jolt `PhysicsSystem` with a fixed anchor. Jolt positions are system (or planet) positions minus the anchor.

| Region | Anchor | Frame |
| --- | --- | --- |
| Surface | Planet centre | Planet, rotating |
| Planet space, field, open space | Planet centre, field centre or scenario point | System |

This follows Jolt's own advice for space games: separate systems, planet static in its own. A surface region is entered below 100 km altitude and left above 105 km.

Bodies closer than 5 km to each other form a cluster (union-find, processed in id order). A cluster moves region together, when its mass-weighted centre crosses the boundary. So two ships that can touch are always in the same Jolt system. A cluster larger than 50 km stops merging; shots and sensors cross regions anyway because the sim sweeps them itself in system coordinates.

The move happens between ticks. Position, velocity, orientation, spin and order-queue targets are converted with the formulas above. No force or impulse is added, so nothing jumps. Round-trip error in doubles at 6,400 km is about 1 nm.

In a surface region the integrator adds the two fictitious forces:

```text
a_coriolis    = -2 * omega_vec x v_pl                  0.058 m/s² at 400 m/s
a_centrifugal = -omega_vec x (omega_vec x p_pl)        0.034 m/s² at the equator
```

Air at rest in this frame turns with the planet, which is what [atmospheric flight](../planets/atmospheric-flight.md) needs.

### Who owns velocity

Jolt keeps velocity in 32-bit floats, even in double-precision mode. That is not good enough for orbits (see the drift table in [gravity](gravity-and-orbits.md#measured-drift)): 5.6 km of error in 24 hours. So:

- `sim` owns position and velocity in doubles and integrates translation itself.
- Jolt detects and resolves contacts. Contact impulses are read back and added to the double velocity.
- Every Jolt body sets `mGravityFactor = 0`, `mLinearDamping = 0`, `mAngularDamping = 0` and raises `mMaxLinearVelocity` to 100,000. Jolt's defaults are 0.05 damping and a 500 m/s cap, both wrong here.

The exact hand-over belongs to [rigid body](../../02-simulation/flight/rigid-body-and-inertia.md).

### Precision

| Distance from origin | f64 spacing | f32 spacing |
| --- | --- | --- |
| 1 km | 1.1e-13 m | 0.06 mm |
| 100 km | 1.5e-11 m | 7.8 mm |
| 6,371 km (planet radius) | 0.93 nm | 0.5 m |
| 1 AU | 0.03 mm | 16 km |
| 30 AU | 1 mm | 524 km |

Jolt's broad phase uses floats. At 6,371 km from the anchor its boxes are coarse to about 0.5 m, which costs a few extra narrow-phase tests and no accuracy. At 1 AU it would be useless, hence the anchors.

### Hand-off to the renderer

1. The snapshot stores region, f64 position, f32 orientation per body, and the tick.
2. The renderer interpolates **inside the body's region**. For surface bodies it interpolates in the planet frame, then rotates by the planet angle at the render time. Interpolating in the system frame would make parked objects slide against the ground, because the surface moves 7.7 m per tick at the equator.
3. `rel = body_sys - camera_sys` in f64, then cast to f32.
4. Terrain tiles and rock cells carry an f64 origin; their vertices are f32 offsets.

Depth is a 32-bit float, reversed (near = 1), with an infinite far plane and a near plane at 0.1 m. Relative depth resolution is about 6e-8 at any distance: 6 cm at 1,000 km. One depth pass covers cockpit to planet limb.

### Distances and travel

Low orbit is 400 km, a moon about 384,400 km, another planet about 1 AU. Times below are flip-and-burn from rest to rest, `t = 2 * sqrt(d / a)`.

| Trip | Ship and drive | Time | Peak speed |
| --- | --- | --- | --- |
| Planet to moon | X-wing, combat 60 m/s² | 84 min | 152 km/s |
| Planet to moon | CR90, combat 25 m/s² | 131 min | 98 km/s |
| Planet to moon | CR90, published 2,100 G | 4.6 min | 2,800 km/s |
| 1 AU | X-wing, published 3,700 G | 68 min | 74,000 km/s |

Travel uses published acceleration (D-009). Between planets, ships use [FTL](../../02-simulation/ship-systems/ftl.md).

Time speed is set in [time control](../../04-control/time-control.md). Up to 4× every tick is simulated in full. For long quiet trips, `world.advance_coast` steps everything with 10 s RK4 steps (0.5 m error per day in the tested orbit). It is a logged command, so replays repeat it. It stops early when two hostile ships come within sensor range, a body comes within 10 s of a surface or rock, or an order is due.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `surface_enter_alt_km` | 100 | 80 to 150 | estimate |
| `surface_leave_alt_km` | 105 | enter + 2 to 20 | estimate |
| `cluster_radius_km` | 5 | 2 to 20 | estimate |
| `jolt_max_speed_mps` | 100,000 | 10,000 up | estimate |
| `near_plane_m` | 0.1 | 0.05 to 0.5 | estimate |
| `coast_step_s` | 10 | 1 to 10 | [drift table](gravity-and-orbits.md#measured-drift) |

## Data

```cpp
struct WorldFrame { uint32_t region_id; uint32_t planet_id; };   // planet_id 0 = none
struct Transform  { dvec3 pos_m; quat rot; };                    // in the region's frame
struct Region     { uint32_t id; dvec3 anchor_m; uint32_t planet_id; };
```

Conventions say positions are inertial. For surface bodies the stored state is planet-fixed and the inertial position is derived on query.

```json
{ "system": "tessen", "bodies": [ { "id": "tessen_3", "pos_m": [1.496e11, 0, 0],
  "radius_m": 6371000, "day_s": 86164, "axis": [0.0, 0.917, 0.399] } ] }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `world.load_system` | `file` | Creates star, planets, moons and fields |
| `world.set_time_of_day` | `planet`, `angle_deg` | Sets the planet's starting spin angle (scenario setup only) |
| `world.advance_coast` | `duration_s` | Advances a quiet world in 10 s steps, stopping early on contact |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/world/bodies/{id}` | Position, radius, spin angle, sphere of influence |
| `/world/frame/{ship}` | Region, planet, altitude, system and planet-fixed position and velocity |
| `world.region_changed` | Ship ids, old region, new region |
| `world.coast_stopped` | Reason, ticks advanced |

## Performance

Scene R7: frame conversion and clustering under 0.1 ms per tick (under 200 bodies, spatial hash rebuilt at 10 Hz). Camera-relative transforms under 0.2 ms CPU for 10,000 instances on the job system.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Round trip | Convert 10,000 random states system to planet and back | Position error < 1 µm, velocity < 1 µm/s |
| No jump | Ship descends through 100 km and climbs back | Velocity change in the switch tick matches the force step within 1 mm/s |
| Parked ship | Ship at rest on the equator for 1 hour | Drift < 1 mm |
| Cluster | Two ships 100 m apart crossing the boundary | They collide correctly and share a region every tick |
| Far precision | Fighter duel at 30 AU against the same at origin | Relative positions differ by < 0.1 m after 60 s |
| Depth | Two plates 1 m apart at 1,000 km | Image shows no z-fighting |

## Build steps

1. [x] M1: f64 `Transform`, sim-owned velocity, Jolt defaults overridden.
2. [x] M2: camera-relative rendering and reversed float depth.
3. M7: regions, anchors, clustering and coasting.
4. M8: planet frames, fictitious forces, the surface switch.

## Sources

- [Jolt architecture: big worlds, space simulations, determinism](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md)
- [Jolt BodyCreationSettings defaults](https://github.com/jrouwe/JoltPhysics/blob/master/Jolt/Physics/Body/BodyCreationSettings.h)
- [NVIDIA: Visualizing depth precision](https://developer.nvidia.com/blog/visualizing-depth-precision/)
