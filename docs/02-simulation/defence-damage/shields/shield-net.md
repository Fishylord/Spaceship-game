---
title: The shield as a net
area: 02-simulation/defence-damage
milestones: [M2, M4, M9]
depends_on: [02-simulation/defence-damage/shields/deflector.md, 02-simulation/weapons/projectiles.md]
status: draft
---

# The shield as a net

## Summary

A shield is a self-healing cloth over the hull, made of six-sided patches. Each patch holds only as much as its area is worth: **strength per square metre**, set per ship. Fire on one spot wears its patch through, and shots then fly through the hole to the armour while the rest of the shield still stands. A broken patch stops nothing until it has grown back to 20%. It grows all the time, also under fire, and faster the more of its neighbours hold. So holes close from the rim, and fire that keeps breaking the rim keeps them open. A ship may have several nets one over the other: a shot breaks one of them, and each heals by itself.

## Design

### Two stores

| Store | Where | Runs out | Comes back |
| --- | --- | --- | --- |
| Energy | One pool per side ([deflector](deflector.md)): six sides on a Star Destroyer, two on an X-wing, one on Imperial ships until [void layers](void.md) exist | The whole side is down | `recharge_per_s`, shared by the sides that have not been hit for `delay_s` |
| Patches | A honeycomb on the hull | A hole, there only | Regrows from its neighbours, at any time |

Every hit takes from both. Wide fire empties the energy; aimed fire opens holes.

### The honeycomb

```text
patch width  = cell_m × ship radius^cell_power
patch holds  = per_m2 × patch area × (weak_hold + (1 − weak_hold) × energy left of its side)
```

`per_m2` is in each ship's `layout.json`, so every ship can be balanced on its own.

| Ship | Patch | Area | Holds, full energy |
| --- | --- | --- | --- |
| X-wing | 0.33 m | 0.09 m² | 0.23 |
| Millennium Falcon | 0.50 m | 0.23 m² | 0.57 |
| CR90 | 0.97 m | 0.84 m² | 2.1 |
| Sword | 3.1 m | 8.9 m² | 22 |
| Star Destroyer | 3.5 m | 10.5 m² | 26 |
| Lunar | 5.6 m | 28 m² | 69 |

The honeycomb is laid on the hull from six directions, and a line to the hull finds where each patch lies. Its place is fixed to the ship: the same spot always has the same patch, so a hole never shifts or turns. Where a shot lands decides the direction: patches that are already worn nearby claim it, otherwise the hull around the spot does. Only worn patches are stored.

Patches have a tenth of the area they first had, which makes them about a third as wide. `cell_m` 0.035 would make them a tenth as wide, with ten times as many to work out.

### A hit

```text
load  = damage × rip                                  carried by the net
drain = damage × share held × shield factor           taken from the energy
```

The patch that is hit carries 60% of the load and its six neighbours the rest (`share`). A patch holds only what is left of it, never more: at half strength it stops half of what a whole one does. What it cannot hold goes outwards ring by ring until the load is used up. Where a ring is already open, that part of the shot flies on to the armour. So a small bolt wears one patch down, and one heavy bolt punches a hole whose **area is its load over the strength per area**.

A shot through a hole loads the patches at its rim when it passes close to them: `edge_rip` of its load, falling to nothing at `edge_reach` patch widths from the border. Fire through the middle leaves the hole as it is. Scattered fire widens it slowly.

### Layers

`layers` in the ship file says how many nets lie one over the other. All ships have one, the [Mon Calamari cruiser](../../../05-content/ships/star-wars/mon-calamari-cruiser.md) has three.

- Each layer has its own patches with `per_m2` each. They wear, break and grow back without regard to the others.
- All layers of a side draw on the same energy. When it is gone, all of them are down.
- A shot breaks **one** layer. However large the hole it makes, the next layer behind is still whole. Through a hole that is there already, it flies on to the next.
- `layers` of a weapon is how many it can break with one hit, each with its full load. It is 1 for every gun. Torpedoes and missiles get more: they are few and reload slowly or not at all.
- Only what the last layer lets through reaches the hull.

So a layered shield does not mind single big hits. It falls to steady fire on one spot, which must be faster than the outer layer heals.

### Broken, forming, whole

| State | Whole | Stops shots |
| --- | --- | --- |
| Whole or worn | above 0 | As much as is left of it |
| Broken | 0 | Nothing |
| Forming | growing, below `form_at` (20%) | Nothing, and shots do not harm it |

This is the buffer that keeps a patch at 1% from stopping a full shot again and again. When it does come back it holds a fifth of a whole one: 6.5 instead of 26 on a Star Destroyer.

### Growing back

```text
rate = heal_per_s × (neighbours that hold / 6)^heal_join
       × (1 − 0.7 × shield heat) × √(energy left of the side)
energy −= part healed × patch holds × heal_cost
```

| Neighbours that hold | 0 | 1 | 2 | 3 | 4 | 5 |
| --- | --- | --- | --- | --- | --- | --- |
| Growth in % a second | 0.1 | 0.7 | 1.9 | 3.5 | 5.4 | 7.6 |

Nothing waits for quiet. A patch at the rim, with three or four neighbours, is first; one in the middle of a wide hole barely grows until the rim reaches it. With no energy left on a side nothing grows, and holes are still there when the energy comes back.

