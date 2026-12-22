---
title: Void shields
area: 02-simulation/defence-damage
milestones: [M9]
depends_on: [02-simulation/defence-damage/shields/deflector.md]
status: draft
---

# Void shields

## Summary

Void shields are stacked layers around the whole ship with no facings. The outermost layer absorbs everything until it collapses, later re-raises, and is beaten by fire that outruns its ability to shed energy. Slow things pass straight through.

## Design

### Layers

A ship has `n` layers (Lunar: 4, two from each of its 2 generators), each with capacity `C`. Losing one of several generators drops that generator's layers only. The surface is one bubble at 150 m standoff. Layers have no separate radius.

```text
layer = outermost raised layer
drain = damage + 0.5 * ion
if drain < layer.charge:  layer.charge -= drain;  nothing passes
else:                     layer collapses;        nothing passes
```

**The collapsing hit is eaten whole.** A 40,000 torpedo warhead against a layer holding 10 charge is still stopped. Many small hits and one huge hit therefore cost the attacker differently: to strip 4 layers you need 4 separate collapses, and the best tool is heavy sustained fire followed by the big weapon. Beams arrive as one packet per tick, so a lance can take a layer and carry on into the next.

### Dissipation and overload

The outermost raised layer sheds `diss` per second (300), back up to `C`. Fire below that rate never collapses it. One light turbolaser (100 per second) can never break a void shield; three can, slowly. Combined fire is the way through:

```text
time to collapse one layer = C / (incoming_rate - diss)
ISD on a Lunar, about 9,150 per second:  50,000 / 8,850 = 5.6 s
```

### Re-raising

The generator raises one collapsed layer at a time, innermost collapsed first, each taking `raise_s` (30 s) from the moment it starts, at full capacity. It works while under fire. So a generator adds at most 50,000 / 30 = 1,670 per second of absorption after the first strip, and a fleet that keeps up fire holds the ship bare.

Crews can **vent**: drop all layers on purpose and raise them again in half the time each.

### Slow objects

Anything whose speed toward the surface, relative to the ship, is below `pass_speed_mps` (350) passes: capital torpedoes (300 m/s), fighters, boarding craft, debris, other ships. Shots and proton torpedoes are faster and are stopped. A ship ramming below the threshold goes through both sets of shields and meets the hull.

This makes capital torpedoes and bombers the answer to void shields, and point defence and escorts the answer to those. It matches the tabletop game, where ordnance ignores shields.

The captain AI reads layer charge through sensors only as raised or collapsed, not as a number, and times torpedo salvos and lance burns for the gap after a collapse. Ships in close formation keep separate shields: bubbles do not merge or stack.

### Ion, generator damage and loss

- Ion drains at half value and pauses dissipation for 1 s.
- The generator is a component. Degraded (below 75% health): `raise_s` and `diss` scale with health. Ion-disabled: no dissipation or re-raise; raised layers stay.
- Destroyed: that generator's layers collapse at once, and there is a 30% chance, from the generator's random stream, of an internal explosion worth 5% of hull structure.

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Layers, capacity | 4 × 50,000 | 1 to 12 | tuned, see [master table](../README.md#master-strength-table) |
| Dissipation | 300 per second | 0 to 2,000 | tuned |
| `raise_s` | 30 s | 10 to 120 s | tuned |
| `pass_speed_mps` | 350 | 100 to 600 | tuned |
| Standoff | 150 m | 50 to 500 m | estimate |

The Battlefleet Gothic tabletop gives a Lunar 2 shields (from memory). The layer count here is tuned for time to kill, and four smaller layers read better on screen than two.

## Data

```cpp
struct VoidShield { StaticVector<float, 12> charge; float capacity, diss_per_s,
                    raise_s, raise_timer_s; u32 generator; };
```

```json
{
  "void_shield": { "layers": 4, "capacity": 50000, "dissipation_per_s": 300,
    "raise_s": 30, "standoff_m": 150, "generator": "void_gen" }
}
```

## Commands

| Command | Arguments | Effect |
| --- | --- | --- |
| `shield.vent_voids` | `ship` | Drops and re-raises all layers faster |
| `shield.set_voids` | `ship`, `on` | Raises or lowers void shields |

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/shields/voids` | Charge per layer, raise timer |
| `shield.layer_collapsed` | Ship, layer, attacker, tick |
| `shield.layer_raised` | Ship, layer |

## Performance

Scene R4: 2 Lunar cruisers, constant time per hit. Under 0.01 ms.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Eaten hit | Layer at 10 charge, 40,000 hit | Layer collapses, hull unchanged |
| Under dissipation | 290 per second for 10 min | No collapse |
| Overload time | 9,150 per second on one layer | Collapse at 5.6 s ± 0.2 |
| Slow pass | Torpedo at 300 m/s | No shield event |
| Raise order | All stripped, no fire | One layer back every 30 s |

## Build steps

1. M9: Layers, absorb, dissipation, re-raise, events.
2. M9: Pass-through, generator damage, venting.
3. M9: Retune against the time-to-kill scenarios.

## Sources

- Design is own. That tabletop ordnance ignores shields was seen only in a search excerpt; no source page could be opened.
