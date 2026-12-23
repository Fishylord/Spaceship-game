---
title: Hull break-up
area: 02-simulation/defence-damage
milestones: [M2, M3, M4, M5]
depends_on: [02-simulation/defence-damage/ship-structure.md, 02-simulation/defence-damage/component-damage.md, 02-simulation/flight/rigid-body-and-inertia.md]
status: draft
---

# Hull break-up

## Summary

[Zones](ship-structure.md) are held together by joints on every side they touch. When enough joints fail, the ship splits along whatever line was cut, and each piece becomes its own rigid body that keeps its parts, mass and momentum. Half a Star Destroyer can still spin, burn and even shoot.

## Design

### Joints

Zones and joints are defined in [zones, components and parts](ship-structure.md). A joint is the face two zones share. Its strength follows from how much they touch:

```text
strength = structure of the weaker zone * sqrt(contact area / largest face of the smaller zone)
```

So the five joints of an X-wing wing add up to about 56, against 38 for the wing itself: usually the wing is wrecked first, its joints drop to a quarter, and the next hit tears it off. The CR90's neck holds to the body by two joints of about 2,250 each, so two or three heavy turbolaser hits there can break the ship.

Because zones are 3D blocks, a break can run in any direction. A wing, a flank, the tower or a dome can come off alone; cutting off the whole bow takes every joint across it. Nothing is authored except the zones. The border between two zones is modelled as a jagged seam, so a break always looks right.

### Damage to joints

- A hit within 10% of a zone's size from a joint's face also damages that joint, by the same amount as structure.
- Explosions damage every joint they reach.
- A gutted zone weakens all its joints to 25% strength.
- A ship that is lost breaks at its weakest line, if it is still whole.
- **Loads.** Once a ship has lost any joint, it is checked at 10 Hz on each plane where zones meet along its length. The force across the plane (mass ahead of it times acceleration, plus turning) is compared with what the remaining joints there can carry. Too much, and they all take damage. A ship with a half-cut neck cannot safely use full thrust. This is a simple rule, not a stress simulation.

### Splitting

A hull plate that lies across several zones is cut where the zones meet, the same for shots, shields, shadows and the picture: a spot outside the box of its own zone goes with the zone nearest to it. Shield patches end where the hull ends, so nothing is left hanging where a piece was.

After damage in a tick, find groups of zones still connected by joints. If there is more than one:

```text
for each group:
    m  = sum of zone and component masses
    c  = mass-weighted centre
    I  = sum of zone inertias, shifted to c (parallel axis theorem)
    v  = v_old + w_old x (c - c_old)
    w  = w_old
```

This conserves linear and angular momentum exactly, as long as the groups' masses add up to the old mass. Then apply a separation impulse across the broken faces, equal and opposite on both sides (start: 2 m/s of relative speed, more for explosions). The old body is removed and new ones added in one batch, in group order, so the result is deterministic.

The largest group with a working bridge keeps the ship id. Others get `<id>_wreck_1` and so on. Each takes its components and mounts. A piece with power keeps fighting: local turrets fire, engines push off centre and spin it. Shields drop on any piece without a generator. Arc masks are [rebaked](../weapons/turrets/aiming-and-arcs.md), taking effect after 120 ticks.

### Debris budget

| Class | Limit | Simulated |
| --- | --- | --- |
| Groups of zones | all (never removed during a battle) | full bodies, can be hit |
| Large fragments (over 5 m) | 512 | bodies, swept-test targets |
| Small fragments | unlimited, visual only | effects system, no simulation |

When the fragment limit is reached the oldest small-mass fragment is removed. The choice uses age and mass, never the camera. Fragment spawns take mass from the parent zone. [Space debris](../../03-world/space/debris.md) covers long-term drifting wrecks.

A collision between a new piece and its neighbour is disabled for 1 s to stop the solver throwing them apart from overlap.

### Built so far

M2 has a simpler version. The rest of this document is the plan for M3 to M5.

```text
zone at 0             gutted: bursts open in up to 6 places, all in it stops working
more harm to it       hold −= harm / (joint_share × structure of the zone)
hold at 0             it comes off, with everything that only it tied to the ship
ship lost             the weakest zone comes off, and every one below loose_below
```

