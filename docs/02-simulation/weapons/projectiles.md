---
title: Projectiles
area: 02-simulation/weapons
milestones: [M2, M3, M5, M8, M9]
depends_on: [00-foundation/architecture.md, 02-simulation/flight/rigid-body-and-inertia.md]
status: draft
---

# Projectiles

## Summary

Bolts and shells are not entities or physics bodies. They are rows in flat arrays, moved by the weapons system and tested with swept segments in each target's own moving frame, so nothing tunnels and spinning targets are hit correctly.

## Design

### Storage

One array per field: position (3 doubles), velocity (3 doubles), age and lifetime (ticks), weapon type, owner ship, damage scale, sequence number, flags. About 72 bytes per shot. Capacity 32,768 (2.4 MB). New shots append in the order mounts fire, sorted by mount id. Dead shots are removed by a stable compaction, so order never depends on threads.

### Launch and flight

```text
v0 = v_muzzle + s * barrel_dir_with_dispersion        (v_muzzle includes ship rotation)
p += v*dt + 0.5*a*dt^2 ;  v += a*dt
a  = gravity_scale * g(p)  +  medium_drag(p, v)
```

`gravity_scale` is 1 for shells and 0 for energy bolts. Curvature needs no special code: positions are in the inertial frame and the planet is a real sphere, so a long shot drops and a fast one can leave. A 2,000 m/s shell over 20 s falls about ½ × 9.81 × 400 = 1,960 m in one Earth gravity, so fire control includes gravity in the lead.

`medium_drag` is the atmosphere hook. It returns zero in space. In air it returns drag for shells, and a damage loss per kilometre times air density for bolts. The density model belongs to [atmospheric flight](../../03-world/planets/atmospheric-flight.md).

### Hit tests

Per tick, after physics:

1. **Broad phase, ships and torpedoes.** The simulation keeps a hash grid of 512 m cells. Each moving target is inserted over the box that covers its motion this tick. Each shot segment looks up the cells it crosses.
2. **Broad phase, rocks and static world.** One Jolt box query per grid cell that holds shots, not one per shot. Jolt broad phase queries are not deterministic, so the collector re-checks each body's real bounds and the results are sorted by body id, as Jolt's documentation advises.
3. **Narrow phase.** Move the segment into the target's local frame using the pose at the start and end of the tick:

```text
a = inverse(T_prev) * p_prev
b = inverse(T_now)  * p_now
hit test segment a→b against shield surface, then hull shapes
```

This handles target speed and rotation together, at any orbital speed, because only relative motion remains. The chord error for a point at radius `r` is `r (1 - cos(w dt / 2))`: 0.8 mm for a fighter rolling at 110°/s. If `w dt` exceeds 10°, split into sub-steps.

4. Each hit is recorded as (fraction along segment, sequence, target, point, normal, local velocity). The earliest hit per shot wins.

The terrain test samples ground height along the segment only when the shot is below the planet's highest ground.

The hit list from all jobs is sorted by (tick fraction, sequence) and applied one at a time in the damage step: [shields](../defence-damage/shields/README.md), then [armour](../defence-damage/armour-and-penetration.md), then [components](../defence-damage/component-damage.md). The owner is skipped for the first 0.1 s; after that the arc mask has already kept the path clear, and the shot is tested like any other.

### Range and lifetime

Falloff uses age times muzzle speed, so it does not depend on any reference frame:

```text
d     = age * s
scale = 1                      if d <= effective_range
        1 - (d/range - 1)      up to 1.5 * range   (ends at 0.5)
removed when d > 1.5 * range
```

Shells with `falloff: none` keep full damage and expire after a set lifetime.

### Damage types

Built early, in M2, at the user's wish. Every weapon has one type and up to three kinds of damage: `pierce`, `blast` and `heat`. All of it is in `data/weapons.json`.

