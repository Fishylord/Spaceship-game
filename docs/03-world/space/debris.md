---
title: Debris
area: 03-world/space
milestones: [M5, M7, M8]
depends_on: [02-simulation/defence-damage/hull-breakup.md, 03-world/space/asteroids.md, 01-engine/rendering/effects/explosions-and-debris.md]
status: draft
---

## Summary

Destroyed ships leave hulks, chunks and shards. Hulks and chunks are simulated bodies with fixed budgets; shards are a picture. Clean-up follows sim rules with a fixed order, so replays keep the same wreckage.

## Design

### Classes

| Class | Size | Simulated | Source |
| --- | --- | --- | --- |
| Hulk | One or more hull zones torn off, over 20 m | Yes, full body with mass properties, hull health, burning, maybe live turrets | [Hull break-up](../../02-simulation/defence-damage/hull-breakup.md) |
| Chunk | 1 to 20 m | Yes, one convex hull | Break-up, turret loss, impacts |
| Shard | Under 1 m | No | [Explosion effects](../../01-engine/rendering/effects/explosions-and-debris.md) |

Hull break-up decides which pieces exist and their mass. This document decides how long they live and how they behave in the world.

### Spawning

When a ship breaks, each piece inherits the parent's motion at its own centre:

```text
v_piece = v_ship + w_ship x r_piece + v_blast * r_hat
w_piece = w_ship + seeded random spin
```

`v_blast` comes from the explosion energy given by the damage model, and momentum is then corrected to match the parent. The random stream is seeded by ship id and break tick. Chunk count per ship is capped by class: fighter 6, corvette 40, capital ship 250. Lost mass is treated as dust.

### Budgets and clean-up

| Budget | Value |
| --- | --- |
| Hulks | 64 |
| Chunks | 1,000 |

Every 60 ticks the sim removes chunks in this order until within budget:

1. Chunks older than 600 s with no ship within 10 km.
2. Chunks beyond the budget: lowest score first, where `score = mass_kg * (1 + 4 * near)` and `near` is 1 if a ship is within 2 km. Ties go to the oldest, then the lowest id.

Hulks are removed only if they leave all regions of interest (over 200 km from every ship for 600 s) or the budget is full, smallest first. A hulk with a live turret, reactor or crewed part is never removed. Shots, activation and clean-up read only sim positions. What the camera sees plays no part.

Sleeping: a chunk slower than 0.1 m/s with no ship within 2 km stops being a Jolt body and moves on an analytic path (straight line in space, gravity fall near a planet) until something comes close. Same waking rule as [rocks](asteroids.md).

### Hazards

- Contacts raise `world.collided` like rocks; damage uses closing speed and reduced mass.
- A burning hulk may explode later. The reactor state is the ship's own; this document only keeps the body alive.
- Hulks block shots and line of sight through the same sweep service as rocks. This is real cover.
- Sensor signature of wreckage is published for [sensors](../../02-simulation/ship-systems/sensors.md) to use as clutter.
- Fighter AI treats chunks like small rocks in sweeps.

### Debris near planets

In a surface region, chunks fall with gravity and drag, using a single `CdA/m` per chunk from its shape. Above 3 km/s in air they heat up and burn away when `heat_j` passes their limit (the flux formula in [atmospheric flight](../planets/atmospheric-flight.md)). In orbit they stay in orbit. A falling hulk over 1 million t makes a crater through [terrain stamps](../planets/terrain.md#craters-and-stamps) when vertical speed times mass passes the threshold.

A piece at rest on the ground (under 0.5 m/s for 2 s) becomes a static wreck: a fixed collision shape, outside the chunk budget, capped at 500 with smallest removed first. Under 2 m it is simply removed and drawn as ground clutter from a decal record.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `max_hulks` | 64 | 16 to 128 | estimate |
| `max_chunks` | 1,000 | 300 to 3,000 | estimate |
| `chunk_life_s` | 600 | 60 to 3,600 | estimate |
| `near_radius_km` | 2 | 1 to 10 | estimate |
| `sleep_speed_mps` | 0.1 | 0.01 to 1 | estimate |
| `max_static_wrecks` | 500 | 100 to 2,000 | estimate |

## Data

```cpp
struct Debris { uint32_t source_ship; uint32_t born_tick; uint8_t cls; float cda_m2; float heat_j; };
```

```json
{ "debris": { "max_hulks": 64, "max_chunks": 1000, "chunk_life_s": 600 } }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `world.set_debris_budget` | `max_hulks`, `max_chunks` | Changes the budgets from this tick |
| `world.clear_debris` | `pos`, `radius_km` | Removes chunks and static wrecks (scenario reset) |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/world/debris` | Pieces with class, source, mass, state; filter by sphere |
| `world.debris_spawned` | Source ship, counts by class |
| `world.debris_removed` | Ids and reason |
| `world.wreck_landed` | Piece, position, speed |

## Performance

Scene R4 after heavy losses: 1,000 chunks and 64 hulks under 1 ms per tick, mostly sleeping (estimate). Chunks use shared convex shapes. Memory under 4 MB of sim state. GPU shards are budgeted by the effects document.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Momentum | Destroy a spinning corvette in free space | Linear momentum within 0.5% of before |
| Budget | Destroy 100 fighters and 10 corvettes | Never over 1,000 chunks at a clean-up tick |
| Replay | Replay the same fight | Same removal events, same hashes |
| Camera blind | Camera on and off the wreck field | Identical state hashes |
| Ground rest | Drop a chunk from 1 km | Becomes static, within 0.2 m of the terrain |

## Build steps

1. M5: chunk and hulk bodies from hull break-up.
2. M7: budgets, sleeping, clean-up order, events.
3. M7: cover and sensor signature in sweeps.
4. M8: falling, burn-up, ground wrecks.

## Sources

- Budgets and rules are design choices; no external source.
