---
title: The shield as a net
area: 02-simulation/defence-damage
milestones: [M2, M4, M9]
depends_on: [02-simulation/defence-damage/shields/deflector.md, 02-simulation/weapons/projectiles.md]
status: draft
---

# The shield as a net

## Summary

A shield is a self-healing cloth over the hull, made of six-sided patches. Each patch holds only as much as its area is worth: **strength per square metre**, set per ship. Fire on one spot wears its patch through, and shots then fly through the hole to the armour while the rest of the shield still stands. A hole stays open as long as it is fired on, widens where shots catch its rim, and grows back from the rim after a quiet time. Each side's energy also waits before it recharges.

## Design

### Two stores

| Store | Where | Runs out | Comes back |
| --- | --- | --- | --- |
| Energy | One pool per side ([deflector](deflector.md)): six sides on a Star Destroyer, two on an X-wing, one on Imperial ships until [void layers](void.md) exist | The whole side is down | `recharge_per_s`, shared by the sides that have not been hit for `delay_s` |
| Patches | A honeycomb on the hull | A hole, there only | Regrows from its neighbours, once its section is quiet |

Every hit takes from both. Wide fire empties the energy; aimed fire opens holes.

### The honeycomb

```text
patch width  = cell_m × ship radius^cell_power
patch holds  = per_m2 × patch area × (weak_hold + (1 − weak_hold) × energy left of its side)
```

`per_m2` is in each ship's `layout.json`, so every ship can be balanced on its own. All ships start at 2.5.

| Ship | Patch | Area | Holds, full energy |
| --- | --- | --- | --- |
| X-wing | 1.0 m | 0.9 m² | 2.3 |
| Millennium Falcon | 1.6 m | 2.3 m² | 5.8 |
| CR90 | 3.1 m | 8.5 m² | 21 |
| Sword | 10 m | 90 m² | 226 |
| Star Destroyer | 11 m | 103 m² | 256 |
| Lunar | 18 m | 279 m² | 697 |

The honeycomb is laid on the hull from six directions, and a line to the hull finds where each patch lies. Its place is fixed to the ship: the same spot always has the same patch, so a hole never shifts or turns. Where a shot lands decides the direction: patches that are already worn nearby claim it, otherwise the hull around the spot does. Only worn patches are stored.

### A hit

```text
leak   = 1 in a hole, falling to 0 at `thin` (30%) left         that share of the hit reaches the armour
drain  = damage × (1 − leak) × shield factor of the weapon      taken from the energy
load   = drain × rip                                            carried by the net
```

The patch that is hit carries 60% of the load and its six neighbours the rest (`share`). What a breaking patch cannot hold goes outwards ring by ring. So a small bolt wears one patch down, and one heavy bolt punches a hole whose **area is its load over the strength per area**.

A shot through a hole loads the patches at its rim when it passes close to them: `edge_rip` of its load, falling to nothing at `edge_reach` patch widths from the border. Fire through the middle leaves the hole as it is. Scattered fire widens it slowly.

### Growing back

Each hit restarts the clock of every worn patch within `section_cells`. A section left alone for `heal_wait_s` grows back:

```text
rate = heal_per_s × (share of neighbours at least half whole, or how whole it is itself, whichever is more)
       × (1 − 0.7 × shield heat) × √(energy left of the side)
energy −= part healed × patch holds × heal_cost
```

A patch in the middle of a wide hole has no neighbour to grow from, so holes close from the rim inwards. The far side of a large hole can heal while the near side is still under fire. With no energy left on a side nothing grows, and holes are still there when the energy comes back.

### On screen

Worn patches show as blue six-sided cells, and their threads vanish one by one. Rims round a hole are frayed and glow orange while hot. Holes are simply empty.

![a hole held open](../../../images/shield-net/2026-12-22%20hole%20held%20open.png)

*2026-12-22: 20 s of fire from a Star Destroyer on one spot of a Lunar cruiser, through the 9.8× gunsight.*

![a hole made by an X-wing](../../../images/shield-net/2026-12-22%20x-wing%20hole.png)

*2026-12-22: one X-wing opens a hole at the foot of a Star Destroyer's terraces.*