| Type | What it does |
| --- | --- |
| `plasma` | Drains shields hardest and leaves them hot, so they recharge slower. Heats the plate it hits: soft from 800 K, melting at 1,800 K. A melted plate is gone, and later heat burns what is behind it |
| `piercing` | Goes through whole zones in a straight line, often out of the other side. Glances off at shallow angles |
| `piercing_explosive` | Goes through the plate, then bursts inside |
| `explosive` | Bursts on the surface and hurts every zone in reach; thick plates shrug it off |
| `flak` | Bursts in front of the target and throws 120 splinters forward in a 28° cone, each tested on its own |

![Plasma hitting a TIE fighter](../../images/projectiles/2026-12-22%20plasma%20hit.png)

*2026-12-22: a plasma cannon on a TIE.*

Shots are tested against the solid shape in `data/ships/<id>/shape.json`, which is [built with the model and measured against it](../../05-content/asset-pipeline/blender-recipes.md#one-solid-shape), through a search tree. The triangle that is hit says which zone it belongs to. Turrets that still stand are tested first, each in the direction it points at that tick, and take the whole blow. On a ship over 60 m in radius the fire computer works with the spot the pilot points at, not with the middle of the ship.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Shot speed, range, damage | per weapon | — | [baselines](../../00-foundation/baselines.md#weapons) |
| Capacity | 32,768 | 8k to 128k | tuned |
| Grid cell | 512 m | 128 to 2,048 m | tuned |
| Maximum range factor | 1.5 | 1.2 to 3 | tuned |
| Sub-step angle | 10° | 2 to 20° | tuned |
| Penetration and depth | per weapon | — | [armour](../defence-damage/armour-and-penetration.md) |

Capacity check for R4: 5,000 live shots is the scene figure. 300 point defence guns at 10 shots a second, living 2 s, would alone make 6,000, so the buffer is 6 times the scene figure.

## Data

```json
{ "turbolaser_heavy": { "type": "plasma", "speed_mps": 3000, "range_m": 15000, "interval_s": 4,
  "pierce": 900, "heat": 600, "penetration_mm": 800, "depth_m": 60, "colour": "#46ff5a", "length_m": 90 } }
```

```cpp
struct ProjectileStore { Array<DVec3> pos, vel; Array<u32> age, life, owner, seq;
                         Array<u16> type; Array<float> scale; Array<u8> flags; };
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `weapon.spawn_projectile` | `type`, `position`, `velocity`, `owner` | Test and scenario spawn |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/projectiles?near=<id>&radius_m=` | Type, position, velocity, owner |
| `weapon.hit` | Projectile id, weapon id, shooter, target, zone, local point, normal, speed, energy, tick |
| `weapon.detonated` | Projectile id, weapon id, point, blast radius, tick; for warheads and shells that burst without a direct hit |

The renderer reads the arrays from the snapshot. See [weapon fire effects](../../01-engine/rendering/effects/weapon-fire.md).

## Performance

Scene R4, 5,000 shots: under 0.4 ms of one tick across jobs. Flat arrays, chunked jobs of 512 shots, a grid instead of per-shot queries, and bounding-sphere rejection before shape tests.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| No tunnelling | 1,000 bolts at a 0.5 m plate moving at 1 km/s | 1,000 hits |
| Spinning target | Body at 200°/s, bolts at marked points | Hit points within 0.2 m of analytic |
| Inherited speed | Fire sideways from a ship at 400 m/s | Path matches `v_ship + s*dir` within 1 mm/s |
| Shell drop | Horizontal shell, 9.81 m/s², 10 s | Drop 490.5 m ± 1 m (curvature removed) |
| Determinism | R4 volley with 1 and 16 threads | Identical state hashes |
| Speed | 10,000 shots, 200 targets | Under 1 ms |

## Build steps

1. [x] M2: Arrays, straight flight, render snapshot.
2. [~] M3: Swept relative tests, falloff, inherited velocity, damage hand-off. Built in M2 except falloff.
3. M5: Grid, jobs, ordering, R3 profiling.
4. M8: Gravity, drag hook, terrain test.
5. M9: Shells with mass and recoil.

## Sources

- [Jolt Physics architecture notes](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md): broad phase queries are not deterministic, narrow phase result order can change, broad phase uses floats.
