---
title: Component damage
area: 02-simulation/defence-damage
milestones: [M3, M4, M5]
depends_on: [02-simulation/defence-damage/armour-and-penetration.md, 02-simulation/ship-systems/power-and-heat.md]
status: draft
---

# Component damage

## Summary

Every engine, gun, reactor, generator, magazine and bridge is a box inside the hull with its own health. Penetrating hits walk a ray through those boxes, and losing some parts sets off further damage.

## Design

### Components and states

A component is an oriented box (or a few) in ship space, with maximum health, a type and links (power, ammunition, control).

| State | Health | Effect |
| --- | --- | --- |
| Working | ≥ 75% | Full output |
| Degraded | 25 to 75% | Output = health share |
| Offline | above 0, below 25% | No output; repairable |
| Destroyed | 0 | No output; not repairable in battle |

An [ion load](../weapons/beams-and-ion.md) can also disable a part without changing health.

"Output" means thrust for an engine, rate of fire and traverse for a gun, power for a reactor, recharge for a generator, track quality for a sensor. Owning systems read the state; this document only sets it.

### The internal ray

```text
budget = inside damage * deposit         (from armour)
structure -= budget + surface            hull and section structure always take this
collect component boxes crossed within depth_m, sorted by distance, then by id
for each:
    taken = min(budget, component.health)
    component.health -= taken
    budget -= taken
    stop when budget = 0
```

Structure and components are damaged by the same hit on purpose: structure measures how much ship is left, components decide what still works. Boxes are held in a small bounding tree per ship (a Star Destroyer has about 300).

A warhead damages every box inside its sphere, shared by `overlap × (1 - distance/radius)`, weights summing to 1.

### Chain effects

All are queued and resolved in the same damage step, in component id order, at most 4 levels deep per tick; the rest run next tick. Randomness uses the component's own stream.

| Trigger | Effect |
| --- | --- |
| Reactor destroyed by a hit that overkills it by over half its health | 50% chance of explosion: sphere damage = 30% of hull structure, plus seam damage. Otherwise shutdown |
| Magazine hit to below 25% | Chance = damage share of detonating: energy = rounds left × shot damage × 0.2 |
| Fuel tank destroyed | Fire |
| Turret destroyed | 20% chance to throw its housing clear as debris; feed to magazine may burn |
| Power conduit destroyed | Parts beyond it lose power until rerouted |
| Bridge destroyed | See below |

### Fires

A compartment with fire has an intensity 0 to 1. Each second it deals `10 × intensity` to components in it and, at intensity over 0.5, has a 5% chance to spread to a linked compartment. It falls through damage control (from [crew and repair](../ship-systems/crew-and-repair.md)) and dies at once if the compartment is opened to space or sealed and vented. Fires run at 10 Hz.

### Bridge loss

The ship keeps flying its current order. For 10 s no new ship orders are accepted and gunnery settling restarts. Then secondary control takes over if it exists: reaction delay +50%, no fleet command role. Without it, the ship is `none` controlled for helm, and turrets fight on local control. A player's direct control of a mount is not affected. This feeds the [control model](../../00-foundation/architecture.md#who-is-in-control).

### Repair hook

Each component exposes `health`, `repair_cap` and `state`. Crew systems call one function, `repair(component, amount)`, which cannot raise health above `repair_cap`. Each time a part goes offline its cap falls to 75%. Destroyed parts stay at zero. Who repairs what, and how fast, belongs to [crew and repair](../ship-systems/crew-and-repair.md).

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| State thresholds | 75% / 25% | — | tuned |
| Reactor explosion chance / share | 0.5 / 30% | 0 to 1 / 5 to 60% | tuned |
| Magazine energy share | 0.2 | 0 to 1 | tuned |
| Fire damage | 10 per second per unit intensity | 1 to 100 | tuned |
| Bridge blackout | 10 s | 2 to 30 s | tuned |
| Component health | per ship | — | [master table](README.md#master-strength-table) |

## Data

```cpp
struct ComponentHealth { float hp, hp_max, repair_cap, ion_load; u8 type, flags; u16 compartment; };
```

```json
{ "id": "reactor_main", "type": "reactor", "hp": 60000,
  "box": { "at": { "right_m": 0, "up_m": -20, "fwd_m": -200 }, "size_m": [90, 90, 120] },
  "feeds": ["engine_1", "bus_main"], "compartment": "eng_core" }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `damage.set_component` | `ship`, `component`, `health_frac` | Sets health (tests, scenarios) |
| `damage.apply` | `ship`, `component`, `amount` | Deals damage directly |
| `damage.repair` | `ship`, `component`, `amount` | Repairs within the cap |
| `damage.ignite` | `ship`, `compartment`, `intensity` | Starts a fire |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/components` | Health, state, ion load, links |
| `damage.component_degraded`, `damage.component_offline`, `damage.component_destroyed` | Ship, component, type, cause, attacker |
| `damage.reactor_exploded`, `damage.magazine_exploded`, `damage.fire_started`, `damage.bridge_lost` | Ship, component |

Every chain event carries the id of the event that caused it, so "why did this ship explode" can be traced.

## Performance

Scene R4: under 0.15 ms per tick: per-ship box tree, ships processed in parallel, hits for one ship applied in order.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Engine loss | Destroy one of four X-wing engines at full throttle | Ship begins to yaw or pitch |
| Ray order | Shot through two stacked boxes | Front box takes damage first; remainder reaches the second |
| Chain trace | Force a magazine explosion | Event chain leads back to the first hit |
| All parts | Destroy each component on the CR90 in turn | Each has its listed effect, no crash |
| Determinism | 100 seeded reactor kills, run twice | Identical outcomes |

## Build steps

1. M3: Fighter components, ray, states, events.
2. M4: Corvette parts, warheads, magazines, fires, bridge, repair hook.
3. M5: Box trees, reactor explosions, capital-ship scale.

## Sources

- Design is own. The approach resembles Nebulous: Fleet Command, seen only as a search excerpt (its wiki refused automated access).