### On screen

Worn patches show as blue six-sided cells. Broken ones are empty, and while they form again thin threads creep in from their corners. Rims round a hole are frayed and glow while hot. Outer layers lie a little further off the hull and are greener, the innermost is blue.

![patches growing back](../../../images/shield-net/2026-12-22%20small%20patches%20growing%20back.png)

*2026-12-22: a Star Destroyer's net four seconds after a barrage. Threads mark patches that do not stop anything yet.*

## Parameters

Per ship, under `shield` in `layout.json`:

| Name | Starting value | Range | Raise it to |
| --- | --- | --- | --- |
| `per_m2` | 2.5; Mon Calamari 2 | 0.1 to 100 | make holes harder to open and smaller, in every layer |
| `layers` | 1; Mon Calamari 3 | 1 to 8 | make big hits stop at the first net |
| `strength` | per ship | — | make a side last longer against wide fire |
| `delay_s` | 6 to 10 s | 0 to 60 | keep a side from recharging under fire |
| `recharge_per_s` | per ship | — | bring energy back sooner |

For all ships, under `shield_net` in `data/weapons.json`:

| Name | Starting value | Range | Raise it to |
| --- | --- | --- | --- |
| `cell_m`, `cell_power` | 0.11, 0.5 | 0.02 to 2, 0 to 1 | get bigger patches |
| `weak_hold` | 0.35 | 0.05 to 1 | keep drained sides firm |
| `share` | 0.4 | 0 to 0.9 | spread hits, so holes open later but wider |
| `form_at` | 0.2 | 0 to 1 | keep broken patches open longer, and make them stronger when they return |
| `edge_rip`, `edge_reach` | 0.35, 0.35 | 0 to 1 | make holes widen faster under fire |
| `heal_per_s` | 0.1 | 0.01 to 1 | close holes sooner |
| `heal_join` | 1.5 | 0 to 4 | favour patches with many neighbours |
| `heal_cost` | 0.3 | 0 to 1 | make healing drain the side |

All values are tuned by the tests below. Saving either file changes the running game, ships in flight included.

| Damage type | Drains (`shield`) | Tears (`rip`) |
| --- | --- | --- |
| Plasma | 1.25 | 1.0 |
| Piercing | 0.6 | 2.0 |
| Piercing and explosive | 0.8 | 1.4 |
| Explosive | 1.0 | 0.6 |
| Flak | 0.7 | 0.3 |

Weapons multiply these with their own `shield` and `rip`, and `layers` (1) says how many nets one hit breaks: ion cannons drain 4 times and tear 0.7 times, a lance tears 1.6 times.

## Data

```json
{ "shield": { "facings": 6, "strength": 300000, "recharge_per_s": 2000, "delay_s": 10, "per_m2": 2.5 } }
```

A stored patch is `{ship, side, q, r, layer, at, normal, whole, solid}`. Patches are kept in order, saved and compared like everything else, so replays agree.

## Commands

None of its own. `damage.repair` makes the whole net new.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/damage` | Energy per side; worn patches and holes in each layer |
| `shield.torn` | Ship, side, layer and place, when a hole opens where there was none |
| `shield.down` | Ship and side, when its energy is gone |

## Performance

A patch is found through a hash table, and healing runs ten times a second. At most 60,000 patches are stored. With 100 ships and 5,000 shots the whole weapon step takes 1.2 ms a tick, as before with a tenth of the patches.

## Tests

| Test | Setup | Result on 2026-12-22 |
| --- | --- | --- |
| One spot | 40 heavy bolts within 5 m on a Star Destroyer | 66 patches open; 1,905 energy drained; 27,006 hull lost |
| Spread | The same 40 over 900 m | 70,692 energy drained; 2,452 hull lost |
| Batteries | 60 bolts on one spot, then spread | 4 patches open and 351 hull lost; spread, 0.5 |
| Fighter | One X-wing's rate of fire within 4 m | Open after 0.5 s; 6 patches on average after 5 s and after 40 s, never below 3 |
| Afterwards | The same hole, left alone | Closed 1.9 s after the last shot |
| Energy | Hole of 6 heavy bolts, left alone | Closed in 26 s at full energy, 58 s at a fifth |
| Buffer | A bolt of 350 on a patch that has just formed | Stops 6.5; a whole patch stops 26 |
| Sides | One side under fire, another drained | Only the quiet side recharges |
| Saving | Save and load with holes | Same state |
| Layers | One heavy bolt, two, and one that breaks three layers, on three layers | 66 patches open in the outer net only; in two of them; in all three. Nothing reaches the hull |
| Six bolts on one spot | One layer, then three | 4,500 hull lost; 2,700 |

## Build steps

1. [x] M2: Patches by area, holes, healing from the rim, the 20% buffer, the net on screen.
2. M4: Crews choose what to mend first.
3. M9: How holes act on stacked [void layers](void.md).

## Open questions

- How many layers a torpedo should break: decide when they fly. Captains turn a torn side away since 2026-12-23 ([battle pilots](../../../04-control/ai/battle-pilots.md)).

## Sources

- The idea is the user's (2026-12-22): a self-healing fabric whose strength follows from its area, that heals from connected patches and must grow to a share before it stops shots again. The formulas and values are our own.