- Joints have no strength of their own yet. A zone hangs on until it has taken another 40% of its structure.
- A piece gets its own mass, centre and inertia, keeps the speed and spin of its place, and drifts off at 4 m/s (large ships) up to several times that (fighters). Its turrets, engines, marks and fires go with it.
- It is named `<id>_wreck_1` and so on. At most 48 are kept.
- It has the hull points its blocks had left when they came off. Shots wear them down, and at zero it goes up in a cloud (`wreck.shattered`). So a piece that drifts between two ships is no shield for ever, and batteries look for sections with no piece in front.
- Hits and shadows use only the zones that are left. The edge is torn, and the inside shows.

The bow tip of a Star Destroyer is gutted by 60 heavy bolts and comes off after 73.

![bow and flank torn off](../../images/hull-breakup/2026-12-22%20bow%20and%20flank%20torn%20off.png)

*2026-12-22: a Star Destroyer without its bow tip and one flank block, after its weapons reactor blew up.*

![reactor of a corvette](../../images/hull-breakup/2026-12-22%20reactor%20of%20a%20corvette.png)

*2026-12-22: a CR90 four seconds after its reactor exploded.*

## Parameters

Built values are under `hull` in `data/weapons.json`: `joint_share` 0.4, `loose_below` 0.35, `separate_mps` 4, `separate_small_mps` 20, `most_wrecks` 48.

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Joint strength factor | 1 | 0.3 to 2 | tuned |
| Weakening by a gutted zone | to 25% | 10 to 60% | tuned |
| Separation speed | 2 m/s | 0 to 30 m/s | tuned |
| Large fragment limit | 512 | 128 to 2,048 | tuned |
| Collision grace | 1 s | 0.2 to 3 s | tuned |

## Data

Zones and joints are in [zones, components and parts](ship-structure.md#data). A break adds only this record:

```cpp
struct HullSplit { u32 ship; u64 tick; u16 groups; u32 new_body[8]; float mass_kg[8]; };
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `damage.break_joint` | `ship`, `zone_a`, `zone_b` | Breaks one joint (tests, scenarios) |
| `damage.detach_zone` | `ship`, `zone` | Breaks every joint of a zone, so it comes off (built) |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `zone.gutted`, `ship.broke` | Ship, zone; name of the piece, its zones and mass (built) |
| `/ships/<id>/joints` | Zones joined, contact area, strength left |
| `damage.joint_broken` | Ship, both zones, cause |
| `damage.hull_split` | Ship, new body ids, masses |
| `ship.destroyed` | Ship, cause, attacker, position, velocity, tick. Raised once, when structure reaches zero, the keel breaks or the reactor explodes |

## Performance

Scene R4: split work happens once per break, under 2 ms in that tick, within the 8 ms worst case. Zone shapes are built at load, so a split creates no new geometry. 512 fragments are kept in their own Jolt broad phase layer.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Momentum | Spinning, moving ship split with zero separation speed | Linear and angular momentum within 0.001% |
| Mass | Any split | Piece masses sum to the old mass within 1 kg |
| Separation | Split with 2 m/s | No interpenetration growth, no speed above 3 m/s relative |
| Any direction | On a Star Destroyer, detach a dome, a flank zone, and the bow band | Each comes off cleanly; the rest stays one body |
| Live half | Split a powered ship | Turrets on the powered piece still fire |
| Limit | Spawn 2,000 fragments | Count stays at 512, zones untouched |
| Replay | Same battle twice | Identical hashes after the split |

## Build steps

1. [x] M2: Gutted zones burst open and come off on every ship, with what they carry; pieces as bodies.
2. M3: Joints with their own strength.
3. M4: Loads after a joint is lost.
4. M5: Turrets and engines that go on working on a piece; mask rebake.
5. M5: Fragments and budget.

## Sources

- Design is own. The momentum relations are standard rigid body mechanics, from memory.
- [Jolt Physics architecture notes](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md): batch body adding and ordered changes for determinism.
