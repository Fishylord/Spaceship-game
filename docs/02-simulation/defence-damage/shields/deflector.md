---
title: Deflector shields
area: 02-simulation/defence-damage
milestones: [M2, M4, M5]
depends_on: [02-simulation/weapons/projectiles.md, 02-simulation/ship-systems/power-and-heat.md]
status: draft
---

# Deflector shields

## Summary

A deflector is an energy bubble split into facings, each with its own pool that drains under fire and refills from the power bus. Crews move strength between facings. Slow craft can pass through, so fighters can attack from inside.

## Design

### Surface and facings

The surface is the hull's convex hull pushed out by a standoff (fighters 3 m, corvettes 15 m, capitals 40 m). Only an inward crossing counts. Fire from inside the surface, including the ship's own guns and any fighter that has slipped under, is not stopped.

Fighters have 2 facings (fore, aft). Ships of 150 m or more have 6: fore, aft, port, starboard, dorsal, ventral. The facing is picked from the hit point in ship space: the largest of `|x|/half_width`, `|y|/half_height`, `|z|/half_length`, with its sign.

### Absorb

```text
drain = damage + ion_shield_factor * ion           (factor 0.5)
taken = min(energy, drain)
energy -= taken
passed_share = 1 - taken / drain
```

**Leaks.** A facing does not leak evenly. It rips where fire lands, more easily when it is drained, and lets shots through there: [the shield as a net](shield-net.md) (D-031). At zero energy everything passes. Ion passes through holes the same way and reaches components.

### Sides and projectors

Built in M2. The strength of a side follows from its place and from the projectors that still work:

```text
side holds = strength × side × (without_projectors + boost of each working projector that covers it)
```

| Ship | Sides | Projectors |
| --- | --- | --- |
| Star Destroyer | Fore 1.2, aft 0.8 | 0.4 without any; two domes 0.3 each on all sides; one astern 0.25 on aft and ventral |
| Lunar | — | 0.2; two void generators 0.4 each |
| Sword | — | 0.2; one void generator 0.8 |
| CR90 | Fore 1.15 | 0.3; one 0.7 |
| Falcon | Fore 1.1 | 0.3; one for each half, 0.7 |
| X-wing | — | 0.3; one 0.7 |

A Star Destroyer's fore side holds 360,000. With one dome shot off every side falls to about 0.7 of that; the domes are glass and hard to miss. Power left by the reactors scales the recharge.

### Recharge and shifting

- The generator has one output in damage units per second (ISD 2,000/s), divided among facings below capacity by the distribution weights.
- A facing does not recharge for `delay_s` after a hit on it (fighters 10 s, corvettes 6 s, capitals 8 to 10 s). The other facings go on recharging. Ion hits add to the delay, capped at 5 s.
- **Shift** moves stored energy from the other facings into one, at a limited rate (ISD 1,000/s). It creates nothing, so shifting forward leaves the rear thin.
- Output scales with the power given to shields by [power allocation](../../ship-systems/power-and-heat.md): 0 to 150%, with heat cost above 100%.
- Presets: `balanced`, `fore`, `aft`, `port`, `starboard`, `dorsal`, `ventral`, and `auto` (weights follow incoming damage in the last 2 s).

This runs at 10 Hz. Absorption runs on each hit.

### Craft passing through

Compare the object's speed toward the surface, relative to the shielded ship:

- Below `pass_speed_mps` (150): it passes. Fighters and drones can ease inside.
- Above it: shots are absorbed normally. A craft collides: both the facing and the craft take `0.5 * m * v_n^2 / j_per_damage`, with the craft bounced back.

A fighter inside is between surface and hull, a 40 m gap on a capital ship. It can fire on turrets and domes directly, and the ship's guns usually cannot bear on it.

### Generator loss

Generators are components (a Star Destroyer has 2 domes). Each supplies an equal share of output and capacity.

- One lost: output halves, capacity halves. Stored energy above the new capacity decays over 5 s.
- All lost: facings decay to zero over 5 s.
- Ion-disabled: no recharge, stored energy holds.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Capacity and output | per ship | — | [master table](../README.md#master-strength-table) |
| `ion_shield_factor` | 0.5 | 0 to 2 | tuned |
| `pass_speed_mps` | 150 | 50 to 300 | tuned |
| Standoff | 3 / 15 / 40 m | 1 to 100 m | estimate |
| Collapse decay | 5 s | 1 to 20 s | tuned |

## Data

```cpp
struct ShieldFacing { float energy, capacity, delay_left_s, weight; u8 side; };
```

```json
{
  "deflector": { "facings": 6, "capacity": 300000, "output_per_s": 2000,
    "shift_per_s": 1000, "standoff_m": 40, "generators": ["dome_port", "dome_stbd"] }
}
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `shield.set_distribution` | `ship`, `preset` or `weights` | Sets how output is divided |
| `shield.shift` | `ship`, `to_facing`, `amount` | Moves stored energy |
| `shield.set_enabled` | `ship`, `on` | Raises or drops all deflectors |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/shields` | Energy, capacity, delay per facing; output |
| `shield.hit` | Ship, facing, point, damage absorbed, tick |
| `shield.facing_collapsed`, `shield.facing_restored` | Ship, facing |
| `shield.generator_lost` | Ship, generator |

## Performance

Scene R4: absorption is constant time per hit; recharge over about 700 facings at 10 Hz. Under 0.01 ms. The surface test adds one convex shape per ship to the narrow phase.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Drain | 100 bolts of 150 on a full 300,000 facing, no recharge | 285,000 left, nothing passes |
| Shift conserves | Shift for 10 s | Total stored energy unchanged |
| Fly under | Fighter enters at 100 m/s and fires | No shield event, hull hit |
| Ram | Fighter enters at 300 m/s | Bounced, both damaged |
| One dome lost | Destroy `dome_port` | Capacity halves within 5 s |

## Build steps

1. [x] M2: Facings, absorb, recharge, stronger and weaker sides, projectors.
2. M4: Distribution, shift.
3. M5: Capital surface, pass-through craft.

## Open questions

- Is a 40 m gap wide enough to fly in comfortably? Check at M5 with a player at the stick.

## Sources

- Design is own; the facing and power-shifting idea follows Star Wars flight games, from memory.
