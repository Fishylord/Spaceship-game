---
title: Asteroid fields
area: 03-world/space
milestones: [M7]
depends_on: [03-world/space/scale-and-frames.md, 03-world/space/debris.md, 02-simulation/flight/rigid-body-and-inertia.md]
status: draft
---

## Summary

A field is a recipe: a shape, a seed and a size curve. Rocks cost nothing until something comes near, become solid when ships or shots approach, and become moving bodies only when pushed. All of that is decided by sim state, never by the camera.

## Design

### Generation

The field is divided into cells 500 m wide. A cell's rocks come from `hash(field_seed, ix, iy, iz)`: count, then for each rock its position, diameter, base shape (1 of 64), scale per axis, orientation, spin axis and rate. Rock id is `(cell, index)`. Any cell can be generated in any order, on CPU or GPU, using the same integer code.

Diameters follow a power law, close to a collision-ground belt:

```text
N(> D) = N_total * (D_min / D)^2.5
D = D_min * u^(-1/2.5)        u uniform in (0, 1]
```

With 100,000 rocks and `D_min` = 3 m: about 4,900 over 10 m, 316 over 30 m, 16 over 100 m and 1 over 300 m. A scenario adds named large rocks (300 m to 3 km) by hand. A slab of 20 × 20 × 4 km holds 100,000 rocks at a mean spacing of 250 m: fighters weave through, capital ships hit things. Pebbles and dust under 3 m are drawing only.

Mass uses 2,500 kg/m³: 1,300 t for a 10 m sphere, 1.3 million t for 100 m.

### Three states

| State | What it is | When |
| --- | --- | --- |
| Dormant | Numbers from the seed; position fixed; rotation is a function of the tick | Default |
| Solid | A static Jolt body with its convex hull | A ship could reach it soon |
| Active | A dynamic body with mass and velocity | It has been pushed or damaged enough |

Each tick, for each ship in id order, the sim marks cells overlapping a sphere of `ship_radius + 200 m + 2 s * speed`. Rocks in marked cells that are within the sphere become solid, sorted by rock id. They revert when no ship has wanted them for 2 s. Jolt's broad phase is not used to decide this, because its queries are not deterministic.

A rock turns active when one of these happens:

- A ship contact whose impulse would change its speed by more than 0.05 m/s.
- A shot or blast whose momentum or damage passes the same threshold, or any damage that splits it.
- Contact with another active rock (it wakes its neighbour).
- A scenario command giving a field drift, which wakes a seeded fraction at load.

Active rocks are capped at 2,000. Over the cap, the sim retires the rock that is farthest from every ship (ties by id): it freezes at its current place. A rock slower than 0.05 m/s for 3 s also goes back to dormant. Its new position is kept in a **change table** (rock id to transform, or "destroyed"), which is part of the state, snapshots and hash. An active rock with no ship within 5 km stops colliding and drifts on a straight line, evaluated only when needed.

### Collisions

| Meeting | Handling |
| --- | --- |
| Fighter into 10 m rock at 400 m/s | 800 MJ. Jolt continuous collision; the fighter is normally destroyed |
| Corvette into rocks under 10 m | Deflector takes the hit; rocks are thrown aside |
| Star Destroyer into 100 m rock at 120 m/s | About 9 TJ. Local hull and shield damage; rock usually breaks |

The sim publishes `world.collided` with closing speed, both masses and reduced mass `m1*m2/(m1+m2)`. [Component damage](../../02-simulation/defence-damage/component-damage.md) and [deflector shields](../../02-simulation/defence-damage/shields/deflector.md) turn that into damage. Ships much heavier than a rock use the hull's compound shape; fighters use one hull.

A rock under 5 m meeting the shield of a ship 150 m or longer is applied as a shield hit and removed; it is never woken. This keeps an advancing Star Destroyer from waking hundreds of bodies.

### Destruction and splitting

Health is `2 * D²` damage units: 200 for a 10 m rock (20 fighter bolts), 20,000 for 100 m. At zero, a rock splits into 2 to 5 children from a stream seeded by field, rock id and generation. Child volumes add to 80% of the parent; the rest is dust. Velocities are chosen then corrected so that total momentum equals the parent's plus the hit's. Children under 3 m are dust only. At most 3 generations. Children are active rocks with their own ids and use pre-made fragment shapes. Mining is out of scope.

