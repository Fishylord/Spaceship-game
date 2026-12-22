---
title: Component damage
area: 02-simulation/defence-damage
milestones: [M2, M3, M4, M5]
depends_on: [02-simulation/defence-damage/ship-structure.md, 02-simulation/defence-damage/armour-and-penetration.md, 02-simulation/ship-systems/power-and-heat.md]
status: draft
---

# Component damage

## Summary

Every engine, gun, reactor, generator, magazine and bridge is a box inside one [zone](ship-structure.md) of the hull, and most are made of a few parts that fail separately. Penetrating hits walk a ray through zones, components and parts, and losing some of them sets off further damage.

## Design

### Components and states

A component is an oriented box (or a few) in ship space, with maximum health, a class and links (power, ammunition, control). Its health is the sum of its [parts](ship-structure.md#parts), and the parts decide what it can still do. The state is a summary for the HUD, AI and crew:

| State | When | Effect |
| --- | --- | --- |
| Working | Every part at 75% or more | Full output |
| Degraded | Any part below 75% | Each damaged part takes away its own ability, in proportion |
| Offline | An essential part at zero, or its zone is gutted or without power | No output; repairable |
| Destroyed | All parts at zero | No output; not repairable in battle |

An [ion load](../weapons/beams-and-ion.md) can also disable a part without changing health.

"Output" means thrust for an engine, rate of fire and traverse for a gun, power for a reactor, recharge for a generator, track quality for a sensor. Owning systems read the state; this document only sets it.

### The internal ray

```text
budget = inside damage * deposit                       (from armour)
zones  = zones crossed within depth_m, in order
for each zone:
    share = budget * (path in this zone / depth_m)
    zone.structure -= share + surface (first zone only)
    a gutted zone passes 80% of what it could not take to the next zone
collect part boxes crossed within depth_m, sorted by distance, then by component and part id
for each:
    taken = min(budget, part.health)
    part.health -= taken
    budget -= taken
    stop when budget = 0
```

Structure and components are damaged by the same hit on purpose: zones measure how much ship is left, components and parts decide what still works. Component boxes are held in a small bounding tree per zone (a Star Destroyer has about 300 components); parts are only tested once their component is hit.

A warhead damages every zone and every part inside its sphere, shared by `overlap × (1 - distance/radius)`, weights summing to 1.

### Chain effects

All are queued and resolved in the same damage step, in component id order, at most 4 levels deep per tick; the rest run next tick. Randomness uses the component's own stream.

| Trigger | Effect |
| --- | --- |
| Reactor core destroyed with its containment part already at zero, or by a hit that overkills it by over half its health | 50% chance of explosion: sphere damage = 30% of hull structure, joints included. Otherwise shutdown |
| Magazine hit to below 25% | Chance = damage share of detonating: energy = rounds left × shot damage × 0.2 |
| Fuel tank destroyed | Fire |
| Turret destroyed | 20% chance to throw its housing clear as debris; feed to magazine may burn |
| Power conduit destroyed, or a zone on the power route gutted | Components beyond it lose power until [rerouted](ship-structure.md#how-power-crew-and-fire-use-zones) |
| Bridge destroyed | See below |

### Fires

A zone on fire has an intensity 0 to 1. Each second it deals `10 × intensity` to components in it and, at intensity over 0.5, has a 5% chance to spread across one of its joints, in any direction, larger faces being likelier. It falls through damage control (from [crew and repair](../ship-systems/crew-and-repair.md)) and dies at once if the zone is breached or sealed and vented. Fires run at 10 Hz.

### Bridge loss

The ship keeps flying its current order. For 10 s no new ship orders are accepted and gunnery settling restarts. Then secondary control takes over if it exists: reaction delay +50%, no fleet command role. Without it, the ship is `none` controlled for helm, and turrets fight on local control. A player's direct control of a mount is not affected. This feeds the [control model](../../00-foundation/architecture.md#who-is-in-control).

### Repair hook

Each component exposes `health`, `repair_cap` and `state`. Crew systems call one function, `repair(component, amount)`, which fixes essential parts first and cannot raise health above `repair_cap`. Each time a part goes offline its cap falls to 75%. Destroyed parts stay at zero. Who repairs what, and how fast, belongs to [crew and repair](../ship-systems/crew-and-repair.md).

### Built so far

M2 has *modules*: machines inside a zone, listed in `layout.json`. They are hurt with their zone (60% of its share) and by explosions near them.

| Kind | While it works | Lost |
| --- | --- | --- |
| Shield projector | Adds `boost` to the strength of the sides it covers | Those sides hold less, at once |
| Reactor | Full power | Power falls to 35% without any: slower reload and shield recharge. Explodes 3 s later |
| Magazine | — | Explodes 3 s later |
| Bridge | Fire adjustment | None: turrets aim without the computer |

An explosion guts its own zone first and shares the rest among those in reach, the nearest taking most. `explodes` is its size as a share of the whole hull: 0.3 for the main reactor of a Star Destroyer, 0.8 for a TIE fighter. Losing the main reactor costs a Star Destroyer a quarter of its hull and the reactor bulb.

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
struct ComponentHealth { float repair_cap, ion_load; u8 state, flags; u16 zone, cls; u32 first_part; };  // health is in the parts
```

```json
{ "id": "reactor_main", "class": "reactor", "hp": 60000,
  "box": { "at": { "right_m": 0, "up_m": -20, "fwd_m": -200 }, "size_m": [90, 90, 120] },
  "feeds": ["engine_1", "bus_main"] }
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `damage.destroy_module` | `ship`, `module` | Destroys a machine (built) |
| `damage.set_component` | `ship`, `component`, `health_frac` | Sets health (tests, scenarios) |
| `damage.apply` | `ship`, `component`, `amount` | Deals damage directly |
| `damage.repair` | `ship`, `component`, `amount` | Repairs within the cap |
| `damage.ignite` | `ship`, `zone`, `intensity` | Starts a fire |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `module.destroyed`, `module.exploded` | Ship, module (built) |
| `/ships/<id>/damage` | Health and fuse of each module, power, whether it is blind (built) |
| `/ships/<id>/components` | Health, state, zone, parts, ion load, links |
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
| Part first | Shot into the nozzle of an engine from behind | Nozzle fails before the core; the engine still pushes but cannot steer |
| Chain trace | Force a magazine explosion | Event chain leads back to the first hit |
| All parts | Destroy each component on the CR90 in turn | Each has its listed effect, no crash |
| Determinism | 100 seeded reactor kills, run twice | Identical outcomes |

## Build steps

1. [x] M2: Projectors, reactors, magazines and bridges on all eight ships.
2. M3: Fighter components, ray, states, events.
3. M4: Corvette components, warheads, magazines, fires, bridge, repair hook.
4. M5: Box trees, reactor explosions, capital-ship scale.

## Sources

- Design is own. The approach resembles Nebulous: Fleet Command, seen only as a search excerpt (its wiki refused automated access).
