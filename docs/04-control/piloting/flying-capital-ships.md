---
title: Flying capital ships
area: 04-control/piloting
milestones: [M4, M5, M6]
depends_on: [04-control/piloting/input-and-bindings.md, 02-simulation/flight/flight-computer.md, 02-simulation/weapons/turrets/fire-control.md, 02-simulation/defence-damage/component-damage.md]
status: draft
---

## Summary

A capital ship is commanded from the bridge, not steered with a stick: the player orders heading, roll and speed, and the flight computer carries them out over many seconds. Interest comes from deciding early, with the future shown on screen, and from managing guns, shields and damage meanwhile.

## Design

### Helm orders

Orders are setpoints that persist: **heading** (a direction), **roll** (which way is up) and **speed** (a telegraph: back, stop, quarter, half, three quarters, full, flank). Each shows as a ghost ship at the point it will be reached, with a countdown. A Star Destroyer at 1.5°/s with 12 s to reach that rate needs about 72 s to turn 90° (12 s ramp up, 48 s at rate, 12 s ramp down), so the ghost matters.

`RMB` sets heading toward a point. Keys nudge 5° (heading) and 15° (roll). Translation keys move without turning, at 25% of forward acceleration.

### Helpers

Each helper is a helm order the player can cancel by giving another.

| Helper | What it does |
| --- | --- |
| Broadside (`B`) | Turns so the target lies on the side with the best score, then holds it as the target moves (same solver as `order.present_broadside`) |
| Protect side (`N`) | Rolls and turns the weakest facing away from the biggest threat |
| Keep range (`M`) | Holds a chosen distance to the target while keeping heading |

Broadside scores each candidate attitude (24 rolls × 2 sides):

```text
score = damage_per_s_bearing(attitude)
      - k_exposed * threat_on_weak_facing(attitude)
      - k_time * time_to_reach(attitude)
```

It draws the choice as a ghost with "guns bearing 41 of 60" before and after. Protect side uses the same scorer with the exposure weight high. It shows which [shield facing](../../02-simulation/defence-damage/shields/deflector.md) or armour side it is hiding.

### Weapon groups and fire modes

Groups are defined in the ship file and editable in the [inspector](../ui/ship-inspector.md): for example heavy turbolasers, ion, light batteries, torpedoes, point defence.

| Fire mode | Meaning |
| --- | --- |
| Hold | Do not fire |
| Defensive | Fire only at what is attacking |
| Target only | Fire only at the designated target or subsystem |
| Free | Gunners choose by priority |
| Salvo | Wait until commanded, then all bearing guns fire together |

The group bar shows guns bearing, ready and destroyed. Turret choice and aim stay with [fire control](../../02-simulation/weapons/turrets/fire-control.md). Press `J` on any turret to fire it yourself.

### Damage control

The panel (`I`) is an ordered priority list the player drags: for example reactor, shield generators, engines, sensors, weapons. [Repair crews](../../02-simulation/ship-systems/crew-and-repair.md) follow it. A component can be pinned "now" or "abandon". The panel shows repair time left and what returns when it finishes.

### Keeping it busy

In a slow ship the player should always have a next decision: incoming salvo timers (turn or boost shields?), salvo windows (hold fire for the facing to drop), torpedo launches needing point defence priority, fighters to launch, a reactor setting trading heat for fire rate. Speed up time through long approaches; [auto-slow](../time-control.md) brings it back.

### Bridge screen

```text
+--------------------------------------------------------------------+
| ISD Vanquisher   HDG 041 +05  ROLL 020   SPD half 62 m/s           |
| [ghost: heading reached in 38 s]                                   |
|                                                                    |
|                 3D view from bridge or chase                       |
|                                                                    |
| SHIELDS       | GROUPS                  | DAMAGE        | THREATS  |
|   F 78        | 1 Heavy  4/6 Target     | 1 Reactor     | Torp 14s |
| P 40   S 95   | 2 Ion    1/2 Free       | 2 Shield B 40s| CR90 9km |
|   A 100       | 3 Light 31/60 Free      | 3 Engine 2    | Wing 2km |
|   D 88 V 90   | 4 PD     ---  Defensive | 4 Turret 07   |          |
+--------------------------------------------------------------------+
```

## Parameters

| Name | Starting value | Range | Source |
| --- | --- | --- | --- |
| Heading nudge | 5° | 1 to 15° | tuned |
| Roll nudge | 15° | 5 to 45° | tuned |
| `k_exposed` | 1.0 | 0 to 5 | tuned |
| `k_time`, damage per s lost per s of turn | 0.01 of full broadside | 0 to 0.1 | tuned |
| Attitude candidates | 48 | 16 to 200 | estimate |
| Helper re-evaluation | 1 Hz | 0.5 to 10 Hz | tuned |

## Data

```cpp
struct HelmOrder { dvec3 heading; float roll_rad; float speed_frac; HelperMode helper; EntityId ref; };
struct DamagePriority { small_vector<ComponentRef, 16> order; };
```

## Commands

None. Orders and helpers are `helm`, groups and modes `weapon`, repair priority `damage`, fighters `hangar`.

## Queries and events

| Path or event | Returns or carries |
| --- | --- |
| `/ships/{id}/helm` | Setpoints, time to reach each |
| `/ships/{id}/weapon_groups` | Bearing, ready, destroyed, mode |
| `/ships/{id}/bearing?attitude=` | Damage per second bearing at an attitude |

## Performance

Scoring 48 attitudes against about 135 firing arcs is about 6,500 tests at 1 Hz: under 0.1 ms in R4 per helper ship, spread across ticks.

## Tests

| Test | Setup | Passes when |
| --- | --- | --- |
| Heading order | ISD, 90° turn | Reached in 72 ± 3 s, overshoot under 1° |
| Broadside | One target abeam of nothing | Bearing damage at least 95% of the best of 500 sampled attitudes |
| Protect side | Port facing at 10%, one attacker | Port faces away within the turn time plus 5 s |
| Salvo | Group in Salvo, command once | All bearing guns fire within 0.5 s |

## Build steps

1. M4: heading, roll, speed orders with ghost and countdown (on the corvette).
2. M4: weapon groups and fire modes.
3. M5: broadside, protect side, keep range.
4. M5: damage priority panel.
5. M6: the same helpers callable by captain AI.

## Sources

- Heading and roll as persistent orders separate from movement: Nebulous: Fleet Command [beginner's guide](https://wiki.hoodedhorse.com/NEBULOUS_Fleet_Command/Beginner's_Guide) (search excerpt; the wiki refused automated fetch).