### Shots, line of sight and cover

Projectiles and beams walk the cell grid along their swept segment, test bounding spheres, then hulls. At 1,500 m/s a shot covers 25 m a tick, so it touches one or two cells. The same walk serves line of sight for turrets, pilots and [sensors](../../02-simulation/ship-systems/sensors.md). A sensor may treat rocks as blocking and as clutter; that rule is theirs.

### Flying around rocks

[Pilot AI](../../04-control/ai/pilot-ai.md) gets two services, not a built-in pilot:

- `sweep`: does a sphere of radius r moving from a to b hit anything, and where first.
- `clearance`: a coarse grid (one value per cell: largest free radius), for route search by A* over cells. Destroyed rocks update their cell.

Fighters plan 3 to 5 s ahead with sweeps. Capital ships use clearance routes and clear small rocks with guns or shields.

### Detail levels

Drawing only. Under 1 pixel: dropped. Small on screen: impostor. Larger: [cluster detail levels](../../01-engine/rendering/geometry/cluster-lod.md) with GPU culling. The visible shape stays within 0.5 m of the collision hull for rocks under 50 m. Rocks over 100 m use a compound of hulls so that canyons and holes work. Physics shape never changes with distance.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| `cell_m` | 500 | 250 to 1,000 | estimate |
| `size_exponent` | 2.5 | 2 to 3 | estimate |
| `d_min_m` | 3 | 2 to 10 | estimate |
| `density_kgm3` | 2,500 | 1,000 to 5,000 | estimate |
| `active_cap` | 2,000 | 500 to 4,000 | [R5](../../00-foundation/conventions.md) |
| `wake_dv_mps` | 0.05 | 0.01 to 0.5 | estimate |
| `hp_per_m2` | 2 | 0.5 to 10 | tuned |

## Data

```cpp
struct AsteroidField { uint64_t seed; Shape bounds; float total, d_min_m, exponent, drift_frac; };
struct RockChange    { uint64_t rock_id; dvec3 pos_m; quat rot; float hp; uint8_t state; };
```

```json
{ "id": "belt_a", "seed": 7731, "slab_km": [20, 4, 20], "rocks": 100000, "d_min_m": 3 }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `world.spawn_field` | `recipe`, `pos` | Creates a field |
| `world.remove_field` | `field` | Deletes a field and its changes |
| `world.damage_rock` | `rock`, `damage`, `impulse` | Test or scripted damage |
| `world.push_rock` | `rock`, `velocity_mps` | Wakes a rock with a velocity |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/world/fields/{id}` | Recipe, counts by state |
| `/world/rocks` | Rocks in a sphere, with size, state, velocity |
| `/world/sweep` | First hit for a moving sphere or ray |
| `/world/clearance` | Free radius per cell in a box |
| `world.collided` | Both ids, speed, reduced mass, point |
| `world.rock_destroyed` | Rock, cause, child ids |

## Performance

Scene R5: rock logic under 0.5 ms and Jolt with 2,000 active rocks under 2 ms per tick (estimate). Solid bodies are pooled per base shape. The change table is under 2 MB for 20,000 changes. Drawing 100,000 instances under 2 ms GPU. The field itself needs no stored data.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Same field | Generate cells in two different orders | Identical rock hashes |
| Camera blind | Same battle, camera near and far | Identical state hashes |
| Size curve | 100,000 rocks | Count over 30 m within 15% of 316 |
| Momentum | Split a moving rock | Momentum conserved within 0.1% |
| No tunnelling | Fighter at 1,000 m/s into a 3 m rock | Contact recorded |
| Cap | Wake 5,000 rocks | Never more than 2,000 active |
| R5 | 2,000 active rocks, 60 s | Tick average under 4 ms |

## Build steps

1. M7: seeded cells, size curve, instanced drawing.
2. M7: solid and active states, change table.
3. M7: swept shots, sweep and clearance queries.
4. M7: damage and splitting.
5. M7: large compound rocks and the R5 benchmark.

## Sources

- [Jolt architecture, determinism section](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md): broad-phase queries are not deterministic.
- Power-law size distribution: from memory.
