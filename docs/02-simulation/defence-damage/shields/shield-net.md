---
title: The shield as a net
area: 02-simulation/defence-damage
milestones: [M2, M4, M9]
depends_on: [02-simulation/defence-damage/shields/deflector.md, 02-simulation/weapons/projectiles.md]
status: draft
---

# The shield as a net

## Summary

A shield is a net, not one pool of health. Every hit takes energy from its side of the shield **and** strains the net where it lands. Fire that stays on one spot rips a hole there, and later shots fly through it to the armour while the rest of the shield still stands. Left alone, a tear heals. Fire spread over the ship drains more energy but rips less. All values are in `data/weapons.json` under `shield_net` and change the running game when saved.

## Design

### Two things happen per hit

```text
amount   = damage of the hit (pierce + blast + heat)
leak     = share that flies through a hole at this spot            0 in a whole net, 1 in the middle of an open one
drain    = amount × (1 − leak) × shield factor of the weapon       taken from the energy of that side
passes   = leak, and everything once the energy of that side is gone
```

The energy is counted per side as in [deflectors](deflector.md): six sides on a Star Destroyer, two on an X-wing, one on Imperial ships until [void layers](void.md) are built.

### Strain

Strain says how badly one spot is torn. 0 is whole, above 1 it is ripped, and at `open_strain` its middle is fully open.

```text
hold     = hold × strength^hold_power × (weak_hold + (1 − weak_hold) × energy left)
strain  += (drain + edge_rip × amount × leak × shield factor) × rip / hold
```

- `strength` is the full energy of one side. The power below 1 means a shield ten times as strong holds 4.7 times as much on one spot, so great ships can be opened by great guns.
- A drained net is weaker: with no energy left it holds 35% of what it held when full.
- What flies through a hole frays its edge, at a third of the effect.
- `rip` comes from the damage type times the weapon. Piercing shells tear well and drain badly; flak and explosives do the opposite.
- A hit straining less than `start_strain` leaves no mark. That keeps fighters from scratching open a Star Destroyer, while its own small batteries can do it to another.

### Holes

```text
radius   = hole_m × ship radius^hole_power × √strain
opening  = smooth step from 0 at strain 1 to 1 at open_strain
leak     = opening × (1 inside 65% of the radius, falling to 0 at its edge)
```

A hit inside an existing tear adds to it, and the tear creeps towards where the fire lands. A hit elsewhere starts a new one. A ship keeps up to 40; the faintest makes room.

| Shield, one side | Hold, full | Hole at strain 1 | At 2.5 | At 9 |
| --- | --- | --- | --- | --- |
| X-wing, 80 | 40 | 2 m | 3 m | 6 m |
| CR90, 8,000 | 866 | 9 m | 14 m | 26 m |
| Lunar cruiser, 200,000 | 7,480 | 82 m | 129 m | 244 m |
| Star Destroyer, 300,000 | 9,815 | 43 m | 69 m | 130 m |

### Healing

After `heal_wait_s` without a hit on that spot:

```text
strain  −= heal_per_s × √strain × (1 − 0.7 × shield heat) × √(energy left) per second
energy  −= strain healed × hold when full × heal_cost
```

A wide tear closes from its edge inwards, so it takes longer than a small one, but not in proportion. Plasma that heats the shield slows healing, a drained side heals slowly, and mending costs the energy that would otherwise stop shots. A tear on a side with no energy is forgotten after 5 s, since no net is left there.

### What this does to tactics

- **Few heavy guns on one spot** open a way to a chosen part: a reactor, a bridge, a turret.
- **Many guns over the whole ship** bring down the energy sooner, and with it every hold.
- **Turning the ship** moves the fire to fresh net and gives the torn spot time to heal.
- **Locking** ([fire control](../../weapons/turrets/fire-control.md)) keeps shots on one place, so it is worth more than its hits alone.

![a torn net on a cruiser](../../../images/shield-net/2026-12-22%20torn%20net.png)

*2026-12-22: a Star Destroyer keeps firing at one spot of a Lunar cruiser. The shield stands at 88%, yet 7 turrets behind the hole are gone.*

## Parameters

| Name | Starting value | Range | Raise it to |
| --- | --- | --- | --- |
| `hold` | 2.1 | 0.5 to 10 | make every shield harder to rip |
| `hold_power` | 0.67 | 0.4 to 1 | favour strong shields over weak ones |
| `weak_hold` | 0.35 | 0.05 to 1 | make drained shields rip less easily |
| `hole_m`, `hole_power` | 0.5, 0.65 | 0.1 to 2, 0.3 to 1 | make holes wider, so aiming matters less |
| `open_strain` | 2.5 | 1.1 to 6 | need more hits between the first rip and a full opening |
| `most_strain` | 16 | 4 to 50 | allow wider holes that take longer to heal |
| `edge_rip` | 0.35 | 0 to 1 | let a hole grow while shots fly through |
| `start_strain` | 0.002 | 0 to 0.05 | make weak guns useless against strong nets |
| `heal_per_s` | 0.12 | 0.01 to 1 | close tears sooner |
| `heal_wait_s` | 0.6 s | 0 to 5 s | reward steady fire over slow salvos |
| `heal_cost` | 0.3 | 0 to 1 | make healing drain the shield |

All values are tuned by the tests below.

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
{ "shield_net": { "hold": 2.1, "hold_power": 0.67, "weak_hold": 0.35, "open_strain": 2.5, "heal_per_s": 0.12, "heal_wait_s": 0.6 } }
```

A tear is `{ship, at, normal, strain, quiet_s}` in the simulated world. It is saved, copied and compared like everything else, so replays agree.

## Commands

None of its own. `damage.repair` closes all tears of a ship.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/<id>/damage` | Energy per side |
| `shield.torn` | Ship, side and place, when a tear opens |
| `shield.down` | Ship and side, when its energy is gone |

## Performance

One pass over a ship's tears per hit, at most 40. With no tears it costs nothing. On the card a tear is one square with a drawn net, about 0.01 ms each.

## Tests

| Test | Setup | Result on 2026-12-22 |
| --- | --- | --- |
| One spot | 40 heavy bolts within 5 m on a Star Destroyer | Strain 4.1; 13,620 energy drained; 25,756 hull lost |
| Spread | The same 40 over 900 m | 73,705 energy drained; no hull lost |
| Small guns | 300 battery bolts on one spot, then spread | Strain 2.6 and hull lost; spread, strain 0.03 and none |
| Fighters | 40 X-wing bolts on one spot | Nothing gets through |
| Healing | One tear left alone | Closed in 28 s with full energy, 64 s at a fifth |
| Saving | Save and load with tears | Same state |

## Build steps

1. [x] M2: Strain, holes, healing, values in the data file, the torn net on screen.
2. M4: Generators: a lost dome weakens the hold on its sides; crews choose what to mend first.
3. M9: How tears act on stacked [void layers](void.md).

## Open questions

- Whether captains should turn a torn side away by themselves. Wait for the captain AI.

## Sources

- The idea is the user's (2026-12-22): a net that rips where it is hit and heals. The formulas and values are our own.
