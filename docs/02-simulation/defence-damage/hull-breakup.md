---
title: Hull break-up
area: 02-simulation/defence-damage
milestones: [M5, M9]
depends_on: [02-simulation/defence-damage/component-damage.md, 02-simulation/flight/rigid-body-and-inertia.md]
status: draft
---

# Hull break-up

## Summary

Hulls are built from authored sections joined by seams. When a seam fails, the ship splits into separate rigid bodies that keep their parts, mass and momentum, so half a Star Destroyer can still spin, burn and even shoot.

## Design

### Sections and seams

A ship file lists sections (fighters 3 to 5, capitals 5 to 8). Each section has collision shapes, mesh, mass, centre of mass, inertia, structure health and the components inside it. A seam joins two sections and has a position, radius, normal and strength. Cuts are authored, not computed: the look of a break is then controlled, and the maths stays exact.

Hull structure in the [master table](README.md#master-strength-table) is shared among sections by volume.

### Damage to seams

- A hit inside `seam_radius` of a seam damages the seam by the same budget as structure.
- Explosions damage every seam they reach.
- A section at zero structure weakens its seams to 25% strength.
- Default seam strength: 25% of ship hull structure.
- Ship structure at zero: the ship is destroyed, and its weakest remaining seam breaks.
- Loads: if a collision or thrust puts more than the seam's rated force across it, it takes damage each tick. A ship with a half-cut keel cannot safely use full thrust.

### Splitting

After damage in a tick, find connected groups of sections. If there is more than one:

```text
for each group:
    m  = sum of section and component masses
    c  = mass-weighted centre
    I  = sum of section inertias, shifted to c (parallel axis theorem)
    v  = v_old + w_old x (c - c_old)
    w  = w_old
```

This conserves linear and angular momentum exactly, as long as the groups' masses add up to the old mass. Then apply a separation impulse along the seam normal, equal and opposite on both sides (start: 2 m/s of relative speed, more for explosions). The old body is removed and new ones added in one batch, in group order, so the result is deterministic.

The largest group with a working bridge keeps the ship id. Others get `<id>_wreck_1` and so on. Each takes its components and mounts. A piece with power keeps fighting: local turrets fire, engines push off centre and spin it. Shields drop on any piece without a generator. Arc masks are [rebaked](../weapons/turrets/aiming-and-arcs.md), taking effect after 120 ticks.

### Debris budget

| Class | Limit | Simulated |
| --- | --- | --- |
| Sections | all (never removed during a battle) | full bodies, can be hit |
| Large fragments (over 5 m) | 512 | bodies, swept-test targets |
| Small fragments | unlimited, visual only | effects system, no simulation |

When the fragment limit is reached the oldest small-mass fragment is removed. The choice uses age and mass, never the camera. Fragment spawns take mass from the parent section. [Space debris](../../03-world/space/debris.md) covers long-term drifting wrecks.

A collision between a new piece and its neighbour is disabled for 1 s to stop the solver throwing them apart from overlap.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Seam strength | 25% of hull structure | 10 to 60% | tuned |
| Separation speed | 2 m/s | 0 to 30 m/s | tuned |
| Large fragment limit | 512 | 128 to 2,048 | tuned |
| Collision grace | 1 s | 0.2 to 3 s | tuned |
| Sections per capital ship | 6 | 3 to 8 | estimate |

## Data

```cpp
struct HullSection { u16 id; float structure, structure_max, mass_kg; Vec3 com; Mat3 inertia; };
struct Seam { u16 a, b; Vec3 at, normal; float radius_m, strength, rated_load_mn; };
```

```json
{
  "sections": [ { "id": "bow", "mass_t": 12000000 }, { "id": "stern", "mass_t": 28000000 } ],
  "seams": [ { "between": ["bow", "stern"], "at": { "right_m": 0, "up_m": 0, "fwd_m": 100 },
               "radius_m": 220, "strength": 137500 } ]
}
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `damage.break_seam` | `ship`, `seam` | Forces a split (tests, scenarios) |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/seams` | Strength left per seam |
| `damage.seam_broken` | Ship, seam, cause |
| `damage.hull_split` | Ship, new body ids, masses |
| `ship.destroyed` | Ship, cause, attacker, position, velocity, tick. Raised once, when structure reaches zero, the keel breaks or the reactor explodes |

## Performance

Scene R4: split work happens once per break, under 2 ms in that tick, within the 8 ms worst case. Section shapes are built at load, so a split creates no new geometry. 512 fragments are kept in their own Jolt broad phase layer.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Momentum | Spinning, moving ship split with zero separation speed | Linear and angular momentum within 0.001% |
| Mass | Any split | Piece masses sum to the old mass within 1 kg |
| Separation | Split with 2 m/s | No interpenetration growth, no speed above 3 m/s relative |
| Live half | Split a powered ship | Turrets on the powered piece still fire |
| Limit | Spawn 2,000 fragments | Count stays at 512, sections untouched |
| Replay | Same battle twice | Identical hashes after the split |

## Build steps

1. M5: Section data, seams, split with momentum transfer, events.
2. M5: Components, mounts and shields follow their pieces; mask rebake.
3. M5: Fragments and budget.
4. M9: Lunar sections and reactor-driven breaks.

## Sources

- Design is own. The momentum relations are standard rigid body mechanics, from memory.
- [Jolt Physics architecture notes](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md): batch body adding and ordered changes for determinism.