## Parameters

Per ship, under `shield` in `layout.json`:

| Name | Starting value | Range | Raise it to |
| --- | --- | --- | --- |
| `per_m2` | 2.5 on every ship | 0.1 to 100 | make holes harder to open and smaller |
| `strength` | per ship | — | make a side last longer against wide fire |
| `delay_s` | 6 to 10 s | 0 to 60 | keep a side from recharging under fire |
| `recharge_per_s` | per ship | — | bring energy back sooner |

For all ships, under `shield_net` in `data/weapons.json`:

| Name | Starting value | Range | Raise it to |
| --- | --- | --- | --- |
| `cell_m`, `cell_power` | 0.35, 0.5 | 0.1 to 2, 0 to 1 | get bigger patches |
| `weak_hold` | 0.35 | 0.05 to 1 | keep drained sides firm |
| `share` | 0.4 | 0 to 0.9 | spread hits, so holes open later but wider |
| `thin` | 0.3 | 0.01 to 1 | let worn patches leak earlier |
| `edge_rip`, `edge_reach` | 0.35, 0.35 | 0 to 1 | make holes widen faster under fire |
| `section_cells` | 3 | 0 to 12 | keep a larger area from healing round each hit |
| `heal_wait_s` | 6 s | 0 to 60 s | keep holes open between attack runs |
| `heal_per_s` | 0.08 | 0.01 to 1 | close holes sooner |
| `heal_cost` | 0.3 | 0 to 1 | make healing drain the side |

All values are tuned by the tests below. Saving either file changes the running game, ships in flight included.

| Damage type | Drains (`shield`) | Tears (`rip`) |
| --- | --- | --- |
| Plasma | 1.25 | 1.0 |
| Piercing | 0.6 | 2.0 |
| Piercing and explosive | 0.8 | 1.4 |
| Explosive | 1.0 | 0.6 |
| Flak | 0.7 | 0.3 |

Weapons multiply these with their own: ion cannons drain 4 times and tear 0.7 times, a lance tears 1.6 times.

## Data

```json
{ "shield": { "facings": 6, "strength": 300000, "recharge_per_s": 2000, "delay_s": 10, "per_m2": 2.5 } }
```

A stored patch is `{ship, side, q, r, at, normal, whole, quiet_s}`. Patches are kept in order, saved and compared like everything else, so replays agree.

## Commands

None of its own. `damage.repair` makes the whole net new.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/damage` | Energy per side |
| `shield.torn` | Ship, side and place, when a hole opens where there was none |
| `shield.down` | Ship and side, when its energy is gone |

## Performance

A patch is found by halving an ordered list, and healing runs ten times a second. A ship stores at most 6,000 patches. With 100 ships and 5,000 shots the whole weapon step takes 1.1 ms, as before.

## Tests

| Test | Setup | Result on 2026-12-22 |
| --- | --- | --- |
| One spot | 40 heavy bolts within 5 m on a Star Destroyer | 11 patches open; 13,125 energy drained; 26,197 hull lost |
| Spread | The same 40 over 900 m | 73,125 energy drained; 900 hull lost |
| Batteries | 60 bolts on one spot, then spread | 3 patches open and hull lost; spread, no hole |
| Fighter | One X-wing's rate of fire within 4 m | Open after 2.1 s; 2 patches 5 s later, 3 after 40 s |
| Afterwards | The same hole, left alone | Closed 11.7 s after the last shot |
| Energy | Hole of 6 heavy bolts, left alone | Closed in 14 s at full energy, 23 s at a fifth |
| Sides | One side under fire, another drained | Only the quiet side recharges |
| Saving | Save and load with holes | Same state |

## Build steps

1. [x] M2: Patches by area, holes, healing from the rim, waiting sections and sides, the net on screen.
2. M4: Generators: a lost dome weakens the patches on its sides; crews choose what to mend first.
3. M9: How holes act on stacked [void layers](void.md).

## Open questions

- Whether captains should turn a torn side away by themselves. Wait for the captain AI.

## Sources

- The idea is the user's (2026-12-22): a self-healing fabric whose strength follows from its area. The formulas and values are our own.
